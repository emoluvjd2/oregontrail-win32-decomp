"""Compare complete stored function bodies in a Borland 3.1 EXE with the CD.

Both files must have independent NB02 debug scopes. There is no projection,
instruction masking or address adjustment. Loader records remain separate.
"""
import argparse
from collections import Counter
import json
import re
import struct
from pathlib import Path

from dump_otwin16_debug import BorlandDebug
from match_win16 import EVENT_PUBLICS, MEMBER_NAMES, ROOT, check, digest, scope_name

CD_EXE = '23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724'

# Previous direct builds used static members for these globals. Keep
# their names for diagnostics only. An alias never counts as a match.
PERIOD_MEMBERS = {
    **MEMBER_NAMES,
    '_exe_path': '@MCI@exe_path',
    **{'_' + field: '@MCI@' + field for field in (
        'mci_status', 'mci_play', 'mci_gen', 'mci_open',
        'midi_status', 'midi_play', 'midi_gen', 'midi_available')},
    '_video_256': '@Media@video_256',
    '_mci_playing': '@Media@mci_playing',
    '_midi_open': '@Media@midi_open',
    '_midi_playing': '@Media@midi_playing',
    '_crossinganimation': '@Events@crossinganimation',
}


def verify_browser(debug, folder):
    """Check each -R definition against the staged source, including SDK headers."""
    files = {}
    # Resolve recorded DOS paths only inside this build. Older staged
    # objects used INCLUDE rather than the kit's absolute DOS directory.
    for directory, prefix in [('', ''), ('src', 'SRC\\'), ('include', 'INCLUDE\\'),
                              ('BORLANDC/INCLUDE', 'C:\\BORLANDC\\INCLUDE\\')]:
        if (folder/directory).is_dir():
            for path in (folder/directory).iterdir():
                if path.is_file() and path.suffix.lower() in ('.h', '.cpp', '.inl'):
                    files[prefix + path.name.upper()] = path
    lines = {}
    entries = debug.symbol_lines()
    check(len({row['module'] for row in entries}) == len(debug.modules)-1,
          'Missing module in browser records')
    for row in entries:
        source = row['source']
        check(source in files, f'Unknown staged browser file {source}')
        if source not in lines:
            lines[source] = files[source].read_text('latin1').splitlines()
        line = row['line']
        name = row['name'].removeprefix('_') if row['public'] else row['name']
        pattern = rf'\b{re.escape(name)}\b'
        check(1 <= line <= len(lines[source]) and
              re.search(pattern, lines[source][line-1], re.ASCII),
              f'Browser name {name} missing at {source} line {line}')
    return dict(entries=len(entries), files=len(lines), sources=len(debug.sources)-1)


def read_scopes(data, linked, *, browser=False):
    # A rebuilt file can have the CD digest. Still check its -R records
    # against the staged sources when the caller requests a browser build.
    command_link = linked and (browser or digest(data) != CD_EXE)
    debug = BorlandDebug(data, command_link=command_link, browser_link=browser)
    result = {}
    for fn in debug.functions():
        name = scope_name(fn)
        if linked:
            name = EVENT_PUBLICS.get(name, name)
        check(name not in result, f'Duplicate debug scope {name}')
        result[name] = fn
    check(len(result) == 545, 'Incomplete function inventory')
    return result, debug


def functions(data, linked, *, browser=False):
    return read_scopes(data, linked, browser=browser)[0]


def lexical_records(functions):
    """Compare local spellings and locations separately from executable bytes."""
    for name, fn in functions.items():
        ranges, symbols = [], []
        for scope in fn['scopes']:
            ranges.append((scope['id'], scope['parent'], scope['offset'], scope['size']))
            # A type's table index depends on earlier declarations. Compare
            # its resolved description and preserve repeats in this scope.
            symbols.append(tuple((item['name'], item['segment'], item['value'],
                                  item['flags'], item['type']) for item in scope['symbols']))
        yield name, (ranges, symbols)


def compare_debug(original, rebuilt):
    expected = dict(lexical_records(original))
    actual = dict(lexical_records(rebuilt))
    def count_locals(records):
        return sum(len(group) for _, symbols in records.values() for group in symbols)

    return dict(original_locals=count_locals(expected), rebuilt_locals=count_locals(actual),
                original_scopes=sum(len(ranges) for ranges, _ in expected.values()),
                rebuilt_scopes=sum(len(ranges) for ranges, _ in actual.values()),
                different_scope_counts=[n for n, (ranges, _) in expected.items()
                                        if len(ranges) != len(actual[n][0])],
                different_scope_ranges=[n for n, (ranges, _) in expected.items()
                                        if ranges != actual[n][0]],
                different_local_symbols=[n for n, (_, symbols) in expected.items()
                                         if symbols != actual[n][1]])


def symbol_blocks(debug):
    """Check that file and local ranges partition every symbol after the publics."""
    blocks = [(row[2], row[3], 'file', i) for i, row in enumerate(debug.modules[1:], 1)]
    blocks.extend((row[0], row[1], 'scope', i) for i, row in
                  enumerate(debug.scopes[1:], 1) if row[1])
    next_index = debug.public_count + 1
    order = []
    for start, count, kind, index in sorted(blocks):
        if start != next_index:
            return None
        order.append((kind, index))
        next_index += count
    return order if next_index == len(debug.symbols) else None


def lcs_length(a, b):
    """Longest common subsequence, counting each occurrence at most once."""
    # An insertion shifts positions without changing relative order.
    remaining = iter(b)
    if all(x in remaining for x in a):
        return len(a)
    row = [0] * (len(b)+1)
    for x in a:
        previous = row
        row = [0]
        for j, y in enumerate(b):
            row.append(previous[j] + 1 if x == y else max(previous[j+1], row[-1]))
    return row[-1]


