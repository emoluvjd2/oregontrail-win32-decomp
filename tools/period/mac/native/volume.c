// Write a folder as a Macintosh disk image, for building on a Mac emulator.
//
// The image is one classic HFS volume with no partition map, which Mac
// emulators mount as a hard disk. A volume starts with two boot blocks and a
// header. A bitmap marks the blocks in use. Two sorted trees follow: one
// lists every file and folder, the other is for files in many pieces and
// starts empty. Each file here is written in one piece.
#include "mac.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    SECTOR = 512,
    NODE = 512,
    NODE_HEADER = 14,
    INDEX_NODE = 0,
    HEADER_NODE = 1,
    LEAF_NODE = 0xff,
    ABOVE_ROOT = 1,
    ROOT = 2,
    FIRST_ID = 16,
    FOLDER_RECORD = 1,
    FILE_RECORD = 2,
    FOLDER_LINK = 3,
    CATALOG_KEY = 37,
    EXTENT_KEY = 7,
    EXTENT_NODES = 64,
    SPARE_NODES = 512,
    MAP_BITS = 2048,
    UNMOUNTED_CLEANLY = 0x100,
};

typedef struct {
    uint32_t id, parent, count; // count is the number of items in a folder
    MacString name;
    bool folder;
    uint8_t info[32];
    Buffer data, resources;
    uint16_t data_start, resource_start;
} Item;

static Item *items;
static uint32_t item_count, item_room, next_id = FIRST_ID, block_bytes, now;

static uint16_t blocks(uint32_t size)
{
    return (uint16_t)((size + block_bytes - 1) / block_bytes);
}

static Item *add_item(uint32_t parent, const char *name, bool folder)
{
    if (item_count == item_room) {
        item_room = item_room ? item_room * 2 : 256;
        items = realloc(items, item_room * sizeof *items);
        if (!items)
            fail("not enough memory");
    }
    Item *item = items + item_count++;
    memset(item, 0, sizeof *item);
    item->parent = parent;
    item->folder = folder;
    item->name = to_mac_string(name);
    if (!item->name.size || item->name.size > 31 || memchr(item->name.data, ':', item->name.size))
        fail("%s is not a Macintosh file name", name);
    return item;
}

typedef struct {
    const char *path;
    uint32_t id;
} Folder;

static void add_folder(const char *path, uint32_t id);

// Windows keeps the second fork and the file type in these two folders.
static void add_entry(const char *name, void *context)
{
    const Folder *folder = context;
    if (!strcmp(name, ".") || !strcmp(name, "..") || !strcmp(name, "RESOURCE.FRK") || !strcmp(name, "FINDER.DAT"))
        return;
    size_t length = strlen(name);
    if (length > 6 && (!strcmp(name + length - 6, ".rdump") || !strcmp(name + length - 6, ".idump")))
        return;
    char *path = path_join(folder->path, name);
    if (is_folder(path)) {
        uint32_t id = next_id++;
        add_item(folder->id, name, true)->id = id;
        add_folder(path, id);
        return;
    }
    Item *item = add_item(folder->id, name, false);
    uint32_t size;
    item->id = next_id++;
    finder_info(path, item->info);
    file_type(path, &size, item->info); // plain text becomes a Mac text file
    memset(item->info + 8, 0, 8);       // Finder chooses the icon's place
    item->data = data_fork(path);
    item->resources = resource_fork(path);
}

static void add_folder(const char *path, uint32_t id)
{
    Folder folder = { path, id };
    list_folder(path, add_entry, &folder);
}

// ------------------------------------------------------------- Sorted trees

typedef struct {
    uint8_t key[1 + CATALOG_KEY]; // the first byte is the length of the rest
    uint8_t data[102];
    uint32_t size;
} Record;

static void set_key(uint8_t *key, uint32_t parent, MacString name)
{
    memset(key, 0, 1 + CATALOG_KEY);
    key[0] = (uint8_t)(6 + name.size);
    put32(key + 2, parent);
    key[6] = name.size;
    memcpy(key + 7, name.data, name.size);
}

