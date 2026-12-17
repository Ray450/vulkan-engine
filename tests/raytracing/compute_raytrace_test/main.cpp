#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include "../../../core/graphics/primitives/primitives.h"
#include "../../../core/graphics/vulkan/vulkan_core.h"

#define MAX_SPHERES 32

static const Vertex QUAD_VERTS[4] = {
    {{-1.0f, -1.0f, 0.0f}, {1,1,1,1}, {0.0f, 0.0f}, {0,0,1}, 0},
    {{ 1.0f, -1.0f, 0.0f}, {1,1,1,1}, {1.0f, 0.0f}, {0,0,1}, 0},
    {{ 1.0f,  1.0f, 0.0f}, {1,1,1,1}, {1.0f, 1.0f}, {0,0,1}, 0},
    {{-1.0f,  1.0f, 0.0f}, {1,1,1,1}, {0.0f, 1.0f}, {0,0,1}, 0},
};

static const uint16_t QUAD_INDICES[6] = { 0, 1, 2, 2, 3, 0 };

static RtSphere make_sphere(float x, float y, float z, float r,
                            float ar, float ag, float ab, float rough,
                            float er, float eg, float eb, float matType) {
    RtSphere s = {
        {x, y, z, r},
        {ar, ag, ab, rough},
        {er, eg, eb, matType}
    };
    return s;
}

