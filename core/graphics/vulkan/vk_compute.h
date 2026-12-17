#ifndef VK_COMPUTE_H
#define VK_COMPUTE_H

#include "vk_core.h"
#include "vk_command.h"
#include "vk_buffer.h"
#include "vk_descriptor.h"
#include "vk_pipeline.h"

typedef struct ComputeObjectDesc {
    Pipeline*                pipeline;          // Shared external pipeline (optional if compShader is set)
    const char*              compShader;        // Auto-creates an owned pipeline if pipeline == NULL
    VkDescriptorSetLayout    descriptorLayout;  // Auto-created from bindings if VK_NULL_HANDLE
    uint32_t                 pushConstantSize;  // 0 defaults to sizeof(ComputePushConstantData) (up to 128 bytes)
    size_t                   inputSize;         // Self-owned binding 0 SSBO (when bindings == NULL)
    size_t                   outputSize;        // Self-owned binding 1 SSBO (when bindings == NULL)
    const DescriptorBinding* bindings;          // External N-buffer bindings
    uint32_t                 bindingCount;
    uint32_t                 dispatchX;
    uint32_t                 dispatchY;
    uint32_t                 dispatchZ;
} ComputeObjectDesc;

typedef struct ComputeObject {
    Pipeline*             pipeline;
    Pipeline              ownedPipeline;
    bool                  ownsPipeline;
    VkDescriptorSetLayout ownedDescriptorLayout;
    DescriptorState       descriptors;
    VulkanBuffer          inputBuffers[MAX_FRAMES_IN_FLIGHT];
    VulkanBuffer          outputBuffers[MAX_FRAMES_IN_FLIGHT];
    union {
        ComputePushConstantData pushConstants;
        uint8_t                 pushConstantBytes[128];
    };
    uint32_t              pushConstantSize;
    uint32_t              dispatchCountX;
    uint32_t              dispatchCountY;
    uint32_t              dispatchCountZ;
    size_t                inputSize;
    size_t                outputSize;
    bool                  isInitialized;
} ComputeObject;

extern VulkanDescriptor g_vulkanComputeDescriptor;

void init_compute_resources();
void cleanup_compute();

ComputeObject compute_object_create(const ComputeObjectDesc* desc);
#ifdef __cplusplus
inline ComputeObject compute_object_create(const ComputeObjectDesc& desc) {
    return compute_object_create(&desc);
}
#endif
void compute_object_set_push_constants(ComputeObject* obj, const void* data, uint32_t size);
void compute_object_bind(ComputeObject* obj, VkCommandBuffer cmd, Pipeline* overridePipeline);
void compute_object_dispatch(const ComputeObject* obj, VkCommandBuffer cmd, uint32_t groupX, uint32_t groupY, uint32_t groupZ);
void compute_object_destroy(ComputeObject* obj);

void update_compute_input(ComputeObject* object, const void* inputData, size_t dataSize, size_t offset);
VkCommandBuffer vk_acquire_compute_command();
void vk_submit_compute(VkCommandBuffer cmd);
void begin_compute();
void end_compute();
void submit_compute();
void* get_compute_output(ComputeObject* object);
void* get_compute_input(ComputeObject* object);
void wait_for_compute_completion(VulkanContext* context, uint32_t frameIndex);
void save_compute_output_to_csv(ComputeObject* object, const char* path, size_t numElements, size_t elementsPerRow);

#endif // VK_COMPUTE_H
