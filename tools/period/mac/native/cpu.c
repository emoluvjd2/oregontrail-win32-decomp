// The 68020 processor and its memory.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

uint8_t *mem;
uint32_t pc;
bool flag_x, flag_n, flag_z, flag_v, flag_c;

// ------------------------------------------------------------------- Memory

uint8_t *range(uint32_t address, uint32_t size)
{
    if (address >= MEMORY_SIZE || size > MEMORY_SIZE - address)
        fail("memory access at %08x from %08x", address, pc);
    return mem + address;
}

uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}
uint32_t get32(const uint8_t *p)
{
    return (uint32_t)get16(p) << 16 | get16(p + 2);
}
uint64_t get64(const uint8_t *p)
{
    return (uint64_t)get32(p) << 32 | get32(p + 4);
}
void put16(uint8_t *p, uint16_t value)
{
    p[0] = value >> 8;
    p[1] = (uint8_t)value;
}
void put32(uint8_t *p, uint32_t value)
{
    put16(p, value >> 16);
    put16(p + 2, (uint16_t)value);
}
void put64(uint8_t *p, uint64_t value)
{
    put32(p, value >> 32);
    put32(p + 4, (uint32_t)value);
}

uint8_t read8(uint32_t address)
{
    return *range(address, 1);
}
uint16_t read16(uint32_t address)
{
    return get16(range(address, 2));
}
uint32_t read32(uint32_t address)
{
    return get32(range(address, 4));
}
uint64_t read64(uint32_t address)
{
    return get64(range(address, 8));
}
void write8(uint32_t address, uint8_t value)
{
    *range(address, 1) = value;
}
void write16(uint32_t address, uint16_t value)
{
    put16(range(address, 2), value);
}
void write32(uint32_t address, uint32_t value)
{
    put32(range(address, 4), value);
}
void write64(uint32_t address, uint64_t value)
{
    put64(range(address, 8), value);
}

static uint32_t read_sized(uint32_t size, uint32_t address)
{
    return size == 1 ? read8(address) : size == 2 ? read16(address) : read32(address);
}

static void write_sized(uint32_t size, uint32_t address, uint32_t value)
{
    if (size == 1)
        write8(address, (uint8_t)value);
    else if (size == 2)
        write16(address, (uint16_t)value);
    else
        write32(address, value);
}

// -------------------------------------------------------------------- Stack

static uint32_t grow_stack(uint32_t size)
{
    uint32_t top = read32(SP) - size;
    write32(SP, top);
    return top;
}

void push8(uint8_t value)
{
    write16(grow_stack(2), (uint16_t)(value << 8));
}
void push16(uint16_t value)
{
    write16(grow_stack(2), value);
}
void push32(uint32_t value)
{
    write32(grow_stack(4), value);
}

static uint32_t take_stack(uint32_t size)
{
    uint32_t top = read32(SP);
    write32(SP, top + size);
    return top;
}

uint8_t pop8(void)
{
    return read8(take_stack(2));
}
uint16_t pop16(void)
{
    return read16(take_stack(2));
}
uint32_t pop32(void)
{
    return read32(take_stack(4));
}
void drop(uint32_t size)
{
    take_stack(size);
}
void result16(uint16_t value)
{
    write16(read32(SP), value);
}
void result32(uint32_t value)
{
    write32(read32(SP), value);
}

uint32_t push_zeros(uint32_t size)
{
    uint32_t top = grow_stack(size);
    uint8_t *p = range(top, size);
    for (uint32_t i = 0; i < size; i++)
        p[i] = 0;
    return top;
}

// ---------------------------------------------------- Registers and flags

static uint32_t reg(uint32_t n)
{
    return REGISTERS + (n & 15) * 4;
}
static uint32_t data_reg(uint32_t n)
{
    return D0 + (n & 7) * 4;
}
static uint32_t address_reg(uint32_t n)
{
    return A0 + (n & 7) * 4;
}

// The low part of a data register, where a byte or word is kept
static uint32_t data_part(uint32_t n, uint32_t size)
{
    return data_reg(n) + 4 - size;
}

static uint32_t extend(uint32_t size, uint32_t value)
{
    return size == 1 ? (uint32_t)(int8_t)value : size == 2 ? (uint32_t)(int16_t)value : value;
}

