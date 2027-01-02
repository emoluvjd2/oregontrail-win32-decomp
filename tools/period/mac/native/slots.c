// Handle slots, laid out as on a real Mac.
//
// A handle is the address of a slot, and an application saves the handles of
// its loaded resources along with its resource map. The Mac prepares slots in
// blocks and always hands out the one that was freed last. Following that rule
// from the same starting point gives the same handles.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum {
    BLOCK_HEADER_24 = 8,  // 24-bit Memory Manager
    BLOCK_HEADER_32 = 12, // 32-bit Memory Manager
    ZONE_HEADER = 52,
    SLOTS_PER_BLOCK = 64,
    SLOT_LIMIT = 4096
};

// A zone holds an application's memory. Only blocks that cannot move matter
// here, because they decide where the next block of slots starts.
typedef struct {
    uint32_t free[SLOT_LIMIT];
    int count;
    uint32_t next; // start of the next fixed block
    uint32_t first, last;
} Zone;

static Zone zone;

// The editor that made the last change. It has used and released slots before
// it opens the application, so new ones come from all over its zone.
static uint32_t editor_map, editor_taken;
static const char *editor_list;
uint32_t scrap;

static uint32_t place_fixed_block(Zone *z, uint32_t size)
{
    uint32_t address = z->next + BLOCK_HEADER_24;
    z->next = (address + size + 1) & ~1u;
    return address;
}

static void add_slots(Zone *z)
{
    uint32_t block = place_fixed_block(z, 4 * SLOTS_PER_BLOCK);
    if (z->count + SLOTS_PER_BLOCK > SLOT_LIMIT)
        fail("too many handle slots");
    for (int i = 0; i < SLOTS_PER_BLOCK; i++)
        z->free[z->count++] = block + 4 * i;
    z->last = z->next;
}

static void start_zone(Zone *z, uint32_t start)
{
    *z = (Zone) { .next = start + ZONE_HEADER, .first = start };
    add_slots(z);
}

static uint32_t take(Zone *z)
{
    if (!z->count)
        fail("no free handle slots");
    return z->free[--z->count];
}

bool zone_exists(void)
{
    return zone.first;
}
bool zone_owns(uint32_t handle)
{
    return (handle >= zone.first && handle < zone.last) || (editor_map && handle - (editor_map - 0x10000) < 0x20000);
}
void fixed_block(uint32_t size)
{
    place_fixed_block(&zone, size);
}
void more_masters(void)
{
    add_slots(&zone);
}

// System 7 gives each program a block at the high end of free memory. The
// program's zone starts there with 64 slots. Launching takes the first and
// the program's own resource map the second.
static uint32_t map_slot;

static void place_system7(void)
{
    uint32_t start = number_setting("application end", 0) - number_setting("application memory", 0);
    map_slot = start + ZONE_HEADER + BLOCK_HEADER_32 + 4 * (SLOTS_PER_BLOCK - 2);
    editor_map = number_setting("editor map", 0);
    if (editor_map)
        map_slot = editor_map;
    if (map_slot < next_free_address() + 0x100000 || map_slot >= HEAP_LIMIT)
        fail("application memory outside the simulated memory");
}

// The slots an editor has free cannot be worked out without the editor, so the
// settings list them. After the list come the slots of a color file dialog,
// which closed before the application opened. Its window released them in an
// order measured on an emulated IIci: the drawing settings, the pixel map, then
// six for each of the three patterns.
static uint32_t editor_slot(void)
{
    static const int8_t dialog_slots[] = { -19, 0, -2, -3, -4, -6, -5, -1, -8, -9, -10, -12, -11, -7, -14, -15, -16, -18, -17, -13 };
    enum { DIALOG_SLOTS = sizeof dialog_slots, UNKNOWN = 0x2400 };
    static uint32_t from_dialog;
    int32_t slot;
    editor_list += strspn(editor_list, " ");
    if (*editor_list == '?') {
        slot = UNKNOWN + (int32_t)editor_taken; // any slot will do
        editor_list++;
    } else if (*editor_list) {
        char *end;
        slot = strtol(editor_list, &end, 10);
        if (end == editor_list || (*end && *end != ' '))
            fail("free slots needs numbers, not %s", editor_list);
        editor_list = end;
    } else {
        if (!setting("dialog slots") || from_dialog == DIALOG_SLOTS)
            fail("the editor has no free slots left");
        slot = (int32_t)number_setting("dialog slots", 0) + dialog_slots[from_dialog++];
    }
    editor_taken++;
    return editor_map + 4 * (uint32_t)slot;
}

