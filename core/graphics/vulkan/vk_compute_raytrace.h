#ifndef VK_COMPUTE_RAYTRACE_H
#define VK_COMPUTE_RAYTRACE_H

#include "vk_core.h"
#include "vk_buffer.h"
#include "vk_texture.h"
#include "vk_compute.h"
#include "vk_renderer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum RtMaterialType {
    RT_MAT_DIFFUSE  = 0,
    RT_MAT_METAL    = 1,
    RT_MAT_GLASS    = 2,
    RT_MAT_EMISSIVE = 3,
    RT_MAT_FLAME    = 4,
} RtMaterialType;

typedef enum RtRenderMode {
    RT_MODE_PATH_TRACE = 0,
    RT_MODE_WHITTED    = 1,
} RtRenderMode;

typedef enum RtSceneFlags {
    RT_FLAG_NONE              = 0,
    RT_FLAG_WHITTED           = 1u << 0,
    RT_FLAG_SHADOWS           = 1u << 1,
    RT_FLAG_REFLECTIONS       = 1u << 2,
    RT_FLAG_CHECKER_GROUND    = 1u << 3,
    RT_FLAG_HAS_EMISSIVE_TRIS = 1u << 4,
} RtSceneFlags;

typedef struct RtSphere {
    float posRadius[4];       // xyz = center, w = radius
    float albedoRoughness[4]; // rgb = albedo, w = roughness (metal) OR IOR (glass)
    float emissionMatType[4]; // rgb = emission, w = RtMaterialType
    float uvRect[4];          // uMin, vMin, uMax, vMax (0 = untextured)
} RtSphere;

typedef struct RtTriangle {
    float v0[4];              // xyz = vertex 0
    float v1[4];              // xyz = vertex 1
    float v2[4];              // xyz = vertex 2
    float normal[4];          // xyz = geometric normal
    float albedoRoughness[4]; // rgb = albedo, w = roughness (metal) OR IOR (glass, <=0 defaults to 1.5)
    float emissionMatType[4]; // rgb = emission, w = RtMaterialType
    float uv01[4];            // xy = uv0, zw = uv1
    float uv2Pad[4];          // xy = uv2
} RtTriangle;

typedef enum RtSdfType {
    RT_SDF_SPHERE  = 0,
    RT_SDF_BOX     = 1,
    RT_SDF_TORUS   = 2,
    RT_SDF_CAPSULE = 3,
    RT_SDF_WATER   = 4,
} RtSdfType;

typedef enum RtCsgOp {
    RT_CSG_UNION        = 0,
    RT_CSG_SMOOTH_UNION = 1,
    RT_CSG_SUBTRACT     = 2,
} RtCsgOp;

typedef struct RtBvhNode {
    float    aabbMin[3];
    uint32_t leftFirst; // leaf (triCount > 0): first triangle index; internal: left child index (right = left + 1)
    float    aabbMax[3];
    uint32_t triCount;  // 0 = internal node, > 0 = leaf node
} RtBvhNode;

typedef struct RtSdf {
    float posType[4];         // xyz = position, w = RtSdfType
    float paramsOp[4];        // xyz = shape params (sphere: r; box: halfExtents; torus: R,r; capsule: h,r), w = RtCsgOp
    float albedoRoughness[4]; // rgb = albedo, w = roughness (metal) OR IOR (glass)
    float emissionMatType[4]; // rgb = emission, w = RtMaterialType
} RtSdf;

typedef struct RtFrameParams {
    Vec3     camPos;
    Vec3     camTarget;
    Vec3     camUp;
    float    fovScale;        // e.g. 1.65f (if <= 0, defaults to 1.65f)
    Vec4     lightDir;        // xyz = normalized sun dir, w = ambient
    uint32_t renderMode;      // RT_MODE_PATH_TRACE or RT_MODE_WHITTED
    uint32_t sceneFlags;      // RT_FLAG_SHADOWS | RT_FLAG_REFLECTIONS | RT_FLAG_CHECKER_GROUND
    uint32_t upAxis;          // 0 = Y-up, 1 = Z-up
    uint32_t skyMode;         // 0 = Studio sky, 1 = Enclosed dark, 2 = Deep space starfield
    float    time;            // optional elapsed time (used for planet axial spin)
} RtFrameParams;

typedef struct ComputeRaytracer {
    Texture       accumTex;
    Texture       displayTex;
    Texture       defaultWhiteTex;
    VulkanBuffer  triangleBuffer;
    VulkanBuffer  sphereBuffer;
    VulkanBuffer  sdfBuffer;
    VulkanBuffer  bvhBuffer;
    VulkanBuffer  deviceTriangleBuffer;
    VulkanBuffer  deviceBvhBuffer;
    ComputeObject computeObj;
    uint32_t      width;
    uint32_t      height;
    uint32_t      maxTriangles;
    uint32_t      maxSpheres;
    uint32_t      maxSdfs;
    uint32_t      maxBvhNodes;
    uint32_t      triangleCount;
    uint32_t      sphereCount;
    uint32_t      sdfCount;
    uint32_t      bvhNodeCount;
    uint32_t      sampleCount;
    bool          displayInReadLayout;
    bool          hasEmissiveTriangles;
} ComputeRaytracer;

ComputeRaytracer compute_raytrace_create(
    const char* compShaderPath,
    uint32_t    width,
    uint32_t    height,
    uint32_t    maxTriangles,
    uint32_t    maxSpheres);

void     compute_raytrace_set_texture(ComputeRaytracer* rt, const Texture* atlasTex);
void     compute_raytrace_set_spheres(ComputeRaytracer* rt, const RtSphere* spheres, uint32_t count);
void     compute_raytrace_set_sdfs(ComputeRaytracer* rt, const RtSdf* sdfs, uint32_t count);
void     compute_raytrace_set_triangles(ComputeRaytracer* rt, const RtTriangle* triangles, uint32_t count);
uint32_t compute_raytrace_upload_vertices(ComputeRaytracer* rt, const Vertex* verts, const uint16_t* indices, size_t indexCount);
uint32_t compute_raytrace_append_vertices(ComputeRaytracer* rt, const Vertex* verts, const uint16_t* indices, size_t indexCount,
                                          float roughness, Vec3 emission, RtMaterialType matType);
uint32_t compute_raytrace_build_bvh(ComputeRaytracer* rt);
void     compute_raytrace_clear_bvh(ComputeRaytracer* rt);
void     compute_raytrace_reset_accum(ComputeRaytracer* rt);
void     compute_raytrace_process(ComputeRaytracer* rt, VkCommandBuffer cmd, const RtFrameParams* params);
void     compute_raytrace_destroy(ComputeRaytracer* rt);

#ifdef __cplusplus
}
#endif

#endif // VK_COMPUTE_RAYTRACE_H
