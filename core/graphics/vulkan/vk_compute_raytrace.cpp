// ============================================================================
// VULKAN CORE: COMPUTE RAYTRACING SUBSYSTEM (TRIANGLES + SPHERES)
// ============================================================================
#include "vk_compute_raytrace.h"
#include <math.h>
#include <string.h>

typedef struct RtPushConstants {
    float    camPos[4];    // xyz = origin,  w = fovScale
    float    camFwd[4];    // xyz = forward, w = aspect
    float    camRight[4];  // xyz = right,   w = sunDir.x
    float    camUp[4];     // xyz = up,      w = sunDir.y
    float    lightInfo[4]; // x = sunDir.z, y = ambient, z = upAxis, w = skyMode
    uint32_t sampleCount;
    uint32_t triangleCount;
    uint32_t sphereCount;
    uint32_t flags;
    uint32_t sdfCount;
    float    time;
    uint32_t bvhNodeCount;
    uint32_t pad2;
} RtPushConstants;

static void rt_vec3_norm(float v[3]) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 1e-6f) {
        v[0] /= len;
        v[1] /= len;
        v[2] /= len;
    }
}

static void rt_vec3_cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

ComputeRaytracer compute_raytrace_create(
    const char* compShaderPath,
    uint32_t    width,
    uint32_t    height,
    uint32_t    maxTriangles,
    uint32_t    maxSpheres)
{
    ComputeRaytracer rt = {};
    if (!compShaderPath || width == 0 || height == 0) {
        LOG_FATAL("compute_raytrace_create: Invalid arguments (shader=%p, %ux%u)",
                  (const void*)compShaderPath, width, height);
    }

    rt.width               = width;
    rt.height              = height;
    rt.maxTriangles        = (maxTriangles > 0) ? maxTriangles : 1;
    rt.maxSpheres          = (maxSpheres   > 0) ? maxSpheres   : 1;
    rt.maxSdfs             = 32;
    rt.maxBvhNodes         = rt.maxTriangles * 2;
    rt.triangleCount       = 0;
    rt.sphereCount         = 0;
    rt.sdfCount            = 0;
    rt.bvhNodeCount        = 0;
    rt.sampleCount         = 0;
    rt.displayInReadLayout = false;

    // 1. Storage images (HDR accumulation + final RGBA8 output) + 1x1 white fallback atlas
    rt.accumTex   = texture_create_storage(rt.width, rt.height, VK_FORMAT_R32G32B32A32_SFLOAT);
    rt.displayTex = texture_create_storage(rt.width, rt.height, VK_FORMAT_R8G8B8A8_UNORM);

    static const uint32_t whitePixel = 0xFFFFFFFFu;
    TextureDesc whiteDesc = {};
    whiteDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    whiteDesc.format   = VK_FORMAT_R8G8B8A8_SRGB;
    whiteDesc.width    = 1;
    whiteDesc.height   = 1;
    whiteDesc.pixels   = (const unsigned char*)&whitePixel;
    rt.defaultWhiteTex = texture_create(&whiteDesc);

    // 2. Host-visible SSBOs for triangles (binding 0), spheres (binding 1), SDFs (binding 5), and BVH (binding 6)
    VkDeviceSize triBytes    = (VkDeviceSize)sizeof(RtTriangle) * rt.maxTriangles;
    VkDeviceSize sphereBytes = (VkDeviceSize)sizeof(RtSphere)   * rt.maxSpheres;
    VkDeviceSize sdfBytes    = (VkDeviceSize)sizeof(RtSdf)      * rt.maxSdfs;
    VkDeviceSize bvhBytes    = (VkDeviceSize)sizeof(RtBvhNode)  * rt.maxBvhNodes;

    vk_create_buffer(
        triBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        &rt.triangleBuffer);

    vk_create_buffer(
        sphereBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        &rt.sphereBuffer);

    vk_create_buffer(
        sdfBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        &rt.sdfBuffer);

    vk_create_buffer(
        bvhBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        &rt.bvhBuffer);

    // 3. ComputeObject with 7 bindings: TriangleSSBO, SphereSSBO, accumImage, displayImage, atlasSampler, SdfSSBO, BvhSSBO
    DescriptorBinding bindings[7] = {};
    bindings[0].binding = 0;
    bindings[0].type    = BINDING_STORAGE_BUFFER;
    bindings[0].buffer  = &rt.triangleBuffer;
    bindings[0].range   = triBytes;

    bindings[1].binding = 1;
    bindings[1].type    = BINDING_STORAGE_BUFFER;
    bindings[1].buffer  = &rt.sphereBuffer;
    bindings[1].range   = sphereBytes;

    bindings[2].binding = 2;
    bindings[2].type    = BINDING_STORAGE_IMAGE;
    bindings[2].texture = &rt.accumTex;

    bindings[3].binding = 3;
    bindings[3].type    = BINDING_STORAGE_IMAGE;
    bindings[3].texture = &rt.displayTex;

    bindings[4].binding = 4;
    bindings[4].type    = BINDING_TEXTURE;
    bindings[4].texture = &rt.defaultWhiteTex;

    bindings[5].binding = 5;
    bindings[5].type    = BINDING_STORAGE_BUFFER;
    bindings[5].buffer  = &rt.sdfBuffer;
    bindings[5].range   = sdfBytes;

    bindings[6].binding = 6;
    bindings[6].type    = BINDING_STORAGE_BUFFER;
    bindings[6].buffer  = &rt.bvhBuffer;
    bindings[6].range   = bvhBytes;

    ComputeObjectDesc compDesc = {};
    compDesc.compShader       = compShaderPath;
    compDesc.pushConstantSize = sizeof(RtPushConstants);
    compDesc.bindings         = bindings;
    compDesc.bindingCount     = 7;
    compDesc.dispatchX        = (rt.width  + 7) / 8;
    compDesc.dispatchY        = (rt.height + 7) / 8;
    compDesc.dispatchZ        = 1;

    rt.computeObj = compute_object_create(&compDesc);

    LOG_INFO("ComputeRaytracer created (%ux%u, maxTris=%u, maxSpheres=%u).",
             rt.width, rt.height, rt.maxTriangles, rt.maxSpheres);
    return rt;
}

