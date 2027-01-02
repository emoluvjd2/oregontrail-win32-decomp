// DOS: programs, memory blocks and files. Drive C is the current folder of the
// Windows program that starts the tool, and the only drive.
#include "pc.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

enum { NO_FUNCTION = 1, NO_FILE, NO_PATH, NO_HANDLES, DENIED, BAD_HANDLE, NO_MEMORY = 8, BAD_BLOCK, NO_DRIVE = 15, NO_MORE_FILES = 18, FILE_EXISTS = 80 };

uint16_t current_psp;

static uint16_t transfer_segment, transfer_offset = 0x80;
static bool transfer_selector; // the segment is a selector
static uint32_t transfer_area;
static uint16_t return_code, last_error;
static uint16_t break_flag, strategy;
static char folder[128]; // the current folder on C, without the leading backslash

// ------------------------------------------------------------------- Results

// In real mode the interrupt frame holds the flags that the program gets back.
void result_flag(uint32_t flag, bool on)
{
    if (cpu.protected) {
        set_flag(flag, on);
        return;
    }
    uint32_t place = cpu.s[SS].base + (uint16_t)(REG(SP) + 4);
    poke16(place, (uint16_t)(on ? peek16(place) | flag : peek16(place) & ~flag));
}

static void good(void)
{
    result_flag(CARRY, false);
}

static void bad(uint16_t error)
{
    last_error = error;
    REG(AX) = error;
    result_flag(CARRY, true);
}

static void check(uint16_t error)
{
    if (error)
        bad(error);
    else
        good();
}

// Return a real-mode segment, or its selector to a protected-mode program.
static void return_segment(int which, uint16_t segment)
{
    load_segment(which, cpu.protected ? segment_selector(segment) : segment);
}

static uint32_t at(int segment, int offset)
{
    return cpu.s[segment].base + REG(offset);
}

static uint32_t peek_base(uint16_t selector)
{
    Segment s;
    uint8_t rights;
    return descriptor(selector, &s, &rights) ? s.base : 0;
}

// ------------------------------------------------------------- Memory blocks

// A block starts with M, or Z for the last, its owner and its size.
static uint16_t next_block(uint16_t block)
{
    return (uint16_t)(block + 1 + peek16(block * 16u + 3));
}
static bool last_block(uint16_t block)
{
    return peek8(block * 16u) == 'Z';
}
static bool is_free(uint16_t block)
{
    return !peek16(block * 16u + 1);
}

static void write_block(uint16_t block, char type, uint16_t owner, uint16_t size)
{
    poke8(block * 16u, (uint8_t)type);
    poke16(block * 16u + 1, owner);
    poke16(block * 16u + 3, size);
}

static void split(uint16_t block, uint16_t size)
{
    uint16_t old = peek16(block * 16u + 3);
    if (old == size)
        return;
    char type = (char)peek8(block * 16u);
    write_block((uint16_t)(block + 1 + size), type, 0, (uint16_t)(old - size - 1));
    write_block(block, 'M', peek16(block * 16u + 1), size);
}

static void join_free_blocks(void)
{
    for (uint16_t block = FIRST_BLOCK; !last_block(block);) {
        uint16_t next = next_block(block);
        if (is_free(block) && is_free(next))
            write_block(block, (char)peek8(next * 16u), 0, (uint16_t)(peek16(block * 16u + 3) + 1 + peek16(next * 16u + 3)));
        else
            block = next;
    }
}

uint16_t dos_allocate(uint16_t size, uint16_t *largest)
{
    uint16_t found = 0, best = 0;
    join_free_blocks();
    *largest = 0;
    for (uint16_t block = FIRST_BLOCK;; block = next_block(block)) {
        uint16_t room = peek16(block * 16u + 3);
        if (is_free(block)) {
            if (room > *largest)
                *largest = room;
            bool better = !found || (strategy & 3) == 2 || ((strategy & 3) == 1 && room < best);
            if (room >= size && better)
                found = block, best = room;
        }
        if (last_block(block))
            break;
    }
    if (!found)
        return 0;
    if ((strategy & 3) == 2 && best > size) { // from the top of the last block
        uint16_t lower = (uint16_t)(best - size - 1);
        split(found, lower);
        found = next_block(found);
    } else
        split(found, size);
    poke16(found * 16u + 1, current_psp ? current_psp : 8);
    return (uint16_t)(found + 1);
}

static bool is_block(uint16_t block)
{
    for (uint16_t b = FIRST_BLOCK;; b = next_block(b)) {
        if (b == block)
            return true;
        if (last_block(b))
            return false;
    }
}

bool dos_free(uint16_t segment)
{
    if (!is_block((uint16_t)(segment - 1)))
        return false;
    poke16((segment - 1) * 16u + 1, 0);
    return true;
}

bool dos_resize(uint16_t segment, uint16_t size, uint16_t *largest)
{
    uint16_t block = (uint16_t)(segment - 1);
    if (!is_block(block))
        return *largest = 0, false;
    join_free_blocks();
    uint16_t owner = peek16(block * 16u + 1), room = peek16(block * 16u + 3);
    if (size > room && !last_block(block) && is_free(next_block(block))) {
        uint16_t next = next_block(block);
        write_block(block, (char)peek8(next * 16u), owner, (uint16_t)(room + 1 + peek16(next * 16u + 3)));
        room = peek16(block * 16u + 3);
    }
    *largest = room;
    if (size > room)
        return false;
    split(block, size);
    return true;
}

static void free_program(uint16_t psp)
{
    for (uint16_t block = FIRST_BLOCK;; block = next_block(block)) {
        if (peek16(block * 16u + 1) == psp)
            poke16(block * 16u + 1, 0);
        if (last_block(block))
            break;
    }
    join_free_blocks();
}

