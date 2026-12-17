#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vulkan/vulkan.h>
#include "../../../core/graphics/vulkan/vulkan_core.h"

extern VulkanContext context;

struct StorageBufferObject {
    float data[256];
};

struct MatMulPushConstants {
    uint32_t M;
    uint32_t K;
    uint32_t N;
    uint32_t pad;
};

struct RowReducePushConstants {
    uint32_t M;
    uint32_t N;
    uint32_t pad0;
    uint32_t pad1;
};

struct RowStat {
    float sum;
    float l2Norm;
};

int main() {
    printf("Initializing Headless Vulkan Compute...\n");
    init_vulkan_core(NULL);
    init_compute_resources();

    // =========================================================================
    // TEST 1: Self-Contained 1-In / 1-Out ComputeObject (vector_add.comp.spv)
    // =========================================================================
    printf("\n--- [Test 1] Self-Contained ComputeObject (vector_add.comp.spv) ---\n");
    ComputeObject computeObj = compute_object_create({
        .compShader = "shaders/compiled/vector_add.comp.spv",
        .inputSize  = sizeof(StorageBufferObject),
        .outputSize = sizeof(StorageBufferObject),
        .dispatchX  = 4,
        .dispatchY  = 4,
        .dispatchZ  = 1,
    });

    StorageBufferObject inputData = {};
    for (int i = 0; i < 256; i++) {
        inputData.data[i] = (float)i;
    }
    update_compute_input(&computeObj, &inputData, sizeof(StorageBufferObject), 0);

    VkCommandBuffer cmd = vk_acquire_compute_command();
    vk_cmd_begin(cmd);
    computeObj.pushConstants.numInputs = 128;
    compute_object_bind(&computeObj, cmd, NULL);
    compute_object_dispatch(&computeObj, cmd, 0, 0, 0);
    vk_cmd_end(cmd);
    vk_submit_compute(cmd);

    StorageBufferObject* output = (StorageBufferObject*)get_compute_output(&computeObj);
    for (int i = 0; i < 5; i++) {
        printf("  Index %2d: in[i]=%.1f + in[i+128]=%.1f => out=%.1f\n",
               i, inputData.data[i], inputData.data[i + 128], output->data[i]);
    }
    save_compute_output_to_csv(&computeObj, "compute_output.csv", 128, 8);
    compute_object_destroy(&computeObj);

    // =========================================================================
    // TEST 2: Chained Compute Pipeline (Tiled MatMul -> Parallel Row Reduction)
    //   - Pass 1: 16x16 shared-memory tiled matrix multiply C = A * B (64x64)
    //   - Barrier: vk_cmd_compute_barrier
    //   - Pass 2: 64-thread parallel tree-reduction per row (sum & L2 norm)
    // =========================================================================
    printf("\n--- [Test 2] Chained Compute Pipeline (Tiled MatMul -> Parallel Row Reduction) ---\n");
    const uint32_t M = 64, K = 64, N = 64;

    VkBufferUsageFlags ssboUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    VkMemoryPropertyFlags hostProps = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    VulkanBuffer bufA = {}, bufB = {}, bufC = {}, bufStats = {};
    vk_create_buffer(M * K * sizeof(float), ssboUsage, hostProps, &bufA);
    vk_create_buffer(K * N * sizeof(float), ssboUsage, hostProps, &bufB);
    vk_create_buffer(M * N * sizeof(float), ssboUsage, hostProps, &bufC);
    vk_create_buffer(M * sizeof(RowStat),   ssboUsage, hostProps, &bufStats);

    float* hA = (float*)bufA.mapped;
    float* hB = (float*)bufB.mapped;
    for (uint32_t i = 0; i < M * K; i++) hA[i] = sinf((float)i * 0.13f) * 0.5f;
    for (uint32_t i = 0; i < K * N; i++) hB[i] = cosf((float)i * 0.07f) * 0.5f;

    DescriptorBinding matmulBindings[] = {
        { .binding = 0, .type = BINDING_STORAGE_BUFFER, .buffer = &bufA },
        { .binding = 1, .type = BINDING_STORAGE_BUFFER, .buffer = &bufB },
        { .binding = 2, .type = BINDING_STORAGE_BUFFER, .buffer = &bufC },
    };

    ComputeObject matmulObj = compute_object_create({
        .compShader       = "shaders/compiled/tiled_matmul.comp.spv",
        .pushConstantSize = sizeof(MatMulPushConstants),
        .bindings         = matmulBindings,
        .bindingCount     = 3,
        .dispatchX        = (N + 15) / 16,
        .dispatchY        = (M + 15) / 16,
        .dispatchZ        = 1,
    });

    DescriptorBinding reduceBindings[] = {
        { .binding = 0, .type = BINDING_STORAGE_BUFFER, .buffer = &bufC },
        { .binding = 1, .type = BINDING_STORAGE_BUFFER, .buffer = &bufStats },
    };

    ComputeObject reduceObj = compute_object_create({
        .compShader       = "shaders/compiled/row_reduce.comp.spv",
        .pushConstantSize = sizeof(RowReducePushConstants),
        .bindings         = reduceBindings,
        .bindingCount     = 2,
        .dispatchX        = M,
        .dispatchY        = 1,
        .dispatchZ        = 1,
    });

    MatMulPushConstants matmulPC = { M, K, N, 0 };
    RowReducePushConstants reducePC = { M, N, 0, 0 };
    compute_object_set_push_constants(&matmulObj, &matmulPC, sizeof(matmulPC));
    compute_object_set_push_constants(&reduceObj, &reducePC, sizeof(reducePC));

    cmd = vk_acquire_compute_command();
    vk_cmd_begin(cmd);
    compute_object_bind(&matmulObj, cmd, NULL);
    compute_object_dispatch(&matmulObj, cmd, 0, 0, 0);
    vk_cmd_compute_barrier(cmd);
    compute_object_bind(&reduceObj, cmd, NULL);
    compute_object_dispatch(&reduceObj, cmd, 0, 0, 0);
    vk_cmd_end(cmd);
    vk_submit_compute(cmd);

    // CPU reference verification
    RowStat* gpuStats = (RowStat*)bufStats.mapped;
    float maxSumErr = 0.0f;
    float maxNormErr = 0.0f;
    for (uint32_t r = 0; r < M; r++) {
        float cpuSum = 0.0f;
        float cpuSq  = 0.0f;
        for (uint32_t c = 0; c < N; c++) {
            float acc = 0.0f;
            for (uint32_t k = 0; k < K; k++) {
                acc += hA[r * K + k] * hB[k * N + c];
            }
            cpuSum += acc;
            cpuSq  += acc * acc;
        }
        float cpuNorm = sqrtf(cpuSq);
        float sumErr  = fabsf(gpuStats[r].sum    - cpuSum);
        float normErr = fabsf(gpuStats[r].l2Norm - cpuNorm);
        if (sumErr  > maxSumErr)  maxSumErr  = sumErr;
        if (normErr > maxNormErr) maxNormErr = normErr;
        if (r < 5) {
            printf("  Row %2u: GPU=(sum=%8.4f, norm=%8.4f) | CPU=(sum=%8.4f, norm=%8.4f)\n",
                   r, gpuStats[r].sum, gpuStats[r].l2Norm, cpuSum, cpuNorm);
        }
    }
    printf("  Max error vs CPU: sum=%.6f, L2 norm=%.6f => %s\n",
           maxSumErr, maxNormErr, (maxSumErr < 1e-3f && maxNormErr < 1e-3f) ? "PASS" : "FAIL");

    compute_object_destroy(&reduceObj);
    compute_object_destroy(&matmulObj);
    vk_destroy_buffer(&bufStats);
    vk_destroy_buffer(&bufC);
    vk_destroy_buffer(&bufB);
    vk_destroy_buffer(&bufA);

    cleanup_compute();
    cleanup_vulkan_core();
    return 0;
}
