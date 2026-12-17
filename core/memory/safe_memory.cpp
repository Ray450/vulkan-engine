#include "safe_memory.h"
#include "../logger.h"
#include <string.h>
#include <stdlib.h>

void safe_memcpy(void* dest, size_t dest_capacity, const void* src, size_t copy_size) {
    if (!dest || !src || copy_size == 0) return;
    if (copy_size > dest_capacity) {
        LOG_FATAL("Memory Overflow! safe_memcpy tried to copy %zu bytes into a %zu byte destination.", copy_size, dest_capacity);
    }
    memcpy(dest, src, copy_size);
}

void safe_memmove(void* dest, size_t dest_capacity, const void* src, size_t move_size) {
    if (!dest || !src || move_size == 0) return;
    if (move_size > dest_capacity) {
        LOG_FATAL("Memory Overflow! safe_memmove tried to move %zu bytes into a %zu byte destination.", move_size, dest_capacity);
    }
    memmove(dest, src, move_size);
}

void safe_memset(void* dest, size_t dest_capacity, int value, size_t size) {
    if (!dest || size == 0) return;
    if (size > dest_capacity) {
        LOG_FATAL("Memory Overflow! safe_memset tried to fill %zu bytes in a %zu byte destination.", size, dest_capacity);
    }
    memset(dest, value, size);
}

void* safe_malloc(size_t size) {
    if (size == 0) return NULL;
    void* ptr = malloc(size);
    if (!ptr) {
        LOG_FATAL("safe_malloc failed to allocate %zu bytes!", size);
    }
    return ptr;
}

void* safe_calloc(size_t num, size_t size) {
    if (num == 0 || size == 0) return NULL;
    void* ptr = calloc(num, size);
    if (!ptr) {
        LOG_FATAL("safe_calloc failed to allocate %zu elements of %zu bytes!", num, size);
    }
    return ptr;
}

void safe_free(void* ptr) {
    if (ptr) {
        free(ptr);
    }
}
