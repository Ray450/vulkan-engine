#ifndef LINE_BATCH_H
#define LINE_BATCH_H

#include "batch.h"

typedef struct LineBatch {
    Batch batch;
} LineBatch;

// Lifecycle (Pure CPU Geometry Builder)
LineBatch line_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices);
void      line_batch_clear(LineBatch* batch);

// Line Primitives
void line_batch_render_line(LineBatch* batch, float x0, float y0, float z0, 
                            float x1, float y1, float z1, 
                            float r, float g, float b, float a);

void line_batch_render_line(LineBatch* batch, struct Vec3 p0, struct Vec3 p1, unsigned int color);
void line_batch_render_line(LineBatch* batch, struct Vec2 p0, struct Vec2 p1, unsigned int color);

#endif // LINE_BATCH_H
