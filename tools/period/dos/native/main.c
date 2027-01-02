// Run one DOS program: dos TOOL [argument ...]
//
// The tool sees the current folder as drive C. Its output goes to standard
// output and its exit code becomes the exit code here.
#include "pc.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

bool tracing;

void trace(const char *format, ...)
{
    if (!tracing)
        return;
    va_list list;
    va_start(list, format);
    vfprintf(stderr, format, list);
    va_end(list);
}

_Noreturn void fail(const char *format, ...)
{
    va_list list;
    va_start(list, format);
    fprintf(stderr, "dos: ");
    vfprintf(stderr, format, list);
    fprintf(stderr, " (at %04x:%04x%s)\n", cpu.s[CS].selector, cpu.ip, cpu.protected ? ", protected mode" : "");
    va_end(list);
    fflush(stderr);
    ExitProcess(255);
}

// ---------------------------------------------------------------- Interrupts

void interrupt(int number)
{
    if (cpu.protected) {
        dpmi_interrupt(number);
        return;
    }
    uint16_t offset = peek16((uint32_t)number * 4), segment = peek16((uint32_t)number * 4 + 2);
    push16((uint16_t)cpu.flags);
    push16(cpu.s[CS].selector);
    push16((uint16_t)cpu.ip);
    set_flag(INTERRUPTS | TRAP, false);
    load_segment(CS, segment);
    cpu.ip = offset;
}

void exception(int number, uint16_t error, uint32_t ip)
{
    cpu.ip = ip;
    if (cpu.protected && dpmi_exception(number, error, ip))
        return;
    if (number == DIVIDE_ERROR) {
        interrupt(0);
        return;
    }
    trace("ax %04x bx %04x cx %04x dx %04x si %04x di %04x bp %04x sp %04x\n", REG(AX), REG(BX), REG(CX), REG(DX), REG(SI), REG(DI), REG(BP), REG(SP));
    for (int i = 0; i < 6; i++)
        trace("%.2s %04x base %06x limit %04x%s\n", &"escsssdsfsgs"[i * 2], cpu.s[i].selector, cpu.s[i].base, cpu.s[i].limit,
            cpu.s[i].usable ? cpu.s[i].writable ? "" : " read only" : " empty");
    fail("processor fault %d, error %04x, code %02x %02x %02x %02x", number, error, peek8(cpu.s[CS].base + ip), peek8(cpu.s[CS].base + ip + 1), peek8(cpu.s[CS].base + ip + 2),
        peek8(cpu.s[CS].base + ip + 3));
}

void host_call(int kind, int number)
{
    if (kind == REAL_SERVICE)
        real_service(number);
    else if (kind == HOST_SERVICE)
        dpmi_call(number);
    else
        dpmi_service(number + (kind == EXCEPTION_SERVICE ? 256 : 0));
}

// ---------------------------------------------------------------------- BIOS

static void video(void)
{
    switch (HIGH(AX)) {
    case 0x03:
        REG(CX) = 0x0607;
        REG(DX) = 0;
        break;
    case 0x08:
        REG(AX) = 0x0720;
        break;
    case 0x0f:
        REG(AX) = 0x5003;
        HIGH(BX) = 0;
        break;
    case 0x11:
        if (LOW(AX) == 0x30)
            REG(CX) = 16, LOW(DX) = 24;
        break;
    case 0x12:
        if (LOW(BX) == 0x10)
            REG(BX) = 3, REG(CX) = 9;
        break;
    case 0x1a:
        LOW(AX) = 0x1a;
        REG(BX) = 8;
        break; // VGA with a color monitor
    }
}

// The editor keeps the mouse driver's state on its heap. Its compiler can read
// heap memory before setting it, so the size of that state affects the code it
// generates. These are the values that DOSBox-X reports.
static void mouse(void)
{
    switch (REG(AX)) {
    case 0x00:
    case 0x21:
        REG(AX) = 0xffff, REG(BX) = 3;
        break; // present, three buttons
    case 0x03:
        REG(BX) = 0, REG(CX) = 320, REG(DX) = 96;
        break;
    case 0x15:
        REG(BX) = 0x228;
        break;
    case 0x24:
        REG(BX) = 0x805, REG(CX) = 0x400;
        break;
    }
}

static uint32_t clock_ticks(void)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    uint64_t milliseconds = ((t.wHour * 60u + t.wMinute) * 60u + t.wSecond) * 1000u + t.wMilliseconds;
    return (uint32_t)(milliseconds * 1573040 / 86400000);
}

