// ============================================================================
// VULKAN CORE: DESCRIPTORS & RESOURCE BINDINGS
// ============================================================================
#include "vk_descriptor.h"
#include "../../memory/safe_memory.h"

// ============================================================================
// SECTION: DESCRIPTOR SET LAYOUT & POOL
// ============================================================================
void vk_create_descriptor_set_layout(
    VulkanDescriptor* descriptor,
    VkDevice device,
    const VkDescriptorSetLayoutBinding* bindings,
    uint32_t bindingCount
) {
    if (!descriptor || !device) return;

    VkDescriptorSetLayoutCreateInfo layoutInfo = {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = bindingCount;
    layoutInfo.pBindings = bindings;

    VK_CHECK(vkCreateDescriptorSetLayout(device, &layoutInfo, NULL, &descriptor->layout));
}

void vk_create_descriptor_pool(
    DescriptorState* state,
    VkDevice device,
    const VkDescriptorPoolSize* poolSizes,
    uint32_t poolSizeCount,
    uint32_t maxSets
) {
    if (!state || !device) return;

    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = poolSizeCount;
    poolInfo.pPoolSizes = poolSizes;
    poolInfo.maxSets = maxSets;

    VK_CHECK(vkCreateDescriptorPool(device, &poolInfo, NULL, &state->pool));
}

void vk_destroy_descriptors(DescriptorState* descriptors) {
    if (!descriptors) return;
    if (descriptors->pool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(g_vulkanDevice.logicalDevice, descriptors->pool, NULL);
        descriptors->pool = VK_NULL_HANDLE;
    }
}

void vk_create_descriptor_sets(
    DescriptorState* state,
    VkDevice device,
    VkDescriptorSetLayout layout,
    uint32_t maxSets
) {
    if (!state || !device || !layout) return;

    VkDescriptorSetLayout layouts[MAX_FRAMES_IN_FLIGHT];
    for (uint32_t i = 0; i < maxSets && i < MAX_FRAMES_IN_FLIGHT; i++) {
        layouts[i] = layout;
    }
    
    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = state->pool;
    allocInfo.descriptorSetCount = maxSets;
    allocInfo.pSetLayouts = layouts;

    VK_CHECK(vkAllocateDescriptorSets(device, &allocInfo, state->sets));
}

void vk_update_descriptor_sets(
    DescriptorState* state,
    VkDevice device,
    uint32_t frameIndex,
    const VkWriteDescriptorSet* writes,
    uint32_t writeCount
) {
    if (!state || !device || !writes || frameIndex >= MAX_FRAMES_IN_FLIGHT) return;

    VkWriteDescriptorSet finalWrites[32]; 
    uint32_t actualCount = writeCount > 32 ? 32 : writeCount;

    for (uint32_t i = 0; i < actualCount; i++) {
        finalWrites[i] = writes[i];
        finalWrites[i].dstSet = state->sets[frameIndex];
    }

    vkUpdateDescriptorSets(device, actualCount, finalWrites, 0, NULL);
}

// ============================================================================
// SECTION: DIRECT DESCRIPTOR WRITES (referencing MAX_FRAMES_IN_FLIGHT)
// ============================================================================

void vk_descriptor_write_uniform_buffers(
    DescriptorState* descriptors,
    uint32_t binding,
    VulkanBuffer* uniformBuffers,
    VkDeviceSize range
) {
    if (!descriptors || !uniformBuffers) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo = {};
        bufferInfo.buffer = uniformBuffers[i].handle;
        bufferInfo.offset = 0;
        bufferInfo.range  = range;

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptors->sets[i];
        write.dstBinding      = binding;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.descriptorCount = 1;
        write.pBufferInfo     = &bufferInfo;

        vkUpdateDescriptorSets(g_vulkanDevice.logicalDevice, 1, &write, 0, NULL);
    }
}

void vk_descriptor_write_buffer(
    DescriptorState* descriptors,
    uint32_t binding,
    VkDescriptorType type,
    VulkanBuffer* buffer,
    VkDeviceSize range
) {
    if (!descriptors || !buffer || buffer->handle == VK_NULL_HANDLE) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorBufferInfo bufferInfo = {};
        bufferInfo.buffer = buffer->handle;
        bufferInfo.offset = 0;
        bufferInfo.range  = range;

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptors->sets[i];
        write.dstBinding      = binding;
        write.descriptorType  = type;
        write.descriptorCount = 1;
        write.pBufferInfo     = &bufferInfo;

        vkUpdateDescriptorSets(g_vulkanDevice.logicalDevice, 1, &write, 0, NULL);
    }
}

void vk_descriptor_write_image(
    DescriptorState* descriptors,
    uint32_t binding,
    VkImageView imageView,
    VkSampler sampler
) {
    if (!descriptors || imageView == VK_NULL_HANDLE || sampler == VK_NULL_HANDLE) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorImageInfo imageInfo = {};
        imageInfo.sampler     = sampler;
        imageInfo.imageView   = imageView;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptors->sets[i];
        write.dstBinding      = binding;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.descriptorCount = 1;
        write.pImageInfo      = &imageInfo;

        vkUpdateDescriptorSets(g_vulkanDevice.logicalDevice, 1, &write, 0, NULL);
    }
}

void vk_descriptor_write_storage_image(
    DescriptorState* descriptors,
    uint32_t binding,
    VkImageView imageView
) {
    if (!descriptors || imageView == VK_NULL_HANDLE) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorImageInfo imageInfo = {};
        imageInfo.sampler     = VK_NULL_HANDLE;
        imageInfo.imageView   = imageView;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptors->sets[i];
        write.dstBinding      = binding;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        write.descriptorCount = 1;
        write.pImageInfo      = &imageInfo;

        vkUpdateDescriptorSets(g_vulkanDevice.logicalDevice, 1, &write, 0, NULL);
    }
}

