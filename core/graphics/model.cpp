#include "model.h"
#include "../logger.h"
#include "vulkan/file_utils.h"
#include <stdlib.h>
#include <string.h>

void load_model(struct Vertex** model_vertices, int* model_vertexCount, uint16_t** model_indices, int* model_indexCount, const char* modelPath, DynamicAllocator* alloc) {
    if (!model_vertices || !model_vertexCount || !model_indices || !model_indexCount || !modelPath) {
        LOG_FATAL("Invalid arguments (verts=%p, vCount=%p, indices=%p, iCount=%p, path=%s)",
                  (void*)model_vertices, (void*)model_vertexCount, 
                  (void*)model_indices, (void*)model_indexCount, 
                  modelPath ? modelPath : "NULL");
    }

    ModelData model = {0};

    if (!parse_obj(&model, modelPath, alloc)) {
        dynamic_allocator_free(alloc, model.positions);
        dynamic_allocator_free(alloc, model.texcoords);
        dynamic_allocator_free(alloc, model.normals);
        dynamic_allocator_free(alloc, model.indices);
        LOG_FATAL("Failed to load OBJ model '%s'", modelPath);
    }

    *model_vertices = (struct Vertex*)dynamic_allocator_calloc(alloc, model.indexCount * sizeof(struct Vertex));
    *model_indices = (uint16_t*)dynamic_allocator_alloc(alloc, model.indexCount * sizeof(uint16_t));

    if (!*model_vertices || !*model_indices) {
        dynamic_allocator_free(alloc, model.positions);
        dynamic_allocator_free(alloc, model.texcoords);
        dynamic_allocator_free(alloc, model.normals);
        dynamic_allocator_free(alloc, model.indices);
        LOG_FATAL("Model '%s' has %zu indices, exceeding 16-bit limit (65535)", modelPath, model.indexCount);
    }

    for (size_t i = 0; i < model.indexCount; i++) {
        (*model_vertices)[i].pos = model.positions[model.indices[i].v_idx];
        (*model_vertices)[i].texCoord = model.texcoords[model.indices[i].vt_idx];
        (*model_indices)[i] = (uint16_t)i;
    }

    *model_vertexCount = model.indexCount;
    *model_indexCount = model.indexCount;

    dynamic_allocator_free(alloc, model.positions);
    dynamic_allocator_free(alloc, model.texcoords);
    dynamic_allocator_free(alloc, model.normals);
    dynamic_allocator_free(alloc, model.indices);
}
