"""Link the Macintosh diskette libraries from MPW 3.1 object data forks.

Under the MPW 3.1 Libraries folder use CLibraries/CRuntime.o and
CLibraries/CInterface.o plus Libraries/Interface.o. Rename the local
copies CRuntime310.o, CInterface310.o and Interface310.o respectively.
No application resource or executable is an input to this linker.

The diskette keeps the SANE conversion _XTOI in Main, along with the
C startup routine. The CD instead uses a separate SANELIB segment and
a later _DataInit implementation. This module builds the diskette
initializer's executable prefix. mac10_data supplies its data stream.
"""

from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
import struct

from check_mac_mpw import one, read_object, require
from check_mac_runtime import CONTROL_OBJECTS, layout, link_globals, link_segment


LIBRARIES = {
    'CRuntime310.o': '71759b1233677dee869efc6008297d238abaccb81f56b220a708473544caf82d',
    'CInterface310.o': CONTROL_OBJECTS['CInterface310.o'],
    'Interface310.o': CONTROL_OBJECTS['Interface310.o'],
}

# CMain calls the application's main directly. The other runtime
# references can all be resolved within the libraries or via CODE 0.
MAIN_START = 0x4d06
GAME_MAIN = 0x1958
FIRST_SLOT = 0x22
INIT_SLOT = 0x0d7a

# The ordered selection is per library. References to interior labels
# (e.g. LDIVT in LDIVTS) resolve against the whole enclosing module.
RUNTIME = """
CMain _XTOI __CplusInit dtors__Fv _RTInit exit _RTExit ULMULTS LDIVTS
ULDIVTS LMODTS ULMODTS __setjmp longjmp
""".split()

INTERFACE = """
COMPACTMEM NEWPTR NEWPTRSYS NEWPTRCLEAR SETPTRSIZE NEWHANDLE NEWHANDLECLEAR
GETHANDLESIZE SETHANDLESIZE REALLOCHANDLE BLOCKMOVE NGETTRAPADDRESS
GETDATETIME DELAY EQUALSTRING PBOPEN PBREAD PBWRITE PBGETVINFO PBGETFINFO
PBSETEOF PBEJECT FSCLOSE GETFINFO GETVOL FLUSHVOL CREATE FSDELETE SETFINFO
RSTFLOCK PBHGETVOL PBGETWDINFO PBLOCKRANGE PBUNLOCKRANGE PBHOPEN PBHCREATE
PBHDELETE PBHRSTFLOCK PBHGETFINFO PBHSETFINFO OSEVENTAVAIL COUNTAPPFILES
GETAPPFILES CLRAPPFILES PURGESPACE HGETSTATE HSETSTATE HGETVOL HOPEN HCREATE
HDELETE HGETFINFO HRSTFLOCK GETWDINFO HANDTOHAND PTRTOXHAND PTRTOHAND
GETINDSTRING SYSENVIRONS GESTALT DILOAD DIBADMOUNT STRINGTONUM NUMTOSTRING
STRIPADDRESS NATPASCALLS NBPSETENTITY NBPSETNTE LISTEL1 REMOVEHDLBLOCKS
ISMPPOPEN MPPOPEN ATPLOAD NBPEXTRACT
""".split()

# After CMain the 1.0 game owns the next 75 jump-table slots. The remaining
# Main slots are the following runtime and Toolbox entry points. Several
# inside NATPASCALLS occur in a different order from their jump slots.
EXPORTS = """
_XTOI _XTOIS dtors__Fv ULMULT LDIVT ULDIVT LMODT ULMODT NEWPTR NEWPTRSYS
NEWPTRCLEAR SETPTRSIZE NEWHANDLE NEWHANDLECLEAR GETHANDLESIZE SETHANDLESIZE
REALLOCHANDLE BLOCKMOVE NGETTRAPADDRESS GETDATETIME DELAY EQUALSTRING
PBOPEN PBREAD PBWRITE PBGETVINFO PBGETFINFO PBSETEOF PBEJECT FSCLOSE
GETFINFO GETVOL FLUSHVOL CREATE FSDELETE SETFINFO RSTFLOCK PBLOCKRANGE
PBUNLOCKRANGE PBHGETFINFO OSEVENTAVAIL COUNTAPPFILES GETAPPFILES CLRAPPFILES
PURGESPACE HGETSTATE HGETVOL HOPEN HCREATE HDELETE HGETFINFO HRSTFLOCK
GETWDINFO HANDTOHAND PTRTOXHAND PTRTOHAND GETINDSTRING SYSENVIRONS GESTALT
STRINGTONUM NUMTOSTRING STRIPADDRESS PSETSELFSEND PSENDRESPONSE PGETREQUEST
PSENDREQUEST PCLOSEATPSKT POPENATPSKT PREMOVENAME PCONFIRMNAME PLOOKUPNAME
PREGISTERNAME NBPSETENTITY NBPSETNTE MPPOPEN ATPLOAD NBPEXTRACT
""".split()


