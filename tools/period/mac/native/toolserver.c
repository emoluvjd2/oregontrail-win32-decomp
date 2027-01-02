// Run one MPW tool through Apple's ToolServer. It is a program without
// windows that opens a script, so these routines choose the script for it and
// pass on what the tool prints.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <stdio.h>
#include <string.h>

// The script changes to the current folder and starts the tool.
void start_script(int count, char **arguments)
{
    Buffer script = { 0 };
    MacString folder = to_mac_string(mac_path(full_path(".")));
    append_text(&script, "Directory ");
    append_quoted(&script, folder.data, folder.size);
    append_text(&script, "\rSet Exit 0\r");
    for (int i = 0; i < count; i++) {
        Buffer word = { 0 };
        if (!to_mac(arguments[i], strlen(arguments[i]), &word))
            fail("not Macintosh text: %s", arguments[i]);
        append_quoted(&script, word.data, word.size);
        append_text(&script, " ");
    }
    char *path = path_join(system_folder, "Script");
    write_file(path, script.data, script.size);
    set_finder_info(path, (const uint8_t *)"TEXTMPS \0\0\0\0\0\0\0");
}

// ToolServer sees one menu key, chooses its command to run a script and asks
// for the file. A second key ends the program.
static void next_event(void)
{
    enum { HIGH_LEVEL = 0x400, KEY_DOWN = 3, COMMAND = 0x100 };
    uint32_t event = pop32();
    uint16_t mask = pop16();
    bool key = mask & HIGH_LEVEL; // only the main loop asks for these
    memset(range(event, 16), 0, 16);
    if (key) {
        write16(event, KEY_DOWN);
        write16(event + 14, COMMAND);
    }
    result16(key ? 0xffff : 0);
}

static void wait_event(void)
{
    drop(8);
    next_event();
}

static void menu_key(void)
{
    enum { FILE_EXECUTE = 0x810002 };
    static bool started;
    if (started)
        finish(0);
    started = true;
    drop(2);
    result32(FILE_EXECUTE);
}

static void choose_file(void)
{
    uint16_t selector = pop16();
    uint32_t stack = read32(SP), reply, arguments;
    switch (selector) {
    case 2:
        reply = read32(stack);
        arguments = 26;
        break; // SFGetFile
    case 4:
        reply = read32(stack + 6);
        arguments = 32;
        break; // SFPGetFile
    case 6:
        reply = read32(stack);
        arguments = 10;
        break; // StandardGetFile
    case 8:
        reply = read32(stack + 26);
        arguments = 34;
        break; // CustomGetFile
    default:
        fail("unsupported file dialog %u", selector);
    }
    drop(arguments);
    bool by_record = selector >= 6;
    write16(reply, 0xffff);
    write32(reply + 2, TAG('T', 'E', 'X', 'T'));
    if (by_record) {
        write16(reply + 6, DISK);
        write32(reply + 8, folder_id(system_folder));
        write_string(reply + 12, mac_string("Script"));
        memset(range(reply + 76, 6), 0, 6);
    } else {
        write16(reply + 6, folder_id(system_folder));
        write16(reply + 8, 0);
        write_string(reply + 10, mac_string("Script"));
    }
}

// ToolServer prepares a status window that it never shows.
static void new_dialog(void)
{
    enum { DIALOG_SIZE = 170, DIALOG_KIND = 2 };
    drop(8);
    uint16_t id = pop16();
    uint32_t template = get_resource(TAG('D', 'L', 'O', 'G'), id);
    uint32_t items = template ? get_resource(TAG('D', 'I', 'T', 'L'), read16(read32(template) + 18)) : 0;
    result32(0);
    if (!items)
        return;
    write32(D0, DIALOG_SIZE);
    call_trap(0xa31e); // NewPtrClear
    uint32_t dialog = read32(A0);
    write64(dialog + 16, read64(read32(template)));
    write16(dialog + 108, DIALOG_KIND);
    uint32_t size = block_size(read32(items));
    write32(dialog + 156, new_handle(range(read32(items), size), size));
    result32(dialog);
}

// ------------------------------------------------------------------- Console

static bool replace_routine(uint8_t *code, uint32_t size, const char *name, uint16_t trap)
{
    // A routine starts with LINK and its name follows its RTS.
    uint32_t length = (uint32_t)strlen(name);
    for (uint32_t i = 0; i + length + 3 <= size; i++) {
        if (code[i] != 0x4e || code[i + 1] != 0x75 || code[i + 2] != (0x80 | length) || memcmp(code + i + 3, name, length))
            continue;
        while (i-- > 0)
            if (code[i] == 'N' && code[i + 1] == 'V') {
                put16(code + i, trap);
                return true;
            }
    }
    return false;
}

// ToolServer ignores the console, so replace its routines with ours.
enum { WRITE_CONSOLE = 0xaffd, READ_CONSOLE = 0xaffe };

void patch_console(uint8_t *code, uint32_t size)
{
    replace_routine(code, size, "DevWrite", WRITE_CONSOLE);
    replace_routine(code, size, "DevRead", READ_CONSOLE);
}

// Fields of MPW's record for an open file
enum { FILE_ERROR = 2, FILE_COOKIE = 8, FILE_COUNT = 12, FILE_BUFFER = 16 };

static void read_console(void)
{ // nothing to read
    write32(D0, 0);
    write16(read32(read32(SP)) + FILE_ERROR, 0);
}

static void write_console(void)
{
    uint32_t file = read32(read32(SP)), size = read32(file + FILE_COUNT);
    uint32_t stream = read32(read32(read32(file + FILE_COOKIE)));
    write32(D0, 0);
    if (stream != 1 && stream != 2) {
        write16(file + FILE_ERROR, (uint16_t)(stream ? FILE_NOT_FOUND : WRITE_PERMISSION));
        return;
    }
    fputs(from_mac(range(read32(file + FILE_BUFFER), size), size), stream == 1 ? stdout : stderr);
    write32(file + FILE_COUNT, 0);
    write16(file + FILE_ERROR, 0);
}

void install_console_traps(void)
{
    static const TrapEntry entries[] = {
        {                 0xa860,    wait_event },
        {                 0xa93e,      menu_key },
        {                 0xa970,    next_event },
        {                 0xa97c,    new_dialog },
        {                 0xa9ea,   choose_file },
        { WRITE_CONSOLE & ~0x400, write_console },
        {  READ_CONSOLE & ~0x400,  read_console },
    };
    install_traps(entries, sizeof entries / sizeof *entries);
}
