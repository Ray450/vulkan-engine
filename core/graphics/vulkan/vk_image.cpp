// ============================================================================
// VULKAN CORE: RAW IMAGES, IMAGE VIEWS, BARRIERS & COPIES
// ============================================================================
#include "vk_image.h"

void vk_create_image(VkImageType imageType, uint32_t width, uint32_t height, uint32_t depth, uint32_t layerCount,
                     VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage,
                     VkMemoryPropertyFlags properties, VulkanImage* outImage,
                     VkImageCreateFlags flags) {
    if (!outImage || width == 0 || height == 0 || depth == 0 || layerCount == 0) {
        LOG_FATAL("Invalid parameters (outImage=%p, %ux%ux%u, layers=%u)", (void*)outImage, width, height, depth, layerCount);
    }

    VkImageCreateInfo imageInfo{};
    imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType     = imageType;
    imageInfo.extent.width  = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth  = depth;
    imageInfo.mipLevels     = 1;
    imageInfo.arrayLayers   = layerCount;
    imageInfo.flags         = flags;
    imageInfo.format        = format;
    imageInfo.tiling        = tiling;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage         = usage;
    imageInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateImage(g_vulkanDevice.logicalDevice, &imageInfo, NULL, &outImage->handle));

    outImage->allocation = vk_allocator_allocate_image_memory(outImage->handle, properties);
    if (outImage->allocation.memory == VK_NULL_HANDLE) {
        LOG_FATAL("Failed to allocate image memory");
    }

    VK_CHECK(vkBindImageMemory(g_vulkanDevice.logicalDevice, outImage->handle, outImage->allocation.memory, outImage->allocation.offset));

    outImage->imageType     = imageType;
    outImage->format        = format;
    outImage->width         = width;
    outImage->height        = height;
    outImage->depth         = depth;
    outImage->mipLevels     = 1;
    outImage->layerCount    = layerCount;
    outImage->currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
}

void vk_destroy_image(VulkanImage* image) {
    if (image) {
        if (image->handle != VK_NULL_HANDLE) {
            vkDestroyImage(g_vulkanDevice.logicalDevice, image->handle, NULL);
            image->handle = VK_NULL_HANDLE;
        }
        if (image->allocation.memory != VK_NULL_HANDLE) {
            vk_allocator_free(&image->allocation);
            image->allocation.memory = VK_NULL_HANDLE;
        }
        image->imageType     = VK_IMAGE_TYPE_2D;
        image->width         = 0;
        image->height        = 0;
        image->depth         = 0;
        image->mipLevels     = 0;
        image->layerCount    = 0;
        image->currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    }
}

VkImageView vk_create_image_view(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags,
                                 VkImageViewType viewType, uint32_t layerCount) {
    if (image == VK_NULL_HANDLE) {
        LOG_FATAL("Invalid image handle");
    }

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image                           = image;
    viewInfo.viewType                        = viewType;
    viewInfo.format                          = format;
    viewInfo.subresourceRange.aspectMask     = aspectFlags;
    viewInfo.subresourceRange.baseMipLevel   = 0;
    viewInfo.subresourceRange.levelCount     = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount     = layerCount;

    VkImageView imageView;
    VK_CHECK(vkCreateImageView(g_vulkanDevice.logicalDevice, &viewInfo, NULL, &imageView));

    return imageView;
}

void vk_transition_image_layout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout,
                                uint32_t baseLayer, uint32_t layerCount) {
    VkCommandBuffer commandBuffer = vk_begin_single_time_commands();
    vk_transition_image_layout_fast(&context, commandBuffer, image, format, oldLayout, newLayout, baseLayer, layerCount);
    vk_end_single_time_commands(commandBuffer);
}

void vk_copy_buffer_to_image(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height) {
    VkCommandBuffer commandBuffer = vk_begin_single_time_commands();
    vk_copy_buffer_to_image_fast(&context, commandBuffer, buffer, 0, image, width, height, 1, 0, 1);
    vk_end_single_time_commands(commandBuffer);
}