@dataclass(frozen=True)
class DiskLayout:
    main_start: int
    first_export: int
    init_slot: int
    world_size: int
    literals: int

    def main_slots(self):
        return {'CMain': FIRST_SLOT, **{name: self.first_export + 8*i
                                       for i, name in enumerate(EXPORTS)}}


# The later Main moves several panels to Main3, removing eight jumps
# before the Toolbox exports. The libraries themselves are unchanged.
DISK10 = DiskLayout(MAIN_START, 0x282, INIT_SLOT, 0x3158, 208)
DISK12 = DiskLayout(0x4524, 0x242, 0x0d52, 0x34f8, 214)
MAIN_SLOTS = DISK10.main_slots()


def _library(directory, name):
    data = (Path(directory)/name).read_bytes()
    require(sha256(data).hexdigest() == LIBRARIES[name], f'Wrong {name} data fork')
    return read_object(data)


def _runtime_modules(runtime):
    # Keep the arguments, QuickDraw globals, constructor/destructor names
    # and standalone environment. The optional command-line buffers between
    # _SAGlbls and __MyEnv are unused in this application.
    data = [m for m in runtime if m['data']]
    environment, = [m for m in data if '__MyEnv' in m['labels']]
    require(data[7]['name'] == '_SAGlbls', 'Unexpected CRuntime globals')
    return data[:8] + [environment]


def runtime_layout(libraries):
    """Keep each SDK module's boundaries through relocation.

    The 3.1 linker trims zeros separately for each data module. Adjacent
    modules can both have nonzero data all the way to their shared edge.
    """
    modules = _runtime_modules(_library(libraries, 'CRuntime310.o'))
    symbols, storage, pointers = link_globals(modules)
    sizes = [m.get('size', m['data_size'] or len(m['content'])) for m in modules]
    require(sum(sizes) == len(storage), 'Wrong MPW 3.1 runtime data size')
    return symbols, storage, pointers, sizes


def runtime_globals(libraries):
    """Return A5-relative symbols, 600 bytes of storage and three pointer sites.

    Pointer values are signed offsets from A5 until the initializer adds
    the application base at load time. These bytes are part of the expanded
    data image and must not be counted separately as program bytes.
    """
    return runtime_layout(libraries)[:3]


def _main_layout(libraries, disk=DISK10):
    runtime = _library(libraries, 'CRuntime310.o')
    strings = _library(libraries, 'CInterface310.o')
    interface = _library(libraries, 'Interface310.o')
    modules = [one(runtime, name) for name in RUNTIME]
    modules.extend(one(strings, name) for name in ('c2pstr', 'p2cstr'))

    # LISTEL1 identifies the anonymous AppleTalk work area. Its object
    # name alone cannot distinguish it from other anonymous modules.
    selected = [m for m in interface if m['name'] in INTERFACE or 'LISTEL1' in m['labels']]
    require(['LISTEL1' if 'LISTEL1' in m['labels'] else m['name'] for m in selected] == INTERFACE,
            'Unexpected diskette Toolbox module order')
    symbols, parts, end = layout(modules + selected, disk.main_start, 'Main')
    require(end - disk.main_start == 4756, 'Wrong Main library extent')
    return runtime, symbols, parts


def library_exports(libraries, disk=DISK10):
    """Map each public library symbol to its segment, offset and A5 jump slot."""
    _, symbols, _ = _main_layout(libraries, disk)
    exports = {name: (1, symbols[name], slot) for name, slot in disk.main_slots().items()}
    exports['_DataInit'] = (21, 4, disk.init_slot)
    return exports


def build_main_libraries(libraries, disk=DISK10):
    """Link the contiguous 90-module tail of CODE 1 and return (offset, bytes) pairs."""
    runtime, symbols, parts = _main_layout(libraries, disk)
    globals_, _, _ = link_globals(_runtime_modules(runtime))
    imports = {'dtors__Fv': disk.main_slots()['dtors__Fv'], '_DataInit': disk.init_slot}
    code = link_segment(parts, dict(symbols, main=GAME_MAIN), globals_, imports)
    return [(disk.main_start, code)]


def build_init_prefix(libraries, disk=DISK10):
    """Build the CODE 21 header, _DATAINIT and ZEROBUFFER before the A5 data."""
    runtime = _library(libraries, 'CRuntime310.o')
    modules = [one(runtime, name) for name in ('_DATAINIT', 'ZEROBUFFER')]
    symbols, parts, end = layout(modules, 4, '%A5Init')
    require(end == 0x11a, 'Wrong diskette initializer size')
    header = struct.pack('>HH', disk.init_slot - FIRST_SLOT, 1)
    return header + link_segment(parts, dict(symbols, _A5Init=end), {}, {})


# CODE 0 specifies the size below A5. The last eight bytes of CODE 21
# locate the data stream. Only verification needs the decoder.
WORLD_SIZE = DISK10.world_size
STREAM_START = 0x11a
TRAILER = struct.pack('>I4s', STREAM_START, b'%A5i')


