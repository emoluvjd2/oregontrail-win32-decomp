"""Build the Macintosh 1.2 diskette and 1.3 demonstration resource forks.

The two editions share the same 26 executable resources. Each edition
supplies its own 389 other resources, Resource Manager state and the
unused parts of the Finder header. No original application code enters
the writer. The archived file record and all offsets are generated here.
"""

from dataclasses import replace
from datetime import datetime
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from

from check_mac_comparison import mac_resources
import mac10_fork
from mac_program_resources import insert_after
from mac_resource_fork import DATA_START, PROGRAM, Entry, catalog, layout, pack_fork, validate_layout
from recover_rc import require


FORK = '2a6d5d1091ba3f469b3d0cc7e3b5791de149340349059ced492a763705b1b216'
DEMO_FORK = '583a3c137cdfd183d7d3375a7a414ebb06d5ee883e0f7ad624ee34c7c98f3b41'
FINDER = 'ff4326d8d03594b1ff90c1e1b8f1155764a6ad92a4279bb7a9a5eae257c7d6ba'
RESIDUE = 'cf2ef7b105c5e11f5b932367f60a73d41d3de916f748a6a0853502eb0a962bbc'
WORLD_SIZE = 13560
CODE_SIZES = (
    3400, 22456, 6366, 20032, 3366, 24756, 9700, 3540, 4430, 3682, 5866,
    850, 684, 7192, 12808, 6956, 14616, 7420, 5710, 3842, 2986, 3678,
)
CODE_NAMES = (
    None, 'Main', 'About', 'Main2', 'Attract', 'Display', 'Main3', 'Buy',
    'Config', 'Init', 'Ending', 'Export', 'Game', 'Hunt', 'Message',
    'Management', 'Model', 'Raft', 'River', 'Startup', 'UnPack', '%A5Init',
)
PROGRAM_SIZES = {('CODE', n): size for n, size in enumerate(CODE_SIZES)}
PROGRAM_SIZES.update({key: size for key, size in mac10_fork.PROGRAM_SIZES.items()
                      if key[0] in ('CDEF', 'LDEF')})


def jump_table(slots, code_sizes=CODE_SIZES, world_size=WORLD_SIZE):
    """Link CODE 0 from exported procedure positions and their LoadSeg slots."""
    return mac10_fork.jump_table(slots, code_sizes, world_size)


def read_media(path, demo=False):
    """Read a resource fork and insist on the requested edition."""
    fork = Path(path).read_bytes()
    require(sha256(fork).hexdigest() == (DEMO_FORK if demo else FORK),
            'Expected the Macintosh 1.3 demonstration' if demo else 'Expected the Macintosh 1.2 diskette')
    return fork


def _application_catalog(assets, handles):
    """Insert the executable declarations into three independent media orders."""
    media = {e.key: e for e in assets}
    require(len(media) == len(assets) == 389 and not any(k[0] in PROGRAM for k in media),
            'Unexpected number or kind of Macintosh media resources')
    controls = {('CDEF', 8): 'Page', ('CDEF', 14): 'Index', ('CDEF', 10): 'Picture'}
    code = [('CODE', n) for n in range(len(CODE_NAMES))]
    definition = [('LDEF', 1)]
    purgeable, locked, preload = 0x20, 0x10, 0x04

    records = list(media)
    insert_after(records, ('CNTL', 6033), list(controls))
    insert_after(records, ('SIZE', -1), definition)
    insert_after(records, ('WST#', 3171), code)

    # Page and Index stay together. The picture control has its own
    # position in both the data area and the Pascal string list.
    payloads = [e.key for e in sorted(assets, key=lambda e: e.data_order)]
    insert_after(payloads, ('CNTL', 6010), list(controls)[:2])
    insert_after(payloads, ('icl4', 131), list(controls)[2:])
    insert_after(payloads, ('MECC', 3), definition)
    insert_after(payloads, ('WST#', 3171), code)
    strings = [e.key for e in sorted(assets, key=lambda e: e.name_order) if e.name is not None]
    insert_after(strings, ('CNTL', 6010), list(controls)[:2])
    insert_after(strings, ('DITL', 6191), list(controls)[2:])
    strings.extend(code[1:])

    positions = {key: i for i, key in enumerate(payloads)}
    names = {key: i for i, key in enumerate(strings)}
    for key, size in PROGRAM_SIZES.items():
        if key[0] == 'CODE':
            name = CODE_NAMES[key[1]]
            attributes = locked | preload if key[1] == 1 else purgeable
        else:
            name = controls.get(key)
            attributes = purgeable if key in controls else 0
        media[key] = Entry(key, attributes, name, -1, -1, size, handles.get(key, 0))
    return [replace(media[k], data_order=positions[k], name_order=names.get(k, -1))
            for k in records]


def _file_record(size, demo):
    """Reconstruct the HFS catalog information saved at file offset 48."""
    name = b'Oregon Trail'
    location = (0, 128) if demo else (73, 186)
    finder = pack('>4s4sHhhh', b'APPL', b'ORGN', 0x2100, *location, 0)
    # The copied Str31 includes the key's alignment byte and part of
    # the following file record. The two archival copies differ here.
    pad = 32 if demo else 2
    key = pack('>B', len(name)) + name + pack('>B', pad)
    flags = bytes(2)
    name_field = (key + pack('>BB', 2, 0) + flags + finder)[:32]
    created = datetime(1992, 1, 28, 19, 0, 29) - datetime(1904, 1, 1)
    return name_field + flags + finder + bytes(16) + pack('>III', int(created.total_seconds()), 0, size)


