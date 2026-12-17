// ============================================================================
// VULKAN CORE: SCREENSHOT UTILITIES
// ============================================================================
#include "vk_screenshot.h"

void vk_take_screenshot(uint32_t imageIndex, const char* filename) {
    VkImage srcImage = g_vulkanSwapchain.images[imageIndex].handle;
    VkExtent2D extent = g_vulkanSwapchain.extent;
    VkFormat format = g_vulkanSwapchain.imageFormat;  // Assume R8G8B8A8_UNORM

    VkDeviceSize bufferSize = extent.width * extent.height * 4;

    VulkanBuffer stagingBuffer = {};
    vk_create_buffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     &stagingBuffer);
    void* mappedData = stagingBuffer.mapped;

    VkFenceCreateInfo fenceInfo = {};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkFence fence = VK_NULL_HANDLE;
    if (vkCreateFence(g_vulkanDevice.logicalDevice, &fenceInfo, NULL, &fence) != VK_SUCCESS) {
        LOG_ERROR("Failed to create fence for screenshot synchronization");
        vk_destroy_buffer(&stagingBuffer);
        return;
    }

    vkQueueSubmit(g_vulkanDevice.graphicsQueue, 0, NULL, fence); 
    vkWaitForFences(g_vulkanDevice.logicalDevice, 1, &fence, VK_TRUE, UINT64_MAX);
    vkDestroyFence(g_vulkanDevice.logicalDevice, fence, NULL);

    VkCommandBuffer cmdBuffer = vk_begin_single_time_commands();

    LOG_INFO("Screenshot: Starting with swapchain image in PRESENT_SRC_KHR");

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = srcImage;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    vkCmdPipelineBarrier(cmdBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);

    VkBufferImageCopy copyRegion = {};
    copyRegion.bufferOffset = 0;
    copyRegion.bufferRowLength = 0;
    copyRegion.bufferImageHeight = 0;
    copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copyRegion.imageSubresource.mipLevel = 0;
    copyRegion.imageSubresource.baseArrayLayer = 0;
    copyRegion.imageSubresource.layerCount = 1;
    copyRegion.imageOffset = {0, 0, 0};
    copyRegion.imageExtent = {extent.width, extent.height, 1};

    vkCmdCopyImageToBuffer(cmdBuffer, srcImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, stagingBuffer.handle, 1, &copyRegion);

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; 
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = 0;

    vkCmdPipelineBarrier(cmdBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);

    LOG_INFO("Screenshot: Transitioned swapchain image to PRESENT_SRC_KHR");

    vk_end_single_time_commands(cmdBuffer);

    bool is_bgra = (format == VK_FORMAT_B8G8R8A8_UNORM || format == VK_FORMAT_B8G8R8A8_SRGB);
    
    save_image_png(filename, (unsigned char*)mappedData, extent.width, extent.height, is_bgra);
    
    vk_destroy_buffer(&stagingBuffer);
}

