"""Compare the Macintosh indexed blit callers with their MPW C equivalents.

Use synthetic images only. Stop before the row call when clipping leaves
a width of 460. Neither CD dispatch table has an entry for that width.
"""
import argparse
from collections import Counter
from pathlib import Path
import random
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_animator_c import (A5, CLIP, CODE, DST, ENTRIES, FROM, GUARD, MASK,
                                  OBJECT, PIXELS, PORT, PRESERVED, RETURN, SRC, STACK,
                                  TARGET, TO, Machine, assemble, check_pin, pack)
from check_mac_mpw import read_object
from check_mac_mpw_game import OBJECT as GAME_OBJECT
from check_mac_runtime import MAIN_START, load
from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require
from link_mac_code import relocate


CALLERS = {'MaskPixels': 0x15f8, 'CopyPixels': 0x1706}
ROW_CALLS = {0x16f8: 'MASKROWS', 0x1840: 'COPYROWS'}
SECT_RECT = (0x1638, 0x1648, 0x174a, 0x175a)
COPY_MASK = (0x1624, 0x1692)
MULTIPLY = 0x28a
AREA = 0x30a00
SP = reg.UC_M68K_REG_A7
PC = reg.UC_M68K_REG_PC


def machines(resources, game, model, runtime):
    """Verify both callers at CD addresses before moving their five local calls."""
    check_pin(game, GAME_OBJECT, 'game object')
    check_pin(model, OBJECT, 'transfer object')
    original = resources['CODE', 6][1]
    compiled, offsets = assemble(model, runtime)
    candidate = bytearray(compiled)
    multiply = runtime.main_symbols['ULMULT']
    require(jump_table(resources)[MULTIPLY] == (1, multiply), 'Changed ULMULT slot')
    modules = {m['name']: m for m in read_object(game) if m['name'] in CALLERS}
    for name, start in CALLERS.items():
        module = modules[name]
        require(module['segment'] == 'Animator', f'Wrong segment for {name}')
        for layout in (ENTRIES, offsets):
            labels = {symbol: (6, address) for symbol, address in layout.items()}
            labels['ULMULT'] = 1, multiply
            body, counts = relocate(module, 6, start, labels, {}, {(1, multiply): MULTIPLY}, Counter())
            end = start + len(body)
            require(counts['local'] == (1 if name == 'MaskPixels' else 4)
                    and counts['cross'] == 1, f'Wrong references for {name}')
            if layout is ENTRIES:
                require(body == original[start:end], f'Changed {name} caller')
            else:
                require(end <= MAIN_START and not any(candidate[start:end]), 'Caller overlap')
                candidate[start:end] = body

    # Both machines dispatch the multiply slot to the actual SDK procedure.
    require(len(original) <= MAIN_START, 'Animator overlaps the test runtime')
    disc = original.ljust(MAIN_START, b'\0') + runtime.main_code
    return (Surface('disc', disc, ENTRIES, multiply),
            Surface('compiled', bytes(candidate), offsets, multiply))


def intersect(first, second):
    top, left = max(first[0], second[0]), max(first[1], second[1])
    bottom, right = min(first[2], second[2]), min(first[3], second[3])
    return (top, left, bottom, right) if top < bottom and left < right else (0, 0, 0, 0)


