"""Exercise both recovered Win95 sprite routines under Unicorn.

Only the two x86 entry points run, with memory supplied by this test.
Compare both images against a pixel model, including the CD's signed row
limit and argument preconditions. Check the first fault on invalid inputs.
This test awards no byte-match credit.
"""

import argparse
from hashlib import sha256
from pathlib import Path
from random import Random
from struct import pack, pack_into, unpack_from

from unicorn import (Uc, UcError, UC_ARCH_X86, UC_MODE_32, UC_ERR_READ_UNMAPPED,
                     UC_ERR_WRITE_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED,
                     UC_HOOK_MEM_READ, UC_HOOK_MEM_READ_UNMAPPED,
                     UC_PROT_READ, UC_PROT_WRITE, UC_PROT_EXEC)
from unicorn.x86_const import (UC_X86_REG_ECX, UC_X86_REG_ESP, UC_X86_REG_EIP,
                               UC_X86_REG_EBP, UC_X86_REG_EBX, UC_X86_REG_ESI, UC_X86_REG_EDI)

from check_change_dialogs import Original, Image, check
from check_hunt import PIXEL_LOOPS, verify_link
from recover_rc import pe_resources
from verify_cd_images import IMAGES, ROOT


CLEAR, COPY = (entry[2] for entry in PIXEL_LOOPS)
SPRITE, REGION, BITMAP = 0x300000, 0x300100, 0x300200
STACK, STOP = 0x303000, 0x303800
BACKGROUND, SHEET, BUFFER = 0x800000, 0x900000, 0xa00000


def stride(width):
    return (width + 3) & ~3


def sprite(x, y, width, height, old_x, old_y, frame, frames, key, direction):
    obj = bytearray(56)
    pack_into('<IHHH', obj, 8, SHEET, frame, frames, key)
    pack_into('<h', obj, 0x1a, direction)
    pack_into('<hhHHhh', obj, 0x28, x, y, width, height, old_x, old_y)
    return bytes(obj)


def extract(obj, columns, rows, background, initial):
    """Union the old and current position before clipping. DIB rows run bottom up."""
    x, y, width, height, old_x, old_y = unpack_from('<hhHHhh', obj, 0x28)

    def axis(start, previous, size, limit):
        low = min(start, previous)
        high = low + ((size + abs(previous - start)) & 0xffff)
        return max(low, 0), min(high, limit) - max(low, 0)

    left, w = axis(x, old_x, width, columns)
    top, h = axis(y, old_y, height, rows)
    if w <= 0 or h <= 0:
        left, top, w, h = min(x, old_x), min(y, old_y), 0, 0
    check(stride(w) * h <= len(initial), 'Test rectangle exceeds offscreen allocation')
    state = bytearray(obj)
    pack_into('<hhHH', state, 0x20, left, top, w, h)
    pixels = bytearray(initial)
    for row in range(h):
        start = stride(columns) * (rows - top - h + row) + left
        dest = stride(w) * row
        pixels[dest:dest+w] = background[start:start+w]
    return bytes(state), bytes(pixels)


def composite(obj, region, sheet, initial):
    frame, frames, key = unpack_from('<HHH', obj, 12)
    direction, = unpack_from('<h', obj, 0x1a)
    x, y, width, height = unpack_from('<hhHH', obj, 0x28)
    left, top, w, h = unpack_from('<hhHH', region, 0x20)
    first, right = max(left, x), min(left + w, x + width)
    upper, bottom = max(top, y), min(top + h, y + height)
    pixels = bytearray(initial)
    reads = []
    for yy in range(upper, bottom):
        for xx in range(first, right):
            column = xx - x
            if direction == 1:
                column = width - 1 - column
            elif direction:
                column = right - 1 - x - (xx - first)
            source = (height - 1 - (yy - y)) * stride(width * frames) + frame * width + column
            reads.append(source)
            if sheet[source] != (key & 255):
                pixels[(top + h - 1 - yy) * stride(w) + xx - left] = sheet[source]
    return bytes(pixels), reads, bool(reads) and (top + h - bottom) * stride(w) >= 32768


