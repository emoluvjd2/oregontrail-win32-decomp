#ifndef OTALLOC_H
#define OTALLOC_H

/* The Genus libraries and the sound drivers use different calling
   conventions. Both allocate from the same DOS far heap. */
void *pascal AllocateMemory(unsigned long bytes);
int pascal FreeMemory(void *block);
unsigned long pascal MemoryAvailable(void);
void *memalloc(unsigned long bytes);
void memfree(void *block);

#endif
