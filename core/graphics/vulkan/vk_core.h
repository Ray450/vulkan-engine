#ifndef VK_CORE_H
#define VK_CORE_H

#include "vk_device.h"
#include "../memory/dynamic_allocator.h"
#include "../memory/arena.h"
#include "memory/vulkan_allocator.h"

typedef struct VulkanContext {
    uint32_t totalBuffers;
    uint32_t totalImages;
    uint32_t totalBytesAllocated;
    uint32_t totalAllocations;
    int objectIndex;
    bool framebufferResized;
} VulkanContext;

extern DynamicAllocator g_graphicsAllocator;
extern Arena g_scratchArena;
extern VulkanContext context;
extern VulkanInstance g_vulkanInstance;
extern VulkanSurface g_vulkanSurface;
extern int verbose_vk;
extern VulkanDevice g_vulkanDevice;

void init_vulkan_core(void** windowHandle);
void cleanup_vulkan_core();

#endif // VK_CORE_H
