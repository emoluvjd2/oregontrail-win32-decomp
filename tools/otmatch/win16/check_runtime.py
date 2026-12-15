"""Compare the C termination code at its own linked locations.

The runtime layout changes with the Borland startup object. Each moved operand
must refer to the original function or data symbol at both link locations.
"""

import re
import struct


def kernel_ordinals(image):
    """Read the resource DLL's sole import module and its far calls."""
    def word(pos):
        return struct.unpack_from('<H', image, pos)[0]

    ne = struct.unpack_from('<I', image, 60)[0]
    module = ne + word(ne+0x28)
    name = ne + word(ne+0x2a) + word(module)
    if word(ne+0x1e) != 1 or image[name:name+7] != b'\x06KERNEL':
        raise ValueError('Expected KERNEL as the only imported module')
    segment = ne + word(ne+0x22)
    if not word(segment+4) & 0x100:
        raise ValueError('Missing startup relocations')
    first = word(segment) << word(ne+0x32)
    end = first + word(segment+2)
    ordinals = []
    for i in range(word(end)):
        mode, kind, site, group, target = struct.unpack_from('<BBHHH', image, end+2+8*i)
        if kind & 3:
            if ((mode, kind, group) != (3, 1, 1) or site < 1 or first+site+4 > end
                    or image[first+site-1] != 0x9a):
                raise ValueError('Unexpected startup import')
            ordinals.append(target)
    return sorted(ordinals)


