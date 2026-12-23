/* Transfer an application with an empty data fork to a private HFS disk.
   Only the guest can change the resources. Run with TZ=UTC so that the
   catalog creation date keeps its original wall clock time. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config.h"
#include "libhfs.h"
#include "data.h"

/* Finder.dat contains the two 16-byte Finder records in Mac byte order.
   Its modification time carries the original application creation date. */
static int read_finder(const char *path, byte info[32], time_t *created)
{
    struct stat attributes;
    FILE *input = fopen(path, "rb");
    if (!input) {
        perror("Opening Finder information");
        return -1;
    }
    int valid = fstat(fileno(input), &attributes) == 0 &&
                S_ISREG(attributes.st_mode) && attributes.st_size == 32 &&
                fread(info, 1, 32, input) == 32;
    if (fclose(input) || !valid) {
        fprintf(stderr, "Expected a 32-byte Finder.dat file.\n");
        return -1;
    }
    *created = attributes.st_mtime;
    return 0;
}

/* libhfs 3.2.6 exposes type, creator, flags and icon location through
   hfsdirent. The folder number and extended fields live in its open
   catalog record. hfs_fsetattr marks the entire record for saving. */
static int set_finder(hfsfile *file, hfsdirent *entry, const byte info[32],
                      time_t created)
{
    FXInfo *extra = &file->cat.u.fil.filFndrInfo;
    entry->crdate = entry->mddate = created;
    memcpy(entry->u.file.type, info, 4);
    memcpy(entry->u.file.creator, info + 4, 4);
    entry->fdflags = d_getsw(info + 8);
    entry->fdlocation.v = d_getsw(info + 10);
    entry->fdlocation.h = d_getsw(info + 12);
    file->cat.u.fil.filUsrWds.fdFldr = d_getsw(info + 14);
    extra->fdIconID = d_getsw(info + 16);
    for (int i = 0; i < 4; ++i)
        extra->fdUnused[i] = d_getsw(info + 18 + 2*i);
    extra->fdComment = d_getsw(info + 26);
    extra->fdPutAway = d_getsl(info + 28);
    return hfs_fsetattr(file, entry);
}

/* Compare every field, including the shared bit the game sets after
   registration. The caller supplies the expected post-launch record. */
static int matches_finder(const hfsfile *file, const byte expected[32])
{
    const FInfo *finder = &file->cat.u.fil.filUsrWds;
    const FXInfo *extra = &file->cat.u.fil.filFndrInfo;
    byte info[32];
    d_putsl(info, finder->fdType);
    d_putsl(info + 4, finder->fdCreator);
    d_putsw(info + 8, finder->fdFlags);
    d_putsw(info + 10, finder->fdLocation.v);
    d_putsw(info + 12, finder->fdLocation.h);
    d_putsw(info + 14, finder->fdFldr);
    d_putsw(info + 16, extra->fdIconID);
    for (int i = 0; i < 4; ++i)
        d_putsw(info + 18 + 2*i, extra->fdUnused[i]);
    d_putsw(info + 26, extra->fdComment);
    d_putsl(info + 28, extra->fdPutAway);
    return memcmp(info, expected, sizeof(info)) == 0;
}

static int put_fork(hfsfile *file, FILE *input)
{
    byte buffer[8192];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0)
        if (hfs_write(file, buffer, count) != count)
            return -1;
    return ferror(input) ? -1 : 0;
}

static int get_fork(hfsfile *file, FILE *output, unsigned long remaining)
{
    byte buffer[8192];
    while (remaining) {
        size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        if (hfs_read(file, buffer, count) != count ||
            fwrite(buffer, 1, count, output) != count)
            return -1;
        remaining -= count;
    }
    return 0;
}

