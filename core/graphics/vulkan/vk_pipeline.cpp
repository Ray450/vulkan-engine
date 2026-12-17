// ============================================================================
// VULKAN CORE: PIPELINES, SHADERS, DESCRIPTORS & COMMAND CONTEXTS
// ============================================================================
#include "vk_pipeline.h"
#include "vk_swapchain.h"
#include "vk_renderer.h"
#include "vk_compute.h"
#include "../../memory/safe_memory.h"

// ============================================================================
// SECTION: SHADER MODULE UTILITY
// ============================================================================
VkShaderModule vk_create_shader_module(VkDevice device, const char* code, size_t codeSize) {
    if (device == VK_NULL_HANDLE) {
        LOG_FATAL("Device is NULL!");
    }

    if (code == NULL || codeSize == 0) {
        LOG_FATAL("Invalid shader code or code size!");
    }

    if (codeSize % 4 != 0) {
        LOG_FATAL("Shader codeSize (%zu) is not a multiple of 4 (invalid SPIR-V)", 
                  codeSize);
    }
    
    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = codeSize;
    createInfo.pCode = (const uint32_t*)code;

    VkShaderModule shaderModule;
    VK_CHECK(vkCreateShaderModule(device, &createInfo, NULL, &shaderModule));

    return shaderModule;
}

// ============================================================================
// SECTION 14: PIPELINES & SHADERS
// ============================================================================
VertexLayout vertex_layout_create(uint32_t stride) {
    VertexLayout layout = {0};
    layout.stride = stride;
    layout.attributeCount = 0;
    return layout;
}

void vertex_layout_add_attribute(VertexLayout* layout, VkFormat format, uint32_t offset) {
    if (layout && layout->attributeCount < MAX_VERTEX_ATTRIBUTES) {
        layout->attributes[layout->attributeCount].format = format;
        layout->attributes[layout->attributeCount].offset = offset;
        layout->attributeCount++;
    } else {
        LOG_FATAL("Failed to add vertex attribute: Maximum attributes exceeded or layout is NULL");
    }
}