static uint32_t sign_of(uint32_t size)
{
    return 1u << (size * 8 - 1);
}
static uint32_t mask_of(uint32_t size)
{
    return size == 4 ? 0xffffffff : (1u << size * 8) - 1;
}

static void set_nz(uint32_t value, uint32_t size)
{
    flag_n = value & sign_of(size);
    flag_z = !(value & mask_of(size));
}

static void set_logic(uint32_t value, uint32_t size)
{
    set_nz(value, size);
    flag_v = flag_c = false;
}

static uint32_t add(uint32_t a, uint32_t b, uint32_t size)
{
    uint32_t sum = a + b;
    flag_v = ~(a ^ b) & (a ^ sum) & sign_of(size);
    flag_c = (sum & mask_of(size)) < (a & mask_of(size));
    set_nz(sum, size);
    return sum;
}

static uint32_t subtract(uint32_t a, uint32_t b, uint32_t size)
{
    uint32_t difference = a - b;
    flag_v = (a ^ b) & ~(b ^ difference) & sign_of(size);
    flag_c = (a & mask_of(size)) < (b & mask_of(size));
    set_nz(difference, size);
    return difference;
}

static uint16_t get_flags(void)
{
    return flag_x << 4 | flag_n << 3 | flag_z << 2 | flag_v << 1 | flag_c;
}

void set_flags(uint16_t ccr)
{
    flag_x = ccr & 16;
    flag_n = ccr & 8;
    flag_z = ccr & 4;
    flag_v = ccr & 2;
    flag_c = ccr & 1;
}

static bool condition(uint32_t code)
{
    bool answer;
    switch (code >> 1 & 7) {
    case 0:
        answer = true;
        break; // T,  F
    case 1:
        answer = !flag_c && !flag_z;
        break; // HI, LS
    case 2:
        answer = !flag_c;
        break; // CC, CS
    case 3:
        answer = !flag_z;
        break; // NE, EQ
    case 4:
        answer = !flag_v;
        break; // VC, VS
    case 5:
        answer = !flag_n;
        break; // PL, MI
    case 6:
        answer = flag_n == flag_v;
        break; // GE, LT
    default:
        answer = flag_n == flag_v && !flag_z;
        break; // GT, LE
    }
    return answer != (code & 1);
}

// -------------------------------------------------------- Addressing modes

_Noreturn static void illegal(uint16_t instruction)
{
    fail("unsupported instruction %04x before %08x", instruction, pc);
}

static uint16_t fetch16(void)
{
    uint16_t word = read16(pc);
    pc += 2;
    return word;
}

static uint32_t fetch32(void)
{
    uint32_t value = read32(pc);
    pc += 4;
    return value;
}

static uint32_t fetch_offset(void)
{
    return extend(2, fetch16());
}

static uint32_t displacement(uint32_t kind)
{
    return kind == 2 ? fetch_offset() : kind == 3 ? fetch32() : 0;
}

static uint32_t indexed(uint32_t base)
{
    uint16_t word = fetch16();
    uint32_t index = read32(reg(word >> 12));
    if (!(word & 0x800))
        index = extend(2, index);
    index <<= word >> 9 & 3;
    if (!(word & 0x100))
        return base + index + extend(1, word);

    // The longer form of the 68020
    if (word & 0x80)
        base = 0;
    if (word & 0x40)
        index = 0;
    base += displacement(word >> 4 & 3);
    if (!(word & 7))
        return base + index;
    uint32_t outer = displacement(word & 3);
    if (word & 4)
        return read32(base) + index + outer;
    return read32(base + index) + outer;
}

static uint32_t effective_address(uint32_t mode, uint32_t size)
{
    uint32_t r = address_reg(mode), address;
    // A byte on the stack takes a whole word.
    uint32_t step = (mode & 7) == 7 && size == 1 ? 2 : size;
    switch (mode >> 3) {
    case 0:
    case 1:
        return reg(mode) + 4 - size;
    case 2:
        return read32(r);
    case 3:
        address = read32(r);
        write32(r, address + step);
        return address;
    case 4:
        address = read32(r) - step;
        write32(r, address);
        return address;
    case 5:
        address = read32(r);
        return address + fetch_offset();
    case 6:
        return indexed(read32(r));
    }
    switch (mode & 7) {
    case 0:
        return fetch_offset();
    case 1:
        return fetch32();
    case 2:
        address = pc;
        return address + fetch_offset();
    case 3:
        return indexed(pc);
    case 4: // the value follows the instruction
        address = size == 1 ? pc + 1 : pc;
        pc += size == 4 ? 4 : 2;
        return address;
    }
    fail("unsupported addressing mode %02x before %08x", mode, pc);
}