// --------------------------------------------------------------- Host names

static void get_text(uint32_t from, char *to, size_t size)
{
    size_t i = 0;
    while (i + 1 < size && (to[i] = (char)peek8(from + (uint32_t)i)))
        i++;
    to[i] = 0;
}

// Make an upper-case path from the top of the drive. Returns an error code.
static uint16_t full_path(const char *name, char *out)
{
    char result[256];
    if (name[0] && name[1] == ':') {
        if (toupper(name[0]) != 'C')
            return NO_DRIVE;
        name += 2;
    }
    bool top = *name == '\\' || *name == '/';
    snprintf(result, sizeof result, "%s", top ? "" : folder);
    while (*name) {
        char part[16];
        size_t length = 0, dot = 0;
        while (*name == '\\' || *name == '/')
            name++;
        while (*name && *name != '\\' && *name != '/') {
            char c = (char)toupper(*name++);
            if (c == '.' && length && part[0] != '.' && !dot)
                dot = length + 1;
            // DOS ignores letters beyond eight, and three after the dot.
            bool keep = part[0] == '.' && length ? length < 2 : dot ? length < dot + 3 : length < 8 || c == '.';
            if (keep)
                part[length++] = c;
        }
        part[length] = 0;
        if (length && dot == length)
            part[length - 1] = 0;
        if (!*part || !strcmp(part, "."))
            continue;
        char *end = strrchr(result, '\\');
        if (!strcmp(part, "..")) {
            *(end ? end : result) = 0;
            continue;
        }
        size_t used = strlen(result);
        if (used + length + 2 > 120)
            return NO_PATH;
        snprintf(result + used, sizeof result - used, "%s%s", used ? "\\" : "", part);
    }
    strcpy(out, result);
    return 0;
}

static uint16_t host_path(uint32_t from, char *out)
{
    char name[256];
    get_text(from, name, sizeof name);
    if (!*name)
        return NO_PATH;
    uint16_t error = full_path(name, out);
    if (!error && !*out)
        strcpy(out, ".");
    trace("\"%s\" ", name);
    return error;
}

static uint16_t windows_error(void)
{
    switch (GetLastError()) {
    case ERROR_FILE_NOT_FOUND:
        return NO_FILE;
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_NAME:
        return NO_PATH;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
        return FILE_EXISTS;
    default:
        return DENIED;
    }
}

// --------------------------------------------------------------------- Times

