#ifndef VK_BUFFER_H
#define VK_BUFFER_H

#include "vk_core.h"
#include "vk_staging_buffer.h"
#include "vk_command.h"

typedef struct {
    VulkanAllocation allocation;
    void* mapped;
    VkBuffer       handle;
    VkDeviceSize   allocated_size;
    VkDeviceSize   requested_size;
    uint32_t       memory_type_index;
    VkBufferUsageFlags    usage;
    VkMemoryPropertyFlags properties;
    bool           is_locked;
} VulkanBuffer;

void vk_create_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VulkanBuffer* outBuffer);
void vk_create_buffer_with_data(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, void* data, VulkanBuffer* outBuffer);
void vk_update_buffer(VulkanBuffer* buffer, void* data, size_t size);
void vk_copy_buffer(VkBuffer srcBuffer, VkDeviceSize srcOffset, VkBuffer dstBuffer, VkDeviceSize dstOffset, VkDeviceSize size);
void vk_destroy_buffer(VulkanBuffer* buffer);
void vk_buffer_flush(VulkanBuffer* buffer);
void vk_print_buffer(VulkanBuffer* buffer, const char* name);
void vk_print_buffer_contents(VulkanBuffer* buffer, const char* label, const float* data, uint32_t numElements);

#endif // VK_BUFFER_H
