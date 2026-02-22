#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>

static size_t page_size = 0;

// This is kind of singleton-like, but it simplifies the implementation and is sufficient for our use case.
size_t pages_page_size(void){
    if (page_size == 0) {
        page_size = (size_t)sysconf(_SC_PAGESIZE);
    }
    return page_size;
}

static size_t align_to_page(size_t size) {
    size_t ps = pages_page_size();
    return (size + ps - 1) & ~(ps - 1);
}

void *pages_request(size_t size){
    size_t aligned = align_to_page(size);
    void  *ptr = mmap(NULL,
                      aligned,
                      PROT_READ | PROT_WRITE,
                      MAP_ANONYMOUS | MAP_PRIVATE,
                      -1, 0);
    if (ptr == MAP_FAILED) {
        return NULL;
    }
    return ptr;
}

void pages_release(void *ptr, size_t size){
    if (ptr == NULL || size == 0) {
        return;
    }
    size_t aligned = align_to_page(size);
    munmap(ptr, aligned);
}