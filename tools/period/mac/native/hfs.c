// Copy the resource fork of one file from a Macintosh diskette image.
//
// The image holds a classic HFS volume. Its catalog lists every file and
// folder in linked blocks, called leaves.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum {
    VOLUME_HEADER = 1024, LEAF_SIZE = 512, KEY_PARENT = 2, KEY_NAME = 6,
    ROOT_FOLDER = 2, FOLDER_RECORD = 1, FILE_RECORD = 2,
};

static Buffer image;

static const uint8_t *at(const Buffer *data, uint64_t offset, uint32_t size) {
    if (offset > data->size || size > data->size - offset) fail("the disk image is damaged");
    return data->data + offset;
}

// A file occupies up to three runs of disk blocks. The catalog and Finder on
// a diskette never need more.
static Buffer read_runs(const uint8_t *runs, uint32_t size) {
    const uint8_t *header = at(&image, VOLUME_HEADER, 162);
    uint64_t first = 512 * (uint64_t)get16(header + 28), block = get32(header + 20);
    Buffer out = {0};
    for (int i = 0; i < 3 && out.size < size; i++) {
        uint64_t length = block * get16(runs + 4 * i + 2);
        if (length > size - out.size) length = size - out.size;
        append(&out, at(&image, first + block * get16(runs + 4 * i), (uint32_t)length), (uint32_t)length);
    }
    if (out.size != size) fail("a file on the disk image is in too many pieces");
    return out;
}

// Find a name in a folder and return its catalog record.
static const uint8_t *find_record(const Buffer *catalog, uint32_t folder, const char *name, uint32_t length) {
    uint32_t leaves = catalog->size / LEAF_SIZE;
    for (uint32_t leaf = get32(at(catalog, 24, 4)); leaf && leaves--; ) {
        const uint8_t *page = at(catalog, (uint64_t)leaf * LEAF_SIZE, LEAF_SIZE);
        for (int i = 0; i < get16(page + 10) && i < LEAF_SIZE / 2; i++) {
            uint32_t offset = get16(page + LEAF_SIZE - 2 * (i + 1));
            if (offset + KEY_NAME + 1 > LEAF_SIZE) fail("the disk image is damaged");
            const uint8_t *key = page + offset;
            uint32_t record = offset + (key[0] + 2u) / 2 * 2;
            if (get32(key + KEY_PARENT) != folder || key[KEY_NAME] != length) continue;
            if (record + 102 > LEAF_SIZE && page[record] == FILE_RECORD) continue;
            if (!memcmp(key + KEY_NAME + 1, name, length)) return page + record;
        }
        leaf = get32(page);
    }
    return 0;
}

void copy_resource_fork(const char *source, const char *path, const char *output) {
    if (!read_file(source, &image)) fail("cannot read %s", source);
    const uint8_t *header = at(&image, VOLUME_HEADER, 162);
    if (get16(header) != 0x4244) fail("%s is not a raw image of a Macintosh diskette", source);
    Buffer catalog = read_runs(header + 150, get32(header + 146));

    uint32_t folder = ROOT_FOLDER;
    for (const char *name = path;;) {
        uint32_t length = (uint32_t)strcspn(name, ":");
        const uint8_t *record = find_record(&catalog, folder, name, length);
        bool last = !name[length];
        if (!record || record[0] != (last ? FILE_RECORD : FOLDER_RECORD)) fail("no %s on %s", path, source);
        if (last) {
            Buffer fork = read_runs(record + 86, get32(record + 36));
            write_file(output, fork.data, fork.size);
            return;
        }
        folder = get32(record + 6);
        name += length + 1;
    }
}
