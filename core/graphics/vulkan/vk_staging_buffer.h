#ifndef VK_STAGING_BUFFER_H
#define VK_STAGING_BUFFER_H

#include "vk_core.h"

typedef struct {
    VkBuffer buffer;
    VkDeviceSize offset;
    VkDeviceSize size;
    void* mappedData;
    bool is_temporary;
    VkDeviceMemory temp_memory;
} StagingAllocation;

#ifdef __cplusplus
extern "C" {
#endif

void vk_staging_init(VkDeviceSize poolSize);
void vk_staging_print_usage();
void vk_staging_cleanup();
StagingAllocation vk_staging_allocate(VkDeviceSize size);
void vk_staging_free(StagingAllocation* allocation);

#ifdef __cplusplus
}
#endif

#endif // VK_STAGING_BUFFER_H
