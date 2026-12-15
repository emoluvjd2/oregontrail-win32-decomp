"""Recover OREGON.RC names from the CD PE32 image. No Windows loader or SDK needed.

Parse the small RC dialect found in resource 42/#LINE. Reject unsupported syntax.
Only a complete, unique template match supplies IDs. Resource names are evidence
for C++ constants, not a reconstruction of header definitions or debug symbols.
"""
import argparse
from collections import defaultdict
import csv
import hashlib
import json
from pathlib import Path
import re
import struct


def require(ok, message):
    if not ok:
        raise ValueError(message)


def pe_resources(data):
    """Read the literal #LINE name, which Win32's FindResource treats as an ordinal."""
    pe, = struct.unpack_from('<I', data, 60)
    require(data[:2] == b'MZ' and data[pe:pe+4] == b'PE\0\0', 'Expected PE image')
    arch, count, _, symbol_table, symbols, size, _ = struct.unpack_from('<HHIIIHH', data, pe+4)
    opt = pe + 24
    require(arch == 0x14c and data[opt:opt+2] == b'\x0b\x01' and size >= 152,
            'Expected i386 PE32')
    require(struct.unpack_from('<I', data, opt+92)[0] >= 7, 'Missing data directories')
    rva, span = struct.unpack_from('<II', data, opt+112)
    debug, debug_size = struct.unpack_from('<II', data, opt+144)
    sections = [struct.unpack_from('<III', data, opt+size+40*i+12) for i in range(count)]

    def locate(address, length):
        offsets = [raw + address - va for va, n, raw in sections
                   if va <= address and address+length <= va+n and raw+n <= len(data)]
        require(len(offsets) == 1, 'Ambiguous or invalid RVA')
        return offsets[0]

    base = locate(rva, span)

    def read(offset, fmt):
        require(offset + struct.calcsize('<'+fmt) <= span, 'Resource directory overflow')
        return struct.unpack_from('<'+fmt, data, base+offset)

    result = {}

    def visit(offset, path):
        named, numeric = read(offset+12, 'HH')
        for i in range(named+numeric):
            key, child = read(offset+16+8*i, 'II')
            if key & 0x80000000:
                p = key & 0x7fffffff
                length, = read(p, 'H')
                key = read(p+2, f'{2*length}s')[0].decode('utf-16le')
            full = (*path, key)
            require(bool(child & 0x80000000) == (len(full) < 3), 'Bad resource tree')
            if len(full) < 3:
                visit(child & 0x7fffffff, full)
            else:
                address, n, _, _ = read(child, 'IIII')
                start = locate(address, n)
                require(full not in result and base <= start and start+n <= base+span,
                        'Duplicate or invalid resource')
                result[full] = start, data[start:start+n]

    visit(0, ())
    return result, dict(coff_symbol_table_offset=symbol_table, coff_symbol_count=symbols,
                        debug_directory_rva=debug, debug_directory_size=debug_size)


class Reader:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def read(self, fmt):
        values = struct.unpack_from('<'+fmt, self.data, self.pos)
        self.pos += struct.calcsize('<'+fmt)
        return values

    def word(self):
        return self.read('H')[0]

    def string(self):
        start = self.pos
        while self.word():
            pass
        return self.data[start:self.pos-2].decode('utf-16le')

    def end(self):
        require(self.pos == len(self.data), 'Trailing template data')


def dialog(data):
    """Read the standard DLGTEMPLATE format used on this CD."""
    r = Reader(data)
    style, ex, count, *rect = r.read('IIHhhhh')
    require(not ex and not style & 0x40 and r.read('HH') == (0, 0),
            'Unexpected dialog extension, font, menu or class')
    title = r.string()
    controls, ids = [], []
    for _ in range(count):
        r.pos = (r.pos+3) & ~3
        flags, extra, x, y, w, h, number, mark, cls = r.read('IIhhhhHHH')
        text = r.string()
        require(not extra and mark == 0xffff and r.word() == 0, 'Unexpected control format')
        controls.append((text, cls, flags, (x, y, w, h)))
        ids.append(number)
    r.end()
    return (style, tuple(rect), title, controls), ids


