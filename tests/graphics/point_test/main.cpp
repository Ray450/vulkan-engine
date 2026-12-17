#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <time.h>
#include "../../../core/graphics/primitives/primitives.h"
#include "../../../core/graphics/vulkan/vulkan_core.h"
#include "../../../core/math/camera.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float rand01() {
    return (float)rand() / (float)RAND_MAX;
}

// ============================================================================
// MODE 1: 3D SWIRLING GALAXY (~10,000 STARS)
// ============================================================================
#define GALAXY_COUNT 10000

struct GalaxyStar {
    float radius;
    float angle;
    float z;
    float speed;
    float size;
    float r, g, b, a;
};

static GalaxyStar g_stars[GALAXY_COUNT];

static void init_galaxy() {
    const int numArms = 4;
    for (int i = 0; i < GALAXY_COUNT; i++) {
        int arm = i % numArms;
        float t = powf(rand01(), 1.5f); // denser near core
        float radius = 0.08f + t * 3.2f;
        float armAngle = (float)arm * (2.0f * (float)M_PI / numArms);
        float swirl = radius * 1.9f;
        float jitter = (rand01() - 0.5f) * (0.35f + 0.45f * t);

        g_stars[i].radius = radius;
        g_stars[i].angle  = armAngle + swirl + jitter;
        g_stars[i].z      = (rand01() - 0.5f) * (0.35f * (1.0f - 0.7f * t));
        g_stars[i].speed  = 0.35f / (0.35f + radius * 0.45f);
        g_stars[i].size   = 2.0f + rand01() * 3.5f * (1.1f - 0.5f * t);

        // Core (warm white/gold) -> Mid (cyan/blue) -> Outer (violet)
        if (t < 0.25f) {
            float k = t / 0.25f;
            g_stars[i].r = 1.0f;
            g_stars[i].g = 0.95f - 0.15f * k;
            g_stars[i].b = 0.75f + 0.25f * k;
        } else if (t < 0.65f) {
            float k = (t - 0.25f) / 0.40f;
            g_stars[i].r = 1.0f - 0.75f * k;
            g_stars[i].g = 0.80f - 0.15f * k;
            g_stars[i].b = 1.0f;
        } else {
            float k = (t - 0.65f) / 0.35f;
            g_stars[i].r = 0.25f + 0.45f * k;
            g_stars[i].g = 0.65f - 0.45f * k;
            g_stars[i].b = 1.0f - 0.25f * k;
        }
        g_stars[i].a = 0.85f - 0.35f * t;
    }
}

// ============================================================================
// MODE 2: 3D POINT-CLOUD GEOMETRY (SPHERE, TORUS, CUBE)
// ============================================================================
#define SPHERE_PTS_COUNT 1500
#define TORUS_PTS_COUNT  1500
#define CUBE_GRID        16
#define CUBE_PTS_COUNT   (6 * CUBE_GRID * CUBE_GRID)

static Vec3 g_spherePts[SPHERE_PTS_COUNT];
static Vec3 g_torusPts[TORUS_PTS_COUNT];
static Vec3 g_cubePts[CUBE_PTS_COUNT];

static void init_point_clouds() {
    // 1. Fibonacci sphere at (-1.7, 0, 0)
    const float goldenAngle = (float)M_PI * (3.0f - sqrtf(5.0f));
    for (int i = 0; i < SPHERE_PTS_COUNT; i++) {
        float y = 1.0f - (2.0f * i) / (float)(SPHERE_PTS_COUNT - 1);
        float r = sqrtf(fmaxf(0.0f, 1.0f - y * y));
        float theta = goldenAngle * i;
        g_spherePts[i] = {
            -1.7f + cosf(theta) * r * 0.75f,
            sinf(theta) * r * 0.75f,
            y * 0.75f
        };
    }

    // 2. Parametric torus at (0, 0, 0)
    int uSteps = 50;
    int vSteps = TORUS_PTS_COUNT / uSteps;
    int idx = 0;
    float R = 0.62f, r = 0.24f;
    for (int iu = 0; iu < uSteps; iu++) {
        float u = (float)iu / (float)uSteps * 2.0f * (float)M_PI;
        for (int iv = 0; iv < vSteps && idx < TORUS_PTS_COUNT; iv++) {
            float v = (float)iv / (float)vSteps * 2.0f * (float)M_PI;
            float ring = R + r * cosf(v);
            g_torusPts[idx++] = {
                ring * cosf(u),
                ring * sinf(u),
                r * sinf(v)
            };
        }
    }

    // 3. 6-face cube surface grid at (+1.7, 0, 0)
    idx = 0;
    float half = 0.62f;
    for (int face = 0; face < 6; face++) {
        for (int a = 0; a < CUBE_GRID; a++) {
            float fa = -half + (2.0f * half * a) / (float)(CUBE_GRID - 1);
            for (int b = 0; b < CUBE_GRID; b++) {
                float fb = -half + (2.0f * half * b) / (float)(CUBE_GRID - 1);
                Vec3 p = {0, 0, 0};
                switch (face) {
                    case 0: p = { fa,  fb,  half}; break;
                    case 1: p = { fa,  fb, -half}; break;
                    case 2: p = { half, fa,  fb};  break;
                    case 3: p = {-half, fa,  fb};  break;
                    case 4: p = { fa,  half, fb};  break;
                    case 5: p = { fa, -half, fb};  break;
                }
                p.x += 1.7f;
                g_cubePts[idx++] = p;
            }
        }
    }
}

