// ============================================================================
// VULKAN CORE: INSTANCE, DEVICE LIFECYCLE & CORE MEMORY ALLOCATION
// ============================================================================
#include "vk_core.h"
#include "../../memory/safe_memory.h"

// ============================================================================
// SECTION 1: GLOBAL CORE STATE DEFINITIONS
// ============================================================================
DynamicAllocator g_graphicsAllocator;
Arena g_scratchArena;

VulkanInstance g_vulkanInstance = {
    .handle = VK_NULL_HANDLE,
    .debugMessenger = VK_NULL_HANDLE,
    .validationLayers = {"VK_LAYER_KHRONOS_validation"},
    .deviceExtensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME},
#ifdef DEBUG
    .enableValidationLayers = true,
#else
    .enableValidationLayers = false,
#endif
};

VulkanSurface g_vulkanSurface = {
    .handle = VK_NULL_HANDLE
};

VulkanContext context = {
    .framebufferResized = false
};

int verbose_vk = 1;

VulkanDevice g_vulkanDevice = {
    .physicalDevice = VK_NULL_HANDLE,
    .logicalDevice = VK_NULL_HANDLE,
    .graphicsQueue = VK_NULL_HANDLE,
    .presentQueue = VK_NULL_HANDLE,
    .computeQueue = VK_NULL_HANDLE
};

// ============================================================================
// SECTION 17: CORE LIFECYCLE & BOOTSTRAP
// ============================================================================
void init_vulkan_core(void** windowHandle) {
    // Initialize scratchpad for temporary allocations BEFORE any Vulkan setup
    arena_init(&g_scratchArena, 256 * 1024 * 1024, NULL);

    if (windowHandle) {
        // Windowed setup
        vk_create_instance(&g_vulkanInstance);
        vk_setup_debug_messenger(&g_vulkanInstance);
        vk_create_surface(g_vulkanInstance.handle, *windowHandle, &g_vulkanSurface);
        vk_pick_physical_device(&g_vulkanDevice, g_vulkanInstance.handle, g_vulkanSurface.handle, g_vulkanInstance.deviceExtensions, 1, g_vulkanInstance.enableValidationLayers);
        vk_create_logical_device(&g_vulkanDevice, g_vulkanSurface.handle, g_vulkanInstance.deviceExtensions, 1, g_vulkanInstance.validationLayers, 1, g_vulkanInstance.enableValidationLayers);
    } else {
        // Headless setup
        VkApplicationInfo appInfo = {
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .pApplicationName = "Vulkan Standalone Compute",
            .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
            .apiVersion = VK_API_VERSION_1_3
        };

        VkInstanceCreateInfo instanceInfo = {
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pApplicationInfo = &appInfo
        };
        const char* debugExt = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
        if (g_vulkanInstance.enableValidationLayers) {
            instanceInfo.enabledLayerCount       = 1;
            instanceInfo.ppEnabledLayerNames     = g_vulkanInstance.validationLayers;
            instanceInfo.enabledExtensionCount   = 1;
            instanceInfo.ppEnabledExtensionNames = &debugExt;
        }
        VK_CHECK(vkCreateInstance(&instanceInfo, NULL, &g_vulkanInstance.handle));
        if (g_vulkanInstance.enableValidationLayers) {
            vk_setup_debug_messenger(&g_vulkanInstance);
        }

        uint32_t deviceCount = 0;
        VK_CHECK(vkEnumeratePhysicalDevices(g_vulkanInstance.handle, &deviceCount, NULL));
        if (deviceCount == 0) {
            LOG_FATAL("Headless Vulkan init failed: no GPUs with Vulkan support found.");
        }

        size_t temp_offset = g_scratchArena.offset;
        VkPhysicalDevice* devices = (VkPhysicalDevice*) arena_alloc(&g_scratchArena, sizeof(VkPhysicalDevice) * deviceCount);
        if (!devices) {
            LOG_FATAL("Headless Vulkan init failed: could not allocate physical device list.");
        }
        VK_CHECK(vkEnumeratePhysicalDevices(g_vulkanInstance.handle, &deviceCount, devices));

        // Prefer discrete GPU > integrated GPU > other (avoid software llvmpipe when hardware exists)
        VkPhysicalDevice bestDevice = VK_NULL_HANDLE;
        VkPhysicalDeviceProperties bestProps = {};
        uint32_t computeFamilyIndex = UINT32_MAX;
        int bestScore = -1;

        for (uint32_t d = 0; d < deviceCount; d++) {
            uint32_t queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &queueFamilyCount, NULL);
            if (queueFamilyCount == 0) continue;

            VkQueueFamilyProperties queueProps[16];
            if (queueFamilyCount > 16) {
                LOG_WARN("Device reported %u queue families; clamping to 16.", queueFamilyCount);
                queueFamilyCount = 16;
            }
            vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &queueFamilyCount, queueProps);

            uint32_t candidateCompute = UINT32_MAX;
            for (uint32_t i = 0; i < queueFamilyCount; i++) {
                if (queueProps[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
                    candidateCompute = i;
                    break;
                }
            }
            if (candidateCompute == UINT32_MAX) continue;

            VkPhysicalDeviceProperties props = {};
            vkGetPhysicalDeviceProperties(devices[d], &props);

            int score = 1;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)        score = 3;
            else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 2;
            else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU)            score = 0;

            if (score > bestScore) {
                bestScore = score;
                bestDevice = devices[d];
                bestProps = props;
                computeFamilyIndex = candidateCompute;
            }
        }
        g_scratchArena.offset = temp_offset; // Clean up allocation

        if (bestDevice == VK_NULL_HANDLE || computeFamilyIndex == UINT32_MAX) {
            LOG_FATAL("Headless Vulkan init failed: no Vulkan device with a compute queue found.");
        }

        g_vulkanDevice.physicalDevice = bestDevice;
        g_vulkanDevice.deviceLimits   = bestProps.limits;
        LOG_INFO("Headless Vulkan device: '%s'", bestProps.deviceName);
        if (bestProps.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) {
            LOG_WARN("Selected Vulkan device is a CPU software renderer (e.g. llvmpipe).");
        }

        // Create Logical Device & Compute Queue
        float queuePriority = 1.0f;
        VkDeviceQueueCreateInfo queueCreateInfo = {
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = computeFamilyIndex,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority
        };

        VkDeviceCreateInfo deviceCreateInfo = {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .queueCreateInfoCount = 1,
            .pQueueCreateInfos = &queueCreateInfo
        };
        VK_CHECK(vkCreateDevice(g_vulkanDevice.physicalDevice, &deviceCreateInfo, NULL, &g_vulkanDevice.logicalDevice));
        vkGetDeviceQueue(g_vulkanDevice.logicalDevice, computeFamilyIndex, 0, &g_vulkanDevice.computeQueue);
    }
    
    // Initialize 16MB for the graphics/compute objects
    dynamic_allocator_init(&g_graphicsAllocator, 16 * 1024 * 1024); 
    vk_allocator_init(g_vulkanDevice.logicalDevice, g_vulkanDevice.physicalDevice, 128 * 1024 * 1024);
}

void cleanup_vulkan_core() {
    vk_allocator_cleanup();
    dynamic_allocator_destroy(&g_graphicsAllocator);
    arena_destroy(&g_scratchArena);

    vk_destroy_logical_device(&g_vulkanDevice);
    if (g_vulkanSurface.handle != VK_NULL_HANDLE) {
        vk_destroy_surface(g_vulkanInstance.handle, &g_vulkanSurface);
    }
    vk_destroy_instance(&g_vulkanInstance);
}


