#include "ui_batch.h"
#include "../vulkan/vulkan_core.h"
#include "batch.h"
#include "triangle_batch.h"
#include "../../platform/sys.h"
#include <string.h>
#include <stdio.h>

//-----------------------------------------------------------------------------------------------------
//  Private State
//-----------------------------------------------------------------------------------------------------

static UIContext*       s_uiCtx     = NULL;
static GraphicsObject*  s_uiObj     = NULL;
static const Atlas*     s_atlas     = NULL;
static int s_currentFontIndex = 0;

//-----------------------------------------------------------------------------------------------------
//  Internal Helpers
//-----------------------------------------------------------------------------------------------------

// Appends a quad to the vertex/index buffers.
// px, py, pw, ph are all in PIXEL SPACE.
// dimW, dimH > 0 triggers procedural rounded box; dimW, dimH <= 0 triggers textured mode.
static void push_quad_uv(float px, float py, float pw, float ph,
                      float r, float g, float b, float a,
                      float u0, float v0, float u1, float v1,
                      float dimW, float dimH) {
    if (!s_uiObj) return;
    
    if (s_uiObj->currentVertexCount + 4 > (int)s_uiObj->vertexBuffer.vertexCount ||
        s_uiObj->currentIndexCount  + 6 > (int)s_uiObj->indexBuffer.indexCount) {
        LOG_ERROR("UI batch capacity exceeded (verts: %d/%u, indices: %d/%u)",
                  s_uiObj->currentVertexCount + 4, s_uiObj->vertexBuffer.vertexCount, s_uiObj->currentIndexCount + 6, s_uiObj->indexBuffer.indexCount);
        return;
    }

    float x0 = px;
    float y0 = py;
    float x1 = px + pw;
    float y1 = py + ph;

    int base = s_uiObj->currentVertexCount;

    // Top-left, Top-right, Bottom-right, Bottom-left
    UIVertex* mapped = (UIVertex*)s_uiObj->vertexBuffer.mapped;
    mapped[base + 0] = (UIVertex){{x0, y0}, {r,g,b,a}, {u0,v0}, {dimW, dimH}, {0.0f, 0.0f}};
    mapped[base + 1] = (UIVertex){{x1, y0}, {r,g,b,a}, {u1,v0}, {dimW, dimH}, {1.0f, 0.0f}};
    mapped[base + 2] = (UIVertex){{x1, y1}, {r,g,b,a}, {u1,v1}, {dimW, dimH}, {1.0f, 1.0f}};
    mapped[base + 3] = (UIVertex){{x0, y1}, {r,g,b,a}, {u0,v1}, {dimW, dimH}, {0.0f, 1.0f}};

    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 0] = (uint16_t)(base + 0);
    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 1] = (uint16_t)(base + 1);
    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 2] = (uint16_t)(base + 2);
    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 3] = (uint16_t)(base + 2);
    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 4] = (uint16_t)(base + 3);
    ((uint16_t*)s_uiObj->indexBuffer.mapped)[s_uiObj->currentIndexCount + 5] = (uint16_t)(base + 0);

    s_uiObj->currentVertexCount += 4;
    s_uiObj->currentIndexCount  += 6;
}

static void push_quad(float px, float py, float pw, float ph,
                      float r, float g, float b, float a) {
    
    // Default to the solid white pixel slot in the atlas
    AtlasRegion reg = (s_atlas && s_atlas->regions) ? s_atlas->regions[0] : (AtlasRegion){0};
    
    // Sample from the exact center of the white pixel to avoid bleeding
    float mid_u = (reg.u0 + reg.u1) * 0.5f;
    float mid_v = (reg.v0 + reg.v1) * 0.5f;
    
    push_quad_uv(px, py, pw, ph, r, g, b, a, mid_u, mid_v, mid_u, mid_v, pw, ph);
}

static bool point_in_rect(double mx, double my, float px, float py, float pw, float ph) {
    return (mx >= px && mx <= px + pw && my >= py && my <= py + ph);
}

