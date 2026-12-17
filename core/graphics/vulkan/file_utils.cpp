#include "../logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "../../memory/safe_memory.h"

#define STB_IMAGE_IMPLEMENTATION

#include <stb/stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION

#include <stb/stb_image_write.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"
#include "file_utils.h"
#include <dirent.h>

void get_all_files_in_directory(const char* dirPath, const char* extension, char outPaths[][256], int* outCount, int maxFiles) {
    if (!dirPath || !outPaths || !outCount || *outCount >= maxFiles) return;
    
    DIR* dir = opendir(dirPath);
    if (!dir) return;

    struct dirent* entry;
    size_t extLen = extension ? strlen(extension) : 0;

    while ((entry = readdir(dir)) != NULL && *outCount < maxFiles) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;

        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", dirPath, entry->d_name);

        DIR* subDir = opendir(path);
        if (subDir) {
            closedir(subDir);
            get_all_files_in_directory(path, extension, outPaths, outCount, maxFiles);
        } else {
            size_t nameLen = strlen(entry->d_name);
            if (!extension || (nameLen > extLen && strcmp(entry->d_name + nameLen - extLen, extension) == 0)) {
                strncpy(outPaths[*outCount], path, 255);
                outPaths[*outCount][255] = '\0';
                (*outCount)++;
            }
        }
    }
    closedir(dir);
}

