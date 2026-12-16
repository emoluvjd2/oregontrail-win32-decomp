"""Exercise the CD and MPW ReflectRows routines on a 68000 with real MPW arithmetic."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_mpw import one, read_object, unpack_globals
from check_mac_mpw_game import ARITHMETIC
from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require
from link_mac_code import relocate


REVERSE = bytes(int(f'{x:08b}'[::-1], 2) for x in range(256))
GUARD = bytes(range(32))
# Depth, width, row bytes, height. Include both packed and word-padded mono rows.
CASES = [(8, 0, 0, 1), (8, 9, 12, 0), (8, 1, 1, 1), (8, 11, 12, 3),
         (8, 256, 256, 2), (8, 0, 460, 4), (4, 0, 230, 3), (4, 9, 6, 2),
         (1, 0, 0, 1), (1, 7, 2, 0), (1, 2048, 256, 2), (1, 459, 58, 5)]
for width in range(1, 33):
    stride = (width + 7) // 8
    CASES.append((1, width, stride, 3))
    if stride % 2:
        CASES.append((1, width, stride + 1, 3))


def reflected(row, depth, width):
    if depth != 1:
        return row[::-1]
    # Reverse exactly the visible sample bits. Unused bits become zero,
    # and an alignment byte following the last pixel stays untouched.
    bits = ''.join(f'{x:08b}' for x in row)[:width][::-1] + '0' * (-width % 8)
    packed = bytes(int(bits[i:i+8], 2) for i in range(0, len(bits), 8))
    return packed + row[len(packed):]


def check(code, main, calls):
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
    entry, done, runtime, a5 = 0x10000, 0x10f00, 0x11000, 0x20000
    handle, scratch, pixels, stack = 0x22000, 0x24000, 0x26000, 0x2f000
    table = a5 - 0x220e
    cpu.mem_map(entry, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.mem_write(entry, code)
    cpu.mem_write(runtime, main)
    cpu.mem_write(a5 - 0x2fa6, struct.pack('>I', handle))
    cpu.mem_write(handle, struct.pack('>I', scratch))
    cpu.mem_protect(entry, 0x7000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
    cpu.mem_protect(a5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)

    # Stand in for LoadSeg only. Main executes the actual division, remainder
    # and multiplication routines with the original stack and registers.
    def dispatch(cpu, pc, size, user):
        cpu.reg_write(reg.UC_M68K_REG_PC, runtime + calls[pc - a5])

    cpu.hook_add(unicorn.UC_HOOK_CODE, dispatch, begin=a5, end=a5+0xfff)
    writes = []

    def table_write(cpu, access, address, size, value, user):
        writes.append(address)

    cpu.hook_add(unicorn.UC_HOOK_MEM_WRITE, table_write, begin=table, end=table+255)
    for depth, width, stride, height in CASES:
        source = bytes((37*i + 0x93) % 256 for i in range(height * stride))
        rows = [source[j*stride:(j+1)*stride] for j in range(height)]
        expected = b''.join(reflected(row, depth, width) for row in rows)
        for warm in (False, True):
            label = f'{depth} bpp, {width}x{height}, stride {stride}, warm={warm}'
            initial = REVERSE if warm else bytes(256)
            for base, data in ((table, initial), (pixels, source), (scratch, bytes(stride))):
                cpu.mem_write(base-len(GUARD), GUARD + data + GUARD)
            cpu.mem_write(stack, struct.pack('>6I', done, pixels, stride, height, depth, width))
            cpu.reg_write(reg.UC_M68K_REG_A5, a5)
            cpu.reg_write(reg.UC_M68K_REG_A6, stack+0x200)
            cpu.reg_write(reg.UC_M68K_REG_A7, stack)
            writes.clear()
            cpu.emu_start(entry, done, count=100000)
            require(cpu.reg_read(reg.UC_M68K_REG_PC) == done and
                    cpu.reg_read(reg.UC_M68K_REG_A7) == stack+4, f'Bad return at {label}')
            initialized = list(range(table, table+256)) if depth == 1 and not warm else []
            require(writes == initialized, f'Unexpected table writes at {label}')
            for base, data in ((table, REVERSE if depth == 1 else initial), (pixels, expected),
                               (scratch, rows[-1] if rows else bytes(stride))):
                result = cpu.mem_read(base-len(GUARD), len(data)+2*len(GUARD))
                require(result == GUARD + data + GUARD, f'Wrong bytes at {base:#x} for {label}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='MPW helpers.o')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    raw = args.fork.read_bytes()
    require(sha256(raw).hexdigest() == CD_SHA256, 'Wrong Mac fork')
    resources = mac_resources(raw)
    world = unpack_globals(resources['CODE', 23][1])
    require(world[-0x220e:-0x210e] == bytes(256), 'Wrong initial reversal table')
    runtime = resources['CODE', 1][1]
    slots = {target: slot for slot, target in jump_table(resources).items()}
    names = {}
    for name, (start, size, digest) in ARITHMETIC.items():
        require(sha256(runtime[start:start+size]).hexdigest() == digest, f'Wrong {name}')
        names[name] = (1, start + 8)
    calls = {slots[target]: target[1] for target in names.values()}
    module = one(read_object(args.object.read_bytes()), 'ReflectRows')
    require(module['segment'] == 'Display' and not module['gaps'] and not module['labels'],
            'Wrong ReflectRows module')
    fields = {'imageBuffer': (-0x2fa6, 4), 'reverseBits': (-0x220e, 256)}
    uses = Counter()
    body, counts = relocate(module, 10, 0x3b52, names, fields, slots, uses)
    original = resources['CODE', 10][1][0x3b52:0x3d5e]
    require(body == original and counts == {'data': 5, 'cross': 3} and uses == Counter(names.keys()),
            'Incorrect MPW ReflectRows or relocations')
    for code in (original, body):
        check(code, runtime, calls)
    print(f'ReflectRows passed {len(CASES)} shapes with cold and warm tables on both builds.')


if __name__ == '__main__':
    main()
