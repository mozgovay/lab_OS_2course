
#include "memory.h"

#include <sys/mman.h>
#include <stddef.h>

void *memory_map(size_t size)
{
    if (size == 0)
        return NULL;

    void *memory = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );

    if (memory == MAP_FAILED)
        return NULL;

    return memory;
}

int memory_unmap(void *memory, size_t size)
{
    if (memory == NULL || size == 0)
        return -1;

    return munmap(memory, size);
}
