"""Link the 16-bit OMF subset used by the OREGONSP DLL.

The caller chooses object order and supplies KERNEL ordinals from IMPORT.LIB.
Segment numbers are one-based. Relocations are in NE order (BBHHH).
"""

from dataclasses import dataclass, field
import struct

from match_win16 import check, omf_index, omf_records, word


@dataclass
class LinkedDll:
    segments: dict[int, bytes]
    relocations: dict[int, list[tuple[int, int, int, int, int]]]
    symbols: dict[str, tuple[int, int]]
    entry: tuple[int, int]


class Reader:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def more(self):
        return self.pos < len(self.data)

    def take(self, size):
        start = self.pos
        self.pos += size
        check(self.pos <= len(self.data), 'Truncated OMF field')
        return self.data[start:self.pos]

    def byte(self):
        return self.take(1)[0]

    def u16(self):
        return word(self.take(2), 0)

    def name(self):
        return self.take(self.byte()).decode('ascii')

    def index(self):
        value, self.pos = omf_index(self.data, self.pos)
        return value


@dataclass
class Part:
    name: str
    category: str
    alignment: int
    data: bytearray
    segment: int = 0
    offset: int = 0
    written: int = 0


@dataclass
class Module:
    parts: dict[int, Part] = field(default_factory=dict)
    names: dict[int, str] = field(default_factory=dict)
    references: dict[int, str] = field(default_factory=dict)
    publics: dict[str, tuple[int, int]] = field(default_factory=dict)
    commons: dict[str, int] = field(default_factory=dict)
    fixups: list = field(default_factory=list)
    group: set[int] = field(default_factory=set)
    entry: tuple = ()


def iterated_data(reader, limit, depth=0):
    """Expand the nested LIDATA repetitions in the startup object's NULL segment."""
    repeat, children = reader.u16(), reader.u16()
    check(repeat and depth <= 2, 'Invalid or unsupported OMF repetition')
    if children:
        block = bytearray()
        for _ in range(children):
            block.extend(iterated_data(reader, limit - len(block), depth + 1))
    else:
        block = reader.take(reader.byte())
    check(0 < len(block)*repeat <= limit, 'OMF repetition exceeds segment')
    return block * repeat


OFFSET, SELECTOR, FAR_POINTER = 1, 2, 3
SEGMENT, GROUP, SYMBOL = 0, 1, 2


def read_fixups(module, reader, part, start, size):
    # No threads or explicit target displacements occur in these FIXUPP records.
    while reader.more():
        loc, low, spec = reader.byte(), reader.byte(), reader.byte()
        form = (loc >> 2) & 15
        check(loc & 0xc0 == 0xc0 and form in (OFFSET, SELECTOR, FAR_POINTER),
              'Expected a segment-relative 16-bit OMF fixup')
        pos = ((loc & 3) << 8) | low
        check(pos + (4 if form == FAR_POINTER else 2) <= size, 'Fixup outside LEDATA')
        methods = {OFFSET: (0x14, 0x16, 0x56), SELECTOR: (0x14, 0x55),
                   FAR_POINTER: (0x54, 0x56)}
        check(spec in methods[form], 'Unexpected OMF fixup methods')
        framed = spec >> 4 == GROUP
        if framed:
            check(reader.index() == 1, 'Expected DGROUP frame')
        method, target = spec & 3, reader.index()
        if method == SEGMENT:
            check(target in module.parts, 'Invalid OMF target segment')
        if method == SYMBOL:
            check(target in module.references, 'Invalid OMF target symbol')
        module.fixups.append((part, start + pos, form, framed, method, target))


