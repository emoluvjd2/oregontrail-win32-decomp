"""Trace the legend list's replaceable definition using linked Management code."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require


def exercise(code, definition, slots, custom, scroll, flags):
    """Run both C entry points and the Pascal List Manager callback."""
    base, done, a5, stack = 0x10000, 0x11f00, 0x18000, 0x2e000
    dialog, handle, cells, resource, entry, rect = (0x21000, 0x22000, 0x22100,
                                                   0x23000, 0x24000, 0x25000)
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
    cpu.mem_map(base, 0x20000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.mem_write(base, code)
    cpu.mem_protect(base, 0x2000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
    cpu.mem_protect(a5, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)

    def put(addr, fmt, *values):
        cpu.mem_write(addr, struct.pack('>' + fmt, *values))

    def read(addr, fmt):
        return struct.unpack('>' + fmt, cpu.mem_read(addr, struct.calcsize('>' + fmt)))

    def trap(offset, number, fmt):
        """Stop at a Toolbox call and pop the Pascal arguments."""
        pc = base + offset
        step(pc)
        require(read(pc, 'H') == (number,), f'Wrong Toolbox call at {offset:04x}')
        sp = cpu.reg_read(reg.UC_M68K_REG_A7)
        args = read(sp, fmt)
        cpu.reg_write(reg.UC_M68K_REG_A7, sp + struct.calcsize('>' + fmt))
        cpu.reg_write(reg.UC_M68K_REG_PC, pc + 2)
        return args

    def step(end):
        cpu.emu_start(cpu.reg_read(reg.UC_M68K_REG_PC), end, count=500)
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == end, 'Unexpected transfer')
        require(cpu.reg_read(reg.UC_M68K_REG_A5) == a5, 'Changed application globals')

    def result(value):
        put(cpu.reg_read(reg.UC_M68K_REG_A7), 'I', value)

    def start(pc, fmt, *values):
        put(stack, 'I' + fmt, done, *values)
        cpu.reg_write(reg.UC_M68K_REG_A6, stack + 0x200)
        cpu.reg_write(reg.UC_M68K_REG_A7, stack)
        cpu.reg_write(reg.UC_M68K_REG_PC, pc)

    def finish(pop=0):
        step(done)
        require(cpu.reg_read(reg.UC_M68K_REG_A7) == stack + 4 + pop, 'Wrong stack cleanup')
        require(cpu.reg_read(reg.UC_M68K_REG_A6) == stack + 0x200, 'Changed frame pointer')

    bounds = (10, 20, 110, 220)
    item = 4
    kind = 64
    draw = a5 + slots[16, 0x0a3c] if custom else 0
    active = a5 - 0x1ff8
    guard = bytes(range(16))
    put(handle, 'I', cells)
    put(resource, 'I', entry)
    put(rect, '4h', *bounds)
    cpu.mem_write(entry - 16, guard + definition + guard)
    cpu.reg_write(reg.UC_M68K_REG_A5, a5)

    def check_definition(target):
        expected = guard + definition[:2] + struct.pack('>I', target) + guard
        require(cpu.mem_read(entry-16, len(expected)) == expected, 'Wrong list definition write')

    def get_item(pc):
        r, h, k, i, win = trap(pc, 0xa98d, 'IIIHI')
        require((i, win) == (item, dialog), 'Wrong GetDItem')
        put(r, '4h', *bounds)
        put(h, 'I', 0)
        put(k, 'H', kind)

    def set_item(pc, proc):
        r, p, k, i, win = trap(pc, 0xa98e, 'IIHHI')
        require((p, k, i, win) == (proc, kind, item, dialog)
                and read(r, '4h') == bounds, 'Wrong SetDItem')

    from_caller = custom and not scroll and not flags
    # ManageLegends passes the address of the LegendCell jump-table slot.
    if from_caller:
        # Start after dialog creation in ManageLegends. Let its own code
        # supply the parameters and resolve the local call to the installer.
        start(base + 0x0660, '')
        cpu.reg_write(reg.UC_M68K_REG_A6, stack + 0xc00)
        cpu.reg_write(reg.UC_M68K_REG_D0, dialog)
        step(base + 0x0e62)
        require(read(stack-24, '6I') == (base+0x067a, dialog, item, 0, 0, draw),
                'Wrong arguments from ManageLegends')
    else:
        start(base + 0x0e62, '5I', dialog, item, scroll, flags, draw)
    get_item(0x0e8a)
    dy, dx, view = trap(0x0ea2, 0xa8a9, 'hhI')
    require((dx, dy) == (1, 1) and read(view, '4h') == bounds, 'Wrong InsetRect')
    put(view, '4h', 11, 21, 109, 219)
    bottom, right, top, left, box = trap(0x0ebe, 0xa8a7, '4hI')
    require((left, top, right, bottom) == (0, 0, 1, 0), 'Wrong initial cell bounds')
    put(box, '4h', top, left, bottom, right)
    y, x, where = trap(0x0eca, 0xa880, 'hhI')
    require(x == y == 0, 'Wrong initial cell size')
    put(where, 'hh', y, x)
    if custom:
        require(trap(0x0edc, 0xa9a0, 'H4s') == (1, b'LDEF'), 'Wrong list resource')
        result(resource)
    selector, v, h, grow, show, win, use, size, area, pane = trap(
        0x0f34, 0xa9e7, 'HBxBxBxBxIHIII')
    require((selector, v, h, grow, show, win, use, size, area, pane)
            == (0x44, scroll, 0, 0, 1, dialog, custom, 0, box, view)
            and read(view, '4h') == (11, 21, 109, 219 - 15*scroll), 'Wrong LNew')
    check_definition(draw)
    require(read(active, 'I') == (resource if custom else 0,), 'Wrong active LDEF')
    result(handle)
    require(trap(0x0f66, 0xa9e7, 'HIIBx') == (0x5c, handle, 0, 1), 'Wrong LSetSelect')
    set_item(0x0f78, a5 + slots[16, 0x0b9e])
    require(trap(0x0f7e, 0xa918, 'II') == (handle, dialog), 'Wrong window reference')
    if from_caller:
        step(base + 0x067a)
        require(cpu.reg_read(reg.UC_M68K_REG_A7) == stack-20
                and cpu.reg_read(reg.UC_M68K_REG_A6) == stack+0xc00, 'Wrong caller frame')
    else:
        finish()
    require(cpu.reg_read(reg.UC_M68K_REG_D0) == handle and read(cells+0x24, 'B') == (flags,)
            and read(cells+0x3c, 'I') == (item,), 'Wrong list result')

    if custom:
        # The loader would route the slot to CODE 16. Stop at that exact
        # address and resume at the corresponding linked Pascal entry.
        cpu.mem_protect(entry, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        for message in (2, 3):
            start(entry, 'IHHIIBxH', handle, 0, 0, 0, rect, 0, message)
            step(draw)
            require(cpu.reg_read(reg.UC_M68K_REG_A7) == stack, 'Extra frame in list dispatch')
            cpu.reg_write(reg.UC_M68K_REG_PC, base + 0x0a3c)
            if message == 2:
                r, = trap(0x0b8c, 0xa8a4, 'I')
                require(read(r, '4h') == bounds, 'Wrong highlighted rectangle')
            finish(20)
        cpu.mem_protect(entry, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)

    start(base + 0x0f94, 'I', dialog)
    require(trap(0x0fa4, 0xa917, 'I') == (dialog,), 'Wrong GetWRefCon')
    result(handle)
    get_item(0x0fbc)
    set_item(0x0fd2, 0)
    require(trap(0x0fda, 0xa9e7, 'HI') == (0x28, handle), 'Wrong LDispose')
    require(trap(0x0fe2, 0xa918, 'II') == (0, dialog), 'Window still references the list')
    if custom:
        require(trap(0x0ffa, 0xa9a3, 'I') == (resource,), 'Wrong ReleaseResource')
        check_definition(0)
    finish()
    require(read(active, 'I') == (0,), 'Stale list definition')
    check_definition(0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True, help='Mac build with the code directory')
    parser.add_argument('--definition', type=Path, help='Also test a rebuilt LDEF 1 resource')
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    args = parser.parse_args()
    raw = args.fork.read_bytes()
    require(sha256(raw).hexdigest() == CD_SHA256, 'Wrong Macintosh application fork')
    media = mac_resources(raw)
    folder = args.build/'code'
    table = (folder/'CODE-00.bin').read_bytes()
    code = (folder/'CODE-16.bin').read_bytes()
    require(table == media['CODE', 0][1] and code == media['CODE', 16][1],
            'Management or the jump table differs from the disc')
    loaded = {**media, ('CODE', 0): (None, table), ('CODE', 16): ('Management', code)}
    slots = {target: slot for slot, target in jump_table(loaded).items()}
    original = media['LDEF', 1][1]
    require(len(original) == 6 and original[2:] == bytes(4), 'Expected an unset list callback')
    definitions = {'disc': original}
    if args.definition:
        candidate = args.definition.read_bytes()
        require(candidate == original, 'Incorrect list definition resource')
        definitions['rebuilt'] = candidate
    for source, definition in definitions.items():
        for custom in (0, 1):
            for scroll in (0, 1):
                for flags in (0, 0x80, 0xff):
                    exercise(code, definition, slots, custom, scroll, flags)
        print(f'12 list lifecycles passed with linked Management and the {source} LDEF.')
    if args.self_test:
        # Change only the offsets of the chosen callback, the install
        # write, the draw procedure and the clearing write, respectively.
        for offset in (0x0667, 0x0f01, 0x0f73, 0x0ff5):
            changed = bytearray(code)
            changed[offset] ^= 2
            try:
                exercise(bytes(changed), original, slots, 1, 0, 0)
            except ValueError:
                continue
            raise ValueError(f'Accepted changed Management code at {offset:04x}')
        print('Four altered caller and callback references rejected.')


if __name__ == '__main__':
    main()
