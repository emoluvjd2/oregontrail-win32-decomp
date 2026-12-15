"""Check the second TLINK link against the ordinary link and the CD independently."""

import argparse
from collections import Counter
import json
from pathlib import Path

from check_bc31_link import CD_EXE, check_recovered_debug, compare
from dump_otwin16_debug import BorlandDebug
from link_bc31_names import bindings, validate, verify_object
from link_exe import MODULES
from package_bc31_symbols import NE_SIZE
from match_win16 import ROOT, check, digest, omf_records


def inputs(root, names):
    counts = Counter()
    objects = {}
    for module in MODULES:
        path = module.lower() + '.obj'
        left, right = root/'link'/path, root/'names'/path
        check(not left.samefile(right), f'Shared linker input {module}')
        before, after = left.read_bytes(), right.read_bytes()
        counts.update(verify_object(before, after, names))
        if before != after:
            objects[module.lower()] = dict(before=digest(before), after=digest(after))
    for path in ('C0WL.OBJ', 'IMPORT.LIB', 'CWL.LIB', 'link.rsp', 'oregon.def', 'oregon.res'):
        check((root/'link'/path).read_bytes() == (root/'names'/path).read_bytes(),
              f'Changed linker input {path}')
    return dict(names=names, objects=objects, counts=validate(counts, names))


def verify_spelling(before, after, names):
    """The string pool and its two size fields are the only permitted changes."""
    old, new = (BorlandDebug(data, command_link=True, browser_link=True)
                for data in (before, after))
    # The reader checks both stored lengths and the trailer signature.
    # Compare every byte through the last fixed table, except the four
    # bytes holding the size of the string pool.
    length = old.spans['header'][0] + 4
    start = old.spans['names'][0]
    check(new.start == old.start and new.spans['names'][0] == start and
          before[:length] == after[:length] and before[length+4:start] == after[length+4:start],
          'Changed program or fixed debug table')
    check([names.get(n, n) for n in old.names] == new.names, 'Changed unrelated name or name order')
    check(Counter(old.names[s[0]] for s in old.symbols[1:old.public_count+1]) >= Counter(names.keys()),
          'Missing original C++ public')
    # Each class member keeps its original nonzero public index. Changing
    # only OMF PUBDEF and EXTDEF leaves a dangling debugger reference.
    refs = Counter()
    for kind, name, public in new.members[1:]:
        if kind == 0x60 and new.names[name] in names.values():
            check(0 < public <= new.public_count and new.symbols[public][0] == name,
                  'Unbound C data reference')
            refs[new.names[name]] += 1
    return refs


def verify_link(root, original, info, *, browser=None):
    names = bindings()
    check(inputs(root, names) == info, 'Changed linkage counts or object digests')
    before = (root/'link/OREGON.EXE').read_bytes()
    after = (root/'names/OREGON.EXE').read_bytes()
    references = verify_spelling(before, after, names)
    expected = Counter({names[k]: n for k, n in info['counts']['static'].items()})
    check(references == expected, 'Missing static member reference')
    report = compare(original, after, browser=browser or root/'modules')
    check_recovered_debug(report, cd_names=True)
    check(report['same_address_and_bytes'] == 545, 'Different code in the C name link')
    check(after[:NE_SIZE] == original[:NE_SIZE], 'C name link differs before NB02')
    return report


def self_test(root):
    """Exercise the checks on in-memory copies. No modified inputs are linked."""
    names = bindings()
    rejected = 0

    def reject(fn, *args):
        nonlocal rejected
        try:
            fn(*args)
        except ValueError:
            rejected += 1
            return
        raise ValueError('Accepted corrupt link input or output')

    # Change one field per record kind and provide a valid OMF checksum.
    left = (root/'link/usergame.obj').read_bytes()
    right = (root/'names/usergame.obj').read_bytes()
    verify_object(left, right, names)
    seen = set()
    offset = 0
    for kind, data in omf_records(right):
        end = offset + 4 + len(data)
        if kind in (0x90, 0x8c, 0x88):
            at = data.find(b'_usergame' if kind != 0x8c else b'_landmark')
            if kind == 0x88 and not data.startswith(b'\x00\xe2\x60'):
                at = -1
        else:
            at = len(data)-1 if kind in (0xa0, 0x9c) else -1
        if at >= 0 and kind not in seen:
            changed = bytearray(right)
            changed[offset+3+at] ^= 1
            changed[end-1] = -sum(changed[offset:end-1]) & 255
            reject(verify_object, left, bytes(changed), names)
            seen.add(kind)
        offset = end
    check(len(seen) == 5, 'Missing OMF mutation case')
    raw = (root/'link/OREGON.EXE').read_bytes()
    linked = (root/'names/OREGON.EXE').read_bytes()
    debug = BorlandDebug(linked, command_link=True, browser_link=True)
    for i in (debug.spans['names'][0], debug.spans['lines'][0], debug.spans['members'][0],
              debug.start - 1):
        altered = bytearray(linked)
        altered[i] ^= 1
        reject(verify_spelling, raw, bytes(altered), names)
    reject(verify_spelling, raw, raw, names)

    # Keep the total intact while adding an unused declaration and dropping a required one.
    counts = Counter({(role, member): n for role, rows in inputs(root, names)['counts'].items()
                      for member, n in rows.items()})
    counts['static', '@Playback@midi_available'] += 1
    counts['static', '@PlaybackStatus@mci_playing'] -= 1
    reject(validate, counts, names)
    print(f'Rejected {rejected} altered objects, images or incorrect name sets.')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('build', type=Path, help='Completed --cd-link --browser --cd-names build')
    cli.add_argument('--original', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    cli.add_argument('--self-test', action='store_true')
    args = cli.parse_args()
    root = args.build
    manifest = json.loads((root/'build.json').read_text())
    cd = args.original.read_bytes()
    check(digest(cd) == manifest['original_sha256'] == CD_EXE, 'Unexpected reference image')
    for folder, record in (('link', manifest), ('names', manifest['names'])):
        check(digest((root/folder/'OREGON.EXE').read_bytes()) == record['image']['sha256'],
              f'Stale image in {folder}')
    info = manifest['names']['link']['name_bindings']
    result = verify_link(root, cd, info)
    saved = json.loads((root/'names.json').read_text())
    check(json.loads(json.dumps(result)) == saved and
          saved['public_symbols'] == manifest['names']['public_symbols'],
          'Stale C name report')
    print('All 1,009 public names and 545 bodies match. Only the string pool and lengths changed.')
    if args.self_test:
        self_test(root)


if __name__ == '__main__':
    main()