def _unpack(code, world_size=None):
    """Decode the subset of MPW 3.1 initialization records used on this disk."""
    limit = len(code) - len(TRAILER)
    require(limit >= STREAM_START + 12 and code[limit:] == TRAILER,
            'Missing diskette A5 initializer trailer')
    size, base, count, reserved = struct.unpack_from('>IIHH', code, STREAM_START)
    require((size, base, reserved) == (world_size or WORLD_SIZE, 0, 0), 'Unexpected A5 stream header')
    world = bytearray(size)
    cursor = STREAM_START + 12
    spans, pointers = [], []
    end = 0
    for _ in range(count):
        require(cursor + 3 <= limit, 'Truncated A5 record')
        tag = code[cursor]
        cursor += 1
        # Literal lengths 1..15 occupy the low nibble. All longer
        # literals on this disk fit in the next byte. The only other
        # operation adds A5 to an already initialized longword.
        if tag == 0x10:
            require(cursor + 3 <= limit, 'Truncated A5 literal length')
            length = code[cursor]
            cursor += 1
            require(length >= 16, 'Overlong A5 literal length')
        else:
            require(0 < tag < 16 or tag == 0x60, 'Unknown A5 operation')
            length = tag & 15
        offset, = struct.unpack_from('>H', code, cursor)
        cursor += 2
        if tag == 0x60:
            require(offset % 2 == 0 and offset + 4 <= size and
                    (not pointers or offset >= pointers[-1]+4), 'Invalid A5 pointer')
            pointers.append(offset)
        else:
            require(not pointers and end <= offset and offset + length <= size and
                    cursor + length <= limit, 'Invalid A5 literal extent')
            end = offset + length
            world[offset:end] = code[cursor:cursor+length]
            spans.append((offset, end))
            cursor += length
    if cursor % 2 and code[cursor:cursor+1] == b'\0':
        cursor += 1
    require(cursor == limit, 'Unexpected trailing A5 stream bytes')
    return bytes(world), spans, pointers


def encode_stream(world, spans, pointers):
    """Write MPW 3.1 storage spans without merging adjacent variables."""
    data = bytearray(struct.pack('>IIHH', len(world), 0, len(spans) + len(pointers), 0))
    previous = 0
    for start, end in spans:
        length = end - start
        require(previous <= start < end <= len(world) and length <= 255,
                'Invalid diskette A5 literal')
        previous = end
        if length < 16:
            data.append(length)
        else:
            data.extend((0x10, length))
        data.extend(struct.pack('>H', start))
        data.extend(world[start:end])
    previous = 0
    for offset in pointers:
        require(previous <= offset <= len(world) - 4 and not offset % 2,
                'Invalid diskette A5 pointer')
        previous = offset + 4
        data.extend(struct.pack('>BH', 0x60, offset))
    # The trailer starts on a word boundary even with an odd final literal.
    if len(data) % 2:
        data.append(0)
    return bytes(data) + TRAILER


def _rebase(world, pointers, a5):
    require(0 <= a5 <= 0xffffffff, 'A5 must be a 32-bit address')
    data = bytearray(world)
    for offset in pointers:
        value, = struct.unpack_from('>i', world, offset)
        struct.pack_into('>I', data, offset, (a5 + value) & 0xffffffff)
    return bytes(data)


def decode_globals(code, a5=0, *, world_size=None):
    """Expand CODE 21 for inspection. With a5=0 pointers remain A5-relative."""
    world, _, pointers = _unpack(code, world_size)
    return _rebase(world, pointers, a5)


def verify_globals(code, libraries, a5=0, *, world_size=None):
    """Check the compression round trip and independent SDK storage definitions.

    The round trip retains the original game data boundaries. This verifies
    the codec and runtime but gives no credit for recovering game data.
    """
    world, spans, pointers = _unpack(code, world_size)
    require(encode_stream(world, spans, pointers) == code[STREAM_START:], 'A5 codec mismatch')
    _, data, sites = runtime_globals(libraries)
    start = len(world) - len(data)
    require(world[start:] == data and pointers == [start + p for p in sites],
            'Diskette runtime storage or pointer list differs from MPW 3.1')
    return _rebase(world, pointers, a5)


def check_object_globals(world, raw, layout, unit=''):
    """Compare a compiler object's named static storage to the expanded A5 image."""
    require(len(world) == WORLD_SIZE, 'Unexpected diskette A5 size')
    seen = set()
    for module in read_object(raw, literal_prefix=unit):
        if not module['data']:
            continue
        name = module['name']
        require(name in layout and name not in seen and not module['refs'],
                f'Unresolved or duplicate static data in {name}')
        seen.add(name)
        address, size = layout[name]
        storage = module.get('size', module['data_size'] or len(module['content']))
        start = len(world) + address
        require(len(module['content']) <= storage == size and 0 <= start and address + size <= 0,
                f'Wrong diskette storage extent for {name}')
        value = bytes(module['content']).ljust(size, b'\0')
        require(value == world[start:start+size], f'Initial value differs for {name}')
    return len(seen)
