// The Resource Manager. A Mac keeps a resource file and changes it in place,
// so the order of names, types and data records the history of an application.
// These routines follow the Mac's rules for placing each change.
//
// Finding and loading are based on mps, copyright (c) 2021 Elliot Nunn. See
// LICENSE.mps.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 256, MAP_HEADER = 28, TYPE_SIZE = 8, ENTRY_SIZE = 12, NO_NAME = 0xffff };
enum { MAP_CHANGED = 0x20, MAP_COMPACT = 0x40, MAP_READ_ONLY = 0x80, HANDLE_IS_RESOURCE = 0x20 };

// The parts of a map in memory
enum { MAP_NEXT = 16, MAP_FILE = 20, MAP_FLAGS = 22, MAP_TYPES = 24, MAP_NAMES = 26 };

static void set_error(int error)
{
    write16(LM_RES_ERR, (uint16_t)error);
}
int16_t resource_error(void)
{
    return (int16_t)read16(LM_RES_ERR);
}

// ------------------------------------------------- Finding resources in memory

static uint32_t first_map(void)
{
    uint32_t handle = read32(LM_TOP_MAP);
    return handle ? read32(handle) : 0;
}

static uint32_t next_map(uint32_t map)
{
    uint32_t handle = read32(map + MAP_NEXT);
    return handle ? read32(handle) : 0;
}

static uint32_t map_of_file(uint16_t file)
{
    if (!file)
        file = read16(LM_SYS_MAP);
    for (uint32_t map = first_map(); map; map = next_map(map))
        if (read16(map + MAP_FILE) == file)
            return map;
    return 0;
}

static uint32_t current_map(void)
{
    return map_of_file(read16(LM_CUR_MAP));
}

bool each_resource(uint32_t map, EachResource *visit, void *context)
{
    uint32_t types = map + read16(map + MAP_TYPES), type = types + 2;
    for (uint32_t n = (uint16_t)(read16(types) + 1); n--; type += TYPE_SIZE) {
        uint32_t entry = types + read16(type + 6);
        for (uint32_t left = read16(type + 4) + 1u; left--; entry += ENTRY_SIZE)
            if (visit(map, type, entry, context))
                return true;
    }
    return false;
}

typedef struct {
    uint32_t type, handle;
    uint16_t id;
    const MacString *name;           // search by name instead of by ID
    uint32_t map, type_entry, entry; // the answer
} Search;

static bool found(Search *s, uint32_t map, uint32_t type_entry, uint32_t entry)
{
    s->map = map;
    s->type_entry = type_entry;
    s->entry = entry;
    return true;
}

static bool has_handle(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    Search *s = context;
    return read32(entry + 8) == s->handle && found(s, map, type_entry, entry);
}

static MacString entry_name(uint32_t map, uint32_t entry)
{
    uint16_t offset = read16(entry + 2);
    return offset == NO_NAME ? (MacString) { 0 } : read_string(map + read16(map + MAP_NAMES) + offset);
}

static bool matches(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    Search *s = context;
    if (read32(type_entry) != s->type)
        return false;
    if (s->name) {
        MacString name = entry_name(map, entry);
        if (read16(entry + 2) == NO_NAME || name.size != s->name->size || memcmp(name.data, s->name->data, name.size))
            return false;
    } else if (read16(entry) != s->id) {
        return false;
    }
    return found(s, map, type_entry, entry);
}

static bool find_handle(uint32_t handle, Search *s)
{
    *s = (Search) { .handle = handle };
    for (uint32_t map = handle ? first_map() : 0; map; map = next_map(map))
        if (each_resource(map, has_handle, s))
            return true;
    set_error(NO_RESOURCE);
    return false;
}

static uint8_t *saved_data(uint32_t map, uint32_t entry)
{
    Buffer *fork = open_file(read16(map + MAP_FILE))->fork;
    uint32_t offset = get32(fork->data) + (read32(entry + 4) & 0xffffff);
    if (offset + 4 > fork->size || get32(fork->data + offset) > fork->size - offset - 4)
        fail("damaged resource file");
    return fork->data + offset;
}

