// Apple's floating point package (SANE), with the operations that a compiler
// needs for its constants. It repeats the original's rounding, including its
// mistake in single precision, because the results end up in the game.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <string.h>

typedef struct {
    bool sign;
    int32_t exponent;
    uint64_t mantissa;
} Number;

typedef struct {
    uint64_t mantissa;
    uint16_t rest; // the bits that were shifted out, the lowest ones combined
} Shifted;

enum { EXTENDED, DOUBLE, SINGLE, INT16 = 4, INT32, COMP };
enum { NEAREST, UPWARD, DOWNWARD, TOWARD_ZERO };
enum { ADD = 0, SUBTRACT = 2, MULTIPLY = 4, DIVIDE = 6, COMPARE = 8, COMPARE_ORDERED = 10, TO_EXTENDED = 14, FROM_EXTENDED = 16 };
enum { INVALID = 0x100, UNDERFLOW = 0x200, OVERFLOW = 0x400, BY_ZERO = 0x800, INEXACT = 0x1000, ROUNDED_UP = 0x80 };
enum { INFINITE = 0x7fff, BIAS = 0x3fff, INTEGER = BIAS + 63 };

static const uint64_t TOP = (uint64_t)1 << 63, QUIET = (uint64_t)1 << 62;
static uint16_t raised; // exceptions from the operation in progress

static uint16_t state(void)
{
    return read16(LM_SANE_STATE);
}
static void set_state(uint32_t value)
{
    write16(LM_SANE_STATE, (uint16_t)value);
}
static int rounding(void)
{
    return state() >> 13 & 3;
}
static int precision(void)
{
    return state() >> 5 & 3;
}

static bool is_zero(Number n)
{
    return n.exponent != INFINITE && !n.mantissa;
}
static bool is_infinite(Number n)
{
    return n.exponent == INFINITE && !n.mantissa;
}
static bool is_nan(Number n)
{
    return n.exponent == INFINITE && n.mantissa;
}

static Number not_a_number(bool sign, int code)
{
    raised |= INVALID;
    return (Number) { sign, INFINITE, QUIET | (uint64_t)code << 48 };
}

// ------------------------------------------------------------------ Rounding

static Shifted shift_right(int count, uint64_t mantissa, uint16_t rest)
{
    if (count > 66)
        count = 66;
    while (count-- > 0) {
        if (rest & 1)
            rest |= 0x1ff;
        rest = rest >> 1 | (mantissa & 1 ? 0x8000 : 0);
        mantissa >>= 1;
    }
    return (Shifted) { mantissa, rest };
}

static bool round_up(bool sign, bool odd, uint16_t rest)
{
    if (!rest)
        return false;
    raised |= INEXACT;
    switch (rounding()) {
    case NEAREST:
        return rest > 0x8000 || (rest == 0x8000 && odd);
    case UPWARD:
        return !sign;
    case DOWNWARD:
        return sign;
    default:
        return false;
    }
}

static Number round_number(Number n, uint16_t rest, int precision)
{
    static const int32_t lowest[] = { 0, 0x3c01, 0x3f81 }, highest[] = { 0x7ffe, 0x43fe, 0x407e };
    static const int unused[] = { 0, 11, 40 };
    if (precision > SINGLE)
        precision = SINGLE;
    int extra = unused[precision];
    uint64_t unit = (uint64_t)1 << extra;

    if (n.exponent < lowest[precision]) {
        raised |= UNDERFLOW;
        Shifted s = shift_right(lowest[precision] - n.exponent, n.mantissa, rest);
        n = (Number) { n.sign, lowest[precision], s.mantissa };
        rest = s.rest;
    }
    if (precision == SINGLE) { // the original combines these bits wrongly
        if (n.mantissa & 0xffffffff)
            rest |= 0xff;
        rest = rest >> 1 | (n.mantissa >> 32 & 0x80 ? 0x8000 : 0) | (n.mantissa >> 31 & 0xfe);
    } else {
        rest = shift_right(extra, n.mantissa, rest).rest;
    }
    n.mantissa &= ~(unit - 1);

    if (!rest)
        raised &= ~UNDERFLOW;
    if (round_up(n.sign, n.mantissa & unit, rest)) {
        n.mantissa += unit;
        if (!n.mantissa) {
            n.mantissa = TOP;
            n.exponent++;
        }
        set_state(state() | ROUNDED_UP);
    }
    if (n.exponent > highest[precision]) {
        raised |= INEXACT | OVERFLOW;
        int mode = rounding();
        if (mode == NEAREST || (mode == UPWARD && !n.sign) || (mode == DOWNWARD && n.sign))
            return (Number) { n.sign, INFINITE, 0 };
        return (Number) { n.sign, highest[precision], ~(unit - 1) };
    }
    return n;
}