// The date is local, as DOS programs expect.
static uint32_t dos_time(const FILETIME *file)
{
    int64_t ticks = (int64_t)file->dwHighDateTime << 32 | file->dwLowDateTime;
    time_t seconds = (time_t)(ticks / 10000000 - 11644473600);
    const struct tm *t = localtime(&seconds);
    if (!t || t->tm_year < 80)
        return 0x00210000;
    return (uint32_t)((t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday) << 16 | (uint32_t)(t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2);
}

static FILETIME host_time(uint16_t date, uint16_t time)
{
    struct tm t = { .tm_year = (date >> 9) + 80,
        .tm_mon = (date >> 5 & 15) - 1,
        .tm_mday = date & 31,
        .tm_hour = time >> 11,
        .tm_min = time >> 5 & 63,
        .tm_sec = (time & 31) * 2,
        .tm_isdst = -1 };
    int64_t ticks = ((int64_t)mktime(&t) + 11644473600) * 10000000;
    return (FILETIME) { (DWORD)ticks, (DWORD)(ticks >> 32) };
}

// DOS_DATE=03/01/1994 sets the date for one tool. The time still runs.
static void now(SYSTEMTIME *t)
{
    GetLocalTime(t);
    const char *date = getenv("DOS_DATE");
    if (!date || !*date)
        return;
    int year, month, day;
    if (sscanf(date, "%2d/%2d/%4d", &month, &day, &year) != 3 || year < 1980 || month < 1 || month > 12 || day < 1 || day > 31)
        fail("DOS_DATE must be a date such as 03/01/1994");
    struct tm week = { .tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day, .tm_hour = 12, .tm_isdst = -1 };
    mktime(&week);
    t->wYear = (WORD)year, t->wMonth = (WORD)month, t->wDay = (WORD)day, t->wDayOfWeek = (WORD)week.tm_wday;
}

// --------------------------------------------------------------- Open files

typedef struct {
    HANDLE file;
    int uses;
    bool device, null;
    char name[128];
} File;

enum { FILES = 200 };
static File files[FILES];

static uint32_t handle_table(uint16_t psp)
{
    return real(peek16(psp * 16u + 0x36), peek16(psp * 16u + 0x34));
}

static File *file_of(uint16_t handle)
{
    if (handle >= peek16(current_psp * 16u + 0x32))
        return 0;
    uint8_t i = peek8(handle_table(current_psp) + handle);
    return i < FILES && files[i].uses ? &files[i] : 0;
}

static int free_handle(void)
{
    uint32_t table = handle_table(current_psp);
    for (int i = 0; i < peek16(current_psp * 16u + 0x32); i++)
        if (peek8(table + (uint32_t)i) == 0xff)
            return i;
    return -1;
}

static void release(File *file)
{
    if (--file->uses || file->device)
        return;
    CloseHandle(file->file);
}

static bool close_handle(uint16_t handle)
{
    File *file = file_of(handle);
    if (!file)
        return false;
    poke8(handle_table(current_psp) + handle, 0xff);
    release(file);
    return true;
}

static void open_file(const char *path, DWORD access, DWORD disposition, DWORD attributes)
{
    int handle = free_handle(), i = 0;
    while (i < FILES && files[i].uses)
        i++;
    if (handle < 0 || i == FILES) {
        bad(NO_HANDLES);
        return;
    }
    File file = { .uses = 1 };
    const char *base = strrchr(path, '\\');
    base = base ? base + 1 : path;
    size_t length = strcspn(base, ".");
    bool null = length == 3 && !strncmp(base, "NUL", 3), console = length == 3 && !strncmp(base, "CON", 3);
    if (null || console) {
        file.device = true;
        file.null = null;
        file.file = GetStdHandle(STD_OUTPUT_HANDLE);
    } else {
        DWORD found = GetFileAttributesA(path);
        if (found != INVALID_FILE_ATTRIBUTES && found & FILE_ATTRIBUTE_DIRECTORY) {
            bad(DENIED);
            return;
        }
        file.file = CreateFileA(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, disposition, attributes, 0);
        if (file.file == INVALID_HANDLE_VALUE) {
            bad(windows_error());
            return;
        }
    }
    snprintf(file.name, sizeof file.name, "%s", path);
    files[i] = file;
    poke8(handle_table(current_psp) + (uint32_t)handle, (uint8_t)i);
    REG(AX) = (uint16_t)handle;
    good();
}

static void create(bool only_new)
{
    char path[256];
    uint16_t error = host_path(at(DS, DX), path);
    if (error) {
        bad(error);
        return;
    }
    DWORD attributes = REG(CX) & 1 ? FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL;
    open_file(path, GENERIC_READ | GENERIC_WRITE, only_new ? CREATE_NEW : CREATE_ALWAYS, attributes);
}

static void open(int mode)
{
    static const DWORD access[] = { GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE, GENERIC_READ };
    char path[256];
    uint16_t error = host_path(at(DS, DX), path);
    if (error)
        bad(error);
    else
        open_file(path, access[mode & 3], OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
}

static void create_temporary(void)
{
    static int count;
    uint32_t place = at(DS, DX);
    char path[256], name[256];
    uint16_t error = host_path(place, path);
    if (error) {
        bad(error);
        return;
    }
    get_text(place, name, sizeof name);
    size_t length = strlen(name);
    bool slash = length && (name[length - 1] == '\\' || name[length - 1] == '/');
    do {
        snprintf(name, sizeof name, "%s%sTMP%05d", strcmp(path, ".") ? path : "", strcmp(path, ".") ? "\\" : "", ++count);
    } while (GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES);
    const char *base = strrchr(name, '\\');
    base = base ? base + 1 : name;
    if (!slash)
        poke8(place + (uint32_t)length++, '\\');
    for (size_t i = 0; i <= strlen(base); i++)
        poke8(place + (uint32_t)(length + i), (uint8_t)base[i]);
    open_file(name, GENERIC_READ | GENERIC_WRITE, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
}

static void print(const void *data, uint32_t size)
{
    DWORD done;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), data, size, &done, 0);
}

static void transfer(bool writing)
{
    File *file = file_of(REG(BX));
    DWORD done = 0, size = REG(CX);
    uint8_t *data = memory + at(DS, DX);
    bool ok = true;
    if (!file) {
        bad(BAD_HANDLE);
        return;
    }
    if (file->device) {
        if (writing) {
            if (!file->null)
                print(data, size);
            done = size;
        }
    } else if (writing && !size) {
        ok = SetEndOfFile(file->file); // a write of nothing cuts the file here
    } else
        ok = writing ? WriteFile(file->file, data, size, &done, 0) : ReadFile(file->file, data, size, &done, 0);
    if (!ok) {
        bad(DENIED);
        return;
    }
    REG(AX) = (uint16_t)done;
    good();
}

static void seek(void)
{
    File *file = file_of(REG(BX));
    if (!file) {
        bad(BAD_HANDLE);
        return;
    }
    if (LOW(AX) > 2) {
        bad(NO_FUNCTION);
        return;
    }
    DWORD place = 0;
    if (!file->device)
        place = SetFilePointer(file->file, (LONG)((uint32_t)REG(CX) << 16 | REG(DX)), 0, LOW(AX));
    REG(AX) = (uint16_t)place;
    REG(DX) = (uint16_t)(place >> 16);
    good();
}

static void device_control(void)
{
    File *file = file_of(REG(BX));
    switch (LOW(AX)) {
    case 0:
        if (!file) {
            bad(BAD_HANDLE);
            return;
        }
        REG(DX) = !file->device ? 2 : file->null ? 0x8084 : 0x80d3;
        REG(AX) = REG(DX);
        break;
    case 1:
        break;
    case 6:
    case 7:
        LOW(AX) = 0xff;
        break;
    case 8:
        REG(AX) = 1;
        break; // a fixed disk
    case 9:
    case 10:
        REG(DX) = 0;
        break;
    case 11:
        break;
    case 14:
        LOW(AX) = 0;
        break;
    default:
        bad(NO_FUNCTION);
        return;
    }
    good();
}

static void duplicate(bool forced)
{
    File *file = file_of(REG(BX));
    int handle = forced ? REG(CX) : free_handle();
    if (!file) {
        bad(BAD_HANDLE);
        return;
    }
    if (handle < 0 || handle >= peek16(current_psp * 16u + 0x32)) {
        bad(NO_HANDLES);
        return;
    }
    file->uses++;
    if (forced)
        close_handle((uint16_t)handle);
    poke8(handle_table(current_psp) + (uint32_t)handle, (uint8_t)(file - files));
    if (!forced)
        REG(AX) = (uint16_t)handle;
    good();
}

static void file_date(void)
{
    File *file = file_of(REG(BX));
    FILETIME time;
    if (!file) {
        bad(BAD_HANDLE);
        return;
    }
    if (LOW(AX) == 0) {
        uint32_t value = 0;
        if (!file->device && GetFileTime(file->file, 0, 0, &time))
            value = dos_time(&time);
        REG(CX) = (uint16_t)value;
        REG(DX) = (uint16_t)(value >> 16);
    } else if (!file->device) {
        time = host_time(REG(DX), REG(CX));
        SetFileTime(file->file, 0, 0, &time);
    }
    good();
}

static void set_handle_count(void)
{
    uint32_t psp = current_psp * 16u, old = handle_table(current_psp);
    uint16_t count = REG(BX), had = peek16(psp + 0x32), largest, segment;
    if (count > had) {
        segment = dos_allocate((uint16_t)((count + 15) / 16), &largest);
        if (!segment) {
            bad(NO_MEMORY);
            return;
        }
        for (uint32_t i = 0; i < count; i++)
            poke8(segment * 16u + i, i < had ? peek8(old + i) : 0xff);
        poke16(psp + 0x32, count);
        poke16(psp + 0x34, 0);
        poke16(psp + 0x36, segment);
    }
    good();
}

// ------------------------------------------------------------------- Folders

typedef struct {
    char name[13];
    uint8_t attributes;
    uint32_t time, size;
} Entry;
typedef struct {
    Entry *entries;
    int count;
} Search;
enum { SEARCHES = 256 };
static Search searches[SEARCHES];

static bool short_name(const char *name)
{
    const char *dot = strchr(name, '.');
    size_t length = dot ? (size_t)(dot - name) : strlen(name);
    if (!strcmp(name, ".") || !strcmp(name, ".."))
        return true;
    return length && length <= 8 && !strchr(name, ' ') && (!dot || (strlen(dot) <= 4 && !strchr(dot + 1, '.')));
}

// Fill in question marks for an asterisk and compare with spaces for padding.
static void expand(const char *name, char out[11])
{
    memset(out, ' ', 11);
    if (*name == '.') {
        memcpy(out, name, strlen(name));
        return;
    }
    for (int i = 0; *name && *name != '.'; name++) {
        if (*name == '*')
            while (i < 8)
                out[i++] = '?';
        else if (i < 8)
            out[i++] = (char)toupper(*name);
    }
    if (*name)
        name++;
    for (int i = 8; *name; name++) {
        if (*name == '*')
            while (i < 11)
                out[i++] = '?';
        else if (i < 11)
            out[i++] = (char)toupper(*name);
    }
}

static bool matches(const char *pattern, const char *name)
{
    char a[11], b[11];
    expand(pattern, a);
    expand(name, b);
    for (int i = 0; i < 11; i++)
        if (a[i] != '?' && a[i] != b[i])
            return false;
    return true;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const Entry *)a)->name, ((const Entry *)b)->name);
}

