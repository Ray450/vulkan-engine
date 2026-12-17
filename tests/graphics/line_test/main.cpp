#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "../../../core/graphics/primitives/primitives.h"
#include "../../../core/graphics/vulkan/vulkan_core.h"
#include "../../../core/math/camera.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// 3D WIREFRAME HELPERS (MODE 1)
// ============================================================================
static Vec3 rotate_vec3(Vec3 v, float angleZ, float angleX) {
    float cz = cosf(angleZ), sz = sinf(angleZ);
    Vec3 r1 = { v.x * cz - v.y * sz, v.x * sz + v.y * cz, v.z };
    float cx = cosf(angleX), sx = sinf(angleX);
    return (Vec3){ r1.x, r1.y * cx - r1.z * sx, r1.y * sx + r1.z * cx };
}

static void draw_wire_grid_and_axes(LineBatch* batch) {
    const int N = 10;
    const float spacing = 0.5f;
    const float extent = N * spacing;
    for (int i = -N; i <= N; i++) {
        float c = i * spacing;
        float alpha = (i == 0) ? 0.55f : 0.22f;
        line_batch_render_line(batch, -extent, c, -0.8f,  extent, c, -0.8f, 0.35f, 0.45f, 0.65f, alpha);
        line_batch_render_line(batch, c, -extent, -0.8f,  c, extent, -0.8f, 0.35f, 0.45f, 0.65f, alpha);
    }

    // XYZ Axes at origin
    line_batch_render_line(batch, (Vec3){0, 0, 0}, (Vec3){1.2f, 0, 0}, 0xFFFF3333); // +X Red
    line_batch_render_line(batch, (Vec3){0, 0, 0}, (Vec3){0, 1.2f, 0}, 0xFF33FF33); // +Y Green
    line_batch_render_line(batch, (Vec3){0, 0, 0}, (Vec3){0, 0, 1.2f}, 0xFF3399FF); // +Z Blue
}

static void draw_wire_cube(LineBatch* batch, Vec3 center, float half, float az, float ax, unsigned int color) {
    Vec3 v[8] = {
        {-half, -half, -half}, { half, -half, -half}, { half,  half, -half}, {-half,  half, -half},
        {-half, -half,  half}, { half, -half,  half}, { half,  half,  half}, {-half,  half,  half}
    };
    for (int i = 0; i < 8; i++) {
        Vec3 r = rotate_vec3(v[i], az, ax);
        v[i] = { center.x + r.x, center.y + r.y, center.z + r.z };
    }
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    for (int e = 0; e < 12; e++) {
        line_batch_render_line(batch, v[edges[e][0]], v[edges[e][1]], color);
    }
}

static void draw_wire_octahedron(LineBatch* batch, Vec3 center, float radius, float az, float ax, unsigned int color) {
    Vec3 v[6] = {
        { radius, 0, 0}, {-radius, 0, 0},
        {0,  radius, 0}, {0, -radius, 0},
        {0, 0,  radius}, {0, 0, -radius}
    };
    for (int i = 0; i < 6; i++) {
        Vec3 r = rotate_vec3(v[i], az, ax);
        v[i] = { center.x + r.x, center.y + r.y, center.z + r.z };
    }
    static const int edges[12][2] = {
        {4,0},{4,1},{4,2},{4,3},
        {5,0},{5,1},{5,2},{5,3},
        {0,2},{2,1},{1,3},{3,0}
    };
    for (int e = 0; e < 12; e++) {
        line_batch_render_line(batch, v[edges[e][0]], v[edges[e][1]], color);
    }
}