static Number normalize_and_round(Number n, uint16_t rest)
{
    while (!(n.mantissa & TOP)) {
        n.exponent--;
        n.mantissa = n.mantissa << 1 | rest >> 15;
        rest <<= 1;
    }
    return round_number(n, rest, precision());
}

// ---------------------------------------------------------------- Arithmetic

static Number add(Number a, Number b)
{
    if (is_infinite(a) || is_infinite(b)) {
        if (is_infinite(a) && is_infinite(b) && a.sign != b.sign)
            return not_a_number(b.sign, 2);
        return is_infinite(a) ? a : b;
    }
    if (is_zero(a) && is_zero(b)) {
        if (a.sign != b.sign)
            a.sign = rounding() == DOWNWARD;
        return a;
    }
    if (is_zero(a) || is_zero(b))
        return round_number(is_zero(a) ? b : a, 0, precision());

    if (a.exponent > b.exponent) {
        Number swap = a;
        a = b;
        b = swap;
    }
    Shifted s = shift_right(b.exponent - a.exponent, a.mantissa, 0);
    if (a.sign == b.sign) {
        b.mantissa += s.mantissa;
        if (b.mantissa < s.mantissa) {
            b.exponent++;
            s = shift_right(1, b.mantissa, s.rest);
            b.mantissa = s.mantissa | TOP;
        }
        return round_number(b, s.rest, precision());
    }
    if (s.mantissa == b.mantissa)
        return (Number) { rounding() == DOWNWARD, 0, 0 };
    if (s.mantissa > b.mantissa)
        return normalize_and_round((Number) { a.sign, b.exponent, s.mantissa - b.mantissa }, s.rest);
    b.mantissa -= s.mantissa + (s.rest != 0);
    return normalize_and_round(b, (uint16_t)-s.rest);
}

static Number multiply(Number a, Number b)
{
    bool sign = a.sign != b.sign;
    if (is_infinite(a) || is_infinite(b))
        return is_zero(a) || is_zero(b) ? not_a_number(sign, 8) : (Number) { sign, INFINITE, 0 };
    if (is_zero(a) || is_zero(b))
        return (Number) { sign, 0, 0 };
    unsigned __int128 product = (unsigned __int128)a.mantissa * b.mantissa;
    uint64_t low = (uint64_t)product;
    uint16_t rest = (low >> 48 & 0xff00) | (low << 8 ? 0xff : 0);
    return normalize_and_round((Number) { sign, a.exponent + b.exponent - BIAS + 1, product >> 64 }, rest);
}