// ============================================================================
// MODE 3: 2D INTERACTIVE PARTICLE FOUNTAIN
// ============================================================================
#define MAX_PARTICLES 4096

struct Particle2D {
    Vec2 pos;
    Vec2 vel;
    float life;
    float maxLife;
    float size;
    float r, g, b;
};

static Particle2D g_particles[MAX_PARTICLES];
static int g_particleCursor = 0;

static void spawn_particle(float x, float y, float speedScale) {
    Particle2D* p = &g_particles[g_particleCursor];
    g_particleCursor = (g_particleCursor + 1) % MAX_PARTICLES;

    float angle = (float)(M_PI * 0.5) + (rand01() - 0.5f) * (float)(M_PI * 1.35);
    float speed = (0.35f + rand01() * 1.15f) * speedScale;
    p->pos = {x, y};
    p->vel = {cosf(angle) * speed, sinf(angle) * speed};
    p->maxLife = 0.9f + rand01() * 1.4f;
    p->life = p->maxLife;
    p->size = 4.0f + rand01() * 8.0f;

    // Vibrant fire/rainbow tint
    float h = rand01();
    p->r = 0.5f + 0.5f * cosf(6.28318f * (h + 0.00f));
    p->g = 0.5f + 0.5f * cosf(6.28318f * (h + 0.33f));
    p->b = 0.5f + 0.5f * cosf(6.28318f * (h + 0.67f));
}