void compute_raytrace_set_texture(ComputeRaytracer* rt, const Texture* atlasTex) {
    if (!rt) return;
    const Texture* tex = (atlasTex && atlasTex->imageView != VK_NULL_HANDLE && atlasTex->sampler != VK_NULL_HANDLE)
                             ? atlasTex
                             : &rt->defaultWhiteTex;
    vk_descriptor_write_image(&rt->computeObj.descriptors, 4, tex->imageView, tex->sampler);
}

void compute_raytrace_set_spheres(ComputeRaytracer* rt, const RtSphere* spheres, uint32_t count) {
    if (!rt) return;
    if (!spheres || count == 0) {
        rt->sphereCount = 0;
        return;
    }
    if (count > rt->maxSpheres) count = rt->maxSpheres;
    vk_update_buffer(&rt->sphereBuffer, (void*)spheres, sizeof(RtSphere) * count);
    rt->sphereCount = count;
}

void compute_raytrace_set_sdfs(ComputeRaytracer* rt, const RtSdf* sdfs, uint32_t count) {
    if (!rt) return;
    if (!sdfs || count == 0) {
        rt->sdfCount = 0;
        return;
    }
    if (count > rt->maxSdfs) count = rt->maxSdfs;
    vk_update_buffer(&rt->sdfBuffer, (void*)sdfs, sizeof(RtSdf) * count);
    rt->sdfCount = count;
}

void compute_raytrace_set_triangles(ComputeRaytracer* rt, const RtTriangle* triangles, uint32_t count) {
    if (!rt) return;
    rt->bvhNodeCount = 0;
    rt->hasEmissiveTriangles = false;
    if (!triangles || count == 0) {
        rt->triangleCount = 0;
        return;
    }
    if (count > rt->maxTriangles) count = rt->maxTriangles;
    for (uint32_t i = 0; i < count; i++) {
        if ((int)(triangles[i].emissionMatType[3] + 0.5f) == RT_MAT_EMISSIVE) {
            rt->hasEmissiveTriangles = true;
            break;
        }
    }
    vk_update_buffer(&rt->triangleBuffer, (void*)triangles, sizeof(RtTriangle) * count);
    rt->triangleCount = count;
}

