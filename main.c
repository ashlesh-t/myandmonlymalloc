#include <stdio.h>
#include "arena.h"

int main(void) {
    Arena arena;
    size_t arena_size = 1024 * 1024; // 1MB
    
    /* Initialize the Arena with 16-byte alignment */
    if (arena_init(&arena, arena_size, 16) != 0) {
        printf("Arena initialization failed\n");
        return 1;
    }

    printf("--- Compact Coalescer Allocator Initialized ---\n");
    printf("Arena Size: %zu bytes\n", arena_size);
    printf("Alignment:  16 bytes\n\n");

    /* Test Basic Allocation */
    void *p1 = arena_alloc(&arena, 128);
    void *p2 = arena_alloc(&arena, 256);
    void *p3 = arena_alloc(&arena, 512);

    if (p1 && p2 && p3) {
        printf("[ALLOC] p1 (128): %p\n", p1);
        printf("[ALLOC] p2 (256): %p\n", p2);
        printf("[ALLOC] p3 (512): %p\n", p3);
    }

    /* Test Freeing & Coalescing Trigger */
    printf("\n[FREE] Freeing p2 (%p)...\n", p2);
    arena_free(&arena, p2);

    /* Test Smart Realloc (Expansion) */
    printf("\n[REALLOC] Resizing p1 from 128 to 200 bytes...\n");
    void *p1_new = arena_realloc(&arena, p1, 200);
    printf("[REALLOC] New p1 address: %p (Same as old: %s)\n", 
           p1_new, (p1_new == p1) ? "YES (Smart Expand)" : "NO (Copy)");

    /* Test Large Allocation (Mmap Bypass) */
    size_t large_size = 256 * 1024; // 256KB (> 128KB threshold)
    printf("\n[ALLOC] Requesting Large Block (%zu bytes)...\n", large_size);
    void *large_p = arena_alloc(&arena, large_size);
    printf("[ALLOC] Large Block: %p (Direct Mmap)\n", large_p);

    /* Test Heap Integrity */
    printf("\n--- Final Integrity Check ---\n");
    if (arena_check(&arena) == 0) {
        printf("[SUCCESS] Allocator state is healthy.\n");
    }

    /* Cleanup */
    arena_free(&arena, p1_new);
    arena_free(&arena, p3);
    arena_free(&arena, large_p);
    
    arena_destroy(&arena);
    printf("\n--- Arena Destroyed ---\n");

    return 0;
}
