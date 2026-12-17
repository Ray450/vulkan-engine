#ifndef UI_BATCH_H
#define UI_BATCH_H

#include "../vulkan/vulkan_core.h"
#include "batch.h"
#include "triangle_batch.h"
#ifndef __cplusplus
#include <stdalign.h>
#endif

// Specialized 2D UI Vertex (Feeds ui.vert for procedural rounded boxes & text)
typedef struct alignas(16) UIVertex {
    struct Vec2 pos;
    struct Vec4 color;
    struct Vec2 texCoord;
    struct Vec2 dimensions;
    struct Vec2 localUV;
} UIVertex;

//-----------------------------------------------------------------------------------------------------
//  GPU Batched Immediate Mode UI
//  Usage each frame:
//    set_ui_rendering_mode(&context);
//    ui_begin();
//    ui_text(10, 10, "Hello", 1.0f, 0xFFFFFFFF);
//    if (ui_button(10, 30, 100, 30, "Click me")) { ... }
//    ui_slider(10, 70, 100, 20, &val, 0, 1, "Vol");
//    ui_end(&context);
//-----------------------------------------------------------------------------------------------------

typedef struct {
    GraphicsObject object;
    UniformData    uniformData;
    const Atlas*   atlas;
    int            currentFontIndex;
} UIContext;

// Initialize UI pipeline & vertex layout independently
Pipeline ui_create_pipeline(const char* shader_dir);

// Initialize the UI subsystem. Call once at startup.
UIContext ui_create(VulkanContext* context, Pipeline* uiPipeline, const Atlas* atlas,
                    Texture atlasTexture, size_t maxVerts, size_t maxIndices);
void ui_destroy(UIContext* ctx);

// Hook up the global UIContext pointers so the UI rendering subsystem can draw to them safely.
void ui_set_context(UIContext* ctx);

void set_ui_rendering_mode(VulkanContext* context);

// Reset internal vertex/index counters. Call once at the start of each frame before any UI calls.
void ui_begin(void);

// Queue a standalone text label.
// x, y are in PIXELS. scale is a size multiplier (1.0 = normal font size).
void ui_text(float x, float y, const char* text, float scale, unsigned int colorHex);

// Queue a button. Draws a colored rect; bright on hover, normal otherwise.
// Queues the label text internally.
// Returns true on the single frame the user clicks inside the button.
bool ui_button(float x, float y, float w, float h, const char* label);

// Queue a slider. Draws a track rect and a knob rect.
// Modifies *value by dragging the knob horizontally.
// Returns true if the value changed this frame.
bool ui_slider(float x, float y, float w, float h,
               float* value, float min_val, float max_val,
               const char* label);

// Queue a solid colored panel. Can be used as a background.
void ui_panel(float x, float y, float w, float h, unsigned int colorHex);

// Queue a checkbox. Modifies *state when clicked.
// Returns true on the frame it was clicked.
bool ui_checkbox(float x, float y, float size, bool* state, const char* label);

// Set the active font index for all subsequent UI draw calls.
void ui_set_font(int fontIndex);

// Queue a generic dropdown menu. Returns true if the selected index changed.
bool ui_dropdown(float x, float y, float w, float h, const char** options, int optionCount, int* selectedIndex, bool* isOpen, float* scrollOffset, int maxVisibleItems);

// Queue a text input field. Modifies textBuffer with typed characters.
// Returns true on the frame the text was modified.
bool ui_text_field(float x, float y, float w, float h, char* textBuffer, size_t bufferSize, bool* isActive);

// Queue an image from the atlas (textureID corresponds to the dynamic batch atlas slot)
void ui_image(float x, float y, float w, float h, int textureID);

// Uploads all queued UI quads and text to the GPU and draws them.
void ui_end(VulkanContext* ctx);

#endif // UI_BATCH_H
