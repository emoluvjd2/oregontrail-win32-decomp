"""Cross-check the Win16 Main symbols against a CD-order VC4 EXE and its map."""

import argparse
from collections import Counter
from pathlib import Path
import re
from struct import iter_unpack, unpack_from

from check_change_dialogs import Image, Original, check, dword, word
from verify_cd_images import IMAGES, ROOT
from win16.dump_otwin16_debug import BorlandDebug


FIRST = 0x4390a8
LOOP = 0x402ed0


def field_names(path):
    debug = BorlandDebug(path.read_bytes())
    check(debug.sha256 == IMAGES['win31_exe'][1], 'Wrong Win16 OREGON.EXE revision')
    loop, = [fn for fn in debug.functions() if fn['address'] == '34:0c7a']
    check(loop['module'] == 'OREGON' and loop['symbol']['name'] == '@Main@MessageLoop$qv',
          'Missing OREGON.CPP message loop')
    symbols = [debug.symbol(i) for i in range(1, debug.public_count + 1)]
    members = [s for s in symbols if s['segment'] == 35 and s['name'].startswith('@Main@')]
    names = []
    offset = 0x1c28
    for member in sorted(members, key=lambda s: s['value']):
        check(member['value'] == offset, 'Noncontiguous Win16 Main fields')
        offset += debug.types[member['type_id']][2]
        names.append(member['name'][6:])
    check(len(set(names)) == len(names) == 24 and offset == 0x1c5c, 'Wrong Win16 Main layout')
    # Only the Win95 version keeps a separate pointer to the full Help path.
    names.insert(names.index('cdROMversion'), 'helpFilePath')
    return {name: FIRST + 4*i for i, name in enumerate(names)}


def map_addresses(text):
    result = {}
    for name, address in re.findall(
            r'^\s+\w+:\w+\s+\?(\w+)@Main@@\S+\s+([0-9a-fA-F]{8})\s', text, re.M):
        check(name not in result, f'Duplicate Main::{name}')
        result[name] = int(address, 16)
    return result


def code_references(image, slots):
    """Read each PE HIGHLOW relocation from CD code to one of the given addresses."""
    check(image.base == 0x400000 and image.sections[0][:2] == (0x401000, 0x35e00),
          'Expected the CD code layout')
    rva, size = unpack_from('<II', image.data, image.optional + 136)
    table = image.read(image.base + rva, size)
    pos = 0
    references = {}
    while pos < size:
        page, length = unpack_from('<II', table, pos)
        check(length >= 8 and length % 2 == 0 and pos + length <= size, 'Bad relocation block')
        for entry, in iter_unpack('<H', table[pos+8:pos+length]):
            site = image.base + page + (entry & 0xfff)
            if not entry >> 12 or not 0x401000 <= site < 0x436e00:
                continue
            check(entry >> 12 == 3, f'Unexpected relocation at {site:#x}')
            target = dword(image.read(site, 4), 0)
            if target in slots:
                check(site not in references, f'Duplicate reference at {site:#x}')
                references[site] = target
        pos += length
    return references


def verify(original, candidate, fields, symbols):
    for name, va in {**fields, 'MessageLoop': LOOP}.items():
        check(symbols.get(name) == va, f'Wrong or missing Main::{name} at {va:#x}')
    check(candidate.read(FIRST, 100) == original.read(FIRST, 100), 'Different Main initializers')
    check(candidate.read(LOOP, 233) == original.read(LOOP, 233), 'Different Main::MessageLoop')
    slots = set(fields.values())
    expected = code_references(original, slots)
    check(len(expected) == 1269 and set(expected.values()) == slots, 'Incomplete CD reference set')
    actual = code_references(candidate, slots)
    for site in sorted(expected.keys() | actual.keys()):
        check(actual.get(site) == expected.get(site), f'Wrong Main reference at {site:#x}')
    return Counter(actual.values())


def verify_strings(original, candidate):
    """Check class, profile, startup and general-store data following Main."""
    data = range(0x439110, 0x4395b4)
    check(candidate.read(data.start, len(data)) == original.read(data.start, len(data)),
          'Wrong initialization data following Main')
    expected = code_references(original, data)
    actual = code_references(candidate, data)
    counts = Counter(expected.values())
    check(len(expected) == 175 and counts[0x439570] == 13 and counts[0x4395ac] == 24,
          'Incomplete CD startup, store or empty-string references')
    for site in sorted(expected.keys() | actual.keys()):
        check(actual.get(site) == expected.get(site), f'Wrong startup reference at {site:#x}')
    print(f'{len(data)} startup bytes and {len(actual)} startup code references match.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Product cd-order directory')
    parser.add_argument('--cd', type=Path, default=ROOT/'Sample/Oregon Trail CD')
    args = parser.parse_args()
    exe = args.directory/'OREGON.cd.exe'
    reference = args.cd/IMAGES['win95_exe'][0]
    check(not exe.samefile(reference), 'Use a separately linked executable')
    fields = field_names(args.cd/IMAGES['win31_exe'][0])
    symbols = map_addresses((args.directory/'OREGON.map').read_text('latin1'))
    original, candidate = Original(reference), Image(exe)
    counts = verify(original, candidate, fields, symbols)
    verify_strings(original, candidate)
    for name, address in fields.items():
        print(f'{address:#08x}  Main::{name:<18} {counts[address]:3} references')
    print(f'{sum(counts.values())} references, 100 initializer bytes and 233 loop bytes match.')


if __name__ == '__main__':
    main()
