#ifndef VK_DEVICE_H
#define VK_DEVICE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#include "../logger.h"
#include "../../platform/sys.h"
#include "../memory/arena.h"

#define MAX_FRAMES_IN_FLIGHT 20
#define MAX_SWAPCHAIN_IMAGES 16
#define MAX_FORMATS 256
#define MAX_PRESENT_MODES 32
#define MAX_VERTEX_ATTRIBUTES 8

const char* vkResultToString(VkResult result);

#define VK_CHECK(x)                                                        \
    do {                                                                   \
        VkResult err = (x);                                                \
        if (err != VK_SUCCESS) {                                           \
            LOG_FATAL("VK_CHECK failed: %s (%d)", vkResultToString(err), err); \
        }                                                                  \
    } while (0)

typedef struct {
    uint32_t graphicsFamily;
    uint32_t presentFamily;
    uint32_t computeFamily;
    int hasGraphicsFamily;
    int hasPresentFamily;
    int hasComputeFamily;
} QueueFamilyIndices;

typedef struct {
    VkSurfaceCapabilitiesKHR capabilities;
    VkSurfaceFormatKHR formats[MAX_FORMATS];
    VkPresentModeKHR presentModes[MAX_PRESENT_MODES];
    uint32_t formatCount;
    uint32_t presentModeCount;
} SwapChainSupportDetails;

typedef struct {
    VkInstance handle;
    VkDebugUtilsMessengerEXT debugMessenger;
    const char* validationLayers[1];
    const char* deviceExtensions[1];
    bool enableValidationLayers;
} VulkanInstance;

typedef struct {
    VkSurfaceKHR handle;
} VulkanSurface;

typedef struct {
    VkPhysicalDevice physicalDevice;
    VkPhysicalDeviceLimits deviceLimits;
    VkDevice logicalDevice;
    VkQueue graphicsQueue;
    VkQueue presentQueue;
    VkQueue computeQueue;
} VulkanDevice;

extern Arena g_scratchArena;

// --- Instance & Debug ---
void vk_create_instance(VulkanInstance* instance);
void vk_setup_debug_messenger(VulkanInstance* instance);
void vk_destroy_instance(VulkanInstance* instance);
void vk_destroy_debug_utils_messenger_ext(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator);
void vk_set_debug_name(VkDevice device, uint64_t objectHandle, VkObjectType objectType, const char* name);
void vk_print_instance(const VulkanInstance* instance);

// --- Surface ---
void vk_create_surface(VkInstance instance, void* window, VulkanSurface* surface);
void vk_destroy_surface(VkInstance instance, VulkanSurface* surface);
void vk_print_surface(const VulkanSurface* surface);

// --- Physical & Logical Device ---
uint32_t vk_find_memory_type(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties);
QueueFamilyIndices vk_find_queue_families(VkSurfaceKHR surface, VkPhysicalDevice device);
bool vk_check_device_extension_support(VkPhysicalDevice device, const char* deviceExtensions[], size_t deviceExtensionCount);
SwapChainSupportDetails vk_query_swap_chain_support(VkSurfaceKHR surface, VkPhysicalDevice device);
VkFormat vk_find_supported_format(VkPhysicalDevice physicalDevice, VkFormat* candidates, size_t candidateCount, VkImageTiling tiling, VkFormatFeatureFlags features);
VkFormat vk_find_depth_format(VkPhysicalDevice physicalDevice);
bool vk_has_stencil_component(VkFormat format);

void vk_pick_physical_device(VulkanDevice* deviceState, VkInstance instance, VkSurfaceKHR surface, const char* deviceExtensions[], size_t deviceExtensionCount, bool enableValidationLayers);
void vk_create_logical_device(VulkanDevice* deviceState, VkSurfaceKHR surface, const char* deviceExtensions[], size_t deviceExtensionCount, const char* validationLayers[], size_t validationLayerCount, bool enableValidationLayers);
void vk_print_device_limits(VkPhysicalDevice physicalDevice);
void vk_print_device(const VulkanDevice* device);
void vk_destroy_logical_device(VulkanDevice* deviceState);

#endif // VK_DEVICE_H