static Number divide(Number a, Number b)
{
    bool sign = a.sign != b.sign;
    if ((is_infinite(a) && is_infinite(b)) || (is_zero(a) && is_zero(b)))
        return not_a_number(sign, 4);
    if (is_infinite(a))
        return (Number) { sign, INFINITE, 0 };
    if (is_zero(a) || is_infinite(b))
        return (Number) { sign, 0, 0 };
    if (is_zero(b)) {
        raised |= BY_ZERO;
        return (Number) { sign, INFINITE, 0 };
    }
    // Single precision stops after half the bits.
    bool is_single = precision() >= SINGLE, smaller = a.mantissa < b.mantissa;
    int bits = (is_single ? 33 : 65) + smaller;
    uint64_t quotient = 0;
    unsigned __int128 remainder = a.mantissa;
    for (int i = 0; i < bits; i++) {
        if (i)
            remainder <<= 1;
        quotient <<= 1;
        if (remainder >= b.mantissa) {
            remainder -= b.mantissa;
            quotient |= 1;
        }
    }
    if (is_single)
        quotient <<= 32;
    uint16_t rest = (quotient & 1 ? 0x8000 : 0) | (remainder ? 0xff : 0);
    return round_number((Number) { sign, a.exponent - b.exponent + BIAS - smaller, quotient >> 1 | TOP }, rest, precision());
}

// The condition codes of a comparison
static uint16_t compare(Number a, Number b)
{
    enum { LESS = 0x19, EQUAL = 4, GREATER = 0 };
    if (is_zero(a) && is_zero(b))
        return EQUAL;
    if (a.sign != b.sign)
        return a.sign ? LESS : GREATER;
    if (is_zero(a))
        a.exponent = INT32_MIN;
    if (is_zero(b))
        b.exponent = INT32_MIN;
    if (a.exponent == b.exponent && a.mantissa == b.mantissa)
        return EQUAL;
    bool smaller = a.exponent != b.exponent ? a.exponent < b.exponent : a.mantissa < b.mantissa;
    return smaller != a.sign ? LESS : GREATER;
}

static Number to_integer(Number n, int format)
{
    static const uint64_t limits[] = { 0x8000, 0x80000000, (uint64_t)1 << 63 };
    uint64_t limit = limits[format - INT16];
    if (is_zero(n))
        return n;
    if (n.exponent < INTEGER) {
        Shifted s = shift_right(INTEGER - n.exponent, n.mantissa, 0);
        bool up = round_up(n.sign, s.mantissa & 1, s.rest);
        n.mantissa = s.mantissa + up;
        if (up)
            set_state(state() | ROUNDED_UP);
        // The lowest number of the widest format is reserved.
        if (n.mantissa < limit || (n.mantissa == limit && n.sign && format != COMP)) {
            if (n.sign)
                n.mantissa = 0 - n.mantissa;
            return n;
        }
    }
    raised = (raised & ~INEXACT) | INVALID;
    n.mantissa = limit;
    return n;
}

// Give a value that is not a number the form its destination can hold.
static Number limit_nan(Number n, int format, int precision)
{
    if (format >= INT16) {
        n.mantissa = format == INT16 ? 0x8000 : format == INT32 ? 0x80000000 : TOP;
        if (format != COMP)
            raised |= INVALID;
        return n;
    }
    if (precision)
        n.mantissa &= precision == DOUBLE ? ~(uint64_t)0x7ff : ~(((uint64_t)1 << 40) - 1);
    if (!(n.mantissa & ~QUIET))
        n.mantissa = (uint64_t)0x4015 << 48;
    n.mantissa |= QUIET;
    return n;
}

// Restore a number that was stored without its highest bit set.
static Number normalize(Number n)
{
    if (is_nan(n)) {
        if (!(n.mantissa & QUIET))
            raised |= INVALID;
        n.mantissa |= QUIET;
    } else if (is_zero(n)) {
        n.exponent = 0;
    } else if (!is_infinite(n)) {
        for (; !(n.mantissa & TOP); n.exponent--)
            n.mantissa <<= 1;
    }
    return n;
}

