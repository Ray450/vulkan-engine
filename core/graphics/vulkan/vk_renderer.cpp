// ============================================================================
// VULKAN CORE: RENDERER, GRAPHICS OBJECTS & HIGH-LEVEL PIPELINE LIFECYCLE
// ============================================================================
#include "vk_renderer.h"
#include "vk_compute.h"
#include "../../memory/safe_memory.h"

// ============================================================================
// SECTION 1: RENDERER GLOBAL STATE DEFINITIONS
// ============================================================================
VulkanDescriptor g_vulkanGraphicsDescriptor = { VK_NULL_HANDLE };
EnginePipelines g_defaultPipelines;
CameraState g_camera;
Vec4 g_light = (Vec4){0.5f, 1.0f, 0.3f, 0.25f};
VertexLayout g_defaultLayout;
VertexLayout g_lineLayout;
VertexLayout g_pointLayout;
VertexLayout g_skyboxLayout;
char g_defaultShaderDir[256] = "../../core/shaders/compiled";

// ============================================================================
// SECTION 18: HIGH-LEVEL GRAPHICS SUBSYSTEM
// ============================================================================
void init_graphics_layout() {
    VkDescriptorSetLayoutBinding bindings[4] = {};
    bindings[0].binding = 0;
    bindings[0].descriptorCount = 1;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorCount = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[2].binding = 2;
    bindings[2].descriptorCount = 1;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[2].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    bindings[3].binding = 3;
    bindings[3].descriptorCount = 1;
    bindings[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[3].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    vk_create_descriptor_set_layout(&g_vulkanGraphicsDescriptor, g_vulkanDevice.logicalDevice, bindings, 4);
}

void init_graphics_resources() {
    LOG_INFO("Setting up graphics resources...");

    vk_create_swap_chain(&g_vulkanSwapchain, g_vulkanSurface.handle, g_vulkanDevice.physicalDevice, g_vulkanDevice.logicalDevice, window.handle);
    vk_create_image_views(&g_vulkanSwapchain, g_vulkanDevice.logicalDevice);
    vk_create_render_pass(&g_vulkanRenderPass, g_vulkanDevice.logicalDevice, g_vulkanDevice.physicalDevice, g_vulkanSwapchain.imageFormat);
    vk_create_depth_resources(&g_vulkanRenderPass, g_vulkanDevice.logicalDevice, g_vulkanDevice.physicalDevice, g_vulkanSwapchain.extent);
    vk_create_framebuffers(g_vulkanDevice.logicalDevice, g_vulkanRenderPass.handle, g_vulkanSwapchain.imageViews, g_vulkanRenderPass.depthImageView, g_vulkanSwapchain.framebuffers, g_vulkanSwapchain.extent, g_vulkanSwapchain.imageCount);

    vk_create_sync_objects(&g_vulkanSync, g_vulkanDevice.logicalDevice, MAX_FRAMES_IN_FLIGHT);
    init_graphics_layout();

    QueueFamilyIndices indices = vk_find_queue_families(g_vulkanSurface.handle, g_vulkanDevice.physicalDevice);
    vk_create_command_context(g_vulkanDevice.logicalDevice, indices.graphicsFamily, &g_vulkanGraphicsCommand);
    
    // Initialize the ring-buffer staging allocator
    vk_staging_init(128 * 1024 * 1024);

    LOG_INFO("Graphics initialized successfully.");
}

GraphicsObject graphics_object_create(const GraphicsObjectDesc* desc) {
    if (!desc || !desc->pipeline || desc->vertexCount == 0 || desc->indexCount == 0) {
        LOG_FATAL("graphics_object_create: invalid arguments (desc=%p, pipeline=%p, verts=%u, indices=%u)",
                  (void*)desc, desc ? (void*)desc->pipeline : NULL,
                  desc ? desc->vertexCount : 0, desc ? desc->indexCount : 0);
    }
    if (desc->bindingCount == 0 || desc->bindings == NULL) {
        LOG_FATAL("graphics_object_create: bindings/bindingCount must be provided (bindings=%p, bindingCount=%u)",
                  (void*)desc->bindings, desc->bindingCount);
    }
    if (g_vulkanDevice.logicalDevice == VK_NULL_HANDLE) {
        LOG_FATAL("graphics_object_create: g_vulkanDevice.logicalDevice is VK_NULL_HANDLE (init_graphics not called)");
    }
    if (desc->pipeline->graphicsPipeline == VK_NULL_HANDLE) {
        LOG_FATAL("graphics_object_create: pipeline->graphicsPipeline is VK_NULL_HANDLE");
    }

    GraphicsObject obj = {};
    obj.pipeline = desc->pipeline;
    obj.texture = desc->texture;
    obj.cullMode = desc->cullMode ? desc->cullMode : desc->pipeline->cullMode;
    uint32_t stride = desc->vertexStride ? desc->vertexStride :
                     (desc->pipeline->layout ? desc->pipeline->layout->stride : sizeof(Vertex));
    obj.currentVertexCount = 0;
    obj.currentIndexCount = 0;

    // 1. Buffers
    vk_create_vertex_buffer(&obj.vertexBuffer, desc->vertices, desc->vertexCount, stride, desc->isStatic);
    vk_create_index_buffer(&obj.indexBuffer, desc->indices, desc->indexCount, VK_INDEX_TYPE_UINT16, desc->isStatic);

    VkDeviceSize uboSize = desc->uniformSize ? desc->uniformSize : sizeof(UniformData);
    vk_create_uniform_buffer(&obj.uniformBuffer, uboSize);

    if (desc->uniformData && uboSize > 0) {
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            vk_update_uniform_buffer(&obj.uniformBuffer, i, desc->uniformData, uboSize);
        }
    }

    if (desc->maxInstances > 0) {
        vk_create_instance_buffer(&obj.instanceBuffer, desc->maxInstances);
    }

    // 2. Descriptors (pool & sets)
    if (desc->bindingCount > 0 && desc->bindings != NULL) {
        uint32_t uboCount = 0;
        uint32_t samplerCount = 0;
        uint32_t ssboCount = 0;

        for (uint32_t i = 0; i < desc->bindingCount; i++) {
            switch (desc->bindings[i].type) {
                case BINDING_SELF_UNIFORM_BUFFER:
                case BINDING_UNIFORM_BUFFER:
                    uboCount++;
                    break;
                case BINDING_TEXTURE:
                    samplerCount++;
                    break;
                case BINDING_SELF_INSTANCE_BUFFER:
                case BINDING_STORAGE_BUFFER:
                    ssboCount++;
                    break;
            }
        }

        VkDescriptorPoolSize poolSizes[3] = {};
        uint32_t poolSizeCount = 0;

        if (desc->descriptorLayout != VK_NULL_HANDLE) {
            if (uboCount > 0) {
                poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){
                    VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uboCount * MAX_FRAMES_IN_FLIGHT
                };
            }
            if (samplerCount > 0) {
                poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){
                    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, samplerCount * MAX_FRAMES_IN_FLIGHT
                };
            }
            if (ssboCount > 0) {
                poolSizes[poolSizeCount++] = (VkDescriptorPoolSize){
                    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, ssboCount * MAX_FRAMES_IN_FLIGHT
                };
            }
        } else {
            poolSizes[0] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, MAX_FRAMES_IN_FLIGHT };
            poolSizes[1] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MAX_FRAMES_IN_FLIGHT * 2 };
            poolSizes[2] = (VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, MAX_FRAMES_IN_FLIGHT };
            poolSizeCount = 3;
        }

        if (poolSizeCount > 0) {
            VkDescriptorSetLayout layout = desc->descriptorLayout ? desc->descriptorLayout : g_vulkanGraphicsDescriptor.layout;
            vk_create_descriptor_pool(&obj.descriptors, g_vulkanDevice.logicalDevice, poolSizes, poolSizeCount, MAX_FRAMES_IN_FLIGHT);
            vk_create_descriptor_sets(&obj.descriptors, g_vulkanDevice.logicalDevice, layout, MAX_FRAMES_IN_FLIGHT);

            // 3. Write active bindings as specified by caller
            for (uint32_t i = 0; i < desc->bindingCount; i++) {
                const DescriptorBinding* b = &desc->bindings[i];
                switch (b->type) {
                    case BINDING_SELF_UNIFORM_BUFFER:
                        vk_descriptor_write_uniform_buffers(&obj.descriptors, b->binding, (VulkanBuffer*)obj.uniformBuffer.buffers, obj.uniformBuffer.size);
                        break;
                    case BINDING_SELF_INSTANCE_BUFFER:
                        if (obj.instanceBuffer.buffer.handle == VK_NULL_HANDLE) {
                            LOG_FATAL("graphics_object_create: BINDING_SELF_INSTANCE_BUFFER at binding %u requires maxInstances > 0", b->binding);
                        }
                        vk_descriptor_write_buffer(&obj.descriptors, b->binding, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &obj.instanceBuffer.buffer, obj.instanceBuffer.buffer.requested_size);
                        break;
                    case BINDING_TEXTURE:
                        if (!b->texture || b->texture->imageView == VK_NULL_HANDLE || b->texture->sampler == VK_NULL_HANDLE) {
                            LOG_FATAL("graphics_object_create: BINDING_TEXTURE at binding %u has invalid texture", b->binding);
                        }
                        vk_descriptor_write_image(&obj.descriptors, b->binding, b->texture->imageView, b->texture->sampler);
                        break;
                    case BINDING_UNIFORM_BUFFER:
                        if (!b->uniformBuffer) {
                            LOG_FATAL("graphics_object_create: BINDING_UNIFORM_BUFFER at binding %u is NULL", b->binding);
                        }
                        vk_descriptor_write_uniform_buffers(&obj.descriptors, b->binding, (VulkanBuffer*)b->uniformBuffer->buffers, b->uniformBuffer->size);
                        break;
                    case BINDING_STORAGE_BUFFER: {
                        if (!b->buffer || b->buffer->handle == VK_NULL_HANDLE) {
                            LOG_FATAL("graphics_object_create: BINDING_STORAGE_BUFFER at binding %u has invalid buffer", b->binding);
                        }
                        VkDeviceSize range = b->range ? b->range : b->buffer->requested_size;
                        vk_descriptor_write_buffer(&obj.descriptors, b->binding, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, b->buffer, range);
                        break;
                    }
                }
            }
        }
    }

    return obj;
}

