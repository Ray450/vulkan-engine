// ============================================================================
// VULKAN CORE: BASE BUFFER MEMORY ALLOCATOR
// ============================================================================
#include "vk_buffer.h"
#include "../../memory/safe_memory.h"
#include <stdio.h>

void vk_destroy_buffer(VulkanBuffer* buffer) {
    if (!buffer) return;
    if (buffer->mapped) {
        buffer->mapped = NULL;
    }
    if (buffer->handle != VK_NULL_HANDLE) {
        vkDestroyBuffer(g_vulkanDevice.logicalDevice, buffer->handle, NULL);
        buffer->handle = VK_NULL_HANDLE;
    }
    if (buffer->allocation.memory != VK_NULL_HANDLE) {
        vk_allocator_free(&buffer->allocation);
        buffer->allocation.memory = VK_NULL_HANDLE;
    }
    buffer->allocated_size = 0;
    buffer->requested_size = 0;
    buffer->usage = 0;
    buffer->properties = 0;
    buffer->is_locked = false;
}

void vk_create_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VulkanBuffer* outBuffer) {
    outBuffer->requested_size = size;
    outBuffer->usage          = usage;
    outBuffer->properties     = properties;

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size        = size;
    bufferInfo.usage       = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateBuffer(g_vulkanDevice.logicalDevice, &bufferInfo, NULL, &outBuffer->handle));

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(g_vulkanDevice.logicalDevice, outBuffer->handle, &memRequirements);

    outBuffer->allocated_size    = memRequirements.size;
    outBuffer->memory_type_index = vk_find_memory_type(g_vulkanDevice.physicalDevice, memRequirements.memoryTypeBits, properties);

    outBuffer->allocation = vk_allocator_allocate_buffer_memory(outBuffer->handle, properties);
    VK_CHECK(vkBindBufferMemory(g_vulkanDevice.logicalDevice, outBuffer->handle, outBuffer->allocation.memory, outBuffer->allocation.offset));

    // update context tracking
    context.totalBytesAllocated += memRequirements.size;
    context.totalAllocations++;

    outBuffer->mapped = outBuffer->allocation.mappedData;
}