static Number operate(int operation, Number a, Number b)
{
    set_state(state() & ~ROUNDED_UP);
    raised = 0;
    a = normalize(a);
    b = normalize(b);
    Number result;
    if (is_nan(a) || is_nan(b)) {
        const uint64_t code = (uint64_t)0xff << 48;
        bool second = is_nan(b) && (!is_nan(a) || (b.mantissa & code) >= (a.mantissa & code));
        result = limit_nan(second ? b : a, EXTENDED, precision());
    } else {
        if (operation == SUBTRACT)
            b.sign = !b.sign;
        result = operation == MULTIPLY ? multiply(a, b) : operation == DIVIDE ? divide(a, b) : add(a, b);
    }
    set_state(state() | raised);
    if (result.exponent < 0)
        fail("number out of range before %08x", pc);
    return result;
}

static Number convert(Number n, int format)
{
    set_state(state() & ~ROUNDED_UP);
    raised = 0;
    n = normalize(n);
    if (is_nan(n))
        n = limit_nan(n, format, format & 3);
    else if (format >= INT16)
        n = to_integer(n, format);
    else if (!is_zero(n) && !is_infinite(n))
        n = round_number(n, 0, format);
    set_state(state() | raised);
    return n;
}

// ---------------------------------------------------------- Decimal constants

typedef struct {
    int exponent, error; // the error is the direction in which it was rounded
    Number value;
} Power;

// The original's table of powers of ten. Most large ones are not exact.
static const Power large_powers[] = {
    { 3296, +1, { 0, 0x6ac4, 0x86d48d6626c27eec } },
    { 1648, +1, { 0, 0x5561, 0xb9c94b7fa8d76515 } },
    {  824, +1, { 0, 0x4ab0, 0x9a35b24641d05953 } },
    {  412, +1, { 0, 0x4557, 0xc6b0a096a95202be } },
    {  206, -1, { 0, 0x42ab, 0x9f79a169bd203e41 } },
    {  108, +1, { 0, 0x4165, 0xda01ee641a708dea } },
    {   55, +1, { 0, 0x40b5, 0xd0cf4b50cfe20766 } },
    {   27,  0, { 0, 0x4058, 0xcecb8f27f4200f3a } },
    {   14,  0, { 0, 0x402d, 0xb5e620f480000000 } },
};

static Number power_of_ten(int exponent)
{
    if (exponent < 0)
        exponent = -exponent;
    if (exponent > 5000)
        exponent = 5000;
    Number product;
    bool any = false;
    for (int i = 0; i < 9 && exponent >= (any ? 0 : 15); i++) {
        const Power *power = &large_powers[i];
        if (exponent < power->exponent)
            continue;
        exponent -= power->exponent;
        Number value = power->value;
        if (power->error) {
            set_state(state() | INEXACT);
            if (power->error > 0 && rounding() >= DOWNWARD)
                value.mantissa--;
            if (power->error < 0 && rounding() == UPWARD)
                value.mantissa++;
        }
        product = any ? operate(MULTIPLY, product, value) : value;
        any = true;
    }
    uint64_t small = 1;
    while (exponent--)
        small *= 10;
    Number value = { 0, INTEGER, small };
    while (!(value.mantissa & TOP))
        value.mantissa <<= 1, value.exponent--;
    return any ? operate(MULTIPLY, product, value) : value;
}

static Number scale(Number n, int exponent, bool inexact)
{
    // Choose the rounding of the power so that both errors add up in the
    // direction that was asked for.
    static const uint8_t modes[4][4] = {
        // sign of the number and the exponent
        { NEAREST,   UPWARD, DOWNWARD, DOWNWARD },
        { NEAREST, DOWNWARD,   UPWARD,   UPWARD },
        { NEAREST, DOWNWARD,   UPWARD, DOWNWARD },
        { NEAREST,   UPWARD, DOWNWARD,   UPWARD },
    };
    uint16_t old = state();
    set_state((uint32_t)modes[n.sign * 2 + (exponent < 0)][old >> 13 & 3] << 13 | (old & 0xff));
    Number power = power_of_ten(exponent);
    set_state(state() | TOWARD_ZERO << 13);
    n = operate(exponent < 0 ? DIVIDE : MULTIPLY, n, power);
    if (state() & INEXACT)
        inexact = true;
    set_state((old & 0xff00) | (state() & 0x1fff));
    if (!inexact)
        return n;
    set_state(state() | INEXACT);
    if (rounding() == NEAREST) {
        // Mark the last bit, so that the next rounding sees more follows.
        if (n.exponent != INFINITE)
            n.mantissa |= 1;
    } else if (rounding() != TOWARD_ZERO) {
        n = operate(ADD, n, (Number) { n.sign, n.exponent ? n.exponent - 1 : 0, 1 });
    }
    return n;
}

