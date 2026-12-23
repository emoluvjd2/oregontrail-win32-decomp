"""Read the Borland 3.10 debug records in the supplied Win16 OREGON.EXE.

Use decimal NE segment numbers and hexadecimal offsets (e.g. 34:0c7a).
All table indexes in the input are one-based. The named function extents here
are top-level debug scopes, which may exclude jump tables and padding.
"""
import argparse
from datetime import datetime
from functools import cached_property
import hashlib
import json
from pathlib import Path, PureWindowsPath
import struct


def require(valid, message):
    if not valid:
        raise ValueError(message)


class BorlandDebug:
    """Read the NB02/FB52 variant found in this NE image, without loading it."""

    def __init__(self, data, *, command_link=False, browser_link=False):
        self.sha256 = hashlib.sha256(data).hexdigest()
        require(len(data) >= 64 and data[:2] == b'MZ', 'Expected DOS executable')
        ne = struct.unpack_from('<I', data, 60)[0]
        require(ne + 64 <= len(data) and data[ne:ne+2] == b'NE', 'Expected NE header')
        self.data_segment = struct.unpack_from('<H', data, ne+0x0e)[0]
        self.segments = {}
        table = ne + struct.unpack_from('<H', data, ne + 0x22)[0]
        shift = struct.unpack_from('<H', data, ne + 0x32)[0]
        require(shift < 32, 'Bad NE segment alignment')
        segment_count = struct.unpack_from('<H', data, ne + 0x1c)[0]
        require(table + 8 * segment_count <= len(data), 'Truncated NE segment table')
        self.header_end = max(ne+64, table+8*segment_count)
        for index in range(1, segment_count + 1):
            sector, size, flags, _ = struct.unpack_from('<4H', data, table + 8*(index-1))
            if not flags & 1:
                self.segments[index] = (sector << shift, size or 65536)

        signature, length = struct.unpack_from('<4sI', data, len(data)-8)
        start = len(data) - length
        require(signature == b'NB02' and 0 <= start < len(data)-104 and
                data[start:start+4] == signature, 'Missing NB02 debug directory')
        self.start = start
        h = data[start+16:start+96]
        require(h[:4] == b'\xfb\x52\x10\x03', 'Expected Borland 3.10 records')

        def word(offset):
            return struct.unpack_from('<H', h, offset)[0]

        # Symbol and type records use name indexes. The strings follow the
        # binary tables and end immediately before the NB02 trailer.
        cursor = start + 96
        strings = cursor + struct.unpack_from('<I', h, 0x3e)[0]
        require(strings + struct.unpack_from('<I', h, 4)[0] == len(data)-8 and
                data[-9] == 0, 'Bad debug string table extent')
        self.names = [''] + data[strings:-9].decode('latin1').split('\0')
        require(len(self.names) == word(8)+1, 'Wrong number of debug strings')

        # Keep the exact on-disk spans for comparisons. Equal tables can
        # appear at different file offsets when an earlier one changes size.
        self.spans = {'directory': (start, start+16), 'header': (start+16, cursor)}

        def records(name, count_offset, layout):
            nonlocal cursor
            record = struct.Struct('<'+layout)
            end = cursor + word(count_offset)*record.size
            require(end <= strings, 'Debug records overrun the string table')
            self.spans[name] = (cursor, end)
            result = [None, *record.iter_unpack(data[cursor:end])]
            cursor = end
            return result

        self.public_count = word(0x10)
        self.symbols = records('symbols', 0x0e, '4HB')
        self.modules = records('modules', 0x12, '8H')
        self.sources = records('sources', 0x1a, 'HI')
        self.lines = records('lines', 0x18, '2H')
        self.scopes = records('scopes', 0x16, '6H')
        self.units = records('units', 0x1c, '8H')
        self.groups = records('groups', 0x1e, '4H')
        self.types = records('types', 0x0a, 'BHHBH')
        self.members = records('members', 0x0c, 'BHH')
        self.classes = records('classes', 0x30, '5HB')
        # Parent classes and the class ranges for scopes and modules precede
        # the coverage index. The last table after the browser entries holds
        # one zero dword per module in this image.
        self.parents = records('parents', 0x32, 'H')
        # Local dialog classes in TRVDLG make TLINK emit a class range for
        # every scope. BCC's -R independently adds browser references.
        self.browser_link = browser_link
        require(not browser_link or command_link, 'Expected a command-line browser build')
        scope_classes = len(self.scopes)-1
        if command_link:
            require(bool(word(0x42)) == browser_link, 'Unexpected browser profile in linked EXE')
        require(word(0x38) == scope_classes and word(0x3a) == len(self.modules)-1,
                'Inconsistent scope or module class counts')
        self.scope_classes = records('scope_classes', 0x38, '2H')
        self.module_classes = records('module_classes', 0x3a, '4H')
        # A module owns a consecutive block of classes. Even an empty scope
        # range has a first index. TRVDLG advances it within the module.
        require(len(self.units) == len(self.modules), 'Wrong number of debug units')
        next_class = next_scope = 1
        for unit, ranges in zip(self.units[1:], self.module_classes[1:]):
            first, count = ranges[2:]
            scope, length = unit[4:6]
            require(first == next_class and first+count <= len(self.classes),
                    'Invalid module class range')
            require(scope == next_scope and scope+length <= len(self.scopes),
                    'Invalid module scope range')
            next_class += count
            next_scope += length
            for index, size in self.scope_classes[scope:next_scope]:
                require(first <= index <= index+size <= next_class,
                        'Scope class range outside its module')
        require(next_class == len(self.classes) and next_scope == len(self.scopes),
                'Unassigned debug classes or scopes')
        self.coverage_index = records('coverage_index', 0x1c, 'H')
        self.coverage_offsets = records('coverage_offsets', 0x3c, 'H')
        self.browser = records('browser', 0x42, '3H')
        require(strings-cursor == 4*(len(self.modules)-1) and not any(data[cursor:strings]),
                'Unexpected data after browser records')
        self.spans['module_padding'] = (cursor, strings)
        self.spans['names'] = (strings, len(data)-8)
        self.spans['trailer'] = (len(data)-8, len(data))
        require(self.public_count < len(self.symbols), 'Bad public symbol count')
        require(all(n < len(self.names) and t < len(self.types)
                    for n, t, _, _, _ in self.symbols[1:]), 'Invalid symbol name or type')
        require(all(off+size <= start for off,size in self.segments.values()),
                'Code segment outside image')

    def source_units(self):
        """Return each module's source records in order, including indirect headers."""
        require(len(self.modules) == len(self.units), 'Mismatched compilation unit count')
        cursor = 1
        result = []
        for index, module in enumerate(self.modules[1:], 1):
            name_id, _, _, _, first, count, group, groups = module
            unit, segment, _, _, _, _, start, length = self.units[index]
            require(unit == index and segment in self.segments and 0 < name_id < len(self.names)
                    and (group, groups) == (start, length), 'Invalid compilation unit')
            name = self.names[name_id]
            require(first == cursor and count and first+count <= len(self.sources),
                    f'Invalid source range for {name}')
            require(group and groups and group+groups <= len(self.groups) and
                    all(owner == index and first <= source < first+count
                        for owner, source, _, _ in self.groups[group:group+groups]),
                    f'Line records outside source range for {name}')
            records = []
            for n, stamp in self.sources[first:first+count]:
                require(0 < n < len(self.names), f'Invalid source name for {name}')
                # BCW can record all ones when a header date is unavailable.
                # Keep the original word for comparison, even without a date.
                modified = None
                if stamp != 0xffffffff:
                    # DOS file times have two-second resolution and no time zone.
                    modified = datetime(1980 + (stamp >> 25), (stamp >> 21) & 15,
                                        (stamp >> 16) & 31, (stamp >> 11) & 31,
                                        (stamp >> 5) & 63, (stamp & 31) * 2).isoformat()
                records.append(dict(path=self.names[n], dos_timestamp=stamp, modified=modified))
            require(records[0]['path'] == name + '.CPP', f'Wrong source for {name}')
            result.append(dict(module=name, segment=segment, source=records[0], headers=records[1:]))
            cursor += count
        require(cursor == len(self.sources), 'Unassigned source records')
        return result

    def symbol_lines(self):
        """Resolve browser entries by symbol ordinal, including repeated header names."""
        units = self.source_units()
        sources = {}
        owners = {}
        # Each module owns the locals in its scopes followed by its file symbols.
        # Public data belongs to the module's own source. Earlier -R
        # builds included split implementation files from SRC instead.
        next_symbol = self.public_count + 1
        for i, module in enumerate(self.modules[1:], 1):
            _, _, first, count, source, files, _, _ = module
            sources.update((n, i) for n in range(source, source+files))
            start, length = self.units[i][4:6]
            require(start and start+length <= len(self.scopes), 'Invalid scope range')
            ranges = [(self.scopes[j][0], self.scopes[j][1], j)
                      for j in range(start, start+length) if self.scopes[j][1]]
            for pos, size, scope in sorted(ranges) + [(first, count, None)]:
                require(pos == next_symbol and pos+size <= len(self.symbols),
                        'Invalid symbol range in compilation unit')
                owners.update((n, (i, scope)) for n in range(pos, pos+size))
                next_symbol += size
        require(next_symbol == len(self.symbols), 'Unassigned symbols')
        previous = 0
        result = []
        for symbol, source, line in self.browser[1:]:
            require(previous < symbol < len(self.symbols) and source in sources and line,
                    'Invalid browser record')
            previous = symbol
            module = sources[source]
            public = symbol <= self.public_count
            if public:
                if self.browser_link and source != self.modules[module][4]:
                    path = PureWindowsPath(self.names[self.sources[source][0]])
                    require(path.parent == PureWindowsPath('SRC') and path.suffix == '.CPP',
                            'Invalid public definition file')
                else:
                    require(source == self.modules[module][4], 'Invalid public symbol source')
                require(self.symbols[symbol][3] == self.data_segment, 'Invalid public symbol source')
                scope = None
            else:
                owner, scope = owners[symbol]
                require(owner == module, 'Symbol and source belong to different modules')
            record = self.symbol(symbol)
            require(record['name'], 'Missing browser symbol name')
            result.append(dict(**record, public=public, scope_id=scope,
                               module=units[module-1]['module'], source_id=source,
                               source=self.names[self.sources[source][0]], line=line))
        return result

    def coverage(self):
        """Return the recorded coverage points in linker order, grouped by unit."""
        units = self.source_units()
        starts = [n for n, in self.coverage_index[1:]] + [len(self.coverage_offsets)]
        require(starts[0] == 1, 'Invalid first coverage index')
        result = []
        for i, unit in enumerate(units, 1):
            first, end = starts[i-1:i+1]
            segment = unit['segment']
            base, size = self.units[i][2:4]
            require(first < end <= len(self.coverage_offsets) and
                    base+size <= self.segments[segment][1], 'Invalid coverage range')
            offsets = [n for n, in self.coverage_offsets[first:end]]
            # USERMSG has a late run at a lower address. Preserve its order.
            require(offsets[0] == base and all(base <= n < base+size for n in offsets),
                    'Coverage offset outside compilation unit')
            result.append(dict(module=unit['module'], segment=segment, offsets=offsets))
        return result

    def describe(self, index, depth=0):
        if not index or depth > 8:
            return '?'
        require(0 < index < len(self.types), 'Invalid type reference')
        tag, name, size, qualifier, target = self.types[index]
        primitive = {1: 'void', 2: 'signed char', 4: 'int16', 6: 'int32', 8: 'uint8',
                     10: 'uint16', 12: 'uint32', 14: 'float', 15: 'double'}
        if index in primitive:
            return primitive[index]
        if tag in (0x1e, 0x22, 0x2e):
            return self.names[name] or f'anonymous#{index}'
        if tag in (0x23, 0x2d):
            return 'function returning ' + self.describe(target, depth+1)
        if tag in (0x15, 0x16, 0x35):
            ref = self.describe(target, depth+1)
            marker = {0x15: ' near *', 0x16: ' far *', 0x35: ' far &'}[tag]
            if tag == 0x16 and qualifier == 1:
                marker = ' huge *'
            return ref + marker
        if tag == 0x1a and 0 < target < len(self.types):
            width = self.types[target][2]
            count = str(size//width) if width and size % width == 0 else ''
            element = self.describe(target, depth+1)
            # A nested array's outer dimension is the first C++ subscript.
            base, bracket, remainder = element.partition('[')
            return f'{base}[{count}]{bracket}{remainder}'
        return f'type#{index}'

    def symbol(self, index):
        n, t, offset, seg, flags = self.symbols[index]
        return dict(id=index, name=self.names[n], type_id=t, type=self.describe(t),
                    value=offset, segment=seg, flags=flags)

    def class_info(self, index):
        _, _, first, name, _, _ = self.classes[index]
        return self.aggregate(index, first, name)

    def aggregate(self, index, first, name):
        require(0 < first < len(self.members), 'Bad member index')
        require(name < len(self.names), 'Invalid aggregate name')
        fields = []
        for pos in range(first, len(self.members)):
            flags, n, t = self.members[pos]
            if flags == 0xc0:
                return dict(id=index, name=self.names[name], size=n, fields=fields)
            # Only instance fields. Inheritance, static members and member
            # functions have distinct record forms. No offsets are inferred.
            if flags == 0:
                require(n < len(self.names), 'Invalid field name')
                fields.append(dict(name=self.names[n], type_id=t, type=self.describe(t)))
        raise ValueError('Unterminated member list')

    def enum_info(self, index):
        # The 16-bit enum type has a second slot containing its range
        # and first member index. Here a member's final word is its
        # numeric value, rather than a type index as in a struct.
        require(0 < index < len(self.types)-1, 'Bad enum record')
        tag, name, size, _, _ = self.types[index]
        require(tag == 0x22 and name < len(self.names) and size == 2,
                'Unsupported enum type')
        continuation = struct.pack('<BHHBH', *self.types[index+1])
        lower, upper, first = struct.unpack_from('<hhH', continuation)
        require(0 < first < len(self.members), 'Bad enum member index')
        values = []
        for flags, n, value in self.members[first:]:
            value = value - 65536 if value >= 32768 else value
            require(flags in (0, 0x80) and 0 < n < len(self.names)
                    and lower <= value <= upper, 'Invalid enum member')
            values.append(dict(name=self.names[n], value=value))
            if flags == 0x80:
                return dict(id=index, name=self.names[name], size=size, values=values)
        raise ValueError('Unterminated enum member list')

    def structures(self):
        # Some type records span multiple slots. Follow references to the
        # initial slots so continuation bytes cannot be mistaken for structs.
        pending = {s[1] for s in self.symbols[1:]}
        pending.update(t for flags, _, t in self.members[1:] if flags == 0)
        visited = set()
        while pending:
            index = pending.pop()
            if not index or index in visited:
                continue
            require(index < len(self.types), 'Bad field or symbol type')
            visited.add(index)
            tag, name, size, _, target = self.types[index]
            if tag in (0x15, 0x16, 0x1a, 0x23, 0x2d, 0x35):
                pending.add(target)
            elif tag == 0x1e:
                record = self.aggregate(index, target, name)
                require(size == record['size'], 'Struct size disagrees with member list')
                yield record

    @cached_property
    def indexed_functions(self):
        """Read-only scopes for repeated queries on the same debug tables."""
        return tuple(self.functions())

    def functions(self):
        by_entry = {}
        for index in range(1, self.public_count+1):
            _, _, offset, segment, _ = self.symbols[index]
            by_entry.setdefault((segment, offset), []).append(index)
        for unit, segment, base, size, first, count, group, n_groups in self.units[1:]:
            require(segment in self.segments and 0 < unit < len(self.modules),
                    'Invalid unit or code segment')
            require(first and first+count <= len(self.scopes) and
                    group and group+n_groups <= len(self.groups), 'Invalid unit extent')
            fileoff, length = self.segments[segment]
            require(base + size <= length, 'Debug code exceeds NE segment')
            module = self.names[self.modules[unit][0]]
            lines = []
            for g in range(group, group+n_groups):
                owner, source, row, n_lines = self.groups[g]
                require(owner == unit and 0 < source < len(self.sources) and
                        row and row+n_lines <= len(self.lines),
                        'Invalid line run')
                filename = PureWindowsPath(self.names[self.sources[source][0]]).name
                for line, off in self.lines[row:row+n_lines]:
                    lines.append(dict(source=filename, line=line, offset=off))
            roots = {}
            for i in range(first, first+count):
                start, n, parent, public, off, span = self.scopes[i]
                require(base <= off <= off+span <= base+size and
                        (not n or (start and start+n <= len(self.symbols))),
                        'Out-of-range debug scope')
                if not parent:
                    ids = by_entry.get((segment,off), [])
                    if public:
                        require(public in ids, 'Scope and public entry disagree')
                    elif len(ids) == 1:
                        public = ids[0]
                    ref = self.symbol(public) if public else {}
                    roots[i] = dict(address=f'{segment}:{off:04x}', segment=segment,
                                    offset=off, file_offset=fileoff+off, size=span,
                                    module=module, symbol=ref,
                                    lines=[x for x in lines if off <= x['offset'] < off+span],
                                    scopes=[])
                else:
                    require(first <= parent < i, 'Invalid lexical parent')
                    p_off,p_len = self.scopes[parent][-2:]
                    require(p_off <= off <= off+span <= p_off+p_len,
                            'Scope outside lexical parent')
                    roots[i] = roots[parent]
                roots[i]['scopes'].append(dict(id=i, parent=parent, offset=off,
                    size=span, symbols=[self.symbol(k) for k in range(start,start+n)]))
            for i, function in roots.items():
                if not self.scopes[i][2]:
                    yield function


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', type=Path)
    view = parser.add_mutually_exclusive_group()
    view.add_argument('--sources', action='store_true',
                      help='Show source paths and DOS file timestamps by compilation unit')
    view.add_argument('--symbol-lines', action='store_true',
                      help='Show symbols with source paths and lines from the browser table')
    view.add_argument('--coverage', action='store_true',
                      help='Show coverage offsets by compilation unit')
    parser.add_argument('addresses', nargs='*', help='e.g. 34:0c7a 27:09ab')
    args = parser.parse_args()
    db = BorlandDebug(args.exe.read_bytes())
    if args.sources or args.symbol_lines or args.coverage:
        if args.addresses:
            parser.error('Choose either a table or function addresses')
        if args.symbol_lines:
            result = dict(symbols=db.symbol_lines())
        elif args.coverage:
            result = dict(units=db.coverage())
        else:
            result = dict(units=db.source_units())
        print(json.dumps(dict(sha256=db.sha256, **result), indent=2))
        return
    functions = {f['address']: f for f in db.functions()}
    if args.addresses:
        requested = [a.lower() for a in args.addresses]
        if any(a not in functions for a in requested):
            parser.error('No corresponding Win16 debug scope for one or more addresses')
        functions = {a:functions[a] for a in requested}
    result = dict(sha256=db.sha256, debug_offset=db.start, functions=functions)
    if not args.addresses:
        result['publics'] = [db.symbol(i) for i in range(1, db.public_count+1)]
        result['classes'] = [db.class_info(i) for i in range(1, len(db.classes))]
        result['structs'] = sorted(db.structures(), key=lambda record: record['id'])
        enum_types = {t for _, t, _, _, _ in db.symbols[1:] if t and db.types[t][0] == 0x22}
        result['enums'] = [db.enum_info(i) for i in sorted(enum_types)]
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    try:
        main()
    except (ValueError, IndexError, OSError, struct.error) as error:
        raise SystemExit(f'Cannot read Win16 debug records: {error}') from error
