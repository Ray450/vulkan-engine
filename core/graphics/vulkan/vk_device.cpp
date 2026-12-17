// ============================================================================
// VULKAN CORE: DEVICE & HARDWARE INITIALIZATION
// ============================================================================
#include "vk_device.h"
#include "../../memory/safe_memory.h"

// ============================================================================
// SECTION: MEMORY & QUEUE UTILITIES
// ============================================================================
uint32_t vk_find_memory_type(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    LOG_FATAL("failed to find suitable memory type!");
}

QueueFamilyIndices vk_find_queue_families(VkSurfaceKHR surface, VkPhysicalDevice device) {
    QueueFamilyIndices indices = {0};  // Initialize all members to zero

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, NULL);

    // Assume the maximum number of queue families is 32
    VkQueueFamilyProperties queueFamilies[32]; 
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies);

    for (int i = 0; i < queueFamilyCount; i++) {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            indices.graphicsFamily = i;
            indices.hasGraphicsFamily = 1;  // Set flag to true
        }

        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

        if (presentSupport) {
            indices.presentFamily = i;
            indices.hasPresentFamily = 1;  // Set flag to true
        }

        if (queueFamilies[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
            indices.computeFamily = i;
            indices.hasComputeFamily = 1;  // Set flag to true
        }

        // Stop searching once all are found
        if (indices.hasGraphicsFamily && indices.hasPresentFamily && indices.hasComputeFamily) {
            break;
        }
    }

    return indices;
}

bool vk_check_device_extension_support(VkPhysicalDevice device, 
                                  const char* deviceExtensions[], 
                                  size_t deviceExtensionCount) {
    uint32_t extensionCount;
    VK_CHECK(vkEnumerateDeviceExtensionProperties(device, NULL, &extensionCount, NULL));
    // Dynamically allocate memory for available extensions
    VkExtensionProperties* availableExtensions = (VkExtensionProperties*)arena_alloc(&g_scratchArena, extensionCount * sizeof(VkExtensionProperties));
    if (availableExtensions == NULL) {
        LOG_FATAL("Memory allocation failed for available extensions.");
    }

    vkEnumerateDeviceExtensionProperties(device, NULL, &extensionCount, availableExtensions);

    // Dynamically allocate memory for required extensions
    char** requiredExtensions = (char**)arena_alloc(&g_scratchArena, deviceExtensionCount * sizeof(char*));
    if (requiredExtensions == NULL) {
        LOG_FATAL("Memory allocation failed for required extensions.");
    }

    // Copy required extensions into the array
    for (size_t i = 0; i < deviceExtensionCount; ++i) {
        requiredExtensions[i] = (char*)arena_alloc(&g_scratchArena, strlen(deviceExtensions[i]) + 1);
        if (requiredExtensions[i] == NULL) {
            LOG_FATAL("Memory allocation failed for required extension: %s", deviceExtensions[i]);
        }
        strcpy(requiredExtensions[i], deviceExtensions[i]);
    }

    // Check if each required extension is available
    bool allExtensionsSupported = true;
    for (size_t i = 0; i < deviceExtensionCount; ++i) {
        bool found = false;
        for (uint32_t j = 0; j < extensionCount; ++j) {
            if (strcmp(availableExtensions[j].extensionName, requiredExtensions[i]) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            LOG_WARN("Required extension not found: %s", requiredExtensions[i]);
            allExtensionsSupported = false;
            break;
        }
    }

    // Clean up allocated memory - Handled by Scratch Arena
    return allExtensionsSupported;
}

void vk_destroy_debug_utils_messenger_ext(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator) {
    PFN_vkDestroyDebugUtilsMessengerEXT func = (PFN_vkDestroyDebugUtilsMessengerEXT) vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
    if (func != NULL) {
        func(instance, debugMessenger, pAllocator);
    }
}

void vk_set_debug_name(VkDevice device, uint64_t objectHandle, VkObjectType objectType, const char* name) {
    PFN_vkSetDebugUtilsObjectNameEXT setDebugName = 
        (PFN_vkSetDebugUtilsObjectNameEXT)vkGetDeviceProcAddr(device, "vkSetDebugUtilsObjectNameEXT");
        
    if (setDebugName) {
        VkDebugUtilsObjectNameInfoEXT nameInfo{};
        nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
        nameInfo.objectType = objectType;
        nameInfo.objectHandle = objectHandle;
        nameInfo.pObjectName = name;
        
        setDebugName(device, &nameInfo);
    }
}

// ============================================================================
// SECTION 3: INSTANCE & DEBUG MESSENGER
// ============================================================================
#define MAX_LAYERS 64

static VKAPI_ATTR VkBool32 VKAPI_CALL
debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
              VkDebugUtilsMessageTypeFlagsEXT messageType,
              const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData,
              void *pUserData) {

  switch (messageSeverity) {
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
    logMessage(LOG_LEVEL_DEBUG, "Vulkan Debug (Verbose): %s",
               pCallbackData->pMessage);
    break;
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
    logMessage(LOG_LEVEL_INFO, "Vulkan Info: %s", pCallbackData->pMessage);
    break;
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
    logMessage(LOG_LEVEL_WARNING, "Vulkan Warning: %s",
               pCallbackData->pMessage);
    break;
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
    logMessage(LOG_LEVEL_ERROR, "Vulkan Error: %s", pCallbackData->pMessage);
    break;
  default:
    logMessage(LOG_LEVEL_WARNING, "Vulkan Unknown Severity: %s",
               pCallbackData->pMessage);
    break;
  }

  return VK_FALSE;
}

