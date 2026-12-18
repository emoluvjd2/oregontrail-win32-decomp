"""Lay out the classic Mac resource fork from separate resource payloads.

The CD supplies the non-program resources and their catalogue order.
Reference lists, data and Pascal names use different orders on this disc.
The application build supplies independent program declarations.
"""
from dataclasses import dataclass, replace
from datetime import datetime
from hashlib import sha256
from itertools import groupby
from struct import pack, unpack_from

from check_mac_comparison import mac_resources
from recover_rc import require


PROGRAM = {'CODE', 'CDEF', 'LDEF'}
DATA_START = 256


@dataclass(frozen=True)
class Entry:
    key: tuple[str, int]
    attributes: int
    name: str | None
    data_order: int
    name_order: int
    size: int
    handle: int = 0


def catalog(fork, *, keep_handles=False):
    """Extract order, attributes, lengths and names. Never retain program bodies."""
    parsed = mac_resources(fork)
    base, index, data_size, _ = unpack_from('>4I', fork)
    require(base == DATA_START and base + data_size == index, 'Unexpected data area')
    types, = unpack_from('>H', fork, index+24)
    types += index
    entries = []
    for i in range(unpack_from('>H', fork, types)[0]+1):
        kind, last, offset = unpack_from('>4sHH', fork, types+2+i*8)
        for j in range(last+1):
            number, text, flags, handle = unpack_from('>hhII', fork, types+offset+j*12)
            key = kind.decode('mac_roman'), number
            name, data = parsed[key]
            # Some releases saved Resource Manager handles in the map.
            # They are archival fields only, never pointers to follow.
            require((keep_handles or not handle) and (name is None) == (text == -1),
                    f'Bad reference {key}')
            entries.append(Entry(key, flags >> 24, name, flags & 0xffffff, text, len(data), handle))
    # Store ranks only. Every actual offset must be calculated by the writer.
    by_data = {e.key: i for i, e in enumerate(sorted(entries, key=lambda r: r.data_order))}
    named = sorted((r for r in entries if r.name is not None), key=lambda r: r.name_order)
    by_name = {e.key: i for i, e in enumerate(named)}
    entries = [replace(e, data_order=by_data[e.key], name_order=by_name.get(e.key, -1))
               for e in entries]
    # Keep the Resource Manager map state for archival builds.
    # The reserved space ahead of the payloads is rebuilt independently.
    return entries, fork[index+16:index+24]


def layout(entries, housekeeping):
    """Rebuild both headers and every resource reference, name and length."""
    keys = {e.key for e in entries}
    require(len(keys) == len(entries) and keys, 'Duplicate or empty resource list')
    require(len(housekeeping) == 8, 'Wrong map housekeeping size')
    offsets = {}
    data_size = 0
    for e in sorted(entries, key=lambda r: r.data_order):
        require(0 <= e.size and data_size < 1 << 24, 'Invalid resource size or position')
        offsets[e.key] = data_size
        data_size += 4 + e.size
    name_offsets = {}
    names = bytearray()
    for e in sorted(entries, key=lambda r: r.name_order):
        if e.name is not None:
            spelling = e.name.encode('mac_roman')
            name_offsets[e.key] = len(names)
            names.extend(bytes([len(spelling)]) + spelling)
    groups = [(kind, list(rows)) for kind, rows in groupby(entries, lambda e: e.key[0])]
    require(len(groups) == len({k for k, n in keys}), 'Split resource type')
    types = bytearray(pack('>H', len(groups)-1))
    references = bytearray()
    first = 2 + 8 * len(groups)
    for kind, group in groups:
        require(len(kind.encode('mac_roman')) == 4, 'Bad resource type')
        types.extend(pack('>4sHH', kind.encode('mac_roman'), len(group)-1, first+len(references)))
        for e in group:
            location = (e.attributes << 24) | offsets[e.key]
            references.extend(pack('>hhII', e.key[1], name_offsets.get(e.key, -1), location, e.handle))
    # Four offsets/lengths, eight housekeeping bytes, two table offsets.
    name_start = 28 + len(types) + len(references)
    header = pack('>4I', DATA_START, DATA_START+data_size, data_size, name_start+len(names))
    tables = pack('>HH', 28, name_start) + types + references + names
    return header, header + housekeeping + tables, offsets