static int compare_records(const void *a, const void *b)
{
    const uint8_t *x = ((const Record *)a)->key, *y = ((const Record *)b)->key;
    uint32_t p = get32(x + 2), q = get32(y + 2);
    if (p != q)
        return p < q ? -1 : 1;
    MacString m = { x[6], { 0 } }, n = { y[6], { 0 } };
    memcpy(m.data, x + 7, m.size);
    memcpy(n.data, y + 7, n.size);
    return compare_strings(m, n, false, true);
}

static uint8_t *node_at(Buffer *tree, uint32_t node)
{
    return tree->data + (size_t)node * NODE;
}

// Add one record to a node. The offsets of the records run backwards from the
// end of the node, and one more gives the start of the free space.
static bool add_record(uint8_t *node, const uint8_t *bytes, uint32_t size)
{
    uint32_t count = get16(node + 10);
    uint32_t start = count ? get16(node + NODE - 2 * (count + 1)) : NODE_HEADER;
    if (start + size + 2 * (count + 2) > NODE)
        return false;
    memcpy(node + start, bytes, size);
    put16(node + NODE - 2 * (count + 1), (uint16_t)start);
    put16(node + NODE - 2 * (count + 2), (uint16_t)(start + size));
    put16(node + 10, (uint16_t)(count + 1));
    return true;
}

static void start_node(Buffer *tree, uint32_t node, uint8_t kind, uint8_t level, uint32_t previous)
{
    uint8_t *page = node_at(tree, node);
    put32(page + 4, previous);
    page[8] = kind;
    page[9] = level;
    put16(page + NODE - 2, NODE_HEADER);
    if (previous)
        put32(node_at(tree, previous), node);
}

// Lay the sorted records out in leaves, then add a level of pointers above
// each level until a single node is left at the top.
static Buffer build_tree(const Record *records, uint32_t count, uint8_t key_length, uint32_t nodes)
{
    Buffer tree = { 0 };
    resize(&tree, nodes * NODE);
    uint32_t used = 1, first = 0, last = 0, level = 0;
    uint32_t *lower = 0, lower_count = 0; // the nodes of the level below

    if (count) {
        level = 1;
        lower = allocate(count * sizeof *lower);
        for (uint32_t i = 0; i < count; i++) {
            const Record *record = records + i;
            uint8_t bytes[1 + CATALOG_KEY + 1 + sizeof record->data];
            uint32_t key = (record->key[0] + 2u) / 2 * 2; // records start on even addresses
            memset(bytes, 0, sizeof bytes);
            memcpy(bytes, record->key, 1 + record->key[0]);
            memcpy(bytes + key, record->data, record->size);
            if (!last || !add_record(node_at(&tree, last), bytes, key + record->size)) {
                if (used == nodes)
                    fail("too many files for the disk image");
                start_node(&tree, used, LEAF_NODE, 1, last);
                last = lower[lower_count++] = used++;
                if (!first)
                    first = last;
                add_record(node_at(&tree, last), bytes, key + record->size);
            }
        }
    }
    uint32_t root = last;
    while (lower_count > 1) {
        uint32_t *upper = allocate(lower_count * sizeof *upper), upper_count = 0, current = 0;
        level++;
        for (uint32_t i = 0; i < lower_count; i++) {
            // A pointer holds the first key of the node below, at full length.
            uint8_t bytes[1 + CATALOG_KEY + 4] = { 0 };
            const uint8_t *below = node_at(&tree, lower[i]) + NODE_HEADER;
            memcpy(bytes, below, 1 + below[0]);
            bytes[0] = key_length;
            put32(bytes + 1 + key_length, lower[i]);
            if (!current || !add_record(node_at(&tree, current), bytes, 1u + key_length + 4)) {
                if (used == nodes)
                    fail("too many files for the disk image");
                start_node(&tree, used, INDEX_NODE, (uint8_t)level, current);
                current = upper[upper_count++] = used++;
                add_record(node_at(&tree, current), bytes, 1u + key_length + 4);
            }
        }
        lower = upper;
        lower_count = upper_count;
        root = current;
    }

    // The first node describes the tree and marks the nodes in use.
    uint8_t *header = tree.data;
    header[8] = HEADER_NODE;
    put16(header + 10, 3);
    put16(header + 14, (uint16_t)level);
    put32(header + 16, root);
    put32(header + 20, count);
    put32(header + 24, first);
    put32(header + 28, last);
    put16(header + 32, NODE);
    put16(header + 34, key_length);
    put32(header + 36, nodes);
    put32(header + 40, nodes - used);
    put16(header + NODE - 2, NODE_HEADER);
    put16(header + NODE - 4, 0x78);
    put16(header + NODE - 6, 0xf8);
    put16(header + NODE - 8, 0x1f8);
    for (uint32_t i = 0; i < used; i++)
        header[0xf8 + i / 8] |= (uint8_t)(0x80 >> i % 8);
    return tree;
}

