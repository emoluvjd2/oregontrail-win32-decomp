"""Compare Borland type declarations in a Windows 3.1 executable with the CD.

Use --period for direct compiler output, counting all added declarations
and checking which occurrence of each type the debugger uses.
The historical grouped builds check reconstructed owners separately.
Use check_bc31_link.py to verify code, members and debug records.
"""
import argparse
from collections import Counter
from copy import copy
import json
from pathlib import Path
import struct

from check_bc31_link import CD_EXE, OWNER_TYPEDEFS, lcs_length, owner_typedef
from dump_otwin16_debug import BorlandDebug
from match_win16 import MEMBER_NAMES, MEMBER_PUBLICS, ROOT, check, digest, omf_records


# Entries 1-23 are common to the whole image. The first type in each
# compiler object has index 24 before TLINK joins the module tables.
FIRST = 24
POINTER, STRUCT, ENUM, METHOD, CLASS = 0x16, 0x1e, 0x22, 0x2d, 0x2e
REFERENCES = {0x15, POINTER, 0x1a, 0x23, 0x35}  # Pointers, arrays, functions and references.
OWNERS = {name.split('@')[1] for name in MEMBER_PUBLICS}
# The globals link uses an unnamed class for each group of declarations.
# Infer its group from the linked public names independently of the build.
# The group labels are also the names Borland used in earlier builds.
NESTED_MEMBERS = {
    f'@{owner}@Data': [c for key, c in MEMBER_PUBLICS.items() if key.split('@')[1] == owner]
    for owner in OWNERS
}
NESTED_MEMBERS.update({
    '@Kernel@Data': ['__AHINCR'],
    '@Journey@Data': ['_usergame', '_landmark'],
    '@RouteEvents@Data': ['_currentevent', '_usergame', '_landmark', '_grave'],
    '@Party@Data': ['_usermessage', '_usergame'],
    '@Burial@Data': ['_grave', '_usergame'],
    '@SaveGame@Data': ['_usergame', '_landmark', '_hLogBuf', '_hLogWnd', '_hLogEntries'],
    '@Raft@Data': ['_usergame', '_mci_playing'],
    '@Trail@Data': ['_usermessage', '_usergame', '_landmark'],
    '@Shop@Data': ['_basecosts', '_usermessage', '_usergame', '_landmark'],
    '@TravelUI@Data': ['_crossinganimation', '_midi_open', '_midi_playing', '_mci_playing',
                       '_video_256'],
    '@Wagon@Data': ['_usergame', '_landmark', '_currentevent', '_video_256'],
    '@Daily@Data': ['_usermessage', '_landmark', '_firstevent', '_lastevent'],
})
NESTED_MEMBERS.update({group: rule[-1] for group, rule in OWNER_TYPEDEFS.items()})
OWNER_TYPES = OWNERS.union(NESTED_MEMBERS, {''})


def type_indices(debug):
    """Skip the continuation slot of each method and enum."""
    i = FIRST
    while i < len(debug.types):
        tag = debug.types[i][0]
        check(tag in REFERENCES or tag in (METHOD, ENUM, STRUCT, CLASS),
              f'Unexpected type tag {tag:#x} at {i}')
        yield i
        i += 2 if tag in (METHOD, ENUM) else 1
    check(i == len(debug.types), 'Incomplete last type')


def boundaries(debug):
    """Locate each compilation unit by its earliest file or local type."""
    starts = []
    for module, unit in zip(debug.modules[1:], debug.units[1:], strict=True):
        first, count = unit[4:6]
        blocks = [module[2:4]]
        blocks.extend(scope[:2] for scope in debug.scopes[first:first+count])
        start = min(t for pos, size in blocks
                    for _, t, *_ in debug.symbols[pos:pos+size] if t >= FIRST)
        # The compiler may emit a pointer to a class immediately before
        # the first named class. Include both in the same module.
        if start > FIRST and debug.types[start-1][0] == POINTER and debug.types[start-1][4] == start:
            start -= 1
        starts.append(start)
    starts.append(len(debug.types))
    check(starts[0] == FIRST and starts == sorted(set(starts)), 'Invalid type block boundaries')
    return starts


def global_owner(debug, index, name):
    """Verify the storage declarations before counting a class outside the CD sequence."""
    _, type_name, size, flags, cls = debug.types[index]
    _, bases, first, class_name, reserved, form = debug.classes[cls]
    label = name or f'unnamed class at {index}'
    if not name:
        check(type_name == class_name == 0, f'Invalid name index in {label}')
    check((size, flags, bases, reserved, form) == (1, 0, 0, 0, 13), f'Unexpected owner {label}')
    declarations = []
    for pos in range(first, len(debug.members)):
        kind, n, public = debug.members[pos]
        if kind == 0xc0:
            check(n == size and not public, f'Bad class terminator in {label}')
            break
        if kind == 0x71 and not name:
            check(0 < n < len(debug.names), f'Invalid typedef name in {label}')
            continue
        check(kind == 0x60 and 0 < n < len(debug.names), f'Invalid static member in {label}')
        spelling = debug.names[n]
        check(public <= debug.public_count and
              (not public or debug.names[debug.symbols[public][0]] == spelling),
              f'Wrong static symbol in {label}')
        declarations.append(dict(name=spelling, public=public))
    else:
        raise ValueError(f'Unterminated owner {label}')
    result = dict(name=name, type_index=index, statics=declarations)
    # Only the ordinary and C-name links use a direct owner. The nested
    # classes must refer to the file-scope definitions by their C names.
    if not name or name in NESTED_MEMBERS:
        check(all(row['public'] for row in declarations), f'Unbound static member in {label}')
        actual = Counter(row['name'] for row in declarations)
        matches = [group for group, fields in NESTED_MEMBERS.items() if Counter(fields) == actual]
        check(len(matches) == 1 and (not name or name == matches[0]),
              f'Unexpected static member list in {label}')
        if not name:
            # Keep the actual empty name separate from our inferred label.
            result['group'] = matches[0]
            alias = owner_typedef(debug, cls, debug.members[first:pos])
            if alias:
                result['typedef'] = alias
    else:
        actual = [MEMBER_NAMES.get(row['name'], row['name']) for row in declarations]
        expected = [s for s in MEMBER_PUBLICS if s.split('@')[1] == name]
        check(Counter(actual) == Counter(expected), f'Unexpected static member list in {label}')
    return result