static void next_file(void)
{
    uint32_t area = transfer_area;
    uint16_t id = peek16(area + 13), index = peek16(area + 15);
    if (id >= SEARCHES || index >= searches[id].count) {
        bad(NO_MORE_FILES);
        return;
    }
    const Entry *e = &searches[id].entries[index];
    poke16(area + 15, (uint16_t)(index + 1));
    poke8(area + 21, e->attributes);
    poke32(area + 22, e->time);
    poke32(area + 26, e->size);
    for (int i = 0; i < 13; i++)
        poke8(area + 30 + (uint32_t)i, (uint8_t)e->name[i]);
    trace("-> %s ", e->name);
    good();
}

static void first_file(void)
{
    static int next;
    char path[256], pattern[256];
    uint16_t error = host_path(at(DS, DX), path);
    if (error) {
        bad(error);
        return;
    }
    char *base = strrchr(path, '\\');
    snprintf(pattern, sizeof pattern, "%s", base ? base + 1 : path);
    strcpy(base ? base + 1 : path, "*");
    Search *search = &searches[next];
    uint32_t area = transfer_area;
    poke16(area + 13, (uint16_t)next);
    poke16(area + 15, 0);
    next = (next + 1) % SEARCHES;
    free(search->entries);
    *search = (Search) { 0 };
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(path, &data);
    if (find == INVALID_HANDLE_VALUE) {
        bad(NO_PATH);
        return;
    }
    do {
        const char *name = short_name(data.cFileName) ? data.cFileName : data.cAlternateFileName;
        uint8_t attributes = (uint8_t)(data.dwFileAttributes & 0x37);
        // Hidden, system and folder entries appear only on request.
        if (!*name || !matches(pattern, name) || attributes & 0x16 & ~LOW(CX) || (*name == '.' && !strchr(path, '\\')))
            continue;
        search->entries = realloc(search->entries, (size_t)(search->count + 1) * sizeof(Entry));
        if (!search->entries)
            fail("out of memory");
        Entry *e = &search->entries[search->count++];
        *e = (Entry) { .attributes = attributes, .time = dos_time(&data.ftLastWriteTime), .size = data.nFileSizeLow };
        for (int i = 0; i < 12 && name[i]; i++)
            e->name[i] = (char)toupper(name[i]);
    } while (FindNextFileA(find, &data));
    FindClose(find);
    if (!search->count) {
        bad(strpbrk(pattern, "*?") ? NO_MORE_FILES : NO_FILE);
        return;
    }
    qsort(search->entries, (size_t)search->count, sizeof(Entry), by_name);
    next_file();
}

