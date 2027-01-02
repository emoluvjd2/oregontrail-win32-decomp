// System calls. A program calls the Mac with an instruction that starts with
// 0xa. Its handler's address comes from a table that programs can change. Our
// own handlers each have an address too, holding an instruction that starts
// with 0xf and returns to C.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <string.h>

enum { FOR_TOOLBOX = 0x800, KEEP_A0 = 0x100, RETURN_FROM_CALLER = 0x400, UNIMPLEMENTED = 0xa89f, LOAD_SEGMENT = 0xa9f0 };

static Trap *routines[2][0x400];

static uint32_t table_entry(uint16_t trap)
{
    if (trap & FOR_TOOLBOX)
        return TOOLBOX_TRAPS + 4 * (trap & 0x3ff);
    return OS_TRAPS + 4 * (trap & 0xff);
}

static uint32_t native_address(uint16_t trap)
{
    trap &= trap & FOR_TOOLBOX ? 0xbff : 0xff;
    return TRAP_CODE + trap * 16;
}

static Trap **routine_for(uint16_t trap)
{
    return trap & FOR_TOOLBOX ? &routines[1][trap & 0x3ff] : &routines[0][trap & 0xff];
}

void install_traps(const TrapEntry *entries, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        uint16_t trap = entries[i].trap;
        uint32_t address = native_address(trap);
        write16(address, 0xf000 | (trap & (trap & FOR_TOOLBOX ? 0xbff : 0xff)));
        write32(table_entry(trap), address);
        *routine_for(trap) = entries[i].routine;
    }
}

static uint16_t latest; // for messages

void call_trap(uint16_t trap)
{
    latest = trap;
    memset(mem, 0, 64);
    uint32_t handler = read32(table_entry(trap));
    if (handler == native_address(UNIMPLEMENTED))
        fail("unsupported system call %04x from %08x", trap, pc);
    bool ours = handler == native_address(trap);

    if (trap & FOR_TOOLBOX) {
        if (trap & RETURN_FROM_CALLER)
            pc = pop32();
        if (ours) {
            (*routine_for(trap))();
        } else if (trap == LOAD_SEGMENT) { // it changes the return address
            push32(pc);
            pc = handler;
        } else {
            run(handler);
        }
        return;
    }

    static const uint32_t saved[] = { A2, D2, D1, A1, A0 };
    int count = trap & KEEP_A0 ? 4 : 5; // the flag means A0 returns a result
    for (int i = 0; i < count; i++)
        push32(read32(saved[i]));
    write16(D1 + 2, trap);
    if (ours)
        (*routine_for(trap))();
    else
        run(handler);
    while (count--) {
        uint32_t value = pop32();
        write32(saved[count], value);
    }
    uint16_t result = read16(D0 + 2);
    flag_n = result >> 15;
    flag_z = !result;
}

void call_native(uint16_t instruction)
{
    pc = pop32();
    memset(mem, 0, 64);
    Trap *routine = *routine_for(instruction);
    if (!routine)
        fail("unknown instruction %04x before %08x", instruction, pc);
    routine();
}

// Older programs ask for a trap without naming its table.
static uint32_t requested_entry(void)
{
    uint16_t trap = read16(D0 + 2), call = read16(D1 + 2);
    if (call & 0x200)
        return table_entry((trap & 0x3ff) | (call & 0x400 ? FOR_TOOLBOX : 0));
    trap &= 0x1ff;
    bool system = trap <= 0x4f || trap == 0x54 || trap == 0x57;
    return table_entry(trap | (system ? 0 : FOR_TOOLBOX));
}

static void get_trap_address(void)
{
    write32(A0, read32(requested_entry()));
}
static void set_trap_address(void)
{
    write32(requested_entry(), read32(A0));
}

// Load a code segment and turn its entries in the jump table into jumps.
static void load_segment(void)
{
    static const uint32_t kept[] = { A0, A1, D0, D1, D2 };
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = read32(kept[i]);

    uint16_t segment = pop16();
    push32(0);
    push32(TAG('C', 'O', 'D', 'E'));
    push16(segment);
    call_trap(0xa9a0); // GetResource
    uint32_t code = read32(pop32());
    uint32_t entry = read32(A5) + 32 + read16(code);
    for (uint32_t count = read16(code + 2); count; count--, entry += 8) {
        uint16_t offset = read16(entry);
        write16(entry, segment);
        write16(entry + 2, 0x4ef9); // jmp
        write32(entry + 4, code + 4 + offset);
    }
    pc -= 6; // run the jump table entry again

    for (int i = 0; i < 5; i++)
        write32(kept[i], saved[i]);
}

static void unimplemented(void)
{
    fail("unsupported system call %04x from %08x", latest, pc);
}

