/* Extract data from the English Windows 3.1 edition into Borland .RES files.
 *
 * RLINK preserves the input order. The first NE resource, RT_NAMETABLE,
 * lets us recover text names that RLINK changed into integer IDs. RLINK
 * recreates this table when it binds the new file. Only read resources,
 * never program segments, the module header or its debug data as assets.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned short Word;
typedef unsigned long Dword;
typedef unsigned char Byte;

static void require(int ok, const char *reason)
{
    if (!ok) {
        fprintf(stderr, "res16: %s\n", reason);
        exit(1);
    }
}

static Word word(const Byte *p)
{
    return (Word)(p[0] + p[1] * 256);
}

static Dword dword(const Byte *p)
{
    return word(p) + ((Dword)word(p + 2) << 16);
}

/* These two releases share the same NE images. Check the input before
 * interpreting the edition-specific padding on their preload records. */
static Dword checksum(const Byte *data, Dword size)
{
    Dword crc = 0xffffffffUL;
    int bit;
    while (size--) {
        crc ^= *data++;
        for (bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320UL : 0);
    }
    return ~crc;
}

static void ordinal(FILE *out, Word id)
{
    fputc(255, out);
    fwrite(&id, 2, 1, out);
}

static const char *lookup(const Byte *names, Dword bytes, Word type, Word id)
{
    Dword length;
    while (bytes >= 2 && (length = word(names)) != 0) {
        require(length > 8 && length <= bytes && names[6] == 0 &&
                names[length - 1] == 0, "Invalid Borland name table");
        if (word(names + 2) == type && word(names + 4) == (id | 0x8000))
            return (const char *)names + 7;
        names += length;
        bytes -= length;
    }
    return NULL;
}

/* PRELOAD resources have sector padding on disk. RLINK adds it again
 * if we present a full sector. Every preloaded 8-bit picture on these
 * discs ends in a nonzero DWORD. A bitmap descriptor uses five words,
 * and a raised panel uses four. Leave non-preload sector sizes alone. */
static Dword unpadded(const Byte *data, Dword size, Word type, int dll)
{
    Dword n;
    if (type == 10) {
        n = size;
        while (n && data[n - 1] == 0)
            --n;
        n = (n + 3) & ~3UL;
    } else {
        require(!dll && (type == 2002 || type == 2010),
                "Unexpected preload type");
        n = type == 2002 ? 10 : 8;
    }
    require(n <= size && n > size - 512, "Unexpected preload size");
    return n;
}

int main(int argc, char **argv)
{
    FILE *in, *out;
    Byte *image;
    const Byte *ne, *entry, *end, *names = NULL, *item;
    const char *name;
    Dword bytes, header, namesSize = 0, offset, size, i, n;
    Word count, type, id, flags;
    int dll, total = 0;
    require(argc == 3, "Usage: res16 input output.res");
    in = fopen(argv[1], "rb");
    require(in != NULL && !fseek(in, 0, SEEK_END), "Cannot open input");
    bytes = ftell(in);
    dll = bytes == 23676416;
    require(dll || bytes == 4624766, "Expected OREGONSP.DLL or OREGON.EXE");
    rewind(in);
    image = (Byte *)malloc(bytes);
    require(image && fread(image, 1, bytes, in) == bytes, "Read failed");
    fclose(in);
    require(checksum(image, bytes) == (dll ? 0xfc2f0168UL : 0x022b322dUL),
            "Wrong Windows 3.1 CD edition");

    header = dword(image + 60);
    require(header <= bytes - 65536 && word(image) == 0x5a4d, "Missing DOS header");
    ne = image + header;
    entry = ne + word(ne + 0x24);
    end = ne + word(ne + 0x26);
    require(word(ne) == 0x454e && entry >= ne + 64 && entry + 4 <= end &&
            word(entry) == 9 && word(ne + 0x32) == 9, "Expected 512-byte NE sectors");
    entry += 2;
    out = fopen(argv[2], "wb");
    require(out != NULL, "Cannot create output");
    while (entry + 2 <= end && word(entry)) {
        require(entry + 8 <= end && (word(entry) & 0x8000), "Invalid type");
        type = word(entry) & 0x7fff;
        count = word(entry + 2);
        entry += 8;
        require(count && count <= (end - entry) / 12, "Invalid resource count");
        for (; count; --count, entry += 12) {
            offset = word(entry) * 512UL;
            size = word(entry + 2) * 512UL;
            flags = word(entry + 4) & 0x1070;
            id = word(entry + 6) & 0x7fff;
            require(offset >= (Dword)(end - image) && offset <= bytes && size &&
                    size <= bytes - offset && (word(entry + 6) & 0x8000), "Invalid entry");

            /* Reject overlap with any initialized segment or its fixups. */
            item = ne + word(ne + 0x22);
            n = word(ne + 0x1c);
            require(item + n * 8 <= ne + word(ne + 0x24), "Invalid segment table");
            for (i = 0; i < n; ++i, item += 8) {
                Dword first = word(item) * 512UL, limit;
                if (!first)
                    continue;
                limit = first + (word(item + 2) ? word(item + 2) : 65536UL);
                if (word(item + 4) & 0x100) {
                    require(limit + 2 <= bytes, "Missing fixups");
                    limit += 2 + 8UL * word(image + limit);
                }
                require(limit <= bytes && (limit <= offset || offset + size <= first),
                        "Resource overlaps code or data");
            }
            if (type == 15) {
                require(!names && !total && id == 1, "Expected names first");
                names = image + offset;
                namesSize = size;
            } else {
                require(names != NULL, "Missing name table");
                ordinal(out, type);
                name = lookup(names, namesSize, type, id);
                if (name)
                    fwrite(name, 1, strlen(name) + 1, out);
                else
                    ordinal(out, id);
                if (flags & 0x40)
                    size = unpadded(image + offset, size, type, dll);
                fwrite(&flags, 2, 1, out);
                fwrite(&size, 4, 1, out);
                fwrite(image + offset, 1, size, out);
            }
            ++total;
        }
    }
    require(entry + 2 == end && total == (dll ? 522 : 420), "Unexpected resource directory");
    require(!ferror(out) && !fclose(out), "Write failed");
    printf("Read %d resources from %s\n", total, argv[1]);
    free(image);
    return 0;
}