static void path_function(int function)
{
    char path[256], other[256];
    uint16_t error = host_path(at(DS, DX), path);
    BOOL ok = TRUE;
    DWORD found;
    if (error) {
        bad(error);
        return;
    }
    switch (function) {
    case 0x39:
        ok = CreateDirectoryA(path, 0);
        break;
    case 0x3a:
        ok = RemoveDirectoryA(path);
        break;
    case 0x3b:
        found = GetFileAttributesA(path);
        if (found == INVALID_FILE_ATTRIBUTES || !(found & FILE_ATTRIBUTE_DIRECTORY)) {
            bad(NO_PATH);
            return;
        }
        snprintf(folder, sizeof folder, "%s", strcmp(path, ".") ? path : "");
        break;
    case 0x41:
        ok = DeleteFileA(path);
        break;
    case 0x43:
        found = GetFileAttributesA(path);
        ok = found != INVALID_FILE_ATTRIBUTES;
        if (ok && LOW(AX) == 0)
            REG(CX) = (uint16_t)(found & 0x37);
        else if (ok)
            ok = SetFileAttributesA(path, REG(CX) & 7 ? REG(CX) & 7 : FILE_ATTRIBUTE_NORMAL);
        break;
    default:
        error = host_path(at(ES, DI), other);
        if (error) {
            bad(error);
            return;
        }
        ok = MoveFileA(path, other);
        break;
    }
    check(ok ? 0 : windows_error());
}

// ------------------------------------------------------------------ Programs

typedef struct {
    uint16_t psp;
    uint32_t return_address;
    int level;
    Processor caller;
    Client client;
} Program;

static Program programs[16];
static int program_count;

static void make_psp(uint16_t psp, uint16_t parent, uint16_t size, uint16_t environment)
{
    uint32_t p = psp * 16u;
    memset(memory + p, 0, 256);
    poke16(p, 0x20cd);
    poke16(p + 2, (uint16_t)(psp + size));
    poke8(p + 5, 0x9a);
    poke32(p + 6, 0xf01dfef0);
    for (uint32_t i = 0; i < 3; i++)
        poke32(p + 10 + i * 4, peek32(0x22 * 4 + i * 4));
    poke16(p + 0x16, parent);
    memset(memory + p + 0x18, 0xff, 20);
    poke16(p + 0x2c, environment);
    poke16(p + 0x32, 20);
    poke16(p + 0x34, 0x18);
    poke16(p + 0x36, psp);
    poke32(p + 0x38, 0xffffffff);
    poke16(p + 0x40, 5);
    poke32(p + 0x50, 0xcb21cd);
    memset(memory + p + 0x5d, ' ', 11);
    memset(memory + p + 0x6d, ' ', 11);
    if (parent) { // the program starts with its parent's open files
        for (uint32_t i = 0; i < 20 && i < peek16(parent * 16u + 0x32); i++) {
            uint8_t file = peek8(handle_table(parent) + i);
            poke8(p + 0x18 + i, file);
            if (file < FILES)
                files[file].uses++;
        }
    }
}

static bool read_program(const char *path, uint8_t **data, uint32_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    *size = (uint32_t)ftell(file);
    rewind(file);
    *data = malloc(*size + 1);
    bool ok = *data && fread(*data, 1, *size, file) == *size;
    fclose(file);
    return ok;
}

// Copy an MZ image into memory and add its segment to each listed address.
static void place_image(const uint8_t *data, uint32_t size, uint16_t segment, uint16_t factor)
{
    const Word *h = (const Word *)data;
    uint32_t header = h[4] * 16u, end = h[2] * 512u - (h[1] ? 512u - h[1] : 0);
    if (end > size)
        end = size;
    if (header < end)
        memcpy(memory + segment * 16u, data + header, end - header);
    for (uint32_t i = 0; i < h[3]; i++) {
        const Word *item = (const Word *)(data + h[12] + i * 4);
        uint32_t place = real((uint16_t)(segment + item[1]), item[0]);
        poke16(place, (uint16_t)(peek16(place) + factor));
    }
}

static uint16_t copy_environment(uint16_t source, const char *path)
{
    uint32_t from = source * 16u, size = 0;
    uint16_t largest;
    while (peek16(from + size))
        size++;
    size += 2;
    size_t length = strlen(path) + 4;
    uint16_t segment = dos_allocate((uint16_t)((size + length + 2 + 15) / 16), &largest);
    if (!segment)
        return 0;
    memcpy(memory + segment * 16u, memory + from, size);
    poke16(segment * 16u + size, 1);
    snprintf((char *)memory + segment * 16u + size + 2, length, "C:\\%s", path);
    return segment;
}

// Returns an error code, or starts the program and leaves the caller waiting.
static uint16_t execute(const char *path, uint16_t environment, uint32_t tail)
{
    uint8_t *data;
    uint32_t size;
    uint16_t largest;
    if (program_count == 16)
        return NO_MEMORY;
    if (!read_program(path, &data, &size))
        return NO_FILE;
    const Word *h = (const Word *)data;
    bool image = size > 0x1c && (h[0] == 0x5a4d || h[0] == 0x4d5a);
    uint16_t block = copy_environment(environment, path);
    if (!block) {
        free(data);
        return NO_MEMORY;
    }
    dos_allocate(0xffff, &largest);
    uint32_t need = 0x1000, want = largest;
    if (image) {
        uint32_t end = h[2] * 512u - (h[1] ? 512u - h[1] : 0) - h[4] * 16u;
        uint32_t base = 16 + (end + 15) / 16;
        need = base + h[5];
        want = base + h[6];
        if (want > largest)
            want = largest;
    }
    uint16_t psp = need <= largest ? dos_allocate((uint16_t)want, &largest) : 0;
    if (!psp) {
        dos_free(block);
        free(data);
        return NO_MEMORY;
    }
    Program *program = &programs[program_count++];
    program->psp = psp;
    program->level = level;
    program->caller = cpu;
    program->client = client;
    poke32(0x22 * 4, real(0, 0) | (uint32_t)cpu.s[CS].selector << 16 | (uint16_t)cpu.ip);
    make_psp(psp, current_psp, (uint16_t)want, block);
    program->return_address = peek32(psp * 16u + 10);
    poke16((psp - 1) * 16u + 1, psp);
    poke16((block - 1) * 16u + 1, psp);
    for (uint32_t i = 0; i < 128; i++)
        poke8(psp * 16u + 0x80 + i, peek8(tail + i));
    uint16_t segment = (uint16_t)(psp + 16);
    current_psp = psp;
    transfer_segment = psp;
    transfer_offset = 0x80;
    transfer_area = real(psp, 0x80);
    transfer_selector = false;
    trace("start %s at %04x\n", path, psp);
    cpu.protected = false;
    for (int i = 0; i < 6; i++)
        load_segment(i, 0);
    memset(cpu.r, 0, sizeof cpu.r);
    REG(CX) = 0xff;
    REG(DX) = psp;
    REG(BP) = 0x91c;
    load_segment(DS, psp);
    load_segment(ES, psp);
    if (image) {
        place_image(data, size, segment, segment);
        load_segment(SS, (uint16_t)(segment + h[7]));
        REG(SP) = h[8];
        REG(SI) = h[10];
        REG(DI) = h[8];
        load_segment(CS, (uint16_t)(segment + h[11]));
        cpu.ip = h[10];
    } else {
        memcpy(memory + segment * 16u, data, size);
        load_segment(SS, psp);
        REG(SP) = 0xfffe;
        poke16(psp * 16u + 0xfffe, 0);
        load_segment(CS, psp);
        cpu.ip = 0x100;
    }
    cpu.flags = INTERRUPTS | 2;
    free(data);
    return 0;
}

