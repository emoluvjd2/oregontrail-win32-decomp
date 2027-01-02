// The processor: real mode and 16-bit protected mode, with the 386 instructions
// that 16-bit programs use. There is no arithmetic coprocessor, so Borland's
// compilers calculate constants with their own software.
#include "pc.h"

Processor cpu;
uint8_t *memory;
int level;

enum { MAXIMUM_LEVEL = 64 };
static void *jumps[MAXIMUM_LEVEL][5];
static volatile bool finished[MAXIMUM_LEVEL];

// The registers when the current instruction started. A fault restores them.
static uint32_t old_registers[8], old_flags, old_ip;

static inline void save_registers(void)
{
    __builtin_memcpy(old_registers, cpu.r, sizeof old_registers);
    old_flags = cpu.flags;
}

static const uint32_t mask[] = { 0xff, 0xffff, 0xffffffff }, top[] = { 0x80, 0x8000, 0x80000000 };
static uint8_t parity[256];

void set_flag(uint32_t flag, bool on)
{
    cpu.flags = on ? cpu.flags | flag : cpu.flags & ~flag;
}

// -------------------------------------------------------------------- Faults

static struct {
    int number;
    uint16_t error;
    bool waiting;
} pending;

static _Noreturn __attribute__((noinline)) void jump(int to)
{
    __builtin_longjmp(jumps[to], 1);
}

static _Noreturn void fault(int number, uint16_t error)
{
    pending.number = number;
    pending.error = error;
    pending.waiting = true;
    jump(level);
}

_Noreturn void unwind(int to)
{
    level = to;
    jump(to);
}

// ------------------------------------------------------------------ Segments

static inline __attribute__((always_inline)) uint32_t place_of(int which, uint32_t offset, uint32_t size, bool write)
{
    const Segment *s = &cpu.s[which];
    if (cpu.protected) {
        int number = which == SS ? STACK_FAULT : PROTECTION;
        if (!s->usable || (write && !s->writable))
            fault(number, 0);
        uint32_t last = offset + size - 1;
        if (s->down ? offset <= s->limit || last > (s->big ? 0xffffffff : 0xffff) : last > s->limit || last < offset)
            fault(number, 0);
    }
    return s->base + offset;
}

uint32_t address(int which, uint32_t offset, uint32_t size, bool write)
{
    return place_of(which, offset, size, write);
}

void load_segment(int which, uint16_t selector)
{
    Segment s = { selector, true, true, false, false, selector * 16u, 0xffff };
    if (cpu.protected) {
        uint8_t rights;
        uint16_t error = selector & 0xfffc;
        if (!error) {
            if (which == CS || which == SS)
                fault(PROTECTION, 0);
            s.usable = false;
        } else {
            if (!descriptor(selector, &s, &rights) || !(rights & 0x10))
                fault(PROTECTION, error);
            bool code = rights & 8;
            if (which == CS ? !code : which == SS ? code || !s.writable : code && !(rights & 2))
                fault(PROTECTION, error);
            if (!(rights & 0x80))
                fault(which == SS ? STACK_FAULT : NOT_PRESENT, error);
        }
    }
    cpu.s[which] = s;
}

static inline uint32_t load(int segment, uint32_t offset, int w)
{
    uint32_t a = place_of(segment, offset, 1u << w, false);
    return w == 0 ? peek8(a) : w == 1 ? peek16(a) : peek32(a);
}

static void store(int segment, uint32_t offset, int w, uint32_t value)
{
    uint32_t a = place_of(segment, offset, 1u << w, true);
    if (w == 0)
        poke8(a, (uint8_t)value);
    else if (w == 1)
        poke16(a, (uint16_t)value);
    else
        poke32(a, value);
}

static void push(int w, uint32_t value)
{
    uint32_t sp = cpu.s[SS].big ? cpu.r[SP] - (1u << w) : (uint16_t)(REG(SP) - (1u << w));
    store(SS, sp, w, value);
    if (cpu.s[SS].big)
        cpu.r[SP] = sp;
    else
        REG(SP) = (uint16_t)sp;
}

static uint32_t pop(int w)
{
    uint32_t value = load(SS, cpu.s[SS].big ? cpu.r[SP] : REG(SP), w);
    if (cpu.s[SS].big)
        cpu.r[SP] += 1u << w;
    else
        REG(SP) += (uint16_t)(1u << w);
    return value;
}

void push16(uint16_t value)
{
    push(1, value);
}
uint16_t pop16(void)
{
    return (uint16_t)pop(1);
}

// ------------------------------------------------------------------ Operands

static int override, wide_operand, wide_address; // prefixes; the last two are 1 or 2
static int mode, field, rm;                      // the parts of a ModRM byte
static int place;                                // the operand's segment
static uint32_t offset;

