
#ifndef FIRST_FIT_H
#define FIRST_FIT_H

#include "allocator.h"

Allocator *first_fit_create(
    void *realMemory,
    size_t memory_size
);

#endif