class Surface(Machine):
    def __init__(self, name, code, entries, multiply):
        super().__init__(name, code, entries)
        self.multiply = multiply
        self.counts = Counter()
        for site in SECT_RECT + COPY_MASK:
            trap, = struct.unpack_from('>H', code, site)
            require(trap == (0xa8aa if site in SECT_RECT else 0xa817), 'Changed QuickDraw trap')
        # Stop at the A5 slot before fetching any instructions there.
        self.cpu.ctl_exits_enabled(True)
        self.cpu.mem_protect(A5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        for routine in ('COPYROWS', 'MASKROWS', 'TRANSFERBITS'):
            pc = CODE + entries[routine]
            self.cpu.hook_add(unicorn.UC_HOOK_CODE, self.dispatch, routine, begin=pc, end=pc)

    def read(self, address, fmt):
        layout = struct.Struct('>' + fmt)
        return layout.unpack(self.cpu.mem_read(address, layout.size))

    def dispatch(self, cpu, address, size, routine):
        fmt = 'IhIIII' if routine == 'TRANSFERBITS' else 'hhhhII'
        args = self.read(cpu.reg_read(SP)+4, fmt)
        if routine != 'TRANSFERBITS':
            require(0 <= args[1] < 460, 'Invalid indexed dispatch')
        self.calls.append((routine, args))

    def sect_rect(self, sp):
        out, first, second = self.read(sp, 'III')
        box = intersect(self.read(first, 'hhhh'), self.read(second, 'hhhh'))
        self.put(out, 'hhhh', *box)
        self.put(sp+12, 'BB', box[2] > box[0], 0)
        self.cpu.reg_write(SP, sp+12)
        self.counts['SectRect'] += 1

    def invoke(self, method, source, dest, args, boundary):
        self.calls = []
        cpu = self.cpu
        cpu.mem_write(PIXELS-GUARD, source)
        cpu.mem_write(TARGET-GUARD, dest)
        for i, rid in enumerate(PRESERVED):
            cpu.reg_write(rid, 0x22440000+i*187)
        cpu.reg_write(reg.UC_M68K_REG_A5, A5)
        cpu.reg_write(reg.UC_M68K_REG_A6, STACK+0x180)
        cpu.reg_write(SP, STACK)
        saved = [cpu.reg_read(r) for r in PRESERVED]
        cpu.mem_write(STACK, pack('I', RETURN)+args)
        exits = [RETURN, A5+MULTIPLY, *(CODE+p for p in SECT_RECT + COPY_MASK)]
        if boundary:
            exits.extend(CODE+p for p in ROW_CALLS)
        cpu.ctl_set_exits(exits)
        pc = CODE + CALLERS[method]
        for _ in range(9):
            cpu.emu_start(pc, RETURN, count=120000)
            pc, sp = cpu.reg_read(PC), cpu.reg_read(SP)
            if pc == RETURN:
                break
            if pc == A5 + MULTIPLY:
                self.counts['ULMULT'] += 1
                pc = CODE + self.multiply
                continue
            site = pc - CODE
            if boundary and site in ROW_CALLS:
                routine = ROW_CALLS[site]
                params = self.read(sp, 'hhhhII')
                require(params[1] == 460 and not self.calls, 'Unexpected width at stop')
                self.counts[routine+'-boundary'] += 1
                require(cpu.mem_read(TARGET-GUARD, len(dest)) == dest, 'Early pixel write')
                return [(routine, params)], dest
            if site in SECT_RECT:
                self.sect_rect(sp)
            elif site in COPY_MASK:
                # Inspect the six arguments. QuickDraw itself is outside this test.
                self.calls.append(('CopyMask', self.read(sp, 'IIIIII')))
                cpu.reg_write(SP, sp+24)
            else:
                raise ValueError(f'Unexpected stop at {pc:#x}')
            pc += 2
        require(pc == RETURN and cpu.reg_read(SP) == STACK+4, 'Incorrect caller return')
        require(saved == [cpu.reg_read(r) for r in PRESERVED], 'Caller changed preserved state')
        require(cpu.mem_read(STACK+4, len(args)) == args, 'Caller changed arguments')
        require(cpu.mem_read(PIXELS-GUARD, len(source)) == source, 'Caller changed source pixels')
        out = bytes(cpu.mem_read(TARGET-GUARD, len(dest)))
        require(out[:GUARD] == dest[:GUARD] and out[-GUARD:] == dest[-GUARD:], 'Pixel overrun')
        self.counts.update(name for name, _ in self.calls)
        return self.calls, out


def compare(pair, method, width, mode=0, clip=(3, 5, 13, 509), x=5, y=3, origin=(0, 0), depth=8):
    src_stride, dst_stride = 528, 504
    bounds = (3, 5, 13, 509)
    rng = random.Random(420)
    pixels = bytearray(rng.randbytes(src_stride*9 + 2*GUARD))
    pixels[GUARD:-GUARD:3] = bytes(src_stride*3)
    source = bytes(pixels)
    dest = rng.randbytes(dst_stride*10 + 2*GUARD)
    rect = (y, x, y+5, x+width)
    # Compute the expected clip directly, independently of the two
    # simulated SectRect calls. An empty result clears all four edges.
    top, left = max(y, 3, clip[0]), max(x, 5, clip[1])
    bottom, right = min(y+5, 13, clip[2]), min(x+width, 509, clip[3])
    if top >= bottom or left >= right:
        top = left = bottom = right = 0
    w, h = right-left, bottom-top
    masked = method == 'MaskPixels'
    indexed = depth == 8 and w <= 460 and (masked or origin == (0, 0))
    boundary = indexed and w == 460
    if masked:
        args = pack('IIIIIII', SRC, MASK, DST, FROM, FROM, TO, AREA)
    else:
        args = pack('IIIIiII', SRC, DST, FROM, TO, mode, 0, AREA)
    outputs = []
    for machine in pair:
        machine.bitmap(SRC, PIXELS, depth, src_stride, (0, 0, 9, src_stride))
        machine.bitmap(DST, TARGET, depth, dst_stride, bounds)
        machine.bitmap(PORT+2, TARGET, depth, dst_stride, bounds, True)
        machine.put(CLIP+2, 'hhhh', *clip)
        machine.put(AREA, 'hhhh', *clip)
        machine.put(FROM, 'hhhh', *origin, origin[0]+5, origin[1]+width)
        machine.put(TO, 'hhhh', *rect)
        outputs.append(machine.invoke(method, source, dest, args, boundary))
    case = (method, mode, width, clip, x, y, origin, depth)
    require(outputs[0] == outputs[1], f'Different calls or pixels for {case}')
    calls, out = outputs[0]
    if indexed:
        src = PIXELS + (top-y)*src_stride + left-x
        dst = TARGET + (top-3)*dst_stride + left-5
        name = 'MASKROWS' if masked else 'COPYROWS'
        expected_call = name, (h, w, dst_stride, src_stride, dst, src)
    elif masked:
        expected_call = 'CopyMask', (TO, FROM, FROM, DST, MASK, SRC)
    else:
        expected_call = 'TRANSFERBITS', (0, mode, TO, FROM, DST, SRC)
    require(calls == [expected_call], f'Wrong dispatch for {case}')
    if depth != 8 or boundary or not w or (masked and not indexed):
        return

    # Check the actual pixels independently of either emulator. On the
    # indexed path the clipping offset alone selects the source pixel.
    expected = bytearray(dest)
    first_y, first_x = (0, 0) if indexed else origin
    for row in range(top, bottom):
        for col in range(left, right):
            i = GUARD + (row-3)*dst_stride + col-5
            pixel = source[GUARD + (row-y+first_y)*src_stride + col-x+first_x]
            if indexed:
                if not masked or pixel:
                    expected[i] = pixel
            else:
                old = dest[i]
                expected[i] = (pixel, old | pixel, old ^ pixel, old & ~pixel)[mode]
    require(out == expected, f'Wrong clipped pixels for {case}')


def check(pair):
    full = (3, 5, 13, 509)
    positions = ((5, 3, full), (4, 2, full), (5, 3, (4, 6, 7, 469)),
                 (-7, 2, (4, 11, 7, 92)), (502, 9, full), (5, 3, (10, 5, 13, 509)))
    for method in CALLERS:
        for width in (1, 38, 262, 459, 460, 461, 494):
            for x, y, clip in positions:
                for origin in ((0, 0), (1, 2)):
                    for mode in (range(4) if method == 'CopyPixels' else (0,)):
                        compare(pair, method, width, mode, clip, x, y, origin)
        for width in (38, 460, 494):
            compare(pair, method, width, depth=4)
    expected = {'SectRect': 840, 'ULMULT': 380, 'TRANSFERBITS': 187, 'COPYROWS': 140,
                'MASKROWS': 70, 'CopyMask': 11, 'COPYROWS-boundary': 12, 'MASKROWS-boundary': 6}
    for machine in pair:
        require(machine.counts == expected, f'Changed {machine.name} calls {machine.counts}')
    print('426 clipping comparisons passed. 18 stopped before a width-460 indexed call.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='Compiled game helpers.o')
    parser.add_argument('--animator-object', type=Path, required=True, help='Animator C model')
    parser.add_argument('--runtime-dir', type=Path, required=True, help='MPW libraries')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    fork = args.fork.read_bytes()
    check_pin(fork, CD_SHA256, 'CD resource fork')
    pair = machines(mac_resources(fork), args.object.read_bytes(),
                    args.animator_object.read_bytes(), load(args.runtime_dir))
    check(pair)


if __name__ == '__main__':
    main()
