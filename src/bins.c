#include "bins.h"

int size_to_bin(size_t size)
{
    size_t s = 8;
    for (int i = 0; i < NUM_BINS; i++) {
        if (size <= s)
            return i;
        s <<= 1;
    }
    return -1;
}

void bin_insert(BlockHeader **bin, BlockHeader *block)
{
    if (!bin || !block)
        return;

    block->next = *bin;
    block->prev = NULL;
    if (*bin)
        (*bin)->prev = block;
    *bin = block;
}

BlockHeader *bin_pop(BlockHeader **bin)
{
    if (!bin || !*bin)
        return NULL;

    BlockHeader *block = *bin;
    *bin = block->next;
    if (*bin)
        (*bin)->prev = NULL;
    block->next = NULL;
    block->prev = NULL;
    return block;
}

void bin_remove(BlockHeader **bin, BlockHeader *block)
{
    if (!bin || !block)
        return;

    if (block->prev)
        block->prev->next = block->next;
    else
        *bin = block->next;

    if (block->next)
        block->next->prev = block->prev;

    block->next = NULL;
    block->prev = NULL;
}