// ------------------------------------------------------------- Instructions

static uint32_t size_field(uint16_t instruction)
{
    uint32_t field = instruction >> 6 & 3;
    if (field == 3)
        illegal(instruction);
    return 1u << field;
}

static void clear_lowest_memory(void)
{
    // Programs must not depend on what they write through a null pointer.
    for (int i = 0; i < 64; i++)
        mem[i] = 0;
}

static void bit_instruction(uint16_t op)
{
    if ((op & 0x138) == 0x108)
        illegal(op); // movep
    uint32_t bit = op & 0x100 ? read32(data_reg(op >> 9)) : fetch16();
    uint32_t mode = op & 63, size = mode < 16 ? 4 : 1;
    uint32_t mask = 1u << bit % (size * 8);
    uint32_t address = effective_address(mode, size);
    uint32_t value = read_sized(size, address);
    flag_z = !(value & mask);
    switch (op >> 6 & 3) {
    case 0:
        return;
    case 1:
        value ^= mask;
        break;
    case 2:
        value &= ~mask;
        break;
    case 3:
        value |= mask;
        break;
    }
    write_sized(size, address, value);
}

static void range_check(uint16_t op)
{ // cmp2 and chk2
    uint32_t size = 1u << (op >> 9 & 3), mask = mask_of(size);
    uint16_t word = fetch16();
    uint32_t bounds = effective_address(op & 63, size);
    uint32_t value = read_sized(size, reg(word >> 12) + 4 - size), low = read_sized(size, bounds);
    uint32_t distance = (value - low) & mask, width = (read_sized(size, bounds + size) - low) & mask;
    flag_z = !distance || distance == width;
    flag_c = distance > width;
    if (flag_c && word & 0x800)
        fail("value out of range before %08x", pc);
}

static void immediate_instruction(uint16_t op)
{
    uint32_t size = size_field(op), mode = op & 63;
    uint32_t immediate = read_sized(size, effective_address(60, size));
    bool to_flags = mode == 60;
    uint32_t address = to_flags ? 0 : effective_address(mode, size);
    uint32_t value = to_flags ? get_flags() : read_sized(size, address);
    switch (op >> 9) {
    case 0:
        value |= immediate;
        set_logic(value, size);
        break;
    case 1:
        value &= immediate;
        set_logic(value, size);
        break;
    case 2:
        value = subtract(value, immediate, size);
        flag_x = flag_c;
        break;
    case 3:
        value = add(value, immediate, size);
        flag_x = flag_c;
        break;
    case 5:
        value ^= immediate;
        set_logic(value, size);
        break;
    case 6:
        subtract(value, immediate, size);
        return;
    default:
        illegal(op);
    }
    if (to_flags)
        set_flags((uint16_t)value);
    else
        write_sized(size, address, value);
}

static void move(uint16_t op)
{
    uint32_t size = op >> 12 == 1 ? 1 : op >> 12 == 2 ? 4 : 2;
    uint32_t mode = (op >> 3 & 0x38) | (op >> 9 & 7);
    uint32_t value = read_sized(size, effective_address(op & 63, size));
    if (mode >> 3 == 1) {
        write32(address_reg(mode), extend(size, value));
        return;
    }
    set_logic(value, size);
    write_sized(size, effective_address(mode, size), value);
}

