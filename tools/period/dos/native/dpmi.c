// The DOS Protected Mode Interface, version 0.9, for 16-bit programs. Borland's
// loader looks for this service before it tries to start its own.
#include "pc.h"
#include <string.h>

Client client;

enum { DESCRIPTORS = 8192, HOST_CODE = 1, FIRST_FREE = 16 };
static uint8_t table[DESCRIPTORS][8];
static bool used[DESCRIPTORS];

typedef struct {
    uint32_t base, size;
} Block;
enum { BLOCKS = 4096 };
static Block blocks[BLOCKS];
static int block_count;

typedef struct {
    uint16_t selector, offset, area, area_offset;
    bool used;
} Callback;
static Callback callbacks[16];

static uint16_t host_stack = HOST_STACK_TOP; // real-mode stack, shared by nested calls
static uint16_t exception_stack;             // selector
static uint16_t exception_top = 0xfffe;
static uint16_t dos_blocks[DESCRIPTORS]; // segment of a DOS block, by descriptor

// --------------------------------------------------------------- Descriptors

static uint16_t selector_of(int i)
{
    return (uint16_t)(i * 8 + 7);
}
static uint32_t base_of(int i)
{
    return table[i][2] | table[i][3] << 8 | table[i][4] << 16 | (uint32_t)table[i][7] << 24;
}

static void set_base(int i, uint32_t base)
{
    table[i][2] = (uint8_t)base, table[i][3] = (uint8_t)(base >> 8);
    table[i][4] = (uint8_t)(base >> 16), table[i][7] = (uint8_t)(base >> 24);
}

static void set_limit(int i, uint32_t limit)
{
    bool pages = limit > 0xfffff;
    if (pages)
        limit >>= 12;
    table[i][0] = (uint8_t)limit, table[i][1] = (uint8_t)(limit >> 8);
    table[i][6] = (uint8_t)((table[i][6] & 0x70) | (pages ? 0x80 : 0) | (limit >> 16 & 15));
}

bool descriptor(uint16_t selector, Segment *s, uint8_t *rights)
{
    int i = selector >> 3;
    if ((selector & ~3) == 0x40) { // by tradition, the BIOS data; Borland's editor uses it
        *s = (Segment) { selector, true, true, false, false, BIOS_DATA, 0x2ff };
        *rights = 0xf2;
        return true;
    }
    if (!(selector & 4) || !used[i])
        return false;
    const uint8_t *d = table[i];
    uint32_t limit = d[0] | d[1] << 8 | (d[6] & 15) << 16;
    if (d[6] & 0x80)
        limit = limit << 12 | 0xfff;
    bool code = d[5] & 8;
    *rights = d[5];
    *s = (Segment) { selector, true, !code && d[5] & 2, !code && d[5] & 4, d[6] & 0x40, base_of(i), limit };
    return true;
}

static int allocate_descriptors(int count)
{
    for (int i = FIRST_FREE; i + count <= DESCRIPTORS; i++) {
        int n = 0;
        while (n < count && !used[i + n])
            n++;
        if (n < count) {
            i += n;
            continue;
        }
        for (n = 0; n < count; n++) {
            used[i + n] = true;
            memset(table[i + n], 0, 8);
            table[i + n][5] = 0xf2; // present data for the outer ring
        }
        return i;
    }
    return 0;
}

static uint16_t describe(uint32_t base, uint32_t limit, uint8_t rights)
{
    int i = allocate_descriptors(1);
    if (!i)
        fail("no free descriptors");
    set_base(i, base);
    set_limit(i, limit);
    table[i][5] = rights;
    return selector_of(i);
}

// A changed descriptor takes effect in the registers that already use it.
static void refresh(int i)
{
    for (int r = 0; r < 6; r++) {
        Segment s;
        uint8_t rights;
        if (!(cpu.s[r].selector & 0xfffc) || cpu.s[r].selector >> 3 != i)
            continue;
        if (descriptor(cpu.s[r].selector, &s, &rights))
            cpu.s[r] = s;
        else
            cpu.s[r] = (Segment) { 0 };
    }
}

static int checked(uint16_t selector)
{
    int i = selector >> 3;
    return selector & 4 && i >= FIRST_FREE && used[i] ? i : 0;
}

// ------------------------------------------------------------- Switching mode

static void go_real(void)
{
    cpu.protected = false;
    for (int i = 0; i < 6; i++)
        load_segment(i, 0);
}

