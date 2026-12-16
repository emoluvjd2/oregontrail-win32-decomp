"""Inventory 68000 entry points and bounded code spans in the Mac CD fork.

Loader targets and CODE segment headers establish entry points, not lengths.
Use direct calls from reached code to discover further entries. Report a span
only when every byte has an owner, all branches are accounted for, and
the end meets another entry, a validated symbol or EOF. Report unreachable
instructions, pixel tables and PC-relative floating-point literals separately.
Calls and Toolbox traps are assumed to resume at the next instruction. This
is static evidence only and does not measure completeness or match credit.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import struct

import capstone

from check_mac_comparison import mac_resources
from mac_pixel_flow import LAYOUT, animator_jumps, check_main_tables, check_references
from recover_rc import require

ROOT = Path(__file__).resolve().parents[2]
CD_SHA256 = '833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c'


def word(data, pos):
    return struct.unpack_from('>H', data, pos)[0]


def jump_table(resources):
    jump = resources['CODE', 0][1]
    above, below, size, base = struct.unpack_from('>4I', jump)
    require((above, below, size, base) == (0xd80, 0x3730, 0xd60, 0x20), 'Unexpected A5 layout')
    require(len(jump) == 16 + size and size % 8 == 0 and above == base + size,
            'Invalid CODE 0 size')
    stubs = {}
    for i, (offset, push, segment, trap) in enumerate(struct.iter_unpack('>4H', jump[16:])):
        require((push, trap) == (0x3f3c, 0xa9f0) and segment > 0, 'Bad LoadSeg stub')
        addr = offset + 4
        require(('CODE', segment) in resources and not addr % 2
                and addr < len(resources['CODE', segment][1]), 'Bad LoadSeg target')
        stubs[base + 8*i + 2] = (segment, addr)
    require(len(set(stubs.values())) == len(stubs), 'Duplicate CD jump target')
    for (kind, n), (_, data) in resources.items():
        if kind == 'CODE' and n:
            offset, count = struct.unpack_from('>HH', data)
            require(count and [s for s in stubs if stubs[s][0] == n]
                    == [base + offset + 8*i + 2 for i in range(count)],
                    f'CODE {n} disagrees with CODE 0')
    return stubs


def debug_name(data, pos):
    """Both post-return encodings present on the disc, with empty data areas."""
    if pos+1 >= len(data) or not 0x80 <= data[pos] < 0xa0:
        return None
    start = pos + (2 if data[pos] == 0x80 else 1)
    end = start + (data[start - 1] & 0x7f)
    next_pos = ((end + 1) & ~1) + 2
    name = data[start:end]
    if (re.fullmatch(rb'[A-Za-z_][A-Za-z_0-9]*', name)
            and data[end:next_pos] == bytes(next_pos - end)):
        return name.decode('ascii'), next_pos


def dispatch(data, pc):
    """Decode a checked 68000 PC-indexed branch through signed word offsets."""
    # Each accepted sequence doubles the checked index, reads a displacement
    # from the table at PC+4 and jumps relative to PC+2. The byte variant
    # first zero-extends D0.b into D1.
    for suffix, cmp in ((bytes.fromhex('d040 303b 0006 4efb 0000'), 0x0c40),
                        (bytes.fromhex('d080 303b 0806 4efb 0000'), 0x0c80),
                        (bytes.fromhex('7200 1200 d241 323b 1006 4efb 1000'), 0x0c00)):
        pos = pc + 4 - len(suffix)
        if pos < 14 or data[pos:pc+4] != suffix:
            continue
        for jump in (pos - 2, pos - 4):
            if data[jump] not in (0x6e, 0x62) or (data[jump+1] == 0) != (jump == pos - 4):
                continue
            check = jump - (6 if cmp == 0x0c80 else 4)
            if word(data, check) != cmp:
                continue
            if data[jump] == 0x6e:
                # Signed upper bounds also require the negative-index exit.
                if not (data[check-2] == 0x6b and data[check-1]
                        or data[check-4:check-2] == b'\x6b\x00'):
                    continue
            count = 1 + int.from_bytes(data[check+2:jump], 'big')
            boundary = pc + 4 + 2*count
            if count > 256 or boundary > len(data):
                break
            targets = tuple(pc + 2 + d for d in struct.unpack_from(f'>{count}h', data, pc+4))
            if all(boundary <= d < len(data) and not d % 2 for d in targets):
                return boundary-pc, targets, None
    raise ValueError('unresolved switch')


def flow(data, pc, decoder):
    """Return (size, local successors, direct call destination or None)."""
    w = word(data, pc)
    if w >> 12 == 0xa:  # Macintosh Toolbox and OS traps
        return 2, (pc + 2,), None
    ins = next(decoder.disasm(data[pc:pc+22], pc, 1), None)
    if not ins or ins.mnemonic in ('dc.w', 'illegal') or pc + ins.size > len(data):
        raise ValueError('undecoded')
    after = pc + ins.size
    if w == 0x4e75:  # RTS
        return 2, (), None
    if w >> 12 == 6:  # BRA, BSR and conditional branches
        disp = struct.unpack_from('>b', data, pc+1)[0] or struct.unpack_from('>h', data, pc+2)[0]
        target = pc + 2 + disp
        if w >> 8 == 0x61:
            return ins.size, (after,), target
        return ins.size, ((target,) if w >> 8 == 0x60 else (target, after)), None
    if (w & 0xf0f8) == 0x50c8 or w in (0x4eba, 0x4efa):  # DBcc, PC-relative JSR and JMP
        target = pc + 2 + struct.unpack_from('>h', data, pc+2)[0]
        if w == 0x4eba:
            return 4, (after,), target
        return 4, ((target,) if w == 0x4efa else (target, after)), None
    if w == 0x4efb:
        return dispatch(data, pc)
    if (w & 0xffc0) == 0x4ec0:
        # The Pascal epilogue pops the return PC, discards arguments and jumps.
        if w in (0x4ed0, 0x4ed1) and pc >= 6:
            pop = (0x205f, 0x225f)[w & 1]
            if word(data, pc-6) == pop and word(data, pc-4) in (0x4fef, 0xdefc):
                return 2, (), None
            if word(data, pc-4) == pop and (word(data, pc-2) & 0xf1ff) in (0x504f, 0x508f):
                return 2, (), None
        # ZEROBUFFER saves the return PC in A0 on entry and keeps it across
        # both clear loops. This one epilogue was checked on the pinned disc.
        if (w == 0x4ed0 and pc == 0x1a0 and word(data, 0x170) == 0x205f
                and data[pc+2:pc+14] == b'\x80\x0aZEROBUFFER'):
            return 2, (), None
        raise ValueError('indirect jump')
    if ins.mnemonic.startswith(('rte', 'rtr', 'trap', 'rtd', 'stop')):
        raise ValueError('other transfer')
    return ins.size, (after,), None


def trace(data, roots, first, decoder, jumps):
    pending = list(roots)
    successors, calls, errors, sizes = {}, defaultdict(set), {}, {}
    while pending:
        pc = pending.pop()
        if pc in successors or pc in errors:
            continue
        require(not pc % 2 and first <= pc <= len(data)-2, 'Invalid local control transfer')
        try:
            if pc in jumps:
                # The four mode words immediately follow JMP (A0).
                # Row suffixes use separate trailing tables, and the
                # two background routines calculate the address directly.
                dests = jumps[pc]
                size = 2 + (2*len(dests) if pc == 0x3516 else 0)
                call = None
            else:
                size, dests, call = flow(data, pc, decoder)
        except (ValueError, struct.error) as error:
            errors[pc] = str(error)
            continue
        sizes[pc] = size
        successors[pc] = dests
        pending.extend(dests)
        if call is not None:
            calls[call].add(pc)
            pending.append(call)
    return successors, calls, sizes, errors


def validate_graph(data, starts, stubs, edges, sizes, counts):
    """A branch may not bypass an index check or enter an extension word."""
    incoming = defaultdict(set)
    for pc, dests in edges.items():
        for dst in dests:
            incoming[dst].add(pc)
    last = 0
    for pc in sorted(edges):
        require(pc >= last, 'Overlapping instructions or branch into a table')
        last = pc + sizes[pc]
        w = word(data, pc)
        if w == 0x4ead:
            require(word(data, pc+2) in stubs, 'Call to unknown A5 stub')
            counts['a5_calls'] += 1
        elif (w & 0xffc0) == 0x4e80 and w != 0x4eba:
            counts['indirect_calls'] += 1
        elif w == 0x4efb:
            counts['switches'] += 1
            # Walk back along the only incoming path to the range check.
            cur = pc
            while data[cur] != 0x0c:
                require(len(incoming[cur]) == 1 and cur not in starts, 'Unguarded switch')
                prev, = incoming[cur]
                require(prev + sizes[prev] == cur, 'Bypassed switch guard')
                cur = prev
            upper = cur + sizes[cur]
            if data[upper] == 0x6e:
                require(cur not in starts and len(incoming[cur]) == 1, 'Missing lower guard')
                lower, = incoming[cur]
                require(data[lower] == 0x6b and edges[lower] == (edges[upper][0], cur),
                        'Different signed bounds')
    return incoming


def dead_statement(data, segment, start, gap, resume, edges):
    """Narrow compiler artifacts, confirmed by recompiling the owners."""
    if (segment, start, gap, resume) == (1, 0x12d4, 0x1396, 0x1398):
        # NewGameHandle returns the result of NewHandle before a dead return 0.
        return (edges.get(gap-2) == (resume,) and word(data, gap-6) == 0xa122
                and word(data, gap-4) == 0x2008 and word(data, gap) == 0x7000
                and word(data, resume) == 0x4cee)
    if (segment, start, gap, resume) == (5, 0xe2, 0x11c, 0x120):
        # A break immediately after the six-way dispatch in DrawLegends.
        # The table can jump to the shared exit, never to this branch.
        return (edges.get(0x10c) == (0x2aa, 0x120, 0x136, 0x13c, 0x2aa, 0x2aa)
                and word(data, gap) == 0x6000 and gap+2+word(data, gap+2) == 0x2aa)
    if (segment, start, gap, resume) == (10, 0x2fd2, 0x2ffc, 0x2ffe):
        # UserItem has a six-way table and a dead break to its final return.
        return (edges.get(0x2fec) == (0x301c, 0x2ffe, 0x3014, 0x301c, 0x301c, 0x301c)
                and word(data, gap) == 0x601e and word(data, 0x301c) == 0x7001)
    if (segment, start, gap, resume) in ((4, 0xbfa, 0xc54, 0xc56),
                                        (7, 0x17a0, 0x1854, 0x1856),
                                        (18, 0x15c, 0x1b2, 0x1b4)):
        # NoticeAction returns one from the default case, LandmarkCaption
        # and RaftDialog return zero. All preserve a dead return one.
        result = 1 if segment == 4 else 0
        return (edges.get(gap-2) == (resume,) and word(data, gap-4) == 0x7000 + result
                and word(data, gap) == 0x7001 and word(data, resume) == 0x4cee)
    return False


def raft_literals(data, start, end, limit, seen):
    """Bound only pools fully addressed by ten-byte extended-value copies."""
    sizes = {0x780: (0xc72, 6), 0xf08: (0x10a0, 1)}
    if start not in sizes or (end, limit-end) != (sizes[start][0], 10*sizes[start][1]):
        return []
    targets = Counter()
    for pc in seen:
        # LEA d16(PC),A1 followed by two long copies and one word copy.
        if word(data, pc) != 0x43fa or not {pc+4, pc+6, pc+8} <= seen:
            continue
        if struct.unpack_from('>3H', data, pc+4) == (0x20d9, 0x20d9, 0x30d9):
            targets[pc+2+struct.unpack_from('>h', data, pc+2)[0]] += 1
    required = Counter(range(end, limit, 10))
    if start == 0x780:
        required[end] += 1  # The zero constant is used twice.
    return sorted(targets) if targets == required else []


def extent(data, start, limit, edges, sizes, errors, incoming, segment, jumps, other_entries):
    """Require a contiguous, independently bounded control-flow graph."""
    seen, pending = set(), [start, *other_entries]
    while pending:
        pc = pending.pop()
        if pc in seen:
            continue
        if pc in errors or not start <= pc < limit:
            return {'reason': errors.get(pc, 'shared branch'), 'site': pc}
        seen.add(pc)
        pending.extend(edges[pc])

    end = start
    tables = []
    details = {}
    if other_entries:
        details['alternate_entries'] = list(other_entries)
    for pc in sorted(seen):
        if pc != end:
            if end-2 in jumps and (end, pc) in ((0x189e, 0x18a6), (0x2afa, 0x2afc)):
                # The validated rows have 460 operations. Only the final
                # 459 have table entries. Keep the first operation outside
                # the count of instructions reached by those entries.
                require(min(jumps[end-2]) == pc, 'Unexpected indexed row entry')
                details['unused_prefix'] = [end, pc]
            elif dead_statement(data, segment, start, end, pc, edges):
                details['unreachable'] = [end, pc]
            else:
                return {'reason': 'gap', 'site': end}
            end = pc
        if incoming[pc] - seen:
            return {'reason': 'shared branch', 'site': pc}
        end += sizes[pc]
        if word(data, pc) == 0x4efb:
            tables.append([pc + 4, end])
        elif pc in jumps:
            details['dispatch'] = dict(site=pc, targets=list(jumps[pc]))
            if sizes[pc] > 2:
                tables.append([pc + 2, end])

    # Every instruction must have a path to a recognized return.
    returning = set()
    pending = [pc for pc in seen if not edges[pc]]
    while pending:
        pc = pending.pop()
        if pc not in returning:
            returning.add(pc)
            pending.extend(incoming[pc])
    if seen != returning or edges[max(seen)]:
        return {'reason': 'no terminal return'}
    if segment in (1, 6) and end < limit:
        # An edge table used by the common background setup is stored
        # after the final fill routine. Record its users independently.
        for label, (number, address, length, sites) in LAYOUT.items():
            if segment == number and end == address and limit == end + length:
                details.update(code_end=end, pixel_table=label,
                               table_references=[pc for pc, _, _ in sites])
                tables.append([end, limit])
                end = limit
                break
    if segment == 18 and end < limit:
        literals = raft_literals(data, start, end, limit, seen)
        if literals:
            details.update(code_end=end, extended_literals=literals)
            end = limit
    if (segment, start, end, limit) == (4, 0x3f9e, 0x4418, 0x4422):
        # SetupTrade divides a percentage by 100.0. The source operand
        # of the SANE extended divide addresses the sole trailing literal.
        pc = 0x4280
        if ({pc, pc+4, pc+8, pc+12} <= seen and word(data, pc) == 0x487a
                and pc+2+struct.unpack_from('>h', data, pc+2)[0] == end
                and struct.unpack_from('>5H', data, pc+4) == (0x486e, 0xff9c, 0x3f3c, 6, 0xa9eb)
                and struct.unpack_from('>HQ', data, end) == (16383+6, 100 << 57)):
            details.update(code_end=end, extended_literals=[end])
            end = limit
    tag = debug_name(data, end) if end < limit else None
    if (tag and tag[1] > limit) or (not tag and end != limit):
        return {'reason': 'no adjoining boundary', 'site': end}
    return dict(end=end, size=end-start, instructions=len(seen), tables=tables, **details,
                name=tag[0] if tag else None, sha256=hashlib.sha256(data[start:end]).hexdigest())


def inventory(resources):
    stubs = jump_table(resources)
    check_references(resources)
    check_main_tables(resources['CODE', 1][1])
    decoder = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000)
    counts = Counter()
    rows = []
    for (kind, number), (segment, data) in sorted(resources.items()):
        if kind == 'CODE' and number:
            roots = {p: s for s, (n, p) in stubs.items() if n == number}
        elif kind == 'CDEF':
            roots = {0: None}
        else:
            continue
        animator = (kind, number) == ('CODE', 6)
        jumps = animator_jumps(data) if animator else {}
        # Fill and clear have distinct selectors but the same stack
        # frame and return. The second selector has no direct callers.
        alternates = {0x3760: (0x3764,)} if animator else {}
        seeds = set(roots)
        for sites in alternates.values():
            seeds.update(sites)
        edges, calls, sizes, errors = trace(data, seeds, 4 if kind == 'CODE' else 0, decoder, jumps)
        require(all(edges.get(site) == targets for site, targets in jumps.items()),
                'Unreached pixel dispatch')
        if animator:
            counts['pixel_jumps'] += len(jumps)
            counts['pixel_targets'] += sum(map(len, jumps.values()))
        starts = sorted(roots.keys() | calls.keys())
        incoming = validate_graph(data, starts, stubs, edges, sizes, counts)
        for i, start in enumerate(starts):
            limit = starts[i+1] if i+1 < len(starts) else len(data)
            row = dict(kind=kind, resource=number, segment=segment, start=start,
                       stub=roots.get(start), direct_calls=sorted(calls[start]))
            row.update(extent(data, start, limit, edges, sizes, errors, incoming,
                              number if kind == 'CODE' else None, jumps, alternates.get(start, ())))
            rows.append(row)
    return rows, counts


def check_evidence(resources, rows):
    indexed = {(r['kind'], r['resource'], r['start']): r for r in rows}
    require(len(indexed) == len(rows), 'Duplicate entry')
    for number, start, end, gap in ((1, 0x12d4, 0x13a2, [0x1396, 0x1398]),
                                     (4, 0xbfa, 0xc60, [0xc54, 0xc56]),
                                     (5, 0xe2, 0x2b6, [0x11c, 0x120]),
                                     (7, 0x17a0, 0x1860, [0x1854, 0x1856]),
                                     (10, 0x2fd2, 0x3022, [0x2ffc, 0x2ffe]),
                                     (18, 0x15c, 0x1be, [0x1b2, 0x1b4])):
        row = indexed['CODE', number, start]
        require(row.get('end') == end and row.get('unreachable') == gap, 'Changed dead code')
    # Bound the two Main table users and all six local Animator entries
    # separately. Each dispatch count is independent of the table length.
    for n, start, end, instructions, targets in (
            (1, 0x158e, 0x16be, 54, 0), (1, 0x1744, 0x17b4, 37, 0),
            (6, 0x184e, 0x2aaa, 1871, 459), (6, 0x2aaa, 0x323e, 494, 459),
            (6, 0x323e, 0x3760, 484, 4), (6, 0x3760, 0x38e2, 121, 0),
            (6, 0x38e2, 0x397e, 67, 22), (6, 0x397e, 0x3a38, 65, 22)):
        row = indexed['CODE', n, start]
        destinations = row.get('dispatch', {}).get('targets', ())
        require(row.get('end') == end and row['instructions'] == instructions
                and len(destinations) == len(set(destinations)) == targets,
                f'Incomplete pixel routine at {n}:{start:#x}')
    require(indexed['CODE', 6, 0x3760].get('alternate_entries') == [0x3764]
            and indexed['CODE', 6, 0x323e]['tables'][0] == [0x3518, 0x3520],
            'Missing fill selector or transfer mode table')
    for label, (number, address, length, sites) in LAYOUT.items():
        owners = [r for r in rows if r.get('pixel_table') == label]
        require(len(owners) == 1 and owners[0]['resource'] == number
                and owners[0]['code_end'] == address and owners[0]['end'] == address+length
                and owners[0]['table_references'] == [pc for pc, _, _ in sites],
                f'Unbounded pixel table {label}')
    trade = indexed['CODE', 4, 0x3f9e]
    require(trade.get('end') == 0x4422 and trade.get('code_end') == 0x4418
            and trade.get('extended_literals') == [0x4418], 'Unverified trade literal')
    for start, pool, end in ((0x780, 0xc72, 0xcae), (0xf08, 0x10a0, 0x10aa)):
        row = indexed['CODE', 18, start]
        require(row.get('end') == end and row.get('extended_literals') == list(range(pool, end, 10)),
                'Unverified Raft literal pool')
    for number, start, end, caller in ((17, 0x24ae, 0x2534, 0x2182),
                                       (17, 0x2f20, 0x2f8a, 0x263a),
                                       (17, 0x2f8a, 0x2fce, 0x3936)):
        row = indexed['CODE', number, start]
        require(row.get('end') == end and caller in row['direct_calls'], 'Lost Model call')
    # These two controls embed separate copies of the same named routine.
    a, b = indexed['CDEF', 8, 0x36a], indexed['CDEF', 14, 0x4f8]
    require(a.get('name') == b.get('name') == 'GetColor' and a['sha256'] == b['sha256'],
            'Different CDEF helpers')
    for addr, name in ((0x4338, '__CplusInit'), (0x441a, 'dtors__Fv'),
                       (0x44a2, '_RTInit'), (0x469a, 'exit'), (0x46ba, '_RTExit')):
        require(indexed['CODE', 1, addr].get('name') == name, 'Different runtime label')
    init = resources['CODE', 23][1]
    header, marker = struct.unpack_from('>I4s', init, len(init)-8)
    require(indexed['CODE', 23, 4].get('name') == '_DATAINIT'
            and word(init, 8) == 0x49fa and header == 10 + word(init, 10) == 0x1b2
            and marker == b'mpwd', 'Changed A5 initializer')


def summary(rows, kind):
    entries = [r for r in rows if r['kind'] == kind]
    closed = [r for r in entries if 'end' in r]
    return dict(entries=len(entries), loader_stubs=sum(r['stub'] is not None for r in entries),
                bounded=len(closed), labels=sum(bool(r['name']) for r in closed),
                bytes=sum(r['size'] for r in closed),
                table_bytes=sum(b-a for r in closed for a, b in r['tables']),
                literal_bytes=sum(r['end']-r['code_end'] for r in closed if 'extended_literals' in r),
                unused_row_bytes=sum(r['unused_prefix'][1]-r['unused_prefix'][0]
                                     for r in closed if 'unused_prefix' in r),
                unreachable_bytes=sum(r['unreachable'][1]-r['unreachable'][0] for r in closed
                                      if 'unreachable' in r),
                unresolved=Counter(r['reason'] for r in entries if 'reason' in r))


def self_test(resources):
    """Reject damaged evidence independently of the whole-fork checksum."""
    def altered(key, pos):
        name, data = resources[key]
        changed = data[:pos] + bytes([data[pos] ^ 1]) + data[pos+1:]
        return {**resources, key: (name, changed)}

    checks = ((0, 23), (1, 3), (17, 0x2f73), (1, 0x440d), (23, 0xd1f),
              (1, 0x1391), (1, 0x1393), (1, 0x1395), (1, 0x1397), (1, 0x1399),
              (4, 0xc55), (4, 0x4283), (4, 0x428b), (4, 0x4421),
              (5, 0x11f), (7, 0x1855), (10, 0x2ffd), (18, 0x1b3), (18, 0x7cd), (18, 0xfb3),
              (1, 0x15b9), (1, 0x1631), (1, 0x176f), (1, 0x17b3),
              (6, 0x186d), (6, 0x189f), (6, 0x2715), (6, 0x2af8),
              (6, 0x3491), (6, 0x34f7), (6, 0x351b), (6, 0x3765),
              (6, 0x38d5), (6, 0x3927), (6, 0x39c7), (6, 0x3a37))
    for number, pos in checks:
        probe = altered(('CODE', number), pos)
        try:
            rows, _ = inventory(probe)
            check_evidence(probe, rows)
        except ValueError:
            continue
        raise ValueError(f'Accepted altered CODE {number} at {pos:#x}')
    # Replacing a range check or corrupting an offset must leave the owner open.
    for pos in (0x41, 0x53):
        rows, _ = inventory(altered(('CDEF', 10), pos))
        entry = next(r for r in rows if (r['kind'], r['resource'], r['start']) == ('CDEF', 10, 0))
        require(entry.get('reason') == 'unresolved switch', 'Unsafe CDEF switch accepted')
    print(f'{len(checks)+2} in-memory controls passed.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--output', type=Path, help='Write the static entry inventory to a new JSON file')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    fork = args.fork.read_bytes()
    digest = hashlib.sha256(fork).hexdigest()
    require(digest == CD_SHA256, 'Wrong CD resource fork')
    resources = mac_resources(fork)
    rows, counts = inventory(resources)
    check_evidence(resources, rows)
    totals = {kind: summary(rows, kind) for kind in ('CODE', 'CDEF')}
    # Pin this inventory separately from the fork so decoder changes are visible.
    for kind, expected in (('CODE', (806, 428, 757, 21, 177726, 3094, 80, 14, 10)),
                           ('CDEF', (27, 0, 6, 6, 3530, 22, 0, 0, 0))):
        fields = ('entries', 'loader_stubs', 'bounded', 'labels', 'bytes', 'table_bytes',
                  'literal_bytes', 'unreachable_bytes', 'unused_row_bytes')
        require(tuple(totals[kind][f] for f in fields) == expected, f'Changed {kind} coverage')
    require(counts == {'switches': 49, 'a5_calls': 2088, 'indirect_calls': 33,
                       'pixel_jumps': 5, 'pixel_targets': 966},
            'Changed 68000 dispatch coverage')
    print('Static Mac spans only. The total function count remains unknown.')
    for kind, info in totals.items():
        print(kind, json.dumps(info))
    print('Reached instructions', json.dumps(counts))
    if args.self_test:
        self_test(resources)
    if args.output:
        result = dict(fork_sha256=digest, capstone=capstone.__version__, totals=totals,
                      reached=counts, entries=rows)
        with args.output.open('x', encoding='utf-8') as stream:
            json.dump(result, stream, indent=2)
            stream.write('\n')


if __name__ == '__main__':
    main()