def file_record(resource_size, location):
    """Reconstruct the 78-byte HFS record in this edition's reserved area."""
    # Coordinates and creation time belong to the archived copy. The
    # Finder position on the mounted CD and its modification date differ.
    name = 'Oregon Trail CD'.encode('mac_roman')
    created = datetime(1995, 2, 15, 9, 24, 31) - datetime(1904, 1, 1)
    file_flags = pack('>BB', 0, 0)
    finder = pack('>4s4sHhhh', b'APPL', b'OTCD', 0x2100, *location, 0)
    extended_finder = bytes(16)

    # The name occupies a fixed Str31 buffer. The on-disk catalog key
    # ends at the next word boundary. Its following file record starts
    # with type 2, and part of that record fits in the unused name tail.
    key = pack('>B', len(name)) + name
    catalog_file = pack('>BB', 2, 0) + file_flags + finder
    name_field = (key + bytes(len(key) % 2) + catalog_file)[:32]
    require(len(name_field) == 32, 'Incomplete HFS name field')
    sizes = pack('>III', int(created.total_seconds()), 0, resource_size)
    return name_field + file_flags + finder + extended_finder + sizes


def archive_header(entries, runtime, location=(6, 106)):
    """Build the complete 256-byte header without reading the CD header."""
    from check_mac_mpw import OBJECTS, one, read_object
    from check_mac_runtime import layout as place_modules, link_segment

    require(sha256(runtime).hexdigest() == OBJECTS['Runtime323.o'],
            'Unexpected MPW runtime for resource header')
    modules = read_object(runtime)
    # The unused parts of the header coincide with the 3.2-era INTENV
    # segment starting 116 bytes into read. Lay out through _uerror to
    # resolve the three calls still visible in the reserved area.
    order = ('read', 'write', 'ioctl', '_getIOPort', '_initIOPtable',
             '_coreIOExit', '_mapOSerr', '_uerror')
    io = [one(modules, name) for name in order]
    symbols, placements, _ = place_modules(io, 0, 'INTENV')
    window = symbols['read'] + 116
    code = link_segment(placements[:3], symbols, {}, {})
    require(symbols['write'] - window == 36 and symbols['ioctl'] - window == 188
            and window + DATA_START <= len(code), 'Unexpected INTENV layout')

    # The map housekeeping fields affect its contents but never its size.
    header, resource_map, _ = layout(entries, bytes(8))
    map_start = unpack_from('>I', header, 4)[0]
    metadata = file_record(map_start + len(resource_map), location)
    require(len(metadata) == 78, 'Wrong archival file record size')
    return header + code[window+16:window+48] + metadata + code[window+126:window+DATA_START]


def verify_header(header, fork):
    require(len(header) == DATA_START and header == fork[:DATA_START],
            'Reconstructed resource header differs from the CD')


def validate_layout(fork, entries, housekeeping):
    """Compare the full catalogue independently of any gaps in the game."""
    header, resource_map, offsets = layout(entries, housekeeping)
    index = unpack_from('>I', header, 4)[0]
    require(fork[:16] == header and fork[index:] == resource_map, 'Different resource map')
    for e in entries:
        pos = DATA_START + offsets[e.key]
        require(fork[pos:pos+4] == pack('>I', e.size), f'Different size for {e.key}')
    return offsets, resource_map


def pack_fork(entries, payloads, reserved, housekeeping):
    """Construct a fork solely from the explicitly supplied payloads."""
    require(len(reserved) == DATA_START-16, 'Incorrect resource header area')
    require(payloads.keys() == {e.key for e in entries}, 'Missing or excess payloads')
    header, resource_map, offsets = layout(entries, housekeeping)
    result = bytearray(header + reserved)
    for e in sorted(entries, key=lambda r: r.data_order):
        data = payloads[e.key]
        require(len(data) == e.size and len(result) == DATA_START + offsets[e.key],
                f'Incorrect length or offset for {e.key}')
        result.extend(pack('>I', len(data)))
        result.extend(data)
    result.extend(resource_map)
    return bytes(result)


