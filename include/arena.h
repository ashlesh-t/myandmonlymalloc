#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>

#define NUM_BINS 8

typedef struct BlockHeader {
    size_t size;                 /* total block size including header */
    struct BlockHeader *next;    /* next free block (when free) */
    int free;                    /* 1 = free, 0 = allocated */
} BlockHeader;

typedef struct Arena {
    void *memory;
    size_t total_size;

    BlockHeader *bins[NUM_BINS];
} Arena;

int arena_init(Arena *arena, size_t size);
void arena_destroy(Arena *arena);

void *arena_alloc(Arena *arena, size_t size);
void arena_free(Arena *arena, void *ptr);

#endif