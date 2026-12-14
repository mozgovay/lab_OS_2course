
#include "buddy.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdalign.h>

typedef union BuddyBlock BuddyBlock;

union BuddyBlock {
    struct {
        unsigned int order;
        int is_free;
        size_t requested_size;

        BuddyBlock *next;
        BuddyBlock *prev;
    } data;

    max_align_t alignment;
};

#define HEADER_SIZE sizeof(BuddyBlock)
#define MAX_ORDERS (sizeof(size_t) * 8)

typedef struct {
    BuddyBlock *free_lists[MAX_ORDERS];
    unsigned int min_order;
    unsigned int max_order;
    size_t failed_allocations;
} BuddyData;

static size_t block_size(unsigned int order)
{
    return (size_t)1 << order;
}

static size_t align_size(size_t size)
{
    const size_t alignment = alignof(max_align_t);

    if (size > SIZE_MAX - (alignment - 1))
        return 0;

    return (size + alignment - 1) & ~(alignment - 1);
}

static void list_add(BuddyData *data, BuddyBlock *block)
{
    unsigned int order = block->data.order;

    block->data.is_free = 1;
    block->data.prev = NULL;
    block->data.next = data->free_lists[order];

    if (block->data.next != NULL)
        block->data.next->data.prev = block;

    data->free_lists[order] = block;
}

static void list_remove(BuddyData *data, BuddyBlock *block)
{
    unsigned int order = block->data.order;

    if (block->data.prev != NULL) {
        block->data.prev->data.next = block->data.next;
    } else {
        data->free_lists[order] = block->data.next;
    }

    if (block->data.next != NULL)
        block->data.next->data.prev = block->data.prev;

    block->data.next = NULL;
    block->data.prev = NULL;
    block->data.is_free = 0;
}

static unsigned int required_order(
    BuddyData *data,
    size_t size
)
{
    size_t aligned = align_size(size);

    if (aligned == 0 ||
        aligned > SIZE_MAX - HEADER_SIZE)
        return MAX_ORDERS;

    size_t required = aligned + HEADER_SIZE;

    unsigned int order = data->min_order;

    while (order <= data->max_order &&
           block_size(order) < required) {
        order++;
    }

    return order;
}

static void *buddy_alloc(Allocator *allocator, size_t size)
{
    if (allocator == NULL || size == 0)
        return NULL;

    BuddyData *data = allocator->internal;

    unsigned int target_order =
        required_order(data, size);

    if (target_order > data->max_order) {
        data->failed_allocations++;
        return NULL;
    }

    unsigned int order = target_order;

    while (order <= data->max_order &&
           data->free_lists[order] == NULL) {
        order++;
    }

    if (order > data->max_order) {
        data->failed_allocations++;
        return NULL;
    }

    BuddyBlock *block = data->free_lists[order];

    list_remove(data, block);

    while (order > target_order) {
        order--;

        block->data.order = order;

        BuddyBlock *right = (BuddyBlock *)(
            (char *)block + block_size(order)
        );

        right->data.order = order;
        right->data.requested_size = 0;

        list_add(data, right);
    }

    block->data.is_free = 0;
    block->data.requested_size = size;

    return (void *)(block + 1);
}

static void buddy_free(Allocator *allocator, void *ptr)
{
    if (allocator == NULL || ptr == NULL)
        return;

    BuddyData *data = allocator->internal;

    char *base = allocator->memory;
    size_t offset = 0;

    BuddyBlock *block = NULL;

    while (offset < allocator->memory_size) {
        BuddyBlock *current =
            (BuddyBlock *)(base + offset);

        size_t current_size =
            block_size(current->data.order);

        if ((void *)(current + 1) == ptr) {
            block = current;
            break;
        }

        offset += current_size;
    }

    if (block == NULL || block->data.is_free)
        return;

    block->data.requested_size = 0;
    block->data.is_free = 1;
    â
    while (block->data.order < data->max_order) {

        size_t current_size =
            block_size(block->data.order);

        size_t buddy_offset = offset ^ current_size;

        BuddyBlock *buddy =
            (BuddyBlock *)(base + buddy_offset);

        if (!buddy->data.is_free ||
            buddy->data.order != block->data.order) {
            break;
        }

        list_remove(data, buddy);

        if (buddy_offset < offset) {
            offset = buddy_offset;
            block = buddy;
        }

        block->data.order++;
        block->data.requested_size = 0;
        block->data.is_free = 1;
    }

    list_add(data, block);
}

static void buddy_get_stats(
    Allocator *allocator,
    AllocatorStats *stats
)
{
    if (allocator == NULL || stats == NULL)
        return;

    memset(stats, 0, sizeof(*stats));

    stats->total_memory = allocator->memory_size;

    BuddyData *data = allocator->internal;

    size_t offset = 0;
    char *base = allocator->memory;

    while (offset < allocator->memory_size) {

        BuddyBlock *block =
            (BuddyBlock *)(base + offset);

        size_t size = block_size(block->data.order);

        if (block->data.is_free) {
            stats->free_memory += size - HEADER_SIZE;
        } else {
            stats->used_memory +=
                block->data.requested_size;

            stats->allocation_count++;
        }

        offset += size;
    }

    stats->failed_allocations =
        data->failed_allocations;
}

static void buddy_destroy(Allocator *allocator)
{
    if (allocator == NULL)
        return;

    free(allocator->internal);
    free(allocator);
}


Allocator *buddy_create(
    void *realMemory,
    size_t memory_size
)
{
    if (realMemory == NULL ||
        memory_size < HEADER_SIZE + alignof(max_align_t))
        return NULL;

    if ((uintptr_t)realMemory % alignof(max_align_t) != 0)
        return NULL;

    unsigned int max_order = 0;
    size_t effective_size = 1;

    while (effective_size <= memory_size / 2) {
        effective_size <<= 1;
        max_order++;
    }

    unsigned int min_order = 0;

    while (block_size(min_order) <
           HEADER_SIZE + alignof(max_align_t)) {
        min_order++;
    }

    if (max_order < min_order)
        return NULL;

    Allocator *allocator =
        calloc(1, sizeof(Allocator));

    if (allocator == NULL)
        return NULL;

    BuddyData *data = calloc(1, sizeof(BuddyData));

    if (data == NULL) {
        free(allocator);
        return NULL;
    }

    data->min_order = min_order;
    data->max_order = max_order;

    allocator->memory = realMemory;
    allocator->memory_size = effective_size;
    allocator->internal = data;

    BuddyBlock *initial = realMemory;

    initial->data.order = max_order;
    initial->data.requested_size = 0;

    list_add(data, initial);

    allocator->ops.alloc = buddy_alloc;
    allocator->ops.free = buddy_free;
    allocator->ops.destroy = buddy_destroy;
    allocator->ops.get_stats = buddy_get_stats;

    return allocator;
}
