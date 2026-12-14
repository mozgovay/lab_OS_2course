
#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>

typedef struct Allocator Allocator;

typedef struct {
    size_t total_memory;
    size_t used_memory;
    size_t free_memory;
    size_t allocation_count;
    size_t failed_allocations;
} AllocatorStats;

typedef struct {
    void *(*alloc)(Allocator *allocator, size_t size);
    void (*free)(Allocator *allocator, void *ptr);
    void (*destroy)(Allocator *allocator);
    void (*get_stats)(
        Allocator *allocator,
        AllocatorStats *stats
    );
} AllocatorOps;

struct Allocator {
    void *memory;
    size_t memory_size;
    AllocatorOps ops;
    void *internal;
};

#endif
