"""Compare five Main C models and optional linked code with the CD on a 68000.

All strings, packed rows and palettes are synthetic. This behavioral check
contributes zero bytes to the application build.
"""
import argparse
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import tempfile

import unicorn
from unicorn import m68k_const as reg

from mac_mpw_guest import compile_unit
from mac_pixel_flow import LAYOUT, main_tables
from check_mac_mpw import read_comparison_object, read_object
from check_mac_scopes import CD_SHA256, jump_table, mac_resources, require


ROOT = Path(__file__).resolve().parents[2]
UNIT = 'main_helpers'
SOURCE = '314ed9e695eb724beed98eb428dca84c56ac32b5d85aefc5a178852d34911d85'
OBJECT = 'ab4b14c3a2f71ab605aabb432df7103d17e523665ba19869c5e6580e40d3fd0a'
OBJECT_SIZE = 1206
OUTPUT = '40a8651cbb3c8df2ac54ec1513acd20b5705a80d86ae2ccfa05d675bf2d1d7b3'
COUNTS = {'COPYSTRING': 256, 'EDITSTRING': 4735, 'UNPACKFIELDS': 500,
          'UNPACKRUNS': 6073, 'EXPANDPALETTEINDICES': 498}


@dataclass(frozen=True)
class Entry:
    start: int
    code_end: int
    end: int
    slot: int | None
    digest: str


# Offsets include the four-byte Main header. Two routines have private
# tables immediately after the return instruction and before the next entry.
ENTRIES = {
    'COPYSTRING': Entry(0x0004, 0x0022, 0x0022, 0x002a,
                       'b99e3ba1f60cb8462c47b2eeb0cb6f135b079d95293a822a0b8eda754a4df061'),
    'EDITSTRING': Entry(0x0022, 0x00b0, 0x00b0, None,
                       '338940e9ed01f616872e83b396319797040be6fd4ded92270431775c40bcc97b'),
    'UNPACKFIELDS': Entry(0x158e, 0x1626, 0x16be, 0x015a,
                         '7ee389d363b2814fc9df0ac5ced30d10cb31041aa7ff0d56b2fcd1c8acfd4797'),
    'UNPACKRUNS': Entry(0x16be, 0x1744, 0x1744, 0x0162,
                       'de2d8d872f1a2366e2a595f32a9c917cc37cd17fda0033c73b5bd57d51406d9c'),
    'EXPANDPALETTEINDICES': Entry(0x1744, 0x17ac, 0x17b4, 0x016a,
                        '68a6eb99adc3b9d075744f17e3e61fabef38bb3b7c2b575645430cff01d931bd'),
}

# Pascal arguments grow down from the top of the stack. Result words
# follow the parameter frame and are written by the callee before return.
CODE, RETURN = 0x10000, 0x1ff00
SRC, DST, PALETTE, STACK = 0x28000, 0x40100, 0x50100, 0x70000
GUARD = 32
PRESERVED = [getattr(reg, 'UC_M68K_REG_' + name)
             for name in ('D3', 'D4', 'D5', 'D6', 'D7', 'A2', 'A3', 'A4', 'A5', 'A6')]


def pack(fmt, *values):
    return struct.pack('>' + fmt, *values)


def check_pin(data, digest, label):
    require(sha256(data).hexdigest() == digest, f'Unexpected Main {label}')


def check_span(name, body):
    entry = ENTRIES[name]
    code_size = entry.code_end - entry.start
    require(len(body) == entry.end - entry.start, f'Wrong extent for {name}')
    check_pin(body[:code_size], entry.digest, name)
    require(body[code_size:] == main_tables().get(name, b''), f'Changed table in {name}')


def reference(resources):
    """Verify public jump slots and the three direct calls to EditString."""
    segment, code = resources['CODE', 1]
    require(segment == 'Main', 'Wrong Main segment')
    slots = jump_table(resources)
    for name, entry in ENTRIES.items():
        check_span(name, code[entry.start:entry.end])
        if entry.slot is None:
            require((1, entry.start) not in slots.values(), f'Unexpected jump slot for {name}')
            for pc in (0x0bca, 0x0cd4, 0x0d08):
                op, disp = struct.unpack_from('>Hh', code, pc)
                require(op == 0x4eba and pc + 2 + disp == entry.start,
                        f'Wrong EditString call at {pc:#x}')
        else:
            require(slots.get(entry.slot) == (1, entry.start), f'Wrong jump slot for {name}')
    return code, {name: entry.start for name, entry in ENTRIES.items()}


