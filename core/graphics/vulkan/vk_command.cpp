// ============================================================================
// VULKAN CORE: COMMAND POOLS, COMMAND BUFFERS, SYNC & COMMAND RECORDING
// ============================================================================
#include "vk_command.h"

VulkanCommandContext g_vulkanGraphicsCommand = { VK_NULL_HANDLE, {} };
VulkanCommandContext g_vulkanComputeCommand = { VK_NULL_HANDLE, {} };
VulkanSync g_vulkanSync = {0};

// ============================================================================
// COMMAND CONTEXT & POOL ALLOCATION
// ============================================================================

void vk_create_command_context(VkDevice device, uint32_t queueFamilyIndex, VulkanCommandContext* outContext) {
    outContext->familyIndex = queueFamilyIndex;

    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamilyIndex;

    if (vkCreateCommandPool(device, &poolInfo, NULL, &outContext->pool) != VK_SUCCESS) {
        LOG_FATAL("failed to create command pool!");
    }

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = outContext->pool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = MAX_FRAMES_IN_FLIGHT;

    VK_CHECK(vkAllocateCommandBuffers(device, &allocInfo, outContext->buffers));
}

void vk_print_command_context_info(const VulkanCommandContext* context, const char* name) {
    if (!context) return;
    LOG_INFO("=== Command Context: %s ===", name ? name : "Unnamed");
    LOG_INFO("  Command Pool       : %p", (void*)context->pool);
    LOG_INFO("  Queue Family Index : %u", context->familyIndex);
    LOG_INFO("  Allocated Buffers  : %u", MAX_FRAMES_IN_FLIGHT);
}

// ============================================================================
// SINGLE-TIME COMMANDS (GPU-GPU / CPU-GPU SYNCHRONOUS TRANSFERS)
// ============================================================================

VkCommandBuffer vk_begin_single_time_commands() {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = g_vulkanGraphicsCommand.pool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    VK_CHECK(vkAllocateCommandBuffers(g_vulkanDevice.logicalDevice, &allocInfo, &commandBuffer));
    
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VK_CHECK(vkBeginCommandBuffer(commandBuffer, &beginInfo));
    return commandBuffer;
}

void vk_end_single_time_commands(VkCommandBuffer commandBuffer) {
    VK_CHECK(vkEndCommandBuffer(commandBuffer));
    
    // Reset the fence before using it
    VK_CHECK(vkResetFences(g_vulkanDevice.logicalDevice, 1, &g_vulkanSync.singleTimeFence));
    
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;
    
    // Submit with your pre-allocated fence
    VK_CHECK(vkQueueSubmit(g_vulkanDevice.graphicsQueue, 1, &submitInfo, g_vulkanSync.singleTimeFence));
    
    // Wait for the fence instead of queue idle
    VK_CHECK(vkWaitForFences(g_vulkanDevice.logicalDevice, 1, &g_vulkanSync.singleTimeFence, VK_TRUE, UINT64_MAX));
    
    vkFreeCommandBuffers(g_vulkanDevice.logicalDevice, g_vulkanGraphicsCommand.pool, 1, &commandBuffer);
}

// ============================================================================
// DYNAMIC VIEWPORT & SCISSOR RECORDING
// ============================================================================

void vk_cmd_set_viewport(VkCommandBuffer cmd, float x, float y, float width, float height, float minDepth, float maxDepth) {
    VkViewport viewport;
    viewport.x = x;
    viewport.y = y;
    viewport.width = width;
    viewport.height = height;
    viewport.minDepth = minDepth;
    viewport.maxDepth = maxDepth;

    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor;
    scissor.offset = {(int32_t)x, (int32_t)y};
    scissor.extent = {(uint32_t)width, (uint32_t)height};
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

// ============================================================================
// COMMAND BUFFER LIFECYCLE RECORDING
// ============================================================================

void vk_cmd_begin(VkCommandBuffer cmd) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    VK_CHECK(vkBeginCommandBuffer(cmd, &beginInfo));
}

void vk_cmd_end(VkCommandBuffer cmd) {
    VK_CHECK(vkEndCommandBuffer(cmd));
}

// ============================================================================
// RENDER PASS RECORDING
// ============================================================================

void vk_cmd_begin_render_pass(VkCommandBuffer cmd, VkRenderPass renderPass, 
                              VkFramebuffer framebuffer, VkExtent2D extent, 
                              const VkClearValue* clearValues, uint32_t clearValueCount) 
{
    VkRenderPassBeginInfo rpInfo{};
    rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpInfo.renderPass = renderPass;
    rpInfo.framebuffer = framebuffer;
    rpInfo.renderArea.offset = {0, 0};
    rpInfo.renderArea.extent = extent;
    rpInfo.clearValueCount = clearValueCount;
    rpInfo.pClearValues = clearValues;

    vkCmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);
}

void vk_cmd_end_render_pass(VkCommandBuffer cmd) {
    vkCmdEndRenderPass(cmd);
}

// ============================================================================
// PIPELINE, DESCRIPTOR & BUFFER BINDING COMMANDS
// ============================================================================

void vk_cmd_bind_pipeline(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipeline pipeline) {
    vkCmdBindPipeline(cmd, bindPoint, pipeline);
}

void vk_cmd_set_cull_mode(VkCommandBuffer cmd, VkCullModeFlags cullMode) {
    vkCmdSetCullMode(cmd, cullMode);
}