char* read_file(const char* filename, size_t* fileSize) {

    if (!filename || !fileSize) {
        LOG_FATAL("Invalid arguments (filename=%p, fileSize=%p)", 
                  (void*)filename, (void*)fileSize);
    }
    
    FILE* file = fopen(filename, "rb");

    if (!file) {
        LOG_FATAL("Failed to open file: %s", filename);
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    *fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (*fileSize <= 0) {
        fclose(file);
        LOG_FATAL("File '%s' is empty or invalid (size=%ld)", filename, *fileSize);
    }

    char* buffer = (char*)arena_alloc(&g_scratchArena, *fileSize);
    if (!buffer) {
        fclose(file);
        LOG_FATAL("Failed to allocate %zu bytes for file '%s'", *fileSize, filename);
    }

    size_t bytesRead = fread(buffer, 1, *fileSize, file);
    if (bytesRead != *fileSize) {
        fclose(file);
        LOG_FATAL("Read only %zu of %zu bytes from '%s'", bytesRead, *fileSize, filename);
    }

    fclose(file);

    return buffer;
}

int parse_obj(ModelData* model, const char* filename, DynamicAllocator* alloc) {
    
    if (!model || !filename) {
        LOG_FATAL("Invalid arguments (model=%p, filename=%p)", 
                  (void*)model, (void*)filename);
    }
    
    FILE* file = fopen(filename, "r");

    if (!file) {
        LOG_FATAL("Failed to open OBJ file '%s'", filename);
    }
    

    char line[256];
    size_t vCount = 0, vtCount = 0, vnCount = 0, fCount = 0;
    size_t vCapacity = 128, vtCapacity = 128, vnCapacity = 128, fCapacity = 256;

    model->positions = (Vec3*)dynamic_allocator_alloc(alloc, vCapacity * sizeof(Vec3));
    model->texcoords = (Vec2*)dynamic_allocator_alloc(alloc, vtCapacity * sizeof(Vec2));
    model->normals = (Vec3*)dynamic_allocator_alloc(alloc, vnCapacity * sizeof(Vec3));
    model->indices = (FaceIndex*)dynamic_allocator_alloc(alloc, fCapacity * sizeof(FaceIndex));

    if (!model->positions || !model->texcoords || !model->normals || !model->indices) {
        fclose(file);
        LOG_FATAL("Initial memory allocation failed for '%s'", filename);
    }

    while (fgets(line, sizeof(line), file)) {
        if (strncmp(line, "v ", 2) == 0) {
            if (vCount >= vCapacity) {
                vCapacity *= 2;
                Vec3* new_pos = (Vec3*)dynamic_allocator_realloc(alloc, model->positions, vCapacity * sizeof(Vec3));
                if (!new_pos) {
                    fclose(file);
                    LOG_FATAL("Failed to reallocate positions (%zu elements) for '%s'", vCapacity, filename);
                }
                model->positions = new_pos;
            }
            
            if (sscanf(line, "v %f %f %f", &model->positions[vCount].x, &model->positions[vCount].y, &model->positions[vCount].z) == 3) {
                vCount++;
            }
        } else if (strncmp(line, "vt ", 3) == 0) {
            if (vtCount >= vtCapacity) {
                vtCapacity *= 2;
                Vec2* new_texcoords = (Vec2*)dynamic_allocator_realloc(alloc, model->texcoords, vtCapacity * sizeof(Vec2));
                if (!new_texcoords) {
                    fclose(file);
                    LOG_FATAL("Failed to reallocate texture coordinates (%zu elements) for '%s'", vtCapacity, filename);
                }
                model->texcoords = new_texcoords;
            }
            if (sscanf(line, "vt %f %f", &model->texcoords[vtCount].x, &model->texcoords[vtCount].y) == 2) {
                vtCount++;
            }
        } else if (strncmp(line, "vn ", 3) == 0) {
            if (vnCount >= vnCapacity) {
                vnCapacity *= 2;
                Vec3* new_normals = (Vec3*)dynamic_allocator_realloc(alloc, model->normals, vnCapacity * sizeof(Vec3));
                if (!new_normals) {
                    fclose(file);
                    LOG_FATAL("Failed to reallocate normals (%zu elements) for '%s'", vnCapacity, filename);
                }
                model->normals = new_normals;
            }
            if (sscanf(line, "vn %f %f %f", &model->normals[vnCount].x, &model->normals[vnCount].y, &model->normals[vnCount].z) == 3) {
                vnCount++;
            }
        } else if (strncmp(line, "f ", 2) == 0) {
            if (fCount + 3 > fCapacity) {
                fCapacity *= 2;
                FaceIndex* new_indices = (FaceIndex*)dynamic_allocator_realloc(alloc, model->indices, fCapacity * sizeof(FaceIndex));
                if (!new_indices) {
                    fclose(file);
                    LOG_FATAL("Failed to reallocate indices (%zu elements) for '%s'", fCapacity, filename);
                }
                model->indices = new_indices;
            }
            int v1, vt1, vn1, v2, vt2, vn2, v3, vt3, vn3;
            if (sscanf(line, "f %d/%d/%d %d/%d/%d %d/%d/%d", 
                    &v1, &vt1, &vn1, 
                    &v2, &vt2, &vn2, 
                    &v3, &vt3, &vn3) == 9) {
                model->indices[fCount++] = (FaceIndex){(uint16_t)(v1 - 1), (uint16_t)(vt1 - 1), (uint16_t)(vn1 - 1)};
                model->indices[fCount++] = (FaceIndex){(uint16_t)(v2 - 1), (uint16_t)(vt2 - 1), (uint16_t)(vn2 - 1)};
                model->indices[fCount++] = (FaceIndex){(uint16_t)(v3 - 1), (uint16_t)(vt3 - 1), (uint16_t)(vn3 - 1)};
            }
        }
    }

    fclose(file);

    if (vCount == 0 || fCount == 0) {
        LOG_FATAL("OBJ file '%s' has no valid vertices (%zu) or faces (%zu)", 
                  filename, vCount, fCount);
    }

    model->vertexCount = vCount;
    model->indexCount = fCount;

    return 1;
}

unsigned char *load_font_bitmap(const char *font_path, char character, int pixel_height, 
                                int *out_width, int *out_height, int *x_offset, int *y_offset) {
    
    if (!font_path || !out_width || !out_height || !x_offset || !y_offset) {
        LOG_FATAL("Invalid arguments (font_path=%p, out_w=%p, out_h=%p, x_off=%p, y_off=%p)",
                  (void*)font_path, (void*)out_width, (void*)out_height, (void*)x_offset, (void*)y_offset);
    }
    
    FILE *fontFile = fopen(font_path, "rb");
    
    if (!fontFile) {
        LOG_FATAL("Failed to open font file '%s'", font_path);
    }

    fseek(fontFile, 0, SEEK_END);
    long size = ftell(fontFile);
    fseek(fontFile, 0, SEEK_SET);

    if (size <= 0) {
        fclose(fontFile);
        LOG_FATAL("Font file '%s' is empty or invalid (size=%ld)", font_path, size);
    }

    size_t temp_offset = g_scratchArena.offset;
    unsigned char *fontBuffer = (unsigned char *)arena_alloc(&g_scratchArena, size);
    if (!fontBuffer) {
        fclose(fontFile);
        LOG_FATAL("Memory allocation failed for font buffer (%ld bytes)", size);
    }
    if (fread(fontBuffer, 1, size, fontFile) != (size_t)size) {
        fclose(fontFile);
        LOG_FATAL("Failed to read entire font file '%s'", font_path);
    }
    
    fclose(fontFile);

    stbtt_fontinfo font;
    if (!stbtt_InitFont(&font, fontBuffer, stbtt_GetFontOffsetForIndex(fontBuffer, 0))) {
        LOG_FATAL("Failed to parse TTF font file '%s'", font_path);
    }

    float scale = stbtt_ScaleForPixelHeight(&font, pixel_height);
    unsigned char *bitmap = stbtt_GetCodepointBitmap(&font, 0, scale, character, 
                                                     out_width, out_height, x_offset, y_offset);

    // Manually "free" the temporary font buffer since we only needed it to extract the bitmap
    g_scratchArena.offset = temp_offset;

    return bitmap;
}


unsigned char* load_image_pixels(const char* filepath, int* width, int* height) {
    
    if (!filepath || !width || !height) {
        LOG_FATAL("Invalid arguments (filepath=%p, width=%p, height=%p)", 
                  (void*)filepath, (void*)width, (void*)height);
    }
    
    int texWidth, texHeight, texChannels;
    stbi_uc* pixels = stbi_load(filepath, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
    
    if (!pixels) {
        LOG_FATAL("Failed to load texture file '%s'", filepath);
    }

    size_t imageSize = (size_t)(texWidth * texHeight * 4);
    unsigned char* pixelData = (unsigned char*)arena_alloc(&g_scratchArena, imageSize);
    if (!pixelData) {
        stbi_image_free(pixels);
        LOG_FATAL("Failed to allocate %llu bytes for '%s'", 
                  (unsigned long long)imageSize, filepath);
    }
    
    safe_memcpy(pixelData, imageSize, pixels, imageSize);
    stbi_image_free(pixels);
    
    *width = texWidth;
    *height = texHeight;
    
    return pixelData;
}

void save_image_png(const char* filename, unsigned char* raw_pixels, uint32_t width, uint32_t height, bool is_bgra) {
    
    
    if (!filename || !raw_pixels || width == 0 || height == 0) {
        LOG_FATAL("Invalid arguments (filename=%p, raw_pixels=%p, %ux%u)", 
                  (void*)filename, (void*)raw_pixels, width, height);
    }
    uint32_t bufferSize = width * height * 4;
    unsigned char* formatted_pixels = (unsigned char*)arena_alloc(&g_scratchArena, bufferSize);
    if (!formatted_pixels) {
        LOG_FATAL("Failed to allocate %u bytes for screenshot buffer", bufferSize);
    }

    
    
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint32_t src_index = ((height - 1 - y) * width + x) * 4;
            uint32_t dst_index = (y * width + x) * 4;

            if (is_bgra) {
                formatted_pixels[dst_index + 0] = raw_pixels[src_index + 2]; // R <- B
                formatted_pixels[dst_index + 1] = raw_pixels[src_index + 1]; // G
                formatted_pixels[dst_index + 2] = raw_pixels[src_index + 0]; // B <- R
                formatted_pixels[dst_index + 3] = raw_pixels[src_index + 3]; // A
            } else {
                formatted_pixels[dst_index + 0] = raw_pixels[src_index + 0];
                formatted_pixels[dst_index + 1] = raw_pixels[src_index + 1];
                formatted_pixels[dst_index + 2] = raw_pixels[src_index + 2];
                formatted_pixels[dst_index + 3] = raw_pixels[src_index + 3];
            }
        }
    }

    if (!stbi_write_png(filename, width, height, 4, formatted_pixels, width * 4)) {
        LOG_ERROR("Failed to write PNG: %s", filename);
    } else {
        LOG_INFO("Screenshot saved: %s", filename);
    }
}

