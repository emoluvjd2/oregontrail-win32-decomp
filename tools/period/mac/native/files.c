// The File Manager. It shows the Windows drives as folders of one Mac disk
// named FS. Folder numbers are positions in a list of the paths used so far.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_LIMIT = 348, FOLDER_LIMIT = 4096, ENTRY_SIZE = 94 };

// Parameter block fields
enum {
    IO_TRAP = 6,
    IO_RESULT = 16,
    IO_NAME = 18,
    IO_VOLUME = 22,
    IO_REFERENCE = 24,
    IO_PERMISSION = 27,
    IO_MISC = 28,
    IO_INDEX = 28,
    IO_BUFFER = 32,
    IO_FINDER = 32,
    IO_REQUESTED = 36,
    IO_ACTUAL = 40,
    IO_MODE = 44,
    IO_POSITION = 46,
    IO_FOLDER = 48,
    IO_MODIFIED = 76,
    IO_PARENT = 100
};

// File control block fields. Some programs read these directly.
enum { FCB_NUMBER = 0, FCB_FLAGS = 4, FCB_MARK = 16, FCB_VOLUME = 20, FCB_FOLDER = 58, FCB_NAME = 62 };
enum { MAY_WRITE = 1, IS_RESOURCE = 2, WAS_CHANGED = 0x80 };

char *system_folder, *mpw_folder;

// ------------------------------------------------------------------ Folders

static char *folders[FOLDER_LIMIT] = { "", "?", "" }; // current, above the disk, the disk
static uint32_t folder_count = 3;

void set_current_folder(const char *path)
{
    folders[CURRENT_FOLDER] = text("%s", path);
}

uint16_t folder_id(const char *path)
{
    for (uint32_t i = DISK; i < folder_count; i++)
        if (!strcmp(folders[i], path))
            return (uint16_t)i;
    if (folder_count == FOLDER_LIMIT)
        fail("too many folders");
    folders[folder_count] = text("%s", path);
    return (uint16_t)folder_count++;
}

static char *folder_path(uint16_t number)
{
    if (number >= folder_count)
        fail("unknown folder %u", number);
    return folders[number];
}

// Hide the files that hold the Macintosh information of others.
static bool is_visible(const char *name)
{
    size_t size = strlen(name);
    if (!size || name[0] == '.' || !strcmp(name, "RESOURCE.FRK") || !strcmp(name, "FINDER.DAT"))
        return false;
    if (size >= 6 && (!strcmp(name + size - 6, ".idump") || !strcmp(name + size - 6, ".rdump")))
        return false;
    return size <= 189; // 63 characters at most, checked again in Mac Roman
}

static bool visible_mac_name(const char *name, MacString *out)
{
    Buffer roman = { 0 };
    if (!is_visible(name) || !to_mac(name, strlen(name), &roman) || roman.size > 63)
        return false;
    out->size = (uint8_t)roman.size;
    memcpy(out->data, roman.data, roman.size);
    return true;
}

static bool windows_name(const uint8_t *data, uint32_t size, char **name)
{
    for (uint32_t i = 0; i < size; i++)
        if (data[i] < 32 || strchr("/\\*?\"<>|\x7f", data[i]))
            return false;
    *name = from_mac(data, size);
    return size <= 63 && is_visible(*name);
}