def compare_file_symbols(cd, linked, members=MEMBER_NAMES):
    """Compare file variables, constants, aliases and tags, including those without lines."""
    owners = {member.split('@')[1] for member in members.values()}

    def entries(debug, module):
        start, size = module[2:4]
        for n, t, value, segment, flags in debug.symbols[start:start+size]:
            name = debug.names[n]
            yield name, debug.describe(t), value, segment, flags

    def owner_tag(row, symbol):
        # Only the older reconstruction check sets these tags aside.
        # Keep malformed tags and any same-named variable in that check.
        name, description, value, segment, flags = row
        return (name in owners and (value, segment, flags) == (0, 0, 7)
                and linked.types[symbol[1]][0] == 0x2e and description == name)

    def bounds(row):
        return row[0] in ('firstevent', 'lastevent')

    positions = {}
    changes = {}
    same_position = common = ordered = 0
    original = rebuilt = compared = matching = 0
    same_order = True
    for left, right in zip(cd.modules[1:], linked.modules[1:], strict=True):
        name = cd.names[left[0]]
        before, complete = list(entries(cd, left)), list(entries(linked, right))
        original += left[3]
        rebuilt += right[3]
        # Resolve types but keep every symbol, including all new classes.
        # A match cannot cross a module boundary.
        same_module = name == linked.names[right[0]]
        shared = (Counter(before) & Counter(complete)).total() if same_module else 0
        sequence = lcs_length(before, complete) if same_module else 0
        if same_module:
            same_position += sum(a == b for a, b in zip(before, complete))
        common += shared
        ordered += sequence
        if not same_module or before != complete:
            changes[name] = dict(moved=shared - sequence, missing=len(before) - shared,
                                 extra=len(complete) - shared)

        after = [row for i, row in enumerate(complete, right[2])
                 if not owner_tag(row, linked.symbols[i])]
        compared += len(after)
        matching += (Counter(before) & Counter(after)).total()
        same_order &= same_module
        if before != after:
            positions[name] = max(len(before), len(after)) - sum(a == b for a, b in zip(before, after))
            # Permit the pair to move only within the event module. The
            # relative order within the pair and all other rows must agree.
            same_order &= name == 'RNDEVENT' and all(
                [r for r in before if bounds(r) == group] == [r for r in after if bounds(r) == group]
                for group in (True, False))

    layout = symbol_blocks(cd)
    return dict(original=original, rebuilt=rebuilt, compared=compared, matching=matching,
                unfiltered=dict(same_position=same_position, matching=common, lcs=ordered,
                                moved=common - ordered, missing=original - common,
                                extra=rebuilt - common, changes_by_module=changes),
                owner_tags=rebuilt - compared, displaced_by_module=positions,
                same_except_event_bounds=same_order,
                same_block_order=layout is not None and layout == symbol_blocks(linked))


def compare_scope_tables(cd, linked):
    """Compare layout details lost when resolving names and types."""
    def scope_order(debug):
        # Extra file symbols shift the absolute indexes of later locals.
        # Keep the order in which each scope's locals appear on disk.
        return [scope for _, scope in sorted((row[0], i) for i, row in
                enumerate(debug.scopes[1:], 1) if row[1])]

    return dict(
        same_module_ranges=[u[:6] for u in cd.units[1:]] ==
                           [u[:6] for u in linked.units[1:]],
        same_local_block_order=scope_order(cd) == scope_order(linked),
        same_scope_metadata=[s[1:] for s in cd.scopes[1:]] ==
                           [s[1:] for s in linked.scopes[1:]],
        # describe() resolves these built-in types by fixed ordinal.
        same_builtin_types=cd.types[1:16] == linked.types[1:16],
        # Every type from INTRO precedes the first case-dependent name
        # index in ABOUT. Keep even unreferenced array bounds and the
        # order of prototypes, which describe() can otherwise miss.
        matching_type_prefix=next((i for i, pair in enumerate(
            zip(cd.types[1:], linked.types[1:])) if pair[0] != pair[1]),
            min(len(cd.types), len(linked.types)) - 1))


def compare_classes(cd, linked):
    """Compare named instance fields, excluding methods and static members."""
    def layouts(debug):
        records = Counter()
        for module, (_, _, first, count) in zip(debug.modules[1:], debug.module_classes[1:], strict=True):
            owner = debug.names[module[0]]
            for index in range(first, first + count):
                cls = debug.class_info(index)
                fields = tuple((field['name'], field['type']) for field in cls['fields'])
                records[owner, cls['name'], cls['size'], fields] += 1
        return records

    original, rebuilt = layouts(cd), layouts(linked)
    return dict(original=original.total(), rebuilt=rebuilt.total(),
                matching=(original & rebuilt).total(),
                missing=[(module, name) for module, name, *_ in (original - rebuilt).elements()],
                extra=[(module, name) for module, name, *_ in (rebuilt - original).elements()])


# The typedefs refer to classes already present on the CD. Their positions
# count all entries in the enclosing member list, starting at zero.
OWNER_TYPEDEFS = {
    '@Audio@Data': ('MCIWRAP', 11, 'Main',
                    ['_exe_path', '_midi_open', '_midi_playing', '_mci_status', '_mci_play',
                     '_mci_gen', '_midi_status', '_midi_play', '_midi_gen', '_midi_available',
                     '_mci_playing', '_mci_open']),
    '@TrailEvents@Data': ('TRAVEL', 1, 'CLandmark',
                          ['_currentevent', '_landmark', '_usermessage', '_usergame']),
}


def owner_typedef(debug, index, entries):
    """Check the complete unnamed group and the local class its typedef names."""
    check(all(kind in (0x60, 0x71) for kind, _, _ in entries),
          f'Invalid member in unnamed class {index}')
    fields = [debug.names[n] for kind, n, _ in entries if kind == 0x60]
    aliases = [(pos, debug.names[n], t) for pos, (kind, n, t) in enumerate(entries)
               if kind == 0x71]
    for group, (module, position, target, expected) in OWNER_TYPEDEFS.items():
        if Counter(fields) != Counter(expected):
            continue
        check(fields == expected and len(entries) == len(fields) + 1 and len(aliases) == 1,
              f'Changed typedef list in {group}')
        pos, name, t = aliases[0]
        check((pos, name) == (position, target), f'Wrong typedef name or position in {group}')
        local = [i for row, (_, _, first, count) in
                 zip(debug.modules[1:], debug.module_classes[1:], strict=True)
                 if debug.names[row[0]] == module for i in range(first, first+count)]
        check(index in local and 0 < t < len(debug.types) and debug.types[t][0] == 0x2e,
              f'Invalid typedef in {group}')
        _, n, _, _, cls = debug.types[t]
        # The same tag appears in many objects. Only the unique class
        # index for this tag in the consumer's module is valid.
        check([i for i in local if debug.names[debug.classes[i][3]] == target] == [cls]
              and debug.classes[cls][3] == n == entries[pos][1], f'Wrong typedef target in {group}')
        return dict(name=name, position=pos, type_index=t, class_index=cls)
    check(not aliases, f'Unexpected typedef in class {index}')
    return None