void write_float_array_to_csv(

    const char* path,

    const float* data,

    size_t rows,

    size_t cols,

    bool overwrite

) {

    if (!path || !data) {

        LOG_FATAL("Invalid parameters (path=%p, data=%p)", 
                  (void*)path, (void*)data);

    }

    if (rows == 0 || cols == 0) {
        LOG_WARN("Empty array dimensions (%zu x %zu), skipping write to '%s'", 
                 rows, cols, path);
        return;
    }





    // Open file

    const char* mode = overwrite ? "w" : "a";

    FILE* file = fopen(path, mode);

    if (!file) {
        LOG_ERROR("Failed to open file '%s'", path);
        return;
    }



    // Write header (if overwriting)

    if (overwrite) {

        for (size_t col = 0; col < cols; col++) {

            fprintf(file, "col%zu", col);

            if (col < cols - 1) fprintf(file, ",");

        }

        fprintf(file, "\n");

    }



    // Write data rows

    for (size_t row = 0; row < rows; row++) {

        for (size_t col = 0; col < cols; col++) {

            size_t index = row * cols + col;

            fprintf(file, "%.6f", data[index]);

            if (col < cols - 1) fprintf(file, ",");

        }

        fprintf(file, "\n");

    }



    fclose(file);

    LOG_INFO("Saved CSV to '%s' (%zu x %zu)", path, rows, cols);

}
