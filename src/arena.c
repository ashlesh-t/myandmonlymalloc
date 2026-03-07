#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <sys/mman.h>

#include "arena.h"
#include "bins.h"
#include "pages.h"

/* Bit Manipulation Macros */
#define IS_FREE_BIT     (1ULL << 0)
#define PREV_FREE_BIT   (1ULL << 1)
#define IS_MMAP_BIT     (1ULL << 2) // NEW: Flag for large direct mmaps
#define SIZE_MASK       (~(size_t)7)

static inline size_t get_size(BlockHeader *b) { 
    return b->size_and_flags & SIZE_MASK; 
}

static inline bool is_free(BlockHeader *b) { 
    return (b->size_and_flags & IS_FREE_BIT) != 0; 
}

static inline bool is_prev_free(BlockHeader *b) { 
    return (b->size_and_flags & PREV_FREE_BIT) != 0; 
}

static inline bool is_mmap(BlockHeader *b) {
    return (b->size_and_flags & IS_MMAP_BIT) != 0;
}

static inline void set_block(BlockHeader *b, size_t size, bool free, bool prev_free) {
    b->size_and_flags = (size & SIZE_MASK) | 
                        (free ? IS_FREE_BIT : 0) | 
                        (prev_free ? PREV_FREE_BIT : 0);
}

static inline void write_footer(BlockHeader *b) {
    size_t size = get_size(b);
    *((size_t*)((char*)b + size - 8)) = size;
}

static size_t align_up(size_t size, size_t alignment) {
    return (size + (alignment - 1)) & ~(alignment - 1);
}

static size_t get_header_size(size_t alignment) {
    return align_up(sizeof(BlockHeader), alignment);
}

#define LARGE_ALLOC_THRESHOLD (1024 * 128) // 128KB

int arena_init(Arena *arena, size_t size, size_t alignment) {
    if (!arena || size < 1024) return -1;
    
    arena->alignment = (alignment == 16) ? 16 : 8;
    size_t h_size = get_header_size(arena->alignment);
    
    arena->memory = pages_request(size);
    if (!arena->memory) return -1;
    arena->total_size = size;
    memset(arena->bins, 0, sizeof(arena->bins));

    if (pthread_mutex_init(&arena->lock, NULL) != 0) {
        pages_release(arena->memory, size);
        return -1;
    }

    /* 1. Sentinel Start */
    BlockHeader *start_sentinel = (BlockHeader *)arena->memory;
    set_block(start_sentinel, h_size, false, false);

    /* 2. One Big Free Block */
    BlockHeader *free_block = (BlockHeader *)((char *)arena->memory + h_size);
    size_t free_size = size - (2 * h_size);
    set_block(free_block, free_size, true, false);
    write_footer(free_block);

    /* 3. Sentinel End */
    BlockHeader *end_sentinel = (BlockHeader *)((char *)free_block + free_size);
    set_block(end_sentinel, h_size, false, true);

    int bin = size_to_bin(free_size);
    bin_insert(&arena->bins[bin < 0 ? NUM_BINS - 1 : bin], free_block);

    return 0;
}

void arena_destroy(Arena *arena) {
    if (arena && arena->memory) {
        pthread_mutex_destroy(&arena->lock);
        pages_release(arena->memory, arena->total_size);
    }
}