uint32_t compute_raytrace_upload_vertices(
    ComputeRaytracer* rt,
    const Vertex*     verts,
    const uint16_t*   indices,
    size_t            indexCount)
{
    if (!rt) return 0;
    rt->triangleCount        = 0;
    rt->bvhNodeCount         = 0;
    rt->hasEmissiveTriangles = false;
    if (!verts || !indices || indexCount < 3 || !rt->triangleBuffer.mapped) {
        return 0;
    }

    RtTriangle* out = (RtTriangle*)rt->triangleBuffer.mapped;
    uint32_t count = 0;

    for (size_t i = 0; i + 2 < indexCount && count < rt->maxTriangles; i += 3) {
        const Vertex* a = &verts[indices[i + 0]];
        const Vertex* b = &verts[indices[i + 1]];
        const Vertex* c = &verts[indices[i + 2]];

        float e1[3] = { b->pos.x - a->pos.x, b->pos.y - a->pos.y, b->pos.z - a->pos.z };
        float e2[3] = { c->pos.x - a->pos.x, c->pos.y - a->pos.y, c->pos.z - a->pos.z };
        float n[3];
        rt_vec3_cross(e1, e2, n);
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        n[0] /= len; n[1] /= len; n[2] /= len;

        RtTriangle* t = &out[count++];
        t->v0[0] = a->pos.x; t->v0[1] = a->pos.y; t->v0[2] = a->pos.z; t->v0[3] = 0.0f;
        t->v1[0] = b->pos.x; t->v1[1] = b->pos.y; t->v1[2] = b->pos.z; t->v1[3] = 0.0f;
        t->v2[0] = c->pos.x; t->v2[1] = c->pos.y; t->v2[2] = c->pos.z; t->v2[3] = 0.0f;
        t->normal[0] = n[0]; t->normal[1] = n[1]; t->normal[2] = n[2]; t->normal[3] = 0.0f;

        // color.a carries reflectivity (0 = matte diffuse, >0 = reflective metal)
        float refl = a->color.w;
        if (refl < 0.0f) refl = 0.0f;
        if (refl > 1.0f) refl = 1.0f;
        float matType = (refl > 0.01f) ? (float)RT_MAT_METAL : (float)RT_MAT_DIFFUSE;

        t->albedoRoughness[0] = a->color.x;
        t->albedoRoughness[1] = a->color.y;
        t->albedoRoughness[2] = a->color.z;
        t->albedoRoughness[3] = 1.0f - refl;
        t->emissionMatType[0] = 0.0f;
        t->emissionMatType[1] = 0.0f;
        t->emissionMatType[2] = 0.0f;
        t->emissionMatType[3] = matType;
        t->uv01[0]   = a->texCoord.x; t->uv01[1]   = a->texCoord.y;
        t->uv01[2]   = b->texCoord.x; t->uv01[3]   = b->texCoord.y;
        t->uv2Pad[0] = c->texCoord.x; t->uv2Pad[1] = c->texCoord.y;
        t->uv2Pad[2] = 0.0f;          t->uv2Pad[3] = 0.0f;
    }

    rt->triangleCount = count;
    return count;
}

