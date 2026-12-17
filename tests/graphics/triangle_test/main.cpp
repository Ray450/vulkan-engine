#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "../../../core/graphics/primitives/primitives.h"
#include "../../../core/graphics/vulkan/vulkan_core.h"
#include "../../../core/memory/dynamic_allocator.h"
#include "../../../core/math/camera.h"

#define MAX_STAMPS 256

struct Stamp2D {
    Vec2 pos;
    int sides;
    Vec4 color;
};

static Stamp2D g_stamps[MAX_STAMPS];
static int g_stampCount = 0;

static void atlas_append_procedural(Atlas* atlas, int size, int pattern) {
    int id = atlas->count++;
    unsigned char* px = (unsigned char*)arena_alloc(&g_scratchArena, (size_t)size * size * 4);
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;
            unsigned char r = 255, g = 255, b = 255;

            if (pattern == 0) {
                // Checkerboard
                bool c = (((x / 32) + (y / 32)) & 1) == 0;
                r = c ? 230 : 75; g = c ? 235 : 95; b = c ? 245 : 135;
            } else if (pattern == 1) {
                // Diagonal stripes
                bool s = (((x + y) / 24) & 1) == 0;
                r = s ? 60 : 220; g = s ? 185 : 240; b = s ? 180 : 240;
            } else if (pattern == 2) {
                // Brick grid
                int row = y / 32;
                int bx = (x + (row & 1) * 32) % 64;
                int by = y % 32;
                bool mortar = (bx < 3 || by < 3);
                r = mortar ? 215 : 185; g = mortar ? 210 : 90; b = mortar ? 200 : 70;
            } else if (pattern == 3) {
                // Concentric rings
                float dx = u - 0.5f, dy = v - 0.5f;
                float d = sqrtf(dx * dx + dy * dy);
                float ring = 0.5f + 0.5f * sinf(d * 48.0f);
                r = (unsigned char)(180 + 70 * ring);
                g = (unsigned char)(130 + 90 * ring);
                b = (unsigned char)(45  + 60 * ring);
            } else {
                // UV gradient with subtle grid lines
                bool line = (x % 32 < 2 || y % 32 < 2);
                r = line ? 255 : (unsigned char)(70  + 160 * u);
                g = line ? 255 : (unsigned char)(90  + 140 * v);
                b = line ? 255 : (unsigned char)(200 - 80  * u);
            }

            size_t idx = ((size_t)y * size + x) * 4;
            px[idx + 0] = r;
            px[idx + 1] = g;
            px[idx + 2] = b;
            px[idx + 3] = 255;
        }
    }
    atlas->pixelBuffers[id].pixels = px;
    atlas->pixelBuffers[id].width  = size;
    atlas->pixelBuffers[id].height = size;
    atlas->regions[id].width       = size;
    atlas->regions[id].height      = size;
    atlas->regions[id].advance     = size;
}