static void put_run(uint8_t *run, uint16_t start, uint32_t size)
{
    if (!size)
        return;
    put16(run, start);
    put16(run + 2, blocks(size));
}

static Buffer build_catalog(const char *volume)
{
    uint32_t count = 2 + item_count, n = 0;
    for (uint32_t i = 0; i < item_count; i++)
        count += items[i].folder;
    Record *records = allocate(count * sizeof *records);
    MacString name = to_mac_string(volume), none = { 0 };

    // Each folder has a record under its parent and a link back from its
    // own number to that record. The disk itself is folder 2.
    for (uint32_t i = 0; i <= item_count; i++) {
        bool root = i == item_count;
        const Item *item = root ? 0 : items + i;
        uint32_t id = root ? ROOT : item->id, parent = root ? ABOVE_ROOT : item->parent;
        MacString title = root ? name : item->name;
        Record *record = records + n++;
        set_key(record->key, parent, title);
        uint8_t *data = record->data;
        if (root || item->folder) {
            uint32_t inside = 0;
            for (uint32_t j = 0; j < item_count; j++)
                inside += items[j].parent == id;
            record->size = 70;
            data[0] = FOLDER_RECORD;
            put16(data + 4, (uint16_t)inside);
            put32(data + 6, id);
            put32(data + 10, now);
            put32(data + 14, now);

            Record *link = records + n++;
            set_key(link->key, id, none);
            link->size = 46;
            link->data[0] = FOLDER_LINK;
            put32(link->data + 10, parent);
            link->data[14] = title.size;
            memcpy(link->data + 15, title.data, title.size);
        } else {
            record->size = 102;
            data[0] = FILE_RECORD;
            memcpy(data + 4, item->info, 16);
            put32(data + 20, id);
            put32(data + 26, item->data.size);
            put32(data + 30, (uint32_t)blocks(item->data.size) * block_bytes);
            put32(data + 36, item->resources.size);
            put32(data + 40, (uint32_t)blocks(item->resources.size) * block_bytes);
            put32(data + 44, now);
            put32(data + 48, now);
            memcpy(data + 56, item->info + 16, 16);
            put_run(data + 74, item->data_start, item->data.size);
            put_run(data + 86, item->resource_start, item->resources.size);
        }
    }
    qsort(records, n, sizeof *records, compare_records);
    // Leave room for the files the build creates. The first node can mark
    // 2,048 nodes as used, and the Mac enlarges the tree if it needs more.
    uint32_t nodes = SPARE_NODES + n / 2;
    if (nodes > MAP_BITS)
        nodes = MAP_BITS;
    nodes -= nodes % (block_bytes / NODE);
    return build_tree(records, n, CATALOG_KEY, nodes);
}

// ------------------------------------------------------------------ The disk

static void place(Buffer *image, uint32_t first, uint16_t block, const Buffer *fork)
{
    if (fork->size)
        memcpy(image->data + first + (size_t)block * block_bytes, fork->data, fork->size);
}

