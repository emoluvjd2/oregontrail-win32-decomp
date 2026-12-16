"""Describe the Macintosh pixel tables and the five computed transfer jumps.

All target lists are for analysis only. The application linker uses
independently compiled C initializers for the six external tables.
"""
from math import gcd
import struct

import capstone

from recover_rc import require


# Resource number, table start, size and independent reference sites.
# A site gives the address of the LEA, the destination address register
# and the byte offset of the referenced field within the table.
LAYOUT = {
    'unpackTables': (1, 0x1626, 152, (
        (0x15b6, 0, 0), (0x15c0, 0, 8), (0x15ca, 0, 24),
        (0x15da, 1, 40), (0x15e0, 2, 96))),
    'indexContinuation': (1, 0x17ac, 8, ((0x176e, 0, 0),)),
    'maskRowOffsets': (6, 0x2714, 918, ((0x1864, 1, 0),)),
    'copyRowOffsets': (6, 0x2ea8, 918, ((0x2ac0, 1, 0),)),
    'transferEdges': (6, 0x373e, 34, ((0x3416, 0, 0), (0x344a, 0, 2), (0x3478, 0, 0))),
    'backgroundEdges': (6, 0x3a16, 34, ((0x387e, 0, 0), (0x38b2, 0, 2))),
}


