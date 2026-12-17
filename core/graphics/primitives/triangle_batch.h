#ifndef TRIANGLE_BATCH_H
#define TRIANGLE_BATCH_H

#include "batch.h"
#include "atlas.h"

typedef struct TriangleBatch {
    Batch  batch;
    Atlas* atlas;
} TriangleBatch;

// Lifecycle (Pure CPU Geometry Builder)
TriangleBatch triangle_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices, Atlas* atlas);
void          triangle_batch_clear(TriangleBatch* batch);

// Active Transform Control
void          triangle_batch_set_transform(TriangleBatch* batch, struct mat4 transform);
void          triangle_batch_reset_transform(TriangleBatch* batch);

// Raw Triangle Push
void          triangle_batch_push(TriangleBatch* batch, const Vertex* vertices, int vertexCount, 
                                  const uint16_t* indices, int indexCount);

void triangle_batch_render_thick_line(TriangleBatch* batch, struct Vec3 p0, struct Vec3 p1, 
                                      float thickness, struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_thick_line_strip(TriangleBatch* batch, const struct Vec3* points, int pointCount, 
                                            float thickness, struct Vec4 color, AtlasRegion reg);

// 2D & Procedural Geometry
void triangle_batch_render_triangle(TriangleBatch* batch, const Vertex* v0, const Vertex* v1, const Vertex* v2);
void triangle_batch_render_triangle(TriangleBatch* batch, struct Vec3 p0, struct Vec3 p1, struct Vec3 p2, 
                                    struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_quad(TriangleBatch* batch, struct Vec3 offset, const struct Vec3 p[4], 
                                struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_rectangle(TriangleBatch* batch, struct Vec3 pos, struct Vec2 size, 
                                     struct Vec4 color, AtlasRegion reg);

void triangle_batch_render_polygon(TriangleBatch* batch, struct Vec3 pos, float radius, int sides, 
                                   float rotationDegrees, struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_circle(TriangleBatch* batch, struct Vec3 pos, float radius, 
                                  struct Vec4 color, AtlasRegion reg, int segments);

#ifdef __cplusplus
static inline void triangle_batch_render_polygon(TriangleBatch* batch, struct Vec2 pos, float radius, int sides, 
                                                 float rotationDegrees, struct Vec4 color, AtlasRegion reg) {
    triangle_batch_render_polygon(batch, (struct Vec3){pos.x, pos.y, 0.0f}, radius, sides, rotationDegrees, color, reg);
}
static inline void triangle_batch_render_circle(TriangleBatch* batch, struct Vec2 pos, float radius, 
                                                struct Vec4 color, AtlasRegion reg, int segments = 24) {
    triangle_batch_render_circle(batch, (struct Vec3){pos.x, pos.y, 0.0f}, radius, color, reg, segments);
}
static inline void triangle_batch_render_quad(TriangleBatch* batch, struct Vec2 offset, const struct Vec2 p[4], 
                                              struct Vec4 color, AtlasRegion reg) {
    if (!p) return;
    struct Vec3 p3[4] = {
        { p[0].x, p[0].y, 0.0f },
        { p[1].x, p[1].y, 0.0f },
        { p[2].x, p[2].y, 0.0f },
        { p[3].x, p[3].y, 0.0f }
    };
    triangle_batch_render_quad(batch, (struct Vec3){offset.x, offset.y, 0.0f}, p3, color, reg);
}
static inline void triangle_batch_render_rectangle(TriangleBatch* batch, struct Vec2 pos, struct Vec2 size, 
                                                   struct Vec4 color, AtlasRegion reg) {
    triangle_batch_render_rectangle(batch, (struct Vec3){pos.x, pos.y, 0.0f}, size, color, reg);
}
static inline void triangle_batch_render_triangle(TriangleBatch* batch, struct Vec2 p0, struct Vec2 p1, struct Vec2 p2,
                                                  struct Vec4 color, AtlasRegion reg) {
    triangle_batch_render_triangle(batch, (struct Vec3){p0.x, p0.y, 0.0f}, 
                                          (struct Vec3){p1.x, p1.y, 0.0f}, 
                                          (struct Vec3){p2.x, p2.y, 0.0f}, color, reg);
}
static inline void triangle_batch_render_thick_line(TriangleBatch* batch, struct Vec2 p0, struct Vec2 p1, 
                                                    float thickness, struct Vec4 color, AtlasRegion reg) {
    triangle_batch_render_thick_line(batch, (struct Vec3){p0.x, p0.y, 0.0f}, (struct Vec3){p1.x, p1.y, 0.0f}, thickness, color, reg);
}
#endif

// 3D Procedural Shapes
void triangle_batch_render_cube(TriangleBatch* batch, struct Vec3 pos, struct Vec3 size, 
                                struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_pyramid(TriangleBatch* batch, struct Vec3 pos, float size, 
                                   struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_cone(TriangleBatch* batch, struct Vec3 pos, float radius, float height, 
                                int segments, struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_sphere(TriangleBatch* batch, struct Vec3 pos, float radius, 
                                  int rings, int sectors, struct Vec4 color, AtlasRegion reg);
void triangle_batch_render_torus(TriangleBatch* batch, struct Vec3 pos, float majorRadius, float minorRadius, 
                                 int majorSegments, int minorSegments, struct Vec4 color, AtlasRegion reg);

// Model & Mesh Submissions
void triangle_batch_render_mesh(TriangleBatch* batch, struct Vec3 pos,
                                const Vertex* srcVertices, int srcVertexCount,
                                const uint16_t* srcIndices, int srcIndexCount,
                                struct Vec4 color, AtlasRegion reg);

// Text Rendering (Glyph Quads)
void triangle_batch_render_text(TriangleBatch* batch, int fontIndex, const char* text, 
                                struct Vec3 pos, float scale, struct Vec4 color);

#endif // TRIANGLE_BATCH_H