void graphics_object_bind(GraphicsObject* obj, VkCommandBuffer cmd, Pipeline* overridePipeline) {
    if (!obj || !cmd) return;
    Pipeline* p = overridePipeline ? overridePipeline : obj->pipeline;
    if (!p) return;

    vk_cmd_bind_pipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p->graphicsPipeline);
    vk_cmd_set_cull_mode(cmd, obj->cullMode);

    if (obj->descriptors.pool != VK_NULL_HANDLE && p->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_bind_descriptor_sets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p->pipelineLayout, 0, 1,
                                    &obj->descriptors.sets[g_vulkanSync.currentFrame], 0, NULL);
    }

    vk_bind_vertex_buffer(cmd, &obj->vertexBuffer);
    vk_bind_index_buffer(cmd, &obj->indexBuffer);

    if (p->pipelineLayout != VK_NULL_HANDLE) {
        vk_cmd_push_constants(cmd, p->pipelineLayout,
                              VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                              0, sizeof(PushConstantData), &obj->pushConstants);
    }
}

void graphics_object_draw(const GraphicsObject* obj, VkCommandBuffer cmd, uint32_t indexCount, uint32_t firstIndex, uint32_t instanceCount) {
    if (!obj || !cmd) return;
    uint32_t count = indexCount ? indexCount : (uint32_t)obj->indexBuffer.indexCount;
    uint32_t instances = instanceCount ? instanceCount : 1;
    vk_cmd_draw_indexed(cmd, count, instances, firstIndex, 0, 0);
}

