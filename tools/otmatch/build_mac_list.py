"""Build a replaceable list definition with Apple's MacApp 3.0.1 API.

The SDK is a build tool here. None of its library routines is placed
in the application, and generating the template needs no CD input.
"""
from collections import Counter
from hashlib import sha256
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_mpw import OBJECTS, one, read_object
from check_mac_scopes import require
from link_mac_code import relocate


MACAPP = '60ee8456b60b33f4c4bac1958b2983eb9b03ddad8f1fc176f6f8d8057c060383'
PATCH = 'PATCHJMPINSTRUCTION'
TRAP = 'NGETTRAPADDRESS'
LIBRARIES = {
    'MacApp.lib': (MACAPP, (PATCH, 'FLUSHCACHE', 'TRAPEXISTS', 'GETTRAPTYPE',
                            'NumToolboxTraps__Fv')),
    'Interface323.o': (OBJECTS['Interface323.o'],
                       (TRAP, 'FLUSHINSTRUCTIONCACHE', 'FLUSHDATACACHE')),
}
# UPatch.h declares JmpInstructionTemplate as a short and a procedure address.
DEFINITION_SIZE = struct.calcsize('>hI')


def link_library(archives):
    """Put the eight unmodified SDK modules in a private near-code segment."""
    offsets = {}
    modules = []
    size = 0
    for filename, (digest, names) in LIBRARIES.items():
        raw = archives[filename]
        require(sha256(raw).hexdigest() == digest, f'Unexpected {filename} data fork')
        library = read_object(raw)
        for name in names:
            module = one(library, name)
            require(not module['gaps'] and not module['labels'] and len(module['content']) % 2 == 0,
                    f'Invalid library procedure {name}')
            modules.append(module)
            offsets[name] = (1, size)
            size += len(module['content'])
    image = bytearray()
    uses = Counter()
    for module in modules:
        start = offsets[module['name']][1]
        body, counts = relocate(module, 1, start, offsets, {}, {}, uses)
        require(counts == Counter(local=len(module['refs'])), 'Expected only near SDK calls')
        image.extend(body)
    require(uses.keys() == offsets.keys() - {PATCH} and len(image) == 302,
            'Incomplete list resource builder')
    return bytes(image), {name: start for name, (_, start) in offsets.items()}


def make_definition(code, offsets, callback=0):
    """Invoke PatchJmpInstruction(template, callback) using the Pascal ABI."""
    base, stop, output, stack = 0x10000, 0x10f00, 0x20100, 0x22f00
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
    cpu.mem_map(base, 0x1000)
    cpu.mem_map(0x20000, 0x3000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.mem_write(base, code)
    cpu.mem_protect(base, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
    guard = bytes(range(16))
    cpu.mem_write(output - len(guard), guard + bytes([0xa5])*DEFINITION_SIZE + guard)
    cpu.mem_write(stack, struct.pack('>III', stop, callback, output))
    cpu.reg_write(reg.UC_M68K_REG_A7, stack)
    cpu.reg_write(reg.UC_M68K_REG_A6, stack + 0x80)
    cpu.reg_write(reg.UC_M68K_REG_A4, 0x123456)

    # A 68000 has no on-chip cache. Emulate only the two OS address
    # lookups made by TrapExists. For the cache service, Mac OS returns
    # the same address as for its unimplemented trap. All other code,
    # including the cache test, runs directly from the linked SDK.
    pc = base + offsets[PATCH]
    for displacement, trap in ((10, 0xa89f), (14, 0xa198)):
        query = base + offsets[TRAP] + displacement
        cpu.emu_start(pc, query, count=200)
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == query
                and cpu.reg_read(reg.UC_M68K_REG_D0) & 0xffff == trap,
                'Unexpected Macintosh trap lookup')
        cpu.reg_write(reg.UC_M68K_REG_A0, 0x408000)
        pc = query + 2
    cpu.emu_start(pc, stop, count=200)
    require(cpu.reg_read(reg.UC_M68K_REG_PC) == stop
            and cpu.reg_read(reg.UC_M68K_REG_A7) == stack + 12
            and cpu.reg_read(reg.UC_M68K_REG_A6) == stack + 0x80
            and cpu.reg_read(reg.UC_M68K_REG_A4) == 0x123456, 'Bad return from MacApp')
    data = bytes(cpu.mem_read(output, DEFINITION_SIZE))
    require(cpu.mem_read(output-len(guard), len(guard)) == guard
            and cpu.mem_read(output+len(data), len(guard)) == guard
            and data[2:] == struct.pack('>I', callback), 'Incorrect list record writes')
    return data


def build(directory, libraries, test=False):
    archives = {name: (libraries/name).read_bytes() for name in LIBRARIES}
    code, offsets = link_library(archives)
    data = make_definition(code, offsets)
    if test:
        for filename, raw in archives.items():
            try:
                link_library({**archives, filename: raw[:-1]})
            except ValueError:
                continue
            raise ValueError(f'Accepted truncated {filename}')
        for address in (0x012340, 0x76543210):
            sample = make_definition(code, offsets, address)
            require(sample[:2] == data[:2] and sample != data, 'Invalid list template')
        print('MacApp accepted two distinct callbacks and rejected both truncated libraries.')
    directory.mkdir()
    path = directory/'LDEF-1.bin'
    path.write_bytes(data)
    return dict(file=path.name, start=0, size=len(data), sha256=sha256(data).hexdigest(),
                builder='MacApp 3.0.1 PatchJmpInstruction', libraries={
                    name: digest for name, (digest, _) in LIBRARIES.items()})
