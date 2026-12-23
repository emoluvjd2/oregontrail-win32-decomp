"""Compare DOS objects to resident code and overlays, counting every byte."""
import argparse
from collections import defaultdict
from dataclasses import dataclass
from hashlib import sha256
from itertools import zip_longest
from pathlib import Path
import re
from struct import error, unpack_from

from verify_dos import DOS_EXES, regions, segment_table


# Zero-based rows in the original FBOV segment table. These are used
# only to find the comparison ranges. The build never reads this file.
RESIDENT = {
    'main':      (1, 1, 1),
    'critical':  (2, 2, 2),
}

SEGMENTS = {
    # Module      3.0   3.0.1  demo
    'startup':   (94,   94,   94),
    'video':     (95,   95,   95),
    'splash':    (96,   96,   96),
    'title':     (97,   97,   97),
    'button':    (98,   98,   98),
    'memory':    (99,   99,   99),
    'hunt':      (100, 100,  100),
    'options':   (101, 101,  101),
    'list':      (102, 102,  102),
    'legends':   (103, 103,  103),
    'raft':      (104, 104, None),
    'anim':      (105, 105,  104),
    'dialog':    (106, 106,  105),
    'field':     (107, 107,  106),
    'label':     (108, 108,  107),
    'play':      (109, 109,  108),
    'pace':      (110, 110,  109),
    'day':       (111, 111,  110),
    'warning':   (112, 112,  111),
    'river':     (113, 113,  112),
    'rations':   (114, 114,  113),
    'trade':     (115, 115,  114),
    'rest':      (116, 116,  115),
    'talk':      (117, 117,  116),
    'party':     (118, 118,  117),
    'status':    (119, 119,  118),
    'store':     (120, 120,  119),
    'events':    (121, 121,  120),
    'map':       (122, 122,  121),
    'journal':   (123, 123,  122),
    'valley':    (124, 124, None),
    'cross':     (125, 125,  123),
    'score':     (126, 126, None),
    'guide':     (127, 127,  124),
    'intro':     (128, 128,  125),
    'route':     (129, 129,  126),
    'broken':    (130, 130,  127),
    'image':     (131, 131,  128),
    'sound':     (132, 132,  129),
    'savegame':  (133, 133,  130),
    'exitdlg':   (134, 134,  131),
    'picker':    (135, 135, None),
    'config':    (136, 136,  132),
    'product':   (137, 137,  133),
    'sprite':    (None, 139, None),
}


def directory(image, index):
    start, end, table, count = segment_table(image)
    if not 0 <= index < count:
        raise ValueError('Invalid segment table or index')
    return start, end, table, [unpack_from('<4H', image, table + 8 * i) for i in range(count)]


def load_relocations(image, start, end):
    """Yield file offsets of the words relocated when DOS loads the MZ image."""
    count, = unpack_from('<H', image, 6)
    table, = unpack_from('<H', image, 24)
    if table < 28 or table + 4 * count > start:
        raise ValueError('Invalid MZ relocation table')
    seen = set()
    for i in range(count):
        offset, segment = unpack_from('<HH', image, table + 4 * i)
        address = start + 16 * segment + offset
        if address + 2 > end:
            raise ValueError('MZ relocation outside load image')
        if address in seen:
            raise ValueError('Duplicate MZ relocation')
        seen.add(address)
        yield address


class Resident:
    """An MZ code segment has paragraph-relative bounds and no slot table."""

    def __init__(self, image, index):
        start, end, table, self.rows = directory(image, index)
        paragraph, high, flags, self.low = self.rows[index]
        base = start + 16 * paragraph
        if flags != 1 or self.low >= 16 or self.low >= high or base + high > table:
            raise ValueError('Invalid resident code bounds')
        self.code = image[base + self.low:base + high]

        # Only a relocation in the MZ header establishes that the loader
        # adds the program's load paragraph to this particular word.
        self.relocations = set()
        for address in load_relocations(image, start, end):
            if base + self.low <= address < base + high:
                pos = address - base - self.low
                if pos in self.relocations or pos + 2 > len(self.code):
                    raise ValueError('Invalid resident relocation')
                self.relocations.add(pos)

    def target(self, pos, offset, paragraph):
        """Translate an MZ far address to the row encoding used by overlays."""
        if pos not in self.relocations:
            raise ValueError('Missing MZ relocation for code pointer')
        rows = [i for i, (seg, high, flags, low) in enumerate(self.rows)
                if seg == paragraph and flags in (1, 3) and low <= offset < high]
        if len(rows) != 1:
            raise ValueError('No unique segment for MZ code pointer')
        return offset, 8 * rows[0]


def overlay_bounds(image, start, end, row):
    """Read the body and relocation lengths recorded in a resident stub."""
    paragraph, length, flags, low = row
    stub = start + 16 * paragraph
    if stub + 32 > end or unpack_from('<H', image, stub)[0] != 0x3fcd:
        raise ValueError('Invalid overlay stub')
    displacement, size, fixes, slots = unpack_from('<IHHH', image, stub + 4)
    pos = end + 16 + displacement
    if (flags != 3 or low or length != 32 + slots * 5 or
            stub + length > end or fixes % 2 or pos + size + fixes > len(image)):
        raise ValueError('Invalid overlay bounds')
    return stub, pos, size, fixes, slots


def overlay(image, index, *, slot_order=False, relocations=None):
    """Read the code body and entry offsets through the resident jump stubs."""
    start, end, _, rows = directory(image, index)
    stub, pos, size, fixes, slots = overlay_bounds(image, start, end, rows[index])
    words = unpack_from(f'<{fixes // 2}H', image, pos + size)
    if any(offset + 2 > size for offset in words):
        raise ValueError('Relocation outside overlay code')
    if relocations is not None:
        relocations.extend(words)
    entries = []
    for slot in range(slots):
        interrupt, offset, tail = unpack_from('<HHB', image, stub + 32 + slot * 5)
        if interrupt != 0x3fcd or tail or offset >= size:
            raise ValueError('Invalid overlay entry')
        entries.append(offset)
    return image[pos:pos + size], entries if slot_order else sorted(entries)


@dataclass(frozen=True)
class Fixup:
    offset: int
    width: int
    target: int | str  # Local segment number or external symbol.
    dgroup: bool
    part: str = 'whole'


def fixup_fields(record, length, segments, externals):
    """Read BCC's unthreaded 16-bit offsets, segments and far pointers.

    Each location is relative to the preceding LEDATA block. These forms
    use a one-byte segment or external index and no extra displacement.
    The frame is either group 1 (DGROUP) or the target's own frame.
    """
    pos = 0
    while pos < len(record):
        if pos + 4 > len(record):
            raise ValueError('Truncated FIXUPP')
        flags, low, method = record[pos:pos + 3]
        pos += 3
        kind = flags & 0xfc
        if kind not in (0xc4, 0xc8, 0xcc, 0xd4) or method not in (0x14, 0x16, 0x54, 0x56):
            raise ValueError('Unsupported FIXUPP form')
        # BCC loads a callback address with separate instructions. The
        # segment (2) and loader-resolved offset (5) name the same symbol.
        part = {0xc8: 'segment', 0xd4: 'offset'}.get(kind, 'whole')
        if kind == 0xc8 and method == 0x14:
            part = 'data segment'
        elif kind == 0xc8 and method == 0x54:
            part = 'code segment'
        elif kind == 0xd4 and method == 0x54:
            part = 'code offset'
        elif part != 'whole' and method != 0x56:
            raise ValueError('Unexpected split pointer reference')
        if method >> 4 == 1:
            if record[pos] != 1 or pos + 1 >= len(record):
                raise ValueError('Unexpected FIXUPP frame')
            pos += 1
        target = record[pos]
        pos += 1
        limit = len(externals) if method & 2 else segments
        if not 0 < target <= min(limit, 127):
            raise ValueError('Unexpected FIXUPP index')
        if ((part in ('code segment', 'code offset') and target != 1)
                or (part == 'data segment' and target != 2)):
            raise ValueError('Unexpected local segment reference')
        offset = ((flags & 3) << 8) + low
        size = 4 if kind == 0xcc else 2
        if offset + size > length:
            raise ValueError('FIXUPP outside LEDATA')
        if method & 2:
            target = externals[target - 1]
        yield offset, size, target, method >> 4 == 1, part


