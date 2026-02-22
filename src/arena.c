#include <string.h>
#include <stdint.h>

#include "arena.h"
#include "bins.h"
#include "pages.h"

static size_t align8(size_t size)
{
    return (size + 7) & ~((size_t)7);
}

int arena_init(Arena *arena, size_t size)
{
    if (!arena || size == 0)
        return -1;

    memset(arena->bins, 0, sizeof(arena->bins));

    arena->memory = pages_request(size);
    if (!arena->memory)
        return -1;

    arena->total_size = size;

    /* one big free block */
    BlockHeader *block = (BlockHeader *)arena->memory;
    block->size = size;
    block->free = 1;
    block->next = NULL;

    int bin = size_to_bin(size);
    if (bin < 0)
        bin = NUM_BINS - 1;

    bin_insert(&arena->bins[bin], block);

    return 0;
}

void arena_destroy(Arena *arena)
{
    if (!arena || !arena->memory)
        return;

    pages_release(arena->memory, arena->total_size);
}

void *arena_alloc(Arena *arena, size_t size)
{
    if (!arena || size == 0)
        return NULL;

    size_t total = align8(size + sizeof(BlockHeader));

    int bin = size_to_bin(total);
    if (bin < 0)
        return NULL;

    /* search upward if bin empty */
    for (int i = bin; i < NUM_BINS; i++) {

        BlockHeader *block = bin_pop(&arena->bins[i]);
        if (!block)
            continue;

        size_t remaining = block->size - total;

        if (remaining > sizeof(BlockHeader) + 8) {
            /* split block */
            BlockHeader *new_block =
                (BlockHeader *)((char *)block + total);

            new_block->size = remaining;
            new_block->free = 1;
            new_block->next = NULL;

            int new_bin = size_to_bin(remaining);
            if (new_bin < 0)
                new_bin = NUM_BINS - 1;

            bin_insert(&arena->bins[new_bin], new_block);

            block->size = total;
        }

        block->free = 0;
        return (void *)(block + 1);
    }

    return NULL;
}

void arena_free(Arena *arena, void *ptr)
{
    if (!arena || !ptr)
        return;

    BlockHeader *block = ((BlockHeader *)ptr) - 1;
    block->free = 1;

    int bin = size_to_bin(block->size);
    if (bin < 0)
        bin = NUM_BINS - 1;

    bin_insert(&arena->bins[bin], block);
}