#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>
#include "dynamic_allocator.h"

// A linear (bump-pointer) allocator: one pre-reserved block of memory,
// a running offset, and no per-item free — only a full reset.
//
// Two instances are all this engine needs:
//   - a frame arena, reset once per frame (replaces batchVertexCount-style
//     counters for any subsystem that rebuilds its data every frame)
//   - a permanent arena, never reset (replaces staticVertexCount-style
//     counters for anything built once and kept for the program's lifetime)
typedef struct {
    unsigned char* base;
    size_t offset;
    size_t capacity;
    DynamicAllocator* parent_allocator;
} Arena;

// Reserves `capacityBytes` once, up front. Call once at startup per arena.
void arena_init(Arena* arena, size_t capacityBytes, DynamicAllocator* parentAllocator);

// Bump-allocates `bytes` from the arena. Returns nullptr if the arena is full.
void* arena_alloc(Arena* arena, size_t bytes);

// Wipes every allocation made since the last reset (or since arena_init).
// This does NOT free the underlying block — it just moves the offset back
// to zero, so the next arena_alloc reuses the same memory.
void arena_reset(Arena* arena);

// Releases the arena's underlying block. Call once at shutdown.
void arena_destroy(Arena* arena);

// Prints current usage and capacity to the logger
void arena_print_usage(Arena* arena, const char* name);

// Global scratchpad arena initialized during core startup
extern Arena g_scratchArena;

#endif // ARENA_H