uint32_t load_entry(uint32_t map, uint32_t type_entry, uint32_t entry, bool load)
{
    uint32_t handle = read32(entry + 8);
    if (load && (!handle || !read32(handle))) {
        uint8_t *data = saved_data(map, entry);
        uint32_t size = get32(data);
        if (read16(map + MAP_FILE) == read16(LM_CUR_APP_REF) && read32(type_entry) == TAG('C', 'O', 'D', 'E'))
            patch_console(data + 4, size);
        if (!handle) {
            handle = new_handle(data + 4, size);
        } else {
            write32(D0, size);
            write32(A0, handle);
            call_trap(0xa027); // ReallocHandle
            memcpy(range(read32(handle), size), data + 4, size);
        }
    } else if (!handle) {
        handle = new_empty_handle();
    }
    write8(flags_of(handle), read8(flags_of(handle)) | HANDLE_IS_RESOURCE);
    write32(entry + 8, handle);
    return handle;
}

static void get_common(Search s, bool one_map)
{
    uint32_t handle = 0;
    for (uint32_t map = current_map(); map && !handle; map = one_map ? 0 : next_map(map))
        if (each_resource(map, matches, &s))
            handle = load_entry(s.map, s.type_entry, s.entry, read8(LM_RES_LOAD));
    result32(handle);
    set_error(handle ? 0 : NO_RESOURCE);
}

static void get_by_id(bool one_map)
{
    uint16_t id = pop16();
    uint32_t type = pop32();
    get_common((Search) { .type = type, .id = id }, one_map);
}

static void get_by_name(bool one_map)
{
    MacString name = read_string(pop32());
    uint32_t type = pop32();
    get_common((Search) { .type = type, .name = &name }, one_map);
}

static void get_resource_trap(void)
{
    get_by_id(false);
}
static void get_one_resource(void)
{
    get_by_id(true);
}
static void get_named_resource(void)
{
    get_by_name(false);
}
static void get_one_named_resource(void)
{
    get_by_name(true);
}

static void get_typed(uint32_t type)
{
    uint16_t id = pop16();
    get_common((Search) { .type = type, .id = id }, false);
}

static void get_cursor(void)
{
    get_typed(TAG('C', 'U', 'R', 'S'));
}
static void get_string(void)
{
    get_typed(TAG('S', 'T', 'R', ' '));
}

uint32_t get_resource(uint32_t type, uint16_t id)
{
    push32(0);
    push32(type);
    push16(id);
    call_trap(0xa9a0);
    return pop32();
}

typedef struct {
    uint32_t type, count;
} Count;

static bool count_one(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    (void)map, (void)entry;
    Count *c = context;
    if (read32(type_entry) == c->type)
        c->count++;
    return false;
}

static void count_in_one(void)
{
    Count c = { pop32(), 0 };
    uint32_t map = current_map();
    if (map)
        each_resource(map, count_one, &c);
    result16((uint16_t)c.count);
}

static void get_info(void)
{
    uint32_t name = pop32(), type = pop32(), id = pop32();
    Search s;
    if (!find_handle(pop32(), &s))
        return;
    write_string(name, entry_name(s.map, s.entry));
    if (type)
        write32(type, read32(s.type_entry));
    if (id)
        write16(id, read16(s.entry));
    set_error(0);
}

static void release_resource(void)
{
    uint32_t handle = pop32();
    Search s;
    if (!find_handle(handle, &s))
        return;
    if (!(read8(s.entry + 4) & RES_CHANGED)) {
        write32(s.entry + 8, 0);
        dispose_handle(handle);
    }
    set_error(0);
}

static void detach_resource(void)
{
    uint32_t handle = pop32();
    Search s;
    if (!find_handle(handle, &s))
        return;
    if (!(read8(s.entry + 4) & RES_CHANGED)) {
        write32(s.entry + 8, 0);
        write8(flags_of(handle), read8(flags_of(handle)) & ~HANDLE_IS_RESOURCE);
    }
    set_error(0);
}

static void load_resource(void)
{
    Search s;
    if (!find_handle(pop32(), &s))
        return;
    load_entry(s.map, s.type_entry, s.entry, true);
    set_error(0);
}

static void home_file(void)
{
    Search s;
    bool ok = find_handle(pop32(), &s);
    result16(ok ? read16(s.map + MAP_FILE) : 0xffff);
    if (ok)
        set_error(0);
}

