"""Package the 1991 Macintosh diskette application's resource fork.

The writer has no access to the reference program. Supply whole linked
resources keyed by (type, ID). Only the 369 non-program resources come
from the application media. The reserved area also needs two images from
the separately distributed Oregon Color file. No image bytes live here.
"""
from datetime import datetime
from hashlib import sha256
from struct import pack, unpack_from

from check_mac_comparison import mac_resources
from link_mac_code import JUMP_BASE, LOAD_SEG, PUSH_WORD
from mac10_runtime import WORLD_SIZE
from mac_resource_fork import DATA_START, PROGRAM
from recover_rc import require


FORK = '8c116a888d3ad6d4b8ab3c3f06a6157be4ae9dff8221ef1b2945df9c3d4183f5'
CODE_SIZES = (
    3440, 24474, 6706, 21326, 3344, 24098, 5750, 3522, 4402, 3410, 5870,
    862, 684, 7122, 13284, 6560, 13400, 7400, 5654, 3572, 2986, 3488,
)
PROGRAM_SIZES = {('CODE', n): size for n, size in enumerate(CODE_SIZES)}
PROGRAM_SIZES.update({('CDEF', 8): 1170, ('CDEF', 14): 1594,
                      ('CDEF', 10): 2080, ('LDEF', 1): 6})
TYPE_ORDER = (
    'CODE', 'ICON', 'HVof', 'DLOG', 'DITL', 'CURS', 'CNTL', 'CDEF',
    'ics8', 'ics4', 'ics#', 'ICN#', 'icl8', 'icl4', 'Imag', 'cctb',
    'wctb', 'snd ', 'Scpt', 'NFNT', 'FOND', 'MECC', 'PICT', 'CONF',
    'ORGN', 'BNDL', 'FREF', 'vers', 'MBAR', 'MENU', 'STR#', 'ALRT',
    'WIND', 'pltt', 'SIZE', 'LDEF', 'WST#',
)


def jump_table(slots, code_sizes=CODE_SIZES, world_size=WORLD_SIZE):
    """Link CODE 0 solely from the application's and libraries' exported symbols."""
    table = bytearray()
    require(16 + 8*len(slots) == code_sizes[0], 'Incomplete Macintosh diskette jump table')
    previous = 0
    for (number, start), slot in sorted(slots.items(), key=lambda entry: entry[1]):
        # The first word in each record is a segment-relative offset.
        # A5-relative calls enter at the following LoadSeg stub.
        require(slot == JUMP_BASE + len(table) + 2, 'Gap or duplicate in LoadSeg slots')
        require(1 <= number < len(code_sizes) and previous <= number <= previous+1
                and 4 <= start < code_sizes[number] and start % 2 == 0,
                f'Invalid LoadSeg target in CODE {number} at {start:#x}')
        table.extend(pack('>4H', start-4, PUSH_WORD, number, LOAD_SEG))
        previous = number
    require(previous == len(code_sizes)-1, 'Missing initialization segment')
    return pack('>4I', JUMP_BASE+len(table), world_size, len(table), JUMP_BASE) + table


