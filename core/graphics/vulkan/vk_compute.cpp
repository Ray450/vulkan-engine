// ============================================================================
// VULKAN CORE: COMPUTE SUBSYSTEM & DISPATCH
// ============================================================================
#include "vk_compute.h"
#include "../../memory/safe_memory.h"

VulkanDescriptor g_vulkanComputeDescriptor = { VK_NULL_HANDLE };
static bool s_createdHeadlessFences = false;

// ============================================================================
// SECTION 15: COMPUTE SUBSYSTEM LIFECYCLE
// ============================================================================
void init_compute_resources() {
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_vulkanDevice.physicalDevice, &queueFamilyCount, NULL);
    VkQueueFamilyProperties queueProps[16];
    if (queueFamilyCount > 16) {
        LOG_WARN("init_compute_resources: device reported %u queue families; clamping to 16.", queueFamilyCount);
        queueFamilyCount = 16;
    }
    vkGetPhysicalDeviceQueueFamilyProperties(g_vulkanDevice.physicalDevice, &queueFamilyCount, queueProps);

    uint32_t computeFamilyIndex = UINT32_MAX;
    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        if (queueProps[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
            computeFamilyIndex = i;
            break;
        }
    }
    if (computeFamilyIndex == UINT32_MAX) {
        LOG_FATAL("init_compute_resources: no compute queue family found on selected device.");
    }

    vk_create_command_context(g_vulkanDevice.logicalDevice, computeFamilyIndex, &g_vulkanComputeCommand);

    VkDescriptorSetLayoutBinding bindings[2] = {};
    for (int i = 0; i < 2; i++) {
        bindings[i].binding         = i;
        bindings[i].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags      = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    vk_create_descriptor_set_layout(&g_vulkanComputeDescriptor, g_vulkanDevice.logicalDevice, bindings, 2);

    if (g_vulkanSync.computeInFlightFences[0] == VK_NULL_HANDLE) {
        s_createdHeadlessFences = true;
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            VkFenceCreateInfo fenceInfo = {
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                .flags = VK_FENCE_CREATE_SIGNALED_BIT
            };
            VK_CHECK(vkCreateFence(g_vulkanDevice.logicalDevice, &fenceInfo, NULL, &g_vulkanSync.computeInFlightFences[i]));
        }
    }
}

void cleanup_compute() {
    if (g_vulkanDevice.logicalDevice == VK_NULL_HANDLE) return;

    if (g_vulkanComputeDescriptor.layout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(g_vulkanDevice.logicalDevice, g_vulkanComputeDescriptor.layout, NULL);
        g_vulkanComputeDescriptor.layout = VK_NULL_HANDLE;
    }

    if (s_createdHeadlessFences) {
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            if (g_vulkanSync.computeInFlightFences[i] != VK_NULL_HANDLE) {
                vkDestroyFence(g_vulkanDevice.logicalDevice, g_vulkanSync.computeInFlightFences[i], NULL);
                g_vulkanSync.computeInFlightFences[i] = VK_NULL_HANDLE;
            }
        }
        s_createdHeadlessFences = false;
    }

    if (g_vulkanComputeCommand.pool != VK_NULL_HANDLE) {
        vk_destroy_command_context(g_vulkanDevice.logicalDevice, &g_vulkanComputeCommand);
    }
}

