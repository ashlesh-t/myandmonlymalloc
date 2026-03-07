#include <stdio.h>
#include <assert.h>
#include <stdint.h>
#include "arena.h"

void test_alignment() {
    printf("Running: test_alignment (16-byte)...\n");
    Arena arena;
    assert(arena_init(&arena, 1024 * 64, 16) == 0);
    
    void *p1 = arena_alloc(&arena, 5);
    void *p2 = arena_alloc(&arena, 17);
    void *p3 = arena_alloc(&arena, 1);
    
    assert((uintptr_t)p1 % 16 == 0);
    assert((uintptr_t)p2 % 16 == 0);
    assert((uintptr_t)p3 % 16 == 0);
    
    assert(arena_check(&arena) == 0);
    arena_destroy(&arena);
    printf("Passed: test_alignment\n\n");
}

void test_forward_coalesce() {
    printf("Running: test_forward_coalesce...\n");
    Arena arena;
    assert(arena_init(&arena, 1024 * 64, 8) == 0);
    
    void *p1 = arena_alloc(&arena, 128);
    void *p2 = arena_alloc(&arena, 128);
    void *p3 = arena_alloc(&arena, 128);
    
    /* Order: Free 2, then Free 1 (1 should merge forward into 2) */
    arena_free(&arena, p2);
    arena_free(&arena, p1);
    
    assert(arena_check(&arena) == 0);
    arena_destroy(&arena);
    printf("Passed: test_forward_coalesce\n\n");
}

void test_backward_coalesce() {
    printf("Running: test_backward_coalesce...\n");
    Arena arena;
    assert(arena_init(&arena, 1024 * 64, 8) == 0);
    
    void *p1 = arena_alloc(&arena, 128);
    void *p2 = arena_alloc(&arena, 128);
    void *p3 = arena_alloc(&arena, 128);
    
    /* Order: Free 1, then Free 2 (2 should merge backward into 1) */
    arena_free(&arena, p1);
    arena_free(&arena, p2);
    
    assert(arena_check(&arena) == 0);
    arena_destroy(&arena);
    printf("Passed: test_backward_coalesce\n\n");
}

void test_bridge_coalesce() {
    printf("Running: test_bridge_coalesce (L + M + R)...\n");
    Arena arena;
    assert(arena_init(&arena, 1024 * 64, 8) == 0);
    
    void *p1 = arena_alloc(&arena, 128);
    void *p2 = arena_alloc(&arena, 128); // The bridge
    void *p3 = arena_alloc(&arena, 128);
    void *p4 = arena_alloc(&arena, 128);
    (void)p4; // Suppress unused warning
    
    /* Order: Free 1, Free 3, then Free 2 (2 should merge with both 1 and 3) */
    arena_free(&arena, p1);
    arena_free(&arena, p3);
    printf("Before bridge merge:\n");
    arena_check(&arena);
    
    arena_free(&arena, p2);
    printf("After bridge merge:\n");
    
    assert(arena_check(&arena) == 0);
    arena_destroy(&arena);
    printf("Passed: test_bridge_coalesce\n\n");
}

int main() {
    test_alignment();
    test_forward_coalesce();
    test_backward_coalesce();
    test_bridge_coalesce();
    
    printf("ALL COALESCE TESTS PASSED!\n");
    return 0;
}
