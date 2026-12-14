
#include "first_fit.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdalign.h>

typedef union Block Block;

union Block {
    struct {
        size_t size;
        size_t requested_size;
        int is_free;

        Block *next;
        Block *prev;
    } data;

    max_align_t alignment;
};

typedef struct {
    size_t failed_allocations;
} FirstFitData;

#define HEADER_SIZE sizeof(Block)

static size_t align_size(size_t size)
{
    const size_t alignment = alignof(max_align_t);

    if (size > SIZE_MAX - (alignment - 1))
        return 0;

    return (size + alignment - 1) & ~(alignment - 1);
}

static Block *get_first_block(Allocator *allocator)
{
    return (Block *)allocator->memory;
}

static void *first_fit_alloc(
    Allocator *allocator,
    size_t size
)
{
    if (allocator == NULL || size == 0)
        return NULL;

    size_t aligned_size = align_size(size);

    if (aligned_size == 0)
        return NULL;

    Block *block = get_first_block(allocator);

    while (block != NULL) {

        if (block->data.is_free &&
            block->data.size >= aligned_size) {

            size_t remaining =
                block->data.size - aligned_size;

            if (remaining >= HEADER_SIZE +
                             alignof(max_align_t)) {

                Block *new_block =
                    (Block *)((char *)(block + 1)
                              + aligned_size);

                new_block->data.size =
                    remaining - HEADER_SIZE;

                new_block->data.requested_size = 0;
                new_block->data.is_free = 1;

                new_block->data.next =
                    block->data.next;

                new_block->data.prev = block;

                if (block->data.next != NULL) {
                    block->data.next->data.prev =
                        new_block;
                }

                block->data.next = new_block;
                block->data.size = aligned_size;
            }

            block->data.is_free = 0;
            block->data.requested_size = size;

            return (void *)(block + 1);
        }

        block = block->data.next;
    }

    FirstFitData *data = allocator->internal;

    if (data != NULL)
        data->failed_allocations++;

    return NULL;
}

static void first_fit_free(
    Allocator *allocator,
    void *ptr
)
{
    if (allocator == NULL || ptr == NULL)
        return;

    Block *block = get_first_block(allocator);

    while (block != NULL) {

        if ((void *)(block + 1) == ptr)
            break;

        block = block->data.next;
    }

    if (block == NULL || block->data.is_free)
        return;

    block->data.is_free = 1;
    block->data.requested_size = 0;

    if (block->data.next != NULL &&
        block->data.next->data.is_free) {

        Block *next = block->data.next;

        block->data.size += HEADER_SIZE +
                            next->data.size;

        block->data.next = next->data.next;

        if (block->data.next != NULL) {
            block->data.next->data.prev = block;
        }
    }

    /* Объединение с предыдущим свободным блоком. */
    if (block->data.prev != NULL &&
        block->data.prev->data.is_free) {

        Block *prev = block->data.prev;

        prev->data.size += HEADER_SIZE +
                           block->data.size;

        prev->data.next = block->data.next;

        if (prev->data.next != NULL) {
            prev->data.next->data.prev = prev;
        }
    }
}

static void first_fit_get_stats(
    Allocator *allocator,
    AllocatorStats *stats
)
{
    if (allocator == NULL || stats == NULL)
        return;

    memset(stats, 0, sizeof(*stats));

    stats->total_memory = allocator->memory_size;

    Block *block = get_first_block(allocator);

    while (block != NULL) {

        if (block->data.is_free) {
            stats->free_memory += block->data.size;
        } else {
            stats->used_memory +=
                block->data.requested_size;

            stats->allocation_count++;
        }

        block = block->data.next;
    }

    FirstFitData *data = allocator->internal;

    if (data != NULL) {
        stats->failed_allocations =
            data->failed_allocations;
    }
}

static void first_fit_destroy(Allocator *allocator)
{
    if (allocator == NULL)
        return;

    free(allocator->internal);
    free(allocator);
}

Allocator *first_fit_create(
    void *realMemory,
    size_t memory_size
)
{
    if (realMemory == NULL ||
        memory_size <= HEADER_SIZE)
        return NULL;

    if ((uintptr_t)realMemory % alignof(max_align_t) != 0)
        return NULL;

    Allocator *allocator = calloc(1, sizeof(Allocator));

    if (allocator == NULL)
        return NULL;

    FirstFitData *data = calloc(1, sizeof(FirstFitData));

    if (data == NULL) {
        free(allocator);
        return NULL;
    }

    allocator->memory = realMemory;
    allocator->memory_size = memory_size;
    allocator->internal = data;

    Block *first = get_first_block(allocator);

    first->data.size = memory_size - HEADER_SIZE;
    first->data.requested_size = 0;
    first->data.is_free = 1;
    first->data.next = NULL;
    first->data.prev = NULL;

    allocator->ops.alloc = first_fit_alloc;
    allocator->ops.free = first_fit_free;
    allocator->ops.destroy = first_fit_destroy;
    allocator->ops.get_stats = first_fit_get_stats;

    return allocator;
}