static void draw_wire_sphere(LineBatch* batch, Vec3 center, float radius, int rings, int segs, float az, float ax, unsigned int color) {
    for (int i = 0; i <= rings; i++) {
        float phi = (float)M_PI * (float)i / (float)rings;
        float sp = sinf(phi), cp = cosf(phi);
        for (int j = 0; j < segs; j++) {
            float t0 = 2.0f * (float)M_PI * (float)j / (float)segs;
            float t1 = 2.0f * (float)M_PI * (float)(j + 1) / (float)segs;
            Vec3 p0 = rotate_vec3({radius * sp * cosf(t0), radius * sp * sinf(t0), radius * cp}, az, ax);
            Vec3 p1 = rotate_vec3({radius * sp * cosf(t1), radius * sp * sinf(t1), radius * cp}, az, ax);
            line_batch_render_line(batch,
                (Vec3){center.x + p0.x, center.y + p0.y, center.z + p0.z},
                (Vec3){center.x + p1.x, center.y + p1.y, center.z + p1.z}, color);

            if (i < rings) {
                float phiNext = (float)M_PI * (float)(i + 1) / (float)rings;
                Vec3 p2 = rotate_vec3({radius * sinf(phiNext) * cosf(t0), radius * sinf(phiNext) * sinf(t0), radius * cosf(phiNext)}, az, ax);
                line_batch_render_line(batch,
                    (Vec3){center.x + p0.x, center.y + p0.y, center.z + p0.z},
                    (Vec3){center.x + p2.x, center.y + p2.y, center.z + p2.z}, color);
            }
        }
    }
}

static void draw_wire_torus(LineBatch* batch, Vec3 center, float R, float r, int uSegs, int vSegs, float az, float ax, unsigned int color) {
    for (int i = 0; i < uSegs; i++) {
        float u0 = 2.0f * (float)M_PI * (float)i / (float)uSegs;
        float u1 = 2.0f * (float)M_PI * (float)(i + 1) / (float)uSegs;
        for (int j = 0; j < vSegs; j++) {
            float v0 = 2.0f * (float)M_PI * (float)j / (float)vSegs;
            float v1 = 2.0f * (float)M_PI * (float)(j + 1) / (float)vSegs;

            Vec3 a = rotate_vec3({(R + r * cosf(v0)) * cosf(u0), (R + r * cosf(v0)) * sinf(u0), r * sinf(v0)}, az, ax);
            Vec3 b = rotate_vec3({(R + r * cosf(v0)) * cosf(u1), (R + r * cosf(v0)) * sinf(u1), r * sinf(v0)}, az, ax);
            Vec3 c = rotate_vec3({(R + r * cosf(v1)) * cosf(u0), (R + r * cosf(v1)) * sinf(u0), r * sinf(v1)}, az, ax);

            Vec3 wa = {center.x + a.x, center.y + a.y, center.z + a.z};
            Vec3 wb = {center.x + b.x, center.y + b.y, center.z + b.z};
            Vec3 wc = {center.x + c.x, center.y + c.y, center.z + c.z};

            line_batch_render_line(batch, wa, wb, color);
            line_batch_render_line(batch, wa, wc, color);
        }
    }
}

// ============================================================================
// MODE 2: 3D ANIMATED WAVE TERRAIN
// ============================================================================
static float wave_height(float x, float y, float t) {
    float r = sqrtf(x * x + y * y);
    return 0.42f * sinf(r * 2.4f - t * 2.8f) * expf(-r * 0.18f)
         + 0.18f * cosf(x * 1.5f + t * 1.6f) * sinf(y * 1.5f - t * 1.2f);
}

static void draw_wave_terrain(LineBatch* batch, float t) {
    const int grid = 44;
    const float span = 4.6f;
    const float step = span / (float)(grid - 1);
    const float half = span * 0.5f;

    for (int iy = 0; iy < grid; iy++) {
        float y = -half + iy * step;
        for (int ix = 0; ix < grid; ix++) {
            float x = -half + ix * step;
            float z = wave_height(x, y, t);
            float hNorm = fmaxf(0.0f, fminf(1.0f, (z + 0.55f) / 1.1f));
            float cr = 0.15f + 0.85f * hNorm;
            float cg = 0.45f + 0.45f * (1.0f - fabsf(hNorm - 0.5f) * 2.0f);
            float cb = 1.0f - 0.75f * hNorm;

            if (ix + 1 < grid) {
                float x2 = x + step;
                float z2 = wave_height(x2, y, t);
                line_batch_render_line(batch, x, y, z, x2, y, z2, cr, cg, cb, 0.9f);
            }
            if (iy + 1 < grid) {
                float y2 = y + step;
                float z2 = wave_height(x, y2, t);
                line_batch_render_line(batch, x, y, z, x, y2, z2, cr, cg, cb, 0.9f);
            }
        }
    }
}

