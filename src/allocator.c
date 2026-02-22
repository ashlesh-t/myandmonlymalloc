#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "myandonlymalloc.h"
#include "pages.h"

/* ========================= */
/* ===== Configuration ===== */
/* ========================= */

#define NUM_BINS 8
#define ALIGNMENT 8

/* ========================= */
/* ===== Internal Types ==== */
/* ========================= */

typedef struct BlockHeader {
    size_t size;                  /* total block size including header */
    struct BlockHeader *next;     /* next free block in bin */
    int free;                     /* 1 = free, 0 = allocated */
} BlockHeader;

typedef struct Arena {
    void *memory;
    size_t total_size;

    BlockHeader *bins[NUM_BINS];
} Arena;

struct Allocator {
    Arena arena;
};

/* ========================= */
/* ===== Helper Functions == */
/* ========================= */

static size_t align_up(size_t size) {
    return (size + (ALIGNMENT - 1)) & ~(ALIGNMENT - 1);
}

static int size_to_bin(size_t size) {
    size_t s = 32;   /* minimum block size */
    for (int i = 0; i < NUM_BINS; i++) {
        if (size <= s)
            return i;
        s <<= 1;
    }
    return NUM_BINS - 1;
}

static void bin_insert(Arena *arena, BlockHeader *block) {
    int bin = size_to_bin(block->size);
    block->next = arena->bins[bin];
    arena->bins[bin] = block;
}

static void bin_remove(Arena *arena, BlockHeader *block) {
    int bin = size_to_bin(block->size);

    BlockHeader *curr = arena->bins[bin];
    BlockHeader *prev = NULL;

    while (curr) {
        if (curr == block) {
            if (prev)
                prev->next = curr->next;
            else
                arena->bins[bin] = curr->next;
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

static BlockHeader *find_suitable_block(Arena *arena, size_t size) {
    int bin = size_to_bin(size);

    for (int i = bin; i < NUM_BINS; i++) {
        BlockHeader *curr = arena->bins[i];
        while (curr) {
            if (curr->size >= size)
                return curr;
            curr = curr->next;
        }
    }

    return NULL;
}

static void split_block(Arena *arena, BlockHeader *block, size_t size) {
    size_t remaining = block->size - size;

    if (remaining <= sizeof(BlockHeader) + ALIGNMENT)
        return;

    BlockHeader *new_block =
        (BlockHeader *)((char *)block + size);

    new_block->size = remaining;
    new_block->free = 1;
    new_block->next = NULL;

    block->size = size;

    bin_insert(arena, new_block);
}

/* ========================= */
/* ===== Public API ======== */
/* ========================= */

Allocator *allocator_create(void) {

    size_t heap_size = pages_page_size() * 16;

    size_t total_size =
        sizeof(Allocator) + heap_size;

    void *region = pages_request(total_size);
    if (!region)
        return NULL;

    memset(region, 0, total_size);

    Allocator *alloc = (Allocator *)region;

    alloc->arena.memory =
        (char *)region + sizeof(Allocator);
    alloc->arena.total_size = heap_size;

    /* initialize bins */
    for (int i = 0; i < NUM_BINS; i++)
        alloc->arena.bins[i] = NULL;

    /* initial single free block */
    BlockHeader *initial =
        (BlockHeader *)alloc->arena.memory;

    initial->size = heap_size;
    initial->free = 1;
    initial->next = NULL;

    bin_insert(&alloc->arena, initial);

    return alloc;
}

void allocator_destroy(Allocator *alloc) {
    if (!alloc)
        return;

    size_t total_size =
        sizeof(Allocator) +
        alloc->arena.total_size;

    pages_release(alloc, total_size);
}

void *allocator_alloc(Allocator *alloc, size_t size) {
    if (!alloc || size == 0)
        return NULL;

    size_t total =
        align_up(size + sizeof(BlockHeader));

    Arena *arena = &alloc->arena;

    BlockHeader *block =
        find_suitable_block(arena, total);

    if (!block)
        return NULL;

    bin_remove(arena, block);

    block->free = 0;

    split_block(arena, block, total);

    return (char *)block + sizeof(BlockHeader);
}

void allocator_free(Allocator *alloc, void *ptr) {
    if (!alloc || !ptr)
        return;

    BlockHeader *block =
        (BlockHeader *)((char *)ptr - sizeof(BlockHeader));

    block->free = 1;

    bin_insert(&alloc->arena, block);
}

void allocator_dump_allocated(Allocator *alloc) {
    if (!alloc)
        return;

    Arena *arena = &alloc->arena;

    printf("Allocated blocks:\n");

    char *cursor = (char *)arena->memory;
    char *end = cursor + arena->total_size;

    while (cursor < end) {

        BlockHeader *block =
            (BlockHeader *)cursor;

        if (!block->free) {
            printf("Block %p size=%zu\n",
                   (void *)(cursor + sizeof(BlockHeader)),
                   block->size);
        }

        cursor += block->size;
    }
}