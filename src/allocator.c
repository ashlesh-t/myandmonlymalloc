#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "myandonlymalloc.h"
#include "pages.h"

/* configuration */
#define HEAP_ALLOCATED_CAP 1024

/* ========================= */
/* ===== Internal Types ==== */
/* ========================= */

typedef struct capacities_allocated {
    size_t capacity;
    size_t heap_allocated_cap;
} ALLOCATED_CAPACITIES;

typedef struct {
    void  *start;
    size_t size;
} Chunk;

typedef struct {
    size_t count;
    size_t capacity;
    Chunk *chunks;
} Chunk_List;

struct Allocator {
    ALLOCATED_CAPACITIES caps;

    char *heap;

    Chunk_List allocated;
    Chunk_List freed;
    Chunk_List temp;
};

/* ========================= */
/* ==== Helper Functions === */
/* ========================= */

static int chunk_compare(const void *a, const void *b) {
    const Chunk *A = a;
    const Chunk *B = b;

    uintptr_t as = (uintptr_t)A->start;
    uintptr_t bs = (uintptr_t)B->start;

    if (as < bs) return -1;
    if (as > bs) return 1;
    return 0;
}

static int chunk_list_find(const Chunk_List *list, void *ptr) {
    if (!list || list->count == 0)
        return -1;

    Chunk target = { .start = ptr };

    Chunk *res = bsearch(&target,
                         list->chunks,
                         list->count,
                         sizeof(Chunk),
                         chunk_compare);

    if (!res)
        return -1;

    return (int)(res - list->chunks);
}

static int chunk_list_insert(Chunk_List *list, void *start, size_t size) {
    if (!list || list->count >= list->capacity)
        return -1;

    size_t i = list->count++;

    list->chunks[i].start = start;
    list->chunks[i].size  = size;

    /* insertion sort to keep sorted */
    while (i > 0) {
        uintptr_t prev = (uintptr_t)list->chunks[i - 1].start;
        uintptr_t curr = (uintptr_t)list->chunks[i].start;

        if (prev > curr) {
            Chunk tmp = list->chunks[i - 1];
            list->chunks[i - 1] = list->chunks[i];
            list->chunks[i] = tmp;
            i--;
        } else break;
    }

    return (int)i;
}

static void chunk_list_remove(Chunk_List *list, size_t index) {
    if (!list || index >= list->count)
        return;

    for (size_t i = index; i < list->count - 1; i++)
        list->chunks[i] = list->chunks[i + 1];

    list->count--;
}

static void chunk_list_merge(Chunk_List *dest, Chunk_List *src) {
    if (!dest || !src)
        return;

    dest->count = 0;

    for (size_t i = 0; i < src->count; ++i) {
        Chunk c = src->chunks[i];

        if (dest->count == 0) {
            chunk_list_insert(dest, c.start, c.size);
            continue;
        }

        Chunk *last = &dest->chunks[dest->count - 1];

        uintptr_t last_end =
            (uintptr_t)last->start + last->size;

        if (last_end == (uintptr_t)c.start) {
            last->size += c.size;
        } else {
            chunk_list_insert(dest, c.start, c.size);
        }
    }
}

/* ========================= */
/* ===== Public API ======== */
/* ========================= */

Allocator *allocator_create(void) {

    size_t heap_capacity = pages_page_size() * 16; /* 16 pages heap */
    size_t chunk_cap     = HEAP_ALLOCATED_CAP;

    size_t total_size =
        sizeof(Allocator) +
        sizeof(Chunk) * chunk_cap * 3 +
        heap_capacity;

    void *region = pages_request(total_size);
    if (!region)
        return NULL;

    memset(region, 0, total_size);

    char *cursor = (char *)region;

    Allocator *alloc = (Allocator *)cursor;
    cursor += sizeof(Allocator);

    alloc->caps.capacity = heap_capacity;
    alloc->caps.heap_allocated_cap = chunk_cap;

    alloc->allocated.chunks = (Chunk *)cursor;
    alloc->allocated.capacity = chunk_cap;
    cursor += sizeof(Chunk) * chunk_cap;

    alloc->freed.chunks = (Chunk *)cursor;
    alloc->freed.capacity = chunk_cap;
    cursor += sizeof(Chunk) * chunk_cap;

    alloc->temp.chunks = (Chunk *)cursor;
    alloc->temp.capacity = chunk_cap;
    cursor += sizeof(Chunk) * chunk_cap;

    alloc->heap = cursor;

    /* whole heap initially free */
    alloc->freed.count = 1;
    alloc->freed.chunks[0].start = alloc->heap;
    alloc->freed.chunks[0].size  = heap_capacity;

    return alloc;
}

void allocator_destroy(Allocator *alloc) {
    if (!alloc)
        return;

    size_t total_size =
        sizeof(Allocator) +
        sizeof(Chunk) *
        alloc->caps.heap_allocated_cap * 3 +
        alloc->caps.capacity;

    pages_release(alloc, total_size);
}

void *allocator_alloc(Allocator *alloc, size_t size) {
    if (!alloc || size == 0)
        return NULL;

    chunk_list_merge(&alloc->temp, &alloc->freed);
    alloc->freed = alloc->temp;
    alloc->temp.count = 0;

    for (size_t i = 0; i < alloc->freed.count; i++) {

        if (alloc->freed.chunks[i].size >= size) {

            Chunk chunk = alloc->freed.chunks[i];
            chunk_list_remove(&alloc->freed, i);

            void *result = chunk.start;
            size_t remaining = chunk.size - size;

            if (chunk_list_insert(&alloc->allocated,
                                  result,
                                  size) < 0)
                return NULL;

            if (remaining > 0) {
                chunk_list_insert(&alloc->freed,
                                  (char *)result + size,
                                  remaining);
            }

            return result;
        }
    }

    return NULL;
}

void allocator_free(Allocator *alloc, void *ptr) {
    if (!alloc || !ptr)
        return;

    int index = chunk_list_find(&alloc->allocated, ptr);
    if (index < 0)
        return;

    chunk_list_insert(&alloc->freed,
                      alloc->allocated.chunks[index].start,
                      alloc->allocated.chunks[index].size);

    chunk_list_remove(&alloc->allocated, (size_t)index);
}

void allocator_dump_allocated(Allocator *alloc) {
    if (!alloc)
        return;

    printf("Allocated Chunks (%zu):\n",
           alloc->allocated.count);

    for (size_t i = 0; i < alloc->allocated.count; i++) {
        printf("Chunk %zu: start=%p size=%zu\n",
               i,
               alloc->allocated.chunks[i].start,
               alloc->allocated.chunks[i].size);
    }
}