static inline uint32_t fetch(int w)
{
    uint32_t value = load(CS, cpu.ip, w);
    cpu.ip = (uint16_t)(cpu.ip + (1u << w));
    return value;
}

static uint32_t fetch_signed(void)
{
    return (uint32_t)(int8_t)fetch(0);
}

static uint32_t get(int i, int w)
{
    if (w == 0)
        return ((uint8_t *)&cpu.r[i & 3])[i >> 2];
    return w == 1 ? REG(i) : cpu.r[i];
}

static void set(int i, int w, uint32_t value)
{
    if (w == 0)
        ((uint8_t *)&cpu.r[i & 3])[i >> 2] = (uint8_t)value;
    else if (w == 1)
        REG(i) = (uint16_t)value;
    else
        cpu.r[i] = value;
}

static int data_segment(int normal)
{
    return override >= 0 ? override : normal;
}

static void decode(void)
{
    uint32_t byte = fetch(0);
    mode = byte >> 6, field = byte >> 3 & 7, rm = byte & 7;
    if (mode == 3)
        return;
    int segment = DS;
    if (wide_address == 2) {
        int base = rm;
        offset = 0;
        if (rm == 4) {
            uint32_t sib = fetch(0);
            int index = sib >> 3 & 7;
            base = sib & 7;
            if (index != 4)
                offset = cpu.r[index] << (sib >> 6);
        }
        if (base == 5 && mode == 0)
            offset += fetch(2);
        else {
            offset += cpu.r[base];
            if (base == SP || base == BP)
                segment = SS;
        }
        if (mode == 1)
            offset += fetch_signed();
        if (mode == 2)
            offset += fetch(2);
    } else {
        static const int8_t first[] = { BX, BX, BP, BP, SI, DI, BP, BX }, second[] = { SI, DI, SI, DI, -1, -1, -1, -1 };
        if (mode == 0 && rm == 6)
            offset = fetch(1);
        else {
            offset = REG(first[rm]) + (second[rm] >= 0 ? REG(second[rm]) : 0);
            if (first[rm] == BP)
                segment = SS;
            if (mode == 1)
                offset += fetch_signed();
            if (mode == 2)
                offset += fetch(1);
        }
        offset = (uint16_t)offset;
    }
    place = data_segment(segment);
}

static uint32_t read(int w)
{
    return mode == 3 ? get(rm, w) : load(place, offset, w);
}

static void write(int w, uint32_t value)
{
    if (mode == 3)
        set(rm, w, value);
    else
        store(place, offset, w, value);
}

static void need_memory(void)
{
    if (mode == 3)
        fault(INVALID_OPCODE, 0);
}

// ---------------------------------------------------------------- Arithmetic

static void set_arithmetic(uint32_t result, int w, bool carry, bool overflow, bool adjust)
{
    result &= mask[w];
    cpu.flags = (cpu.flags & ~ARITHMETIC) | (carry ? CARRY : 0) | (overflow ? OVERFLOW : 0) | (adjust ? ADJUST : 0) | (result ? 0 : ZERO) | (result & top[w] ? SIGN : 0)
        | parity[result & 255];
}

static uint32_t calculate(int operation, uint32_t a, uint32_t b, int w)
{
    uint32_t carry = cpu.flags & CARRY, result;
    a &= mask[w], b &= mask[w];
    switch (operation) {
    case 1:
        result = a | b;
        break;
    case 4:
        result = a & b;
        break;
    case 6:
        result = a ^ b;
        break;
    case 0:
        carry = 0; // fall through
    case 2: {
        uint64_t sum = (uint64_t)a + b + carry;
        result = (uint32_t)sum & mask[w];
        set_arithmetic(result, w, sum > mask[w], ~(a ^ b) & (a ^ result) & top[w], (a ^ b ^ result) & 16);
        return result;
    }
    case 5:
    case 7:
        carry = 0; // fall through
    default:
        result = (a - b - carry) & mask[w];
        set_arithmetic(result, w, (uint64_t)b + carry > a, (a ^ b) & (a ^ result) & top[w], (a ^ b ^ result) & 16);
        return result;
    }
    set_arithmetic(result, w, false, false, false);
    return result;
}

static uint32_t step_by_one(uint32_t a, int w, bool down)
{
    uint32_t carry = cpu.flags & CARRY, result = calculate(down ? 5 : 0, a, 1, w);
    cpu.flags = (cpu.flags & ~CARRY) | carry;
    return result;
}

