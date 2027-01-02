// Start diskette 1.0 for the first time and type the owner's name.
//
// The rebuilt game runs from its normal entry point. It opens its own dialog,
// checks each key and saves the registration. These routines stand in for the
// parts of System 6 it calls on the way, with the memory each one uses.
// Nothing is drawn. The program stops when the dialog has closed.
#include "mac.h"

#include <stdio.h>
#include <string.h>

enum { BUTTON = 4, RADIO_BUTTON = 6, STATIC_TEXT = 8, EDIT_TEXT = 16, PICTURE = 64 };
enum { DIALOG_KIND = 2, DIALOG_SIZE = 170, PORT_SIZE = 108, ITEM_LIMIT = 64 };
enum { SCREEN_WIDTH = 512, SCREEN_HEIGHT = 342 };

// Dialog and text editor fields
enum { DIALOG_ITEMS = 156, DIALOG_EDITOR = 160, DIALOG_FOCUS = 164, EDITOR_TEXT = 62 };

static uint32_t dialog, editor;
static bool hidden[ITEM_LIMIT], confirmed;

static uint32_t zero_handle(uint32_t size)
{
    return new_handle(0, size);
}
static uint32_t new_region(void)
{
    return zero_handle(10);
}
static uint32_t copy_of(uint32_t address, uint32_t size)
{
    return new_handle(range(address, size), size);
}
static uint32_t next_item(uint32_t item)
{
    return (item + 15 + read8(item + 13)) & ~1u;
}
static uint32_t edited_text(void)
{
    return read32(read32(editor) + EDITOR_TEXT);
}

static uint32_t resource(uint32_t type, uint16_t id)
{
    uint32_t handle = get_resource(type, id);
    if (!handle)
        fail("missing resource %u", id);
    return handle;
}

// A name that starts with a period is a device driver, on no volume. The
// game looks for one while it starts and continues without it.
static int open_volume_file(uint32_t block)
{
    MacString name = read_string(read32(block + 18));
    return name.size && name.data[0] == '.' ? FILE_NOT_FOUND : open_data_fork(block);
}

static void open_file_trap(void)
{
    parameter_call(open_volume_file);
}

static void start_drawing(void)
{
    enum { SCREEN_BOUNDS = 116 }; // below the current port
    uint32_t globals = pop32();
    write32(read32(A5), globals);
    write32(globals, SCREEN_PORT);
    write16(globals - SCREEN_BOUNDS + 4, SCREEN_HEIGHT);
    write16(globals - SCREEN_BOUNDS + 6, SCREEN_WIDTH);
}

// The Window Manager's port cannot move. Its two regions, the desktop's shape
// and the space for drawing windows make four handles.
static void start_windows(void)
{
    fixed_block(PORT_SIZE);
    new_region();
    new_region();
    write32(LM_GRAY_RGN, new_region());
    new_region();
}

static void start_menus(void)
{
    zero_handle(102);
}
static void start_text(void)
{
    zero_handle(0);
}
static void new_region_trap(void)
{
    result32(new_region());
}
static void dispose_region(void)
{
    dispose_handle(pop32());
}
static void drop10(void)
{
    drop(10);
}
static void drop12(void)
{
    drop(12);
}

static void exclusive_or(void)
{ // the game encodes the name with it
    uint32_t mask = pop32();
    result32(mask ^ pop32());
}

static void region_is_empty(void)
{ // yes, because the dialog is on the screen
    drop(4);
    result16(0x100);
}

static void put_away_scrap(void)
{
    dispose_handle(scrap);
    write32(D0, 0);
}

// Prepare one item and return its handle.
static uint32_t prepare_item(uint32_t item, uint16_t number, bool *any_button)
{
    uint8_t kind = read8(item + 12) & 0x7f, size = read8(item + 13);
    uint32_t content = item + 14, handle;
    if (kind >= BUTTON && kind <= RADIO_BUTTON) {
        enum { CONTROL = 40 };
        handle = zero_handle(CONTROL + size);
        memcpy(range(read32(handle) + CONTROL, size), range(content, size), size);
        if (!*any_button)
            zero_handle(0); // the procedure that draws every button
        *any_button = true;
        return handle;
    }
    if (kind == STATIC_TEXT || kind == EDIT_TEXT) {
        handle = copy_of(content, size);
        if (kind == EDIT_TEXT && !edited_text()) {
            write32(read32(editor) + EDITOR_TEXT, handle);
            write16(dialog + DIALOG_FOCUS, number);
        }
        return handle;
    }
    if (kind == PICTURE)
        return resource(TAG('P', 'I', 'C', 'T'), read16(content));
    fail("unsupported dialog item %u", kind);
}

