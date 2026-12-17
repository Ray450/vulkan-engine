#include "../memory/dynamic_allocator.h"
#include <stdlib.h>
#include <string.h>
#include "../logger.h"
#include "safe_memory.h"

#define ALIGNMENT 16
static size_t align_up(size_t n) {
    return (n + (ALIGNMENT - 1)) & ~(size_t)(ALIGNMENT - 1);
}

void dynamic_allocator_init(DynamicAllocator* alloc, size_t capacityBytes) {
    alloc->base     = (unsigned char*)safe_malloc(capacityBytes);
    if (!alloc->base) {
        LOG_FATAL("DynamicAllocator failed to reserve %zu bytes from OS.", capacityBytes);
    }
    alloc->capacity = capacityBytes;

    // The whole reserved block starts life as one big free DynBlock.
    DynBlock* firstBlock = (DynBlock*)alloc->base;
    firstBlock->size = capacityBytes - sizeof(DynBlock);
    firstBlock->free = true;
    firstBlock->next = nullptr;
    firstBlock->prev = nullptr;

    alloc->head = firstBlock;
    LOG_INFO("DynamicAllocator initialized with capacity: %zu bytes (%.2f MB, %.2f GB)", capacityBytes, (double)capacityBytes / (1024.0 * 1024.0), (double)capacityBytes / (1024.0 * 1024.0 * 1024.0));
}

void* dynamic_allocator_alloc(DynamicAllocator* alloc, size_t bytes) {
    bytes = align_up(bytes);

    DynBlock* block = alloc->head;
    while (block != nullptr) {
        if (block->free && block->size >= bytes) {
            // If there's enough leftover room to form a separate free
            // block (header + at least a few usable bytes), split this
            // block instead of handing out more memory than was asked for.
            size_t remaining = block->size - bytes;
            if (remaining > sizeof(DynBlock)) {
                unsigned char* splitAddress = (unsigned char*)(block + 1) + bytes;
                DynBlock* newBlock = (DynBlock*)splitAddress;
                newBlock->size = remaining - sizeof(DynBlock);
                newBlock->free = true;
                newBlock->next = block->next;
                newBlock->prev = block;

                if (block->next) block->next->prev = newBlock;
                block->next = newBlock;
                block->size = bytes;
            }

            block->free = false;
            //LOG_DEBUG("DynamicAllocator allocating %zu bytes", bytes);
            return (void*)(block + 1); // usable memory starts right after the header
        }
        block = block->next;
    }

    LOG_FATAL("DynamicAllocator Out Of Memory! Failed to find a free block large enough for %zu bytes.", bytes);
    return nullptr; // no free block was big enough
}

void* dynamic_allocator_calloc(DynamicAllocator* alloc, size_t bytes) {
    // LOG_DEBUG("DynamicAllocator calloc %zu bytes", bytes);
    void* ptr = dynamic_allocator_alloc(alloc, bytes);
    if (ptr) {
        safe_memset(ptr, bytes, 0, bytes);
    }
    return ptr;
}

void dynamic_allocator_free(DynamicAllocator* alloc, void* ptr) {
    if (!ptr) return;

    if ((unsigned char*)ptr < alloc->base || (unsigned char*)ptr >= alloc->base + alloc->capacity) {
        LOG_FATAL("DynamicAllocator Free Error! Pointer %p is out of bounds.", ptr);
    }

    DynBlock* block = (DynBlock*)ptr - 1;

    if (block->free) {
        LOG_FATAL("DynamicAllocator Double Free Error! Pointer %p is already freed.", ptr);
    }

    // LOG_DEBUG("DynamicAllocator freeing memory at address: %p", ptr);
    block->free = true;

    // Merge with the next block in memory, if it's also free.
    if (block->next && block->next->free) {
        // LOG_DEBUG("DynamicAllocator merged adjacent free blocks.");
        DynBlock* next = block->next;
        block->size += sizeof(DynBlock) + next->size;
        block->next = next->next;
        if (next->next) next->next->prev = block;
    }

    // Merge with the previous block in memory, if it's also free.
    if (block->prev && block->prev->free) {
        // LOG_DEBUG("DynamicAllocator merged adjacent free blocks.");
        DynBlock* prev = block->prev;
        prev->size += sizeof(DynBlock) + block->size;
        prev->next = block->next;
        if (block->next) block->next->prev = prev;
    }
}

void* dynamic_allocator_realloc(DynamicAllocator* alloc, void* ptr, size_t new_size) {
    // LOG_DEBUG("DynamicAllocator reallocating memory at address: %p to %zu bytes", ptr, new_size);
    if (new_size == 0) {
        dynamic_allocator_free(alloc, ptr);
        return nullptr;
    }
    if (!ptr) {
        return dynamic_allocator_alloc(alloc, new_size);
    }
    
    DynBlock* block = (DynBlock*)ptr - 1;
    if (block->size >= new_size) {
        return ptr; // already big enough
    }
    
    void* new_ptr = dynamic_allocator_alloc(alloc, new_size);
    if (new_ptr) {
        safe_memcpy(new_ptr, new_size, ptr, block->size); // copy old data
        dynamic_allocator_free(alloc, ptr);
    } else {
        LOG_FATAL("DynamicAllocator Out Of Memory! Failed to reallocate block at %p to %zu bytes.", ptr, new_size);
    }
    return new_ptr;
}

void dynamic_allocator_destroy(DynamicAllocator* alloc) {
    LOG_INFO("DynamicAllocator destroyed. Releasing %zu bytes to OS.", alloc->capacity);
    safe_free(alloc->base);
    alloc->base     = nullptr;
    alloc->capacity = 0;
    alloc->head     = nullptr;
}

void dynamic_allocator_print_usage(DynamicAllocator* alloc, const char* name) {
    if (!alloc) return;
    size_t usedBytes = 0;
    size_t freeBytes = 0;
    DynBlock* block = alloc->head;
    while (block) {
        if (block->free) {
            freeBytes += block->size;
        } else {
            usedBytes += block->size;
        }
        block = block->next;
    }
    LOG_INFO("[%s] Usage: %zu bytes used (%.2f MB), %zu bytes free (%.2f MB) (Total Capacity: %zu bytes, %.2f MB)", name, usedBytes, (double)usedBytes / (1024.0 * 1024.0), freeBytes, (double)freeBytes / (1024.0 * 1024.0), alloc->capacity, (double)alloc->capacity / (1024.0 * 1024.0));
}
