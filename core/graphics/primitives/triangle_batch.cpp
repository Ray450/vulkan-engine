#include "triangle_batch.h"
#define FONT_DATA_NO_GLOBALS
#include "font_data.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef PI
#define PI 3.14159265358979323846
#endif

#ifndef degreesToRadians
#define degreesToRadians(degrees) ((degrees) * (float)PI / 180.0f)
#endif

// ============================================================================
// Lifecycle & Draw
// ============================================================================

TriangleBatch triangle_batch_create(Arena* arena, size_t maxVerts, size_t maxIndices, Atlas* atlas) {
    TriangleBatch tb;
    tb.batch = batch_create(arena, maxVerts, maxIndices);
    tb.atlas = atlas;
    return tb;
}

void triangle_batch_clear(TriangleBatch* batch) {
    if (batch) {
        batch_clear(&batch->batch);
    }
}

void triangle_batch_set_transform(TriangleBatch* batch, struct mat4 transform) {
    if (!batch) return;
    batch_set_transform(&batch->batch, transform);
}

void triangle_batch_reset_transform(TriangleBatch* batch) {
    if (!batch) return;
    batch_reset_transform(&batch->batch);
}



// ============================================================================
// 2D & Procedural Geometry
// ============================================================================

void triangle_batch_render_triangle(TriangleBatch* batch, struct Vec3 p0, struct Vec3 p1, struct Vec3 p2, 
                                    struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;

    struct Vec3 normal = {
        (p1.y - p0.y) * (p2.z - p0.z) - (p1.z - p0.z) * (p2.y - p0.y),
        (p1.z - p0.z) * (p2.x - p0.x) - (p1.x - p0.x) * (p2.z - p0.z),
        (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x)
    };

    Vertex v[3] = {
        { p0, color, { reg.u0, reg.v0 }, normal, 0 },
        { p1, color, { reg.u1, reg.v0 }, normal, 0 },
        { p2, color, { (reg.u0 + reg.u1) * 0.5f, reg.v1 }, normal, 0 }
    };
    static const uint16_t idx[3] = { 0, 1, 2 };

    batch_push(&batch->batch, v, 3, idx, 3);
}

void triangle_batch_render_quad(TriangleBatch* batch, struct Vec3 offset, const struct Vec3 p[4], 
                                struct Vec4 color, AtlasRegion reg) {
    if (!batch || !p) return;

    struct Vec3 e1 = { p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z };
    struct Vec3 e2 = { p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z };
    struct Vec3 normal = {
        e1.y * e2.z - e1.z * e2.y,
        e1.z * e2.x - e1.x * e2.z,
        e1.x * e2.y - e1.y * e2.x
    };

    Vertex v[4] = {
        { {p[0].x + offset.x, p[0].y + offset.y, p[0].z + offset.z}, color, {reg.u0, reg.v0}, normal, 0 },
        { {p[1].x + offset.x, p[1].y + offset.y, p[1].z + offset.z}, color, {reg.u1, reg.v0}, normal, 0 },
        { {p[2].x + offset.x, p[2].y + offset.y, p[2].z + offset.z}, color, {reg.u1, reg.v1}, normal, 0 },
        { {p[3].x + offset.x, p[3].y + offset.y, p[3].z + offset.z}, color, {reg.u0, reg.v1}, normal, 0 }
    };
    static const uint16_t idx[6] = { 0, 1, 2,  2, 3, 0 };

    batch_push(&batch->batch, v, 4, idx, 6);
}