static void exec(void)
{
    char path[256];
    uint32_t block = at(ES, BX);
    uint16_t error = host_path(at(DS, DX), path);
    if (error) {
        bad(error);
        return;
    }
    if (LOW(AX) == 3) { // load without starting
        uint8_t *data;
        uint32_t size;
        if (!read_program(path, &data, &size)) {
            bad(NO_FILE);
            return;
        }
        if (size > 0x1c && *(Word *)data == 0x5a4d)
            place_image(data, size, peek16(block), peek16(block + 2));
        else
            memcpy(memory + peek16(block) * 16u, data, size);
        free(data);
        good();
        return;
    }
    if (LOW(AX)) {
        bad(NO_FUNCTION);
        return;
    }
    uint16_t environment = peek16(block);
    if (!environment)
        environment = peek16(current_psp * 16u + 0x2c);
    good();
    uint32_t tail = real(peek16(block + 4), peek16(block + 2));
    if (cpu.protected) { // both addresses use selectors
        Segment s;
        uint8_t rights;
        if (!descriptor(environment, &s, &rights)) {
            bad(NO_FILE);
            return;
        }
        environment = (uint16_t)(s.base / 16);
        if (!descriptor(peek16(block + 4), &s, &rights)) {
            bad(NO_FILE);
            return;
        }
        tail = s.base + peek16(block + 2);
    }
    error = execute(path, environment, tail);
    if (error)
        bad(error);
}

static void close_program(uint16_t psp)
{
    for (uint16_t i = 0; i < peek16(psp * 16u + 0x32); i++)
        close_handle(i);
    free_program(psp);
}

// Borland's loader ends its own resident part and continues in the program that
// started it, at the return address and on the stack that DOS keeps in the PSP.
static void return_to_parent(uint16_t psp, const Program *program)
{
    uint32_t to = peek32(psp * 16u + 10);
    close_program(psp);
    current_psp = peek16(psp * 16u + 0x16);
    client = (Client) { 0 };
    cpu.protected = false;
    for (int i = 0; i < 6; i++)
        load_segment(i, 0);
    load_segment(SS, peek16(current_psp * 16u + 0x30));
    REG(SP) = peek16(current_psp * 16u + 0x2e);
    static const int general[] = { AX, BX, CX, DX, SI, DI, BP };
    for (int i = 0; i < 7; i++)
        REG(general[i]) = pop16();
    load_segment(DS, pop16());
    load_segment(ES, pop16());
    REG(SP) += 6;
    load_segment(CS, (uint16_t)(to >> 16));
    cpu.ip = (uint16_t)to;
    cpu.flags = INTERRUPTS | 2;
    unwind(program->level);
}

static void terminate(uint8_t code, bool stay)
{
    Program *program = &programs[program_count - 1];
    uint16_t psp = current_psp;
    trace("end %04x code %d\n", psp, code);
    return_code = (uint16_t)(stay ? 0x300 | code : code);
    if (psp != program->psp || peek32(psp * 16u + 10) != program->return_address)
        return_to_parent(psp, program);
    if (--program_count == 0) {
        fflush(stdout);
        ExitProcess(code);
    }
    uint16_t largest;
    if (stay)
        dos_resize(psp, REG(DX), &largest);
    else
        close_program(psp);
    for (uint32_t i = 0; i < 3; i++)
        poke32(0x22 * 4 + i * 4, peek32(psp * 16u + 10 + i * 4));
    current_psp = peek16(psp * 16u + 0x16);
    // A resident program, such as Borland's loader, keeps its handlers.
    if (!stay)
        client = program->client;
    cpu = program->caller; // just before the IRET that ends the call
    unwind(program->level);
}

// ------------------------------------------------------------- File control

static void parse_name(void)
{
    uint32_t from = at(DS, SI), to = at(ES, DI), start = from;
    if (LOW(AX) & 1)
        while (strchr(" \t;,=+", peek8(from)) && peek8(from))
            from++;
    char name[14] = "";
    size_t length = 0;
    uint8_t drive = 0;
    if (peek8(from + 1) == ':')
        drive = (uint8_t)(toupper(peek8(from)) - '@'), from += 2;
    while (length < 13 && (isalnum(peek8(from)) || (peek8(from) && strchr("*?._-!#$%&'()@^`{}~", peek8(from)))))
        name[length++] = (char)peek8(from++);
    char out[11];
    expand(name, out);
    poke8(to, drive);
    memcpy(memory + to + 1, out, 11);
    REG(SI) += (uint16_t)(from - start);
    LOW(AX) = strpbrk(name, "*?") || memchr(out, '?', 11) ? 1 : 0;
}

