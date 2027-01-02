// Prepare the Mac's memory and start a program on it.
//
// Usage: mps tool [argument ...]
// MPW names the folder with ToolServer, or with the application that MPS_APP
// names. MPS_TIME is the date on the Mac's clock.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// ---------------------------------------------------------------- Host memory

void *allocate(size_t size)
{
    void *p = calloc(1, size ? size : 1);
    if (!p)
        fail("out of memory");
    return p;
}

static char *format_text(const char *format, va_list arguments)
{
    va_list again;
    va_copy(again, arguments);
    int size = vsnprintf(0, 0, format, again);
    va_end(again);
    char *out = allocate((size_t)size + 1);
    vsnprintf(out, (size_t)size + 1, format, arguments);
    return out;
}

char *text(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    char *out = format_text(format, arguments);
    va_end(arguments);
    return out;
}

void resize(Buffer *buffer, uint32_t size)
{
    if (size > buffer->capacity) {
        uint32_t capacity = buffer->capacity * 2 > size ? buffer->capacity * 2 : size;
        buffer->data = realloc(buffer->data, capacity);
        if (!buffer->data)
            fail("out of memory");
        buffer->capacity = capacity;
    }
    if (size > buffer->size)
        memset(buffer->data + buffer->size, 0, size - buffer->size);
    buffer->size = size;
}

void append(Buffer *buffer, const void *data, uint32_t size)
{
    if (!size)
        return;
    uint32_t at = buffer->size;
    resize(buffer, at + size);
    memcpy(buffer->data + at, data, size);
}

void append_text(Buffer *buffer, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    char *out = format_text(format, arguments);
    va_end(arguments);
    append(buffer, out, (uint32_t)strlen(out));
    free(out);
}

static char *utf8(const wchar_t *wide)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, 0, 0, 0, 0);
    char *out = allocate((size_t)size);
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, size, 0, 0);
    return out;
}

char *environment(const char *name)
{
    wchar_t wide[64];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64);
    const wchar_t *value = _wgetenv(wide);
    return value && *value ? utf8(value) : 0;
}

// ------------------------------------------------------------------- Stopping

void finish(int status)
{
    static bool finishing;
    if (!finishing && system_folder) {
        finishing = true;
        remove_folder(system_folder);
    }
    exit(status);
}

void fail(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    fflush(stdout);
    fprintf(stderr, "#### ");
    vfprintf(stderr, format, arguments);
    fprintf(stderr, "\n");
    va_end(arguments);
    finish(1);
}

// ------------------------------------------------------------------ Starting

typedef struct {
    uint32_t address, value;
} Variable;

static void set_low_memory(void)
{
    static const Variable words[] = {
        {             0x15a,       0x0755 }, // SysVersion
        {             0x28e,       0x3fff }, // ROM85, the latest ROM features
        {             0x308,            0 },
        {             0x356,            0 }, // drive and volume queues
        {       LM_FCB_SIZE,           94 },
        {     LM_SANE_STATE,            0 },
        {       LM_RES_LOAD,       0xffff },
        {             0xb22,            0 }, // HWCfgFlags
        {             0xbb2,       0xffff }, // SegHiEnable and FDevDisable
        {             0x12c,            0 }, // DskVerify and LoadTrap
        {  VOLUME_BLOCK + 8,       0x4244 },
        { VOLUME_BLOCK + 78,         DISK },
        {        FILE_TABLE, 2 + 94 * 348 },
    };
    static const Variable longs[] = {
        {        0x908,      STACK_BASE },
        {           A5,        A5_WORLD },
        {        0x904,        A5_WORLD },
        {           SP,      STACK_BASE },
        {  LM_THE_ZONE,     HEAP_HEADER },
        {  LM_SYS_ZONE,     HEAP_HEADER },
        { LM_APPL_ZONE,     HEAP_HEADER },
        {  HEAP_HEADER,      HEAP_LIMIT },
        {        0x130,      HEAP_LIMIT },
        {        0x114,      HEAP_LIMIT }, // ApplLimit, HeapEnd
        {        0x108,     MEMORY_SIZE },
        {        0x10c,     MEMORY_SIZE }, // MemTop, BufPtr
        {        0x30a,   DRIVE_ELEMENT },
        {        0x30e,   DRIVE_ELEMENT },
        {        0x358,    VOLUME_BLOCK },
        {        0x35c,    VOLUME_BLOCK },
        {  LM_FCBS_PTR,      FILE_TABLE },
        {     LM_TICKS,               1 },
        {      LM_TIME,      0xb492f400 }, // 1 January 2000
        {        0x2b6, EXPANDED_MEMORY },
        {        0x282,               0 },
        {        0x2f4,               0 },
        {        0x316,               0 },
        {        0x31a,        0xffffff }, // Lo3Bytes
        {        0x33c,               0 },
        {        0x3e2,               0 },
        {        0x8e0,               0 },
        {        0x9d6,               0 }, // IAZNotify, FSQueueHook, JSwapFont, WindowList
        {        0xa02,      0x00010001 },
        {        0xa06,      0xffffffff }, // OneOne, MinusOne
        { LM_SANE_HALT,               0 },
        {        0xaa0,               0 },
        {        0xaa4,               0 },
        {        0xaa8,               0 },
        {        0xaac,               0 }, // DAStrings
        {        0xa1c,       MENU_LIST },
        {   LM_TOP_MAP,               0 },
        {        0xcb0,           0x100 },
        {        0xd50,               0 }, // MMUFlags, MenuCInfo
    };
    // A program that reads a variable not listed here gets an odd address.
    for (uint32_t i = 0xc0; i < LOW_MEMORY_END; i += 2)
        write16(i, 0x68f1);
    for (size_t i = 0; i < sizeof words / sizeof *words; i++)
        write16(words[i].address, (uint16_t)words[i].value);
    for (size_t i = 0; i < sizeof longs / sizeof *longs; i++)
        write32(longs[i].address, longs[i].value);
    memset(range(0x160, 10), 0, 10); // vertical retrace queue
    memset(range(0xd92, 10), 0, 10); // deferred task queue
    write8(0x12f, 3);                // a 68030
    write_string(VOLUME_BLOCK + 44, mac_string("FS"));
    write_string(LM_CUR_APP_NAME, mac_string("ToolServer"));

    const char *clock = environment("MPS_TIME");
    if (clock) {
        char *end;
        write32(LM_TIME, strtoul(clock, &end, 10));
        if (*end)
            fail("invalid Macintosh clock");
    }
}

