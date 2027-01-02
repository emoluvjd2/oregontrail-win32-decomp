// The Memory Manager. Blocks come from size classes and handles never move
// on their own, so any program that follows Apple's rules works.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum { LARGEST_BLOCK = 64 << 20, HANDLE_SIZE = 5 };
enum { LOCKED = 0x80, PURGEABLE = 0x40 };

typedef struct Block Block;
struct Block {
    Block *next; // in the same bucket, or in the same free list
    uint32_t address, size, original, room, total;
    uint32_t handle; // the owner of a block that has one
    enum { HANDLE, POINTER, CONTENTS } kind;
};

static Block *buckets[1 << 14];
static Block *free_blocks[32]; // by the logarithm of the total size
static uint32_t heap_end = HEAP;
static uint32_t free_memory = HEAP_LIMIT - HEAP;

static Block **find(uint32_t address)
{
    Block **at = &buckets[(address >> 2 ^ address >> 16) % (sizeof buckets / sizeof *buckets)];
    while (*at && (*at)->address != address)
        at = &(*at)->next;
    return at;
}

static Block *require(uint32_t address, int kind)
{
    Block *block = *find(address);
    if (!block || (int)block->kind != kind)
        fail("no such memory block %08x, used at %08x", address, pc);
    return block;
}

static uint32_t new_block(uint32_t size, int kind)
{
    int class = 0;
    while (1u << class < size)
        class++;
    bool can_grow = kind == CONTENTS && 1u << class < LARGEST_BLOCK;
    uint32_t room = 1u << (class + can_grow), total = room * 2;
    class += 1 + can_grow;

    Block *block = free_blocks[class];
    if (block) {
        free_blocks[class] = block->next;
    } else {
        block = allocate(sizeof *block);
        block->address = heap_end;
        if (total > HEAP_LIMIT - heap_end)
            fail("out of memory");
        heap_end += total;
    }
    uint32_t address = block->address;
    *block = (Block) { .address = address, .size = size, .original = size, .room = room, .total = total, .kind = kind };
    memset(range(address, total), 0, total);
    *find(address) = block;
    free_memory -= total;
    return address;
}

static void free_block(uint32_t address)
{
    Block **at = find(address), *block = *at;
    if (!block)
        fail("memory block %08x was released twice", address);
    *at = block->next;
    free_memory += block->total;
    int class = 31 - __builtin_clz(block->total);
    block->next = free_blocks[class];
    free_blocks[class] = block;
}

void use_slot(uint32_t address)
{
    Block *block = allocate(sizeof *block);
    *block = (Block) { .address = address, .size = HANDLE_SIZE, .kind = HANDLE };
    *find(address) = block;
    write32(address, 0);
}

void forget_slot(uint32_t address)
{
    Block **at = find(address);
    *at = (*at)->next;
    write32(address, 0);
}

bool is_used(uint32_t address)
{
    return *find(address) != 0;
}
uint32_t next_free_address(void)
{
    return heap_end;
}
uint32_t block_size(uint32_t address)
{
    Block *block = *find(address);
    if (!block)
        fail("no such memory block %08x", address);
    return block->size;
}
uint32_t owner_of(uint32_t address)
{
    return require(address, CONTENTS)->handle;
}
void replace_owner(uint32_t address, uint32_t handle)
{
    require(address, CONTENTS)->handle = handle;
    write32(handle, address);
}

// The Mac keeps the flags of a handle in its unused upper byte. Here they
// follow the address, except for the simulated Mac's own slots.
uint32_t flags_of(uint32_t handle)
{
    return zone_owns(handle) ? handle + 0x8000 : handle + 4;
}

// The address in a handle, or 0 if it is empty
static uint32_t contents_of(uint32_t handle)
{
    require(handle, HANDLE);
    uint32_t address = read32(handle);
    if (address && require(address, CONTENTS)->handle != handle)
        fail("damaged handle %08x", handle);
    return address;
}

static uint32_t fill_handle(uint32_t handle, uint32_t size)
{
    uint32_t address = new_block(size, CONTENTS);
    replace_owner(address, handle);
    return address;
}

// ------------------------------------------------------------- System calls

static void finish_call(int error)
{
    write16(LM_MEM_ERR, (uint16_t)error);
    write32(D0, (uint32_t)error);
}

static void answer(uint32_t value, int error)
{
    write16(LM_MEM_ERR, (uint16_t)error);
    write32(D0, value);
}

static void get_zone(void)
{
    write32(A0, read32(LM_THE_ZONE));
    finish_call(0);
}

static void set_zone(void)
{
    if (read32(A0) != read32(LM_APPL_ZONE))
        fail("unknown memory zone %08x", read32(A0));
    write32(LM_THE_ZONE, read32(A0));
    finish_call(0);
}

static void largest_block(void)
{
    answer(LARGEST_BLOCK, 0);
}
static void free_total(void)
{
    answer(free_memory, 0);
}
static void max_mem(void)
{
    write32(A0, 0);
    answer(LARGEST_BLOCK, 0);
}
static void reserve(void)
{
    finish_call(read32(D0) <= LARGEST_BLOCK ? 0 : NO_MEMORY);
}
static void stack_space(void)
{
    answer((read32(SP) - STACK_LIMIT - 200) & ~3u, 0);
}

