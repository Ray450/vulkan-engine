// ============================================================================
// VULKAN CORE: VERTEX BUFFER
// ============================================================================
#include "vk_vertex_buffer.h"
#include <stdio.h>
#include <string.h>

void vk_create_vertex_buffer(VertexBuffer* self, const void* vertices, uint32_t vertexCount, uint32_t vertexSize, bool isStatic) {
    if (!self) return;

    self->vertexCount = vertexCount;
    self->vertexSize  = vertexSize;
    self->mapped      = NULL;

    VkDeviceSize bufferSize = (VkDeviceSize)vertexCount * vertexSize;
    VkMemoryPropertyFlags memFlags = isStatic 
        ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT 
        : (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    vk_create_buffer_with_data(bufferSize,
                               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               memFlags, (void*)vertices, &self->buffer);

    if (!isStatic) {
        self->mapped = self->buffer.mapped;
    }
}

void vk_update_vertex_buffer(VertexBuffer* self, const void* data, VkDeviceSize size) {
    if (!self || !data || size == 0) return;

    if (self->mapped) {
        memcpy(self->mapped, data, size);
    } else {
        vk_update_buffer(&self->buffer, (void*)data, size);
    }
}

void vk_bind_vertex_buffer(VkCommandBuffer cmd, const VertexBuffer* self) {
    if (!self || self->buffer.handle == VK_NULL_HANDLE) return;

    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(cmd, 0, 1, &self->buffer.handle, offsets);
}

void vk_destroy_vertex_buffer(VertexBuffer* self) {
    if (!self) return;

    vk_destroy_buffer(&self->buffer);
    self->vertexCount = 0;
    self->vertexSize  = 0;
    self->mapped      = NULL;
}

void vk_print_vertex_buffer(const VertexBuffer* self, const char* name) {
    if (!self) return;

    printf("=== VertexBuffer Info: %s ===\n", name ? name : "Unnamed");
    printf("  Vertex Count  : %u\n", self->vertexCount);
    printf("  Vertex Stride : %u bytes\n", self->vertexSize);
    printf("  Total Size    : %llu bytes\n", (unsigned long long)(self->vertexCount * self->vertexSize));
    printf("  Mapped        : %s (%p)\n", self->mapped ? "yes" : "no", self->mapped);
    vk_print_buffer((VulkanBuffer*)&self->buffer, name);
}

