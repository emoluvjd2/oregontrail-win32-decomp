"""Check the MPW C 3.2.4 register-save limit against six Mac CD procedures.

Only the compiler's mask calculation runs under Unicorn. This is evidence
about ordinary C procedure generation, with no additional match credit.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import struct

import capstone
import unicorn
from unicorn import m68k_const as reg

from check_mac_main_c import ENTRIES as MAIN_ENTRIES
from check_mac_mpw import read_object
from check_mac_mpw_game import OBJECT, SCOPES
from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require, word
from mac_callback_entries import CONFIG, ENTRIES as CALLBACKS
from mac_mpw_guest import verify


# MOVEM.L reverses the register order for predecrement. Report all sets in
# normal (restore) order, with D0 at bit 0, A0 at bit 8 and A7 at bit 15.
SAVE_SP, RESTORE_SP = 0x48e7, 0x4cdf
LINK_A6 = 0x4e56
A6_A7 = 0xc000
UNPACKERS = ('UNPACKFIELDS', 'UNPACKRUNS', 'EXPANDPALETTEINDICES')

# File positions in the pinned compiler's resource fork. Keeping the original
# offsets as addresses lets the CPU run the unmodified branches in SAVEREGS.
MASK_START, TRACE_START, TRACE_END, MASK_DONE = 0x4784a, 0x47886, 0x4789c, 0x478ca
GLOBALS, FRAME = 0x82000, 0x83000
A5, A6, A7, D4, D6, PC = (getattr(reg, 'UC_M68K_REG_' + key)
                          for key in ('A5', 'A6', 'A7', 'D4', 'D6', 'PC'))


def reverse_mask(value):
    return int(f'{value:016b}'[::-1], 2)


def check_generator(compiler):
    """Follow INITPROC and FINISHPROC through the compiler's CODE 0 stubs."""
    resources = mac_resources(compiler)
    table = resources['CODE', 0][1]
    base = struct.unpack_from('>I', table, 12)[0]
    for slot, label, address in ((0x982, b'SAVEREGS', 0x4782e),
                                 (0x98a, b'RESTOREREGS', 0x47986)):
        offset, push, segment, trap = struct.unpack_from('>4H', table, 16 + slot - base - 2)
        code = resources['CODE', segment][1]
        require((push, trap) == (0x3f3c, 0xa9f0)
                and compiler.index(code) + 4 + offset == address
                and label in code[offset:offset+512], f'Unexpected MPW stub {slot:#x}')

    cpu = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_020)

    def expect(at, mnemonic, operands):
        op = next(cpu.disasm(compiler[at:at+12], at))
        require((op.mnemonic, op.op_str) == (mnemonic, operands),
                f'Unexpected compiler instruction at {at:#x}')

    for caller in (0x60ea8, 0x613e2):
        expect(caller, 'jsr', '$982(a5)')
        expect(caller + 4, 'move.w', '(a7)+, -$13f0(a5)')
    for caller in (0x614e4, 0x61538):
        expect(caller, 'jsr', '$98a(a5)')
    # For multiple saves the emitted mask is D6. The normal-order list
    # at -10(A6) is returned to the caller for the restore instruction.
    expect(0x478d4, 'move.w', '#$48e7, -(a7)')
    expect(0x478dc, 'move.w', 'd6, -(a7)')
    expect(0x47922, 'move.w', '-$a(a6), $8(a6)')
    expect(0x479fe, 'move.w', '#$4cdf, -(a7)')
    expect(0x47a06, 'move.w', '$a(a6), -(a7)')