int main() {
    LOG_INFO("Triangle Batch Test starting...");

    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_default_pipelines("../../../core/shaders/compiled");

    // 1. Build Procedural Texture & Font Atlas
    Atlas atlas = atlas_create(MAX_ATLAS_TEXTURES);
    for (int i = 0; i < 5; i++) {
        atlas_append_procedural(&atlas, 256, i); // regions 1..5
    }
    atlas_append_image(&atlas, "../../../assets/viking_room.png"); // region 6
    atlas_append_font(&atlas, "../../../fonts", 24);
    atlas_build(&atlas);

    TextureDesc atlasDesc = {};
    atlasDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    atlasDesc.format   = VK_FORMAT_R8G8B8A8_SRGB;
    atlasDesc.width    = (uint32_t)atlas.image.width;
    atlasDesc.height   = (uint32_t)atlas.image.height;
    atlasDesc.pixels   = atlas.image.pixels;
    Texture atlasTexture = texture_create(&atlasDesc);

    // 3. Load viking_room.obj for Mode 2
    DynamicAllocator modelAlloc;
    dynamic_allocator_init(&modelAlloc, 1024 * 1024 * 16);
    Vertex*   roomVerts = NULL;
    int       roomVertCount = 0;
    uint16_t* roomIndices = NULL;
    int       roomIndexCount = 0;
    load_model(&roomVerts, &roomVertCount, &roomIndices, &roomIndexCount,
               "../../../assets/viking_room.obj", &modelAlloc);

    // 4. Pure CPU TriangleBatch + Dynamic GPU GraphicsObject
    TriangleBatch triBatch = triangle_batch_create(&g_scratchArena, MAX_SHAPE_VERTS, MAX_SHAPE_INDICES, &atlas);

    DescriptorBinding triBindings[] = {
        { .binding = 0, .type = BINDING_SELF_UNIFORM_BUFFER },
        { .binding = 1, .type = BINDING_TEXTURE, .texture = &atlasTexture },
        { .binding = 2, .type = BINDING_SELF_INSTANCE_BUFFER },
    };

    GraphicsObjectDesc triDesc = {};
    triDesc.pipeline     = &g_defaultPipelines.triangles;
    triDesc.texture      = atlasTexture;
    triDesc.vertexCount  = MAX_SHAPE_VERTS;
    triDesc.indexCount   = MAX_SHAPE_INDICES;
    triDesc.maxInstances = 1;
    triDesc.bindings     = triBindings;
    triDesc.bindingCount = 3;
    GraphicsObject tri_gpu_object = graphics_object_create(&triDesc);
    ((Vec4*)tri_gpu_object.instanceBuffer.mapped)[0] = {0.0f, 0.0f, 0.0f, 0.0f};

    // Cameras
    float aspect = (float)vk_get_width() / (float)vk_get_height();
    Camera3D camera3D = camera3d_create(
        (Vec3){0.0f, -5.2f, 2.4f},
        (Vec3){0.0f,  0.0f, 0.0f},
        (Vec3){0.0f,  0.0f, 1.0f},
        45.0f, aspect, 0.1f, 50.0f
    );
    Camera2D camera2D = camera2d_create(aspect);

    int activeMode = 1;
    bool lit = true;
    bool paused = false;
    bool prevL = false;
    bool prevSpace = false;
    bool prevClear = false;
    bool prevLeft = false;

    float animTime = 0.0f;
    float camYaw = 1.2f;
    float camPitch = 0.42f;
    float camDist = 5.4f;

    LOG_INFO("Controls: [1]3D Shapes [2]OBJ Mesh [3]2D Shapes+Text | WASD/Arrows(Q/E zoom): Orbit | [L]Lit/Unlit | [SPACE]Pause | Mode3: Click=Stamp, C=Clear");

    sys_start_time();
    float lastTimeSec = sys_platform_get_elapsed_time();

    while (sys_process_events()) {
        float nowSec = sys_platform_get_elapsed_time();
        float dt = nowSec - lastTimeSec;
        lastTimeSec = nowSec;
        if (dt > 0.05f) dt = 0.05f;
        if (!paused) animTime += dt;

        if (sys_get_key_state(KEY_1) == KEY_PRESSED) activeMode = 1;
        if (sys_get_key_state(KEY_2) == KEY_PRESSED) activeMode = 2;
        if (sys_get_key_state(KEY_3) == KEY_PRESSED) activeMode = 3;

        bool lDown = (sys_get_key_state(KEY_L) == KEY_PRESSED);
        if (lDown && !prevL) {
            lit = !lit;
            LOG_INFO("Shading: %s", lit ? "LIT" : "UNLIT");
        }
        prevL = lDown;

        bool spaceDown = (sys_get_key_state(KEY_SPACE) == KEY_PRESSED);
        if (spaceDown && !prevSpace) paused = !paused;
        prevSpace = spaceDown;

        bool clearDown = (sys_get_key_state(KEY_C) == KEY_PRESSED);
        if (clearDown && !prevClear) g_stampCount = 0;
        prevClear = clearDown;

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
        // ACCUMULATE TRIANGLES FOR ACTIVE MODE
        // =========================================================
        UniformData tri_ubo = {};
        tri_ubo.model = mat4_identity();
        Vec4 white = {1.0f, 1.0f, 1.0f, 1.0f};

        if (activeMode == 1) {
            // Rotating Cube
            struct mat4 m = mat4_identity();
            m = mat4_rotate(m, animTime * 0.9f, (Vec3){0.0f, 0.0f, 1.0f});
            m = mat4_rotate(m, animTime * 0.5f, (Vec3){1.0f, 0.0f, 0.0f});
            m = mat4_translate(m, (Vec3){-2.2f, 0.0f, 0.25f});
            triangle_batch_set_transform(&triBatch, m);
            triangle_batch_render_cube(&triBatch, (Vec3){0, 0, 0}, (Vec3){0.75f, 0.75f, 0.75f}, white, atlas.regions[1]);
            triangle_batch_reset_transform(&triBatch);

            // Pyramid
            m = mat4_identity();
            m = mat4_rotate(m, -animTime * 0.8f, (Vec3){0.0f, 0.0f, 1.0f});
            m = mat4_translate(m, (Vec3){-1.1f, 0.0f, 0.0f});
            triangle_batch_set_transform(&triBatch, m);
            triangle_batch_render_pyramid(&triBatch, (Vec3){0, 0, 0}, 0.8f, white, atlas.regions[2]);
            triangle_batch_reset_transform(&triBatch);

            // Cone
            triangle_batch_render_cone(&triBatch, (Vec3){0.0f, 0.0f, 0.0f}, 0.42f, 0.85f, 20, white, atlas.regions[3]);

            // Sphere
            m = mat4_identity();
            m = mat4_rotate(m, animTime * 0.7f, (Vec3){0.0f, 0.0f, 1.0f});
            m = mat4_translate(m, (Vec3){1.1f, 0.0f, 0.25f});
            triangle_batch_set_transform(&triBatch, m);
            triangle_batch_render_sphere(&triBatch, (Vec3){0, 0, 0}, 0.45f, 18, 24, white, atlas.regions[1]);
            triangle_batch_reset_transform(&triBatch);

            // Torus
            m = mat4_identity();
            m = mat4_rotate(m, animTime * 1.1f, (Vec3){1.0f, 0.5f, 0.0f});
            m = mat4_translate(m, (Vec3){2.2f, 0.0f, 0.25f});
            triangle_batch_set_transform(&triBatch, m);
            triangle_batch_render_torus(&triBatch, (Vec3){0, 0, 0}, 0.36f, 0.14f, 28, 16, white, atlas.regions[4]);
            triangle_batch_reset_transform(&triBatch);

            // Ground plane
            Vertex ground[4] = {
                {{-4.0f, -3.0f, -0.45f}, {0.35f, 0.38f, 0.44f, 1.0f}, {0, 0}, {0, 0, 1}, 0},
                {{ 4.0f, -3.0f, -0.45f}, {0.35f, 0.38f, 0.44f, 1.0f}, {1, 0}, {0, 0, 1}, 0},
                {{ 4.0f,  3.0f, -0.45f}, {0.35f, 0.38f, 0.44f, 1.0f}, {1, 1}, {0, 0, 1}, 0},
                {{-4.0f,  3.0f, -0.45f}, {0.35f, 0.38f, 0.44f, 1.0f}, {0, 1}, {0, 0, 1}, 0},
            };
            uint16_t groundIdx[6] = {0, 1, 2, 2, 3, 0};
            triangle_batch_render_mesh(&triBatch, (Vec3){0, 0, 0}, ground, 4, groundIdx, 6, white, atlas.regions[0]);
        } else if (activeMode == 2) {
            // Rotating viking_room.obj
            struct mat4 m = mat4_identity();
            m = mat4_scale(m, (Vec3){1.4f, 1.4f, 1.4f});
            m = mat4_rotate(m, animTime * 0.45f, (Vec3){0.0f, 0.0f, 1.0f});
            triangle_batch_set_transform(&triBatch, m);
            triangle_batch_render_mesh(&triBatch, (Vec3){0, 0, 0},
                                       roomVerts, roomVertCount, roomIndices, roomIndexCount,
                                       white, atlas.regions[6]);
            triangle_batch_reset_transform(&triBatch);

            // Orbiting moons around the room
            for (int i = 0; i < 3; i++) {
                float a = animTime * (0.9f + 0.3f * i) + i * 2.094f;
                Vec3 pos = { cosf(a) * 2.1f, sinf(a) * 2.1f, 0.4f + 0.3f * sinf(a * 2.0f) };
                triangle_batch_render_sphere(&triBatch, pos, 0.22f, 14, 18, white, atlas.regions[2 + i]);
            }
        } else if (activeMode == 3) {
            // 2D Shapes
            struct mat4 rectM = mat4_identity();
            rectM = mat4_rotate(rectM, animTime * 0.8f, (Vec3){0, 0, 1});
            rectM = mat4_translate(rectM, (Vec3){-0.85f, 0.45f, 0.0f});
            triangle_batch_set_transform(&triBatch, rectM);
            triangle_batch_render_rectangle(&triBatch, (Vec3){0, 0, 0}, (Vec2){0.42f, 0.42f}, white, atlas.regions[1]);
            triangle_batch_reset_transform(&triBatch);

            triangle_batch_render_polygon(&triBatch, (Vec3){0.0f, 0.45f, 0.0f}, 0.28f, 6, animTime * 35.0f,
                                          (Vec4){0.3f, 0.9f, 1.0f, 1.0f}, atlas.regions[0]);
            triangle_batch_render_circle(&triBatch, (Vec3){0.85f, 0.45f, 0.0f}, 0.26f,
                                         white, atlas.regions[3], 32);

            triangle_batch_render_triangle(&triBatch, (Vec2){-1.05f, -0.35f}, (Vec2){-0.65f, -0.35f}, (Vec2){-0.85f, 0.02f},
                                           (Vec4){1.0f, 0.45f, 0.35f, 1.0f}, atlas.regions[0]);

            // Thick lines & strip
            triangle_batch_render_thick_line(&triBatch, (Vec2){-0.4f, -0.15f}, (Vec2){0.4f, -0.15f}, 0.025f,
                                             (Vec4){0.2f, 1.0f, 0.4f, 1.0f}, atlas.regions[0]);

            Vec3 waveStrip[8];
            for (int i = 0; i < 8; i++) {
                float x = -0.45f + i * 0.13f;
                float y = -0.42f + 0.09f * sinf(animTime * 3.0f + i * 0.9f);
                waveStrip[i] = { x, y, 0.0f };
            }
            triangle_batch_render_thick_line_strip(&triBatch, waveStrip, 8, 0.02f,
                                                   (Vec4){1.0f, 0.85f, 0.2f, 1.0f}, atlas.regions[0]);

            // Glyph text
            triangle_batch_render_text(&triBatch, 0, "TriangleBatch 2D + Text",
                                       (Vec3){-0.95f, -0.82f, 0.0f}, 0.008f, white);

            // Interactive click-to-stamp polygons
            double mx = 0.0, my = 0.0;
            sys_get_mouse_position(&mx, &my);
            float ndcX = (winW > 0) ? ((float)(mx / winW) * 2.0f - 1.0f) : 0.0f;
            float ndcY = (winH > 0) ? (1.0f - (float)(my / winH) * 2.0f) : 0.0f;
            bool leftDown = (sys_get_mouse_button_state(MOUSE_BUTTON_LEFT) == KEY_PRESSED);
            if (leftDown && !prevLeft && g_stampCount < MAX_STAMPS) {
                float h = (float)g_stampCount * 0.23f;
                g_stamps[g_stampCount++] = {
                    { ndcX * aspect, ndcY },
                    3 + (g_stampCount % 6),
                    { 0.5f + 0.5f * cosf(6.28f * h), 0.5f + 0.5f * cosf(6.28f * (h + 0.33f)), 0.5f + 0.5f * cosf(6.28f * (h + 0.67f)), 0.9f }
                };
            }
            prevLeft = leftDown;

            for (int i = 0; i < g_stampCount; i++) {
                triangle_batch_render_polygon(&triBatch, (Vec3){g_stamps[i].pos.x, g_stamps[i].pos.y, 0.0f},
                                              0.12f, g_stamps[i].sides, animTime * 40.0f, g_stamps[i].color, atlas.regions[0]);
            }
        }

        // =========================================================
        // UPLOAD & DRAW
        // =========================================================
        VkCommandBuffer cmd = vk_acquire_graphics_command();
        vk_cmd_begin(cmd);

        if (triBatch.batch.vertexCount > 0 && triBatch.batch.indexCount > 0) {
            vk_update_vertex_buffer(&tri_gpu_object.vertexBuffer, triBatch.batch.vertices,
                                    triBatch.batch.vertexCount * sizeof(Vertex));
            vk_update_index_buffer(&tri_gpu_object.indexBuffer, triBatch.batch.indices,
                                   triBatch.batch.indexCount * sizeof(uint16_t));
        }

        VkClearValue clearValues[2] = {
            {.color = {{0.05f, 0.06f, 0.10f, 1.0f}}},
            {.depthStencil = {1.0f, 0}}
        };

        vk_cmd_begin_render_pass(cmd, g_vulkanRenderPass.handle,
                                 g_vulkanSwapchain.framebuffers[g_vulkanSwapchain.currentImageIndex],
                                 g_vulkanSwapchain.extent, clearValues, 2);
        vk_cmd_set_viewport(cmd, 0.0f, 0.0f, (float)vk_get_width(), (float)vk_get_height(), 0.0f, 1.0f);

        tri_gpu_object.pushConstants.flags = (activeMode == 3 || !lit) ? PUSH_FLAG_UNLIT : PUSH_FLAG_LIT;
        const struct mat4* viewMat = (activeMode == 3) ? &camera2D.view : &camera3D.view;
        const struct mat4* projMat = (activeMode == 3) ? &camera2D.proj : &camera3D.proj;
        vk_update_camera_uniforms(&tri_gpu_object.uniformBuffer.buffers[g_vulkanSync.currentFrame],
                                  &tri_ubo, viewMat, projMat);

        if (triBatch.batch.indexCount > 0) {
            graphics_object_bind(&tri_gpu_object, cmd, &g_defaultPipelines.triangles);
            graphics_object_draw(&tri_gpu_object, cmd, (uint32_t)triBatch.batch.indexCount, 0, 1);
        }

        triangle_batch_clear(&triBatch);

        vk_cmd_end_render_pass(cmd);
        vk_cmd_end(cmd);

        vk_submit_graphics(cmd);
    }

    vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

    dynamic_allocator_destroy(&modelAlloc);
    graphics_object_destroy(&tri_gpu_object);
    vk_destroy_texture(&context, &atlasTexture);
    cleanup_graphics();

    return EXIT_SUCCESS;
}