# TASM writes each pair of segment and class names just before SEGDEF.
# Large-model C linkage declares empty default code and data segments
# before the named sprite code. Keep the older single-segment test too.
TASM_SEGMENTS = {
    'doscalls': (b'\x05_TEXT\x04CODE', 0x28),
    'sprite': (b'\x0bSPRITE_TEXT\x04CODE', 0x48),
}
SPRITE_MODEL = (b'\x0bsprite_TEXT\x04CODE', b'\x05_DATA\x04DATA',
                b'\x0bHuntSprites\x04CODE', b'\x06DGROUP')


def read_object(obj, module, *, variables=None, initialized=None):
    """Read the game code segment and public offsets without resolving references.

    These small objects use one-byte indexes, one public per PUBDEF and
    consecutive LEDATA records. Reject other layouts rather than inferring
    missing bytes or treating a data segment as code.
    """
    code = bytearray()
    data = bytearray()
    pointers = []
    entries = {}
    fixups = []
    block = None
    segments = 0
    sizes = {}
    externals = []
    length = None
    named = False
    assembler = False
    code_index = 1
    grouped = False
    pos = 0
    while pos < len(obj):
        kind, size = unpack_from('<BH', obj, pos)
        end = pos + 3 + size
        if not size or end > len(obj) or sum(obj[pos:end]) % 256:
            raise ValueError('Invalid object record')
        record = obj[pos + 3:end - 1]
        pos = end
        if kind != 0x9c:
            block = None
        if kind == 0x96:  # LNAMES
            if record == b'\0' and module in TASM_SEGMENTS and not (assembler or named):
                assembler = True
                continue
            if assembler:
                if not segments and module == 'sprite' and record == SPRITE_MODEL[0]:
                    code_index = 3
                labels = SPRITE_MODEL if code_index == 3 else (TASM_SEGMENTS[module][0],)
                if named or grouped or segments >= len(labels) or record != labels[segments]:
                    raise ValueError('Unexpected TASM segment names')
            else:
                if named or segments:
                    raise ValueError('Unexpected extra segment names')
                # BCC also builds the C comparison version of sprite.
                name = (module.upper() + '_TEXT').encode('ascii')
                prefix = bytes([0, len(name)]) + name + b'\x04CODE\x05_DATA\x04DATA'
                if module == 'doscalls' or not record.startswith(prefix):
                    raise ValueError('Unexpected module or segment name')
            named = True
        elif kind == 0x98:  # SEGDEF
            segments += 1
            sizes[segments], = unpack_from('<H', record, 1)
            if assembler:
                # The first name is empty. Each SEGDEF consumes two more.
                indexes = bytes([2 * segments, 2 * segments + 1, 1])
                if (not named or segments > code_index or record[3:] != indexes
                        or record[0] != TASM_SEGMENTS[module][1]
                        or (segments < code_index and sizes[segments])):
                    raise ValueError('Unexpected TASM segment')
                named = False
            elif segments == 1 and record[3:5] != bytes([2, 3]):
                raise ValueError('Unexpected code segment')
            elif segments == 2 and record[3:5] != bytes([4, 5]):
                raise ValueError('Unexpected initialized data segment')
            if segments == code_index:
                length = sizes[segments]
        elif assembler and kind == 0x9a:  # GRPDEF, DGROUP contains only _DATA
            if code_index != 3 or segments != 3 or not named or grouped or record != b'\x08\xff\x02':
                raise ValueError('Unexpected TASM data group')
            grouped = True
        elif kind == 0x8c:  # EXTDEF, counted names followed by type index zero
            cursor = 0
            while cursor < len(record):
                start = cursor + 1
                cursor += 1 + record[cursor]
                if cursor <= start or cursor >= len(record) or record[cursor]:
                    raise ValueError('Unexpected external definition')
                externals.append(record[start:cursor].decode('ascii'))
                cursor += 1
        elif kind == 0x90:  # PUBDEF
            if (len(record) < 6 or len(record) != record[2] + 6
                    or (assembler and (record[0] or record[-1]))):
                raise ValueError('Unexpected public definition')
            name = record[3:3 + record[2]].decode('ascii')
            segment = record[1]
            offset, = unpack_from('<H', record, 3 + record[2])
            if (not name or name in entries or offset >= sizes.get(segment, 0)
                    or (variables is not None and name in variables)):
                raise ValueError('Invalid or duplicate public name')
            if segment == code_index:
                entries[name] = offset
            elif variables is not None:
                variables[name] = (segment, offset)
        elif kind == 0xa0:  # LEDATA
            segment, start = unpack_from('<BH', record)
            if not 0 < segment <= min(segments, 127):
                raise ValueError('Unexpected LEDATA segment')
            block = segment, start, len(record) - 3
            if assembler and segment != code_index:
                raise ValueError('Unexpected TASM data outside code')
            if segment == code_index:
                if start != len(code):
                    raise ValueError('Discontinuous code segment')
                code.extend(record[3:])
            if segment == 2:
                if start != len(data):
                    raise ValueError('Discontinuous initialized data')
                data.extend(record[3:])
        elif kind in (0x9c, 0x9d):  # FIXUPP
            if kind == 0x9d or not record or block is None:
                raise ValueError('Expected 16-bit FIXUPP after LEDATA')
            segment, start, size = block
            for offset, width, target, group, part in fixup_fields(record, size, segments, externals):
                if segment == code_index:
                    fixups.append(Fixup(start + offset, width, target, group, part))
                elif segment == 2:
                    pointers.append(Fixup(start + offset, width, target, group, part))
        elif kind == 0x8a:  # MODEND
            if assembler and ((code_index == 3) != grouped or named != grouped):
                raise ValueError('Incomplete TASM segment layout')
            if ((named or assembler) and pos == len(obj) and entries and length == len(code)
                    and max(entries.values()) < length):
                if len(data) != sizes.get(2, 0):
                    raise ValueError('Incomplete initialized data')
                if data and initialized is not None:
                    initialized[module] = bytes(data), pointers
                return bytes(code), entries, fixups
            break
        elif assembler and kind != 0x88:  # COMENT
            raise ValueError('Unsupported TASM record')
    raise ValueError('Incomplete object')


def object_code(obj, module):
    """Return just the code and public offsets for direct comparisons."""
    code, entries, _ = read_object(obj, module)
    return code, sorted(entries.values())


def classify(original, offsets, code, publics, fixups):
    """Count every unequal position once, without applying any relocations."""
    operands, opcodes = set(), set()
    for fix in fixups:
        pos = fix.offset
        local = fix.width == 4 and fix.target == 1 and not fix.dgroup
        field = range(pos, pos + fix.width)
        if not operands.isdisjoint(field):
            raise ValueError('Overlapping FIXUPP fields')
        operands.update(field)
        # A local far call can keep its five-byte footprint as NOP, PUSH CS,
        # CALL near. Verify the signed displacement from the next instruction
        # against both the object pointer and the two lists of entry points.
        if (local and pos and code[pos - 1] == 0x9a and pos + 4 <= len(original)
                and original[pos - 1:pos + 2] == b'\x90\x0e\xe8'):
            target, segment = unpack_from('<HH', code, pos)
            delta, = unpack_from('<h', original, pos + 2)
            if (segment == 0 and pos + 4 + delta == target
                    and target in offsets and target in publics):
                opcodes.add(pos - 1)
    if not opcodes.isdisjoint(operands):
        raise ValueError('Call opcode overlaps FIXUPP field')
    differences = {i for i, (a, b) in enumerate(zip_longest(original, code)) if a != b}
    # A missing byte cannot establish an operand comparison.
    fields = len(differences.intersection(operands, range(len(original))))
    return len(differences), fields, len(opcodes), len(differences) - fields - len(opcodes)