void triangle_batch_render_rectangle(TriangleBatch* batch, struct Vec3 pos, struct Vec2 size, 
                                     struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;

    float hw = size.x * 0.5f;
    float hh = size.y * 0.5f;

    float x0 = pos.x - hw;
    float y0 = pos.y - hh;
    float x1 = pos.x + hw;
    float y1 = pos.y + hh;
    float z  = pos.z;

    struct Vec3 normal = { 0.0f, 0.0f, 1.0f };

    Vertex v[4] = {
        { { x0, y0, z }, color, { reg.u0, reg.v0 }, normal, 0 },
        { { x1, y0, z }, color, { reg.u1, reg.v0 }, normal, 0 },
        { { x1, y1, z }, color, { reg.u1, reg.v1 }, normal, 0 },
        { { x0, y1, z }, color, { reg.u0, reg.v1 }, normal, 0 }
    };
    static const uint16_t idx[6] = { 0, 1, 2,  2, 3, 0 };

    batch_push(&batch->batch, v, 4, idx, 6);
}

void triangle_batch_render_polygon(TriangleBatch* batch, struct Vec3 pos, float radius, int sides, 
                                   float rotationDegrees, struct Vec4 color, AtlasRegion reg) {
    if (!batch || sides < 3 || radius <= 0.0f) return;
    if (sides > 64) sides = 64;

    Vertex verts[65];
    uint16_t indices[64 * 3];

    float centerU = (reg.u0 + reg.u1) * 0.5f;
    float centerV = (reg.v0 + reg.v1) * 0.5f;
    float du = (reg.u1 - reg.u0) * 0.5f;
    float dv = (reg.v1 - reg.v0) * 0.5f;

    verts[0] = (Vertex){ pos, color, {centerU, centerV}, {0.0f, 0.0f, 1.0f}, 0 };

    float radStep = 2.0f * (float)PI / (float)sides;
    float startRad = degreesToRadians(rotationDegrees);

    for (int i = 0; i < sides; i++) {
        float angle = startRad + (float)i * radStep;
        float c = cosf(angle), s = sinf(angle);
        verts[i + 1] = (Vertex){
            { pos.x + c * radius, pos.y + s * radius, pos.z },
            color,
            { centerU + c * du, centerV + s * dv },
            { 0.0f, 0.0f, 1.0f },
            0
        };

        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = (uint16_t)(i + 1);
        indices[i * 3 + 2] = (uint16_t)((i + 1 == sides) ? 1 : (i + 2));
    }

    batch_push(&batch->batch, verts, sides + 1, indices, sides * 3);
}

void triangle_batch_render_circle(TriangleBatch* batch, struct Vec3 pos, float radius, 
                                  struct Vec4 color, AtlasRegion reg, int segments) {
    triangle_batch_render_polygon(batch, pos, radius, segments, 0.0f, color, reg);
}

// ============================================================================
// Extruded Thick Lines
// ============================================================================

void triangle_batch_render_thick_line(TriangleBatch* batch, struct Vec3 p0, struct Vec3 p1, float thickness, 
                                      struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;

    struct Vec3 dir = { p1.x - p0.x, p1.y - p0.y, p1.z - p0.z };
    float len = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (len < 1e-5f) return;

    float halfThick = (thickness > 0.0f) ? (thickness * 0.5f) : 0.005f;

    struct Vec3 normal;
    if (fabsf(dir.z) < 1e-4f) {
        float inv = halfThick / len;
        normal = (struct Vec3){ -dir.y * inv, dir.x * inv, 0.0f };
    } else {
        struct Vec3 up = (fabsf(dir.y) < 0.9f * len) ? (struct Vec3){0.0f, 1.0f, 0.0f} : (struct Vec3){1.0f, 0.0f, 0.0f};
        struct Vec3 perp = {
            dir.y * up.z - dir.z * up.y,
            dir.z * up.x - dir.x * up.z,
            dir.x * up.y - dir.y * up.x
        };
        float plen = sqrtf(perp.x * perp.x + perp.y * perp.y + perp.z * perp.z);
        float s = (plen > 1e-5f) ? (halfThick / plen) : 0.0f;
        normal = (struct Vec3){ perp.x * s, perp.y * s, perp.z * s };
    }

    Vertex v[4] = {
        { {p0.x + normal.x, p0.y + normal.y, p0.z + normal.z}, color, {reg.u0, reg.v0}, {0.0f, 0.0f, 1.0f}, 0 },
        { {p0.x - normal.x, p0.y - normal.y, p0.z - normal.z}, color, {reg.u0, reg.v1}, {0.0f, 0.0f, 1.0f}, 0 },
        { {p1.x + normal.x, p1.y + normal.y, p1.z + normal.z}, color, {reg.u1, reg.v0}, {0.0f, 0.0f, 1.0f}, 0 },
        { {p1.x - normal.x, p1.y - normal.y, p1.z - normal.z}, color, {reg.u1, reg.v1}, {0.0f, 0.0f, 1.0f}, 0 }
    };
    static const uint16_t idx[6] = { 0, 1, 2,  2, 1, 3 };

    batch_push(&batch->batch, v, 4, idx, 6);
}