static void exit_to_shell(void)
{
    finish(0);
}

static void system_error(void)
{
    int16_t error = (int16_t)read16(D0 + 2);
    if (error == -491) {
        MacString message = read_string(pop32());
        fail("system error: %s", from_mac(message.data, message.size));
    }
    fail("system error %d", error);
}

// ------------------------------------------------- A plain Mac II with no events

static void system_environment(void)
{
    enum { RECORD_VERSION = 2, MAC_II = 4 };
    uint32_t record = read32(A0);
    memset(range(record, 16), 0, 16);
    write16(record, RECORD_VERSION);
    write16(record + 2, MAC_II);
    write16(record + 4, read16(LM_SYS_VERSION));
    write16(record + 6, read8(0x12f));
    write32(D0, 0);
}

static void gestalt(void)
{
    uint32_t answer = 0, error = 0;
    if (read16(D1 + 2) & 0x600)
        fail("unsupported Gestalt call");
    switch (read32(D0)) {
    case TAG('s', 'y', 's', 'v'):
        answer = read16(LM_SYS_VERSION);
        break;
    case TAG('o', 's', 't', 't'):
        answer = OS_TRAPS;
        break;
    case TAG('t', 'b', 't', 't'):
        answer = TOOLBOX_TRAPS;
        break;
    case TAG('r', 'a', 'm', ' '):
        answer = MEMORY_SIZE;
        break;
    case TAG('f', 's', ' ', ' '):
        answer = 2;
        break;
    case TAG('a', 'l', 'i', 's'):
        answer = 1;
        break;
    case TAG('f', 'o', 'l', 'd'):
        answer = 1;
        break;
    case TAG('m', 'a', 'c', 'h'):
        answer = 6;
        break; // Macintosh II
    case TAG('p', 'r', 'o', 'c'):
        answer = read8(0x12f) + 1u;
        break;
    case TAG('a', 'd', 'd', 'r'):
        answer = 7;
        break;
    default:
        error = (uint32_t)-5551;
    }
    write32(A0, answer);
    write32(D0, error);
}

static void no_event(void)
{
    memset(range(read32(A0), 16), 0, 16);
    write32(D0, 0xffffffff);
}

static void seconds_to_date(void)
{
    static const uint8_t lengths[] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint32_t seconds = read32(D0), days = seconds / 86400, record = read32(A0);
    write16(record + 6, seconds / 3600 % 24);
    write16(record + 8, seconds / 60 % 60);
    write16(record + 10, seconds % 60);
    write16(record + 12, (days + 5) % 7 + 1);
    // Every fourth year is a leap year in the range of this clock.
    uint32_t year = 1904 + days / 1461 * 4, month = 0;
    for (days %= 1461;; month++) {
        if (month == 12)
            month = 0, year++;
        uint32_t length = month == 1 && year % 4 ? 28 : lengths[month];
        if (days < length)
            break;
        days -= length;
    }
    write16(record, (uint16_t)year);
    write16(record + 2, (uint16_t)(month + 1));
    write16(record + 4, (uint16_t)(days + 1));
}

// --------------------------------------------------------- Text and drawing

static void number_and_text(void)
{
    uint16_t selector = pop16();
    if (selector == 0) { // NumToString
        write_string(read32(A0), mac_string(text("%d", (int32_t)read32(D0))));
    } else if (selector == 1) { // StringToNum
        MacString s = read_string(read32(A0));
        uint32_t value = 0;
        for (int i = 0; i < s.size; i++)
            if (i || (s.data[i] != '-' && s.data[i] != '+'))
                value = value * 10 + (s.data[i] & 15);
        write32(D0, s.size && s.data[0] == '-' ? 0 - value : value);
    } else {
        // Read a decimal number from a string, starting at the given index.
        // The result is a sign, a power of ten and up to 19 or more digits.
        uint32_t valid = pop32(), decimal = pop32(), index_at = pop32(), string = pop32();
        uint32_t start = read16(index_at), p = string + start, end;
        if (selector != 2 && selector != 4)
            fail("unsupported number conversion %d", selector);
        if (selector == 2)
            end = string + 1 + read8(string);
        else
            for (end = p; read8(end);)
                end++;
#define NEXT  (p < end ? read8(p) : 0)
#define DIGIT (NEXT >= '0' && NEXT <= '9')

        while (NEXT == ' ' || NEXT == '\t')
            p++;
        bool negative = NEXT == '-';
        if (NEXT == '-' || NEXT == '+')
            p++;
        MacString digits = { 0 };
        int exponent = 0;
        bool any = false, fraction = false;
        uint32_t used = string + start;
        for (;; p++) {
            if (NEXT == '.' && !fraction) {
                fraction = any = true;
            } else if (DIGIT) {
                any = true;
                if (digits.size < 255)
                    digits.data[digits.size++] = NEXT;
                else
                    exponent++;
                if (fraction)
                    exponent--;
            } else {
                break;
            }
            used = p + 1;
        }
        if (any && (NEXT == 'e' || NEXT == 'E')) {
            p++;
            bool down = NEXT == '-';
            if (NEXT == '-' || NEXT == '+')
                p++;
            int power = 0;
            for (; DIGIT; p++, used = p)
                power = power * 10 + NEXT - '0';
            exponent += down ? -power : power;
        }
        int first = 0;
        while (digits.size - first >= 2 && digits.data[first] == '0')
            first++;
        while (digits.size - first >= 2 && digits.data[digits.size - 1] == '0')
            digits.size--, exponent++;
        memmove(digits.data, digits.data + first, digits.size - (size_t)first);
        digits.size -= first;
        if (digits.size == 1 && digits.data[0] == '0')
            exponent = 0;
        if (!digits.size)
            digits = mac_string("N0011"); // not a number
        write16(decimal, (uint16_t)(negative << 8));
        write16(decimal + 2, (uint16_t)exponent);
        write_string(decimal + 4, digits);
        write8(valid, used == end || p >= end);
        write16(index_at, (uint16_t)(used - string));
#undef NEXT
#undef DIGIT
    }
}

