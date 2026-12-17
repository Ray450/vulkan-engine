#ifndef VK_SHADOW_MAP_H
#define VK_SHADOW_MAP_H

#include "vk_core.h"
#include "vk_texture.h"
#include "vk_command.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ShadowMap {
    Texture       depthTexture;
    VkRenderPass  renderPass;
    VkFramebuffer framebuffer;
    uint32_t      width;
    uint32_t      height;
} ShadowMap;

ShadowMap shadow_map_create(uint32_t width, uint32_t height);
void      shadow_map_begin_pass(const ShadowMap* sm, VkCommandBuffer cmd);
void      shadow_map_end_pass(VkCommandBuffer cmd);
void      shadow_map_destroy(ShadowMap* sm);

#ifdef __cplusplus
}
#endif

#endif // VK_SHADOW_MAP_H
