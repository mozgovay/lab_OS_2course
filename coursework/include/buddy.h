
#ifndef BUDDY_H
#define BUDDY_H

#include "allocator.h"

Allocator *buddy_create(
    void *realMemory,
    size_t memory_size
);

#endif