class Machine:
    def __init__(self, image):
        cpu = self.cpu = Uc(UC_ARCH_X86, UC_MODE_32)
        cpu.mem_map(0x410000, 0x1000, UC_PROT_READ | UC_PROT_EXEC)
        cpu.mem_write(0x410000, image.read(0x410000, 0x1000))
        cpu.mem_map(SPRITE, 0x4000, UC_PROT_READ | UC_PROT_WRITE)
        cpu.mem_map(BACKGROUND, 0x2c000, UC_PROT_READ)
        cpu.mem_map(SHEET, 0x2000, UC_PROT_READ)
        cpu.mem_map(BUFFER, 0xd000, UC_PROT_READ | UC_PROT_WRITE)
        self.reads = []
        self.faults = []
        cpu.hook_add(UC_HOOK_MEM_READ, self.read_sheet, begin=SHEET, end=SHEET + 0x1fff)
        cpu.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, self.invalid)

    def read_sheet(self, cpu, access, address, size, value, user):
        self.reads.extend(range(address - SHEET, address - SHEET + size))

    def invalid(self, cpu, access, address, size, value, user):
        self.faults.append((cpu.reg_read(UC_X86_REG_EIP), address, size))
        return False

    def run(self, entry, args, obj, region, initial, result, reads=(), wrapped=False,
            fault=None, error_code=UC_ERR_READ_UNMAPPED):
        cpu = self.cpu
        cpu.mem_write(SPRITE, obj)
        cpu.mem_write(REGION, region)
        cpu.mem_write(BUFFER, initial)
        call = pack(f'<{1+len(args)}I', STOP, *args)
        cpu.mem_write(STACK, call)
        cpu.reg_write(UC_X86_REG_ESP, STACK)
        cpu.reg_write(UC_X86_REG_ECX, SPRITE)
        saved = {UC_X86_REG_EBP: 11, UC_X86_REG_EBX: 22, UC_X86_REG_ESI: 33, UC_X86_REG_EDI: 44}
        for reg, value in saved.items():
            cpu.reg_write(reg, value)
        self.reads.clear()
        self.faults.clear()
        if wrapped:
            fault = (COPY+0x296, SHEET-152, 1) if obj[0x1a] else (COPY+0x256, SHEET-188, 1)
        try:
            cpu.emu_start(entry, STOP, count=2000000)
        except UcError as error:
            if fault is None or error.errno != error_code:
                raise
        else:
            check(fault is None, 'Expected an invalid access in the original routine')
            check(cpu.reg_read(UC_X86_REG_EIP) == STOP and
                  cpu.reg_read(UC_X86_REG_ESP) == STACK + len(call), 'Bad return or stack')
            check(all(cpu.reg_read(reg) == value for reg, value in saved.items()),
                  'Callee changed a preserved register')
        check(self.faults == ([fault] if fault else []), f'Unexpected accesses {self.faults}')
        check(self.reads == list(reads), 'Wrong sprite sheet reads')
        check(cpu.mem_read(REGION, 56) == region, 'Modified a separate update rectangle')
        check(cpu.mem_read(SPRITE, 56) == result[0], 'Wrong sprite state')
        check(cpu.mem_read(BUFFER, len(initial)) == result[1], 'Wrong pixel data or padding')

    def load(self, columns, rows, background, sheet):
        self.cpu.mem_write(BITMAP, pack('<4I4i', 0, BACKGROUND, 0, 0, rows, columns, 0, 0))
        self.cpu.mem_write(BACKGROUND, background)
        self.cpu.mem_write(SHEET, sheet)


def compare(machines, obj, columns, rows, background, sheet, initial, extracted, region=None):
    state, pixels = extracted
    target = state if region is None else region
    result, reads, wrapped = composite(state, target, sheet, pixels)
    for machine in machines:
        machine.load(columns, rows, background, sheet)
        machine.run(CLEAR, [BITMAP, BUFFER], obj, bytes(56), initial, extracted)
        args = [SPRITE if region is None else REGION, BUFFER, BITMAP]
        machine.run(COPY, args, state, target, pixels, (state, result), reads, wrapped)
    return len(reads), wrapped


def randomized(machines, seed, trials, allow_negative):
    rng = Random(seed)
    visited = 0
    for i in range(trials):
        rows, columns = rng.randint(2, 65), rng.randint(2, 71)
        background = rng.randbytes(stride(columns) * rows)
        frames = rng.randint(1, 6)
        frame = rng.randrange(frames)
        width, height = rng.randint(1, 35), rng.randint(1, 28)
        sheet = rng.randbytes(stride(frames * width) * height)
        key = rng.choice(sheet)
        direction = rng.choice([0, 0, 1, 1, 2, 3, 4, -1])
        x, y = rng.randint(-width-2, columns+1), rng.randint(-height-2, rows+1)
        px, py = rng.randint(-width-2, columns+1), rng.randint(-height-2, rows+1)
        obj = sprite(x, y, width, height, px, py, frame, frames,
                     key + 256 * rng.randrange(256), direction)
        initial = rng.randbytes(len(background) + 17)
        extracted = extract(obj, columns, rows, background, initial)
        _, _, visible_w, visible_h = unpack_from('<hhHH', extracted[0], 0x20)
        # Use the sprite's own rectangle or a second object's update region.
        region = None
        if allow_negative:
            w, h = rng.randint(1, columns), rng.randint(1, rows)
            left, top = rng.randint(1-w, columns-1), rng.randint(1-h, rows-1)
        elif i % 2 == 0 or not visible_w or not visible_h:
            left, top = rng.randrange(columns), rng.randrange(rows)
            w, h = rng.randint(1, columns-left), rng.randint(1, rows-top)
        else:
            w = h = 0
        if w and h:
            region = bytes(32) + pack('<hhHH', left, top, w, h) + bytes(16)
        try:
            count, wrapped = compare(machines, obj, columns, rows, background, sheet,
                                     initial, extracted, region)
            check(not wrapped, 'Unexpected 16-bit overflow in small case')
        except (ValueError, UcError) as error:
            raise ValueError(f'Seed {seed}, case {i}: {error}') from error
        visited += count
    return visited