static void saved_size(void)
{
    Search s;
    bool ok = find_handle(pop32(), &s);
    result32(ok ? get32(saved_data(s.map, s.entry)) : 0);
    if (ok)
        set_error(0);
}

static void get_attributes(void)
{
    Search s;
    if (!find_handle(pop32(), &s))
        return;
    result16(read8(s.entry + 4));
    set_error(0);
}

// The offset of a resource's entry from the start of its map
static void map_entry(void)
{
    Search s;
    bool ok = find_handle(pop32(), &s);
    result32(ok ? s.entry - s.map : 0);
    if (ok)
        set_error(0);
}

static void get_error(void)
{
    result16(read16(LM_RES_ERR));
}
static void set_loading(void)
{
    write8(LM_RES_LOAD, pop8());
}
static void get_current_file(void)
{
    result16(read16(LM_CUR_MAP));
}

static void use_file(void)
{
    uint16_t file = pop16();
    bool ok = map_of_file(file);
    if (ok)
        write16(LM_CUR_MAP, file ? file : read16(LM_SYS_MAP));
    set_error(ok ? 0 : NO_RESOURCE_FILE);
}

static void get_file_attributes(void)
{
    uint32_t map = map_of_file(pop16());
    result16(map ? read8(map + MAP_FLAGS) : 0);
    set_error(map ? 0 : NO_RESOURCE_FILE);
}

static void set_file_attributes(void)
{
    uint16_t flags = pop16();
    uint32_t map = map_of_file(pop16());
    if (map)
        write8(map + MAP_FLAGS, (uint8_t)flags);
    set_error(map ? 0 : NO_RESOURCE_FILE);
}

// ------------------------------------------------------------ Changing a map

typedef struct {
    uint32_t type, offset, handle; // the offset is from the start of the data
    uint16_t id, name;             // the name is an offset, or NO_NAME
    uint8_t flags;
} Entry;

// A map, unpacked. The entries stay grouped by type. The first 16 bytes
// repeat the start of the file. The next map and the file number only mean
// something in memory, but the Mac saves them with the rest.
typedef struct {
    uint32_t data_start, map_start, data_size, map_size, next, handle;
    uint16_t file;
    uint8_t flags, unused;
    Entry *entries;
    uint32_t count;
    Buffer names, *fork;
} Map;

static bool collect(uint32_t address, uint32_t type_entry, uint32_t entry, void *context)
{
    (void)address;
    Map *map = context;
    map->entries[map->count++] = (Entry) { read32(type_entry), read32(entry + 4) & 0xffffff, read32(entry + 8), read16(entry), read16(entry + 2), read8(entry + 4) };
    return false;
}

static Map open_map(uint32_t address)
{
    Map map = {
        .data_start = read32(address),
        .map_start = read32(address + 4),
        .data_size = read32(address + 8),
        .map_size = read32(address + 12),
        .next = read32(address + MAP_NEXT),
        .handle = owner_of(address),
        .file = read16(address + MAP_FILE),
        .flags = read8(address + MAP_FLAGS),
        .unused = read8(address + 23),
    };
    map.entries = calloc(map.map_size / ENTRY_SIZE + 2, sizeof *map.entries); // with room for one more
    if (!map.entries)
        fail("out of memory");
    each_resource(address, collect, &map);
    uint32_t names = read16(address + MAP_NAMES);
    append(&map.names, range(address + names, map.map_size - names), map.map_size - names);
    map.fork = open_file(map.file)->fork;
    return map;
}

static void close_map(Map *map)
{
    free(map->entries);
    free(map->names.data);
}

static uint32_t group_end(const Map *map, uint32_t i)
{
    uint32_t type = map->entries[i].type;
    while (i < map->count && map->entries[i].type == type)
        i++;
    return i;
}

