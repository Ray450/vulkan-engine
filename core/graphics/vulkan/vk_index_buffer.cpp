// ============================================================================
// VULKAN CORE: INDEX BUFFER
// ============================================================================
#include "vk_index_buffer.h"
#include <stdio.h>
#include <string.h>

void vk_create_index_buffer(IndexBuffer* self, const void* indices, uint32_t indexCount, VkIndexType indexType, bool isStatic) {
    if (!self) return;

    self->indexCount = indexCount;
    self->indexType  = indexType;
    self->mapped     = NULL;

    size_t indexStride = (indexType == VK_INDEX_TYPE_UINT16) ? sizeof(uint16_t) : sizeof(uint32_t);
    VkDeviceSize bufferSize = (VkDeviceSize)indexCount * indexStride;

    VkMemoryPropertyFlags memFlags = isStatic 
        ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT 
        : (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    vk_create_buffer_with_data(bufferSize,
                               VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               memFlags, (void*)indices, &self->buffer);

    if (!isStatic) {
        self->mapped = self->buffer.mapped;
    }
}

void vk_update_index_buffer(IndexBuffer* self, const void* data, VkDeviceSize size) {
    if (!self || !data || size == 0) return;

    if (self->mapped) {
        memcpy(self->mapped, data, size);
    } else {
        vk_update_buffer(&self->buffer, (void*)data, size);
    }
}

void vk_bind_index_buffer(VkCommandBuffer cmd, const IndexBuffer* self) {
    if (!self || self->buffer.handle == VK_NULL_HANDLE) return;

    vkCmdBindIndexBuffer(cmd, self->buffer.handle, 0, self->indexType);
}

void vk_destroy_index_buffer(IndexBuffer* self) {
    if (!self) return;

    vk_destroy_buffer(&self->buffer);
    self->indexCount = 0;
    self->mapped     = NULL;
}

void vk_print_index_buffer(const IndexBuffer* self, const char* name) {
    if (!self) return;

    const char* typeStr = (self->indexType == VK_INDEX_TYPE_UINT16) ? "UINT16" : "UINT32";
    printf("=== IndexBuffer Info: %s ===\n", name ? name : "Unnamed");
    printf("  Index Count   : %u\n", self->indexCount);
    printf("  Index Type    : %s\n", typeStr);
    printf("  Mapped        : %s (%p)\n", self->mapped ? "yes" : "no", self->mapped);
    vk_print_buffer((VulkanBuffer*)&self->buffer, name);
}

