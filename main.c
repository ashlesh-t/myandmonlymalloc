#include <stdio.h>
#include "myandonlymalloc.h"
#include "pages.h"

int main(void) {

    void *p = pages_request(5000);
    printf("Allocated raw page at %p\n", p);
    pages_release(p, 5000);

    Allocator *alloc = allocator_create();
    if (!alloc) {
        printf("Allocator creation failed\n");
        return 1;
    }

    for (int i = 0; i < 100; i++) {
        void *ptr = allocator_alloc(alloc, i);
        if (i % 2 == 0)
            allocator_free(alloc, ptr);
    }

    for (int i = 1; i <= 4; i++) {
        void *ptr = allocator_alloc(alloc, i * 10);
        printf("Request %d -> %p\n", i * 10, ptr);
    }

    char *root = allocator_alloc(alloc, 26);
    if (root) {
        for (int i = 0; i < 26; i++)
            root[i] = 'A' + i;
    }

    allocator_dump_allocated(alloc);
    allocator_destroy(alloc);

    return 0;
}