def runtime_report(original, linked, map_text, expected_startup=None, fileless_first=None,
                   fileless_after_exit=None):
    def require(ok, message):
        if not ok:
            raise ValueError(message)

    def word(data, pos):
        return struct.unpack_from('<H', data, pos)[0]

    def segment(image, number):
        header = struct.unpack_from('<I', image, 60)[0]
        table = header + word(image, header+0x22)
        sector, length, flags = struct.unpack_from('<3H', image, table+8*(number-1))
        first = sector << word(image, header+0x32)
        last = first + length
        require(flags & 0x100 and last <= len(image), 'Missing relocated segment')
        fixups = {}
        for i in range(word(image, last)):
            mode, kind, site, group, target = struct.unpack_from('<BBHHH', image, last+2+8*i)
            require(site not in fixups and site+2 <= length, 'Invalid DLL relocation site')
            fixups[site] = (mode, kind, group, target)
        return image[first:last], fixups

    # Original DGROUP words and entry points from the resource DLL.
    targets = {
        '_atexit': 0x17c, '__setupio': 0x244, '__WEP': 0x246,
        '__GetDGROUP': 0xf2,
        '__cleanup': 0x9e, '__checknull': 0xb0, '__restorezero': 0xb1,
        '__terminate': 0xb2, '__atexitcnt': 0x50, '__atexittbl': 0x68,
        '_exit': 0x204, '__exit': 0x215, '__cexit': 0x229, '__c_exit': 0x237,
        '__exitbuf': 0x52, '__exitfopen': 0x56, '__exitopen': 0x5a,
    }
    variables = {'__atexitcnt', '__atexittbl', '__exitbuf', '__exitfopen', '__exitopen'}
    symbols = {}
    for group, offset, name in re.findall(
            r'^[ \t]+000([13]):([0-9A-F]{4})[ \t]+(?:idle[ \t]+)?(\S+)[ \t]*$',
            map_text, re.MULTILINE):
        if name in targets:
            require(int(group) == (3 if name in variables else 1), f'Wrong segment for {name}')
            symbols[name] = int(offset, 16)
    require(symbols.keys() == targets.keys(), 'Incomplete termination map')

    # The DLL has no exit-table records between its single initializer and BSS.
    variables.update(('ExitTable', 'ExitTableEnd'))

    def resolve(image, symbols):
        data, fixups = segment(image, 3)
        table = symbols['__atexittbl']
        symbols['ExitTable'] = symbols['ExitTableEnd'] = table
        require(not any(data[table:table+128]) and table+128 == len(data)
                and word(data, symbols['__atexitcnt']) == 0, 'Unexpected termination state')
        hooks = ('__exitbuf', '__exitfopen', '__exitopen')
        require(set(fixups) == {symbols[name] for name in hooks},
                'Expected only the three stream hook relocations in DGROUP')
        for hook in hooks:
            mode, kind, group, offset = fixups[symbols[hook]]
            require((mode, kind, group) == (3, 0, 1), 'Bad termination callback relocation')
            require(symbols.setdefault('NoStreams', offset) == offset, 'Expected shared stream hook')
        # The single startup record holds a near code offset, with no selector.
        require(struct.unpack_from('<BBHH', data, table-6) == (0, 2, symbols['__setupio'], 0),
                'Expected a priority-2 near initializer for _setupio')
        symbols['Finish'] = symbols['NoStreams'] + 1
        code, calls = segment(image, 1)
        require(calls[symbols['__GetDGROUP']+1] == (2, 4, 3, 0), 'Wrong DGROUP selector')
        # In both C0D revisions the two local dispatchers follow GetDGROUP.
        symbols['Initialize'] = symbols['__GetDGROUP'] + 4
        symbols['Cleanup'] = symbols['Initialize'] + 68
        return code

    before, after = resolve(original, targets), resolve(linked, symbols)
    require(targets['NoStreams'] == 0x1ac, 'Unexpected original stream hook')
    report = {}

    def compare(name, length, refs):
        moved = set()
        left, right = targets[name], symbols[name]
        for pos, symbol, addend in refs:
            for code, start, labels in ((before, left, targets), (after, right, symbols)):
                location = start+pos
                value = word(code, location)
                if symbol not in variables:
                    require(code[location-1] == 0xe8, 'Expected near call')
                    value = (value + location + 2) & 0xffff
                require(value == labels[symbol] + addend, f'Incorrect {symbol} reference')
            moved.update((pos, pos+1))
        differences = [hex(i) for i in range(length)
                       if i not in moved and before[left+i] != after[right+i]]
        report[name] = dict(original=hex(left), linked=hex(right), size=length,
                            references=len(refs), differences=differences, exact=not differences)

    # An older startup can agree even when the NE linker version differs.
    # Check the entry, export, code, loader fixups and initial variables
    # independently of the remainder of the image.
    require(kernel_ordinals(original) == [4, 132], 'Unexpected CD startup imports')
    imports = tuple(kernel_ordinals(linked))
    if imports == (4, 132):
        header = struct.unpack_from('<I', linked, 60)[0]
        export = header + word(linked, header+4)
        old_data = segment(original, 3)[0][:targets['__atexitcnt']]
        new_data = segment(linked, 3)[0][:symbols['__atexitcnt']]
        require(struct.unpack_from('<HH', linked, header+20) == (0, 1)
                and linked[export:export+8] == struct.pack('<6BH', 1, 255, 3, 205, 63, 1, 0xbc)
                and symbols['_atexit'] == targets['_atexit']
                and before[:targets['_atexit']] == after[:symbols['_atexit']]
                and segment(original, 1)[1] == segment(linked, 1)[1]
                and old_data == new_data,
                'Two KERNEL imports without the CD startup layout')
        startup = 'CD startup'
    else:
        by_imports = {(4, 47, 50, 132): 'C0DL.OBJ', (4, 23, 24, 132): 'C0DM.OBJ'}
        startup = by_imports.get(imports)
        require(startup is not None, 'Unexpected linked startup imports')
        require(expected_startup in (None, startup), 'Wrong linked startup model')

    early = symbols['__setupio'] == 0
    require(fileless_first is None or early == fileless_first, 'Unexpected initializer order')
    if early:
        # C0DM follows a one-byte near RET at offset zero. The loader enters
        # LibEntry at 1:2. The dispatcher uses a near call without a null test.
        require(startup == 'C0DM.OBJ' and after[0] == before[targets['__setupio']] == 0xc3,
                'Expected a near return at the I/O initializer')
        header = struct.unpack_from('<I', linked, 60)[0]
        export = header + word(linked, header+4)
        require(struct.unpack_from('<HH', linked, header+20) == (2, 1)
                and re.search(r'^ +0001:0002 +(?:idle +)?LibEntry *$', map_text, re.M)
                and re.search(r'^ +0001:00B3 +WEP *$', map_text, re.M)
                and linked[export:export+8] == struct.pack('<6BH', 1, 255, 3, 205, 63, 1, 0xb3),
                'Incorrect DLL entry or WEP export')
        data, _ = segment(linked, 3)
        _, calls = segment(linked, 1)
        table = symbols['__atexittbl']
        require(table == 0x86 and data[:0x30] == bytes(0x30)
                and after[0x6f:0x75] == struct.pack('<BHBH', 0xbe, table-6, 0xbf, table)
                and calls.get(0x7f) == (3, 0, 2, 0) and after[0x7e] == 0x9a,
                'Incorrect medium-model data or LibMain call')
        for at, name in ((0x75, 'Initialize'), (0xcb, '__WEP'), (0xd1, '__cexit')):
            require(after[at] == 0xe8 and (at+3+word(after, at+1)) & 0xffff == symbols[name],
                    f'Wrong DLL startup call to {name}')
        require(symbols['__GetDGROUP'] == targets['__GetDGROUP']
                and after[0xf2:0x17b] == before[0xf2:0x17b],
                'Expected CD GetDGROUP and both dispatchers at their original offsets')

    # Borland startup functions.
    compare('__cleanup', 18, [(7, 'ExitTable', 0), (10, 'ExitTableEnd', 0),
                              (13, 'Cleanup', 0)])
    compare('__checknull', 1, [])
    compare('__restorezero', 1, [])
    compare('__terminate', 10, [])
    compare('__GetDGROUP', 4, [])
    compare('Initialize', 68, [])
    compare('Cleanup', 65, [])
    for entry in report.values():
        entry['owner'] = startup

    # C termination, I/O and user shutdown entries.
    compare('_atexit', 47, [
        (6, '__atexitcnt', 0), (0x12, '__atexitcnt', 0), (0x20, '__atexittbl', 2),
        (0x24, '__atexittbl', 0), (0x28, '__atexitcnt', 0)])
    compare('NoStreams', 1, [])
    compare('Finish', 87, [
        (0xf, '__atexitcnt', 0), (0x13, '__atexitcnt', 0), (0x1b, '__atexittbl', 0),
        (0x1f, '__atexitcnt', 0), (0x27, '__cleanup', 0), (0x2b, '__exitbuf', 0),
        (0x30, '__restorezero', 0), (0x35, '__checknull', 0), (0x43, '__exitfopen', 0),
        (0x47, '__exitopen', 0), (0x4f, '__terminate', 0)])
    for label, length in [('_exit', 17), ('__exit', 20), ('__cexit', 14), ('__c_exit', 12)]:
        tail = 3 if label in ('_exit', '__exit') else 1
        compare(label, length, [(length-tail-2, 'Finish', 0)])
    compare('__setupio', 1, [])
    compare('__WEP', 12, [])
    for entry in report.values():
        entry.setdefault('owner', 'C')

    # In CD order the C part occupies a single contiguous interval, including
    # the three alignment bytes. The stock 1995 C0DM moves it two bytes earlier.
    ordered = symbols['__setupio'] > symbols['__c_exit']
    if fileless_after_exit is not None and (expected_startup == 'C0DM.OBJ' or startup == 'CD startup'):
        require(ordered == fileless_after_exit, 'Unexpected C termination order')
    if ordered and startup != 'C0DL.OBJ':
        delta = symbols['_atexit'] - targets['_atexit']
        cursor = targets['_atexit']
        for name in sorted(report, key=targets.get):
            entry = report[name]
            if entry['owner'] != 'C':
                continue
            require(symbols[name] == targets[name]+delta and entry['exact'],
                    f'Unexpected C layout or instructions at {name}')
            require(before[cursor:targets[name]] == after[cursor+delta:symbols[name]],
                    f'Alignment differs before {name}')
            cursor = targets[name] + entry['size']
        require(cursor == len(before) and cursor+delta == len(after), 'Unexpected C code extent')

        # The registration count, three stream hooks, FP vector, initializer
        # and callback table move together. resolve() checked their pointers.
        data = segment(original, 3)[0][targets['__atexitcnt']:]
        moved = segment(linked, 3)[0][symbols['__atexitcnt']:]
        setup = targets['__atexittbl'] - 4 - targets['__atexitcnt']
        require(len(data) == len(moved) == 152 and data[:setup] == moved[:setup]
                and data[setup+2:] == moved[setup+2:], 'Unexpected termination data')
        data_delta = symbols['__atexitcnt'] - targets['__atexitcnt']
        require(all(symbols[name] == targets[name]+data_delta for name in variables),
                'Unexpected termination variable order')
        for image, labels in ((original, targets), (linked, symbols)):
            require(segment(image, 2)[1] == {1: (2, 0, 3, labels['__atexitcnt'])},
                    'Unexpected LibMain data relocation')
    return report


if __name__ == '__main__':
    from pathlib import Path
    import argparse
    import json
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Directory containing OREGON.DLL and OREGON.MAP')
    parser.add_argument('original', type=Path, help='Original 16-bit OREGONSP.DLL')
    args = parser.parse_args()
    result = runtime_report(args.original.read_bytes(), (args.directory/'OREGON.DLL').read_bytes(),
                            (args.directory/'OREGON.MAP').read_text())
    print(json.dumps(result, indent=2))
