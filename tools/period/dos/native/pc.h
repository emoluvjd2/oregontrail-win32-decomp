// A small PC for Windows: a 386 processor, its memory and the parts of DOS,
// the BIOS and the DOS Protected Mode Interface that Borland's tools call.
#ifndef PC_H
#define PC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Print a message with the current program address and stop.
_Noreturn void fail(const char *format, ...) __attribute__((format(gnu_printf, 1, 2)));

extern bool tracing; // DOS_TRACE lists the system calls on standard error
void trace(const char *format, ...) __attribute__((format(gnu_printf, 1, 2)));

// ---------------------------------------------------------------- Memory map

enum {
    BIOS_DATA = 0x400,
    HOST_AREA = 0x80, // the segment of the stack for protected-mode programs
    HOST_STACK_TOP = 0x1ff0,
    FIRST_BLOCK = 0x280, // the segment of the first DOS memory block
    MEMORY_TOP = 0x9fff,
    ROM = 0xf000,
    EXTENDED = 0x110000,
    MEMORY_SIZE = 0x4000000
};

extern uint8_t *memory;

// Programs reach the same bytes in different sizes.
typedef uint16_t __attribute__((may_alias)) Word;
typedef uint32_t __attribute__((may_alias)) Long;

static inline uint32_t wrap(uint32_t address)
{
    return address & (MEMORY_SIZE - 1);
}
static inline uint8_t peek8(uint32_t a)
{
    return memory[wrap(a)];
}
static inline uint16_t peek16(uint32_t a)
{
    return *(Word *)(memory + wrap(a));
}
static inline uint32_t peek32(uint32_t a)
{
    return *(Long *)(memory + wrap(a));
}
static inline void poke8(uint32_t a, uint8_t v)
{
    memory[wrap(a)] = v;
}
static inline void poke16(uint32_t a, uint16_t v)
{
    *(Word *)(memory + wrap(a)) = v;
}
static inline void poke32(uint32_t a, uint32_t v)
{
    *(Long *)(memory + wrap(a)) = v;
}
static inline uint32_t real(uint16_t segment, uint16_t offset)
{
    return segment * 16u + offset;
}

// ----------------------------------------------------------------- Processor

enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS, FS, GS };
enum {
    CARRY = 1,
    PARITY = 4,
    ADJUST = 0x10,
    ZERO = 0x40,
    SIGN = 0x80,
    TRAP = 0x100,
    INTERRUPTS = 0x200,
    BACKWARD = 0x400,
    OVERFLOW = 0x800,
    ARITHMETIC = CARRY | PARITY | ADJUST | ZERO | SIGN | OVERFLOW
};
enum { DIVIDE_ERROR = 0, INVALID_OPCODE = 6, NOT_PRESENT = 11, STACK_FAULT = 12, PROTECTION = 13 };

typedef struct {
    uint16_t selector;
    bool usable, writable, down, big;
    uint32_t base, limit;
} Segment;

typedef struct {
    uint32_t r[8];
    Segment s[6];
    uint32_t ip, flags;
    bool protected;
} Processor;

extern Processor cpu;

#define REG(i)  (*(Word *)&cpu.r[i])
#define LOW(i)  (*(uint8_t *)&cpu.r[i])
#define HIGH(i) (((uint8_t *)&cpu.r[i])[1])

void load_segment(int which, uint16_t selector); // can fault in protected mode
void push16(uint16_t value);
uint16_t pop16(void);
uint32_t address(int segment, uint32_t offset, uint32_t size, bool write);
void set_flag(uint32_t flag, bool on);

// Run until the code reaches the return stub for this level.
void run(void);
void leave(void);
extern int level;
_Noreturn void unwind(int to); // drop the inner levels and continue there

// Called by the processor.
void interrupt(int number);
void exception(int number, uint16_t error, uint32_t ip);
void host_call(int kind, int number); // one of the services below

// ---------------------------------------------------------- Services in ROM

// Each stub is the unused instruction FE 38, 39, 3A or 3B with a number,
// followed by the usual return instruction.
enum { REAL_SERVICE, HOST_SERVICE, PROTECTED_SERVICE, EXCEPTION_SERVICE };
enum { RETURN_TO_HOST, RETURN_FROM_EXCEPTION, ENTER_PROTECTED, SWITCH_TO_PROTECTED, SWITCH_TO_REAL, SAVE_STATE, REAL_CALLBACK = 0x10 };
enum { HOST_STUBS = 0x1000, PROTECTED_STUBS = 0x2000 };

static inline uint16_t host_stub(int number)
{
    return (uint16_t)(HOST_STUBS + number * 8);
}

void real_service(int number);            // the BIOS and DOS side of an interrupt
void result_flag(uint32_t flag, bool on); // set a flag that the caller gets back

// DOS
void start_program(int count, char **arguments);
uint16_t dos_allocate(uint16_t paragraphs, uint16_t *largest); // 0 if full
bool dos_resize(uint16_t segment, uint16_t paragraphs, uint16_t *largest);
bool dos_free(uint16_t segment);
void dos(void);
extern uint16_t current_psp;

// DOS Protected Mode Interface
typedef struct {
    uint16_t selector;
    uint16_t offset;
} FarPointer;
typedef struct {
    bool active;
    FarPointer vectors[256], exceptions[32];
} Client;
extern Client client;
void dpmi_detect(void);
void dpmi_call(int number);      // HOST_SERVICE
void dpmi_interrupt(int number); // an interrupt in protected mode
void dpmi_service(int number);   // PROTECTED_SERVICE
bool dpmi_exception(int number, uint16_t error, uint32_t ip);
bool descriptor(uint16_t selector, Segment *segment, uint8_t *rights);
uint16_t segment_selector(uint16_t segment); // a lasting selector for a real-mode segment
FarPointer get_vector(int number);
void set_vector(int number, FarPointer to);

#endif
