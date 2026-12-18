"""Check the Macintosh diskette image decoder against its own 68000 code.

The build runs the linked Main helpers, initializer, jump table and UnPack.
The standalone check can also pair the retail application with a replacement
UnPack segment to isolate the decoder during development. The optional
Oregon Color resource fork exercises the real eight-bit images. No game code
or decoded pictures are written to disk.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import struct

import mac10_layout
import mac12_layout
from check_mac_scopes import mac_resources, require, word


SEGMENT = 20
MAIN_CALLS = ('UNPACKFIELDS', 'UNPACKRUNS', 'EXPANDPALETTEINDICES', 'ULMULT', 'LMODT')
LATER = {
    0: '1ef1203b2b54e3f7f015eaff7cf154ef8739bbac445aef77f8991ec6fc1d7ae6',
    1: '42b8f9f58209022bb99c512df6b90d0358288ea8f478253e8b8c2a7bba19699d',
    20: '671dd8659f0d0abfd34869b2906e82d947136748ac7c02f55280a038e15be9c1',
    21: 'afc18696257659d79705eb773ab3dacb28a46dc45a7ab1031a3e6d63726b967d',
}
REFERENCE = {
    0: 'ffa2ca2a494f31e4e80dcc7bf16bc1eeb52461810e7b1528a666462e132d2aad',
    1: 'df71636334bbfc41a82e85ccac9e16b15284f65bc70b3eee384fe076c79a85e6',
    20: 'f7b12dde7344b82f461b463829207136e089ad4cbfaa28e0c5e72299066df6c7',
    21: '5247e405cfe118a15177c5de37b9afbc95673a597d921b8fe1e8db78d3069921',
}
COLOR = {
    '3f2a48f3474cfc1fae743aed36b52eff0445f58837752b2a63fccc85c089b042',  # HMC206 Disk 2
    '865975e5d00498758a8af38266ee0d715fef3f38e6be8039008b2ad0f3e425d0',  # CD demo
}

UNPACK, MAIN, INIT, DONE = 0x10000, 0x20000, 0x30000, 0x3f000
A5, HANDLES, PACKED, VALUES = 0x48000, 0x50000, 0x51000, 0x56000
INPUT, OUTPUT, STACK = 0x60000, 0x90000, 0xd0000
ROW_BUFFER = 11000  # CODE 5, Display, offsets 1452 and 1490
GUARD = bytes(range(32))


def main_targets(jump, layout):
    _, _, _, base = struct.unpack_from('>4I', jump)
    targets = {}
    symbols = {**layout.FUNCTIONS, **layout.IMPORTS}
    for name in MAIN_CALLS:
        _, expected, slot = symbols[name]
        pos = 16 + slot - base - 2
        offset, push, segment, trap = struct.unpack_from('>4H', jump, pos)
        require((push, segment, trap) == (0x3f3c, 1, 0xa9f0)
                and offset + 4 == expected, f'Unexpected Main entry for {name}')
        targets[A5 + slot] = MAIN + offset + 4
    return targets


class Decoder:
    def __init__(self, app, segment, layout=mac10_layout):
        import unicorn
        from unicorn import m68k_const as reg

        self.reg = reg
        self.globals = {k: v[0] for k, v in layout.GLOBALS.items()}
        self.entry = layout.FUNCTIONS['UnpackImage'][1]
        cpu = self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        cpu.mem_map(UNPACK, 0x30000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_map(0x40000, 0xa0000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        cpu.mem_write(UNPACK, segment)
        cpu.mem_write(MAIN, app['CODE', 1][1])
        cpu.mem_write(INIT, app['CODE', 21][1])
        cpu.hook_add(unicorn.UC_HOOK_INTR, self.block_move)
        cpu.reg_write(reg.UC_M68K_REG_A5, A5)
        cpu.reg_write(reg.UC_M68K_REG_A6, STACK + 256)
        cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        cpu.mem_write(STACK, struct.pack('>I', DONE))
        # Diskette %A5Init installs the signed field tables in the A5 world.
        cpu.emu_start(INIT + 4, DONE, count=300000)
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == DONE and
                cpu.reg_read(reg.UC_M68K_REG_A7) == STACK + 4, 'Initializer did not return')
        cpu.mem_write(HANDLES, struct.pack('>II', PACKED, VALUES))
        cpu.mem_write(A5 + self.globals['imageBuffer'], struct.pack('>I', HANDLES))
        cpu.mem_write(A5 + self.globals['secondBuffer'], struct.pack('>I', HANDLES + 4))
        # Model LoadSeg by resuming execution at the chosen Main entry.
        self.targets = main_targets(app['CODE', 0][1], layout)
        cpu.mem_protect(A5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.ctl_exits_enabled(True)
        cpu.ctl_set_exits([DONE, *self.targets])

    def block_move(self, cpu, number, user):
        reg = self.reg
        pc = cpu.reg_read(reg.UC_M68K_REG_PC)
        require(word(cpu.mem_read(pc, 2), 0) == 0xa02e, f'Unexpected trap at {pc:#x}')
        start = cpu.reg_read(reg.UC_M68K_REG_A0)
        size = cpu.reg_read(reg.UC_M68K_REG_D0)
        cpu.mem_write(cpu.reg_read(reg.UC_M68K_REG_A1), bytes(cpu.mem_read(start, size)))
        cpu.reg_write(reg.UC_M68K_REG_PC, pc + 2)

    def run(self, label, image, expected=None, colors=None, edited=None, *, alignment=0, fill=0xbd):
        cpu, reg = self.cpu, self.reg
        width, height = struct.unpack_from('<HH', image)
        size = width * height
        source = INPUT + alignment
        require(0 < size < STACK - OUTPUT - 4096 and len(image) + 64 < OUTPUT - source, label)
        for addr, length, value in [(PACKED, ROW_BUFFER, 0), (VALUES, ROW_BUFFER, 0),
                                    (OUTPUT, size, fill)]:
            cpu.mem_write(addr - len(GUARD), GUARD + bytes([value]) * length + GUARD)
        cpu.mem_write(source, image + GUARD)
        cpu.mem_write(A5 + self.globals['swapColors'], bytes([colors is not None]))
        if colors is not None:
            cpu.mem_write(A5 + self.globals['replaceOne'], bytes([colors[0]]))
            cpu.mem_write(A5 + self.globals['replaceTwo'], bytes([colors[1]]))
        cpu.mem_write(A5 + self.globals['paletteRows'], bytes(350 * 4))
        cpu.mem_write(A5 + self.globals['paletteIndex'], bytes(256))
        cpu.mem_write(A5 + self.globals['paletteCount'], bytes(1))
        cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        cpu.mem_write(STACK, struct.pack('>III', DONE, source, OUTPUT))
        pc = UNPACK + self.entry
        for _ in range(4096):
            cpu.emu_start(pc, DONE, count=4000000)
            pc = cpu.reg_read(reg.UC_M68K_REG_PC)
            if pc == DONE:
                break
            require(pc in self.targets, f'{label} unexpected dispatch at {pc:#x}')
            pc = self.targets[pc]
        require(pc == DONE and cpu.reg_read(reg.UC_M68K_REG_A7) == STACK + 4, f'{label} return')
        require(cpu.reg_read(reg.UC_M68K_REG_D0) - source == len(image) + len(image) % 2,
                f'{label} next image address')
        after = image if edited is None else edited
        require(cpu.mem_read(source, len(image) + len(GUARD)) == after + GUARD, f'{label} input edits')
        for addr, length in [(PACKED, ROW_BUFFER), (VALUES, ROW_BUFFER), (OUTPUT, size)]:
            require(cpu.mem_read(addr - len(GUARD), len(GUARD)) == GUARD
                    and cpu.mem_read(addr + length, len(GUARD)) == GUARD, f'{label} buffer boundary')
        pixels = bytes(cpu.mem_read(OUTPUT, size))
        if expected is not None:
            require(pixels == expected, f'{label} pixel mismatch')
        return pixels


def frames(raw):
    """Classic QuickDraw PixMap fields precede the little-endian image header."""
    require(sha256(raw).hexdigest() in COLOR, 'Expected the Oregon Color 1.1 resource fork')
    for (kind, number), (_, data) in sorted(mac_resources(raw).items()):
        if kind != 'Imag':
            continue
        pos = 2
        for index in range(word(data, 0)):
            label = f'Imag {number} frame {index}'
            length, _, row, top, left, bottom, right = struct.unpack_from('>IIH4h', data, pos)
            require(54 <= length <= len(data) - pos and row & 0x8000
                    and word(data, pos + 36) == 8, f'{label} PixMap')
            frame = data[pos:pos + length]
            start = 54
            if struct.unpack_from('>I', frame, 46)[0] == 0:
                # A zero color table handle means an inline ColorTable.
                start += 8 + 8 * (word(frame, 60) + 1)
            image = frame[start:]
            width, height = struct.unpack_from('<HH', image)
            # Compression rows can span several, or parts of, QuickDraw rows.
            require(0 < width * height == (row & 0x3fff) * (bottom - top), f'{label} dimensions')
            yield label, image, pos % 2
            pos += length
        require(not any(data[pos:]), f'Unexpected trailing image bytes for Imag {number}')


def check_tables(raw_object, decoder):
    """Cross-check the MPW C table declarations with the disk's A5 initializer."""
    from check_mac_mpw import read_object

    modules = {m['name']: m for m in read_object(raw_object) if m['data']}
    for name in ('fieldShift', 'fieldByte', 'fieldsPerGroup', 'bytesPerGroup', 'fieldMask'):
        size = 128 if name in ('fieldShift', 'fieldByte') else 16
        module = modules[name]
        require(module['data_size'] == size and len(module['content']) == size
                and not module['refs'] and decoder.cpu.mem_read(A5 + decoder.globals[name], size)
                == module['content'], f'{name} differs from the initializer')