// ============================================================================
// COMPUTE OBJECT LIFECYCLE (CREATE, BIND, DISPATCH, DESTROY)
// ============================================================================
ComputeObject compute_object_create(const ComputeObjectDesc* desc) {
    if (!desc || (!desc->pipeline && !desc->compShader)) {
        LOG_FATAL("compute_object_create: invalid arguments (desc=%p, pipeline=%p, compShader=%s)",
                  (void*)desc, desc ? (void*)desc->pipeline : NULL,
                  (desc && desc->compShader) ? desc->compShader : "NULL");
    }
    if (g_vulkanDevice.logicalDevice == VK_NULL_HANDLE) {
        LOG_FATAL("compute_object_create: g_vulkanDevice.logicalDevice is VK_NULL_HANDLE");
    }

    ComputeObject obj = {};
    obj.dispatchCountX   = desc->dispatchX ? desc->dispatchX : 1;
    obj.dispatchCountY   = desc->dispatchY ? desc->dispatchY : 1;
    obj.dispatchCountZ   = desc->dispatchZ ? desc->dispatchZ : 1;
    obj.inputSize        = desc->inputSize;
    obj.outputSize       = desc->outputSize;
    obj.pushConstantSize = desc->pushConstantSize ? desc->pushConstantSize : sizeof(ComputePushConstantData);

    bool hasCustomBindings = (desc->bindings != NULL && desc->bindingCount > 0);
    VkDescriptorSetLayout layout = desc->descriptorLayout;

    // 1. Determine or auto-create DescriptorSetLayout
    if (layout == VK_NULL_HANDLE) {
        if (hasCustomBindings) {
            VkDescriptorSetLayoutBinding layoutBindings[16] = {};
            if (desc->bindingCount > 16) {
                LOG_FATAL("compute_object_create: bindingCount (%u) exceeds max (16)", desc->bindingCount);
            }
            for (uint32_t i = 0; i < desc->bindingCount; i++) {
                layoutBindings[i].binding         = desc->bindings[i].binding;
                layoutBindings[i].descriptorCount = 1;
                layoutBindings[i].stageFlags      = VK_SHADER_STAGE_COMPUTE_BIT;
                switch (desc->bindings[i].type) {
                    case BINDING_UNIFORM_BUFFER:
                    case BINDING_SELF_UNIFORM_BUFFER:
                        layoutBindings[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                        break;
                    case BINDING_TEXTURE:
                        layoutBindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                        break;
                    case BINDING_STORAGE_IMAGE:
                        layoutBindings[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
                        break;
                    case BINDING_STORAGE_BUFFER:
                    case BINDING_SELF_INSTANCE_BUFFER:
                    default:
                        layoutBindings[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                        break;
                }
            }
            VulkanDescriptor tempDesc = {};
            vk_create_descriptor_set_layout(&tempDesc, g_vulkanDevice.logicalDevice, layoutBindings, desc->bindingCount);
            obj.ownedDescriptorLayout = tempDesc.layout;
            layout = obj.ownedDescriptorLayout;
        } else {
            layout = g_vulkanComputeDescriptor.layout;
        }
    }

    // 2. Pipeline (use external or auto-create ownedPipeline)
    if (desc->pipeline != NULL) {
        obj.pipeline     = desc->pipeline;
        obj.ownsPipeline = false;
    } else {
        obj.ownedPipeline = pipeline_create({
            .compShader       = desc->compShader,
            .descriptorLayout = layout,
            .pushConstantSize = obj.pushConstantSize,
        });
        obj.pipeline     = NULL;
        obj.ownsPipeline = true;
    }

    // 3. Buffers & Descriptors
    if (hasCustomBindings) {
        uint32_t uboCount          = 0;
        uint32_t samplerCount      = 0;
        uint32_t storageImageCount = 0;
        uint32_t ssboCount         = 0;

        for (uint32_t i = 0; i < desc->bindingCount; i++) {
            switch (desc->bindings[i].type) {
                case BINDING_UNIFORM_BUFFER:
                case BINDING_SELF_UNIFORM_BUFFER:
                    uboCount++;
                    break;
                case BINDING_TEXTURE:
                    samplerCount++;
                    break;
                case BINDING_STORAGE_IMAGE:
                    storageImageCount++;
                    break;
                case BINDING_STORAGE_BUFFER:
                case BINDING_SELF_INSTANCE_BUFFER:
                default:
                    ssboCount++;
                    break;
            }
        }

        VkDescriptorPoolSize poolSizes[4] = {};
        uint32_t poolSizeCount = 0;
        if (uboCount > 0) {
            poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uboCount * MAX_FRAMES_IN_FLIGHT };
        }
        if (samplerCount > 0) {
            poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, samplerCount * MAX_FRAMES_IN_FLIGHT };
        }
        if (storageImageCount > 0) {
            poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, storageImageCount * MAX_FRAMES_IN_FLIGHT };
        }
        if (ssboCount > 0) {
            poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, ssboCount * MAX_FRAMES_IN_FLIGHT };
        }

        vk_create_descriptor_pool(&obj.descriptors, g_vulkanDevice.logicalDevice, poolSizes, poolSizeCount, MAX_FRAMES_IN_FLIGHT);
        vk_create_descriptor_sets(&obj.descriptors, g_vulkanDevice.logicalDevice, layout, MAX_FRAMES_IN_FLIGHT);

        for (uint32_t i = 0; i < desc->bindingCount; i++) {
            const DescriptorBinding* b = &desc->bindings[i];
            switch (b->type) {
                case BINDING_UNIFORM_BUFFER:
                    if (b->uniformBuffer) {
                        vk_descriptor_write_uniform_buffers(&obj.descriptors, b->binding, (VulkanBuffer*)b->uniformBuffer->buffers, b->uniformBuffer->size);
                    }
                    break;
                case BINDING_TEXTURE:
                    if (b->texture && b->texture->imageView != VK_NULL_HANDLE && b->texture->sampler != VK_NULL_HANDLE) {
                        vk_descriptor_write_image(&obj.descriptors, b->binding, b->texture->imageView, b->texture->sampler);
                    }
                    break;
                case BINDING_STORAGE_IMAGE:
                    if (b->texture && b->texture->imageView != VK_NULL_HANDLE) {
                        vk_descriptor_write_storage_image(&obj.descriptors, b->binding, b->texture->imageView);
                    }
                    break;
                case BINDING_STORAGE_BUFFER:
                default:
                    if (b->buffer && b->buffer->handle != VK_NULL_HANDLE) {
                        VkDeviceSize range = b->range ? b->range : b->buffer->requested_size;
                        vk_descriptor_write_buffer(&obj.descriptors, b->binding, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, b->buffer, range);
                    }
                    break;
            }
        }
    } else {
        if (desc->inputSize == 0 || desc->outputSize == 0) {
            LOG_FATAL("compute_object_create: inputSize (%zu) and outputSize (%zu) must be > 0 when bindings == NULL",
                      desc->inputSize, desc->outputSize);
        }

        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            vk_create_buffer(
                desc->inputSize,
                VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                &obj.inputBuffers[i]
            );
            vk_create_buffer(
                desc->outputSize,
                VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                &obj.outputBuffers[i]
            );
        }

        VkDescriptorPoolSize poolSize = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, MAX_FRAMES_IN_FLIGHT * 2 };
        vk_create_descriptor_pool(&obj.descriptors, g_vulkanDevice.logicalDevice, &poolSize, 1, MAX_FRAMES_IN_FLIGHT);
        vk_create_descriptor_sets(&obj.descriptors, g_vulkanDevice.logicalDevice, layout, MAX_FRAMES_IN_FLIGHT);

        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            VkDescriptorBufferInfo inputInfo  = { obj.inputBuffers[i].handle, 0, VK_WHOLE_SIZE };
            VkDescriptorBufferInfo outputInfo = { obj.outputBuffers[i].handle, 0, VK_WHOLE_SIZE };

            VkWriteDescriptorSet writes[2] = {};
            writes[0].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstBinding      = 0;
            writes[0].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[0].descriptorCount = 1;
            writes[0].pBufferInfo     = &inputInfo;

            writes[1].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[1].dstBinding      = 1;
            writes[1].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[1].descriptorCount = 1;
            writes[1].pBufferInfo     = &outputInfo;

            vk_update_descriptor_sets(&obj.descriptors, g_vulkanDevice.logicalDevice, i, writes, 2);
        }
    }

    obj.isInitialized = true;
    LOG_INFO("ComputeObject created (bindings=%u, in=%zu, out=%zu, dispatch=%ux%ux%u)",
             desc->bindingCount, obj.inputSize, obj.outputSize,
             obj.dispatchCountX, obj.dispatchCountY, obj.dispatchCountZ);
    return obj;
}

