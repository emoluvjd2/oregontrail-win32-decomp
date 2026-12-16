"""Audit the four Animator transfer ranges. No generated application bytes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from check_mac_mpw_game import SCOPES
from mac_pixel_flow import LAYOUT, MODE_TABLE, animator_jumps, transfer_mode_layout
from check_mac_scopes import CD_SHA256, ROOT, inventory, mac_resources, require


START, END = 0x184e, 0x3a38


def check_entries(resources):
    rows, _ = inventory(resources)
    entries = {r['start']: r for r in rows if (r['kind'], r['resource']) == ('CODE', 6)}
    # The last range contains two directly called fill helpers. The alternate
    # entry at 3764 is skipped by a short branch and has no known caller.
    expected = {0x184e: (0x2aaa, 1), 0x2aaa: (0x323e, 1), 0x323e: (0x3760, 15),
                0x3760: (0x38e2, 1), 0x38e2: (0x397e, 1), 0x397e: (0x3a38, 1)}
    require(entries[0x1706]['end'] == START and entries[END]['end'] == 0x3a40,
            'Wrong Animator transfer boundaries')
    require({pc for pc in entries if START <= pc < END} == set(expected),
            'Unexpected Animator entry')
    for pc, (end, count) in expected.items():
        row = entries[pc]
        require(row.get('end') == end and row['stub'] is None and len(row['direct_calls']) == count,
                f'Changed control flow at {pc:#x}')
    require(entries[0x3760].get('alternate_entries') == [0x3764], 'Missing fill entry')
    require(not any(segment == 6 and START <= pc < END for _, segment, pc in SCOPES),
            'Animator routines unexpectedly included in the C object')


def inspect(code):
    jumps = animator_jumps(code)
    modes = jumps[0x3516]
    starts, advance = transfer_mode_layout()
    # Describe the checked branch destinations separately from linked data.
    blocks = {}
    end = advance
    for mode, pc in sorted(starts.items(), key=lambda item: -item[1]):
        blocks[mode] = dict(offset=pc-MODE_TABLE, size=end-pc)
        end = pc
    table_bytes = sum(size for number, _, size, _ in LAYOUT.values() if number == 6)
    require(table_bytes == 2*459*2 + 2*17*2, 'Unexpected Animator table coverage')
    return dict(transfer_bytes=END-START, table_bytes=table_bytes,
                procedure_bytes=END-START-table_bytes, row_operations=460, row_offsets=459,
                modes=modes, mode_blocks=blocks, mode_advance=advance,
                fill_operations=22, masks_per_table=17,
                jump_targets={f'{pc:04x}': len(targets) for pc, targets in jumps.items()})


def self_test(code):
    sites = (0x1679, 0x176b, 0x189c, 0x26fc, 0x2714, 0x2aa9, 0x2e90, 0x323d,
             0x3518, 0x36ea, 0x375f, 0x3764, 0x38d5, 0x395e, 0x3964, 0x39f6, 0x39fc, 0x3a37)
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