def member_lists(debug):
    """Resolve Borland member and base-class indexes within their owning module."""
    result = {}
    for module, (_, _, first, count) in zip(debug.modules[1:], debug.module_classes[1:], strict=True):
        owner = debug.names[module[0]]
        for index in range(first, first + count):
            base, length, start, name, reserved, flags = debug.classes[index]
            # Multiple unnamed structures can supply typed references in
            # one module. Keep each separate. The CD classes all have tags.
            key = (owner, debug.names[name]) if name else (owner, '', index-first)
            check(key not in result, f'Duplicate class {key}')
            check(0 < base <= base+length <= len(debug.parents), f'Invalid parent range for {key}')
            bases = []
            for parent, in debug.parents[base:base+length]:
                check(first <= parent < first+count, f'Invalid base class in {key}')
                bases.append(debug.names[debug.classes[parent][3]])
            members = []
            forms = []
            for pos in range(start, len(debug.members)):
                kind, n, t = debug.members[pos]
                if kind == 0xc0:
                    check(t == 0, f'Invalid class terminator in {key}')
                    if not name:
                        owner_typedef(debug, index, debug.members[start:pos])
                    result[key] = (flags, reserved, bases, n, members, forms)
                    break
                if kind == 0x40:
                    # A layout marker carries a numeric value, not a name.
                    members.append((kind, n, t))
                    continue
                check(0 < n < len(debug.names), f'Invalid member name in {key}')
                spelling = debug.names[n]
                if kind == 0x71 and not name:
                    # Validate this type index with its whole group above.
                    value = t
                elif kind == 0x60:
                    # Static data uses a public symbol index. Zero denotes
                    # a declaration with no linked definition in this file.
                    check(t <= debug.public_count, f'Invalid static symbol in {key}')
                    symbol = debug.symbol(t) if t else None
                    check(not symbol or symbol['name'] == spelling, f'Wrong static symbol in {key}')
                    value = (t, symbol['type'], symbol['segment'], symbol['value'],
                             symbol['flags']) if symbol else None
                else:
                    check(kind in (0, 0x48, 0x49, 0x4a, 0x4c) and 0 < t < len(debug.types),
                          f'Invalid field or method in {key}')
                    value = debug.describe(t)
                    if kind:
                        # The decorated method name encodes the parameters.
                        # Record the compiler's function form separately.
                        forms.append(debug.types[t][:4])
                members.append((kind, spelling, value))
            else:
                raise ValueError(f'Unterminated member list in {key}')
    resolved = sum(kind == 0x71 for row in result.values() for kind, _, _ in row[4])
    check(resolved == sum(kind == 0x71 for kind, _, _ in debug.members[1:]),
          'Unaccounted class typedef')
    return result


def static_index_changes(before, after):
    """Explain a changed list only if every difference is a static symbol index."""
    if before[:4] != after[:4] or before[5] != after[5] or len(before[4]) != len(after[4]):
        return []
    changes = []
    for old, new in zip(before[4], after[4], strict=True):
        if old == new:
            continue
        if old[0] != 0x60 or old[:2] != new[:2] or not old[2] or not new[2]:
            return []
        # member_lists checked each symbol name. Also require identical
        # type, segment, address and flags before reporting a moved index.
        if old[2][1:] != new[2][1:]:
            return []
        changes.append(new[2][0] - old[2][0])
    return changes


def compare_members(cd, linked):
    original, rebuilt = member_lists(cd), member_lists(linked)
    matches = [key for key, row in original.items()
               if key in rebuilt and row[:-1] == rebuilt[key][:-1]]
    moved = 0
    shifts = Counter()
    for key in original.keys() & rebuilt.keys():
        changes = static_index_changes(original[key], rebuilt[key])
        if changes:
            moved += 1
            shifts.update(changes)
    owners = Counter(kind for key, row in rebuilt.items() if not key[1]
                     for kind, _, _ in row[4])
    return dict(original=len(original), rebuilt=len(rebuilt), matching=len(matches),
                lists_with_only_static_indexes_changed=moved,
                static_index_deltas=dict(shifts),
                owner_statics=owners[0x60], owner_typedefs=owners[0x71],
                original_members=sum(len(row[4]) for row in original.values()),
                original_bases=sum(len(row[2]) for row in original.values()),
                original_methods=sum(len(row[5]) for row in original.values()),
                changed=sorted(original.keys() - set(matches)),
                extra=sorted(rebuilt.keys() - original.keys()),
                different_method_forms=sum(a != b for key in matches for a, b in
                                           zip(original[key][-1], rebuilt[key][-1], strict=True)))


def method_links(debug):
    """Decode the second eight-byte record of Borland's 0x2d method type."""
    result = {}
    for module, (_, _, first, count) in zip(debug.modules[1:], debug.module_classes[1:], strict=True):
        unit = debug.names[module[0]]
        for index in range(first, first + count):
            for pos in range(debug.classes[index][2], len(debug.members)):
                kind, name, t = debug.members[pos]
                if kind == 0xc0:
                    break
                if kind not in (0x48, 0x49, 0x4a, 0x4c) or debug.types[t][0] != 0x2d:
                    continue
                # The continuation is four words, independent of the
                # tagged layout used for the first record of a type.
                key = (unit, debug.names[name])
                check(key not in result and t+1 < len(debug.types), f'Bad method pair for {key}')
                raw = struct.pack('<BHHBH', *debug.types[t+1])
                owner, attributes, public, flags = struct.unpack('<4H', raw)
                check(0 < owner < len(debug.types) and debug.types[owner][0] == 0x2e
                      and debug.types[owner][4] == index, f'Wrong method owner for {key}')
                check(public <= debug.public_count and
                      (not public or debug.symbol(public)['name'] == key[1]),
                      f'Wrong method public for {key}')
                # The class index may shift when a module declares
                # additional types. Its resolved owner must still match.
                result[key] = (debug.names[debug.types[owner][1]], attributes, public, flags)
    return result


def compare_method_links(cd, linked):
    original, rebuilt = method_links(cd), method_links(linked)
    # method_links verifies each nonzero index against the method name.
    # Keep moved references out of the strict matching count.
    shifts = Counter()
    for key, (owner, attr, index, flags) in original.items():
        if not index or key not in rebuilt:
            continue
        new_owner, new_attr, target, new_flags = rebuilt[key]
        if target and target != index and (owner, attr, flags) == (new_owner, new_attr, new_flags):
            shifts[target - index] += 1
    return dict(original=len(original), rebuilt=len(rebuilt),
                public_index_deltas=dict(shifts),
                linked=sum(bool(row[2]) for row in rebuilt.values()),
                matching=sum(rebuilt.get(key) == row for key, row in original.items()),
                changed=sorted(key for key, row in original.items() if rebuilt.get(key) != row),
                extra=sorted(rebuilt.keys() - original.keys()))


def compare_sources(cd, linked):
    """Keep source order and repetitions. Compare dates separately in compare_headers."""
    def paths(debug):
        return [(u['module'], u['segment'], [u['source']['path']] +
                 [h['path'] for h in u['headers']]) for u in debug.source_units()]

    original, rebuilt = paths(cd), paths(linked)
    # This later vendor header declares the Windows selector increment.
    # It is included after the original headers in ANIMATE only.
    expected = [(name, segment, files + ([r'C:\BORLANDC\INCLUDE\SEGDOS.H']
                 if name == 'ANIMATE' else [])) for name, segment, files in original]
    return dict(original=len(cd.sources)-1, rebuilt=len(linked.sources)-1,
                matching_modules=sum(a == b for a, b in zip(original, rebuilt)),
                matches_with_selector_header=expected == rebuilt)


