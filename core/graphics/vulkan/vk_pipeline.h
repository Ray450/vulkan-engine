#ifndef VK_PIPELINE_H
#define VK_PIPELINE_H

#include "vk_core.h"
#include "file_utils.h"

#define PUSH_FLAG_UNLIT       0u
#define PUSH_FLAG_LIT         (1u << 0)
#define PUSH_FLAG_SHADOW_PASS (1u << 1)

typedef struct {
    uint32_t flags;
    uint32_t padding[3];
} PushConstantData;

typedef struct {
    uint32_t numInputs;
    uint32_t padding[3];
} ComputePushConstantData;

typedef struct {
    VkFormat format;
    uint32_t offset;
} VertexAttributeDef;

typedef struct {
    uint32_t stride;
    uint32_t attributeCount;
    VertexAttributeDef attributes[MAX_VERTEX_ATTRIBUTES];
} VertexLayout;

typedef struct PipelineDesc {
    // Shaders (set compShader for Compute, or vertShader/fragShader for Graphics)
    const char*           vertShader;
    const char*           fragShader;          // NULL for depth-only / shadow pass
    const char*           compShader;          // If set, creates a Compute pipeline

    // Layout & Pass (optional — auto-defaults if NULL / VK_NULL_HANDLE)
    VertexLayout*         layout;              // NULL for vertex-less shaders
    VkDescriptorSetLayout descriptorLayout;    // Defaults to g_vulkanGraphicsDescriptor.layout or g_vulkanComputeDescriptor.layout
    VkRenderPass          renderPass;          // Defaults to g_vulkanRenderPass.handle

    // Graphics pipeline state
    VkPrimitiveTopology   topology;            // VK_PRIMITIVE_TOPOLOGY_*
    VkCullModeFlags       cullMode;            // 0 = VK_CULL_MODE_NONE
    VkPolygonMode         polygonMode;         // 0 = VK_POLYGON_MODE_FILL
    VkCompareOp           depthCompareOp;      // 0 defaults to VK_COMPARE_OP_LESS
    bool                  depthTestDisable;    // false = depth test enabled
    bool                  depthWriteDisable;   // false = depth write enabled
    bool                  blendEnable;         // false = blending disabled
    bool                  depthBiasEnable;     // false = no depth bias
    float                 depthBiasConstant;   // 0 defaults to 1.25f when depthBiasEnable is true
    float                 depthBiasSlope;      // 0 defaults to 1.75f when depthBiasEnable is true
    uint32_t              pushConstantSize;    // 0 defaults to sizeof(PushConstantData) or sizeof(ComputePushConstantData)
} PipelineDesc;

typedef struct Pipeline {
    VkPipelineLayout    pipelineLayout;
    VkPipeline          graphicsPipeline;
    VertexLayout*       layout;
    VkCullModeFlags     cullMode;
    VkPrimitiveTopology topology;
    char                vertShaderPath[256];
    char                fragShaderPath[256];
    char                compShaderPath[256];
} Pipeline;

VkShaderModule vk_create_shader_module(VkDevice device, const char* code, size_t codeSize);
VertexLayout vertex_layout_create(uint32_t stride);
void vertex_layout_add_attribute(VertexLayout* layout, VkFormat format, uint32_t offset);

Pipeline pipeline_create(const PipelineDesc* desc);
#ifdef __cplusplus
inline Pipeline pipeline_create(const PipelineDesc& desc) {
    return pipeline_create(&desc);
}
#endif

void vk_cleanup_pipeline(VkDevice device, Pipeline* pipeline);
void vk_print_pipeline_info(const Pipeline* pipeline, const char* name);

#endif // VK_PIPELINE_H