static void set_real(int which, uint16_t value)
{
    load_segment(which, value);
}

// Run real-mode code with the registers already set, on the host's own stack
// unless the caller supplies one.
static void run_real(uint16_t segment, uint16_t offset, bool interrupt_frame, bool own_stack, int words, uint32_t from)
{
    uint16_t saved = host_stack;
    if (!own_stack) {
        set_real(SS, HOST_AREA);
        REG(SP) = host_stack;
        if (host_stack < 0x400)
            fail("the host stack is full");
    }
    for (int i = words - 1; i >= 0; i--)
        push16(peek16(from + (uint32_t)i * 2));
    if (interrupt_frame)
        push16((uint16_t)cpu.flags);
    push16(ROM);
    push16(host_stub(RETURN_TO_HOST));
    set_flag(INTERRUPTS | TRAP, false);
    set_real(CS, segment);
    cpu.ip = offset;
    if (!own_stack)
        host_stack = (uint16_t)(REG(SP) - 0x200);
    run();
    host_stack = saved;
}

// An interrupt that the program does not handle goes to real mode.
static void reflect(int number)
{
    Processor saved = cpu;
    go_real();
    run_real(peek16((uint32_t)number * 4 + 2), peek16((uint32_t)number * 4), true, false, 0, 0);
    uint32_t flags = cpu.flags;
    for (int i = 0; i < 8; i++)
        if (i != SP)
            saved.r[i] = cpu.r[i];
    saved.flags = (saved.flags & ~ARITHMETIC) | (flags & ARITHMETIC);
    cpu = saved;
}

void dpmi_detect(void)
{
    REG(AX) = 0;
    REG(BX) = 0;
    LOW(CX) = 3;
    REG(DX) = 0x5a;
    REG(SI) = 0;
    set_real(ES, ROM);
    REG(DI) = host_stub(ENTER_PROTECTED);
}

static void enter_protected(void)
{
    uint16_t ip = pop16(), cs = pop16();
    if (REG(AX) & 1) { // a 32-bit program
        REG(AX) = 0x8021;
        set_real(CS, cs);
        cpu.ip = ip;
        set_flag(CARRY, true);
        return;
    }
    uint32_t ds = cpu.s[DS].base, ss = cpu.s[SS].base, psp = current_psp * 16u;
    if (!exception_stack) {
        used[HOST_CODE] = true;
        set_base(HOST_CODE, ROM * 16);
        set_limit(HOST_CODE, 0xffff);
        table[HOST_CODE][5] = 0xfa;
        exception_stack = describe(MEMORY_SIZE - 0x10000, 0xffff, 0xf2);
    }
    memset(&client, 0, sizeof client);
    client.active = true;
    uint16_t code = describe(cs * 16u, 0xffff, 0xfa), data = describe(ds, 0xffff, 0xf2);
    uint16_t stack = ss == ds ? data : describe(ss, 0xffff, 0xf2), extra = describe(psp, 0xff, 0xf2);
    if (peek16(psp + 0x2c))
        poke16(psp + 0x2c, describe(peek16(psp + 0x2c) * 16u, 0xffff, 0xf2));
    cpu.protected = true;
    load_segment(CS, code);
    load_segment(DS, data);
    load_segment(SS, stack);
    load_segment(ES, extra);
    load_segment(FS, 0);
    load_segment(GS, 0);
    cpu.ip = ip;
    set_flag(CARRY, false);
    trace("protected mode, code %04x data %04x\n", code, data);
}

static void switch_mode(bool to_protected)
{
    uint16_t ds = REG(AX), es = REG(CX), ss = REG(DX), sp = REG(BX), cs = REG(SI), ip = REG(DI);
    cpu.protected = to_protected;
    load_segment(CS, cs);
    load_segment(DS, ds);
    load_segment(ES, es);
    load_segment(SS, ss);
    load_segment(FS, 0);
    load_segment(GS, 0);
    REG(SP) = sp;
    cpu.ip = ip;
}

// ------------------------------------------------- Simulated real-mode calls

// The register list used by functions 300h to 303h.
static const uint8_t slot[] = { 0x1c, 0x18, 0x14, 0x10, 0xff, 8, 4, 0 };
static const struct {
    uint8_t slot;
    int which;
} segments[] = {
    { 0x22, ES },
    { 0x24, DS },
    { 0x26, FS },
    { 0x28, GS }
};

