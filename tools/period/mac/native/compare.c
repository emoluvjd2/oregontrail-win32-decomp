// Compare two Macintosh resource forks, one resource at a time.
//
// A fork has a header, the contents of every resource and a map that lists
// them. Two files can hold exactly the same resources and still differ in
// the header and the map, which also record details of the Mac that saved
// the file. This report keeps the two kinds of difference apart.
#include "mac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t type, size, name_size;
    uint16_t id;
    uint8_t attributes;
    const uint8_t *data, *name;
} Resource;

typedef struct {
    Buffer fork;
    uint32_t data, map, map_size, count;
    Resource *list;
} Fork;

static const uint8_t *part(const Fork *fork, uint64_t offset, uint32_t size, const char *path)
{
    if (offset > fork->fork.size || size > fork->fork.size - offset)
        fail("%s is not a resource fork", path);
    return fork->fork.data + offset;
}

static Fork read_resources(const char *path)
{
    Fork fork = { 0 };
    if (!read_file(path, &fork.fork))
        fail("cannot read %s", path);
    const uint8_t *header = part(&fork, 0, 16, path);
    fork.data = get32(header);
    fork.map = get32(header + 4);
    fork.map_size = get32(header + 12);
    const uint8_t *map = part(&fork, fork.map, 30, path);
    uint32_t types = fork.map + get16(map + 24), names = fork.map + get16(map + 26);
    uint32_t kinds = (uint16_t)(get16(part(&fork, types, 2, path)) + 1);
    for (int pass = 0; pass < 2; pass++) {
        uint32_t n = 0;
        for (uint32_t i = 0; i < kinds; i++) {
            const uint8_t *kind = part(&fork, types + 2 + 8 * i, 8, path);
            for (uint32_t j = 0; j <= get16(kind + 4); j++, n++) {
                if (!pass)
                    continue;
                const uint8_t *entry = part(&fork, types + get16(kind + 6) + 12 * j, 12, path);
                Resource *resource = fork.list + n;
                uint32_t offset = fork.data + (get32(entry + 4) & 0xffffff);
                resource->type = get32(kind);
                resource->id = get16(entry);
                resource->attributes = entry[4] & (uint8_t)~RES_CHANGED;
                resource->size = get32(part(&fork, offset, 4, path));
                resource->data = part(&fork, offset + 4, resource->size, path);
                if (get16(entry + 2) != 0xffff) {
                    const uint8_t *name = part(&fork, names + get16(entry + 2), 1, path);
                    resource->name_size = name[0];
                    resource->name = part(&fork, names + get16(entry + 2) + 1, name[0], path);
                }
            }
        }
        fork.count = n;
        if (!pass)
            fork.list = allocate((n + 1) * sizeof *fork.list);
    }
    return fork;
}

static const Resource *find(const Fork *fork, const Resource *like)
{
    for (uint32_t i = 0; i < fork->count; i++)
        if (fork->list[i].type == like->type && fork->list[i].id == like->id)
            return fork->list + i;
    return 0;
}

static void show(const char *problem, const Resource *resource)
{
    printf("  '%c%c%c%c' %d: %s\n", resource->type >> 24, resource->type >> 16 & 255, resource->type >> 8 & 255, resource->type & 255, (int16_t)resource->id, problem);
}

// Say how much of a resource differs when both copies have the same length.
static void show_contents(const Resource *x, const Resource *y)
{
    if (x->size != y->size) {
        show(text("%u bytes in the original, %u in the rebuilt file", (unsigned)x->size, (unsigned)y->size), x);
        return;
    }
    uint32_t count = 0;
    for (uint32_t i = 0; i < x->size; i++)
        count += x->data[i] != y->data[i];
    show(text("%u of %u bytes differ", (unsigned)count, (unsigned)x->size), x);
}

// Returns 0 if every resource matches, even when other bytes differ.
int compare_resource_forks(const char *original, const char *rebuilt)
{
    Fork a = read_resources(original), b = read_resources(rebuilt);
    uint32_t different = 0, listed = 0, placed = 0;
    for (uint32_t i = 0; i < a.count; i++) {
        const Resource *x = a.list + i, *y = find(&b, x);
        if (!y) {
            show("missing from the rebuilt file", x);
            different++;
        } else if (x->size != y->size || memcmp(x->data, y->data, x->size)) {
            show_contents(x, y);
            different++;
        } else if (x->attributes != y->attributes || x->name_size != y->name_size || (x->name_size && memcmp(x->name, y->name, x->name_size))) {
            show("different name or attributes", x);
            different++;
        } else {
            if (i >= b.count || b.list[i].type != x->type || b.list[i].id != x->id)
                listed++;
            if (x->data - a.fork.data != y->data - b.fork.data)
                placed++;
        }
    }
    for (uint32_t i = 0; i < b.count; i++)
        if (!find(&a, b.list + i)) {
            show("only in the rebuilt file", b.list + i);
            different++;
        }
    printf("%u resources in the original, %u in the rebuilt file.\n", (unsigned)a.count, (unsigned)b.count);
    if (different)
        printf("%u resource%s.\n", (unsigned)different, different == 1 ? " differs" : "s differ");
    else
        printf("Every resource has the same type, number, name, attributes and contents.\n");
    if (placed)
        printf("%u of them are stored at a different place in the file.\n", (unsigned)placed);
    if (listed)
        printf("%u of them are listed in a different order.\n", (unsigned)listed);

    // Count the other differences by the part of the file they fall in.
    uint32_t header = 0, contents = 0, map = 0, size = a.fork.size < b.fork.size ? a.fork.size : b.fork.size;
    for (uint32_t i = 0; i < size; i++) {
        if (a.fork.data[i] == b.fork.data[i])
            continue;
        if (i < 256)
            header++;
        else if (i >= a.map)
            map++;
        else
            contents++;
    }
    if (a.fork.size != b.fork.size)
        printf("The files have different lengths: %u and %u bytes.\n", (unsigned)a.fork.size, (unsigned)b.fork.size);
    else if (!header && !contents && !map)
        printf("The two files match byte for byte.\n");
    else
        printf("%u bytes differ: %u in the header, %u among the resources, %u in the resource map.\n", (unsigned)(header + contents + map), (unsigned)header, (unsigned)contents,
            (unsigned)map);
    return different ? 1 : 0;
}