void graphics_object_destroy(GraphicsObject* obj) {
    if (!obj) return;

    if (obj->instanceBuffer.buffer.handle != VK_NULL_HANDLE) {
        vk_destroy_instance_buffer(&obj->instanceBuffer);
    }
    vk_destroy_index_buffer(&obj->indexBuffer);
    vk_destroy_vertex_buffer(&obj->vertexBuffer);
    vk_destroy_uniform_buffer(&obj->uniformBuffer);
    vk_destroy_descriptors(&obj->descriptors);
    memset(obj, 0, sizeof(GraphicsObject));
}

GraphicsObject init_graphics_object(VulkanContext* context, Pipeline* pipeline, Texture texture, void* vertices, uint16_t* indices, size_t vertexCount, size_t indexCount, bool isStatic) {
    (void)context;
    DescriptorBinding defaultBindings[3] = {
        { .binding = 0, .type = BINDING_SELF_UNIFORM_BUFFER },
        { .binding = 1, .type = BINDING_TEXTURE, .texture = &texture },
        { .binding = 2, .type = BINDING_SELF_INSTANCE_BUFFER },
    };

    GraphicsObjectDesc desc = {};
    desc.pipeline = pipeline;
    desc.texture = texture;
    desc.vertices = vertices;
    desc.vertexCount = (uint32_t)vertexCount;
    desc.indices = indices;
    desc.indexCount = (uint32_t)indexCount;
    desc.isStatic = isStatic;
    desc.maxInstances = 100;
    desc.bindings = defaultBindings;
    desc.bindingCount = 3;
    return graphics_object_create(&desc);
}