// Dates and times, as the American system writes them. Tools use these in
// their messages.
static void international(void)
{
    static const char *const days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    enum { SHORT_DATE, LONG_DATE, ABBREVIATED_DATE };
    uint16_t selector = pop16();
    if (selector == 14 || selector == 16)
        drop(4); // another language's names
    else if (selector != 0 && selector != 2)
        fail("unsupported international call %u", selector);
    uint32_t string = pop32();
    uint8_t form = pop8();
    uint32_t seconds = pop32(), stack = read32(SP), record = push_zeros(16);
    write32(A0, record);
    write32(D0, seconds);
    seconds_to_date();
    int year = read16(record), month = read16(record + 2), day = read16(record + 4), hour = read16(record + 6);
    int letters = form == ABBREVIATED_DATE ? 3 : 9;
    char *out;
    if (selector == 2 || selector == 16)
        out = text(form ? "%d:%02d:%02d %cM" : "%d:%02d%.0d %cM", hour % 12 ? hour % 12 : 12, read16(record + 8), form ? read16(record + 10) : 0, hour < 12 ? 'A' : 'P');
    else if (form == SHORT_DATE)
        out = text("%d/%d/%d", month, day, year % 100);
    else
        out = text("%.*s, %.*s %d, %d", letters, days[read16(record + 12) - 1], letters, months[month - 1], day, year);
    write32(SP, stack);
    write_string(string, mac_string(out));
}

static void bit_test(void)
{
    uint32_t bit = pop32(), address = pop32() + bit / 8;
    result16(read8(address) & 0x80 >> bit % 8 ? 0x100 : 0);
}

static void high_word(void)
{
    uint32_t value = pop32();
    result16(value >> 16);
}
static void low_word(void)
{
    uint32_t value = pop32();
    result16((uint16_t)value);
}

static void start_drawing(void)
{
    uint32_t globals = pop32();
    write32(read32(A5), globals);
    write32(globals, SCREEN_PORT);
}

static void set_port(void)
{
    uint32_t port = pop32();
    write32(read32(read32(A5)), port);
}
static void get_port(void)
{
    uint32_t to = pop32();
    write32(to, read32(read32(read32(A5))));
}

static void set_rectangle(void)
{
    uint32_t bottom_right = pop32(), top_left = pop32(), rectangle = pop32();
    write32(rectangle, top_left);
    write32(rectangle + 4, bottom_right);
}

static void offset_rectangle(void)
{
    uint16_t down = pop16(), across = pop16();
    uint32_t rectangle = pop32();
    for (uint32_t i = 0; i < 8; i += 4) {
        write16(rectangle + i, read16(rectangle + i) + down);
        write16(rectangle + i + 2, read16(rectangle + i + 2) + across);
    }
}

static void font_number(void)
{
    uint32_t number = pop32();
    drop(4);
    write16(number, 0);
}

static void tick_count(void)
{
    result32(read32(LM_TICKS));
}

void do_nothing(void)
{
}
static void clear_d0(void)
{
    write32(D0, 0);
}
static void drop2(void)
{
    drop(2);
}
void drop4(void)
{
    drop(4);
}
static void drop6(void)
{
    drop(6);
}
void drop8(void)
{
    drop(8);
}
static void return_zero(void)
{
    result32(0);
}
static void drop2_return_zero(void)
{
    drop(2);
    result32(0);
}

