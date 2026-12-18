"""Exercise the diskette grow-zone callback's successful retry in Unicorn.

Execute the linked callback, including its inline storage and retrieval
of A5. Simulate only the OS services and the alert, without a Mac desktop.
"""
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_scopes import word, require
import mac10_layout


MAIN, DONE, CALLER_A5, RESERVE, STACK = 0x10000, 0x19000, 0x21100, 0x2b000, 0x40000
CURRENT_A5, GROW_HANDLE = 0x904, 0x328  # Mac OS low-memory globals
LOCK, DISPOSE, UNLOCK = 0xa029, 0xa023, 0xa02a


def run(main, app_a5, handle, layout=mac10_layout):
    cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
    cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
    cpu.mem_map(0, 0x50000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
    cpu.mem_write(MAIN, main)
    cpu.mem_protect(MAIN, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)

    def read(address):
        return struct.unpack('>I', cpu.mem_read(address, 4))[0]

    def write(address, value):
        cpu.mem_write(address, struct.pack('>I', value))

    write(CURRENT_A5, app_a5)
    write(GROW_HANDLE, handle)
    reserve = app_a5 + layout.GLOBALS['memoryReserve'][0]
    write(reserve, RESERVE)
    cpu.reg_write(reg.UC_M68K_REG_A5, CALLER_A5)
    cpu.reg_write(reg.UC_M68K_REG_D6, 0x12345678)
    cpu.reg_write(reg.UC_M68K_REG_D7, 0x76543210)
    cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
    write(STACK, DONE)
    write(STACK + 4, 512)
    calls = []

    def memory_manager(cpu, number, user):
        pc = cpu.reg_read(reg.UC_M68K_REG_PC)
        op = word(cpu.mem_read(pc, 2), 0)
        require(op in (LOCK, DISPOSE, UNLOCK), f'Unexpected memory trap at {pc:#x}')
        calls.append((op, cpu.reg_read(reg.UC_M68K_REG_A0)))
        cpu.reg_write(reg.UC_M68K_REG_PC, pc + 2)

    cpu.hook_add(unicorn.UC_HOOK_INTR, memory_manager)
    start = MAIN + layout.FUNCTIONS['RELEASERESERVE'][1]
    compact = MAIN + layout.IMPORTS['COMPACTMEM'][1]
    string = MAIN + layout.IMPORTS['GETINDSTRING'][1]
    alert = MAIN + layout.FUNCTIONS['CautionMessage'][1]
    targets = [compact, string, alert, DONE]
    cpu.ctl_exits_enabled(True)
    cpu.ctl_set_exits(targets)
    for target in targets:
        cpu.emu_start(start, DONE, count=100)
        require(cpu.reg_read(reg.UC_M68K_REG_PC) == target, 'Unexpected grow-zone call order')
        sp = cpu.reg_read(reg.UC_M68K_REG_A7)
        if target == DONE:
            break
        start = read(sp)
        if target == compact:
            require(read(sp+4) == 512 and read(reserve) == 0, 'Reserve was not released')
            write(sp+8, 512)  # A large enough block is now available.
            sp += 8
        elif target == string:
            require(struct.unpack('>HH', cpu.mem_read(sp+4, 4)) == (1, 1001),
                    'Unexpected reserve alert string')
            message = read(sp+8)
            sp += 12
        else:
            require(read(sp+4) == message, 'Alert did not receive the loaded string')
            sp += 4  # CautionMessage uses C linkage. Its caller pops the argument.
        cpu.reg_write(reg.UC_M68K_REG_A7, sp)
    expected = [(DISPOSE, RESERVE)]
    if handle:
        expected = [(LOCK, handle), *expected, (UNLOCK, handle)]
    require(calls == expected and sp == STACK+8 and read(sp) == 1, 'Incorrect reserve return')
    # The game's SetA5 writes the current A5 over the saved D6. Preserve
    # that defect here, even though the caller's original A5 is restored.
    require(cpu.reg_read(reg.UC_M68K_REG_A5) == CALLER_A5
            and cpu.reg_read(reg.UC_M68K_REG_D6) == app_a5
            and cpu.reg_read(reg.UC_M68K_REG_D7) == 0x76543210, 'Unexpected grow-zone registers')


def check(main, layout=mac10_layout):
    run(main, 0x29000, 0, layout)
    run(main, 0x29100, 0x29900, layout)
    print('ReleaseReserve returned 1 and restored A5 with and without a saved handle. D6 held app A5.')
