
#include "allocator.h"
#include "first_fit.h"
#include "buddy.h"
#include "memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

#define MEMORY_SIZE (16 * 1024 * 1024)
#define BLOCK_COUNT 4096
#define REPEATS 7

typedef struct {
    double alloc_time;
    double free_time;
    double utilization;
    size_t successful_allocations;
    size_t failed_allocations;
} BenchmarkResult;

static double get_time(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (double)ts.tv_sec +
           (double)ts.tv_nsec / 1e9;
}

static int compare_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x > y) - (x < y);
}

static double median(double values[REPEATS])
{
    qsort(values, REPEATS, sizeof(double), compare_double);

    return values[REPEATS / 2];
}

static BenchmarkResult run_test(
    Allocator *allocator,
    size_t *sizes
)
{
    BenchmarkResult result = {0};

    void **blocks = calloc(BLOCK_COUNT, sizeof(void *));

    if (blocks == NULL) {
        fprintf(stderr, "Cannot allocate benchmark array\n");
        return result;
    }

    size_t requested_memory = 0;


    double start = get_time();

    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        blocks[i] = allocator->ops.alloc(
            allocator,
            sizes[i]
        );

        if (blocks[i] != NULL) {
            result.successful_allocations++;
            requested_memory += sizes[i];
        } else {
            result.failed_allocations++;
        }
    }

    result.alloc_time = get_time() - start;

    result.utilization =
        (double)requested_memory / allocator->memory_size * 100.0;

    start = get_time();

    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        if (blocks[i] != NULL) {
            allocator->ops.free(allocator, blocks[i]);
        }
    }

    result.free_time = get_time() - start;

    free(blocks);

    return result;
}

static void benchmark(
    const char *name,
    Allocator *(*create_allocator)(void *, size_t),
    size_t *sizes
)
{
    double alloc_times[REPEATS];
    double free_times[REPEATS];
    double utilizations[REPEATS];

    size_t total_success = 0;
    size_t total_failed = 0;

    printf("\n====================================\n");
    printf("Benchmark: %s\n", name);
    printf("====================================\n");

    for (int repeat = 0; repeat < REPEATS; repeat++) {

        void *memory = memory_map(MEMORY_SIZE);

        if (memory == NULL) {
            fprintf(stderr, "Memory mapping failed\n");
            return;
        }

        Allocator *allocator =
            create_allocator(memory, MEMORY_SIZE);

        if (allocator == NULL) {
            fprintf(stderr, "Allocator creation failed\n");
            memory_unmap(memory, MEMORY_SIZE);
            return;
        }

        BenchmarkResult result =
            run_test(allocator, sizes);

        alloc_times[repeat] = result.alloc_time;
        free_times[repeat] = result.free_time;
        utilizations[repeat] = result.utilization;

        total_success += result.successful_allocations;
        total_failed += result.failed_allocations;

        allocator->ops.destroy(allocator);
        memory_unmap(memory, MEMORY_SIZE);
    }

    double alloc_median = median(alloc_times);
    double free_median = median(free_times);
    double utilization_median = median(utilizations);

    printf("Iterations: %d\n", REPEATS);
    printf("Blocks per iteration: %d\n", BLOCK_COUNT);

    printf("Median allocation time: %.6f ms\n",
           alloc_median * 1000.0);

    printf("Median deallocation time: %.6f ms\n",
           free_median * 1000.0);

    printf("Allocation speed: %.2f ns/block\n",
           alloc_median * 1e9 / BLOCK_COUNT);

    printf("Deallocation speed: %.2f ns/block\n",
           free_median * 1e9 / BLOCK_COUNT);

    printf("Average successful allocations: %zu\n",
           total_success / REPEATS);

    printf("Average failed allocations: %zu\n",
           total_failed / REPEATS);

    printf("Median memory utilization: %.2f%%\n",
           utilization_median);
}

int main(void)
{
    size_t *sizes = malloc(BLOCK_COUNT * sizeof(size_t));

    if (sizes == NULL) {
        fprintf(stderr, "Cannot allocate sizes array\n");
        return 1;
    }


    for (size_t i = 0; i < BLOCK_COUNT; i++) {
        sizes[i] = 16 + ((i * 7919) % 2033);
    }

    printf("MEMORY ALLOCATOR COMPARISON\n");
    printf("Memory size: %d MB\n",
           MEMORY_SIZE / (1024 * 1024));

    printf("Blocks: %d\n", BLOCK_COUNT);
    printf("Repeats: %d\n", REPEATS);

    benchmark("First Fit", first_fit_create, sizes);
    benchmark("Buddy System", buddy_create, sizes);

    free(sizes);

    printf("\nBenchmark completed!\n");

    return 0;
}
