#ifndef MY_AND_ONLY_MALLOC_H
#define MY_AND_ONLY_MALLOC_H

#include <stddef.h>
typedef struct Allocator Allocator;

Allocator *allocator_create(void);
void allocator_destroy(Allocator *);

void *allocator_alloc(Allocator *, size_t);
void allocator_free(Allocator *, void *);
void allocator_dump_allocated(Allocator *);

#endif /* MY_AND_ONLY_MALLOC_H */