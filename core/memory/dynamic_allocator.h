#ifndef DYNAMIC_ALLOCATOR_H
#define DYNAMIC_ALLOCATOR_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// A free-list allocator: unlike an Arena, individual allocations can be
// freed in any order, at any time, independent of one another. This costs
// more per call (searching for a free block, merging neighbors on free)
// than an Arena's simple bump pointer -- but it's the right tool when
// different pieces of data have independent, unpredictable lifetimes,
// e.g. audio voices that each start and stop on their own schedule.

typedef struct DynBlock {
    size_t size;             // usable bytes in this block (not including this header)
    bool   free;
    struct DynBlock* next;   // next block by address (may be free or in use)
    struct DynBlock* prev;   // previous block by address, used for merging on free
} DynBlock;

typedef struct {
    unsigned char* base;
    size_t capacity;
    DynBlock* head;          // first block in the arena, in address order
} DynamicAllocator;

// Reserves `capacityBytes` once, up front. Call once at startup.
void dynamic_allocator_init(DynamicAllocator* alloc, size_t capacityBytes);

// Finds a free block big enough for `bytes` (first-fit search), splits
// it if there's leftover room, and returns a pointer to the usable
// memory. Returns nullptr if no free block is large enough.
void* dynamic_allocator_alloc(DynamicAllocator* alloc, size_t bytes);

// Same as dynamic_allocator_alloc, but zero-initializes the returned
// memory first (mirrors the standard malloc/calloc relationship).
void* dynamic_allocator_calloc(DynamicAllocator* alloc, size_t bytes);

// Reallocates the given pointer to the new size, copying data over if needed.
// Returns the new pointer (or the original if large enough).
void* dynamic_allocator_realloc(DynamicAllocator* alloc, void* ptr, size_t new_size);

// Marks the block containing `ptr` as free again, and merges it with
// its neighbors in memory if they are also free (this is what keeps
// fragmentation from building up over many alloc/free cycles).
void dynamic_allocator_free(DynamicAllocator* alloc, void* ptr);

// Releases the entire underlying block. Call once at shutdown.
void dynamic_allocator_destroy(DynamicAllocator* alloc);

// Prints current usage statistics (free space vs allocated space)
void dynamic_allocator_print_usage(DynamicAllocator* alloc, const char* name);

#ifdef __cplusplus
}
#endif

#endif // DYNAMIC_ALLOCATOR_H
