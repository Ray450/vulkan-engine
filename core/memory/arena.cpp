#include "../memory/arena.h"
#include <stdlib.h>
#include <string.h>
#include "../logger.h"
#include "safe_memory.h"

void arena_init(Arena* arena, size_t capacityBytes, DynamicAllocator* parentAllocator) {
    arena->parent_allocator = parentAllocator;
    if (parentAllocator) {
        arena->base = (unsigned char*)dynamic_allocator_alloc(parentAllocator, capacityBytes);
    } else {
        arena->base = (unsigned char*)safe_malloc(capacityBytes);
    }
    
    if (!arena->base) {
        LOG_FATAL("Arena failed to allocate %zu bytes during initialization.", capacityBytes);
    }
    arena->offset   = 0;
    arena->capacity = capacityBytes;
    LOG_INFO("Arena initialized with capacity: %zu bytes (%.2f MB, %.2f GB)", capacityBytes, (double)capacityBytes / (1024.0 * 1024.0), (double)capacityBytes / (1024.0 * 1024.0 * 1024.0));
}

void* arena_alloc(Arena* arena, size_t bytes) {
    if (arena->offset + bytes > arena->capacity) {
        LOG_FATAL("Arena Out Of Memory! Requested %zu bytes, but only %zu bytes remaining out of %zu.", bytes, arena->capacity - arena->offset, arena->capacity);
        return nullptr; // arena is full
    }
    // LOG_DEBUG("Arena allocating %zu bytes (Current offset: %zu / %zu)", bytes, arena->offset, arena->capacity);
    void* ptr = arena->base + arena->offset;
    arena->offset += bytes;
    return ptr;
}

void arena_reset(Arena* arena) {
    arena->offset = 0;
}

void arena_destroy(Arena* arena) {
    LOG_INFO("Arena destroyed. Releasing %zu bytes.", arena->capacity);
    if (arena->parent_allocator) {
        dynamic_allocator_free(arena->parent_allocator, arena->base);
    } else {
        safe_free(arena->base);
    }
    arena->base     = nullptr;
    arena->offset   = 0;
    arena->capacity = 0;
    arena->parent_allocator = nullptr;
}

void arena_print_usage(Arena* arena, const char* name) {
    LOG_INFO("[%s] Usage: %zu bytes used (%.2f MB), %zu bytes free (%.2f MB) (Total Capacity: %zu bytes, %.2f MB)", name, arena->offset, (double)arena->offset / (1024.0 * 1024.0), arena->capacity - arena->offset, (double)(arena->capacity - arena->offset) / (1024.0 * 1024.0), arena->capacity, (double)arena->capacity / (1024.0 * 1024.0));
}