def main_tables():
    """Generate the shift, mask and stride tables from the field widths."""
    masks = bytes((1 << width) - 1 for width in range(8))
    strides = [width // gcd(width, 8) for width in range(8)]
    counts = [0] + [8 // gcd(width, 8) for width in range(1, 8)]
    # Each group of samples finishes at a byte boundary. Unused slots
    # in the eight-entry rows hold zero.
    starts = [i * width if i < counts[width] else 0
              for width in range(1, 8) for i in range(8)]
    offsets = bytes(bit // 8 for bit in starts)
    shifts = bytes(bit % 8 for bit in starts)
    return {'UNPACKFIELDS': masks + struct.pack('>16H', *strides, *counts) + offsets + shifts,
            'EXPANDPALETTEINDICES': masks}


def check_references(resources):
    """Disambiguate identical data by checking each original consumer."""
    for name, (number, start, size, sites) in LAYOUT.items():
        code = resources['CODE', number][1]
        for pc, dest, field in sites:
            instruction, displacement = struct.unpack_from('>Hh', code, pc)
            require(instruction == 0x41fa + (dest << 9) and 0 <= field < size
                    and pc + 2 + displacement == start + field,
                    f'Wrong reference to {name} at {pc:#x}')


def check_main_tables(code):
    tables = main_tables()
    for label, routine in (('unpackTables', 'UNPACKFIELDS'),
                           ('indexContinuation', 'EXPANDPALETTEINDICES')):
        _, start, size, _ = LAYOUT[label]
        require(code[start:start+size] == tables[routine], f'Unexpected {label}')


MODE_TABLE = 0x3518
MODES = ('srcCopy', 'srcOr', 'srcXor', 'srcBic')


def transfer_mode_layout():
    """Predict the four case starts and shared row advance without reading the table."""
    # Work backwards from the common exit. The two forward branches to
    # it take one word if the remaining distance fits a signed byte.
    # Each tuple counts the two-byte operations for a masked write and
    # a full write. Copy must preserve the unmasked bits at both edges.
    following = 0
    distances = {}
    for mode, edge, full in (('srcCopy', 4, 1), ('srcBic', 3, 2),
                             ('srcXor', 2, 1), ('srcOr', 2, 1)):
        # Aligning a group takes five operations. Interior groups also
        # save the rotated input for the next group. DBRA takes two words.
        loop = 2*(7 + full) + 4
        last = 2*(5 + edge)
        leave = 0 if not following else (2 if following <= 127 else 4)
        # A single group skips the decrement, loop and final masked write.
        rest = 2 + loop + last + leave + following
        skip = 2 if rest <= 127 else 4
        following = 2*edge + 4 + skip + rest  # First write, load count, BEQ, BMI.
        distances[mode] = following
    advance = MODE_TABLE + 2*len(MODES) + following
    return {mode: advance - distances[mode] for mode in MODES}, advance


def _check_mode_blocks(code, expect):
    """Check the decoded operations and branches before consulting the offsets."""
    starts, advance = transfer_mode_layout()

    def check_write(pc, mode, mask=None):
        if mode == 'srcCopy' and mask:
            # Replace only the selected bits using old ^ ((old ^ new) & mask).
            pc = expect(pc, 'move.l', '(a3), d0')
            pc = expect(pc, 'eor.l', 'd0, d1')
            pc = expect(pc, 'and.l', f'{mask}, d1')
            return expect(pc, 'eor.l', 'd1, (a3)+')
        if mask:
            pc = expect(pc, 'and.l', f'{mask}, d1')
        if mode == 'srcBic':
            pc = expect(pc, 'not.l', 'd1')
        op = {'srcCopy': 'move.l', 'srcOr': 'or.l', 'srcXor': 'eor.l', 'srcBic': 'and.l'}
        return expect(pc, op[mode], 'd1, (a3)+')

    def check_alignment(pc, keep):
        pc = expect(pc, 'move.l', '(a1)+, d1')
        pc = expect(pc, 'ror.l', 'd3, d1')
        if keep:
            pc = expect(pc, 'move.l', 'd1, d0')
        pc = expect(pc, 'eor.l', 'd4, d1')
        pc = expect(pc, 'and.l', 'd2, d1')
        pc = expect(pc, 'eor.l', 'd4, d1')
        return expect(pc, 'move.l', 'd0, d4') if keep else pc

    def to_advance(pc, branch):
        short = advance - (pc+2) <= 127
        return expect(pc, branch + ('.b' if short else '.w'), f'${advance:x}')

    end = MODE_TABLE + 2*len(starts)
    for mode, start in sorted(starts.items(), key=lambda item: item[1]):
        require(start == end, f'Unexpected boundary before {mode}')
        pc = check_write(start, mode, 'd5')
        zero_test = expect(pc, 'move.w', '(a7), d7')
        # D7 holds the group count minus two. Zero jumps to the last
        # group, negative finishes the row, positive enters the loop.
        count = to_advance(zero_test+2, 'bmi')
        loop = expect(count, 'subq.w', '#$1, d7')
        repeat = check_write(check_alignment(loop, keep=True), mode)
        last = expect(repeat, 'dbra', f'd7, ${loop:x}')
        expect(zero_test, 'beq.b', f'${last:x}')
        end = check_write(check_alignment(last, keep=False), mode, 'd6')
        if mode != 'srcCopy':
            end = to_advance(end, 'bra')
    require(end == advance, 'Wrong transfer row advance')
    expect(advance, 'adda.w', 'a2, a1')
    expect(advance+2, 'adda.w', 'a4, a3')
    expect(advance+4, 'swap', 'd3')
    expect(advance+6, 'dbra', 'd3, $34fa')
    offsets = struct.unpack_from('>4h', code, MODE_TABLE)
    require(offsets == tuple(pc - MODE_TABLE for pc in starts.values()), 'Wrong transfer table')
    return tuple(starts.values())


def animator_jumps(code):
    """Map each computed JMP to its verified targets in dispatch order."""
    jumps = {}
    decoder = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000)

    def expect(pc, mnemonic, operands):
        ins = next(decoder.disasm(code[pc:pc+16], pc, 1), None)
        require(ins and (ins.mnemonic, ins.op_str) == (mnemonic, operands),
                f'Unexpected Animator instruction at {pc:#x}')
        return pc + ins.size

    def repeats(pc, end, size, count):
        require(end-pc == size*count and all(code[p:p+size] == code[pc:pc+size]
                for p in range(pc+size, end, size)), f'Wrong repeated operation at {pc:#x}')

    # The C callers admit 460. In both callees only widths 1..459 have
    # table entries before the next routine starts.
    for caller, reg, branch in ((0x1676, 'd7', 0x1696), (0x1764, 'd6', 0x1786)):
        expect(caller, 'cmpi.w', f'#$1cc, {reg}')
        expect(caller+6, 'ble.b', f'${branch:x}')
    for pc, end, step in ((0x184e, 0x2aaa, 8), (0x2aaa, 0x323e, 2)):
        body = pc+80
        table = end-459*2
        expect(pc+4, 'movem.l', 'd3-d7/a2-a4, -(a7)')
        expect(pc+8, 'move.w', '$a(a6), d1')
        expect(pc+12, 'tst.w', 'd1')
        expect(pc+14, 'beq.w', f'${table-14:x}')
        expect(pc+18, 'lea.l', f'${body:x}(pc), a4')
        expect(pc+22, 'lea.l', f'${table:x}(pc), a1')
        expect(pc+26, 'subq.w', '#$1, d1')
        expect(pc+28, 'lsl.w', '#$1, d1')
        expect(pc+30, 'move.w', '(a1, d1.w), d2')
        expect(pc+34, 'ext.l', 'd2')
        expect(pc+36, 'adda.l', 'd2, a4')
        expect(body-2, 'jmp', '(a4)')
        repeats(body, table-22, step, 460)
        if step == 8:
            expect(body, 'move.b', '(a3)+, d0')
            expect(body+2, 'beq.b', f'${body+6:x}')
            expect(body+4, 'move.b', 'd0, (a1)')
            expect(body+6, 'addq.w', '#$1, a1')
        else:
            expect(body, 'move.b', '(a3)+, (a1)+')
        expect(table-14, 'movem.l', '(a7)+, d3-d7/a2-a4')
        expect(table-6, 'lea.l', '$10(a7), a7')
        offsets = struct.unpack_from('>459h', code, table)
        require(offsets == tuple(range(459*step, 0, -step)),
                f'Wrong row dispatch table at {table:#x}')
        jumps[body-2] = tuple(body + offset for offset in offsets)
        expect(end, 'link.w', 'a6, #$0' if end == 0x2aaa else 'a6, #$ffd2')

    # General transfer. Follow the four PC-relative mode offsets and
    # distinguish copying from setting, toggling and clearing bits.
    expect(0x3488, 'move.w', '$c(a6), d0')
    expect(0x348c, 'andi.w', '#$3, d0')
    expect(0x3490, 'add.w', 'd0, d0')
    expect(0x3492, 'move.w', 'd0, -$4(a6)')
    expect(0x34ec, 'move.w', '-$4(a6), d1')
    expect(0x34f0, 'move.w', f'${MODE_TABLE:x}(pc, d1.w), d1')
    expect(0x34f4, 'lea.l', f'${MODE_TABLE:x}(pc, d1.w), a0')
    # Capstone's 68000 decoder ignores the later scale bits. Both brief
    # index extensions on the CD have all three reserved bits clear.
    for pc in (0x34f0, 0x34f4):
        require(not code[pc+2] & 7, f'Unexpected index extension at {pc:#x}')
    expect(0x3516, 'jmp', '(a0)')
    jumps[0x3516] = _check_mode_blocks(code, expect)
    expect(0x36e4, 'movem.l', '(a1), d1/d4-d7')
    expect(0x36ea, 'ror.l', 'd3, d1')
    expect(0x3720, 'movem.l', 'd1/d4-d7, (a3)')

    # Shared rectangle entry and corresponding zero/one fill operations.
    expect(0x3760, 'moveq', '#$0, d0')
    expect(0x3762, 'bra.b', '$3766')
    expect(0x3764, 'moveq', '#$1, d0')
    expect(0x38cc, 'jsr', '$397e(pc)')
    expect(0x38d2, 'jsr', '$38e2(pc)')
    expect(0x3934, 'clr.l', '(a3)+')
    expect(0x39a2, 'moveq', '#$ff, d0')
    expect(0x39cc, 'move.l', 'd0, (a3)+')
    # D7 counts 32-bit groups in the clipped span. Dedicated cases take
    # groups 1..3. Cases 4..24 dispatch to a suffix of 22 stores and
    # larger spans use a counted loop. The last store has no direct entry.
    expect(0x3872, 'lsr.w', '#$5, d7')
    for start, second, two, third, pc in (
            (0x38e2, 0x38f6, 0x38fa, 0x390c, 0x3934),
            (0x397e, 0x3990, 0x3990, 0x39a2, 0x39cc)):
        expect(start, 'subq.w', '#$1, d7')
        expect(start+2, 'bne.b', f'${second:x}')
        expect(two, 'cmpi.w', '#$1, d7')
        expect(two+4, 'bne.b', f'${third:x}')
        expect(pc-40, 'subq.w', '#$2, d7')
        expect(pc-38, 'bne.b', f'${pc-22:x}')
        expect(pc-22, 'cmpi.w', '#$15, d7')
        expect(pc-18, 'bgt.b', f'${pc+54:x}')
        expect(pc-16, 'subi.w', '#$15, d7')
        expect(pc-12, 'neg.w', 'd7')
        expect(pc-10, 'add.w', 'd7, d7')
        expect(pc-8, 'lea.l', f'${pc:x}(pc, d7.w), a0')
        expect(pc-2, 'jmp', '(a0)')
        repeats(pc, pc+44, 2, 22)
        # When adding 31 wraps the word, zero groups jump past both
        # the last masked store and the stride adjustment to DBRA.
        expect(pc+48, 'dbra', f'd3, ${pc-4:x}')
        jumps[pc-2] = tuple(pc + 2*(24-groups) for groups in (0, *range(4, 25)))
    for table in (0x373e, 0x3a16):
        masks = struct.unpack_from('>17H', code, table)
        require(masks == tuple(((1 << n)-1) << (16-n) for n in range(17)),
                f'Wrong edge mask at {table:#x}')
    return jumps
