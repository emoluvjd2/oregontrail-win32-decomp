"""Emit C declarations for the Win16 globals link, before running TLINK.

The source uses static members to declare shared storage without defining
it a second time. Name binding already gives those references C linkage.
Here we give the debugger the same view. Work only on the Borland COMENT
records of private link inputs. This stage has no image or CD input.
"""
from dataclasses import dataclass
import struct

from check_bc31_types import GLOBAL_CONSUMERS, NESTED_MEMBERS, OWNER_TYPEDEFS
from link_dll_omf import Reader
from match_win16 import MEMBER_NAMES, check, digest, omf_records


COMENT, EXTDEF, PUBDEF = 0x88, 0x8c, 0x90
EXTERNAL, PUBLIC, MEMBERS, TYPE, ENUM_VALUES, SYMBOLS, INLINE, CLASS_INFO = (
    0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe6, 0xec, 0xed)
STRUCT, ENUM, FUNCTION, METHOD, CLASS, ARRAY = 0x1e, 0x22, 0x23, 0x2d, 0x2e, 0x1a
STATIC, ALIAS, END = 0x60, 0x71, 0xc0
FIRST = 24  # The first 23 types are common to all compilation units.


def index(n):
    check(0 <= n < 0x8000, 'Invalid OMF index')
    return bytes([n]) if n < 128 else struct.pack('>H', 0x8000 | n)


def record(kind, data):
    body = struct.pack('<BH', kind, len(data)+1) + data
    return body + bytes([-sum(body) & 255])


def comments(records):
    for pos, (kind, data) in enumerate(records):
        if kind == COMENT:
            check(data[0] == 0, 'Unexpected Borland comment flags')
            yield pos, data[1], Reader(data[2:])


@dataclass(frozen=True)
class Field:
    name: str
    kind: int
    type_id: int | None
    prefix: bytes
    suffix: bytes

    def encode(self, types):
        ref = b'' if self.type_id is None else index(types[self.type_id])
        return self.prefix + ref + self.suffix


def fields(r, tag):
    """Decode the BC3.1 subset. Keep values, offsets and source locations together."""
    while r.more():
        start = r.pos
        if tag == MEMBERS:
            role = r.byte()
            if role in (0x40, END):  # Base offset or aggregate size.
                r.take(4)
                yield Field('', role, None, r.data[start:r.pos], b'')
                continue
            check(role in (0, 0x48, 0x49, 0x4a, 0x4c, STATIC, ALIAS), 'Unknown BC member')
            name = r.name()
        else:
            name = r.name()
        prefix = r.data[start:r.pos]
        target = r.index()
        tail = r.pos
        if tag == SYMBOLS:
            role = r.byte()
            if role == 0:  # Static address
                r.index()
                r.index()
                r.u16()
            elif role in (2, 10):
                r.u16()
            elif role in (4, 12):
                r.byte()
            elif role == 5:
                r.take(4)
            else:
                check(role in (6, 7), 'Unknown BC local symbol')
            if r.index():
                r.u16()
        yield Field(name, role, target, prefix, r.data[tail:r.pos])


@dataclass(frozen=True)
class Declaration:
    name: str
    size: int
    kind: int
    detail: bytes
    pos: int

    def target(self):
        return Reader(self.detail).index()

    def slots(self):
        return 2 if self.kind in (ENUM, METHOD) else 1

    def encode(self, types, members, classes):
        r = Reader(self.detail)
        if self.kind == CLASS:
            ref = index(classes[r.index()])
        elif self.kind == ENUM:
            ref = r.take(5) + index(members[r.index()])
        elif self.kind == STRUCT:
            ref = index(members[r.index()])
        else:
            check(self.kind in (0x15, 0x16, ARRAY, FUNCTION, METHOD, 0x35), 'Unknown BC type')
            ref = index(types[r.index()])
            if self.kind == METHOD:
                ref += r.take(2) + index(types[r.index()])
        return ref + r.data[r.pos:]


