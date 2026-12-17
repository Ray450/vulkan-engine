#ifndef VK_UNIFORM_BUFFER_H
#define VK_UNIFORM_BUFFER_H

#include "vk_buffer.h"

typedef struct UniformBuffer {
    VulkanBuffer buffers[MAX_FRAMES_IN_FLIGHT];
    VkDeviceSize size;
} UniformBuffer;

void vk_create_uniform_buffer(UniformBuffer* self, VkDeviceSize size);
void vk_update_uniform_buffer(UniformBuffer* self, uint32_t frameIndex, const void* data, VkDeviceSize size);
void vk_destroy_uniform_buffer(UniformBuffer* self);
void vk_print_uniform_buffer(const UniformBuffer* self, const char* name);

#endif // VK_UNIFORM_BUFFER_H
