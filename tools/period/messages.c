/*
 * Expand the Windows interface strings in a private copy of the source.
 *
 *   messages win32 Oregon32.exe input output
 *   messages win16 OREGON.EXE   input output
 *   messages win16 OREGON.EXE   -h    messages.h
 *   messages win32 Oregon32.exe -save text
 *   messages win32 text         input output
 *
 * Input and output can be files or directories. Keep both trees separate.
 * Supply an existing parent for the output. This tool creates subdirectories.
 * The optional header is useful for compiler experiments. Expanding the
 * tokens in place in the staged copy preserves the original include list.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include <errno.h>
#include <io.h>
#include <sys/stat.h>

/* The two English editions store these strings at different offsets.
 * A zero offset means the message belongs only to the other edition.
 * Lengths include internal NULs and any spaces in journal formats. */
typedef struct {
    const char *name;
    long win16, win32;
    unsigned length;
} Message;

static const Message messages[] = {
    { "AMMO_UNIT",              288167, 234916,  23 },
    { "AUDIO_MEMORY",           284138, 232092, 132 },
    { "CLOTHING_UNIT",          288191, 234900,  14 },
    { "DIALOG_ALLOC",           284770, 230232,  47 },
    { "DISK_FULL",              290142, 231916,  39 },
    { "DOS_SPACE_ERROR",        290108,      0,  33 },
    { "DROP_LIMIT",             286843, 233904,  25 },
    { "DROP_LIMIT_TITLE",       286871, 233880,  20 },
    { "DROWN_FIVE",             283723, 233064,  35 },
    { "DROWN_FOUR",             283691, 233068,  31 },
    { "DROWN_ONE",              283623, 233184,  15 },
    { "DROWN_THREE",            283663, 233072,  27 },
    { "DROWN_TWO",              283639, 233076,  23 },
    { "EPITAPH",                287208, 234040,  10 },
    { "EVENT_MISSING",          283588, 233036,  25 },
    { "EXPORT_TITLE",           290310, 232024,  30 },
    { "FONT_WARNING",           291125, 230776, 325 },
    { "FOOD_UNIT",              288206, 234884,  13 },
    { "FRESH_FOOD",             286535, 233752,  16 },
    { "GUIDE_HEADING",          287361, 231452,  12 },
    { "IDENT_OPEN",             290910, 230672,  26 },
    { "IDENT_READ",             290937, 230644,  26 },
    { "IDENT_REQUIRED",         290964, 230576,  66 },
    { "INVALID_JOB",            283492, 233348,  29 },
    { "INVALID_MONTH",          283457, 233312,  34 },
    { "INVALID_SAVE",           290007, 231764,  55 },
    { "JOURNAL_ALLOC",          285418, 232424,  49 },
    { "JOURNAL_DELETE",         285619, 232492,  66 },
    { "JOURNAL_FULL",           285597, 232676,  21 },
    { "JOURNAL_RESOURCE",       285708, 232748,  41 },
    { "JOURNAL_TRIM",           285482, 232560, 114 },
    { "JOURNAL_WINDOW",         285776, 232700,  37 },
    { "LEADER_NAME",            284834, 234304,  94 },
    { "LEGEND_ALLOC",           284588, 235508,  46 },
    { "LEGEND_COLUMNS",         284524, 235460,  30 },
    { "LIBRARY_LOAD",           290740, 230500,  40 },
    { "LOAD_RESOURCE",          285836, 231192,  20 },
    { "LOAD_TITLE",             289941, 231852,  17 },
    { "LOCAL_ALLOC",            283222, 229992,  27 },
    { "LOCAL_ALLOC_PERIOD",     286208, 233632,  28 },
    { "MAIN_WINDOW",            290674, 230356,  32 },
    { "NEED_AXLE",              287963, 234512,  77 },
    { "NEED_TONGUE",            288041, 234424,  84 },
    { "NEED_WHEEL",             287879, 234592,  83 },
    { "NO_OXEN",                287689, 234780,  85 },
    { "NO_STORE",               288598, 235368,  16 },
    { "PARTY_DROP",             288126, 234960,  19 },
    { "PARTY_PACE",             288222, 235028,  24 },
    { "PARTY_RATIONS",          288290, 235104,  34 },
    { "PARTY_REST",             288370, 235180,  23 },
    { "PICK_ITEM",              286892, 233932,  22 },
    { "PRODUCT_TITLE",          283409, 233272,  28 },
    { "RAFT_ALLOC",             289350, 234228,  43 },
    { "RAFT_SUCCESS",           289310, 234188,  27 },
    { "RESOURCE_ACCESS",        290781, 230468,  28 },
    { "RIVER_DEPTH",            287242, 234052,  25 },
    { "RIVER_WIDTH",            287222, 234080,  17 },
    { "ROCK_HIT",               289270, 234160,  15 },
    { "SAVE_FILTER",            289828, 231888,  26 },
    { "SAVE_JOURNAL",           290587, 230304,  39 },
    { "SAVE_TITLE",             290225, 232000,  21 },
    { "SICK_OX",                287775, 234676, 103 },
    { "SOLO_DROP",              288146, 234940,  18 },
    { "SOLO_PACE",              288247, 235004,  23 },
    { "SOLO_RATIONS",           288325, 235068,  33 },
    { "SOLO_REST",              288394, 235156,  22 },
    { "SPACE_ERROR",                 0, 231968,  31 },
    { "STABLE_FOOD",            286514, 233772,  20 },
    { "TEXT_FILTER",            289882, 232060,  25 },
    { "TOLL_COST",              286251, 233512, 101 },
    { "TRADE_SELECTION",        286155, 232344,  37 },
    { "TRAVEL_ALLOC",           288559, 235328,  37 },
    { "UNREADABLE_SAVE",        289959, 231820,  30 },
    { "WAGON_WEIGHT",           286570, 233716,  20 },
    { "WINDOW_CLASS",           291076, 230728,  34 },
};
#define MESSAGE_COUNT (sizeof(messages) / sizeof(messages[0]))

