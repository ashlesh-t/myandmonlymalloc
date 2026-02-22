#ifndef PAGES_H
#define PAGES_H

#include <stddef.h>

void   *pages_request(size_t size);
void    pages_release(void *ptr, size_t size);
size_t  pages_page_size(void);

#endif