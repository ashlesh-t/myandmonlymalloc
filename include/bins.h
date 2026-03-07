#ifndef BINS_H
#define BINS_H

#include <stddef.h>
#include "arena.h"

int size_to_bin(size_t size);

void bin_insert(BlockHeader **bin, BlockHeader *block);
BlockHeader *bin_pop(BlockHeader **bin);
void bin_remove(BlockHeader **bin, BlockHeader *block);

#endif