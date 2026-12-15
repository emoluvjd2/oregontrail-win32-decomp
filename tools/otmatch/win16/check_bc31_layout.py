"""Explain the remaining Win16 DOS IDE differences without writing any image data.

An extra class shifts every later index into three tables. Check the record
at the other end of each index, including repeated types and empty ranges.
The byte comparison is separate and always uses the original file offsets.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import struct

from check_bc31_link import CD_EXE

from check_bc31_types import (CLASS, ENUM, FIRST, METHOD, REFERENCES, STRUCT,
                              boundaries, check_recovered, compare_types, module_types,
                              type_indices, type_occurrences)
from dump_otwin16_debug import BorlandDebug
from match_win16 import ROOT, check, digest


def inventory(debug, rebuilt):
    """Keep anonymous groups and the implicit shift type out of the CD ordinals."""
    ordinary, owners = {}, []
    indices = set(type_indices(debug))
    limits = boundaries(debug)
    for unit, module in enumerate(debug.modules[1:], 1):
        name = debug.names[module[0]]
        ordinary[name], extra = module_types(debug, unit, indices, limits[unit-1],
                                            limits[unit], rebuilt=rebuilt)
        owners.extend(extra)
    return type_occurrences(debug, ordinary), owners


def corresponding_types(cd, linked):
    left, _ = inventory(cd, False)
    right, owners = inventory(linked, True)
    positions = {value: i for i, value in right.items()}
    check(len(positions) == len(right) and set(left.values()) == positions.keys(),
          'Different ordinary type inventories')
    types = {i: positions[identity] for i, identity in left.items()}
    classes = {cd.types[i][4]: linked.types[j][4] for i, j in types.items()
               if i >= FIRST and cd.types[i][0] == CLASS}
    extra = {linked.types[o['type_index']][4] for o in owners}
    # The CD classes themselves must still occur in their original order.
    check(sorted(classes) == list(range(1, len(cd.classes))) and
          [classes[i] for i in sorted(classes)] ==
          [j for j in range(1, len(linked.classes)) if j not in extra],
          'Changed order of original classes')

    # Three declarations can move. Even if their signatures still agree,
    # a different out-of-order type is a new discrepancy.
    path = next(t for n, t, *_ in cd.symbols[1:cd.public_count+1] if cd.names[n] == '_exe_path')
    allowed = {path: '_exe_path'}
    for i, identity in left.items():
        if i < FIRST:
            continue
        unit, (_, name, *_), _ = identity
        if (unit, name) in [('RNDEVENT', 'CurrentEvent'), ('OREGON', 'tagMCI_WAVE_OPEN_PARMS')]:
            allowed[i] = name
    check(len(allowed) == 3, 'Missing CD type order anchors')
    stable = [types[i] for i in sorted(types) if i not in allowed]
    check(stable == sorted(stable), 'Changed order outside the three known declarations')
    ordinals = {t: i for i, t in enumerate(sorted(types.values()))}
    moves = {name: ordinals[types[i]]-index for index, i in enumerate(sorted(types))
             if (name := allowed.get(i)) and ordinals[types[i]] != index}
    return types, classes, owners, moves


def continuation(row):
    return struct.unpack('<4H', struct.pack('<BHHBH', *row))


def member_range(debug, start):
    # The last enumerator has bit 7 set. Classes and structures have
    # a separate end marker which contributes five bytes of its own.
    end = start
    while end < len(debug.members):
        kind = debug.members[end][0]
        end += 1
        if kind in (0x80, 0xc0):
            return range(start, end)
    raise ValueError(f'Unterminated member list at {start}')


def compare_members(cd, linked, types, classes, owners, names):
    """Walk each aggregate once. Enumerators encode values instead of types."""
    members = {}
    for i, j in types.items():
        if i < FIRST:
            continue
        tag, _, _, _, a = cd.types[i]
        b = linked.types[j][4]
        if tag == CLASS:
            a, b = cd.classes[a][2], linked.classes[b][2]
        elif tag == ENUM:
            a, b = continuation(cd.types[i+1])[2], continuation(linked.types[j+1])[2]
        elif tag != STRUCT:
            continue
        for m, n in zip(member_range(cd, a), member_range(linked, b), strict=True):
            check(m not in members, f'Overlapping CD member at {m}')
            members[m] = n
            kind, name, target = cd.members[m]
            if kind not in (0x40, 0xc0):
                name = names[name]
            if tag != ENUM and kind not in (0x40, 0x60, 0xc0):
                target = types[target]
            check((kind, name, target) == linked.members[n], f'Changed member at {m}')

    # The type checker verifies each extra member's role and target.
    extra = []
    for owner in owners:
        index = linked.types[owner['type_index']][4]
        extra.extend(member_range(linked, linked.classes[index][2]))
    check(sorted(members) == list(range(1, len(cd.members))) and
          sorted([*members.values(), *extra]) == list(range(1, len(linked.members))),
          'Incomplete or overlapping member ranges')
    for i, j in classes.items():
        base, count, first, name, reserved, flags = cd.classes[i]
        check((base, count, members[first], names[name], reserved, flags) == linked.classes[j],
              f'Changed class record at {i}')
    # In OREGON the wave parameters can precede Main. No other
    # aggregate may change position relative to the other member lists.
    module = next(i for i, m in enumerate(cd.modules[1:], 1) if cd.names[m[0]] == 'OREGON')
    limits = boundaries(cd)
    wave = next(target for tag, n, _, _, target in cd.types[limits[module-1]:limits[module]]
                if tag == STRUCT and n < len(cd.names) and cd.names[n] == 'tagMCI_WAVE_OPEN_PARMS')
    block = member_range(cd, wave)
    stable = [members[i] for i in sorted(members) if i not in block]
    check(stable == sorted(stable), 'Changed order of original member lists')
    order = sorted(members, key=members.get)
    moved = sum(i != j for i, j in enumerate(order, 1))
    return members, Counter(linked.members[i][0] for i in extra), moved


def compare_slots(cd, linked, types, classes, members, names):
    """Check both physical slots for every method and enumeration."""
    for i, j in types.items():
        if i < FIRST:
            continue
        tag, n, size, flags, target = cd.types[i]
        if tag in REFERENCES or tag == METHOD:
            target = types[target]
        elif tag == CLASS:
            target = classes[target]
        elif tag == STRUCT:
            target = members[target]
        check((tag, names[n], size, flags, target) == linked.types[j],
              f'Changed type record at {i}')
        if tag in (METHOD, ENUM):
            a, b, c, d = continuation(cd.types[i+1])
            if tag == METHOD:
                a = types[a]
            else:
                c = members[c]
            check((a, b, c, d) == continuation(linked.types[j+1]),
                  f'Changed type continuation at {i+1}')


def compare_ranges(cd, linked, classes, owners):
    """A zero-sized class range still has a start, including in empty scopes."""
    check([(classes[parent],) for parent, in cd.parents[1:]] == linked.parents[1:],
          'Changed base class index')
    extra = Counter()
    for owner in owners:
        cls = linked.types[owner['type_index']][4]
        for i, (_, _, start, length) in enumerate(linked.module_classes[1:], 1):
            if start <= cls < start+length:
                extra[i] += 1
                break
    shift = 0
    for unit, (a, b, first, count) in enumerate(cd.module_classes[1:], 1):
        check(linked.module_classes[unit] == (a, b, first+shift, count+extra[unit]),
              f'Changed module class range at {unit}')
        start, size = cd.units[unit][4:6]
        for index in range(start, start+size):
            pos, length = cd.scope_classes[index]
            check(linked.scope_classes[index] == (pos+shift, length),
                  f'Changed scope class range at {index}')
        shift += extra[unit]


def compare_symbols(cd, linked, types, names):
    """Publics and locals are ordered. Match file symbols by name in their own module."""
    check(len(cd.symbols) == len(linked.symbols), 'Changed symbol count')
    indexes = {i: i for i in range(1, len(cd.symbols))}
    for module, _, start, count, *_ in cd.modules[1:]:
        block = range(start, start+count)
        by_name = {linked.symbols[j][0]: j for j in block}
        check(len(by_name) == count, 'Ambiguous file symbols')
        stable = []
        for i in block:
            n = cd.symbols[i][0]
            j = by_name.get(names[n])
            check(j is not None, f'Missing file symbol at {i}')
            indexes[i] = j
            if cd.names[module] != 'RNDEVENT' or cd.names[n] not in ('firstevent', 'lastevent'):
                stable.append(j)
        check(stable == sorted(stable), 'Unexpected file symbol movement')

    changes = []
    for i, j in indexes.items():
        name, target, *rest = cd.symbols[i]
        n, t, *other = linked.symbols[j]
        check(n == names[name] and rest == other, f'Changed symbol at {i}')
        if types[target] != t:
            check(cd.names[name] == '__AHSHIFT' and linked.types[t] == (0x23, 0, 0, 5, 4)
                  and t not in types.values(), f'Changed type assignment at {i}')
            changes.append(dict(name=cd.names[name], cd_type=target,
                                corresponding_type=types[target], linked_type=t))
    check(sorted((indexes[i], source, line) for i, source, line in cd.browser[1:]) ==
          linked.browser[1:], 'Changed definition references')
    return changes, sum(i != j for i, j in indexes.items())


def compare_layout(reference, image):
    cd = BorlandDebug(reference)
    linked = BorlandDebug(image, command_link=True, browser_link=True)
    check(cd.start == linked.start and reference[:cd.start] == image[:linked.start],
          'Changed program before NB02')
    # These tables do not refer to any of the displaced or added records.
    fixed = ('directory', 'modules', 'sources', 'lines', 'scopes', 'units', 'groups',
             'coverage_index', 'coverage_offsets', 'module_padding')
    for key in fixed:
        a, b = cd.spans[key]
        c, d = linked.spans[key]
        check(reference[a:b] == image[c:d], f'Changed NB02 table {key}')
    # The reader already validates the trailer and uses these four header
    # fields to bound the tables. Everything else in the header must match.
    start, end = cd.spans['header']
    counts = {*range(10, 14), 48, 49, *range(62, 66)}
    check(all(reference[i] == image[i] for i in range(start, end) if i-start not in counts),
          'Changed fixed debug header field')
    names = {i: i for i in range(len(cd.names))}
    check(len(linked.names) == len(cd.names), 'Changed IDE name count')
    for i, name in enumerate(cd.names):
        if linked.names[i] != name:
            check(name in ('firstevent', 'lastevent', 'scenesperevent') and
                  linked.names.count(name) == 1, f'Unexpected name at {i}')
            names[i] = linked.names.index(name)
    check(len(set(names.values())) == len(names), 'Nonunique name correspondence')
    check_recovered(compare_types(cd, linked), file_globals=True)
    types, classes, owners, moves = corresponding_types(cd, linked)
    members, kinds, moved_members = compare_members(cd, linked, types, classes, owners, names)
    compare_slots(cd, linked, types, classes, members, names)
    compare_ranges(cd, linked, classes, owners)
    changes, moved = compare_symbols(cd, linked, types, names)
    check(len(linked.types)-len(cd.types) == len(owners)+len(changes),
          'Unaccounted type slots')
    extra = dict(classes=11*len(owners), class_types=8*len(owners),
                 statics=5*kinds[0x60], typedefs=5*kinds[0x71],
                 terminators=5*kinds[0xc0], helper_types=8*len(changes))
    check(sum(extra.values()) == len(image)-len(reference), 'Unaccounted debug length')

    # Keep the true byte metric visible. A corresponding record further
    # down the file is never credited as a match at the original offset.
    differences = {}
    for key, (a, b) in cd.spans.items():
        differences[key] = sum(x != y for x, y in zip(reference[a:b], image[a:b], strict=True))
    differences['past_eof'] = len(image)-len(reference)
    return dict(original_sha256=cd.sha256, image_sha256=linked.sha256,
                ordinary_type_displacements=moves, moved_members=moved_members,
                extra_bytes=extra, differences_by_original_span=differences,
                differing_positions=sum(differences.values()), changed_symbol_types=changes,
                moved_symbols=moved, moved_names=sum(i != j for i, j in names.items()),
                original_classes=len(classes), original_members=len(members),
                original_type_slots=len(cd.types)-1, original_symbols=len(cd.symbols)-1)


def self_test(reference, image):
    """Test differences hidden by a valid count or an unchanged type signature."""
    linked = BorlandDebug(image, command_link=True, browser_link=True)

    def reject(table, offset, reason):
        start, end = linked.spans[table]
        check(0 <= offset < end-start, 'Invalid control position')
        changed = bytearray(image)
        changed[start+offset] ^= 1
        try:
            compare_layout(reference, bytes(changed))
        except ValueError as exc:
            check(str(exc).startswith(reason), f'Unexpected diagnostic for {table}: {exc}')
        else:
            raise ValueError(f'Accepted changed {table} record')

    reject('header', 0x14, 'Changed fixed debug header')
    reject('coverage_offsets', 0, 'Changed NB02 table')
    # Move the start of an empty range by one within its module.
    scope = next(i for i, (pos, size) in enumerate(linked.scope_classes[1:])
                 if not size and not (pos & 1))
    reject('scope_classes', 4*scope, 'Changed scope class range')
    reject('module_classes', 0, 'Changed module class range')
    reject('browser', 4, 'Changed definition references')
    reject('symbols', 8, 'Changed symbol at')
    reject('classes', 8, 'Changed class record')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path, help='DOS IDE link with file-scope globals')
    parser.add_argument('--original', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.report and args.report.suffix.lower() != '.json':
        parser.error('Expected JSON output path')
    reference = args.original.read_bytes()
    image = args.image.read_bytes()
    check(digest(reference) == CD_EXE, 'Unexpected Win16 CD EXE')
    check(digest(image) != CD_EXE, 'Use compiler-generated symbols before archival packaging')
    report = compare_layout(reference, image)
    if args.self_test:
        self_test(reference, image)
        print('IDE layout controls passed.')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+'\n', encoding='utf-8')
    print(f"Compared {report['original_symbols']:,} symbols, {report['original_members']:,} "
          f"members and {report['original_type_slots']:,} type slots.")
    print(f"{report['differing_positions']:,} differing positions, including "
          f"{sum(report['extra_bytes'].values()):,} additional bytes.")


if __name__ == '__main__':
    main()
