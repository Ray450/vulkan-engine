#include "pixel.h"
#include <stdlib.h>
#include <string.h>
#include "../../memory/safe_memory.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// External functions needed for font loading (assumed provided elsewhere like font_data.h)
unsigned char* load_font_bitmap(const char* fontPath, char c, int fontSize, int* width, int* height, int* xoff, int* yoff);
extern const int* fontMap[256];

#include "../vulkan/vulkan_core.h"

PixelBuffer pixel_buffer_create(Arena* arena, int width, int height) {
    PixelBuffer buffer = {0};
    if (width <= 0 || height <= 0) return buffer;
    if (!arena) arena = &g_scratchArena;

    buffer.width  = width;
    buffer.height = height;
    buffer.pixels = (unsigned char*)arena_alloc(arena, (size_t)width * height * 4);
    buffer.r = 0;
    buffer.g = 0;
    buffer.b = 0;
    buffer.a = 255;
    pixel_clear(&buffer, 255, 255, 255, 255);
    return buffer;
}

void pixel_buffer_init(PixelBuffer* buffer, int width, int height) {
    if (!buffer) return;
    buffer->width = width;
    buffer->height = height;
    buffer->pixels = (unsigned char*)dynamic_allocator_alloc(&g_graphicsAllocator, width * height * 4);
}

void pixel_buffer_free(PixelBuffer* buffer) {
    if (buffer && buffer->pixels) {
        dynamic_allocator_free(&g_graphicsAllocator, buffer->pixels);
        buffer->pixels = NULL;
    }
}

void pixel_set_color(PixelBuffer* buffer, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (buffer) {
        buffer->r = r;
        buffer->g = g;
        buffer->b = b;
        buffer->a = a;
    }

}

void pixel_set(PixelBuffer* buffer, int x, int y) {
    if (!buffer || !buffer->pixels) return;
    if (x < 0 || y < 0 || x >= buffer->width || y >= buffer->height) return;

    int index = (y * buffer->width + x) * 4;
    buffer->pixels[index + 0] = buffer->r;
    buffer->pixels[index + 1] = buffer->g;
    buffer->pixels[index + 2] = buffer->b;
    buffer->pixels[index + 3] = buffer->a;
}

void pixel_clear(PixelBuffer* buffer, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (!buffer || !buffer->pixels) return;
    uint32_t pixelCount = buffer->width * buffer->height;
    uint8_t clearColor[4] = { r, g, b, a };
    for (uint32_t i = 0; i < pixelCount; i++) {
        safe_memcpy(&buffer->pixels[i * 4], 4, clearColor, 4);
    }
}

void pixel_draw_rect(PixelBuffer* buffer, float x, float y, float w, float h) {
    if (!buffer || !buffer->pixels || w <= 0 || h <= 0) return;
    
    int x1 = (int)x;
    int y1 = (int)y;
    int x2 = (int)(x + w);
    int y2 = (int)(y + h);

    x1 = (x1 < 0) ? 0 : (x1 >= buffer->width) ? buffer->width - 1 : x1;
    y1 = (y1 < 0) ? 0 : (y1 >= buffer->height) ? buffer->height - 1 : y1;
    x2 = (x2 < 0) ? 0 : (x2 >= buffer->width) ? buffer->width - 1 : x2;
    y2 = (y2 < 0) ? 0 : (y2 >= buffer->height) ? buffer->height - 1 : y2;

    for (int i = x1; i <= x2; ++i) {
        for (int j = y1; j <= y2; ++j) {
            pixel_set(buffer, i, j);
        }
    }
}

