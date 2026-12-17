#ifndef VK_DESCRIPTOR_H
#define VK_DESCRIPTOR_H

#include "vk_buffer.h"
#include "vk_uniform_buffer.h"
#include "vk_texture.h"

typedef struct {
    VkDescriptorSetLayout layout;
} VulkanDescriptor;

typedef struct {
    VkDescriptorPool pool;
    VkDescriptorSet sets[MAX_FRAMES_IN_FLIGHT];
} DescriptorState;

typedef enum {
    BINDING_SELF_UNIFORM_BUFFER = 0,
    BINDING_SELF_INSTANCE_BUFFER,
    BINDING_TEXTURE,
    BINDING_UNIFORM_BUFFER,
    BINDING_STORAGE_BUFFER,
    BINDING_STORAGE_IMAGE,
} DescriptorBindingType;

typedef struct DescriptorBinding {
    uint32_t              binding;
    DescriptorBindingType type;
    union {
        Texture*          texture;
        UniformBuffer*    uniformBuffer;
        VulkanBuffer*     buffer;
    };
    VkDeviceSize          range;
} DescriptorBinding;

void vk_create_descriptor_set_layout(VulkanDescriptor* descriptor, VkDevice device, const VkDescriptorSetLayoutBinding* bindings, uint32_t bindingCount);
void vk_create_descriptor_pool(DescriptorState* state, VkDevice device, const VkDescriptorPoolSize* poolSizes, uint32_t poolSizeCount, uint32_t maxSets);
void vk_create_descriptor_sets(DescriptorState* state, VkDevice device, VkDescriptorSetLayout layout, uint32_t maxSets);
void vk_update_descriptor_sets(DescriptorState* state, VkDevice device, uint32_t frameIndex, const VkWriteDescriptorSet* writes, uint32_t writeCount);
void vk_destroy_descriptors(DescriptorState* descriptors);
void vk_descriptor_write_uniform_buffers(DescriptorState* descriptors, uint32_t binding, VulkanBuffer* uniformBuffers, VkDeviceSize range);
void vk_descriptor_write_buffer(DescriptorState* descriptors, uint32_t binding, VkDescriptorType type, VulkanBuffer* buffer, VkDeviceSize range);
void vk_descriptor_write_image(DescriptorState* descriptors, uint32_t binding, VkImageView imageView, VkSampler sampler);
void vk_descriptor_write_storage_image(DescriptorState* descriptors, uint32_t binding, VkImageView imageView);

#endif // VK_DESCRIPTOR_H
