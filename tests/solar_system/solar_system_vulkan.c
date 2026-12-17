// solar_system_vulkan.c
// Physics + rendering for a 9-body solar system in 3D.
// Saturn is rendered as a sphere + a separate flat ring disc.
//
// Atlas slot order (slot 0 is the built-in 2x2 white texture):
//   1 = Sun
//   2 = Mercury
//   3 = Venus
//   4 = Earth
//   5 = Mars
//   6 = Jupiter
//   7 = Saturn (planet)
//   8 = Uranus
//   9 = Neptune
//  10 = Saturn ring

#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#ifndef PI
#define PI 3.14159265358979323846
#endif

// ---- constants -------------------------------------------------------------

#define SS_NUM_BODIES     9
#define SS_G              6.67e-11
#define SS_DT             25000.0
#define SS_STEPS_FRAME    1

#define SS_SPHERE_STACKS  16
#define SS_SPHERE_SLICES  16
#define SS_RING_SLICES    64   // smoothness of the ring disc

// Body indices
#define SS_SUN      0
#define SS_MERCURY  1
#define SS_VENUS    2
#define SS_EARTH    3
#define SS_MARS     4
#define SS_JUPITER  5
#define SS_SATURN   6
#define SS_URANUS   7
#define SS_NEPTUNE  8

// On-screen radius per body in world units (artistic)
static const float SS_DRAW_RADIUS[SS_NUM_BODIES] = {
    0.09f,   // Sun
    0.02f,   // Mercury
    0.03f,   // Venus
    0.03f,   // Earth
    0.025f,  // Mars
    0.055f,  // Jupiter
    0.045f,  // Saturn
    0.035f,  // Uranus
    0.035f,  // Neptune
};

// Saturn ring inner/outer radius relative to the planet radius
#define SS_RING_INNER  1.3f
#define SS_RING_OUTER  2.4f

// Atlas texture slot per body (slot 0 is Atlas's reserved white pixel)
static const uint32_t SS_TEXTURE_ID[SS_NUM_BODIES] = {
    1,  // Sun
    2,  // Mercury
    3,  // Venus
    4,  // Earth
    5,  // Mars
    6,  // Jupiter
    7,  // Saturn
    8,  // Uranus
    9,  // Neptune
};
#define SS_RING_TEXTURE_ID  10  // Saturn ring atlas slot

// ---- mesh types ------------------------------------------------------------

typedef struct {
    Vertex*   vertices;
    uint16_t* indices;
    int       vertexCount;
    int       indexCount;
} Mesh;

static Mesh g_spheres[SS_NUM_BODIES];
static Mesh g_saturnRing;

// ---- sphere generation -----------------------------------------------------

static Mesh sphere_generate(float radius)
{
    int stacks = SS_SPHERE_STACKS;
    int slices = SS_SPHERE_SLICES;

    int vertexCount = (stacks + 1) * (slices + 1);
    int indexCount  = stacks * slices * 6;

    Vertex*   verts   = (Vertex*)  malloc((size_t)vertexCount * sizeof(Vertex));
    uint16_t* indices = (uint16_t*)malloc((size_t)indexCount  * sizeof(uint16_t));

    int v = 0;
    for (int stack = 0; stack <= stacks; stack++)
    {
        float phi = (float)stack / stacks * (float)PI;
        for (int slice = 0; slice <= slices; slice++)
        {
            float theta = (float)slice / slices * 2.0f * (float)PI;

            float x = sinf(phi) * cosf(theta);
            float y = cosf(phi);
            float z = sinf(phi) * sinf(theta);

            verts[v].pos      = (Vec3){ x * radius, y * radius, z * radius };
            verts[v].color    = (Vec4){ 1.0f, 1.0f, 1.0f, 1.0f };
            verts[v].texCoord = (Vec2){ (float)slice / slices, (float)stack / stacks };
            verts[v].normal   = (Vec3){ x, y, z };
            verts[v].objectID = 0;
            v++;
        }
    }

    int idx = 0;
    for (int stack = 0; stack < stacks; stack++)
    {
        for (int slice = 0; slice < slices; slice++)
        {
            uint16_t tl = (uint16_t)( stack      * (slices + 1) + slice    );
            uint16_t tr = (uint16_t)( stack      * (slices + 1) + slice + 1);
            uint16_t bl = (uint16_t)((stack + 1) * (slices + 1) + slice    );
            uint16_t br = (uint16_t)((stack + 1) * (slices + 1) + slice + 1);

            indices[idx++] = tl;
            indices[idx++] = bl;
            indices[idx++] = tr;
            indices[idx++] = tr;
            indices[idx++] = bl;
            indices[idx++] = br;
        }
    }

    return (Mesh){ verts, indices, vertexCount, indexCount };
}

