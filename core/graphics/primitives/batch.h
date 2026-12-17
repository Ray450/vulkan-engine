#ifndef BATCH_H
#define BATCH_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "../vulkan/vk_renderer.h"
#include "../../memory/arena.h"
#include "../../logger.h"

#ifndef MAX_SHAPE_VERTS
#define MAX_SHAPE_VERTS   65536
#endif

#ifndef MAX_SHAPE_INDICES
#define MAX_SHAPE_INDICES 65536
#endif

// ============================================================================
// Core Pure CPU Geometry Batch Data Structure
// ============================================================================

typedef struct Batch {
    Vertex*     vertices;
    uint16_t*   indices;
    size_t      vertexCount;
    size_t      indexCount;
    size_t      maxVertices;
    size_t      maxIndices;
    struct mat4 transform;
    bool        hasTransform;
} Batch;

// Unified CPU Geometry Batch Constructor (allocates storage from arena, defaults to g_scratchArena if NULL)
Batch batch_create(Arena* arena, size_t maxVerts, size_t maxIndices);

// Clear geometry counters
void  batch_clear(Batch* batch);

// Active transform state for incoming geometry
void  batch_set_transform(Batch* batch, struct mat4 transform);
void  batch_reset_transform(Batch* batch);

// Append geometry and rebase indices
void  batch_push(Batch* batch, const Vertex* vertices, int vertexCount, 
                 const uint16_t* indices, int indexCount);

#endif // BATCH_H
