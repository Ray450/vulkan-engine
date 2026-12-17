#ifndef VK_RENDERER_H
#define VK_RENDERER_H

#include <math.h>
#include "vk_core.h"
#include "vk_swapchain.h"
#include "vk_command.h"
#include "vk_staging_buffer.h"
#include "vk_pipeline.h"
#include "vk_descriptor.h"
#include "vk_texture.h"
#include "vk_vertex_buffer.h"
#include "vk_index_buffer.h"
#include "vk_uniform_buffer.h"
#include "vk_instance_buffer.h"
#include "../../math/matrix.h"
#ifndef __cplusplus
#include <stdalign.h>
#endif

// ============================================================================
// SHADER PAYLOAD CONTRACTS (Default 3D Mesh Vertex & Scene Uniforms)
// ============================================================================

typedef struct alignas(16) Vertex {
    struct Vec3 pos;
    struct Vec4 color;
    struct Vec2 texCoord; 
    struct Vec3 normal;   
    uint32_t objectID;
} Vertex;

typedef struct UniformData {
    struct mat4 model;
    struct mat4 view;
    struct mat4 proj;
    Vec2        iResolution;
    float       iTime;
    float       padding;
    Vec4        light;
    struct mat4 lightView;
    struct mat4 lightProj;
} UniformData;

#define NUM_OBJECTS 100

typedef struct EnginePipelines {
    Pipeline triangles;
    Pipeline lines;
    Pipeline points;
    Pipeline skybox;
} EnginePipelines;

typedef struct {
    struct mat4 view;
    struct mat4 proj;
} CameraState;

struct GraphicsObject {
    Pipeline*       pipeline;
    Texture         texture;
    DescriptorState descriptors;

    VertexBuffer    vertexBuffer;
    IndexBuffer     indexBuffer;
    UniformBuffer   uniformBuffer;
    InstanceBuffer  instanceBuffer;

    PushConstantData pushConstants;
    
    int currentVertexCount;
    int currentIndexCount;
    VkCullModeFlags cullMode;

    bool hasExplicitCamera;
};

typedef struct GraphicsObjectDesc {
    Pipeline*                pipeline;
    VkDescriptorSetLayout    descriptorLayout;
    Texture                  texture;
    const void*              vertices;
    uint32_t                 vertexCount;
    const void*              indices;
    uint32_t                 indexCount;
    uint32_t                 vertexStride;
    const void*              uniformData;
    size_t                   uniformSize;
    uint32_t                 maxInstances;
    VkCullModeFlags          cullMode;
    bool                     isStatic;
    const DescriptorBinding* bindings;
    uint32_t                 bindingCount;
} GraphicsObjectDesc;

typedef enum {
    RENDER_MODE_VERTEX_COLOR = 0,
    RENDER_MODE_COLOR = 1,
    RENDER_MODE_TEXTURE = 2,
    MODE_COUNT
} RenderMode;

extern VulkanDescriptor g_vulkanGraphicsDescriptor;
extern EnginePipelines g_defaultPipelines;
extern CameraState g_camera;
extern Vec4 g_light;
extern VertexLayout g_defaultLayout;
extern VertexLayout g_lineLayout;
extern VertexLayout g_pointLayout;
extern VertexLayout g_skyboxLayout;
extern char g_defaultShaderDir[256];

void init_graphics_layout();
void init_graphics_resources();
void init_default_pipelines(const char* shader_dir);
void vk_update_camera_uniforms(VulkanBuffer* uboBuffer, UniformData* data, const struct mat4* view, const struct mat4* proj);

GraphicsObject graphics_object_create(const GraphicsObjectDesc* desc);
#ifdef __cplusplus
inline GraphicsObject graphics_object_create(const GraphicsObjectDesc& desc) {
    return graphics_object_create(&desc);
}
#endif
void graphics_object_bind(GraphicsObject* obj, VkCommandBuffer cmd, Pipeline* overridePipeline);
void graphics_object_draw(const GraphicsObject* obj, VkCommandBuffer cmd, uint32_t indexCount, uint32_t firstIndex, uint32_t instanceCount);
void graphics_object_destroy(GraphicsObject* obj);

GraphicsObject* create_graphics_object(VulkanContext* context, Pipeline* pipeline, Texture texture, void* vertices, uint16_t* indices, size_t vertexCount, size_t indexCount, bool isStatic);
GraphicsObject init_graphics_object(VulkanContext* context, Pipeline* pipeline, Texture texture, void* vertices, uint16_t* indices, size_t vertexCount, size_t indexCount, bool isStatic);
void vk_cleanup_uniform_buffers_and_memory2(VkDevice device, GraphicsObject* object);
void destroy_shape(GraphicsObject* vertex);
void cleanup_graphics();
void vk_print_resource_usage();

#endif // VK_RENDERER_H