static uint32_t shift(int operation, uint32_t a, int count, int w)
{
    int bits = 8 << w;
    uint32_t carry = cpu.flags & CARRY, high;
    count &= 31;
    a &= mask[w];
    if (!count)
        return a;
    uint32_t before = a;
    bool last = false;
    switch (operation) {
    case 0:
    case 1:
        for (int i = count % bits; i; i--)
            a = operation ? (a >> 1 | (a & 1) << (bits - 1)) & mask[w] : (a << 1 | a >> (bits - 1)) & mask[w];
        last = operation ? a & top[w] : a & 1;
        high = operation ? a ^ a << 1 : a ^ (last ? top[w] : 0);
        break;
    case 2:
    case 3:
        for (int i = count % (bits + 1); i; i--) {
            uint32_t out = operation & 1 ? a & 1 : a >> (bits - 1);
            a = operation & 1 ? a >> 1 | carry << (bits - 1) : (a << 1 | carry) & mask[w];
            carry = out;
        }
        last = carry;
        high = operation & 1 ? a ^ a << 1 : a ^ (last ? top[w] : 0);
        break;
    case 5:
        last = count <= bits && a >> (count - 1) & 1;
        a = count < bits ? a >> count : 0;
        set_arithmetic(a, w, last, before & top[w], false);
        return a;
    case 7: {
        int32_t value = w == 0 ? (int8_t)a : w == 1 ? (int16_t)a : (int32_t)a;
        last = value >> (count - 1) & 1;
        a = (uint32_t)(value >> count) & mask[w];
        set_arithmetic(a, w, last, false, false);
        return a;
    }
    default:
        last = count <= bits && a >> (bits - count) & 1;
        a = count < bits ? a << count & mask[w] : 0;
        set_arithmetic(a, w, last, last != !!(a & top[w]), false);
        return a;
    }
    set_flag(CARRY, last);
    set_flag(OVERFLOW, high & top[w]);
    return a;
}

static void multiply(uint32_t a, int w, bool is_signed)
{
    bool large;
    if (w == 0) {
        uint32_t product = is_signed ? (uint32_t)((int8_t)LOW(AX) * (int8_t)a) : LOW(AX) * a;
        REG(AX) = (uint16_t)product;
        large = is_signed ? (int16_t)product != (int8_t)product : HIGH(AX) != 0;
    } else if (w == 1) {
        uint32_t product = is_signed ? (uint32_t)((int16_t)REG(AX) * (int16_t)a) : REG(AX) * a;
        REG(AX) = (uint16_t)product;
        REG(DX) = (uint16_t)(product >> 16);
        large = is_signed ? (int32_t)product != (int16_t)product : REG(DX) != 0;
    } else {
        uint64_t product = is_signed ? (uint64_t)((int64_t)(int32_t)cpu.r[AX] * (int32_t)a) : (uint64_t)cpu.r[AX] * a;
        cpu.r[AX] = (uint32_t)product;
        cpu.r[DX] = (uint32_t)(product >> 32);
        large = is_signed ? (int64_t)product != (int32_t)product : cpu.r[DX] != 0;
    }
    set_flag(CARRY | OVERFLOW, large);
}

static void divide(uint32_t by, int w, bool is_signed)
{
    if (!(by & mask[w]))
        fault(DIVIDE_ERROR, 0);
    int bits = 8 << w;
    uint64_t value = w == 0 ? REG(AX) : w == 1 ? (uint32_t)REG(DX) << 16 | REG(AX) : (uint64_t)cpu.r[DX] << 32 | cpu.r[AX];
    uint64_t quotient, rest;
    if (is_signed) {
        int64_t a = w == 0 ? (int16_t)value : w == 1 ? (int32_t)value : (int64_t)value;
        int64_t b = w == 0 ? (int8_t)by : w == 1 ? (int16_t)by : (int32_t)by;
        if (a == INT64_MIN && b == -1)
            fault(DIVIDE_ERROR, 0);
        int64_t q = a / b, limit = (int64_t)1 << (bits - 1);
        if (q >= limit || q < -limit)
            fault(DIVIDE_ERROR, 0);
        quotient = (uint64_t)q, rest = (uint64_t)(a % b);
    } else {
        quotient = value / by, rest = value % by;
        if (quotient > mask[w])
            fault(DIVIDE_ERROR, 0);
    }
    if (w == 0)
        REG(AX) = (uint16_t)((quotient & 255) | (rest & 255) << 8);
    else
        set(AX, w, (uint32_t)quotient), set(DX, w, (uint32_t)rest);
}

static uint32_t signed_product(uint32_t a, uint32_t b, int w)
{
    int64_t product = w == 1 ? (int64_t)(int16_t)a * (int16_t)b : (int64_t)(int32_t)a * (int32_t)b;
    set_flag(CARRY | OVERFLOW, w == 1 ? product != (int16_t)product : product != (int32_t)product);
    return (uint32_t)product;
}

