// ============================================================================
// VULKAN CORE: SWAPCHAIN & RENDERPASS
// ============================================================================
#include "vk_swapchain.h"
#include "../../memory/safe_memory.h"

VulkanSwapchain g_vulkanSwapchain = { .vsyncEnabled = true };
VulkanRenderPass g_vulkanRenderPass = {0};

void vk_set_vsync(bool enable) {
    if (g_vulkanSwapchain.vsyncEnabled == enable) return;
    g_vulkanSwapchain.vsyncEnabled = enable;
    if (g_vulkanSwapchain.handle != VK_NULL_HANDLE) {
        vk_recreate_swap_chain();
    }
}

// ============================================================================
// SECTION 6: SWAPCHAIN & PRESENTATION
// ============================================================================
void vk_create_swap_chain(VulkanSwapchain* swapChainState, VkSurfaceKHR surface, VkPhysicalDevice physicalDevice, VkDevice device, void* window) {
    size_t maxImageCount = MAX_SWAPCHAIN_IMAGES;
    //================== Select swapchain surface format, present mode, and extent ==================

    SwapChainSupportDetails swapChainSupport = vk_query_swap_chain_support(surface, physicalDevice);

    if (swapChainSupport.formatCount == 0 || swapChainSupport.presentModeCount == 0) {
        LOG_FATAL("Swap chain support is insufficient! No formats or present modes available.");
    }

    // Choose surface format
    VkSurfaceFormatKHR surfaceFormat = swapChainSupport.formats[0];
    int foundFormat = 0;
    for (uint32_t i = 0; i < swapChainSupport.formatCount; ++i) {
        if (swapChainSupport.formats[i].format == VK_FORMAT_B8G8R8A8_SRGB &&
            swapChainSupport.formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            surfaceFormat = swapChainSupport.formats[i];
            foundFormat = 1;
            break;
        }
    }

    if (!foundFormat) {
        LOG_WARN("Preferred format not found, using first available format.");
    }

    // Choose present mode (FIFO = VSync, MAILBOX/IMMEDIATE = uncapped)
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!swapChainState->vsyncEnabled) {
        int foundPresent = 0;
        for (uint32_t i = 0; i < swapChainSupport.presentModeCount; ++i) {
            if (swapChainSupport.presentModes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
                presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
                foundPresent = 1;
                break;
            }
        }
        if (!foundPresent) {
            for (uint32_t i = 0; i < swapChainSupport.presentModeCount; ++i) {
                if (swapChainSupport.presentModes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
                    presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
                    foundPresent = 1;
                    break;
                }
            }
        }
        if (!foundPresent) {
            LOG_WARN("Uncapped present mode (MAILBOX/IMMEDIATE) not available, using FIFO.");
        }
    }

    // Choose extent
    VkExtent2D extent;
    if (swapChainSupport.capabilities.currentExtent.width != UINT32_MAX) {
        extent = swapChainSupport.capabilities.currentExtent;
    } else {
        int width, height;
        sys_get_framebuffer_size(window, &width, &height);

        extent.width = (uint32_t)width;
        extent.height = (uint32_t)height;

        extent.width = extent.width < swapChainSupport.capabilities.minImageExtent.width ? swapChainSupport.capabilities.minImageExtent.width :
                        extent.width > swapChainSupport.capabilities.maxImageExtent.width ? swapChainSupport.capabilities.maxImageExtent.width :
                        extent.width;

        extent.height = extent.height < swapChainSupport.capabilities.minImageExtent.height ? swapChainSupport.capabilities.minImageExtent.height :
                         extent.height > swapChainSupport.capabilities.maxImageExtent.height ? swapChainSupport.capabilities.maxImageExtent.height :
                         extent.height;
    }

    //================== Create swapchain ==================

    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
    if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    QueueFamilyIndices indices = vk_find_queue_families(surface, physicalDevice);
    if (!indices.hasGraphicsFamily || !indices.hasPresentFamily) {
        LOG_FATAL("Queue families not found!");
    }

    uint32_t queueFamilyIndices[] = {indices.graphicsFamily, indices.presentFamily};

    VkSwapchainCreateInfoKHR createInfo;
    memset(&createInfo, 0, sizeof(createInfo));
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

    if (indices.graphicsFamily != indices.presentFamily) {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.queueFamilyIndexCount = 0;
        createInfo.pQueueFamilyIndices = NULL;
    }

    createInfo.preTransform = swapChainSupport.capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    VK_CHECK(vkCreateSwapchainKHR(device, &createInfo, NULL, &swapChainState->handle));

    uint32_t imageCountActual = 0;
    VK_CHECK(vkGetSwapchainImagesKHR(device, swapChainState->handle, &imageCountActual, NULL));
    if (imageCountActual > maxImageCount) {
        LOG_WARN("Swap chain returned more images than expected. Limiting to %zu.", maxImageCount);
        imageCountActual = maxImageCount;
    }

    VkImage rawImages[MAX_SWAPCHAIN_IMAGES];
    VK_CHECK(vkGetSwapchainImagesKHR(device, swapChainState->handle, &imageCountActual, rawImages));

    swapChainState->imageCount = imageCountActual;
    swapChainState->imageFormat = surfaceFormat.format;
    swapChainState->extent = extent;

    for (uint32_t i = 0; i < imageCountActual; i++) {
        swapChainState->images[i].handle = rawImages[i];
        swapChainState->images[i].allocation.memory = VK_NULL_HANDLE; // Owned by swapchain
        swapChainState->images[i].format = surfaceFormat.format;
        swapChainState->images[i].width = extent.width;
        swapChainState->images[i].height = extent.height;
        swapChainState->images[i].mipLevels = 1;
        swapChainState->images[i].layerCount = 1;
        swapChainState->images[i].currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
}