void vk_create_instance(VulkanInstance* instance) {
  uint32_t supportedApiVersion = 0;
  if (vkEnumerateInstanceVersion(&supportedApiVersion) == VK_SUCCESS) {
    uint32_t major = VK_API_VERSION_MAJOR(supportedApiVersion);
    uint32_t minor = VK_API_VERSION_MINOR(supportedApiVersion);

    if (major < 1 || (major == 1 && minor < 3)) {
      LOG_WARN("System supports Vulkan %d.%d, but 1.3 is recommended for this engine.", major, minor);
    } else {
      LOG_INFO("System supports Vulkan %d.%d (Meets recommendations).", major, minor);
    }
  }

  if (instance->enableValidationLayers) {
    uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, NULL);

    if (layerCount > MAX_LAYERS) {
      LOG_WARN("Too many Vulkan layers (%u). Clamping to %u.", layerCount, MAX_LAYERS);
      layerCount = MAX_LAYERS;
    }

    VkLayerProperties availableLayers[MAX_LAYERS];
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers);

    LOG_DEBUG("Available Vulkan layers: %u", layerCount);

    for (size_t i = 0; i < 1; ++i) {
      const char *layerName = instance->validationLayers[i];
      bool layerFound = false;

      for (uint32_t j = 0; j < layerCount; ++j) {
        if (strcmp(layerName, availableLayers[j].layerName) == 0) {
          layerFound = true;
          break;
        }
      }

      if (!layerFound) {
        LOG_FATAL("Validation layers requested, but not available!");
      }
    }
  }

  const size_t maxExtensionsCount = 10;
  const char *extensions[maxExtensionsCount];
  size_t extensionCount;
  {
    uint32_t sysExtensionCount = 0;
    const char **sysExtensions = sys_get_required_instance_extensions(&sysExtensionCount);

    extensionCount = sysExtensionCount;
    for (size_t i = 0; i < sysExtensionCount && i < maxExtensionsCount; ++i) {
      extensions[i] = sysExtensions[i];
    }

    if (instance->enableValidationLayers && extensionCount < maxExtensionsCount) {
      extensions[extensionCount++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    }
  }

  VkApplicationInfo appInfo{};
  appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  appInfo.pApplicationName = "Vulkan Engine App";
  appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
  appInfo.pEngineName = "Vulkan Engine";
  appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
  appInfo.apiVersion = VK_API_VERSION_1_3;

  VkInstanceCreateInfo createInfo{};
  createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  createInfo.pApplicationInfo = &appInfo;
  createInfo.enabledExtensionCount = static_cast<uint32_t>(extensionCount);
  createInfo.ppEnabledExtensionNames = extensions;

  VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
  if (instance->enableValidationLayers) {
    createInfo.enabledLayerCount = 1;
    createInfo.ppEnabledLayerNames = instance->validationLayers;

    memset(&debugCreateInfo, 0, sizeof(debugCreateInfo));
    debugCreateInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debugCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugCreateInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugCreateInfo.pfnUserCallback = debugCallback;
    debugCreateInfo.pUserData = NULL;
    debugCreateInfo.flags = 0;
    createInfo.pNext = &debugCreateInfo;
  } else {
    createInfo.enabledLayerCount = 0;
    createInfo.pNext = NULL;
  }

  VK_CHECK(vkCreateInstance(&createInfo, NULL, &instance->handle));
}