// Build the dialog's window, its text editor and one handle for each item.
static void open_dialog(void)
{
    // Visible and clipping regions belong to the port. The others describe
    // the frame, the contents and the part to redraw.
    static const uint8_t regions[] = { 24, 28, 114, 118, 122 };
    drop(8);
    uint32_t template = resource(TAG('D', 'L', 'O', 'G'), pop16());
    uint32_t items = resource(TAG('D', 'I', 'T', 'L'), read16(read32(template) + 18));
    items = copy_of(read32(items), block_size(read32(items)));

    write32(D0, DIALOG_SIZE);
    call_trap(0xa11e); // NewPtr
    dialog = read32(A0);
    uint32_t bounds = read32(template);
    write16(dialog + 20, read16(bounds + 4) - read16(bounds));
    write16(dialog + 22, read16(bounds + 6) - read16(bounds + 2));
    write16(dialog + 108, DIALOG_KIND);
    write32(dialog + 134, copy_of(bounds + 20, 1)); // title
    for (int i = 0; i < 5; i++)
        write32(dialog + regions[i], new_region());
    write32(dialog + DIALOG_ITEMS, items);

    editor = zero_handle(104);
    write32(dialog + DIALOG_EDITOR, editor);
    uint32_t text = zero_handle(0);
    zero_handle(28);      // line starts and styles
    dispose_handle(text); // the items supply the text

    uint32_t list = read32(items), item = list + 2;
    uint16_t count = read16(list) + 1;
    bool any_button = false;
    if (count >= ITEM_LIMIT)
        fail("too many dialog items");
    for (uint16_t i = 0; i < count; i++, item = next_item(item))
        if (read8(item + 12) & 0x7f)
            write32(item, prepare_item(item, i, &any_button)); // else the game draws it
    if (!edited_text())
        fail("missing edit field");
    result32(dialog);
}

// The item's position in the dialog's list, or 0 beyond its end
static uint32_t find_item(uint32_t window, uint16_t number)
{
    uint32_t list = read32(read32(window + DIALOG_ITEMS)), item = list + 2;
    if (!number || number > read16(list) + 1)
        return 0;
    while (--number)
        item = next_item(item);
    return item;
}

static void get_item(void)
{
    uint32_t bounds = pop32(), handle = pop32(), kind = pop32();
    uint16_t number = pop16();
    uint32_t item = find_item(pop32(), number);
    if (!item)
        return;
    write16(kind, read8(item + 12));
    write32(handle, read32(item));
    write64(bounds, read64(item + 4));
}

static void set_item(void)
{
    uint32_t bounds = pop32(), handle = pop32();
    uint16_t kind = pop16(), number = pop16();
    uint32_t item = find_item(pop32(), number);
    if (!item)
        return;
    write32(item, handle);
    write64(item + 4, read64(bounds));
    write8(item + 12, (uint8_t)kind);
}

static void get_item_text(void)
{
    uint32_t string = pop32(), text = read32(pop32());
    uint32_t size = block_size(text);
    if (size > 255)
        size = 255;
    write8(string, (uint8_t)size);
    memmove(range(string + 1, size), range(text, size), size);
}

static void set_item_text(void)
{
    MacString string = read_string(pop32());
    set_handle(pop32(), string.data, string.size);
}

static void hide_item(void)
{
    uint16_t item = pop16();
    drop(4);
    if (item < ITEM_LIMIT)
        hidden[item] = true;
}

// The game checks that a name fits its field. The original name did, so a
// narrow font gives the same answer without the Mac's own.
static void text_width(void)
{
    enum { WIDTH = 6 };
    uint32_t string = pop32();
    result16(WIDTH * read8(string));
}

static void edit_text(void)
{
    drop(4);
    result32(edited_text());
}

