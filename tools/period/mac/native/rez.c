// Resource forks as Rez source, the form in which builds edit them.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#include "mac.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 256, MAP_HEADER = 28, TYPE_SIZE = 8, ENTRY_SIZE = 12 };

// ------------------------------------------------------------------ Reading

typedef struct {
    const char *start, *at, *end;
    char *error;
} Reader;

static bool problem(Reader *r, const char *message)
{
    int line = 1;
    for (const char *p = r->start; p < r->at; p++)
        if (*p == '\n' || (*p == '\r' && p[1] != '\n'))
            line++;
    if (!r->error)
        r->error = text("line %d: expected %s", line, message);
    return false;
}

static void skip_space(Reader *r)
{
    while (r->at < r->end) {
        if (memchr(" \t\r\n\v\f", *r->at, 6)) {
            r->at++;
        } else if (r->end - r->at > 1 && r->at[0] == '/' && r->at[1] == '/') {
            while (r->at < r->end && *r->at != '\n' && *r->at != '\r')
                r->at++;
        } else if (r->end - r->at > 1 && r->at[0] == '/' && r->at[1] == '*') {
            const char *close = strstr(r->at + 2, "*/");
            r->at = close ? close + 2 : r->end;
        } else {
            break;
        }
    }
}

static bool accept(Reader *r, const char *word)
{
    skip_space(r);
    size_t size = strlen(word);
    if ((size_t)(r->end - r->at) < size || memcmp(r->at, word, size))
        return false;
    r->at += size;
    return true;
}

