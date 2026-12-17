// ============================================================================
// VULKAN CORE: UNIFORM BUFFER
// ============================================================================
#include "vk_uniform_buffer.h"
#include <stdio.h>
#include <string.h>

void vk_create_uniform_buffer(UniformBuffer* self, VkDeviceSize size) {
    if (!self || size == 0) return;

    self->size = size;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vk_create_buffer(self->size,
                         VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                         &self->buffers[i]);
    }
}

void vk_update_uniform_buffer(UniformBuffer* self, uint32_t frameIndex, const void* data, VkDeviceSize size) {
    if (!self || !data || frameIndex >= MAX_FRAMES_IN_FLIGHT) return;

    VkDeviceSize updateSize = (size > 0 && size <= self->size) ? size : self->size;
    vk_update_buffer(&self->buffers[frameIndex], (void*)data, updateSize);
}

void vk_destroy_uniform_buffer(UniformBuffer* self) {
    if (!self) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vk_destroy_buffer(&self->buffers[i]);
    }
    self->size = 0;
}

void vk_print_uniform_buffer(const UniformBuffer* self, const char* name) {
    if (!self) return;

    printf("=== UniformBuffer Info: %s ===\n", name ? name : "Unnamed");
    printf("  Payload Size  : %llu bytes\n", (unsigned long long)self->size);
    printf("  Frame Buffers : %u\n", MAX_FRAMES_IN_FLIGHT);
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        printf("  [Frame %u] Handle: %p\n", i, (void*)self->buffers[i].handle);
    }
}