static Buffer pack_map(const Map *map)
{
    uint32_t types = 0;
    for (uint32_t i = 0; i < map->count; i = group_end(map, i))
        types++;
    uint32_t lists = 2 + TYPE_SIZE * types, names = MAP_HEADER + lists + ENTRY_SIZE * map->count;
    Buffer out = { 0 };
    resize(&out, names);
    put32(out.data, map->data_start);
    put32(out.data + 4, map->map_start);
    put32(out.data + 8, map->data_size);
    put32(out.data + 12, map->map_size);
    put32(out.data + MAP_NEXT, map->next);
    put16(out.data + MAP_FILE, map->file);
    out.data[MAP_FLAGS] = map->flags;
    out.data[23] = map->unused;
    put16(out.data + MAP_TYPES, MAP_HEADER);
    put16(out.data + MAP_NAMES, (uint16_t)names);
    put16(out.data + MAP_HEADER, (uint16_t)(types - 1));
    uint8_t *type = out.data + MAP_HEADER + 2, *entry = out.data + MAP_HEADER + lists;
    for (uint32_t i = 0; i < map->count; type += TYPE_SIZE) {
        uint32_t end = group_end(map, i);
        put32(type, map->entries[i].type);
        put16(type + 4, (uint16_t)(end - i - 1));
        put16(type + 6, (uint16_t)(lists + ENTRY_SIZE * i));
        for (; i < end; i++, entry += ENTRY_SIZE) {
            const Entry *e = &map->entries[i];
            put16(entry, e->id);
            put16(entry + 2, e->name);
            put32(entry + 4, (uint32_t)e->flags << 24 | e->offset);
            put32(entry + 8, e->handle);
        }
    }
    append(&out, map->names.data, map->names.size);
    return out;
}

static void store(Map *map)
{
    Buffer packed = pack_map(map);
    set_handle(map->handle, packed.data, packed.size);
    free(packed.data);
    close_map(map);
}

static Entry *open_map_with(uint32_t handle, Map *map)
{
    Search s;
    if (!find_handle(handle, &s))
        return 0;
    *map = open_map(s.map);
    for (uint32_t i = 0; i < map->count; i++)
        if (map->entries[i].handle == handle)
            return &map->entries[i];
    return 0;
}

// The file ends after its data or its map, whichever comes last.
static uint32_t end_of(const Map *map)
{
    uint32_t data = map->data_start + map->data_size, resources = map->map_start + map->map_size;
    return data > resources ? data : resources;
}

static void fit_file(Map *map)
{
    resize(map->fork, end_of(map));
    mark_changed(map->file);
}

// Bytes a resource can occupy before the next one, the map or the end
static uint32_t room_for(const Map *map, const Entry *entry)
{
    uint32_t limit = end_of(map) - map->data_start;
    if (map->map_start >= map->data_start && map->map_start - map->data_start >= entry->offset)
        limit = map->map_start - map->data_start;
    for (uint32_t i = 0; i < map->count; i++) {
        uint32_t other = map->entries[i].offset;
        if (other > entry->offset && other < limit)
            limit = other;
    }
    return limit - entry->offset;
}

static uint32_t memory_size(const Entry *entry)
{
    uint32_t address = read32(entry->handle);
    return address ? block_size(address) : 0;
}

// New data goes at the very end, past the map. Saving closes the gap.
static void move_to_end(Map *map, Entry *entry)
{
    entry->offset = end_of(map) - map->data_start;
    map->data_size = entry->offset + 4 + memory_size(entry);
    map->flags |= MAP_CHANGED | MAP_COMPACT;
    fit_file(map);
}

static void append_memory(Buffer *out, const Entry *entry)
{
    uint8_t length[4];
    uint32_t size = memory_size(entry);
    put32(length, size);
    append(out, length, 4);
    if (size)
        append(out, range(read32(entry->handle), size), size);
}

static void write_entry(Map *map, Entry *entry)
{
    Buffer data = { 0 };
    append_memory(&data, entry);
    uint32_t start = map->data_start + entry->offset;
    if (start + data.size > map->fork->size)
        fail("a resource is larger than its place in the file");
    memcpy(map->fork->data + start, data.data, data.size);
    free(data.data);
    entry->flags &= ~RES_CHANGED;
}

static void add_name(Map *map, Entry *entry, MacString name)
{
    entry->name = NO_NAME;
    if (!name.size)
        return;
    entry->name = (uint16_t)map->names.size;
    append(&map->names, &name.size, 1);
    append(&map->names, name.data, name.size);
    map->map_size += name.size + 1u;
}

static void remove_name(Map *map, Entry *entry)
{
    uint16_t at = entry->name;
    if (at == NO_NAME)
        return;
    uint32_t size = map->names.data[at] + 1u;
    memmove(map->names.data + at, map->names.data + at + size, map->names.size - at - size);
    resize(&map->names, map->names.size - size);
    map->map_size -= size;
    for (uint32_t i = 0; i < map->count; i++)
        if (map->entries[i].name != NO_NAME && map->entries[i].name > at)
            map->entries[i].name -= (uint16_t)size;
    entry->name = NO_NAME;
}