def _data_order():
    """Physical order. The map groups these same IDs by type without reordering them."""
    result = []

    def add(kind, *ids):
        result.extend((kind, number) for number in ids)

    def dialog(number):
        add('DLOG', number)
        add('DITL', number)

    add('CODE', *range(len(CODE_SIZES)))
    add('ICON', 5000, 5004, 5210, 5801, 6001, 6030, 6031, 6032, 6050, 6051, 6052,
        131, 8072, 8071, 8070, 8073, 147, 5803, 5800, 6251, 6252, 6250, 5005, 9999)
    add('HVof', *range(128, 136))
    add('DLOG', 8000, 7000, *range(5800, 4900, -100), 9000, 6000)
    add('DITL', 5700, 5600, 5300, 5100, 5000, 6020, 6030, 6050, 5220, 9031, 9022,
        6170, 9032, 9033, 5710, 6190, 6270, 6280, 9090, 6290, 5230, 5221, 6051, 9019,
        9150, 5310, 6320, 6330, 6031, 9160, 5400, 5200, 5800, 9161, 6281, 9200, 9034,
        9201, 9202, 6121, 6120, 6340, 9030, 6040, 5500, 6060, 6310, 9035, 9021, 9180, 6080)
    add('CURS', 128)
    add('CNTL', 5803, 5802, 5801, 5800, 5004, 5003, 5001, 5000, 6032, 6031, 6030,
        6053, 6052, 6051, 6050, 5210, 6020, 8050, 8051, 8060, 8061, 5005, 8062, 8063,
        5500, 6010)
    add('CDEF', 8, 14)
    add('DITL', 9220, 9000, 9010, 9080, 8070, 8073, 8074, 8071, 8072, 8075, 9020,
        6183, 9100, 9130, 6191)
    add('ics8', 128, 129, 131, 130)
    for kind in ('ics4', 'ics#'):
        add(kind, 128, 130, 129, 131)
    for kind in ('ICN#', 'icl8', 'icl4'):
        add(kind, *range(128, 132))
    add('CDEF', 10)
    add('Imag', 5000, 5800, 9000, 9010)
    add('CNTL', 8071, 8072, 8070, 8073, 6033)
    add('Imag', 128, 129, 5210, 5600, *range(5300, 5307), 6010, 9090, 5310, 5100,
        6080, 9150, 5200, 9030, *range(9160, 9168), 9200, 9201)
    add('cctb', 0)
    add('wctb', 1000)
    add('snd ', 9002, 9003, 9006, 9001, 9004, 9007)
    add('Scpt', 5310)
    add('NFNT', 17847, 16131, 23522, 22669)
    add('FOND', 6322)
    add('ICON', 129)
    add('PICT', 256)
    add('CONF', 1000)
    add('ORGN', 0)
    add('BNDL', 128)
    add('FREF', *range(128, 132))
    add('vers', 1)
    add('MBAR', 1000)
    add('MENU', *range(1000, 1005), 52)
    add('STR#', 1004, 3000, 2003, 2004)
    dialog(2007)
    dialog(2001)
    add('DITL', 2008)
    add('ALRT', 2008)
    add('STR#', 2000, 2001)
    add('DITL', 2003)
    add('ALRT', 2003)
    add('WIND', 1000)
    add('pltt', 0)
    add('SIZE', -1)
    dialog(2050)
    add('PICT', 2050, 2051, 2052, 2070)
    dialog(2004)
    dialog(2030)
    add('STR#', 2002)
    add('MECC', 3)
    add('LDEF', 1)
    add('STR#', 3003)
    add('ALRT', 2005)
    add('DITL', 2005)
    for number in (2040, 2041, 2042, 2045, 2043, 2044, 2047):
        dialog(number)
        if number == 2045:
            add('ALRT', number)
    add('STR#', 2048, 1000, 1001)
    add('MECC', 2)
    add('DITL', 1000)
    add('DLOG', 1000)
    add('DITL', 1001)
    add('ALRT', 1001)
    add('STR#', 1500, 1501, 1502, 1522, 1503, 1523, 1504, 1524, 1505, 1525, 1506,
        1526, 1507, 3002, *range(3004, 3016), 3023, *range(3016, 3022), 3024, 3025, 3026,
        3022, 2049, 2050, 2051, *range(3100, 3118), 3150)
    add('WST#', *range(3151, 3172))
    dialog(2061)
    add('MECC', 4)
    require(len(result) == len(set(result)) == 395, 'Bad resource inventory')
    return tuple(result)


DATA_ORDER = _data_order()

PRELOAD, LOCKED, PURGEABLE = 4, 16, 32
PRELOAD_IDS = {
    'DLOG': {1000}, 'DITL': {1000, 1001, 2003}, 'MECC': {2}, 'ALRT': {1001, 2003},
    'STR#': {1000, 1001, *range(1500, 1508), *range(1522, 1527),
             3008, 3009, 3010, 3011, 3014, 3018, 3019, 3020},
}
PLAIN_IDS = {
    'ICON': {129}, 'DLOG': {2001, 2007}, 'DITL': {2001, 2007, 2008, 2030},
    'CNTL': {5500}, 'MECC': {4}, 'PICT': {256}, 'ALRT': {2008},
}


def _attributes(key):
    kind, number = key
    if key == ('CODE', 1):
        return LOCKED | PRELOAD
    if kind == 'WIND':
        return PURGEABLE | PRELOAD
    if kind in ('MBAR', 'MENU', 'pltt') or number in PRELOAD_IDS.get(kind, ()):
        return PRELOAD
    if kind in ('HVof', 'CURS', 'ics8', 'ics4', 'ics#', 'ICN#', 'icl8', 'icl4',
                'cctb', 'wctb', 'LDEF') or number in PLAIN_IDS.get(kind, ()):
        return 0
    return PURGEABLE