def module_types(debug, unit, indices, low, high, *, rebuilt, period=False):
    """Resolve table references while retaining each original occurrence."""
    first, count = debug.module_classes[unit][2:]
    classes = set()
    active = set()
    cache = {}

    def signature(i):
        if i < FIRST:
            return ('builtin', i)
        if i in cache:
            return cache[i]
        check(i in indices and low <= i < high, f'Type {i} outside module {unit}')
        check(i not in active, f'Cyclic type reference at {i}')
        active.add(i)
        tag, n, size, flags, target = debug.types[i]
        check(n < len(debug.names), f'Invalid type name at {i}')
        name = debug.names[n] if n else ''
        result = (tag, name, size, flags)
        if tag in (METHOD, ENUM):
            continuation = struct.pack('<BHHBH', *debug.types[i+1])
        if tag in REFERENCES or tag == METHOD:
            result += (signature(target),)
            if tag == METHOD:
                owner, attributes, public, bits = struct.unpack('<4H', continuation)
                check(owner in indices and debug.types[owner][0] == CLASS and
                      public <= debug.public_count, f'Invalid method continuation at {i}')
                if period and public:
                    # An extra import can move the whole public table. Use
                    # the actual target name here. The separate method check
                    # compares the stored index, including every such move.
                    public = debug.names[debug.symbols[public][0]]
                result += (signature(owner), attributes, public, bits)
        elif tag == CLASS:
            check(first <= target < first+count and n == debug.classes[target][3],
                  f'Invalid class reference at {i}')
            check(target not in classes, f'Duplicate class reference at {i}')
            classes.add(target)
        elif tag == STRUCT:
            fields = debug.aggregate(i, target, n)['fields']
            result += (tuple((f['name'], signature(f['type_id'])) for f in fields),)
        elif tag == ENUM:
            info = debug.enum_info(i)
            lower, upper, _, tail = struct.unpack('<hhHH', continuation)
            result += (target, lower, upper, tail,
                       tuple((v['name'], v['value']) for v in info['values']))
        active.remove(i)
        cache[i] = result
        return result

    ordinary, owners = [], []
    check(low in indices, f'Invalid first type in module {unit}')
    for i in range(low, high):
        if i not in indices:
            continue
        key = signature(i)
        if not period and key[0] == CLASS and key[1] in OWNER_TYPES:
            check(rebuilt, f'Unexpected reconstructed owner on CD at {i}')
            owners.append(global_owner(debug, i, key[1]))
        else:
            ordinary.append((i, key))
    check(classes == set(range(first, first+count)), f'Unaccounted classes in module {unit}')
    return ordinary, owners


def difference(old, new):
    a = [key for _, key in old]
    b = [key for _, key in new]
    same = sum(x == y for x, y in zip(a, b))
    first = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
    left, right = Counter(a), Counter(b)
    missing, added = left - right, right - left
    common = lcs_length(a, b)

    def extras(counter):
        return [dict(signature=sig, count=n) for sig, n in counter.items()]

    def mismatch(rows):
        if first < len(rows):
            index, key = rows[first]
            return dict(type_index=index, signature=key)
        return None

    return dict(original=len(a), rebuilt=len(b), same_position=same, lcs=common,
                missing=missing.total(), extra=added.total(),
                displaced=len(a)-missing.total()-common,
                first_original=mismatch(old), first_rebuilt=mismatch(new),
                missing_types=extras(missing), extra_types=extras(added))


def period_types(cd, linked):
    """Compare all per-module type records, including added storage classes.

    Count repeated signatures separately. An enum or method and its
    continuation form one declaration. Class members, stored indexes
    and raw bytes are compared independently by check_bc31_link.
    """
    def inventory(debug):
        indices = set(type_indices(debug))
        edges = boundaries(debug)
        for unit, module in enumerate(debug.modules[1:], 1):
            types, _ = module_types(debug, unit, indices, edges[unit-1], edges[unit],
                                    rebuilt=False, period=True)
            yield debug.names[module[0]], types

    original, rebuilt = {}, {}
    rows = {}
    totals = Counter()
    for (name, old), (other, new) in zip(inventory(cd), inventory(linked), strict=True):
        check(name == other and name not in rows, 'Unexpected module order in type table')
        original[name], rebuilt[name] = old, new
        rows[name] = row = difference(old, new)
        totals.update({key: value for key, value in row.items() if isinstance(value, int)})
    old = type_occurrences(cd, original, period=True)
    new = type_occurrences(linked, rebuilt, period=True)
    return dict(shared_slots=FIRST-1, shared_identical=cd.types[:FIRST] == linked.types[:FIRST],
                symbol_types=symbol_assignments(cd, linked, old, new, period=True),
                member_types=member_assignments(cd, linked, old, new),
                type_references=type_references(cd, linked, old, new),
                totals=dict(totals), modules=rows)


