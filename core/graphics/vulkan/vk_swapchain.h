#ifndef VK_SWAPCHAIN_H
#define VK_SWAPCHAIN_H

#include "vk_core.h"
#include "vk_image.h"
#include "vk_command.h"

typedef struct {
    VkSwapchainKHR handle;
    VulkanImage images[MAX_SWAPCHAIN_IMAGES];
    VkImageView imageViews[MAX_SWAPCHAIN_IMAGES];
    VkFormat imageFormat;
    VkExtent2D extent;
    VkFramebuffer framebuffers[MAX_SWAPCHAIN_IMAGES];
    size_t imageCount;
    uint32_t currentImageIndex;
    bool vsyncEnabled;
} VulkanSwapchain;

typedef struct {
    VkRenderPass handle;
    VulkanImage depthImage;
    VkImageView depthImageView;
} VulkanRenderPass;

extern VulkanSwapchain g_vulkanSwapchain;
extern VulkanRenderPass g_vulkanRenderPass;

// --- Swapchain & Presentation ---
void vk_create_swap_chain(VulkanSwapchain* swapChainState, VkSurfaceKHR surface, VkPhysicalDevice physicalDevice, VkDevice device, void* window);
void vk_set_vsync(bool enable);
void vk_create_image_views(VulkanSwapchain* swapChainState, VkDevice device);
uint32_t vk_acquire_next_image();
VkCommandBuffer vk_acquire_graphics_command();
void vk_submit_graphics(VkCommandBuffer cmd);
int vk_get_width();
int vk_get_height();
void vk_present_image(uint32_t imageIndex);
void vk_recreate_swap_chain();
void vk_cleanup_swap_chain();
void vk_print_swapchain_info(const VulkanSwapchain* swapchain);

// --- RenderPass & Framebuffers ---
void vk_create_render_pass(VulkanRenderPass* renderPassState, VkDevice device, VkPhysicalDevice physicalDevice, VkFormat swapChainImageFormat);
void vk_create_depth_resources(VulkanRenderPass* renderPassState, VkDevice device, VkPhysicalDevice physicalDevice, VkExtent2D swapChainExtent);
void vk_create_framebuffers(VkDevice device, VkRenderPass renderPass, VkImageView* swapChainImageViews, VkImageView depthImageView, VkFramebuffer* swapChainFramebuffers, VkExtent2D swapChainExtent, uint32_t imageCount);
void vk_destroy_render_pass(VulkanRenderPass* renderPassState, VkDevice device);

#endif // VK_SWAPCHAIN_H