// Turn a folder and a Mac path into a Windows path. A path with a colon is
// complete unless it starts with one, and two colons lead to the folder above.
int find_path(uint16_t folder, MacString name, int need, char **out)
{
    // Split at the colons. One at either end adds nothing.
    const uint8_t *parts[129];
    uint32_t sizes[129], count = 0, first = 0;
    if (name.size && name.data[0] != ':' && memchr(name.data, ':', name.size))
        folder = ABOVE_DISK;
    const uint8_t *end = name.data + name.size;
    for (const uint8_t *p = name.data; p <= end; count++) {
        const uint8_t *colon = memchr(p, ':', (size_t)(end - p));
        if (count == 129)
            return BAD_NAME;
        parts[count] = p;
        sizes[count] = (uint32_t)((colon ? colon : end) - p);
        p = (colon ? colon : end) + 1;
    }
    if (count && !sizes[0])
        first = 1;
    if (count > first && !sizes[count - 1])
        count--;

    char *path = folder_path(folder);
    bool above_disk = path == folders[ABOVE_DISK];
    for (uint32_t i = first; i < count; i++) {
        const uint8_t *part = parts[i];
        uint32_t size = sizes[i];
        bool last = i + 1 == count;
        if (!size) {
            if (above_disk || !*path)
                return NO_FOLDER;
            path = path_folder(path);
            continue;
        }
        if (above_disk) {
            if (size != 2 || (part[0] | 32) != 'f' || (part[1] | 32) != 's')
                return NO_FOLDER;
            path = folders[DISK];
            above_disk = false;
            continue;
        }
        // Keep MPW's temporary files out of its own folder.
        if (mpw_folder && !strcmp(path, mpw_folder) && size >= 11 && !memcmp(part, "MPW.MinPipe", 11))
            path = path_join(system_folder, "Temporary Items");

        char *item;
        if (!windows_name(part, size, &item))
            return BAD_NAME;
        if (!*path) { // a drive letter
            if (size != 1)
                return NO_FOLDER;
            path = path_join(path, text("%c", item[0] & ~0x20));
            continue;
        }
        bool exists = true_name(path_join(path, item), &item);
        path = path_join(path, item);
        if (!last && !exists)
            return NO_FOLDER;
        if (last && !exists && need == MUST_EXIST)
            return FILE_NOT_FOUND;
        if (last && exists && need == MUST_NOT_EXIST)
            return DUPLICATE_FILE;
    }
    if (above_disk)
        return NO_FOLDER;
    *out = path;
    return 0;
}

typedef struct {
    char **names;
    int count, room;
} Listing;