void pixel_draw_line(PixelBuffer* buffer, int x0, int y0, int x1, int y1) {
    if (!buffer || !buffer->pixels) return;
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = (dx > dy ? dx : -dy) / 2;
    
    while (true) {
        pixel_set(buffer, x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err;
        if (e2 > -dx) { err -= dy; x0 += sx; }
        if (e2 < dy) { err += dx; y0 += sy; }
    }
}

void pixel_draw_circle(PixelBuffer* buffer, int x0, int y0, int radius) {
    if (!buffer || !buffer->pixels) return;
    int x = radius;
    int y = 0;
    int xChange = 1 - (radius << 1);
    int yChange = 0;
    int radiusError = 0;
    
    while (x >= y) {
        for (int i = x0 - x; i <= x0 + x; i++) {
            pixel_set(buffer, i, y0 + y);
            pixel_set(buffer, i, y0 - y);
        }
        for (int i = x0 - y; i <= x0 + y; i++) {
            pixel_set(buffer, i, y0 + x);
            pixel_set(buffer, i, y0 - x);
        }
        y++;
        radiusError += yChange;
        yChange += 2;
        if (((radiusError << 1) + xChange) > 0) {
            x--;
            radiusError += xChange;
            xChange += 2;
        }
    }
}

void pixel_scanline_fill_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill) {
    if (!buffer || !buffer->pixels) return;
    float angle = 2 * M_PI / sides;
    float x, y, previousX = 0, previousY = 0;
    float minX = buffer->width, minY = buffer->height, maxX = 0, maxY = 0;

    for (int i = 0; i < sides; i++) {
        float rotatedAngle = i * angle;
        x = centerX + radius * cos(rotatedAngle);
        y = centerY + radius * sin(rotatedAngle);

        float rotatedX = cos(rotation) * (x - centerX) - sin(rotation) * (y - centerY) + centerX;
        float rotatedY = sin(rotation) * (x - centerX) + cos(rotation) * (y - centerY) + centerY;

        if (i > 0) {
            pixel_draw_line(buffer, (int)previousX, (int)previousY, (int)rotatedX, (int)rotatedY);
        }

        if (rotatedX < minX) minX = rotatedX;
        if (rotatedX > maxX) maxX = rotatedX;
        if (rotatedY < minY) minY = rotatedY;
        if (rotatedY > maxY) maxY = rotatedY;

        previousX = rotatedX;
        previousY = rotatedY;
    }

    pixel_draw_line(buffer, (int)previousX, (int)previousY, (int)(centerX + radius * cos(rotation)), (int)(centerY + radius * sin(rotation)));

    if (fill) {
        for (int yFill = minY; yFill <= maxY; yFill++) {
            int leftX = buffer->width;
            int rightX = 0;
            for (int xFill = minX; xFill <= maxX; xFill++) {
                if (xFill >= 0 && xFill < buffer->width && yFill >= 0 && yFill < buffer->height) {
                    int index = (xFill + yFill * buffer->width) * 4;
                    uint8_t r2 = buffer->pixels[index];
                    uint8_t g2 = buffer->pixels[index + 1];
                    uint8_t b2 = buffer->pixels[index + 2];
                    uint8_t a2 = buffer->pixels[index + 3];

                    if (r2 == buffer->r && g2 == buffer->g && b2 == buffer->b && a2 == buffer->a) {
                        if (xFill < leftX) leftX = xFill;
                        if (xFill > rightX) rightX = xFill;
                    }
                }
            }
            if (leftX <= rightX) {
                pixel_draw_line(buffer, leftX, yFill, rightX, yFill);
            }
        }
    }
}

void pixel_edge_intersection_fill_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill) {
    if (!buffer || !buffer->pixels) return;
    float angle = 2 * M_PI / sides;
    float x, y, previousX = 0, previousY = 0;
    float minX = buffer->width, minY = buffer->height, maxX = 0, maxY = 0;

    for (int i = 0; i < sides; i++) {
        float rotatedAngle = i * angle;
        x = centerX + radius * cos(rotatedAngle);
        y = centerY + radius * sin(rotatedAngle);

        float rotatedX = cos(rotation) * (x - centerX) - sin(rotation) * (y - centerY) + centerX;
        float rotatedY = sin(rotation) * (x - centerX) + cos(rotation) * (y - centerY) + centerY;

        if (i > 0) {
            pixel_draw_line(buffer, (int)previousX, (int)previousY, (int)rotatedX, (int)rotatedY);
        }

        if (rotatedX < minX) minX = rotatedX;
        if (rotatedX > maxX) maxX = rotatedX;
        if (rotatedY < minY) minY = rotatedY;
        if (rotatedY > maxY) maxY = rotatedY;

        previousX = rotatedX;
        previousY = rotatedY;
    }

    pixel_draw_line(buffer, (int)previousX, (int)previousY, (int)(centerX + radius * cos(rotation)), (int)(centerY + radius * sin(rotation)));

    if (fill) {
        size_t temp_offset = g_scratchArena.offset;
        float* intersections = (float*)arena_alloc(&g_scratchArena, (buffer->height * 2) * sizeof(float));
        for (int i = 0; i < buffer->height * 2; i++) {
            intersections[i] = buffer->width;
        }

        for (int scanlineY = minY; scanlineY <= maxY; scanlineY++) {
            int numIntersections = 0;
            for (int i = 0; i < sides; i++) {
                float rotatedAngle = i * angle;
                x = centerX + radius * cos(rotatedAngle);
                y = centerY + radius * sin(rotatedAngle);
                float rotatedX = cos(rotation) * (x - centerX) - sin(rotation) * (y - centerY) + centerX;
                float rotatedY = sin(rotation) * (x - centerX) + cos(rotation) * (y - centerY) + centerY;

                float nextRotatedAngle = ((i + 1) % sides) * angle;
                float nextX = centerX + radius * cos(nextRotatedAngle);
                float nextY = centerY + radius * sin(nextRotatedAngle);
                float nextRotatedX = cos(rotation) * (nextX - centerX) - sin(rotation) * (nextY - centerY) + centerX;
                float nextRotatedY = sin(rotation) * (nextX - centerX) + cos(rotation) * (nextY - centerY) + centerY;

                if ((rotatedY <= scanlineY && nextRotatedY > scanlineY) || (rotatedY > scanlineY && nextRotatedY <= scanlineY)) {
                    float intersectionX = rotatedX + (scanlineY - rotatedY) / (nextRotatedY - rotatedY) * (nextRotatedX - rotatedX);
                    intersections[numIntersections++] = intersectionX;
                }
            }

            for (int i = 0; i < numIntersections - 1; i++) {
                for (int j = i + 1; j < numIntersections; j++) {
                    if (intersections[i] > intersections[j]) {
                        float temp = intersections[i];
                        intersections[i] = intersections[j];
                        intersections[j] = temp;
                    }
                }
            }

            for (int i = 0; i < numIntersections - 1; i += 2) {
                int leftX = (int)intersections[i];
                int rightX = (int)intersections[i + 1];
                if (leftX <= rightX) {
                    pixel_draw_line(buffer, leftX, scanlineY, rightX, scanlineY);
                }
            }
        }
        g_scratchArena.offset = temp_offset;
    }
}