static int by_position(const void *a, const void *b)
{
    const Entry *x = *(Entry *const *)a, *y = *(Entry *const *)b;
    if (x->offset != y->offset)
        return x->offset < y->offset ? -1 : 1;
    return x < y ? -1 : 1;
}

// Close the gaps between resources, in order of position.
static void compact(Map *map)
{
    Entry **order = allocate(map->count * sizeof *order);
    for (uint32_t i = 0; i < map->count; i++)
        order[i] = &map->entries[i];
    qsort(order, map->count, sizeof *order, by_position);
    Buffer data = { 0 };
    for (uint32_t i = 0; i < map->count; i++) {
        const uint8_t *saved = map->fork->data + map->data_start + order[i]->offset;
        uint32_t offset = data.size;
        if (order[i]->flags & RES_CHANGED)
            append_memory(&data, order[i]);
        else
            append(&data, saved, 4 + get32(saved));
        order[i]->offset = offset;
        order[i]->flags &= ~RES_CHANGED;
    }
    if (map->data_start + data.size > map->fork->size)
        resize(map->fork, map->data_start + data.size);
    memcpy(map->fork->data + map->data_start, data.data, data.size);
    map->data_size = data.size;
    free(data.data);
}

// Save the changed resources. The map follows the data, exactly as it stands
// in memory. Only the first 16 bytes of the file header are written.
static void save(Map *map)
{
    fit_file(map);
    if (map->flags & MAP_COMPACT && map->count) {
        compact(map);
    } else {
        for (uint32_t i = 0; i < map->count; i++)
            if (map->entries[i].flags & RES_CHANGED)
                write_entry(map, &map->entries[i]);
    }
    map->flags &= (uint8_t)~(MAP_CHANGED | MAP_COMPACT);
    map->map_start = map->data_start + map->data_size;
    fit_file(map);
    Buffer image = pack_map(map);
    memcpy(map->fork->data + map->map_start, image.data, image.size);
    memcpy(map->fork->data, image.data, 16);
    free(image.data);
    store(map);
}

static void update_file(void)
{
    uint32_t address = map_of_file(pop16());
    uint8_t flags = address ? read8(address + MAP_FLAGS) : 0;
    if (!address || flags & MAP_READ_ONLY) {
        set_error(address ? MAP_LOCKED : NO_RESOURCE_FILE);
        return;
    }
    if (flags & MAP_CHANGED) {
        Map map = open_map(address);
        save(&map);
    }
    set_error(0);
}

static void add_resource(void)
{
    uint32_t name = pop32();
    uint16_t id = pop16();
    uint32_t type = pop32(), handle = pop32(), address = current_map();
    Search s;
    if (!handle || !address || find_handle(handle, &s)) {
        set_error(ADD_FAILED);
        return;
    }
    Map map = open_map(address);
    uint32_t at = 0;
    while (at < map.count && map.entries[at].type != type)
        at++;
    if (at == map.count)
        map.map_size += TYPE_SIZE;
    else
        at = group_end(&map, at);
    memmove(&map.entries[at + 1], &map.entries[at], (map.count++ - at) * sizeof *map.entries);
    map.map_size += ENTRY_SIZE;
    Entry *entry = &map.entries[at];
    *entry = (Entry) { .type = type, .handle = handle, .id = id, .flags = RES_CHANGED };
    add_name(&map, entry, name ? read_string(name) : (MacString) { 0 });
    write8(flags_of(handle), read8(flags_of(handle)) | HANDLE_IS_RESOURCE);
    move_to_end(&map, entry);
    store(&map);
    set_error(0);
}

static void changed_resource(void)
{
    Map map;
    Entry *entry = open_map_with(pop32(), &map);
    if (!entry)
        return;
    if (entry->flags & RES_PROTECTED) {
        close_map(&map);
        set_error(RESOURCE_PROTECTED);
        return;
    }
    entry->flags |= RES_CHANGED;
    if (4 + memory_size(entry) > room_for(&map, entry))
        move_to_end(&map, entry);
    map.flags |= MAP_CHANGED;
    fit_file(&map);
    store(&map);
    set_error(0);
}