// ----------------------------------------------------------------- Interrupt

static void get_country(void)
{
    static const uint8_t data[] = { 0, 0, '$', 0, 0, 0, 0, ',', 0, '.', 0, '-', 0, ':', 0, 0, 2, 0, 0, 0, 0, 0, ',', 0 };
    memcpy(memory + at(DS, DX), data, sizeof data);
    REG(BX) = 1;
    REG(AX) = 1;
    good();
}

void dos(void)
{
    SYSTEMTIME t;
    uint8_t function = HIGH(AX);
    uint16_t largest = 0, segment;
    char path[256];
    trace("dos %04x bx %04x cx %04x dx %04x ", REG(AX), REG(BX), REG(CX), REG(DX));
    switch (function) {
    case 0x00:
        terminate(0, false);
        break;
    case 0x02:
        print(&LOW(DX), 1);
        LOW(AX) = LOW(DX);
        break;
    case 0x06:
        if (LOW(DX) != 0xff)
            print(&LOW(DX), 1);
        else
            LOW(AX) = 0, result_flag(ZERO, true);
        break;
    case 0x01:
    case 0x07:
    case 0x08:
    case 0x0a:
        fail("the program is waiting for a key");
    case 0x09: {
        uint32_t from = at(DS, DX), length = 0;
        while (peek8(from + length) != '$')
            length++;
        print(memory + from, length);
        break;
    }
    case 0x0b:
        LOW(AX) = 0;
        break;
    case 0x0c:
        LOW(AX) = 0;
        break;
    case 0x0d:
        break;
    case 0x0e:
        LOW(AX) = 5;
        break;
    case 0x19:
        LOW(AX) = 2;
        break;
    case 0x1a:
        transfer_segment = cpu.s[DS].selector;
        transfer_offset = REG(DX);
        transfer_area = at(DS, DX);
        transfer_selector = cpu.protected;
        break;
    case 0x1b:
    case 0x1c:
        LOW(AX) = 64;
        REG(CX) = 512;
        REG(DX) = 0x7fff;
        return_segment(DS, HOST_AREA);
        REG(BX) = 1;
        break;
    case 0x25:
        if (cpu.protected) {
            set_vector(LOW(AX), (FarPointer) { cpu.s[DS].selector, REG(DX) });
            break;
        }
        poke16(LOW(AX) * 4u, REG(DX));
        poke16(LOW(AX) * 4u + 2, cpu.s[DS].selector);
        break;
    case 0x26:
        make_psp(REG(DX), current_psp, 0x1000, 0);
        break;
    case 0x29:
        parse_name();
        break;
    case 0x2a:
        now(&t);
        REG(CX) = t.wYear;
        HIGH(DX) = (uint8_t)t.wMonth;
        LOW(DX) = (uint8_t)t.wDay;
        LOW(AX) = (uint8_t)t.wDayOfWeek;
        break;
    case 0x2b:
    case 0x2d:
        LOW(AX) = 0;
        break;
    case 0x2c:
        now(&t);
        HIGH(CX) = (uint8_t)t.wHour;
        LOW(CX) = (uint8_t)t.wMinute;
        HIGH(DX) = (uint8_t)t.wSecond;
        LOW(DX) = (uint8_t)(t.wMilliseconds / 10);
        break;
    case 0x2e:
        break;
    case 0x2f:
        if (transfer_selector)
            load_segment(ES, transfer_segment);
        else
            return_segment(ES, transfer_segment);
        REG(BX) = transfer_offset;
        break;
    case 0x30:
        REG(AX) = 5;
        REG(BX) = 0;
        REG(CX) = 0;
        break;
    case 0x31:
        terminate(LOW(AX), true);
        break;
    case 0x33:
        if (LOW(AX) == 0)
            LOW(DX) = (uint8_t)break_flag;
        else if (LOW(AX) == 1)
            break_flag = LOW(DX);
        else if (LOW(AX) == 5)
            LOW(DX) = 3;
        else if (LOW(AX) == 6)
            REG(BX) = 5, REG(DX) = 0;
        break;
    case 0x34:
        return_segment(ES, HOST_AREA);
        REG(BX) = 0;
        break; // the busy flag, always clear
    case 0x35:
        if (cpu.protected) {
            FarPointer p = get_vector(LOW(AX));
            load_segment(ES, p.selector);
            REG(BX) = p.offset;
            break;
        }
        load_segment(ES, peek16(LOW(AX) * 4u + 2));
        REG(BX) = peek16(LOW(AX) * 4u);
        break;
    case 0x36:
        REG(AX) = 64;
        REG(BX) = 0x7fff;
        REG(CX) = 512;
        REG(DX) = 0x7fff;
        break;
    case 0x37:
        LOW(AX) = 0;
        LOW(DX) = '/';
        break;
    case 0x38:
        get_country();
        break;
    case 0x39:
    case 0x3a:
    case 0x3b:
    case 0x41:
    case 0x43:
    case 0x56:
        path_function(function);
        break;
    case 0x3c:
        create(false);
        break;
    case 0x3d:
        open(LOW(AX));
        break;
    case 0x3e:
        check(close_handle(REG(BX)) ? 0 : BAD_HANDLE);
        break;
    case 0x3f:
        transfer(false);
        break;
    case 0x40:
        transfer(true);
        break;
    case 0x42:
        seek();
        break;
    case 0x44:
        device_control();
        break;
    case 0x45:
        duplicate(false);
        break;
    case 0x46:
        duplicate(true);
        break;
    case 0x47:
        strcpy((char *)memory + at(DS, SI), folder);
        REG(AX) = 0x100;
        good();
        break;
    case 0x48:
        segment = dos_allocate(REG(BX), &largest);
        if (segment)
            REG(AX) = segment, good();
        else
            REG(BX) = largest, bad(NO_MEMORY);
        break;
    case 0x49:
        check(dos_free(cpu.s[ES].selector) ? 0 : BAD_BLOCK);
        break;
    case 0x4a:
        if (dos_resize(cpu.s[ES].selector, REG(BX), &largest))
            good();
        else
            REG(BX) = largest, bad(largest ? NO_MEMORY : BAD_BLOCK);
        break;
    case 0x4b:
        exec();
        break;
    case 0x4c:
        terminate(LOW(AX), false);
        break;
    case 0x4d:
        REG(AX) = return_code;
        return_code = 0;
        good();
        break;
    case 0x4e:
        first_file();
        break;
    case 0x4f:
        next_file();
        break;
    case 0x50:
        current_psp = cpu.protected ? (uint16_t)(peek_base(REG(BX)) >> 4) : REG(BX);
        break;
    case 0x51:
    case 0x62:
        REG(BX) = cpu.protected ? segment_selector(current_psp) : current_psp;
        break;
    case 0x52:
        return_segment(ES, HOST_AREA);
        REG(BX) = 0x20;
        break;
    case 0x54:
        LOW(AX) = 0;
        break;
    case 0x57:
        file_date();
        break;
    case 0x58:
        if (LOW(AX) == 0)
            REG(AX) = strategy;
        else if (LOW(AX) == 1)
            strategy = REG(BX);
        else if (LOW(AX) == 2)
            LOW(AX) = 0;
        good();
        break;
    case 0x59:
        REG(AX) = last_error;
        HIGH(BX) = 13;
        LOW(BX) = 1;
        HIGH(CX) = 1;
        break;
    case 0x5a:
        create_temporary();
        break;
    case 0x5b:
        create(true);
        break;
    case 0x5c:
        good();
        break;
    case 0x60:
        get_text(at(DS, SI), path, sizeof path);
        {
            char out[256];
            uint16_t error = full_path(path, out);
            if (!error)
                snprintf((char *)memory + at(ES, DI), 128, "C:\\%s", out);
            check(error);
        }
        break;
    case 0x67:
        set_handle_count();
        break;
    case 0x68:
        good();
        break;
    case 0x6c: {
        uint16_t dx = REG(DX);
        REG(DX) = REG(SI);
        host_path(at(DS, SI), path);
        bool exists = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
        if (exists ? !(dx & 3) : !(dx & 0x10))
            bad(exists ? FILE_EXISTS : NO_FILE);
        else if (exists && (dx & 3) == 1)
            open(LOW(BX)), REG(CX) = 1;
        else {
            bool replaced = exists;
            create(false);
            REG(CX) = replaced ? 3 : 2;
        }
        REG(DX) = dx;
        break;
    }
    default:
        trace("unknown ");
        LOW(AX) = 0;
        if (function > 0x38)
            bad(NO_FUNCTION);
        break;
    }
    trace("-> ax %04x bx %04x\n", REG(AX), REG(BX));
}

