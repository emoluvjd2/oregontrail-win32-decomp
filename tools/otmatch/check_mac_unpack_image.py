"""Exercise the linked Macintosh UnpackImage caller and its Main helpers.

The reference and compiled machines load separate code images. They handle
synthetic rows and optionally the four graphics files on the Macintosh CD.
No pixels or reference code are saved to disk.
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

import check_mac_main_c as main
from check_mac_mpw import read_object
from check_mac_mpw_game import GLOBALS, OBJECT
from check_mac_runtime import MAIN_START, load
from check_mac_scopes import require
from link_mac_code import link_runs, make_jump_table, symbols


UNPACK, MAIN, STOP = 0x10000, 0x20000, 0x1f000
A5, HANDLES, INPUT, OUTPUT = 0x38000, 0x40000, 0x41000, 0x70000
PACKED, VALUES, STACK = 0xa0000, 0xb0000, 0xcf000
FIELDS = ('fieldByte', 'fieldShift', 'fieldsPerGroup', 'bytesPerGroup', 'fieldMask')
ARITHMETIC = ('ULMULT', 'LDIVT', 'LMODT')
DECODERS = ('UNPACKRUNS', 'UNPACKFIELDS', 'EXPANDPALETTEINDICES')


def slot(name):
    return A5 + GLOBALS[name][0]


class Decoder:
    def __init__(self, label, caller, procedures, targets, constants):
        self.label = label
        self.calls = Counter()
        cpu = self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        cpu.mem_map(UNPACK, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_write(UNPACK, caller)
        cpu.mem_write(MAIN, procedures)
        cpu.mem_map(0x30000, 0xa0000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        cpu.mem_protect(A5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        # Stop before the jump slots. The loader dispatches to the named
        # entry. Both the arithmetic and image procedures then run in full.
        self.targets = targets
        cpu.ctl_exits_enabled(True)
        cpu.ctl_set_exits([STOP, *targets])
        for name in FIELDS:
            cpu.mem_write(slot(name), constants[name])
        cpu.mem_write(HANDLES, main.pack('II', PACKED, VALUES))
        cpu.mem_write(slot('imageBuffer'), main.pack('I', HANDLES))
        cpu.mem_write(slot('secondBuffer'), main.pack('I', HANDLES + 4))

    def run(self, image, expected, name, colors=None, source_after=None, *, alignment=0):
        cpu = self.cpu
        # Record sizes on disc can be odd. UnpackImage rounds the number
        # of bytes consumed, not the incoming pointer, to an even length.
        source = INPUT + alignment
        guard = bytes(range(32))
        tail = guard + bytes(16)
        width, height = struct.unpack_from('<HH', image)
        size = width * height
        require(source + len(image) + len(tail) < OUTPUT - len(guard)
                and OUTPUT + size + len(guard) < PACKED - len(guard), 'Image exceeds test memory')
        cpu.mem_write(source, image + tail)
        # Different initial pixels expose paths that omit a write on both sides.
        initial = 0xbd if self.label == 'disc' else 0x42
        cpu.mem_write(OUTPUT - len(guard), guard + bytes([initial])*size + guard)
        for work in (PACKED, VALUES):
            cpu.mem_write(work - len(guard), guard + bytes(11000) + guard)
        cpu.mem_write(slot('swapColors'), bytes([int(colors is not None)]))
        if colors is not None:
            sky, ground = colors
            cpu.mem_write(slot('replaceOne'), bytes([sky]))
            cpu.mem_write(slot('replaceTwo'), bytes([ground]))
        cpu.mem_write(slot('paletteIndex'), bytes(256))
        cpu.mem_write(slot('paletteCount'), bytes(1))
        cpu.mem_write(slot('paletteRows'), bytes(GLOBALS['paletteRows'][1]))
        cpu.mem_write(STACK - 256, bytes([0xa5])*256 + main.pack('III', STOP, source, OUTPUT) + guard)
        cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        cpu.reg_write(reg.UC_M68K_REG_A5, A5)
        cpu.reg_write(reg.UC_M68K_REG_A6, STACK + 256)
        saved = [cpu.reg_read(r) for r in main.PRESERVED]
        pc = UNPACK + 12
        calls = []
        where = f'{self.label} {name}'
        for _ in range(4096):
            cpu.emu_start(pc, STOP, count=4000000)
            pc = cpu.reg_read(reg.UC_M68K_REG_PC)
            if pc == STOP:
                break
            require(pc in self.targets, f'{where} unexpected dispatch at {pc:#x}')
            procedure, pc = self.targets[pc]
            calls.append(procedure)
        require(pc == STOP and cpu.reg_read(reg.UC_M68K_REG_A7) == STACK + 4,
                f'{where} wrong return')
        require(saved == [cpu.reg_read(r) for r in main.PRESERVED], f'{where} saved state changed')
        require(cpu.mem_read(STACK + 4, 8 + len(guard)) == main.pack('II', source, OUTPUT) + guard,
                f'{where} wrong caller arguments')
        require(cpu.reg_read(reg.UC_M68K_REG_D0) == source + len(image) + len(image)%2,
                f'{where} wrong next image address')
        after = image if source_after is None else source_after
        require(cpu.mem_read(source, len(image) + len(tail)) == after + tail,
                f'{where} unexpected input write')
        pixels = bytes(cpu.mem_read(OUTPUT - len(guard), size + 2*len(guard)))
        require(pixels[:len(guard)] == pixels[-len(guard):] == guard, f'{where} output overrun')
        if expected is not None:
            require(pixels == guard + expected + guard, f'{where} wrong decoded pixels')
        for work in (PACKED, VALUES):
            require(cpu.mem_read(work - len(guard), len(guard)) == guard
                    and cpu.mem_read(work + 11000, len(guard)) == guard, f'{where} workspace overrun')
        self.calls.update(calls)
        return calls, pixels[len(guard):-len(guard)]


def machines(obj, models, runtime, resources):
    require(sha256(obj).hexdigest() == OBJECT, 'Unexpected game object for UnpackImage')
    main.check_pin(models, main.OBJECT, 'experimental object')
    entries = symbols(runtime)
    slots = make_jump_table(entries)[2]
    images, _, _ = link_runs(obj, runtime)
    constants = {m['name']: bytes(m['content']) for m in read_object(obj) if m['name'] in FIELDS}
    require(all(len(constants[n]) == GLOBALS[n][1] for n in FIELDS), 'Missing field tables')
    # The complete CODE 21 includes the C dispatcher and signed and block
    # decoders. Main provides separate SDK math routines and three helpers.
    caller = resources['CODE', 21][1]
    require(images[21] == caller and entries['UnpackImage'] == (21, 12), 'Changed UnpackImage')
    original, disc_offsets = main.reference(resources)
    compiled, offsets = main.assemble(models)
    require(len(compiled) < MAIN_START, 'Overlap with runtime')
    compiled = compiled.ljust(MAIN_START, bytes(1)) + runtime.main_code
    require(compiled[MAIN_START:] == original[MAIN_START:], 'Changed Main library')
    result = []
    for label, body, support, positions in [('disc', caller, original, disc_offsets),
                                            ('compiled', images[21], compiled, offsets)]:
        targets = {}
        for key in DECODERS + ARITHMETIC:
            number, pc = entries[key]
            require(number == 1, f'Unexpected segment for {key}')
            targets[A5 + slots[entries[key]]] = key, MAIN + positions.get(key, pc)
        result.append(Decoder(label, body, support, targets, constants))
    return result


def encode_runs(data, group):
    """Exercise repeated, literal and mixed packets without partial input groups."""
    result = bytearray()
    block = 3 if group == 7 else group
    if block and len(data) >= 2*block and data[:block] == data[block:2*block]:
        result.append(1)
        if group == 7:
            result.append(block)
        result.extend(data[:block])
        data = data[2*block:]
    for start in range(0, len(data), 128):
        literal = data[start:start+128]
        result.append(127 + len(literal))
        result.extend(literal)
    return bytes(result)


def cases():
    # The image header is little endian. A palette command applies to
    # subsequent rows without advancing the output pointer.
    palette = bytes((i*43 + 23) % 256 for i in range(128))
    install = bytes([0xf0, len(palette)]) + palette
    for width in (1, 7, 8, 11, 63, 87, 109, 128, 257, 459):
        header = struct.pack('<HHB', width, 1, 0)
        for group in range(8):
            # Operation 5 sends the original bytes to the run or block reader.
            row = bytes((i % 31 if i >= 12 else 0) for i in range(width))
            yield (f'bytes-{width}-{group}', header + bytes([0xe8 + group])
                   + encode_runs(row, group), row)
            for bits in range(1, 8):
                mask = (1 << bits) - 1
                for mode in range(3):
                    fields = []
                    indices = bytearray()
                    if mode == 0:
                        # A signed limit extends the current delta. Alternate
                        # moving forward by the upper limit and undoing it.
                        if bits < 2:
                            continue
                        step = mask >> 1
                        for i in range(width):
                            if i % 2:
                                fields.append((-step) & mask)
                                indices.append(0)
                            else:
                                fields.extend((step, 0))
                                indices.append(step)
                    elif mode == 1:
                        # Unsigned continuation groups restart at every pixel.
                        for i in range(width):
                            value = (i * 7) % 13
                            fields.extend([mask] * (value // mask))
                            fields.append(value % mask)
                            indices.append(value)
                    else:
                        indices.extend((i*5 + 1) & mask for i in range(width))
                        fields.extend(indices)
                    packed = sum(value << (i*bits) for i, value in enumerate(fields))
                    data = packed.to_bytes((len(fields)*bits + 7)//8, 'little')
                    command = bytes([(mode << 6) + (bits << 3) + group])
                    if mode != 2:
                        command += struct.pack('<H', len(fields))
                    payload = encode_runs(data, group) if group else data
                    yield (f'fields-{mode}-{width}-{bits}-{group}', header + install
                           + command + payload, bytes(palette[i] for i in indices))

        # Literal, constant, byte and word row references, previous row
        # and two forms of palette reuse. Mix them in one image to check
        # source advancement and row addressing across format changes.
        pattern = bytes((i*7) % 256 for i in range(width))
        solid = bytes([47])*width
        stream = (install + bytes([0xc0]) + pattern + bytes([0xc8, 47, 0xd0, 0,
                  0xd8, 1, 0, 0xe0, 0xf1, 5, 0x88]) + bytes((width + 7)//8)
                  + bytes([0xf2, 2, 6, 0x88]) + bytes([255])*((width + 7)//8))
        pixels = pattern + solid + pattern + solid*2 + palette[:1]*width + palette[1:2]*width
        yield f'mixed-{width}', struct.pack('<HHB', width, 7, 0) + stream, pixels


def color_cases():
    # The visible Hunt setup leaves swapping off. Enable it explicitly
    # to distinguish the literal, solid and indexed format behaviors.
    for width in (1, 3, 4, 7, 11, 63, 87, 128, 257, 459):
        row = bytes(i % 4 for i in range(width))
        header = struct.pack('<HHB', width, 4, 0)
        palette = bytes([0xf0, 4, 0, 1, 2, 3])
        first = header + palette + bytes([0xc0])
        tail = bytes([0xc8, 1, 0xc8, 2, 0x90]) + bytes([0xe4])*((width+3)//4)
        for sky, ground in ((10, 20), (2, 1), (0, 1), (2, 255)):
            # Replacement tests run in order. Ground can become sky.
            colors = bytes([0, sky, sky if ground == 1 else ground, 3])
            mapped = bytes(colors[x] for x in row)
            # Literal rows are copied first, then changed in the input.
            # Solid colors and palette entries change only in the output.
            pixels = row + colors[1:2]*width + colors[2:3]*width + mapped
            yield (f'colors-{width}-{sky}-{ground}', first + row + tail, pixels,
                   (sky, ground), first + mapped + tail)


def check_hunt_frames(obj, bounds):
    """Compare the compiled Hunt frame table with all three kinds of art."""
    table, = (m for m in read_object(obj) if m['name'] == 'animalFrameCount')
    last = struct.unpack('>11H', table['content'])
    sets = frames_checked = 0
    different = {}
    for species, end in enumerate(last):
        # OPEN_SHEETS adds 200 and then 100. Tumbleweed has only a
        # full-size set and is absent from the ordinary seasonal draws.
        for shift in (0, 200, 300):
            mono = 9161 + species + shift
            color = 19161 + species + shift
            keys = (('Imag', mono), ('Imag', color), ('Ima4', color))
            if species == 10 and shift:
                require(all(k not in bounds for k in keys), 'Unexpected scaled tumbleweed')
                continue
            require(all(len(bounds.get(k, ())) == end+1 for k in keys),
                    f'Wrong Hunt sheet length for {mono}')
            sets += len(keys)
            frames_checked += (end + 1) * len(keys)
            for index, forms in enumerate(zip(*(bounds[k] for k in keys))):
                if len(set(forms)) > 1:
                    different[mono, index] = forms
    # Two small-scale first frames differ between the source sheets.
    # Check their dimensions explicitly instead of resizing any artwork.
    require(different == {(9462, 0): ((50, 42), (50, 42), (41, 41)),
                          (9470, 0): ((18, 20), (18, 21), (18, 21))},
            'Unexpected Hunt frame bounds')
    print(f'Hunt frame counts agree across {sets} sheets and {frames_checked} image records.')


def frames(cd, bounds):
    """Walk FindImageRecord's longword sizes, which need not be even."""
    for number in range(1, 5):
        for (kind, ident), (_, body) in main.mac_resources(cd.graphics(number)).items():
            if kind not in ('Imag', 'Ima4'):
                continue
            records, = struct.unpack_from('>H', body)
            pos = 2
            dimensions = []
            for index in range(records):
                size, _, stride, top, left, bottom, right = struct.unpack_from('>IIH4h', body, pos)
                dimensions.append((right - left, bottom - top))
                record = body[pos:pos+size]
                require(len(record) == size >= 18, 'Truncated image record')
                pos += size
                if not stride & 0x8000:
                    continue
                # ReadPixMap skips a four-byte size and the 50-byte PixMap.
                # A null pmTable means the ColorTable follows inline.
                start = 54
                if struct.unpack_from('>I', record, 46)[0] == 0:
                    last, = struct.unpack_from('>H', record, start+6)
                    start += 8 + 8*(last + 1)
                data = record[start:]
                width, height = struct.unpack_from('<HH', data)
                name = f'Graphics {number} {kind} {ident} frame {index}'
                require(0 < width*height == (stride & 0x3fff)*(bottom-top), f'Bad size in {name}')
                yield number, name, data, width * height, (pos - size) % 2
            require((kind, ident) not in bounds, 'Duplicate image resource ID')
            bounds[kind, ident] = dimensions