static void ui_render_text(const char* text, float x, float y, float scale,
                           float r, float g, float b, float a) {
    if (!s_uiObj || !s_atlas || !text) return;
    if (s_currentFontIndex < 0 || s_currentFontIndex >= s_atlas->fontCount) return;

    int startSlot = s_atlas->fonts[s_currentFontIndex].startRegion;
    float cursorX = x;

    for (int i = 0; text[i] != '\0'; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
            cursorX += 8.0f * scale;
            continue;
        }

        int slot = startSlot + (c - FONT_FIRST_CHAR);
        const AtlasRegion* reg = &s_atlas->regions[slot];

        if (reg->width == 0 || reg->height == 0) {
            cursorX += reg->advance * scale;
            continue;
        }

        float gx0 = cursorX + reg->xoff * scale;
        float gy0 = y       + reg->yoff * scale;
        float gw  = reg->width  * scale;
        float gh  = reg->height * scale;

        push_quad_uv(gx0, gy0, gw, gh, r, g, b, a, reg->u0, reg->v0, reg->u1, reg->v1, 0.0f, 0.0f);

        cursorX += reg->advance * scale;
    }
}

//-----------------------------------------------------------------------------------------------------
//  Public API
//-----------------------------------------------------------------------------------------------------

static VertexLayout s_uiLayout;
static Pipeline     s_uiPipeline = {0};
static bool         s_uiPipelineInitialized = false;

Pipeline ui_create_pipeline(const char* shader_dir) {
    if (!shader_dir) shader_dir = (g_defaultShaderDir[0] != '\0') ? g_defaultShaderDir : "../../core/shaders/compiled";

    s_uiLayout = vertex_layout_create(sizeof(UIVertex));
    vertex_layout_add_attribute(&s_uiLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(UIVertex, pos));
    vertex_layout_add_attribute(&s_uiLayout, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(UIVertex, color));
    vertex_layout_add_attribute(&s_uiLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(UIVertex, texCoord));
    vertex_layout_add_attribute(&s_uiLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(UIVertex, dimensions));
    vertex_layout_add_attribute(&s_uiLayout, VK_FORMAT_R32G32_SFLOAT, offsetof(UIVertex, localUV));

    char ui_vert[256];
    char ui_frag[256];
    snprintf(ui_vert, sizeof(ui_vert), "%s/ui.vert.spv", shader_dir);
    snprintf(ui_frag, sizeof(ui_frag), "%s/ui.frag.spv", shader_dir);

    return pipeline_create({
        .vertShader     = ui_vert,
        .fragShader     = ui_frag,
        .layout         = &s_uiLayout,
        .topology       = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .depthCompareOp = VK_COMPARE_OP_ALWAYS,
    });
}

UIContext ui_create(VulkanContext* context, Pipeline* uiPipeline, const Atlas* atlas, Texture atlasTexture, size_t maxVerts, size_t maxIndices) {
    if (!context || !atlas || maxVerts == 0 || maxIndices == 0) {
        LOG_FATAL("Invalid arguments (context=%p, atlas=%p, maxVerts=%zu, maxIndices=%zu)",
                  (void*)context, (void*)atlas, maxVerts, maxIndices);
    }
    if (uiPipeline == NULL) {
        if (!s_uiPipelineInitialized) {
            s_uiPipeline = ui_create_pipeline(NULL);
            s_uiPipelineInitialized = true;
        }
        uiPipeline = &s_uiPipeline;
    }
    if (uiPipeline == NULL || uiPipeline->graphicsPipeline == VK_NULL_HANDLE) {
        LOG_FATAL("Invalid or uninitialized pipeline (uiPipeline=%p)", (void*)uiPipeline);
    }
    UIContext ui = {};
    ui.object = init_graphics_object(context, uiPipeline, atlasTexture, NULL, NULL, maxVerts, maxIndices, /*isStatic=*/false);
    ui.atlas = atlas;
    ui.currentFontIndex = 0;
    return ui;
}

void ui_destroy(UIContext* ctx) {
    if (ctx) {
        destroy_shape(&ctx->object);
    }
    if (s_uiPipelineInitialized) {
        vk_cleanup_pipeline(g_vulkanDevice.logicalDevice, &s_uiPipeline);
        s_uiPipelineInitialized = false;
    }
}

void ui_set_context(UIContext* ctx) {
    if (!ctx) {
        LOG_FATAL("ctx is NULL");
    }
    s_uiCtx     = ctx;
    s_uiObj     = &ctx->object;
    s_atlas     = ctx->atlas;
    s_currentFontIndex = ctx->currentFontIndex;
}

