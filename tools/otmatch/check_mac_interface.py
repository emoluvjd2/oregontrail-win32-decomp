"""Compare whole 68K SDK INTERFAC.LIB sections to Mac CD entry points.

Static library matches are candidates for symbol names. They neither add
rebuild credit nor supply a compiler identification for the game itself.
"""
import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
import struct

from check_mac_scopes import CD_SHA256, ROOT, inventory
from check_mac_comparison import mac_resources
from recover_rc import require

INTERFACE = 'dec4a15bc3a220ee54b9374bb4dcf70dec4333a5416fdafc945dc3f469de7bec'


def members(archive):
    """Scan the two linker indexes and short-name objects in this archive."""
    require(archive.startswith(b'!<arch>\n'), 'Missing archive header')
    offset = 8
    while offset < len(archive):
        h = archive[offset:offset+60]
        require(h[58:] == b'\x60\n', 'Truncated or malformed archive member')
        length = int(h[48:58])
        start = offset + 60
        end = start + length
        require(length > 0 and end <= len(archive), 'Invalid archive member length')
        key = h[:16].decode('ascii').strip().rstrip('/')
        if key:
            require(key.startswith('interfac.o'), 'Unexpected library member')
            yield key, archive[start:end]
        offset = end + (length & 1)
    require(offset == len(archive), 'Missing archive padding')


def section(obj):
    """Read one Motorola 68K COFF Main section and public symbols at offset zero."""
    machine, count, _, symbols, total, optional, _ = struct.unpack_from('<HHIIIHH', obj)
    require((machine, count, optional) == (0x268, 1, 0), 'Expected Macintosh 68K COFF')
    name, _, _, size, raw, _, _, relocs, _, flags = struct.unpack_from('<8sIIIIIIHHI', obj, 20)
    strings = symbols + 18*total
    require(name.rstrip(b'\0') == b'Main' and flags & 0x20
            and 60 <= raw <= raw + size <= symbols and strings <= len(obj), 'Bad code section')
    public = []
    i = 0
    while i < total:
        tag, value, index, _, storage, aux = struct.unpack_from('<8sIhHBB', obj, symbols + 18*i)
        i += 1 + aux
        require(i <= total, 'Invalid auxiliary symbol count')
        if (value, index, storage) != (0, 1, 2):
            continue
        if tag[:4] == bytes(4):
            name = strings + int.from_bytes(tag[4:], 'little')
            require(strings + 4 <= name < len(obj), 'Bad COFF string reference')
            tag = obj[name:obj.index(b'\0', name)]
        public.append(tag.rstrip(b'\0').decode('ascii'))
    return obj[raw:raw+size], relocs, public


def compare(fork, library):
    require(sha256(library).hexdigest() == INTERFACE, 'Wrong Microsoft 68K INTERFAC.LIB')
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong Mac CD fork')
    resources = mac_resources(fork)
    rows, _ = inventory(resources)
    main = resources['CODE', 1][1]
    entries = {r['start']: r for r in rows if (r['kind'], r['resource']) == ('CODE', 1)}
    by_code = defaultdict(list)
    seen = set()
    for key, data in members(library):
        require(key not in seen, 'Duplicate COFF member')
        seen.add(key)
        code, relocs, symbols = section(data)
        if not relocs and symbols:
            by_code[code].append((key, symbols))
    require(len(seen) == 845, 'Wrong member count')
    matches = []
    for code, candidates in by_code.items():
        lo = main.find(code)
        hi = lo + len(code)
        if lo not in entries or main.find(code, lo+1) != -1 or hi not in entries:
            continue
        if len(candidates) != 1 or len(candidates[0][1]) != 1:
            state = 'ambiguous'
        elif 'end' not in entries[lo]:
            state = 'unbounded'
        elif entries[lo]['end'] != hi:
            state = 'multiple'
        else:
            state = 'bounded'
        matches.append((lo, hi, state, candidates))
    counts = Counter(row[2] for row in matches)
    require(counts == {'bounded': 19, 'unbounded': 25, 'ambiguous': 1, 'multiple': 1},
            f'Changed interface inventory {counts}')
    bounded = {a: (b, c[0][1][0]) for a, b, s, c in matches if s == 'bounded'}
    require(bounded.get(0x486e) == (0x48ae, 'EQUALSTRING')
            and bounded.get(0x491a) == (0x4934, 'FSCLOSE')
            and bounded.get(0x5232) == (0x5278, 'GETINDSTRING')
            and sum(b-a for a, (b, name) in bounded.items()) == 814,
            'Unexpected SDK public addresses')
    for lo, hi, state, candidates in sorted(matches):
        labels = ', '.join(f'{key} {name}' for key, symbols in candidates for name in symbols)
        print(f'{lo:04x}..{hi:04x} {state:10} {labels}')
    print(counts)
    print('Unique bounded code bytes', sum(b-a for a, b, state, _ in matches if state == 'bounded'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path, help='MSVC40B MSDEV/MAC/M68K/LIB/INTERFAC.LIB')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    compare(args.fork.read_bytes(), args.library.read_bytes())
