"""Audit the four unbuilt Animator transfer ranges. No generated application bytes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

import capstone

from check_mac_mpw_game import SCOPES
from check_mac_scopes import CD_SHA256, ROOT, inventory, mac_resources, require, word


START, END = 0x184e, 0x3a38


def check_entries(resources):
    rows, _ = inventory(resources)
    entries = {r['start']: r for r in rows if (r['kind'], r['resource']) == ('CODE', 6)}
    # The last range contains two directly called fill helpers. The alternate
    # entry at 3764 is skipped by a short branch and has no known caller.
    expected = {0x184e: (0x189c, 1), 0x2aaa: (0x2af8, 1), 0x323e: (0x3516, 15),
                0x3760: (0x3764, 1), 0x38e2: (0x3932, 1), 0x397e: (0x39ca, 1)}
    require(entries[0x1706]['end'] == START and entries[END]['end'] == 0x3a40,
            'Wrong Animator transfer boundaries')
    require({pc for pc in entries if START <= pc < END} == set(expected),
            'Unexpected Animator entry')
    for pc, (site, count) in expected.items():
        row = entries[pc]
        require(row.get('site') == site and row['stub'] is None and len(row['direct_calls']) == count
                and row.get('reason') == ('gap' if pc == 0x3760 else 'indirect jump'),
                f'Changed control flow at {pc:#x}')
    require(not any(segment == 6 and START <= pc < END for _, segment, pc in SCOPES),
            'Update the unresolved baseline after recovering an Animator transfer')


def inspect(code):
    decoder = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000)

    def expect(pc, mnemonic, operands):
        ins = next(decoder.disasm(code[pc:pc+16], pc, 1), None)
        require(ins and (ins.mnemonic, ins.op_str) == (mnemonic, operands),
                f'Unexpected Animator instruction at {pc:#x}')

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
        expect(pc+18, 'lea.l', f'${body:x}(pc), a4')
        expect(pc+22, 'lea.l', f'${table:x}(pc), a1')
        expect(pc+26, 'subq.w', '#$1, d1')
        expect(pc+30, 'move.w', '(a1, d1.w), d2')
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
        require(all(word(code, table+2*(w-1)) == step*(460-w) for w in range(1, 460)),
                f'Wrong row dispatch table at {table:#x}')
        expect(end, 'link.w', 'a6, #$0' if end == 0x2aaa else 'a6, #$ffd2')

    # General transfer. Follow the four PC-relative mode offsets and
    # distinguish copying from setting, toggling and clearing bits.
    expect(0x348c, 'andi.w', '#$3, d0')
    expect(0x3516, 'jmp', '(a0)')
    modes = [0x3518 + word(code, 0x3518+2*k) for k in range(4)]
    require(modes == [0x35bc, 0x3520, 0x3554, 0x3586], 'Wrong transfer table')
    expect(modes[0]+6, 'eor.l', 'd1, (a3)+')
    expect(modes[1]+2, 'or.l', 'd1, (a3)+')
    expect(modes[2]+2, 'eor.l', 'd1, (a3)+')
    expect(modes[3]+2, 'not.l', 'd1')
    expect(modes[3]+4, 'and.l', 'd1, (a3)+')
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
    for pc in (0x3934, 0x39cc):
        expect(pc-2, 'jmp', '(a0)')
        repeats(pc, pc+44, 2, 22)
    for table in (0x373e, 0x3a16):
        require(all(word(code, table+2*n) == ((1 << n)-1) << (16-n) for n in range(17)),
                f'Wrong edge mask at {table:#x}')
    return dict(unresolved_bytes=END-START, row_operations=460, row_offsets=459,
                modes=modes, fill_operations=22, masks_per_table=17)


def self_test(code):
    sites = (0x1679, 0x176b, 0x189c, 0x26fc, 0x2714, 0x2aa9, 0x2e90, 0x323d,
             0x3518, 0x36ea, 0x375f, 0x3764, 0x38d5, 0x395e, 0x39f6, 0x3a37)
    for site in sites:
        changed = bytearray(code)
        changed[site] ^= 1
        try:
            inspect(bytes(changed))
        except ValueError:
            continue
        raise ValueError(f'Undetected Animator mutation at {site:#x}')
    return len(sites)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong application fork')
    resources = mac_resources(fork)
    check_entries(resources)
    code = resources['CODE', 6][1]
    report = inspect(code)
    if args.self_test:
        report['rejected_changes'] = self_test(code)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
