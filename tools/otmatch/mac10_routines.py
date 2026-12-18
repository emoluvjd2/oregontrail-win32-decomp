"""Build the diskette's seven Main helpers and three system callbacks.

The diskette has no separate MaskRows or CopyRows procedures. Only four
initializers from the shared pixel table object are live in this link.
"""
from collections import Counter
from hashlib import sha256

from check_mac_mpw import ROOT, read_object, require
from link_mac_code import relocate
from mac10_layout import FUNCTIONS
import mac_callback_entries as callbacks
from mac_mpw_guest import compile_unit
import mac_pixel_tables
from mac_routines import TABLES


# Source digest, object length and digest of the complete MPW Asm object.
SOURCES = {
    'strings': ('5c074f51189a4af0d2c9069c705c9dc629e4f27f1b582b2dfc0107fd017ea91e', 258,
                '0e8889f9e0af5615b7a13d08469c7e212921935047c81f44f350cb2448bc7c6f'),
    'transfer': ('9f80ccf3ad6744f08651602afa041eb1d3a1bfc8a8b44c8c427fa554e0b3949c', 1356,
                 '9a1a0f3237603662a6209f60378e300f2dd4e27cc41f38dde28cc154f54668a2'),
    'background': ('0e2f01e564a67a55730930ccc7aa5930f346588a8b97eb000977f07fcef76684', 774,
                   '843fb88f360d4bec69717f784184ee45a56c4eb5f0b557b92ef7ebb9a718ca70'),
    'fields': ('6d2637dd5a6e3d0fcb91f152b27ab10d87367a7e75349307871bc6328e2452fa', 582,
               '6af9f523d713a3a3e8b0891403b69b0e99278c42839cd0cf032f28c830a2bbd9'),
}

# All four tables follow their last instruction. Each reference records
# the LEA location, destination address register and field byte offset.
LAYOUT = {
    'transferEdges': (1, 0x1438, 34, ((0x1110, 0, 0), (0x1144, 0, 2), (0x1172, 0, 0))),
    'backgroundEdges': (1, 0x1710, 34, ((0x1578, 0, 0), (0x15ac, 0, 2))),
    'unpackTables': (1, 0x17ca, 152, (
        (0x175a, 0, 0), (0x1764, 0, 8), (0x176e, 0, 24),
        (0x177e, 1, 40), (0x1784, 2, 96))),
    'indexContinuation': (1, 0x1950, 8, ((0x1912, 0, 0),)),
}


def build(root, kit):
    directory = root/'routines'
    directory.mkdir()
    entries = callbacks.build(root, kit)
    require(entries is not None, 'MPW Asm is required for Macintosh diskette builds')
    tables = mac_pixel_tables.build(directory, kit)
    objects = {}
    for unit, (pin, size, _) in SOURCES.items():
        source = (ROOT/'src/otmac10'/f'{unit}.a').read_bytes().replace(b'\r\n', b'\n')
        raw = compile_unit(directory, kit, 'floppy_'+unit, source, pin, size)
        (directory/f'{unit}.o').write_bytes(raw)
        objects[unit] = raw
    return objects, entries.read_bytes(), tables.read_bytes()


def link(objects, entries, tables, names, slots, functions=FUNCTIONS):
    """Return each named procedure and constant separately for the map."""
    require(objects.keys() == SOURCES.keys(), 'Missing diskette routine object')
    result = {1: [], 16: []}
    modules = callbacks.modules(entries)
    for unit, raw in objects.items():
        require(sha256(raw).hexdigest() == SOURCES[unit][2], f'Unexpected {unit}.o')
        for m in read_object(raw, assembler=True):
            require(m['segment'] == 'Main' and not m['data'] and not m['labels']
                    and not m['gaps'] and len(m['content']) == m['size'],
                    f'Unexpected diskette procedure in {unit}')
            modules.append(m)
    for module in modules:
        name = module['name']
        number, start, _ = functions[name]
        body, _ = relocate(module, number, start, names, {}, slots, Counter(), pixel_layout=LAYOUT)
        if name in TABLES:
            n, address, _, sites = LAYOUT[TABLES[name]]
            require((n, address) == (number, start + len(body))
                    and len(module['refs']) == len(sites), f'Misplaced table in {name}')
        result[number].append((start, name, body))
    for name, _, _, body in mac_pixel_tables.tables(tables):
        if name in LAYOUT:
            number, start, size, _ = LAYOUT[name]
            require(len(body) == size, f'Wrong length for {name}')
            result[number].append((start, name, bytes(body)))
    return result