uint32_t compute_raytrace_append_vertices(
    ComputeRaytracer* rt,
    const Vertex*     verts,
    const uint16_t*   indices,
    size_t            indexCount,
    float             roughness,
    Vec3              emission,
    RtMaterialType    matType)
{
    if (!rt || !verts || !indices || indexCount < 3 || !rt->triangleBuffer.mapped) {
        return rt ? rt->triangleCount : 0;
    }

    RtTriangle* out = (RtTriangle*)rt->triangleBuffer.mapped;
    uint32_t count = rt->triangleCount;

    for (size_t i = 0; i + 2 < indexCount && count < rt->maxTriangles; i += 3) {
        const Vertex* a = &verts[indices[i + 0]];
        const Vertex* b = &verts[indices[i + 1]];
        const Vertex* c = &verts[indices[i + 2]];

        float e1[3] = { b->pos.x - a->pos.x, b->pos.y - a->pos.y, b->pos.z - a->pos.z };
        float e2[3] = { c->pos.x - a->pos.x, c->pos.y - a->pos.y, c->pos.z - a->pos.z };
        float n[3];
        rt_vec3_cross(e1, e2, n);
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        n[0] /= len; n[1] /= len; n[2] /= len;

        RtTriangle* t = &out[count++];
        t->v0[0] = a->pos.x; t->v0[1] = a->pos.y; t->v0[2] = a->pos.z; t->v0[3] = 0.0f;
        t->v1[0] = b->pos.x; t->v1[1] = b->pos.y; t->v1[2] = b->pos.z; t->v1[3] = 0.0f;
        t->v2[0] = c->pos.x; t->v2[1] = c->pos.y; t->v2[2] = c->pos.z; t->v2[3] = 0.0f;
        t->normal[0] = n[0]; t->normal[1] = n[1]; t->normal[2] = n[2]; t->normal[3] = 0.0f;

        t->albedoRoughness[0] = a->color.x;
        t->albedoRoughness[1] = a->color.y;
        t->albedoRoughness[2] = a->color.z;
        t->albedoRoughness[3] = roughness;
        t->emissionMatType[0] = emission.x;
        t->emissionMatType[1] = emission.y;
        t->emissionMatType[2] = emission.z;
        t->emissionMatType[3] = (float)matType;
        t->uv01[0]   = a->texCoord.x; t->uv01[1]   = a->texCoord.y;
        t->uv01[2]   = b->texCoord.x; t->uv01[3]   = b->texCoord.y;
        t->uv2Pad[0] = c->texCoord.x; t->uv2Pad[1] = c->texCoord.y;
        t->uv2Pad[2] = 0.0f;          t->uv2Pad[3] = 0.0f;
    }

    rt->triangleCount = count;
    if (matType == RT_MAT_EMISSIVE && count > 0) {
        rt->hasEmissiveTriangles = true;
    }
    return count;
}

static void bvh_update_bounds(const RtTriangle* tris, RtBvhNode* node) {
    node->aabbMin[0] =  1e30f; node->aabbMin[1] =  1e30f; node->aabbMin[2] =  1e30f;
    node->aabbMax[0] = -1e30f; node->aabbMax[1] = -1e30f; node->aabbMax[2] = -1e30f;
    for (uint32_t i = 0; i < node->triCount; i++) {
        const RtTriangle* t = &tris[node->leftFirst + i];
        for (int a = 0; a < 3; a++) {
            float mn = fminf(t->v0[a], fminf(t->v1[a], t->v2[a]));
            float mx = fmaxf(t->v0[a], fmaxf(t->v1[a], t->v2[a]));
            if (mn < node->aabbMin[a]) node->aabbMin[a] = mn;
            if (mx > node->aabbMax[a]) node->aabbMax[a] = mx;
        }
    }
}

static void bvh_subdivide(RtTriangle* tris, RtBvhNode* nodes, uint32_t* nodesUsed, uint32_t maxNodes, uint32_t nodeIdx) {
    RtBvhNode* node = &nodes[nodeIdx];
    bvh_update_bounds(tris, node);

    if (node->triCount <= 4 || (*nodesUsed + 2) > maxNodes) {
        return;
    }

    float ext[3] = {
        node->aabbMax[0] - node->aabbMin[0],
        node->aabbMax[1] - node->aabbMin[1],
        node->aabbMax[2] - node->aabbMin[2],
    };
    int axis = 0;
    if (ext[1] > ext[axis]) axis = 1;
    if (ext[2] > ext[axis]) axis = 2;
    if (ext[axis] < 1e-5f) return;

    float splitPos = node->aabbMin[axis] + ext[axis] * 0.5f;

    uint32_t first = node->leftFirst;
    uint32_t count = node->triCount;
    int i = (int)first;
    int j = (int)(first + count - 1);
    while (i <= j) {
        float c = (tris[i].v0[axis] + tris[i].v1[axis] + tris[i].v2[axis]) / 3.0f;
        if (c < splitPos) {
            i++;
        } else {
            RtTriangle tmp = tris[i];
            tris[i] = tris[j];
            tris[j] = tmp;
            j--;
        }
    }

    uint32_t leftCount = (uint32_t)(i - (int)first);
    if (leftCount == 0 || leftCount == count) {
        leftCount = count / 2;
    }

    uint32_t leftIdx  = *nodesUsed;
    uint32_t rightIdx = leftIdx + 1;
    *nodesUsed += 2;

    nodes[leftIdx].leftFirst  = first;
    nodes[leftIdx].triCount   = leftCount;
    nodes[rightIdx].leftFirst = first + leftCount;
    nodes[rightIdx].triCount  = count - leftCount;

    node->leftFirst = leftIdx;
    node->triCount  = 0;

    bvh_subdivide(tris, nodes, nodesUsed, maxNodes, leftIdx);
    bvh_subdivide(tris, nodes, nodesUsed, maxNodes, rightIdx);
}