FLAGS = dict(WS_POPUP=0x80000000, WS_CHILD=0x40000000, WS_VISIBLE=0x10000000,
             WS_CAPTION=0xc00000, DS_MODALFRAME=0x80, WS_DISABLED=0x08000000,
             BS_AUTORADIOBUTTON=9, BS_OWNERDRAW=11)


def flags(expr):
    result = 0
    for name in expr.split('|'):
        result |= FLAGS[name.strip()]
    return result


def source_dialog(block):
    coords, style, title, body = block.groups()[1:]
    controls, names = [], []
    for line in re.sub(r',\s*\n\s*', ', ', body).splitlines():
        kind, args = line.strip().split(None, 1)
        text, symbol, *rest = next(csv.reader([args], skipinitialspace=True))
        if kind == 'CONTROL':
            require(rest[0] == 'BUTTON', 'Unexpected control class')
            cls, bits, rest = 0x80, 0x50000000 | flags(rest[1]), rest[2:]
        else:
            cls, bits = {'CTEXT': (0x82, 0x50020001), 'PUSHBUTTON': (0x80, 0x50010000),
                         'DEFPUSHBUTTON': (0x80, 0x50010001)}[kind]
            if len(rest) == 5:
                bits |= flags(rest.pop())
        controls.append((text, cls, bits, tuple(map(int, rest))))
        names.append(symbol)
    return (flags(style) | (FLAGS['WS_CAPTION'] if title else 0),
            tuple(map(int, coords.split(','))), title or '', controls), names


def menu(data):
    r = Reader(data)
    require(r.read('HH') == (0, 0), 'Expected standard menu')
    items = []
    while True:
        popup = r.word()
        require(popup in (0x10, 0x90), 'Expected popup')
        label = r.string()
        while True:
            bits, number = r.read('HH')
            items.append(((label, r.string(), bits & ~0x80), number))
            if bits & 0x80:
                break
        if popup & 0x80:
            break
    r.end()
    return items


def source_menu(body):
    result = []
    for line in map(str.strip, body.splitlines()):
        if line in ('BEGIN', 'END', ''):
            continue
        if line.startswith('POPUP '):
            label = re.fullmatch(r'POPUP\s+"([^"]+)"', line)[1]
        elif line == 'MENUITEM SEPARATOR':
            result.append(((label, '', 0), '0'))
        else:
            title, name, flag = re.fullmatch(
                r'MENUITEM\s+"([^"]+)"\s*,\s*(\w+)(?:[,\s]+(GRAYED|CHECKED))?', line).groups()
            result.append(((label, title, {None: 0, 'GRAYED': 1, 'CHECKED': 8}[flag]), name))
    return result


def accelerators(data):
    rows = []
    for bits, key, number, pad in struct.iter_unpack('<HHHH', data):
        require(not pad and bool(bits & 0x80) == ((len(rows)+1)*8 == len(data)),
                'Invalid accelerator entry')
        rows.append(((key, bits & ~0x80), number))
    return rows


def source_accelerators(body):
    for line in body.splitlines():
        key, name, flag = next(csv.reader([line.strip()], skipinitialspace=True))
        yield ((0x70 if key == 'VK_F1' else ord(key), {'VIRTKEY': 1, 'ALT': 16}[flag]), name)


DIALOG = re.compile(r'^(\w+) DIALOG ([\d, ]+)\nSTYLE ([^\n]+)\n'
                    r'(?:CAPTION "([^"\n]*)"\n)?BEGIN\n(.*?)^END$', re.M | re.S)
DIB = re.compile(r'^(\w+) DIB[^\n]*\nBEGIN\n\s*([\d, ]+),\s*(\w+)\s*\nEND$', re.M)