static void decimal_adjust(bool subtract)
{
    uint8_t old = LOW(AX);
    bool carry = cpu.flags & CARRY, adjust = (old & 15) > 9 || cpu.flags & ADJUST;
    int change = adjust ? 6 : 0;
    bool high = old > 0x99 || carry;
    if (high)
        change += 0x60;
    LOW(AX) = (uint8_t)(subtract ? old - change : old + change);
    set_arithmetic(LOW(AX), 0, high, false, adjust);
}

static bool condition(int code)
{
    uint32_t f = cpu.flags;
    bool less = !(f & SIGN) != !(f & OVERFLOW), yes;
    switch (code >> 1) {
    case 0:
        yes = f & OVERFLOW;
        break;
    case 1:
        yes = f & CARRY;
        break;
    case 2:
        yes = f & ZERO;
        break;
    case 3:
        yes = f & (CARRY | ZERO);
        break;
    case 4:
        yes = f & SIGN;
        break;
    case 5:
        yes = f & PARITY;
        break;
    case 6:
        yes = less;
        break;
    default:
        yes = less || f & ZERO;
        break;
    }
    return yes != (code & 1);
}

// -------------------------------------------------------------- Control flow

static void set_flags(uint32_t value, int w)
{
    // A program in the outer ring cannot change the privilege level.
    uint32_t writable = cpu.protected ? 0x4fd5 : 0x7fd5;
    if (w == 2)
        writable |= 0x240000;
    cpu.flags = (cpu.flags & ~writable) | (value & writable) | 2;
}

static void far_jump(uint16_t selector, uint32_t to)
{
    load_segment(CS, selector);
    cpu.ip = (uint16_t)to;
}

static void far_call(uint16_t selector, uint32_t to, int w)
{
    push(w, cpu.s[CS].selector);
    push(w, cpu.ip);
    far_jump(selector, to);
}

static void far_return(int w, uint32_t extra)
{
    uint32_t ip = pop(w);
    far_jump((uint16_t)pop(w), ip);
    REG(SP) += (uint16_t)extra;
}

static void enter(void)
{
    int w = wide_operand;
    uint32_t size = fetch(1), depth = fetch(0) & 31;
    push(w, get(BP, w));
    uint16_t frame = REG(SP);
    if (depth) {
        uint16_t outer = REG(BP);
        for (uint32_t i = 1; i < depth; i++) {
            outer -= (uint16_t)(1u << w);
            push(w, load(SS, outer, w));
        }
        push(w, frame);
    }
    REG(BP) = frame;
    REG(SP) -= (uint16_t)size;
}

// ------------------------------------------------------------------- Strings

static uint32_t pointer(int i)
{
    return wide_address == 2 ? cpu.r[i] : REG(i);
}

static void advance(int i, int w)
{
    set(i, wide_address, pointer(i) + (cpu.flags & BACKWARD ? -(1 << w) : 1 << w));
}

static void string(int opcode, int repeat)
{
    int w = opcode & 1 ? wide_operand : 0, source = data_segment(DS);
    while (!repeat || pointer(CX)) {
        switch (opcode & 0xfe) {
        case 0xa4:
            store(ES, pointer(DI), w, load(source, pointer(SI), w));
            advance(SI, w);
            advance(DI, w);
            break;
        case 0xa6:
            calculate(7, load(source, pointer(SI), w), load(ES, pointer(DI), w), w);
            advance(SI, w);
            advance(DI, w);
            break;
        case 0xaa:
            store(ES, pointer(DI), w, cpu.r[AX]);
            advance(DI, w);
            break;
        case 0xac:
            set(AX, w, load(source, pointer(SI), w));
            advance(SI, w);
            break;
        case 0xae:
            calculate(7, cpu.r[AX], load(ES, pointer(DI), w), w);
            advance(DI, w);
            break;
        case 0x6c:
            store(ES, pointer(DI), w, 0xffffffff);
            advance(DI, w);
            break;
        default:
            load(source, pointer(SI), w);
            advance(SI, w);
            break; // to a port
        }
        if (!repeat)
            return;
        set(CX, wide_address, pointer(CX) - 1);
        // A fault in the middle continues with the remaining items.
        save_registers();
        if ((opcode & 0xf6) == 0xa6 && (repeat == 0xf3) != !!(cpu.flags & ZERO))
            return;
    }
}

// -------------------------------------------------------------- Instructions

static uint32_t selector_rights(uint16_t selector, bool want_limit, bool *found)
{
    Segment s;
    uint8_t rights = 0;
    *found = cpu.protected && descriptor(selector, &s, &rights);
    return want_limit ? s.limit : (uint32_t)rights << 8 | (s.big ? 0x400000 : 0);
}

