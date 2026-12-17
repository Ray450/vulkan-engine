#ifndef QUAD_H
#define QUAD_H

#include "../vulkan/vulkan_core.h"
#include "pixel.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// STANDALONE TEXTURED QUAD PRIMITIVE
// ============================================================================

GraphicsObject create_quad_object(VulkanContext* context, Pipeline* pipeline, Texture texture);
void destroy_quad_object(GraphicsObject* obj);
void quad_draw(GraphicsObject* quad, const struct mat4* view, const struct mat4* proj);

// ============================================================================
// SOFTWARE CANVAS (CPU PixelBuffer -> Dynamic GPU Texture Quad)
// ============================================================================

typedef struct Canvas {
    PixelBuffer    buffer;   // CPU pixel memory for software rasterization
    Texture        texture;  // Dynamic GPU texture resource
    GraphicsObject quad;     // Standalone textured quad display object
} Canvas;

Canvas canvas_create(VulkanContext* context, const char* initialImagePath, Pipeline* pipeline);
Canvas canvas_create_blank(VulkanContext* context, int width, int height, Pipeline* pipeline);
void canvas_update(Canvas* canvas);
void canvas_draw(Canvas* canvas, const struct mat4* view, const struct mat4* proj);
void canvas_destroy(VulkanContext* context, Canvas* canvas);

#ifdef __cplusplus
}
#endif

#endif // QUAD_H