def parse_object(data):
    module = Module()
    block = None
    for kind, payload in omf_records(data):
        reader = Reader(payload)
        if kind == 0x9c:  # FIXUPP
            check(block is not None, 'FIXUPP without preceding LEDATA')
            read_fixups(module, reader, *block)
            continue
        block = None
        if kind in (0x80, 0x88, 0x94):  # THEADR, COMENT, LINNUM
            continue
        if kind == 0x96:  # LNAMES
            while reader.more():
                module.names[len(module.names)+1] = reader.name()
        elif kind == 0x98:  # SEGDEF
            flags, size = reader.byte(), reader.u16()
            align = {0x28: 1, 0x48: 2, 0x68: 16}.get(flags)
            check(align, 'Expected public byte, word or paragraph aligned SEGDEF')
            name, category = module.names[reader.index()], module.names[reader.index()]
            check(not module.names[reader.index()], 'Unexpected overlay')
            module.parts[len(module.parts)+1] = Part(name, category, align, bytearray(size))
        elif kind == 0x9a:  # GRPDEF
            check(not module.group and module.names[reader.index()] == 'DGROUP',
                  'Expected only DGROUP')
            while reader.more():
                check(reader.byte() == 0xff, 'Unsupported group member')
                index = reader.index()
                check(index in module.parts and index not in module.group, 'Invalid group segment')
                module.group.add(index)
        elif kind in (0x90, 0xb6):  # PUBDEF, LPUBDEF
            group, index = reader.index(), reader.index()
            check(group in (0, 1) and (group == 0 or index in module.group),
                  'Unexpected public symbol group')
            if not index:
                check(reader.u16() == 0, 'Unexpected absolute frame')
            while reader.more():
                name, offset = reader.name(), reader.u16()
                reader.index()  # Debug type
                if kind == 0x90:
                    check(name not in module.publics, f'Duplicate public {name}')
                    module.publics[name] = (index, offset)
        elif kind in (0x8c, 0xb0):  # EXTDEF, COMDEF
            while reader.more():
                name = reader.name()
                reader.index()
                module.references[len(module.references)+1] = name
                if kind == 0xb0:
                    check(reader.byte() == 0x62, 'Expected near communal data')
                    size = reader.byte()
                    check(0 < size <= 128, 'Unsupported communal size')
                    module.commons[name] = size
        elif kind in (0xa0, 0xa2):  # LEDATA, LIDATA
            part = module.parts[reader.index()]
            start = reader.u16()
            limit = len(part.data) - start
            if kind == 0xa0:
                chunk = reader.take(len(payload) - reader.pos)
                block = part, start, len(chunk)
            else:
                chunk = iterated_data(reader, limit)
            check(part.written == start and len(chunk) <= limit, 'Invalid OMF data extent')
            part.written += len(chunk)
            part.data[start:part.written] = chunk
        elif kind == 0x8a:  # MODEND
            flags = reader.byte()
            if flags:
                check(flags == 0xc1 and reader.byte() == 0, 'Unexpected start address mode')
                frame, target = reader.index(), reader.index()
                check(frame == target, 'Unexpected start frame')
                module.entry = (target, reader.u16())
        else:
            raise ValueError(f'Unsupported OMF record {kind:#x}')
        check(not reader.more(), f'Trailing fields in OMF record {kind:#x}')
    check(module.parts, 'Empty OMF module')
    for index, part in module.parts.items():
        if part.category == 'BSS':
            check(not part.written, 'Initialized BSS')
        elif (part.name, part.category, len(part.data)) == ('NULL', 'BEGDATA', 16):
            # The 1992 startup reserves the null-pointer guard without a data record.
            check(not part.written, 'Initialized NULL guard')
        else:
            check(part.written == len(part.data), f'Incomplete initialization of {part.name}')
        if part.data:
            check((index in module.group) == (part.category != 'CODE'), 'Incorrect DGROUP membership')
    for index, offset in module.publics.values():
        check(index in module.parts or index == 0, 'Invalid public segment')
        check(not index or offset <= len(module.parts[index].data), 'Public outside segment')
    if module.entry:
        index, offset = module.entry
        check(index in module.parts and offset < len(module.parts[index].data), 'Invalid start')
    return module


def place_segments(modules):
    """Combine public contributions by class and name, both in first-seen order."""
    classes = {}
    for module in modules:
        for part in module.parts.values():
            names = classes.setdefault(part.category, {})
            names.setdefault(part.name, []).append(part)
    code = classes.pop('CODE', {})
    check(len(code) == 2, 'Expected runtime and application code segments')
    data = [part for names in classes.values() for parts in names.values() for part in parts]
    segments = {}
    for number, contributions in enumerate([*code.values(), data], 1):
        segment = bytearray()
        for part in contributions:
            segment.extend(bytes(-len(segment) % part.alignment))
            part.segment, part.offset = number, len(segment)
            segment.extend(part.data)
        check(0 < len(segment) < 65536, 'Invalid NE segment length')
        segments[number] = segment
    return segments


