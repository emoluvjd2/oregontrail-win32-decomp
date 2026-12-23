/* Extract the two Win95 resource sets with the VC4 host compiler.
 * Read the PE tree without loading or running either program. LINK expects
 * the .res records in payload order, which differs from directory order. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../input_time.h"

typedef struct {
    DWORD type, name, offset, size;
    WORD language;
} Resource;

static unsigned char *section;
static DWORD length, base;
static Resource items[521];
static unsigned count;
static FILE *output;

static void fail(const char *message)
{
    fprintf(stderr, "resources: %s\n", message);
    exit(1);
}

/* All offsets in the directory are relative to the start of .rsrc. */
static unsigned char *at(DWORD offset, DWORD size)
{
    if (offset > length || size > length - offset)
        fail("invalid resource range");
    return section + offset;
}

static void readDirectory(DWORD offset, int level, DWORD type, DWORD name)
{
    IMAGE_RESOURCE_DIRECTORY dir;
    DWORD i, total, id, child;
    IMAGE_RESOURCE_DATA_ENTRY data;
    Resource *item;

    memcpy(&dir, at(offset, sizeof(dir)), sizeof(dir));
    offset += sizeof(dir);
    total = dir.NumberOfNamedEntries + dir.NumberOfIdEntries;
    if (!total || total > 521)
        fail("unexpected resource count");
    for (i = 0; i < total; ++i, offset += 8) {
        memcpy(&id, at(offset, 4), 4);
        memcpy(&child, at(offset + 4, 4), 4);
        if (level < 2) {
            if (!(child & 0x80000000UL))
                fail("missing resource directory");
            readDirectory(child & 0x7fffffffUL, level + 1,
                          level ? type : id, level ? id : 0);
        } else {
            if (id > 65535 || count == sizeof(items) / sizeof(items[0]))
                fail("unexpected language or extra resource");
            memcpy(&data, at(child, sizeof(data)), sizeof(data));
            item = &items[count++];
            item->type = type;
            item->name = name;
            item->language = (WORD)id;
            item->offset = data.OffsetToData - base;
            item->size = data.Size;
            at(item->offset, item->size);
        }
    }
}

static int byPosition(const void *a, const void *b)
{
    DWORD x = ((const Resource *)a)->offset;
    DWORD y = ((const Resource *)b)->offset;
    return x < y ? -1 : x > y;
}

static void writeBytes(const void *p, DWORD n)
{
    if (fwrite(p, 1, n, output) != n)
        fail("cannot write .res");
}

static void writeLong(DWORD value)
{
    writeBytes(&value, 4);
}

/* An ordinal uses a 0xffff marker. PE strings start with a character
 * count, whereas .res strings end with a zero UTF-16 code unit. */
static DWORD identifier(DWORD id, int emit)
{
    WORD characters, zero = 0;
    DWORD offset = id & 0x7fffffffUL;
    if (!(id & 0x80000000UL)) {
        if (id > 65535)
            fail("invalid resource ordinal");
        if (emit)
            writeLong((id << 16) | 0xffff);
        return 4;
    }
    memcpy(&characters, at(offset, 2), 2);
    if (emit) {
        writeBytes(at(offset + 2, 2 * characters), 2 * characters);
        writeBytes(&zero, 2);
    }
    return 2 * characters + 2;
}

static void pad(DWORD size)
{
    DWORD zero = 0;
    writeBytes(&zero, (4 - (size & 3)) & 3);
}

static void writeRecord(const Resource *item)
{
    DWORD names = identifier(item->type, 0) + identifier(item->name, 0);
    WORD flags = 0x0030;  /* movable, shareable */
    if (item->type >= 1 && item->type <= 3)
        flags = 0x1010;   /* discardable cursor, bitmap or icon */
    else if ((item->type >= 4 && item->type <= 6) ||
             item->type == 8 || item->type == 9 || item->type == 11 ||
             item->type == 12 || item->type == 14 || item->type == 16)
        flags = 0x1030;
    writeLong(item->size);
    writeLong(24 + ((names + 3) & ~3UL));
    identifier(item->type, 1);
    identifier(item->name, 1);
    pad(names);
    writeLong(0);
    writeBytes(&flags, 2);
    writeBytes(&item->language, 2);
    writeLong(0);
    writeLong(0);
    writeBytes(at(item->offset, item->size), item->size);
    pad(item->size);
}

