// Files on the Windows disk, and the two forks that every Mac file has.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

// ------------------------------------------------------------------- Names

static wchar_t *wide(const char *path)
{
    // A drive on its own means its top folder.
    if (*path && !strcmp(path + 1, ":"))
        path = text("%s\\", path);
    int size = MultiByteToWideChar(CP_UTF8, 0, path, -1, 0, 0);
    wchar_t *out = allocate((size_t)size * sizeof *out);
    MultiByteToWideChar(CP_UTF8, 0, path, -1, out, size);
    return out;
}

static char *narrow(const wchar_t *path)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, path, -1, 0, 0, 0, 0);
    char *out = allocate((size_t)size);
    WideCharToMultiByte(CP_UTF8, 0, path, -1, out, size, 0, 0);
    return out;
}

char *path_folder(const char *path)
{
    const char *slash = strrchr(path, '\\');
    return slash ? text("%.*s", (int)(slash - path), path) : text("%s", "");
}

char *path_name(const char *path)
{
    const char *slash = strrchr(path, '\\');
    if (slash)
        return text("%s", slash + 1);
    return *path ? text("%c", *path) : text("%s", ""); // C: is the folder C
}

char *path_join(const char *folder, const char *name)
{
    return *folder ? text("%s\\%s", folder, name) : text("%s:", name);
}

char *mac_path(const char *path)
{
    char *out = text("FS%s%s", *path ? ":" : "", path);
    char *p = out + 3;
    if (*path)
        memmove(p + 1, p + 2, strlen(p + 1)); // the colon of C:
    for (; *p; p++)
        if (*p == '\\')
            *p = ':';
    return *path && path[2] ? out : text("%s:", out);
}

// Windows ignores capitals too, so it can find the item. Take the spelling
// from the disk, which also replaces a short name.
bool true_name(const char *path, char **name)
{
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(wide(path), &found);
    if (search == INVALID_HANDLE_VALUE)
        return false;
    FindClose(search);
    *name = narrow(found.cFileName);
    return true;
}

char *full_path(const char *path)
{
    wchar_t *given = wide(path);
    DWORD size = GetFullPathNameW(given, 0, 0, 0);
    wchar_t *full = allocate((size + 1) * sizeof *full);
    GetFullPathNameW(given, size + 1, full, 0);
    char *source = narrow(full);
    if (!source[0] || source[1] != ':')
        fail("use a folder on a lettered drive, not %s", source);

    // Look up each part to replace short names and wrong capitals.
    char *out = text("%c:", source[0] & ~0x20);
    for (char *part = strtok(source + 2, "\\"); part; part = strtok(0, "\\")) {
        char *name = part;
        true_name(path_join(out, part), &name);
        out = path_join(out, name);
    }
    return out;
}

// ------------------------------------------------------- Files and folders

bool is_file(const char *path)
{
    DWORD attributes = GetFileAttributesW(wide(path));
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool is_folder(const char *path)
{
    if (!*path)
        return true;
    DWORD attributes = GetFileAttributesW(wide(path));
    return attributes != INVALID_FILE_ATTRIBUTES && attributes & FILE_ATTRIBUTE_DIRECTORY;
}

static HANDLE open_existing(const char *path, DWORD access)
{
    return CreateFileW(wide(path), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0);
}

bool read_file(const char *path, Buffer *out)
{
    HANDLE file = is_file(path) ? open_existing(path, GENERIC_READ) : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size;
    DWORD done = 0;
    if (!GetFileSizeEx(file, &size) || size.QuadPart > 0x7fffffff)
        fail("%s is too large", path);
    resize(out, (uint32_t)size.QuadPart);
    if (!ReadFile(file, out->data, out->size, &done, 0) || done != out->size)
        fail("cannot read %s", path);
    CloseHandle(file);
    return true;
}

void write_file(const char *path, const void *data, uint32_t size)
{
    DWORD done = 0;
    HANDLE file = CreateFileW(wide(path), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, data, size, &done, 0) || done != size)
        fail("cannot write %s", path);
    CloseHandle(file);
}

