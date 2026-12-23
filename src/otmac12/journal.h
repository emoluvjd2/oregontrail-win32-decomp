#ifndef JOURNAL_H
#define JOURNAL_H

#include <Types.h>

/* The saved log has a fixed capacity. The display cache holds only
   the entries needed near the current page. */
enum { journalBytes = 10 * 1024, cacheEntries = 18 };

/* While one queue is being added to the log, new arrivals go to
   the other. The last pointer marks the end of the allocated space. */
typedef struct {
    unsigned char *start, *next, *limit;
    short dropped;
} JournalQueue;

/* Each group of eight messages has an offset in the log and a line
   number in the journal. When the log fills, the game updates both
   indexes and uses the discard counts to keep the same text in view. */
typedef struct {
    unsigned char *firstMessage, *endMessages;
    struct {
        short indexCount, discardedBytes, discardedEntries;
        short discardedLines, previousLine, messageCount;
    } changes;
    short *entryOffsets;
    short totalLines;
    short *entryLines;
    long lastDate;
} JournalState;

/* This 272-byte display record holds a full Pascal string. A message
   can wrap onto four lines. */
typedef struct {
    short entryIndex;
    short firstLine;
    unsigned char *data;
    Str255 text;
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

#endif