static int win32;
static const unsigned char *image;
static const unsigned char *literal[MESSAGE_COUNT];

static void fail(const char *reason, const char *path)
{
    fprintf(stderr, "messages: %s: %s\n", reason, path);
    exit(1);
}

static unsigned char *read_file(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    unsigned char *data;

    if (!f || fseek(f, 0, SEEK_END) || (*size = ftell(f)) < 0)
        fail("cannot read", path);
    rewind(f);
    data = malloc(*size + 1);
    if (!data || fread(data, 1, *size, f) != (size_t)*size)
        fail("cannot load", path);
    data[*size] = 0;
    fclose(f);
    return data;
}

/* Check the entire file before trusting any of the offsets above. */
static void check_edition(const char *path)
{
    long length, i;
    unsigned long crc = 0xffffffffUL;
    int bit;

    image = read_file(path, &length);
    if (length != (win32 ? 3994624L : 4624766L))
        fail("wrong CD executable size", path);
    for (i = 0; i < length; i++) {
        crc ^= image[i];
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320UL : 0);
    }
    if (~crc != (win32 ? 0x46b22667UL : 0x022b322dUL))
        fail("wrong CD executable checksum", path);
}

static long offset(const Message *m)
{
    return win32 ? m->win32 : m->win16;
}

/* Three octal digits keep an embedded NUL separate from a following digit. */
static void write_literal(FILE *out, const Message *m)
{
    const unsigned char *s = literal[m - messages];
    unsigned i;
    fputc('"', out);
    for (i = 0; i < m->length; i++) {
        if (s[i] < ' ' || s[i] > '~' || s[i] == '"' || s[i] == '\\')
            fprintf(out, "\\%03o", (unsigned)s[i]);
        else
            fputc(s[i], out);
    }
    fputc('"', out);
}

static void write_header(FILE *out)
{
    unsigned i;
    for (i = 0; i < MESSAGE_COUNT; i++) {
        if (!offset(&messages[i]))
            continue;
        fprintf(out, "#define OT_TEXT_%s ", messages[i].name);
        write_literal(out, &messages[i]);
        fputs("\r\n", out);
    }
}