def type_occurrences(debug, declarations, *, period=False):
    """Identify each type by its module, signature and order among identical signatures."""
    # Only the historical grouped comparison skips a compiler helper.
    helper = None
    if not period:
        helper = next((t for n, t, *_ in debug.symbols[1:debug.public_count+1]
                       if debug.names[n] == '__AHSHIFT'), None)
    types = {i: ('builtin', i) for i in range(FIRST)}
    seen = Counter()
    for module, entries in declarations.items():
        for index, signature in entries:
            if module == 'ANIMATE' and index == helper and signature == AHSHIFT:
                continue
            key = (module, signature)
            seen[key] += 1
            types[index] = (*key, seen[key])
    return types


def symbol_assignments(cd, rebuilt, old, new, *, period=False):
    """Compare which occurrence of each repeated type belongs to each symbol."""
    def symbols(debug):
        # Compare exact names so an extra import cannot shift every later
        # public out of the comparison. The link check also tests order.
        records = {}
        for i in range(1, debug.public_count+1):
            key = ('public', debug.names[debug.symbols[i][0]] if period else i)
            check(key not in records, f'Duplicate public symbol {key}')
            records[key] = i
        for scope, (start, count, *_) in enumerate(debug.scopes[1:], 1):
            for offset in range(count):
                key = ('scope', scope, offset)
                if period:
                    key += (debug.names[debug.symbols[start+offset][0]],)
                records[key] = start + offset
        for name, _, start, count, *_ in debug.modules[1:]:
            for i in range(start, start+count):
                key = ('file', debug.names[name], debug.names[debug.symbols[i][0]])
                check(key not in records, f'Duplicate file symbol {key}')
                records[key] = i
        if period:
            check(len(records) == len(debug.symbols)-1 and
                  set(records.values()) == set(range(1, len(debug.symbols))),
                  'Symbol ranges overlap or omit entries')
        return records

    before, after = symbols(cd), symbols(rebuilt)
    changes = []
    for key, i in before.items():
        n, t = cd.symbols[i][:2]
        other = rebuilt.symbols[after[key]][1] if key in after else None
        if old[t] != new.get(other):
            changes.append(dict(symbol=key, name=cd.names[n], original=t, rebuilt=other))
    return dict(original=len(before), rebuilt=len(after), matching=len(before)-len(changes),
                changes=changes)


def member_assignments(cd, rebuilt, old, new):
    """Check the exact type occurrence used by each field, method and bound static."""
    def targets(debug, types):
        records = {}
        for index, identity in types.items():
            if index < FIRST:
                continue
            module, signature, occurrence = identity
            tag, owner = signature[:2]
            if tag not in (CLASS, STRUCT):
                continue
            first = debug.types[index][4]
            if tag == CLASS:
                first = debug.classes[first][2]
            for pos in range(first, len(debug.members)):
                kind, n, t = debug.members[pos]
                if kind == 0xc0:
                    break
                # Layout markers and statics without a linked definition
                # have no type reference. The link check covers their values.
                if kind == 0x40 or (kind == 0x60 and not t):
                    continue
                if kind == 0x60:
                    check(t <= debug.public_count, f'Invalid static public in {owner}')
                    t = debug.symbols[t][1]
                    role = 'static'
                elif kind == 0:
                    role = 'field' if tag == CLASS else 'struct_field'
                else:
                    check(kind in (0x48, 0x49, 0x4a, 0x4c), f'Invalid member in {owner}')
                    role = 'method'
                key = (module, owner, occurrence, pos-first, role, debug.names[n])
                check(key not in records, f'Duplicate member {key}')
                records[key] = t
        return records

    before, after = targets(cd, old), targets(rebuilt, new)
    counts = Counter()
    changes = []
    for key, t in before.items():
        module, owner, occurrence, offset, role, name = key
        counts[role] += 1
        other = after.get(key)
        if old[t] != new.get(other):
            changes.append(dict(module=module, owner=owner, occurrence=occurrence, offset=offset,
                                role=role, name=name, original=t, rebuilt=other))
    return dict(original=len(before), rebuilt=len(after), matching=len(before)-len(changes),
                by_kind=dict(counts), changes=changes)


def type_references(cd, rebuilt, old, new):
    """Follow type links even when two targets have the same signature."""
    def targets(debug, types):
        records = {}
        for index, identity in types.items():
            if index < FIRST:
                continue
            tag, _, _, _, target = debug.types[index]
            if tag in REFERENCES or tag == METHOD:
                records[identity, 'target'] = (index, target)
            if tag == METHOD:
                continuation = struct.pack('<BHHBH', *debug.types[index+1])
                owner, = struct.unpack_from('<H', continuation)
                records[identity, 'owner'] = (index, owner)
        return records

    before, after = targets(cd, old), targets(rebuilt, new)
    counts = Counter()
    changes = []
    for (identity, role), (index, target) in before.items():
        counts[role] += 1
        other, dest = after.get((identity, role), (None, None))
        if old[target] != new.get(dest):
            changes.append(dict(module=identity[0], role=role, original_index=index,
                                rebuilt_index=other, original=target, rebuilt=dest))
    return dict(original=len(before), rebuilt=len(after), matching=len(before)-len(changes),
                by_kind=dict(counts), changes=changes)


