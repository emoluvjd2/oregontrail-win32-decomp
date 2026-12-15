/* Large-model heap entry points share the startup allocation flags. */
#include <alloc.h>

unsigned _WinAllocFlag;

void *_farmallocf(unsigned long size, unsigned flags);
void *_farcallocf(unsigned long count, unsigned long size, unsigned flags);
void _farfreef(void *block, unsigned flags);
void *_farreallocf(void *block, unsigned long size, unsigned flags);

void *farmalloc(unsigned long size)
{
    return _farmallocf(size, _WinAllocFlag);
}

void *farcalloc(unsigned long count, unsigned long size)
{
    return _farcallocf(count, size, _WinAllocFlag);
}

void farfree(void *block)
{
    _farfreef(block, _WinAllocFlag);
}

void *farrealloc(void *block, unsigned long size)
{
    return _farreallocf(block, size, _WinAllocFlag);
}

void *malloc(size_t size)
{
    return _farmallocf(size, _WinAllocFlag);
}

void *realloc(void *block, size_t size)
{
    return _farreallocf(block, size, _WinAllocFlag);
}

void *calloc(size_t count, size_t size)
{
    return _farcallocf(count, size, _WinAllocFlag);
}

void free(void *block)
{
    _farfreef(block, _WinAllocFlag);
}
