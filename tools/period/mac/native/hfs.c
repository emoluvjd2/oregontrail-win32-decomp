// Copy files from a Macintosh disk image.
//
// The image holds a classic HFS volume. Its catalog lists every file and
// folder in linked blocks, called leaves.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum {
    VOLUME_HEADER = 1024,
    LEAF_SIZE = 512,
    KEY_PARENT = 2,
    KEY_NAME = 6,
    ROOT_FOLDER = 2,
    CATALOG_FILE = 4,
    FOLDER_RECORD = 1,
    FILE_RECORD = 2,
    DATA_FORK = 0,
    RESOURCE_FORK = 0xff,
};

static Buffer image, catalog, overflow;

static const uint8_t *at(const Buffer *data, uint64_t offset, uint32_t size)
{
    if (offset > data->size || size > data->size - offset)
        fail("the disk image is damaged");
    return data->data + offset;
}

// Visit every record in the leaves of a tree until the visitor returns true.
typedef bool EachRecord(const uint8_t *key, const uint8_t *record, uint32_t room, void *context);

static bool each_record(const Buffer *tree, EachRecord *visit, void *context)
{
    if (tree->size < LEAF_SIZE)
        return false;
    uint32_t leaves = tree->size / LEAF_SIZE;
    for (uint32_t leaf = get32(at(tree, 24, 4)); leaf && leaves--;) {
        const uint8_t *page = at(tree, (uint64_t)leaf * LEAF_SIZE, LEAF_SIZE);
        for (int i = 0; i < get16(page + 10) && i < LEAF_SIZE / 2; i++) {
            uint32_t offset = get16(page + LEAF_SIZE - 2 * (i + 1));
            if (offset + KEY_NAME + 1 > LEAF_SIZE)
                fail("the disk image is damaged");
            const uint8_t *key = page + offset;
            uint32_t record = offset + (key[0] + 2u) / 2 * 2;
            if (record >= LEAF_SIZE)
                fail("the disk image is damaged");
            if (visit(key, page + record, LEAF_SIZE - record, context))
                return true;
        }
        leaf = get32(page);
    }
    return false;
}

typedef struct {
    uint32_t file, start;
    uint8_t fork;
    const uint8_t *runs;
} Search;

static bool later_runs(const uint8_t *key, const uint8_t *record, uint32_t room, void *context)
{
    Search *search = context;
    if (key[0] != 7 || room < 12 || key[1] != search->fork || get32(key + 2) != search->file)
        return false;
    if (get16(key + 6) != search->start)
        return false;
    search->runs = record;
    return true;
}

// A file occupies up to three runs of disk blocks. A second tree lists the
// runs of a file in more pieces, such as a log that grew during a build.
static Buffer read_fork(const uint8_t *runs, uint32_t size, uint32_t file, uint8_t fork)
{
    const uint8_t *header = at(&image, VOLUME_HEADER, 162);
    uint64_t first = 512 * (uint64_t)get16(header + 28), block = get32(header + 20);
    Buffer out = { 0 };
    uint32_t done = 0;
    while (out.size < size) {
        for (int i = 0; i < 3 && out.size < size; i++) {
            uint32_t count = get16(runs + 4 * i + 2);
            uint64_t length = block * count;
            if (length > size - out.size)
                length = size - out.size;
            append(&out, at(&image, first + block * get16(runs + 4 * i), (uint32_t)length), (uint32_t)length);
            done += count;
        }
        if (out.size == size)
            break;
        Search search = { file, done, fork, 0 };
        if (!each_record(&overflow, later_runs, &search))
            fail("a file on the disk image is in too many pieces");
        runs = search.runs;
    }
    return out;
}

static void open_image(const char *source)
{
    if (!read_file(source, &image))
        fail("cannot read %s", source);
    const uint8_t *header = at(&image, VOLUME_HEADER, 162);
    if (get16(header) != 0x4244)
        fail("%s is not a raw image of a Macintosh disk", source);
    overflow = read_fork(header + 134, get32(header + 130), 0, DATA_FORK);
    catalog = read_fork(header + 150, get32(header + 146), CATALOG_FILE, DATA_FORK);
}

typedef struct {
    uint32_t folder, length;
    const char *name;
    const uint8_t *record;
} Name;

static bool same_name(const uint8_t *key, const uint8_t *record, uint32_t room, void *context)
{
    Name *name = context;
    if (get32(key + KEY_PARENT) != name->folder || key[KEY_NAME] != name->length)
        return false;
    if (room < 102 && record[0] == FILE_RECORD)
        return false;
    if (memcmp(key + KEY_NAME + 1, name->name, name->length))
        return false;
    name->record = record;
    return true;
}

// Follow a path such as work:Trail from the top of the disk. An empty path
// is the top folder.
static const uint8_t *find(const char *source, const char *path, bool folder, uint32_t *id)
{
    Name name = { ROOT_FOLDER, 0, path, 0 };
    *id = ROOT_FOLDER;
    while (*name.name) {
        name.length = (uint32_t)strcspn(name.name, ":");
        bool last = !name.name[name.length];
        if (!each_record(&catalog, same_name, &name) || name.record[0] != (last && !folder ? FILE_RECORD : FOLDER_RECORD))
            fail("no %s on %s", path, source);
        if (last && !folder)
            return name.record;
        *id = name.folder = get32(name.record + 6);
        name.name += name.length + !last;
    }
    if (!folder)
        fail("no %s on %s", path, source);
    return 0;
}

void copy_resource_fork(const char *source, const char *path, const char *output)
{
    uint32_t folder;
    open_image(source);
    const uint8_t *record = find(source, path, false, &folder);
    Buffer fork = read_fork(record + 86, get32(record + 36), get32(record + 20), RESOURCE_FORK);
    write_file(output, fork.data, fork.size);
}

typedef struct {
    uint32_t folder;
    const char *output;
} Copy;

// Text comes back with Windows line ends, so a build log opens in Notepad.
static bool copy_file(const uint8_t *key, const uint8_t *record, uint32_t room, void *context)
{
    const Copy *copy = context;
    if (get32(key + KEY_PARENT) != copy->folder || record[0] != FILE_RECORD || room < 102)
        return false;
    char *path = path_join(copy->output, from_mac(key + KEY_NAME + 1, key[KEY_NAME]));
    Buffer data = read_fork(record + 74, get32(record + 26), get32(record + 20), DATA_FORK);
    Buffer resources = read_fork(record + 86, get32(record + 36), get32(record + 20), RESOURCE_FORK);
    if (!memcmp(record + 4, "TEXT", 4)) {
        char *lines = from_mac(data.data, data.size);
        Buffer out = { 0 };
        for (char *line = lines; *line; line++) {
            if (*line == '\n')
                append(&out, "\r", 1);
            append(&out, line, 1);
        }
        write_file(path, out.data, out.size);
    } else {
        write_file(path, data.data, data.size);
    }
    if (resources.size)
        write_file(text("%s.rsrc", path), resources.data, resources.size);
    return false;
}

// Copy every file in one folder of the disk. A second fork is saved beside
// its file with .rsrc after the name.
void copy_folder(const char *source, const char *path, const char *output)
{
    Copy copy = { 0, full_path(output) };
    open_image(source);
    find(source, path, true, &copy.folder);
    make_folder(copy.output);
    each_record(&catalog, copy_file, &copy);
}
