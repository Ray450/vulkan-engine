#ifndef VULKAN_ALLOCATOR_H
#define VULKAN_ALLOCATOR_H

#include <vulkan/vulkan.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Represents a sub-allocation from the global memory pools
typedef struct VulkanAllocation {
    VkDeviceMemory memory; // The backing Vulkan memory slab
    VkDeviceSize offset;   // Byte offset into the backing slab where this allocation starts
    VkDeviceSize size;     // Requested size
    void* mappedData;      // CPU pointer if memory is host-visible, NULL otherwise
    void* internalBlock;   // Internal pointer used by the allocator to track the free-list node
} VulkanAllocation;

// Initialize the global GPU allocator
// poolCapacity: Size of each memory slab (e.g., 256MB)
void vk_allocator_init(VkDevice device, VkPhysicalDevice physicalDevice, VkDeviceSize poolCapacity);

// Find memory type index for a given filter and property flags
uint32_t vk_find_memory_type(uint32_t typeFilter, VkMemoryPropertyFlags properties);

// Clean up all GPU memory blocks allocated by the system
void vk_allocator_cleanup();

// Prints current usage and capacity to the logger
void vk_allocator_print_usage();

// Allocate memory for a Vulkan Buffer
VulkanAllocation vk_allocator_allocate_buffer_memory(VkBuffer buffer, VkMemoryPropertyFlags properties);

// Allocate memory for a Vulkan Image
VulkanAllocation vk_allocator_allocate_image_memory(VkImage image, VkMemoryPropertyFlags properties);

// Free a previously returned allocation
void vk_allocator_free(VulkanAllocation* allocation);

#ifdef __cplusplus
}
#endif

#endif // VULKAN_ALLOCATOR_H