// 2. The Wrapper (Allocates memory and uses the core setup)
GraphicsObject* create_graphics_object(VulkanContext* context, Pipeline* pipeline, Texture texture, void* vertices, uint16_t* indices, size_t maxVertices, size_t maxIndices, bool is3D) {
    GraphicsObject* obj = (GraphicsObject*)dynamic_allocator_calloc(&g_graphicsAllocator, sizeof(GraphicsObject));
    if (!obj) LOG_FATAL("GraphicsObject_create: failed to allocate");

    *obj = init_graphics_object(context, pipeline, texture, vertices, indices, maxVertices, maxIndices, is3D);
    return obj;
}

void vk_cleanup_uniform_buffers_and_memory2(VkDevice device, GraphicsObject* object) {
    (void)device;
    graphics_object_destroy(object);
}

void destroy_shape(GraphicsObject* vertex) {
    graphics_object_destroy(vertex);
}

void vk_update_camera_uniforms(VulkanBuffer* uboBuffer, UniformData* data, const struct mat4* view, const struct mat4* proj) {
    if (!uboBuffer || !data) return;

    data->iResolution = (Vec2){(float)g_vulkanSwapchain.extent.width, (float)g_vulkanSwapchain.extent.height};
    data->iTime       = sys_platform_get_elapsed_time();
    data->light       = g_light;

    Vec3 center       = (Vec3){ 1.5f, 0.5f, 0.0f };
    float lightLen    = sqrtf(g_light.x * g_light.x + g_light.y * g_light.y + g_light.z * g_light.z);
    Vec3 lightDir     = (lightLen > 0.0001f) ? (Vec3){ g_light.x / lightLen, g_light.y / lightLen, g_light.z / lightLen } : (Vec3){ 0.0f, 1.0f, 0.5f };
    Vec3 lightPos     = (Vec3){ center.x + lightDir.x * 15.0f, center.y + lightDir.y * 15.0f, center.z + lightDir.z * 15.0f };

    data->lightView   = createLookAtMatrix(lightPos, center, (Vec3){0.0f, 0.0f, 1.0f});
    mat4 lightProj    = createOrthographicMatrix(-10.0f, 10.0f, -10.0f, 10.0f, 0.1f, 50.0f);
    data->lightProj   = invertYAxis(lightProj);

    data->view        = view ? *view : g_camera.view;
    data->proj        = proj ? *proj : g_camera.proj;

    vk_update_buffer(uboBuffer, data, sizeof(UniformData));
}