def declarations(records):
    types, classes, publics, imports, blocks = {}, {}, {}, {}, {}
    member = 1
    for pos, tag, r in comments(records):
        if tag == TYPE:
            key = r.index()
            name, size, kind = r.name(), r.u16(), r.byte()
            check(key not in types, 'Duplicate type')
            types[key] = Declaration(name, size, kind, r.data[r.pos:], pos)
        elif tag == CLASS_INFO:
            check(r.byte() == 0, 'Bad class header')
            key = r.index()
            check(key not in classes and r.u16() == 0, 'Unexpected class header')
            classes[key] = (r.index(), pos)
        elif tag in (MEMBERS, ENUM_VALUES):
            if tag == MEMBERS:
                group = list(fields(r, tag))
                check(group[-1].kind == END, 'Unterminated member list')
                length = len(group)
            else:
                length = 0
                while r.more():
                    r.byte()
                    r.name()
                    r.u16()
                    length += 1
            blocks[member] = (pos, length)
            member += length
    # Types may intervene between the linker name and its type annotation.
    pending = None
    for pos, (kind, data) in enumerate(records):
        if kind in (EXTDEF, PUBDEF):
            r = Reader(data)
            if kind == PUBDEF:
                r.index()
                r.index()
            pending = kind, r.name()
        elif kind == COMENT and data[1] in (EXTERNAL, PUBLIC):
            check(pending is not None, 'Missing linker symbol')
            expected, name = pending
            check((expected == EXTDEF) == (data[1] == EXTERNAL), 'Mismatched BC symbol')
            target = imports if expected == EXTDEF else publics
            target[name] = Reader(data[2:]).index()
            pending = None
    return types, classes, blocks, publics, imports


def storage(group, types, imports):
    """Only a matching typed import permits a declaration to leave its owner."""
    shared = []
    for field in group[:-1]:
        if field.kind == ALIAS:
            t = types[field.type_id]
            check(field.name in ('Main', 'CLandmark') and t.kind == CLASS
                  and field.name == t.name, 'Unexpected nested typedef')
        else:
            check(field.kind == STATIC and (field.name in MEMBER_NAMES or field.name == '__AHINCR')
                  and imports.get(field.name) == field.type_id, 'Unpaired storage declaration')
            shared.append(field.name)
    check(shared and len(shared) == len(set(shared)), 'Missing or duplicate storage')
    return shared


def check_group(module, group, shared):
    candidates = ['@' + label + '@Data' for label in GLOBAL_CONSUMERS.get(module.upper(), '').split()]
    names = [key for key in candidates if NESTED_MEMBERS[key] == shared]
    check(len(names) == 1, f'Unexpected shared storage in {module}')
    aliases = [(i, field.name) for i, field in enumerate(group) if field.kind == ALIAS]
    rule = OWNER_TYPEDEFS.get(names[0])
    check(aliases == ([rule[1:3]] if rule else []), f'Unexpected aliases in {module}')
    return names[0]


def before(order, key, anchor):
    order.remove(key)
    order.insert(order.index(anchor), key)


def declaration_order(module, order, aggregates, types, publics):
    """BC allocates public types in reverse declaration order within the unit."""
    if module == 'rndevent':
        # The current event belongs beside its class declaration in RNDEVENT.H,
        # before the event API. Its storage stays in RNDEVENT.CPP.
        current = publics['_currentevent']
        check(types[current].name == 'CurrentEvent', 'Unexpected event declaration')
        order.remove(current)
        order.insert(order.index(publics['_initevents'])+1, current)
    if module == 'oregon':
        # Bind the path at the ident declaration and the wave parameters
        # at the application boundary. The latter also owns a member list.
        path, wave = publics['_exe_path'], publics['_mci_open']
        check(types[path].kind == ARRAY and types[path].size == 80
              and types[wave].name == 'tagMCI_WAVE_OPEN_PARMS', 'Unexpected audio declarations')
        before(order, path, publics['@DisplayIdent$qui'])
        before(order, wave, publics['WINMAIN'])
        main = next(t for t in types.values() if t.name == 'Main' and t.kind == CLASS)
        wave_members = types[wave].target()
        main_members = aggregates[main.target()][0]
        return wave_members, main_members


def event_constants(group):
    # The bounds have both storage and compile-time uses. In the C view
    # they are declared with the range, immediately after eventtypes.
    names = [s.name for s in group]
    if 'firstevent' not in names:
        return
    pos = names.index('lastevent')
    pair = group[pos:pos+2]
    check(names[pos:pos+2] == ['lastevent', 'firstevent'] and all(s.kind == 5 for s in pair),
          'Unexpected event constants')
    del group[pos:pos+2]
    anchor = next(i for i, s in enumerate(group) if s.name == 'eventtypes')
    group[anchor:anchor] = pair


def class_info(r, members, classes):
    data = r.take(1) + index(classes[r.index()]) + r.take(2) + index(members[r.index()])
    flags, count = r.byte(), r.byte()
    data += bytes([flags, count])
    for _ in range(count):
        data += index(classes[r.index()]) + r.take(1)
    check(not r.more(), 'Unexpected base class data')
    return data


def selector_types(records, types, imports):
    # Both SDK constants are LPWORD. The implicit huge-pointer helper
    # gets a separate function signature even though its only uses are
    # data offsets. stage_selectors has already verified those relocations.
    alias = [f.type_id for _, tag, r in comments(records) if tag == SYMBOLS
             for f in fields(r, tag) if f.kind == 6 and f.name == 'LPWORD']
    helper, pointer = imports['__AHSHIFT'], imports['__AHINCR']
    shift = types[helper]
    check(shift.kind == FUNCTION and not shift.name and shift.size == 0
          and shift.target() == 4 and shift.detail[1:] == bytes([5, 0])
          and types[pointer].kind == 0x16 and types[pointer].target() == 10
          and alias == [pointer] and [name for name, t in imports.items() if t == helper]
          == ['__AHSHIFT'], 'Unexpected selector types')
    return helper, pointer