static void decimal_instruction(uint16_t op)
{
    uint32_t mode = op & 8 ? 32 : 0; // registers or predecrement
    uint32_t from = effective_address(mode | (op & 7), 1);
    uint32_t to = effective_address(mode | (op >> 9 & 7), 1);
    int source = read8(from), value = read8(to), result;
    if (op & 0x4000) { // abcd
        result = (value & 15) + (source & 15) + flag_x;
        if (result > 9)
            result += 6;
        result += (value & 0xf0) + (source & 0xf0);
        flag_c = result > 0x99;
        if (flag_c)
            result -= 0xa0;
    } else { // sbcd
        result = (value & 15) - (source & 15) - flag_x;
        if (result < 0)
            result -= 6;
        result += (value & 0xf0) - (source & 0xf0);
        flag_c = result < 0;
        if (flag_c)
            result += 0xa0;
    }
    flag_x = flag_c;
    bool zero = flag_z;
    set_nz((uint32_t)result, 1);
    flag_z = flag_z && zero;
    write8(to, (uint8_t)result);
}

static void negate_with_extend(uint32_t address, uint32_t size)
{
    uint32_t value = read_sized(size, address), result = 0 - value - flag_x;
    flag_v = value & result & sign_of(size);
    flag_x = flag_c = (value & mask_of(size)) || flag_x;
    set_nz(result, size);
    write_sized(size, address, result);
}

static void long_multiply(uint16_t op)
{
    uint16_t word = fetch16();
    uint32_t factor = read32(effective_address(op & 63, 4));
    uint32_t to = data_reg(word >> 12), value = read32(to);
    bool is_signed = word & 0x800;
    uint64_t product = is_signed ? (uint64_t)((int64_t)(int32_t)factor * (int32_t)value) : (uint64_t)factor * value;
    uint32_t low = (uint32_t)product, high = product >> 32;
    set_nz(low, 4);
    flag_v = high != (is_signed && low >> 31 ? 0xffffffff : 0);
    flag_c = false;
    write32(to, low);
    if (word & 0x400) { // keep the upper half as well
        flag_n = high >> 31;
        flag_z = !product;
        flag_v = false;
        write32(data_reg(word), high);
    }
}

static void long_divide(uint16_t op)
{
    uint16_t word = fetch16();
    uint32_t divisor = read32(effective_address(op & 63, 4));
    uint32_t to = data_reg(word >> 12), rest = data_reg(word);
    if (!divisor)
        fail("division by zero before %08x", pc);
    bool is_signed = word & 0x800, is_wide = word & 0x400;
    uint64_t dividend = read32(to);
    if (is_wide)
        dividend |= (uint64_t)read32(rest) << 32;
    else if (is_signed)
        dividend = (uint64_t)(int64_t)(int32_t)dividend;

    uint64_t quotient, remainder;
    if (is_signed) {
        int64_t top = (int64_t)dividend, bottom = (int32_t)divisor;
        if (bottom == -1) { // the processor traps on the largest negative value
            quotient = 0 - dividend;
            remainder = 0;
        } else {
            quotient = (uint64_t)(top / bottom);
            remainder = (uint64_t)(top % bottom);
        }
        flag_v = is_wide && (int64_t)quotient != (int32_t)quotient;
    } else {
        quotient = dividend / divisor;
        remainder = dividend % divisor;
        flag_v = is_wide && quotient >> 32;
    }
    flag_c = false;
    if (flag_v)
        return;
    write32(to, (uint32_t)quotient);
    if (rest != to)
        write32(rest, (uint32_t)remainder);
    set_nz((uint32_t)quotient, 4);
}

static void move_registers(uint16_t op)
{
    uint32_t size = op & 64 ? 4 : 2, mode = op & 63;
    uint16_t which = fetch16();
    uint32_t count = (uint32_t)__builtin_popcount(which);
    uint32_t address = effective_address(mode, count * size);
    bool load = op & 0x400;
    for (uint32_t i = 0; i < 16; i++) {
        // Predecrement lists the registers in the opposite order.
        if (!(mode >> 3 == 4 ? which >> (15 - i) & 1 : which >> i & 1))
            continue;
        if (!load)
            write_sized(size, address, read_sized(size, reg(i) + 4 - size));
        else if (!(mode >> 3 == 3 && i == (mode & 7) + 8)) // keep the updated address
            write32(reg(i), extend(size, read_sized(size, address)));
        address += size;
    }
}

static void link_frame(uint32_t n, uint32_t offset)
{
    push32(read32(address_reg(n)));
    uint32_t top = read32(SP);
    write32(address_reg(n), top);
    write32(SP, top + offset);
}