def compare_types(cd, rebuilt, objects=None):
    check(cd.types[:FIRST] == rebuilt.types[:FIRST], 'Changed shared type entries')
    left, right = boundaries(cd), boundaries(rebuilt)
    a, b = set(type_indices(cd)), set(type_indices(rebuilt))
    modules = [cd.names[m[0]] for m in cd.modules[1:]]
    check(modules == [rebuilt.names[m[0]] for m in rebuilt.modules[1:]], 'Changed module order')
    rows = {}
    declarations = ({}, {})
    for i, name in enumerate(modules, 1):
        old, _ = module_types(cd, i, a, left[i-1], left[i], rebuilt=False)
        new, owners = module_types(rebuilt, i, b, right[i-1], right[i], rebuilt=True)
        for owner in owners:
            alias = owner.get('typedef')
            if alias:
                # Resolve the unique CD class through this module's ordinary
                # type table. Its numeric index shifts as owners are added.
                target = (CLASS, alias['name'])
                expected = [sig for _, sig in old if sig[:2] == target]
                actual = [(idx, sig) for idx, sig in new if sig[:2] == target]
                check(len(expected) == 1 and actual == [(alias['type_index'], expected[0])],
                      f"Wrong CD type for {name} typedef {alias['name']}")
        declarations[0][name], declarations[1][name] = old, new
        if objects is not None:
            obj = (objects/(name.lower()+'.obj')).read_bytes()
            # One Borland type definition per E3 comment, including
            # types that become two physical slots in the linked image.
            count = sum(kind == 0x88 and data[1:2] == b'\xe3' for kind, data in omf_records(obj))
            check(len(new) + len(owners) == count, f'Wrong OMF type count for {name}')
        rows[name] = dict(**difference(old, new), owners=owners, owner_count=len(owners),
                          original_slots=left[i]-left[i-1], rebuilt_slots=right[i]-right[i-1])
    totals = Counter()
    for row in rows.values():
        totals.update({k: v for k, v in row.items() if isinstance(v, int)})
    aliases = sum('typedef' in owner for row in rows.values() for owner in row['owners'])
    check(aliases == sum(kind == 0x71 for kind, _, _ in rebuilt.members[1:]),
          'Unaccounted class typedef')
    old = type_occurrences(cd, declarations[0])
    new = type_occurrences(rebuilt, declarations[1])
    return dict(original_sha256=cd.sha256, image_sha256=rebuilt.sha256,
                shared_slots=FIRST-1, checked_objects=objects is not None,
                symbol_types=symbol_assignments(cd, rebuilt, old, new),
                member_types=member_assignments(cd, rebuilt, old, new),
                type_references=type_references(cd, rebuilt, old, new),
                totals=dict(totals), modules=rows)


# Each entry limits a difference from the CD. Removing a difference is
# fine. Moving it to a different module must still fail the release check.
DISPLACED = {'MCIWRAP': 2, 'OREGON': 2}
GLOBALS_DISPLACED = {'RNDEVENT': 1, 'OREGON': 2}
AHSHIFT = (0x23, '', 0, 5, ('builtin', 4))

# A consumer uses a static member to name data in another module. The
# standard and names builds also use the class in the defining module.
CONSUMERS = {
    'DEATH': 'Graveyard Game',
    'GRAVES': 'Route Game',
    'HUNTING': 'Route Game',
    'LANDMARK': 'Game Messages',
    'LOADSAVE': 'Journal Route Game',
    'LOG': 'Game',
    'MCIWRAP': 'PlaybackStatus MidiDevice Playback',
    'OREGON': 'Messages Route Game',
    'RAFTING': 'PlaybackStatus Game',
    'RIVER': 'Route Game',
    'RIVMODEL': 'Events Route Game Messages',
    'RNDEVENT': 'Route Graveyard Game Messages',
    'SCORE': 'Game',
    'STORE': 'Messages Route StorePrices Game',
    'STRTDATE': 'Game',
    'TRADE': 'Game',
    'TRAVEL': 'Route DisplayMode PlaybackStatus MidiDevice RiverModel Events Game Messages',
    'TRDMODEL': 'Route StorePrices Game Messages',
    'TRVBOX': 'DisplayMode Events Route Game',
    'TRVDLG': 'Events Graveyard Route Game',
    'USERGAME': 'EventRange Route Graveyard Messages',
    'USERMSG': 'Game',
    'WHOAMI': 'Game',
}


# Each word identifies one nested Data class in this module. Two classes
# with the right combined fields cannot stand in for a recovered group.
GLOBAL_CONSUMERS = {
    'ANIMATE': 'Kernel',
    'DEATH': 'Burial',
    'GRAVES': 'Journey',
    'HUNTING': 'Journey',
    'LANDMARK': 'Party',
    'LOADSAVE': 'SaveGame',
    'LOG': 'Game',
    'MCIWRAP': 'Audio',
    'OREGON': 'Trail',
    'RAFTING': 'Raft',
    'RIVER': 'Journey',
    'RIVMODEL': 'Events Trail',
    'RNDEVENT': 'Graveyard Trail',
    'SCORE': 'Game',
    'STORE': 'Shop',
    'STRTDATE': 'Game',
    'TRADE': 'Game',
    'TRAVEL': 'TravelUI TrailEvents',
    'TRDMODEL': 'Trail StorePrices',
    'TRVBOX': 'Wagon',
    'TRVDLG': 'RouteEvents',
    'USERGAME': 'Graveyard Daily',
    'USERMSG': 'Game',
    'WHOAMI': 'Game',
}


def check_module(name, row, *, file_globals):
    check(not row['missing'], f'Missing original type in {name}')
    limit = (GLOBALS_DISPLACED if file_globals else DISPLACED).get(name, 0)
    check(row['displaced'] <= limit, f'Changed type order in {name}')
    if row['extra']:
        check(name == 'ANIMATE' and row['extra_types'] == [dict(signature=AHSHIFT, count=1)],
              f'Unexpected additional type in {name}')
    if file_globals:
        actual = Counter(owner.get('group') for owner in row['owners'])
        required = Counter(f'@{owner}@Data' for owner in GLOBAL_CONSUMERS.get(name, '').split())
        check(actual == required and all(not owner['name'] for owner in row['owners']),
              f'Unexpected static owner in {name}')
    else:
        actual = Counter(owner['name'] for owner in row['owners'])
        permitted = Counter(CONSUMERS.get(name, '').split())
        from link_bc31_names import STORAGE
        permitted.update(STORAGE.get(name.lower(), ()))
        check(actual <= permitted, f'Unexpected static owner in {name}')


