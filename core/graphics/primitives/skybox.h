#ifndef SKYBOX_H
#define SKYBOX_H

#include "../vulkan/vulkan_core.h"

typedef struct Skybox {
    GraphicsObject object;
    Pipeline* pipeline;
    Texture cubemap;
} Skybox;

#ifdef __cplusplus
extern "C" {
#endif

// 1. CREATE
Skybox skybox_create(VulkanContext* ctx, const char* equirectPath, Pipeline* pipeline);

// 2. DRAW
void skybox_draw(Skybox* skybox, struct mat4 viewProjection);

// 3. DESTROY
void skybox_destroy(VulkanContext* ctx, Skybox* skybox);

#ifdef __cplusplus
}
#endif

#endif // SKYBOX_H