static void miscellaneous(uint16_t op)
{
    uint32_t mode = op & 63, size, address, value;

    if ((op & 0x1c0) == 0x1c0 && (op & 0xff8) != 0x9c0) { // lea
        address = effective_address(mode, 4);
        write32(address_reg(op >> 9), address);
        return;
    }
    if (op & 0x100) {
        if ((op & 0xff8) == 0x9c0) { // extb.l
            value = extend(1, read8(data_part(op, 1)));
            set_logic(value, 4);
            write32(data_reg(op), value);
            return;
        }
        if (op & 0x40)
            illegal(op);
        size = op & 0x80 ? 2 : 4; // chk
        int32_t limit = (int32_t)extend(size, read_sized(size, effective_address(mode, size)));
        int32_t index = (int32_t)extend(size, read_sized(size, data_part(op >> 9, size)));
        if (index < 0 || index > limit)
            fail("value out of range before %08x", pc);
        return;
    }
    switch (op >> 6 & 63) {
    case 3: // move from the status register
        write16(effective_address(mode, 2), get_flags());
        return;
    case 19: // move to the condition codes
    case 27:
        set_flags((uint16_t)read_sized(2, effective_address(mode, 2)));
        return;
    }
    switch (op >> 8 & 15) {
    case 0:
        size = size_field(op);
        negate_with_extend(effective_address(mode, size), size);
        return;
    case 2: // clr
        size = size_field(op);
        address = effective_address(mode, size);
        set_logic(0, size);
        write_sized(size, address, 0);
        return;
    case 4: // neg
        size = size_field(op);
        address = effective_address(mode, size);
        value = subtract(0, read_sized(size, address), size);
        flag_x = flag_c;
        write_sized(size, address, value);
        return;
    case 6: // not
        size = size_field(op);
        address = effective_address(mode, size);
        value = ~read_sized(size, address);
        set_logic(value, size);
        write_sized(size, address, value);
        return;
    case 8:
        if ((op & 0xff8) == 0x808) { // link.l
            link_frame(op, fetch32());
        } else if ((op & 0xff8) == 0x840) { // swap
            value = read32(data_reg(op));
            value = value >> 16 | value << 16;
            set_logic(value, 4);
            write32(data_reg(op), value);
        } else if ((op & 0xfc0) == 0x840) { // pea
            push32(effective_address(mode, 4));
        } else if ((op & 0xff8) == 0x880) { // ext.w
            value = extend(1, read8(data_part(op, 1)));
            set_logic(value, 2);
            write16(data_part(op, 2), (uint16_t)value);
        } else if ((op & 0xff8) == 0x8c0) { // ext.l
            value = extend(2, read16(data_part(op, 2)));
            set_logic(value, 4);
            write32(data_reg(op), value);
        } else if ((op & 0xf80) == 0x880) {
            move_registers(op);
        } else {
            illegal(op); // nbcd
        }
        return;
    case 10: // tst and tas
        size = (op >> 6 & 3) == 3 ? 1 : size_field(op);
        address = effective_address(mode, size);
        value = read_sized(size, address);
        set_logic(value, size);
        if ((op >> 6 & 3) == 3)
            write8(address, (uint8_t)(value | 0x80));
        return;
    case 12:
        if (op & 0x80)
            move_registers(op);
        else if (op & 0x40)
            long_divide(op);
        else
            long_multiply(op);
        return;
    case 14:
        if ((op & 0xf80) == 0xe80) { // jsr and jmp
            address = effective_address(mode, 4);
            if (!(op & 0x40)) {
                clear_lowest_memory();
                push32(pc);
            }
            pc = address;
        } else if ((op & 0xff8) == 0xe50) {
            link_frame(op, fetch_offset());
        } else if ((op & 0xff8) == 0xe58) { // unlk
            write32(SP, read32(address_reg(op)));
            value = pop32();
            write32(address_reg(op), value);
        } else if (op == 0x4e71) { // nop
        } else if (op == 0x4e74) { // rtd
            clear_lowest_memory();
            value = fetch_offset();
            pc = pop32();
            drop(value);
        } else if (op == 0x4e75) { // rts
            clear_lowest_memory();
            pc = pop32();
        } else if (op == 0x4e77) { // rtr
            set_flags(pop16());
            pc = pop32();
        } else {
            illegal(op);
        }
        return;
    }
    illegal(op);
}

