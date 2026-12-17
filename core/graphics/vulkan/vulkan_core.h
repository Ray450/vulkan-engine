#ifndef VULKAN_CORE_H
#define VULKAN_CORE_H

// ============================================================================
// UMBRELLA HEADER: MODULAR VULKAN SUBSYSTEM (DAG ORDER)
// ============================================================================

#include <limits.h>
#include <time.h>

// Layer 1: Core, Hardware & File I/O
#include "file_utils.h"
#include "vk_device.h"
#include "vk_core.h"

// Layer 2: Command, Sync & Staging
#include "vk_command.h"
#include "vk_staging_buffer.h"

// Layer 3: Base GPU Primitives
#include "vk_buffer.h"
#include "vk_image.h"
#include "vk_pipeline.h"

// Layer 4: Typed Resources & Swapchain
#include "vk_vertex_buffer.h"
#include "vk_index_buffer.h"
#include "vk_uniform_buffer.h"
#include "vk_instance_buffer.h"
#include "vk_texture.h"
#include "vk_descriptor.h"
#include "vk_swapchain.h"

// Layer 5: High-Level Subsystems
#include "vk_compute.h"
#include "vk_shadow_map.h"
#include "vk_screenshot.h"
#include "vk_renderer.h"
#include "vk_compute_raytrace.h"

#endif // VULKAN_CORE_H