uint32_t compute_raytrace_build_bvh(ComputeRaytracer* rt) {
    if (!rt || rt->triangleCount == 0 || !rt->triangleBuffer.mapped || !rt->bvhBuffer.mapped) {
        if (rt) rt->bvhNodeCount = 0;
        return 0;
    }

    RtTriangle* tris  = (RtTriangle*)rt->triangleBuffer.mapped;
    RtBvhNode*  nodes = (RtBvhNode*)rt->bvhBuffer.mapped;

    uint32_t nodesUsed = 1;
    nodes[0].leftFirst = 0;
    nodes[0].triCount  = rt->triangleCount;

    bvh_subdivide(tris, nodes, &nodesUsed, rt->maxBvhNodes, 0);
    rt->bvhNodeCount = nodesUsed;

    // Upload static triangles and BVH into fast DEVICE_LOCAL VRAM
    if (rt->deviceTriangleBuffer.handle != VK_NULL_HANDLE) {
        vk_destroy_buffer(&rt->deviceTriangleBuffer);
    }
    if (rt->deviceBvhBuffer.handle != VK_NULL_HANDLE) {
        vk_destroy_buffer(&rt->deviceBvhBuffer);
    }

    VkDeviceSize usedTriBytes = (VkDeviceSize)sizeof(RtTriangle) * rt->triangleCount;
    VkDeviceSize usedBvhBytes = (VkDeviceSize)sizeof(RtBvhNode)  * rt->bvhNodeCount;

    vk_create_buffer(
        usedTriBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        &rt->deviceTriangleBuffer);
    vk_copy_buffer(rt->triangleBuffer.handle, 0, rt->deviceTriangleBuffer.handle, 0, usedTriBytes);

    vk_create_buffer(
        usedBvhBytes,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        &rt->deviceBvhBuffer);
    vk_copy_buffer(rt->bvhBuffer.handle, 0, rt->deviceBvhBuffer.handle, 0, usedBvhBytes);

    vk_descriptor_write_buffer(&rt->computeObj.descriptors, 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &rt->deviceTriangleBuffer, usedTriBytes);
    vk_descriptor_write_buffer(&rt->computeObj.descriptors, 6, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &rt->deviceBvhBuffer, usedBvhBytes);

    LOG_INFO("ComputeRaytracer BVH built (DEVICE_LOCAL VRAM): %u triangles -> %u nodes.", rt->triangleCount, rt->bvhNodeCount);
    return nodesUsed;
}

void compute_raytrace_clear_bvh(ComputeRaytracer* rt) {
    if (rt) rt->bvhNodeCount = 0;
}

void compute_raytrace_reset_accum(ComputeRaytracer* rt) {
    if (rt) rt->sampleCount = 0;
}