static void quick_instruction(uint16_t op)
{
    uint32_t kind = op >> 3 & 7;
    if ((op >> 6 & 3) != 3) { // addq and subq
        bool to_address = kind == 1;
        uint32_t size = to_address ? 4 : size_field(op);
        uint32_t amount = op >> 9 & 7 ? op >> 9 & 7 : 8;
        uint32_t address = effective_address(op & 63, size);
        uint32_t value = read_sized(size, address);
        if (to_address) {
            write32(address, op & 0x100 ? value - amount : value + amount);
            return;
        }
        value = op & 0x100 ? subtract(value, amount, size) : add(value, amount, size);
        flag_x = flag_c;
        write_sized(size, address, value);
    } else if (kind == 1) { // dbcc
        uint32_t target = pc;
        target += fetch_offset();
        if (condition(op >> 8 & 15))
            return;
        uint16_t counter = read16(data_part(op, 2)) - 1;
        write16(data_part(op, 2), counter);
        if (counter != 0xffff)
            pc = target;
    } else { // scc
        uint32_t address = effective_address(op & 63, 1);
        write8(address, condition(op >> 8 & 15) ? 0xff : 0);
    }
}

static void branch(uint16_t op)
{
    uint32_t target = pc, code = op >> 8 & 15;
    uint8_t offset = (uint8_t)op;
    target += offset == 0 ? fetch_offset() : offset == 0xff ? fetch32() : extend(1, offset);
    if (code == 1) { // bsr
        clear_lowest_memory();
        push32(pc);
    } else if (!condition(code)) {
        return;
    }
    pc = target;
}

static void word_divide(uint16_t op)
{
    uint32_t divisor = read16(effective_address(op & 63, 2));
    uint32_t to = data_reg(op >> 9), dividend = read32(to), quotient, remainder;
    if (!divisor)
        fail("division by zero before %08x", pc);
    if (op & 0x100) {
        int64_t top = (int32_t)dividend, bottom = (int16_t)divisor;
        quotient = (uint32_t)(top / bottom);
        remainder = (uint32_t)(top % bottom);
    } else {
        quotient = dividend / divisor;
        remainder = dividend % divisor;
    }
    set_logic(quotient, 2);
    flag_v = op & 0x100 ? quotient != extend(2, quotient) : quotient >> 16;
    write32(to, remainder << 16 | (quotient & 0xffff));
}

static void word_multiply(uint16_t op)
{
    uint32_t factor = read16(effective_address(op & 63, 2)), to = data_reg(op >> 9);
    uint32_t value = read16(to + 2);
    if (op & 0x100)
        value = (uint32_t)((int32_t)(int16_t)value * (int16_t)factor);
    else
        value *= factor;
    set_logic(value, 4);
    write32(to, value);
}

// and, or: one side is always a data register
static void logic_instruction(uint16_t op)
{
    uint32_t size = size_field(op);
    uint32_t address = effective_address(op & 63, size), r = data_part(op >> 9, size);
    uint32_t a = read_sized(size, address), b = read_sized(size, r);
    uint32_t value = op & 0x4000 ? a & b : a | b;
    set_logic(value, size);
    write_sized(size, op & 0x100 ? address : r, value);
}