def assemble(fork, linked, header=None, *, application=None):
    """Use only complete, verified replacements for executable resources.

    An incomplete build produces a smaller, inspectable resource collection.
    It has no original program bodies, no placeholder instructions and no
    original reserved bytes. Only a complete build preserves archival metadata.
    """
    entries, housekeeping = catalog(fork)
    if application is not None:
        require(application == entries, 'Program catalogue differs from CD')
        entries = application
    if header is not None:
        verify_header(header, fork)
    offsets, resource_map = validate_layout(fork, entries, housekeeping)
    media = mac_resources(fork)
    program = {k for k in media if k[0] in PROGRAM}
    require(linked.keys() <= program, 'Unexpected linked resource')
    for key, data in linked.items():
        require(media[key][1] == data, f'Incorrect linked resource {key}')
    missing = program - linked.keys()
    payloads = {k: data for k, (_, data) in media.items() if k not in program}
    assets = len(payloads)
    asset_bytes = sum(map(len, payloads.values()))
    payloads.update(linked)
    included = [e for e in entries if e.key in payloads]
    if missing:
        reserved = bytes(DATA_START-16)
        housekeeping = bytes(8)
    else:
        require(header is not None, 'Complete resource fork needs the MPW runtime header')
        reserved = header[16:]
    built = pack_fork(included, payloads, reserved, housekeeping)
    # Use the independent reader, including the signed IDs and MacRoman names.
    check = mac_resources(built)
    if missing:
        index = unpack_from('>I', built, 4)[0]
        require(built[16:DATA_START] == bytes(DATA_START-16) and built[index+16:index+24] == bytes(8),
                'Partial fork retained archival metadata')
    require(list(check) == [e.key for e in included] and all(check[k] == media[k] for k in check),
            'Repacked resources differ')
    require(not missing or (check.keys() & program) == linked.keys(), 'Unlinked program data')
    require(missing or built == fork, 'Full application resource fork differs')
    items = []
    for e in entries:
        key = e.key
        origin = 'media' if key not in program else 'linked' if key in linked else 'pending'
        items.append(dict(kind=key[0], number=key[1], name=e.name, attributes=e.attributes,
                          original_offset=DATA_START+offsets[key]+4, size=e.size, origin=origin,
                          sha256=sha256(payloads[key]).hexdigest() if key in payloads else None))
    report = dict(complete=not missing, bytes=len(built), sha256=sha256(built).hexdigest(),
                  media_resources=assets, media_bytes=asset_bytes,
                  complete_program_resources=len(linked), program_resources=len(program),
                  program_bytes=sum(len(media[k][1]) for k in program),
                  linked_resource_bytes=sum(map(len, linked.values())),
                  map_bytes=len(resource_map), original_entries=len(entries), entries=items)
    return built, report


def self_test(fork, header=None):
    """Validate the writer using a synthetic fork and altered layouts."""
    examples = [
        Entry(('TEST', -4), 0x24, 'Café', 2, 1, 3),
        Entry(('TEST', 11), 0, None, 0, -1, 0),
        Entry(('CODE', 18), 0x14, 'Control', 1, 0, 2),
    ]
    data = {examples[0].key: b'abc', examples[1].key: b'', examples[2].key: b'cd'}
    sample_area = bytes(range(DATA_START-16))
    raw = pack_fork(examples, data, sample_area, bytes(range(8)))
    rows, state = catalog(raw)
    require(examples == rows and raw == pack_fork(rows, data, sample_area, state), 'Fork round trip')
    require(mac_resources(raw) == {e.key: (e.name, data[e.key]) for e in examples},
            'Incorrect synthetic payloads')
    # Exercise both output paths even before all game modules exist.
    supplied = {examples[2].key: data[examples[2].key]}
    header_fields, _, _ = layout(examples, state)
    restored, result = assemble(raw, supplied, header_fields + sample_area)
    require(result['complete'] and restored == raw, 'Full archival fork round trip failed')
    partial, result = assemble(raw, {}, header_fields + sample_area)
    require(not result['complete'] and partial[16:DATA_START] == bytes(DATA_START-16),
            'Partial fork contains reserved data')
    rejected = []
    try:
        assemble(raw, supplied)
    except ValueError:
        rejected.append('missing header')
    else:
        raise ValueError('Full archive accepted without a rebuilt header')
    entries, state = catalog(fork)
    named = next(e for e in entries if e.name)
    for prop, change in [('name', 'different'), ('attributes', named.attributes ^ 1),
                         ('data_order', len(entries)), ('name_order', len(entries)),
                         ('size', named.size + 1)]:
        altered = [replace(e, **{prop: change}) if e == named else e for e in entries]
        try:
            validate_layout(fork, altered, state)
        except ValueError:
            rejected.append(prop)
        else:
            raise ValueError(f'Accepted incorrect resource {prop}')
    for key, bad in [(('CODE', 0), b''), (('CDEF', 8), b''), (('LDEF', 1), b''),
                     (('TEST', 1), b''), (named.key, b'')]:
        try:
            assemble(fork, {key: bad})
        except ValueError:
            rejected.append(str(key))
        else:
            raise ValueError(f'Accepted invalid linked input {key}')
    if header is not None:
        verify_header(header, fork)
        # Test the lengths, catalog copy, both INTENV boundaries,
        # the three relocated calls and the last byte of the window.
        for pos in (7, 16, 47, 48, 64, 82, 117, 121, 125, 126, 157, 221, 237, 255):
            changed = bytearray(header)
            changed[pos] ^= 1
            try:
                verify_header(changed, fork)
            except ValueError:
                rejected.append(f'header[{pos}]')
            else:
                raise ValueError(f'Accepted changed header at {pos}')
    empty, summary = assemble(fork, {}, header)
    require(not any(key[0] in PROGRAM for key in mac_resources(empty))
            and not summary['complete'], 'An empty link acquired program code')
    return rejected