void triangle_batch_render_thick_line_strip(TriangleBatch* batch, const struct Vec3* points, int pointCount, 
                                            float thickness, struct Vec4 color, AtlasRegion reg) {
    if (!batch || !points || pointCount < 2) return;

    for (int i = 0; i < pointCount - 1; i++) {
        triangle_batch_render_thick_line(batch, points[i], points[i + 1], thickness, color, reg);
    }
}

// ============================================================================
// Model & Mesh Submissions
// ============================================================================

void triangle_batch_render_mesh(TriangleBatch* batch, struct Vec3 pos,
                                const Vertex* srcVertices, int srcVertexCount,
                                const uint16_t* srcIndices, int srcIndexCount,
                                struct Vec4 color, AtlasRegion reg) {
    if (!batch || !srcVertices || !srcIndices || srcVertexCount <= 0 || srcIndexCount <= 0) return;

    size_t temp_offset = g_scratchArena.offset;
    Vertex* tmpVerts = (Vertex*)arena_alloc(&g_scratchArena, (size_t)srcVertexCount * sizeof(Vertex));
    if (!tmpVerts) {
        LOG_ERROR("triangle_batch_render_mesh: failed to allocate %d scratch vertices", srcVertexCount);
        g_scratchArena.offset = temp_offset;
        return;
    }

    float du = reg.u1 - reg.u0;
    float dv = reg.v1 - reg.v0;

    for (int i = 0; i < srcVertexCount; i++) {
        Vertex v = srcVertices[i];

        v.pos.x += pos.x;
        v.pos.y += pos.y;
        v.pos.z += pos.z;

        if (v.color.a == 0.0f) {
            v.color = color;
        } else {
            v.color.r *= color.r;
            v.color.g *= color.g;
            v.color.b *= color.b;
            v.color.a *= color.a;
        }

        v.texCoord.x = reg.u0 + v.texCoord.x * du;
        v.texCoord.y = reg.v0 + v.texCoord.y * dv;

        tmpVerts[i] = v;
    }

    batch_push(&batch->batch, tmpVerts, srcVertexCount, srcIndices, srcIndexCount);
    g_scratchArena.offset = temp_offset;
}

// ============================================================================
// 3D Procedural Shapes
// ============================================================================