def address(module, index, offset):
    if index == 0:
        return 0, offset
    part = module.parts[index]
    check(offset <= len(part.data), 'Symbol beyond segment contribution')
    return part.segment, part.offset + offset


# TLINK can relax a same-segment far call while preserving the return address
# and the far callee's stack frame. The three instructions occupy five bytes.
CALL_FAR, NOP, PUSH_CS, CALL_NEAR = 0x9a, 0x90, 0x0e, 0xe8


def resolve(module, fixup, segments, relocations, symbols, imports):
    part, local, form, framed, method, target = fixup
    number, pos = part.segment, part.offset + local
    buf = segments[number]
    ordinal = None
    if method == SEGMENT:
        dest, offset = address(module, target, 0)
    elif method == GROUP:
        check(form == SELECTOR and target == 1 and module.group, 'Unexpected group target')
        dest, offset = 3, 0
    else:
        name = module.references[target]
        dest, offset = symbols[name]
        if not dest:
            check(name in imports, f'Unsupported absolute target {name}')
            ordinal = imports[name]
            check(form == FAR_POINTER and 0 < ordinal <= 0xffff, 'Invalid KERNEL import')

    check(not framed or dest == 3, 'DGROUP fixup targets code')
    if form in (OFFSET, FAR_POINTER):
        offset += word(buf, pos)
        if dest:
            check(offset <= len(segments[dest]), 'Fixup target beyond its segment')
    if form == OFFSET:
        struct.pack_into('<H', buf, pos, offset)
        return
    if form == FAR_POINTER:
        check(word(buf, pos+2) == 0, 'Unexpected selector addend')
        if dest == number and part.category == 'CODE':
            check(local and buf[pos-1] == CALL_FAR, 'Expected immediate far call')
            displacement = offset - (pos + 4)
            struct.pack_into('<BBBH', buf, pos-1, NOP, PUSH_CS, CALL_NEAR, displacement & 0xffff)
            return
    if ordinal is not None:
        check(offset == 0, 'Unexpected import addend')
        kind, dest, offset = 1, 1, ordinal  # KERNEL is the only module reference.
    elif method == GROUP:
        kind = 4  # Additive segment selector.
    else:
        kind = 0
    if kind != 4:
        struct.pack_into('<H', buf, pos, 0xffff)  # Single-site fixup chain terminator
    relocations[number].append((form, kind, pos, dest, offset))


def link_dll(objects: dict[str, bytes], imports: dict[str, int]) -> LinkedDll:
    """Resolve ordered compiled DLL objects against KERNEL imports."""
    modules = []
    for filename, data in objects.items():
        try:
            modules.append(parse_object(data))
        except (ValueError, KeyError, struct.error) as error:
            raise ValueError(f'{filename}: invalid OMF object: {error}') from error
    segments = place_segments(modules)
    symbols, sizes = {}, {}
    entries = []
    for module in modules:
        for name, (index, offset) in module.publics.items():
            check(name not in symbols, f'Duplicate public {name}')
            symbols[name] = address(module, index, offset)
            sizes[name] = len(module.parts[index].data)-offset if index else 0
        if module.entry:
            entries.append(address(module, *module.entry))
    check(len(entries) == 1 and entries[0] == symbols.get('LibEntry'), 'Invalid DLL entry')
    check(symbols.get('_ioInitializer', (0, 0))[0] == 3, 'Missing DGROUP I/O initializer')
    relocations = {number: [] for number in segments}
    occupied = {number: set() for number in segments}
    for module in modules:
        for name in module.references.values():
            if name not in symbols:
                check(name in imports, f'Missing symbol {name}')
                symbols[name] = (0, 0)
        for name, size in module.commons.items():
            check(symbols[name][0] == 3 and sizes[name] >= size, f'Unresolved communal {name}')
        for fixup in module.fixups:
            part, local, form, *_ = fixup
            start = part.offset + local
            span = range(start, start + (4 if form == FAR_POINTER else 2))
            used = occupied[part.segment]
            check(used.isdisjoint(span), 'Overlapping OMF fixups')
            used.update(span)
            resolve(module, fixup, segments, relocations, symbols, imports)
    return LinkedDll({k: bytes(v) for k, v in segments.items()}, relocations, symbols, entries[0])
