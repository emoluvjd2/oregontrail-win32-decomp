"""Exercise the Macintosh monochrome image reader on the CD's Imag records.

The optional CD image adds the separate Graphics 2 file. All records,
expanded pixels and reflected rows remain in memory.
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_mpw_game import GLOBALS, OBJECT
from check_mac_reflection import GUARD, reflected
from check_mac_runtime import MAIN_START, load
from check_mac_scopes import CD_SHA256, ROOT, mac_resources, require
from link_mac_code import link_runs, make_jump_table, symbols


def columns(record, stride, height):
    """Columns are interleaved in memory. A negative packet repeats one byte or a pair."""
    source = 18  # four-byte size followed by the fourteen-byte BitMap
    result = bytearray(stride * height)
    for x in range(stride):
        column = bytearray()
        while len(column) < height:
            require(source < len(record), 'Truncated column')
            count, = struct.unpack_from('>b', record, source)
            source += 1
            if count >= 0:
                size, repeats = min(count, height - len(column)), 1
            elif count >= -64:
                size, repeats = 1, min(-count, height - len(column))
            else:
                size, repeats = 2, min(-count - 64, (height - len(column)) // 2)
                require(repeats, 'Unpaired row in two-byte repeat')
            require(source + size <= len(record), 'Truncated image packet')
            column.extend(record[source:source+size] * repeats)
            source += size
        result[x::stride] = column
    require(source + source % 2 == len(record), 'Wrong next bitmap offset')
    return bytes(result)


def records(data):
    total, = struct.unpack_from('>H', data)
    require(total > 0, 'Empty Imag resource')
    offset = 2
    for index in range(total):
        size, _, stride, top, left, bottom, right = struct.unpack_from('>IIH4h', data, offset)
        width, height = right - left, bottom - top
        require(18 <= size <= len(data) - offset and size % 2 == 0, 'Invalid Imag record length')
        require(0 < stride < 0x8000 and 0 < width <= stride * 8 and 0 < height
                and stride * height <= 0xf000, 'Expected a monochrome BitMap')
        record = data[offset:offset+size]
        pixels = columns(record, stride, height)
        reverse = b''.join(reflected(pixels[p:p+stride], 1, width)
                           for p in range(0, len(pixels), stride))
        yield index, offset, size, pixels, reverse
        offset += size
    require(offset == len(data), 'Unused bytes after the last bitmap')


DISPLAY, MAIN, DONE = 0x10000, 0x20000, 0x1f000
A5, STACK, SOURCE, PIXELS = 0x38000, 0x4f000, 0x50000, 0x61000
RESOURCE, STORAGE, RECORD, FRAME = 0x40000, 0x40004, 0x40080, 0x40100
BUFFER, ROW = 0x40200, 0x41000
A0, BASE, LINK, SP, PC, D0 = (getattr(reg, 'UC_M68K_REG_' + key)
                              for key in ('A0', 'A5', 'A6', 'A7', 'PC', 'D0'))


def address(name):
    return A5 + GLOBALS[name][0]


def pointer(value):
    return struct.pack('>I', value)


class Reader:
    def __init__(self, display, support, support_base, names, slots):
        cpu = self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        cpu.mem_map(DISPLAY, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_write(DISPLAY, display)
        cpu.mem_write(MAIN + support_base, support)
        cpu.mem_map(0x30000, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        cpu.mem_protect(A5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_map(SOURCE, 0x10000, unicorn.UC_PROT_READ)
        cpu.mem_map(PIXELS - 0x1000, 0x11000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        for at, target in ((RESOURCE, SOURCE), (STORAGE, PIXELS), (BUFFER, ROW),
                           (address('imageBuffer'), BUFFER)):
            cpu.mem_write(at, pointer(target))
        self.find = DISPLAY + names['FindImageRecord'][1]
        self.read = DISPLAY + names['ReadBitMap'][1]
        self.math = {A5 + slots[names[k]]: MAIN + names[k][1]
                     for k in ('ULMULT', 'LDIVT', 'LMODT')}
        # Intercept only MoveHHi, HLock, NewHandle and NewPtr. The real
        # column decoder, row reflection and SDK arithmetic all execute.
        traps = {0x420e: 0xa064, 0x4212: 0xa029, 0x42ea: 0xa122, 0x42fa: 0xa11e}
        self.traps = {DISPLAY + pc: trap for pc, trap in traps.items()}
        for pc, trap in traps.items():
            require(struct.unpack_from('>H', display, pc)[0] == trap, 'Wrong bitmap trap')
        cpu.ctl_exits_enabled(True)
        cpu.ctl_set_exits([DONE, *self.traps, *self.math])

    def call(self, entry, args, allocation=0):
        cpu = self.cpu
        cpu.mem_write(STACK, pointer(DONE) + args + GUARD)
        cpu.reg_write(SP, STACK)
        cpu.reg_write(LINK, STACK + 256)
        cpu.reg_write(BASE, A5)
        calls = []
        pc = entry
        for _ in range(4096):
            cpu.emu_start(pc, DONE, count=2000000)
            pc = cpu.reg_read(PC)
            if pc == DONE:
                break
            if pc in self.math:
                pc = self.math[pc]
                continue
            require(pc in self.traps, f'Unexpected bitmap stop at {pc:#x}')
            trap = self.traps[pc]
            calls.append(trap)
            if trap in (0xa064, 0xa029):
                require(cpu.reg_read(A0) == RESOURCE, 'Wrong image resource handle')
            else:
                require(cpu.reg_read(D0) == allocation, 'Wrong bitmap allocation size')
                cpu.reg_write(A0, STORAGE if trap == 0xa122 else PIXELS)
            pc += 2
        require(pc == DONE and cpu.reg_read(SP) == STACK + 4 and cpu.reg_read(BASE) == A5
                and cpu.reg_read(LINK) == STACK + 256, 'Bad bitmap return')
        require(cpu.mem_read(STACK + 4, len(args) + len(GUARD)) == args + GUARD,
                'Changed bitmap arguments')
        return calls

    def locate(self, index, offset):
        self.cpu.mem_write(address('paletteSource'), pointer(0xffffffff))
        calls = self.call(self.find, struct.pack('>2I', RESOURCE, index))
        require(calls == [0xa064, 0xa029] and self.cpu.reg_read(D0) == SOURCE + offset
                and self.cpu.mem_read(address('paletteSource'), 4) == bytes(4),
                f'Wrong record or palette for index {index}')

    def decode(self, data, offset, size, expected, handle, mirror):
        cpu = self.cpu
        cpu.mem_write(RECORD, pointer(SOURCE + offset))
        cpu.mem_write(address('reflectImage'), bytes([mirror]))
        cpu.mem_write(PIXELS - len(GUARD), GUARD + bytes([0xa5])*len(expected) + GUARD)
        cpu.mem_write(FRAME - len(GUARD), GUARD + bytes(14) + GUARD)
        args = struct.pack('>4I', RECORD, FRAME, 1, handle)
        calls = self.call(self.read, args, len(expected))
        require(calls == [0xa122 if handle else 0xa11e], 'Wrong storage type')
        bitmap = pointer(STORAGE if handle else PIXELS) + data[offset+8:offset+18]
        require(cpu.mem_read(FRAME - len(GUARD), 14 + 2*len(GUARD)) == GUARD + bitmap + GUARD,
                'Wrong bitmap frame')
        require(cpu.mem_read(RECORD, 4) == pointer(SOURCE + offset + size), 'Wrong next record')
        require(cpu.mem_read(PIXELS - len(GUARD), len(expected) + 2*len(GUARD))
                == GUARD + expected + GUARD, 'Wrong pixels or damaged guard')


def exercise(reader, resources, expected):
    counts = Counter()
    for (kind, number), (_, data) in resources.items():
        if kind != 'Imag' or data == bytes(2):
            continue
        if struct.unpack_from('>H', data, 10)[0] & 0x8000:
            continue
        require(2 < len(data) <= 0x10000, 'Unexpected image resource size')
        reader.cpu.mem_write(SOURCE, data)
        counts['resources'] += 1
        for index, offset, size, pixels, reverse in records(data):
            counts['records'] += 1
            counts['decoded_bytes'] += len(pixels)
            try:
                reader.locate(index, offset)
                for handle in (False, True):
                    for mirror in (False, True):
                        reader.decode(data, offset, size, reverse if mirror else pixels, handle, mirror)
                        counts['reads'] += 1
            except ValueError as exc:
                raise ValueError(f'Imag {number}, record {index}: {exc}') from exc
        # FindImageRecord clamps a request past the end to the final record.
        reader.locate(index+1, offset)
    require(counts == expected,
            'Changed monochrome image coverage')
    return counts


def negative_tests(reader, resources):
    """A different pixel, record length or compressed packet must be detected."""
    data = next(body for (kind, _), (_, body) in resources.items() if kind == 'Imag')
    _, offset, size, pixels, _ = next(records(data))
    reader.cpu.mem_write(SOURCE, data)
    changed = bytes([pixels[0] ^ 1]) + pixels[1:]
    for label, check in (
        ('pixel', lambda: reader.decode(data, offset, size, changed, False, False)),
        ('next record', lambda: reader.decode(data, offset, size+2, pixels, True, False)),
        ('record size', lambda: next(records(data[:2] + pointer(16) + data[6:]))),
        ('packet', lambda: columns(data[offset:offset+18], 1, 1)),
    ):
        try:
            check()
        except ValueError:
            continue
        raise ValueError(f'Accepted changed {label}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='MPW helpers.o')
    parser.add_argument('--data-object', type=Path, required=True, help='MPW application_data.o')
    parser.add_argument('--runtime-dir', type=Path, required=True)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--cd-image', type=Path, help='Check the Graphics 2 monochrome bitmaps')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    raw = args.object.read_bytes()
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected game object')
    runtime = load(args.runtime_dir)
    names = symbols(runtime)
    slots = make_jump_table(names)[2]
    images, _, _ = link_runs(raw, runtime, args.data_object.read_bytes())
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong Mac fork')
    resources = mac_resources(fork)
    display = resources['CODE', 10][1]
    support = resources['CODE', 1][1]
    require(images[10] == display and runtime.main_code == support[MAIN_START:],
            'Display or Main runtime differs from the disc')
    disc = Reader(display, support, 0, names, slots)
    compiled = Reader(images[10], runtime.main_code, MAIN_START, names, slots)

    def compare(label, media, expected):
        for machine in (disc, compiled):
            exercise(machine, media, expected)
        print(f"{label} passed {expected['records']} monochrome bitmaps in "
              f"{expected['resources']} Imag resources ({expected['reads']:,} reads per build).")

    compare('Mac application', resources,
            Counter(resources=33, records=253, decoded_bytes=282060, reads=1012))
    if args.cd_image:
        from mac_cd_hfs import MacCD
        with MacCD(args.cd_image) as cd:
            graphics = mac_resources(cd.graphics(2))
        compare('Graphics 2', graphics,
                Counter(resources=289, records=676, decoded_bytes=2334610, reads=2704))
    if args.self_test:
        negative_tests(compiled, resources)
        print('Four altered bitmap comparisons rejected.')


if __name__ == '__main__':
    main()