void set_ui_rendering_mode(VulkanContext* context) {
    if (!context) {
        LOG_FATAL("context is NULL");
    }
    float width = (float)g_vulkanSwapchain.extent.width;
    float height = (float)g_vulkanSwapchain.extent.height;
    
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }

    g_camera.view = mat4_identity();

    // Pixel-perfect orthographic projection
    // Maps X from 0 to ScreenWidth, and Y from ScreenHeight to 0 (flips Y so 0 is top)
    g_camera.proj = createOrthographicMatrix(
        0.0f, width,   // Left, Right
        0.0f, height,  // Bottom, Top
        -1.0f, 1.0f    // Near, Far
    );
}


void ui_begin(void) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_begin");
        return;
    }
    s_uiObj->currentVertexCount = 0;
    s_uiObj->currentIndexCount  = 0;
}

void ui_set_font(int fontIndex) {
    if (s_atlas && fontIndex >= 0 && fontIndex < s_atlas->fontCount) {
        s_currentFontIndex = fontIndex;
    }
}

void ui_text(float x, float y, const char* text, float scale, unsigned int colorHex) {
    if (!s_uiObj || !s_atlas) {
        LOG_ERROR("UI context not set before ui_text");
        return;
    }
    if (!text) return;
    float r = ((colorHex >> 24) & 0xFF) / 255.0f;
    float g = ((colorHex >> 16) & 0xFF) / 255.0f;
    float b = ((colorHex >> 8)  & 0xFF) / 255.0f;
    float a = ((colorHex)       & 0xFF) / 255.0f;
    ui_render_text(text, x, y, scale, r, g, b, a);
}

bool ui_button(float x, float y, float w, float h, const char* label) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_button");
        return false;
    }
    if (w <= 0.0f || h <= 0.0f) return false;

    double mx = 0.0, my = 0.0;
    sys_get_mouse_position(&mx, &my);

    bool hovered = point_in_rect(mx, my, x, y, w, h);
    bool clicked = hovered && (sys_get_mouse_button_state(0) == KEY_PRESSED);

    float r = hovered ? 0.35f : 0.18f;
    float g = hovered ? 0.55f : 0.35f;
    float b = hovered ? 0.95f : 0.65f;

    push_quad(x, y, w, h, r, g, b, 1.0f);
    push_quad(x,         y,         w,  1.f, 0.6f, 0.8f, 1.0f, 1.0f);
    push_quad(x,         y + h - 1, w,  1.f, 0.6f, 0.8f, 1.0f, 1.0f);
    push_quad(x,         y,         1.f, h,  0.6f, 0.8f, 1.0f, 1.0f);
    push_quad(x + w - 1, y,         1.f, h,  0.6f, 0.8f, 1.0f, 1.0f);

    if (label) {
        ui_render_text(label, x + 8.f, y + h * 0.25f, 1.0f,
                       1.0f, 1.0f, 1.0f, 1.0f);
    }

    return clicked;
}

bool ui_slider(float x, float y, float w, float h,
               float* value, float min_val, float max_val,
               const char* label) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_slider");
        return false;
    }
    if (!value || w <= 0.0f || h <= 0.0f) return false;

    float range = max_val - min_val;
    if (range <= 0.0001f) range = 0.0001f;

    double mx = 0.0, my = 0.0;
    sys_get_mouse_position(&mx, &my);

    bool dragging = (sys_get_mouse_button_state(0) == KEY_PRESSED)
                    && point_in_rect(mx, my, x, y, w, h);

    bool changed = false;
    if (dragging) {
        float t = (float)((mx - x) / w);
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float new_val = min_val + t * (max_val - min_val);
        if (new_val != *value) {
            *value = new_val;
            changed = true;
        }
    }

    float track_h = h * 0.3f;
    float track_y = y + (h - track_h) * 0.5f;

    push_quad(x, track_y, w, track_h, 0.2f, 0.2f, 0.2f, 1.0f);

    float t = (*value - min_val) / (max_val - min_val);
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    push_quad(x, track_y, w * t, track_h, 0.3f, 0.6f, 1.0f, 1.0f);

    float knob_w = 10.f;
    float knob_x = x + t * (w - knob_w);
    push_quad(knob_x, y, knob_w, h, 0.9f, 0.9f, 0.9f, 1.0f);

    if (label) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s: %.2f", label, *value);
        ui_render_text(buf, x, y - h * 0.8f, 1.0f,
                       0.9f, 0.9f, 0.9f, 1.0f);
    }

    return changed;
}

