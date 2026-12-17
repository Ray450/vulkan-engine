#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

#include "../../core/platform/sys.h"
#include "../../core/math/matrix.h"
#include "../../core/math/camera.h"
#include "../../core/graphics/vulkan/vulkan_core.h"
#include "../../core/graphics/primitives/primitives.h"
#include "solar_system_vulkan.c"

// ---- camera pan (arrow keys) -----------------------------------------------
static float xPos2 = 0.0f;
static float yPos2 = 0.0f;

// ---- input -----------------------------------------------------------------
static void processInput(void)
{
    if (sys_get_key_state(KEY_ARROW_UP)    == KEY_PRESSED) yPos2 += 0.01f;
    if (sys_get_key_state(KEY_ARROW_DOWN)  == KEY_PRESSED) yPos2 -= 0.01f;
    if (sys_get_key_state(KEY_ARROW_LEFT)  == KEY_PRESSED) xPos2 -= 0.01f;
    if (sys_get_key_state(KEY_ARROW_RIGHT) == KEY_PRESSED) xPos2 += 0.01f;

    if (sys_get_key_state(KEY_Q) == KEY_PRESSED) solar_system_zoom(0.98f);
    if (sys_get_key_state(KEY_E) == KEY_PRESSED) solar_system_zoom(1.02f);
    if (sys_get_key_state(KEY_A) == KEY_PRESSED) solar_system_radius(0.98f);
    if (sys_get_key_state(KEY_D) == KEY_PRESSED) solar_system_radius(1.02f);
}

// ---- main ------------------------------------------------------------------
int main(void)
{
    sys_create_window(&window.handle, WIDTH, HEIGHT);
    init_vulkan_core(&window.handle);
    init_graphics_resources();
    init_default_pipelines("../../core/shaders/compiled");

    // ---- build texture atlas -----------------------------------------------
    // Slot 0 is Atlas's reserved solid white pixel.
    // Slots 1-9: planet surfaces. Slot 10: Saturn ring.
    const char* texturePaths[] = {
        "../../assets/2k_sun.jpg",               // 1  Sun
        "../../assets/2k_mercury.jpg",           // 2  Mercury
        "../../assets/2k_venus_surface.jpg",     // 3  Venus
        "../../assets/2k_earth_daymap.jpg",      // 4  Earth
        "../../assets/2k_mars.jpg",              // 5  Mars
        "../../assets/2k_jupiter.jpg",           // 6  Jupiter
        "../../assets/2k_saturn.jpg",            // 7  Saturn
        "../../assets/2k_uranus.jpg",            // 8  Uranus
        "../../assets/2k_neptune.jpg",           // 9  Neptune
        "../../assets/2k_saturn_ring_alpha.png", // 10 Saturn ring
    };
    int texCount = (int)(sizeof(texturePaths) / sizeof(texturePaths[0]));

    Atlas atlas = atlas_create(16);
    for (int i = 0; i < texCount; i++) {
        atlas_append_image(&atlas, texturePaths[i]);
    }
    atlas_build(&atlas);

    TextureDesc atlasTexDesc = {};
    atlasTexDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    atlasTexDesc.format   = VK_FORMAT_R8G8B8A8_SRGB;
    atlasTexDesc.width    = (uint32_t)atlas.image.width;
    atlasTexDesc.height   = (uint32_t)atlas.image.height;
    atlasTexDesc.pixels   = atlas.image.pixels;
    Texture atlasTexture  = texture_create(&atlasTexDesc);

    // ---- dynamic triangle batch & GPU object -------------------------------
    TriangleBatch triBatch = triangle_batch_create(NULL, MAX_SHAPE_VERTS, MAX_SHAPE_INDICES, &atlas);
    GraphicsObject gpuObj  = init_graphics_object(
        &context,
        &g_defaultPipelines.triangles,
        atlasTexture,
        triBatch.batch.vertices,
        triBatch.batch.indices,
        MAX_SHAPE_VERTS,
        MAX_SHAPE_INDICES,
        false
    );

    // ---- init solar system & skybox ----------------------------------------
    solar_system_init();
    Skybox skybox = skybox_create(&context, "../../assets/2k_stars.jpg", &g_defaultPipelines.skybox);

    float aspect = (float)g_vulkanSwapchain.extent.width / (float)g_vulkanSwapchain.extent.height;
    Camera3D cam = camera3d_create(
        (Vec3){ 0.0f, 0.0f, 2.5f },
        (Vec3){ 0.0f, 0.0f, 0.0f },
        (Vec3){ 0.0f, 1.0f, 0.0f },
        45.0f, aspect, 0.1f, 100.0f
    );

    sys_start_time();
    while (sys_process_events())
    {
        if (sys_get_key_state(KEY_ESCAPE) == KEY_PRESSED) break;

        uint32_t imageIndex = vk_acquire_next_image();
        if (imageIndex == UINT32_MAX) continue;

        processInput();
        solar_system_update();

        aspect = (float)g_vulkanSwapchain.extent.width / (float)g_vulkanSwapchain.extent.height;
        camera3d_update(&cam, cam.position, cam.target, cam.up, aspect);

        VkCommandBuffer cmd = g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];
        vk_cmd_begin(cmd);

        VkClearValue clearValues[2] = {};
        clearValues[0].color        = { { 0.0f, 0.0f, 0.02f, 1.0f } };
        clearValues[1].depthStencil = { 1.0f, 0 };

        vk_cmd_begin_render_pass(
            cmd, g_vulkanRenderPass.handle,
            g_vulkanSwapchain.framebuffers[imageIndex],
            g_vulkanSwapchain.extent, clearValues, 2
        );
        vk_cmd_set_viewport(
            cmd, 0.0f, 0.0f,
            (float)g_vulkanSwapchain.extent.width,
            (float)g_vulkanSwapchain.extent.height,
            0.0f, 1.0f
        );

        skybox_draw(&skybox, cam.viewProj);
        solar_system_draw(&triBatch, &gpuObj, &atlas, &cam, cmd, xPos2, yPos2);

        vk_cmd_end_render_pass(cmd);
        vk_cmd_end(cmd);

        vk_present_image(imageIndex);
    }

    // ---- cleanup -----------------------------------------------------------
    vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

    solar_system_cleanup();
    skybox_destroy(&context, &skybox);
    destroy_shape(&gpuObj);
    vk_destroy_texture(&context, &atlasTexture);
    atlas_destroy(&atlas);

    cleanup_graphics();
    cleanup_vulkan_core();
    sys_destroy_window(window.handle);

    return EXIT_SUCCESS;
}
