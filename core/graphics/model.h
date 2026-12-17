#ifndef MODEL_H
#define MODEL_H

#include "vulkan/vk_renderer.h"
#include "../memory/dynamic_allocator.h"
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void load_model(struct Vertex** model_vertices, int* model_vertexCount,
                uint16_t** model_indices, int* model_indexCount,
                const char* modelPath, DynamicAllocator* alloc);

#ifdef __cplusplus
}
#endif

#endif // MODEL_H