def _residue(fork, finder=None):
    """Check the 162 unused header bytes common to both archives.

    This metadata is outside every resource. Its origin can be checked
    independently with the System Folder/Finder fork from the 1.0 disk.
    The two surviving ranges agree with a window in Finder CODE 112.
    """
    residue = fork[16:48] + fork[126:DATA_START]
    require(sha256(residue).hexdigest() == RESIDUE, 'Unexpected Finder header residue')
    if finder is not None:
        require(sha256(finder).hexdigest() == FINDER, 'Unexpected Finder resource fork')
        window = mac_resources(finder)['CODE', 112][1][268:268+DATA_START]
        require(window[16:48] + window[126:] == residue, 'Different Finder window')
    return residue


def _pack(entries, state, residue, demo, assets, linked):
    """The only sources of program payloads here are the linked objects."""
    require(not any(k[0] in PROGRAM for k in assets), 'Program data among media resources')
    require(linked.keys() == PROGRAM_SIZES.keys(), 'Expected all 26 executable resources')
    require(all(len(linked[k]) == n for k, n in PROGRAM_SIZES.items()), 'Incorrect program sizes')
    payloads = {**assets, **linked}
    header, index, _ = layout(entries, state)
    size = unpack_from('>I', header, 4)[0] + len(index)
    reserved = residue[:32] + _file_record(size, demo) + residue[32:]
    return pack_fork(entries, payloads, reserved, state)


def _media(fork, finder):
    digest = sha256(fork).hexdigest()
    require(digest in (FORK, DEMO_FORK), 'Wrong Macintosh application')
    demo = digest == DEMO_FORK
    original, state = catalog(fork, keep_handles=True)
    assets = [e for e in original if e.key[0] not in PROGRAM]
    handles = {e.key: e.handle for e in original if e.handle}
    require(len(handles) == (40 if demo else 31), 'Unexpected saved Resource Manager handles')
    entries = _application_catalog(assets, handles)
    require(entries == original, 'Incorrect application resource declarations or ordering')
    _, index = validate_layout(fork, entries, state)
    return entries, state, _residue(fork, finder), demo, len(index)


def assemble(fork, linked, *, finder=None):
    """Rebuild a complete fork and check all 26 linked resources and the archive."""
    entries, state, residue, demo, map_size = _media(fork, finder)
    original = mac_resources(fork)
    assets = {k: data for k, (_, data) in original.items() if k[0] not in PROGRAM}
    built = _pack(entries, state, residue, demo, assets, linked)
    for key, body in linked.items():
        require(body == original[key][1], f'Incorrect linked resource {key}')
    require(built == fork, 'Complete Macintosh application differs')
    report = dict(complete=True, bytes=len(built), sha256=sha256(built).hexdigest(),
                  program_resources=len(PROGRAM_SIZES), program_bytes=sum(PROGRAM_SIZES.values()),
                  complete_program_resources=len(linked), linked_resource_bytes=sum(map(len, linked.values())),
                  media_resources=len(assets), media_bytes=sum(map(len, assets.values())),
                  map_bytes=map_size, unused_header_bytes=len(residue),
                  finder_verified=finder is not None)
    return built, report


def self_test(fork, finder=None):
    """Verify resource boundaries without borrowing the application's code."""
    entries, state, residue, demo, _ = _media(fork, finder)
    original = mac_resources(fork)
    assets = {k: data for k, (_, data) in original.items() if k[0] not in PROGRAM}
    # A deliberately empty body of each declared length tests both sides
    # of every boundary. It must never pass the real assembly check.
    blanks = {k: bytes(n) for k, n in PROGRAM_SIZES.items()}
    sample = _pack(entries, state, residue, demo, assets, blanks)
    parsed = mac_resources(sample)
    validate_layout(sample, entries, state)
    require(sample[:DATA_START] == fork[:DATA_START] and list(parsed) == list(original)
            and all(parsed[k] == original[k] for k in assets)
            and all(parsed[k][1] == v for k, v in blanks.items()),
            'The writer changed the header, assets or linked payloads')
    rejected = []

    def reject(label, action):
        try:
            action()
        except ValueError:
            rejected.append(label)
        else:
            raise ValueError(f'Accepted invalid Macintosh input: {label}')

    # One exported routine per segment in a synthetic two-segment link.
    sizes = (32, 10, 8)
    slots = {(1, 4): 34, (2, 6): 42}
    table = jump_table(slots, sizes, 512)
    require(unpack_from('>4I', table) == (48, 512, 16, 32)
            and len(table) == 32, 'Wrong LoadSeg header')
    reject('missing slot', lambda: jump_table({(1, 4): 34}, sizes, 512))
    reject('repeated slot', lambda: jump_table({(1, 4): 34, (2, 6): 34}, sizes, 512))
    reject('outside segment', lambda: jump_table({(1, 4): 34, (2, 8): 42}, sizes, 512))
    reject('missing programs', lambda: assemble(fork, {}))
    reject('empty bodies', lambda: assemble(fork, blanks))
    reject('media as code', lambda: assemble(fork, {**blanks, ('PICT', 256): b''}))
    for key in [('CODE', 0), ('CDEF', 8), ('LDEF', 1)]:
        reject(str(key), lambda: assemble(fork, {**blanks, key: b''}))
    for offset in (16, 47, 126, 255):
        changed = bytearray(fork)
        changed[offset] ^= 1
        reject(f'header[{offset}]', lambda: _residue(changed))
    return rejected