void compute_object_set_push_constants(ComputeObject* obj, const void* data, uint32_t size) {
    if (!obj || !data || size == 0) return;
    if (size > sizeof(obj->pushConstantBytes)) {
        LOG_FATAL("compute_object_set_push_constants: size (%u) exceeds 128-byte limit", size);
    }
    safe_memcpy(obj->pushConstantBytes, sizeof(obj->pushConstantBytes), data, size);
    obj->pushConstantSize = size;
}

void compute_object_bind(ComputeObject* obj, VkCommandBuffer cmd, Pipeline* overridePipeline) {
    if (!obj) return;
    if (cmd == VK_NULL_HANDLE) {
        cmd = g_vulkanComputeCommand.buffers[g_vulkanSync.currentFrame];
    }
    Pipeline* p = overridePipeline ? overridePipeline : (obj->ownsPipeline ? &obj->ownedPipeline : obj->pipeline);
    if (!p || p->graphicsPipeline == VK_NULL_HANDLE) return;

    vk_cmd_bind_pipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->graphicsPipeline);

    if (obj->descriptors.pool != VK_NULL_HANDLE && p->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_bind_descriptor_sets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p->pipelineLayout, 0, 1,
                                    &obj->descriptors.sets[g_vulkanSync.currentFrame], 0, NULL);
    }

    uint32_t pcSize = obj->pushConstantSize ? obj->pushConstantSize : sizeof(ComputePushConstantData);
    if (p->pipelineLayout != VK_NULL_HANDLE && pcSize > 0) {
        vk_cmd_push_constants(cmd, p->pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, pcSize, obj->pushConstantBytes);
    }
}

