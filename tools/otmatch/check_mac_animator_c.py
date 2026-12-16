"""Compare Animator C models and optional linked code with CODE 6 on a 68000.

Exercise synthetic QuickDraw surfaces only. The result is behavioral
evidence and contributes no bytes to the matching application build.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import tempfile

import capstone
import unicorn
from unicorn import m68k_const as reg

from check_mac_mpw import read_object
from check_mac_runtime import MAIN_START, load
from check_mac_scopes import CD_SHA256, ROOT, mac_resources, require, trace
from check_mac_transfers import END, START, check_entries, inspect, self_test
from link_mac_code import QUICKDRAW, relocate
from mac_mpw_guest import compile_unit
from mac_pixel_flow import animator_jumps


SOURCE = '59b357c266499ad8c048a3a297a2efbaf7d296cd439ebc41c650588e9241c3b7'
OBJECT = '0af6cd27c35bb0e92b0354a857ec14d4825dd15e36b9baee96d4d411130ffa55'
OUTPUT = '2fee62a9749d18829c5ff03acd751476130620554e3961844ce444c4793052e1'
ROW_SOURCE = '102c68587d34bf94695b2fba5f65d443fdfe492dfcfca108bd77d76f76389ddd'
ROW_OBJECT = '76c4af5ad86c7f2bf55a0797b0016af0ca4709704994e62e75d8b045b194b781'
UNIT = 'animator_transfers'
ENTRIES = {'MASKROWS': 0x184e, 'COPYROWS': 0x2aaa, 'TRANSFERBITS': 0x323e,
           'CLEARBACKGROUND': 0x3760, 'FILLBACKGROUND': 0x3764}
PRESERVED = [getattr(reg, 'UC_M68K_REG_' + name)
             for name in ('D3', 'D4', 'D5', 'D6', 'D7', 'A2', 'A3', 'A4', 'A5', 'A6')]

# Each machine has a separate code segment, stack, QuickDraw globals,
# region handles, source and destination images, and guard bytes.
CODE, RETURN = 0x10000, 0x1ff00
PORT, CLIP, CLIP_HANDLE = 0x30100, 0x30200, 0x30300
SRC, DST, FROM, TO, MASK = 0x30400, 0x30500, 0x30600, 0x30700, 0x30800
A5, STACK = 0x34000, 0x3f000
PIXELS, TARGET = 0x41000, 0x51000
GUARD, SIZE = 32, 4096
DEPTHS = (1, 2, 4, 8, 16, 32)


def pack(fmt, *values):
    return struct.pack('>' + fmt, *values)


def assemble(obj, runtime):
    """Resolve the experimental object in a private test layout."""
    modules = read_object(obj)
    offsets = {}
    cursor = 4
    for module in modules:
        name = module['name']
        require(not module['data'] and module['segment'] == 'Animator' and name not in offsets,
                f'Unexpected Animator record {name}')
        offsets[name] = cursor
        cursor += len(module['content'])
    require(len(modules) == 13 and cursor - 4 == 1778 and ENTRIES.keys() <= offsets.keys(),
            'Unexpected test procedures')

    # The SDK multiply routine is linked from the original Runtime323.o.
    # Placing it in the test segment makes the calls PC-relative. No CD
    # game bytes or jump-table entries enter the candidate image.
    require(cursor <= MAIN_START, 'Animator tests overlap the SDK routines')
    labels = {name: (6, start) for name, start in offsets.items()}
    labels['ULMULT'] = 6, runtime.main_symbols['ULMULT']
    image = bytearray(MAIN_START)
    uses = Counter()
    for module in modules:
        start = offsets[module['name']]
        body, _ = relocate(module, 6, start, labels, {'qd': QUICKDRAW}, {}, uses)
        image[start:start + len(body)] = body
    image.extend(runtime.main_code)
    return bytes(image), offsets


class Machine:
    """A single read-only code image with synthetic QuickDraw state."""

    def __init__(self, name, code, entries):
        self.name = name
        self.entries = entries
        self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        self.cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        self.cpu.mem_map(CODE, 0x10000)
        self.cpu.mem_write(CODE, code)
        self.cpu.mem_protect(CODE, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        self.cpu.mem_map(0x30000, 0x42000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)

        # A5 points to the current port variable at offset 202 in qd.
        port_ptr = A5 + QUICKDRAW[0] + 202
        self.put(A5, 'I', port_ptr)
        self.put(port_ptr, 'I', PORT)
        self.put(PORT + 28, 'I', CLIP_HANDLE)
        self.put(CLIP_HANDLE, 'I', CLIP)
        self.put(CLIP, 'H', 10)
        # The optional region is deliberately much smaller than the copy.
        self.put(MASK, 'I', MASK + 16)
        self.put(MASK + 16, 'Hhhhh', 10, 0, 0, 1, 1)
        self.results = {}

    def put(self, address, fmt, *values):
        self.cpu.mem_write(address, pack(fmt, *values))

    def bitmap(self, address, base, depth, stride, bounds, handle=False):
        """Build a BitMap, a PixMap, or an indirect color-port PixMap."""
        if handle:
            self.put(address, 'IH', address + 64, 0xc000)
            self.put(address + 64, 'I', address + 72)
            address += 72
        color = depth > 1 or handle
        self.put(address, 'IHhhhh', base, stride | (0x8000 if color else 0), *bounds)
        if color:
            self.put(address + 32, 'H', depth)

    def run(self, routine, params, source, dest, case, *, limit=150000):
        """Invoke the Pascal entry and check its return and preserved state."""
        cpu = self.cpu
        cpu.mem_write(PIXELS - GUARD, source)
        cpu.mem_write(TARGET - GUARD, dest)
        for i, register_id in enumerate(PRESERVED):
            cpu.reg_write(register_id, 0x12554865 + i * 469)
        cpu.reg_write(reg.UC_M68K_REG_A5, A5)
        cpu.reg_write(reg.UC_M68K_REG_A6, STACK + 0x180)
        cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        cpu.mem_write(STACK, pack('I', RETURN) + params)
        before = [cpu.reg_read(r) for r in PRESERVED]
        where = f'{self.name} {routine} {case}'
        try:
            cpu.emu_start(CODE + self.entries[routine], RETURN, count=limit)
        except unicorn.UcError as error:
            pc = cpu.reg_read(reg.UC_M68K_REG_PC)
            raise ValueError(f'{where} stopped at {pc:#x}') from error
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == RETURN, f'{where} failed to return')
        require(cpu.reg_read(reg.UC_M68K_REG_A7) == STACK + 4 + len(params),
                f'{where} left an unbalanced stack')
        require(before == [cpu.reg_read(r) for r in PRESERVED],
                f'{where} changed preserved registers')
        require(cpu.mem_read(PIXELS - GUARD, len(source)) == source,
                f'{where} modified the source buffer')
        value = bytes(cpu.mem_read(TARGET - GUARD, len(dest)))
        require(value[:GUARD] == dest[:GUARD] and value[-GUARD:] == dest[-GUARD:],
                f'{where} modified a guard region')
        self.results[case] = sha256(value).hexdigest()
        return value


class DiscTrace:
    """Compare executed instruction addresses and jump destinations to the static graph."""

    def __init__(self, cpu, code):
        self.jumps = animator_jumps(code)
        decoder = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000)
        edges, _, _, errors = trace(code, ENTRIES.values(), START, decoder, self.jumps)
        require(not errors and len(edges) == 3102, 'Unexpected Animator transfer graph')
        self.expected = set(edges)
        self.visited = set()
        self.destinations = {pc: set() for pc in self.jumps}
        self.previous = None
        self.hook = cpu.hook_add(unicorn.UC_HOOK_CODE, self.visit,
                                 begin=CODE + START, end=CODE + END - 1)

    def visit(self, cpu, address, size, context):
        pc = address - CODE
        self.visited.add(pc)
        if self.previous in self.destinations:
            self.destinations[self.previous].add(pc)
        self.previous = pc

    def verify(self):
        require(self.visited == self.expected, 'Unexpected Animator instruction coverage')
        for pc, targets in self.jumps.items():
            require(self.destinations[pc] == set(targets), f'Incomplete jump coverage at {pc:#x}')
        return dict(instructions=len(self.visited),
                    jump_targets=sum(map(len, self.destinations.values())))


class Comparison:
    def __init__(self, reference, candidate, *additional):
        self.machines = (reference, candidate, *additional)
        self.rng = random.Random(60184)
        self.counts = Counter()

    def compare(self, routine, params, description, transparent_runs=False):
        """Use the identical seeded buffers for both calls."""
        source = self.rng.randbytes(SIZE + 2 * GUARD)
        dest = self.rng.randbytes(SIZE + 2 * GUARD)
        if transparent_runs:
            # Exercise runs of transparent and opaque indices.
            pixels = bytearray(source)
            pixels[GUARD:GUARD + SIZE:3] = bytes((SIZE + 2) // 3)
            source = bytes(pixels)
        case = f'{sum(self.counts.values()):05d}-{description}'
        original = self.machines[0].run(routine, params, source, dest, case)
        for machine in self.machines[1:]:
            compiled = machine.run(routine, params, source, dest, case)
            if original != compiled:
                first = next(i for i, (a, b) in enumerate(zip(original, compiled)) if a != b)
                raise ValueError(f'{machine.name} {case} differs at destination byte {first - GUARD}')
        self.counts[routine] += 1
        return source, dest, original

    def rows(self):
        # The CD has only 459 nonzero-width entries. Never dispatch to
        # an out-of-table offset, including the disputed width 460.
        for width in range(460):
            for routine in ('MASKROWS', 'COPYROWS'):
                params = pack('hhhhII', 3, width, 513, 493, TARGET, PIXELS)
                source, dest, result = self.compare(
                    routine, params, f'{routine}-{width}', transparent_runs=True)
                expected = bytearray(dest)
                for row in range(3):
                    for x in range(width):
                        index = source[GUARD + 493 * row + x]
                        if index or routine == 'COPYROWS':
                            expected[GUARD + 513 * row + x] = index
                require(result == expected, f'Wrong {routine} result at width {width}')
            if width in (0, 1, 2, 459):
                for routine in ('MASKROWS', 'COPYROWS'):
                    params = pack('hhhhII', 0, width, 512, 490, TARGET, PIXELS)
                    _, dest, result = self.compare(routine, params, f'{routine}-zero-{width}')
                    require(result == dest, f'{routine} wrote pixels for an empty row')

        for routine in ('MASKROWS', 'COPYROWS'):
            for width in (1, 33, 156, 459):
                for src, dst in ((-490, 512), (493, -513), (-490, -513), (0, 513), (493, 0)):
                    params = pack('hhhhII', 4, width, dst, src, TARGET + 1539, PIXELS + 1490)
                    self.compare(routine, params, f'{routine}-strides-{(width, src, dst)}')

    def tall_rows(self):
        """Distinguish a zero test on the height word from a signed comparison."""
        # Reuse one source pixel. A different destination for each row
        # makes the exact number of iterations observable, including 65535.
        guard = bytes([0xac])*GUARD
        source = guard + bytes([0x52]) + guard
        for routine in ('MASKROWS', 'COPYROWS'):
            for height in (0x7fff, 0x8000, 0xffff):
                params = pack('HHhhII', height, 1, 1, 0, TARGET, PIXELS)
                dest = guard + bytes([0x5a])*height + guard
                expected = guard + bytes([0x52])*height + guard
                case = f'{routine}-height-{height}'
                for machine in self.machines:
                    actual = machine.run(routine, params, source, dest, case, limit=32*height)
                    require(actual == expected, f'Wrong row count for {machine.name} {case}')
                self.counts[routine] += 1

        # A rectangle can span the full range of signed QuickDraw
        # coordinates. Its height still fits in an unsigned word.
        for routine, value in (('CLEARBACKGROUND', 0), ('FILLBACKGROUND', 0xff)):
            for height in (0x7fff, 0x8000, 0xffff):
                bounds = (-32768, 0, -32768+height, 16)
                dest = guard + bytes([0x5a])*(2*height) + guard
                expected = guard + bytes([value])*(2*height) + guard
                case = f'{routine}-height-{height}'
                for machine in self.machines:
                    machine.bitmap(PORT+2, TARGET, 1, 2, bounds)
                    machine.put(CLIP+2, 'hhhh', *bounds)
                    machine.put(TO, 'hhhh', *bounds)
                    actual = machine.run(routine, pack('I', TO), source, dest, case,
                                         limit=64*height)
                    require(actual == expected, f'Wrong row count for {machine.name} {case}')
                self.counts[routine] += 1

    def transfer(self, depth, mode, src_x, dst_x, width, clip=None, same_port=True,
                 src_handle=False, dst_handle=False, overlap=False):
        # The source and destination origins differ. Reserve space for
        # the partial group read at the right edge of a packed row.
        stride = 384
        capacity = stride * 8 // depth - 20
        bounds = (-4, -3, 4, capacity - 3)
        source_bounds = (4, 7, 12, capacity + 7)
        clip = clip or bounds
        for m in self.machines:
            m.bitmap(SRC, TARGET if overlap else PIXELS, depth, stride, source_bounds, src_handle)
            m.bitmap(DST, TARGET, depth, stride, bounds, dst_handle)
            m.bitmap(PORT + 2, TARGET if same_port else PIXELS, depth, stride, bounds, depth > 1)
            m.put(CLIP + 2, 'hhhh', *clip)
            m.put(FROM, 'hhhh', 5, src_x + 7, 8, src_x + 7 + width)
            m.put(TO, 'hhhh', -3, dst_x - 3, 0, dst_x - 3 + width)
        tag = (depth, mode, src_x, dst_x, width, clip, same_port, src_handle, dst_handle, overlap)
        self.compare('TRANSFERBITS', pack('IhIIII', MASK, mode, TO, FROM, DST, SRC), f'T-{tag}')

    def transfers(self):
        for depth in DEPTHS:
            for mode in range(4):
                for phase in (0, 1, 3, 7, 13, 15):
                    for width in (1, 3, 5, 9, 17, 33, 65, 81):
                        self.transfer(depth, mode, 0, phase, width)
                        if phase:
                            self.transfer(depth, mode, phase, 0, width)
                self.transfer(depth, mode, 2, 8, 49, (-2, 9, 2, 37), src_handle=True, dst_handle=True)
                self.transfer(depth, mode, 2, 8, 49, (-2, 9, 2, 37), same_port=False, src_handle=True)
                self.transfer(depth, mode, 2, 8, 49, (2, 9, 3, 37))

        # Verify that only two low mode bits select the transfer.
        for mode in (-1, 4, 5, 6, 7, 8, 39):
            for phase in range(16):
                self.transfer(1, mode, phase, 15 - phase, 103, (-2, 9, 1, 80), dst_handle=True)

        # Read/write overlap matters for the short preloaded copy paths.
        for depth in (1, 8, 32):
            for mode in range(4):
                for phase in (0, 1, 4, 9, 15):
                    for width in (1, 5, 11, 20, 40, 75):
                        self.transfer(depth, mode, phase, phase + 1, width,
                                      src_handle=True, dst_handle=True, overlap=True)
                        self.transfer(depth, mode, phase + 1, phase, width, overlap=True)
        for width in (63, 64, 65, 95, 96, 97, 127, 128, 129, 159, 160, 161, 190, 191, 192, 193, 781):
            for phase in (0, 1, 5, 11, 15):
                self.transfer(1, 0, 0, phase, width, overlap=True)
                self.transfer(1, 0, phase, 0, width, overlap=True)
        for mode in range(4):
            for left in range(16):
                for right in range(16):
                    self.transfer(1, mode, left, right, 179)
                    self.transfer(1, mode, left, right - 7, 73, (-2, 1, 1, 53))

    def check_pixels(self, routine, params, source, dest, expected):
        case = f'{sum(self.counts.values()):05d}-{routine}'
        for machine in self.machines:
            result = machine.run(routine, params, source, dest, case)
            require(result == expected, f'Unexpected pixels for {machine.name} in {case}')
        self.counts[routine] += 1
        return result

    def rafting_rows(self):
        # Both Windows builds store these five rafting sheets bottom up.
        # Only the full scanline is padded. Translate the opaque zero and
        # the Windows key 23 to the Mac palette before cropping a frame.
        translate = bytearray(range(256))
        translate[0], translate[23] = 23, 0
        for width, frames in ((72, 6), (54, 7), (45, 7), (62, 7), (11, 1)):
            pitch = (frames * width + 3) & ~3
            sheet = bytearray(self.rng.randbytes(pitch * 5))
            for y in range(5):
                for x in range(0, frames*width, 4):
                    sheet[pitch*y+x:pitch*y+x+2] = bytes([23, 0])
            for frame in range(frames):
                for reverse in (False, True):
                    source = bytearray([201]) * (SIZE + 2*GUARD)
                    for y in range(5):
                        first = (4-y)*pitch + frame*width
                        row = sheet[first:first+width].translate(translate)
                        start = GUARD + y*width
                        source[start:start+width] = row[::-1] if reverse else row
                    for crop in (0, 3, width-3):
                        visible = width - crop - 1
                        stride = (visible + 8) & ~3
                        dest = self.rng.randbytes(len(source))
                        args = pack('hhhhII', 3, visible, stride, width, TARGET+3, PIXELS+width+crop)
                        for routine in ('MASKROWS', 'COPYROWS'):
                            expected = bytearray(dest)
                            for y in range(3):
                                origin = (3-y)*pitch + frame*width
                                for x in range(visible):
                                    column = width-1-crop-x if reverse else crop+x
                                    sample = sheet[origin + column]
                                    if routine == 'COPYROWS' or sample != 23:
                                        expected[GUARD + y*stride + 3 + x] = translate[sample]
                            self.check_pixels(routine, args, bytes(source), dest, expected)

    def monochrome_sprites(self):
        # The one-bit DrawSprites path first clears the mask (srcBic),
        # then draws the image (srcXor). Compute each expected pixel
        # independently, including clips and different word-aligned strides.
        widths = (11, 18, 32, 38, 40, 42, 45, 49, 53, 56, 63, 65, 67, 87, 88,
                  97, 108, 110, 115, 262, 460, 494, 786)
        for width in widths:
            src_stride = ((width + 15) // 16) * 2
            for target_width in (262, 494):
                dst_stride = ((target_width + 15) // 16) * 2
                bounds = (0, 0, 17, target_width)
                clip = (1, 2, 16, target_width-2)
                for m in self.machines:
                    m.bitmap(SRC, PIXELS, 1, src_stride, (0, 0, 9, width))
                    m.bitmap(DST, TARGET, 1, dst_stride, bounds)
                    m.bitmap(PORT+2, TARGET, 1, dst_stride, bounds)
                    m.put(CLIP+2, 'hhhh', *clip)
                    m.put(FROM, 'hhhh', 0, 0, 9, width)
                for left in (1-width, -13, -1, 0, 1, 7, target_width-width, target_width-11):
                    for top in (-3, 4, 12):
                        for m in self.machines:
                            m.put(TO, 'hhhh', top, left, top+9, left+width)
                        size = SIZE + 2*GUARD
                        dest = self.rng.randbytes(size)
                        mask = self.rng.randbytes(size)
                        pixels = bytes(c & v for c, v in zip(self.rng.randbytes(size), mask))
                        for mode, source in ((3, mask), (2, pixels)):
                            args = pack('IhIIII', 0, mode, TO, FROM, DST, SRC)
                            expected = bytearray(dest)
                            for y in range(max(top, clip[0]), min(top+9, clip[2])):
                                row = GUARD + (y-top)*src_stride
                                for x in range(max(left, clip[1]), min(left+width, clip[3])):
                                    if source[row+(x-left)//8] & (128 >> ((x-left) % 8)):
                                        pos = GUARD + y*dst_stride + x//8
                                        bit = 128 >> (x % 8)
                                        if mode == 3:
                                            expected[pos] &= ~bit
                                        else:
                                            expected[pos] ^= bit
                            dest = self.check_pixels('TRANSFERBITS', args, source, dest, expected)

    def wide_surfaces(self):
        """Exercise the 32,768-bit transition on two complete PixMap rows."""
        stride = 4608
        for depth in (8, 16, 32):
            size = depth // 8
            bounds = (0, 0, 2, stride // size)
            boundary = 4096 // size
            source = self.rng.randbytes(stride * 2 + 2 * GUARD)
            dest = self.rng.randbytes(len(source))
            for machine in self.machines:
                machine.bitmap(SRC, PIXELS, depth, stride, bounds)
                machine.bitmap(DST, TARGET, depth, stride, bounds)
                machine.bitmap(PORT + 2, TARGET, depth, stride, bounds, True)

            # Test a one-pixel read, a one-pixel write and a whole span.
            # Clipping can also move the first visible pixel across the boundary.
            cases = []
            for x in (boundary - 1, boundary, boundary + 1):
                cases.extend(((x, 0, 1, 0), (0, x, 1, 0), (0, 0, x, 0)))
            cases.extend(((boundary - 1, 0, 2, 1), (0, boundary - 1, 2, 1)))
            for sx, dx, width, crop in cases:
                for machine in self.machines:
                    machine.put(CLIP + 2, 'hhhh', 0, dx + crop, 2, bounds[3])
                    machine.put(FROM, 'hhhh', 1, sx, 2, sx + width)
                    machine.put(TO, 'hhhh', 1, dx, 2, dx + width)
                count = (width - crop) * size
                read = GUARD + stride + (sx + crop) * size
                write = GUARD + stride + (dx + crop) * size
                # The CD treats the starting destination bit as a signed
                # word. The second row keeps wrapped writes inside the map.
                if (dx + crop) * size >= 4096:
                    write -= 8192
                pixels = source[read:read + count]
                for mode in range(4):
                    expected = bytearray(dest)
                    for pos, value in enumerate(pixels, write):
                        old = dest[pos]
                        expected[pos] = (value, old | value, old ^ value, old & ~value)[mode]
                    args = pack('IhIIII', 0, mode, TO, FROM, DST, SRC)
                    self.check_pixels('TRANSFERBITS', args, source, dest, expected)

                if sx == 0:
                    for routine, value in (('CLEARBACKGROUND', 0), ('FILLBACKGROUND', 255)):
                        expected = bytearray(dest)
                        expected[write:write + count] = bytes([value]) * count
                        self.check_pixels(routine, pack('I', TO), source, dest, expected)

    def empty_sprite_clips(self):
        # DrawSprites clamps a disappearing sprite's dirty rectangle to
        # the port bounds. A second sprite may straddle the left edge.
        # The CD treats a word-aligned empty clip inside it as one group.
        src_stride, dst_stride = 16, 20
        bounds = (0, 0, 5, 160)
        for rows in (1, 3):
            source = self.rng.randbytes(rows * src_stride + 2 * GUARD)
            dest = self.rng.randbytes(5 * dst_stride + 2 * GUARD)
            for m in self.machines:
                m.bitmap(SRC, PIXELS, 1, src_stride, (0, 0, rows, 128))
                m.bitmap(DST, TARGET, 1, dst_stride, bounds)
                m.bitmap(PORT + 2, TARGET, 1, dst_stride, bounds)
                m.put(FROM, 'hhhh', 0, 0, rows, 128)
            for crop in (0, 1, 7, 8, 15, 16, 17):
                for width in (0, 1, 16):
                    for m in self.machines:
                        m.put(CLIP + 2, 'hhhh', 1, 0, 1 + rows, width)
                        m.put(TO, 'hhhh', 1, -crop, 1 + rows, 128 - crop)
                    for mode in range(4):
                        # Contact alone writes nothing. For an empty span
                        # the general loop consumes four bytes beyond each
                        # stride. Aligned srcCopy uses its own row loop.
                        count = width or (32 if crop else 0)
                        extra = 4 if not width and crop and (mode or crop % 16) else 0
                        expected = bytearray(dest)
                        for y in range(rows):
                            read = GUARD + y * (src_stride + extra)
                            write = GUARD + dst_stride + y * (dst_stride + extra)
                            for x in range(count):
                                bit = (source[read + (crop+x)//8] >> (7 - (crop+x)%8)) & 1
                                pos = write + x//8
                                mask = 128 >> (x%8)
                                old = bool(dest[pos] & mask)
                                if (bit, old or bit, old != bit, old and not bit)[mode]:
                                    expected[pos] |= mask
                                else:
                                    expected[pos] &= ~mask
                        args = pack('IhIIII', 0, mode, TO, FROM, DST, SRC)
                        self.check_pixels('TRANSFERBITS', args, source, dest, expected)
    def background_groups(self):
        """Cover every computed store entry and the loops on either side."""
        stride = 112
        bounds = (0, 0, 3, stride * 8)
        source = self.rng.randbytes(3 * stride + 2 * GUARD)
        dest = self.rng.randbytes(len(source))
        for m in self.machines:
            m.bitmap(PORT + 2, TARGET, 1, stride, bounds)
            m.put(CLIP + 2, 'hhhh', *bounds)
        # The background helpers, unlike TransferBits, reject empty spans.
        boxes = [(0, 0), (3, 3), (16, 16)]
        boxes.extend((3, 32 * groups - 7) for groups in range(1, 26))
        for left, right in boxes:
            for m in self.machines:
                m.put(TO, 'hhhh', 0, left, 3, right)
            for routine in ('CLEARBACKGROUND', 'FILLBACKGROUND'):
                expected = bytearray(dest)
                for row in range(3):
                    for x in range(left, right):
                        pos = GUARD + stride * row + x // 8
                        mask = 128 >> (x % 8)
                        if routine == 'CLEARBACKGROUND':
                            expected[pos] &= ~mask
                        else:
                            expected[pos] |= mask
                self.check_pixels(routine, pack('I', TO), source, dest, expected)

    def background_rounding(self):
        """Use consecutive widths on either side of the 16-bit rounding limit."""
        stride = 8192
        guard = bytes([0xac])*GUARD
        dest = guard + bytes([0x5a])*(2*stride) + guard
        for depth in (4, 8, 16, 32):
            for width in (65504//depth, 65504//depth+1):
                bounds = (0, 0, 2, width)
                for m in self.machines:
                    m.bitmap(PORT+2, TARGET, depth, stride, bounds, True)
                    m.put(CLIP+2, 'hhhh', *bounds)
                    m.put(TO, 'hhhh', *bounds)
                for routine, value in (('CLEARBACKGROUND', 0), ('FILLBACKGROUND', 0xff)):
                    expected = bytearray(dest)
                    if width*depth == 65504:
                        # Two 8188-byte runs, each with four bytes of row padding.
                        for row in range(2):
                            pos = GUARD + row*stride
                            expected[pos:pos+8188] = bytes([value])*8188
                    else:
                        # Rounding wraps. Both four-byte writes are contiguous.
                        expected[GUARD:GUARD+8] = bytes([value])*8
                    case = f'{routine}-edge-{depth}-{width}'
                    for m in self.machines:
                        actual = m.run(routine, pack('I', TO), guard*2, dest, case)
                        require(actual == expected, f'Wrong background stride for {m.name} {case}')
                    self.counts[routine] += 1

    def backgrounds(self):
        stride = 400
        widths = (1, 2, 4, 8, 15, 16, 17, 31, 32, 33, 61, 65, 99, 127, 340, 673, 705, 737, 851)
        for depth in DEPTHS:
            for routine in ('CLEARBACKGROUND', 'FILLBACKGROUND'):
                bounds = (-2, -3, 6, stride * 8 // depth - 3)
                for m in self.machines:
                    m.bitmap(PORT + 2, TARGET, depth, stride, bounds, depth > 1)
                for phase in (0, 1, 7, 15):
                    for width in widths:
                        if phase + width > stride * 8 // depth - 8:
                            continue
                        for clip in (bounds, (1, -1, 3, 123)):
                            for m in self.machines:
                                m.put(CLIP + 2, 'hhhh', *clip)
                                m.put(TO, 'hhhh', 0, phase - 3, 4, phase + width - 3)
                            tag = (depth, phase, width, clip)
                            self.compare(routine, pack('I', TO), f'{routine}-{tag}')


def check_pin(data, digest, label):
    require(sha256(data).hexdigest() == digest, f'Unexpected Animator {label}')


def compare_pixel_rows(code, obj):
    """Compare all 460 operations and the 459 legal jump destinations per row."""
    modules = read_object(obj)
    expected = [('COPYPIXELROW', 0x2afa, 2), ('MASKPIXELROW', 0x189e, 8)]
    require(len(modules) == len(expected), 'Wrong number of row procedures')
    jumps = animator_jumps(code)
    results = []
    for module, (name, start, step) in zip(modules, expected):
        require(module['name'] == name and module['segment'] == 'Animator'
                and not any(module[key] for key in ('refs', 'labels', 'gaps', 'data')),
                f'Unexpected {name} module')
        # The two standalone Pascal procedures each use 14 bytes to
        # establish their frame and 16 to return the end pointer.
        body = bytes(module['content'])
        size = 460*step
        require(len(body) == 14+size+16 and body[14:-16] == code[start:start+size],
                f'{name} pixel sequence differs')
        for width, pc in enumerate(jumps[start-2], 1):
            offset = size - width*step
            require(pc == start+offset and code[pc:start+size] == body[14+offset:-16],
                    f'Unexpected {name} entry at width {width}')

        # Execute the complete C procedure, including its own prologue
        # and return. Never request width 460 from the CD dispatcher.
        machine = Machine('row', body, {name: 0})
        fill = bytes([0xac])*GUARD
        dest = fill + bytes([0x5a])*460 + fill
        for i, pixels in enumerate((bytes(460), bytes([0xff])*460,
                                    bytes((j*17) % 256 if j % 3 else 0 for j in range(460)))):
            expected_pixels = (pixels if name == 'COPYPIXELROW' else
                               bytes(value or 0x5a for value in pixels))
            machine.put(STACK+12, 'I', 0)
            actual = machine.run(name, pack('II', TARGET, PIXELS), fill+pixels+fill,
                                 dest, f'{name}-{i}')
            require(actual == fill+expected_pixels+fill and
                    machine.cpu.mem_read(STACK+12, 4) == pack('I', TARGET+460),
                    f'Wrong output or end pointer in {name}')
        results.append(dict(name=name, cd_start=start, operations=460, entry_count=459,
                            compared_bytes=size, tests=len(machine.results)))
    return results


def check_row_controls(code, obj):
    """Test the pixel comparison itself, independently of the object hash."""
    rejected = 0
    for module in read_object(obj, track_content=True):
        # Each pinned function fits in one literal Contents record.
        (offset, start, size, count), = module['records']
        require(offset == 0 and size == len(module['content']) and count == 1,
                'Unexpected row object record')
        name = module['name']
        # Include the first operation, which no valid CD width reaches.
        for pos in (start+14, start+size-17):
            changed = bytearray(obj)
            changed[pos] ^= 1
            try:
                compare_pixel_rows(code, changed)
            except ValueError as error:
                if str(error) != f'{name} pixel sequence differs':
                    raise
                rejected += 1
            else:
                raise ValueError(f'Accepted a changed pixel operation in {name}')
    return rejected


def row_comparison(code, run, kit, obj_path, self_test):
    source = (ROOT/'src/otmac/experimental/row_operations.c').read_bytes().replace(b'\r\n', b'\n')
    check_pin(source, ROW_SOURCE, 'row source')
    obj = (compile_unit(run, kit, 'row_operations', source, ROW_SOURCE, 4758)
           if kit else obj_path.read_bytes())
    check_pin(obj, ROW_OBJECT, 'row object')
    results = compare_pixel_rows(code, obj)
    rejected = check_row_controls(code, obj) if self_test else 0
    (run/'row_operations.o').write_bytes(obj)
    print('Both C pixel sequences match all 460 operations and 459 entry offsets each. '
          'The application link checks the full row routines separately.')
    return dict(match_credit=0, source_sha256=ROW_SOURCE, object_sha256=ROW_OBJECT,
                rows=results, rejected_changes=rejected)


def check_controls(code, source, obj):
    rejected = self_test(code)
    for data, digest, label in ((source, SOURCE, 'source'), (obj, OBJECT, 'object')):
        try:
            check_pin(data[:-1], digest, label)
        except ValueError:
            rejected += 1
        else:
            raise ValueError(f'Accepted a truncated Animator {label}')
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--kit', type=Path, help='Offline MPW C 3.2.4 game kit')
    mode.add_argument('--object', type=Path, help='Previously compiled animator_transfers.o')
    parser.add_argument('--linked-code', type=Path, help='Also execute the complete linked Animator resource')
    parser.add_argument('--row-object', type=Path,
                        help='Recheck the standalone C pixel sequences with --object')
    parser.add_argument('--runtime-dir', type=Path, required=True, help='MPW 3.2.3 libraries')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/release/mac-animator-c')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.row_object and args.kit:
        parser.error('--row-object is for --object builds. A kit compiles both sources.')

    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Unexpected Macintosh resource fork')
    resources = mac_resources(fork)
    check_entries(resources)
    code = resources['CODE', 6][1]
    static = inspect(code)
    source_path = ROOT/'src/otmac/experimental'/f'{UNIT}.c'
    source = source_path.read_bytes().replace(b'\r\n', b'\n')
    check_pin(source, SOURCE, 'source')
    runtime = load(args.runtime_dir)

    args.output_dir.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix='animator-', dir=args.output_dir.resolve()))
    print(run, flush=True)
    if args.kit:
        obj = compile_unit(run, args.kit, UNIT, source, SOURCE, 2410)
    else:
        obj = args.object.read_bytes()
    check_pin(obj, OBJECT, 'object')
    rejected = check_controls(code, source, obj) if args.self_test else 0

    image, entries = assemble(obj, runtime)
    machines = [Machine('disc', code, ENTRIES), Machine('mpw', image, entries)]
    if args.linked_code:
        linked = args.linked_code.read_bytes()
        require(linked == code, 'Incomplete or changed linked Animator resource')
        machines.append(Machine('linked', linked, ENTRIES))
    comparison = Comparison(*machines)
    coverage = DiscTrace(comparison.machines[0].cpu, code) if args.self_test else None
    comparison.rows()
    comparison.transfers()
    comparison.backgrounds()
    comparison.rafting_rows()
    comparison.monochrome_sprites()
    comparison.wide_surfaces()
    comparison.empty_sprite_clips()
    comparison.background_groups()
    comparison.background_rounding()
    # The ordinary cases already cover every instruction. Skip tracing
    # millions of repetitions while checking the 16-bit counter limits.
    if coverage:
        comparison.machines[0].cpu.hook_del(coverage.hook)
    comparison.tall_rows()
    total = sum(comparison.counts.values())
    require(comparison.counts == Counter(MASKROWS=655, COPYROWS=655, TRANSFERBITS=7742,
                                         CLEARBACKGROUND=836, FILLBACKGROUND=836),
            'Unexpected Animator comparison counts')
    for machine in comparison.machines:
        require(len(machine.results) == total, f'Incomplete {machine.name} test inventory')
        data = (json.dumps(machine.results, sort_keys=True, indent=2) + '\n').encode('ascii')
        check_pin(data, OUTPUT, machine.name + ' result inventory')
        (run/f'{machine.name}-fingerprints.json').write_bytes(data)
    (run/f'{UNIT}.o').write_bytes(obj)
    report = dict(kind='behavioral', match_credit=0, transfer_bytes=static['transfer_bytes'],
                  table_bytes=static['table_bytes'], procedure_bytes=static['procedure_bytes'],
                  source_sha256=SOURCE, object_sha256=OBJECT, output_sha256=OUTPUT,
                  counts=comparison.counts, total=total, rejected_changes=rejected)
    if args.linked_code:
        report['linked_sha256'] = sha256(linked).hexdigest()
        print(f'{total:,} cases also passed on the linked Animator resource.')
    if args.kit or args.row_object:
        rows = row_comparison(code, run, args.kit, args.row_object, args.self_test)
        report['standalone_rows'] = rows
        report['rejected_changes'] += rows['rejected_changes']
    if coverage:
        checked = coverage.verify()
        report['coverage'] = checked
        print(f"{checked['instructions']:,} CD instructions and {checked['jump_targets']} jump targets exercised.")
    (run/'results.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(f'{total:,} Animator comparisons passed on synthetic 68000 inputs.')
    if args.self_test:
        print(f"{report['rejected_changes']} changes to code, tables, source and object rejected.")
    print(f"The disc has {report['procedure_bytes']:,} Animator transfer bytes and "
          f"{report['table_bytes']:,} bytes of separate tables.")


if __name__ == '__main__':
    main()
