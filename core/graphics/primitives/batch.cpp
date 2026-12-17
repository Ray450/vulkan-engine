#include "batch.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

Batch batch_create(Arena* arena, size_t maxVerts, size_t maxIndices) {
    if (!arena) {
        arena = &g_scratchArena;
    }
    if (maxVerts == 0 || maxIndices == 0) {
        LOG_FATAL("batch_create: invalid capacity (maxVerts=%zu, maxIndices=%zu)",
                  maxVerts, maxIndices);
    }
    Vertex* verts = (Vertex*)arena_alloc(arena, maxVerts * sizeof(Vertex));
    uint16_t* indices = (uint16_t*)arena_alloc(arena, maxIndices * sizeof(uint16_t));
    if (!verts || !indices) {
        LOG_FATAL("batch_create: failed to allocate %zu verts and %zu indices from arena",
                  maxVerts, maxIndices);
    }
    Batch b;
    b.vertices     = verts;
    b.indices      = indices;
    b.vertexCount  = 0;
    b.indexCount   = 0;
    b.maxVertices  = maxVerts;
    b.maxIndices   = maxIndices;
    b.transform    = mat4_identity();
    b.hasTransform = false;
    return b;
}

void batch_clear(Batch* batch) {
    if (!batch) return;
    batch->vertexCount  = 0;
    batch->indexCount   = 0;
    batch->transform    = mat4_identity();
    batch->hasTransform = false;
}

void batch_set_transform(Batch* batch, struct mat4 transform) {
    if (!batch) return;
    batch->transform    = transform;
    batch->hasTransform = true;
}

void batch_reset_transform(Batch* batch) {
    if (!batch) return;
    batch->transform    = mat4_identity();
    batch->hasTransform = false;
}

void batch_push(Batch* batch, const Vertex* vertices, int vertexCount, const uint16_t* indices, int indexCount) {
    if (!batch) {
        LOG_FATAL("batch_push: batch is NULL");
    }
    if (!batch->vertices || !batch->indices) {
        LOG_ERROR("batch_push: buffer pointers are NULL");
        return;
    }
    if (!vertices || !indices || vertexCount <= 0 || indexCount <= 0) {
        return;
    }

    if (batch->vertexCount + vertexCount > batch->maxVertices ||
        batch->indexCount  + indexCount  > batch->maxIndices) {
        LOG_ERROR("batch_push capacity exceeded: verts=%zu/%zu, indices=%zu/%zu",
                  batch->vertexCount + vertexCount, batch->maxVertices,
                  batch->indexCount + indexCount, batch->maxIndices);
        return;
    }

    uint16_t baseVertex = (uint16_t)batch->vertexCount;

    // 1. Copy vertices (transforming only if active)
    if (batch->hasTransform) {
        for (int i = 0; i < vertexCount; i++) {
            Vertex v = vertices[i];
            v.pos    = mat4_mul_vec3(batch->transform, v.pos);
            v.normal = mat4_mul_vec3_normal(batch->transform, v.normal);
            batch->vertices[baseVertex + i] = v;
        }
    } else {
        memcpy(&batch->vertices[baseVertex], vertices, vertexCount * sizeof(Vertex));
    }
    batch->vertexCount += vertexCount;

    // 2. Copy and re-base indices
    for (int i = 0; i < indexCount; i++) {
        batch->indices[batch->indexCount + i] = (uint16_t)(baseVertex + indices[i]);
    }
    batch->indexCount += indexCount;
}
