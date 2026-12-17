#include "atlas.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../memory/arena.h"
#include "../../memory/safe_memory.h"
#include "../../logger.h"
#include "../vulkan/file_utils.h"
#include "stb/stb_truetype.h"

static unsigned char* atlas_build_pixels(PixelBuffer* pixelArray, int count, int* outWidth, int* outHeight, AtlasRegion* atlas) {
    if (!pixelArray || count <= 0 || !outWidth || !outHeight || !atlas) {
        LOG_FATAL("Invalid arguments (pixelArray=%p, count=%d, outWidth=%p, outHeight=%p, atlas=%p)",
                  (void*)pixelArray, count, (void*)outWidth, (void*)outHeight, (void*)atlas);
    }
    
    const int MAX_GPU_WIDTH = 16384;
    int atlasWidth = 0;
    int atlasHeight = 0;

    // Validate all source images upfront
    for (int i = 0; i < count; i++) {
        if (!pixelArray[i].pixels || pixelArray[i].width <= 0 || pixelArray[i].height <= 0) {
            LOG_FATAL("Atlas image %d is invalid or uninitialized (pixels=%p, %dx%d)",
                      i, (void*)pixelArray[i].pixels, pixelArray[i].width, pixelArray[i].height);
        }
        if (pixelArray[i].width > MAX_GPU_WIDTH || pixelArray[i].height > MAX_GPU_WIDTH) {
            LOG_FATAL("Atlas image %d exceeds MAX_GPU_WIDTH (%dx%d)",
                      i, pixelArray[i].width, pixelArray[i].height);
        }
    }

    // 1. Determine Dimensions with 2D Row Wrapping
    int currentRowWidth = 0;
    int maxRowHeight = 0;
    int totalHeight = 0;

    for (int i = 0; i < count; i++) {
        if (currentRowWidth + pixelArray[i].width > MAX_GPU_WIDTH) {
            if (currentRowWidth > atlasWidth) atlasWidth = currentRowWidth;
            totalHeight += maxRowHeight;
            currentRowWidth = pixelArray[i].width;
            maxRowHeight = pixelArray[i].height;
        } else {
            currentRowWidth += pixelArray[i].width;
            if (pixelArray[i].height > maxRowHeight) maxRowHeight = pixelArray[i].height;
        }
    }
    if (currentRowWidth > atlasWidth) atlasWidth = currentRowWidth;
    totalHeight += maxRowHeight;
    atlasHeight = totalHeight;

    if (atlasWidth <= 0 || atlasHeight <= 0) {
        LOG_FATAL("Calculated invalid atlas size (%dx%d)", atlasWidth, atlasHeight);
    }

    // Allocate continuous RGBA scratch memory
    unsigned char* atlasPixels = (unsigned char*)arena_alloc(&g_scratchArena, (size_t)atlasWidth * atlasHeight * 4);
    if (!atlasPixels) {
        LOG_FATAL("Failed to allocate scratch memory for atlas (%dx%d RGBA)", atlasWidth, atlasHeight);
    }
    memset(atlasPixels, 0, (size_t)atlasWidth * atlasHeight * 4);

    // 2. Copy Pixels and Set UVs with 2D Row Wrapping
    int currentX = 0;
    int currentY = 0;
    int rowTallest = 0;

    for (int i = 0; i < count; i++) {
        int w = pixelArray[i].width;
        int h = pixelArray[i].height;

        if (currentX + w > MAX_GPU_WIDTH) {
            currentX = 0;
            currentY += rowTallest;
            rowTallest = 0;
        }

        if (h > rowTallest) rowTallest = h;

        for (int row = 0; row < h; row++) {
            size_t destOffset = ((size_t)(currentY + row) * atlasWidth + currentX) * 4;
            size_t srcOffset = (size_t)row * w * 4;
            safe_memcpy(atlasPixels + destOffset, ((size_t)atlasWidth * atlasHeight * 4) - destOffset, pixelArray[i].pixels + srcOffset, w * 4);
        }

        atlas[i].u0 = (float)currentX / atlasWidth;
        atlas[i].v0 = (float)currentY / atlasHeight;
        atlas[i].u1 = (float)(currentX + w) / atlasWidth;
        atlas[i].v1 = (float)(currentY + h) / atlasHeight;
        if (atlas[i].width == 0) atlas[i].width = w;
        if (atlas[i].height == 0) atlas[i].height = h;
        if (atlas[i].advance == 0) atlas[i].advance = w;

        currentX += w;
    }

    *outWidth = atlasWidth;
    *outHeight = atlasHeight;
    return atlasPixels;
}