void vk_setup_debug_messenger(VulkanInstance* instance) {
  if (!instance->enableValidationLayers)
    return;

  VkDebugUtilsMessengerCreateInfoEXT createInfo;
  memset(&createInfo, 0, sizeof(createInfo));

  createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
  createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
  createInfo.pfnUserCallback = debugCallback;
  createInfo.pUserData = NULL;
  createInfo.flags = 0;

  PFN_vkCreateDebugUtilsMessengerEXT func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance->handle, "vkCreateDebugUtilsMessengerEXT");
  if (func != NULL) {
    if (func(instance->handle, &createInfo, NULL, &instance->debugMessenger) != VK_SUCCESS) {
      LOG_FATAL("Failed to set up debug messenger. Exiting...");
    }
  } else {
    LOG_FATAL("vkCreateDebugUtilsMessengerEXT not found. Exiting...");
  }
}

void vk_destroy_instance(VulkanInstance* instance) {
    if (instance && instance->handle != VK_NULL_HANDLE) {
        if (instance->enableValidationLayers && instance->debugMessenger != VK_NULL_HANDLE) {
            vk_destroy_debug_utils_messenger_ext(instance->handle, instance->debugMessenger, NULL);
            instance->debugMessenger = VK_NULL_HANDLE;
        }
        vkDestroyInstance(instance->handle, NULL);
        instance->handle = VK_NULL_HANDLE;
    }
}

// ============================================================================
// SECTION 4: SURFACE INTEGRATION
// ============================================================================
const char *vkResultToString(VkResult result) {
  switch (result) {
  case VK_SUCCESS: return "VK_SUCCESS";
  case VK_NOT_READY: return "VK_NOT_READY";
  case VK_TIMEOUT: return "VK_TIMEOUT";
  case VK_EVENT_SET: return "VK_EVENT_SET";
  case VK_EVENT_RESET: return "VK_EVENT_RESET";
  case VK_INCOMPLETE: return "VK_INCOMPLETE";
  case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
  case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
  case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
  case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
  case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
  case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
  case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
  case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
  case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
  case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
  case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
  case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
  case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
  default: return "UNKNOWN_VK_RESULT";
  }
}

void vk_create_surface(VkInstance instance, void *window, VulkanSurface *surface) {
  if (instance == VK_NULL_HANDLE) {
    LOG_FATAL("vk_create_surface: instance is VK_NULL_HANDLE");
  }
  if (window == NULL) {
    LOG_FATAL("vk_create_surface: window is NULL");
  }
  if (surface == NULL) {
    LOG_FATAL("vk_create_surface: surface is NULL");
  }
  VK_CHECK(sys_create_surface(instance, window, &surface->handle));
}

void vk_destroy_surface(VkInstance instance, VulkanSurface *surface) {
    if (surface && surface->handle != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface->handle, NULL);
        surface->handle = VK_NULL_HANDLE;
    }
}

// ============================================================================
// SECTION: SURFACE & FORMAT CAPABILITY QUERIES
// ============================================================================
SwapChainSupportDetails vk_query_swap_chain_support(VkSurfaceKHR surface, VkPhysicalDevice device) {
    SwapChainSupportDetails details = {0};

    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities));

    uint32_t formatCount = 0;
    VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, NULL));
    if (formatCount > 0) {
        if (formatCount > MAX_FORMATS) {
            LOG_WARN("Surface reported %u formats; clamping to %u.", formatCount, MAX_FORMATS);
            formatCount = MAX_FORMATS;
        }
        VkResult res = vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats);
        if (res != VK_SUCCESS && res != VK_INCOMPLETE) {
            LOG_FATAL("vkGetPhysicalDeviceSurfaceFormatsKHR failed: %s (%d)", vkResultToString(res), res);
        }
        details.formatCount = formatCount;
    }

    uint32_t presentModeCount = 0;
    VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, NULL));
    if (presentModeCount > 0) {
        if (presentModeCount > MAX_PRESENT_MODES) {
            LOG_WARN("Surface reported %u present modes; clamping to %u.", presentModeCount, MAX_PRESENT_MODES);
            presentModeCount = MAX_PRESENT_MODES;
        }
        VkResult res = vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes);
        if (res != VK_SUCCESS && res != VK_INCOMPLETE) {
            LOG_FATAL("vkGetPhysicalDeviceSurfacePresentModesKHR failed: %s (%d)", vkResultToString(res), res);
        }
        details.presentModeCount = presentModeCount;
    }

    return details;
}

