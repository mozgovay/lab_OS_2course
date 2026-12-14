
#ifndef MEMORY_H
#define MEMORY_H

#include <stddef.h>

void *memory_map(size_t size);

int memory_unmap(void *memory, size_t size);

#endif