static uint32_t build_scene(RtSphere* out, int sceneMode, float t) {
    uint32_t n = 0;
    if (sceneMode == 0) {
        // Scene 1: Studio Spheres (Checkered Ground + Glass + Chrome + Gold + Matte + Glowing Orbs)
        out[n++] = make_sphere(0.0f, -100.8f, 0.0f, 100.0f, 0.7f, 0.7f, 0.7f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(0.0f,  0.0f,   0.0f,   0.80f, 0.96f, 0.99f, 1.0f, 0.0f, 0,0,0, RT_MAT_GLASS);
        out[n++] = make_sphere(cosf(t) * 1.85f, -0.22f, sinf(t) * 1.85f, 0.58f, 0.92f, 0.94f, 0.98f, 0.02f, 0,0,0, RT_MAT_METAL);
        out[n++] = make_sphere(cosf(t + 2.1f) * 1.95f, -0.30f, sinf(t + 2.1f) * 1.95f, 0.50f, 1.0f, 0.76f, 0.30f, 0.12f, 0,0,0, RT_MAT_METAL);
        out[n++] = make_sphere(cosf(t + 4.2f) * 1.80f, -0.32f, sinf(t + 4.2f) * 1.80f, 0.48f, 0.85f, 0.22f, 0.22f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(-2.4f, 1.8f, -1.2f, 0.55f, 1.0f, 1.0f, 1.0f, 0.0f, 5.5f, 4.8f, 3.8f, RT_MAT_EMISSIVE);
        out[n++] = make_sphere( 2.4f, 1.4f,  1.6f, 0.45f, 1.0f, 1.0f, 1.0f, 0.0f, 1.8f, 4.2f, 6.0f, RT_MAT_EMISSIVE);
    } else {
        // Scene 2: Cornell Box (giant spheres forming walls -> classic red/green color bleed!)
        const float R = 1000.0f;
        out[n++] = make_sphere(0.0f, -R - 1.0f, 0.0f, R, 0.75f, 0.75f, 0.75f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(0.0f,  R + 2.6f, 0.0f, R, 0.75f, 0.75f, 0.75f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(0.0f,  0.0f,  R + 3.2f, R, 0.75f, 0.75f, 0.75f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(-R - 2.4f, 0.0f, 0.0f, R, 0.85f, 0.14f, 0.12f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere( R + 2.4f, 0.0f, 0.0f, R, 0.14f, 0.80f, 0.18f, 1.0f, 0,0,0, RT_MAT_DIFFUSE);
        out[n++] = make_sphere(0.0f, 2.55f, 0.5f, 0.65f, 1.0f, 1.0f, 1.0f, 0.0f, 10.0f, 9.2f, 7.8f, RT_MAT_EMISSIVE);
        out[n++] = make_sphere(-0.95f, -0.30f,  0.85f, 0.70f, 0.94f, 0.95f, 0.98f, 0.02f, 0,0,0, RT_MAT_METAL);
        out[n++] = make_sphere( 0.95f, -0.35f,  0.35f, 0.65f, 0.96f, 0.99f, 1.00f, 0.00f, 0,0,0, RT_MAT_GLASS);
        out[n++] = make_sphere( 0.00f, -0.58f, -0.55f, 0.42f, 0.88f, 0.85f, 0.80f, 1.00f, 0,0,0, RT_MAT_DIFFUSE);
    }
    return n;
}

int main() {
    LOG_INFO("Compute Ray Tracing Test starting...");

    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_compute_resources();
    init_default_pipelines("../../../core/shaders/compiled");

    // 1. Compute raytracer subsystem (global compute_raytrace.comp)
    ComputeRaytracer rt = compute_raytrace_create(
        "../../../core/shaders/compiled/compute_raytrace.comp.spv",
        WIDTH, HEIGHT,
        1,           // maxTriangles (unused in sphere test)
        MAX_SPHERES
    );

    // 2. Fullscreen display quad sampling rt.displayTex using global triangle pipeline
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

    // Interactive state
    int sceneMode = 0;         // 0 = Studio Spheres, 1 = Cornell Box
    uint32_t renderMode = RT_MODE_PATH_TRACE;
    bool paused = false;
    bool prevTab = false, prevSpace = false, prev1 = false, prev2 = false;

    float camYaw = 0.0f, camPitch = 0.24f, camDist = 5.2f;
    float animTime = 0.4f;

    RtSphere spheres[MAX_SPHERES] = {};
    uint32_t sphereCount = build_scene(spheres, sceneMode, animTime);
    compute_raytrace_set_spheres(&rt, spheres, sphereCount);

    LOG_INFO("Controls: WASD/Arrows(Q/E zoom): Orbit | [TAB]PathTrace/Whitted | [1]Studio [2]CornellBox | [SPACE]Reset/Pause");

    sys_start_time();
    float lastTimeSec = sys_platform_get_elapsed_time();

    while (sys_process_events()) {
        float nowSec = sys_platform_get_elapsed_time();
        float dt = nowSec - lastTimeSec;
        lastTimeSec = nowSec;
        if (dt > 0.05f) dt = 0.05f;

        bool cameraMoved = false;
        if (sys_get_key_state(KEY_A) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_LEFT)  == KEY_PRESSED) { camYaw -= 1.4f * dt; cameraMoved = true; }
        if (sys_get_key_state(KEY_D) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_RIGHT) == KEY_PRESSED) { camYaw += 1.4f * dt; cameraMoved = true; }
        if (sys_get_key_state(KEY_W) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_UP)    == KEY_PRESSED) { camPitch = fminf(1.25f, camPitch + 1.0f * dt); cameraMoved = true; }
        if (sys_get_key_state(KEY_S) == KEY_PRESSED || sys_get_key_state(KEY_ARROW_DOWN)  == KEY_PRESSED) { camPitch = fmaxf(-0.15f, camPitch - 1.0f * dt); cameraMoved = true; }
        if (sys_get_key_state(KEY_Q) == KEY_PRESSED) { camDist = fminf(10.0f, camDist + 3.0f * dt); cameraMoved = true; }
        if (sys_get_key_state(KEY_E) == KEY_PRESSED) { camDist = fmaxf(2.4f,  camDist - 3.0f * dt); cameraMoved = true; }

        bool tabDown = (sys_get_key_state(KEY_TAB) == KEY_PRESSED);
        if (tabDown && !prevTab) {
            renderMode = (renderMode == RT_MODE_PATH_TRACE) ? RT_MODE_WHITTED : RT_MODE_PATH_TRACE;
            compute_raytrace_reset_accum(&rt);
            LOG_INFO("Render mode: %s", renderMode == RT_MODE_PATH_TRACE ? "PROGRESSIVE PATH TRACING (GI + Soft Shadows)" : "REAL-TIME WHITTED RT");
        }
        prevTab = tabDown;

        bool k1 = (sys_get_key_state(KEY_1) == KEY_PRESSED);
        bool k2 = (sys_get_key_state(KEY_2) == KEY_PRESSED);
        if (k1 && !prev1) { sceneMode = 0; camYaw = 0.0f; camPitch = 0.24f; camDist = 5.2f; cameraMoved = true; }
        if (k2 && !prev2) { sceneMode = 1; camYaw = 0.0f; camPitch = 0.08f; camDist = 4.6f; cameraMoved = true; }
        prev1 = k1; prev2 = k2;

        bool spaceDown = (sys_get_key_state(KEY_SPACE) == KEY_PRESSED);
        if (spaceDown && !prevSpace) {
            if (renderMode == RT_MODE_PATH_TRACE) compute_raytrace_reset_accum(&rt);
            else paused = !paused;
        }
        prevSpace = spaceDown;

        if (cameraMoved) {
            compute_raytrace_reset_accum(&rt);
            sphereCount = build_scene(spheres, sceneMode, animTime);
            compute_raytrace_set_spheres(&rt, spheres, sphereCount);
        } else if (renderMode == RT_MODE_WHITTED && !paused) {
            animTime += dt * 0.7f;
            sphereCount = build_scene(spheres, sceneMode, animTime);
            compute_raytrace_set_spheres(&rt, spheres, sphereCount);
        }

        RtFrameParams params = {};
        params.camPos = (Vec3){
            sinf(camYaw) * cosf(camPitch) * camDist,
            sinf(camPitch) * camDist + 0.1f,
            -cosf(camYaw) * cosf(camPitch) * camDist
        };
        params.camTarget  = (Vec3){0.0f, 0.05f, 0.0f};
        params.camUp      = (Vec3){0.0f, 1.0f, 0.0f};
        params.fovScale   = 1.65f;
        params.lightDir   = (Vec4){0.55f, 0.65f, -0.52f, 0.18f};
        params.renderMode = renderMode;
        params.sceneFlags = RT_FLAG_SHADOWS | RT_FLAG_REFLECTIONS | (sceneMode == 0 ? RT_FLAG_CHECKER_GROUND : 0u);
        params.upAxis     = 0; // Y-up
        params.skyMode    = (uint32_t)sceneMode;

        // Record compute ray-trace dispatch + fullscreen display pass in one command buffer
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
