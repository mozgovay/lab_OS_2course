
#include "allocator.h"
#include "buddy.h"
#include "memory.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>

#define MEMORY_SIZE (1024 * 1024)

int main(void)
{
    printf("=== Buddy System tests ===\n");

    void *memory = memory_map(MEMORY_SIZE);
    assert(memory != NULL);

    Allocator *allocator =
        buddy_create(memory, MEMORY_SIZE);

    assert(allocator != NULL);

    /* Тест 1. Выделение блоков. */

    void *a = allocator->ops.alloc(allocator, 128);
    void *b = allocator->ops.alloc(allocator, 256);
    void *c = allocator->ops.alloc(allocator, 512);

    assert(a != NULL);
    assert(b != NULL);
    assert(c != NULL);

    printf("[OK] Memory allocation\n");


    memset(a, 0x11, 128);
    memset(b, 0x22, 256);
    memset(c, 0x33, 512);

    assert(((unsigned char *)a)[0] == 0x11);
    assert(((unsigned char *)b)[0] == 0x22);
    assert(((unsigned char *)c)[0] == 0x33);

    printf("[OK] Memory writing\n");


    AllocatorStats stats;

    allocator->ops.get_stats(allocator, &stats);

    assert(stats.allocation_count == 3);
    assert(stats.used_memory == 896);

    printf("[OK] Statistics\n");



    allocator->ops.free(allocator, b);

    allocator->ops.get_stats(allocator, &stats);

    assert(stats.allocation_count == 2);
    assert(stats.used_memory == 640);

    printf("[OK] Memory deallocation\n");

    void *d = allocator->ops.alloc(allocator, 128);

    assert(d != NULL);

    printf("[OK] Memory reuse\n");

    allocator->ops.free(allocator, a);
    allocator->ops.free(allocator, c);
    allocator->ops.free(allocator, d);

    allocator->ops.get_stats(allocator, &stats);

    assert(stats.allocation_count == 0);
    assert(stats.used_memory == 0);

    printf("[OK] Complete deallocation\n");

    printf("\nFinal statistics:\n");

    printf("Total memory: %zu bytes\n",
           stats.total_memory);

    printf("Used memory: %zu bytes\n",
           stats.used_memory);

    printf("Free memory: %zu bytes\n",
           stats.free_memory);

    printf("Failed allocations: %zu\n",
           stats.failed_allocations);

    allocator->ops.destroy(allocator);
    memory_unmap(memory, MEMORY_SIZE);

    printf("\nAll tests passed!\n");

    return 0;
}
