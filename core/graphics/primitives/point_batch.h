#ifndef POINT_BATCH_H
#define POINT_BATCH_H

#include "batch.h"

typedef enum PointShape {
    POINT_SHAPE_SQUARE = 0,
    POINT_SHAPE_CIRCLE = 1
} PointShape;

typedef struct PointBatch {
    Batch batch;
} PointBatch;

// Lifecycle (Pure CPU Geometry Builder)
PointBatch point_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices);
void       point_batch_clear(PointBatch* batch);

// Point Primitives
#ifdef __cplusplus
void point_batch_render_point(PointBatch* batch, float x, float y, float z,
                              float size, float r, float g, float b, float a,
                              PointShape shape = POINT_SHAPE_SQUARE);
void point_batch_render_point(PointBatch* batch, struct Vec3 pos, float size,
                              unsigned int color, PointShape shape = POINT_SHAPE_SQUARE);
void point_batch_render_point(PointBatch* batch, struct Vec2 pos, float size,
                              unsigned int color, PointShape shape = POINT_SHAPE_SQUARE);

// Bulk Array Helpers (Point Clouds / Particles / Vertices)
void point_batch_render_points(PointBatch* batch, const struct Vec3* points, int count,
                               float size, unsigned int color, PointShape shape = POINT_SHAPE_SQUARE);
void point_batch_render_points_2d(PointBatch* batch, const struct Vec2* points, int count,
                                  float size, unsigned int color, PointShape shape = POINT_SHAPE_SQUARE);
#else
void point_batch_render_point(PointBatch* batch, float x, float y, float z,
                              float size, float r, float g, float b, float a,
                              PointShape shape);
#endif

#endif // POINT_BATCH_H