bool take_slot(uint32_t *handle)
{
    if (zone_exists()) {
        *handle = take(&zone);
        return true;
    }
    if (editor_list) {
        *handle = editor_slot();
        return true;
    }
    *handle = map_slot;
    map_slot = 0;
    return *handle;
}

void start_editor_slots(void)
{
    editor_list = setting("free slots");
}

void free_slot(uint32_t handle)
{
    forget_slot(handle);
    zone.free[zone.count++] = handle;
}

// Every open file has an entry in the system's table, in order. Count the
// files already open, so the application gets the next entry.
void open_other_files(void)
{
    for (uint32_t i = 0; i < number_setting("open files", 0); i++) {
        uint32_t entry = file_entry((uint16_t)(2 + i * read16(LM_FCB_SIZE)));
        if (!entry)
            fail("too many open files");
        if (!read32(entry))
            write32(entry, 1); // in use
    }
}

// System 6 runs one program, in a zone directly above the system's own.
// The system's resource map keeps the slot it took at startup.
static void place_system6(void)
{
    static Zone startup;
    uint32_t system = number_setting("system zone", 0);
    start_zone(&startup, system);
    for (uint32_t i = number_setting("startup handles", 0); i; i--)
        take(&startup);
    uint32_t old = read32(LM_TOP_MAP), map = read32(old), handle = take(&startup);
    use_slot(handle);
    replace_owner(map, handle);
    write32(LM_TOP_MAP, handle);
    write32(LM_SYS_MAP_HANDLE, handle);
    write32(old, 0);
    dispose_handle(old);

    start_zone(&zone, system + number_setting("system heap", 0));
    // Definition procedures and packages from the System file, then the
    // clipboard, take their slots before the application opens.
    for (uint32_t i = number_setting("startup packages", 0); i; i--)
        new_empty_handle();
    scrap = new_handle(0, 0);
    open_other_files();
}

// The System 7 layout describes the last program to save the application. The
// System 6 one describes the game, not the tools that packaged it.
void place_application(void)
{
    if (setting("application end") || setting("editor map"))
        place_system7();
    else if (setting("system zone") && !is_tool_server())
        place_system6();
}

typedef struct {
    uint32_t type_entry, entry, offset, order;
} Preload;

typedef struct {
    Preload items[1024];
    uint32_t count;
} Preloads;

static bool collect(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    (void)map;
    Preloads *list = context;
    if (read8(entry + 4) & RES_PRELOAD) {
        if (list->count == 1024)
            fail("too many resources to load at startup");
        list->items[list->count] = (Preload) { type_entry, entry, read32(entry + 4) & 0xffffff, list->count };
        list->count++;
    }
    return false;
}

static int by_offset(const void *a, const void *b)
{
    const Preload *x = a, *y = b;
    if (x->offset != y->offset)
        return x->offset < y->offset ? -1 : 1;
    return x->order < y->order ? -1 : 1;
}

// On opening an application the Mac loads the resources marked for it, in the
// order of their data. A locked one stays at the bottom of the zone.
void preload_resources(void)
{
    static Preloads list;
    if (!zone_exists() && !editor_list)
        return;
    uint32_t map = read32(read32(LM_TOP_MAP)), held = 0;
    each_resource(map, collect, &list);
    qsort(list.items, list.count, sizeof *list.items, by_offset);
    uint32_t from = number_setting("hold from resource", 0), until = number_setting("hold until resource", 0);
    for (uint32_t i = 1; i <= list.count; i++) {
        Preload *item = &list.items[i - 1];
        if (i == from)
            held = new_empty_handle();
        else if (i == until)
            dispose_handle(held);
        uint32_t handle = load_entry(map, item->type_entry, item->entry, true);
        if (zone_exists() && read8(item->entry + 4) & RES_LOCKED)
            fixed_block(block_size(read32(handle)));
    }
    if (from && until > list.count)
        fail("only %u resources load at startup", list.count);
}