void vk_transition_image_layout_fast(VulkanContext* context, VkCommandBuffer commandBuffer, VkImage image,
                                     VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout,
                                     uint32_t baseLayer, uint32_t layerCount) {
    if (!context || !commandBuffer || image == VK_NULL_HANDLE || layerCount == 0) {
        LOG_FATAL("Invalid parameters (context=%p, cmd=%p, image=%p, layers=%u)", (void*)context, (void*)commandBuffer, (void*)image, layerCount);
    }

    VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    if (format >= VK_FORMAT_D16_UNORM && format <= VK_FORMAT_D32_SFLOAT_S8_UINT) {
        aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        if (format >= VK_FORMAT_D16_UNORM_S8_UINT) {
            aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
        }
    }

    VkImageSubresourceRange subresourceRange = {};
    subresourceRange.aspectMask     = aspectMask;
    subresourceRange.baseMipLevel   = 0;
    subresourceRange.levelCount     = 1;
    subresourceRange.baseArrayLayer = baseLayer;
    subresourceRange.layerCount     = layerCount;

    VkImageMemoryBarrier barrier = {};
    barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout           = oldLayout;
    barrier.newLayout           = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image               = image;
    barrier.subresourceRange    = subresourceRange;

    VkPipelineStageFlags sourceStage, destinationStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        sourceStage           = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage      = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        sourceStage           = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage      = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        sourceStage           = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        destinationStage      = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_GENERAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        sourceStage           = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage      = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_GENERAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        sourceStage           = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
        destinationStage      = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_GENERAL) {
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        sourceStage           = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        destinationStage      = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    } else {
        LOG_FATAL("Unsupported layout transition: %d to %d!", oldLayout, newLayout);
    }

    vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

void vk_copy_buffer_to_image_fast(VulkanContext* context, VkCommandBuffer commandBuffer,
                                  VkBuffer buffer, VkDeviceSize bufferOffset,
                                  VkImage image, uint32_t width, uint32_t height, uint32_t depth,
                                  uint32_t baseLayer, uint32_t layerCount) {
    if (!context || !commandBuffer || buffer == VK_NULL_HANDLE || image == VK_NULL_HANDLE ||
        width == 0 || height == 0 || depth == 0 || layerCount == 0) {
        LOG_FATAL("Invalid parameters (context=%p, cmd=%p, buffer=%p, image=%p, %ux%ux%u, layers=%u)",
                  (void*)context, (void*)commandBuffer, (void*)buffer, (void*)image, width, height, depth, layerCount);
    }

    VkBufferImageCopy region = {};
    region.bufferOffset                    = bufferOffset;
    region.bufferRowLength                 = 0;
    region.bufferImageHeight               = 0;
    region.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel       = 0;
    region.imageSubresource.baseArrayLayer = baseLayer;
    region.imageSubresource.layerCount     = layerCount;
    region.imageOffset.x                   = 0;
    region.imageOffset.y                   = 0;
    region.imageOffset.z                   = 0;
    region.imageExtent.width               = width;
    region.imageExtent.height              = height;
    region.imageExtent.depth               = depth;

    vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void vk_print_image_info(const VulkanImage* image, const char* name) {
    if (!image) return;
    LOG_INFO("=== Image Info: %s ===", name ? name : "Unnamed");
    LOG_INFO("  Extent     : %u x %u x %u (Type: %d)", image->width, image->height, image->depth, image->imageType);
    LOG_INFO("  Format     : %d", image->format);
    LOG_INFO("  Handle     : %p", (void*)image->handle);
    LOG_INFO("  Memory     : %p (Offset: %llu)", (void*)image->allocation.memory, (unsigned long long)image->allocation.offset);
    LOG_INFO("  Mip Levels : %u", image->mipLevels);
    LOG_INFO("  Layers     : %u", image->layerCount);
}