void compute_raytrace_process(ComputeRaytracer* rt, VkCommandBuffer cmd, const RtFrameParams* params) {
    if (!rt || !params) return;

    float fwd[3] = {
        params->camTarget.x - params->camPos.x,
        params->camTarget.y - params->camPos.y,
        params->camTarget.z - params->camPos.z
    };
    rt_vec3_norm(fwd);

    float worldUp[3] = { params->camUp.x, params->camUp.y, params->camUp.z };
    if (worldUp[0] == 0.0f && worldUp[1] == 0.0f && worldUp[2] == 0.0f) {
        if (params->upAxis == 1) { worldUp[2] = 1.0f; }
        else                     { worldUp[1] = 1.0f; }
    }

    float right[3], up[3];
    rt_vec3_cross(fwd, worldUp, right);
    rt_vec3_norm(right);
    rt_vec3_cross(right, fwd, up);

    float sun[3] = { params->lightDir.x, params->lightDir.y, params->lightDir.z };
    if (sun[0] == 0.0f && sun[1] == 0.0f && sun[2] == 0.0f) {
        sun[0] = 0.55f; sun[1] = 0.65f; sun[2] = -0.52f;
    }
    rt_vec3_norm(sun);

    uint32_t flags = params->sceneFlags;
    if (params->renderMode == RT_MODE_WHITTED) {
        flags |= RT_FLAG_WHITTED;
    } else {
        flags &= ~RT_FLAG_WHITTED;
    }
    if (rt->hasEmissiveTriangles) {
        flags |= RT_FLAG_HAS_EMISSIVE_TRIS;
    } else {
        flags &= ~RT_FLAG_HAS_EMISSIVE_TRIS;
    }

    RtPushConstants pc = {};
    pc.camPos[0]    = params->camPos.x;
    pc.camPos[1]    = params->camPos.y;
    pc.camPos[2]    = params->camPos.z;
    pc.camPos[3]    = (params->fovScale > 0.0f) ? params->fovScale : 1.65f;
    pc.camFwd[0]    = fwd[0];
    pc.camFwd[1]    = fwd[1];
    pc.camFwd[2]    = fwd[2];
    pc.camFwd[3]    = (float)rt->width / (float)rt->height;
    pc.camRight[0]  = right[0];
    pc.camRight[1]  = right[1];
    pc.camRight[2]  = right[2];
    pc.camRight[3]  = sun[0];
    pc.camUp[0]     = up[0];
    pc.camUp[1]     = up[1];
    pc.camUp[2]     = up[2];
    pc.camUp[3]     = sun[1];
    pc.lightInfo[0] = sun[2];
    pc.lightInfo[1] = params->lightDir.w;
    pc.lightInfo[2] = (float)params->upAxis;
    pc.lightInfo[3] = (float)params->skyMode;
    pc.sampleCount   = rt->sampleCount;
    pc.triangleCount = rt->triangleCount;
    pc.sphereCount   = rt->sphereCount;
    pc.flags         = flags;
    pc.sdfCount      = rt->sdfCount;
    pc.time          = params->time;
    pc.bvhNodeCount  = rt->bvhNodeCount;

    // Transition displayTex back to GENERAL if it was read by graphics on the previous frame
    if (rt->displayInReadLayout) {
        vk_transition_image_layout_fast(&context, cmd, rt->displayTex.image.handle, VK_FORMAT_R8G8B8A8_UNORM,
                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
    }

    compute_object_set_push_constants(&rt->computeObj, &pc, sizeof(RtPushConstants));
    compute_object_bind(&rt->computeObj, cmd, NULL);
    compute_object_dispatch(&rt->computeObj, cmd, 0, 0, 0);

    // Ensure accumTex writes finish before next frame's compute read
    vk_cmd_compute_barrier(cmd);

    // Transition displayTex to SHADER_READ_ONLY_OPTIMAL for graphics sampling
    vk_transition_image_layout_fast(&context, cmd, rt->displayTex.image.handle, VK_FORMAT_R8G8B8A8_UNORM,
                                    VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, 1);
    rt->displayInReadLayout = true;

    if (params->renderMode == RT_MODE_PATH_TRACE) {
        rt->sampleCount++;
    }
}

void compute_raytrace_destroy(ComputeRaytracer* rt) {
    if (!rt) return;
    compute_object_destroy(&rt->computeObj);
    vk_destroy_buffer(&rt->triangleBuffer);
    vk_destroy_buffer(&rt->sphereBuffer);
    vk_destroy_buffer(&rt->sdfBuffer);
    vk_destroy_buffer(&rt->bvhBuffer);
    if (rt->deviceTriangleBuffer.handle != VK_NULL_HANDLE) vk_destroy_buffer(&rt->deviceTriangleBuffer);
    if (rt->deviceBvhBuffer.handle != VK_NULL_HANDLE)      vk_destroy_buffer(&rt->deviceBvhBuffer);
    vk_destroy_texture(&context, &rt->accumTex);
    vk_destroy_texture(&context, &rt->displayTex);
    vk_destroy_texture(&context, &rt->defaultWhiteTex);
    memset(rt, 0, sizeof(ComputeRaytracer));
}