def check_graphics(reference, candidate, image, obj):
    """Compare CD and C decoders on intact encoded payloads, without exporting pixels."""
    from mac_cd_hfs import MacCD

    records = Counter()
    reference.calls.clear()
    candidate.calls.clear()
    total = odd = 0
    bounds = {}
    with MacCD(image) as cd:
        for number, name, data, size, alignment in frames(cd, bounds):
            calls, pixels = reference.run(data, None, name, alignment=alignment)
            result = candidate.run(data, pixels, name, alignment=alignment)
            require((calls, pixels) == result, f'Different graphics output or calls in {name}')
            total += size
            records[number] += 1
            odd += alignment
    check_hunt_frames(obj, bounds)
    require(records == {1: 393, 2: 307, 3: 637, 4: 63} and total == 36756316 and odd == 347,
            'Changed Graphics 1–4 image coverage')
    # Independently walking the packet headers gives the three Main call totals.
    totals = Counter(ULMULT=120149, LDIVT=114134, LMODT=1400, UNPACKRUNS=57705,
                     UNPACKFIELDS=113887, EXPANDPALETTEINDICES=113226)
    require(reference.calls == candidate.calls == totals, 'Changed Graphics 1–4 helper coverage')
    print(f'{sum(records.values()):,} color records passed with {total:,} decoded bytes '
          f'and {sum(totals[k] for k in DECODERS):,} Main decoder calls per build.')