// ------------------------------------------------------------ All the calls

void install_standard_traps(void)
{
    static const TrapEntry entries[] = {
        { 0xa030,           no_event },
        { 0xa031,           no_event },
        { 0xa046,   get_trap_address },
        { 0xa047,   set_trap_address },
        { 0xa055,         do_nothing },
        { 0xa058,           clear_d0 },
        { 0xa059,           clear_d0 },
        { 0xa05a,           clear_d0 },
        { 0xa090, system_environment },
        { 0xa0ad,            gestalt },
        { 0xa834,              drop2 }, // SetFScaleDisable
        { 0xa850,         do_nothing }, // InitCursor
        { 0xa851,              drop4 }, // SetCursor
        { 0xa852,         do_nothing }, // HideCursor
        { 0xa853,         do_nothing }, // ShowCursor
        { 0xa856,         do_nothing }, // ObscureCursor
        { 0xa85d,           bit_test },
        { 0xa86a,          high_word },
        { 0xa86b,           low_word },
        { 0xa86e,      start_drawing },
        { 0xa873,           set_port },
        { 0xa874,           get_port },
        { 0xa8a7,      set_rectangle },
        { 0xa8a8,   offset_rectangle },
        { 0xa8d8,        return_zero }, // NewRgn
        { 0xa8fe,         do_nothing }, // InitFonts
        { 0xa900,        font_number },
        { 0xa912,         do_nothing }, // InitWindows
        { 0xa924,        return_zero }, // FrontWindow
        { 0xa930,         do_nothing }, // InitMenus
        { 0xa937,         do_nothing }, // DrawMenuBar
        { 0xa938,              drop2 }, // HiliteMenu
        { 0xa939,              drop6 }, // EnableItem
        { 0xa93a,              drop6 }, // DisableItem
        { 0xa93c,              drop4 }, // SetMenuBar
        { 0xa949,  drop2_return_zero }, // GetMenuHandle
        { 0xa94d,              drop8 }, // AppendResMenu
        { 0xa975,         tick_count },
        { 0xa979,              drop2 }, // CouldDialog
        { 0xa97a,              drop2 }, // FreeDialog
        { 0xa97b,         do_nothing }, // InitDialogs
        { 0xa989,              drop2 }, // CouldAlert
        { 0xa9b4,         do_nothing }, // SystemTask
        { 0xa9c0,  drop2_return_zero }, // GetNewMBar
        { 0xa9c6,    seconds_to_date },
        { 0xa9c8,              drop2 },
        { 0xa9c9,       system_error },
        { 0xa9cc,         do_nothing }, // TEInit
        { 0xa9e5,              drop2 }, // InitPack
        { 0xa9e6,         do_nothing }, // InitAllPacks
        { 0xa9ed,      international },
        { 0xa9ee,    number_and_text },
        { 0xa9f0,       load_segment },
        { 0xa9f1,              drop4 },
        { 0xa9f4,      exit_to_shell },
    };
    // Programs can ask whether a call exists before using it. These exist
    // on the Mac described here, but none of the build's tools needs them.
    // clang-format off
    static const uint16_t also_present[] = {
        0xa009, 0xa00b, 0xa010, 0xa01c, 0xa039, 0xa03a, 0xa051, 0xa052, 0xa093,
        0xa855, 0xa858, 0xa859, 0xa85a, 0xa85b, 0xa85c, 0xa85e, 0xa85f,
        0xa86f, 0xa88d, 0xa88f, 0xa8a9, 0xa8ff, 0xa915, 0xa916, 0xa91a, 0xa91b,
        0xa91f, 0xa920, 0xa921, 0xa922, 0xa923, 0xa978, 0xa97e, 0xa97f, 0xa981, 0xa982,
        0xa983, 0xa98a, 0xa98b, 0xa98d, 0xa98e, 0xa98f, 0xa990, 0xa991, 0xa9ac, 0xa9bd,
        0xa9fa, 0xa9fb, 0xaa4b,
    };
    // clang-format on
    TrapEntry entry = { UNIMPLEMENTED, unimplemented };
    install_traps(&entry, 1);
    for (int i = 0; i < 0x100; i++)
        write32(OS_TRAPS + 4 * i, native_address(UNIMPLEMENTED));
    for (int i = 0; i < 0x400; i++)
        write32(TOOLBOX_TRAPS + 4 * i, native_address(UNIMPLEMENTED));
    for (size_t i = 0; i < sizeof also_present / sizeof *also_present; i++) {
        entry.trap = also_present[i];
        install_traps(&entry, 1);
    }
    install_traps(entries, sizeof entries / sizeof *entries);
}