static void load_list(uint32_t list)
{
    for (int i = 0; i < 8; i++)
        if (i != SP)
            cpu.r[i] = peek32(list + slot[i]);
    for (int i = 0; i < 4; i++)
        set_real(segments[i].which, peek16(list + segments[i].slot));
}

static void save_list(uint32_t list)
{
    for (int i = 0; i < 8; i++)
        if (i != SP)
            poke32(list + slot[i], cpu.r[i]);
    for (int i = 0; i < 4; i++)
        poke16(list + segments[i].slot, cpu.s[segments[i].which].selector);
    poke16(list + 0x20, (uint16_t)cpu.flags);
}

static void simulate(int function)
{
    uint32_t list = address(ES, REG(DI), 0x32, true), words = REG(CX), from = words ? address(SS, REG(SP), words * 2, false) : 0;
    int number = LOW(BX);
    Processor saved = cpu;
    go_real();
    load_list(list);
    uint16_t cs = peek16(list + 0x2c), ip = peek16(list + 0x2a), ss = peek16(list + 0x30), sp = peek16(list + 0x2e);
    if (function == 0)
        ip = peek16((uint32_t)number * 4), cs = peek16((uint32_t)number * 4 + 2);
    cpu.flags = (peek16(list + 0x20) & (ARITHMETIC | BACKWARD)) | 2;
    if (ss || sp)
        set_real(SS, ss), REG(SP) = sp;
    run_real(cs, ip, function != 1, ss || sp, (int)words, from);
    save_list(list);
    cpu = saved;
    set_flag(CARRY, false);
}

static void real_callback(int number)
{
    const Callback *c = &callbacks[number];
    uint32_t list = c->area_offset;
    Segment s;
    uint8_t rights;
    if (!c->used || !descriptor(c->area, &s, &rights))
        fail("unknown real-mode callback");
    list += s.base;
    save_list(list);
    poke16(list + 0x2a, (uint16_t)cpu.ip);
    poke16(list + 0x2c, cpu.s[CS].selector);
    poke16(list + 0x2e, REG(SP));
    poke16(list + 0x30, cpu.s[SS].selector);
    uint32_t stack = cpu.s[SS].base;
    uint16_t sp = REG(SP), old_top = exception_top;
    cpu.protected = true;
    uint16_t view = describe(stack, 0xffff, 0xf2);
    load_segment(DS, view);
    REG(SI) = sp;
    load_segment(ES, c->area);
    REG(DI) = c->area_offset;
    load_segment(SS, exception_stack);
    REG(SP) = exception_top;
    push16((uint16_t)cpu.flags);
    push16(selector_of(HOST_CODE));
    push16(host_stub(RETURN_TO_HOST));
    exception_top -= 0x800;
    load_segment(CS, c->selector);
    cpu.ip = c->offset;
    run();
    exception_top = old_top;
    list = address(ES, REG(DI), 0x32, false);
    used[view >> 3] = false;
    go_real();
    load_list(list);
    set_real(SS, peek16(list + 0x30));
    REG(SP) = peek16(list + 0x2e);
    set_real(CS, peek16(list + 0x2c));
    cpu.ip = peek16(list + 0x2a);
    cpu.flags = peek16(list + 0x20) | 2;
}

// -------------------------------------------------------------------- Memory

static uint32_t find_memory(uint32_t size)
{
    uint32_t base = EXTENDED;
    for (int i = 0; i < block_count; i++) {
        if (blocks[i].base - base >= size)
            break;
        base = blocks[i].base + blocks[i].size;
    }
    return base + size <= MEMORY_SIZE - 0x10000 ? base : 0;
}

static uint32_t allocate_memory(uint32_t size)
{
    size = (size + 0xfff) & ~0xfffu;
    uint32_t base = size && block_count < BLOCKS ? find_memory(size) : 0;
    if (!base)
        return 0;
    int i = block_count++;
    for (; i && blocks[i - 1].base > base; i--)
        blocks[i] = blocks[i - 1];
    blocks[i] = (Block) { base, size };
    memset(memory + base, 0, size);
    return base;
}

static int find_block(uint32_t base)
{
    for (int i = 0; i < block_count; i++)
        if (blocks[i].base == base)
            return i;
    return -1;
}

static void free_memory(int i)
{
    block_count--;
    for (; i < block_count; i++)
        blocks[i] = blocks[i + 1];
}

// ----------------------------------------------------------------- Functions