void compute_object_dispatch(const ComputeObject* obj, VkCommandBuffer cmd, uint32_t groupX, uint32_t groupY, uint32_t groupZ) {
    if (!obj) return;
    if (cmd == VK_NULL_HANDLE) {
        cmd = g_vulkanComputeCommand.buffers[g_vulkanSync.currentFrame];
    }
    uint32_t gx = groupX ? groupX : obj->dispatchCountX;
    uint32_t gy = groupY ? groupY : obj->dispatchCountY;
    uint32_t gz = groupZ ? groupZ : obj->dispatchCountZ;
    vk_cmd_dispatch(cmd, gx, gy, gz);
}

void compute_object_destroy(ComputeObject* obj) {
    if (!obj) return;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if (obj->inputBuffers[i].handle != VK_NULL_HANDLE) {
            vk_destroy_buffer(&obj->inputBuffers[i]);
        }
        if (obj->outputBuffers[i].handle != VK_NULL_HANDLE) {
            vk_destroy_buffer(&obj->outputBuffers[i]);
        }
    }

    vk_destroy_descriptors(&obj->descriptors);

    if (obj->ownsPipeline) {
        vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &obj->ownedPipeline);
    }

    if (obj->ownedDescriptorLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(g_vulkanDevice.logicalDevice, obj->ownedDescriptorLayout, NULL);
        obj->ownedDescriptorLayout = VK_NULL_HANDLE;
    }

    memset(obj, 0, sizeof(ComputeObject));
}

// ============================================================================
// BUFFER I/O & QUEUE SUBMISSION HELPERS
// ============================================================================
void update_compute_input(
    ComputeObject* object,
    const void* inputData,
    size_t dataSize,
    size_t offset
) {
    uint32_t frameIndex = g_vulkanSync.currentFrame;

    if (!object || !object->inputBuffers[frameIndex].mapped) {
        LOG_ERROR("update_compute_input: Invalid compute object or unmapped buffer");
        return;
    }

    if (offset + dataSize > object->inputSize) {
        LOG_ERROR("update_compute_input: Data size (%zu + %zu) exceeds input buffer size (%zu)",
                  offset, dataSize, object->inputSize);
        return;
    }

    char* mappedPtr = (char*)object->inputBuffers[frameIndex].mapped;
    safe_memcpy(mappedPtr + offset, object->inputSize - offset, inputData, dataSize);
}