def check(app, segment=None, color=None, obj=None, layout=mac10_layout):
    from check_mac_unpack_image import cases, color_cases

    reference = LATER if layout is mac12_layout else REFERENCE
    for number, expected in reference.items():
        require(sha256(app['CODE', number][1]).hexdigest() == expected,
                f'Unexpected diskette CODE {number}')
    original = app['CODE', SEGMENT][1]
    if segment is not None:
        require(segment == original, 'Linked UnPack segment differs from media')
    decoder = Decoder(app, original if segment is None else segment, layout)
    if obj is not None:
        check_tables(obj, decoder)
        print('All five compiled signed field tables match the initialized globals.')
    # The CD has a different compiler and segment number. Its generated
    # image cases also describe the diskette stream, including literal edits.
    count = 0
    for generate in (cases, color_cases):
        for args in generate():
            decoder.run(*args, alignment=count % 2)
            count += 1
    label = 'reference' if segment is None else 'linked'
    print(f'UnPack ({label}) passed {count:,} synthetic cases.')
    if color is not None:
        # Digest of pixels produced by the original 68000 application, in
        # ascending resource ID and frame order, including scanline padding.
        digest = sha256()
        total = count = 0
        for name, image, alignment in frames(color):
            pixels = decoder.run(name, image, alignment=alignment, fill=0x42)
            digest.update(pixels)
            total += len(pixels)
            count += 1
        require((count, total) == (218, 2071364), 'Unexpected Oregon Color frame count or size')
        require(digest.hexdigest() == '40deef7bde80a940c19952948ca3bd9f567b8d5e4a6db5c10c9b922c176582ad',
                'Oregon Color pixels differ from the Macintosh 1.0 decoder')
        print(f'Oregon Color passed {count} frames and {total:,} bytes.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fork', type=Path, help='Raw diskette or demo application resource fork')
    parser.add_argument('--compiled', type=Path, help='Linked CODE 20 including the segment header')
    parser.add_argument('--object', type=Path, help='MPW unpack.o for the signed field table check')
    choices = parser.add_mutually_exclusive_group()
    choices.add_argument('--color', type=Path, help='Oregon Color 1.1 resource fork')
    choices.add_argument('--synthetic-only', action='store_true', help='Skip the color companion')
    args = parser.parse_args()
    fork = args.fork or Path('a/media/mac10.rsrc')
    color = None
    if not args.synthetic_only:
        path = args.color or Path('a/media/oregon-color.rsrc')
        color = path.read_bytes()
    app = mac_resources(fork.read_bytes())
    layout = mac12_layout if sha256(app['CODE', 0][1]).hexdigest() == LATER[0] else mac10_layout
    check(app, args.compiled and args.compiled.read_bytes(),
          color, args.object and args.object.read_bytes(), layout)


if __name__ == '__main__':
    main()