// ---- ring generation -------------------------------------------------------

static Mesh ring_generate(float innerRadius, float outerRadius)
{
    int slices = SS_RING_SLICES;

    int vertexCount = 2 * (slices + 1);
    int indexCount  = slices * 6;

    Vertex*   verts   = (Vertex*)  malloc((size_t)vertexCount * sizeof(Vertex));
    uint16_t* indices = (uint16_t*)malloc((size_t)indexCount  * sizeof(uint16_t));

    for (int i = 0; i <= slices; i++)
    {
        float angle = (float)i / slices * 2.0f * (float)PI;
        float cx = cosf(angle);
        float cz = sinf(angle);
        float u  = (float)i / slices;

        verts[i * 2].pos      = (Vec3){ cx * innerRadius, 0.0f, cz * innerRadius };
        verts[i * 2].color    = (Vec4){ 1.0f, 1.0f, 1.0f, 1.0f };
        verts[i * 2].texCoord = (Vec2){ u, 1.0f };
        verts[i * 2].normal   = (Vec3){ 0.0f, 1.0f, 0.0f };
        verts[i * 2].objectID = 0;

        verts[i * 2 + 1].pos      = (Vec3){ cx * outerRadius, 0.0f, cz * outerRadius };
        verts[i * 2 + 1].color    = (Vec4){ 1.0f, 1.0f, 1.0f, 1.0f };
        verts[i * 2 + 1].texCoord = (Vec2){ u, 0.0f };
        verts[i * 2 + 1].normal   = (Vec3){ 0.0f, 1.0f, 0.0f };
        verts[i * 2 + 1].objectID = 0;
    }

    int idx = 0;
    for (int i = 0; i < slices; i++)
    {
        uint16_t i0 = (uint16_t)(i * 2);
        uint16_t i1 = (uint16_t)(i * 2 + 1);
        uint16_t i2 = (uint16_t)((i + 1) * 2);
        uint16_t i3 = (uint16_t)((i + 1) * 2 + 1);

        indices[idx++] = i0;
        indices[idx++] = i2;
        indices[idx++] = i1;
        indices[idx++] = i1;
        indices[idx++] = i2;
        indices[idx++] = i3;
    }

    return (Mesh){ verts, indices, vertexCount, indexCount };
}

// ---- simulation state ------------------------------------------------------

typedef struct {
    double xPos[SS_NUM_BODIES];
    double yPos[SS_NUM_BODIES];
    double xVel[SS_NUM_BODIES];
    double yVel[SS_NUM_BODIES];
    double mass[SS_NUM_BODIES];
    double viewRadius;
    double zoomScale;
} SolarSystemState;

static SolarSystemState g_ss;

// ---- public API ------------------------------------------------------------

void solar_system_init(void)
{
    g_ss.viewRadius = 1.5e+11;
    g_ss.zoomScale  = 1.0;

    g_ss.xPos[SS_SUN]     = 0.0000e+00;
    g_ss.xPos[SS_MERCURY] = 5.7900e+10;
    g_ss.xPos[SS_VENUS]   = 1.0820e+11;
    g_ss.xPos[SS_EARTH]   = 1.4960e+11;
    g_ss.xPos[SS_MARS]    = 2.2790e+11;
    g_ss.xPos[SS_JUPITER] = 7.7830e+11;
    g_ss.xPos[SS_SATURN]  = 1.4270e+12;
    g_ss.xPos[SS_URANUS]  = 2.8710e+12;
    g_ss.xPos[SS_NEPTUNE] = 4.5000e+12;

    for (int i = 0; i < SS_NUM_BODIES; i++)
        g_ss.yPos[i] = 0.0;

    g_ss.yVel[SS_SUN]     = 0.0;
    g_ss.yVel[SS_MERCURY] = 4.7900e+04;
    g_ss.yVel[SS_VENUS]   = 3.5000e+04;
    g_ss.yVel[SS_EARTH]   = 2.9800e+04;
    g_ss.yVel[SS_MARS]    = 2.4100e+04;
    g_ss.yVel[SS_JUPITER] = 1.3100e+04;
    g_ss.yVel[SS_SATURN]  = 9.6900e+03;
    g_ss.yVel[SS_URANUS]  = 6.8100e+03;
    g_ss.yVel[SS_NEPTUNE] = 5.4300e+03;

    for (int i = 0; i < SS_NUM_BODIES; i++)
        g_ss.xVel[i] = 0.0;

    g_ss.mass[SS_SUN]     = 1.9890e+30;
    g_ss.mass[SS_MERCURY] = 3.3020e+23;
    g_ss.mass[SS_VENUS]   = 4.8690e+24;
    g_ss.mass[SS_EARTH]   = 5.9740e+24;
    g_ss.mass[SS_MARS]    = 6.4190e+23;
    g_ss.mass[SS_JUPITER] = 1.8980e+27;
    g_ss.mass[SS_SATURN]  = 5.6800e+26;
    g_ss.mass[SS_URANUS]  = 8.6800e+25;
    g_ss.mass[SS_NEPTUNE] = 1.0200e+26;

    for (int i = 0; i < SS_NUM_BODIES; i++)
        g_spheres[i] = sphere_generate(SS_DRAW_RADIUS[i]);

    float rPlanet = SS_DRAW_RADIUS[SS_SATURN];
    g_saturnRing = ring_generate(rPlanet * SS_RING_INNER, rPlanet * SS_RING_OUTER);
}

