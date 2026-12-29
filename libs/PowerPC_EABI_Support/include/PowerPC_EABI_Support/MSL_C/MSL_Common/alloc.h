#ifndef _MSL_ALLOC_H
#define _MSL_ALLOC_H

#include <stddef.h>
#include <types.h>

void* malloc(size_t size);
void* calloc(size_t count, size_t size);
void* realloc(void* ptr, size_t size);
void free(void*);

#endif
