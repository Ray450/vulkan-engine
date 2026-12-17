#ifndef PIXEL_H
#define PIXEL_H

#include <stdint.h>
#include "../../memory/arena.h"

#ifdef __cplusplus
extern "C" {
#endif



// Represents a 2D CPU-side software buffer of pixels
typedef struct PixelBuffer {
    unsigned char* pixels;
    int            width;
    int            height;
    uint8_t        r;
    uint8_t        g;
    uint8_t        b;
    uint8_t        a;
} PixelBuffer;



//
// Core operations
//
PixelBuffer pixel_buffer_create(Arena* arena, int width, int height);
void pixel_buffer_init(PixelBuffer* buffer, int width, int height);
void pixel_buffer_free(PixelBuffer* buffer);
void pixel_set_color(PixelBuffer* buffer, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void pixel_set(PixelBuffer* buffer, int x, int y);
void pixel_clear(PixelBuffer* buffer, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

//
// Software drawing algorithms
//
void pixel_draw_rect(PixelBuffer* buffer, float x, float y, float w, float h);
void pixel_draw_line(PixelBuffer* buffer, int x0, int y0, int x1, int y1);
void pixel_draw_circle(PixelBuffer* buffer, int x0, int y0, int radius);

// Polygon rendering
void pixel_scanline_fill_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill);
void pixel_edge_intersection_fill_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill);
void pixel_draw_polygon(PixelBuffer* buffer, int sides, float centerX, float centerY, float radius, float rotation, int fill);

// Text rendering
void pixel_load_font(const char* fontPath, int fontSize);
void pixel_print_character(char c);
void pixel_render_character(PixelBuffer* buffer, char c, float x, float y, float scale);
void pixel_draw_text(PixelBuffer* buffer, const char* text, float x, float y, float scale, float spacing);

#ifdef __cplusplus
}
#endif

#endif // PIXEL_H