void triangle_batch_render_cube(TriangleBatch* batch, struct Vec3 pos, struct Vec3 size, 
                                struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;

    float hx = size.x * 0.5f;
    float hy = size.y * 0.5f;
    float hz = size.z * 0.5f;

    float x0 = pos.x - hx, x1 = pos.x + hx;
    float y0 = pos.y - hy, y1 = pos.y + hy;
    float z0 = pos.z - hz, z1 = pos.z + hz;

    // Unit normals for the 6 faces
    const struct Vec3 n_front  = {  0.0f,  0.0f,  1.0f };
    const struct Vec3 n_back   = {  0.0f,  0.0f, -1.0f };
    const struct Vec3 n_left   = { -1.0f,  0.0f,  0.0f };
    const struct Vec3 n_right  = {  1.0f,  0.0f,  0.0f };
    const struct Vec3 n_top    = {  0.0f,  1.0f,  0.0f };
    const struct Vec3 n_bottom = {  0.0f, -1.0f,  0.0f };

    Vertex verts[24] = {
        // Front Face (+Z)
        { { x0, y0, z1 }, color, { reg.u0, reg.v0 }, n_front,  0 },
        { { x1, y0, z1 }, color, { reg.u1, reg.v0 }, n_front,  0 },
        { { x1, y1, z1 }, color, { reg.u1, reg.v1 }, n_front,  0 },
        { { x0, y1, z1 }, color, { reg.u0, reg.v1 }, n_front,  0 },

        // Back Face (-Z)
        { { x1, y0, z0 }, color, { reg.u0, reg.v0 }, n_back,   0 },
        { { x0, y0, z0 }, color, { reg.u1, reg.v0 }, n_back,   0 },
        { { x0, y1, z0 }, color, { reg.u1, reg.v1 }, n_back,   0 },
        { { x1, y1, z0 }, color, { reg.u0, reg.v1 }, n_back,   0 },

        // Left Face (-X)
        { { x0, y0, z0 }, color, { reg.u0, reg.v0 }, n_left,   0 },
        { { x0, y0, z1 }, color, { reg.u1, reg.v0 }, n_left,   0 },
        { { x0, y1, z1 }, color, { reg.u1, reg.v1 }, n_left,   0 },
        { { x0, y1, z0 }, color, { reg.u0, reg.v1 }, n_left,   0 },

        // Right Face (+X)
        { { x1, y0, z1 }, color, { reg.u0, reg.v0 }, n_right,  0 },
        { { x1, y0, z0 }, color, { reg.u1, reg.v0 }, n_right,  0 },
        { { x1, y1, z0 }, color, { reg.u1, reg.v1 }, n_right,  0 },
        { { x1, y1, z1 }, color, { reg.u0, reg.v1 }, n_right,  0 },

        // Top Face (+Y)
        { { x0, y1, z1 }, color, { reg.u0, reg.v0 }, n_top,    0 },
        { { x1, y1, z1 }, color, { reg.u1, reg.v0 }, n_top,    0 },
        { { x1, y1, z0 }, color, { reg.u1, reg.v1 }, n_top,    0 },
        { { x0, y1, z0 }, color, { reg.u0, reg.v1 }, n_top,    0 },

        // Bottom Face (-Y)
        { { x0, y0, z0 }, color, { reg.u0, reg.v0 }, n_bottom, 0 },
        { { x1, y0, z0 }, color, { reg.u1, reg.v0 }, n_bottom, 0 },
        { { x1, y0, z1 }, color, { reg.u1, reg.v1 }, n_bottom, 0 },
        { { x0, y0, z1 }, color, { reg.u0, reg.v1 }, n_bottom, 0 },
    };

    static const uint16_t idx[36] = {
         0,  1,  2,   2,  3,  0, // Front
         4,  5,  6,   6,  7,  4, // Back
         8,  9, 10,  10, 11,  8, // Left
        12, 13, 14,  14, 15, 12, // Right
        16, 17, 18,  18, 19, 16, // Top
        20, 21, 22,  22, 23, 20  // Bottom
    };

    batch_push(&batch->batch, verts, 24, idx, 36);
}