def mask_machine(compiler):
    # Replay the compiler on a 68020. The target program uses a 68000.
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68020)
    page = MASK_START & ~0xfff
    cpu.mem_map(page, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
    cpu.mem_write(page, compiler[page:page+0x1000])
    cpu.mem_map(0x80000, 0x4000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.reg_write(A5, GLOBALS)
    cpu.reg_write(A6, FRAME)
    cpu.reg_write(A7, FRAME - 128)
    # PARSEFX case 50 bypasses the descriptor test at +4786a. Every
    # positive count is eligible, including any normally filtered out.
    cpu.mem_write(GLOBALS - 0x10c2, bytes([1]))
    cpu.ctl_exits_enabled(True)
    cpu.ctl_set_exits([TRACE_START, MASK_DONE])
    return cpu


def generated_masks(compiler):
    """Exercise all 16 register usage bits, including the all-live case."""
    cpu = mask_machine(compiler)
    accepted = set()
    # Each register descriptor starts with its signed usage count. Only the
    # sign matters here, so zero and one cover both paths for every slot.
    descriptors = struct.Struct('>' + 'H4x' * 16)
    for usage in range(1 << 16):
        counts = descriptors.pack(*((usage >> n) & 1 for n in range(16)))
        cpu.mem_write(GLOBALS - 0x1376, counts)
        pc = MASK_START
        for _ in range(17):
            cpu.emu_start(pc, 0, count=300)
            pc = cpu.reg_read(PC)
            if pc == MASK_DONE:
                break
            # Omit only the diagnostic call and its argument pushes. Resume
            # before the compiler increments the count and sets both masks.
            require(pc == TRACE_START, f'Unexpected SAVEREGS stop at {pc:#x}')
            pc = TRACE_END
        else:
            raise ValueError(f'SAVEREGS did not finish for input {usage:#06x}')
        save = cpu.reg_read(D6) & 0xffff
        restore = word(cpu.mem_read(FRAME - 10, 2), 0)
        count = cpu.reg_read(D4) & 0xffff
        # +478b6 bounds the count tests at register 13. +478bc through
        # +478c8 shift in two zeros for registers 14 and 15 (A6 and A7).
        require(restore == usage & ~A6_A7 and reverse_mask(save) == restore
                and count == restore.bit_count(), f'Wrong MOVEM masks for input {usage:#06x}')
        accepted.add(restore)
    require(len(accepted) == 1 << 14, 'Unexpected number of register sets')
    return accepted


def check_helpers(raw, accepted):
    procedures = [m for m in read_object(raw) if not m['data']]
    require([m['name'] for m in procedures] == [name for name, _, _ in SCOPES],
            'Unexpected helpers.o procedure list')
    # Ordinary game procedures in this object also leave A5 out of
    # the entry save. That is an observation, not a SAVEREGS limit.
    saves = 0
    for proc in procedures:
        body = proc['content']
        start = 4 if word(body, 0) == LINK_A6 else 0
        if word(body, start) == SAVE_SP:
            mask = reverse_mask(word(body, start + 2))
            require(mask in accepted and not (mask & (1 << 13)) and mask.bit_count() > 1,
                    f'Unexpected entry MOVEM in {proc["name"]}')
            saves += 1
    require(saves == 449, 'Unexpected number of entry saves in helpers.o')
    print(f'All {saves} entry MOVEMs in {len(procedures)} compiled procedures pass.')


def check_disc(resources, accepted):
    slots = jump_table(resources)
    cpu = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000)

    def inspect(name, segment, entry, size, expected):
        require(slots.get(entry.slot) == (segment, entry.start), f'Wrong jump slot for {name}')
        code = resources['CODE', segment][1][entry.start:entry.start+size]
        require(sha256(code).hexdigest() == entry.digest, f'Changed CD code for {name}')
        moves = [op for op in cpu.disasm(code, entry.start) if op.mnemonic == 'movem.l']
        start = 4 if word(code, 0) == LINK_A6 else 0
        require(len(moves) == 2 and moves[0].address == entry.start + start,
                f'Unexpected MOVEM pair for {name}')
        save_op, save = struct.unpack('>HH', moves[0].bytes)
        restore_op, restore = struct.unpack('>HH', moves[1].bytes)
        require((save_op, restore_op) == (SAVE_SP, RESTORE_SP)
                and reverse_mask(save) == restore == expected and restore not in accepted,
                f'Unexpected CD register list for {name}')
        print(f'{name} saves {moves[0].op_str.split(",")[0]} (restore mask {restore:#06x}).')

    for entry in CALLBACKS:
        size, mask = (22, 0x7cf8) if entry == CONFIG else (28, 0x7cfc)
        inspect(entry.name, entry.segment, entry, size, mask)
    for name in UNPACKERS:
        entry = MAIN_ENTRIES[name]
        inspect(name, 1, entry, entry.code_end - entry.start, 0xffff)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kit', type=Path, required=True, help='MPW C 3.2.4 kit containing C.rsrc')
    parser.add_argument('--object', type=Path, required=True, help='Pinned helpers.o')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    compiler = verify((args.kit/'C.rsrc').read_bytes(), 'C.rsrc')
    obj = args.object.read_bytes()
    fork = args.fork.read_bytes()
    require(sha256(obj).hexdigest() == OBJECT, 'Wrong MPW application object')
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong Mac application fork')
    check_generator(compiler)
    accepted = generated_masks(compiler)
    print(f'65,536 SAVEREGS inputs produced {len(accepted):,} register sets, excluding A6 and A7.')
    check_helpers(obj, accepted)
    check_disc(mac_resources(fork), accepted)
    print('MPW C 3.2.4 cannot generate these six entry masks through SAVEREGS.')


if __name__ == '__main__':
    main()