void vk_create_image_views(VulkanSwapchain* swapChainState, VkDevice device) {
    if (device == VK_NULL_HANDLE || swapChainState == NULL) {
        LOG_FATAL("Invalid parameters passed to vk_createImageViews!");
    }

    size_t imageCount = swapChainState->imageCount;

    if (imageCount == 0) {
        LOG_FATAL("No images available to create image views!");
    }

    if (imageCount > MAX_SWAPCHAIN_IMAGES) {
        LOG_WARN("Image count (%zu) exceeds MAX_SWAPCHAIN_IMAGES (%d). Limiting to %d.", 
                   imageCount, MAX_SWAPCHAIN_IMAGES, MAX_SWAPCHAIN_IMAGES);
        imageCount = MAX_SWAPCHAIN_IMAGES; // Prevent out-of-bounds access
    }

    for (uint32_t i = 0; i < imageCount; i++) {
        swapChainState->imageViews[i] = vk_create_image_view(swapChainState->images[i].handle, swapChainState->imageFormat, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_VIEW_TYPE_2D, 1);
    }
}

void vk_cleanup_swap_chain() {
    vkDestroyImageView(g_vulkanDevice.logicalDevice, g_vulkanRenderPass.depthImageView, NULL);
    vk_destroy_image(&g_vulkanRenderPass.depthImage);

    for (size_t i = 0; i < g_vulkanSwapchain.imageCount; i++) {
        vkDestroyFramebuffer(g_vulkanDevice.logicalDevice, g_vulkanSwapchain.framebuffers[i], NULL);
    }

    for (size_t i = 0; i < g_vulkanSwapchain.imageCount; i++) {
        vkDestroyImageView(g_vulkanDevice.logicalDevice, g_vulkanSwapchain.imageViews[i], NULL);
    }

    vkDestroySwapchainKHR(g_vulkanDevice.logicalDevice, g_vulkanSwapchain.handle, NULL);
}

void vk_recreate_swap_chain() {
    int width = 0, height = 0;
    sys_get_framebuffer_size(window.handle, &width, &height);

    while (width == 0 || height == 0) {
        sys_get_framebuffer_size(window.handle, &width, &height);
        sys_wait_events();
    }

    VK_CHECK(vkDeviceWaitIdle(g_vulkanDevice.logicalDevice));

    vk_cleanup_swap_chain();

    vk_create_swap_chain(&g_vulkanSwapchain, g_vulkanSurface.handle, g_vulkanDevice.physicalDevice, g_vulkanDevice.logicalDevice, window.handle);

    vk_create_image_views(&g_vulkanSwapchain, g_vulkanDevice.logicalDevice);

    vk_create_render_pass(&g_vulkanRenderPass, g_vulkanDevice.logicalDevice, g_vulkanDevice.physicalDevice, g_vulkanSwapchain.imageFormat);

    vk_create_depth_resources(&g_vulkanRenderPass, g_vulkanDevice.logicalDevice, g_vulkanDevice.physicalDevice, g_vulkanSwapchain.extent);

    vk_create_framebuffers(g_vulkanDevice.logicalDevice, g_vulkanRenderPass.handle, g_vulkanSwapchain.imageViews, g_vulkanRenderPass.depthImageView, g_vulkanSwapchain.framebuffers, g_vulkanSwapchain.extent, g_vulkanSwapchain.imageCount);
}

uint32_t vk_acquire_next_image() {
    for (int retry = 0; retry < 2; retry++) {
        if (context.framebufferResized || window.framebufferResized) {
            context.framebufferResized = false;
            window.framebufferResized = false;
            vk_recreate_swap_chain();
            continue; // Retry once on the recreated swapchain
        }

        VK_CHECK(vkWaitForFences(g_vulkanDevice.logicalDevice, 1, &g_vulkanSync.inFlightFences[g_vulkanSync.currentFrame], VK_TRUE, UINT64_MAX));
        uint32_t imageIndex;
        VkResult result = vkAcquireNextImageKHR(g_vulkanDevice.logicalDevice, g_vulkanSwapchain.handle, UINT64_MAX, 
                                               g_vulkanSync.imageAvailableSemaphores[g_vulkanSync.currentFrame], 
                                               VK_NULL_HANDLE, &imageIndex);

        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            vk_recreate_swap_chain();
            continue; // Retry once on the recreated swapchain
        } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
            LOG_FATAL("failed to acquire swap chain image!");
        }
        
        VK_CHECK(vkResetFences(g_vulkanDevice.logicalDevice, 1, &g_vulkanSync.inFlightFences[g_vulkanSync.currentFrame]));
        VK_CHECK(vkResetCommandBuffer(g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame], 0));
        
        g_vulkanSwapchain.currentImageIndex = imageIndex;
        return imageIndex;
    }

    return UINT32_MAX;
}