def _saved_handles():
    """Recreate the 54 master-pointer addresses left in the archived map.

    These are historical Resource Manager state, never callable addresses.
    Most form a run of four-byte entries, including the preloaded resources
    in reverse data order. The personalization dialog has a separate group.
    """
    run = [('CODE', n) for n in (9, 8, 14, 6, 3, 16, 20, 5, 21)]
    run.extend(key for key in reversed(DATA_ORDER)
               if _attributes(key) & PRELOAD and key[0] not in ('CODE', 'MENU', 'MBAR'))
    run.extend(('MENU', n) for n in (52, 1004, 1003, 1002, 1001))
    run.extend([('MBAR', 1000), ('CODE', 1), ('MENU', 1000)])
    handles = {key: 0x2916c + 4*i for i, key in enumerate(run)}
    handles.update({('CODE', 2): 0x29234, ('MECC', 4): 0x2fc3a, ('PICT', 256): 0x2fc66,
                    ('DITL', 2001): 0x2fcaa, ('DLOG', 2001): 0x2fcae})
    require(len(handles) == 54, 'Unexpected saved handle count')
    return handles


def _layout(sizes, archival):
    """Compute lengths and references without reading any original offsets."""
    require(sizes and sizes.keys() <= set(DATA_ORDER), 'Unrecognized resource in layout')
    offsets = {}
    data_size = 0
    groups = {}
    for key in DATA_ORDER:
        if key in sizes:
            require(0 <= sizes[key] and data_size < 1 << 24, f'Invalid data extent for {key}')
            offsets[key] = data_size
            data_size += 4 + sizes[key]
            groups.setdefault(key[0], []).append(key)
    # This edition has no resource names. The name list begins at EOF.
    type_start = 28
    first_ref = 2 + 8*len(groups)
    name_start = type_start + first_ref + 12*len(offsets)
    header = pack('>4I', DATA_START, DATA_START+data_size, data_size, name_start)
    types = bytearray(pack('>H', len(groups)-1))
    refs = bytearray()
    handles = _saved_handles() if archival else {}
    for kind in TYPE_ORDER:
        if kind not in groups:
            continue
        group = groups[kind]
        types.extend(pack('>4sHH', kind.encode('ascii'), len(group)-1, first_ref+len(refs)))
        for key in group:
            location = (_attributes(key) << 24) | offsets[key]
            refs.extend(pack('>hhII', key[1], -1, location, handles.get(key, 0)))
    # The next-map link and file reference number are also saved state.
    state = pack('>IhH', 0x1714, 0x11c, 0) if archival else bytes(8)
    index = header + state + pack('>HH', type_start, name_start) + types + refs
    require(len(index) == name_start, 'Missing resource type or reference')
    return header, offsets, index


def _file_record(size):
    """The archived HFS file information at byte 48, including the Str31 tail."""
    name = b'OREGON TRAIL'
    key = pack('>B', len(name)) + name + b' '
    flags = bytes(2)
    finder = pack('>4s4sHhhh', b'APPL', b'ORGN', 0x2140, 16, 77, 0)
    # The catalog name was copied as a full Str31. Its unused tail includes
    # the beginning of the type-2 file record following the aligned key.
    name_field = (key + pack('>BB', 2, 0) + flags + finder)[:32]
    extended = pack('>H', 0x43f7) + bytes(14)
    created = datetime(1991, 4, 2, 15, 25, 4) - datetime(1904, 1, 1)
    return name_field + flags + finder + extended + pack('>III', int(created.total_seconds()), 0, size)


def _reserved(color, size):
    """The remaining 162 bytes span the boundary of two Oregon Color images.

    Both the diskette companion and the CD demo's color file contain the
    same two images. Only the last 212 bytes of the first and the start of
    the next record intersect this window. File information replaces bytes
    48 through 125, and the resource fork header replaces bytes 0 through 15.
    """
    require(color is not None, 'Complete fork needs the Oregon Color resource fork')
    images = mac_resources(color)
    first = images.get(('Imag', 19163), (None, b''))[1]
    second = images.get(('Imag', 19164), (None, b''))[1]
    require(len(first) == 1224 and len(second) == 1066, 'Missing Oregon Color image pair')
    boundary = 212
    window = first[-boundary:] + pack('>I', len(second)) + second[:DATA_START-boundary-4]
    record = _file_record(size)
    require(len(record) == 78, 'Incorrect archived file record size')
    return window[16:48] + record + window[48+len(record):]