bool remove_file(const char *path, bool *refused)
{
    if (DeleteFileW(wide(path)) || RemoveDirectoryW(wide(path)))
        return true;
    if (refused)
        *refused = GetLastError() == ERROR_ACCESS_DENIED;
    return false;
}

void make_folder(const char *path)
{
    CreateDirectoryW(wide(path), 0);
}

void list_folder(const char *path, EachFile *each, void *context)
{
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(wide(path_join(path, "*")), &found);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do
        each(narrow(found.cFileName), context);
    while (FindNextFileW(search, &found));
    FindClose(search);
}

static void remove_item(const char *name, void *folder)
{
    if (!strcmp(name, ".") || !strcmp(name, ".."))
        return;
    char *path = path_join(folder, name);
    if (is_folder(path))
        remove_folder(path);
    else
        remove_file(path, 0);
}

void remove_folder(const char *path)
{
    list_folder(path, remove_item, (void *)path);
    RemoveDirectoryW(wide(path));
}

char *make_temporary_folder(void)
{
    wchar_t base[MAX_PATH + 1];
    if (!GetTempPathW(MAX_PATH + 1, base))
        fail("no temporary folder");
    char *folder = full_path(narrow(base));
    for (unsigned i = 0; i < 1000; i++) {
        char *path = path_join(folder, text("System Folder %lu-%u", GetCurrentProcessId(), i));
        if (CreateDirectoryW(wide(path), 0))
            return path;
    }
    fail("cannot create a folder in %s", folder);
}

// -------------------------------------------------------------------- Dates

enum { TICKS_PER_SECOND = 10000000 };
static const int64_t UNIX_EPOCH = 116444736000000000;

// The Mac's clock stands still at this moment.
static int64_t start_time(void)
{
    static int64_t start;
    if (!start) {
        FILETIME now;
        GetSystemTimePreciseAsFileTime(&now);
        start = (int64_t)now.dwHighDateTime << 32 | now.dwLowDateTime;
    }
    return start;
}

static bool host_time(const char *path, int64_t *time)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(wide(path), GetFileExInfoStandard, &data))
        return false;
    *time = (int64_t)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime;
    return true;
}

static uint32_t mac_time(int64_t time)
{
    if (time >= UNIX_EPOCH && time < UNIX_EPOCH + TICKS_PER_SECOND)
        return 0; // no date
    int64_t seconds = read32(LM_TIME) + (time - start_time()) / TICKS_PER_SECOND;
    return seconds < 0x80000000 ? 0x80000000 : seconds > 0xffffffff ? 0xffffffff : (uint32_t)seconds;
}

static char *beside(const char *path, const char *folder)
{
    return path_join(path_join(path_folder(path), folder), path_name(path));
}

static char *resource_file(const char *path)
{
    return beside(path, "RESOURCE.FRK");
}
static char *finder_file(const char *path)
{
    return beside(path, "FINDER.DAT");
}
static char *resource_text(const char *path)
{
    return text("%s.rdump", path);
}
static char *type_text(const char *path)
{
    return text("%s.idump", path);
}

uint32_t file_time(const char *path)
{
    const char *forks[] = { path, resource_text(path), resource_file(path) };
    int64_t latest = 0, time;
    for (int i = 0; i < 3; i++)
        if (host_time(forks[i], &time)) {
            if (!mac_time(time))
                return 0;
            if (time > latest)
                latest = time;
        }
    return mac_time(latest);
}

uint32_t folder_time(const char *path)
{
    int64_t time;
    return host_time(path, &time) ? mac_time(time) : 0;
}

void set_file_time(const char *path, uint32_t seconds)
{
    if (seconds == file_time(path))
        return;
    int64_t time = seconds ? start_time() + ((int64_t)seconds - read32(LM_TIME)) * TICKS_PER_SECOND : UNIX_EPOCH;
    FILETIME stamp = { (DWORD)time, (DWORD)(time >> 32) };
    const char *forks[] = { path, resource_text(path), resource_file(path) };
    for (int i = 0; i < 3; i++) {
        HANDLE file = open_existing(forks[i], FILE_WRITE_ATTRIBUTES);
        if (file == INVALID_HANDLE_VALUE)
            continue;
        SetFileTime(file, 0, &stamp, &stamp);
        CloseHandle(file);
    }
}

