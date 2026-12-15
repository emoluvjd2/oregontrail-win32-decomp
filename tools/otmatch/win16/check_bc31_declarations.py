"""Audit a DOS IDE declaration link against its control and the full Win16 CD EXE."""
import argparse
from collections import Counter
import json
from pathlib import Path

from build_bc31 import MODULES
from check_bc31_link import CD_EXE
from link_bc31_declarations import bind, record
from match_win16 import check, digest, omf_records


def inspect(before, after, module):
    """Allow only the BC3.1 declaration annotations to differ."""
    def read(data):
        ordinary = []
        counts = Counter()
        for kind, payload in omf_records(data):
            if kind == 0x88 and payload[:1] == b'\0' and payload[1] in (
                    0xe0, 0xe1, 0xe2, 0xe3, 0xe6, 0xec, 0xed):
                counts[payload[1]] += 1
            else:
                ordinary.append((kind, payload))
        return ordinary, counts

    old, old_counts = read(before)
    new, new_counts = read(after)
    check(old == new, f'{module} changed outside the Borland declarations')
    check(not new_counts-old_counts, f'{module} added declaration records')
    return len(old), old_counts-new_counts


def verify(root):
    control, abi = root/'link', root/'abi'
    report = json.loads((root/'comparison.json').read_text(encoding='utf-8'))
    changes = report['abi']['link']['name_bindings']['declarations']
    check(digest((control/'OREGON.EXE').read_bytes()) == report['ide']['sha256'],
          'Stale IDE control')
    for name in ('C0WL.OBJ', 'CWL.LIB', 'IMPORT.LIB', 'TLINK.EXE', 'RLINK.EXE',
                 'link.rsp', 'oregon.def', 'oregon.res', 'oregon.map'):
        check((control/name).read_bytes() == (abi/name).read_bytes(), f'Changed link input or map: {name}')

    checked = 0
    removed = Counter()
    changed = set()
    for module in MODULES:
        name = module + '.OBJ'
        raw = (root/'modules'/name).read_bytes()
        check(digest(raw) == report['objects'][module]['sha256'], f'Stale IDE object {name}')
        before, after = (control/name).read_bytes(), (abi/name).read_bytes()
        count, delta = inspect(before, after, name)
        checked += count
        removed.update(delta)
        if before != after:
            key = module.lower()
            changed.add(key)
            item = changes[key]
            check(item['before'] == digest(before) and item['after'] == digest(after),
                  f'Declaration input mismatch for {name}')
            groups = len(item['groups'])
            check(delta == {0xe2: groups, 0xe3: groups + (module == 'ANIMATE'), 0xed: groups},
                  f'Unexpected declaration count for {name}')
    check(changed == changes.keys() and len(changed) == 24 and
          removed == {0xe2: 29, 0xe3: 30, 0xed: 29}, 'Incomplete declaration audit')
    exe = (abi/'OREGON.EXE').read_bytes()
    check(digest(exe) == CD_EXE == report['abi']['sha256'] and len(exe) == report['abi']['size'],
          'Expected the complete Windows 3.1 CD image')
    return dict(unchanged_records=checked, changed_modules=len(changed),
                removed_records=sum(removed.values()), sha256=digest(exe), bytes=len(exe))


def self_test(root):
    """Mutate one property at a time, entirely in memory."""
    control, abi = root/'link', root/'abi'
    rejected = []

    def reject(label, fn, *args):
        try:
            fn(*args)
        except ValueError:
            rejected.append(label)
            return
        raise ValueError(f'Missed changed {label}')

    original = (control/'ANIMATE.OBJ').read_bytes()
    staged = (abi/'ANIMATE.OBJ').read_bytes()
    for label, kind in [('code', 0xa0), ('fixup', 0x9c), ('C name', 0x8c), ('line', 0x94)]:
        rows = list(omf_records(staged))
        pos = next(i for i, (k, v) in enumerate(rows) if k == kind)
        data = bytearray(rows[pos][1])
        data[-1] ^= 1
        rows[pos] = (kind, data)
        reject(label, inspect, original, b''.join(record(k, v) for k, v in rows), 'ANIMATE')

    for module, label, tag, old, new in (
        ('animate', 'SDK typedef', 0xe6, b'LPWORD', b'LPVOID'),
        ('animate', 'selector import', 0xe2, b'__AHINCR', b'__AHSHFT'),
        ('mciwrap', 'class alias', 0xe2, b'\x71\x04Main', b'\x71\x04Mail'),
        ('travel', 'group alias', 0xe2, b'\x71\x09CLandmark', b'\x71\x09CLandmarx'),
        ('rndevent', 'event ordering', 0xe6, b'lastevent', b'lastevenx'),
        ('oregon', 'wave type', 0xe3, b'tagMCI_WAVE_OPEN_PARMS', b'tagMCI_WAVE_PLAY_PARMS'),
    ):
        rows = list(omf_records((control/(module+'.obj')).read_bytes()))
        positions = [i for i, (k, v) in enumerate(rows) if k == 0x88 and v[1] == tag and old in v]
        check(len(positions) == 1, f'Unexpected mutation site for {label}')
        pos = positions[0]
        kind, data = rows[pos]
        rows[pos] = kind, data.replace(old, new, 1)
        reject(label, bind, b''.join(record(k, v) for k, v in rows), module)
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ide', type=Path)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    result = verify(args.ide)
    if args.self_test:
        result['rejected_changes'] = self_test(args.ide)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
