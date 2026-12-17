#include "skybox.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../memory/safe_memory.h"
#include "../image_utils.h"

static const Vertex SKYBOX_VERTS[8] = {
    {{-1,-1,-1}, {1,1,1,1}, {0,0}, {0,0,-1}},
    {{ 1,-1,-1}, {1,1,1,1}, {0,0}, {0,0,-1}},
    {{ 1, 1,-1}, {1,1,1,1}, {0,0}, {0,0,-1}},
    {{-1, 1,-1}, {1,1,1,1}, {0,0}, {0,0,-1}},
    {{-1,-1, 1}, {1,1,1,1}, {0,0}, {0,0, 1}},
    {{ 1,-1, 1}, {1,1,1,1}, {0,0}, {0,0, 1}},
    {{ 1, 1, 1}, {1,1,1,1}, {0,0}, {0,0, 1}},
    {{-1, 1, 1}, {1,1,1,1}, {0,0}, {0,0, 1}},
};

static const uint16_t SKYBOX_INDICES[36] = {
    0,2,1, 2,0,3,   // back
    4,5,6, 6,7,4,   // front
    0,4,7, 7,3,0,   // left
    1,6,5, 6,1,2,   // right
    0,1,5, 5,4,0,   // bottom
    3,6,2, 6,3,7,   // top
};

#ifdef __cplusplus
extern "C" {
#endif

// 1. CREATE
Skybox skybox_create(VulkanContext* ctx, const char* equirectPath, Pipeline* pipeline) {
    Skybox skybox = {0};

    if (pipeline == NULL) {
        pipeline = &g_defaultPipelines.skybox;
    }
    skybox.pipeline = pipeline;

    // Load equirectangular image and convert to 6 cube faces
    int starsW, starsH;
    unsigned char* starsSrc = load_image_pixels(equirectPath, &starsW, &starsH);
    if (!starsSrc) {
        LOG_ERROR("Failed to load skybox texture: %s", equirectPath);
        return skybox;
    }

    int faceSize = starsH / 2;
    unsigned char* faces[6];
    equirectangular_to_cubemap(starsSrc, starsW, starsH, faceSize, faces);
    // starsSrc is on g_scratchArena, no manual free needed

    TextureDesc cubeDesc = {};
    cubeDesc.viewType    = VK_IMAGE_VIEW_TYPE_CUBE;
    cubeDesc.format      = VK_FORMAT_R8G8B8A8_SRGB;
    cubeDesc.width       = (uint32_t)faceSize;
    cubeDesc.height      = (uint32_t)faceSize;
    cubeDesc.layerPixels = (const unsigned char* const*)faces;
    skybox.cubemap       = texture_create(&cubeDesc);

    skybox.object = init_graphics_object(
        ctx, skybox.pipeline, skybox.cubemap,
        (void*)SKYBOX_VERTS, (uint16_t*)SKYBOX_INDICES,
        8, 36, true
    );

    return skybox;
}

// 2. DRAW
void skybox_draw(Skybox* skybox, struct mat4 viewProjection) {
    if (!skybox || skybox->object.pipeline == VK_NULL_HANDLE) return;

    UniformData ubo = {};
    ubo.model = mat4_identity();
    ubo.view = mat4_identity();
    ubo.proj = viewProjection;

    // Upload uniform buffer with current camera matrix
    vk_update_buffer(&skybox->object.uniformBuffer.buffers[g_vulkanSync.currentFrame], &ubo, sizeof(struct UniformData));

    skybox->object.pushConstants.flags = PUSH_FLAG_UNLIT;

    // Draw cube geometry using direct command dispatch
    VkCommandBuffer cmd = g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];
    vk_cmd_bind_pipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, skybox->object.pipeline->graphicsPipeline);
    vk_cmd_set_cull_mode(cmd, skybox->object.pipeline->cullMode);
    if (skybox->object.descriptors.sets[g_vulkanSync.currentFrame] != VK_NULL_HANDLE && skybox->object.pipeline->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_bind_descriptor_sets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    skybox->object.pipeline->pipelineLayout, 0, 1, &skybox->object.descriptors.sets[g_vulkanSync.currentFrame], 0, NULL);
    }
    vk_bind_vertex_buffer(cmd, &skybox->object.vertexBuffer);
    vk_bind_index_buffer(cmd, &skybox->object.indexBuffer);
    if (skybox->object.pipeline->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_push_constants(cmd, skybox->object.pipeline->pipelineLayout,
                              VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                              0, sizeof(PushConstantData), &skybox->object.pushConstants);
    }
    vk_cmd_draw_indexed(cmd, 36, 1, 0, 0, 0);
}

// 3. DESTROY
void skybox_destroy(VulkanContext* ctx, Skybox* skybox) {
    if (!skybox) return;

    destroy_shape(&skybox->object);
    vk_destroy_texture(ctx, &skybox->cubemap);
}

#ifdef __cplusplus
}
#endif

