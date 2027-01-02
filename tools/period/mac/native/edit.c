// Make the last change to a finished application, as a resource editor does.
// The Resource Manager opens the file, changes it and writes the fork again.
#include "mac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(const char *action, const char *name)
{
    int16_t error = resource_error();
    if (error)
        fail("%s %s: Resource Manager error %d", action, name, error);
}

static uint16_t open_application(const char *file)
{
    open_other_files();
    uint32_t path = push_zeros(256);
    write_string(path, to_mac_string(file));
    push16(0);
    push32(path);
    push16(folder_id(full_path(".")));
    push16(3);         // read and write
    call_trap(0xa9c4); // OpenRFPerm
    uint16_t reference = pop16();
    check("open", file);
    return reference;
}

static void close_application(uint16_t reference, const char *file)
{
    push16(reference);
    call_trap(0xa99a); // CloseResFile
    check("close", file);
}

static uint32_t find_resource(const char *type, const char *number)
{
    char *end;
    long id = strtol(number, &end, 10);
    if (strlen(type) != 4)
        fail("expected a resource type of four characters");
    if (*end || id < -32768 || id > 32767)
        fail("expected a resource ID, not %s", number);
    uint32_t handle = get_resource(get32((const uint8_t *)type), (uint16_t)id);
    if (!handle)
        fail("no %s %s", type, number);
    return handle;
}

void remove_resources(const char *file, const char *type, int count, char **ids)
{
    uint16_t reference = open_application(file);
    for (int i = 0; i < count; i++) {
        push32(find_resource(type, ids[i]));
        call_trap(0xa9ad); // RmveResource
        check("remove", ids[i]);
    }
    close_application(reference, file);
    printf("Removed %s", type);
    for (int i = 0; i < count; i++)
        printf(" %s", ids[i]);
    printf("\n");
    finish(0);
}

static bool release_type(uint32_t map, uint32_t type_entry, uint32_t entry, void *context)
{
    (void)map, (void)context;
    const char *types = setting("released types");
    uint32_t handle = read32(entry + 8);
    for (; handle && types && strlen(types) >= 4; types += strcspn(types, " "), types += strspn(types, " "))
        if (get32((const uint8_t *)types) == read32(type_entry)) {
            push32(handle);
            call_trap(0xa9a3); // ReleaseResource
            break;
        }
    return false;
}

// Open the application the usual way, which loads the resources marked for
// it, then save it with the contents unchanged. The addresses of the loaded
// resources go into the file. The type and ID name one more to load.
void save_again(const char *file, const char *type, const char *id)
{
    enum { MAP_CHANGED = 0x20 };
    uint16_t reference = open_application(file);
    start_editor_slots();
    preload_resources();
    if (type)
        find_resource(type, id);
    each_resource(read32(read32(LM_TOP_MAP)), release_type, 0);
    push16(reference);
    push16(MAP_CHANGED);
    call_trap(0xa9f7); // SetResFileAttrs
    check("change", file);
    close_application(reference, file);
    printf("Saved %s\n", file);
    finish(0);
}