def _check_layout(fork, resources, color):
    """Check even an unfinished build's map and framing independently of its code."""
    require(set(resources) == set(DATA_ORDER), 'Unexpected Macintosh 1.0 resource inventory')
    sizes = {key: len(data) for key, (_, data) in resources.items()}
    require({k: n for k, n in sizes.items() if k[0] in PROGRAM} == PROGRAM_SIZES,
            'Unexpected Macintosh 1.0 program sizes')
    header, offsets, index = _layout(sizes, archival=True)
    position = unpack_from('>I', header, 4)[0]
    require(header == fork[:16] and index == fork[position:], 'Different diskette resource map')
    for key, offset in offsets.items():
        require(unpack_from('>I', fork, DATA_START+offset)[0] == sizes[key],
                f'Different resource size at {key}')
    if color is not None:
        reserved = _reserved(color, position+len(index))
        require(fork[16:DATA_START] == reserved, 'Different diskette archive header')


def _pack(assets, linked, color, complete):
    """Build from the separate input sets. A partial collection omits archival state."""
    require(not any(k[0] in PROGRAM for k in assets), 'Program data in media inputs')
    payloads = {**assets, **linked}
    sizes = {k: len(v) for k, v in payloads.items()}
    header, offsets, index = _layout(sizes, archival=complete)
    size = unpack_from('>I', header, 4)[0] + len(index)
    reserved = _reserved(color, size) if complete else bytes(DATA_START-16)
    result = bytearray(header + reserved)
    for key, offset in offsets.items():
        require(len(result) == DATA_START+offset, f'Incorrect data position for {key}')
        result.extend(pack('>I', sizes[key]))
        result.extend(payloads[key])
    result.extend(index)
    require(len(result) == size, 'Incorrect diskette fork size')
    return bytes(result), len(index)


def assemble(fork, linked, *, color=None, partial=False):
    """Return (fork bytes, report). A full application requires all 26 replacements.

    With partial=True a missing resource is absent from the output, never
    padded or supplemented by a fragment from the original application.
    """
    require(sha256(fork).hexdigest() == FORK, 'Wrong Macintosh 1.0 application')
    resources = mac_resources(fork)
    _check_layout(fork, resources, color)
    require(linked.keys() <= PROGRAM_SIZES.keys(), 'Unexpected linked resource')
    for key, body in linked.items():
        require(body == resources[key][1], f'Incorrect linked resource {key}')
    missing = PROGRAM_SIZES.keys() - linked.keys()
    require(partial or not missing, f'Missing program resources: {sorted(missing)}')
    assets = {key: data for key, (_, data) in resources.items() if key[0] not in PROGRAM}
    built, map_size = _pack(assets, linked, color, not missing)
    parsed = mac_resources(built)
    expected = [key for key in resources if key not in missing]
    require(list(parsed) == expected and all(parsed[k] == resources[k] for k in parsed),
            'Incorrect diskette resource collection')
    require(missing or built == fork, 'Complete diskette application differs')
    report = dict(complete=not missing, bytes=len(built), sha256=sha256(built).hexdigest(),
                  program_resources=len(PROGRAM_SIZES), program_bytes=sum(PROGRAM_SIZES.values()),
                  complete_program_resources=len(linked), linked_resource_bytes=sum(map(len, linked.values())),
                  media_resources=len(assets), media_bytes=sum(map(len, assets.values())),
                  missing_program_resources=sorted(missing), map_bytes=map_size)
    return built, report


def self_test(fork, color=None):
    """Exercise strict and partial modes without using any retail program as input."""
    empty, report = assemble(fork, {}, color=color, partial=True)
    parsed = mac_resources(empty)
    require(not report['complete'] and len(parsed) == 369 and empty[16:DATA_START] == bytes(DATA_START-16)
            and not any(key[0] in PROGRAM for key in parsed), 'Empty link retained program or header data')
    rejected = []

    def reject(label, action):
        try:
            action()
        except ValueError:
            rejected.append(label)
        else:
            raise ValueError(f'Accepted invalid diskette input: {label}')

    reject('missing programs', lambda: assemble(fork, {}))
    for key in [('CODE', 0), ('CDEF', 8), ('LDEF', 1), ('PICT', 256)]:
        reject(str(key), lambda: assemble(fork, {key: b''}, partial=True))
    # Exercise the layout check independently of the application digest.
    original = mac_resources(fork)
    for at in ([16, 48, 125, 126, 255] if color is not None else []) + [DATA_START, -1]:
        changed = bytearray(fork)
        changed[at] ^= 1
        reject(f'file offset {at}', lambda: _check_layout(changed, original, color))
    return rejected