// ============================================================================
// MODE 3: 2D INTERACTIVE VECTOR DRAWING + SPIROGRAPH
// ============================================================================
#define MAX_DRAWN_LINES 2048

struct LineSeg2D {
    Vec2 p0;
    Vec2 p1;
    unsigned int color;
};

static LineSeg2D g_drawnLines[MAX_DRAWN_LINES];
static int g_drawnLineCount = 0;

static void draw_spirograph(LineBatch* batch, float t) {
    const int steps = 360;
    const float R = 0.58f;
    const float r = 0.19f;
    const float d = 0.34f + 0.12f * sinf(t * 0.9f);
    Vec2 prev = {0, 0};

    for (int i = 0; i <= steps; i++) {
        float a = (float)i * 0.08f + t * 0.5f;
        float k = (R - r) / r;
        Vec2 cur = {
            (R - r) * cosf(a) + d * cosf(k * a),
            (R - r) * sinf(a) - d * sinf(k * a)
        };
        if (i > 0) {
            float hue = (float)i / (float)steps;
            uint8_t cr = (uint8_t)((0.5f + 0.5f * cosf(6.28318f * (hue + 0.00f))) * 255.0f);
            uint8_t cg = (uint8_t)((0.5f + 0.5f * cosf(6.28318f * (hue + 0.33f))) * 255.0f);
            uint8_t cb = (uint8_t)((0.5f + 0.5f * cosf(6.28318f * (hue + 0.67f))) * 255.0f);
            unsigned int col = 0xFF000000u | ((unsigned int)cr << 16) | ((unsigned int)cg << 8) | cb;
            line_batch_render_line(batch, prev, cur, col);
        }
        prev = cur;
    }
}

