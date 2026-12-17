// ============================================================================
// VULKAN CORE: TEXTURE LIFECYCLE (CREATE, UPDATE, BIND, DESTROY, PRINT)
// ============================================================================
#include "vk_texture.h"
#include "../../memory/safe_memory.h"

void vk_create_texture_image_view(Texture* texture, VkFormat format,
                                  VkImageAspectFlags aspectFlags, VkImageViewType viewType, uint32_t layerCount) {
    if (!texture) {
        LOG_FATAL("Invalid texture pointer");
    }
    texture->imageView = vk_create_image_view(texture->image.handle, format, aspectFlags, viewType, layerCount);
}

void vk_create_texture_sampler_filtered(Texture* texture, VkFilter filter) {
    if (!texture) {
        LOG_FATAL("Invalid texture pointer");
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter               = filter;
    samplerInfo.minFilter               = filter;
    samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable        = VK_FALSE;
    samplerInfo.maxAnisotropy           = 1.0f;
    samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable           = VK_FALSE;
    samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode              = (filter == VK_FILTER_NEAREST) ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;

    VK_CHECK(vkCreateSampler(g_vulkanDevice.logicalDevice, &samplerInfo, NULL, &texture->sampler));
}

void vk_create_texture_sampler(Texture* texture) {
    vk_create_texture_sampler_filtered(texture, VK_FILTER_LINEAR);
}

static uint32_t vk_format_bytes_per_pixel(VkFormat format) {
    switch (format) {
        case VK_FORMAT_R8_UNORM:
        case VK_FORMAT_R8_SNORM:
        case VK_FORMAT_R8_UINT:
        case VK_FORMAT_R8_SINT:
        case VK_FORMAT_R8_SRGB:
            return 1;
        case VK_FORMAT_R8G8_UNORM:
        case VK_FORMAT_R8G8_SNORM:
        case VK_FORMAT_R16_UNORM:
        case VK_FORMAT_R16_SFLOAT:
            return 2;
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SNORM:
        case VK_FORMAT_R8G8B8A8_UINT:
        case VK_FORMAT_R8G8B8A8_SINT:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_R32_SFLOAT:
        case VK_FORMAT_R32_UINT:
        case VK_FORMAT_R32_SINT:
        case VK_FORMAT_R16G16_SFLOAT:
            return 4;
        case VK_FORMAT_R16G16B16A16_SFLOAT:
        case VK_FORMAT_R32G32_SFLOAT:
            return 8;
        case VK_FORMAT_R32G32B32A32_SFLOAT:
            return 16;
        default:
            return 4;
    }
}

Texture texture_create(const TextureDesc* desc) {
    if (!desc || desc->width == 0) {
        LOG_FATAL("Invalid arguments (desc=%p, width=%u)", (void*)desc, desc ? desc->width : 0);
    }

    Texture tex = {};
    VkFormat format       = desc->format ? desc->format : VK_FORMAT_R8G8B8A8_SRGB;
    VkImageType imageType = VK_IMAGE_TYPE_2D;
    uint32_t width        = desc->width;
    uint32_t height       = desc->height ? desc->height : 1;
    uint32_t depth        = 1;
    uint32_t totalLayers  = 1;
    VkImageCreateFlags flags = 0;
    bool isLayered        = false;

    switch (desc->viewType) {
        case VK_IMAGE_VIEW_TYPE_1D:
            imageType   = VK_IMAGE_TYPE_1D;
            height      = 1;
            totalLayers = 1;
            isLayered   = false;
            break;

        case VK_IMAGE_VIEW_TYPE_1D_ARRAY:
            imageType   = VK_IMAGE_TYPE_1D;
            height      = 1;
            totalLayers = desc->count ? desc->count : 1;
            isLayered   = true;
            break;

        case VK_IMAGE_VIEW_TYPE_2D:
            imageType   = VK_IMAGE_TYPE_2D;
            totalLayers = 1;
            isLayered   = false;
            break;

        case VK_IMAGE_VIEW_TYPE_2D_ARRAY:
            imageType   = VK_IMAGE_TYPE_2D;
            totalLayers = desc->count ? desc->count : 1;
            isLayered   = true;
            break;

        case VK_IMAGE_VIEW_TYPE_CUBE:
            imageType   = VK_IMAGE_TYPE_2D;
            totalLayers = 6;
            flags       = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
            isLayered   = true;
            break;

        case VK_IMAGE_VIEW_TYPE_CUBE_ARRAY:
            imageType   = VK_IMAGE_TYPE_2D;
            totalLayers = 6 * (desc->count ? desc->count : 1);
            flags       = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
            isLayered   = true;
            break;

        case VK_IMAGE_VIEW_TYPE_3D:
            imageType   = VK_IMAGE_TYPE_3D;
            depth       = desc->depth ? desc->depth : 1;
            totalLayers = 1;
            isLayered   = false;
            break;

        default:
            LOG_FATAL("Unsupported VkImageViewType %d", desc->viewType);
    }

    uint32_t bpp           = vk_format_bytes_per_pixel(format);
    VkDeviceSize layerSize = (VkDeviceSize)width * height * depth * bpp;
    VkDeviceSize imageSize = layerSize * totalLayers;
    StagingAllocation alloc = vk_staging_allocate(imageSize);

    if (!isLayered) {
        if (!desc->pixels) {
            LOG_FATAL("desc->pixels is NULL");
        }
        safe_memcpy(alloc.mappedData, alloc.size, desc->pixels, (size_t)imageSize);
    } else {
        if (!desc->layerPixels) {
            LOG_FATAL("desc->layerPixels is NULL");
        }
        for (uint32_t i = 0; i < totalLayers; i++) {
            if (!desc->layerPixels[i]) {
                LOG_FATAL("desc->layerPixels[%u] is NULL", i);
            }
            void* dst = (unsigned char*)alloc.mappedData + (layerSize * i);
            safe_memcpy(dst, layerSize, desc->layerPixels[i], (size_t)layerSize);
        }
    }

    vk_create_image(imageType, width, height, depth, totalLayers, format, VK_IMAGE_TILING_OPTIMAL,
                    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &tex.image, flags);

    VkCommandBuffer cmd = vk_begin_single_time_commands();
    vk_transition_image_layout_fast(&context, cmd, tex.image.handle, format,
                                    VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, totalLayers);
    vk_copy_buffer_to_image_fast(&context, cmd, alloc.buffer, alloc.offset, tex.image.handle,
                                 width, height, depth, 0, totalLayers);
    vk_transition_image_layout_fast(&context, cmd, tex.image.handle, format,
                                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, totalLayers);
    vk_end_single_time_commands(cmd);

    tex.image.currentLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vk_staging_free(&alloc);

    vk_create_texture_image_view(&tex, format, VK_IMAGE_ASPECT_COLOR_BIT, desc->viewType, totalLayers);
    vk_create_texture_sampler_filtered(&tex, desc->nearestFilter ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);

    return tex;
}

Texture texture_create_storage(uint32_t width, uint32_t height, VkFormat format) {
    if (width == 0 || height == 0) {
        LOG_FATAL("texture_create_storage: invalid dimensions (%ux%u)", width, height);
    }

    Texture tex = {};
    VkFormat fmt = format ? format : VK_FORMAT_R8G8B8A8_UNORM;

    vk_create_image(VK_IMAGE_TYPE_2D, width, height, 1, 1, fmt, VK_IMAGE_TILING_OPTIMAL,
                    VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &tex.image, 0);

    VkCommandBuffer cmd = vk_begin_single_time_commands();
    vk_transition_image_layout_fast(&context, cmd, tex.image.handle, fmt,
                                    VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
    vk_end_single_time_commands(cmd);

    tex.image.currentLayout = VK_IMAGE_LAYOUT_GENERAL;
    vk_create_texture_image_view(&tex, fmt, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_VIEW_TYPE_2D, 1);
    vk_create_texture_sampler(&tex);

    return tex;
}

void vk_update_texture_layer(Texture* texture, uint32_t layerIndex, const void* pixelData, VkDeviceSize size) {
    if (!texture || !pixelData || texture->image.handle == VK_NULL_HANDLE || size == 0) return;

    StagingAllocation alloc = vk_staging_allocate(size);
    safe_memcpy(alloc.mappedData, alloc.size, pixelData, (size_t)size);

    VkCommandBuffer commandBuffer = vk_begin_single_time_commands();
    vk_transition_image_layout_fast(&context, commandBuffer, texture->image.handle, texture->image.format,
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, layerIndex, 1);
    vk_copy_buffer_to_image_fast(&context, commandBuffer, alloc.buffer, alloc.offset, texture->image.handle,
                                 texture->image.width, texture->image.height, texture->image.depth, layerIndex, 1);
    vk_transition_image_layout_fast(&context, commandBuffer, texture->image.handle, texture->image.format,
                                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, layerIndex, 1);
    vk_end_single_time_commands(commandBuffer);

    vk_staging_free(&alloc);
}

void vk_update_texture_raw(Texture* texture, const void* pixelData, VkDeviceSize size) {
    vk_update_texture_layer(texture, 0, pixelData, size);
}

void vk_update_texture(Texture* texture, const PixelBuffer* buffer) {
    if (!texture || !buffer || !buffer->pixels) return;
    VkDeviceSize size = (VkDeviceSize)buffer->width * buffer->height * 4;
    vk_update_texture_raw(texture, buffer->pixels, size);
}

void vk_destroy_texture(VulkanContext* ctx, Texture* texture) {
    (void)ctx;
    if (!texture) return;
    if (texture->sampler != VK_NULL_HANDLE) {
        vkDestroySampler(g_vulkanDevice.logicalDevice, texture->sampler, NULL);
        texture->sampler = VK_NULL_HANDLE;
    }
    if (texture->imageView != VK_NULL_HANDLE) {
        vkDestroyImageView(g_vulkanDevice.logicalDevice, texture->imageView, NULL);
        texture->imageView = VK_NULL_HANDLE;
    }
    vk_destroy_image(&texture->image);
}

void vk_print_texture(const Texture* self, const char* name) {
    if (!self) return;
    LOG_INFO("=== Texture Info: %s ===", name ? name : "Unnamed");
    LOG_INFO("  ImageView  : %p", (void*)self->imageView);
    LOG_INFO("  Sampler    : %p", (void*)self->sampler);
    vk_print_image_info(&self->image, name);
}
