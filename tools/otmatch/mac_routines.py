"""Build and validate the Macintosh string and graphics routines."""
from hashlib import sha256

from check_mac_mpw import ROOT, read_object, require
from mac_mpw_guest import compile_unit
from mac_pixel_flow import LAYOUT


SOURCES = {
    'strings': ('7bd792ca812e6d19c87b11b6b204e7e07801b28b490ee72a83496e8ef853d153', 258),
    'rows': ('c92e8f3d62737b1b027052794a8a8741f60cdf3ab305a8fd6bcb089b5f969893', 4936),
    'transfer': ('2e319704f75b732ded334486bd135f768e64b14c3b17e1651452bf47249e8941', 1360),
    'background': ('ef4f21725bba54337392725eb444eaaedb173741d096ba6e0ca6f0793523df80', 778),
    'unpack': ('59f6bd0c887865631516014ea1072fd18c40f81c85d10c5264f077ceaed47bec', 582),
}
OBJECTS = {
    'strings.o': '2453b9a70b41e7a4f2111c1187ec7d44a4b98bea4a0bea160a840c86bc2fd13b',
    'rows.o': '9ac442024fee1c9532646db79ab078be78f4f8897b31b4a7232885ca909122ba',
    'transfer.o': '3995f8d4e1f0a3e7b30c6b2f5e7e5c9b8450bce54128667cb0d3a7defd6956e1',
    'background.o': '57c55b613aa2235ea101b4c6b6c7b4caadc35bd31935edc4ccbc22c28d4e5fd5',
    'unpack.o': '7eb2cfd2473645f15cbfdd96151b8547b6c5902876b13edac87f6070f10aa4dc',
}

# One procedure owns both background entries and its two local fill
# loops. The independent CD scanner also bounds the loops separately.
SCOPES = (
    ('COPYSTRING', 1, 4), ('EDITSTRING', 1, 0x22),
    ('MASKROWS', 6, 0x184e), ('COPYROWS', 6, 0x2aaa),
    ('TRANSFERBITS', 6, 0x323e), ('CLEARBACKGROUND', 6, 0x3760),
    ('UNPACKFIELDS', 1, 0x158e), ('UNPACKRUNS', 1, 0x16be),
    ('EXPANDPALETTEINDICES', 1, 0x1744),
)
TABLES = {
    'MASKROWS': 'maskRowOffsets', 'COPYROWS': 'copyRowOffsets',
    'TRANSFERBITS': 'transferEdges', 'CLEARBACKGROUND': 'backgroundEdges',
    'UNPACKFIELDS': 'unpackTables', 'EXPANDPALETTEINDICES': 'indexContinuation',
}


def modules(objects):
    """Check exported modules and every reference to a C table."""
    require(objects.keys() == OBJECTS.keys(), 'Incomplete Mac routine objects')
    result = []
    for filename, pin in OBJECTS.items():
        raw = objects[filename]
        require(sha256(raw).hexdigest() == pin, f'Wrong MPW Asm object {filename}')
        result.extend(read_object(raw, assembler=True))
    require(len(result) == len(SCOPES), 'Wrong MPW Asm procedure count')
    for module, (name, number, start) in zip(result, SCOPES):
        refs = []
        if name in TABLES:
            label = TABLES[name]
            n, table, _, sites = LAYOUT[label]
            require(n == number and table == start + module['size'], f'Misplaced {label}')
            refs = [(pc+2-start, 0x10, label, None) for pc, _, _ in sites]
        require(module['name'] == name and module['segment'] == ('Main' if number == 1 else 'Animator')
                and not module['data'] and not module['labels'] and not module['gaps']
                and module['size'] == len(module['content']) and sorted(module['refs']) == refs,
                f'Unexpected MPW Asm procedure {name}')
        del module['size']
    return result


def build(root, kit):
    """Kits with just the C compiler still build the C portions of both segments."""
    if not any((kit/name).exists() for name in ('Asm.data', 'Asm.rsrc')):
        return None
    directory = root/'routines'
    directory.mkdir()
    objects = {}
    for name, (pin, size) in SOURCES.items():
        source = (ROOT/'src/otmac'/f'{name}.a').read_bytes().replace(b'\r\n', b'\n')
        objects[name+'.o'] = compile_unit(directory, kit, name, source, pin, size)
    modules(objects)
    for filename, raw in objects.items():
        (directory/filename).write_bytes(raw)
    return directory
