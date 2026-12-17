#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "../../../core/graphics/primitives/primitives.h"
#include "../../../core/graphics/vulkan/vulkan_core.h"

#define MAX_RT_TRIANGLES 1024

static const Vertex QUAD_VERTS[4] = {
    {{-1.0f, -1.0f, 0.0f}, {1,1,1,1}, {0.0f, 0.0f}, {0,0,1}, 0},
    {{ 1.0f, -1.0f, 0.0f}, {1,1,1,1}, {1.0f, 0.0f}, {0,0,1}, 0},
    {{ 1.0f,  1.0f, 0.0f}, {1,1,1,1}, {1.0f, 1.0f}, {0,0,1}, 0},
    {{-1.0f,  1.0f, 0.0f}, {1,1,1,1}, {0.0f, 1.0f}, {0,0,1}, 0},
};

static const uint16_t QUAD_INDICES[6] = { 0, 1, 2, 2, 3, 0 };

int main() {
    LOG_INFO("TriangleBatch Compute Ray Tracing Test starting...");

    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_compute_resources();
    init_default_pipelines("../../../core/shaders/compiled");

    // 1. Compute raytracer subsystem (global compute_raytrace.comp)
    ComputeRaytracer rt = compute_raytrace_create(
        "../../../core/shaders/compiled/compute_raytrace.comp.spv",
        WIDTH, HEIGHT,
        MAX_RT_TRIANGLES,
        1 // maxSpheres (unused in triangle-only test)
    );

    // 2. Pure CPU TriangleBatch (uses color.a as reflectivity)
    Atlas dummyAtlas = atlas_create(1);
    atlas_build(&dummyAtlas);
    TriangleBatch triBatch = triangle_batch_create(&g_scratchArena, MAX_SHAPE_VERTS, MAX_SHAPE_INDICES, &dummyAtlas);

    // 3. Fullscreen display quad sampling rt.displayTex using global triangle pipeline
    DescriptorBinding displayBindings[] = {
        { .binding = 0, .type = BINDING_SELF_UNIFORM_BUFFER },
        { .binding = 1, .type = BINDING_TEXTURE, .texture = &rt.displayTex },
        { .binding = 2, .type = BINDING_SELF_INSTANCE_BUFFER },
    };

    GraphicsObjectDesc quadDesc = {};
    quadDesc.pipeline     = &g_defaultPipelines.triangles;
    quadDesc.texture      = rt.displayTex;
    quadDesc.vertices     = (void*)QUAD_VERTS;
    quadDesc.vertexCount  = 4;
    quadDesc.indices      = (void*)QUAD_INDICES;
    quadDesc.indexCount   = 6;
    quadDesc.maxInstances = 1;
    quadDesc.cullMode     = VK_CULL_MODE_NONE;
    quadDesc.isStatic     = true;
    quadDesc.bindings     = displayBindings;
    quadDesc.bindingCount = 3;
    GraphicsObject displayQuad = graphics_object_create(&quadDesc);
    ((Vec4*)displayQuad.instanceBuffer.mapped)[0] = {0.0f, 0.0f, 0.0f, 0.0f};
    displayQuad.pushConstants.flags = PUSH_FLAG_UNLIT;

    float camYaw = -1.57f, camPitch = 0.45f, camDist = 6.2f;
    float lightYaw = 0.7f, lightElev = 0.85f;
    float animTime = 0.0f;
    bool paused = false, enableShadows = true, enableReflections = true;
    bool prevSpace = false, prevT = false, prevR = false;

    LOG_INFO("Controls: WASD/Arrows(Q/E zoom): Orbit | J/L/I/K: Move Sun | [SPACE]Pause | [T]Shadows | [R]Reflections");

    sys_start_time();
    float lastTimeSec = sys_platform_get_elapsed_time();

    while (sys_process_events()) {
        float nowSec = sys_platform_get_elapsed_time();
        float dt = nowSec - lastTimeSec;
        lastTimeSec = nowSec;
        if (dt > 0.05f) dt = 0.05f;
        if (!paused) animTime += dt;

        // Controls
        if (sys_get_key_state(KEY_A) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_LEFT)  == KEY_PRESSED) camYaw -= 1.5f * dt;
        if (sys_get_key_state(KEY_D) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_RIGHT) == KEY_PRESSED) camYaw += 1.5f * dt;
        if (sys_get_key_state(KEY_W) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_UP)    == KEY_PRESSED) camPitch = fminf(1.40f, camPitch + 1.1f * dt);
        if (sys_get_key_state(KEY_S) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_DOWN)  == KEY_PRESSED) camPitch = fmaxf(0.08f, camPitch - 1.1f * dt);
        if (sys_get_key_state(KEY_Q) == KEY_PRESSED) camDist = fminf(12.0f, camDist + 3.5f * dt);
        if (sys_get_key_state(KEY_E) == KEY_PRESSED) camDist = fmaxf(2.4f,  camDist - 3.5f * dt);

        if (sys_get_key_state(KEY_J) == KEY_PRESSED) lightYaw  -= 1.4f * dt;
        if (sys_get_key_state(KEY_L) == KEY_PRESSED) lightYaw  += 1.4f * dt;
        if (sys_get_key_state(KEY_I) == KEY_PRESSED) lightElev = fminf(1.45f, lightElev + 1.0f * dt);
        if (sys_get_key_state(KEY_K) == KEY_PRESSED) lightElev = fmaxf(0.18f, lightElev - 1.0f * dt);

        bool spaceDown = (sys_get_key_state(KEY_SPACE) == KEY_PRESSED);
        if (spaceDown && !prevSpace) paused = !paused;
        prevSpace = spaceDown;

        bool tDown = (sys_get_key_state(KEY_T) == KEY_PRESSED);
        if (tDown && !prevT) { enableShadows = !enableShadows; LOG_INFO("Ray-traced shadows: %s", enableShadows ? "ON" : "OFF"); }
        prevT = tDown;

        bool rDown = (sys_get_key_state(KEY_R) == KEY_PRESSED);
        if (rDown && !prevR) { enableReflections = !enableReflections; LOG_INFO("Ray-traced reflections: %s", enableReflections ? "ON" : "OFF"); }
        prevR = rDown;

        // =========================================================
        // 1. BUILD 3D SCENE USING STANDARD TriangleBatch API
        //    (color.a = reflectivity for the ray tracer)
        // =========================================================
        AtlasRegion reg = dummyAtlas.regions[0];

        // Reflective ground quad (2 triangles)
        Vertex ground[4] = {
            {{-5.0f, -5.0f, -0.50f}, {0.36f, 0.40f, 0.48f, 0.35f}, {0,0}, {0,0,1}, 0},
            {{ 5.0f, -5.0f, -0.50f}, {0.36f, 0.40f, 0.48f, 0.35f}, {1,0}, {0,0,1}, 0},
            {{ 5.0f,  5.0f, -0.50f}, {0.36f, 0.40f, 0.48f, 0.35f}, {1,1}, {0,0,1}, 0},
            {{-5.0f,  5.0f, -0.50f}, {0.36f, 0.40f, 0.48f, 0.35f}, {0,1}, {0,0,1}, 0},
        };
        uint16_t groundIdx[6] = {0, 1, 2, 2, 3, 0};
        triangle_batch_render_mesh(&triBatch, (Vec3){0,0,0}, ground, 4, groundIdx, 6, (Vec4){1,1,1,1}, reg);

        // Center rotating glossy cube (12 triangles)
        struct mat4 cubeM = mat4_identity();
        cubeM = mat4_rotate(cubeM, animTime * 0.85f, (Vec3){0, 0, 1});
        cubeM = mat4_rotate(cubeM, animTime * 0.45f, (Vec3){1, 0, 0});
        cubeM = mat4_translate(cubeM, (Vec3){0.0f, 0.0f, 0.30f});
        triangle_batch_set_transform(&triBatch, cubeM);
        triangle_batch_render_cube(&triBatch, (Vec3){0,0,0}, (Vec3){0.95f, 0.95f, 0.95f}, (Vec4){0.95f, 0.30f, 0.25f, 0.45f}, reg);
        triangle_batch_reset_transform(&triBatch);

        // Orbiting gold pyramid (6 triangles)
        struct mat4 pyrM = mat4_identity();
        pyrM = mat4_rotate(pyrM, -animTime * 0.9f, (Vec3){0, 0, 1});
        pyrM = mat4_translate(pyrM, (Vec3){cosf(animTime * 0.6f) * 2.1f, sinf(animTime * 0.6f) * 2.1f, -0.05f});
        triangle_batch_set_transform(&triBatch, pyrM);
        triangle_batch_render_pyramid(&triBatch, (Vec3){0,0,0}, 0.95f, (Vec4){0.98f, 0.78f, 0.22f, 0.55f}, reg);
        triangle_batch_reset_transform(&triBatch);

        // Cyan faceted cone
        triangle_batch_render_cone(&triBatch, (Vec3){-1.9f, 1.3f, 0.0f}, 0.48f, 1.05f, 12, (Vec4){0.20f, 0.85f, 0.95f, 0.25f}, reg);

        // Bouncing emerald low-poly sphere
        triangle_batch_render_sphere(&triBatch, (Vec3){1.8f, 1.4f, 0.15f + 0.35f * fabsf(sinf(animTime * 2.0f))},
                                     0.52f, 8, 12, (Vec4){0.25f, 0.92f, 0.45f, 0.35f}, reg);

        // 2. Upload TriangleBatch -> ComputeRaytracer SSBO and clear CPU batch
        compute_raytrace_upload_vertices(&rt, triBatch.batch.vertices, triBatch.batch.indices, triBatch.batch.indexCount);
        triangle_batch_clear(&triBatch);

        RtFrameParams params = {};
        params.camPos = (Vec3){
            camDist * cosf(camPitch) * cosf(camYaw),
            camDist * cosf(camPitch) * sinf(camYaw),
            camDist * sinf(camPitch)
        };
        params.camTarget  = (Vec3){0.0f, 0.0f, 0.15f};
        params.camUp      = (Vec3){0.0f, 0.0f, 1.0f};
        params.fovScale   = 1.65f;
        params.lightDir   = (Vec4){
            cosf(lightElev) * cosf(lightYaw),
            cosf(lightElev) * sinf(lightYaw),
            sinf(lightElev),
            0.22f
        };
        params.renderMode = RT_MODE_WHITTED;
        params.sceneFlags = (enableShadows ? RT_FLAG_SHADOWS : 0u) | (enableReflections ? RT_FLAG_REFLECTIONS : 0u);
        params.upAxis     = 1; // Z-up
        params.skyMode    = 0;

        // 3. Compute ray trace -> fullscreen display quad
        VkCommandBuffer cmd = vk_acquire_graphics_command();
        vk_cmd_begin(cmd);

        compute_raytrace_process(&rt, cmd, &params);

        VkClearValue clearValues[2] = {
            {.color = {{0.0f, 0.0f, 0.0f, 1.0f}}},
            {.depthStencil = {1.0f, 0}}
        };

        vk_cmd_begin_render_pass(cmd, g_vulkanRenderPass.handle,
                                 g_vulkanSwapchain.framebuffers[g_vulkanSwapchain.currentImageIndex],
                                 g_vulkanSwapchain.extent, clearValues, 2);
        vk_cmd_set_viewport(cmd, 0.0f, 0.0f, (float)vk_get_width(), (float)vk_get_height(), 0.0f, 1.0f);

        UniformData ubo = {};
        ubo.model = mat4_identity();
        ubo.view  = mat4_identity();
        ubo.proj  = mat4_identity();
        vk_update_buffer(&displayQuad.uniformBuffer.buffers[g_vulkanSync.currentFrame], &ubo, sizeof(UniformData));

        graphics_object_bind(&displayQuad, cmd, &g_defaultPipelines.triangles);
        graphics_object_draw(&displayQuad, cmd, 6, 0, 1);

        vk_cmd_end_render_pass(cmd);
        vk_cmd_end(cmd);

        vk_submit_graphics(cmd);
    }

    vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

    graphics_object_destroy(&displayQuad);
    compute_raytrace_destroy(&rt);
    cleanup_graphics();

    return EXIT_SUCCESS;
}