/* Store the linker and librarian clock readings separately from the
 * resources. Only the EXE has an export directory. Keep no export data. */
static void saveTimes(FILE *input, const IMAGE_NT_HEADERS *pe, const char *path)
{
    DWORD exports = pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
    DWORD libraryTime = 0;
    unsigned i;
    FILE *times;

    if (!(pe->FileHeader.Characteristics & IMAGE_FILE_DLL)) {
        for (i = 0; i < pe->FileHeader.NumberOfSections; ++i) {
            IMAGE_SECTION_HEADER header;
            IMAGE_EXPORT_DIRECTORY directory;
            DWORD offset;
            if (!fread(&header, sizeof(header), 1, input))
                fail("truncated PE section table");
            offset = exports - header.VirtualAddress;
            if (exports < header.VirtualAddress || offset >= header.SizeOfRawData)
                continue;
            if (offset > 0x7fffffffUL ||
                sizeof(directory) > header.SizeOfRawData - offset ||
                header.PointerToRawData > 0x7fffffffUL - offset ||
                fseek(input, header.PointerToRawData + offset, SEEK_SET) ||
                !fread(&directory, sizeof(directory), 1, input))
                fail("cannot read export date");
            libraryTime = directory.TimeDateStamp;
            break;
        }
        if (!libraryTime)
            fail("missing export date");
    }
    times = fopen(path, "wb");
    if (!times || fprintf(times, "%lu %lu\n", pe->FileHeader.TimeDateStamp, libraryTime) < 0 ||
        fclose(times))
        fail("cannot save linker dates");
}

int main(int argc, char **argv)
{
    FILE *input;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS pe;
    IMAGE_SECTION_HEADER header;
    unsigned i, expected;
    /* Microsoft's 32-bit .res format starts with an empty ordinal pair. */
    static DWORD empty[8] = { 0, 32, 0xffff, 0xffff };

    if (argc != 3 && (argc != 5 || strcmp(argv[3], "-date")))
        fail("usage: resources input.exe output.res [-date output.utc]");
    input = fopen(argv[1], "rb");
    if (!input || !fread(&dos, sizeof(dos), 1, input) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE ||
        fseek(input, dos.e_lfanew, SEEK_SET) ||
        !fread(&pe, sizeof(pe), 1, input) ||
        pe.Signature != IMAGE_NT_SIGNATURE ||
        pe.FileHeader.SizeOfOptionalHeader != sizeof(pe.OptionalHeader))
        fail("cannot read Win95 PE header");
    for (i = 0; i < pe.FileHeader.NumberOfSections; ++i) {
        if (!fread(&header, sizeof(header), 1, input))
            fail("truncated PE section table");
        if (memcmp(header.Name, ".rsrc\0", 6) == 0)
            break;
    }
    if (i == pe.FileHeader.NumberOfSections || header.SizeOfRawData > 32UL * 1024 * 1024)
        fail("expected a Win95 game resource section");
    base = header.VirtualAddress;
    length = header.SizeOfRawData;
    section = malloc(length);
    if (!section || fseek(input, header.PointerToRawData, SEEK_SET) ||
        !fread(section, length, 1, input))
        fail("cannot read resources");
    readDirectory(0, 0, 0, 0);
    expected = (pe.FileHeader.Characteristics & IMAGE_FILE_DLL) ? 521 : 422;
    if (count != expected)
        fail("wrong game edition");
    qsort(items, count, sizeof(Resource), byPosition);
    output = fopen(argv[2], "wb");
    if (!output)
        fail("cannot create .res");
    writeBytes(empty, sizeof(empty));
    for (i = 0; i < count; ++i)
        writeRecord(&items[i]);
    if (fclose(output))
        fail("cannot close .res");
    /* Give only this extracted copy the resource directory's recorded
     * time. The original .res file's filesystem dates are unknown.
     * CVTRES still supplies its own time when it converts the file. */
    if (argc == 5) {
        IMAGE_RESOURCE_DIRECTORY root;
        memcpy(&root, section, sizeof(root));
        if (!set_input_time(argv[2], root.TimeDateStamp))
            fail("cannot set the extracted resource file date");
        if (fseek(input, dos.e_lfanew + sizeof(pe), SEEK_SET))
            fail("cannot find the section table");
        saveTimes(input, &pe, argv[4]);
    }
    fclose(input);
    printf("%u resources in %s\n", count, argv[2]);
    free(section);
    return 0;
}