void *arena_alloc(Arena *arena, size_t size) {
    if (!arena || size == 0) return NULL;

    size_t h_size = get_header_size(arena->alignment);
    size_t total_needed = align_up(size + h_size, arena->alignment);
    
    /* LARGE ALLOC BYPASS: Mmap directly */
    if (total_needed >= LARGE_ALLOC_THRESHOLD) {
        void *mem = mmap(NULL, total_needed, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (mem == MAP_FAILED) return NULL;
        BlockHeader *mmap_block = (BlockHeader *)mem;
        mmap_block->size_and_flags = total_needed | IS_MMAP_BIT;
        return (void *)((char *)mmap_block + h_size);
    }

    int start_bin = size_to_bin(total_needed);
    if (start_bin < 0) return NULL;

    pthread_mutex_lock(&arena->lock);

    for (int i = start_bin; i < NUM_BINS; i++) {
        BlockHeader *block = arena->bins[i];
        while (block) {
            size_t current_size = get_size(block);
            if (current_size >= total_needed) {
                bin_remove(&arena->bins[i], block);
                
                size_t remainder = current_size - total_needed;

                if (remainder >= h_size + arena->alignment) {
                    /* Split */
                    set_block(block, total_needed, false, is_prev_free(block));
                    
                    BlockHeader *next = (BlockHeader *)((char *)block + total_needed);
                    set_block(next, remainder, true, false);
                    write_footer(next);
                    
                    BlockHeader *after_next = (BlockHeader *)((char *)next + remainder);
                    after_next->size_and_flags |= PREV_FREE_BIT;

                    int next_bin = size_to_bin(remainder);
                    bin_insert(&arena->bins[next_bin < 0 ? NUM_BINS - 1 : next_bin], next);
                } else {
                    /* Take whole block */
                    block->size_and_flags &= ~IS_FREE_BIT;
                    BlockHeader *next = (BlockHeader *)((char *)block + current_size);
                    next->size_and_flags &= ~PREV_FREE_BIT;
                }
                pthread_mutex_unlock(&arena->lock);
                return (void *)((char *)block + h_size);
            }
            block = block->next;
        }
    }

    pthread_mutex_unlock(&arena->lock);
    return NULL; // OOM
}

void *arena_realloc(Arena *arena, void *ptr, size_t new_size) {
    if (!ptr) return arena_alloc(arena, new_size);
    if (new_size == 0) { arena_free(arena, ptr); return NULL; }

    size_t h_size = get_header_size(arena->alignment);
    BlockHeader *curr = (BlockHeader *)((char *)ptr - h_size);
    
    if (is_mmap(curr)) {
        // Fallback for large mmaps (simple copy)
        void *new_ptr = arena_alloc(arena, new_size);
        if (!new_ptr) return NULL;
        size_t old_user_size = get_size(curr) - h_size;
        memcpy(new_ptr, ptr, new_size < old_user_size ? new_size : old_user_size);
        arena_free(arena, ptr);
        return new_ptr;
    }

    size_t total_needed = align_up(new_size + h_size, arena->alignment);
    size_t curr_size = get_size(curr);

    if (curr_size >= total_needed) {
        // Already big enough. We could split it if the remainder is large, 
        // but for performance, we often just keep it as is.
        return ptr;
    }

    pthread_mutex_lock(&arena->lock);
    
    /* SMART REALLOC: Try to expand into the next block if it's free */
    BlockHeader *next = (BlockHeader *)((char *)curr + curr_size);
    if (is_free(next) && (curr_size + get_size(next) >= total_needed)) {
        size_t next_size = get_size(next);
        int next_bin_idx = size_to_bin(next_size);
        bin_remove(&arena->bins[next_bin_idx < 0 ? NUM_BINS - 1 : next_bin_idx], next);
        
        size_t combined_size = curr_size + next_size;
        size_t remainder = combined_size - total_needed;

        if (remainder >= h_size + arena->alignment) {
            /* Split the combined block */
            set_block(curr, total_needed, false, is_prev_free(curr));
            
            BlockHeader *new_next = (BlockHeader *)((char *)curr + total_needed);
            set_block(new_next, remainder, true, false);
            write_footer(new_next);
            
            BlockHeader *after_next = (BlockHeader *)((char *)new_next + remainder);
            after_next->size_and_flags |= PREV_FREE_BIT;

            int rem_bin = size_to_bin(remainder);
            bin_insert(&arena->bins[rem_bin < 0 ? NUM_BINS - 1 : rem_bin], new_next);
        } else {
            /* Take the whole combined block */
            set_block(curr, combined_size, false, is_prev_free(curr));
            BlockHeader *after_next = (BlockHeader *)((char *)curr + combined_size);
            after_next->size_and_flags &= ~PREV_FREE_BIT;
        }

        pthread_mutex_unlock(&arena->lock);
        return ptr; // Same pointer! Massive win.
    }

    pthread_mutex_unlock(&arena->lock);

    /* FALLBACK: Allocate new, copy, and free old */
    void *new_ptr = arena_alloc(arena, new_size);
    if (new_ptr) {
        memcpy(new_ptr, ptr, curr_size - h_size);
        arena_free(arena, ptr);
    }
    return new_ptr;
}

void arena_free(Arena *arena, void *ptr) {
    if (!arena || !ptr) return;

    size_t h_size = get_header_size(arena->alignment);
    BlockHeader *curr = (BlockHeader *)((char *)ptr - h_size);
    size_t curr_size = get_size(curr);

    /* LARGE ALLOC BYPASS: Munmap directly */
    if (is_mmap(curr)) {
        munmap(curr, curr_size);
        return;
    }

    pthread_mutex_lock(&arena->lock);

    /* Coalesce Forward */
    BlockHeader *next = (BlockHeader *)((char *)curr + curr_size);
    if (is_free(next)) {
        int next_bin_idx = size_to_bin(get_size(next));
        bin_remove(&arena->bins[next_bin_idx < 0 ? NUM_BINS - 1 : next_bin_idx], next);
        curr_size += get_size(next);
    }

    /* Coalesce Backward */
    if (is_prev_free(curr)) {
        size_t prev_size = *((size_t *)((char *)curr - 8));
        BlockHeader *prev = (BlockHeader *)((char *)curr - prev_size);
        int prev_bin_idx = size_to_bin(prev_size);
        bin_remove(&arena->bins[prev_bin_idx < 0 ? NUM_BINS - 1 : prev_bin_idx], prev);
        
        curr_size += prev_size;
        curr = prev;
    }

    /* Finalize the freed block */
    set_block(curr, curr_size, true, is_prev_free(curr));
    write_footer(curr);

    /* Update the block following our newly merged block */
    BlockHeader *following = (BlockHeader *)((char *)curr + curr_size);
    following->size_and_flags |= PREV_FREE_BIT;

    int bin = size_to_bin(curr_size);
    bin_insert(&arena->bins[bin < 0 ? NUM_BINS - 1 : bin], curr);

    pthread_mutex_unlock(&arena->lock);
}

#include <stdio.h>

int arena_check(Arena *arena) {
    if (!arena || !arena->memory) return -1;

    size_t h_size = get_header_size(arena->alignment);
    char *ptr = (char *)arena->memory;
    char *end = ptr + arena->total_size;
    
    BlockHeader *curr = (BlockHeader *)ptr;
    bool prev_was_free = false;
    size_t calculated_total = 0;

    printf("--- Arena Integrity Check (Alignment: %zu) ---\n", arena->alignment);

    while (ptr < end) {
        curr = (BlockHeader *)ptr;
        size_t size = get_size(curr);
        bool free = is_free(curr);
        bool pf = is_prev_free(curr);

        if ((uintptr_t)ptr % arena->alignment != 0) {
            printf("[ERROR] Block at %p is NOT %zu-byte aligned!\n", (void*)ptr, arena->alignment);
            return 1;
        }

        if (pf != prev_was_free) {
            printf("[ERROR] Block at %p: PREV_FREE bit is %d, but previous block was %s!\n", 
                   (void*)ptr, pf, prev_was_free ? "FREE" : "ALLOCATED");
            return 2;
        }

        if (free) {
            size_t footer_size = *((size_t *)(ptr + size - 8));
            if (footer_size != size) {
                printf("[ERROR] Free block at %p: Header size %zu != Footer size %zu!\n", 
                       (void*)ptr, size, footer_size);
                return 3;
            }
        }

        calculated_total += size;
        prev_was_free = free;
        ptr += size;
    }

    if (calculated_total != arena->total_size) {
        printf("[ERROR] Sum of blocks (%zu) != Total Arena Size (%zu)!\n", 
               calculated_total, arena->total_size);
        return 4;
    }

    printf("[SUCCESS] Heap integrity verified.\n");
    return 0;
}
