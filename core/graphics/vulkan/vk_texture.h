#ifndef VK_TEXTURE_H
#define VK_TEXTURE_H

#include "vk_image.h"
#include "vk_staging_buffer.h"
#include "../primitives/pixel.h"

typedef struct TextureDesc {
    VkImageViewType      viewType;
    VkFormat             format;
    uint32_t             width;
    uint32_t             height;
    uint32_t             depth;
    uint32_t             count;
    bool                 nearestFilter; // true = VK_FILTER_NEAREST (crisp pixel art), false = VK_FILTER_LINEAR

    union {
        const unsigned char*        pixels;
        const unsigned char* const* layerPixels;
    };
} TextureDesc;

typedef struct Texture {
    VulkanImage    image;
    VkImageView    imageView;
    VkSampler      sampler;
} Texture;

#ifdef __cplusplus
extern "C" {
#endif

Texture texture_create(const TextureDesc* desc);
Texture texture_create_storage(uint32_t width, uint32_t height, VkFormat format);
void vk_create_texture_image_view(Texture* texture, VkFormat format, VkImageAspectFlags aspectFlags, VkImageViewType viewType, uint32_t layerCount);
void vk_create_texture_sampler(Texture* texture);
void vk_create_texture_sampler_filtered(Texture* texture, VkFilter filter);
void vk_update_texture(Texture* texture, const PixelBuffer* buffer);
void vk_update_texture_raw(Texture* texture, const void* pixelData, VkDeviceSize size);
void vk_update_texture_layer(Texture* texture, uint32_t layerIndex, const void* pixelData, VkDeviceSize size);
void vk_destroy_texture(VulkanContext* context, Texture* texture);
void vk_print_texture(const Texture* self, const char* name);

#ifdef __cplusplus
}
#endif

#endif // VK_TEXTURE_H
