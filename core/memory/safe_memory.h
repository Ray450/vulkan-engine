#ifndef SAFE_MEMORY_H
#define SAFE_MEMORY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Safely copies data, verifying it does not exceed the destination's explicitly provided capacity.
void safe_memcpy(void* dest, size_t dest_capacity, const void* src, size_t copy_size);

// Safely moves overlapping data, verifying bounds.
void safe_memmove(void* dest, size_t dest_capacity, const void* src, size_t move_size);

// Safely fills memory, verifying bounds.
void safe_memset(void* dest, size_t dest_capacity, int value, size_t size);

// Safely allocates memory, logging FATAL on failure.
void* safe_malloc(size_t size);

// Safely allocates zero-initialized memory, logging FATAL on failure.
void* safe_calloc(size_t num, size_t size);

// Safely frees memory, ignoring NULL pointers.
void safe_free(void* ptr);

#ifdef __cplusplus
}
#endif

#endif // SAFE_MEMORY_H