def check(obj, models, runtime, resources, tests, cd_image=None):
    reference, candidate = machines(obj, models, runtime, resources)
    count = 0
    for name, image, pixels in cases():
        expected = reference.run(image, pixels, name)
        actual = candidate.run(image, pixels, name)
        require(expected == actual, f'Dispatch or output differs in {name}')
        count += 1
    for name, image, pixels, colors, after in color_cases():
        expected = reference.run(image, pixels, name, colors, after)
        actual = candidate.run(image, pixels, name, colors, after)
        require(expected == actual, f'Color remapping differs in {name}')
        count += 1
    totals = Counter(ULMULT=2180, LDIVT=2150, LMODT=1730, UNPACKRUNS=1270,
                     UNPACKFIELDS=1180, EXPANDPALETTEINDICES=560)
    require(count == 1730 and reference.calls == candidate.calls == totals,
            'Incomplete UnpackImage comparison')
    print(f'{count:,} UnpackImage cases passed with {sum(totals.values()):,} Main calls per build.')
    if tests:
        name, data, pixels = next(cases())
        for source, expected, failure in (
                (data + bytes(2), pixels, 'wrong next image address'),
                (data, bytes([pixels[0] ^ 1]), 'wrong decoded pixels')):
            try:
                candidate.run(source, expected, name)
            except ValueError as error:
                if not str(error).endswith(failure):
                    raise
            else:
                raise ValueError(f'Accepted {failure}')
        print('Rejected changed pixel and next-image expectations. No match credit.')
    if cd_image:
        check_graphics(reference, candidate, cd_image, obj)


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='MPW helpers.o')
    parser.add_argument('--runtime-dir', type=Path, required=True)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--kit', type=Path, help='Compile experimental main_helpers.c')
    source.add_argument('--main-object', type=Path, help='Reuse experimental main_helpers.o')
    parser.add_argument('--output-dir', type=Path, help='New directory for the experimental object')
    parser.add_argument('--fork', type=Path,
                        default=main.ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--cd-image', type=Path, help='Include encoded Graphics 1–4 from OTCD.chd')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if bool(args.kit) != bool(args.output_dir):
        parser.error('Use --output-dir with --kit')
    fork = args.fork.read_bytes()
    main.check_pin(fork, main.CD_SHA256, 'resource fork')
    path = main.ROOT/'src/otmac/experimental/main_helpers.c'
    code = path.read_bytes().replace(b'\r\n', b'\n')
    main.check_pin(code, main.SOURCE, 'source')
    if args.kit:
        args.output_dir.mkdir(parents=True)
        models = main.compile_unit(args.output_dir, args.kit, main.UNIT, code, main.SOURCE, main.OBJECT_SIZE)
    else:
        models = args.main_object.read_bytes()
    check(args.object.read_bytes(), models, load(args.runtime_dir), main.mac_resources(fork),
          args.self_test, args.cd_image)
    if args.kit:
        (args.output_dir/'main_helpers.o').write_bytes(models)


if __name__ == '__main__':
    run()