void vk_cmd_bind_descriptor_sets(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint,
                                 VkPipelineLayout layout, uint32_t firstSet,
                                 uint32_t descriptorSetCount, const VkDescriptorSet* pDescriptorSets,
                                 uint32_t dynamicOffsetCount, const uint32_t* pDynamicOffsets)
{
    vkCmdBindDescriptorSets(cmd, bindPoint, layout, firstSet, descriptorSetCount, pDescriptorSets, dynamicOffsetCount, pDynamicOffsets);
}

void vk_cmd_bind_vertex_buffers(VkCommandBuffer cmd, uint32_t firstBinding, uint32_t bindingCount,
                                const VkBuffer* pBuffers, const VkDeviceSize* pOffsets)
{
    vkCmdBindVertexBuffers(cmd, firstBinding, bindingCount, pBuffers, pOffsets);
}

void vk_cmd_bind_index_buffer(VkCommandBuffer cmd, VkBuffer buffer, VkDeviceSize offset, VkIndexType indexType) {
    vkCmdBindIndexBuffer(cmd, buffer, offset, indexType);
}

void vk_cmd_push_constants(VkCommandBuffer cmd, VkPipelineLayout layout,
                           VkShaderStageFlags stageFlags, uint32_t offset,
                           uint32_t size, const void* pValues)
{
    vkCmdPushConstants(cmd, layout, stageFlags, offset, size, pValues);
}

void vk_cmd_draw_indexed(VkCommandBuffer cmd, uint32_t indexCount, uint32_t instanceCount,
                         uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
{
    vkCmdDrawIndexed(cmd, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
}

void vk_cmd_draw(VkCommandBuffer cmd, uint32_t vertexCount, uint32_t instanceCount,
                 uint32_t firstVertex, uint32_t firstInstance)
{
    vkCmdDraw(cmd, vertexCount, instanceCount, firstVertex, firstInstance);
}

void vk_cmd_dispatch(VkCommandBuffer cmd, uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ)
{
    vkCmdDispatch(cmd, groupCountX, groupCountY, groupCountZ);
}

void vk_cmd_compute_barrier(VkCommandBuffer cmd)
{
    VkMemoryBarrier barrier = {};
    barrier.sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;

    vkCmdPipelineBarrier(
        cmd,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        0,
        1, &barrier,
        0, NULL,
        0, NULL
    );
}

// ============================================================================
// COMMAND CONTEXT CLEANUP
// ============================================================================

void vk_destroy_command_context(VkDevice device, VulkanCommandContext* context) {
    if (!context || context->pool == VK_NULL_HANDLE) return;
    vkDestroyCommandPool(device, context->pool, NULL);
    context->pool = VK_NULL_HANDLE;
}

// ============================================================================
// SYNCHRONIZATION
// ============================================================================

void vk_create_sync_objects(VulkanSync* syncState, VkDevice device, size_t maxFramesInFlight) {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (size_t i = 0; i < maxFramesInFlight; i++) {
        // Graphics sync objects
        if (vkCreateSemaphore(device, &semaphoreInfo, NULL, &syncState->imageAvailableSemaphores[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create imageAvailableSemaphore %zu", i);
        }
        if (vkCreateFence(device, &fenceInfo, NULL, &syncState->inFlightFences[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create inFlightFence %zu", i);
        }
        
        // Compute sync objects
        if (vkCreateSemaphore(device, &semaphoreInfo, NULL, &syncState->computeImageAvailableSemaphores[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create computeImageAvailableSemaphore %zu", i);
        }
        if (vkCreateSemaphore(device, &semaphoreInfo, NULL, &syncState->computeFinishedSemaphores[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create computeFinishedSemaphore %zu", i);
        }
        if (vkCreateFence(device, &fenceInfo, NULL, &syncState->computeInFlightFences[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create computeInFlightFence %zu", i);
        }
    }

    // Per-swapchain-image present semaphores (prevents reuse while swapchain presentation is still pending)
    for (size_t i = 0; i < MAX_SWAPCHAIN_IMAGES; i++) {
        if (vkCreateSemaphore(device, &semaphoreInfo, NULL, &syncState->renderFinishedSemaphores[i]) != VK_SUCCESS) {
            LOG_FATAL("Failed to create renderFinishedSemaphore %zu", i);
        }
    }
    
    // Single time command fence
    VkFenceCreateInfo singleTimeFenceInfo{};
    singleTimeFenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (vkCreateFence(device, &singleTimeFenceInfo, NULL, &syncState->singleTimeFence) != VK_SUCCESS) {
        LOG_FATAL("Failed to create singleTimeFence");
    }
}

void vk_destroy_sync_objects(VulkanSync* syncState, VkDevice device, size_t maxFramesInFlight) {
    for (size_t i = 0; i < MAX_SWAPCHAIN_IMAGES; i++) {
        vkDestroySemaphore(device, syncState->renderFinishedSemaphores[i], NULL);
    }
    for (size_t i = 0; i < maxFramesInFlight; i++) {
        vkDestroySemaphore(device, syncState->imageAvailableSemaphores[i], NULL);
        vkDestroyFence(device, syncState->inFlightFences[i], NULL);
        
        vkDestroySemaphore(device, syncState->computeFinishedSemaphores[i], NULL);
        vkDestroySemaphore(device, syncState->computeImageAvailableSemaphores[i], NULL);
        vkDestroyFence(device, syncState->computeInFlightFences[i], NULL);
    }
    vkDestroyFence(device, syncState->singleTimeFence, NULL);
}

void vk_print_sync_info(const VulkanSync* syncState) {
    if (!syncState) return;
    LOG_INFO("=== Sync Info ===");
    LOG_INFO("  Current Frame : %u", syncState->currentFrame);
    LOG_INFO("  Max Frames    : %u", MAX_FRAMES_IN_FLIGHT);
}