void real_service(int number)
{
    if (number != 0x21)
        trace("int %02x ax %04x bx %04x\n", number, REG(AX), REG(BX));
    switch (number) {
    case 0x00:
        fail("division by zero");
    case 0x10:
        video();
        break;
    case 0x11:
        REG(AX) = 0x0020;
        break; // color text, no diskettes and no coprocessor
    case 0x12:
        REG(AX) = 640;
        break;
    case 0x15:
        if (HIGH(AX) == 0x88)
            REG(AX) = 0;
        else
            HIGH(AX) = 0x86, result_flag(CARRY, true);
        break;
    case 0x16:
        if (HIGH(AX) & 1)
            result_flag(ZERO, true);
        else if ((HIGH(AX) & 15) == 2)
            REG(AX) = 0;
        else
            fail("the program is waiting for a key");
        break;
    case 0x1a: {
        uint32_t ticks = clock_ticks();
        if (!HIGH(AX))
            LOW(AX) = 0, REG(DX) = (uint16_t)ticks, REG(CX) = (uint16_t)(ticks >> 16);
        else
            result_flag(CARRY, true);
        break;
    }
    case 0x20:
        REG(AX) = 0x4c00;
        dos();
        break;
    case 0x21:
        dos();
        break;
    case 0x29: {
        char c = (char)LOW(AX);
        fwrite(&c, 1, 1, stdout);
        break;
    }
    case 0x2f:
        if (REG(AX) == 0x1687)
            dpmi_detect();
        else if (REG(AX) == 0x4300)
            LOW(AX) = 0; // no extended memory driver
        break;
    case 0x33:
        mouse();
        break;
    }
}

static void stub(uint16_t offset, int kind, int number, uint8_t end)
{
    uint32_t place = real(ROM, offset);
    poke8(place, 0xfe);
    poke8(place + 1, (uint8_t)(0x38 + kind));
    poke8(place + 2, (uint8_t)number);
    poke8(place + 3, end);
}

static void start_bios(void)
{
    enum { IRET = 0xcf, RETF = 0xcb };
    for (int i = 0; i < 256; i++) {
        stub((uint16_t)(i * 8), REAL_SERVICE, i, IRET);
        stub((uint16_t)(PROTECTED_STUBS + i * 8), PROTECTED_SERVICE, i, IRET);
        poke16((uint32_t)i * 4, (uint16_t)(i * 8));
        poke16((uint32_t)i * 4 + 2, ROM);
    }
    for (int i = 0; i < 32; i++) {
        stub((uint16_t)(PROTECTED_STUBS + (256 + i) * 8), EXCEPTION_SERVICE, i, RETF);
        stub(host_stub(i), HOST_SERVICE, i, RETF);
    }
    poke32(0x67 * 4, 0);
    poke16(BIOS_DATA + 0x10, 0x0020);
    poke16(BIOS_DATA + 0x13, 640);
    poke8(BIOS_DATA + 0x49, 3);
    poke16(BIOS_DATA + 0x4a, 80);
    poke16(BIOS_DATA + 0x4c, 4096);
    poke16(BIOS_DATA + 0x63, 0x3d4);
    poke32(BIOS_DATA + 0x6c, clock_ticks());
    poke8(BIOS_DATA + 0x84, 24);
    poke16(BIOS_DATA + 0x85, 16);
    poke16(BIOS_DATA + 0x1a, 0x1e);
    poke16(BIOS_DATA + 0x1c, 0x1e);
    poke16(BIOS_DATA + 0x80, 0x1e);
    poke16(BIOS_DATA + 0x82, 0x3e);
    poke8(real(ROM, 0xfffe), 0xfc);
    poke8(real(HOST_AREA, 1), 0xf8); // the media type of a fixed disk
    for (uint32_t i = 0; i < 80 * 25; i++)
        poke16(0xb8000 + i * 2, 0x0720);
}

int main(int count, char **arguments)
{
    if (count < 2) {
        fprintf(stderr, "usage: dos tool [argument ...]\n");
        return 2;
    }
    tracing = getenv("DOS_TRACE") != 0;
    _setmode(_fileno(stdout), _O_BINARY);
    memory = VirtualAlloc(0, MEMORY_SIZE + 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!memory)
        fail("not enough memory");
    start_bios();
    start_program(count - 1, arguments + 1);
    run();
    return 0;
}
