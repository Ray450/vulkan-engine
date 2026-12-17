#ifndef VK_INDEX_BUFFER_H
#define VK_INDEX_BUFFER_H

#include "vk_buffer.h"

typedef struct IndexBuffer {
    VulkanBuffer buffer;
    uint32_t     indexCount;
    VkIndexType  indexType;
    void*        mapped;
} IndexBuffer;

void vk_create_index_buffer(IndexBuffer* self, const void* indices, uint32_t indexCount, VkIndexType indexType, bool isStatic);
void vk_update_index_buffer(IndexBuffer* self, const void* data, VkDeviceSize size);
void vk_bind_index_buffer(VkCommandBuffer cmd, const IndexBuffer* self);
void vk_destroy_index_buffer(IndexBuffer* self);
void vk_print_index_buffer(const IndexBuffer* self, const char* name);

#endif // VK_INDEX_BUFFER_H
