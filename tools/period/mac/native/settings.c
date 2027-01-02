// Describe the Mac that saves the application. Each setting is a property
// of a machine, its open files or its disk cache. The one exception is the
// list of free slots for diskette 1.2 and the demo, copied from the originals.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

// Every name in use, so that a misspelling stops the build
static const char *const names[] = {
    "system zone",
    "system heap",
    "startup handles",
    "startup packages",
    "hold from resource",
    "hold until resource",
    "reused file",
    "reused offset",
    "open files",
    "application end",
    "application memory",
    "folder number",
    "editor map",
    "free slots",
    "released types",
    "dialog slots",
};
enum { COUNT = sizeof names / sizeof *names };
static char *values[COUNT];

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    char *end = s + strlen(s);
    while (end > s && strchr(" \t\r", end[-1]))
        *--end = 0;
    return s;
}

static int name_index(const char *name)
{
    for (int i = 0; i < COUNT; i++)
        if (!strcmp(names[i], name))
            return i;
    return -1;
}

static void read_settings(const char *path)
{
    Buffer file = { 0 };
    if (!read_file(path, &file))
        fail("cannot read %s", path);
    append(&file, "", 1);
    int number = 0;
    for (char *line = (char *)file.data, *next; line; line = next) {
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        number++;
        line[strcspn(line, "#")] = 0;
        if (!*trim(line))
            continue;
        char *value = strchr(line, '=');
        if (value)
            *value++ = 0;
        int i = value ? name_index(trim(line)) : -1;
        if (i < 0 || !*trim(value))
            fail("%s line %d: unknown setting", path, number);
        // A long list can continue on another line with the same name.
        value = trim(value);
        values[i] = values[i] ? text("%s %s", values[i], value) : value;
    }
}

const char *setting(const char *name)
{
    static bool ready;
    if (!ready) {
        ready = true;
        const char *path = environment("MAC_STATE");
        if (path)
            read_settings(path);
    }
    int i = name_index(name);
    if (i < 0)
        fail("unknown setting %s", name);
    return values[i];
}

uint32_t number_setting(const char *name, uint32_t standard)
{
    const char *value = setting(name);
    if (!value)
        return standard;
    char *end;
    unsigned long number = strtoul(value, &end, 0);
    if (*end)
        fail("setting %s needs a number, not %s", name, value);
    return number;
}

const char *application_name(void)
{
    const char *name = environment("MPS_APP");
    return name ? name : "ToolServer";
}

bool is_tool_server(void)
{
    return !strcmp(application_name(), "ToolServer");
}
