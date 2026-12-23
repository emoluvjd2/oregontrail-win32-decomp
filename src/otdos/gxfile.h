#ifndef GXFILE_H
#define GXFILE_H

/* The same 26-byte record is used in the GXL directory and in search
   results. Search adds the archive's starting offset to the file offset. */
struct ArchiveEntry {
    unsigned char flags;
    char name[13];
    unsigned long offset;
    unsigned long size;
    unsigned date, time;
};

/* GX can read loose files, a GXL, or a GXL appended to a program.
   The default directory cache is part of this record. A caller may
   provide a larger buffer and override cache and capacity. */
struct Archive {
    unsigned char type;
    char path[65];
    int handle;
    unsigned count;
    unsigned long start;
    unsigned first, current, capacity;
    struct ArchiveEntry *cache;
    unsigned lastMatch;
    char pattern[14];
    struct ArchiveEntry entries[6];
};

enum { gxGXL = 1 };
/* Start a directory search or continue the previous one. */
enum { gxFIRST = 0, gxNEXT = 1 };
/* A zero byte count selects the six directory entries in the archive
   record itself. A larger cache must hold whole 26-byte entries. */
int far pascal gxOpenLib(int type, char *path, struct Archive *archive,
                        char *cache, int cacheBytes);
int far pascal gxCloseLib(struct Archive *archive);
int far pascal gxFindFile(struct Archive *archive, char *name,
                          struct ArchiveEntry *entry, int search);
long far pascal gxLibBuffer(struct Archive *archive, char *name,
                            long offset, unsigned bytes, void *buffer);

#endif