void solar_system_update(void)
{
    for (int step = 0; step < SS_STEPS_FRAME; step++)
    {
        for (int i = 1; i < SS_NUM_BODIES; i++)
        {
            double dx = g_ss.xPos[0] - g_ss.xPos[i];
            double dy = g_ss.yPos[0] - g_ss.yPos[i];
            double r  = sqrt(dx * dx + dy * dy);
            if (r < 1.0) continue;

            double F  = (SS_G * g_ss.mass[i] * g_ss.mass[0]) / (r * r);
            double ax = (F * dx / r) / g_ss.mass[i];
            double ay = (F * dy / r) / g_ss.mass[i];

            g_ss.xVel[i] += SS_DT * ax;
            g_ss.yVel[i] += SS_DT * ay;
            g_ss.xPos[i] += SS_DT * g_ss.xVel[i];
            g_ss.yPos[i] += SS_DT * g_ss.yVel[i];
        }
    }
}

void solar_system_draw(TriangleBatch* triBatch, GraphicsObject* gpuObj,
                       const Atlas* atlas, const Camera3D* cam,
                       VkCommandBuffer cmd, float camOffsetX, float camOffsetY)
{
    triangle_batch_clear(triBatch);
    struct Vec4 white = { 1.0f, 1.0f, 1.0f, 1.0f };

    for (int i = 0; i < SS_NUM_BODIES; i++)
    {
        float ndcX = (float)(g_ss.xPos[i] / g_ss.viewRadius) - camOffsetX;
        float ndcY = (float)(g_ss.yPos[i] / g_ss.viewRadius) - camOffsetY;

        triangle_batch_render_mesh(
            triBatch,
            (Vec3){ ndcX, ndcY, 0.0f },
            g_spheres[i].vertices,
            g_spheres[i].vertexCount,
            g_spheres[i].indices,
            g_spheres[i].indexCount,
            white,
            atlas->regions[SS_TEXTURE_ID[i]]
        );

        if (i == SS_SATURN)
        {
            triangle_batch_render_mesh(
                triBatch,
                (Vec3){ ndcX, ndcY, 0.0f },
                g_saturnRing.vertices,
                g_saturnRing.vertexCount,
                g_saturnRing.indices,
                g_saturnRing.indexCount,
                white,
                atlas->regions[SS_RING_TEXTURE_ID]
            );
        }
    }

    if (triBatch->batch.indexCount == 0) return;

    vk_update_vertex_buffer(&gpuObj->vertexBuffer, triBatch->batch.vertices,
                            triBatch->batch.vertexCount * sizeof(Vertex));
    vk_update_index_buffer(&gpuObj->indexBuffer, triBatch->batch.indices,
                           triBatch->batch.indexCount * sizeof(uint16_t));

    float zoom = (float)g_ss.zoomScale;
    UniformData ubo = {};
    ubo.model = mat4_scale(mat4_identity(), (struct Vec3){ zoom, zoom, zoom });
    ubo.light = g_light;
    vk_update_camera_uniforms(&gpuObj->uniformBuffer.buffers[g_vulkanSync.currentFrame],
                              &ubo, &cam->view, &cam->proj);

    gpuObj->pushConstants.flags = PUSH_FLAG_UNLIT;
    graphics_object_bind(gpuObj, cmd, NULL);
    graphics_object_draw(gpuObj, cmd, (uint32_t)triBatch->batch.indexCount, 0, 1);
}

void solar_system_zoom(float factor)
{
    g_ss.zoomScale *= (double)factor;
}

void solar_system_radius(float factor)
{
    g_ss.viewRadius *= (double)factor;
}

void solar_system_cleanup(void)
{
    for (int i = 0; i < SS_NUM_BODIES; i++)
    {
        free(g_spheres[i].vertices);
        free(g_spheres[i].indices);
        g_spheres[i].vertices = NULL;
        g_spheres[i].indices  = NULL;
    }
    free(g_saturnRing.vertices);
    free(g_saturnRing.indices);
    g_saturnRing.vertices = NULL;
    g_saturnRing.indices  = NULL;
}