static void write_resource(void)
{
    Map map;
    Entry *entry = open_map_with(pop32(), &map);
    if (!entry)
        return;
    if (entry->flags & RES_CHANGED && !(map.flags & MAP_READ_ONLY)) {
        write_entry(&map, entry);
        store(&map);
    } else {
        close_map(&map);
    }
    set_error(0);
}

static void remove_resource(void)
{
    uint32_t handle = pop32();
    Map map;
    Entry *entry = open_map_with(handle, &map);
    if (!entry || entry->flags & RES_PROTECTED || map.file != read16(LM_CUR_MAP)) {
        if (entry)
            close_map(&map);
        set_error(REMOVE_FAILED);
        return;
    }
    write8(flags_of(handle), read8(flags_of(handle)) & ~HANDLE_IS_RESOURCE);
    remove_name(&map, entry);
    uint32_t at = (uint32_t)(entry - map.entries), type = entry->type;
    bool only = !(at && entry[-1].type == type) && !(at + 1 < map.count && entry[1].type == type);
    memmove(entry, entry + 1, (--map.count - at) * sizeof *entry);
    map.map_size -= ENTRY_SIZE + (only ? TYPE_SIZE : 0);
    map.flags |= MAP_CHANGED | MAP_COMPACT;
    fit_file(&map);
    store(&map);
    set_error(0);
}

static void set_info(void)
{
    uint32_t name = pop32();
    uint16_t id = pop16();
    Map map;
    Entry *entry = open_map_with(pop32(), &map);
    if (!entry)
        return;
    if (entry->flags & RES_PROTECTED) {
        close_map(&map);
        set_error(RESOURCE_PROTECTED);
        return;
    }
    if (name) {
        remove_name(&map, entry);
        add_name(&map, entry, read_string(name));
        fit_file(&map);
    }
    entry->id = id;
    map.flags |= MAP_CHANGED;
    store(&map);
    set_error(0);
}

static void set_attributes(void)
{
    uint16_t flags = pop16();
    Map map;
    Entry *entry = open_map_with(pop32(), &map);
    if (!entry)
        return;
    entry->flags = (uint8_t)flags;
    map.flags |= MAP_CHANGED;
    store(&map);
    set_error(0);
}

// ------------------------------------------------------------ Resource files

// A new resource file holds a header and a map without any types. Nothing
// writes the space between them. On a Mac it keeps what its disk buffer held
// before.
Buffer empty_resource_fork(bool reuse)
{
    Map map = { .data_start = FILE_HEADER, .map_start = FILE_HEADER, .map_size = MAP_HEADER + 2 };
    Buffer fork = { 0 }, image = pack_map(&map);
    resize(&fork, FILE_HEADER);
    memcpy(fork.data, image.data, 16);
    append(&fork, image.data, image.size);
    const char *name = reuse ? setting("reused file") : 0;
    if (name) {
        Buffer old = { 0 };
        uint32_t start = number_setting("reused offset", 0);
        if (!read_file(name, &old) || start > old.size || old.size - start < FILE_HEADER)
            fail("missing reused block in %s", name);
        memcpy(fork.data + 16, old.data + start + 16, FILE_HEADER - 16);
    }
    return fork;
}

static void open_resource_file(void)
{
    drop(2); // permission
    uint32_t name = pop32(), folder = pop32();
    uint16_t volume = pop16();
    result16(0xffff);

    uint32_t stack = read32(SP), block = push_zeros(128);
    write16(block + 22, volume);
    write32(block + 48, folder);
    write32(block + 18, name);
    write32(A0, block);
    call_trap(0xa20a); // HOpenRF
    int16_t error = (int16_t)read16(block + 16);
    uint16_t file = read16(block + 24);
    if (!error && open_file(file)->fork->size < FILE_HEADER) {
        call_trap(0xa001); // Close
        error = END_OF_FILE;
    }
    write32(SP, stack);
    if (error) {
        set_error(error);
        return;
    }

    Buffer *fork = open_file(file)->fork;
    uint32_t start = get32(fork->data + 4), size = get32(fork->data + 12);
    if (start > fork->size || size > fork->size - start || size < MAP_HEADER + 2)
        fail("damaged resource file");
    uint32_t handle = new_handle(fork->data + start, size), map = read32(handle);
    memcpy(range(map, 16), fork->data, 16);
    write16(map + MAP_FILE, file);
    write32(map + MAP_NEXT, read32(LM_TOP_MAP));
    write32(LM_TOP_MAP, handle);
    write16(LM_CUR_MAP, file);
    uint32_t types = map + read16(map + MAP_TYPES), entries = types + 2 + TYPE_SIZE * (uint32_t)(uint16_t)(read16(types) + 1);
    for (; entries + ENTRY_SIZE <= map + read16(map + MAP_NAMES); entries += ENTRY_SIZE)
        write32(entries + 8, 0);
    result16(file);
    set_error(0);
}

