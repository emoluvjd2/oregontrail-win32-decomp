"""Recover the Mac application's A5 image from named MPW object data modules."""
from hashlib import sha256
import json
from pathlib import Path
import struct

from mac_mpw_guest import compile_unit
from check_mac_mpw import ROOT, read_object, require, unpack_globals
from check_mac_mpw_game import GLOBALS, OBJECT, check_globals


DATA_TEMPLATE = '0645ac2f9fb6cf1e6d4540a5761fe1c32c4aefff28c64cf3494864f6055d9e2a'
DATA_SOURCE = '919043c9939f00ecab840e382d400c87974834e6c861a239ea0094b8feb81469'
DATA_OBJECT = '69821b8a7968ee13d70bb3b0124fa67a669ff93e993d08985f4a7a3e6c92fa9f'

# A5 displacement, storage size, referring CODE resource, instruction offset
# and opcode. The signed displacement is the first extension word in each
# of these PEA, LEA, MOVE, TST or CMP instructions. Keep independent anchors
# even for adjacent equal initializers.
FIELDS = {
    'paletteToNibble': (-0x2312, 256, 10, 0x4650, 0x47ed),
}


# This second MPW object owns both the conversion table and its sole
# consumer. The linker can also run without the object on partial builds.
PALETTE_SCOPES = (('ReducePixels', 10, 0x4640),)


def palette_modules(raw):
    require(sha256(raw).hexdigest() == DATA_OBJECT, 'Wrong MPW application data object')
    modules = read_object(raw)
    require(len(modules) == 2 and modules[0]['name'] == 'ReducePixels'
            and modules[0]['segment'] == 'Display' and not modules[0]['data']
            and len(modules[0]['content']) == 136
            and modules[0]['refs'] == [(0x12, 0x90, 'paletteToNibble', None)]
            and modules[0]['content'][0x10:0x14] == struct.pack('>HH', 0x47ed, 0)
            and modules[1]['name'] == 'paletteToNibble' and modules[1]['data']
            and len(modules[1]['content']) == 256,
            'Unexpected Display conversion object')
    return modules


def palette_source(world):
    """Read the four-bit display mapping from the supplied A5 initializer."""
    source = (ROOT/'src/otmac/application_data.c').read_bytes().replace(b'\r\n', b'\n')
    marker = b'    CD_PALETTE(paletteToNibble)'
    require(sha256(source).hexdigest() == DATA_TEMPLATE and source.count(marker) == 1,
            'Unexpected application data template')
    offset, size = FIELDS['paletteToNibble'][:2]
    start = len(world) + offset
    table = world[start:start+size]
    require(len(table) == 256 and max(table) < 16, 'Invalid four-bit palette')
    rows = [b'    ' + b', '.join(b'%2d' % value for value in table[i:i+16])
            for i in range(0, size, 16)]
    source = source.replace(marker, b',\n'.join(rows))
    require(sha256(source).hexdigest() == DATA_SOURCE, 'Unexpected application data source')
    return source


def application_data(directory, kit, data_object, world):
    source = palette_source(world)
    raw = data_object.read_bytes() if data_object else compile_unit(
        directory, kit, 'application_data', source, DATA_SOURCE, 500)
    modules = palette_modules(raw)
    if directory:
        (directory/'application_data.o').write_bytes(raw)
    return modules[1:]


def check_accesses(resources):
    for name, (offset, size, number, pc, op) in FIELDS.items():
        code = resources['CODE', number][1]
        require(struct.unpack_from('>Hh', code, pc) == (op, offset), f'Wrong A5 access to {name}')


def check_values(spans, game, world):
    for row in spans:
        lo = row['start']
        hi = lo+row['size']
        require(game[lo:hi] == world[lo:hi], f"Incorrect global {row['name']}")


def self_test(resources, spans, image, world):
    """Corrupt each new global's access and its object value separately."""
    rejected = 0
    for row in spans:
        if row['object'] != 'application_data.o':
            continue
        name = row['name']
        _, _, number, pc, _ = FIELDS[name]
        title, raw = resources['CODE', number]
        damaged = bytearray(raw)
        damaged[pc+3] ^= 1
        altered = dict(resources)
        altered['CODE', number] = title, bytes(damaged)
        bad_image = bytearray(image)
        bad_image[row['start']] ^= 1
        for fn, args in ((check_accesses, (altered,)), (check_values, (spans, bad_image, world))):
            try:
                fn(*args)
            except ValueError:
                rejected += 1
            else:
                raise ValueError(f'Undetected change to {name}')
    require(rejected == 2*len(FIELDS), 'Incomplete application data controls')
    return rejected


def application_layout(modules, runtime_size):
    """Derive displacements by packing MPW records in recovered address order."""
    expected = dict(GLOBALS)
    for name, field in FIELDS.items():
        require(name not in expected, f'Duplicate MPW data name {name}')
        expected[name] = field[:2]
    sizes = {m['name']: m['data_size'] for m in modules}
    require(len(sizes) == len(modules) and sizes.keys() == expected.keys(),
            'Missing or duplicate application data modules')
    # The CD displacements supply the sequence. Work down from the
    # runtime, reserving a whole number of words for each definition.
    cursor = -runtime_size
    layout = {}
    for name in sorted(expected, key=expected.get, reverse=True):
        size = sizes[name]
        require(size > 0, f'Empty MPW data module {name}')
        cursor -= (size + 1) & ~1
        layout[name] = cursor, size
        require(layout[name] == expected[name], f'Wrong computed A5 layout for {name}')
    return layout