def stable_records(obj):
    """All non-declaration records must survive in order, including every fixup."""
    typed = {TYPE, CLASS_INFO, MEMBERS, PUBLIC, EXTERNAL, INLINE, SYMBOLS}
    return [(k, v) for k, v in omf_records(obj) if k != COMENT or v[1] not in typed]


def bind(obj, module):
    records = list(omf_records(obj))
    types, classes, blocks, publics, imports = declarations(records)
    skip = set()
    groups = {}
    omitted = set()
    owners = set()
    for key, decl in types.items():
        if decl.kind != CLASS or decl.name:
            continue
        owner = decl.target()
        first, info = classes[owner]
        pos, length = blocks[first]
        group = list(fields(Reader(records[pos][1][2:]), MEMBERS))
        check(decl.size == 1 and records[info][1][-2:] == b'\x0d\x00', 'Non-storage class')
        shared = storage(group, types, imports)
        label = check_group(module, group, shared)
        check(label not in groups and group[-1].suffix == b'' and
              int.from_bytes(group[-1].prefix[1:], 'little') == decl.size,
              f'Invalid storage group in {module}')
        groups[label] = shared
        skip.update((decl.pos, info, pos))
        omitted.add(key)
        owners.add(owner)
    check(len(groups) == len(GLOBAL_CONSUMERS.get(module.upper(), '').split()),
          f'Incomplete storage groups in {module}')
    if not groups:
        return obj, {}
    if module == 'animate':
        helper, pointer = selector_types(records, types, imports)
        skip.add(types[helper].pos)
        omitted.add(helper)
    order = sorted(types.keys() - omitted)
    move = declaration_order(module, order, classes, types, publics)
    # TLINK allocates type slots by index, class slots by class number,
    # and member lists by physical order. Renumber the three spaces separately.
    type_ids = {i: i for i in range(FIRST)}
    cursor = FIRST
    for key in order:
        type_ids[key] = cursor
        cursor += types[key].slots()
    if module == 'animate':
        type_ids[helper] = type_ids[pointer]
    class_ids = {k:i for i, k in enumerate(sorted(classes.keys() - owners), 1)}
    member_order = [k for k, (p, _) in blocks.items() if p not in skip]
    if move:
        wave, main = move
        check(member_order.index(wave)+1 == member_order.index(main), 'Nonadjacent member lists')
        before(member_order, main, wave)
    member_ids = {}
    cursor = 1
    for key in member_order:
        member_ids[key] = cursor
        cursor += blocks[key][1]
    staged = records.copy()
    for pos, tag, r in comments(records):
        if pos in skip:
            continue
        data = records[pos][1]
        if tag == TYPE:
            key = r.index()
            start = r.pos
            r.name()
            r.take(3)
            body = index(type_ids[key]) + r.data[start:r.pos]
            body += types[key].encode(type_ids, member_ids, class_ids)
        elif tag == CLASS_INFO:
            body = class_info(r, member_ids, class_ids)
        elif tag in (PUBLIC, EXTERNAL, INLINE):
            if tag == INLINE:
                r.name()
            body = r.data[:r.pos] + index(type_ids[r.index()]) + r.data[r.pos:]
        elif tag in (MEMBERS, SYMBOLS):
            group = list(fields(r, tag))
            if module == 'rndevent' and tag == SYMBOLS:
                event_constants(group)
            body = b''.join(f.encode(type_ids) for f in group)
        else:
            continue
        staged[pos] = COMENT, data[:2] + body
    if move:
        a, b = blocks[wave][0], blocks[main][0]
        staged[a], staged[b] = staged[b], staged[a]
    linked = b''.join(record(k, v) for i, (k, v) in enumerate(staged) if i not in skip)
    check(stable_records(linked) == stable_records(obj), f'Changed program records in {module}')
    return linked, groups


def stage_declarations(folder, modules):
    """Run after name and selector binding on a fresh private copy of each object."""
    objects = {}
    for module in modules:
        path = folder/(module + '.obj')
        original = path.read_bytes()
        staged, groups = bind(original, module)
        if groups:
            objects[module] = dict(before=digest(original), after=digest(staged), groups=groups)
            path.write_bytes(staged)
    groups = [fields for obj in objects.values() for fields in obj['groups'].values()]
    check(len(objects) == 24 and len(groups) == 29 and sum(map(len, groups)) == 77,
          'Incomplete C declaration bindings')
    return objects