void ui_panel(float x, float y, float w, float h, unsigned int colorHex) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_panel");
        return;
    }
    if (w <= 0.0f || h <= 0.0f) return;
    float r = ((colorHex >> 24) & 0xFF) / 255.0f;
    float g = ((colorHex >> 16) & 0xFF) / 255.0f;
    float b = ((colorHex >> 8)  & 0xFF) / 255.0f;
    float a = ((colorHex)       & 0xFF) / 255.0f;
    push_quad(x, y, w, h, r, g, b, a);
}

bool ui_checkbox(float x, float y, float size, bool* state, const char* label) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_checkbox");
        return false;
    }
    if (!state || size <= 0.0f) return false;

    double mx = 0.0, my = 0.0;
    sys_get_mouse_position(&mx, &my);

    bool hovered = point_in_rect(mx, my, x, y, size, size);
    bool clicked = hovered && (sys_get_mouse_button_state(0) == KEY_PRESSED);

    if (clicked) {
        *state = !(*state);
    }

    // Outer box
    float bg_r = hovered ? 0.35f : 0.2f;
    float bg_g = hovered ? 0.35f : 0.2f;
    float bg_b = hovered ? 0.35f : 0.2f;
    push_quad(x, y, size, size, bg_r, bg_g, bg_b, 1.0f);

    // Inner check (if true)
    if (*state) {
        float padding = size * 0.25f;
        push_quad(x + padding, y + padding, size - padding * 2.0f, size - padding * 2.0f,
                  0.3f, 0.8f, 0.3f, 1.0f); // Greenish check
    }

    if (label) {
        ui_render_text(label, x + size + 8.f, y + size * 0.15f, 1.0f,
                       1.0f, 1.0f, 1.0f, 1.0f);
    }

    return clicked;
}

void ui_end(VulkanContext* ctx) {
    if (!ctx) {
        LOG_FATAL("ctx is NULL");
    }
    if (s_uiObj && s_uiObj->currentIndexCount > 0) {
        UniformData ubo = s_uiCtx ? s_uiCtx->uniformData : (UniformData){};
        ubo.model = mat4_identity();
        s_uiObj->pushConstants.flags = PUSH_FLAG_UNLIT;

        vk_update_camera_uniforms(&s_uiObj->uniformBuffer.buffers[g_vulkanSync.currentFrame], 
                                  &ubo, 
                                  s_uiObj->hasExplicitCamera ? &ubo.view : NULL,
                                  s_uiObj->hasExplicitCamera ? &ubo.proj : NULL);
        VkCommandBuffer cmd = g_vulkanGraphicsCommand.buffers[g_vulkanSync.currentFrame];
        vk_cmd_bind_pipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_uiObj->pipeline->graphicsPipeline);
        vk_cmd_set_cull_mode(cmd, s_uiObj->pipeline->cullMode);
        if (s_uiObj->descriptors.sets[g_vulkanSync.currentFrame] != VK_NULL_HANDLE && s_uiObj->pipeline->pipelineLayout != VK_NULL_HANDLE) {
            vk_cmd_bind_descriptor_sets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        s_uiObj->pipeline->pipelineLayout, 0, 1, &s_uiObj->descriptors.sets[g_vulkanSync.currentFrame], 0, NULL);
        }
        vk_bind_vertex_buffer(cmd, &s_uiObj->vertexBuffer);
        vk_bind_index_buffer(cmd, &s_uiObj->indexBuffer);
        if (s_uiObj->pipeline->pipelineLayout != VK_NULL_HANDLE) {
            vk_cmd_push_constants(cmd, s_uiObj->pipeline->pipelineLayout,
                                  VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                                  0, sizeof(PushConstantData), &s_uiObj->pushConstants);
        }
        vk_cmd_draw_indexed(cmd, (uint32_t)s_uiObj->currentIndexCount, 1, 0, 0, 0);

        s_uiObj->currentVertexCount = 0;
        s_uiObj->currentIndexCount  = 0;
    }
}

