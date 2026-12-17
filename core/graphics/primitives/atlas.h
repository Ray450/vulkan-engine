#ifndef ATLAS_H
#define ATLAS_H

#include "pixel.h"

#ifndef MAX_ATLAS_TEXTURES
#define MAX_ATLAS_TEXTURES 4096
#endif

#define MAX_FONTS 16
#define FONT_BUILTIN        (-1)     // Built-in 8x8 bitmap fallback font
#define FONT_FIRST_CHAR     32       // Space
#define FONT_LAST_CHAR      126      // ~
#define FONT_GLYPH_COUNT    (FONT_LAST_CHAR - FONT_FIRST_CHAR + 1)

typedef struct {
    float u0, v0;
    float u1, v1;
    int   width, height;     // Dimensions in pixels
    int   xoff, yoff;        // Bearing offset (0 for regular sprites)
    int   advance;           // Cursor advance (width for regular sprites)
} AtlasRegion;

typedef struct {
    char name[64];
    int  fontSize;
    int  lineHeight;
    int  startRegion;        // Slot in atlas->regions where character 32 starts
} FontData;

typedef struct {
    PixelBuffer* pixelBuffers;
    int          count;
    int          maxTextures;
    AtlasRegion* regions;
    PixelBuffer  image;      // Pure CPU packed RGBA buffer (pixels, width, height)
    FontData     fonts[MAX_FONTS];
    int          fontCount;
} Atlas;

// Initializes the atlas and automatically reserves slot 0 for a 2x2 solid white pixel
Atlas atlas_create(int maxTextures);
void  atlas_destroy(Atlas* atlas);

// Appends image file or TrueType font directory
void  atlas_append_image(Atlas* atlas, const char* filepath);
void  atlas_append_font(Atlas* atlas, const char* fontsDir, int fontSize);

// Look up a loaded font by name (with or without .ttf); returns FONT_BUILTIN (-1) if not found
int   atlas_find_font(const Atlas* atlas, const char* name);

// Packs pixel buffers into atlasObj->image and computes atlasObj->regions (pure CPU)
void  atlas_build(Atlas* atlasObj);

#endif // ATLAS_H