VkCommandBuffer vk_acquire_graphics_command() {
    vk_acquire_next_image();
    return g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];
}

void vk_submit_graphics(VkCommandBuffer cmd) {
    (void)cmd;
    vk_present_image(g_vulkanSwapchain.currentImageIndex);
}

int vk_get_width() {
    return g_vulkanSwapchain.extent.width;
}

int vk_get_height() {
    return g_vulkanSwapchain.extent.height;
}

void vk_present_image(uint32_t imageIndex) {
    if (context.framebufferResized || window.framebufferResized) {
        context.framebufferResized = false;
        window.framebufferResized = false;
        vk_recreate_swap_chain();
        return;
    }

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[] = {g_vulkanSync.imageAvailableSemaphores[g_vulkanSync.currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;

    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];

    VkSemaphore signalSemaphores[] = {g_vulkanSync.renderFinishedSemaphores[imageIndex]};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    VK_CHECK(vkQueueSubmit(g_vulkanDevice.graphicsQueue, 1, &submitInfo, g_vulkanSync.inFlightFences[g_vulkanSync.currentFrame]));

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;

    VkSwapchainKHR swapChains[] = {g_vulkanSwapchain.handle};
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;

    presentInfo.pImageIndices = &imageIndex;

    VkResult result = vkQueuePresentKHR(g_vulkanDevice.presentQueue, &presentInfo);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || context.framebufferResized || window.framebufferResized) {
        context.framebufferResized = false;
        window.framebufferResized = false;
        vk_recreate_swap_chain();
    } else if (result != VK_SUCCESS) {
        LOG_FATAL("failed to present swap chain image!");
    }

    g_vulkanSync.currentFrame = (g_vulkanSync.currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void vk_print_swapchain_info(const VulkanSwapchain* swapchain) {
    if (!swapchain) return;
    LOG_INFO("=== Swapchain Info ===");
    LOG_INFO("  Extent     : %u x %u", swapchain->extent.width, swapchain->extent.height);
    LOG_INFO("  Format     : %d", swapchain->imageFormat);
    LOG_INFO("  Images     : %zu", swapchain->imageCount);
}

// ============================================================================
// SECTION 7: RENDERPASS, DEPTH RESOURCES & FRAMEBUFFERS
// ============================================================================
void vk_create_render_pass(VulkanRenderPass* renderPassState, VkDevice device, VkPhysicalDevice physicalDevice, VkFormat swapChainImageFormat) {
    if (device == VK_NULL_HANDLE) {
        LOG_FATAL("Device is NULL!");
    }

    if (renderPassState->handle != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device, renderPassState->handle, NULL);
        renderPassState->handle = VK_NULL_HANDLE;
    }

    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapChainImageFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    
    VkFormat depthFormat = vk_find_depth_format(physicalDevice);
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        LOG_FATAL("Failed to find a valid depth format!");
    }

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 1;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkAttachmentDescription attachments[2] = {colorAttachment, depthAttachment};

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 2;
    renderPassInfo.pAttachments = attachments;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    VK_CHECK(vkCreateRenderPass(device, &renderPassInfo, NULL, &renderPassState->handle));
}

void vk_create_depth_resources(VulkanRenderPass* renderPassState, VkDevice device, VkPhysicalDevice physicalDevice, VkExtent2D swapChainExtent) {
    VkFormat depthFormat = vk_find_depth_format(physicalDevice);
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        LOG_FATAL("failed to find a valid depth format!");
    }

    vk_create_image(VK_IMAGE_TYPE_2D, swapChainExtent.width, swapChainExtent.height, 1, 1,
                    depthFormat, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &renderPassState->depthImage, 0);

    renderPassState->depthImageView = vk_create_image_view(renderPassState->depthImage.handle, depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_VIEW_TYPE_2D, 1);

    if (renderPassState->depthImageView == VK_NULL_HANDLE) {
        LOG_FATAL("failed to create depth image view!");
    }
}

void vk_create_framebuffers(VkDevice device, VkRenderPass renderPass, VkImageView* swapChainImageViews, VkImageView depthImageView, VkFramebuffer* swapChainFramebuffers, VkExtent2D swapChainExtent, uint32_t imageCount) {
    for (size_t i = 0; i < imageCount; i++) {
        VkImageView attachments[2] = {
            swapChainImageViews[i],
            depthImageView
        };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 2;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = swapChainExtent.width;
        framebufferInfo.height = swapChainExtent.height;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(device, &framebufferInfo, NULL, &swapChainFramebuffers[i]));
    }
}

void vk_destroy_render_pass(VulkanRenderPass* renderPassState, VkDevice device) {
    if (renderPassState && renderPassState->handle != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device, renderPassState->handle, NULL);
        renderPassState->handle = VK_NULL_HANDLE;
    }
}