bool ui_text_field(float x, float y, float w, float h, char* textBuffer, size_t bufferSize, bool* isActive) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_text_field");
        return false;
    }
    if (!textBuffer || bufferSize == 0 || !isActive) return false;

    double mx = 0.0, my = 0.0;
    sys_get_mouse_position(&mx, &my);

    bool hovered = point_in_rect(mx, my, x, y, w, h);
    static int lastClickState = KEY_RELEASED;
    int clickState = sys_get_mouse_button_state(0);

    if (clickState == KEY_PRESSED && lastClickState == KEY_RELEASED) {
        *isActive = hovered;
    }
    lastClickState = clickState;

    bool modified = false;

    if (*isActive) {
        // Handle backspace
        static int lastBackspaceState = KEY_RELEASED;
        int backspaceState = sys_get_key_state(KEY_BACKSPACE);
        if (backspaceState == KEY_PRESSED && lastBackspaceState == KEY_RELEASED) {
            size_t len = strlen(textBuffer);
            if (len > 0) {
                textBuffer[len - 1] = '\0';
                modified = true;
            }
        }
        lastBackspaceState = backspaceState;

        // Handle typing
        unsigned int c;
        while ((c = sys_get_next_char()) != 0) {
            size_t len = strlen(textBuffer);
            if (len + 1 < bufferSize && c >= 32 && c <= 126) {
                textBuffer[len] = (char)c;
                textBuffer[len + 1] = '\0';
                modified = true;
            }
        }
    }

    // Draw background
    float r = *isActive ? 0.2f : (hovered ? 0.3f : 0.1f);
    float g = *isActive ? 0.2f : (hovered ? 0.3f : 0.1f);
    float b = *isActive ? 0.2f : (hovered ? 0.3f : 0.1f);

    push_quad(x, y, w, h, r, g, b, 1.0f);
    
    // Outline
    float outlineColor = *isActive ? 0.8f : 0.4f;
    push_quad(x,         y,         w,  1.f, outlineColor, outlineColor, outlineColor, 1.0f);
    push_quad(x,         y + h - 1, w,  1.f, outlineColor, outlineColor, outlineColor, 1.0f);
    push_quad(x,         y,         1.f, h,  outlineColor, outlineColor, outlineColor, 1.0f);
    push_quad(x + w - 1, y,         1.f, h,  outlineColor, outlineColor, outlineColor, 1.0f);

    // Draw text with cursor
    char displayBuffer[512];
    if (*isActive && (frameCount % 60 < 30)) {
        snprintf(displayBuffer, sizeof(displayBuffer), "%s_", textBuffer);
    } else {
        snprintf(displayBuffer, sizeof(displayBuffer), "%s", textBuffer);
    }
    ui_render_text(displayBuffer, x + 8.f, y + h * 0.25f, 1.0f,
                   1.0f, 1.0f, 1.0f, 1.0f);

    return modified;
}

void ui_image(float x, float y, float w, float h, int textureID) {
    if (!s_uiObj) {
        LOG_ERROR("UI context not set before ui_image");
        return;
    }
    if (w <= 0.0f || h <= 0.0f) return;
    if (textureID < 0 || textureID >= MAX_ATLAS_TEXTURES) {
        LOG_ERROR("Invalid textureID %d for ui_image", textureID);
        return;
    }
    
    AtlasRegion reg = (s_atlas && s_atlas->regions) ? s_atlas->regions[textureID] : (AtlasRegion){0};
    push_quad_uv(x, y, w, h, 1.0f, 1.0f, 1.0f, 1.0f, reg.u0, reg.v0, reg.u1, reg.v1, 0.0f, 0.0f);
}