def entry_order(offsets):
    """Entry ranks in jump-table order. Keep byte distances separate."""
    if len(set(offsets)) != len(offsets):
        raise ValueError('Duplicate overlay entry offset')
    ranks = {offset: rank for rank, offset in enumerate(sorted(offsets))}
    return [ranks[offset] for offset in offsets]


def segment_words(fixups):
    """Keep the segment words in TLINK's overlay relocation order."""
    # BCC usually lists offsets backwards within one LEDATA block, then
    # advances to the next block. Sorting would hide different block breaks.
    return [f.offset + (2 if f.width == 4 else 0) for f in fixups
            if (f.width == 4 and isinstance(f.target, str))
            or f.part in ('code segment', 'segment')]


class DataGroup:
    """Locate the data group through the runtime's first MOV DX instruction."""

    def __init__(self, image):
        runtime = Resident(image, 0)
        start, end, _, rows = directory(image, 0)
        if (unpack_from('<HH', image, 20) != (0, 0) or runtime.low or rows[0][0]
                or runtime.code[:1] != b'\xba' or 1 not in runtime.relocations):
            raise ValueError('Unexpected startup data segment load')
        self.paragraph, = unpack_from('<H', runtime.code, 1)
        limits = [high for p, high, flags, low in rows
                  if p == self.paragraph and flags == 0 and low == 0]
        if len(limits) != 1:
            raise ValueError('Cannot locate the data group')
        # The group includes uninitialized storage beyond the file.
        base = start + self.paragraph * 16
        self.size = limits[0]
        self.data = image[base:min(end, base + self.size)]
        self.relocations = {pos - base for pos in load_relocations(image, start, end)}

    def compare(self, address, data, pointers):
        """Check each unlinked pointer against both the string and its relocation."""
        original = self.data[address:address + len(data)]
        if address < 0 or len(original) != len(data):
            raise ValueError('Initialized data extends past the load image')
        expected = {address + f.offset + 2 for f in pointers}
        if any(address - 1 <= pos < address + len(data) and pos not in expected
               for pos in self.relocations):
            raise ValueError('Unexpected MZ relocation in initialized data')
        fields = set()
        wrong = 0
        for fix in pointers:
            pos = fix.offset
            if (fix != Fixup(pos, 4, 2, True) or not 0 <= pos <= len(data) - 4
                    or not fields.isdisjoint(range(pos, pos + 4))):
                raise ValueError('Unexpected initialized data pointer')
            fields.update(range(pos, pos + 4))
            offset, segment = unpack_from('<HH', data, pos)
            target = unpack_from('<HH', original, pos)
            if (segment or offset >= len(data) or target != (address + offset, self.paragraph)
                    or address + pos + 2 not in self.relocations):
                wrong += 1
        differences = {i for i, (a, b) in enumerate(zip(original, data)) if a != b}
        return len(differences), len(differences - fields), wrong


class References:
    """Infer addresses from existing bytes, without applying any relocations."""

    def __init__(self):
        self.initialized = {}
        self.rows = {}
        self.bases = defaultdict(set)
        self.entries = defaultdict(set)
        self.variables = {}
        self.resident = defaultdict(set)
        self.calls = []
        self.callbacks = []

    def inspect(self, module, index, original, slots, code, names, fixups, *,
                loaded=None, variables=None):
        for name, (segment, offset) in (variables or {}).items():
            if name in self.variables:
                raise ValueError('Duplicate shared data definition ' + name)
            self.variables[name] = (f'{module} segment {segment}', offset)
        # Inter-overlay calls name the eight-byte directory row and a
        # five-byte jump stub after the overlay's 32-byte header.
        for name, offset in names.items():
            if loaded is not None:
                # This is a prediction from the object. Only a reference
                # from a caller can test it against the resident program.
                self.resident[name].add((loaded.low + offset, 8 * index))
            elif offset in slots:
                self.entries[name].add((32 + 5 * slots.index(offset), 8 * index))
        segments = {f.offset: f.target for f in fixups if f.part == 'segment'}
        for fix in fixups:
            pos, name = fix.offset, fix.target
            if fix.part == 'data segment':
                # The interrupt handler reloads DS before accessing globals.
                # A relocated DGROUP paragraph is not a variable offset.
                if loaded is None or pos not in loaded.relocations:
                    raise ValueError('Unrelocated DGROUP segment')
            elif fix.part == 'code offset':
                if loaded is not None or Fixup(pos - 4, 2, 1, False, 'code segment') not in fixups:
                    raise ValueError('Unpaired overlay callback offset')
            elif fix.part in ('offset', 'code segment'):
                # Two MOV AX / PUSH AX pairs pass the segment first.
                # The resident handler has a direct offset. A local field
                # filter in an overlay must go through its jump stub.
                if fix.part == 'code segment':
                    part = 'whole' if loaded is not None else 'code offset'
                    if Fixup(pos + 4, 2, 1, False, part) not in fixups:
                        raise ValueError('Unpaired local callback')
                    pos += 4
                    addend, = unpack_from('<H', code, pos)
                    labels = [key for key, value in names.items() if value == addend]
                    if len(labels) != 1:
                        raise ValueError('Unknown local callback')
                    name = labels[0]
                elif segments.pop(pos - 4, None) != name or code[pos:pos + 2] != bytes(2):
                    raise ValueError('Unpaired external callback')
                if (pos < 5 or code[pos - 5:pos] != b'\xb8\0\0\x50\xb8'
                        or code[pos + 2:pos + 3] != b'\x50'
                        or any(code[i] != original[i] for i in (pos - 5, pos - 2, pos - 1, pos + 2))):
                    raise ValueError('Unexpected callback loads')
                offset, = unpack_from('<H', original, pos)
                segment, = unpack_from('<H', original, pos - 4)
                if loaded is not None:
                    offset, segment = loaded.target(pos - 4, offset, segment)
                self.callbacks.append((name, offset, segment))
            elif fix.dgroup and fix.width == 2:
                # Subtract the field offset supplied by the compiler.
                # A local segment number is meaningful only in its module.
                if isinstance(name, int):
                    name = f'{module} segment {name}'
                address, = unpack_from('<H', original, pos)
                addend, = unpack_from('<H', code, pos)
                self.bases[name].add((address - addend) & 0xffff)
            elif (fix.width == 4 and isinstance(name, str) and pos
                  and code[pos - 1] == original[pos - 1] == 0x9a
                  and code[pos:pos + 4] == bytes(4)):
                address = unpack_from('<HH', original, pos)
                if loaded is not None:
                    address = loaded.target(pos + 2, *address)
                self.calls.append((name, address))
        if segments:
            raise ValueError('Callback has no offset')

    def shared_addresses(self):
        # A local reference gives the start of its own data segment.
        # An external reference gives the address of the variable itself.
        # They must differ by exactly the public offset in the defining OBJ.
        return {name: {base + offset for base in self.bases[segment]}
                for name, (segment, offset) in self.variables.items()
                if name in self.bases and segment in self.bases}

    def conflicts(self):
        targets = defaultdict(set)
        for name, address in self.calls:
            targets[name].add(address)
        for name, offset, segment in self.callbacks:
            targets[name].add((offset, segment))
        for name, stubs in self.entries.items():
            targets[name].update(stubs)
        for name, candidates in self.resident.items():
            if name in targets:
                targets[name].update(candidates)
        conflicts = {name for table in (self.bases, targets)
                     for name, values in table.items() if len(values) > 1}
        conflicts.update(name for name, expected in self.shared_addresses().items()
                         if expected != self.bases[name])
        return conflicts

    def report(self):
        conflicts = self.conflicts()
        recovered = (self.entries.keys() | self.resident.keys()) - conflicts
        known = sum(name in recovered for name, _ in self.calls)
        print(len(self.calls), 'external calls,', known, 'to recovered entry points,',
              len(conflicts), 'address conflicts')
        shared = self.shared_addresses()
        if shared:
            print(len(shared.keys() - conflicts), 'of', len(shared),
                  'shared variable addresses agree with their definitions')
        if self.callbacks:
            print(len(self.callbacks), 'callback addresses,',
                  sum(name in recovered for name, _, _ in self.callbacks),
                  'with recovered destinations')
        if self.resident:
            observed = {name for name, _ in self.calls} | {name for name, _, _ in self.callbacks}
            confirmed = observed.intersection(self.resident) - conflicts
            print(len(confirmed), 'of', len(self.resident),
                  'resident object symbols have matching address references')
        for name in sorted(conflicts):
            print('  Inconsistent references to', name)

    def report_data(self, image):
        group = None
        size = raw = other = count = wrong = omitted = 0
        # TLINK lays out the word-aligned game data in module order.
        # A missing address can be tested when both adjacent addresses
        # are known and there is room for exactly this one data block.
        modules = sorted(self.initialized, key=self.rows.get)
        bases = [self.bases.get(f'{module} segment 2', ()) for module in modules]
        starts = [next(iter(b)) if len(b) == 1 else None for b in bases]
        end = 0
        for i, module in enumerate(modules):
            data, pointers = self.initialized[module]
            address = starts[i]
            span = len(data) + len(data) % 2
            if (not bases[i] and 0 < i < len(modules) - 1 and starts[i - 1] is not None
                    and starts[i + 1] == end + span):
                address = end
                print(module, 'data checked between adjacent modules,', len(data), 'bytes')
            if address is None:
                omitted += len(data)
                continue
            if address < end or address % 2:
                raise ValueError('Overlapping or misaligned data for ' + module)
            end = address + span
            if group is None:
                group = DataGroup(image)
            diff, rest, errors = group.compare(address, data, pointers)
            if rest or errors:
                print(module, 'initialized data differences outside pointers', rest,
                      'pointer errors', errors)
            size += len(data)
            raw += diff
            other += rest
            count += len(pointers)
            wrong += errors
        print('Initialized data', size, 'bytes checked,', raw, 'raw differences,',
              other, 'outside pointers,', omitted, 'bytes without a confirmed base.')
        print(count - wrong, 'of', count, 'data pointers agree with their targets and relocations')


