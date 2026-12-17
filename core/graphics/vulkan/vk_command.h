#ifndef VK_COMMAND_H
#define VK_COMMAND_H

#include "vk_core.h"

typedef struct {
    VkSemaphore imageAvailableSemaphores[MAX_FRAMES_IN_FLIGHT];
    VkSemaphore renderFinishedSemaphores[MAX_SWAPCHAIN_IMAGES];
    VkFence inFlightFences[MAX_FRAMES_IN_FLIGHT];
    
    VkSemaphore computeImageAvailableSemaphores[MAX_FRAMES_IN_FLIGHT];
    VkSemaphore computeFinishedSemaphores[MAX_FRAMES_IN_FLIGHT];
    VkFence computeInFlightFences[MAX_FRAMES_IN_FLIGHT];
    
    VkFence singleTimeFence;
    uint32_t currentFrame;
} VulkanSync;

typedef struct {
    VkCommandPool pool;
    VkCommandBuffer buffers[MAX_FRAMES_IN_FLIGHT];
    uint32_t familyIndex;
} VulkanCommandContext;

extern VulkanSync g_vulkanSync;
extern VulkanCommandContext g_vulkanGraphicsCommand;
extern VulkanCommandContext g_vulkanComputeCommand;

// --- Synchronization ---
void vk_create_sync_objects(VulkanSync* syncState, VkDevice device, size_t maxFramesInFlight);
void vk_destroy_sync_objects(VulkanSync* syncState, VkDevice device, size_t maxFramesInFlight);
void vk_print_sync_info(const VulkanSync* syncState);

// --- Command Pools & Buffers ---
void vk_create_command_context(VkDevice device, uint32_t queueFamilyIndex, VulkanCommandContext* outContext);
void vk_destroy_command_context(VkDevice device, VulkanCommandContext* context);
void vk_print_command_context_info(const VulkanCommandContext* context, const char* name);

// --- Single-Time Commands ---
VkCommandBuffer vk_begin_single_time_commands();
void vk_end_single_time_commands(VkCommandBuffer commandBuffer);

// --- Command Recording ---
void vk_cmd_set_viewport(VkCommandBuffer cmd, float x, float y, float width, float height, float minDepth, float maxDepth);
void vk_cmd_begin(VkCommandBuffer cmd);
void vk_cmd_end(VkCommandBuffer cmd);
void vk_cmd_begin_render_pass(VkCommandBuffer cmd, VkRenderPass renderPass, VkFramebuffer framebuffer, VkExtent2D extent, const VkClearValue* clearValues, uint32_t clearValueCount);
void vk_cmd_end_render_pass(VkCommandBuffer cmd);
void vk_cmd_bind_pipeline(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipeline pipeline);
void vk_cmd_set_cull_mode(VkCommandBuffer cmd, VkCullModeFlags cullMode);
void vk_cmd_bind_descriptor_sets(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint,
                                 VkPipelineLayout layout, uint32_t firstSet,
                                 uint32_t descriptorSetCount, const VkDescriptorSet* pDescriptorSets,
                                 uint32_t dynamicOffsetCount, const uint32_t* pDynamicOffsets);
void vk_cmd_bind_vertex_buffers(VkCommandBuffer cmd, uint32_t firstBinding, uint32_t bindingCount,
                                const VkBuffer* pBuffers, const VkDeviceSize* pOffsets);
void vk_cmd_bind_index_buffer(VkCommandBuffer cmd, VkBuffer buffer, VkDeviceSize offset, VkIndexType indexType);
void vk_cmd_push_constants(VkCommandBuffer cmd, VkPipelineLayout layout,
                           VkShaderStageFlags stageFlags, uint32_t offset,
                           uint32_t size, const void* pValues);
void vk_cmd_draw_indexed(VkCommandBuffer cmd, uint32_t indexCount, uint32_t instanceCount,
                         uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance);
void vk_cmd_draw(VkCommandBuffer cmd, uint32_t vertexCount, uint32_t instanceCount,
                 uint32_t firstVertex, uint32_t firstInstance);
void vk_cmd_dispatch(VkCommandBuffer cmd, uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ);
void vk_cmd_compute_barrier(VkCommandBuffer cmd);

#endif // VK_COMMAND_H