// -------------------------------------------------------------------- Start

void start_program(int count, char **arguments)
{
    static const char *const names[] = { "PATH=C:\\", "TEMP=C:\\", "TMP=C:\\", "COMSPEC=C:\\COMMAND.COM" };
    uint16_t largest, block;
    char path[256], tail[256] = "";
    write_block(FIRST_BLOCK, 'Z', 0, MEMORY_TOP - FIRST_BLOCK);
    poke16(HOST_AREA * 16 + 0x1e, FIRST_BLOCK);
    files[0] = (File) { .uses = 1, .device = true, .null = true };
    for (int i = 1; i < 5; i++)
        files[i] = (File) { .uses = 1, .device = true };
    // Standard output is a file here, so tools do not wait for a full screen.
    files[1].device = false;
    files[1].file = GetStdHandle(STD_OUTPUT_HANDLE);
    block = dos_allocate(32, &largest);
    uint32_t place = block * 16u;
    memset(memory + place, 0, 512);
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        strcpy((char *)memory + place, names[i]);
        place += (uint32_t)strlen(names[i]) + 1;
    }
    uint16_t shell = dos_allocate(16, &largest);
    make_psp(shell, 0, 16, block);
    poke16(shell * 16u + 0x16, shell);
    for (uint32_t i = 0; i < 5; i++)
        poke8(shell * 16u + 0x18 + i, (uint8_t)(i == 0 ? 0 : i == 1 ? 1 : 2));
    poke16((shell - 1) * 16u + 1, shell);
    poke16((block - 1) * 16u + 1, shell);
    current_psp = shell;
    if (full_path(arguments[0], path))
        fail("%s is not on drive C", arguments[0]);
    if (!strchr(path, '.'))
        strcat(path, ".EXE");
    for (int i = 1; i < count; i++) {
        if (strlen(tail) + strlen(arguments[i]) + 1 > 126)
            fail("the command line is longer than DOS allows");
        strcat(strcat(tail, " "), arguments[i]);
    }
    uint32_t line = shell * 16u + 0x80;
    poke8(line, (uint8_t)strlen(tail));
    strcpy((char *)memory + line + 1, tail);
    poke8(line + 1 + (uint32_t)strlen(tail), 13);
    level = 1; // the loop that main starts
    uint16_t error = execute(path, block, line);
    level = 0;
    if (error)
        fail("cannot start %s", path);
}