def measure(image, edition, folder, modules, references, *, resident=False):
    count = total = size = entries = fields = calls = other = 0
    same_order = same_position = positions = words = word_errors = 0
    for module, indexes in modules.items():
        index = indexes[edition]
        if index is None:
            continue
        references.rows[module] = index
        relocations = []
        if resident:
            loaded = Resident(image, index)
            original, slots = loaded.code, []
        else:
            loaded = None
            original, slots = overlay(image, index, slot_order=True, relocations=relocations)
        obj = (folder / (module + '.obj')).read_bytes()
        variables = {}
        code, names, fixups = read_object(obj, module, variables=variables,
                                          initialized=references.initialized)
        publics = sorted(names.values())
        offsets = sorted(slots)
        differences, operands, opcodes, rest = classify(original, offsets, code, publics, fixups)
        count += 1
        total += differences
        fields += operands
        calls += opcodes
        other += rest
        size += len(code)
        entries += len(publics)
        status = 'entry offsets agree' if offsets == publics else 'entry offsets differ'
        if resident:
            status = 'no entry table'
        else:
            # TLINK 5.1 emits one stub per public in reverse PUBDEF order.
            # Sorting both tables would hide calls routed to a different function.
            predicted = list(reversed(names.values()))
            positions += max(len(predicted), len(slots))
            same_position += sum(a == b for a, b in zip(predicted, slots))
            if entry_order(predicted) == entry_order(slots):
                same_order += 1
            else:
                print('  Different stub order for', module, 'original', slots, 'predicted', predicted)
        print(module, 'size', len(code), 'of', len(original), status,
              'raw differences', differences, 'FIXUPP operands', operands,
              'local call opcodes', opcodes, 'other', rest)
        if len(original) != len(code) or (not resident and predicted != slots):
            if not resident:
                print('  Original offsets', offsets, 'object offsets', publics)
            print('  Skipping address checks for this module because its layout differs.')
        else:
            if not resident:
                expected = segment_words(fixups)
                words += max(len(expected), len(relocations))
                if expected != relocations:
                    word_errors += 1
                    issue = 'order' if sorted(expected) == sorted(relocations) else 'positions'
                    print('  Different segment relocation', issue, 'for', module)
            references.inspect(module, index, original, slots, code, names, fixups,
                               loaded=loaded, variables=variables)
    if count:
        label = 'resident object symbols,' if resident else 'public entries,'
        print('Resident' if resident else 'Overlays', count, 'objects,', entries, label,
              size, 'code bytes,', total, 'differing bytes.')
        print('Differing bytes in FIXUPP operands', fields, 'local call opcodes', calls, 'other', other)
        if not resident:
            print('Jump table order agrees in', same_order, 'of', count, 'overlays,',
                  same_position, 'of', positions, 'entry offsets agree in slot order')
            print('Overlay segment words checked in file order', words, 'in matching layouts,',
                  word_errors, 'tables differ')


def file_library(loaded, obj, entries):
    """Find DOSCALLS by the spacing of its two relocated calls, without a byte search."""
    code, names, fixups = read_object(obj, 'doscalls')
    if (not {'_fload', '_floadpara'} <= names.keys() or len(fixups) != 2
            or any(f.width != 4 or f.target != '_memalloc' or f.dgroup
                   or not f.offset or code[f.offset - 1:f.offset + 4] != b'\x9a\0\0\0\0'
                   for f in fixups)):
        raise ValueError('Expected two DOSCALLS far calls to memalloc')
    words = segment_words(fixups)
    # Independent bounds from the end of MIDPAK and the start of Borland's
    # overlay manager. A different SDK may emit a longer or shorter library.
    start, end = 0x06b7, 0x0d70
    length = end - start
    bases = []
    for site in loaded.relocations:
        base = site - words[0]
        if 0 <= base and base + length <= len(loaded.code):
            sites = {p - base for p in loaded.relocations if base <= p < base + length}
            if sites == set(words):
                bases.append(base)
    if bases != [start - loaded.low]:
        raise ValueError('Cannot locate DOSCALLS uniquely by MZ relocations')
    base, = bases
    original = loaded.code[base:base + length]
    for fix in fixups:
        pointer = unpack_from('<HH', original, fix.offset)
        target = loaded.target(base + fix.offset + 2, *pointer)
        if original[fix.offset - 1] != 0x9a or entries.get(fix.target) != {target}:
            raise ValueError('DOSCALLS does not call the recovered memalloc stub')
    raw, operands, _, other = classify(original, [], code, [], fixups)
    print('DOSCALLS size', len(code), 'of', length, 'raw differences', raw,
          'FIXUPP operands', operands, 'other', other, 'both memalloc calls verified')


def overlay_storage(image):
    """Measure each overlay up to the next one, including unused space."""
    start, end, _, rows = directory(image, 0)
    base = end + 16
    if unpack_from('<I', image, end + 4)[0] != len(image) - base:
        raise ValueError('FBOV size differs from file length')
    bodies = []
    for index, row in enumerate(rows):
        if row[2] == 3:
            _, pos, size, fixes, _ = overlay_bounds(image, start, end, row)
            bodies.append((pos, index, size + fixes))

    # The directory gives starts relative to the byte after the FBOV header.
    # An empty overlay still takes space, as on the retail CD.
    spans = {}
    boundary = len(image)
    padding = nonzero = 0
    for pos, index, used in sorted(bodies, reverse=True):
        if pos >= boundary or pos + used > boundary:
            raise ValueError('Overlapping overlay allocations')
        spans[index] = (pos - base, boundary - pos)
        tail = image[pos + used:boundary]
        padding += len(tail)
        nonzero += len(tail) - tail.count(0)
        boundary = pos
    prefix = image[base:boundary]
    return spans, padding + len(prefix), nonzero + len(prefix) - prefix.count(0)