void write_volume(const char *folder, const char *output, const char *name, uint32_t sectors)
{
    if (!is_folder(folder))
        fail("no folder %s", folder);
    if (sectors < 1600 || sectors > 4 * 1024 * 2048)
        fail("choose a disk size from 800 KB to 2 GB");
    MacString title = to_mac_string(name);
    if (!title.size || title.size > 27)
        fail("a disk name has 1 to 27 characters");
    // Mac time counts seconds from 1904, in local time.
    time_t clock = time(0);
    struct tm local = *localtime(&clock), utc = *gmtime(&clock);
    local.tm_isdst = utc.tm_isdst = 0;
    now = (uint32_t)(clock + (mktime(&local) - mktime(&utc)) + 2082844800u);

    // At most 65,535 blocks fit, so larger disks use larger blocks.
    block_bytes = SECTOR * ((sectors + 65535) / 65536);
    uint32_t map_sectors = 1, total;
    for (;;) {
        total = (sectors - 3 - map_sectors - 2) / (block_bytes / SECTOR);
        if ((total + 4095) / 4096 <= map_sectors)
            break;
        map_sectors++;
    }
    uint32_t first = (3 + map_sectors) * SECTOR;
    add_folder(full_path(folder), ROOT);

    // The two trees come first, then the forks of each file.
    uint32_t next = 0;
    Buffer extents = build_tree(0, 0, EXTENT_KEY, EXTENT_NODES * NODE / block_bytes * block_bytes / NODE);
    uint16_t extents_start = (uint16_t)next;
    next += blocks(extents.size);
    Buffer sized = build_catalog(name); // the catalog's size does not depend on where the files are
    uint16_t catalog_start = (uint16_t)next;
    next += blocks(sized.size);
    uint32_t files = 0, folders = 0, root_files = 0, root_folders = 0;
    for (uint32_t i = 0; i < item_count; i++) {
        Item *item = items + i;
        if (item->folder) {
            folders++;
            root_folders += item->parent == ROOT;
            continue;
        }
        files++;
        root_files += item->parent == ROOT;
        item->data_start = (uint16_t)next;
        next += blocks(item->data.size);
        item->resource_start = (uint16_t)next;
        next += blocks(item->resources.size);
        if (next > total)
            fail("the files need a larger disk image");
    }
    Buffer catalog = build_catalog(name);

    Buffer image = { 0 };
    resize(&image, sectors * SECTOR);
    place(&image, first, extents_start, &extents);
    place(&image, first, catalog_start, &catalog);
    for (uint32_t i = 0; i < item_count; i++) {
        place(&image, first, items[i].data_start, &items[i].data);
        place(&image, first, items[i].resource_start, &items[i].resources);
    }
    for (uint32_t i = 0; i < next; i++)
        image.data[3 * SECTOR + i / 8] |= (uint8_t)(0x80 >> i % 8);

    uint8_t *header = image.data + 2 * SECTOR;
    put16(header, 0x4244); // "BD", a classic HFS volume
    put32(header + 2, now);
    put32(header + 6, now);
    put16(header + 10, UNMOUNTED_CLEANLY);
    put16(header + 12, (uint16_t)root_files);
    put16(header + 14, 3);
    put16(header + 16, (uint16_t)next);
    put16(header + 18, (uint16_t)total);
    put32(header + 20, block_bytes);
    put32(header + 24, 4 * block_bytes);
    put16(header + 28, (uint16_t)(first / SECTOR));
    put32(header + 30, next_id);
    put16(header + 34, (uint16_t)(total - next));
    header[36] = title.size;
    memcpy(header + 37, title.data, title.size);
    put32(header + 70, 1);
    put32(header + 74, extents.size);
    put32(header + 78, catalog.size);
    put16(header + 82, (uint16_t)root_folders);
    put32(header + 84, files);
    put32(header + 88, folders);
    put32(header + 130, extents.size);
    put_run(header + 134, extents_start, extents.size);
    put32(header + 146, catalog.size);
    put_run(header + 150, catalog_start, catalog.size);
    // A spare copy of the header sits in the second-last sector.
    memcpy(image.data + (size_t)(sectors - 2) * SECTOR, header, 162);
    write_file(output, image.data, image.size);
}