static void sum_instruction(uint16_t op)
{
    bool is_add = op & 0x4000;
    if ((op & 0xc0) == 0xc0) { // adda and suba
        uint32_t size = op & 0x100 ? 4 : 2, r = address_reg(op >> 9);
        uint32_t amount = extend(size, read_sized(size, effective_address(op & 63, size)));
        write32(r, is_add ? read32(r) + amount : read32(r) - amount);
        return;
    }
    uint32_t size = size_field(op);
    if ((op & 0x130) == 0x100) { // addx and subx
        uint32_t mode = op & 8 ? 32 : 0;
        uint32_t from = effective_address(mode | (op & 7), size);
        uint32_t to = effective_address(mode | (op >> 9 & 7), size);
        uint32_t a = read_sized(size, to), b = read_sized(size, from), value;
        uint32_t sign = sign_of(size);
        if (is_add) {
            value = a + b + flag_x;
            flag_v = ~(a ^ b) & (a ^ value) & sign;
            flag_c = ((uint64_t)a + b + flag_x) >> size * 8 & 1;
        } else {
            value = a - b - flag_x;
            flag_v = (a ^ b) & (a ^ value) & sign;
            flag_c = ((uint64_t)a - b - flag_x) >> size * 8 & 1;
        }
        flag_x = flag_c;
        bool zero = flag_z;
        set_nz(value, size);
        flag_z = flag_z && zero;
        write_sized(size, to, value);
        return;
    }
    uint32_t address = effective_address(op & 63, size), r = data_part(op >> 9, size);
    uint32_t to = op & 0x100 ? address : r, from = op & 0x100 ? r : address;
    uint32_t a = read_sized(size, to), b = read_sized(size, from);
    uint32_t value = is_add ? add(a, b, size) : subtract(a, b, size);
    flag_x = flag_c;
    write_sized(size, to, value);
}

static void compare_instruction(uint16_t op)
{
    if ((op & 0xc0) == 0xc0) { // cmpa
        uint32_t size = op & 0x100 ? 4 : 2;
        uint32_t value = extend(size, read_sized(size, effective_address(op & 63, size)));
        subtract(read32(address_reg(op >> 9)), value, 4);
        return;
    }
    uint32_t size = size_field(op), r = data_part(op >> 9, size);
    if (!(op & 0x100)) { // cmp
        uint32_t value = read_sized(size, effective_address(op & 63, size));
        subtract(read_sized(size, r), value, size);
    } else if ((op & 0x38) == 8) { // cmpm
        uint32_t from = effective_address(24 | (op & 7), size);
        uint32_t to = effective_address(24 | (op >> 9 & 7), size);
        subtract(read_sized(size, to), read_sized(size, from), size);
    } else { // eor
        uint32_t address = effective_address(op & 63, size);
        uint32_t value = read_sized(size, address) ^ read_sized(size, r);
        set_logic(value, size);
        write_sized(size, address, value);
    }
}

static void exchange(uint16_t op)
{
    uint32_t a = data_reg(op >> 9), b = data_reg(op);
    if ((op & 0x1f8) == 0x148)
        a = address_reg(op >> 9);
    if (op & 8)
        b = address_reg(op);
    uint32_t value = read32(a);
    write32(a, read32(b));
    write32(b, value);
}

static void shift(uint16_t op)
{
    uint32_t size, kind, address, count;
    if ((op >> 6 & 3) == 3) { // one bit of a word in memory
        size = 2;
        kind = op >> 9 & 3;
        address = effective_address(op & 63, 2);
        count = 1;
    } else {
        size = size_field(op);
        kind = op >> 3 & 3;
        address = data_part(op, size);
        count = op >> 9 & 7;
        if (op & 0x20)
            count = read8(data_part(count, 1)) & 63;
        else if (!count)
            count = 8;
    }
    enum { ARITHMETIC, LOGICAL, ROTATE_EXTENDED, ROTATE };
    uint32_t value = read_sized(size, address), top = sign_of(size), mask = mask_of(size);
    flag_v = flag_c = false;
    for (; count; count--) {
        bool in = false;
        if (op & 0x100) { // left
            flag_c = value & top;
            if (kind == ROTATE_EXTENDED)
                in = flag_x;
            if (kind == ROTATE)
                in = flag_c;
            uint32_t next = (value << 1 | in) & mask;
            if (kind == ARITHMETIC && (next ^ value) & top)
                flag_v = true;
            value = next;
        } else {
            flag_c = value & 1;
            if (kind == ARITHMETIC)
                in = value & top;
            if (kind == ROTATE_EXTENDED)
                in = flag_x;
            if (kind == ROTATE)
                in = flag_c;
            value = value >> 1 | (in ? top : 0);
        }
        if (kind != ROTATE)
            flag_x = flag_c;
    }
    set_nz(value, size);
    write_sized(size, address, value);
}