void pixel_draw_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill) {
    pixel_edge_intersection_fill_polygon(buffer, sides, centerX, centerY, radius, rotation, fill);
}

#include <stdio.h>

void pixel_print_character(char c) {
    if (fontMap == NULL) return;
    const int* grid = fontMap[(unsigned char)c];
    if (grid == NULL) return;

    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            putchar((grid[i] & (1 << (7 - j))) ? '#' : ' ');
        }
        putchar('\n');
    }
}

void pixel_render_character(PixelBuffer* buffer, char c, float x, float y, float scale) {
    if (fontMap == NULL) return;
    const int* grid = fontMap[(unsigned char)c];
    if (grid == NULL) return;

    pixel_draw_rect(buffer, x, y, scale, scale);
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            if (grid[i] & (1 << (7 - j))) {
                pixel_draw_rect(buffer, x + j * scale, y + i * scale, scale, scale);
            }
        }
    }
}

typedef struct {
    unsigned char* bitmap;
    int width, height, xoff, yoff;
    bool loaded;
} CachedGlyph;
 
static CachedGlyph fontCache[256];

void pixel_load_font(const char* fontPath, int fontSize) {
    for (int i = 0; i < 256; i++) {
        fontCache[i].bitmap = load_font_bitmap(
            fontPath, (char)i, fontSize, 
            &fontCache[i].width, &fontCache[i].height,
            &fontCache[i].xoff, &fontCache[i].yoff);
        fontCache[i].loaded = (fontCache[i].bitmap != NULL);
    }
}

static void pixel_render_character2(PixelBuffer* buffer, char c, float x, float y, float scale) {
    int index = (unsigned char)c;
    if (!fontCache[index].loaded) return;
    
    unsigned char* bmp = fontCache[index].bitmap;
    int w = fontCache[index].width;
    int h = fontCache[index].height;
    int xoff = fontCache[index].xoff;
    int yoff = fontCache[index].yoff;
    
    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
            unsigned char pixel = bmp[i * w + j];
            if (pixel > 128) {
                pixel_draw_rect(buffer, x + (j + xoff) * scale, y + (i + yoff) * scale, scale, scale);
            }
        }
    }
}

void pixel_draw_text(PixelBuffer* buffer, const char* text, float x, float y, float scale, float spacing) {
    if (!buffer || !buffer->pixels || text == NULL) return;
    int len = strlen(text);
    for (int i = 0; i < len; i++) {
        float cx = x + i * (8 * scale + spacing);
        if (fontCache[(unsigned char)text[i]].loaded) {
            pixel_render_character2(buffer, text[i], cx, y, scale);
        } else {
            pixel_render_character(buffer, text[i], cx, y, scale);
        }
    }
}