void triangle_batch_render_pyramid(TriangleBatch* batch, struct Vec3 pos, float size,
                                   struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;

    float h = size * 0.5f;

    float x0 = pos.x - h, x1 = pos.x + h, xc = pos.x;
    float y0 = pos.y - h, y1 = pos.y + h;
    float z0 = pos.z - h, z1 = pos.z + h, zc = pos.z;

    float uc = (reg.u0 + reg.u1) * 0.5f;

    const float ny  = 0.4472136f;
    const float nxy = 0.89442719f;

    const struct Vec3 n_front  = {  0.0f,  ny,  nxy };
    const struct Vec3 n_back   = {  0.0f,  ny, -nxy };
    const struct Vec3 n_left   = { -nxy,   ny,  0.0f };
    const struct Vec3 n_right  = {  nxy,   ny,  0.0f };
    const struct Vec3 n_bottom = {  0.0f, -1.0f, 0.0f };

    Vertex verts[16] = {
        // Front
        { { x0, y0, z1 }, color, { reg.u0, reg.v1 }, n_front,  0 },
        { { x1, y0, z1 }, color, { reg.u1, reg.v1 }, n_front,  0 },
        { { xc, y1, zc }, color, { uc,     reg.v0 }, n_front,  0 },

        // Back
        { { x1, y0, z0 }, color, { reg.u0, reg.v1 }, n_back,   0 },
        { { x0, y0, z0 }, color, { reg.u1, reg.v1 }, n_back,   0 },
        { { xc, y1, zc }, color, { uc,     reg.v0 }, n_back,   0 },

        // Left
        { { x0, y0, z0 }, color, { reg.u0, reg.v1 }, n_left,   0 },
        { { x0, y0, z1 }, color, { reg.u1, reg.v1 }, n_left,   0 },
        { { xc, y1, zc }, color, { uc,     reg.v0 }, n_left,   0 },

        // Right
        { { x1, y0, z1 }, color, { reg.u0, reg.v1 }, n_right,  0 },
        { { x1, y0, z0 }, color, { reg.u1, reg.v1 }, n_right,  0 },
        { { xc, y1, zc }, color, { uc,     reg.v0 }, n_right,  0 },

        // Bottom
        { { x0, y0, z0 }, color, { reg.u0, reg.v1 }, n_bottom, 0 },
        { { x1, y0, z0 }, color, { reg.u1, reg.v1 }, n_bottom, 0 },
        { { x1, y0, z1 }, color, { reg.u1, reg.v0 }, n_bottom, 0 },
        { { x0, y0, z1 }, color, { reg.u0, reg.v0 }, n_bottom, 0 },
    };

    static const uint16_t idx[18] = {
         0,  1,  2, // Front
         3,  4,  5, // Back
         6,  7,  8, // Left
         9, 10, 11, // Right
        12, 13, 14, // Bottom
        14, 15, 12  // Bottom
    };

    batch_push(&batch->batch, verts, 16, idx, 18);
}