def overlay_allocation(size, fixups):
    """Predict TLINK 5.1's paragraph allocation from a game object."""
    # Reserve two bytes per segment reference, including local far calls
    # that TLINK will shorten. Small tables leave at least six bytes.
    refs = sum(f.width == 4 or f.part in ('segment', 'code segment', 'data segment')
               for f in fixups)
    return (size + max(6, 2 * refs) + 15) // 16 * 16


# Consecutive resident rows in each original, starting at the given index.
# TLINK orders modules by library position, which changed between releases.
# Use their assembler names to find them even in a differently ordered kit.
GENUS_MODULES = {
    'GX': (3, 'BT CP CV DM DP DT DV FM GI LB MR OL PA PI QC RV SB SD SL SR SV VD VI VR VV XM'),
    'GR': (29, 'CA CL DA DE DL DM DP DR EQ GA PP SV VP'),
    'PCX': (42, 'BD BH BV DP LD LH LV SD'),
    'FX': (50, 'CC CI CM IV PI SE SK'),
    'TX': (57, 'BC BH BV CL FF LF LH LV PC PE PG PH PI PP PS PV PX SC SD SF SL SV VC VP VS WS'),
}

# A call to a different row in the same library may still name a different
# function. These ranges describe address changes only.
GENUS_ROWS = {name: range(first, first + len(suffixes.split()))
              for name, (first, suffixes) in GENUS_MODULES.items()}


class LinkMap:
    """TLINK lists shared symbols twice. Private storage is listed by module."""

    def __init__(self, text):
        self.publics = defaultdict(set)
        self.bss = defaultdict(set)
        for line in text.splitlines():
            # An unused GetVersion can share a module with live routines.
            public = re.fullmatch(r'\s*([0-9A-F]{4}):([0-9A-F]{4})\s+(?:idle\s+)?(\w+)\s*', line)
            if public:
                segment, offset, name = public.groups()
                self.publics[name].add((int(segment, 16), int(offset, 16)))
                continue
            block = re.fullmatch(r'\s*([0-9A-F]{4}):([0-9A-F]{4})\s+([0-9A-F]{4})\s+'
                                 r'C=BSS\s+S=_BSS\s+G=DGROUP\s+M=(\w+)\.c\s+ACBP=[0-9A-F]+\s*', line)
            if block:
                segment, offset, size, module = block.groups()
                self.bss[module.lower()].add((int(segment, 16), int(offset, 16), int(size, 16)))

    def data_target(self, module, symbol, paragraph, address, addend):
        """The compiler includes the field or array offset in the object."""
        base = address - addend
        if isinstance(symbol, str):
            return self.publics.get(symbol) == {(paragraph, base)}
        # In the C objects segment 3 is the module's uninitialized data.
        blocks = self.bss.get(module, ())
        if symbol != 3 or len(blocks) != 1:
            return False
        segment, start, size = next(iter(blocks))
        return (segment, start) == (paragraph, base) and addend < size


class OverlayTargets:
    """Address ranges for calls and data references from a linked overlay."""

    def __init__(self, image, link_map=None):
        group = DataGroup(image)
        start, _, table, rows = directory(image, 0)
        if not group.data or start + 16 * group.paragraph < table + 8 * len(rows):
            raise ValueError('Invalid linked data group')
        self.data_size = group.size
        self.paragraph = group.paragraph
        self.link_map = link_map
        self.rows = rows
        self.code = {i: range(low, high) for i, (paragraph, high, flags, low) in enumerate(rows)
                     if flags == 1 and low < 16 and start + 16 * paragraph + high <= table}

    def genus_address(self, symbol, operand):
        offset, selector = unpack_from('<HH', operand)
        row, remainder = divmod(selector, 8)
        if remainder or offset not in self.code.get(row, ()):
            return False
        if not any(row in rows and symbol.startswith(prefix) for prefix, rows in GENUS_ROWS.items()):
            return False
        # The overlay calls through an eight-byte directory entry. TLINK
        # names a paragraph, and its offset already includes the row's low byte.
        return (self.link_map is None or
                self.link_map.publics.get(symbol) == {(self.rows[row][0], offset)})


def changed_operands(old, new, code, fixups, relocations, left, right, module=None):
    """Yield each changed FIXUPP field once, including partially changed words."""
    if len(old) != len(new) or len(old) != len(code):
        raise ValueError('Different overlay lengths')
    # A partial link can leave a zero operand without a relocation. Avoid
    # interpreting the object's fields when its segment references disagree.
    usable = left is not None and right is not None and segment_words(fixups) == relocations
    seen = set()
    for fix in fixups:
        pos = fix.offset
        end = pos + fix.width
        if pos < 0 or fix.width not in (2, 4) or end > len(code):
            raise ValueError('FIXUPP outside overlay')
        field = range(pos, end)
        if not seen.isdisjoint(field):
            raise ValueError('Overlapping FIXUPP fields')
        seen.update(field)
        before, after = old[pos:end], new[pos:end]
        if before == after:
            continue
        kind = 'unknown'
        if usable and fix.part == 'whole':
            if fix.dgroup and fix.width == 2:
                a, = unpack_from('<H', before)
                b, = unpack_from('<H', after)
                addend, = unpack_from('<H', code, pos)
                if (a < left.data_size and b < right.data_size
                        and b - a == right.data_size - left.data_size
                        and (right.link_map is None or right.link_map.data_target(
                            module, fix.target, right.paragraph, b, addend))):
                    kind = 'DGROUP'
            elif (not fix.dgroup and fix.width == 4 and isinstance(fix.target, str)
                  and pos and code[pos - 1] == old[pos - 1] == new[pos - 1] == 0x9a
                  and code[pos:end] == bytes(4)
                  and left.genus_address(fix.target, before)
                  and right.genus_address(fix.target, after)):
                kind = 'Genus'
        yield fix, kind, sum(a != b for a, b in zip(before, after))


