#ifndef VK_IMAGE_H
#define VK_IMAGE_H

#include "vk_core.h"
#include "vk_command.h"

typedef struct VulkanImage {
    VkImage        handle;
    VulkanAllocation allocation;
    VkImageType    imageType;
    VkFormat       format;
    uint32_t       width;
    uint32_t       height;
    uint32_t       depth;
    uint32_t       mipLevels;
    uint32_t       layerCount;
    VkImageLayout  currentLayout;
} VulkanImage;

#ifdef __cplusplus
extern "C" {
#endif

void vk_create_image(VkImageType imageType, uint32_t width, uint32_t height, uint32_t depth, uint32_t layerCount, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties, VulkanImage* outImage, VkImageCreateFlags flags);
void vk_destroy_image(VulkanImage* image);
VkImageView vk_create_image_view(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags, VkImageViewType viewType, uint32_t layerCount);
void vk_transition_image_layout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t baseLayer, uint32_t layerCount);
void vk_transition_image_layout_fast(VulkanContext* context, VkCommandBuffer commandBuffer, VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t baseLayer, uint32_t layerCount);
void vk_copy_buffer_to_image(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height);
void vk_copy_buffer_to_image_fast(VulkanContext* context, VkCommandBuffer commandBuffer, VkBuffer buffer, VkDeviceSize bufferOffset, VkImage image, uint32_t width, uint32_t height, uint32_t depth, uint32_t baseLayer, uint32_t layerCount);
void vk_print_image_info(const VulkanImage* image, const char* name);

#ifdef __cplusplus
}
#endif

#endif // VK_IMAGE_H