def check_layout_controls(modules, runtime_size):
    """Probe a missing word, a one-byte size error and an incorrect base."""
    index = next(i for i, m in enumerate(modules) if m['name'] == 'effectIndex')
    shorter = modules.copy()
    shorter[index] = dict(shorter[index], data_size=1)
    for altered, size in ((modules[:index] + modules[index+1:], runtime_size),
                          (shorter, runtime_size), (modules, runtime_size+2)):
        try:
            application_layout(altered, size)
        except ValueError:
            continue
        raise ValueError('Accepted an inconsistent A5 layout')
    return 3


def place(image, base, bindings, modules, provenance, spans):
    """Place only complete object data modules. Reject overlapping definitions."""
    require(list(bindings) == [m['name'] for m in modules], 'Wrong data module order')
    for m in modules:
        name = m['name']
        offset, size = bindings[name]
        require(m['data'] and m['module_flags'] == 9 and m['data_size'] == size
                and not m['labels'] and not m['refs'] and not m['gaps'] and 'size' not in m,
                f'Unexpected data module {name}')
        start = base+offset
        require(0 <= start < start+size <= len(image), f'Invalid global extent {name}')
        content = m['content']
        require(len(content) in (0, size), f'Partial initial value {name}')
        image[start:start+size] = content or bytes(size)
        spans.append(dict(name=name, start=start, offset=offset, size=size,
                          initialized=bool(content), object=provenance))


def holes(spans, size):
    cursor = 0
    for row in sorted(spans, key=lambda item: item['start']):
        require(cursor <= row['start'], f"Overlapping global {row['name']}")
        if cursor < row['start']:
            yield cursor, row['start']
        cursor = row['start']+row['size']
    if cursor < size:
        yield cursor, size


def compare(runtime, resources, game_object, directory=None, kit=None, data_object=None, test=False):
    """Resolve the A5 data region from objects, then check its source coverage."""
    from check_mac_runtime import A5_SIZE, build_init_resource

    raw = game_object.read_bytes()
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected MPW application object')
    modules = [m for m in read_object(raw) if m['data']]
    check_globals(resources, modules)
    game = bytearray(A5_SIZE-len(runtime.a5_data))
    spans = []
    init = resources['CODE', 23][1]
    world = unpack_globals(init)
    have_extra = kit is not None or data_object is not None
    if have_extra:
        extra = application_data(directory, kit, data_object, world)
        check_accesses(resources)
        storage = application_layout(modules + extra, len(runtime.a5_data))
        bindings = {name: storage[name] for name in GLOBALS}
    else:
        # Without the palette unit the record sequence is incomplete.
        bindings = GLOBALS
    place(game, A5_SIZE, bindings, modules, 'helpers.o', spans)
    if have_extra:
        # MPW emits file-level definitions in reverse declaration order.
        bindings = {name: storage[name] for name in reversed(FIELDS)}
        place(game, A5_SIZE, bindings, extra, 'application_data.o', spans)

    # Unclaimed bytes remain zero, as in the MPW decompressor's freshly
    # cleared A5 image. A whole-image match does not prove their ownership.
    check_values(spans, game, world)
    gaps = [dict(offset=a-A5_SIZE, size=b-a, nonzero=sum(v != 0 for v in world[a:b]))
            for a, b in holes(spans, len(game))]
    # Every MPW object starts on a word boundary. Show where a single
    # zero fits that alignment, without treating it as a declaration.
    odd_ends = {row['offset'] + row['size'] for row in spans if row['size'] % 2}
    for gap in gaps:
        gap['possible_word_padding'] = (gap['size'] == 1 and gap['nonzero'] == 0
                                        and gap['offset'] in odd_ends and gap['offset'] % 2 == 1)
    built = build_init_resource(runtime, bytes(game))
    report = dict(game_size=len(game), runtime_size=len(runtime.a5_data),
                  declarations=len(spans), covered=sum(row['size'] for row in spans),
                  initialized=sum(row['size'] for row in spans if row['initialized']),
                  unowned=sum(g['size'] for g in gaps),
                  possible_word_padding=sum(g['possible_word_padding'] for g in gaps),
                  missing_nonzero=sum(g['nonzero'] for g in gaps), exact=built == init)
    require(report['covered']+report['unowned'] == len(game), 'Incomplete A5 inventory')
    report['unexplained_bytes'] = report['unowned'] - report['possible_word_padding']
    if have_extra:
        require(report['unexplained_bytes'] == 0 and len(gaps) == len(odd_ends),
                'Unexpected space between MPW declarations')
        require(report['missing_nonzero'] == 0 and report['exact'], 'Incomplete CODE 23 build')
        report.update(code23_bytes=len(built), code23_sha256=sha256(built).hexdigest())
        if test:
            report['rejected_changes'] = self_test(resources, spans, game, world)
            report['rejected_changes'] += check_layout_controls(modules + extra, len(runtime.a5_data))
        if directory:
            (directory/'CODE-23-complete.bin').write_bytes(built)
    if directory:
        inventory = dict(**report, globals=spans, gaps=gaps)
        (directory/'application-data.json').write_text(json.dumps(inventory, indent=2)+'\n',
                                                       encoding='utf-8')
    return report