def linked_overlays(image, trial, edition, folder, link_map=None):
    """Compare bodies in the same directory rows. Whole-file verification is separate."""
    original, old_pad, old_nonzero = overlay_storage(image)
    rebuilt, new_pad, new_nonzero = overlay_storage(trial)
    if original.keys() != rebuilt.keys():
        print('Overlay directory rows differ. Cannot pair the linked game modules by row.')
        return
    same = sum(original[row] == rebuilt[row] for row in original)
    print('FBOV relative starts and allocations agreeing', same, 'of', len(original),
          'unused bytes (original, rebuilt)', old_pad, new_pad,
          'nonzero among them', old_nonzero, new_nonzero)
    try:
        left, right = OverlayTargets(image), OverlayTargets(trial, link_map)
    except ValueError as exc:
        left = right = None
        print('Cannot classify linked operands.', exc)
    else:
        print('DGROUP size change in bytes', f'{right.data_size - left.data_size:+d}')
    changes, changed_bytes = defaultdict(int), defaultdict(int)
    predicted = checked = 0
    count = size = different = outside = slots = words = 0
    for name, indexes in SEGMENTS.items():
        row = indexes[edition]
        if row is None:
            continue
        old_words, new_words = [], []
        old, old_slots = overlay(image, row, slot_order=True, relocations=old_words)
        new, new_slots = overlay(trial, row, slot_order=True, relocations=new_words)
        obj = (folder / (name + '.obj')).read_bytes()
        code, _, fixups = read_object(obj, name)
        if len(code) != len(new):
            raise ValueError('Linked size differs from the object for ' + name)
        expected = overlay_allocation(len(code), fixups)
        checked += 1
        if expected == rebuilt[row][1]:
            predicted += 1
        else:
            print(name, 'FBOV allocation', rebuilt[row][1], 'predicted from object', expected)
        delta = {i for i, (a, b) in enumerate(zip_longest(old, new)) if a != b}
        if len(old) != len(new) or old_slots != new_slots or old_words != new_words:
            print(name, 'different linked layout, size', len(new), 'of', len(old),
                  'entry offsets agree', old_slots == new_slots,
                  'relocations agree', old_words == new_words, 'raw differences', len(delta))
            continue
        operand_bytes = 0
        for fix, kind, n in changed_operands(old, new, code, fixups, old_words, left, right, name):
            if kind == 'unknown' and not changes[kind]:
                print('First unexplained operand', name, f'+{fix.offset:04X}', fix.target)
            changes[kind] += 1
            changed_bytes[kind] += n
            operand_bytes += n
        count += 1
        size += len(new)
        slots += len(new_slots)
        words += len(new_words)
        different += len(delta)
        outside += len(delta) - operand_bytes
    print('Rebuilt allocations predicted from objects', predicted, 'of', checked)
    print('Linked overlays with matching layouts', count, 'code bytes', size,
          'entry offsets', slots, 'relocations', words, 'raw differences', different,
          'outside FIXUPP operands', outside)
    if link_map is None:
        print('No TLINK map. Only address patterns were checked.')
    else:
        print('Changed fields checked against symbols and storage in the rebuilt TLINK map.')
    for kind, label in (('DGROUP', 'Offsets moving by the DGROUP size change'),
                        ('Genus', 'Far calls into the expected Genus rows'),
                        ('unknown', 'Unexplained operands')):
        print(f'  {label} (fields={changes[kind]}, differing bytes={changed_bytes[kind]})')


# Each original has the same five GetVersion entry points. Positions are
# directory row and byte offset within the row, in the original only.
GENUS_VERSIONS = {
    'GX': (20, 524), 'GR': (40, 86), 'PCX': (49, 0),
    'FX': (55, 0), 'TX': (75, 0),
}


def game_version_body(image, name):
    row, pos = GENUS_VERSIONS[name]
    reference = Resident(image, row)
    body = reference.code[pos:pos + 49]
    if len(body) != 49 or pos + 11 not in reference.relocations:
        raise ValueError('Unexpected original GetVersion procedure')
    return body


def procedure_version(original, body):
    """Check the instructions before interpreting their immediate operands."""
    # The data segment at +11 changes at link time. The two stores through
    # far pointers have immediate word operands at +21 and +29.
    for first, last in ((0, 11), (13, 21), (23, 29), (31, 49)):
        if original[first:last] != body[first:last]:
            return None
    return unpack_from('<H6xH', body, 21)


def library_modules(data):
    """Yield complete OMF objects, excluding page padding and the dictionary."""
    if len(data) < 10 or data[0] != 0xf0:
        raise ValueError('Missing OMF library header')
    size, dictionary, blocks = unpack_from('<HIH', data, 1)
    page = 3 + size
    if page < 10 or page & (page - 1) or not blocks or dictionary + 512 * blocks > len(data):
        raise ValueError('Invalid library bounds')
    pos = page
    module = []
    while pos + 3 <= dictionary:
        kind, size = unpack_from('<BH', data, pos)
        end = pos + 3 + size
        if kind == 0xf1 and not module and end == dictionary:
            return
        if not size or end > dictionary or sum(data[pos:end]) % 256:
            raise ValueError('Invalid library record')
        if (kind == 0x80) != (not module):  # THEADR opens each object
            raise ValueError('Invalid module boundary')
        module.append((kind, data[pos + 3:end - 1]))
        pos = end
        if kind == 0x8a:  # MODEND
            yield module
            module = []
            pos = (end + page - 1) // page * page
    raise ValueError('Missing library terminator')


def genus_publics(record):
    """Genus PUBDEF records can hold several names, each with type index zero."""
    if len(record) < 2 or record[0] >= 128 or not 0 < record[1] < 128:
        raise ValueError('Unsupported public segment')
    cursor = 2
    while cursor < len(record):
        stop = cursor + 1 + record[cursor]
        if not record[cursor] or stop + 3 > len(record) or record[stop + 2]:
            raise ValueError('Invalid public definition')
        yield record[cursor + 1:stop], record[1], unpack_from('<H', record, stop)[0]
        cursor = stop + 3


def genus_fixups(record):
    """Decode the 16-bit Genus FIXUPP subset. No threads or wide indexes."""
    pos = 0
    while pos < len(record):
        if len(record) - pos < 5:
            raise ValueError('Short Genus fixup')
        flags, low, method, frame, target = record[pos:pos + 5]
        if not (0 < frame < 128 and 0 < target < 128):
            raise ValueError('Invalid Genus fixup index')
        pos += 5 if method & 4 else 7  # An explicit displacement adds a word.
        if pos > len(record):
            raise ValueError('Missing Genus displacement')
        displacement = None if method & 4 else unpack_from('<H', record, pos - 2)[0]
        yield ((flags & 3) << 8) + low, flags & 0xfc, method, frame, target, displacement


def version_fixups(record, start, length):
    """Only the data segment at +11 may change inside GetVersion."""
    forms = {(0xc8, 0x15), (0xc4, 0x10), (0x84, 0x00), (0xcc, 0x26), (0x84, 0x04)}
    found = False
    for offset, kind, method, frame, target, _ in genus_fixups(record):
        if (kind, method) not in forms:
            return False
        width = 4 if kind == 0xcc else 2
        if offset < start + length and offset + width > start:
            if found or offset != start + 11 or (kind, method, frame, target) != (0xc8, 0x15, 1, 1):
                return False
            found = True
    return found


def unlinked_version(module, segment, offset, original):
    """Require one contiguous data block and one list of linker references."""
    body = None
    for i, (kind, record) in enumerate(module):
        if kind != 0xa0:  # LEDATA
            continue
        if len(record) < 3:
            return None
        if record[0] != segment:
            continue
        start = offset - unpack_from('<H', record, 1)[0]
        end = start + len(original)
        if end <= 0 or start >= len(record) - 3:
            continue
        if body is not None or start < 0 or end > len(record) - 3:
            return None
        # Each complete module ends in MODEND. A FIXUPP record can
        # cover several procedures, including ones before GetVersion.
        if module[i + 1][0] != 0x9c or module[i + 2][0] == 0x9c:
            return None
        if not version_fixups(module[i + 1][1], start, len(original)):
            return None
        body = record[3 + start:3 + end]
    if body is None or body[11:13] != b'\0\0':
        return None
    return procedure_version(original, body)


def library_version(data, name, original):
    """Read a single unambiguous GetVersion definition without linking it."""
    symbol = (name + 'GETVERSION').encode('ascii')
    found = None
    try:
        for module in library_modules(data):
            for kind, record in module:
                if kind != 0x90:  # PUBDEF
                    continue
                for public, segment, offset in genus_publics(record):
                    if public == symbol:
                        if found is not None:
                            return None
                        found = unlinked_version(module, segment, offset, original)
                        if found is None:
                            return None
    except ValueError:
        return None
    return found


