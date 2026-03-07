#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>
#include <pthread.h>

#define NUM_BINS 8

typedef struct BlockHeader {
    /* 
     * bit 0: IS_FREE
     * bit 1: PREV_FREE
     * rest : size (including header)
     */
    size_t size_and_flags;
    struct BlockHeader *next;    /* next free block (when free) */
    struct BlockHeader *prev;    /* prev free block (when free) */
} BlockHeader;

typedef struct Arena {
    void *memory;
    size_t total_size;
    size_t alignment;
    pthread_mutex_t lock;

    BlockHeader *bins[NUM_BINS];
} Arena;

int arena_init(Arena *arena, size_t size, size_t alignment);
void arena_destroy(Arena *arena);

void *arena_alloc(Arena *arena, size_t size);
void *arena_realloc(Arena *arena, void *ptr, size_t new_size);
void arena_free(Arena *arena, void *ptr);

/* Integrity Check: Returns 0 if OK, non-zero on error */
int arena_check(Arena *arena);

#endif