def table_body(module, table, name):
    """Link a read-only C table immediately after its user in this test layout.

    MPW C addresses global arrays through A5. When the definitions live
    in the same movable segment, Apple Link uses a PC-relative LEA. Each
    addend still selects the same field. No instruction is inserted or
    removed. The optional Apple Link comparison checks both full bodies.
    """
    body = bytearray(module['content'])
    targets = []
    for site, flags, symbol, base in sorted(module['refs']):
        require(flags == 0x90 and symbol == name and base is None
                and 2 <= site <= len(body)-2 and not site % 2, 'Invalid Main table reference')
        opcode, field = struct.unpack_from('>HH', body, site-2)
        require(opcode == 0x41ed, 'Expected LEA of a Main table into A0')
        targets.append(field)
        struct.pack_into('>Hh', body, site-2, 0x41fa, len(body)+field-site)
    require(targets == [field for _, _, field in LAYOUT[name][3]], 'Changed Main table fields')
    require(table['name'] == name and table['data'] and not table['refs']
            and not table['gaps'] and not table['labels']
            and table['data_size'] == len(table['content']) == LAYOUT[name][2]
            and table['content'] == main_tables()[module['name']], 'Wrong Main lookup table')
    return body + table['content']


def assemble(obj, matching=False):
    """Keep each Main procedure and its local constants together.

    Only the experimental C comparison links separate data records.
    A matching object must already own its complete code and tables.
    """
    image = bytearray()
    offsets = {}
    modules = read_comparison_object(obj) if matching else read_object(obj)
    constants = {'UNPACKFIELDS': 'unpackTables', 'EXPANDPALETTEINDICES': 'indexContinuation'}
    if not matching:
        modules, data = modules[:-2], modules[-2:]
        tables = {m['name']: m for m in data}
        require(set(tables) == set(constants.values()), 'Missing Main table definitions')
    for module in modules:
        name = module['name']
        body = module['content']
        require(name in ENTRIES and name not in offsets and module['segment'] == 'Main'
                and not module['data'] and not module['gaps'] and body and not len(body) % 2,
                f'Unexpected Main module {name}')
        if matching:
            require(not module['refs'], f'Unresolved references in {name}')
            check_span(name, body)
        else:
            require(not module['labels'] and 'size' not in module, f'Unexpected C labels in {name}')
            if name in constants:
                label = constants[name]
                body = table_body(module, tables[label], label)
            else:
                require(not module['refs'], f'Unexpected reference in {name}')
        offsets[name] = len(image)
        image.extend(body)
    require(offsets.keys() == ENTRIES.keys(), 'Incomplete Main helpers')
    require(len(image) < RETURN - CODE, 'Oversized Main test image')
    return bytes(image), offsets


