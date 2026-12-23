/* Move MPW inputs onto a freshly formatted HFS volume. Only the Mac creates
   the application. Read both forks back from the volume after shutdown. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "hfs.h"

static const char *application = ":Oregon Trail";
static const char *creator = "ORGN";

enum operation { Install, Verify };
enum fork_kind { Data, Resource };

/* The assembler, linker and librarian have both forks. Install the
   data fork first in that case. Reopen each fork to check the transfer. */
static int transfer_fork(hfsvol *volume, enum operation op, const char *source,
                         const char *name, const char *type, enum fork_kind fork,
                         unsigned long other_size)
{
    unsigned char buffer[8192], copy[8192];
    struct stat st;
    hfsdirent entry;
    hfsfile *file = NULL;
    FILE *input = fopen(source, "rb");
    int result = -1;

    if (!input || fstat(fileno(input), &st) || !S_ISREG(st.st_mode) ||
        st.st_size <= 0)
        goto done;

    if (op == Install && !(fork == Resource && other_size)) {
        file = hfs_create(volume, name, type, "MPS ");
    } else {
        /* During installation the resource fork is still empty. */
        unsigned long size = op == Install ? 0 : (unsigned long)st.st_size;
        file = hfs_open(volume, name);
        if (!file || hfs_fstat(file, &entry) ||
            strcmp(entry.u.file.type, type) || strcmp(entry.u.file.creator, "MPS ") ||
            entry.u.file.dsize != (fork == Data ? size : other_size) ||
            entry.u.file.rsize != (fork == Resource ? size : other_size))
            goto done;
    }
    if (!file || hfs_setfork(file, fork))
        goto done;

    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0) {
        if (op == Install) {
            if (hfs_write(file, buffer, count) != count)
                goto done;
        } else if (hfs_read(file, copy, count) != count || memcmp(buffer, copy, count)) {
            goto done;
        }
    }
    if (!ferror(input))
        result = 0;

done:
    if (input && fclose(input))
        result = -1;
    if (file && hfs_close(file))
        result = -1;
    if (result)
        fprintf(stderr, "Could not %s %s as %s\n",
                op == Install ? "install" : "verify", source, name);
    return result;
}

static int transfer(hfsvol *volume, enum operation op, const char *source,
                    const char *name, const char *type, enum fork_kind fork)
{
    return transfer_fork(volume, op, source, name, type, fork, 0);
}

static int tool(const char *image, const char *name, const char *resource, const char *data)
{
    struct stat ds, rs;
    if (stat(resource, &rs) || (data && stat(data, &ds)))
        return -1;
    for (enum operation op = Install; op <= Verify; ++op) {
        int mode = op == Install ? HFS_MODE_RDWR : HFS_MODE_RDONLY;
        hfsvol *volume = hfs_mount(image, 0, mode);
        if (!volume)
            return -1;
        int result = (data && transfer_fork(volume, op, data, name, "MPST", Data, rs.st_size)) ||
                     transfer_fork(volume, op, resource, name, "MPST", Resource, data ? ds.st_size : 0);
        if (hfs_umount(volume) || result)
            return -1;
    }
    return 0;
}

static int project(hfsvol *volume, enum operation op, int version, int count, char **names)
{
    hfsdirent entry;
    if (!hfs_stat(volume, application, &entry) || errno != ENOENT) {
        fprintf(stderr, "Expected a fresh volume without %s\n", application);
        return -1;
    }

    if (transfer(volume, op, "shell.rsrc", ":MPW:MPW Shell", "APPL", Resource) ||
        transfer(volume, op, "Rez.rsrc", ":MPW:Rez", "MPST", Resource) ||
        (version && transfer(volume, op, "SetVersion.rsrc", ":MPW:SetVersion", "MPST", Resource)) ||
        transfer(volume, op, "Startup", ":MPW:Startup", "TEXT", Data))
        return -1;

    /* Preserve the caller's order. List is the MacApp control in a data
       fork. Rez reads the two color collections from resource forks. */
    for (int i = 0; i < count; ++i) {
        char destination[sizeof(":MPW:Source:") + HFS_MAX_FLEN];
        const char *name = names[i];
        if (!*name || strlen(name) > HFS_MAX_FLEN || strpbrk(name, "/:\\") ||
            !strcmp(name, ".") || !strcmp(name, "..")) {
            fprintf(stderr, "Invalid HFS source name: %s\n", name);
            return -1;
        }
        snprintf(destination, sizeof(destination), ":MPW:Source:%s", name);
        int artwork = !strcmp(name, "Graphics") || !strcmp(name, "Titles") || !strcmp(name, "Sound5");
        const char *type = artwork ? "rsrc" : !strcmp(name, "List") ? "    " : "TEXT";
        if (transfer(volume, op, name, destination, type, artwork ? Resource : Data))
            return -1;
    }
    return 0;
}

