#include "line_batch.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

LineBatch line_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices) {
    LineBatch batch;
    batch.batch = batch_create(arena, maxVerts, maxIndices);
    return batch;
}

void line_batch_clear(LineBatch* batch) {
    if (batch) {
        batch_clear(&batch->batch);
    }
}

void line_batch_render_line(LineBatch* batch, float x0, float y0, float z0, 
                            float x1, float y1, float z1, 
                            float r, float g, float b, float a) {
    if (!batch) {
        LOG_FATAL("line_batch_render_line: batch is NULL");
    }
    Vertex lineVerts[2];
    lineVerts[0] = (Vertex){ {x0, y0, z0}, {r, g, b, a}, {0,0}, {0,0,0}, 0 };
    lineVerts[1] = (Vertex){ {x1, y1, z1}, {r, g, b, a}, {0,0}, {0,0,0}, 0 };
    uint16_t lineIndices[2] = { 0, 1 };
    batch_push(&batch->batch, lineVerts, 2, lineIndices, 2);
}

void line_batch_render_line(LineBatch* batch, struct Vec3 p0, struct Vec3 p1, unsigned int color) {
    float r = ((color >> 16) & 0xFF) / 255.0f;
    float g = ((color >>  8) & 0xFF) / 255.0f;
    float b = ((color >>  0) & 0xFF) / 255.0f;
    float a = ((color >> 24) & 0xFF) / 255.0f;
    if (a == 0.0f) a = 1.0f;
    line_batch_render_line(batch, p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, r, g, b, a);
}

void line_batch_render_line(LineBatch* batch, struct Vec2 p0, struct Vec2 p1, unsigned int color) {
    line_batch_render_line(batch, (struct Vec3){p0.x, p0.y, 0.0f}, (struct Vec3){p1.x, p1.y, 0.0f}, color);
}