static void make_system_folder(void)
{
    static const char *const names[] = {
        "Preferences",
        "Preferences\\MPW",
        "Desktop Folder",
        "Trash",
        "Temporary Items",
    };
    system_folder = make_temporary_folder();
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        make_folder(path_join(system_folder, names[i]));
    // Settings without the status window
    write_file(path_join(system_folder, "Preferences\\MPW\\ToolServer Prefs"), "\0\0\0\0\0\0\0\0", 9);
    write16(0x210, folder_id(system_folder)); // BootDrive
}

static uint16_t open_resources(const char *path)
{
    uint32_t stack = read32(SP), name = push_zeros(256);
    write_string(name, to_mac_string(mac_path(path)));
    push16(0);
    push32(name);
    call_trap(0xa997); // OpenResFile
    uint16_t file = pop16();
    write32(SP, stack);
    if (file == 0xffff)
        fail("cannot open %s", path);
    return file;
}

static void start(int count, char **arguments)
{
    make_system_folder();
    char *system = path_join(system_folder, "System");
    Buffer empty = empty_resource_fork(false);
    write_resource_fork(system, &empty);
    write_string(0xad8, mac_string("System"));
    write16(LM_SYS_MAP, open_resources(system));
    write32(LM_SYS_MAP_HANDLE, read32(LM_TOP_MAP));

    uint32_t parameters = new_handle(0, 128);
    write32(LM_APP_PARMS, parameters);
    write32(A5_WORLD + 16, read32(parameters));

    const char *folder = environment("MPW");
    if (!folder)
        fail("set MPW to the folder with Apple's tools");
    place_application();
    char *application = path_join(full_path(folder), application_name());
    uint16_t file = open_resources(application);
    write16(LM_CUR_APP_REF, file);
    mpw_folder = path_folder(application);
    set_current_folder(mpw_folder);
    preload_resources();

    uint32_t table = get_resource(TAG('C', 'O', 'D', 'E'), 0);
    if (!table)
        fail("%s is not an application", application);
    uint32_t code = read32(table), size = read32(code + 8), offset = read32(code + 12);
    write32(0x934, offset); // CurJTOffset
    memcpy(range(A5_WORLD + offset, size), range(code + 16, size), size);

    if (!is_tool_server()) {
        start_application(table);
    } else {
        const char *command = strrchr(arguments[0], ':');
        if (count > 3 && command && !strcmp(command, ":RemoveResources"))
            remove_resources(arguments[1], arguments[2], count - 3, arguments + 3);
        if (command && !strcmp(command, ":SaveAgain") && (count == 2 || count == 4))
            save_again(arguments[1], count == 4 ? arguments[2] : 0, count == 4 ? arguments[3] : 0);
        start_script(count, arguments);
    }
    run(A5_WORLD + offset + 2);
}

int main(void)
{
    int count;
    wchar_t **wide = CommandLineToArgvW(GetCommandLineW(), &count);
    char **arguments = allocate((size_t)count * sizeof *arguments);
    for (int i = 0; i < count; i++)
        arguments[i] = utf8(wide[i]);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    if (count == 5 && !strcmp(arguments[1], "--read-disk")) {
        copy_resource_fork(arguments[2], arguments[3], arguments[4]);
        return 0;
    }
    // The next three serve a build on a Macintosh emulator.
    if (count == 6 && !strcmp(arguments[1], "--write-disk")) {
        write_volume(arguments[2], arguments[3], arguments[4], strtoul(arguments[5], 0, 10) * 2048);
        return 0;
    }
    if (count == 5 && !strcmp(arguments[1], "--read-folder")) {
        copy_folder(arguments[2], arguments[3], arguments[4]);
        return 0;
    }
    if (count == 4 && !strcmp(arguments[1], "--compare"))
        return compare_resource_forks(arguments[2], arguments[3]);
    if (count < 2 && is_tool_server())
        fail("usage: mps tool [argument ...]");
    // MPW C writes wrong code without a message if the paths of its headers are
    // too long. The first failure came with a folder of 119 characters.
    const char *mpw = environment("MPW");
    if (mpw && strlen(mpw) > 104)
        fail("%s is too long. Set TEMP to a folder with a shorter path", mpw);

    mem = VirtualAlloc(0, MEMORY_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!mem)
        fail("not enough memory for the simulated Mac");
    set_low_memory();
    install_standard_traps();
    install_memory_traps();
    install_text_traps();
    install_file_traps();
    install_resource_traps();
    install_sane_trap();
    install_console_traps();
    start(count - 1, arguments + 1);
    finish(0);
}