// The lasting descriptor for a real-mode segment.
uint16_t segment_selector(uint16_t segment)
{
    static uint16_t known[0x10000];
    if (!known[segment])
        known[segment] = describe(segment * 16u, 0xffff, 0xf2);
    return known[segment];
}

static uint32_t pair(int high, int low)
{
    return (uint32_t)REG(high) << 16 | REG(low);
}
static void set_pair(int high, int low, uint32_t value)
{
    REG(high) = (uint16_t)(value >> 16), REG(low) = (uint16_t)value;
}

// Numbers from 256 are exceptions. An empty entry stands for the standard handler.
static FarPointer *vector(int number)
{
    return number < 256 ? &client.vectors[number] : &client.exceptions[number - 256];
}

FarPointer get_vector(int number)
{
    FarPointer p = *vector(number);
    return p.selector ? p : (FarPointer) { selector_of(HOST_CODE), (uint16_t)(PROTECTED_STUBS + number * 8) };
}

void set_vector(int number, FarPointer to)
{
    bool standard = to.selector == selector_of(HOST_CODE) && to.offset == PROTECTED_STUBS + number * 8;
    *vector(number) = standard ? (FarPointer) { 0 } : to;
}

// Returns 0 or an error code.
static uint16_t call(void)
{
    int i = checked(REG(BX));
    switch (REG(AX)) {
    case 0x0000: {
        int first = REG(CX) ? allocate_descriptors(REG(CX)) : 0;
        if (!first)
            return 0x8011;
        REG(AX) = selector_of(first);
        return 0;
    }
    case 0x0001:
        if (!i)
            return 0x8022;
        used[i] = false;
        refresh(i);
        return 0;
    case 0x0002:
        REG(AX) = segment_selector(REG(BX));
        return 0;
    case 0x0003:
        REG(AX) = 8;
        return 0;
    case 0x0006:
        if (!i)
            return 0x8022;
        set_pair(CX, DX, base_of(i));
        return 0;
    case 0x0007:
        if (!i)
            return 0x8022;
        set_base(i, pair(CX, DX));
        refresh(i);
        return 0;
    case 0x0008:
        if (!i)
            return 0x8022;
        set_limit(i, pair(CX, DX));
        refresh(i);
        return 0;
    case 0x0009:
        if (!i)
            return 0x8022;
        table[i][5] = LOW(CX);
        table[i][6] = (uint8_t)((table[i][6] & 0x8f) | (HIGH(CX) & 0x50));
        refresh(i);
        return 0;
    case 0x000a: {
        if (!i)
            return 0x8022;
        int alias = allocate_descriptors(1);
        if (!alias)
            return 0x8011;
        memcpy(table[alias], table[i], 8);
        table[alias][5] = 0xf2;
        REG(AX) = selector_of(alias);
        return 0;
    }
    case 0x000b:
        if (!i)
            return 0x8022;
        memcpy(memory + address(ES, REG(DI), 8, true), table[i], 8);
        return 0;
    case 0x000c:
        if (!i)
            return 0x8022;
        memcpy(table[i], memory + address(ES, REG(DI), 8, false), 8);
        refresh(i);
        return 0;
    case 0x000d:
        i = REG(BX) >> 3;
        if (i >= FIRST_FREE || used[i])
            return 0x8011;
        used[i] = true;
        return 0;
    case 0x0100: {
        uint16_t largest, size = REG(BX), segment = dos_allocate(size, &largest);
        if (!segment) {
            REG(BX) = largest;
            return 8;
        }
        int count = (size + 0xfff) / 0x1000, first = allocate_descriptors(count ? count : 1);
        if (!first) {
            dos_free(segment);
            return 0x8011;
        }
        for (int n = 0; n < count; n++) {
            set_base(first + n, (segment + n * 0x1000u) * 16);
            set_limit(first + n, n ? 0xffff : size * 16u - 1);
        }
        dos_blocks[first] = segment;
        REG(AX) = segment;
        REG(DX) = selector_of(first);
        return 0;
    }
    case 0x0101:
    case 0x0102: {
        i = checked(REG(DX));
        uint16_t largest = 0;
        if (!i || !dos_blocks[i])
            return 9;
        if (LOW(AX) == 1) {
            dos_free(dos_blocks[i]);
            dos_blocks[i] = 0;
            used[i] = false;
            refresh(i);
        } else {
            if (!dos_resize(dos_blocks[i], REG(BX), &largest)) {
                REG(BX) = largest;
                return 8;
            }
            set_limit(i, REG(BX) * 16u - 1);
            refresh(i);
        }
        return 0;
    }
    case 0x0200:
        REG(DX) = peek16(LOW(BX) * 4u);
        REG(CX) = peek16(LOW(BX) * 4u + 2);
        return 0;
    case 0x0201:
        poke16(LOW(BX) * 4u, REG(DX));
        poke16(LOW(BX) * 4u + 2, REG(CX));
        return 0;
    case 0x0202:
    case 0x0203:
    case 0x0204:
    case 0x0205: {
        int number = LOW(BX) + (LOW(AX) < 4 ? 256 : 0);
        if (number > 256 + 31)
            return 0x8021;
        if (LOW(AX) & 1)
            set_vector(number, (FarPointer) { REG(CX), REG(DX) });
        else {
            FarPointer p = get_vector(number);
            REG(CX) = p.selector, REG(DX) = p.offset;
        }
        return 0;
    }
    case 0x0300:
    case 0x0301:
    case 0x0302:
        simulate(LOW(AX));
        return 0;
    case 0x0303:
        for (int n = 0; n < 16; n++)
            if (!callbacks[n].used) {
                callbacks[n] = (Callback) { cpu.s[DS].selector, REG(SI), cpu.s[ES].selector, REG(DI), true };
                REG(CX) = ROM;
                REG(DX) = host_stub(REAL_CALLBACK + n);
                return 0;
            }
        return 0x8015;
    case 0x0304: {
        int n = (REG(DX) - host_stub(REAL_CALLBACK)) / 8;
        if (n < 0 || n > 15)
            return 0x8024;
        callbacks[n].used = false;
        return 0;
    }
    case 0x0305:
        REG(AX) = 0;
        REG(BX) = ROM, REG(CX) = host_stub(SAVE_STATE);
        REG(SI) = selector_of(HOST_CODE), REG(DI) = host_stub(SAVE_STATE);
        return 0;
    case 0x0306:
        REG(BX) = ROM, REG(CX) = host_stub(SWITCH_TO_PROTECTED);
        REG(SI) = selector_of(HOST_CODE), REG(DI) = host_stub(SWITCH_TO_REAL);
        return 0;
    case 0x0400:
        REG(AX) = 0x5a;
        REG(BX) = 1;
        LOW(CX) = 3;
        REG(DX) = 0x870;
        return 0;
    case 0x0500: {
        uint32_t list = address(ES, REG(DI), 0x30, true), size = 0x10000;
        while (find_memory(size * 2))
            size *= 2;
        for (uint32_t n = 0; n < 0x30; n += 4)
            poke32(list + n, 0xffffffff);
        poke32(list, size);
        poke32(list + 4, size / 4096);
        poke32(list + 8, size / 4096);
        return 0;
    }
    case 0x0501: {
        uint32_t base = allocate_memory(pair(BX, CX));
        if (!base)
            return 0x8013;
        set_pair(BX, CX, base);
        set_pair(SI, DI, base);
        return 0;
    }
    case 0x0502: {
        int n = find_block(pair(SI, DI));
        if (n < 0)
            return 0x8023;
        free_memory(n);
        return 0;
    }
    case 0x0503: {
        int n = find_block(pair(SI, DI));
        if (n < 0)
            return 0x8023;
        Block old = blocks[n];
        uint32_t size = (pair(BX, CX) + 0xfff) & ~0xfffu, base = old.base;
        uint32_t end = n + 1 < block_count ? blocks[n + 1].base : MEMORY_SIZE - 0x10000;
        if (!size)
            return 0x8021;
        // Stay in place if there is room. Borland's loader expects a smaller block not to move.
        if (size <= end - base) {
            if (size > old.size)
                memset(memory + base + old.size, 0, size - old.size);
            blocks[n].size = size;
        } else {
            base = allocate_memory(size);
            if (!base)
                return 0x8013;
            memcpy(memory + base, memory + old.base, old.size);
            free_memory(find_block(old.base));
        }
        set_pair(BX, CX, base);
        set_pair(SI, DI, base);
        return 0;
    }
    case 0x0600:
    case 0x0601:
    case 0x0602:
    case 0x0603:
    case 0x0702:
    case 0x0703:
        return 0;
    case 0x0604:
        set_pair(BX, CX, 4096);
        return 0;
    case 0x0800:
        set_pair(BX, CX, pair(BX, CX));
        return 0;
    case 0x0900:
    case 0x0901:
    case 0x0902: {
        bool on = cpu.flags & INTERRUPTS;
        if (LOW(AX) < 2)
            set_flag(INTERRUPTS, LOW(AX));
        LOW(AX) = on;
        return 0;
    }
    default:
        return 0x8001;
    }
}