static int hex_digit(int c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static bool read_quoted(Reader *r, char quote, MacString *out)
{
    static const char from[] = "btrvfn?", to[] = "\b\t\n\v\f\r\x7f"; // Rez swaps \r and \n
    *out = (MacString) { 0 };
    if (r->at == r->end || *r->at != quote)
        return false;
    for (r->at++; r->at < r->end && *r->at != quote; r->at++) {
        uint8_t c = (uint8_t)*r->at;
        if (c == '\\' && r->end - r->at > 1) {
            c = (uint8_t)*++r->at;
            const char *escape = strchr(from, c);
            if (escape) {
                c = (uint8_t)to[escape - from];
            } else if (c == '0' && r->end - r->at > 3 && r->at[1] == 'x' && hex_digit(r->at[2]) >= 0 && hex_digit(r->at[3]) >= 0) {
                c = (uint8_t)(hex_digit(r->at[2]) << 4 | hex_digit(r->at[3]));
                r->at += 3;
            }
        }
        if (out->size == 255)
            return false;
        out->data[out->size++] = c;
    }
    if (r->at == r->end)
        return false;
    r->at++;
    return true;
}

typedef struct {
    uint32_t type;
    uint16_t id;
    uint8_t flags;
    bool has_name;
    MacString name;
    Buffer data;
} Resource;

static bool read_flags(Reader *r, uint8_t *flags)
{
    static const char *const words[] = { "preload", "protected", "locked", "purgeable", "sysheap" };
    if (accept(r, "$")) {
        if (r->end - r->at < 2 || hex_digit(r->at[0]) < 0 || hex_digit(r->at[1]) < 0)
            return problem(r, "hexadecimal flags");
        *flags = (uint8_t)(hex_digit(r->at[0]) << 4 | hex_digit(r->at[1]));
        r->at += 2;
        return true;
    }
    do {
        int i = 0;
        while (i < 5 && !accept(r, words[i]))
            i++;
        if (i == 5)
            return problem(r, "preload, protected, locked, purgeable or sysheap");
        *flags |= 4 << i;
    } while (accept(r, ","));
    return true;
}

static bool read_data(Reader *r, Buffer *data)
{
    while (!accept(r, "}")) {
        if (!accept(r, "$\""))
            return problem(r, "quoted hexadecimal data or a closing brace");
        int upper = -1;
        for (; r->at < r->end && *r->at != '"'; r->at++) {
            if (*r->at == ' ' || *r->at == '\t')
                continue;
            int digit = hex_digit(*r->at);
            if (digit < 0)
                return problem(r, "a hexadecimal digit");
            if (upper < 0) {
                upper = digit;
            } else {
                uint8_t byte = (uint8_t)(upper << 4 | digit);
                append(data, &byte, 1);
                upper = -1;
            }
        }
        if (r->at == r->end || upper >= 0)
            return problem(r, "pairs of digits and a closing quote");
        r->at++;
    }
    return true;
}

static bool read_resource(Reader *r, Resource *out)
{
    MacString type;
    if (!accept(r, "data"))
        return problem(r, "data");
    skip_space(r);
    if (!read_quoted(r, '\'', &type) || type.size != 4)
        return problem(r, "a resource type");
    out->type = get32(type.data);
    if (!accept(r, "("))
        return problem(r, "an opening parenthesis");
    skip_space(r);
    char *end;
    long id = strtol(r->at, &end, 10);
    if (end == r->at || id < -32768 || id > 32767)
        return problem(r, "a resource ID");
    out->id = (uint16_t)id;
    r->at = end;
    if (accept(r, ",")) {
        skip_space(r);
        bool more = true;
        if (r->at < r->end && *r->at == '"') {
            if (!read_quoted(r, '"', &out->name))
                return problem(r, "a resource name");
            out->has_name = true;
            more = accept(r, ",");
        }
        if (more && !read_flags(r, &out->flags))
            return false;
    }
    if (!accept(r, ")"))
        return problem(r, "a closing parenthesis");
    if (!accept(r, "{"))
        return problem(r, "an opening brace");
    if (!read_data(r, &out->data))
        return false;
    return accept(r, ";") || problem(r, "a semicolon");
}

static void append16(Buffer *out, uint32_t value)
{
    uint8_t bytes[2];
    put16(bytes, (uint16_t)value);
    append(out, bytes, 2);
}

static void append32(Buffer *out, uint32_t value)
{
    uint8_t bytes[4];
    put32(bytes, value);
    append(out, bytes, 4);
}

bool read_rez(const Buffer *source, Buffer *fork, char **error)
{
    Buffer copy = { 0 };
    append(&copy, source->data, source->size);
    append(&copy, "", 1);
    Reader r = { (char *)copy.data, (char *)copy.data, (char *)copy.data + source->size, 0 };

    Resource *list = 0;
    size_t count = 0, room = 0;
    for (skip_space(&r); r.at < r.end; skip_space(&r)) {
        if (count == room) {
            room = room ? room * 2 : 64;
            list = realloc(list, room * sizeof *list);
            if (!list)
                fail("out of memory");
        }
        list[count] = (Resource) { 0 };
        if (!read_resource(&r, &list[count++])) {
            *error = r.error;
            return false;
        }
    }

    // Types keep the order in which they first appear.
    size_t *types = allocate((count + 1) * sizeof *types), type_count = 0;
    for (size_t i = 0; i < count; i++) {
        size_t t = 0;
        while (t < type_count && list[types[t]].type != list[i].type)
            t++;
        if (t == type_count)
            types[type_count++] = i;
    }

    Buffer type_list = { 0 }, entries = { 0 }, names = { 0 };
    resize(fork, FILE_HEADER);
    append16(&type_list, (uint32_t)type_count - 1);
    for (size_t t = 0; t < type_count; t++) {
        uint32_t type = list[types[t]].type, members = 0;
        uint32_t offset = 2 + TYPE_SIZE * (uint32_t)type_count + entries.size;
        for (size_t i = types[t]; i < count; i++) {
            Resource *each = &list[i];
            if (each->type != type)
                continue;
            members++;
            append16(&entries, each->id);
            append16(&entries, each->has_name ? names.size : 0xffff);
            append32(&entries, (uint32_t)each->flags << 24 | (fork->size - FILE_HEADER));
            append32(&entries, 0);
            if (each->has_name) {
                append(&names, &each->name.size, 1);
                append(&names, each->name.data, each->name.size);
            }
            append32(fork, each->data.size);
            append(fork, each->data.data, each->data.size);
            resize(fork, (fork->size + 3) & ~3u);
            free(each->data.data);
        }
        append32(&type_list, type);
        append16(&type_list, members - 1);
        append16(&type_list, offset);
    }

    uint32_t map = fork->size;
    resize(fork, map + MAP_HEADER);
    append(fork, type_list.data, type_list.size);
    append(fork, entries.data, entries.size);
    put16(fork->data + map + 24, MAP_HEADER);
    put16(fork->data + map + 26, (uint16_t)(fork->size - map));
    append(fork, names.data, names.size);
    put32(fork->data, FILE_HEADER);
    put32(fork->data + 4, map);
    put32(fork->data + 8, map - FILE_HEADER);
    put32(fork->data + 12, fork->size - map);

    free(list);
    free(copy.data);
    free(type_list.data);
    free(entries.data);
    free(names.data);
    return true;
}

// ------------------------------------------------------------------ Writing

static void write_quoted(Buffer *out, const uint8_t *data, uint32_t size, char quote)
{
    static const char from[] = "\b\t\n\v\f\r\\\x7f", to[] = "btrvfn\\?";
    append(out, &quote, 1);
    for (uint32_t i = 0; i < size; i++) {
        uint8_t c = data[i];
        const char *escape = c ? strchr(from, c) : 0;
        if (escape)
            append_text(out, "\\%c", to[escape - from]);
        else if (c == quote)
            append_text(out, "\\%c", quote);
        else if (c < 32 || c >= 128)
            append_text(out, "\\0x%02X", c);
        else
            append(out, &c, 1);
    }
    append(out, &quote, 1);
}

// Sixteen bytes to a line, with a comment that shows them as text. The
// comment must not hold a star and a slash that would end it.
static void write_line(Buffer *out, const uint8_t *data, uint32_t size)
{
    static const char digits[] = "0123456789ABCDEF";
    char line[96];
    int n = 0;
    line[n++] = '\t';
    line[n++] = '$';
    line[n++] = '"';
    for (uint32_t i = 0; i < size; i++) {
        if (i && !(i & 1))
            line[n++] = ' ';
        line[n++] = digits[data[i] >> 4];
        line[n++] = digits[data[i] & 15];
    }
    line[n++] = '"';
    while (n < 55)
        line[n++] = ' ';
    memcpy(line + n, "/* ", 3);
    n += 3;
    bool after_star = false;
    for (uint32_t i = 0; i < size; i++) {
        uint8_t c = data[i];
        line[n++] = c < 32 || c >= 127 || (c == '/' && after_star) ? '.' : (char)c;
        if (c >= 32)
            after_star = c == '*';
    }
    memcpy(line + n, " */\n", 4);
    append(out, line, (uint32_t)n + 4);
}

void write_rez(const Buffer *fork, Buffer *out)
{
    const uint8_t *data = fork->data + get32(fork->data), *map = fork->data + get32(fork->data + 4);
    const uint8_t *types = map + get16(map + 24), *names = map + get16(map + 26);
    uint16_t type_count = get16(types) + 1;
    for (const uint8_t *type = types + 2; type_count--; type += TYPE_SIZE) {
        const uint8_t *entry = types + get16(type + 6);
        for (uint32_t left = get16(type + 4) + 1u; left--; entry += ENTRY_SIZE) {
            uint16_t name = get16(entry + 2);
            uint8_t flags = entry[4];
            append_text(out, "data ");
            write_quoted(out, type, 4, '\'');
            append_text(out, " (%d", (int16_t)get16(entry));
            if (name != 0xffff) {
                append_text(out, ", ");
                write_quoted(out, names + name + 1, names[name], '"');
            }
            if (flags & 0x83)
                append_text(out, ", $%02X", flags);
            else
                append_text(out, "%s%s%s%s%s", flags & 0x40 ? ", sysheap" : "", flags & 0x20 ? ", purgeable" : "", flags & 0x10 ? ", locked" : "", flags & 8 ? ", protected" : "",
                    flags & 4 ? ", preload" : "");
            append_text(out, ") {\n");
            const uint8_t *item = data + (get32(entry + 4) & 0xffffff);
            uint32_t size = get32(item);
            for (uint32_t i = 0; i < size; i += 16)
                write_line(out, item + 4 + i, size - i < 16 ? size - i : 16);
            append_text(out, "};\n\n");
        }
    }
}