def recover(data):
    resources, debug = pe_resources(data)
    keys = [k for k in resources if k[:2] == (42, '#LINE')]
    require(len(keys) == 1, 'Expected one literal 42/#LINE')
    offset, raw = resources[keys[0]]
    lang = keys[0][2]
    entries = {(typ, key): blob for (typ, key, language), (_, blob) in resources.items()
               if language == lang}
    original = raw.decode('cp1252').replace('\r\n', '\n')
    require(re.search(r'^// file: OREGON\.RC$', original, re.M), 'Expected OREGON.RC')
    rc = re.sub(r'//[^\n]*', '', original)
    rc = re.sub(r'[ \t]+$', '', rc, flags=re.M)
    require(not re.search(r'^(?!#include)#|/\*', rc, re.M), 'Unknown RC directive or comment')
    includes = re.findall(r'^#include\s+[<"]([^">]+)', rc, re.M)
    files = dict(re.findall(r'^(\w+)\s+(?:ICON|RCDATA|BITMAP|PALETTE)\s+[^"\n]*"([^"]+)"', rc, re.M))
    observations = defaultdict(list)
    withheld = {}

    def add(symbol, value, owner):
        if symbol.lstrip('-').isdigit():
            require(value == (int(symbol) & 0xffff), 'Literal ID disagreement')
        else:
            require(re.fullmatch(r'\w+', symbol), 'Bad symbol')
            observations[symbol].append(dict(id=value, context=owner))

    dialogs = {n: dialog(b) for (t, n), b in entries.items() if t == 5}
    blocks = list(DIALOG.finditer(rc))
    require(len(blocks) == len(re.findall(r'^\w+ DIALOG ', rc, re.M)), 'Unparsed dialog')
    for block in blocks:
        name = block[1]
        shape, names = source_dialog(block)
        candidates = [n for n, (template, _) in dialogs.items() if shape == template]
        if len(candidates) != 1:
            withheld[name] = dict(reason='Need one complete dialog match', candidates=candidates)
            continue
        n = candidates[0]
        add(name, n, 'RT_DIALOG')
        for control, value in zip(names, dialogs[n][1]):
            add(control, value, name)

    for typ, kind, parse, compiled in [(4, 'MENU', source_menu, menu),
                                        (9, 'ACCELERATORS', source_accelerators, accelerators)]:
        name, body = re.search(r'^(\w+) '+kind+r'\nBEGIN\n(.*?)^END$', rc, re.M | re.S).groups()
        wanted = list(parse(body))
        actual = compiled(entries[typ, name])
        if [k for k, _ in wanted] != [k for k, _ in actual]:
            withheld[name] = dict(reason='Template mismatch')
            continue
        for (_, symbol), (_, number) in zip(wanted, actual):
            add(symbol, number, name)

    # Type 2002 descriptors store four signed coordinates and an RT_RCDATA ID.
    # Asset filenames can resemble IDs, but do not determine them.
    dibs = {n: struct.unpack('<hhhhH', b) for (t, n), b in entries.items() if t == 2002}
    for name, coords, bitmap in DIB.findall(rc):
        rect = tuple(map(int, coords.split(',')))
        candidates = [n for n, fields in dibs.items() if fields[:4] == rect]
        if len(candidates) != 1:
            withheld[name] = dict(reason='Need unique geometry', candidates=candidates)
            continue
        n = candidates[0]
        target = dibs[n][-1]
        require(bitmap in files and (10, target) in entries, 'Unresolved DIB payload')
        add(name, n, 'DIB')
        add(bitmap, target, name)

    bindings = {}
    for name, items in observations.items():
        values = {i['id'] for i in items}
        if len(values) != 1:
            withheld[name] = dict(reason='Conflicting IDs', observations=items)
        else:
            bindings[name] = dict(id=values.pop(), contexts=[i['context'] for i in items])
    return dict(image_sha256=hashlib.sha256(data).hexdigest(), pe=debug,
                resource=dict(type=42, name='#LINE', language=lang, file_offset=offset,
                              size=len(raw), sha256=hashlib.sha256(raw).hexdigest()),
                source='OREGON.RC', includes=includes, files=files, bindings=bindings,
                withheld=withheld, dialog_templates=len(dialogs), dialog_definitions=len(blocks))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('exe', type=Path, help='Original OTWIN32/Oregon32.exe')
    cli.add_argument('-o', '--output', type=Path, help='Write JSON here instead of stdout')
    args = cli.parse_args()
    text = json.dumps(recover(args.exe.read_bytes()), indent=2, sort_keys=True)
    if args.output:
        args.output.write_text(text+'\n', encoding='utf-8')
    else:
        print(text)