def check_recovered(report, *, file_globals):
    check(len(report['modules']) == 33 and report['totals']['original'] == 9792,
          'Incomplete original type inventory')
    for name, row in report['modules'].items():
        check_module(name, row, file_globals=file_globals)
    symbols = report['symbol_types']
    check(symbols['original'] == 13866, 'Incomplete symbol inventory')
    allowed = {'__AHSHIFT'} if file_globals else {'__AHSHIFT', '__AHINCR'}
    for row in symbols['changes']:
        check(row['symbol'][0] == 'public' and row['name'] in allowed
              and row['rebuilt'] is not None, f"Changed type assignment for {row['name']}")
    members = report['member_types']
    check(members['by_kind'] == dict(field=4080, method=5278, static=754, struct_field=1334),
          'Incomplete CD member type inventory')
    if members['changes']:
        first = members['changes'][0]
        raise ValueError(f"Changed member type in {first['module']}: "
                         f"{first['owner']}::{first['name']}")
    check(members['original'] == members['rebuilt'] == members['matching'] == 11446,
          'Changed member type count')
    refs = report['type_references']
    check(refs['by_kind'] == dict(target=9196, owner=3960), 'Incomplete CD type references')
    if refs['changes']:
        first = refs['changes'][0]
        raise ValueError(f"Changed type {first['role']} in {first['module']} "
                         f"at CD type {first['original_index']}")
    check(refs['original'] == refs['rebuilt'] == refs['matching'] == 13156,
          'Changed type reference count')


def test_owner_typedefs(debug):
    """Exercise both typedefs on private copies of the decoded globals link."""
    indices = list(type_indices(debug))
    owners = [i for i in indices if debug.types[i][:2] == (CLASS, 0)]
    if not owners:
        return  # The standard and names links use named owners.
    tested = set()
    for i in owners:
        owner = global_owner(debug, i, '')
        if 'typedef' not in owner:
            continue
        group = owner['group']
        tested.add(group)
        alias = owner['typedef']
        first = debug.classes[debug.types[i][4]][2]
        pos = first + alias['position']
        entry = debug.members[pos]
        kind, n, t = entry
        # A Main or CLandmark class from a different object has the right
        # spelling and size. It still points to a different class record.
        other = next(j for j in indices if j != t and debug.types[j][0] == CLASS
                     and debug.names[debug.types[j][1]] == alias['name'])
        # Include the following static so moving the typedef past it
        # changes only its position in the group.
        following = debug.members[pos+1]
        cases = [
            ([following], 'Changed typedef list'),
            ([entry, entry, following], 'Changed typedef list'),
            ([following, entry], 'Wrong typedef name or position'),
            ([(kind, debug.members[first][1], t), following], 'Wrong typedef name or position'),
            ([(kind, n, other), following], 'Wrong typedef target'),
            ([(kind, n, i), following], 'Wrong typedef target'),
            ([(kind, n, 0), following], 'Invalid typedef'),
        ]
        for replacement, reason in cases:
            altered = copy(debug)
            altered.members = debug.members.copy()
            altered.members[pos:pos+2] = replacement
            try:
                global_owner(altered, i, '')
            except ValueError as error:
                check(str(error) == f'{reason} in {group}', f'Wrong typedef diagnostic: {error}')
            else:
                raise ValueError(f'Accepted invalid typedef in {group}')
    check(tested == OWNER_TYPEDEFS.keys(), 'Missing owner typedef test')


LINK_COUNTS = {'symbol_types': 'Symbols', 'member_types': 'Members',
               'type_references': 'Type references'}


def period_matches(report):
    totals = report['totals']
    links = (report[key] for key in LINK_COUNTS)
    return (report['shared_identical'] and
            totals['same_position'] == totals['original'] == totals['rebuilt'] and
            all(row['original'] == row['matching'] == row['rebuilt'] for row in links))