Pipeline pipeline_create(const PipelineDesc* desc) {
    if (!desc) {
        LOG_FATAL("pipeline_create: desc is NULL");
    }

    VkDevice device = g_vulkanDevice.logicalDevice;
    if (device == VK_NULL_HANDLE) {
        LOG_FATAL("pipeline_create: g_vulkanDevice.logicalDevice is VK_NULL_HANDLE");
    }

    Pipeline pipeline = {};

    // ========================================================================
    // 1. COMPUTE PIPELINE PATH
    // ========================================================================
    if (desc->compShader != NULL) {
        snprintf(pipeline.compShaderPath, sizeof(pipeline.compShaderPath), "%s", desc->compShader);

        VkDescriptorSetLayout setLayout = desc->descriptorLayout != VK_NULL_HANDLE
            ? desc->descriptorLayout
            : g_vulkanComputeDescriptor.layout;

        if (setLayout == VK_NULL_HANDLE) {
            LOG_FATAL("pipeline_create (compute): descriptorLayout is VK_NULL_HANDLE");
        }

        size_t compShaderSize = 0;
        char* compShaderCode = read_file(desc->compShader, &compShaderSize);
        if (!compShaderCode) {
            LOG_FATAL("pipeline_create: Failed to read compute shader file: %s", desc->compShader);
        }

        VkShaderModule computeShaderModule = vk_create_shader_module(device, compShaderCode, compShaderSize);

        VkPipelineShaderStageCreateInfo computeShaderStageInfo = {};
        computeShaderStageInfo.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        computeShaderStageInfo.stage  = VK_SHADER_STAGE_COMPUTE_BIT;
        computeShaderStageInfo.module = computeShaderModule;
        computeShaderStageInfo.pName  = "main";

        VkPushConstantRange pushConstant = {};
        pushConstant.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        pushConstant.offset     = 0;
        pushConstant.size       = desc->pushConstantSize
            ? desc->pushConstantSize
            : sizeof(ComputePushConstantData);

        VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
        pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount         = 1;
        pipelineLayoutInfo.pSetLayouts            = &setLayout;
        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges    = &pushConstant;

        VK_CHECK(vkCreatePipelineLayout(device, &pipelineLayoutInfo, NULL, &pipeline.pipelineLayout));

        VkComputePipelineCreateInfo pipelineInfo = {};
        pipelineInfo.sType  = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipelineInfo.stage  = computeShaderStageInfo;
        pipelineInfo.layout = pipeline.pipelineLayout;

        VK_CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &pipeline.graphicsPipeline));

        vkDestroyShaderModule(device, computeShaderModule, NULL);
        return pipeline;
    }

    // ========================================================================
    // 2. GRAPHICS PIPELINE PATH
    // ========================================================================
    if (!desc->vertShader) {
        LOG_FATAL("pipeline_create: neither compShader nor vertShader was provided");
    }

    VkDescriptorSetLayout setLayout = desc->descriptorLayout != VK_NULL_HANDLE
        ? desc->descriptorLayout
        : g_vulkanGraphicsDescriptor.layout;
    VkRenderPass renderPass = desc->renderPass != VK_NULL_HANDLE
        ? desc->renderPass
        : g_vulkanRenderPass.handle;
    VkCompareOp depthOp = desc->depthCompareOp
        ? desc->depthCompareOp
        : VK_COMPARE_OP_LESS;

    if (setLayout == VK_NULL_HANDLE || renderPass == VK_NULL_HANDLE) {
        LOG_FATAL("pipeline_create (graphics): invalid descriptorLayout (%p) or renderPass (%p)",
                  (void*)setLayout, (void*)renderPass);
    }

    snprintf(pipeline.vertShaderPath, sizeof(pipeline.vertShaderPath), "%s", desc->vertShader);
    if (desc->fragShader) {
        snprintf(pipeline.fragShaderPath, sizeof(pipeline.fragShaderPath), "%s", desc->fragShader);
    }
    pipeline.layout   = desc->layout;
    pipeline.cullMode = desc->cullMode;
    pipeline.topology = desc->topology;

    size_t vertShaderSize = 0;
    char* vertShaderCode = read_file(desc->vertShader, &vertShaderSize);
    VkShaderModule vertShaderModule = vk_create_shader_module(device, vertShaderCode, vertShaderSize);

    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage  = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertShaderModule;
    vertShaderStageInfo.pName  = "main";

    VkPipelineShaderStageCreateInfo shaderStages[2];
    uint32_t stageCount = 1;
    VkShaderModule fragShaderModule = VK_NULL_HANDLE;

    shaderStages[0] = vertShaderStageInfo;

    if (desc->fragShader != NULL) {
        size_t fragShaderSize = 0;
        char* fragShaderCode = read_file(desc->fragShader, &fragShaderSize);
        fragShaderModule = vk_create_shader_module(device, fragShaderCode, fragShaderSize);

        VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
        fragShaderStageInfo.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragShaderStageInfo.stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragShaderStageInfo.module = fragShaderModule;
        fragShaderStageInfo.pName  = "main";

        shaderStages[1] = fragShaderStageInfo;
        stageCount = 2;
    }

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkVertexInputBindingDescription bindingDescription = {};
    VkVertexInputAttributeDescription attributeDescriptions[MAX_VERTEX_ATTRIBUTES];

    if (desc->layout != NULL) {
        bindingDescription.binding   = 0;
        bindingDescription.stride    = desc->layout->stride;
        bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        for (uint32_t i = 0; i < desc->layout->attributeCount; i++) {
            attributeDescriptions[i].binding  = 0;
            attributeDescriptions[i].location = i;
            attributeDescriptions[i].format   = desc->layout->attributes[i].format;
            attributeDescriptions[i].offset   = desc->layout->attributes[i].offset;
        }

        vertexInputInfo.vertexBindingDescriptionCount   = 1;
        vertexInputInfo.vertexAttributeDescriptionCount = desc->layout->attributeCount;
        vertexInputInfo.pVertexBindingDescriptions      = &bindingDescription;
        vertexInputInfo.pVertexAttributeDescriptions    = attributeDescriptions;
    }

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology               = desc->topology;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount  = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable        = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode             = desc->polygonMode;
    rasterizer.lineWidth               = 1.0f;
    rasterizer.cullMode                = desc->cullMode;
    rasterizer.frontFace               = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    if (desc->depthBiasEnable || desc->fragShader == NULL) {
        rasterizer.depthBiasEnable         = VK_TRUE;
        rasterizer.depthBiasConstantFactor = desc->depthBiasConstant != 0.0f ? desc->depthBiasConstant : 1.25f;
        rasterizer.depthBiasSlopeFactor    = desc->depthBiasSlope != 0.0f    ? desc->depthBiasSlope    : 1.75f;
    } else {
        rasterizer.depthBiasEnable = VK_FALSE;
    }

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable  = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable       = desc->depthTestDisable  ? VK_FALSE : VK_TRUE;
    depthStencil.depthWriteEnable      = desc->depthWriteDisable ? VK_FALSE : VK_TRUE;
    depthStencil.depthCompareOp        = depthOp;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.stencilTestEnable     = VK_FALSE;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask      = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable         = desc->blendEnable ? VK_TRUE : VK_FALSE;
    colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    colorBlendAttachment.colorBlendOp        = VK_BLEND_OP_ADD;
    colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    colorBlendAttachment.alphaBlendOp        = VK_BLEND_OP_ADD;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType         = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp       = VK_LOGIC_OP_COPY;
    if (desc->fragShader != NULL) {
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments    = &colorBlendAttachment;
    } else {
        colorBlending.attachmentCount = 0;
        colorBlending.pAttachments    = NULL;
    }

    VkDynamicState dynamicStates[3] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_CULL_MODE
    };
    
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 3;
    dynamicState.pDynamicStates    = dynamicStates;

    VkPushConstantRange pushConstantRange = {};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushConstantRange.offset     = 0;
    pushConstantRange.size       = desc->pushConstantSize
        ? desc->pushConstantSize
        : sizeof(PushConstantData);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount         = 1;
    pipelineLayoutInfo.pSetLayouts            = &setLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

    VK_CHECK(vkCreatePipelineLayout(device, &pipelineLayoutInfo, NULL, &pipeline.pipelineLayout));

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount          = stageCount;
    pipelineInfo.pStages             = shaderStages;
    pipelineInfo.pVertexInputState   = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState      = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState   = &multisampling;
    pipelineInfo.pDepthStencilState  = &depthStencil;
    pipelineInfo.pColorBlendState    = &colorBlending;
    pipelineInfo.pDynamicState       = &dynamicState;
    pipelineInfo.layout              = pipeline.pipelineLayout;
    pipelineInfo.renderPass          = renderPass;
    pipelineInfo.subpass             = 0;
    pipelineInfo.basePipelineHandle  = VK_NULL_HANDLE;

    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &pipeline.graphicsPipeline));

    if (fragShaderModule != VK_NULL_HANDLE) {
        vkDestroyShaderModule(device, fragShaderModule, NULL);
    }
    vkDestroyShaderModule(device, vertShaderModule, NULL);

    return pipeline;
}

void vk_cleanup_pipeline(VkDevice device, Pipeline* pipeline) {
    if (pipeline->graphicsPipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(device, pipeline->graphicsPipeline, NULL);
        pipeline->graphicsPipeline = VK_NULL_HANDLE;
    }
    if (pipeline->pipelineLayout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device, pipeline->pipelineLayout, NULL);
        pipeline->pipelineLayout = VK_NULL_HANDLE;
    }
}

void vk_print_pipeline_info(const Pipeline* pipeline, const char* name) {
    if (!pipeline) return;
    LOG_INFO("=== Pipeline Info: %s ===", name ? name : "Unnamed");
    LOG_INFO("  Pipeline Handle : %p", (void*)pipeline->graphicsPipeline);
    LOG_INFO("  Layout Handle   : %p", (void*)pipeline->pipelineLayout);
    if (pipeline->vertShaderPath[0] != '\0') LOG_INFO("  Vert Shader     : %s", pipeline->vertShaderPath);
    if (pipeline->fragShaderPath[0] != '\0') LOG_INFO("  Frag Shader     : %s", pipeline->fragShaderPath);
    if (pipeline->compShaderPath[0] != '\0') LOG_INFO("  Comp Shader     : %s", pipeline->compShaderPath);
}
