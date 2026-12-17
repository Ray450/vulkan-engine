#include "quad.h"
#include <string.h>
#include <math.h>
#include "../../memory/safe_memory.h"
#include "font_data.h"

// ============================================================================
// STANDALONE TEXTURED QUAD PRIMITIVE
// ============================================================================

GraphicsObject create_quad_object(VulkanContext* context, Pipeline* pipeline, Texture texture) {
    if (!context) {
        LOG_FATAL("create_quad_object: context is NULL");
    }
    if (pipeline == NULL) pipeline = &g_defaultPipelines.triangles;
    if (pipeline == NULL || pipeline->graphicsPipeline == VK_NULL_HANDLE) {
        LOG_FATAL("create_quad_object: Invalid or uninitialized pipeline (pipeline=%p)", (void*)pipeline);
    }
    // 1. Define standard 4-vertex, 6-index quad geometry with UVs
    Vertex vertices[4] = {
        {{-1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0},
        {{ 1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0},
        {{ 1.0f,  1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0},
        {{-1.0f,  1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0}
    };

    uint16_t indices[6] = {
        0, 1, 2,
        2, 3, 0
    };

    // 2. Initialize and return the GraphicsObject by value
    return init_graphics_object(context, pipeline, texture, vertices, indices, 4, 6, true);
}

void destroy_quad_object(GraphicsObject* obj) {
    if (obj) {
        destroy_shape(obj);
    }
}

void quad_draw(GraphicsObject* quad, const struct mat4* view, const struct mat4* proj) {
    if (!quad) return;
    UniformData ubo = {};
    ubo.model = mat4_identity();

    vk_update_camera_uniforms(&quad->uniformBuffer.buffers[g_vulkanSync.currentFrame], 
                              &ubo, 
                              view, proj);

    VkCommandBuffer cmd = g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];
    vk_cmd_bind_pipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, quad->pipeline->graphicsPipeline);
    vk_cmd_set_cull_mode(cmd, quad->cullMode);
    if (quad->descriptors.sets[g_vulkanSync.currentFrame] != VK_NULL_HANDLE && quad->pipeline->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_bind_descriptor_sets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    quad->pipeline->pipelineLayout, 0, 1, &quad->descriptors.sets[g_vulkanSync.currentFrame], 0, NULL);
    }
    vk_bind_vertex_buffer(cmd, &quad->vertexBuffer);
    vk_bind_index_buffer(cmd, &quad->indexBuffer);
    quad->pushConstants.flags = PUSH_FLAG_UNLIT;
    if (quad->pipeline->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_push_constants(cmd, quad->pipeline->pipelineLayout,
                              VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                              0, sizeof(PushConstantData), &quad->pushConstants);
    }
    vk_cmd_draw_indexed(cmd, quad->indexBuffer.indexCount, 1, 0, 0, 0);
}

// ============================================================================
// SOFTWARE CANVAS (CPU PixelBuffer -> Dynamic GPU Texture Quad)
// ============================================================================

Canvas canvas_create_blank(VulkanContext* context, int width, int height, Pipeline* pipeline) {
    Canvas canvas = {0};
    if (!context || width <= 0 || height <= 0) {
        LOG_FATAL("canvas_create_blank: Invalid parameters (context=%p, %dx%d)", (void*)context, width, height);
        return canvas;
    }

    pixel_buffer_init(&canvas.buffer, width, height);
    pixel_clear(&canvas.buffer, 255, 255, 255, 255);

    TextureDesc texDesc = {};
    texDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    texDesc.format   = VK_FORMAT_R8G8B8A8_SRGB;
    texDesc.width    = (uint32_t)width;
    texDesc.height   = (uint32_t)height;
    texDesc.pixels   = canvas.buffer.pixels;
    canvas.texture   = texture_create(&texDesc);
    canvas.quad = create_quad_object(context, pipeline, canvas.texture);

    return canvas;
}

Canvas canvas_create(VulkanContext* context, const char* initialImagePath, Pipeline* pipeline) {
    Canvas canvas = {0};
    if (!context) {
        LOG_FATAL("canvas_create: context is NULL");
        return canvas;
    }

    int w = 0, h = 0;
    unsigned char* pixels = NULL;
    if (initialImagePath) {
        pixels = load_image_pixels(initialImagePath, &w, &h);
    }

    if (!pixels || w <= 0 || h <= 0) {
        LOG_WARN("canvas_create: Could not load '%s', creating blank 256x256 canvas", initialImagePath ? initialImagePath : "NULL");
        return canvas_create_blank(context, 256, 256, pipeline);
    }

    TextureDesc texDesc = {};
    texDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    texDesc.format   = VK_FORMAT_R8G8B8A8_SRGB;
    texDesc.width    = (uint32_t)w;
    texDesc.height   = (uint32_t)h;
    texDesc.pixels   = pixels;
    canvas.texture   = texture_create(&texDesc);
    canvas.quad = create_quad_object(context, pipeline, canvas.texture);
    pixel_buffer_init(&canvas.buffer, canvas.texture.image.width, canvas.texture.image.height);

    // Seed the CPU pixel buffer with the initial image pixels
    size_t byteCount = (size_t)canvas.buffer.width * canvas.buffer.height * 4;
    safe_memcpy(canvas.buffer.pixels, byteCount, pixels, byteCount);

    return canvas;
}

void canvas_update(Canvas* canvas) {
    if (!canvas || !canvas->buffer.pixels) return;
    vk_update_texture(&canvas->texture, &canvas->buffer);
}

void canvas_draw(Canvas* canvas, const struct mat4* view, const struct mat4* proj) {
    if (!canvas) return;
    quad_draw(&canvas->quad, view, proj);
}

void canvas_destroy(VulkanContext* context, Canvas* canvas) {
    if (!canvas) return;
    pixel_buffer_free(&canvas->buffer);
    destroy_quad_object(&canvas->quad);
    if (context && canvas->texture.imageView != VK_NULL_HANDLE) {
        vk_destroy_texture(context, &canvas->texture);
    }
    memset(canvas, 0, sizeof(Canvas));
}