static int prepare(const char *image, int count, char **names)
{
    struct stat st;
    int version = lstat("SetVersion.rsrc", &st) == 0;
    if (!version && errno != ENOENT) {
        perror("Checking SetVersion.rsrc");
        return -1;
    }
    for (enum operation op = Install; op <= Verify; ++op) {
        int mode = op == Install ? HFS_MODE_RDWR : HFS_MODE_RDONLY;
        hfsvol *volume = hfs_mount(image, 0, mode);
        if (!volume)
            return -1;
        int result = project(volume, op, version, count, names);
        if (hfs_umount(volume) || result)
            return -1;
    }
    return 0;
}

/* Create new host files exclusively. If either transfer fails, remove only
   the files opened by this invocation, never a previous build. */
static int extract(hfsvol *volume, const char *resource, const char *data)
{
    hfsdirent entry;
    hfsfile *file = hfs_open(volume, application);
    int output = -1, empty = -1, result = -1;
    if (!file || hfs_fstat(file, &entry) ||
        entry.parid != hfs_getcwd(volume) || strcmp(entry.name, application + 1) ||
        strcmp(entry.u.file.type, "APPL") || strcmp(entry.u.file.creator, creator) ||
        entry.u.file.dsize || !entry.u.file.rsize || hfs_setfork(file, Resource)) {
        fprintf(stderr, "Missing or invalid Oregon Trail application on the SE disk.\n");
        goto done;
    }

    output = open(resource, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (output < 0)
        goto done;
    empty = open(data, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (empty < 0)
        goto done;

    unsigned char buffer[8192];
    unsigned long remaining = entry.u.file.rsize;
    while (remaining) {
        size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        if (hfs_read(file, buffer, count) != count ||
            write(output, buffer, count) != (ssize_t)count)
            goto done;
        remaining -= count;
    }
    result = 0;

done:
    if (file && hfs_close(file))
        result = -1;
    if (output >= 0 && close(output))
        result = -1;
    if (empty >= 0 && close(empty))
        result = -1;
    if (result) {
        if (output >= 0 && unlink(resource))
            perror(resource);
        if (empty >= 0 && unlink(data))
            perror(data);
    }
    return result;
}

int main(int argc, char **argv)
{
    int result = -1;
    int edited = argc == 5 && !strcmp(argv[1], "getedited");
    if (argc > 1 && (!strcmp(argv[1], "put10") || !strcmp(argv[1], "get10")))
        application = ":OREGON TRAIL";
    if (argc > 1 && (edited || !strcmp(argv[1], "putcd") || !strcmp(argv[1], "getcd"))) {
        application = ":Oregon Trail CD";
        creator = "OTCD";
    }
    if ((argc == 5 || argc == 6) && !strcmp(argv[1], "tool")) {
        result = tool(argv[2], argv[3], argv[4], argv[5]);
    } else if (argc >= 4 && (!strcmp(argv[1], "put") || !strcmp(argv[1], "put10") || !strcmp(argv[1], "putcd"))) {
        result = prepare(argv[2], argc - 3, argv + 3);
    } else if (argc == 5 && (edited || !strcmp(argv[1], "get") ||
                             !strcmp(argv[1], "get10") || !strcmp(argv[1], "getcd"))) {
        hfsvol *volume = hfs_mount(argv[2], 0, HFS_MODE_RDONLY);
        if (volume) {
            if (!edited || !hfs_chdir(volume, ":Applications"))
                result = extract(volume, argv[3], argv[4]);
            if (hfs_umount(volume))
                result = -1;
        }
    } else {
        fprintf(stderr, "Usage: shell put|put10|putcd disk.hfs FILE ...\n"
                        "       shell get|get10|getcd|getedited disk.hfs Trail.rsrc Trail.data\n"
                        "       shell tool disk.hfs :MPW:Name resource [data]\n");
        return EXIT_FAILURE;
    }
    if (result)
        fprintf(stderr, "HFS %s failed for %s\n", argv[1], argv[2]);
    return result ? EXIT_FAILURE : EXIT_SUCCESS;
}