void triangle_batch_render_cone(TriangleBatch* batch, struct Vec3 pos, float radius, float height, 
                                int segments, struct Vec4 color, AtlasRegion reg) {
    if (!batch) return;
    if (segments < 3) segments = 3;
    if (segments > 64) segments = 64;

    float h = height * 0.5f;
    float L = sqrtf(4.0f * h * h + radius * radius);
    if (L < 1e-6f) return;

    float ny  = radius / L;
    float nxz = (2.0f * h) / L;

    float du = reg.u1 - reg.u0;
    float uc = (reg.u0 + reg.u1) * 0.5f;
    float vc = (reg.v0 + reg.v1) * 0.5f;
    float halfDu = du * 0.5f;
    float halfDv = (reg.v1 - reg.v0) * 0.5f;

    Vertex verts[200];
    uint16_t indices[400];

    int vIdx = 0;
    int iIdx = 0;

    // Side faces
    int sideBaseIdx = vIdx;
    for (int i = 0; i <= segments; i++) {
        float u = (float)i / segments;
        float angle = u * 2.0f * (float)PI;
        float cx = cosf(angle);
        float cz = sinf(angle);
        float texU = reg.u0 + u * du;
        struct Vec3 n = { cx * nxz, ny, cz * nxz };

        verts[vIdx++] = (Vertex){ { pos.x + cx * radius, pos.y - h, pos.z + cz * radius }, color, { texU, reg.v1 }, n, 0 };
        verts[vIdx++] = (Vertex){ { pos.x,               pos.y + h, pos.z               }, color, { texU, reg.v0 }, n, 0 };
    }

    for (int i = 0; i < segments; i++) {
        uint16_t b0 = (uint16_t)(sideBaseIdx + i * 2);
        uint16_t t0 = (uint16_t)(sideBaseIdx + i * 2 + 1);
        uint16_t b1 = (uint16_t)(sideBaseIdx + i * 2 + 2);

        indices[iIdx++] = b0;
        indices[iIdx++] = b1;
        indices[iIdx++] = t0;
    }

    // Bottom cap
    int bottomBaseIdx = vIdx;
    const struct Vec3 n_bottom = { 0.0f, -1.0f, 0.0f };
    verts[vIdx++] = (Vertex){ { pos.x, pos.y - h, pos.z }, color, { uc, vc }, n_bottom, 0 };
    for (int i = 0; i <= segments; i++) {
        float u = (float)i / segments;
        float angle = u * 2.0f * (float)PI;
        float cx = cosf(angle);
        float cz = sinf(angle);

        verts[vIdx++] = (Vertex){
            { pos.x + cx * radius, pos.y - h, pos.z + cz * radius },
            color,
            { uc + cx * halfDu, vc + cz * halfDv },
            n_bottom,
            0
        };
    }

    for (int i = 0; i < segments; i++) {
        indices[iIdx++] = (uint16_t)bottomBaseIdx;
        indices[iIdx++] = (uint16_t)(bottomBaseIdx + 1 + i + 1);
        indices[iIdx++] = (uint16_t)(bottomBaseIdx + 1 + i);
    }

    batch_push(&batch->batch, verts, vIdx, indices, iIdx);
}

void triangle_batch_render_sphere(TriangleBatch* batch, struct Vec3 pos, float radius, 
                                  int rings, int sectors, struct Vec4 color, AtlasRegion reg) {
    if (!batch || radius <= 0.0f) return;
    if (rings < 3) rings = 3;
    if (sectors < 3) sectors = 3;
    if (rings > 64) rings = 64;
    if (sectors > 64) sectors = 64;

    int vertexCount = (rings + 1) * (sectors + 1);
    int indexCount = rings * sectors * 6;

    size_t temp_offset = g_scratchArena.offset;
    Vertex* verts = (Vertex*)arena_alloc(&g_scratchArena, (size_t)vertexCount * sizeof(Vertex));
    uint16_t* indices = (uint16_t*)arena_alloc(&g_scratchArena, (size_t)indexCount * sizeof(uint16_t));
    if (!verts || !indices) {
        g_scratchArena.offset = temp_offset;
        return;
    }

    float du = reg.u1 - reg.u0;
    float dv = reg.v1 - reg.v0;

    int v = 0;
    for (int r = 0; r <= rings; r++) {
        float vFrac = (float)r / rings;
        float phi = vFrac * (float)PI;
        float sinPhi = sinf(phi);
        float cosPhi = cosf(phi);
        float texV = reg.v0 + vFrac * dv;

        for (int s = 0; s <= sectors; s++) {
            float uFrac = (float)s / sectors;
            float theta = uFrac * 2.0f * (float)PI;

            float x = sinPhi * cosf(theta);
            float y = cosPhi;
            float z = sinPhi * sinf(theta);

            verts[v++] = (Vertex){
                { pos.x + x * radius, pos.y + y * radius, pos.z + z * radius },
                color,
                { reg.u0 + uFrac * du, texV },
                { x, y, z },
                0
            };
        }
    }

    int idx = 0;
    for (int r = 0; r < rings; r++) {
        for (int s = 0; s < sectors; s++) {
            uint16_t tl = (uint16_t)(r * (sectors + 1) + s);
            uint16_t tr = (uint16_t)(r * (sectors + 1) + s + 1);
            uint16_t bl = (uint16_t)((r + 1) * (sectors + 1) + s);
            uint16_t br = (uint16_t)((r + 1) * (sectors + 1) + s + 1);

            indices[idx++] = tl;
            indices[idx++] = bl;
            indices[idx++] = tr;
            indices[idx++] = tr;
            indices[idx++] = bl;
            indices[idx++] = br;
        }
    }

    batch_push(&batch->batch, verts, vertexCount, indices, indexCount);

    g_scratchArena.offset = temp_offset;
}

