// ============================================================================
// VULKAN CORE: INSTANCE BUFFER
// ============================================================================
#include "vk_instance_buffer.h"
#include <stdio.h>
#include <string.h>

void vk_create_instance_buffer(InstanceBuffer* self, uint32_t maxInstances) {
    if (!self) return;

    self->maxInstances = maxInstances;
    VkDeviceSize bufferSize = (VkDeviceSize)maxInstances * sizeof(Vec4);

    vk_create_buffer(bufferSize,
                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     &self->buffer);

    self->mapped = self->buffer.mapped;
    if (self->mapped) {
        memset(self->mapped, 0, bufferSize);
    }
}

void vk_update_instance_buffer(InstanceBuffer* self, const void* data, size_t size) {
    if (!self || !data) return;

    if (self->mapped) {
        memcpy(self->mapped, data, size);
    } else {
        vk_update_buffer(&self->buffer, (void*)data, size);
    }
}

void vk_destroy_instance_buffer(InstanceBuffer* self) {
    if (!self) return;

    vk_destroy_buffer(&self->buffer);
    self->maxInstances = 0;
    self->mapped       = NULL;
}

void vk_print_instance_buffer(const InstanceBuffer* self, const char* name) {
    if (!self) return;

    printf("=== InstanceBuffer Info: %s ===\n", name ? name : "Unnamed");
    printf("  Max Instances : %u\n", self->maxInstances);
    printf("  Total Size    : %llu bytes\n", (unsigned long long)(self->maxInstances * sizeof(Vec4)));
    printf("  Mapped        : %s (%p)\n", self->mapped ? "yes" : "no", self->mapped);
    vk_print_buffer((VulkanBuffer*)&self->buffer, name);
}

