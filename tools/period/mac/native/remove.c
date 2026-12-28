// Remove resources from a finished application, as a resource editor does.
// The Resource Manager opens the document, forgets each resource and writes
// the fork again on closing.
#include "mac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(const char *action, const char *name) {
    int16_t error = resource_error();
    if (error) fail("%s %s: Resource Manager error %d", action, name, error);
}

void remove_resources(const char *file, const char *type, int count, char **ids) {
    if (strlen(type) != 4) fail("expected a resource type of four characters");
    open_other_files();
    uint32_t path = push_zeros(256);
    write_string(path, to_mac_string(file));
    push16(0);
    push32(path);
    push16(folder_id(full_path(".")));
    push16(3); // read and write
    call_trap(0xa9c4); // OpenRFPerm
    uint16_t reference = pop16();
    check("open", file);
    for (int i = 0; i < count; i++) {
        char *end;
        long id = strtol(ids[i], &end, 10);
        if (*end || id < -32768 || id > 32767) fail("expected a resource ID, not %s", ids[i]);
        uint32_t handle = get_resource(get32((const uint8_t *)type), (uint16_t)id);
        if (!handle) fail("no %s %s", type, ids[i]);
        push32(handle);
        call_trap(0xa9ad); // RmveResource
        check("remove", ids[i]);
    }
    push16(reference);
    call_trap(0xa99a); // CloseResFile
    check("close", file);
    printf("Removed %s", type);
    for (int i = 0; i < count; i++) printf(" %s", ids[i]);
    printf("\n");
    finish(0);
}
