"""Assemble the three 68000 system callbacks independently of the CD."""
from dataclasses import dataclass
from hashlib import sha256

from check_mac_mpw import read_object
from check_mac_scopes import ROOT, require
from mac_mpw_guest import compile_unit


@dataclass(frozen=True)
class Callback:
    name: str
    segment: int
    start: int
    slot: int
    caller: str
    worker: str
    digest: str


CONFIG = Callback('ConfigCompletion', 1, 0x154c, 0x152, 'ListenForConfig', 'ProcessConfigRequest',
                  '76c39e54252fe62339f3bd1499f318f47df365d406ed7bde265cb26c38806871')
PACKET = Callback('PACKETRETRACE', 1, 0x1fd8, 0x19a, 'PktInit', 'DispatchMessages',
                  '6122281f7204eb04b5fcb48d03aaef860596fe783c814345160dc0cdde4ce2aa')
MODEL = Callback('MODELRETRACE', 17, 4, 0xbe2, 'ModelInit', 'AdvanceClock',
                 '24009b3161fb9c397335b68f0f0a8ac9af46fb69815fc30dbce034cd8ed245d3')
ENTRIES = (CONFIG, PACKET, MODEL)
SCOPES = tuple((e.name, e.segment, e.start) for e in ENTRIES)
SOURCE = 'e4d0aa519f916886b635f52db24f28167612f6299c5f9845fca36f8d31f84b85'
OBJECT = '4b8cab981243c2d87c975eec19f251d731d8e5348375338214bc323714fbee6c'


def modules(raw):
    """Check the entire Asm object, including export flags and symbolic calls."""
    require(sha256(raw).hexdigest() == OBJECT, 'Wrong MPW callback object')
    result = read_object(raw, assembler=True)
    require(len(result) == len(ENTRIES), 'Incomplete callback object')
    for entry, module in zip(ENTRIES, result):
        size, site = (22, 12) if entry == CONFIG else (28, 16)
        require(module['name'] == entry.name
                and module['segment'] == ('Main' if entry.segment == 1 else 'Model')
                and not module['data'] and not module['labels'] and not module['gaps']
                and module['size'] == len(module['content']) == size
                and module['refs'] == [(site, 0x10, entry.worker, None)]
                and not any(module['content'][site:site+2]), f'Wrong module for {entry.name}')
        # Asm declares the code length explicitly. Once checked, use
        # the same record shape as a C procedure in the near linker.
        del module['size']
    return result


def build(root, kit):
    """C-only kits still work. A partial or changed assembler is an error."""
    if not any((kit/name).exists() for name in ('Asm.data', 'Asm.rsrc')):
        print('MPW Asm absent. Leaving the three system callbacks open.')
        return None
    source = (ROOT/'src/otmac/callbacks.a').read_bytes().replace(b'\r\n', b'\n')
    directory = root/'entries'
    directory.mkdir()
    raw = compile_unit(directory, kit, 'callback_entries', source, SOURCE, 294)
    modules(raw)
    path = directory/'callbacks.o'
    path.write_bytes(raw)
    return path