VkFormat vk_find_supported_format(VkPhysicalDevice physicalDevice, VkFormat* candidates, size_t candidateCount, VkImageTiling tiling, VkFormatFeatureFlags features) {
    if (physicalDevice == VK_NULL_HANDLE) {
        LOG_FATAL("vk_find_supported_format: Physical device is NULL!");
    }

    if (candidates == NULL || candidateCount == 0) {
        LOG_FATAL("vk_find_supported_format: Invalid candidates array or zero candidates!");
    }

    for (size_t i = 0; i < candidateCount; ++i) {
        VkFormat format = candidates[i];
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(physicalDevice, format, &props);

        if (tiling == VK_IMAGE_TILING_LINEAR && (props.linearTilingFeatures & features) == features) {
            return format;
        } else if (tiling == VK_IMAGE_TILING_OPTIMAL && (props.optimalTilingFeatures & features) == features) {
            return format;
        }
    }

    LOG_FATAL("Failed to find a supported format!");
}

VkFormat vk_find_depth_format(VkPhysicalDevice physicalDevice) {
    VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
    size_t candidateCount = sizeof(candidates) / sizeof(candidates[0]);

    return vk_find_supported_format(physicalDevice, candidates, candidateCount, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

bool vk_has_stencil_component(VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
}

// ============================================================================
// SECTION 5: PHYSICAL & LOGICAL DEVICE SELECTION
// ============================================================================
void vk_pick_physical_device(VulkanDevice* deviceState, VkInstance instance, VkSurfaceKHR surface, const char* deviceExtensions[], size_t deviceExtensionCount, bool enableValidationLayers) {
    uint32_t deviceCount = 0;
    VK_CHECK(vkEnumeratePhysicalDevices(instance, &deviceCount, NULL));

    if (deviceCount == 0) {
        LOG_FATAL("No GPUs with Vulkan support found.");
    }

    VkPhysicalDevice* devices = (VkPhysicalDevice*)arena_alloc(&g_scratchArena, deviceCount * sizeof(VkPhysicalDevice));
    if (!devices) {
        LOG_FATAL("Memory allocation failed for physical devices.");
    }

    VK_CHECK(vkEnumeratePhysicalDevices(instance, &deviceCount, devices));

    VkPhysicalDeviceProperties deviceProperties;
    deviceState->physicalDevice = VK_NULL_HANDLE;

    for (size_t i = 0; i < deviceCount; ++i) {
        VkPhysicalDevice device = devices[i];

        // Inline isDeviceSuitable logic
        QueueFamilyIndices indices = vk_find_queue_families(surface, device);

        if (!indices.hasGraphicsFamily || !indices.hasPresentFamily || !indices.hasComputeFamily) {
            LOG_WARN("Device does not have required queue families.");
            continue;
        }

        bool extensionsSupported = vk_check_device_extension_support(device, deviceExtensions, deviceExtensionCount);
        if (!extensionsSupported) {
            LOG_WARN("Device does not support required extensions.");
            continue;
        }

        SwapChainSupportDetails swapChainSupport = vk_query_swap_chain_support(surface, device);
        bool swapChainAdequate = swapChainSupport.formatCount > 0 && swapChainSupport.presentModeCount > 0;
        if (!swapChainAdequate) {
            LOG_WARN("Swapchain support is inadequate.");
            continue;
        }

        VkPhysicalDeviceFeatures supportedFeatures;
        vkGetPhysicalDeviceFeatures(device, &supportedFeatures);
        if (!supportedFeatures.samplerAnisotropy) {
            LOG_WARN("Device does not support sampler anisotropy.");
            continue;
        }

        // Device is suitable
        deviceState->physicalDevice = device;

        // Query properties and limits
        vkGetPhysicalDeviceProperties(device, &deviceProperties);
        deviceState->deviceLimits = deviceProperties.limits;

        if (enableValidationLayers) {
            char deviceName[256];
            snprintf(deviceName, sizeof(deviceName), "%s", deviceProperties.deviceName);

            LOG_INFO("Graphics | Present | Compute | Name");
            LOG_INFO("        %d |       %d |       %d | %s",
                indices.hasGraphicsFamily,
                indices.hasPresentFamily,
                indices.hasComputeFamily,
                deviceName);

            LOG_INFO("Selected device: '%s'.", deviceName);

            // Log key limits
            LOG_INFO("Device Limits:");
            LOG_INFO("  Max Image Dimension 2D: %u", deviceState->deviceLimits.maxImageDimension2D);
            LOG_INFO("  Max Storage Buffer Range: %llu bytes (%.2f MB, %.2f GB)", deviceState->deviceLimits.maxStorageBufferRange, (double)deviceState->deviceLimits.maxStorageBufferRange / (1024.0 * 1024.0), (double)deviceState->deviceLimits.maxStorageBufferRange / (1024.0 * 1024.0 * 1024.0));
            LOG_INFO("  Max Uniform Buffer Range: %llu bytes (%.2f KB, %.2f MB)", deviceState->deviceLimits.maxUniformBufferRange, (double)deviceState->deviceLimits.maxUniformBufferRange / 1024.0, (double)deviceState->deviceLimits.maxUniformBufferRange / (1024.0 * 1024.0));
            LOG_INFO("  Max Push Constants Size: %u bytes (%.2f KB)", deviceState->deviceLimits.maxPushConstantsSize, (double)deviceState->deviceLimits.maxPushConstantsSize / 1024.0);
            LOG_INFO("  Max Sampler Anisotropy: %f", deviceState->deviceLimits.maxSamplerAnisotropy);
        }

        break;
    }

    if (deviceState->physicalDevice == VK_NULL_HANDLE) {
        LOG_FATAL("Failed to find a suitable GPU.");
    }
}

void vk_create_logical_device(VulkanDevice* deviceState, VkSurfaceKHR surface, const char* deviceExtensions[], size_t deviceExtensionCount, const char* validationLayers[], size_t validationLayerCount, bool enableValidationLayers) {
    QueueFamilyIndices indices = vk_find_queue_families(surface, deviceState->physicalDevice);

    if (!indices.hasGraphicsFamily || !indices.hasComputeFamily) {
        LOG_FATAL("Failed to find valid queue families for graphics or compute.");
    }
    
    uint32_t uniqueQueueFamilies[3]; // Graphics, Present, Compute
    size_t uniqueQueueFamilyCount = 0;

    if (indices.hasGraphicsFamily) {
        uniqueQueueFamilies[uniqueQueueFamilyCount++] = indices.graphicsFamily;
    }
    if (indices.hasPresentFamily && indices.presentFamily != indices.graphicsFamily) {
        uniqueQueueFamilies[uniqueQueueFamilyCount++] = indices.presentFamily;
    }
    if (indices.hasComputeFamily && indices.computeFamily != indices.graphicsFamily && indices.computeFamily != indices.presentFamily) {
        uniqueQueueFamilies[uniqueQueueFamilyCount++] = indices.computeFamily;
    }

    VkDeviceQueueCreateInfo queueCreateInfos[3];
    float queuePriority = 1.0f;
    for (size_t i = 0; i < uniqueQueueFamilyCount; i++) {
        VkDeviceQueueCreateInfo queueCreateInfo = {};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = uniqueQueueFamilies[i];
        queueCreateInfo.queueCount = 1;
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos[i] = queueCreateInfo;
    }

    VkPhysicalDeviceFeatures supportedFeatures;
    vkGetPhysicalDeviceFeatures(deviceState->physicalDevice, &supportedFeatures);

    VkPhysicalDeviceFeatures deviceFeatures = {};
    deviceFeatures.samplerAnisotropy = VK_TRUE;
    if (supportedFeatures.largePoints) {
        deviceFeatures.largePoints = VK_TRUE;
    }

    VkDeviceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = (uint32_t)uniqueQueueFamilyCount;
    createInfo.pQueueCreateInfos = queueCreateInfos;
    createInfo.pEnabledFeatures = &deviceFeatures;
    createInfo.enabledExtensionCount = (uint32_t)deviceExtensionCount;
    createInfo.ppEnabledExtensionNames = deviceExtensions;

    if (enableValidationLayers) {
        createInfo.enabledLayerCount = (uint32_t)validationLayerCount;
        createInfo.ppEnabledLayerNames = validationLayers;
    } else {
        createInfo.enabledLayerCount = 0;
    }

    VK_CHECK(vkCreateDevice(deviceState->physicalDevice, &createInfo, NULL, &deviceState->logicalDevice));

    vkGetDeviceQueue(deviceState->logicalDevice, indices.graphicsFamily, 0, &deviceState->graphicsQueue);
    vkGetDeviceQueue(deviceState->logicalDevice, indices.presentFamily, 0, &deviceState->presentQueue);
    vkGetDeviceQueue(deviceState->logicalDevice, indices.computeFamily, 0, &deviceState->computeQueue);
}

void vk_destroy_logical_device(VulkanDevice* deviceState) {
    if (deviceState && deviceState->logicalDevice != VK_NULL_HANDLE) {
        vkDestroyDevice(deviceState->logicalDevice, NULL);
        deviceState->logicalDevice = VK_NULL_HANDLE;
    }
}

void vk_print_device_limits(VkPhysicalDevice physicalDevice) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);
    VkPhysicalDeviceLimits limits = properties.limits;

    LOG_INFO("Device Limits:");
    LOG_INFO("  Max Image Dimension 2D: %u", limits.maxImageDimension2D);
    LOG_INFO("  Max Storage Buffer Range: %llu bytes (%.2f MB, %.2f GB)", limits.maxStorageBufferRange, (double)limits.maxStorageBufferRange / (1024.0 * 1024.0), (double)limits.maxStorageBufferRange / (1024.0 * 1024.0 * 1024.0));
    LOG_INFO("  Max Uniform Buffer Range: %llu bytes (%.2f KB, %.2f MB)", limits.maxUniformBufferRange, (double)limits.maxUniformBufferRange / 1024.0, (double)limits.maxUniformBufferRange / (1024.0 * 1024.0));
    LOG_INFO("  Max Push Constants Size: %u bytes (%.2f KB)", limits.maxPushConstantsSize, (double)limits.maxPushConstantsSize / 1024.0);
    LOG_INFO("  Max Sampler Anisotropy: %f", limits.maxSamplerAnisotropy);
    LOG_INFO("  Max Memory Allocation Count: %u", limits.maxMemoryAllocationCount);
}