static Number from_decimal(uint32_t record, int format)
{
    bool sign = read8(record);
    int exponent = (int16_t)read16(record + 2);
    MacString digits = read_string(record + 4);
    if (!digits.size || digits.data[0] == '0')
        return (Number) { sign, 0, 0 };
    if (digits.data[0] == 'I')
        return (Number) { sign, INFINITE, 0 };
    if (digits.data[0] == 'N')
        return (Number) { sign, INFINITE, (uint64_t)0x4011 << 48 };
    bool inexact = digits.size > 19 && digits.data[19] & 15;
    if (digits.size > 19)
        digits.size = 19;
    Number n = { sign, INTEGER, 0 };
    for (int i = 0; i < digits.size; i++)
        n.mantissa = n.mantissa * 10 + (digits.data[i] & 15);
    for (int i = digits.size; i < 19 && exponent > 27; i++, exponent--)
        n.mantissa *= 10;

    // Some of the game was compiled where extended constants were rounded
    // only once. Every significand of 19 digits and every power up to 10^27
    // fits exactly, so one operation gives the nearest value.
    if (environment("MPS_NEAREST") && format == EXTENDED && !inexact && exponent >= -27 && exponent <= 27 && !(state() & 0x6060))
        return operate(exponent < 0 ? DIVIDE : MULTIPLY, n, power_of_ten(exponent));
    return scale(n, exponent, inexact);
}

// -------------------------------------------------------------------- Memory

static Number load(uint32_t address, int format)
{
    Number n;
    int64_t integer;
    uint64_t bits;
    switch (format) {
    case EXTENDED:
        bits = read16(address);
        n = (Number) { bits >> 15, bits & 0x7fff, read64(address + 2) };
        if (n.exponent == INFINITE)
            n.mantissa &= ~TOP;
        return n;
    case DOUBLE:
        bits = read64(address);
        n = (Number) { bits >> 63, bits >> 52 & 0x7ff, bits << 11 & ~TOP };
        if (n.exponent == 0x7ff)
            n.exponent = INFINITE;
        else if (n.exponent)
            n.exponent += 0x3c00, n.mantissa |= TOP;
        else
            n.exponent = 0x3c01;
        return n;
    case SINGLE:
        bits = read32(address);
        n = (Number) { bits >> 31, bits >> 23 & 0xff, bits << 40 & ~TOP };
        if (n.exponent == 0xff)
            n.exponent = INFINITE;
        else if (n.exponent)
            n.exponent += 0x3f80, n.mantissa |= TOP;
        else
            n.exponent = 0x3f81;
        return n;
    case INT16:
        integer = (int16_t)read16(address);
        break;
    case INT32:
        integer = (int32_t)read32(address);
        break;
    default:
        integer = (int64_t)read64(address);
        if (integer == INT64_MIN)
            return (Number) { 0, INFINITE, (uint64_t)0x4014 << 48 };
    }
    return (Number) { integer < 0, INTEGER, integer < 0 ? 0 - (uint64_t)integer : (uint64_t)integer };
}

