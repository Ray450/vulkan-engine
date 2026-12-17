// ============================================================================
// VULKAN CORE: STAGING BUFFER & POOL ALLOCATOR
// ============================================================================
#include "vk_staging_buffer.h"
#include <stdio.h>
#include <string.h>

static VkBuffer g_stagingPoolBuffer = VK_NULL_HANDLE;
static VulkanAllocation g_stagingPoolAlloc = {};
static VkDeviceSize g_poolSize = 0;
static VkDeviceSize g_currentOffset = 0;

void vk_staging_init(VkDeviceSize poolSize) {
    g_poolSize = poolSize;

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size        = poolSize;
    bufferInfo.usage       = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateBuffer(g_vulkanDevice.logicalDevice, &bufferInfo, NULL, &g_stagingPoolBuffer));

    g_stagingPoolAlloc = vk_allocator_allocate_buffer_memory(
        g_stagingPoolBuffer,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK_CHECK(vkBindBufferMemory(g_vulkanDevice.logicalDevice, g_stagingPoolBuffer, g_stagingPoolAlloc.memory, g_stagingPoolAlloc.offset));

    g_currentOffset = 0;
}

void vk_staging_cleanup() {
    if (g_stagingPoolBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(g_vulkanDevice.logicalDevice, g_stagingPoolBuffer, NULL);
        g_stagingPoolBuffer = VK_NULL_HANDLE;
    }
    if (g_stagingPoolAlloc.memory != VK_NULL_HANDLE) {
        vk_allocator_free(&g_stagingPoolAlloc);
        g_stagingPoolAlloc = {};
    }
    g_poolSize = 0;
    g_currentOffset = 0;
}

void vk_staging_print_usage() {
    if (g_poolSize == 0) return;
    LOG_INFO("[Vulkan Staging] Usage: %llu bytes used (%.2f MB), %llu bytes free (%.2f MB) (Total Capacity: %llu bytes, %.2f MB)", 
             g_currentOffset, (double)g_currentOffset / (1024.0 * 1024.0), 
             g_poolSize - g_currentOffset, (double)(g_poolSize - g_currentOffset) / (1024.0 * 1024.0), 
             g_poolSize, (double)g_poolSize / (1024.0 * 1024.0));
}

StagingAllocation vk_staging_allocate(VkDeviceSize size) {
    StagingAllocation alloc = {};
    alloc.size = size;

    if (g_currentOffset + size > g_poolSize) {
        g_currentOffset = 0; 
    }

    if (size > g_poolSize) {
        alloc.is_temporary = true;
        
        VkBufferCreateInfo bufferInfo{};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = size;
        bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VK_CHECK(vkCreateBuffer(g_vulkanDevice.logicalDevice, &bufferInfo, NULL, &alloc.buffer));

        VkMemoryRequirements memRequirements;
        vkGetBufferMemoryRequirements(g_vulkanDevice.logicalDevice, alloc.buffer, &memRequirements);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memRequirements.size;
        allocInfo.memoryTypeIndex = vk_find_memory_type(g_vulkanDevice.physicalDevice, memRequirements.memoryTypeBits, 
                                                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        VK_CHECK(vkAllocateMemory(g_vulkanDevice.logicalDevice, &allocInfo, NULL, &alloc.temp_memory));
        VK_CHECK(vkBindBufferMemory(g_vulkanDevice.logicalDevice, alloc.buffer, alloc.temp_memory, 0));
        VK_CHECK(vkMapMemory(g_vulkanDevice.logicalDevice, alloc.temp_memory, 0, size, 0, &alloc.mappedData));
        
        alloc.offset = 0;
    } else {
        if (!g_stagingPoolAlloc.mappedData) {
            LOG_FATAL("Vulkan Staging: Global staging pool was not mapped properly!");
        }
        alloc.is_temporary = false;
        alloc.buffer = g_stagingPoolBuffer;
        alloc.offset = g_currentOffset;
        alloc.mappedData = (void*)((char*)g_stagingPoolAlloc.mappedData + g_currentOffset);
        
        VkDeviceSize alignment = 256;
        VkDeviceSize aligned_size = (size + alignment - 1) & ~(alignment - 1);
        g_currentOffset += aligned_size;
    }

    return alloc;
}

void vk_staging_free(StagingAllocation* allocation) {
    if (!allocation) return;

    if (allocation->is_temporary) {
        vkUnmapMemory(g_vulkanDevice.logicalDevice, allocation->temp_memory);
        vkDestroyBuffer(g_vulkanDevice.logicalDevice, allocation->buffer, NULL);
        vkFreeMemory(g_vulkanDevice.logicalDevice, allocation->temp_memory, NULL);
    }
}

