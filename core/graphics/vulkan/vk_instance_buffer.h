#ifndef VK_INSTANCE_BUFFER_H
#define VK_INSTANCE_BUFFER_H

#include "vk_buffer.h"
#include "../../math/matrix.h"

typedef struct InstanceBuffer {
    VulkanBuffer buffer;
    uint32_t     maxInstances;
    void*        mapped;
} InstanceBuffer;

void vk_create_instance_buffer(InstanceBuffer* self, uint32_t maxInstances);
void vk_update_instance_buffer(InstanceBuffer* self, const void* data, size_t size);
void vk_destroy_instance_buffer(InstanceBuffer* self);
void vk_print_instance_buffer(const InstanceBuffer* self, const char* name);

#endif // VK_INSTANCE_BUFFER_H