// -------------------------------------------------------------------- Forks

static bool uses_file_exchange(const char *path)
{
    bool exchange = is_file(finder_file(path)) || is_file(resource_file(path));
    if (exchange && (is_file(type_text(path)) || is_file(resource_text(path))))
        fail("%s has two sets of Macintosh information", path);
    return exchange;
}

void finder_info(const char *path, uint8_t info[32])
{
    Buffer file = { 0 };
    memset(info, 0, 32);
    memcpy(info, "????????", 8);
    if (read_file(uses_file_exchange(path) ? finder_file(path) : type_text(path), &file))
        memcpy(info, file.data, file.size < 32 ? file.size : 32);
}

// A program sets the first half. Keep the second half, with the comment and
// folder fields, if the file has one.
void set_finder_info(const char *path, const uint8_t info[16])
{
    bool exchange = uses_file_exchange(path), unknown = !memcmp(info, "????????", 8);
    char *file = exchange ? finder_file(path) : type_text(path);
    if (unknown) {
        remove_file(file, 0);
        if (exchange)
            RemoveDirectoryW(wide(path_folder(file)));
    } else if (exchange) {
        uint8_t all[32];
        Buffer old = { 0 };
        bool keep = read_file(file, &old) && old.size == 32;
        if (keep)
            memcpy(all, old.data, 32);
        memcpy(all, info, 16);
        make_folder(path_folder(file));
        write_file(file, all, keep ? 32 : 16);
    } else {
        write_file(file, info, 8);
    }
}

static bool may_be_text(const uint8_t *info)
{
    return !memcmp(info, "????", 4) || !memcmp(info, "TEXT", 4);
}

Buffer data_fork(const char *path)
{
    Buffer file = { 0 }, converted = { 0 };
    uint8_t info[32];
    if (!read_file(path, &file))
        return file;
    finder_info(path, info);
    return may_be_text(info) && convert_text(&file, &converted) ? converted : file;
}

void file_type(const char *path, uint32_t *size, uint8_t info[16])
{
    uint8_t all[32];
    Buffer file = { 0 }, converted = { 0 };
    finder_info(path, all);
    memcpy(info, all, 16);
    *size = 0;
    if (!may_be_text(all)) {
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (GetFileAttributesExW(wide(path), GetFileExInfoStandard, &data))
            *size = data.nFileSizeLow;
    } else if (read_file(path, &file)) {
        bool is_text = convert_text(&file, &converted);
        *size = is_text ? converted.size : file.size;
        if (is_text && info[0] == '?')
            memcpy(info, "TEXTMPS ", 8);
    }
    free(file.data);
    free(converted.data);
}

Buffer resource_fork(const char *path)
{
    Buffer file = { 0 }, fork = { 0 };
    if (uses_file_exchange(path)) {
        read_file(resource_file(path), &fork);
    } else if (read_file(resource_text(path), &file)) {
        char *error;
        if (!read_rez(&file, &fork, &error))
            fail("%s: %s", resource_text(path), error);
        free(file.data);
    }
    return fork;
}

void write_data_fork(const char *path, const Buffer *fork)
{
    write_file(path, fork->data, fork->size);
    set_file_time(path, read32(LM_TIME));
}

void write_resource_fork(const char *path, const Buffer *fork)
{
    if (!is_file(path))
        write_file(path, 0, 0);
    bool exchange = uses_file_exchange(path);
    char *file = exchange ? resource_file(path) : resource_text(path);
    if (fork->size <= 256) {
        remove_file(file, 0);
    } else if (exchange) {
        make_folder(path_folder(file));
        write_file(file, fork->data, fork->size);
    } else {
        Buffer source = { 0 };
        write_rez(fork, &source);
        write_file(file, source.data, source.size);
        free(source.data);
    }
    set_file_time(path, read32(LM_TIME));
}

bool delete_forks(const char *path, bool *refused)
{
    bool removed = remove_file(path, refused);
    remove_file(type_text(path), 0);
    remove_file(resource_text(path), 0);
    remove_file(resource_file(path), 0);
    remove_file(finder_file(path), 0);
    return removed;
}
