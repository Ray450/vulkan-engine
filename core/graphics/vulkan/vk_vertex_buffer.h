#ifndef VK_VERTEX_BUFFER_H
#define VK_VERTEX_BUFFER_H

#include "vk_buffer.h"

typedef struct VertexBuffer {
    VulkanBuffer buffer;
    uint32_t     vertexCount;
    uint32_t     vertexSize;
    void*        mapped;
} VertexBuffer;

void vk_create_vertex_buffer(VertexBuffer* self, const void* vertices, uint32_t vertexCount, uint32_t vertexSize, bool isStatic);
void vk_update_vertex_buffer(VertexBuffer* self, const void* data, VkDeviceSize size);
void vk_bind_vertex_buffer(VkCommandBuffer cmd, const VertexBuffer* self);
void vk_destroy_vertex_buffer(VertexBuffer* self);
void vk_print_vertex_buffer(const VertexBuffer* self, const char* name);

#endif // VK_VERTEX_BUFFER_H