static void no_change(void)
{
    write32(A0, 0);
    finish_call(0);
}

static void new_pointer(void)
{
    uint32_t size = read32(D0);
    bool fits = size <= LARGEST_BLOCK;
    write32(A0, fits ? new_block(size, POINTER) : 0);
    finish_call(fits ? 0 : NO_MEMORY);
}

static void dispose_pointer(void)
{
    uint32_t address = read32(A0);
    Block *block = *find(address);
    // One version of Link disposes of a handle's contents this way.
    if (!block || block->kind != CONTENTS) {
        require(address, POINTER);
        free_block(address);
    }
    finish_call(0);
}

static void set_pointer_size(void)
{
    Block *block = require(read32(A0), POINTER);
    uint32_t size = read32(D0);
    if (size > block->original) {
        finish_call(NO_MEMORY);
        return;
    }
    if (size > block->size)
        memset(mem + block->address + block->size, 0, size - block->size);
    block->size = size;
    finish_call(0);
}

static void get_pointer_size(void)
{
    answer(require(read32(A0), POINTER)->size, 0);
}

static void new_empty(void)
{
    uint32_t handle;
    if (take_slot(&handle))
        use_slot(handle);
    else
        handle = new_block(HANDLE_SIZE, HANDLE);
    write8(flags_of(handle), 0);
    write32(A0, handle);
    finish_call(0);
}

static void new_filled(void)
{
    uint32_t size = read32(D0);
    if (size > LARGEST_BLOCK) {
        write32(A0, 0);
        finish_call(NO_MEMORY);
        return;
    }
    new_empty();
    fill_handle(read32(A0), size);
}

static void dispose(void)
{
    uint32_t handle = read32(A0);
    if (!handle) {
        finish_call(NIL_HANDLE);
        return;
    }
    // The game releases one resource and then disposes of its handle as
    // well. The Mac answers with an error and changes nothing.
    if (zone_owns(handle) && !is_used(handle)) {
        finish_call(WRONG_ZONE);
        return;
    }
    uint32_t address = contents_of(handle);
    if (zone_owns(handle))
        free_slot(handle);
    else
        free_block(handle);
    if (address)
        free_block(address);
    finish_call(0);
}

static void set_size(void)
{
    uint32_t handle = read32(A0), size = read32(D0);
    uint32_t address = handle ? contents_of(handle) : 0;
    if (!address) {
        finish_call(NIL_HANDLE);
        return;
    }
    Block *block = require(address, CONTENTS);
    if (size <= block->room) {
        if (size > block->size)
            memset(mem + address + block->size, 0, size - block->size);
        block->size = size;
        finish_call(0);
    } else if (size <= LARGEST_BLOCK && !(read8(flags_of(handle)) & LOCKED)) {
        uint32_t old_size = block->size, moved = fill_handle(handle, size);
        memcpy(mem + moved, mem + address, old_size);
        free_block(address);
        finish_call(0);
    } else {
        finish_call(NO_MEMORY);
    }
}

static void reallocate(void)
{
    uint32_t handle = read32(A0), size = read32(D0);
    if (!handle) {
        finish_call(NIL_HANDLE);
        return;
    }
    uint32_t address = contents_of(handle);
    if (size > LARGEST_BLOCK) {
        finish_call(NO_MEMORY);
        return;
    }
    if (address)
        free_block(address);
    fill_handle(handle, size);
    finish_call(0);
}

static void get_size(void)
{
    uint32_t handle = read32(A0), address = handle ? contents_of(handle) : 0;
    if (address)
        answer(block_size(address), 0);
    else
        answer(0, NIL_HANDLE);
}

static void recover_handle(void)
{
    write32(A0, owner_of(read32(A0)));
    write16(LM_MEM_ERR, 0);
}

static void empty_handle(void)
{
    uint32_t handle = read32(A0);
    if (!handle) {
        finish_call(NIL_HANDLE);
        return;
    }
    uint32_t address = contents_of(handle);
    if (read8(flags_of(handle)) & LOCKED) {
        finish_call(LOCKED_BLOCK);
        return;
    }
    if (address)
        free_block(address);
    write32(handle, 0);
    finish_call(0);
}

static void change_flags(uint8_t keep, uint8_t add)
{
    uint32_t handle = read32(A0);
    if (!handle || !contents_of(handle)) {
        finish_call(NIL_HANDLE);
        return;
    }
    write8(flags_of(handle), (read8(flags_of(handle)) & keep) | add);
    finish_call(0);
}

static void lock(void)
{
    change_flags(0xff, LOCKED);
}
static void unlock(void)
{
    change_flags((uint8_t)~LOCKED, 0);
}
static void allow_purge(void)
{
    change_flags(0xff, PURGEABLE);
}
static void prevent_purge(void)
{
    change_flags((uint8_t)~PURGEABLE, 0);
}
static void set_state(void)
{
    change_flags(0, read8(D0 + 3));
}