static void open_by_name(void)
{
    uint32_t name = pop32();
    push16(0);
    push32(0);
    push32(name);
    push16(0);
    open_resource_file();
}

static void open_with_permission(void)
{
    uint16_t permission = pop16(), volume = pop16();
    uint32_t name = pop32();
    push16(volume);
    push32(0);
    push32(name);
    push16(permission);
    open_resource_file();
}

static void create_resource_file(void)
{
    MacString name = read_string(pop32());
    uint16_t folder = (uint16_t)pop32(), volume = pop16();
    set_error(create_resource_fork(folder ? folder : volume, name));
}

static void create_by_name(void)
{
    set_error(create_resource_fork(CURRENT_FOLDER, read_string(pop32())));
}

static bool release_entry(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    (void)map, (void)type_entry, (void)context;
    uint32_t handle = read32(entry + 8);
    write32(entry + 8, 0);
    if (handle)
        dispose_handle(handle);
    return false;
}

static void close_resource_file(void)
{
    uint16_t file = pop16();
    uint32_t map = map_of_file(file);
    if (!map) {
        set_error(NO_RESOURCE_FILE);
        return;
    }
    file = read16(map + MAP_FILE);
    push16(file);
    update_file();
    map = map_of_file(file);
    each_resource(map, release_entry, 0);
    for (uint32_t link = LM_TOP_MAP; read32(link); link = read32(read32(link)) + MAP_NEXT)
        if (read32(read32(link)) == map) {
            write32(link, read32(map + MAP_NEXT));
            break;
        }
    uint32_t first = first_map();
    if (file == read16(LM_CUR_MAP) && first)
        write16(LM_CUR_MAP, read16(first + MAP_FILE));
    dispose_handle(owner_of(map));

    uint32_t stack = read32(SP), block = push_zeros(128);
    write16(block + 24, file);
    write32(A0, block);
    call_trap(0xa001); // Close
    write32(SP, stack);
    set_error(0);
}

void install_resource_traps(void)
{
    static const TrapEntry entries[] = {
        { 0xa80d,           count_in_one },
        { 0xa81a,     open_resource_file },
        { 0xa81b,   create_resource_file },
        { 0xa81f,       get_one_resource },
        { 0xa820, get_one_named_resource },
        { 0xa992,        detach_resource },
        { 0xa994,       get_current_file },
        { 0xa997,           open_by_name },
        { 0xa998,               use_file },
        { 0xa999,            update_file },
        { 0xa99a,    close_resource_file },
        { 0xa99b,            set_loading },
        { 0xa9a0,      get_resource_trap },
        { 0xa9a1,     get_named_resource },
        { 0xa9a2,          load_resource },
        { 0xa9a3,       release_resource },
        { 0xa9a4,              home_file },
        { 0xa9a5,             saved_size },
        { 0xa9a6,         get_attributes },
        { 0xa9a7,         set_attributes },
        { 0xa9a8,               get_info },
        { 0xa9a9,               set_info },
        { 0xa9aa,       changed_resource },
        { 0xa9ab,           add_resource },
        { 0xa9ad,        remove_resource },
        { 0xa9af,              get_error },
        { 0xa9b0,         write_resource },
        { 0xa9b1,         create_by_name },
        { 0xa9b9,             get_cursor },
        { 0xa9ba,             get_string },
        { 0xa9c4,   open_with_permission },
        { 0xa9c5,              map_entry },
        { 0xa9f6,    get_file_attributes },
        { 0xa9f7,    set_file_attributes },
    };
    install_traps(entries, sizeof entries / sizeof *entries);
}
