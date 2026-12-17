#include "point_batch.h"

static inline struct Vec4 point_unpack_color(unsigned int color) {
    float r = ((color >> 16) & 0xFF) / 255.0f;
    float g = ((color >>  8) & 0xFF) / 255.0f;
    float b = ((color >>  0) & 0xFF) / 255.0f;
    float a = ((color >> 24) & 0xFF) / 255.0f;
    if (a == 0.0f) a = 1.0f;
    return (struct Vec4){r, g, b, a};
}

PointBatch point_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices) {
    PointBatch batch;
    batch.batch = batch_create(arena, maxVerts, maxIndices);
    return batch;
}

void point_batch_clear(PointBatch* batch) {
    if (batch) {
        batch_clear(&batch->batch);
    }
}

void point_batch_render_point(PointBatch* batch, float x, float y, float z,
                              float size, float r, float g, float b, float a,
                              PointShape shape) {
    if (!batch) {
        LOG_FATAL("point_batch_render_point: batch is NULL");
    }
    Vertex pointVert = {
        {x, y, z},
        {r, g, b, a},
        {size, (float)shape},
        {0.0f, 0.0f, 0.0f},
        0
    };
    uint16_t pointIndex = 0;
    batch_push(&batch->batch, &pointVert, 1, &pointIndex, 1);
}

void point_batch_render_point(PointBatch* batch, struct Vec3 pos, float size,
                              unsigned int color, PointShape shape) {
    struct Vec4 c = point_unpack_color(color);
    point_batch_render_point(batch, pos.x, pos.y, pos.z, size, c.x, c.y, c.z, c.w, shape);
}

void point_batch_render_point(PointBatch* batch, struct Vec2 pos, float size,
                              unsigned int color, PointShape shape) {
    struct Vec4 c = point_unpack_color(color);
    point_batch_render_point(batch, pos.x, pos.y, 0.0f, size, c.x, c.y, c.z, c.w, shape);
}

void point_batch_render_points(PointBatch* batch, const struct Vec3* points, int count,
                               float size, unsigned int color, PointShape shape) {
    if (!batch || !points || count <= 0) return;
    struct Vec4 c = point_unpack_color(color);
    for (int i = 0; i < count; i++) {
        point_batch_render_point(batch, points[i].x, points[i].y, points[i].z,
                                 size, c.x, c.y, c.z, c.w, shape);
    }
}

void point_batch_render_points_2d(PointBatch* batch, const struct Vec2* points, int count,
                                  float size, unsigned int color, PointShape shape) {
    if (!batch || !points || count <= 0) return;
    struct Vec4 c = point_unpack_color(color);
    for (int i = 0; i < count; i++) {
        point_batch_render_point(batch, points[i].x, points[i].y, 0.0f,
                                 size, c.x, c.y, c.z, c.w, shape);
    }
}