void triangle_batch_render_torus(TriangleBatch* batch, struct Vec3 pos, float majorRadius, float minorRadius, 
                                 int majorSegments, int minorSegments, struct Vec4 color, AtlasRegion reg) {
    if (!batch || majorRadius <= 0.0f || minorRadius <= 0.0f) return;
    if (majorSegments < 3) majorSegments = 3;
    if (minorSegments < 3) minorSegments = 3;
    if (majorSegments > 64) majorSegments = 64;
    if (minorSegments > 64) minorSegments = 64;

    int vertexCount = (majorSegments + 1) * (minorSegments + 1);
    int indexCount = majorSegments * minorSegments * 6;

    size_t temp_offset = g_scratchArena.offset;
    Vertex* verts = (Vertex*)arena_alloc(&g_scratchArena, (size_t)vertexCount * sizeof(Vertex));
    uint16_t* indices = (uint16_t*)arena_alloc(&g_scratchArena, (size_t)indexCount * sizeof(uint16_t));
    if (!verts || !indices) {
        g_scratchArena.offset = temp_offset;
        return;
    }

    float du = reg.u1 - reg.u0;
    float dv = reg.v1 - reg.v0;

    int vIdx = 0;
    for (int i = 0; i <= majorSegments; i++) {
        float u = (float)i / majorSegments;
        float majorAngle = u * 2.0f * (float)PI;
        float cosU = cosf(majorAngle);
        float sinU = sinf(majorAngle);
        float texU = reg.u0 + u * du;

        for (int j = 0; j <= minorSegments; j++) {
            float v = (float)j / minorSegments;
            float minorAngle = v * 2.0f * (float)PI;
            float cosV = cosf(minorAngle);
            float sinV = sinf(minorAngle);

            float x = (majorRadius + minorRadius * cosV) * cosU;
            float y = minorRadius * sinV;
            float z = (majorRadius + minorRadius * cosV) * sinU;

            verts[vIdx++] = (Vertex){
                { pos.x + x, pos.y + y, pos.z + z },
                color,
                { texU, reg.v0 + v * dv },
                { cosV * cosU, sinV, cosV * sinU },
                0
            };
        }
    }

    int iIdx = 0;
    for (int i = 0; i < majorSegments; i++) {
        for (int j = 0; j < minorSegments; j++) {
            uint16_t tl = (uint16_t)(i * (minorSegments + 1) + j);
            uint16_t tr = (uint16_t)(i * (minorSegments + 1) + j + 1);
            uint16_t bl = (uint16_t)((i + 1) * (minorSegments + 1) + j);
            uint16_t br = (uint16_t)((i + 1) * (minorSegments + 1) + j + 1);

            indices[iIdx++] = tl;
            indices[iIdx++] = bl;
            indices[iIdx++] = tr;
            indices[iIdx++] = tr;
            indices[iIdx++] = bl;
            indices[iIdx++] = br;
        }
    }

    batch_push(&batch->batch, verts, vertexCount, indices, indexCount);

    g_scratchArena.offset = temp_offset;
}

// ============================================================================
// Text Rendering (Glyph Quads)
// ============================================================================