static void dpmi(void)
{
    uint16_t function = REG(AX), error;
    trace("dpmi %04x bx %04x cx %04x dx %04x si %04x di %04x", function, REG(BX), REG(CX), REG(DX), REG(SI), REG(DI));
    error = call();
    if (error)
        REG(AX) = error;
    set_flag(CARRY, error);
    trace(" -> %s ax %04x bx %04x cx %04x dx %04x\n", error ? "error" : "ok", REG(AX), REG(BX), REG(CX), REG(DX));
}

// -------------------------------------------------- Interrupts and exceptions

static void standard(int number)
{
    // DOS calls take protected-mode pointers. The Borland loader depends on it.
    if (number == 0x21 && HIGH(AX) != 0x48 && HIGH(AX) != 0x49 && HIGH(AX) != 0x4a)
        dos();
    else if (number == 0x31)
        dpmi();
    else if (number == 0x2f && REG(AX) == 0x1686)
        REG(AX) = 0;
    else if (number == 0x2f && REG(AX) == 0x168a) {
        // Borland C++ 5 asks whether DOS calls work in protected mode.
        if (!memcmp(memory + address(DS, REG(SI), 7, false), "MS-DOS", 7))
            LOW(AX) = 0;
    } else
        reflect(number);
}

void dpmi_interrupt(int number)
{
    FarPointer p = client.vectors[number];
    if (!p.selector) {
        standard(number);
        return;
    }
    push16((uint16_t)cpu.flags);
    push16(cpu.s[CS].selector);
    push16((uint16_t)cpu.ip);
    if (number < 0x10)
        set_flag(INTERRUPTS, false);
    load_segment(CS, p.selector);
    cpu.ip = p.offset;
}

