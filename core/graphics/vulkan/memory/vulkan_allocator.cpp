#include "vulkan_allocator.h"
#include "../../../logger.h"
#include "../../../memory/dynamic_allocator.h"
#include <string.h>
#include <stdlib.h>

#define MAX_SLABS 64

extern DynamicAllocator g_graphicsAllocator;

static VkDevice g_allocatorDevice = VK_NULL_HANDLE;
static VkPhysicalDevice g_allocatorPhysicalDevice = VK_NULL_HANDLE;

typedef struct VulkanFreeNode {
    VkDeviceSize offset;
    VkDeviceSize size;
    struct VulkanFreeNode* next;
    struct VulkanFreeNode* prev;
    bool free;
} VulkanFreeNode;

typedef struct {
    VkDeviceMemory memory;
    uint32_t memoryTypeIndex;
    VkDeviceSize capacity;
    void* mappedData;
    bool isDedicated; // True if this slab is just a raw allocation (too big for pool)
    VulkanFreeNode* firstNode;
} VulkanMemoryBlock;

static VulkanMemoryBlock g_slabs[MAX_SLABS];
static int g_slabCount = 0;
static VkDeviceSize g_poolCapacity = 0;

uint32_t vk_find_memory_type(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(g_allocatorPhysicalDevice, &memProperties);
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    LOG_FATAL("VulkanAllocator: Failed to find suitable memory type!");
    return UINT32_MAX;
}

void vk_allocator_init(VkDevice device, VkPhysicalDevice physicalDevice, VkDeviceSize poolCapacity) {
    g_allocatorDevice = device;
    g_allocatorPhysicalDevice = physicalDevice;
    g_poolCapacity = poolCapacity;
    g_slabCount = 0;
    LOG_INFO("VulkanAllocator: Initialized with slab capacity %llu bytes (%.2f MB, %.2f GB).", poolCapacity, (double)poolCapacity / (1024.0 * 1024.0), (double)poolCapacity / (1024.0 * 1024.0 * 1024.0));
}

void vk_allocator_cleanup() {
    for (int i = 0; i < g_slabCount; i++) {
        VulkanMemoryBlock* slab = &g_slabs[i];
        LOG_DEBUG("vk_allocator_cleanup: Processing slab %d, memory handle = %p, mappedData = %p", i, slab->memory, slab->mappedData);
        if (slab->mappedData) {
            LOG_DEBUG("vk_allocator_cleanup: Unmapping memory %p", slab->memory);
            vkUnmapMemory(g_allocatorDevice, slab->memory);
        }
        LOG_DEBUG("vk_allocator_cleanup: Freeing memory %p", slab->memory);
        vkFreeMemory(g_allocatorDevice, slab->memory, NULL);
        
        // Free the nodes back to CPU allocator
        VulkanFreeNode* node = slab->firstNode;
        while (node) {
            VulkanFreeNode* next = node->next;
            dynamic_allocator_free(&g_graphicsAllocator, node);
            node = next;
        }
    }
    g_slabCount = 0;
}

void vk_allocator_print_usage() {
    VkDeviceSize hostCapacity = 0;
    VkDeviceSize hostUsed = 0;
    VkDeviceSize deviceCapacity = 0;
    VkDeviceSize deviceUsed = 0;
    
    for (int i = 0; i < g_slabCount; i++) {
        VulkanMemoryBlock* slab = &g_slabs[i];
        VkDeviceSize slabFree = 0;
        VulkanFreeNode* node = slab->firstNode;
        while (node) {
            if (node->free) {
                slabFree += node->size;
            }
            node = node->next;
        }
        
        if (slab->mappedData != NULL) {
            hostCapacity += slab->capacity;
            hostUsed += (slab->capacity - slabFree);
        } else {
            deviceCapacity += slab->capacity;
            deviceUsed += (slab->capacity - slabFree);
        }
    }
    
    LOG_INFO("[VulkanAllocator] HOST_VISIBLE (CPU) Usage: %llu bytes used (%.2f MB), %llu bytes free (%.2f MB) (Total Capacity: %llu bytes, %.2f MB)", hostUsed, (double)hostUsed / (1024.0 * 1024.0), hostCapacity - hostUsed, (double)(hostCapacity - hostUsed) / (1024.0 * 1024.0), hostCapacity, (double)hostCapacity / (1024.0 * 1024.0));
    LOG_INFO("[VulkanAllocator] DEVICE_LOCAL (GPU) Usage: %llu bytes used (%.2f MB), %llu bytes free (%.2f MB) (Total Capacity: %llu bytes, %.2f MB)", deviceUsed, (double)deviceUsed / (1024.0 * 1024.0), deviceCapacity - deviceUsed, (double)(deviceCapacity - deviceUsed) / (1024.0 * 1024.0), deviceCapacity, (double)deviceCapacity / (1024.0 * 1024.0));
}