static int identifier(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

/* Copy bytes, including the original line endings, between whole tokens. */
static void expand(FILE *out, const char *source)
{
    long length;
    char *data = (char *)read_file(source, &length);
    char *start = data, *p = data;
    char *key;
    unsigned i;

    while ((p = strstr(p, "OT_TEXT_")) != NULL) {
        key = p + 8;
        if (p != data && identifier(p[-1])) {
            p = key;
            continue;
        }
        fwrite(start, 1, p - start, out);
        p = key;
        while (identifier(*p))
            p++;
        for (i = 0; i < MESSAGE_COUNT; i++) {
            if (strlen(messages[i].name) == (size_t)(p - key) &&
                !memcmp(messages[i].name, key, p - key) && offset(&messages[i]))
                break;
        }
        if (i == MESSAGE_COUNT)
            fail("unrecognized OT_TEXT_ name", source);
        write_literal(out, &messages[i]);
        start = p;
    }
    fwrite(start, 1, data + length - start, out);
    free(data);
}

static void write_file(const char *source, const char *dest)
{
    FILE *out = fopen(dest, "wb");
    if (!out)
        fail("cannot create", dest);
    if (source)
        expand(out, source);
    else
        write_header(out);
    if (ferror(out) || fclose(out))
        fail("cannot finish", dest);
}

static void child_path(char *path, const char *dir, const char *name)
{
    if (strlen(dir) + strlen(name) + 2 > _MAX_PATH)
        fail("path too long", dir);
    sprintf(path, "%s\\%s", dir, name);
}

/* Keep one private file per prompt. Some prompts contain embedded NULs.
 * Only the named text fields are saved, never the surrounding program.
 * On reuse we still escape the strings here, in the current source tree's
 * private copy. A change to the C++ files needs no new extraction. */
static void load_messages(const char *path, int save, const char *dest)
{
    struct _stat status;
    unsigned i;
    int from_files = !_stat(path, &status) && (status.st_mode & _S_IFDIR);
    if (!from_files)
        check_edition(path);
    if (save && (_mkdir(dest) && errno != EEXIST))
        fail("cannot create message directory", dest);
    for (i = 0; i < MESSAGE_COUNT; i++) {
        const Message *m = &messages[i];
        char name[64], file[_MAX_PATH];
        if (!offset(m))
            continue;
        sprintf(name, "%s.bin", m->name);
        if (from_files) {
            long length;
            child_path(file, path, name);
            literal[i] = read_file(file, &length);
            if (length != (long)m->length)
                fail("unexpected message length", file);
        } else {
            literal[i] = image + offset(m);
        }
        if (save) {
            FILE *out;
            child_path(file, dest, name);
            out = fopen(file, "wb");
            if (!out || fwrite(literal[i], 1, m->length, out) != m->length ||
                fclose(out))
                fail("cannot save message", file);
        }
    }
}

static int source_file(const char *name)
{
    const char *ext = strrchr(name, '.');
    return ext && (!_stricmp(ext, ".cpp") || !_stricmp(ext, ".h") ||
                   !_stricmp(ext, ".inl") || !_stricmp(ext, ".c") ||
                   !_stricmp(ext, ".def"));
}

static void copy_tree(const char *source, const char *dest)
{
    struct _finddata_t entry;
    char from[_MAX_PATH], to[_MAX_PATH];
    long files;

    if (_mkdir(dest) && errno != EEXIST)
        fail("cannot create directory", dest);
    child_path(from, source, "*");
    files = _findfirst(from, &entry);
    if (files == -1)
        fail("cannot list", source);
    do {
        if (!strcmp(entry.name, ".") || !strcmp(entry.name, ".."))
            continue;
        child_path(from, source, entry.name);
        child_path(to, dest, entry.name);
        if (entry.attrib & _A_SUBDIR)
            copy_tree(from, to);
        else if (source_file(entry.name))
            write_file(from, to);
    } while (_findnext(files, &entry) == 0);
    if (errno != ENOENT)
        fail("cannot finish listing", source);
    _findclose(files);
}

/* Prevent a source walk from entering its own output or overwriting
 * another part of the input tree. The CRT accepts trailing separators. */
static int contains(const char *dir, const char *path)
{
    size_t n = strlen(dir);
    while (n && dir[n - 1] == '\\')
        n--;
    return !_strnicmp(dir, path, n) && (!path[n] || path[n] == '\\');
}

int main(int argc, char **argv)
{
    struct _stat status;
    char exe[_MAX_PATH], input[_MAX_PATH], output[_MAX_PATH];

    if (argc != 5 || (strcmp(argv[1], "win32") && strcmp(argv[1], "win16"))) {
        fprintf(stderr, "usage: messages win16|win32 game.exe|text input|-h|-save output\n");
        return 1;
    }
    win32 = !strcmp(argv[1], "win32");
    if (!_fullpath(exe, argv[2], sizeof(exe)) ||
        !_fullpath(input, argv[3], sizeof(input)) ||
        !_fullpath(output, argv[4], sizeof(output)))
        fail("invalid path", argv[4]);
    if (!_stricmp(exe, output) || contains(input, output) || contains(output, input))
        fail("choose a separate output path", output);

    load_messages(exe, !strcmp(argv[3], "-save"), output);
    if (!strcmp(argv[3], "-save"))
        return 0;
    if (!strcmp(argv[3], "-h"))
        write_file(NULL, output);
    else if (_stat(input, &status))
        fail("cannot find input", input);
    else if (status.st_mode & _S_IFDIR)
        copy_tree(input, output);
    else
        write_file(input, output);
    return 0;
}