VkCommandBuffer vk_acquire_compute_command() {
    VkCommandBuffer cmd = g_vulkanComputeCommand.buffers[g_vulkanSync.currentFrame];
    vkResetCommandBuffer(cmd, 0);
    return cmd;
}

void vk_submit_compute(VkCommandBuffer cmd) {
    uint32_t frameIndex = g_vulkanSync.currentFrame;
    if (cmd == VK_NULL_HANDLE) {
        cmd = g_vulkanComputeCommand.buffers[frameIndex];
    }
    VkFence fence = g_vulkanSync.computeInFlightFences[frameIndex];

    VkSubmitInfo submitInfo = {};
    submitInfo.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers    = &cmd;

    if (fence != VK_NULL_HANDLE) {
        VK_CHECK(vkResetFences(g_vulkanDevice.logicalDevice, 1, &fence));
        VK_CHECK(vkQueueSubmit(g_vulkanDevice.computeQueue, 1, &submitInfo, fence));
    } else {
        VK_CHECK(vkQueueSubmit(g_vulkanDevice.computeQueue, 1, &submitInfo, VK_NULL_HANDLE));
        vkQueueWaitIdle(g_vulkanDevice.computeQueue);
    }
}

void begin_compute() {
    VkCommandBuffer cmd = vk_acquire_compute_command();
    vk_cmd_begin(cmd);
}

void end_compute() {
    VkCommandBuffer cmd = g_vulkanComputeCommand.buffers[g_vulkanSync.currentFrame];
    vk_cmd_end(cmd);
}

void submit_compute() {
    VkCommandBuffer cmd = g_vulkanComputeCommand.buffers[g_vulkanSync.currentFrame];
    vk_submit_compute(cmd);
}

void wait_for_compute_completion(VulkanContext* context, uint32_t frameIndex) {
    (void)context;
    VkFence fence = g_vulkanSync.computeInFlightFences[frameIndex];
    if (fence == VK_NULL_HANDLE) {
        vkQueueWaitIdle(g_vulkanDevice.computeQueue);
        return;
    }
    VkResult result = vkWaitForFences(
        g_vulkanDevice.logicalDevice,
        1,
        &fence,
        VK_TRUE,
        UINT64_MAX
    );
    if (result != VK_SUCCESS) {
        LOG_ERROR("Failed to wait for compute fence (frame %u)", frameIndex);
    }
}

void* get_compute_output(ComputeObject* object) {
    uint32_t frameIndex = g_vulkanSync.currentFrame;

    if (!object || !object->outputBuffers[frameIndex].mapped) {
        LOG_ERROR("get_compute_output: Invalid compute object or unmapped output buffer");
        return NULL;
    }

    wait_for_compute_completion(&context, frameIndex);
    return object->outputBuffers[frameIndex].mapped;
}

void* get_compute_input(ComputeObject* object) {
    uint32_t frameIndex = g_vulkanSync.currentFrame;

    if (!object || !object->inputBuffers[frameIndex].mapped) {
        LOG_ERROR("get_compute_input: Invalid compute object or unmapped input buffer");
        return NULL;
    }

    return object->inputBuffers[frameIndex].mapped;
}

void save_compute_output_to_csv(
    ComputeObject* object,
    const char* path,
    size_t numElements,
    size_t elementsPerRow
) {
    uint32_t frameIndex = g_vulkanSync.currentFrame;

    if (!object || !path) {
        LOG_ERROR("save_compute_output_to_csv: Invalid parameters");
        return;
    }

    wait_for_compute_completion(&context, frameIndex);

    float* outputData = (float*)object->outputBuffers[frameIndex].mapped;
    if (!outputData) {
        LOG_ERROR("save_compute_output_to_csv: Output buffer not mapped");
        return;
    }

    size_t numRows = (numElements + elementsPerRow - 1) / elementsPerRow;
    write_float_array_to_csv(path, outputData, numRows, elementsPerRow, true);

    LOG_INFO("Saved %zu elements (%zu rows x %zu cols) to %s",
             numElements, numRows, elementsPerRow, path);
}