def genus_code(module, *, branches=None):
    """Read the first segment, recording each word or far pointer TLINK fills."""
    names = [b'']  # OMF name indexes start at one.
    length = None
    code = bytearray()
    fields = set()
    relocations = set()
    jumps = {}
    block = None
    for kind, record in module:
        if kind != 0x9c:
            block = None
        if kind == 0x96:  # LNAMES
            pos = 0
            while pos < len(record):
                end = pos + 1 + record[pos]
                if end > len(record):
                    raise ValueError('Invalid Genus name')
                names.append(record[pos + 1:end])
                pos = end
        elif kind == 0x98 and length is None:  # SEGDEF
            if (len(record) != 6 or record[0] != 0x48 or record[4] >= len(names)
                    or names[record[4]] != b'CODE'):
                raise ValueError('Expected Genus code segment')
            length = unpack_from('<H', record, 1)[0]
        elif kind in (0xa0, 0xa2):  # LEDATA or LIDATA
            if len(record) < 3 or record[0] not in (1, 2):
                raise ValueError('Invalid Genus data block')
            if record[0] == 2:
                block = 'data'
                continue
            if length is None or kind != 0xa0 or unpack_from('<H', record, 1)[0] != len(code):
                raise ValueError('Expected consecutive code blocks')
            block = len(code)
            code.extend(record[3:])
        elif kind == 0x9c and block != 'data':  # FIXUPP
            if block is None:
                raise ValueError('Genus fixup without a block')
            for offset, form, method, frame, target, displacement in genus_fixups(record):
                if (form not in (0x84, 0xc4, 0xc8, 0xcc)
                        or method not in (0, 4, 0x10, 0x12, 0x14, 0x15, 0x16, 0x26)):
                    raise ValueError('Unsupported Genus reference')
                start = block + offset
                end = start + (4 if form == 0xcc else 2)
                if end > len(code) or not fields.isdisjoint(range(start, end)):
                    raise ValueError('Invalid Genus reference position')
                # The far call or jump names one external for both the frame
                # and target. A nonzero addend could point inside a routine.
                if (branches is not None and form == 0xcc and method == 0x26
                        and frame == target and start and code[start - 1] in (0x9a, 0xea)
                        and not any(code[start:end])):
                    branches[start] = target
                # TLINK shortens a far jump within this code segment. Its
                # destination is in the FIXUPP record, not in the object code.
                if ((form, method, frame, target) == (0xcc, 0, 1, 1)
                        and start and code[start - 1] == 0xea and not any(code[start:end])):
                    if start - 1 in fields or displacement >= length:
                        raise ValueError('Invalid local Genus jump')
                    jumps[start - 1] = displacement
                    fields.update(range(start - 1, end))
                    continue
                fields.update(range(start, end))
                # DOS relocates segment words and the high half of far pointers.
                if form in (0xc8, 0xcc):
                    relocations.add(end - 2)
        elif kind not in (0x80, 0x88, 0x8a, 0x8c, 0x90, 0x98, 0x9a, 0x9c):
            raise ValueError('Unknown Genus object record')
    if not code or len(code) != length:
        raise ValueError('Incomplete Genus code')
    if branches is not None and any(pos - 1 in fields for pos in branches):
        raise ValueError('Genus branch opcode overlaps a linker field')
    return code, fields, relocations, jumps


def genus_difference(reference, module, *, branches=None):
    """Validate TLINK's local jumps exactly, then check all non-address bytes."""
    candidates = {}
    code, fields, relocations, jumps = genus_code(module, branches=candidates)
    original = reference.code
    if len(code) != len(original):
        return f'{len(code)} bytes, need {len(original)}'
    if relocations != reference.relocations:
        return 'different segment relocations'
    for pos, destination in jumps.items():
        # TLINK emits two NOPs and a near jump, keeping the five-byte span.
        padding, opcode, delta = unpack_from('<HBh', original, pos)
        if padding != 0x9090 or opcode != 0xe9 or pos + 5 + delta != destination:
            return 'different local jump'
    if branches is not None:
        for pos, index in candidates.items():
            if original[pos - 1] == code[pos - 1]:
                branches[pos] = index
    changes = sum(a != b for i, (a, b) in enumerate(zip(code, original)) if i not in fields)
    if changes:
        unit = 'byte differs' if changes == 1 else 'bytes differ'
        return f'{changes} {unit} outside linker fields'
    return None


def palette_entry(image, row, reference):
    """ShowSplash calls gxSetConvertPalette once for each color depth."""
    fixes = []
    index, = set(SEGMENTS['splash'])  # All three editions use the same overlay.
    code, _ = overlay(image, index, relocations=fixes)
    calls = {}
    for pos in fixes:
        if pos < 3 or code[pos - 3] != 0x9a:  # CALL FAR
            continue
        offset, target = unpack_from('<HH', code, pos - 2)
        if target == row * 8:
            calls[pos] = offset - reference.low
    if len(calls) != 2 or len(set(calls.values())) != 1:
        raise ValueError('Expected two splash calls to the same palette function')
    entry = next(iter(calls.values()))
    if not 0 <= entry < len(reference.code):
        raise ValueError('Palette entry outside code')
    return entry


def palette_modules(modules):
    """The splash screen pulls in the module defining gxSetConvertPalette."""
    for key in ('GXCP.ASM', 'GXVC.ASM'):
        for module in modules[key]:
            for kind, record in module:
                if kind != 0x90:  # PUBDEF
                    continue
                for public, segment, offset in genus_publics(record):
                    if public != b'GXSETCONVERTPALETTE':
                        continue
                    if segment != 1:
                        raise ValueError('Expected palette function in code')
                    yield key, module, offset


def genus_externals(module):
    """EXTDEF numbers run across records, starting at one. Genus uses type zero."""
    for kind, record in module:
        if kind != 0x8c:
            continue
        pos = 0
        while pos < len(record):
            end = pos + 1 + record[pos]
            if not record[pos] or end >= len(record) or record[end]:
                raise ValueError('Invalid Genus external')
            yield record[pos + 1:end]
            pos = end + 1


class GenusTransfers:
    """Follow library calls across modules, including calls into resized code."""

    def __init__(self):
        self.definitions = defaultdict(list)
        self.sites = defaultdict(list)
        self.skipped = 0

    def observe(self, row, reference, module, branches):
        # A resized routine can still serve as the destination. Only a caller
        # with matching layout can tell us where a particular operand lives.
        publics = [item for kind, record in module if kind == 0x90
                   for item in genus_publics(record)]
        names = [None, *genus_externals(module)]
        for symbol, segment, offset in publics:
            if segment == 1:
                self.definitions[symbol].append((row, offset))
        for pos, index in branches.items():
            try:
                if index >= len(names):
                    raise ValueError('Unknown Genus external')
                offset, paragraph = unpack_from('<HH', reference.code, pos)
                _, slot = reference.target(pos + 2, offset, paragraph)
                dest = slot // 8
                self.sites[names[index]].append((dest, offset - reference.rows[dest][3]))
            except ValueError:
                self.skipped += 1

    def report(self):
        matched = compared = 0
        unknown = self.skipped
        changes = []
        for symbol, sites in sorted(self.sites.items()):
            definitions = self.definitions[symbol]
            if len(definitions) != 1 or len(set(sites)) != 1:
                unknown += len(sites)
                continue
            compared += len(sites)
            if definitions[0] == sites[0]:
                matched += len(sites)
            else:
                row, entry = definitions[0]
                dest, offset = sites[0]
                label = symbol.decode('ascii', 'replace')
                unit = 'site' if len(sites) == 1 else 'sites'
                changes.append(f'    {label!a}  kit {row}+{entry:04X}, '
                               f'game {dest}+{offset:04X} ({len(sites)} {unit})')
        if not compared:
            if unknown:
                print(f'Genus far calls and jumps: {unknown} unresolved.')
            return
        print(f'Genus far calls and jumps from comparable modules: '
              f'{matched}/{compared} agree on row and entry offset, {unknown} unresolved.')
        for line in changes:
            print(line)