static void bit_field(uint16_t op)
{
    uint16_t word = fetch16();
    uint32_t mode = op & 63, r = data_reg(word >> 12);
    bool in_register = mode < 16;
    uint32_t base = effective_address(mode, 4);
    int32_t offset = word & 0x800 ? (int32_t)read32(data_reg(word >> 6)) : word >> 6 & 31;
    uint32_t width = (word & 0x20 ? read32(data_reg(word)) : word) & 31;
    if (!width)
        width = 32;
    int32_t given_offset = offset;

    // Read eight bytes, so the field cannot pass their end. A field in a
    // register wraps around instead.
    uint64_t whole;
    uint32_t from;
    if (in_register) {
        from = offset & 31;
        whole = (uint64_t)read32(base) << 32 | read32(base);
    } else {
        int64_t position = (int64_t)base * 8 + offset;
        base = (uint32_t)(position >> 3) & ~3u;
        from = position & 31;
        whole = read64(base);
    }
    uint32_t down = 64 - width - from;
    uint64_t mask = (((uint64_t)1 << width) - 1) << down;
    uint32_t field = (uint32_t)((whole & mask) >> down);
    flag_n = field >> (width - 1) & 1;
    flag_z = !field;
    flag_v = flag_c = false;

    switch (op >> 8 & 7) {
    case 0:
        return; // bftst
    case 1:
        write32(r, field);
        return; // bfextu
    case 2:
        field = ~field;
        break; // bfchg
    case 3:    // bfexts
        write32(r, flag_n && width < 32 ? field | ~0u << width : field);
        return;
    case 4:
        field = 0;
        break; // bfclr
    case 5: {  // bfffo
        uint32_t first = 0;
        while (first < width && !(field >> (width - 1 - first) & 1))
            first++;
        write32(r, (uint32_t)given_offset + first);
        return;
    }
    case 6:
        field = ~0u;
        break; // bfset
    case 7:    // bfins sets the flags for the new value
        field = read32(r);
        flag_n = field >> (width - 1) & 1;
        flag_z = !(field & mask >> down);
        break;
    }
    uint64_t value = (uint64_t)field << down & mask;
    if (in_register) {
        uint32_t new_mask = (uint32_t)(mask | mask >> 32), new_value = (uint32_t)(value | value >> 32);
        write32(base, (read32(base) & ~new_mask) | new_value);
    } else {
        write64(base, (whole & ~mask) | value);
    }
}

static void step(void)
{
    uint16_t op = fetch16();
    switch (op >> 12) {
    case 0:
        if (op & 0x100 || op >> 9 == 4)
            bit_instruction(op);
        else if ((op & 0xf9c0) == 0xc0)
            range_check(op);
        else
            immediate_instruction(op);
        break;
    case 1:
    case 2:
    case 3:
        move(op);
        break;
    case 4:
        miscellaneous(op);
        break;
    case 5:
        quick_instruction(op);
        break;
    case 6:
        branch(op);
        break;
    case 7: // moveq
        set_logic(extend(1, op), 4);
        write32(data_reg(op >> 9), extend(1, op));
        break;
    case 8:
        if ((op & 0xc0) == 0xc0)
            word_divide(op);
        else if ((op & 0x1f0) == 0x100)
            decimal_instruction(op);
        else if ((op & 0x130) == 0x100)
            illegal(op); // pack and unpk
        else
            logic_instruction(op);
        break;
    case 9:
    case 13:
        sum_instruction(op);
        break;
    case 10:
        call_trap(op);
        break;
    case 11:
        compare_instruction(op);
        break;
    case 12:
        if ((op & 0xc0) == 0xc0)
            word_multiply(op);
        else if ((op & 0x1f0) == 0x100)
            decimal_instruction(op);
        else if ((op & 0x130) == 0x100)
            exchange(op);
        else
            logic_instruction(op);
        break;
    case 14:
        if ((op & 0x8c0) == 0x8c0)
            bit_field(op);
        else
            shift(op);
        break;
    case 15:
        call_native(op);
        break;
    }
}

void run(uint32_t address)
{
    static uint16_t instructions;
    uint32_t caller = pc;
    push32(RETURN_ADDRESS);
    pc = address;
    while (pc < RETURN_ADDRESS) {
        if (!++instructions)
            write32(LM_TICKS, read32(LM_TICKS) + 1);
        step();
    }
    if (pc != RETURN_ADDRESS)
        fail("the program jumped to %08x", pc);
    pc = caller;
}