def compare_publics(cd, linked, *, period=False):
    """Report name changes separately from import order, storage and type differences."""
    def entries(debug):
        result = {}
        for i in range(1, debug.public_count+1):
            row = debug.symbol(i)
            name, value, segment = row['name'], row['value'], row['segment']
            check(name not in result, f'Duplicate public symbol {name}')
            # For an imported ordinal the value indexes a DLL name. Adding
            # a string moves these indexes without changing any imports.
            if segment >= 0xc000:
                check(0 < value < len(debug.names), f'Invalid import name for {name}')
                value = debug.names[value]
            result[name] = (segment, value, row['flags'], row['type'])
        return result

    def imports(entries):
        # A method or static member can refer to a public by its position.
        # Compare targets there even when the compiler decorated the name.
        return {i: (value, segment & 0x3fff)
                for i, (segment, value, flags, kind) in enumerate(entries.values(), 1)
                if segment >= 0xc000}

    original, rebuilt = entries(cd), entries(linked)
    before, after = imports(original), imports(rebuilt)
    changed = {i: (before.get(i), after.get(i)) for i in sorted(before.keys() | after.keys())
               if before.get(i) != after.get(i)}
    slots = dict(original=len(before), rebuilt=len(after), changed=changed,
                 matching=sum(i not in changed for i in before))
    members = PERIOD_MEMBERS if period else MEMBER_NAMES
    aliases = {**members, **{cd_name: name for name, cd_name in EVENT_PUBLICS.items()}}
    if period:
        aliases['__AHINCR'] = '@__AHINCR$QV'
    order = {name: i for i, name in enumerate(rebuilt, 1)}
    renamed, moved, storage, types = {}, {}, [], {}
    exact = set()
    matched = 0
    for i, (name, record) in enumerate(original.items(), 1):
        actual = name if name in rebuilt else aliases.get(name, name)
        if actual not in rebuilt:
            storage.append(name)
            continue
        if actual != name:
            renamed[name] = actual
        if order[actual] != i:
            moved[name] = (i, order[actual])
        if rebuilt[actual][:3] != record[:3]:
            storage.append(name)
        if rebuilt[actual][3] != record[3]:
            types[name] = (record[3], rebuilt[actual][3])
        if actual == name and rebuilt[actual] == record:
            matched += 1
            # A resolved type or DLL name can look identical after an index
            # moves. Also compare the stored record in its original slot.
            if order[name] == i and cd.symbols[i] == linked.symbols[i]:
                exact.add(name)
    result = dict(original=len(original), rebuilt=len(rebuilt), matching_by_name=matched,
                  extra=sorted(rebuilt.keys() - original.keys() - set(renamed.values())),
                  renamed=renamed, changed_order=moved, missing_or_changed_storage=storage,
                  changed_types=types, import_slots=slots)
    if period:
        groups = dict(globals=set(PERIOD_MEMBERS), functions=set(EVENT_PUBLICS.values()),
                      selectors={'__AHSHIFT', '__AHINCR'})
        result['exact_records'] = len(exact)
        result['declaration_groups'] = {
            group: dict(original=len(names), matching=len(names & exact),
                        changed=sorted(names - exact))
            for group, names in groups.items()
        }
    return result


def compare_name_pool(cd, linked, publics):
    """Explain the change in string storage independently of the order of names."""
    def pool(debug):
        # NB02 uses one-based indexes and one terminating zero per Latin-1 name.
        names = Counter(debug.names[1:])
        start, end = debug.spans['names']
        check(sum((len(s) + 1) * n for s, n in names.items()) == end - start,
              'Incomplete NB02 name table')
        return names

    original, rebuilt = pool(cd), pool(linked)
    removed, added = original - rebuilt, rebuilt - original
    # A declaration can change spelling without changing the pool if another
    # symbol still uses the old name. Count only strings that actually changed.
    spelling = {}
    for old, new in publics['renamed'].items():
        if removed[old] and added[new]:
            spelling[old] = len(new) - len(old)
            removed[old] -= 1
            added[new] -= 1
    return dict(original=sum(original.values()), rebuilt=sum(rebuilt.values()),
                spelling_deltas=spelling, other_added=dict(+added), other_removed=dict(+removed))


def check_publics(rows, *, cd_names=False):
    check(rows['original'] == rows['rebuilt'] == 1009 and
          not rows['missing_or_changed_storage'], 'Changed public symbol or import target')
    aliases = {**MEMBER_NAMES, **{v: k for k, v in EVENT_PUBLICS.items()}}
    check(rows['renamed'] == ({} if cd_names else aliases), 'Changed public name map')
    check(not rows['changed_order'], f"Changed public symbol order: {rows['changed_order']}")
    check(set(rows['changed_types']) <= {'__AHSHIFT', '__AHINCR'},
          'Changed public symbol type')


def compare_raw_tables(cd, linked, reference, image):
    """Measure NB02 table lengths and exact contents before resolving any indexes."""
    tables = {}
    check(cd.spans.keys() == linked.spans.keys(), 'Different NB02 table inventories')
    for name, (a, end) in cd.spans.items():
        b, limit = linked.spans[name]
        tables[name] = dict(original_offset=a, rebuilt_offset=b, original_bytes=end-a,
                            rebuilt_bytes=limit-b, delta=(limit-b)-(end-a),
                            same_bytes=reference[a:end] == image[b:limit])
    check(sum(t['original_bytes'] for t in tables.values()) == len(reference)-cd.start and
          sum(t['rebuilt_bytes'] for t in tables.values()) == len(image)-linked.start,
          'Incomplete NB02 table accounting')
    return tables


def compare_coverage(cd, linked):
    """Compare the full compiler point tables, including order and repeated offsets."""
    original = cd.coverage()
    rebuilt = linked.coverage()
    return dict(original=len(cd.coverage_offsets)-1, rebuilt=len(linked.coverage_offsets)-1,
                identical_index=cd.coverage_index == linked.coverage_index,
                identical_offsets=cd.coverage_offsets == linked.coverage_offsets,
                changed_modules=[a['module'] for a, b in zip(original, rebuilt, strict=True)
                                 if a != b])