// ============================================================================
// MAIN
// ============================================================================
int main() {
    srand((unsigned int)time(NULL));
    LOG_INFO("Point Batch Test starting...");

    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_default_pipelines("../../../core/shaders/compiled");

    // 1. Point pipeline using global core/shaders/point.glsl
    Pipeline pointPipeline = pipeline_create({
        .vertShader     = "../../../core/shaders/compiled/point.vert.spv",
        .fragShader     = "../../../core/shaders/compiled/point.frag.spv",
        .layout         = &g_defaultLayout,
        .topology       = VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
    });

    // 2. Pure CPU PointBatch builder
    PointBatch pointBatch = point_batch_create(&g_scratchArena, MAX_SHAPE_VERTS, MAX_SHAPE_INDICES);

    // 3. Dynamic GPU GraphicsObject (binding 0 UBO only)
    DescriptorBinding pointBindings[] = {
        { .binding = 0, .type = BINDING_SELF_UNIFORM_BUFFER },
    };

    GraphicsObjectDesc pointDesc = {};
    pointDesc.pipeline     = &pointPipeline;
    pointDesc.vertexCount  = MAX_SHAPE_VERTS;
    pointDesc.indexCount   = MAX_SHAPE_INDICES;
    pointDesc.bindings     = pointBindings;
    pointDesc.bindingCount = 1;
    GraphicsObject point_gpu_object = graphics_object_create(&pointDesc);

    // Cameras
    float aspect = (float)vk_get_width() / (float)vk_get_height();
    Camera3D camera3D = camera3d_create(
        (Vec3){0.0f, -4.5f, 2.2f},
        (Vec3){0.0f,  0.0f, 0.0f},
        (Vec3){0.0f,  0.0f, 1.0f},
        45.0f, aspect, 0.1f, 50.0f
    );
    Camera2D camera2D = camera2d_create(aspect);

    // Scene data
    init_galaxy();
    init_point_clouds();

    int activeMode = 1;
    PointShape activeShape = POINT_SHAPE_CIRCLE;
    float sizeScale = 1.0f;
    bool paused = false;
    bool prevTab = false;
    bool prevSpace = false;

    // 3D orbit state
    float camYaw = -1.57f;
    float camPitch = 0.42f;
    float camDist = 5.0f;
    float cloudAngle = 0.0f;

    LOG_INFO("Controls: [1]Galaxy [2]Point Clouds [3]2D Fountain | [TAB]Square/Circle | Scroll/Z/X: Size | WASD/Arrows: Orbit | [SPACE]Pause");

    sys_start_time();
    float lastTimeSec = sys_platform_get_elapsed_time();

    while (sys_process_events()) {
        float nowSec = sys_platform_get_elapsed_time();
        float dt = nowSec - lastTimeSec;
        lastTimeSec = nowSec;
        if (dt > 0.05f) dt = 0.05f;

        // Mode selection
        if (sys_get_key_state(KEY_1) == KEY_PRESSED) activeMode = 1;
        if (sys_get_key_state(KEY_2) == KEY_PRESSED) activeMode = 2;
        if (sys_get_key_state(KEY_3) == KEY_PRESSED) activeMode = 3;

        // Shape toggle
        bool tabDown = (sys_get_key_state(KEY_TAB) == KEY_PRESSED);
        if (tabDown && !prevTab) {
            activeShape = (activeShape == POINT_SHAPE_CIRCLE) ? POINT_SHAPE_SQUARE : POINT_SHAPE_CIRCLE;
            LOG_INFO("Point shape: %s", activeShape == POINT_SHAPE_CIRCLE ? "CIRCLE" : "SQUARE");
        }
        prevTab = tabDown;

        // Pause toggle
        bool spaceDown = (sys_get_key_state(KEY_SPACE) == KEY_PRESSED);
        if (spaceDown && !prevSpace) {
            paused = !paused;
        }
        prevSpace = spaceDown;

        // Point size scaling
        if (sys_get_key_state(KEY_Z) == KEY_PRESSED) sizeScale = fmaxf(0.25f, sizeScale - 1.5f * dt);
        if (sys_get_key_state(KEY_X) == KEY_PRESSED) sizeScale = fminf(5.0f,  sizeScale + 1.5f * dt);
        double scroll = sys_get_mouse_scroll();
        if (scroll != 0.0) {
            sizeScale = fmaxf(0.25f, fminf(5.0f, sizeScale + (float)scroll * 0.15f));
            sys_clear_scroll();
        }

        // 3D Orbit Camera controls
        if (activeMode == 1 || activeMode == 2) {
            if (sys_get_key_state(KEY_A) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_LEFT)  == KEY_PRESSED) camYaw -= 1.6f * dt;
            if (sys_get_key_state(KEY_D) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_RIGHT) == KEY_PRESSED) camYaw += 1.6f * dt;
            if (sys_get_key_state(KEY_W) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_UP)    == KEY_PRESSED) camPitch = fminf(1.45f, camPitch + 1.2f * dt);
            if (sys_get_key_state(KEY_S) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_DOWN)  == KEY_PRESSED) camPitch = fmaxf(-1.45f, camPitch - 1.2f * dt);
            if (sys_get_key_state(KEY_Q) == KEY_PRESSED) camDist = fminf(14.0f, camDist + 3.5f * dt);
            if (sys_get_key_state(KEY_E) == KEY_PRESSED) camDist = fmaxf(1.5f,  camDist - 3.5f * dt);
        }

        int winW = (int)vk_get_width();
        int winH = (int)vk_get_height();
        aspect = (winH > 0) ? ((float)winW / (float)winH) : 1.0f;

        Vec3 camPos = {
            camDist * cosf(camPitch) * cosf(camYaw),
            camDist * cosf(camPitch) * sinf(camYaw),
            camDist * sinf(camPitch)
        };
        camera3d_update(&camera3D, camPos, (Vec3){0.0f, 0.0f, 0.0f}, (Vec3){0.0f, 0.0f, 1.0f}, aspect);
        camera2d_update(&camera2D, aspect);

        // =========================================================
        // ACCUMULATE POINTS FOR ACTIVE MODE
        // =========================================================
        UniformData point_ubo = {};
        point_ubo.model = mat4_identity();

        if (activeMode == 1) {
            for (int i = 0; i < GALAXY_COUNT; i++) {
                if (!paused) g_stars[i].angle += g_stars[i].speed * dt;
                float x = g_stars[i].radius * cosf(g_stars[i].angle);
                float y = g_stars[i].radius * sinf(g_stars[i].angle);
                point_batch_render_point(&pointBatch, x, y, g_stars[i].z,
                                         g_stars[i].size * sizeScale,
                                         g_stars[i].r, g_stars[i].g, g_stars[i].b, g_stars[i].a,
                                         activeShape);
            }
        } else if (activeMode == 2) {
            if (!paused) cloudAngle += 0.65f * dt;
            point_ubo.model = mat4_rotate(point_ubo.model, cloudAngle, (Vec3){0.0f, 0.0f, 1.0f});
            point_ubo.model = mat4_rotate(point_ubo.model, cloudAngle * 0.4f, (Vec3){1.0f, 0.0f, 0.0f});

            point_batch_render_points(&pointBatch, g_spherePts, SPHERE_PTS_COUNT, 4.0f * sizeScale, 0xFF44CCFF, activeShape);
            point_batch_render_points(&pointBatch, g_torusPts,  TORUS_PTS_COUNT,  4.0f * sizeScale, 0xFFFF66CC, activeShape);
            point_batch_render_points(&pointBatch, g_cubePts,   CUBE_PTS_COUNT,   4.0f * sizeScale, 0xFF66FF88, activeShape);
        } else if (activeMode == 3) {
            double mx = 0.0, my = 0.0;
            sys_get_mouse_position(&mx, &my);
            float ndcX = (winW > 0) ? ((float)(mx / winW) * 2.0f - 1.0f) : 0.0f;
            float ndcY = (winH > 0) ? (1.0f - (float)(my / winH) * 2.0f) : 0.0f;
            float worldX = ndcX * aspect;
            float worldY = ndcY;

            bool leftDown  = (sys_get_mouse_button_state(MOUSE_BUTTON_LEFT)  == KEY_PRESSED);
            bool rightDown = (sys_get_mouse_button_state(MOUSE_BUTTON_RIGHT) == KEY_PRESSED);
            if (!paused) {
                if (leftDown) {
                    for (int k = 0; k < 20; k++) spawn_particle(worldX, worldY, 1.0f);
                } else if (rightDown) {
                    for (int k = 0; k < 45; k++) spawn_particle(worldX, worldY, 1.5f);
                } else {
                    // Gentle ambient fountain at center when not clicking
                    for (int k = 0; k < 4; k++) spawn_particle(0.0f, -0.6f, 0.85f);
                }
            }

            for (int i = 0; i < MAX_PARTICLES; i++) {
                Particle2D* p = &g_particles[i];
                if (p->life <= 0.0f) continue;

                if (!paused) {
                    p->vel.y -= 1.8f * dt;
                    p->pos.x += p->vel.x * dt;
                    p->pos.y += p->vel.y * dt;
                    if (p->pos.y < -0.95f) {
                        p->pos.y = -0.95f;
                        p->vel.y = fabsf(p->vel.y) * 0.55f;
                        p->vel.x *= 0.85f;
                    }
                    p->life -= dt;
                }

                if (p->life > 0.0f) {
                    float lifeRatio = p->life / p->maxLife;
                    point_batch_render_point(&pointBatch, p->pos.x, p->pos.y, 0.0f,
                                             p->size * (0.35f + 0.65f * lifeRatio) * sizeScale,
                                             p->r, p->g, p->b, lifeRatio, activeShape);
                }
            }
        }

        // =========================================================
        // UPLOAD & DRAW
        // =========================================================
        VkCommandBuffer cmd = vk_acquire_graphics_command();
        vk_cmd_begin(cmd);

        if (pointBatch.batch.vertexCount > 0 && pointBatch.batch.indexCount > 0) {
            vk_update_vertex_buffer(&point_gpu_object.vertexBuffer, pointBatch.batch.vertices,
                                    pointBatch.batch.vertexCount * sizeof(Vertex));
            vk_update_index_buffer(&point_gpu_object.indexBuffer, pointBatch.batch.indices,
                                   pointBatch.batch.indexCount * sizeof(uint16_t));
        }

        VkClearValue clearValues[2] = {
            {.color = {{0.02f, 0.02f, 0.05f, 1.0f}}},
            {.depthStencil = {1.0f, 0}}
        };

        vk_cmd_begin_render_pass(cmd, g_vulkanRenderPass.handle,
                                 g_vulkanSwapchain.framebuffers[g_vulkanSwapchain.currentImageIndex],
                                 g_vulkanSwapchain.extent, clearValues, 2);
        vk_cmd_set_viewport(cmd, 0.0f, 0.0f, (float)vk_get_width(), (float)vk_get_height(), 0.0f, 1.0f);

        const struct mat4* viewMat = (activeMode == 3) ? &camera2D.view : &camera3D.view;
        const struct mat4* projMat = (activeMode == 3) ? &camera2D.proj : &camera3D.proj;
        vk_update_camera_uniforms(&point_gpu_object.uniformBuffer.buffers[g_vulkanSync.currentFrame],
                                  &point_ubo, viewMat, projMat);

        if (pointBatch.batch.indexCount > 0) {
            graphics_object_bind(&point_gpu_object, cmd, &pointPipeline);
            graphics_object_draw(&point_gpu_object, cmd, (uint32_t)pointBatch.batch.indexCount, 0, 1);
        }

        point_batch_clear(&pointBatch);

        vk_cmd_end_render_pass(cmd);
        vk_cmd_end(cmd);

        vk_submit_graphics(cmd);
    }

    vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

    graphics_object_destroy(&point_gpu_object);
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &pointPipeline);
    cleanup_graphics();

    return EXIT_SUCCESS;
}