static void bit_test(int operation, uint32_t bit, int w, bool from_register)
{
    if (mode != 3 && from_register) {
        int32_t index = w == 1 ? (int16_t)bit : (int32_t)bit;
        offset += (uint32_t)((index >> (3 + w)) * (1 << w));
        if (wide_address == 1)
            offset = (uint16_t)offset;
    }
    uint32_t value = read(w), one = 1u << (bit & (uint32_t)((8 << w) - 1));
    bool was = value & one;
    if (operation)
        write(w, operation == 1 ? value | one : operation == 2 ? value & ~one : value ^ one);
    set_flag(CARRY, was);
}

static void double_shift(bool right, int count, int w)
{
    int bits = 8 << w;
    count &= 31;
    if (!count)
        return;
    uint64_t a = read(w), b = get(field, w);
    uint64_t joined = right ? b << bits | a : a << bits | b;
    if (w == 1)
        joined = right ? joined | a << 32 : joined | (uint64_t)(uint32_t)a << 32;
    uint32_t result = (uint32_t)(right ? joined >> count : joined >> (bits - count)) & mask[w];
    bool carry = right ? a >> (count - 1) & 1 : count <= bits && a >> (bits - count) & 1;
    write(w, result);
    set_arithmetic(result, w, carry, (result ^ a) & top[w], false);
}