Atlas atlas_create(int maxTextures) {
    if (maxTextures <= 0) {
        LOG_FATAL("Invalid maxTextures (%d) requested for atlas", maxTextures);
    }
    Atlas atlasObj = {0};
    atlasObj.maxTextures = maxTextures;
    atlasObj.count = 1;
    atlasObj.fontCount = 0;
    atlasObj.pixelBuffers = (PixelBuffer*)arena_alloc(&g_scratchArena, sizeof(PixelBuffer) * maxTextures);
    atlasObj.regions = (AtlasRegion*)arena_alloc(&g_scratchArena, sizeof(AtlasRegion) * maxTextures);
    if (!atlasObj.pixelBuffers || !atlasObj.regions) {
        LOG_FATAL("Failed to allocate memory for %d atlas textures/regions", maxTextures);
    }
    
    memset(atlasObj.pixelBuffers, 0, sizeof(PixelBuffer) * maxTextures);
    memset(atlasObj.regions, 0, sizeof(AtlasRegion) * maxTextures);

    // Slot 0: 2x2 solid white pixel (RGBA)
    int pixelCount = 2 * 2;
    atlasObj.pixelBuffers[0].width = 2;
    atlasObj.pixelBuffers[0].height = 2;
    atlasObj.pixelBuffers[0].pixels = (unsigned char*)arena_alloc(&g_scratchArena, pixelCount * 4);
    if (!atlasObj.pixelBuffers[0].pixels) {
        LOG_FATAL("Failed to allocate memory for default white pixel in atlas");
    }
    for (int i = 0; i < pixelCount * 4; i++) {
        atlasObj.pixelBuffers[0].pixels[i] = 255;
    }
    atlasObj.regions[0].width = 2;
    atlasObj.regions[0].height = 2;
    atlasObj.regions[0].advance = 2;

    return atlasObj;
}

void atlas_destroy(Atlas* atlas) {
    // Atlas memory allocated via g_scratchArena, no manual CPU free needed
    if (atlas) {
        atlas->count = 0;
        atlas->fontCount = 0;
    }
}

void atlas_append_image(Atlas* atlasObj, const char* filepath) {
    if (!atlasObj) {
        LOG_FATAL("Atlas pointer is NULL");
    }
    if (!filepath) {
        LOG_FATAL("Filepath is NULL");
    }
    if (atlasObj->count >= atlasObj->maxTextures) {
        LOG_FATAL("Atlas full (count=%d, maxTextures=%d) when attempting to load '%s'", 
                  atlasObj->count, atlasObj->maxTextures, filepath);
    }

    int id = atlasObj->count;
    atlasObj->pixelBuffers[id].pixels = load_image_pixels(filepath, &atlasObj->pixelBuffers[id].width, &atlasObj->pixelBuffers[id].height);
    
    if (!atlasObj->pixelBuffers[id].pixels) {
        LOG_FATAL("Failed to load image pixels for atlas: %s", filepath);
    }

    atlasObj->regions[id].width = atlasObj->pixelBuffers[id].width;
    atlasObj->regions[id].height = atlasObj->pixelBuffers[id].height;
    atlasObj->regions[id].advance = atlasObj->pixelBuffers[id].width;

    atlasObj->count++;
}