def preconditions(machine):
    """The CD checks the buffer and sheet. Its object references must be valid."""
    obj = sprite(1, 1, 4, 4, 1, 1, 0, 1, 0xe1, 0)
    initial = bytes([17]) * 128
    machine.load(10, 10, bytes(120), bytes(16))
    visible = bytes(32) + pack('<hhHH', 1, 1, 4, 4) + bytes(16)
    copy_args = [REGION, BUFFER, BITMAP]
    for entry, args, faults in (
            (CLEAR, [BITMAP, BUFFER], [(CLEAR+0x16, 20, 4), None]),
            (COPY, copy_args, [(COPY+0x23, 32, 2), None, (COPY+0x2a, 20, 4)])):
        for i in range(len(args)):
            null = args.copy()
            null[i] = 0
            machine.run(entry, null, obj, visible, initial, (obj, initial), fault=faults[i])
    no_sheet = bytes(12) + obj[12:]
    machine.run(COPY, copy_args, no_sheet, visible, initial, (no_sheet, initial))
    # A zero column count still enters the original do-while copy loop.
    # Stop at the first invalid access and verify the partial output.
    for height in (0, 3):
        region = bytes(32) + pack('<hhHH', 2, 2, 0, height) + bytes(16)
        machine.run(COPY, copy_args, obj, region, initial, (obj, bytes(1) + initial[1:]),
                    [9, 5, 1], fault=(COPY+0x256, SHEET-3, 1))
    region = bytes(32) + pack('<hhHH', 2, 2, 3, 0) + bytes(16)
    machine.run(COPY, copy_args, obj, region, initial, (obj, initial), [9],
                fault=(COPY+0x25d, BUFFER-4, 1), error_code=UC_ERR_WRITE_UNMAPPED)


def positions():
    for old_y in (127, 128, 129):
        for direction in (0, 1, -1, 2, 3, 4):
            yield 0, 0, 219, old_y, direction
    for pos in (-32768, -32760, -32732, -32731, -32700, -580, -37, -1, 0, 1,
                38, 307, 580, 32700, 32730, 32731, 32732, 32767):
        for old in (-32768, -32767, -580, -37, -1, 0, 580, 32700, 32766, 32767):
            yield pos, 0, old, 0, 0
            yield 0, pos, 0, old, 0


def boundaries(machines, cd):
    path, digest = IMAGES['win95_dll']
    data = (cd / path).read_bytes()
    check(sha256(data).hexdigest() == digest, 'Wrong OREGON32.DLL revision')
    resources, _ = pe_resources(data)
    images = {key: payload for (kind, key, _), (_, payload) in resources.items() if kind == 10}
    background, sheet = images[19200], images[2000]
    check(len(background) == 580 * 306 and len(sheet) == 188 * 23, 'Wrong Hunt image sizes')
    initial = b'\xaa' * 50000
    faults = total = 0
    for x, y, px, py, direction in positions():
        obj = sprite(x, y, 37, 23, px, py, 0, 5, 0xe1, direction)
        extracted = extract(obj, 580, 306, background, initial)
        _, wrapped = compare(machines, obj, 580, 306, background, sheet, initial, extracted)
        total += 1
        faults += wrapped
    check((total, faults) == (378, 12), 'Changed signed-offset coverage')
    print(f'{total} Hunt cases verified including {faults} stopped reads per image before the sheet.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Product cd-order directory')
    parser.add_argument('--cd', type=Path, default=ROOT / 'Sample/Oregon Trail CD')
    args = parser.parse_args()
    reference = args.cd / IMAGES['win95_exe'][0]
    exe = args.directory / 'OREGON.cd.exe'
    check(not exe.samefile(reference), 'Use a separately linked executable')
    original, candidate = Original(reference), Image(exe)
    verify_link(original, candidate, (args.directory / 'OREGON.map').read_text('latin1'))
    machines = Machine(original), Machine(candidate)
    for machine in machines:
        preconditions(machine)
    check(randomized(machines, 1472, 4096, False) == 164298 and
          randomized(machines, 1197, 2048, True) == 31409, 'Changed randomized coverage')
    print('9 precondition cases, 6144 extractions and 6144 composites verified per image.')
    boundaries(machines, args.cd)


if __name__ == '__main__':
    main()