void vk_create_buffer_with_data(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, void* data, VulkanBuffer* outBuffer) {
    if (data == NULL) {
        vk_create_buffer(size, usage, properties, outBuffer);
        return;
    }

    bool isDeviceLocal = (properties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0;

    if (isDeviceLocal) {
        StagingAllocation alloc = vk_staging_allocate(size);
        safe_memcpy(alloc.mappedData, alloc.size, data, size);

        vk_create_buffer(size,
            VK_BUFFER_USAGE_TRANSFER_DST_BIT | usage,
            properties, outBuffer);

        vk_copy_buffer(alloc.buffer, alloc.offset, outBuffer->handle, 0, size);

        vk_staging_free(&alloc);
    } else {
        vk_create_buffer(size,
            usage,
            properties, outBuffer);

        if (!outBuffer->mapped) {
            LOG_FATAL("vk_create_buffer_with_data: Failed to map host-visible buffer memory!");
        }
        safe_memcpy(outBuffer->allocation.mappedData, outBuffer->allocation.size, data, size);
    }
}

void vk_update_buffer(VulkanBuffer* buffer, void* data, size_t size) {
    if (!buffer) return;

    if (size > buffer->requested_size) {
        vkDeviceWaitIdle(g_vulkanDevice.logicalDevice);

        VkBufferUsageFlags usage = buffer->usage;
        VkMemoryPropertyFlags properties = buffer->properties;

        vk_destroy_buffer(buffer);

        vk_create_buffer_with_data(size, usage, properties, data, buffer);
        
        logMessage(LOG_LEVEL_INFO, "Recreated and expanded buffer with new size: %zu", size);
        return;
    }

    bool isDeviceLocal = (buffer->properties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0;

    if (isDeviceLocal) {
        StagingAllocation alloc = vk_staging_allocate(size);
        safe_memcpy(alloc.mappedData, alloc.size, data, size);

        vk_copy_buffer(alloc.buffer, alloc.offset, buffer->handle, 0, size);

        vk_staging_free(&alloc);
    } else if (buffer->mapped != NULL) {
        safe_memcpy(buffer->allocation.mappedData, buffer->allocation.size, data, size);
    } else {
        logMessage(LOG_LEVEL_ERROR, "Buffer not mapped - cannot update (usage: %u, properties: %u)", buffer->usage, buffer->properties);
    }
}

void vk_copy_buffer(VkBuffer srcBuffer, VkDeviceSize srcOffset, VkBuffer dstBuffer, VkDeviceSize dstOffset, VkDeviceSize size) {
    if (dstBuffer == VK_NULL_HANDLE) {
        LOG_FATAL("vk_copy_buffer: dstBuffer is VK_NULL_HANDLE. srcBuffer: %p, size: %llu", (void*)srcBuffer, (unsigned long long)size);
    }
    if (srcBuffer == VK_NULL_HANDLE) {
        LOG_FATAL("vk_copy_buffer: srcBuffer is VK_NULL_HANDLE. dstBuffer: %p, size: %llu", (void*)dstBuffer, (unsigned long long)size);
    }

    VkCommandBuffer commandBuffer = vk_begin_single_time_commands();

    VkBufferCopy copyRegion{};
    copyRegion.srcOffset = srcOffset;
    copyRegion.dstOffset = dstOffset;
    copyRegion.size = size;

    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);

    vk_end_single_time_commands(commandBuffer);
}

void vk_buffer_flush(VulkanBuffer* buffer) {
    if (!buffer) return;
    
    // Only flush if the memory is HOST_VISIBLE but NOT HOST_COHERENT
    if ((buffer->properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) && 
        !(buffer->properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
        
        VkMappedMemoryRange range = {};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = buffer->allocation.memory;
        range.offset = buffer->allocation.offset; 
        range.size = VK_WHOLE_SIZE;
        vkFlushMappedMemoryRanges(g_vulkanDevice.logicalDevice, 1, &range);
    }
}

void vk_print_buffer(VulkanBuffer* buffer, const char* name) {
    if (!buffer) return;

    printf("=== VulkanBuffer Info: %s ===\n", name ? name : "Unnamed");
    printf("  Handle        : %p\n",  (void*)buffer->handle);
    printf("  Memory        : %p (Offset: %llu)\n",  (void*)buffer->allocation.memory, (unsigned long long)buffer->allocation.offset);
    printf("  Requested     : %llu bytes\n", (unsigned long long)buffer->requested_size);
    printf("  Allocated     : %llu bytes\n", (unsigned long long)buffer->allocated_size);
    printf("  Wasted        : %llu bytes\n", (unsigned long long)(buffer->allocated_size - buffer->requested_size));
    printf("  Memory Type   : %u\n",  buffer->memory_type_index);
    printf("  Mapped        : %s\n",  buffer->mapped    ? "yes" : "no");
    printf("  Locked        : %s\n",  buffer->is_locked ? "yes" : "no");

    printf("  Usage         : ");
    if (buffer->usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)   printf("VERTEX ");
    if (buffer->usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT)    printf("INDEX ");
    if (buffer->usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)  printf("UNIFORM ");
    if (buffer->usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)  printf("STORAGE ");
    if (buffer->usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT)    printf("TRANSFER_SRC ");
    if (buffer->usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT)    printf("TRANSFER_DST ");
    printf("\n");

    printf("  Properties    : ");
    if (buffer->properties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)  printf("DEVICE_LOCAL ");
    if (buffer->properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)  printf("HOST_VISIBLE ");
    if (buffer->properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) printf("HOST_COHERENT ");
    printf("\n");
    printf("========================\n");
}

void vk_print_buffer_contents(VulkanBuffer* buffer, const char* label, const float* data, uint32_t numElements) {
    if (!buffer || !label || !data) return;
    printf("%s (first %u elements): ", label, numElements);
    for (uint32_t i = 0; i < numElements; i++) {
        printf("%.2f", data[i]);
        if (i < numElements - 1) printf(", ");
    }
    printf("\n");
}