static void store(uint32_t address, int format, Number n)
{
    if (format == EXTENDED) {
        if (raised & UNDERFLOW)
            while (n.mantissa && n.exponent && n.exponent != INFINITE && !(n.mantissa & TOP))
                n.exponent--, n.mantissa <<= 1;
        if (raised & UNDERFLOW && !n.mantissa && n.exponent != INFINITE)
            n.exponent = 0;
        write16(address, (uint16_t)(n.sign << 15 | n.exponent));
        write64(address + 2, n.mantissa);
    } else if (format == INT16) {
        write16(address, (uint16_t)n.mantissa);
    } else if (format == INT32) {
        write32(address, (uint32_t)n.mantissa);
    } else if (format == COMP) {
        write64(address, n.mantissa);
    } else {
        bool is_double = format == DOUBLE;
        uint64_t exponent;
        if (n.exponent == INFINITE)
            exponent = is_double ? 0x7ff : 0xff;
        else if (!(n.mantissa & TOP))
            exponent = 0; // too small for the format
        else
            exponent = (uint64_t)(n.exponent - (is_double ? 0x3c00 : 0x3f80));
        uint64_t fraction = n.mantissa & ~TOP;
        if (is_double)
            write64(address, (uint64_t)n.sign << 63 | exponent << 52 | fraction >> 11);
        else
            write32(address, (uint32_t)((uint64_t)n.sign << 31 | exponent << 23 | fraction >> 40));
    }
}

// -------------------------------------------------------------- System call

static void floating_point(void)
{
    uint32_t stack = read32(SP);
    uint16_t word = read16(stack), codes = 0;
    int operation = word & 31, format = word >> 11 & 7, arguments = 2;
    uint32_t first = read32(stack + 2), second = read32(stack + 6);
    if (word & ~0x381f || format == 3 || format == 7)
        fail("unknown arithmetic call %04x", word);
    raised = 0;
    switch (operation) {
    case ADD:
    case SUBTRACT:
    case MULTIPLY:
    case DIVIDE:
        store(first, EXTENDED, operate(operation, load(first, EXTENDED), load(second, format)));
        break;
    case COMPARE:
    case COMPARE_ORDERED: {
        set_state(state() & ~ROUNDED_UP);
        Number a = normalize(load(first, EXTENDED)), b = normalize(load(second, format));
        bool unordered = is_nan(a) || is_nan(b);
        if (unordered && operation == COMPARE_ORDERED)
            raised |= INVALID;
        codes = unordered ? 2 : compare(a, b);
        set_state(state() | raised);
        break;
    }
    case TO_EXTENDED:
        store(first, EXTENDED, convert(load(second, format), precision()));
        break;
    case FROM_EXTENDED:
        store(first, format, convert(load(second, EXTENDED), format));
        break;
    case 9:
        store(first, format, convert(from_decimal(second, format), format));
        break;
    case 1:
        set_state(read16(first));
        arguments = 1;
        break;
    case 3:
        write16(first, state());
        arguments = 1;
        break;
    case 5:
        write32(LM_SANE_HALT, read32(first));
        arguments = 1;
        break;
    case 7:
        write32(first, read32(LM_SANE_HALT));
        arguments = 1;
        break;
    case 13:
        write8(first, read8(first) ^ 0x80);
        arguments = 1;
        break;
    case 15:
        write8(first, read8(first) & 0x7f);
        arguments = 1;
        break;
    case 17:
        write8(second, (read8(first) & 0x80) | (read8(second) & 0x7f));
        break;
    case 23:
        write16(first, state());
        set_state(0);
        arguments = 1;
        break;
    case 25:
        set_state(read16(first) | (state() & 0x1f00));
        arguments = 1;
        break;
    case 27:
        write8(first, state() >> 8 >> (read16(first) & 7) & 1);
        arguments = 1;
        break;
    default:
        fail("unsupported arithmetic call %04x", word);
    }
    if (state() >> 8 & state() & 0x1f)
        fail("unsupported arithmetic exception");
    write32(SP, stack + 2 + 4 * (uint32_t)arguments);
    set_flags(codes);
}

void install_sane_trap(void)
{
    static const TrapEntry entry = { 0xa9eb, floating_point };
    install_traps(&entry, 1);
}