bool ui_dropdown(float x, float y, float w, float h, const char** options, int optionCount, int* selectedIndex, bool* isOpen, float* scrollOffset, int maxVisibleItems) {
    if (!s_uiObj) return false;
    if (!options || optionCount <= 0 || !selectedIndex || !isOpen || !scrollOffset) return false;

    int displayCount = optionCount < maxVisibleItems ? optionCount : maxVisibleItems;
    float listHeight = h * displayCount;

    double mx, my;
    sys_get_mouse_position(&mx, &my);

    static int lastClickState = KEY_RELEASED;
    int clickState = sys_get_mouse_button_state(0);
    bool justClicked = (clickState == KEY_PRESSED && lastClickState == KEY_RELEASED);
    lastClickState = clickState;

    bool headerHovered = point_in_rect(mx, my, x, y, w, h);
    bool changed = false;

    if (*isOpen) {
        bool listHovered = point_in_rect(mx, my, x, y + h, w, listHeight);
        
        if (listHovered) {
            double scroll = sys_get_mouse_scroll();
            if (scroll != 0.0) {
                *scrollOffset -= (float)scroll;
                if (*scrollOffset < 0.0f) *scrollOffset = 0.0f;
                float maxScroll = (float)(optionCount - displayCount);
                if (maxScroll < 0.0f) maxScroll = 0.0f;
                if (*scrollOffset > maxScroll) *scrollOffset = maxScroll;
            }
        }

        if (justClicked) {
            if (listHovered) {
                float localY = (float)my - (y + h);
                int visibleIndex = (int)(localY / h);
                int actualIndex = visibleIndex + (int)(*scrollOffset);
                if (actualIndex >= 0 && actualIndex < optionCount) {
                    *selectedIndex = actualIndex;
                    changed = true;
                }
                *isOpen = false;
            } else if (!headerHovered) {
                *isOpen = false;
            }
        }
    } else {
        if (justClicked && headerHovered) {
            *isOpen = true;
        }
    }

    // Draw header
    float r = headerHovered ? 0.3f : 0.2f;
    float g = headerHovered ? 0.3f : 0.2f;
    float b = headerHovered ? 0.3f : 0.2f;
    push_quad(x, y, w, h, r, g, b, 1.0f);
    
    // Header Outline
    push_quad(x, y, w, 1.f, 0.5f, 0.5f, 0.5f, 1.0f);
    push_quad(x, y + h - 1, w, 1.f, 0.5f, 0.5f, 0.5f, 1.0f);
    push_quad(x, y, 1.f, h, 0.5f, 0.5f, 0.5f, 1.0f);
    push_quad(x + w - 1, y, 1.f, h, 0.5f, 0.5f, 0.5f, 1.0f);

    ui_render_text(options[*selectedIndex], x + 8.f, y + h * 0.25f, 1.0f, 1.f, 1.f, 1.f, 1.f);

    // Draw dropdown list
    if (*isOpen) {
        push_quad(x, y + h, w, listHeight, 0.15f, 0.15f, 0.15f, 1.0f);
        
        int startIdx = (int)(*scrollOffset);
        for (int i = 0; i < displayCount; i++) {
            int itemIdx = startIdx + i;
            if (itemIdx >= optionCount) break;

            float itemY = y + h + i * h;
            bool itemHovered = point_in_rect(mx, my, x, itemY, w, h);
            
            if (itemHovered) {
                push_quad(x, itemY, w, h, 0.25f, 0.45f, 0.85f, 1.0f);
            }
            
            ui_render_text(options[itemIdx], x + 8.f, itemY + h * 0.25f, 1.0f, 1.f, 1.f, 1.f, 1.f);
        }
        
        // Outline for list
        push_quad(x, y + h, w, 1.f, 0.5f, 0.5f, 0.5f, 1.0f);
        push_quad(x, y + h + listHeight - 1, w, 1.f, 0.5f, 0.5f, 0.5f, 1.0f);
        push_quad(x, y + h, 1.f, listHeight, 0.5f, 0.5f, 0.5f, 1.0f);
        push_quad(x + w - 1, y + h, 1.f, listHeight, 0.5f, 0.5f, 0.5f, 1.0f);

        // Draw scrollbar
        if (optionCount > maxVisibleItems) {
            float sbWidth = 8.0f;
            float sbX = x + w - sbWidth;
            float sbH = listHeight * ((float)maxVisibleItems / optionCount);
            float maxScroll = optionCount - maxVisibleItems;
            float sbY = y + h + (listHeight - sbH) * (*scrollOffset / maxScroll);
            
            push_quad(sbX, y + h, sbWidth, listHeight, 0.1f, 0.1f, 0.1f, 1.0f);
            push_quad(sbX, sbY, sbWidth, sbH, 0.4f, 0.4f, 0.4f, 1.0f);
        }
    }

    return changed;
}