int main(int argc, char **argv)
{
    byte info[32];
    time_t created;
    hfsdirent entry;
    hfsvol *volume = NULL;
    hfsfile *file = NULL;
    FILE *stream = NULL;
    int new_output = 0;
    int result = EXIT_FAILURE;

    int cd = argc == 5 && !strcmp(argv[1], "putcd");
    const char *application = cd ? ":Oregon Trail CD" : ":OREGON TRAIL";
    if (argc != 5 || (!cd && strcmp(argv[1], "put") && strcmp(argv[1], "get"))) {
        fprintf(stderr, "Usage: transfer put|get|putcd disk.img Trail.rsrc Finder.dat\n");
        return EXIT_FAILURE;
    }
    int put = cd || !strcmp(argv[1], "put");
    if (read_finder(argv[4], info, &created))
        return EXIT_FAILURE;
    if (put) {
        struct stat source;
        stream = fopen(argv[3], "rb");
        if (!stream || fstat(fileno(stream), &source) ||
            !S_ISREG(source.st_mode) || source.st_size == 0) {
            fprintf(stderr, "Expected a nonempty input resource fork.\n");
            goto done;
        }
    }

    volume = hfs_mount(argv[2], 0, put ? HFS_MODE_RDWR : HFS_MODE_RDONLY);
    if (!volume)
        goto hfs_failure;
    /* The registration floppy has a blank file in place. The CD editor
       starts with a new disk, so create the file and refuse to overwrite. */
    if (cd) {
        if (memcmp(info, "APPLOTCD", 8) || !hfs_stat(volume, application, &entry)) {
            fprintf(stderr, "Expected a fresh disk and CD Finder information.\n");
            goto done;
        }
        hfsfile *empty = hfs_create(volume, application, "APPL", "OTCD");
        if (!empty || hfs_close(empty))
            goto hfs_failure;
    }
    if (hfs_stat(volume, application, &entry))
        goto hfs_failure;
    if (entry.parid != HFS_CNID_ROOTDIR || strcmp(entry.name, application + 1) ||
        (entry.flags & HFS_ISDIR) || entry.u.file.dsize ||
        (put ? entry.u.file.rsize != 0 : entry.u.file.rsize == 0)) {
        fprintf(stderr, "Unexpected application name, location or fork sizes.\n");
        goto done;
    }
    file = hfs_open(volume, application);
    if (!file || hfs_setfork(file, 1))
        goto hfs_failure;
    if (put) {
        if (put_fork(file, stream)) {
            fprintf(stderr, "Could not copy the resource fork to the disk.\n");
            goto done;
        }
        if (set_finder(file, &entry, info, created))
            goto hfs_failure;
    } else {
        if (!matches_finder(file, info) || entry.crdate != created) {
            fprintf(stderr, "Unexpected Finder information or creation date.\n");
            goto done;
        }
        int fd = open(argv[3], O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) {
            perror("Creating new resource fork");
            goto done;
        }
        new_output = 1;
        stream = fdopen(fd, "wb");
        if (!stream) {
            perror("Opening output stream");
            close(fd);
            goto done;
        }
        if (get_fork(file, stream, entry.u.file.rsize)) {
            fprintf(stderr, "Could not extract the resource fork.\n");
            goto done;
        }
    }
    result = EXIT_SUCCESS;
    goto done;

hfs_failure:
    fprintf(stderr, "HFS transfer failed (%s).\n", hfs_error ? hfs_error : strerror(errno));
done:
    if (stream && fclose(stream)) {
        perror("Closing resource fork");
        result = EXIT_FAILURE;
    }
    if (file && hfs_close(file)) {
        fprintf(stderr, "Could not close the application on the disk.\n");
        result = EXIT_FAILURE;
    }
    if (volume && hfs_umount(volume)) {
        fprintf(stderr, "Could not unmount the disk.\n");
        result = EXIT_FAILURE;
    }
    if (result != EXIT_SUCCESS && new_output && unlink(argv[3]))
        perror("Removing incomplete resource fork");
    return result;
}