static void type_character(void)
{
    static const uint8_t positions[] = { 32, 34, 60 }; // selection and length
    drop(4);
    uint16_t character = pop16();
    uint32_t handle = edited_text();
    Buffer text = { 0 };
    append(&text, range(read32(handle), block_size(read32(handle))), block_size(read32(handle)));
    append(&text, &(uint8_t) { (uint8_t)character }, 1);
    set_handle(handle, text.data, text.size);
    for (int i = 0; i < 3; i++)
        write16(read32(editor) + positions[i], (uint16_t)text.size);
}

// Send each key to the game's own filter, then click its first button that is
// still visible. The name comes from the private build inputs.
static void run_dialog(void)
{
    enum { KEY_DOWN = 3 };
    uint32_t result = pop32(), filter = pop32();
    const char *folder = environment("MAC_FILES");
    Buffer keys = { 0 };
    if (!folder || !read_file(text("%s\\keys", folder), &keys))
        fail("missing owner name");
    if (keys.size && keys.data[keys.size - 1] == '\n')
        keys.size--;
    if (!keys.size || keys.size > 31)
        fail("invalid owner name");

    uint32_t stack = read32(SP), event = push_zeros(16);
    for (uint32_t i = 0; i < keys.size; i++) {
        write16(event, KEY_DOWN);
        write32(event + 2, keys.data[i]);
        push8(0);
        push32(dialog);
        push32(event);
        push32(result);
        run(filter);
        if (!pop8())
            fail("the game did not accept a key");
    }
    write32(SP, stack);
    uint32_t entered = read32(edited_text());
    if (block_size(entered) != keys.size || memcmp(range(entered, keys.size), keys.data, keys.size))
        fail("the name was not entered");

    uint32_t list = read32(read32(dialog + DIALOG_ITEMS)), item = list + 2;
    for (uint16_t i = 1; i <= read16(list) + 1; i++, item = next_item(item))
        if (read8(item + 12) == BUTTON && !hidden[i]) {
            write16(result, i);
            confirmed = true;
            return;
        }
    fail("no visible button");
}

// The game prepares its next alert once the registration is complete.
static void finish_registration(void)
{
    if (!confirmed || resource_error())
        fail("the registration was not saved");
    push16(read16(LM_CUR_APP_REF));
    call_trap(0xa99a); // CloseResFile
    printf("Registered the application\n");
    finish(0);
}

// Launching releases the jump table once it has been copied.
void start_application(uint32_t jump_table)
{
    static const TrapEntry entries[] = {
        { 0xa000,      open_file_trap },
        { 0xa827,           hide_item },
        { 0xa859,        exclusive_or },
        { 0xa86e,       start_drawing },
        { 0xa88c,          text_width },
        { 0xa8d8,     new_region_trap },
        { 0xa8d9,      dispose_region },
        { 0xa8df,               drop8 }, // RectRgn
        { 0xa8e2,     region_is_empty },
        { 0xa8e6,              drop12 }, // DiffRgn
        { 0xa912,       start_windows },
        { 0xa915,               drop4 }, // ShowWindow
        { 0xa91b,              drop10 }, // MoveWindow
        { 0xa91f,               drop4 }, // SelectWindow
        { 0xa930,         start_menus },
        { 0xa97b,               drop4 }, // InitDialogs
        { 0xa97c,         open_dialog },
        { 0xa983,               drop4 }, // DisposDialog, after the registration is saved
        { 0xa97e,              drop10 },
        { 0xa981,               drop4 }, // SelIText, DrawDialog
        { 0xa98d,            get_item },
        { 0xa98e,            set_item },
        { 0xa98f,       set_item_text },
        { 0xa990,       get_item_text },
        { 0xa989, finish_registration },
        { 0xa991,          run_dialog },
        { 0xa9cb,           edit_text },
        { 0xa9cc,          start_text },
        { 0xa9dc,      type_character },
        { 0xa9fa,      put_away_scrap },
    };
    push32(jump_table);
    call_trap(0xa9a3); // ReleaseResource
    write_string(LM_CUR_APP_NAME, to_mac_string(application_name()));
    write32(read32(read32(LM_APP_PARMS)), 0); // no documents to open
    install_traps(entries, sizeof entries / sizeof *entries);
}