def compare_function_lines(original, rebuilt):
    """Count full line tables separately from matching code and relative layouts."""
    totals = Counter()
    functions = {}
    for name, function in original.items():
        before, after = function['lines'], rebuilt[name]['lines']
        totals['original_lines'] += len(before)
        totals['rebuilt_lines'] += len(after)
        shift = None
        if not before and not after:
            status = 'no_lines'
        elif not before or len(before) != len(after) or any(
                (a['source'], a['offset']) != (b['source'], b['offset'])
                for a, b in zip(before, after)):
            status = 'different_offsets_or_files'
        else:
            deltas = {b['line'] - a['line'] for a, b in zip(before, after)}
            if len(deltas) == 1:
                shift = deltas.pop()
                status = 'shifted' if shift else 'exact'
            else:
                status = 'same_offsets'
        totals[status] += 1
        # Retain individual differences when only the source spacing
        # changed. This lets us guard recovered lines in a partial table.
        moved = ([a['line'] for a, b in zip(before, after) if a['line'] != b['line']]
                 if status == 'same_offsets' else [])
        functions[name] = dict(source=before[0]['source'] if before else None,
                               original=len(before), rebuilt=len(after), status=status,
                               line_shift=shift, moved_lines=moved)
    return dict(totals=totals, functions=functions)


def compare_line_table(cd, linked):
    """Compare all physical rows, including the boundaries between source groups."""
    def locations(debug):
        for module, source, first, count in debug.groups[1:]:
            unit = debug.names[debug.modules[module][0]]
            filename = debug.names[debug.sources[source][0]]
            for line, offset in debug.lines[first:first+count]:
                yield unit, filename, line, offset

    before, after = cd.lines[1:], linked.lines[1:]
    bounds = lambda debug: [group[2:] for group in debug.groups[1:]]
    return dict(original=len(before), rebuilt=len(after),
                same_group_bounds=bounds(cd) == bounds(linked),
                matching_locations=sum(a == b for a, b in zip(locations(cd), locations(linked))),
                matching=sum(a == b for a, b in zip(before, after)),
                changes=[dict(row=i, original=list(a), rebuilt=list(b))
                         for i, (a, b) in enumerate(zip(before, after), 1) if a != b])


def compare_header_lines(cd, linked):
    """Compare inline bodies in link order, including their exact code offsets."""
    def groups(debug):
        order, records = [], []
        for owner, source, first, count in debug.groups[1:]:
            path = debug.names[debug.sources[source][0]]
            module = debug.names[debug.modules[owner][0]]
            order.append((module, path))
            if path.endswith('.H'):
                records.append((module, path, debug.lines[first:first+count]))
        return order, records

    source_order, original = groups(cd)
    linked_order, rebuilt = groups(linked)
    return dict(original_groups=len(source_order), rebuilt_groups=len(linked_order),
                same_group_order=source_order == linked_order,
                original=len(original), rebuilt=len(rebuilt),
                original_lines=sum(len(lines) for _, _, lines in original),
                rebuilt_lines=sum(len(lines) for _, _, lines in rebuilt),
                matching=sum(a == b for a, b in zip(original, rebuilt)),
                by_header=dict(Counter(path for _, path, _ in original)),
                changed=[(a[0], a[1], a[2][0][0], b[0], b[1], b[2][0][0])
                         for a, b in zip(original, rebuilt) if a != b])


def definition_order(before, after, common):
    """Compare the relative positions of identical definitions, including repetitions."""
    def retain(rows):
        remaining = common.copy()
        for row in rows:
            if remaining[row]:
                remaining[row] -= 1
                yield row

    original, rebuilt = list(retain(before)), list(retain(after))
    differences = Counter(left[0] for left, right in zip(original, rebuilt, strict=True)
                          if left != right)

    # The two event bounds occur before the other file constants in
    # the rebuild. Check that this is the entire difference in order.
    def without_bounds(rows):
        return [row for row in rows if not (
            row[0] == 'RNDEVENT' and row[3] in ('firstevent', 'lastevent'))]

    return dict(compared=len(original), matching=len(original) - differences.total(),
                displaced_by_module=dict(differences),
                same_except_event_bounds=without_bounds(original) == without_bounds(rebuilt))


def compare_headers(cd, linked, member_names=MEMBER_NAMES):
    """Compare recorded definitions, independent of symbol and type numbering."""
    def records(debug):
        return [(r['module'], r['source'], r['line'], r['name'], r['type'],
                 r['segment'], r['value'], r['flags']) for r in debug.symbol_lines()]

    def source_dates(debug, *, sdk):
        return Counter((unit['module'], item['path'], item['dos_timestamp'])
                       for unit in debug.source_units()
                       for item in (unit['source'], *unit['headers'])
                       if item['path'].startswith('C:\\BORLANDC\\INCLUDE\\') == sdk)

    before, after = records(cd), records(linked)
    original, rebuilt = Counter(before), Counter(after)
    matches = original & rebuilt
    # Constants are scalars in both images. For long values the segment
    # word stores the high half. Include both words and all repetitions.
    def by_header(rows, *, constants_only=False):
        counts = Counter()
        for key, count in rows.items():
            if key[1].endswith('.H') and (not constants_only or key[-1] == 5):
                counts[key[1]] += count
        return dict(counts)

    # Pair exact records first. For the rest, count names which occur
    # elsewhere in the same module with the same type, flags and storage.
    # A repeated variable can account for at most one record per occurrence.
    def without_location(rows):
        values = Counter()
        for (module, _, _, name, *details), count in rows.items():
            values[(module, name, *details)] += count
        return values

    missing = without_location(original - matches)
    additional = without_location(rebuilt - matches)
    displaced = missing & additional
    unmatched = missing - displaced

    # The CD's global data has source records. Borland emits the rebuilt
    # static members in the public table instead. Check those independently
    # without counting them as original names or source positions.
    public = Counter()
    for index in range(1, linked.public_count + 1):
        sym = linked.symbol(index)
        public[sym['name'], sym['type'], sym['segment'], sym['value'], sym['flags']] += 1
    members = {}
    for _, name, *details in unmatched.elements():
        member = member_names.get(name)
        if member:
            actual = name if public[(name, *details)] else member
            if public[(actual, *details)] == 1:
                members[name] = actual

    def implementations(rows):
        counts = Counter()
        for key, count in rows.items():
            if key[1].endswith('.CPP'):
                counts[key[1]] += count
        return dict(counts)

    # Check the identity of each missing definition. An improvement in
    # another routine must never conceal a newly displaced declaration.
    moved = sorted((source, line, name)
                   for _, source, line, name, *_ in (original - matches).elements()
                   if source in IMPLEMENTATIONS and name not in member_names)
    expected_sdk, actual_sdk = source_dates(cd, sdk=True), source_dates(linked, sdk=True)
    project, actual = source_dates(cd, sdk=False), source_dates(linked, sdk=False)
    selector_dates = [item['modified'] for unit in linked.source_units() for item in unit['headers']
                      if item['path'] == r'C:\BORLANDC\INCLUDE\SEGDOS.H']
    return dict(original_definitions=original.total(), rebuilt_definitions=rebuilt.total(),
                matching_definitions=matches.total(),
                definition_order=definition_order(before, after, matches),
                moved_implementation_definitions=moved,
                matching_except_location=displaced.total(),
                unmatched_definitions=sorted(unmatched.elements()),
                verified_static_members=members,
                original_by_header=by_header(original), rebuilt_by_header=by_header(rebuilt),
                matching_by_header=by_header(matches),
                original_by_implementation=implementations(original),
                matching_by_implementation=implementations(matches),
                original_constants=by_header(original, constants_only=True),
                rebuilt_constants=by_header(rebuilt, constants_only=True),
                matching_constants=by_header(matches, constants_only=True),
                selector_dates=selector_dates,
                original_project_files=project.total(), rebuilt_project_files=actual.total(),
                matching_project_files=(project & actual).total(),
                original_sdk_headers=expected_sdk.total(), rebuilt_sdk_headers=actual_sdk.total(),
                matching_sdk_headers=(expected_sdk & actual_sdk).total())