void atlas_append_font(Atlas* atlasObj, const char* fontsDir, int fontSize) {
    if (!atlasObj || !fontsDir || fontSize <= 0) {
        LOG_FATAL("Invalid arguments for atlas_append_font (atlasObj=%p, fontsDir=%p, fontSize=%d)",
                  (void*)atlasObj, (void*)fontsDir, fontSize);
    }

    char paths[MAX_FONTS][256];
    int count = 0;
    get_all_files_in_directory(fontsDir, ".ttf", paths, &count, MAX_FONTS);

    if (count == 0) {
        LOG_WARN("No .ttf files found in %s", fontsDir);
        return;
    }

    for (int fontIdx = 0; fontIdx < count && atlasObj->fontCount < MAX_FONTS; fontIdx++) {
        const char* fontPath = paths[fontIdx];
        int targetFont = atlasObj->fontCount;

        // Extract font name
        const char* slash = strrchr(fontPath, '/');
        const char* backslash = strrchr(fontPath, '\\');
        const char* nameStart = slash > backslash ? slash + 1 : (backslash ? backslash + 1 : fontPath);
        strncpy(atlasObj->fonts[targetFont].name, nameStart, 63);

        char* ext = strstr(atlasObj->fonts[targetFont].name, ".ttf");
        if (ext) *ext = '\0';

        atlasObj->fonts[targetFont].fontSize = fontSize;
        atlasObj->fonts[targetFont].startRegion = atlasObj->count;

        FILE* f = fopen(fontPath, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long ttfSize = ftell(f);
        rewind(f);

        unsigned char* ttfBuffer = (unsigned char*)arena_alloc(&g_scratchArena, ttfSize);
        if (!ttfBuffer || fread(ttfBuffer, 1, ttfSize, f) != (size_t)ttfSize) {
            fclose(f);
            continue;
        }
        fclose(f);

        stbtt_fontinfo fontInfo;
        if (!stbtt_InitFont(&fontInfo, ttfBuffer, stbtt_GetFontOffsetForIndex(ttfBuffer, 0))) continue;

        float scale = stbtt_ScaleForPixelHeight(&fontInfo, (float)fontSize);
        int ascent, descent, lineGap;
        stbtt_GetFontVMetrics(&fontInfo, &ascent, &descent, &lineGap);
        atlasObj->fonts[targetFont].lineHeight = (int)((ascent - descent + lineGap) * scale);

        if (atlasObj->count + FONT_GLYPH_COUNT > atlasObj->maxTextures) {
            LOG_WARN("Atlas capacity reached (%d/%d); skipping font '%s'",
                     atlasObj->count, atlasObj->maxTextures, atlasObj->fonts[targetFont].name);
            break;
        }

        for (int ci = FONT_FIRST_CHAR; ci <= FONT_LAST_CHAR; ci++) {
            if (atlasObj->count >= atlasObj->maxTextures) {
                break;
            }

            int advanceWidth, leftBearing;
            stbtt_GetCodepointHMetrics(&fontInfo, ci, &advanceWidth, &leftBearing);

            int x0, y0, x1, y1;
            stbtt_GetCodepointBitmapBox(&fontInfo, ci, scale, scale, &x0, &y0, &x1, &y1);
            int gw = x1 - x0;
            int gh = y1 - y0;

            int slot = atlasObj->count;

            if (gw > 0 && gh > 0) {
                unsigned char* glyphBitmap = (unsigned char*)arena_alloc(&g_scratchArena, gw * gh);
                memset(glyphBitmap, 0, gw * gh);
                stbtt_MakeCodepointBitmap(&fontInfo, glyphBitmap, gw, gh, gw, scale, scale, ci);

                unsigned char* rgba = (unsigned char*)arena_alloc(&g_scratchArena, gw * gh * 4);
                for (int gy = 0; gy < gh; gy++) {
                    for (int gx = 0; gx < gw; gx++) {
                        int idx = (gy * gw + gx) * 4;
                        unsigned char alpha = glyphBitmap[gy * gw + gx];
                        rgba[idx + 0] = 255;
                        rgba[idx + 1] = 255;
                        rgba[idx + 2] = 255;
                        rgba[idx + 3] = alpha;
                    }
                }
                atlasObj->pixelBuffers[slot].width = gw;
                atlasObj->pixelBuffers[slot].height = gh;
                atlasObj->pixelBuffers[slot].pixels = rgba;

                atlasObj->regions[slot].width = gw;
                atlasObj->regions[slot].height = gh;
                atlasObj->regions[slot].xoff = x0;
                atlasObj->regions[slot].yoff = y0 + (int)(ascent * scale);
                atlasObj->regions[slot].advance = (int)(advanceWidth * scale);
            } else {
                // Empty glyph (e.g. space): 2x2 transparent pixel buffer
                unsigned char* rgba = (unsigned char*)arena_alloc(&g_scratchArena, 2 * 2 * 4);
                memset(rgba, 0, 2 * 2 * 4);
                atlasObj->pixelBuffers[slot].width = 2;
                atlasObj->pixelBuffers[slot].height = 2;
                atlasObj->pixelBuffers[slot].pixels = rgba;

                atlasObj->regions[slot].width = 0;
                atlasObj->regions[slot].height = 0;
                atlasObj->regions[slot].xoff = 0;
                atlasObj->regions[slot].yoff = 0;
                atlasObj->regions[slot].advance = (int)(advanceWidth * scale);
            }

            atlasObj->count++;
        }

        atlasObj->fontCount++;
    }
}

void atlas_build(Atlas* atlasObj) {
    if (!atlasObj) {
        LOG_FATAL("Invalid arguments to atlas_build (atlasObj=%p)", (void*)atlasObj);
    }

    if (atlasObj->count > MAX_ATLAS_TEXTURES) {
        LOG_FATAL("Atlas count (%d) exceeds MAX_ATLAS_TEXTURES (%d)",
                  atlasObj->count, MAX_ATLAS_TEXTURES);
    }

    int atlasWidth = 0;
    int atlasHeight = 0;
    unsigned char* atlasPixels = atlas_build_pixels(atlasObj->pixelBuffers, atlasObj->count, &atlasWidth, &atlasHeight, atlasObj->regions);

    atlasObj->image.pixels = atlasPixels;
    atlasObj->image.width  = atlasWidth;
    atlasObj->image.height = atlasHeight;
}

int atlas_find_font(const Atlas* atlas, const char* name) {
    if (!atlas || !name || name[0] == '\0') return FONT_BUILTIN;

    char query[64];
    strncpy(query, name, sizeof(query) - 1);
    query[sizeof(query) - 1] = '\0';
    char* ext = strstr(query, ".ttf");
    if (ext) *ext = '\0';

    for (int i = 0; i < atlas->fontCount; i++) {
        if (strcmp(atlas->fonts[i].name, query) == 0) {
            return i;
        }
    }
    return FONT_BUILTIN;
}

