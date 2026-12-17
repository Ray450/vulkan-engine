// ============================================================================
// VULKAN CORE: SHADOW MAP SUBSYSTEM (DEPTH RENDER PASS + SAMPLED DEPTH MAP)
// ============================================================================
#include "vk_shadow_map.h"
#include <string.h>

ShadowMap shadow_map_create(uint32_t width, uint32_t height) {
    ShadowMap sm = {};
    if (width == 0 || height == 0) {
        LOG_FATAL("shadow_map_create: Invalid dimensions (%ux%u)", width, height);
    }

    sm.width  = width;
    sm.height = height;

    VkFormat depthFormat = vk_find_depth_format(g_vulkanDevice.physicalDevice);
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        LOG_FATAL("shadow_map_create: Failed to find supported depth format");
    }

    // 1. Depth image with sampled bit
    vk_create_image(
        VK_IMAGE_TYPE_2D,
        sm.width, sm.height, 1, 1,
        depthFormat, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        &sm.depthTexture.image,
        0);

    // 2. Depth image view
    sm.depthTexture.imageView = vk_create_image_view(
        sm.depthTexture.image.handle,
        depthFormat,
        VK_IMAGE_ASPECT_DEPTH_BIT,
        VK_IMAGE_VIEW_TYPE_2D,
        1);

    // 3. Border-clamp sampler (opaque white outside frustum = unshadowed)
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter               = VK_FILTER_LINEAR;
    samplerInfo.minFilter               = VK_FILTER_LINEAR;
    samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.borderColor             = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    samplerInfo.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable           = VK_FALSE;
    VK_CHECK(vkCreateSampler(g_vulkanDevice.logicalDevice, &samplerInfo, NULL, &sm.depthTexture.sampler));

    // 4. Depth-only render pass
    VkAttachmentDescription depthAttachment{};
    depthAttachment.format         = depthFormat;
    depthAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
    depthAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout    = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference depthRef{};
    depthRef.attachment = 0;
    depthRef.layout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount    = 0;
    subpass.pColorAttachments       = NULL;
    subpass.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dependencies[2] = {};
    dependencies[0].srcSubpass      = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass      = 0;
    dependencies[0].srcStageMask    = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[0].dstStageMask    = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependencies[0].srcAccessMask   = VK_ACCESS_SHADER_READ_BIT;
    dependencies[0].dstAccessMask   = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    dependencies[1].srcSubpass      = 0;
    dependencies[1].dstSubpass      = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask    = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependencies[1].dstStageMask    = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[1].srcAccessMask   = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstAccessMask   = VK_ACCESS_SHADER_READ_BIT;
    dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    VkRenderPassCreateInfo rpInfo{};
    rpInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpInfo.attachmentCount = 1;
    rpInfo.pAttachments    = &depthAttachment;
    rpInfo.subpassCount    = 1;
    rpInfo.pSubpasses      = &subpass;
    rpInfo.dependencyCount = 2;
    rpInfo.pDependencies   = dependencies;
    VK_CHECK(vkCreateRenderPass(g_vulkanDevice.logicalDevice, &rpInfo, NULL, &sm.renderPass));

    // 5. Framebuffer
    VkFramebufferCreateInfo fbInfo{};
    fbInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbInfo.renderPass      = sm.renderPass;
    fbInfo.attachmentCount = 1;
    fbInfo.pAttachments    = &sm.depthTexture.imageView;
    fbInfo.width           = sm.width;
    fbInfo.height          = sm.height;
    fbInfo.layers          = 1;
    VK_CHECK(vkCreateFramebuffer(g_vulkanDevice.logicalDevice, &fbInfo, NULL, &sm.framebuffer));

    LOG_INFO("ShadowMap created successfully (%ux%u).", sm.width, sm.height);
    return sm;
}

void shadow_map_begin_pass(const ShadowMap* sm, VkCommandBuffer cmd) {
    if (!sm || sm->renderPass == VK_NULL_HANDLE || sm->framebuffer == VK_NULL_HANDLE) return;
    VkClearValue clear = { .depthStencil = { 1.0f, 0 } };
    VkExtent2D extent  = { sm->width, sm->height };
    vk_cmd_begin_render_pass(cmd, sm->renderPass, sm->framebuffer, extent, &clear, 1);
    vk_cmd_set_viewport(cmd, 0.0f, 0.0f, (float)sm->width, (float)sm->height, 0.0f, 1.0f);
}

void shadow_map_end_pass(VkCommandBuffer cmd) {
    vk_cmd_end_render_pass(cmd);
}

void shadow_map_destroy(ShadowMap* sm) {
    if (!sm) return;
    if (sm->framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(g_vulkanDevice.logicalDevice, sm->framebuffer, NULL);
        sm->framebuffer = VK_NULL_HANDLE;
    }
    if (sm->renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(g_vulkanDevice.logicalDevice, sm->renderPass, NULL);
        sm->renderPass = VK_NULL_HANDLE;
    }
    vk_destroy_texture(&context, &sm->depthTexture);
    memset(sm, 0, sizeof(ShadowMap));
}
