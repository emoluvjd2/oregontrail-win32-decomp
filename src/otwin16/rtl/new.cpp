// The Win16 CD retries allocation through the current new handler.
#include <new.h>
#include <alloc.h>
#include <stdlib.h>

new_handler _new_handler;

new_handler set_new_handler(new_handler replacement)
{
    new_handler previous = _new_handler;
    _new_handler = replacement;
    return previous;
}

void *operator new(size_t size)
{
    void *memory;

    size = size ? size : 1;
    while ((memory = malloc(size)) == NULL && _new_handler)
        _new_handler();
    return memory;
}

void far *operator new(unsigned long size)
{
    void far *memory;

    size = size ? size : 1;
    while ((memory = farmalloc(size)) == NULL && _new_handler)
        _new_handler();
    return memory;
}