void vk_print_instance(const VulkanInstance* instance) {
    if (!instance) {
        LOG_INFO("VulkanInstance: NULL");
        return;
    }

    LOG_INFO("=== VulkanInstance Info ===");
    LOG_INFO("  Handle                  : %p", (void*)instance->handle);
    LOG_INFO("  Debug Messenger         : %p", (void*)instance->debugMessenger);
    LOG_INFO("  Validation Layers       : %s", instance->enableValidationLayers ? "enabled" : "disabled");
    LOG_INFO("  Validation Layer[0]     : %s", instance->validationLayers[0] ? instance->validationLayers[0] : "NULL");
    LOG_INFO("  Device Extension[0]     : %s", instance->deviceExtensions[0] ? instance->deviceExtensions[0] : "NULL");
}

void vk_print_surface(const VulkanSurface* surface) {
    if (!surface) {
        LOG_INFO("VulkanSurface: NULL");
        return;
    }

    LOG_INFO("=== VulkanSurface Info ===");
    LOG_INFO("  Handle : %p", (void*)surface->handle);
}

void vk_print_device(const VulkanDevice* device) {
    if (!device) {
        LOG_INFO("VulkanDevice: NULL");
        return;
    }

    LOG_INFO("=== VulkanDevice Info ===");
    LOG_INFO("  Physical Device : %p", (void*)device->physicalDevice);
    LOG_INFO("  Logical Device  : %p", (void*)device->logicalDevice);
    LOG_INFO("  Graphics Queue  : %p", (void*)device->graphicsQueue);
    LOG_INFO("  Present Queue   : %p", (void*)device->presentQueue);
    LOG_INFO("  Compute Queue   : %p", (void*)device->computeQueue);

    if (device->physicalDevice != VK_NULL_HANDLE) {
        vk_print_device_limits(device->physicalDevice);
    }
}