class Machine:
    """Read-only code with separate input, palette, output and stack areas."""

    def __init__(self, label, code, entries):
        self.label = label
        self.entries = entries
        self.results = {}
        cpu = self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        cpu.mem_map(CODE, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_write(CODE, code)
        cpu.mem_map(0x20000, 0x20000, unicorn.UC_PROT_READ)
        cpu.mem_map(0x40000, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        cpu.mem_map(0x50000, 0x10000, unicorn.UC_PROT_READ)
        cpu.mem_map(0x60000, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)

    def run(self, routine, case, params, source, dest, palette, expected, used):
        cpu = self.cpu
        cpu.mem_write(SRC, source)
        if palette:
            cpu.mem_write(PALETTE, palette)
        guard = bytes(range(GUARD))
        cpu.mem_write(DST - GUARD, guard + dest + guard)
        frame = pack('I', RETURN) + params
        result_at = STACK + len(frame)
        # A void procedure must leave this word alone. The sentinel
        # also catches a missing write when the expected count is zero.
        cpu.mem_write(STACK, frame + pack('H', 0xffff) + guard)
        for i, register_id in enumerate(PRESERVED):
            cpu.reg_write(register_id, 0x10203145 + i * 313)
        cpu.reg_write(reg.UC_M68K_REG_A6, STACK + 0x180)
        cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        saved = [cpu.reg_read(r) for r in PRESERVED]
        where = f'{self.label} {case}'
        try:
            cpu.emu_start(CODE + self.entries[routine], RETURN, count=max(100000, 64*len(dest)))
        except unicorn.UcError as error:
            pc = cpu.reg_read(reg.UC_M68K_REG_PC)
            raise ValueError(f'{where} stopped at {pc:#x}') from error
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == RETURN, f'{where} failed to return')
        require(cpu.reg_read(reg.UC_M68K_REG_A7) == result_at, f'{where} unbalanced the stack')
        require(saved == [cpu.reg_read(r) for r in PRESERVED], f'{where} changed saved registers')
        result = bytes(cpu.mem_read(result_at, 2 + GUARD))
        require(result == pack('H', 0xffff if used is None else used) + guard,
                f'{where} changed the result word or stack guard')
        contents = bytes(cpu.mem_read(DST - GUARD, len(dest) + 2 * GUARD))
        require(contents == guard + expected + guard, f'{where} changed the output or guard')
        self.results[case] = sha256(result[:2] + contents[GUARD:-GUARD]).hexdigest()


class Comparison:
    def __init__(self, machines):
        self.machines = machines
        self.counts = Counter()
        self.rng = random.Random(0x4d5057)

    def test(self, name, params, source, dest, payload, used=None, palette=b''):
        """Require both implementations to agree with a third, Python result."""
        require(len(payload) <= len(dest), f'Insufficient test space for {name}')
        expected = payload + dest[len(payload):]
        case = f'{name}-{self.counts[name]:04d}'
        for machine in self.machines:
            machine.run(name, case, params, source, dest, palette, expected, used)
        self.counts[name] += 1

    def strings(self):
        rng = self.rng
        for length in range(256):
            src = bytes([length]) + rng.randbytes(length)
            self.test('COPYSTRING', pack('II', DST, SRC), src, rng.randbytes(272), src)

        # Vary the preserved prefix and replacement size. A null pointer
        # and a non-null empty string take distinct paths in the original.
        for size in range(256):
            original = rng.randbytes(size)
            for start in sorted({0, size, size // 2, rng.randint(0, size)}):
                removed = rng.randint(0, size - start)
                capacity = 255 - (size - removed)
                for length in sorted({-1, 0, capacity, removed, rng.randint(0, capacity)}):
                    replacement = rng.randbytes(max(length, 0))
                    new = original[:start] + replacement + original[start + removed:]
                    # MOVE.B to -(SP) consumes two bytes. The low byte of
                    # each word is leftover stack data. Vary both without
                    # changing the test strings or the expected output.
                    position = self.counts['EDITSTRING']
                    params = pack('IBBBBI', SRC if length >= 0 else 0, removed, position & 255,
                                  start, 255 - (position & 255), DST)
                    src = bytes([len(replacement)]) + replacement
                    dest = bytes([size]) + original + rng.randbytes(270 - size)
                    self.test('EDITSTRING', params, src, dest, bytes([len(new)]) + new)

    def fields(self):
        rng = self.rng
        for bits in range(1, 8):
            mask = (1 << bits) - 1
            palette = rng.randbytes(256)
            for n in (*range(65), 79, 127, 128, 255, 319, 511):
                # The third argument to UnpackFields is an inclusive
                # final index. Read the packed stream as one integer.
                src = rng.randbytes((n + 1) * bits // 8 + 3)
                packed = int.from_bytes(src, 'little')
                values = bytes((packed >> (i * bits)) & mask for i in range(n + 1))
                self.test('UNPACKFIELDS', pack('HHII', bits, n, DST, SRC), src,
                          rng.randbytes(n + 32), values)

                # The first output index is unconditional. Force long
                # continuation chains across the byte wrap boundary.
                parts = bytearray()
                colors = bytearray()
                for i in range(max(1, n)):
                    repeats = 260 if i == 7 else rng.randint(0, 4)
                    last = rng.randrange(mask)
                    parts.extend([mask] * repeats + [last])
                    colors.append(palette[(repeats * mask + last) & 255])
                self.test('EXPANDPALETTEINDICES', pack('IHHII', PALETTE, bits, n, DST, SRC),
                          bytes(parts), rng.randbytes(n + 32), bytes(colors), len(parts), palette)

    def long_rows(self):
        """Distinguish signed group, packet and individual byte offsets."""
        # Both sides of the input pointer are owned, read-only test data.
        # The low word 0x8000 selects the first byte of the prefix.
        origin = SRC + 32768
        for bits, stride, samples in ((5, 5, 8), (6, 3, 4), (7, 7, 8)):
            # A group that straddles the boundary still reads zeros for
            # all of its fields. Only the next group starts in the prefix.
            first = ((32768+stride-1)//stride)*samples
            expected = bytes(first) + bytes([(1 << bits)-1])*(2*samples)
            source = bytes([255])*32768 + bytes(32800)
            params = pack('HHII', bits, len(expected)-1, DST, origin)
            self.test('UNPACKFIELDS', params, source, bytes([85])*len(expected), expected)

        # Each literal packet copies one byte. Change the payload on
        # the other side of the boundary without changing the length.
        source = bytes([128, 99])*16384 + bytes([128, 17])*16386
        expected = bytes([17])*16384 + bytes([99, 99])
        self.test('UNPACKRUNS', pack('HHHII', 0, 1, len(expected), DST, origin),
                  source, bytes(len(expected)), expected, 32772)

        # Make a packet start at 32767. Its literal is still at +32768,
        # but the next packet starts at -32767.
        prefix = bytes([99, 128])*16384
        source = prefix + bytes([129, 17, 17]) + bytes([128, 17])*16384
        expected = bytes([17])*16385 + bytes([99])
        self.test('UNPACKRUNS', pack('HHHII', 0, 1, len(expected), DST, origin),
                  source, bytes(len(expected)), expected, 32771)

        # A continuation field of 7 followed by 1 selects palette entry 8.
        # After 32768 fields, two single fields of 5 finish the row.
        source = bytes([5])*32768 + bytes([7, 1])*16386
        expected = bytes([8])*16384 + bytes([5, 5])
        params = pack('IHHII', PALETTE, 3, len(expected), DST, origin)
        self.test('EXPANDPALETTEINDICES', params, source, bytes(len(expected)),
                  expected, 32770, bytes(range(256)))

    def packet(self, marker, width):
        literal = marker >= 128
        payload = self.rng.randbytes(marker - 127 if literal else width)
        return bytes([marker]) + payload, payload if literal else payload * (marker + 1)

    def runs(self):
        rng = self.rng
        # Group widths 1..6 occur in UnpackImage. Width 7 selects
        # UnpackBlocks there. Retain the separate width 8 stress case
        # and use literal packets only when the group width is zero.
        for width in (1, 2, 3, 4, 8, 5, 6, 0):
            first = 0 if width else 128
            # Packets are consumed whole. Even when requesting only
            # one byte, give the output room for the complete packet.
            for marker in range(first, 256):
                src, output = self.packet(marker, width)
                for count in sorted({0, 1, len(output)}):
                    params = pack('HHHII', rng.randrange(65536), width, count, DST, SRC)
                    self.test('UNPACKRUNS', params, src, rng.randbytes(len(output) + 31),
                              output if count else b'', len(src) if count else 0)
            for _ in range(40):
                src = bytearray()
                output = bytearray()
                for _ in range(rng.randint(2, 15)):
                    packet, decoded = self.packet(rng.randrange(first, 256), width)
                    src.extend(packet)
                    output.extend(decoded)
                params = pack('HHHII', rng.randrange(65536), width, len(output), DST, SRC)
                self.test('UNPACKRUNS', params, bytes(src), rng.randbytes(len(output) + 31),
                          bytes(output), len(src))


def fingerprints(results):
    return (json.dumps(results, indent=2, sort_keys=True) + '\n').encode('ascii')


def self_test(code, source, obj):
    rejected = 0

    def reject(check, *args):
        nonlocal rejected
        try:
            check(*args)
        except ValueError:
            rejected += 1
        else:
            raise ValueError(f'Accepted changed {check.__name__} input')

    for name, entry in ENTRIES.items():
        body = bytearray(code[entry.start:entry.end])
        body[0] ^= 1
        reject(check_span, name, body)
        if entry.end != entry.code_end:
            body[0] ^= 1
            body[-1] ^= 1
            reject(check_span, name, body)
    reject(check_pin, source[:-1], SOURCE, 'source')
    reject(check_pin, obj[:-1], OBJECT, 'object')
    reject(assemble, obj, True)
    # Check field selection and both initializers independently of the pin.
    for module in read_object(obj, track_content=True):
        if module['data'] or module['refs']:
            (offset, start, size, count), = module['records']
            require(offset == 0 and size == len(module['content']) and count == 1,
                    'Unexpected Main contents record')
            sites = [size-1] if module['data'] else [site+1 for site, *_ in module['refs']]
            for site in sites:
                changed = bytearray(obj)
                changed[start+site] ^= 1
                reject(assemble, changed)
    # A valid independent C object cannot pass the exact layout check.
    # Exercise the output and consumed-count checks separately.
    trial = Comparison([Machine('control', *assemble(obj))])
    reject(trial.test, 'COPYSTRING', pack('II', DST, SRC), b'\x01x', b'....', b'\x01y')
    reject(trial.test, 'UNPACKRUNS', pack('HHHII', 0, 1, 1, DST, SRC), b'\x00x', b'....', b'x', 1)
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source_mode = parser.add_mutually_exclusive_group(required=True)
    source_mode.add_argument('--kit', type=Path, help='Offline MPW C 3.2.4 game kit')
    source_mode.add_argument('--object', type=Path, help='Previously compiled main_helpers.o')
    parser.add_argument('--linked-code', type=Path, help='Also execute the complete linked Main resource')
    parser.add_argument('--matching-object', type=Path,
                        help='Also check five complete, independently built matching MPW modules')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/release/mac-main-c')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()

    fork = args.fork.read_bytes()
    check_pin(fork, CD_SHA256, 'resource fork')
    code, offsets = reference(mac_resources(fork))
    path = ROOT/'src/otmac/experimental'/f'{UNIT}.c'
    source = path.read_bytes().replace(b'\r\n', b'\n')
    check_pin(source, SOURCE, 'source')

    args.output_dir.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix='main-', dir=args.output_dir.resolve()))
    print(run, flush=True)
    if args.kit:
        obj = compile_unit(run, args.kit, UNIT, source, SOURCE, OBJECT_SIZE)
    else:
        obj = args.object.read_bytes()
    check_pin(obj, OBJECT, 'object')
    machines = [Machine('disc', code, offsets), Machine('mpw', *assemble(obj))]
    if args.linked_code:
        linked = args.linked_code.read_bytes()
        require(linked == code, 'Incomplete or changed linked Main resource')
        machines.append(Machine('linked', linked, offsets))
    matching_digest = None
    if args.matching_object:
        raw = args.matching_object.read_bytes()
        machines.append(Machine('matching', *assemble(raw, matching=True)))
        matching_digest = sha256(raw).hexdigest()

    rejected = self_test(code, source, obj) if args.self_test else 0
    comparison = Comparison(machines)
    comparison.strings()
    comparison.fields()
    comparison.runs()
    comparison.long_rows()
    require(comparison.counts == COUNTS, 'Unexpected Main helper case counts')
    total = sum(comparison.counts.values())
    for machine in machines:
        require(len(machine.results) == total, f'Incomplete {machine.label} test inventory')
        data = fingerprints(machine.results)
        check_pin(data, OUTPUT, machine.label + ' result inventory')
        (run/f'{machine.label}-fingerprints.json').write_bytes(data)
    (run/f'{UNIT}.o').write_bytes(obj)
    report = dict(kind='behavioral', match_credit=0, source_sha256=SOURCE,
                  object_sha256=OBJECT, output_sha256=OUTPUT,
                  matching_object_sha256=matching_digest,
                  executable_bytes=sum(e.code_end - e.start for e in ENTRIES.values()),
                  local_table_bytes=sum(e.end - e.code_end for e in ENTRIES.values()),
                  counts=comparison.counts, total=total, rejected_changes=rejected)
    if args.linked_code:
        report['linked_sha256'] = sha256(linked).hexdigest()
        print(f'{total:,} cases also passed on the linked Main resource.')
    (run/'results.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(f'{total:,} Main comparisons passed on synthetic 68000 inputs.')
    if args.self_test:
        print(f'{rejected} changes to code, tables, inputs and expected results rejected.')
    if matching_digest:
        print('All five additional modules matched the complete disc spans.')
    print('Behavioral checks contribute zero bytes to the application match.')


if __name__ == '__main__':
    main()