# CD function count, statement records, and implementation definitions.
# The disassembler also reports header bodies, checked separately below.
IMPLEMENTATIONS = {
    'ABOUT.CPP':    (1, 186, 24),
    'ANIMATE.CPP':  (10, 299, 31),
    'DEATH.CPP':    (2, 256, 25),
    'GB.CPP':       (3, 290, 33),
    'GENDLG.CPP':   (9, 225, 39),
    'GRAVES.CPP':   (5, 51, 9),
    'HUNTING.CPP':  (19, 919, 97),
    'INTRO.CPP':    (1, 119, 14),
    'LANDMARK.CPP': (3, 30, 9),
    'LEGENDS.CPP':  (9, 159, 38),
    'LOADSAVE.CPP': (5, 164, 42),
    'LOG.CPP':      (11, 145, 22),
    'MCIWRAP.CPP':  (8, 170, 11),
    'OREGON.CPP':   (39, 1118, 105),
    'OTCTRL.CPP':   (11, 168, 18),
    'RAFTING.CPP':  (13, 423, 54),
    'RIVER.CPP':    (17, 369, 13),
    'RIVMODEL.CPP': (8, 176, 36),
    'RNDEVENT.CPP': (92, 746, 127),
    'SCORE.CPP':    (2, 243, 22),
    'STORE.CPP':    (7, 554, 41),
    'STRTDATE.CPP': (2, 154, 10),
    'TITLE.CPP':    (5, 220, 18),
    'TRADE.CPP':    (4, 313, 34),
    'TRAVEL.CPP':   (53, 1294, 82),
    'TRDMODEL.CPP': (4, 84, 27),
    'TRVBOX.CPP':   (26, 463, 44),
    'TRVDLG.CPP':   (17, 1434, 160),
    'USERGAME.CPP': (22, 345, 64),
    'USERMSG.CPP':  (10, 196, 28),
    'WELCOME.CPP':  (2, 126, 11),
    'WHOAMI.CPP':   (5, 306, 38),
    'WILLVALL.CPP': (1, 106, 10),
}