def test_type_links(cd, *, period):
    """Check that references distinguish even identical type declarations."""
    compare = period_types if period else compare_types
    reference = compare(cd, cd)
    identity = reference['totals']
    check(identity['original'] == identity['same_position'] == identity['lcs'] == 9792,
          'Unexpected CD type inventory')
    if period:
        check(period_matches(reference), 'CD type references did not match themselves')
        # The direct comparison must not give a renamed local or import
        # credit just because the record is still in the same table slot.
        altered = copy(cd)
        altered.symbols = cd.symbols.copy()
        local = next(first for first, count, *_ in cd.scopes[1:] if count)
        selector = next(i for i in range(1, cd.public_count+1)
                        if cd.names[cd.symbols[i][0]] == '__AHINCR')
        for i, j in ((local, selector), (selector, local)):
            altered.symbols[i] = (cd.symbols[j][0], *cd.symbols[i][1:])
        renamed = compare(cd, altered)
        check(renamed['totals'] == identity and not period_matches(renamed) and
              {r['symbol'][0] for r in renamed['symbol_types']['changes']} == {'scope', 'public'},
              'Missed renamed symbols at unchanged positions')

        # Both selector imports refer to the same far pointer to a word
        # in ANIMATE. Another module has an identical pointer declaration.
        # Moving just the increment to that copy must still fail.
        shift = next(i for i in range(1, cd.public_count+1)
                     if cd.names[cd.symbols[i][0]] == '__AHSHIFT')
        n, pointer, *rest = cd.symbols[selector]
        check(cd.symbols[shift][1] == pointer and cd.types[pointer] == (POINTER, 0, 4, 0, 10),
              'Unexpected CD selector types')
        start = max(i for i in boundaries(cd) if i <= pointer)
        other = next(i for i in type_indices(cd) if i < start and cd.types[i] == cd.types[pointer])
        altered = copy(cd)
        altered.symbols = cd.symbols.copy()
        altered.symbols[selector] = (n, other, *rest)
        redirected = compare(cd, altered)
        check(redirected['totals'] == identity and not period_matches(redirected) and
              redirected['symbol_types']['changes'] == [
                  dict(symbol=('public', '__AHINCR'), name='__AHINCR',
                       original=pointer, rebuilt=other)],
              'Missed selector redirected to the same pointer type in another module')
    else:
        check(identity['original_slots'] == 13755 and not identity['owner_count'],
              'Unexpected CD type slots or owners')

    def expect_failure(report, diagnostic):
        if period:
            check(not period_matches(report), f'Accepted {diagnostic}')
            return
        try:
            check_recovered(report, file_globals=False)
        except ValueError as error:
            check(str(error).startswith(diagnostic), f'Wrong diagnostic: {error}')
        else:
            raise ValueError(f'Accepted {diagnostic}')

    # Two functions share a signature. Exchanging their type indexes leaves
    # the entire type table unchanged and must still fail the release check.
    altered = copy(cd)
    altered.symbols = cd.symbols.copy()
    names = {'@GetWhoAmIInfo$qui', '@InitWhoAmIDlg$qui'}
    a, b = [i for i, row in enumerate(cd.symbols[1:], 1) if cd.names[row[0]] in names]
    for i, j in ((a, b), (b, a)):
        n, _, *rest = cd.symbols[i]
        altered.symbols[i] = (n, cd.symbols[j][1], *rest)
    swapped = compare(cd, altered)
    check(swapped['totals'] == identity and
          {r['name'] for r in swapped['symbol_types']['changes']} == names,
          'Missed a swap of identical function types')
    expect_failure(swapped, 'Changed type assignment for ')

    # INTRO has two same-type arrays in CUserGame and two methods of
    # CBtnGroupClass with matching type signatures. LOADSAVE has two
    # same-type pointers in tagOFN. Keep the names and order intact.
    altered = copy(cd)
    altered.members = cd.members.copy()
    pairs = [('healthcounter', 'healthcondition'),
             ('@CBtnGroupClass@DrawButton$qiii', '@CBtnGroupClass@Register$qv'),
             ('lpstrFilter', 'lpstrCustomFilter')]
    for pair in pairs:
        a, b = [next(i for i, (kind, n, _) in enumerate(cd.members[1:], 1)
                     if kind not in (0x40, 0xc0) and cd.names[n] == name) for name in pair]
        for i, j in ((a, b), (b, a)):
            altered.members[i] = (*cd.members[i][:2], cd.members[j][2])
    swapped = compare(cd, altered)
    check(swapped['totals'] == identity and not swapped['symbol_types']['changes'] and
          {r['name'] for r in swapped['member_types']['changes']} == set().union(*pairs),
          'Missed a repeated member type assignment')
    expect_failure(swapped, 'Changed member type in ')

    # In INTRO, CUserGame::name[5][15] uses the second char[15] record.
    # Point it at OccupationWord's first copy without changing its shape.
    altered = copy(cd)
    altered.types = cd.types.copy()
    check(cd.types[280][4] == 281 and cd.types[281] == cd.types[279],
          'Unexpected INTRO array types')
    altered.types[280] = (*cd.types[280][:-1], 279)
    redirected = compare(cd, altered)
    check(redirected['totals'] == identity and not redirected['member_types']['changes'] and
          not redirected['symbol_types']['changes'] and
          redirected['type_references']['changes'] == [
              dict(module='INTRO', role='target', original_index=280, rebuilt_index=280,
                   original=281, rebuilt=279)], 'Missed a repeated array target')
    expect_failure(redirected, 'Changed type target in ')