// ============================================================================
// MAIN
// ============================================================================
int main() {
    LOG_INFO("Line Batch Test starting...");

    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_default_pipelines("../../../core/shaders/compiled");

    // 1. Line pipeline (VK_PRIMITIVE_TOPOLOGY_LINE_LIST, zero textures)
    Pipeline linePipeline = pipeline_create({
        .vertShader = "../../../core/shaders/compiled/line.vert.spv",
        .fragShader = "../../../core/shaders/compiled/line.frag.spv",
        .layout     = &g_lineLayout,
        .topology   = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
    });

    // 2. Pure CPU LineBatch builder
    LineBatch lineBatch = line_batch_create(&g_scratchArena, MAX_SHAPE_VERTS, MAX_SHAPE_INDICES);

    // 3. Dynamic GPU GraphicsObject (binding 0 UBO only)
    DescriptorBinding lineBindings[] = {
        { .binding = 0, .type = BINDING_SELF_UNIFORM_BUFFER },
    };

    GraphicsObjectDesc lineDesc = {};
    lineDesc.pipeline     = &linePipeline;
    lineDesc.vertexCount  = MAX_SHAPE_VERTS;
    lineDesc.indexCount   = MAX_SHAPE_INDICES;
    lineDesc.bindings     = lineBindings;
    lineDesc.bindingCount = 1;
    GraphicsObject line_gpu_object = graphics_object_create(&lineDesc);

    // Cameras
    float aspect = (float)vk_get_width() / (float)vk_get_height();
    Camera3D camera3D = camera3d_create(
        (Vec3){0.0f, -5.0f, 2.6f},
        (Vec3){0.0f,  0.0f, 0.0f},
        (Vec3){0.0f,  0.0f, 1.0f},
        45.0f, aspect, 0.1f, 50.0f
    );
    Camera2D camera2D = camera2d_create(aspect);

    int activeMode = 1;
    bool paused = false;
    bool showSpirograph = true;
    bool prevSpace = false;
    bool prevTab = false;
    bool prevClear = false;
    bool wasLeftDown = false;
    Vec2 dragStart = {0, 0};

    float animTime = 0.0f;
    float camYaw = -1.57f;
    float camPitch = 0.48f;
    float camDist = 5.8f;

    LOG_INFO("Controls: [1]3D Wireframe [2]3D Wave Terrain [3]2D Vector Sketch | WASD/Arrows(Q/E zoom): Orbit | [SPACE]Pause | [TAB]Spirograph | [C]Clear");

    sys_start_time();
    float lastTimeSec = sys_platform_get_elapsed_time();

    while (sys_process_events()) {
        float nowSec = sys_platform_get_elapsed_time();
        float dt = nowSec - lastTimeSec;
        lastTimeSec = nowSec;
        if (dt > 0.05f) dt = 0.05f;
        if (!paused) animTime += dt;

        // Mode switch
        if (sys_get_key_state(KEY_1) == KEY_PRESSED) activeMode = 1;
        if (sys_get_key_state(KEY_2) == KEY_PRESSED) activeMode = 2;
        if (sys_get_key_state(KEY_3) == KEY_PRESSED) activeMode = 3;

        // Pause toggle
        bool spaceDown = (sys_get_key_state(KEY_SPACE) == KEY_PRESSED);
        if (spaceDown && !prevSpace) paused = !paused;
        prevSpace = spaceDown;

        // Spirograph toggle (mode 3)
        bool tabDown = (sys_get_key_state(KEY_TAB) == KEY_PRESSED);
        if (tabDown && !prevTab) showSpirograph = !showSpirograph;
        prevTab = tabDown;

        // Clear drawn lines (mode 3)
        bool clearDown = (sys_get_key_state(KEY_C) == KEY_PRESSED);
        if (clearDown && !prevClear) g_drawnLineCount = 0;
        prevClear = clearDown;

        // 3D Orbit Camera controls
        if (activeMode == 1 || activeMode == 2) {
            if (sys_get_key_state(KEY_A) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_LEFT)  == KEY_PRESSED) camYaw -= 1.6f * dt;
            if (sys_get_key_state(KEY_D) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_RIGHT) == KEY_PRESSED) camYaw += 1.6f * dt;
            if (sys_get_key_state(KEY_W) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_UP)    == KEY_PRESSED) camPitch = fminf(1.45f, camPitch + 1.2f * dt);
            if (sys_get_key_state(KEY_S) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_DOWN)  == KEY_PRESSED) camPitch = fmaxf(-1.45f, camPitch - 1.2f * dt);
            if (sys_get_key_state(KEY_Q) == KEY_PRESSED) camDist = fminf(15.0f, camDist + 4.0f * dt);
            if (sys_get_key_state(KEY_E) == KEY_PRESSED) camDist = fmaxf(1.8f,  camDist - 4.0f * dt);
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
        // ACCUMULATE LINES FOR ACTIVE MODE
        // =========================================================
        UniformData line_ubo = {};
        line_ubo.model = mat4_identity();

        if (activeMode == 1) {
            draw_wire_grid_and_axes(&lineBatch);
            draw_wire_cube(&lineBatch,       (Vec3){-1.8f,  0.8f, 0.2f}, 0.55f, animTime * 0.9f, animTime * 0.5f, 0xFF00E5FF);
            draw_wire_octahedron(&lineBatch, (Vec3){ 1.8f,  0.8f, 0.2f}, 0.70f, -animTime * 1.1f, animTime * 0.6f, 0xFFFFCC00);
            draw_wire_sphere(&lineBatch,     (Vec3){-1.4f, -1.2f, 0.2f}, 0.60f, 10, 16, animTime * 0.6f, animTime * 0.3f, 0xFF66FF88);
            draw_wire_torus(&lineBatch,      (Vec3){ 1.4f, -1.2f, 0.2f}, 0.55f, 0.20f, 18, 10, animTime * 0.8f, animTime * 0.7f, 0xFFFF55CC);
        } else if (activeMode == 2) {
            draw_wave_terrain(&lineBatch, animTime);
        } else if (activeMode == 3) {
            // Subtle 2D background grid
            for (int i = -10; i <= 10; i++) {
                float p = i * 0.2f;
                line_batch_render_line(&lineBatch, -2.0f, p, 0.0f, 2.0f, p, 0.0f, 1.0f, 1.0f, 1.0f, 0.12f);
                line_batch_render_line(&lineBatch, p, -1.0f, 0.0f, p, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.12f);
            }

            if (showSpirograph) {
                draw_spirograph(&lineBatch, animTime);
            }

            // Mouse vector drawing with rubber-band preview
            double mx = 0.0, my = 0.0;
            sys_get_mouse_position(&mx, &my);
            float ndcX = (winW > 0) ? ((float)(mx / winW) * 2.0f - 1.0f) : 0.0f;
            float ndcY = (winH > 0) ? (1.0f - (float)(my / winH) * 2.0f) : 0.0f;
            Vec2 curWorld = { ndcX * aspect, ndcY };

            bool leftDown = (sys_get_mouse_button_state(MOUSE_BUTTON_LEFT) == KEY_PRESSED);
            if (leftDown && !wasLeftDown) {
                dragStart = curWorld;
            } else if (!leftDown && wasLeftDown) {
                if (g_drawnLineCount < MAX_DRAWN_LINES) {
                    g_drawnLines[g_drawnLineCount++] = { dragStart, curWorld, 0xFFFFFF55 };
                }
            }
            wasLeftDown = leftDown;

            for (int i = 0; i < g_drawnLineCount; i++) {
                line_batch_render_line(&lineBatch, g_drawnLines[i].p0, g_drawnLines[i].p1, g_drawnLines[i].color);
            }
            if (leftDown) {
                line_batch_render_line(&lineBatch, dragStart, curWorld, 0xFF00FFFF);
            }
        }

        // =========================================================
        // UPLOAD & DRAW
        // =========================================================
        VkCommandBuffer cmd = vk_acquire_graphics_command();
        vk_cmd_begin(cmd);

        if (lineBatch.batch.vertexCount > 0 && lineBatch.batch.indexCount > 0) {
            vk_update_vertex_buffer(&line_gpu_object.vertexBuffer, lineBatch.batch.vertices,
                                    lineBatch.batch.vertexCount * sizeof(Vertex));
            vk_update_index_buffer(&line_gpu_object.indexBuffer, lineBatch.batch.indices,
                                   lineBatch.batch.indexCount * sizeof(uint16_t));
        }

        VkClearValue clearValues[2] = {
            {.color = {{0.03f, 0.03f, 0.06f, 1.0f}}},
            {.depthStencil = {1.0f, 0}}
        };

        vk_cmd_begin_render_pass(cmd, g_vulkanRenderPass.handle,
                                 g_vulkanSwapchain.framebuffers[g_vulkanSwapchain.currentImageIndex],
                                 g_vulkanSwapchain.extent, clearValues, 2);
        vk_cmd_set_viewport(cmd, 0.0f, 0.0f, (float)vk_get_width(), (float)vk_get_height(), 0.0f, 1.0f);

        const struct mat4* viewMat = (activeMode == 3) ? &camera2D.view : &camera3D.view;
        const struct mat4* projMat = (activeMode == 3) ? &camera2D.proj : &camera3D.proj;
        vk_update_camera_uniforms(&line_gpu_object.uniformBuffer.buffers[g_vulkanSync.currentFrame],
                                  &line_ubo, viewMat, projMat);

        if (lineBatch.batch.indexCount > 0) {
            graphics_object_bind(&line_gpu_object, cmd, &linePipeline);
            graphics_object_draw(&line_gpu_object, cmd, (uint32_t)lineBatch.batch.indexCount, 0, 1);
        }

        line_batch_clear(&lineBatch);

        vk_cmd_end_render_pass(cmd);
        vk_cmd_end(cmd);

        vk_submit_graphics(cmd);
    }

    vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

    graphics_object_destroy(&line_gpu_object);
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &linePipeline);
    cleanup_graphics();

    return EXIT_SUCCESS;
}