def check_recovered_debug(report, *, cd_names=False, file_globals=False):
    """Check the recovered subset separately from the whole NB02 file."""
    local = report['lexical_debug']
    check(local['original_scopes'] == local['rebuilt_scopes'] == 1172 and
          not local['different_scope_counts'] and not local['different_scope_ranges'],
          'Changed scope boundaries or parents')
    check(local['original_locals'] == local['rebuilt_locals'] == 3225 and
          not local['different_local_symbols'], 'Changed ordered local declarations')
    check(local['same_module_ranges'], 'Changed module ranges')
    check(local['same_local_block_order'], 'Changed physical order of local symbol blocks')
    check(local['same_scope_metadata'], 'Changed scope metadata or public reference')
    check(local['same_builtin_types'], 'Changed built-in type records')
    check(local['matching_type_prefix'] >= 309, 'Changed initial type records')
    files = report['file_symbols']
    check(files['same_block_order'], 'Changed file or local symbol blocks')
    check(files['original'] == files['compared'] == files['matching'] == 9632 and
          files['owner_tags'] == (0 if file_globals else 76), 'Changed file symbol inventory')
    check(files['same_except_event_bounds'] and
          files['displaced_by_module'].get('RNDEVENT', 0) <= 42, 'Changed file symbol order')
    check_publics(report['public_symbols'], cd_names=cd_names or file_globals)
    classes = report['instance_fields']
    check(classes['original'] == classes['matching'] == 416,
          f"Changed class size or instance fields: {classes['missing']}")
    members = report['class_members']
    check(members['original'] == members['matching'] == 416 and
          members['original_members'] == 10215 and members['original_bases'] == 60,
          f"Changed member order, type or inheritance: {members['changed']}")
    check(members['original_methods'] == 5278 and members['different_method_forms'] == 0,
          'Changed method type record')
    links = report['method_links']
    check(links['original'] == links['rebuilt'] == links['matching'] == 3887 and
          links['linked'] == 1692, f"Changed method linkage: {links['changed']}")
    coverage = report['compiler_coverage']
    check(coverage['original'] == coverage['rebuilt'] == 8965 and
          coverage['identical_index'] and coverage['identical_offsets'] and
          not coverage['changed_modules'],
          f"Changed compiler coverage in {coverage['changed_modules']}")
    paths = report['source_paths']
    extra_header = int(not file_globals)
    check(paths['original'] == 393 and paths['rebuilt'] == 393 + extra_header and
          paths['matching_modules'] == 33 - extra_header and
          paths['matches_with_selector_header'] == bool(extra_header),
          'Changed module source path or header order')
    lines = report['header_lines']
    check(lines['original_groups'] == lines['rebuilt_groups'] == 193 and lines['same_group_order'],
          'Changed source line group order')
    check(lines['original'] == lines['rebuilt'] == lines['matching'] == 118 and
          lines['original_lines'] == lines['rebuilt_lines'] == 334,
          f"Changed inline header locations or offsets: {lines['changed'][:3]}")
    # Check the physical table too. Equal per-function slices alone
    # do not verify the starting row and length of each file group.
    table = report['line_table']
    check(table['same_group_bounds'], 'Changed source line group bounds')
    check(table['original'] == table['rebuilt'] == table['matching'] == 12185
          and not table['changes'],
          'Changed ordered line or instruction offset')
    raw = report['raw_tables']['lines']
    check(raw['same_bytes'] and raw['rebuilt_bytes'] == raw['original_bytes'] == 48740,
          'Changed physical source line table')
    functions = report['function_lines']['functions']
    for source, (count, records, _) in IMPLEMENTATIONS.items():
        rows = {n: f for n, f in functions.items() if f['source'] == source}
        changed = [n for n, f in rows.items() if f['status'] != 'exact']
        check(len(rows) == count and sum(f['original'] for f in rows.values()) == records and
              not changed,
              f'Changed {source} line records: {sorted(changed)}')
    headers = report['headers']
    check(headers['rebuilt_sdk_headers'] == 114 + extra_header and
          headers['original_sdk_headers'] == headers['matching_sdk_headers'] == 114,
          'Changed original SDK header path or timestamp')
    check(headers['selector_dates'] == ['1980-01-01T00:00:00'] * extra_header,
          'Changed compatibility header timestamp')
    check(headers['original_project_files'] == headers['rebuilt_project_files'] ==
          headers['matching_project_files'] == 279,
          'Changed original project source path or timestamp')
    # The reference image is hash checked. Derive the names from its
    # records so a dropped header cannot disappear from the comparison.
    expected = headers['original_by_header']
    check(sum(expected.values()) == 9479 and sum(headers['original_constants'].values()) == 6748,
          'Incomplete CD header inventory')
    sdk = {name: count for name, count in expected.items() if name.startswith('C:\\')}
    rebuilt_sdk = {name: count for name, count in headers['rebuilt_by_header'].items()
                   if name.startswith('C:\\')}
    check(sum(sdk.values()) == 2364 and sdk == rebuilt_sdk, 'Changed SDK definition counts')
    for name, count in expected.items():
        check(headers['matching_by_header'].get(name, 0) == count,
              f'Changed definition in {name}')
    check(headers['rebuilt_by_header'] == expected, 'Unexpected extra header definition')
    check(headers['matching_constants'] == headers['original_constants'],
          'Changed header constant')
    moved = [tuple(r) for r in headers['moved_implementation_definitions']]
    unmatched = headers['unmatched_definitions']
    renamed = Counter(row[0] + '.CPP' for row in unmatched)
    for source, (_, _, count) in IMPLEMENTATIONS.items():
        check(headers['original_by_implementation'].get(source) == count and
              headers['matching_by_implementation'].get(source, 0) == count - renamed[source] and
              not any(r[0] == source for r in moved),
              f'Changed definition in {source}')
    remaining = set() if file_globals else MEMBER_NAMES.keys()
    matched = 10815 - len(remaining)
    if file_globals:
        scopes = report['raw_tables']['scopes']
        check(scopes['same_bytes'] and scopes['original_bytes'] == scopes['rebuilt_bytes'] == 14064,
              'Changed physical scope table')
        check(all(report['raw_tables'][key]['original_offset'] ==
                  report['raw_tables'][key]['rebuilt_offset']
                  for key in ('sources', 'scopes', 'lines')), 'Changed source, scope or line offset')
        check(set(report['public_symbols']['changed_types']) <= {'__AHSHIFT'},
              'Changed imported selector type')
        check(members['rebuilt'] == 445 and members['owner_statics'] == 77
              and members['owner_typedefs'] == 2 and
              headers['rebuilt_definitions'] == report['browser']['entries'] == 10815,
              'Changed compiler global or class count')
    check(headers['original_definitions'] == 10815 and
          headers['matching_definitions'] == matched and not headers['matching_except_location'] and
          len(unmatched) == len(remaining) and {row[1] for row in unmatched} == remaining,
          'Changed definition beyond source file or line')
    expected_names = {name: name for name in remaining} if cd_names or file_globals else MEMBER_NAMES
    check(headers['verified_static_members'] == expected_names,
          'Changed type, flags or storage for a reconstructed static member')
    order = headers['definition_order']
    check(order['compared'] == matched and order['matching'] >= matched - 42 and
          order['same_except_event_bounds'], 'Changed definition order')