def self_test(cd, rebuilt):
    """Exercise order, multiplicity and the limits of a type-only comparison."""
    test_owner_typedefs(rebuilt)
    test_type_links(cd, period=False)

    # A type can move in the absolute table without changing its position
    # within the module. Repeated signatures must still be counted.
    a, b = (0x23, '', 0, 4, ('builtin', 4)), (0x23, '', 0, 4, ('builtin', 6))
    original = [(24, a), (25, a), (26, b)]
    shifted = [(41, a), (42, a), (43, b)]
    moved = [shifted[0], (42, b), (43, a)]
    check(difference(original, shifted)['same_position'] == 3, 'Absolute index affected order')
    result = difference(original, moved)
    check((result['same_position'], result['lcs'], result['displaced']) == (1, 2, 1) and
          not result['extra'] and not result['missing'], 'Missed a change of order')
    check(difference(original, shifted[1:])['missing'] == 1 and
          difference(original, shifted + [(44, b)])['extra'] == 1, 'Lost duplicate count')

    # Check all exceptions at their boundaries, including the right type
    # in the wrong module and an owner retained only by the standard link.
    def trial(name, expected, *, globals_link=True, **changes):
        row = dict(missing=0, displaced=0, extra=0, owners=[])
        row.update(changes)
        try:
            check_module(name, row, file_globals=globals_link)
        except ValueError as error:
            if not expected or str(error) != expected + name:
                raise
        else:
            check(not expected, f'Missed {expected}{name}')

    # Combining classes must preserve the full set of references in
    # each module, independent of the two nested typedefs.
    check(GLOBAL_CONSUMERS.keys() == CONSUMERS.keys() | {'ANIMATE'}, 'Changed consumer modules')
    classes = members = 0
    for module, groups in GLOBAL_CONSUMERS.items():
        direct = CONSUMERS.get(module, '').split()
        before = Counter(c for key, c in MEMBER_PUBLICS.items() if key.split('@')[1] in direct)
        if module == 'ANIMATE':
            before['__AHINCR'] += 1
        after = Counter(c for owner in groups.split() for c in NESTED_MEMBERS[f'@{owner}@Data'])
        check(after == before, f'Changed consumer references in {module}')
        classes += len(groups.split())
        members += after.total()
    check((classes, members) == (29, 77), 'Changed grouped consumer totals')

    def nested(*owners):
        return [dict(name='', group=f'@{name}@Data') for name in owners]

    trial('RNDEVENT', None, displaced=1, owners=nested('Graveyard', 'Trail'))
    trial('RNDEVENT', 'Changed type order in ', globals_link=False, displaced=1)
    trial('RNDEVENT', 'Changed type order in ', displaced=2)
    trial('MCIWRAP', None, globals_link=False, displaced=2)
    trial('MCIWRAP', 'Changed type order in ', globals_link=False, displaced=3)
    trial('MCIWRAP', None, owners=nested('Audio'))
    trial('MCIWRAP', 'Changed type order in ', displaced=1, owners=nested('Audio'))
    trial('MCIWRAP', 'Unexpected static owner in ', owners=nested('Audio', 'Wave'))
    trial('OREGON', None, displaced=2, owners=nested('Trail'))
    trial('OREGON', 'Changed type order in ', displaced=3)
    trial('ABOUT', 'Changed type order in ', displaced=1)
    trial('ABOUT', 'Missing original type in ', missing=1)
    helper = [dict(signature=AHSHIFT, count=1)]
    trial('ANIMATE', None, extra=1, extra_types=helper, owners=nested('Kernel'))
    trial('ANIMATE', None, globals_link=False, extra=1, extra_types=helper)
    trial('ANIMATE', 'Unexpected static owner in ', owners=[])
    trial('ANIMATE', 'Unexpected static owner in ', globals_link=False, owners=nested('Kernel'))
    trial('ABOUT', 'Unexpected additional type in ', extra=1, extra_types=helper)
    trial('ANIMATE', 'Unexpected additional type in ', extra=1,
          extra_types=[dict(signature=a, count=1)])
    trial('ANIMATE', 'Unexpected additional type in ', extra=2,
          extra_types=[dict(signature=AHSHIFT, count=2)])
    game = [dict(name='Game')]
    trial('USERGAME', None, globals_link=False, owners=game)
    trial('USERGAME', 'Unexpected static owner in ', owners=nested('Game'))
    trial('USERMSG', None, owners=nested('Game'))
    trial('GRAVES', None, owners=nested('Journey'))
    trial('GRAVES', 'Unexpected static owner in ', owners=[dict(name='@Journey@Data')])
    trial('GRAVES', 'Unexpected static owner in ', globals_link=False, owners=nested('Game'))
    trial('GRAVES', 'Unexpected static owner in ', owners=game)
    trial('GRAVES', 'Unexpected static owner in ', owners=nested('Journey', 'Journey'))
    trial('GRAVES', 'Unexpected static owner in ', owners=nested('Route', 'Game'))
    trial('TRVDLG', None, owners=nested('RouteEvents'))
    trial('TRVDLG', 'Unexpected static owner in ', owners=nested('Graveyard', 'RouteEvents'))
    trial('TRVDLG', 'Unexpected static owner in ', owners=nested('Graveyard', 'Events', 'Journey'))
    trial('STORE', None, owners=nested('Shop'))
    trial('STORE', 'Unexpected static owner in ', owners=nested('Trail', 'StorePrices'))
    trial('TRDMODEL', 'Unexpected static owner in ', owners=nested('Shop'))
    trial('TRDMODEL', None, owners=nested('Trail', 'StorePrices'))
    trial('TRAVEL', None, owners=nested('TravelUI', 'TrailEvents'))
    trial('TRAVEL', 'Unexpected static owner in ', owners=nested('TravelUI', 'Events', 'Trail'))
    trial('STORE', 'Unexpected static owner in ', owners=nested('Messages', 'Journey', 'StorePrices'))
    trial('DEATH', 'Unexpected static owner in ', owners=nested('Graveyard', 'Game'))
    trial('TRVBOX', 'Unexpected static owner in ', owners=nested('Journey', 'Events', 'DisplayMode'))

    # Work only on private copies of decoded data. Changing a class flag
    # in the separate class table leaves its type signature unchanged.
    indices = set(type_indices(cd))
    low, high = boundaries(cd)[:2]

    def first_unit(debug):
        return module_types(debug, 1, indices, low, high, rebuilt=False)[0]

    original = first_unit(cd)
    cls = next(i for i, key in original if key[0] == CLASS)
    altered = copy(cd)
    altered.classes = cd.classes.copy()
    pos = cd.types[cls][4]
    row = altered.classes[pos]
    altered.classes[pos] = (*row[:-1], row[-1] ^ 1)
    check(original == first_unit(altered), 'Unexpected class flag dependency')

    # A method's second slot matters even when its return type is unchanged.
    method = next(i for i, key in original if key[0] == METHOD)
    altered = copy(cd)
    altered.types = cd.types.copy()
    row = cd.types[method+1]
    altered.types[method+1] = (*row[:-1], row[-1] ^ 0x8000)
    result = difference(original, first_unit(altered))
    check(result['missing'] == result['extra'] == 1, 'Missed a method flag change')

    # A pointer and its target must stay in the same module even when
    # the target has a valid index and is well formed in another unit.
    ptr = next(i for i, key in original if key[0] == POINTER)
    altered.types = cd.types.copy()
    altered.types[ptr] = (*cd.types[ptr][:-1], high)
    try:
        first_unit(altered)
    except ValueError as error:
        check(str(error) == f'Type {high} outside module 1', 'Unexpected pointer diagnostic')
    else:
        raise ValueError('Accepted a type reference into another module')

    # Every CD class has a name. Classifying a CD record as a reconstructed
    # owner must fail even if both of its name indexes have been cleared.
    altered = copy(cd)
    altered.types = cd.types.copy()
    altered.classes = cd.classes.copy()
    altered.types[cls] = (CLASS, 0, *cd.types[cls][2:])
    pos = cd.types[cls][4]
    altered.classes[pos] = (*cd.classes[pos][:3], 0, *cd.classes[pos][4:])
    try:
        first_unit(altered)
    except ValueError as error:
        check(str(error) == f'Unexpected reconstructed owner on CD at {cls}',
              'Wrong CD owner diagnostic')
    else:
        raise ValueError('Accepted an unnamed owner in the CD')

    # A reconstructed class cannot hide an instance field.
    pos = next(i for i in type_indices(rebuilt) if rebuilt.types[i][0] == CLASS
               and rebuilt.names[rebuilt.types[i][1]] in OWNER_TYPES)
    name = rebuilt.names[rebuilt.types[pos][1]]
    label = name or f'unnamed class at {pos}'
    first = rebuilt.classes[rebuilt.types[pos][4]][2]
    altered = copy(rebuilt)
    altered.members = rebuilt.members.copy()
    altered.members[first] = (0, *altered.members[first][1:])
    try:
        global_owner(altered, pos, name)
    except ValueError as error:
        check(str(error) == f'Invalid static member in {label}', 'Unexpected owner diagnostic')
    else:
        raise ValueError('Accepted a global owner with an instance field')

    # Borrow a valid public from a real CD class. Its name and public
    # number agree but it cannot belong to any reconstructed group.
    altered.members[first] = next(row for row in rebuilt.members[1:]
                                  if row[0] == 0x60 and rebuilt.names[row[1]] == '@Main@working')
    try:
        global_owner(altered, pos, name)
    except ValueError as error:
        check(str(error) == f'Unexpected static member list in {label}', 'Wrong member diagnostic')
    else:
        raise ValueError('Accepted a static member from another group')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path, help='Rebuilt OREGON.EXE')
    parser.add_argument('--period', action='store_true',
                        help='Compare all type signatures and references in a direct Borland build')
    parser.add_argument('--original', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    parser.add_argument('--objects', type=Path, help='Check counts against these grouped objects')
    parser.add_argument('--report', type=Path, help='Write full JSON details')
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--require-recovered', choices=('standard', 'globals'),
                        help='Check module differences for a standard or C names link, '
                             'or a file-scope globals link')
    parser.add_argument('--no-browser', action='store_true', help='Read a build compiled without -R')
    args = parser.parse_args()
    if args.period and (args.objects or args.require_recovered or args.no_browser):
        parser.error('--objects, --require-recovered and --no-browser are for grouped builds')
    if not args.image.is_file() or not args.original.is_file():
        parser.error('Supply the rebuilt OREGON.EXE and its CD original with --original')
    if args.period and args.image.samefile(args.original):
        parser.error('The rebuilt EXE and the original must be separate files')
    if args.report and args.report.suffix.lower() != '.json':
        parser.error('Expected JSON output path')
    reference = args.original.read_bytes()
    image = args.image.read_bytes()
    check(digest(reference) == CD_EXE, 'Unexpected Win16 CD EXE')
    cd = BorlandDebug(reference)
    if args.period:
        linked = BorlandDebug(image, command_link=True, browser_link=True)
        report = period_types(cd, linked)
    else:
        check(digest(image) != CD_EXE, 'Supply the generated link before archived symbols are attached')
        linked = BorlandDebug(image, command_link=True, browser_link=not args.no_browser)
        report = compare_types(cd, linked, args.objects)
    if args.self_test:
        if args.period:
            test_type_links(cd, period=True)
            print('Repeated type reference controls passed.')
        else:
            self_test(cd, linked)
            print('Type-order controls passed.')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+'\n', encoding='utf-8')
    if args.require_recovered:
        check_recovered(report, file_globals=args.require_recovered == 'globals')
    keys = 'original rebuilt same_position lcs missing extra displaced'.split()
    widths = [5, 5, 7, 5, 4, 5, 5]
    heading = 'Module       CD Built SamePos   LCS Miss Extra Moved'
    if args.period:
        print('Shared type slots', report['shared_slots'],
              'identical' if report['shared_identical'] else 'different')
        for key, label in LINK_COUNTS.items():
            row = report[key]
            print(f"{label}  {row['matching']:,}/{row['original']:,} original type assignments "
                  f"match, {row['rebuilt']:,} rebuilt")
    else:
        keys.append('owner_count')
        widths.append(6)
        heading += ' Owners'
    print(heading)
    for name, row in [*report['modules'].items(), ('TOTAL', report['totals'])]:
        print(f'{name:<9}', ' '.join(f'{row[k]:>{width}}'
              for k, width in zip(keys, widths, strict=True)))
    if args.period:
        return int(not period_matches(report))


if __name__ == '__main__':
    raise SystemExit(main())
