#ifndef VK_SCREENSHOT_H
#define VK_SCREENSHOT_H

#include "vk_swapchain.h"
#include "vk_buffer.h"
#include "vk_command.h"
#include "file_utils.h"

#ifdef __cplusplus
extern "C" {
#endif

void vk_take_screenshot(uint32_t imageIndex, const char* filename);

#ifdef __cplusplus
}
#endif

#endif // VK_SCREENSHOT_H