def compare(reference, image, *, browser=None, period=False):
    check(digest(reference) == CD_EXE, 'Unexpected Win16 CD EXE')
    original, cd = read_scopes(reference, False)
    rebuilt, debug = read_scopes(image, True, browser=browser is not None)
    check(original.keys() == rebuilt.keys(), 'Different debug scope names')
    rows = {}
    for name, old in original.items():
        new = rebuilt[name]
        a, b = old['file_offset'], new['file_offset']
        size = old['size']
        same_bytes = size == new['size'] and reference[a:a+size] == image[b:b+size]
        same_address = old['address'] == new['address']
        rows[name] = dict(original=old['address'], linked=new['address'], original_size=size,
                          linked_size=new['size'], same_address=same_address,
                          same_bytes=same_bytes, both=same_address and same_bytes)
    hits = [r for r in rows.values() if r['both']]
    result = dict(original_sha256=CD_EXE, image_sha256=digest(image), scopes=len(rows),
                same_address=sum(r['same_address'] for r in rows.values()),
                same_bytes=sum(r['same_bytes'] for r in rows.values()),
                same_address_and_bytes=len(hits), matching_bytes=sum(r['original_size'] for r in hits),
                lexical_debug=compare_debug(original, rebuilt), functions=rows)
    result['lexical_debug'].update(compare_scope_tables(cd, debug))
    members = PERIOD_MEMBERS if period else MEMBER_NAMES
    result['file_symbols'] = compare_file_symbols(cd, debug, members)
    result['public_symbols'] = compare_publics(cd, debug, period=period)
    result['instance_fields'] = compare_classes(cd, debug)
    result['class_members'] = compare_members(cd, debug)
    result['method_links'] = compare_method_links(cd, debug)
    if period:
        from check_bc31_types import period_types
        result['type_declarations'] = period_types(cd, debug)
        result['name_pool'] = compare_name_pool(cd, debug, result['public_symbols'])
    result['compiler_coverage'] = compare_coverage(cd, debug)
    result['raw_tables'] = compare_raw_tables(cd, debug, reference, image)
    result['source_paths'] = compare_sources(cd, debug)
    result['header_lines'] = compare_header_lines(cd, debug)
    result['line_table'] = compare_line_table(cd, debug)
    # The loader records are outside function scopes. Include all bytes up
    # to the CD debug boundary, even if the rebuilt boundary has moved.
    result['before_debug'] = dict(original=cd.start, rebuilt=debug.start,
        differences=sum(a != b for a, b in zip(reference[:cd.start], image))
                    + max(0, cd.start - len(image)))
    result['function_lines'] = compare_function_lines(original, rebuilt)
    if browser is not None:
        result['browser'] = verify_browser(debug, browser)
        result['headers'] = compare_headers(cd, debug, members)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path, help='Unmodified Borland 3.1 EXE')
    parser.add_argument('--period', action='store_true',
                        help='Check the staged sources beside the EXE and fail on any byte difference')
    parser.add_argument('--original', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--browser-dir', type=Path, help='Staged modules directory from a -R build')
    parser.add_argument('--cd-names', action='store_true',
                        help='Require the C names in the independent names link')
    parser.add_argument('--cd-globals', action='store_true',
                        help='Check the separate link with compiler-defined global storage')
    parser.add_argument('--require-recovered-debug', action='store_true',
                        help='Require original ordered locals, scopes and recovered header records')
    args = parser.parse_args()
    if args.period:
        if args.browser_dir or args.require_recovered_debug:
            parser.error('--period uses the EXE directory and compares the entire file')
        args.browser_dir = args.image.parent
    if (args.cd_names or args.cd_globals) and not args.require_recovered_debug:
        parser.error('--cd-names and --cd-globals need --require-recovered-debug')
    if args.require_recovered_debug and not args.browser_dir:
        parser.error('--require-recovered-debug needs --browser-dir')
    if args.report and args.report.suffix.lower() != '.json':
        parser.error('Expected JSON output path')
    check(not args.image.samefile(args.original), 'Supply a separate rebuilt image')
    reference, image = args.original.read_bytes(), args.image.read_bytes()
    report = compare(reference, image, browser=args.browser_dir, period=args.period)
    if args.period:
        from verify_cd_images import compare_bytes
        report['file'] = compare_bytes(reference, image)
    if args.require_recovered_debug:
        check_recovered_debug(report, cd_names=args.cd_names, file_globals=args.cd_globals)
        print('Matched 1,172 scopes, 3,225 ordered locals, all 416 recorded class field lists '
              'and all 9,479 original header definitions.')
        print('Matched 10,215 ordered class entries, 60 base classes, 393 source paths and dates '
              'and all 8,965 compiler coverage offsets.')
        print('Matched all 3,887 method continuation records including 1,692 public references.')
        print('Matched the order of all 193 source groups and all 334 line and offset pairs '
              'in 115 game and 3 SDK header groups.')
        counts = report['function_lines']['totals']
        table = report['line_table']
        print(f"Full line tables match for {counts['exact']} functions. "
              f"{table['matching']:,}/{table['original']:,} ordered line and offset pairs match.")
        files = report['file_symbols']
        displaced = sum(files['displaced_by_module'].values())
        print(f"{files['matching']:,} file symbols match, {displaced} differing positions. "
              f"{files['owner_tags']} extra class tags counted separately.")
        headers = report['headers']
        order = headers['definition_order']
        print(f"{headers['matching_definitions']:,} definitions match including file and line. "
              f"{order['matching']:,} of those retain their relative positions.")
        if headers['verified_static_members']:
            print(f"Verified {len(headers['verified_static_members'])} data symbols separately.")
        publics = report['public_symbols']
        print(f"{publics['rebuilt'] - len(publics['renamed']):,} matching public names, "
              f"{publics['matching_by_name']:,} including type, storage and flags.")
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+'\n', encoding='utf-8')
    print(f"{report['same_address']} at the original address, "
          f"{report['same_bytes']} with identical complete bodies.")
    print(f"{report['same_address_and_bytes']}/{report['scopes']} have both "
          f"({report['matching_bytes']} bytes). Check loader records separately.")
    if args.period:
        table = report['line_table']
        headers = report['headers']
        classes = report['class_members']
        prefix = report['before_debug']
        whole = report['file']
        print(f"{table['matching_locations']:,}/{table['original']:,} ordered statement records "
              f"match by module, file, line and code offset. Rebuilt count {table['rebuilt']:,}.")
        files = report['file_symbols']
        symbols = files['unfiltered']
        print(f"{symbols['matching']:,}/{files['original']:,} file symbols match in content. "
              f"{symbols['same_position']:,} at the same module position, "
              f"{symbols['lcs']:,} in relative order, {symbols['moved']} moved, "
              f"{symbols['missing']} missing, {symbols['extra']} extra "
              f"({files['owner_tags']} class tags).")
        print(f"{headers['matching_definitions']:,}/{headers['original_definitions']:,} definitions "
              f"including file and line. Rebuilt count {headers['rebuilt_definitions']:,}.")
        print(f"{classes['matching']}/{classes['original']} class member lists match. "
              f"Rebuilt count {classes['rebuilt']}.")
        if classes['static_index_deltas']:
            print(f"{classes['lists_with_only_static_indexes_changed']} lists differ only in "
                  f"{sum(classes['static_index_deltas'].values()):,} static symbol indexes.")
        links = report['method_links']
        print(f"{links['matching']:,}/{links['original']:,} method records match. "
              f"{sum(links['public_index_deltas'].values()):,} differ only in the public index.")
        types = report['type_declarations']['totals']
        print(f"{types['same_position']:,}/{types['original']:,} type signatures at the same "
              f"module position. {types['lcs']:,} in relative order by target name, "
              f"{types['displaced']} displaced, {types['missing']} missing, {types['extra']} extra.")
        publics = report['public_symbols']
        print(f"{publics['matching_by_name']:,}/{publics['original']:,} public symbols match "
              f"by name, type, storage and flags. Rebuilt count {publics['rebuilt']:,}.")
        groups = publics['declaration_groups']
        print(f"{publics['exact_records']:,}/{publics['original']:,} public records also match "
              "at the same index, including stored name and type indexes.")
        for key, label in [('globals', 'shared variables'), ('functions', 'C linkage functions'),
                           ('selectors', 'selector imports')]:
            group = groups[key]
            print(f"  {group['matching']}/{group['original']} {label}.")
        slots = publics['import_slots']
        print(f"{slots['matching']}/{slots['original']} imported DLLs and ordinals match at "
              f"their public indexes. Rebuilt count {slots['rebuilt']}.")
        names = report['name_pool']
        delta = report['raw_tables']['names']['delta']
        spelling = names['spelling_deltas']
        print(f"Name table {delta:+,} bytes. {len(spelling)} public name changes account for "
              f"{sum(spelling.values()):+,} bytes. Other strings account for "
              f"{delta - sum(spelling.values()):+,} bytes.")
        dates = headers['matching_project_files'] + headers['matching_sdk_headers']
        total = headers['original_project_files'] + headers['original_sdk_headers']
        print(f"{dates}/{total} module, filename and date combinations match. "
              f"Rebuilt count {report['browser']['sources']}.")
        print(f"{prefix['differences']:,} differences in the first {prefix['original']:,} bytes.")
        print(f"Whole file {whole['status']}. {whole['different_bytes']:,} differing bytes "
              f"including length difference {whole['length_delta']:+,}.")
        return int(not whole['exact'])


if __name__ == '__main__':
    raise SystemExit(main())