static void add_name(const char *name, void *context)
{
    Listing *list = context;
    MacString ignored;
    if (!visible_mac_name(name, &ignored))
        return;
    if (list->count == list->room) {
        list->room = list->room ? list->room * 2 : 64;
        list->names = realloc(list->names, (size_t)list->room * sizeof *list->names);
        if (!list->names)
            fail("out of memory");
    }
    list->names[list->count++] = text("%s", name);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static Listing list_names(const char *path)
{
    Listing list = { 0 };
    if (*path)
        list_folder(path, add_name, &list);
    if (list.count)
        qsort(list.names, (size_t)list.count, sizeof *list.names, by_name);
    return list;
}

// --------------------------------------------------------------- Open files

static MacFile files[FILE_LIMIT];

uint32_t file_entry(uint16_t reference)
{
    uint16_t size = read16(LM_FCB_SIZE);
    if (reference / size >= FILE_LIMIT || reference % size != 2)
        return 0;
    return read32(LM_FCBS_PTR) + reference;
}

static MacFile *file_slot(uint16_t reference)
{
    return &files[reference / ENTRY_SIZE];
}

MacFile *open_file(uint16_t reference)
{
    uint32_t entry = file_entry(reference);
    MacFile *file = entry && read32(entry) ? file_slot(reference) : 0;
    return file && file->fork ? file : 0;
}

void mark_changed(uint16_t reference)
{
    uint32_t flags = file_entry(reference) + FCB_FLAGS;
    write8(flags, read8(flags) | WAS_CHANGED);
}

static MacFile *same_fork(const char *path, bool resources)
{
    for (int i = 0; i < FILE_LIMIT; i++)
        if (files[i].fork && files[i].resources == resources && !strcmp(files[i].path, path))
            return &files[i];
    return 0;
}

// The folder number is in one of two places, depending on the call.
static uint16_t block_folder(uint32_t block)
{
    uint16_t number = read16(D1 + 2) & 0x200 ? read16(block + IO_FOLDER + 2) : 0;
    return number ? number : read16(block + IO_VOLUME);
}

static MacString block_name(uint32_t block)
{
    return read_string(read32(block + IO_NAME));
}

static int find_block_path(uint32_t block, int need, char **path)
{
    return find_path(block_folder(block), block_name(block), need, path);
}

static int open_fork(uint32_t block, bool resources)
{
    write16(block + IO_REFERENCE, 0);
    char *path;
    int error = find_block_path(block, MUST_EXIST, &path);
    if (error)
        return error;
    if (is_folder(path))
        return FILE_NOT_FOUND;

    uint16_t reference = 2;
    uint32_t entry;
    while ((entry = file_entry(reference)) && read32(entry))
        reference += ENTRY_SIZE;
    if (!entry)
        fail("too many open files");

    MacFile *already = same_fork(path, resources), *file = file_slot(reference);
    Buffer *fork = already ? already->fork : allocate(sizeof *fork);
    if (!already)
        *fork = resources ? resource_fork(path) : data_fork(path);
    *file = (MacFile) { path, resources, fork };

    uint8_t flags = (read8(block + IO_PERMISSION) != 1 ? MAY_WRITE : 0) | (resources ? IS_RESOURCE : 0);
    write32(entry + FCB_NUMBER, 1); // any value but zero
    write8(entry + FCB_FLAGS, flags);
    write32(entry + FCB_VOLUME, VOLUME_BLOCK);
    write32(entry + FCB_FOLDER, folder_id(path_folder(path)));
    write_string(entry + FCB_NAME, to_mac_string(path_name(path)));
    write16(block + IO_REFERENCE, reference);
    return 0;
}

int open_data_fork(uint32_t block)
{
    return open_fork(block, false);
}
static int open_resource_fork(uint32_t block)
{
    return open_fork(block, true);
}

// On closing a changed resource file, the Mac's File Manager keeps a copy of
// its directory entry in the header, to help recover a damaged disk. The name
// and the start of the entry fill 32 bytes. The complete Finder information,
// the date and the length follow.
static void save_file_record(MacFile *file, uint32_t entry)
{
    enum { FILE_ENTRY = 2, START = 48, NAME_AREA = 32, RECORD = 78 };
    if (!file->resources || !(read8(entry + FCB_FLAGS) & WAS_CHANGED) || file->fork->size < 256)
        return;
    uint8_t info[32], record[RECORD] = { 0 }, start[256 + 24] = { 0 };
    finder_info(file->path, info);
    MacString name = read_string(entry + FCB_NAME);
    int size = name.size + 1;
    start[0] = name.size;
    memcpy(start + 1, name.data, name.size);
    // The spare byte keeps a character from an earlier search on System 6 and
    // the end of the folder's number on System 7.
    if (size & 1)
        start[size++] = (uint8_t)number_setting("folder number", ' ');
    start[size] = FILE_ENTRY;
    memcpy(start + size + 4, info, 16);

    memcpy(record, start, NAME_AREA);
    memcpy(record + 34, info, 32);
    put32(record + 66, read32(LM_TIME));
    put32(record + 74, file->fork->size);
    memcpy(file->fork->data + START, record, RECORD);
}

static int close_file(uint32_t block)
{
    uint16_t reference = read16(block + IO_REFERENCE);
    MacFile *file = open_file(reference), closed;
    if (!file)
        return FILE_NOT_OPEN;
    uint32_t entry = file_entry(reference);
    save_file_record(file, entry);
    closed = *file;
    *file = (MacFile) { 0 };
    if (!same_fork(closed.path, closed.resources)) {
        bool save = read8(entry + FCB_FLAGS) & MAY_WRITE;
        if (save && closed.resources)
            write_resource_fork(closed.path, closed.fork);
        else if (save)
            write_data_fork(closed.path, closed.fork);
        free(closed.fork->data);
    }
    memset(range(entry, ENTRY_SIZE), 0, ENTRY_SIZE);
    return 0;
}

static int read_or_write(uint32_t block)
{
    bool writing = read8(D1 + 3) == 3;
    uint16_t reference = read16(block + IO_REFERENCE);
    MacFile *file = open_file(reference);
    if (!file)
        return FILE_NOT_OPEN;
    uint32_t entry = file_entry(reference);
    int64_t end = file->fork->size, count = (int32_t)read32(block + IO_REQUESTED);
    int64_t mark = (int32_t)read32(entry + FCB_MARK), offset = (int32_t)read32(block + IO_POSITION);
    switch (read16(block + IO_MODE) & 3) {
    case 1:
        mark = offset;
        break;
    case 2:
        mark = end + offset;
        break;
    case 3:
        mark += offset;
        break;
    }
    int error = 0;
    if (mark > end) {
        mark = end;
        count = 0;
        error = END_OF_FILE;
    } else if (mark < 0) {
        count = 0;
        error = BAD_POSITION;
    } else if (mark + count > end && !writing) {
        count = end - mark;
        error = END_OF_FILE;
    }
    write32(block + IO_ACTUAL, (uint32_t)count);
    write32(block + IO_POSITION, (uint32_t)(mark + count));
    write32(entry + FCB_MARK, (uint32_t)(mark + count));
    if (!count)
        return error;

    uint8_t *memory = range(read32(block + IO_BUFFER), (uint32_t)count);
    if (writing) {
        if (mark + count > end)
            resize(file->fork, (uint32_t)(mark + count));
        memcpy(file->fork->data + mark, memory, (size_t)count);
        mark_changed(reference);
    } else {
        memcpy(memory, file->fork->data + mark, (size_t)count);
    }
    return error;
}

static int set_position(uint32_t block)
{
    write32(block + IO_REQUESTED, 0);
    return read_or_write(block);
}

static int get_position(uint32_t block)
{
    write16(block + IO_MODE, 0);
    return set_position(block);
}

static int get_end(uint32_t block)
{
    MacFile *file = open_file(read16(block + IO_REFERENCE));
    if (!file)
        return FILE_NOT_OPEN;
    write32(block + IO_MISC, file->fork->size);
    return 0;
}

static int set_end(uint32_t block)
{
    uint16_t reference = read16(block + IO_REFERENCE);
    MacFile *file = open_file(reference);
    if (!file)
        return FILE_NOT_OPEN;
    uint32_t size = read32(block + IO_MISC), mark = file_entry(reference) + FCB_MARK;
    if (size != file->fork->size)
        mark_changed(reference);
    resize(file->fork, size);
    if (size < read32(mark))
        write32(mark, size);
    return 0;
}

static int file_entry_info(uint32_t block)
{
    uint16_t index = read16(block + IO_INDEX), reference = read16(block + IO_REFERENCE);
    if (index)
        for (reference = 2;; reference += ENTRY_SIZE) {
            uint32_t entry = file_entry(reference);
            if (!entry)
                return FILE_NOT_OPEN;
            if (read32(entry) && !--index)
                break;
        }
    uint32_t entry = file_entry(reference);
    if (!entry || !read32(entry))
        return FILE_NOT_OPEN;
    memcpy(range(block + 32, 20), range(entry, 20), 20);
    write16(block + IO_REFERENCE, reference);
    write16(block + 52, DISK);
    write32(block + 54, 0);
    write32(block + 58, read32(entry + FCB_FOLDER));
    write_string(read32(block + IO_NAME), read_string(entry + FCB_NAME));
    return 0;
}

// -------------------------------------------------------- Files and folders

static int create_file(uint32_t block)
{
    char *path;
    int error = find_block_path(block, MUST_NOT_EXIST, &path);
    if (error)
        return error;
    if (!strcmp(path_folder(path), mpw_folder) && !strcmp(path_name(path), "ToolServer.Log"))
        return NO_FOLDER;
    Buffer empty = { 0 };
    write_data_fork(path, &empty);
    return 0;
}

static int create_folder(uint32_t block)
{
    char *path;
    int error = find_block_path(block, MUST_NOT_EXIST, &path);
    if (error)
        return error;
    make_folder(path);
    write32(block + IO_FOLDER, folder_id(path));
    return 0;
}

static int delete_file(uint32_t block)
{
    char *path;
    bool refused = false;
    int error = find_block_path(block, MUST_EXIST, &path);
    if (error)
        return error;
    return delete_forks(path, &refused) ? 0 : refused ? -45 : FILE_BUSY;
}

static int describe(uint32_t block, bool catalog)
{
    enum { FOLDER_FLAG = 0x10 };
    int16_t index = (int16_t)read16(block + IO_INDEX);
    uint32_t name = read32(block + IO_NAME);
    uint16_t folder = block_folder(block);
    char *path;
    memset(range(block + 30, catalog ? 78 : 50), 0, catalog ? 78 : 50);

    if (index > 0) {
        Listing list = list_names(folder_path(folder));
        if (index > list.count)
            return FILE_NOT_FOUND;
        path = path_join(folder_path(folder), list.names[index - 1]);
        free(list.names);
    } else if (index < 0 && catalog) {
        path = folder_path(folder);
    } else {
        int error = find_path(folder, read_string(name), MUST_EXIST, &path);
        if (error)
            return error;
    }
    if (name && (index > 0 || (index < 0 && catalog)))
        write_string(name, *path ? to_mac_string(path_name(path)) : mac_string("FS"));

    if (is_folder(path)) {
        Listing list = list_names(path);
        free(list.names);
        write8(block + 30, FOLDER_FLAG);
        write32(block + IO_FOLDER, folder_id(path));
        write16(block + 52, (uint16_t)list.count);
        write32(block + 72, folder_time(path));
        write32(block + IO_MODIFIED, folder_time(path));
    } else {
        uint32_t size;
        Buffer resources = resource_fork(path);
        file_type(path, &size, range(block + IO_FINDER, 16));
        write32(block + 54, size);
        write32(block + 58, (size + 511) & ~511u);
        write32(block + 64, resources.size);
        write32(block + 68, (resources.size + 511) & ~511u);
        write32(block + 72, file_time(path));
        write32(block + IO_MODIFIED, file_time(path));
        free(resources.data);
    }
    if (catalog)
        write32(block + IO_PARENT, *path ? folder_id(path_folder(path)) : ABOVE_DISK);
    return 0;
}

static int get_file_info(uint32_t block)
{
    return describe(block, false);
}

static int set_file_info(uint32_t block)
{
    char *path;
    int error = find_block_path(block, MUST_EXIST, &path);
    if (error)
        return error;
    if (is_file(path)) {
        set_finder_info(path, range(block + IO_FINDER, 16));
        set_file_time(path, read32(block + IO_MODIFIED));
    }
    return 0;
}

static int get_volume(uint32_t block)
{
    uint16_t current = folder_id(folders[CURRENT_FOLDER]);
    bool with_folder = read16(D1 + 2) & 0x200;
    write16(block + IO_VOLUME, with_folder ? DISK : current);
    if (with_folder)
        write32(block + IO_FOLDER, current);
    write_string(read32(block + IO_NAME), to_mac_string(path_name(folders[CURRENT_FOLDER])));
    return 0;
}

static int set_volume(uint32_t block)
{
    if (read32(block + IO_NAME)) {
        MacString name = block_name(block);
        if (!memchr(name.data, ':', name.size) && name.size < 255)
            name.data[name.size++] = ':';
        char *path;
        int error = find_path(DISK, name, MUST_EXIST, &path);
        if (error)
            return error;
        folders[CURRENT_FOLDER] = path;
    } else {
        folders[CURRENT_FOLDER] = folder_path(read16(D1 + 2) & 0x200 ? read16(block + IO_FOLDER + 2) : read16(block + IO_VOLUME));
    }
    return 0;
}

// A large disk with room to spare
static int volume_info(uint32_t block)
{
    bool hierarchical = read16(D1 + 2) & 0x200;
    write_string(read32(block + IO_NAME), mac_string("FS"));
    write16(block + IO_VOLUME, DISK);
    memset(range(block + 30, hierarchical ? 92 : 22), 0, hierarchical ? 92 : 22);
    write16(block + 40, 100);    // files
    write16(block + 46, 0xffff); // allocation blocks
    write32(block + 48, 512);    // and their size
    if (hierarchical) {
        write32(block + 52, 512);
        write16(block + 56, 0x1000);
        write16(block + 62, 0xfff0); // free blocks
        write16(block + 64, 0x4244); // a disk with folders
        write16(block + 68, DISK);
        write32(block + 90, folder_id(system_folder));
    }
    return 0;
}

static int no_operation(uint32_t block)
{
    (void)block;
    return 0;
}

static int folder_call(uint32_t block)
{
    char *path;
    int error;
    switch (read16(D0 + 2)) {
    case 1: // OpenWD
        error = find_path(read16(block + IO_FOLDER + 2), block_name(block), MUST_EXIST, &path);
        if (!error)
            write16(block + IO_VOLUME, folder_id(path));
        return error;
    case 2:
        return 0; // CloseWD
    case 6:
        return create_folder(block);
    case 7: // GetWDInfo
        if (read16(block + 26))
            return -35; // working directories are not listed
        write32(block + IO_FOLDER, read16(block + IO_VOLUME));
        write16(block + 32, ABOVE_DISK);
        write32(block + 28, 0);
        return 0;
    case 8:
        return file_entry_info(block);
    case 9:
        return describe(block, true); // GetCatInfo
    case 10:
        return set_file_info(block);
    case 26:
    case 56:
        return open_data_fork(block);
    case 57:
        return open_resource_fork(block);
    case 27: { // MakeFSSpec
        MacString name = block_name(block);
        uint32_t to = read32(block + IO_MISC);
        error = find_path(read16(block + IO_FOLDER + 2), name, MAY_EXIST, &path);
        if (error)
            return error;
        write16(to, DISK);
        write32(to + 2, folder_id(path_folder(path)));
        write_string(to + 6, name);
        return 0;
    }
    case 48: { // GetVolParms
        static const uint8_t version[20] = { 0, 2 };
        uint32_t size = read32(block + IO_REQUESTED);
        if (size > sizeof version)
            size = sizeof version;
        memcpy(range(read32(block + IO_BUFFER), size), version, size);
        write32(block + IO_ACTUAL, size);
        return 0;
    }
    }
    fail("unsupported file system call %u", read16(D0 + 2));
}

int create_resource_fork(uint16_t folder, MacString name)
{
    char *path;
    int error = find_path(folder, name, MAY_EXIST, &path);
    if (error)
        return error;
    Buffer old = resource_fork(path), empty;
    if (old.size <= 256) {
        empty = empty_resource_fork(true);
        write_resource_fork(path, &empty);
    }
    return 0;
}

// ------------------------------------------ Calls that name a file by record

typedef struct {
    uint32_t block, stack;
} SpecCall;

static SpecCall start_call(uint32_t spec)
{
    uint32_t stack = read32(SP), block = push_zeros(128);
    write16(block + IO_VOLUME, read16(spec));
    write32(block + IO_FOLDER, read32(spec + 2));
    write32(block + IO_NAME, spec + 6);
    return (SpecCall) { block, stack };
}

static uint16_t file_call(SpecCall call, uint16_t trap, uint16_t selector)
{
    write32(A0, call.block);
    if (selector)
        write32(D0, selector);
    call_trap(trap);
    return read16(D0 + 2);
}

static void spec_call(void)
{
    uint8_t selector = read8(D0 + 3);
    uint16_t error;
    SpecCall call;
    switch (selector) {
    case 1: { // FSMakeFSSpec
        uint32_t to = pop32(), name = pop32(), folder = pop32();
        uint16_t volume = pop16();
        uint32_t stack = read32(SP), block = push_zeros(128);
        write16(block + IO_VOLUME, volume);
        write32(block + IO_FOLDER, folder);
        write32(block + IO_NAME, name);
        write32(block + IO_MISC, to);
        call = (SpecCall) { block, stack };
        error = file_call(call, 0xa260, 27);
        break;
    }
    case 2: // FSpOpenDF and FSpOpenRF
    case 3: {
        uint32_t to = pop32();
        uint8_t permission = pop8();
        call = start_call(pop32());
        write8(call.block + IO_PERMISSION, permission);
        error = selector == 2 ? file_call(call, 0xa260, 26) : file_call(call, 0xa20a, 0);
        write16(to, read16(call.block + IO_REFERENCE));
        break;
    }
    case 4: // FSpCreate and FSpCreateResFile
    case 14: {
        drop(2);
        uint32_t type = pop32(), creator = pop32(), spec = pop32();
        call = start_call(spec);
        if (selector == 14) {
            push16(read16(spec));
            push32(read32(spec + 2));
            push32(spec + 6);
            call_trap(0xa81b); // HCreateResFile
            error = read16(LM_RES_ERR);
        } else {
            error = file_call(call, 0xa208, 0);
        }
        if (!error)
            error = file_call(call, 0xa20c, 0); // HGetFInfo
        if (!error) {
            write32(call.block + IO_FOLDER, read32(spec + 2));
            write32(call.block + IO_FINDER, type);
            write32(call.block + IO_FINDER + 4, creator);
            error = file_call(call, 0xa20d, 0); // HSetFInfo
        }
        break;
    }
    case 5: { // FSpDirCreate
        uint32_t to = pop32();
        drop(2);
        call = start_call(pop32());
        error = file_call(call, 0xa260, 6);
        if (!error)
            write32(to, read32(call.block + IO_FOLDER));
        break;
    }
    case 6: // FSpDelete
        call = start_call(pop32());
        error = file_call(call, 0xa209, 0);
        break;
    case 7: { // FSpGetFInfo
        uint32_t info = pop32();
        call = start_call(pop32());
        error = file_call(call, 0xa20c, 0);
        memcpy(range(info, 16), range(call.block + IO_FINDER, 16), 16);
        break;
    }
    case 8: { // FSpSetFInfo
        uint32_t info = pop32();
        call = start_call(pop32());
        memcpy(range(call.block + IO_FINDER, 16), range(info, 16), 16);
        error = file_call(call, 0xa20d, 0);
        break;
    }
    case 13: { // FSpOpenResFile
        uint8_t permission = pop8();
        uint32_t spec = pop32();
        push16(read16(spec));
        push32(read32(spec + 2));
        push32(spec + 6);
        push8(permission);
        call_trap(0xa81a); // HOpenResFile leaves its result for the caller
        return;
    }
    default:
        fail("unsupported file record call %u", selector);
    }
    write32(SP, call.stack);
    result16(error);
}

// ------------------------------------------------ Special folders and aliases

static void find_folder(void)
{
    uint32_t folder = pop32(), volume = pop32();
    drop(2);
    uint32_t type = pop32();
    drop(2);
    result16(0);
    const char *path = system_folder;
    if (type == TAG('p', 'r', 'e', 'f'))
        path = path_join(path, "Preferences");
    else if (type == TAG('t', 'e', 'm', 'p'))
        path = path_join(path, "Temporary Items");
    else if (type == TAG('d', 'e', 's', 'k'))
        path = path_join(path, "Desktop Folder");
    else if (type == TAG('t', 'r', 's', 'h'))
        path = path_join(path, "Trash");
    write16(volume, DISK);
    write32(folder, folder_id(path));
}

// Windows follows its own links, so no file is ever an alias here.
static void resolve_alias(void)
{
    uint32_t was_alias = pop32(), was_folder = pop32();
    drop(2);
    uint32_t spec = pop32(), folder = read32(spec + 2);
    char *path;
    int error = find_path(folder ? (uint16_t)folder : read16(spec), read_string(spec + 6), MUST_EXIST, &path);
    if (!error) {
        write8(was_folder, is_folder(path));
        write8(was_alias, 0);
        write16(spec, DISK);
        write32(spec + 2, folder_id(path_folder(path)));
        write_string(spec + 6, to_mac_string(path_name(path)));
    }
    result16((uint16_t)error);
}

static void alias_call(void)
{
    uint8_t selector = read8(D0 + 3);
    if (selector == 0)
        find_folder();
    else if (selector == 12)
        resolve_alias();
    else
        fail("unsupported alias call %u", selector);
}

// ------------------------------------------------------------- System calls

void parameter_call(int routine(uint32_t block))
{
    uint32_t block = read32(A0);
    write16(block + IO_TRAP, read16(D1 + 2));
    int error = routine(block);
    write16(block + IO_RESULT, (uint16_t)error);
    write32(D0, (uint32_t)error);
}

#define CALL(name, routine) \
    static void name(void) \
    { \
        parameter_call(routine); \
    }
CALL(open_trap, open_data_fork)
CALL(open_resource_trap, open_resource_fork)
CALL(close_trap, close_file)
CALL(read_write_trap, read_or_write)
CALL(volume_info_trap, volume_info)
CALL(create_trap, create_file)
CALL(delete_trap, delete_file)
CALL(get_info_trap, get_file_info)
CALL(set_info_trap, set_file_info)
CALL(get_end_trap, get_end)
CALL(set_end_trap, set_end)
CALL(flush_trap, no_operation)
CALL(get_volume_trap, get_volume)
CALL(set_volume_trap, set_volume)
CALL(get_position_trap, get_position)
CALL(set_position_trap, set_position)
CALL(folder_trap, folder_call)

void install_file_traps(void)
{
    static const TrapEntry entries[] = {
        { 0xa000,          open_trap },
        { 0xa001,         close_trap },
        { 0xa002,    read_write_trap },
        { 0xa003,    read_write_trap },
        { 0xa007,   volume_info_trap },
        { 0xa008,        create_trap },
        { 0xa009,        delete_trap },
        { 0xa00a, open_resource_trap },
        { 0xa00c,      get_info_trap },
        { 0xa00d,      set_info_trap },
        { 0xa011,       get_end_trap },
        { 0xa012,       set_end_trap },
        { 0xa013,         flush_trap },
        { 0xa014,    get_volume_trap },
        { 0xa015,    set_volume_trap },
        { 0xa018,  get_position_trap },
        { 0xa044,  set_position_trap },
        { 0xa060,        folder_trap },
        { 0xa823,         alias_call },
        { 0xaa52,          spec_call },
    };
    install_traps(entries, sizeof entries / sizeof *entries);
}