static void get_state(void)
{
    uint32_t handle = read32(A0);
    if (handle && contents_of(handle))
        answer(read8(flags_of(handle)), 0);
    else
        answer(0, NIL_HANDLE);
}

static void move_block(void)
{
    uint32_t size = read32(D0);
    memmove(range(read32(A1), size), range(read32(A0), size), size);
}

static void more_masters_trap(void)
{
    if (zone_exists())
        more_masters();
    else
        no_change();
}

// Copy or join handles. The calls inside set the error.
static void pointer_to_handle(void)
{
    uint32_t from = read32(A0), size = read32(D0);
    new_filled();
    memcpy(range(read32(read32(A0)), size), range(from, size), size);
}

static void copy_handle(void)
{
    uint32_t address = contents_of(read32(A0));
    write32(D0, address ? block_size(address) : 0);
    write32(A0, address);
    pointer_to_handle();
}

static void append_to_handle(void)
{
    uint32_t from = read32(A0), size = read32(D0), handle = read32(A1);
    uint32_t old_size = block_size(contents_of(handle));
    write32(A0, handle);
    write32(D0, old_size + size);
    set_size();
    if (!read16(D0 + 2))
        memcpy(mem + read32(handle) + old_size, range(from, size), size);
}

static void new_string(void)
{
    uint32_t string = pop32();
    write32(A0, string);
    write32(D0, read8(string) + 1u);
    pointer_to_handle();
    result32(read32(A0));
}

// MultiFinder's memory and process calls
static void process_call(void)
{
    uint16_t selector = pop16();
    switch (selector) {
    case 0x18: // TempFreeMem
        result32(0x7ffffffe);
        break;
    case 0x1d: // TempNewHandle
        write16(pop32(), 0);
        write32(D0, pop32());
        new_filled();
        result32(read32(A0));
        break;
    case 0x1e: // TempHLock and TempHUnlock
    case 0x1f:
        write16(pop32(), 0);
        drop(4);
        break;
    case 0x20: // TempDisposeHandle
        write16(pop32(), 0);
        write32(A0, pop32());
        dispose();
        break;
    default:
        fail("unsupported process call %02x", selector);
    }
}

void install_memory_traps(void)
{
    static const TrapEntry entries[] = {
        { 0xa01a,          get_zone },
        { 0xa01b,          set_zone },
        { 0xa01c,        free_total },
        { 0xa01d,           max_mem },
        { 0xa01e,       new_pointer },
        { 0xa01f,   dispose_pointer },
        { 0xa020,  set_pointer_size },
        { 0xa021,  get_pointer_size },
        { 0xa022,        new_filled },
        { 0xa023,           dispose },
        { 0xa024,          set_size },
        { 0xa025,          get_size },
        { 0xa026,          get_zone },
        { 0xa027,        reallocate },
        { 0xa028,    recover_handle },
        { 0xa029,              lock },
        { 0xa02a,            unlock },
        { 0xa02b,      empty_handle },
        { 0xa02c,         no_change }, // InitApplZone
        { 0xa02d,         no_change }, // SetApplLimit
        { 0xa02e,        move_block },
        { 0xa032,         no_change }, // FlushEvents
        { 0xa036, more_masters_trap },
        { 0xa040,           reserve },
        { 0xa048,          get_zone },
        { 0xa049,       allow_purge },
        { 0xa04a,     prevent_purge },
        { 0xa04b,         no_change }, // SetGrowZone
        { 0xa04c,     largest_block }, // CompactMem
        { 0xa04d,         no_change }, // PurgeMem
        { 0xa061,     largest_block }, // MaxBlock
        { 0xa062,           reserve },
        { 0xa063,         no_change }, // MaxApplZone
        { 0xa064,         no_change }, // MoveHHi
        { 0xa065,       stack_space },
        { 0xa066,         new_empty },
        { 0xa069,         get_state },
        { 0xa06a,         set_state },
        { 0xa88f,      process_call },
        { 0xa906,        new_string },
        { 0xa9e1,       copy_handle },
        { 0xa9e3, pointer_to_handle },
        { 0xa9ef,  append_to_handle },
    };
    install_traps(entries, sizeof entries / sizeof *entries);
}

// ------------------------------------------------------------ For our own use

uint32_t new_handle(const void *data, uint32_t size)
{
    write32(D0, size);
    call_trap(0xa122);
    uint32_t handle = read32(A0);
    if (data)
        memcpy(range(read32(handle), size), data, size);
    return handle;
}

uint32_t new_empty_handle(void)
{
    call_trap(0xa166);
    return read32(A0);
}

void dispose_handle(uint32_t handle)
{
    write32(A0, handle);
    call_trap(0xa023);
}

void set_handle(uint32_t handle, const void *data, uint32_t size)
{
    write32(A0, handle);
    write32(D0, size);
    set_size();
    memcpy(range(read32(handle), size), data, size);
}