static VulkanMemoryBlock* allocate_slab(uint32_t memoryTypeIndex, bool hostVisible, VkDeviceSize size, bool dedicated) {
    if (g_slabCount >= MAX_SLABS) {
        LOG_FATAL("VulkanAllocator: Reached MAX_SLABS limit!");
        return NULL;
    }
    
    VulkanMemoryBlock* slab = &g_slabs[g_slabCount++];
    slab->memoryTypeIndex = memoryTypeIndex;
    slab->capacity = size;
    slab->isDedicated = dedicated;
    
    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = size;
    allocInfo.memoryTypeIndex = memoryTypeIndex;
    
    VkResult allocResult = vkAllocateMemory(g_allocatorDevice, &allocInfo, NULL, &slab->memory);
    if (allocResult != VK_SUCCESS) {
        LOG_FATAL("VulkanAllocator: vkAllocateMemory failed with code %d", allocResult);
    }
    
    slab->mappedData = NULL;
    if (hostVisible) {
        VkResult mapResult = vkMapMemory(g_allocatorDevice, slab->memory, 0, size, 0, &slab->mappedData);
        if (mapResult != VK_SUCCESS) {
            LOG_FATAL("VulkanAllocator: vkMapMemory failed with code %d", mapResult);
        }
    }
    
    slab->firstNode = (VulkanFreeNode*)dynamic_allocator_alloc(&g_graphicsAllocator, sizeof(VulkanFreeNode));
    slab->firstNode->offset = 0;
    slab->firstNode->size = size;
    slab->firstNode->next = NULL;
    slab->firstNode->prev = NULL;
    slab->firstNode->free = true;
    
    LOG_DEBUG("allocate_slab: Created slab %d, memory handle = %p, mappedData = %p, size = %llu", g_slabCount - 1, slab->memory, slab->mappedData, size);
    
    return slab;
}

static VulkanAllocation internal_allocate(VkMemoryRequirements memReq, VkMemoryPropertyFlags properties) {
    VulkanAllocation result = {};
    uint32_t memTypeIndex = vk_find_memory_type(memReq.memoryTypeBits, properties);
    bool hostVisible = (properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0;
    
    VulkanMemoryBlock* targetSlab = NULL;
    VulkanFreeNode* targetNode = NULL;
    VkDeviceSize alignedOffset = 0;
    VkDeviceSize padding = 0;
    
    // If the allocation is incredibly huge, give it a dedicated slab directly
    if (memReq.size >= g_poolCapacity) {
        targetSlab = allocate_slab(memTypeIndex, hostVisible, memReq.size, true);
        if (targetSlab) {
            targetNode = targetSlab->firstNode;
            alignedOffset = 0;
            padding = 0;
        }
    } else {
        // Find existing slab
        for (int i = 0; i < g_slabCount; i++) {
            if (g_slabs[i].memoryTypeIndex == memTypeIndex && !g_slabs[i].isDedicated) {
                // If the user requested HOST_VISIBLE, ensure this slab is mapped
                if (hostVisible && g_slabs[i].mappedData == NULL) continue;
                
                VulkanFreeNode* node = g_slabs[i].firstNode;
                while (node) {
                    if (node->free) {
                        VkDeviceSize pad = (memReq.alignment - (node->offset % memReq.alignment)) % memReq.alignment;
                        if (node->size >= memReq.size + pad) {
                            targetSlab = &g_slabs[i];
                            targetNode = node;
                            alignedOffset = node->offset + pad;
                            padding = pad;
                            break;
                        }
                    }
                    node = node->next;
                }
            }
            if (targetSlab) break;
        }
        
        // Create new slab if needed
        if (!targetSlab) {
            targetSlab = allocate_slab(memTypeIndex, hostVisible, g_poolCapacity, false);
            if (targetSlab) {
                targetNode = targetSlab->firstNode;
                alignedOffset = 0; // 0 is naturally aligned to anything up to slab size.
                padding = 0;
            }
        }
    }
    
    if (!targetSlab || !targetNode) {
        LOG_FATAL("VulkanAllocator: Out of GPU memory!");
        return result;
    }
    
    // Split the node if there is excess space
    VkDeviceSize totalRequired = memReq.size + padding;
    if (targetNode->size > totalRequired) {
        VulkanFreeNode* newNode = (VulkanFreeNode*)dynamic_allocator_alloc(&g_graphicsAllocator, sizeof(VulkanFreeNode));
        newNode->offset = targetNode->offset + totalRequired;
        newNode->size = targetNode->size - totalRequired;
        newNode->free = true;
        
        newNode->next = targetNode->next;
        newNode->prev = targetNode;
        if (newNode->next) {
            newNode->next->prev = newNode;
        }
        targetNode->next = newNode;
        
        targetNode->size = totalRequired;
    }
    
    targetNode->free = false;
    
    result.memory = targetSlab->memory;
    result.offset = alignedOffset;
    result.size = memReq.size;
    result.mappedData = targetSlab->mappedData ? (void*)((char*)targetSlab->mappedData + alignedOffset) : NULL;
    result.internalBlock = targetNode;
    
    return result;
}

VulkanAllocation vk_allocator_allocate_buffer_memory(VkBuffer buffer, VkMemoryPropertyFlags properties) {
    VkMemoryRequirements memReq;
    vkGetBufferMemoryRequirements(g_allocatorDevice, buffer, &memReq);
    return internal_allocate(memReq, properties);
}

VulkanAllocation vk_allocator_allocate_image_memory(VkImage image, VkMemoryPropertyFlags properties) {
    VkMemoryRequirements memReq;
    vkGetImageMemoryRequirements(g_allocatorDevice, image, &memReq);
    return internal_allocate(memReq, properties);
}

void vk_allocator_free(VulkanAllocation* allocation) {
    if (!allocation || !allocation->internalBlock) return;
    
    VulkanFreeNode* node = (VulkanFreeNode*)allocation->internalBlock;
    node->free = true;
    
    // Merge next
    if (node->next && node->next->free) {
        VulkanFreeNode* mergeNode = node->next;
        node->size += mergeNode->size;
        node->next = mergeNode->next;
        if (node->next) {
            node->next->prev = node;
        }
        dynamic_allocator_free(&g_graphicsAllocator, mergeNode);
    }
    
    // Merge prev
    if (node->prev && node->prev->free) {
        VulkanFreeNode* mergeNode = node->prev;
        mergeNode->size += node->size;
        mergeNode->next = node->next;
        if (mergeNode->next) {
            mergeNode->next->prev = mergeNode;
        }
        dynamic_allocator_free(&g_graphicsAllocator, node);
    }
}
