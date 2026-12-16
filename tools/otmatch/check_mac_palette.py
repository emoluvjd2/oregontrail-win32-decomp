"""Check both the CD and MPW palette routines on all byte-index pairs."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_a5 import FIELDS, check_accesses, palette_modules
from check_mac_mpw import unpack_globals
from check_mac_scopes import ROOT, CD_SHA256, mac_resources, require
from link_mac_code import relocate


def check(code, table):
    # An MPW C caller passes the pointer and two promoted shorts in
    # longword slots and removes those arguments after the return.
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
    entry, done, a5, data, stack = 0x10000, 0x10f00, 0x1d000, 0x20000, 0x54000
    cpu.mem_map(entry, 0x50000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.mem_write(entry, code)
    cpu.mem_write(a5 - 0x2312, table)
    cpu.mem_protect(entry, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
    cpu.mem_protect(0x11000, 0xf000, unicorn.UC_PROT_READ)

    source = bytes(value for i in range(256) for j in range(256) for value in (i, j))
    guard = bytes(range(32))
    shapes = ((256, 512), (0, 16), (1, 0), (1, 1), (1, 2), (1, 3),
              (7, 6), (13, 19), (101, 104), (29, 460))
    for height, stride in shapes:
        # A short case begins with unequal high and low nibbles.
        size = max(height * stride, 128)
        pixels = source if size == len(source) else bytes((37 * i + 1) % 256 for i in range(size))
        count = height * (stride // 2)
        packed = bytes(table[x] * 16 + table[y]
                       for x, y in zip(pixels[:2*count:2], pixels[1:2*count:2]))
        cpu.mem_write(data - len(guard), guard + pixels + guard)
        cpu.mem_write(stack, struct.pack('>IIII', done, data, height, stride))
        cpu.reg_write(reg.UC_M68K_REG_A5, a5)
        cpu.reg_write(reg.UC_M68K_REG_A6, stack + 0x200)
        cpu.reg_write(reg.UC_M68K_REG_A7, stack)
        cpu.emu_start(entry, done, count=2_000_000)
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == done and
                cpu.reg_read(reg.UC_M68K_REG_A7) == stack + 4, 'Bad return from ReducePixels')
        require(cpu.reg_read(reg.UC_M68K_REG_D0) & 0xffff == stride // 2, 'Wrong packed stride')
        result = bytes(cpu.mem_read(data-len(guard), size + 2*len(guard)))
        require(result == guard + packed + pixels[count:] + guard,
                f'Wrong palette order or overwritten bytes at {height} by {stride}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='MPW application_data.o')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    raw = args.fork.read_bytes()
    require(sha256(raw).hexdigest() == CD_SHA256, 'Wrong Mac fork')
    resources = mac_resources(raw)
    check_accesses(resources)
    routine, palette = palette_modules(args.object.read_bytes())
    name = palette['name']
    table = bytes(palette['content'])
    world = unpack_globals(resources['CODE', 23][1])
    require(table == world[-0x2312:-0x2212] and max(table) == 15, 'Wrong nibble table')
    body, counts = relocate(routine, 10, 0x4640, {}, {name: FIELDS[name][:2]}, {}, Counter())
    original = resources['CODE', 10][1][0x4640:0x46c8]
    require(body == original and counts == {'data': 1}, 'Incorrect MPW converter')
    for code in (original, body):
        check(bytes(code), table)
    print('ReducePixels matched 65,536 ordered index pairs and nine additional stride cases.')


if __name__ == '__main__':
    main()