void init_default_pipelines(const char* shader_dir) {
    if (shader_dir && shader_dir[0]) {
        snprintf(g_defaultShaderDir, sizeof(g_defaultShaderDir), "%s", shader_dir);
    }
    // Initialize global default layout
    g_defaultLayout = vertex_layout_create(sizeof(Vertex));
    vertex_layout_add_attribute(&g_defaultLayout, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos));
    vertex_layout_add_attribute(&g_defaultLayout, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, color));
    vertex_layout_add_attribute(&g_defaultLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, texCoord));
    vertex_layout_add_attribute(&g_defaultLayout, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal));
    vertex_layout_add_attribute(&g_defaultLayout, VK_FORMAT_R32_UINT, offsetof(Vertex, objectID));

    // Initialize line layout
    g_lineLayout = vertex_layout_create(sizeof(Vertex));
    vertex_layout_add_attribute(&g_lineLayout, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos));
    vertex_layout_add_attribute(&g_lineLayout, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, color));

    // Initialize point layout
    g_pointLayout = vertex_layout_create(sizeof(Vertex));
    vertex_layout_add_attribute(&g_pointLayout, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos));
    vertex_layout_add_attribute(&g_pointLayout, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, color));
    vertex_layout_add_attribute(&g_pointLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, texCoord));

    // Initialize skybox layout (only position is consumed by skybox.glsl)
    g_skyboxLayout = vertex_layout_create(sizeof(Vertex));
    vertex_layout_add_attribute(&g_skyboxLayout, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos));

    char vert[256];
    char frag[256];

    snprintf(vert, sizeof(vert), "%s/triangle.vert.spv", shader_dir);
    snprintf(frag, sizeof(frag), "%s/triangle.frag.spv", shader_dir);
    g_defaultPipelines.triangles = pipeline_create({
        .vertShader     = vert,
        .fragShader     = frag,
        .layout         = &g_defaultLayout,
        .topology       = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
    });

    snprintf(vert, sizeof(vert), "%s/line.vert.spv", shader_dir);
    snprintf(frag, sizeof(frag), "%s/line.frag.spv", shader_dir);
    g_defaultPipelines.lines = pipeline_create({
        .vertShader = vert,
        .fragShader = frag,
        .layout     = &g_lineLayout,
        .topology   = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
    });

    snprintf(vert, sizeof(vert), "%s/point.vert.spv", shader_dir);
    snprintf(frag, sizeof(frag), "%s/point.frag.spv", shader_dir);
    g_defaultPipelines.points = pipeline_create({
        .vertShader     = vert,
        .fragShader     = frag,
        .layout         = &g_pointLayout,
        .topology       = VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
    });

    snprintf(vert, sizeof(vert), "%s/skybox.vert.spv", shader_dir);
    snprintf(frag, sizeof(frag), "%s/skybox.frag.spv", shader_dir);
    g_defaultPipelines.skybox = pipeline_create({
        .vertShader     = vert,
        .fragShader     = frag,
        .layout         = &g_skyboxLayout,
        .topology       = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .cullMode       = VK_CULL_MODE_FRONT_BIT,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
    });

    LOG_INFO("Default pipelines initialized successfully.");
}

void cleanup_graphics() {        
    vk_staging_cleanup();
    vk_cleanup_swap_chain();

    vk_destroy_render_pass(&g_vulkanRenderPass, g_vulkanDevice.logicalDevice);
    vkDestroyDescriptorSetLayout(g_vulkanDevice.logicalDevice, g_vulkanGraphicsDescriptor.layout, NULL);
    cleanup_compute();
    vk_destroy_sync_objects(&g_vulkanSync, g_vulkanDevice.logicalDevice, MAX_FRAMES_IN_FLIGHT);

    vk_destroy_command_context(g_vulkanDevice.logicalDevice, &g_vulkanGraphicsCommand);
    
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &g_defaultPipelines.triangles);
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &g_defaultPipelines.lines);
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &g_defaultPipelines.points);
    vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &g_defaultPipelines.skybox);

    cleanup_vulkan_core();

    sys_destroy_window((void*)window.handle);
}

void vk_print_resource_usage() {
    LOG_INFO("Resource Usage:");
    vk_staging_print_usage();
    dynamic_allocator_print_usage(&g_graphicsAllocator, "GraphicsAllocator");
    arena_print_usage(&g_scratchArena, "ScratchArena");
    vk_allocator_print_usage();
}

