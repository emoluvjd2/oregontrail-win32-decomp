"""Read Win16 KERNEL imports from Borland's paged OMF IMPORT.LIB."""

import struct
from pathlib import Path


def kernel_imports(path: Path) -> dict[str, int]:
    """Return uppercase internal names and ordinals from Borland IMPDEF records."""
    data = path.read_bytes()
    if len(data) < 10 or data[0] != 0xf0:  # LIBHDR
        raise ValueError('Missing OMF library header')
    length, dictionary, blocks = struct.unpack_from('<HIH', data, 1)
    page = length + 3
    if (page < 16 or page & (page - 1) or dictionary % 512
            or dictionary + blocks * 512 != len(data)):
        raise ValueError('Invalid OMF library bounds')

    imports = {}
    pos = page
    while pos + 3 <= dictionary:
        kind, size = struct.unpack_from('<BH', data, pos)
        end = pos + 3 + size
        if not size or end > dictionary:
            raise ValueError(f'Bad OMF record length at {pos:#x}')
        if kind == 0xf1:  # LIBEND fills the gap before the dictionary.
            if end != dictionary or not imports:
                raise ValueError('Invalid library end or missing KERNEL imports')
            return imports
        if kind == 0x8a:  # MODEND. Each next member starts on a fresh page.
            pos = (end + page - 1) // page * page
            continue

        # COMENT class A0, subtype IMPDEF. The ordinal flag precedes
        # two counted ASCII strings, the internal name and the DLL name.
        record = data[pos + 3:end - 1]
        if kind == 0x88 and record[1:3] == b'\xa0\x01':
            if len(record) < 6 or sum(data[pos:end]) % 256:
                raise ValueError(f'Invalid IMPDEF record at {pos:#x}')
            module = 5 + record[4]
            if module == 5 or module >= len(record):
                raise ValueError(f'Bad IMPDEF name at {pos:#x}')
            target = module + 1 + record[module]
            if target > len(record) or not record[module]:
                raise ValueError(f'Bad IMPDEF module at {pos:#x}')
            if record[module + 1:target].upper() == b'KERNEL':
                if record[3] != 1 or target + 2 != len(record):
                    raise ValueError('Expected a KERNEL import by ordinal')
                name = record[5:module].decode('ascii').upper()
                ordinal, = struct.unpack_from('<H', record, target)
                if not ordinal or name in imports:
                    raise ValueError(f'Invalid or duplicate KERNEL import {name}')
                imports[name] = ordinal
        pos = end
    raise ValueError('Missing OMF library end')