static void triangle_batch_render_text_builtin(TriangleBatch* batch, const char* text,
                                               struct Vec3 pos, float scale, struct Vec4 color) {
    static const int* s_fontMap[256];
    static bool       s_fontInit = false;
    if (!s_fontInit) {
        font_data_fill_map(s_fontMap);
        s_fontInit = true;
    }

    float u = 0.0f, v = 0.0f;
    if (batch->atlas && batch->atlas->regions && batch->atlas->count > 0) {
        const AtlasRegion* r0 = &batch->atlas->regions[0];
        u = 0.5f * (r0->u0 + r0->u1);
        v = 0.5f * (r0->v0 + r0->v1);
    }

    const struct Vec3 normal = { 0.0f, 0.0f, 0.0f };
    static const uint16_t idx[6] = { 0, 1, 2,  2, 3, 0 };

    float px      = 2.0f * scale; /* 8x8 glyph -> 16*scale tall, matching ~24pt TTF cap height */
    float cursorX = pos.x;

    for (int i = 0; text[i] != '\0'; i++) {
        unsigned char c = (unsigned char)text[i];
        const int* glyph = s_fontMap[c];
        if (!glyph) {
            cursorX += 9.0f * px;
            continue;
        }

        for (int row = 0; row < 8; row++) {
            int bits = glyph[row];
            if (bits == 0) continue;
            float gy0 = pos.y + (float)row * px;
            float gy1 = gy0 + px;
            for (int col = 0; col < 8; col++) {
                if ((bits & (1 << (7 - col))) == 0) continue;
                float gx0 = cursorX + (float)col * px;
                float gx1 = gx0 + px;

                Vertex verts[4] = {
                    { { gx0, gy0, pos.z }, color, { u, v }, normal, 0 },
                    { { gx1, gy0, pos.z }, color, { u, v }, normal, 0 },
                    { { gx1, gy1, pos.z }, color, { u, v }, normal, 0 },
                    { { gx0, gy1, pos.z }, color, { u, v }, normal, 0 }
                };
                batch_push(&batch->batch, verts, 4, idx, 6);
            }
        }
        cursorX += 9.0f * px;
    }
}

void triangle_batch_render_text(TriangleBatch* batch, int fontIndex, const char* text, 
                                struct Vec3 pos, float scale, struct Vec4 color) {
    if (!batch || !text) return;
    const Atlas* atlas = batch->atlas;
    if (!atlas || fontIndex < 0 || fontIndex >= atlas->fontCount) {
        triangle_batch_render_text_builtin(batch, text, pos, scale, color);
        return;
    }

    int startSlot = atlas->fonts[fontIndex].startRegion;
    float cursorX = pos.x;

    const struct Vec3 normal = { 0.0f, 0.0f, 0.0f };
    static const uint16_t idx[6] = { 0, 1, 2,  2, 3, 0 };

    for (int i = 0; text[i] != '\0'; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
            cursorX += 8.0f * scale;
            continue;
        }

        int slot = startSlot + (c - FONT_FIRST_CHAR);
        const AtlasRegion* reg = &atlas->regions[slot];

        if (reg->width == 0 || reg->height == 0) {
            cursorX += reg->advance * scale;
            continue;
        }

        float gx0 = cursorX + reg->xoff   * scale;
        float gy0 = pos.y   + reg->yoff   * scale;
        float gx1 = gx0     + reg->width  * scale;
        float gy1 = gy0     + reg->height * scale;

        Vertex verts[4] = {
            { { gx0, gy0, pos.z }, color, { reg->u0, reg->v0 }, normal, 0 },
            { { gx1, gy0, pos.z }, color, { reg->u1, reg->v0 }, normal, 0 },
            { { gx1, gy1, pos.z }, color, { reg->u1, reg->v1 }, normal, 0 },
            { { gx0, gy1, pos.z }, color, { reg->u0, reg->v1 }, normal, 0 }
        };

        batch_push(&batch->batch, verts, 4, idx, 6);

        cursorX += reg->advance * scale;
    }
}