// The program's own handler can continue with the standard one. An IRET
// follows, so the flags belong on the stack.
void dpmi_service(int number)
{
    if (number > 255)
        fail("exception %02x has no handler", number - 256);
    uint32_t flags = address(SS, REG(SP) + 4u, 2, true); // before a call that starts another program
    standard(number);
    poke16(flags, (uint16_t)((peek16(flags) & ~ARITHMETIC) | (cpu.flags & ARITHMETIC)));
}

bool dpmi_exception(int number, uint16_t error, uint32_t ip)
{
    FarPointer p = client.exceptions[number];
    if (!p.selector)
        return false;
    trace("exception %02x error %04x at %04x:%04x\n", number, error, cpu.s[CS].selector, ip);
    uint16_t frame[] = { cpu.s[SS].selector, REG(SP), (uint16_t)cpu.flags, cpu.s[CS].selector, (uint16_t)ip, error, selector_of(HOST_CODE), host_stub(RETURN_FROM_EXCEPTION) };
    load_segment(SS, exception_stack);
    REG(SP) = exception_top;
    exception_top -= 0x800;
    if (exception_top < 0x1000)
        fail("too many nested exceptions");
    for (int i = 0; i < 8; i++)
        push16(frame[i]);
    set_flag(INTERRUPTS, false);
    load_segment(CS, p.selector);
    cpu.ip = p.offset;
    return true;
}

static void return_from_exception(void)
{
    exception_top += 0x800;
    pop16();
    uint16_t ip = pop16(), cs = pop16(), flags = pop16(), sp = pop16(), ss = pop16();
    load_segment(SS, ss);
    REG(SP) = sp;
    cpu.flags = flags | 2;
    load_segment(CS, cs);
    cpu.ip = ip;
}

void dpmi_call(int number)
{
    switch (number) {
    case RETURN_TO_HOST:
        leave();
        break;
    case RETURN_FROM_EXCEPTION:
        return_from_exception();
        break;
    case ENTER_PROTECTED:
        enter_protected();
        break;
    case SWITCH_TO_PROTECTED:
        switch_mode(true);
        break;
    case SWITCH_TO_REAL:
        switch_mode(false);
        break;
    case SAVE_STATE:
        break; // no state to save; a far return follows
    default:
        real_callback(number - REAL_CALLBACK);
        break;
    }
}