def genus_modules(image, name, data, *, transfers=None):
    """Compare module code and optionally collect direct intermodule transfers."""
    modules = defaultdict(list)
    for module in library_modules(data):
        header = module[0][1]
        if not header or header[0] != len(header) - 1:
            raise ValueError('Invalid Genus module name')
        modules[header[1:].decode('ascii').upper()].append(module)
    start, suffixes = GENUS_MODULES[name]
    for row, suffix in enumerate(suffixes.split(), start):
        label = name + suffix
        if label == 'GXCP':
            # Later kits can still include gxVC for virtual images.
            label = 'GXCP/GXVC'
            try:
                found = list(palette_modules(modules))
            except ValueError:
                yield label, 'unknown'
                continue
        else:
            key = label + '.ASM'
            found = [(key, module, None) for module in modules[key]]
        if len(found) != 1:
            yield label, 'ambiguous' if found else 'missing'
            continue
        key, module, offset = found[0]
        label = key[:-4]
        reference = Resident(image, row)
        try:
            branches = {}
            difference = genus_difference(reference, module, branches=branches)
            if transfers is not None:
                transfers.observe(row, reference, module, branches)
            if difference is None and offset is not None and offset != palette_entry(image, row, reference):
                difference = 'different gxSetConvertPalette entry'
        except ValueError:
            difference = 'unknown'
        yield label, difference


def report_kit(image, folder):
    """Compare extracted libraries without running an installer or linker."""
    files = defaultdict(list)
    for path in folder.iterdir():
        if path.is_file():
            files[path.name.upper()].append(path)
    transfers = GenusTransfers()
    print('Genus library check. Module counts exclude linker fields and data.\n'
          'A complete EXE comparison is still required.')
    for name in GENUS_VERSIONS:
        filename = name + '_CL.LIB'
        body = game_version_body(image, name)
        expected = unpack_from('<H6xH', body, 21)
        paths = files[filename]
        version = 'missing' if not paths else 'unknown'
        if len(paths) == 1:
            data = paths[0].read_bytes()
            found = library_version(data, name, body)
            if found is not None:
                version = '%d.%02d' % found
        print(filename, 'original %d.%02d' % expected, 'kit', version)
        if len(paths) != 1:
            continue
        try:
            results = list(genus_modules(image, name, data, transfers=transfers))
        except ValueError:
            print('  Module comparison unavailable')
            continue
        passed = sum(reason is None for _, reason in results)
        print(f'  {passed}/{len(results)} modules agree outside linker fields')
        for module, reason in results:
            if reason:
                print('   ', module, reason)
    transfers.report()


def linked_version(trial, rows, addresses, original):
    """Reject absent symbols, ambiguous locations and unfamiliar implementations."""
    if len(addresses) != 1:
        return None
    segment, offset = next(iter(addresses))
    targets = [(i, offset - low) for i, (base, high, flags, low) in enumerate(rows)
               if flags == 1 and base == segment and low <= offset and offset + len(original) <= high]
    if len(targets) != 1:
        return None
    index, start = targets[0]
    linked = Resident(trial, index)
    body = linked.code[start:start + len(original)]
    # The load segment at +11 is the procedure's only relocated word.
    slots = {pos - start for pos in linked.relocations if start <= pos < start + len(body)}
    if slots != {11}:
        return None
    return procedure_version(original, body)


def genus_versions(image, trial, link_map):
    """Read the version numbers written by the five linked Genus libraries."""
    _, _, _, rows = directory(trial, 0)
    for name in GENUS_VERSIONS:
        original = game_version_body(image, name)
        addresses = link_map.publics.get(name + 'GETVERSION', ()) if link_map else ()
        found = linked_version(trial, rows, addresses, original)
        yield name, unpack_from('<H6xH', original, 21), found


def read_link_map(link, target):
    path = link / ('OT.MAP' if target == 'dos301' else 'OREGON.MAP')
    return LinkMap(path.read_text(encoding='cp437')) if path.is_file() else None


def report_genus(image, trial, link_map):
    if link_map is None:
        print('No TLINK map available. Linked Genus versions are unknown.')
    print('Genus versions from linked GetVersion procedures. Versions alone cannot verify a library.')
    for name, original, found in genus_versions(image, trial, link_map):
        version = '%d.%02d' % found if found else 'unknown'
        print(name + '_CL.LIB', 'original %d.%02d' % original, 'linked', version)


def linked_sdk(image, trial, entries):
    """Check the original SDK positions in a link, including every address."""
    old, new = Resident(image, 0), Resident(trial, 0)
    if old.low or new.low:
        raise ValueError('Expected _TEXT at the start of the load image')

    # The memory overlay is sixth in both response files. Missing libraries
    # change the directory row and the paragraph of its jump table.
    def memory_table(data, loaded):
        first = next((i for i, row in enumerate(loaded.rows) if row[2] == 3), None)
        if first is None:
            raise ValueError('No overlay jump tables')
        row = first + SEGMENTS['memory'][0] - SEGMENTS['startup'][0]
        _, slots = overlay(data, row, slot_order=True)
        return row, slots

    original_row, original_slots = memory_table(image, old)
    trial_row, trial_slots = memory_table(trial, new)
    print('Linked interfaces at original _TEXT offsets. No executable match implied.')
    for name, start, end, symbol in (
            ('DIGPLAY', 0x0295, 0x04cf, '_memfree'),
            ('MIDPAK', 0x04cf, 0x06b7, '_memfree'),
            ('DOSCALLS', 0x06b7, 0x0d70, '_memalloc')):
        left, right = old.code[start:end], new.code[start:end]
        differences = {i for i, (a, b) in enumerate(zip_longest(left, right), start) if a != b}
        words = {p for p in old.relocations if start <= p < end}
        linked = {p for p in new.relocations if start <= p < end}
        confirmed = set()
        if original_slots == trial_slots and len(right) == len(left):
            for p in words & linked:
                if p < start + 3 or p + 2 > end:
                    continue
                offset, segment = unpack_from('<HH', old.code, p - 2)
                expected = (offset, 8 * original_row)
                if (entries.get(symbol) == {expected} and segment == old.rows[original_row][0]
                        and old.code[p - 3] == new.code[p - 3] == 0x9a
                        and unpack_from('<HH', new.code, p - 2) == (offset, new.rows[trial_row][0])):
                    confirmed.add(p)
        fields = {byte for p in confirmed for byte in (p, p + 1)}
        print(name, f'{start:04X}-{end - 1:04X}', 'raw differences', len(differences),
              'in verified segment words', len(differences & fields),
              'other', len(differences - fields), symbol, 'calls verified',
              len(confirmed), 'of', len(words), 'relocation positions differing',
              len(words ^ linked))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=DOS_EXES)
    parser.add_argument('--original', type=Path, required=True)
    source = parser.add_mutually_exclusive_group()
    source.add_argument('--out', type=Path, default=Path('a/period'))
    source.add_argument('--genus-kit', type=Path, metavar='FOLDER',
                        help='check private Genus versions and code modules without a build')
    args = parser.parse_args()
    folder = args.out / args.target / 'objects'
    try:
        image = args.original.read_bytes()
        if sha256(image).hexdigest() != DOS_EXES[args.target]:
            raise ValueError('Unrecognized original, check the edition')
        if args.genus_kit is not None:
            report_kit(image, args.genus_kit)
            return
        print('Unlinked code only. All differences, including unresolved addresses, count.')
        references = References()
        edition = ('dos30', 'dos301', 'dosdemo').index(args.target)
        measure(image, edition, folder, SEGMENTS, references)
        measure(image, edition, folder, RESIDENT, references, resident=True)
        library = folder / 'doscalls.obj'
        if library.is_file():
            file_library(Resident(image, 0), library.read_bytes(), references.entries)
        references.report()
        references.report_data(image)
        linked = folder.parent / 'OREGON.EXE'
        if not linked.is_file():
            linked = folder.parent / 'link' / 'partial.bin'
        if linked.is_file():
            print('Inspecting', linked.name)
            trial = linked.read_bytes()
            link_map = read_link_map(folder.parent / 'link', args.target)
            if linked.name == 'OREGON.EXE':
                linked_overlays(image, trial, edition, folder, link_map)
            linked_sdk(image, trial, references.entries)
            report_genus(image, trial, link_map)
        print('Use verify on the complete linked EXE for a match.')
    except (OSError, ValueError, IndexError, error) as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
