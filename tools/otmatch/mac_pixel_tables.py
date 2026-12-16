"""Compile and place the Main and Animator read-only pixel tables.

MPW emits these as data modules. Their consumers use PC-relative
addresses, so the linker places them in CODE, outside the A5 image.
"""
from hashlib import sha256
import struct

from check_mac_mpw import ROOT, read_object, require
from mac_mpw_guest import compile_unit
from mac_pixel_flow import LAYOUT, check_references


SOURCE = '35b98a37e86009ceb33fa9a3c5e8d28e1048235d887834ffd31560b583bd03bd'
OBJECT = '46843056fe54c84b339245f6749b9e288fe599a00db32b8f7b03e8d22f4c3b64'


def build(directory, kit):
    source = (ROOT/'src/otmac/pixel_tables.c').read_bytes().replace(b'\r\n', b'\n')
    raw = compile_unit(directory, kit, 'pixel_tables', source, SOURCE, 2300)
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected compiled pixel tables')
    path = directory/'pixel_tables.o'
    path.write_bytes(raw)
    return path


def tables(raw):
    """Yield whole, named initializers. No relocation or byte edits are necessary."""
    require(sha256(raw).hexdigest() == OBJECT, 'Wrong pixel table object')
    modules = read_object(raw)
    require(len(modules) == len(LAYOUT) and {m['name'] for m in modules} == set(LAYOUT),
            'Incomplete pixel table object')
    for module in modules:
        name = module['name']
        number, start, size, _ = LAYOUT[name]
        body = module['content']
        require(module['data'] and not module['refs'] and not module['gaps']
                and not module['labels'] and module['data_size'] == len(body) == size,
                f'Invalid pixel table {name}')
        yield name, number, start, body