static void second_page(void)
{
    int opcode = (int)fetch(0), w = wide_operand;
    bool found;
    if ((opcode & 0xf0) == 0x80) {
        uint32_t distance = fetch(w);
        if (condition(opcode & 15))
            cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    if (opcode == 0xa0 || opcode == 0xa8) {
        push(w, cpu.s[opcode == 0xa0 ? FS : GS].selector);
        return;
    }
    if (opcode == 0xa1 || opcode == 0xa9) {
        uint16_t selector = (uint16_t)load(SS, REG(SP), 1);
        load_segment(opcode == 0xa1 ? FS : GS, selector);
        pop(w);
        return;
    }
    if (opcode == 0x06)
        return; // clear the task-switched flag
    decode();
    if ((opcode & 0xf0) == 0x90) {
        write(0, condition(opcode & 15));
        return;
    }
    switch (opcode) {
    case 0x00:
        if (field < 4) {
            if (field < 2)
                write(1, 0);
            return;
        }
        selector_rights((uint16_t)read(1), false, &found);
        set_flag(ZERO, found);
        return;
    case 0x01:
        if (field == 4) {
            write(1, cpu.protected ? 1 : 0);
            return;
        } // machine status
        if (field < 2) {
            need_memory();
            store(place, offset, 1, 0);
            store(place, offset + 2, 2, 0);
            return;
        }
        if (field == 6)
            return;
        break;
    case 0x02:
    case 0x03: {
        uint32_t value = selector_rights((uint16_t)read(1), opcode == 3, &found);
        set_flag(ZERO, found);
        if (found)
            set(field, w, value);
        return;
    }
    case 0x20:
        cpu.r[rm] = cpu.protected && field == 0;
        return;
    case 0x22:
        return;
    case 0xa3:
        bit_test(0, get(field, w), w, true);
        return;
    case 0xab:
        bit_test(1, get(field, w), w, true);
        return;
    case 0xb3:
        bit_test(2, get(field, w), w, true);
        return;
    case 0xbb:
        bit_test(3, get(field, w), w, true);
        return;
    case 0xba:
        bit_test(field & 3, fetch(0), w, false);
        return;
    case 0xa4:
    case 0xac:
        double_shift(opcode == 0xac, (int)fetch(0), w);
        return;
    case 0xa5:
    case 0xad:
        double_shift(opcode == 0xad, LOW(CX), w);
        return;
    case 0xaf:
        set(field, w, signed_product(get(field, w), read(w), w));
        return;
    case 0xb2:
    case 0xb4:
    case 0xb5: {
        need_memory();
        uint32_t value = load(place, offset, w);
        load_segment(opcode == 0xb2 ? SS : opcode == 0xb4 ? FS : GS, (uint16_t)load(place, offset + (1u << w), 1));
        set(field, w, value);
        return;
    }
    case 0xb6:
        set(field, w, read(0));
        return;
    case 0xb7:
        set(field, w, read(1));
        return;
    case 0xbe:
        set(field, w, (uint32_t)(int8_t)read(0));
        return;
    case 0xbf:
        set(field, w, (uint32_t)(int16_t)read(1));
        return;
    case 0xbc:
    case 0xbd: {
        uint32_t value = read(w);
        set_flag(ZERO, !value);
        if (value)
            set(field, w, (uint32_t)(opcode == 0xbc ? __builtin_ctz(value) : 31 - __builtin_clz(value)));
        return;
    }
    }
    fault(INVALID_OPCODE, 0);
}

static void group_f6(int w)
{
    decode();
    uint32_t value = read(w);
    switch (field) {
    case 0:
    case 1:
        calculate(4, value, fetch(w), w);
        break;
    case 2:
        write(w, ~value);
        break;
    case 3:
        write(w, calculate(5, 0, value, w));
        break;
    case 4:
    case 5:
        multiply(value, w, field == 5);
        break;
    default:
        divide(value, w, field == 7);
        break;
    }
}

static void group_ff(int w)
{
    decode();
    uint32_t value = field == 3 || field == 5 ? 0 : read(w);
    switch (field) {
    case 0:
    case 1:
        write(w, step_by_one(value, w, field == 1));
        break;
    case 2:
        push(w, cpu.ip);
        cpu.ip = (uint16_t)value;
        break;
    case 4:
        cpu.ip = (uint16_t)value;
        break;
    case 6:
        push(w, value);
        break;
    case 3:
    case 5: {
        need_memory();
        uint32_t to = load(place, offset, w);
        uint16_t selector = (uint16_t)load(place, offset + (1u << w), 1);
        if (field == 3)
            far_call(selector, to, w);
        else
            far_jump(selector, to);
        break;
    }
    default:
        fault(INVALID_OPCODE, 0);
    }
}

static void instruction(void)
{
    int repeat = 0, opcode;
    override = -1, wide_operand = wide_address = 1;
    for (;;) {
        opcode = (int)fetch(0);
        if ((opcode & 0xe7) == 0x26)
            override = opcode >> 3 & 3;
        else if (opcode == 0x64 || opcode == 0x65)
            override = opcode - 0x60;
        else if (opcode == 0x66)
            wide_operand = 2;
        else if (opcode == 0x67)
            wide_address = 2;
        else if (opcode == 0xf2 || opcode == 0xf3)
            repeat = opcode;
        else if (opcode != 0xf0)
            break;
    }
    int w = opcode & 1 ? wide_operand : 0, i = opcode & 7;
    if (opcode < 0x40 && i < 6) {
        int operation = opcode >> 3;
        uint32_t result;
        if (i > 3) {
            result = calculate(operation, get(AX, w), fetch(w), w);
            if (operation != 7)
                set(AX, w, result);
        } else {
            decode();
            bool to_register = i & 2;
            uint32_t a = get(field, w), b = read(w);
            result = to_register ? calculate(operation, a, b, w) : calculate(operation, b, a, w);
            if (operation == 7)
                return;
            if (to_register)
                set(field, w, result);
            else
                write(w, result);
        }
        return;
    }
    switch (opcode) {
    case 0x06:
    case 0x0e:
    case 0x16:
    case 0x1e:
        push(wide_operand, cpu.s[opcode >> 3].selector);
        return;
    case 0x07:
    case 0x17:
    case 0x1f:
        load_segment(opcode >> 3, (uint16_t)load(SS, REG(SP), 1));
        pop(wide_operand);
        return;
    case 0x0f:
        second_page();
        return;
    case 0x27:
    case 0x2f:
        decimal_adjust(opcode == 0x2f);
        return;
    case 0x37:
    case 0x3f: {
        bool adjust = (LOW(AX) & 15) > 9 || cpu.flags & ADJUST;
        if (adjust)
            REG(AX) += opcode == 0x37 ? 0x106 : (uint16_t)-0x106;
        LOW(AX) &= 15;
        set_flag(CARRY | ADJUST, adjust);
        return;
    }
    case 0x40 ... 0x4f:
        set(i, wide_operand, step_by_one(get(i, wide_operand), wide_operand, opcode & 8));
        return;
    case 0x50 ... 0x57:
        push(wide_operand, get(i, wide_operand));
        return;
    case 0x58 ... 0x5f:
        set(i, wide_operand, pop(wide_operand));
        return;
    case 0x60: {
        uint32_t sp = get(SP, wide_operand);
        for (int j = 0; j < 8; j++)
            push(wide_operand, j == SP ? sp : get(j, wide_operand));
        return;
    }
    case 0x61:
        for (int j = 7; j >= 0; j--) {
            uint32_t value = pop(wide_operand);
            if (j != SP)
                set(j, wide_operand, value);
        }
        return;
    case 0x62: {
        decode();
        need_memory();
        int32_t index = (int16_t)get(field, 1);
        if (index < (int16_t)load(place, offset, 1) || index > (int16_t)load(place, offset + 2, 1))
            fault(5, 0);
        return;
    }
    case 0x63: {
        decode();
        uint32_t value = read(1), other = get(field, 1) & 3;
        set_flag(ZERO, (value & 3) < other);
        if ((value & 3) < other)
            write(1, (value & ~3u) | other);
        return;
    }
    case 0x68:
        push(wide_operand, fetch(wide_operand));
        return;
    case 0x6a:
        push(wide_operand, fetch_signed());
        return;
    case 0x69:
    case 0x6b: {
        decode();
        uint32_t value = read(wide_operand);
        set(field, wide_operand, signed_product(value, opcode == 0x69 ? fetch(wide_operand) : fetch_signed(), wide_operand));
        return;
    }
    case 0x6c ... 0x6f:
    case 0xa4 ... 0xa7:
    case 0xaa ... 0xaf:
        string(opcode, repeat);
        return;
    case 0x70 ... 0x7f: {
        uint32_t distance = fetch_signed();
        if (condition(opcode & 15))
            cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    case 0x80 ... 0x83: {
        decode();
        uint32_t value = read(w), b = opcode == 0x81 ? fetch(w) : fetch_signed();
        value = calculate(field, value, b, w);
        if (field != 7)
            write(w, value);
        return;
    }
    case 0x84:
    case 0x85:
        decode();
        calculate(4, read(w), get(field, w), w);
        return;
    case 0x86:
    case 0x87: {
        decode();
        uint32_t value = read(w);
        write(w, get(field, w));
        set(field, w, value);
        return;
    }
    case 0x88:
    case 0x89:
        decode();
        write(w, get(field, w));
        return;
    case 0x8a:
    case 0x8b:
        decode();
        set(field, w, read(w));
        return;
    case 0x8c:
        decode();
        if (field > 5)
            break;
        write(mode == 3 ? wide_operand : 1, cpu.s[field].selector);
        return;
    case 0x8d:
        decode();
        need_memory();
        set(field, wide_operand, offset);
        return;
    case 0x8e:
        decode();
        if (field > 5 || field == CS)
            break;
        load_segment(field, (uint16_t)read(1));
        return;
    case 0x8f: {
        uint32_t value = pop(wide_operand);
        decode();
        write(wide_operand, value);
        return;
    }
    case 0x90 ... 0x97: {
        uint32_t value = get(i, wide_operand);
        set(i, wide_operand, get(AX, wide_operand));
        set(AX, wide_operand, value);
        return;
    }
    case 0x98:
        if (wide_operand == 2)
            cpu.r[AX] = (uint32_t)(int16_t)REG(AX);
        else
            REG(AX) = (uint16_t)(int8_t)LOW(AX);
        return;
    case 0x99:
        set(DX, wide_operand, get(AX, wide_operand) & top[wide_operand] ? 0xffffffff : 0);
        return;
    case 0x9a: {
        uint32_t to = fetch(wide_operand);
        far_call((uint16_t)fetch(1), to, wide_operand);
        return;
    }
    case 0x9b:
        return;
    case 0x9c:
        push(wide_operand, cpu.flags & 0xffff);
        return;
    case 0x9d:
        set_flags(pop(wide_operand), wide_operand);
        return;
    case 0x9e:
        cpu.flags = (cpu.flags & ~0xd5u) | (HIGH(AX) & 0xd5);
        return;
    case 0x9f:
        HIGH(AX) = (uint8_t)(cpu.flags | 2);
        return;
    case 0xa0:
    case 0xa1:
        offset = fetch(wide_address);
        set(AX, w, load(data_segment(DS), offset, w));
        return;
    case 0xa2:
    case 0xa3:
        offset = fetch(wide_address);
        store(data_segment(DS), offset, w, cpu.r[AX]);
        return;
    case 0xa8:
    case 0xa9:
        calculate(4, get(AX, w), fetch(w), w);
        return;
    case 0xb0 ... 0xb7:
        set(i, 0, fetch(0));
        return;
    case 0xb8 ... 0xbf:
        set(i, wide_operand, fetch(wide_operand));
        return;
    case 0xc0:
    case 0xc1: {
        decode();
        uint32_t value = read(w);
        write(w, shift(field, value, (int)fetch(0), w));
        return;
    }
    case 0xd0 ... 0xd3:
        decode();
        write(w, shift(field, read(w), opcode & 2 ? LOW(CX) : 1, w));
        return;
    case 0xc2:
    case 0xc3: {
        uint32_t extra = opcode == 0xc2 ? fetch(1) : 0;
        cpu.ip = (uint16_t)pop(wide_operand);
        REG(SP) += (uint16_t)extra;
        return;
    }
    case 0xc4:
    case 0xc5: {
        decode();
        need_memory();
        uint32_t value = load(place, offset, wide_operand);
        load_segment(opcode == 0xc4 ? ES : DS, (uint16_t)load(place, offset + (1u << wide_operand), 1));
        set(field, wide_operand, value);
        return;
    }
    case 0xc6:
    case 0xc7:
        decode();
        write(w, fetch(w));
        return;
    case 0xc8:
        enter();
        return;
    case 0xc9:
        REG(SP) = REG(BP);
        set(BP, wide_operand, pop(wide_operand));
        return;
    case 0xca:
        far_return(wide_operand, fetch(1));
        return;
    case 0xcb:
        far_return(wide_operand, 0);
        return;
    case 0xcc:
        interrupt(3);
        return;
    case 0xcd:
        interrupt((int)fetch(0));
        return;
    case 0xce:
        if (cpu.flags & OVERFLOW) interrupt
            (4);
        return;
    case 0xcf: {
        uint32_t ip = pop(wide_operand);
        far_jump((uint16_t)pop(wide_operand), ip);
        set_flags(pop(wide_operand), wide_operand);
        return;
    }
    case 0xd4: {
        uint32_t base = fetch(0);
        if (!base)
            fault(DIVIDE_ERROR, 0);
        REG(AX) = (uint16_t)(LOW(AX) / base << 8 | LOW(AX) % base);
        set_arithmetic(LOW(AX), 0, false, false, false);
        return;
    }
    case 0xd5:
        REG(AX) = (uint8_t)(LOW(AX) + HIGH(AX) * fetch(0));
        set_arithmetic(LOW(AX), 0, false, false, false);
        return;
    case 0xd6:
        LOW(AX) = cpu.flags & CARRY ? 0xff : 0;
        return;
    case 0xd7:
        LOW(AX) = (uint8_t)load(data_segment(DS), wide_address == 2 ? cpu.r[BX] + LOW(AX) : (uint16_t)(REG(BX) + LOW(AX)), 0);
        return;
    case 0xd8 ... 0xdf:
        decode();
        return; // no coprocessor answers
    case 0xe0 ... 0xe3: {
        uint32_t distance = fetch_signed();
        if (opcode != 0xe3)
            set(CX, wide_address, pointer(CX) - 1);
        bool again = opcode == 0xe3 ? !pointer(CX) : pointer(CX) != 0;
        if (opcode < 0xe2 && !(cpu.flags & ZERO) != !(opcode & 1))
            again = false;
        if (again)
            cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    case 0xe4:
    case 0xe5:
        fetch(0); // fall through
    case 0xec:
    case 0xed:
        set(AX, w, 0xffffffff);
        return;
    case 0xe6:
    case 0xe7:
        fetch(0);
        return;
    case 0xee:
    case 0xef:
        return;
    case 0xe8: {
        uint32_t distance = fetch(wide_operand);
        push(wide_operand, cpu.ip);
        cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    case 0xe9: {
        uint32_t distance = fetch(wide_operand);
        cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    case 0xea: {
        uint32_t to = fetch(wide_operand);
        far_jump((uint16_t)fetch(1), to);
        return;
    }
    case 0xeb: {
        uint32_t distance = fetch_signed();
        cpu.ip = (uint16_t)(cpu.ip + distance);
        return;
    }
    case 0xf4:
        return;
    case 0xf5:
        cpu.flags ^= CARRY;
        return;
    case 0xf6:
    case 0xf7:
        group_f6(w);
        return;
    case 0xf8:
        set_flag(CARRY, false);
        return;
    case 0xf9:
        set_flag(CARRY, true);
        return;
    case 0xfa:
        set_flag(INTERRUPTS, false);
        return;
    case 0xfb:
        set_flag(INTERRUPTS, true);
        return;
    case 0xfc:
        set_flag(BACKWARD, false);
        return;
    case 0xfd:
        set_flag(BACKWARD, true);
        return;
    case 0xfe: {
        uint32_t next = load(CS, cpu.ip, 0);
        if (next >= 0x38 && next < 0x3c && cpu.s[CS].base == ROM * 16) {
            fetch(0);
            int number = (int)fetch(0);
            host_call((int)next - 0x38, number);
            return;
        }
        group_ff(0);
        return;
    }
    case 0xff:
        group_ff(wide_operand);
        return;
    }
    fault(INVALID_OPCODE, 0);
}

// ------------------------------------------------------------------- Running

void leave(void)
{
    finished[level] = true;
}

static void take_fault(void)
{
    int number = pending.number;
    pending.waiting = false;
    for (int i = 0; i < 8; i++)
        cpu.r[i] = old_registers[i];
    cpu.flags = old_flags;
    exception(number, pending.error, old_ip);
}

__attribute__((noinline)) void run(void)
{
    if (!parity[0])
        for (int i = 0; i < 256; i++)
            parity[i] = __builtin_parity((unsigned)i) ? 0 : PARITY;
    if (level + 1 == MAXIMUM_LEVEL)
        fail("too many nested calls");
    level++;
    finished[level] = false;
    __builtin_setjmp(jumps[level]);
    if (pending.waiting)
        take_fault();
    while (!finished[level]) {
        save_registers();
        old_ip = cpu.ip;
        instruction();
    }
    level--;
}
