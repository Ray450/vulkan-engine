#if defined(__linux__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#define VK_USE_PLATFORM_WAYLAND_KHR
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_wayland.h>

#include "sys_linux.h"
#include "../../memory/safe_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

// Linux kernel evdev scancode constants (stable Linux ABI)
#define EVDEV_KEY_ESC          1
#define EVDEV_KEY_1            2
#define EVDEV_KEY_2            3
#define EVDEV_KEY_3            4
#define EVDEV_KEY_4            5
#define EVDEV_KEY_5            6
#define EVDEV_KEY_6            7
#define EVDEV_KEY_7            8
#define EVDEV_KEY_8            9
#define EVDEV_KEY_9            10
#define EVDEV_KEY_0            11
#define EVDEV_KEY_BACKSPACE    14
#define EVDEV_KEY_TAB          15
#define EVDEV_KEY_Q            16
#define EVDEV_KEY_W            17
#define EVDEV_KEY_E            18
#define EVDEV_KEY_R            19
#define EVDEV_KEY_T            20
#define EVDEV_KEY_Y            21
#define EVDEV_KEY_U            22
#define EVDEV_KEY_I            23
#define EVDEV_KEY_O            24
#define EVDEV_KEY_P            25
#define EVDEV_KEY_ENTER        28
#define EVDEV_KEY_LEFTCTRL     29
#define EVDEV_KEY_A            30
#define EVDEV_KEY_S            31
#define EVDEV_KEY_D            32
#define EVDEV_KEY_F            33
#define EVDEV_KEY_G            34
#define EVDEV_KEY_H            35
#define EVDEV_KEY_J            36
#define EVDEV_KEY_K            37
#define EVDEV_KEY_L            38
#define EVDEV_KEY_LEFTSHIFT    42
#define EVDEV_KEY_Z            44
#define EVDEV_KEY_X            45
#define EVDEV_KEY_C            46
#define EVDEV_KEY_V            47
#define EVDEV_KEY_B            48
#define EVDEV_KEY_N            49
#define EVDEV_KEY_M            50
#define EVDEV_KEY_RIGHTSHIFT   54
#define EVDEV_KEY_LEFTALT      56
#define EVDEV_KEY_SPACE        57
#define EVDEV_KEY_RIGHTCTRL    97
#define EVDEV_KEY_RIGHTALT     100
#define EVDEV_KEY_UP           103
#define EVDEV_KEY_LEFT         105
#define EVDEV_KEY_RIGHT        106
#define EVDEV_KEY_DOWN         108

#define EVDEV_BTN_LEFT         0x110
#define EVDEV_BTN_RIGHT        0x111
#define EVDEV_BTN_MIDDLE       0x112

#if __has_include(<xdg-shell-client-protocol.h>)
#include <xdg-shell-client-protocol.h>
#else
// Fallback standard XDG-shell v1 declarations if system lacks generated header
struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;

extern const struct wl_interface xdg_wm_base_interface;
extern const struct wl_interface xdg_surface_interface;
extern const struct wl_interface xdg_toplevel_interface;

struct xdg_wm_base_listener {
    void (*ping)(void *data, struct xdg_wm_base *xdg_wm_base, uint32_t serial);
};

struct xdg_surface_listener {
    void (*configure)(void *data, struct xdg_surface *xdg_surface, uint32_t serial);
};

struct xdg_toplevel_listener {
    void (*configure)(void *data, struct xdg_toplevel *xdg_toplevel, int32_t width, int32_t height, struct wl_array *states);
    void (*close)(void *data, struct xdg_toplevel *xdg_toplevel);
};

static inline void xdg_wm_base_pong(struct xdg_wm_base *xdg_wm_base, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *) xdg_wm_base, 3, serial);
}

static inline void xdg_surface_ack_configure(struct xdg_surface *xdg_surface, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *) xdg_surface, 4, serial);
}

static inline struct xdg_surface *xdg_wm_base_get_xdg_surface(struct xdg_wm_base *xdg_wm_base, struct wl_surface *surface) {
    struct wl_proxy *id = wl_proxy_marshal_constructor((struct wl_proxy *) xdg_wm_base, 2, &xdg_surface_interface, NULL, surface);
    return (struct xdg_surface *) id;
}

static inline struct xdg_toplevel *xdg_surface_get_toplevel(struct xdg_surface *xdg_surface) {
    struct wl_proxy *id = wl_proxy_marshal_constructor((struct wl_proxy *) xdg_surface, 1, &xdg_toplevel_interface, NULL);
    return (struct xdg_toplevel *) id;
}

static inline int xdg_wm_base_add_listener(struct xdg_wm_base *xdg_wm_base, const struct xdg_wm_base_listener *listener, void *data) {
    return wl_proxy_add_listener((struct wl_proxy *) xdg_wm_base, (void (**)(void)) listener, data);
}

static inline int xdg_surface_add_listener(struct xdg_surface *xdg_surface, const struct xdg_surface_listener *listener, void *data) {
    return wl_proxy_add_listener((struct wl_proxy *) xdg_surface, (void (**)(void)) listener, data);
}

static inline int xdg_toplevel_add_listener(struct xdg_toplevel *xdg_toplevel, const struct xdg_toplevel_listener *listener, void *data) {
    return wl_proxy_add_listener((struct wl_proxy *) xdg_toplevel, (void (**)(void)) listener, data);
}

static inline void xdg_toplevel_set_title(struct xdg_toplevel *xdg_toplevel, const char *title) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 2, title);
}

static inline void xdg_toplevel_set_app_id(struct xdg_toplevel *xdg_toplevel, const char *app_id) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 3, app_id);
}

#define XDG_TOPLEVEL_RESIZE_EDGE_NONE         0
#define XDG_TOPLEVEL_RESIZE_EDGE_TOP          1
#define XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM       2
#define XDG_TOPLEVEL_RESIZE_EDGE_LEFT         4
#define XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT     5
#define XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_LEFT  6
#define XDG_TOPLEVEL_RESIZE_EDGE_RIGHT        8
#define XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT    9
#define XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT 10

#define XDG_TOPLEVEL_STATE_MAXIMIZED          1

static inline void xdg_toplevel_move(struct xdg_toplevel *xdg_toplevel, struct wl_seat *seat, uint32_t serial) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 5, seat, serial);
}

static inline void xdg_toplevel_resize(struct xdg_toplevel *xdg_toplevel, struct wl_seat *seat, uint32_t serial, uint32_t edges) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 6, seat, serial, edges);
}

static inline void xdg_toplevel_set_maximized(struct xdg_toplevel *xdg_toplevel) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 9);
}

static inline void xdg_toplevel_unset_maximized(struct xdg_toplevel *xdg_toplevel) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 10);
}

static inline void xdg_toplevel_set_minimized(struct xdg_toplevel *xdg_toplevel) {
    wl_proxy_marshal((struct wl_proxy *) xdg_toplevel, 13);
}

static inline void xdg_surface_set_window_geometry(struct xdg_surface *xdg_surface, int32_t x, int32_t y, int32_t width, int32_t height) {
    wl_proxy_marshal((struct wl_proxy *) xdg_surface, 3, x, y, width, height);
}
#endif

extern const struct wl_interface wl_output_interface;
extern const struct wl_interface wl_seat_interface;
extern const struct wl_interface wl_surface_interface;
extern const struct wl_interface xdg_popup_interface;
extern const struct wl_interface xdg_positioner_interface;
extern const struct wl_interface xdg_surface_interface;
extern const struct wl_interface xdg_toplevel_interface;

static const struct wl_interface* xdg_shell_types[] = {
    NULL,
    NULL,
    NULL,
    NULL,
    &xdg_positioner_interface,
    &xdg_surface_interface,
    &wl_surface_interface,
    &xdg_toplevel_interface,
    &xdg_popup_interface,
    &xdg_surface_interface,
    &xdg_positioner_interface,
    &xdg_toplevel_interface,
    &wl_seat_interface,
    NULL,
    NULL,
    NULL,
    &wl_seat_interface,
    NULL,
    &wl_seat_interface,
    NULL,
    NULL,
    &wl_output_interface,
    &wl_seat_interface,
    NULL,
    &xdg_positioner_interface,
    NULL,
};

static const struct wl_message xdg_wm_base_requests[] = {
    {"destroy", "", xdg_shell_types + 0},
    {"create_positioner", "n", xdg_shell_types + 4},
    {"get_xdg_surface", "no", xdg_shell_types + 5},
    {"pong", "u", xdg_shell_types + 0},
};

static const struct wl_message xdg_wm_base_events[] = {
    {"ping", "u", xdg_shell_types + 0},
};

const struct wl_interface xdg_wm_base_interface = {
    "xdg_wm_base", 7, 4, xdg_wm_base_requests, 1, xdg_wm_base_events,
};

static const struct wl_message xdg_positioner_requests[] = {
    {"destroy", "", xdg_shell_types + 0},
    {"set_size", "ii", xdg_shell_types + 0},
    {"set_anchor_rect", "iiii", xdg_shell_types + 0},
    {"set_anchor", "u", xdg_shell_types + 0},
    {"set_gravity", "u", xdg_shell_types + 0},
    {"set_constraint_adjustment", "u", xdg_shell_types + 0},
    {"set_offset", "ii", xdg_shell_types + 0},
    {"set_reactive", "3", xdg_shell_types + 0},
    {"set_parent_size", "3ii", xdg_shell_types + 0},
    {"set_parent_configure", "3u", xdg_shell_types + 0},
};

const struct wl_interface xdg_positioner_interface = {
    "xdg_positioner", 7, 10, xdg_positioner_requests, 0, NULL,
};

static const struct wl_message xdg_surface_requests[] = {
    {"destroy", "", xdg_shell_types + 0},
    {"get_toplevel", "n", xdg_shell_types + 7},
    {"get_popup", "n?oo", xdg_shell_types + 8},
    {"set_window_geometry", "iiii", xdg_shell_types + 0},
    {"ack_configure", "u", xdg_shell_types + 0},
};

static const struct wl_message xdg_surface_events[] = {
    {"configure", "u", xdg_shell_types + 0},
};

const struct wl_interface xdg_surface_interface = {
    "xdg_surface", 7, 5, xdg_surface_requests, 1, xdg_surface_events,
};

static const struct wl_message xdg_toplevel_requests[] = {
    {"destroy", "", xdg_shell_types + 0},
    {"set_parent", "?o", xdg_shell_types + 11},
    {"set_title", "s", xdg_shell_types + 0},
    {"set_app_id", "s", xdg_shell_types + 0},
    {"show_window_menu", "ouii", xdg_shell_types + 12},
    {"move", "ou", xdg_shell_types + 16},
    {"resize", "ouu", xdg_shell_types + 18},
    {"set_max_size", "ii", xdg_shell_types + 0},
    {"set_min_size", "ii", xdg_shell_types + 0},
    {"set_maximized", "", xdg_shell_types + 0},
    {"unset_maximized", "", xdg_shell_types + 0},
    {"set_fullscreen", "?o", xdg_shell_types + 21},
    {"unset_fullscreen", "", xdg_shell_types + 0},
    {"set_minimized", "", xdg_shell_types + 0},
};

static const struct wl_message xdg_toplevel_events[] = {
    {"configure", "iia", xdg_shell_types + 0},
    {"close", "", xdg_shell_types + 0},
    {"configure_bounds", "4ii", xdg_shell_types + 0},
    {"wm_capabilities", "5a", xdg_shell_types + 0},
};

const struct wl_interface xdg_toplevel_interface = {
    "xdg_toplevel", 7, 14, xdg_toplevel_requests, 4, xdg_toplevel_events,
};

static const struct wl_message xdg_popup_requests[] = {
    {"destroy", "", xdg_shell_types + 0},
    {"grab", "ou", xdg_shell_types + 22},
    {"reposition", "3ou", xdg_shell_types + 24},
};

static const struct wl_message xdg_popup_events[] = {
    {"configure", "iiii", xdg_shell_types + 0},
    {"popup_done", "", xdg_shell_types + 0},
    {"repositioned", "3u", xdg_shell_types + 0},
};

const struct wl_interface xdg_popup_interface = {
    "xdg_popup", 7, 3, xdg_popup_requests, 3, xdg_popup_events,
};

/* --------------------------------------------------------------------------
   XDG Decoration Protocol (Server-Side Decorations: Titlebar, Minimize, Close)
   -------------------------------------------------------------------------- */
struct zxdg_decoration_manager_v1;
struct zxdg_toplevel_decoration_v1;

extern const struct wl_interface zxdg_decoration_manager_v1_interface;
extern const struct wl_interface zxdg_toplevel_decoration_v1_interface;

#define ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE 1
#define ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE 2

static const struct wl_interface* zxdg_decoration_types[] = {
    NULL,
    &zxdg_toplevel_decoration_v1_interface,
    &xdg_toplevel_interface,
};

static const struct wl_message zxdg_decoration_manager_v1_requests[] = {
    {"destroy", "", zxdg_decoration_types + 0},
    {"get_toplevel_decoration", "no", zxdg_decoration_types + 1},
};

const struct wl_interface zxdg_decoration_manager_v1_interface = {
    "zxdg_decoration_manager_v1", 1, 2, zxdg_decoration_manager_v1_requests, 0, NULL,
};

static const struct wl_message zxdg_toplevel_decoration_v1_requests[] = {
    {"destroy", "", zxdg_decoration_types + 0},
    {"set_mode", "u", zxdg_decoration_types + 0},
    {"unset_mode", "", zxdg_decoration_types + 0},
};

static const struct wl_message zxdg_toplevel_decoration_v1_events[] = {
    {"configure", "u", zxdg_decoration_types + 0},
};

const struct wl_interface zxdg_toplevel_decoration_v1_interface = {
    "zxdg_toplevel_decoration_v1", 1, 3, zxdg_toplevel_decoration_v1_requests, 1, zxdg_toplevel_decoration_v1_events,
};

struct zxdg_toplevel_decoration_v1_listener {
    void (*configure)(void *data, struct zxdg_toplevel_decoration_v1 *zxdg_toplevel_decoration_v1, uint32_t mode);
};

static inline struct zxdg_toplevel_decoration_v1 *zxdg_decoration_manager_v1_get_toplevel_decoration(
    struct zxdg_decoration_manager_v1 *zxdg_decoration_manager_v1, struct xdg_toplevel *toplevel) {
    struct wl_proxy *id = wl_proxy_marshal_constructor((struct wl_proxy *) zxdg_decoration_manager_v1,
                                                      1, &zxdg_toplevel_decoration_v1_interface, NULL, toplevel);
    return (struct zxdg_toplevel_decoration_v1 *) id;
}

static inline void zxdg_toplevel_decoration_v1_set_mode(
    struct zxdg_toplevel_decoration_v1 *zxdg_toplevel_decoration_v1, uint32_t mode) {
    wl_proxy_marshal((struct wl_proxy *) zxdg_toplevel_decoration_v1, 1, mode);
}

static inline int zxdg_toplevel_decoration_v1_add_listener(
    struct zxdg_toplevel_decoration_v1 *zxdg_toplevel_decoration_v1,
    const struct zxdg_toplevel_decoration_v1_listener *listener, void *data) {
    return wl_proxy_add_listener((struct wl_proxy *) zxdg_toplevel_decoration_v1,
                                 (void (**)(void)) listener, data);
}

#define WAYLAND_TITLEBAR_HEIGHT 30

typedef enum {
    CURSOR_DEFAULT,
    CURSOR_RESIZE_TOP,
    CURSOR_RESIZE_BOTTOM,
    CURSOR_RESIZE_LEFT,
    CURSOR_RESIZE_RIGHT,
    CURSOR_RESIZE_TOP_LEFT,
    CURSOR_RESIZE_TOP_RIGHT,
    CURSOR_RESIZE_BOTTOM_LEFT,
    CURSOR_RESIZE_BOTTOM_RIGHT,
    CURSOR_COUNT
} CursorType;

typedef struct {
    struct wl_display*                    display;
    struct wl_registry*                   registry;
    struct wl_compositor*                 compositor;
    struct wl_subcompositor*              subcompositor;
    struct wl_shm*                        shm;
    struct xdg_wm_base*                   wm_base;
    struct wl_seat*                       seat;
    struct wl_pointer*                    pointer;
    struct wl_keyboard*                   keyboard;
    struct wl_surface*                    surface;
    struct xdg_surface*                   xdg_surface;
    struct xdg_toplevel*                  xdg_toplevel;
    struct zxdg_decoration_manager_v1*    decoration_manager;
    struct zxdg_toplevel_decoration_v1*   toplevel_decoration;

    // Client-Side Decorations (CSD) State
    struct wl_surface*                    titlebar_surface;
    struct wl_subsurface*                 titlebar_subsurface;
    struct wl_shm_pool*                   titlebar_pool;
    struct wl_buffer*                     titlebar_buffer;
    uint32_t*                             titlebar_pixels;
    size_t                                titlebar_shm_size;
    int                                   titlebar_shm_fd;
    int                                   titlebar_width;
    bool                                  server_side_decorations;
    bool                                  csd_hover_close;
    bool                                  csd_hover_maximize;
    bool                                  csd_hover_minimize;
    bool                                  is_maximized;
    int                                   saved_width;
    int                                   saved_height;
    uint32_t                              last_click_time_ms;
    struct wl_surface*                    current_pointer_surface;
    uint32_t                              last_pointer_serial;

    // Cursor & Resize State
    struct wl_cursor_theme*               cursor_theme;
    struct wl_cursor*                     cursors[CURSOR_COUNT];
    struct wl_surface*                    cursor_surface;
    CursorType                            current_cursor_type;
    uint32_t                              active_resize_edge;

    bool                                  configured;
    bool                                  keyStates[256];
    uint32_t                              mouseButtonMask;
} WaylandContext;

static WaylandContext s_wl = {0};

/* --------------------------------------------------------------------------
   Embedded 5x7 Monospace Font (ASCII 32..126) for CSD Title Bar
   -------------------------------------------------------------------------- */
static const uint8_t s_font5x7[96][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // 32 ' '
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // 33 '!'
    {0x00, 0x07, 0x00, 0x07, 0x00}, // 34 '"'
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // 35 '#'
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // 36 '$'
    {0x23, 0x13, 0x08, 0x64, 0x62}, // 37 '%'
    {0x36, 0x49, 0x55, 0x22, 0x50}, // 38 '&'
    {0x00, 0x05, 0x03, 0x00, 0x00}, // 39 '''
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // 40 '('
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // 41 ')'
    {0x14, 0x08, 0x3E, 0x08, 0x14}, // 42 '*'
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // 43 '+'
    {0x00, 0x50, 0x30, 0x00, 0x00}, // 44 ','
    {0x08, 0x08, 0x08, 0x08, 0x08}, // 45 '-'
    {0x00, 0x60, 0x60, 0x00, 0x00}, // 46 '.'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // 47 '/'
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 48 '0'
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 49 '1'
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 50 '2'
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 51 '3'
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 52 '4'
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 53 '5'
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 54 '6'
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 55 '7'
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 56 '8'
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 57 '9'
    {0x00, 0x36, 0x36, 0x00, 0x00}, // 58 ':'
    {0x00, 0x56, 0x36, 0x00, 0x00}, // 59 ';'
    {0x08, 0x14, 0x22, 0x41, 0x00}, // 60 '<'
    {0x14, 0x14, 0x14, 0x14, 0x14}, // 61 '='
    {0x00, 0x41, 0x22, 0x14, 0x08}, // 62 '>'
    {0x02, 0x01, 0x51, 0x09, 0x06}, // 63 '?'
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // 64 '@'
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 65 'A'
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 66 'B'
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 67 'C'
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 68 'D'
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 69 'E'
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 70 'F'
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 71 'G'
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 72 'H'
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // 73 'I'
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // 74 'J'
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // 75 'K'
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // 76 'L'
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 77 'M'
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 78 'N'
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 79 'O'
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 80 'P'
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 81 'Q'
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // 82 'R'
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 83 'S'
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // 84 'T'
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 85 'U'
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 86 'V'
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 87 'W'
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 88 'X'
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 89 'Y'
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 90 'Z'
    {0x00, 0x7F, 0x41, 0x41, 0x00}, // 91 '['
    {0x02, 0x04, 0x08, 0x10, 0x20}, // 92 '\'
    {0x00, 0x41, 0x41, 0x7F, 0x00}, // 93 ']'
    {0x04, 0x02, 0x01, 0x02, 0x04}, // 94 '^'
    {0x40, 0x40, 0x40, 0x40, 0x40}, // 95 '_'
    {0x00, 0x01, 0x02, 0x04, 0x00}, // 96 '`'
    {0x20, 0x54, 0x54, 0x54, 0x78}, // 97 'a'
    {0x7F, 0x48, 0x44, 0x44, 0x38}, // 98 'b'
    {0x38, 0x44, 0x44, 0x44, 0x20}, // 99 'c'
    {0x38, 0x44, 0x44, 0x48, 0x7F}, // 100 'd'
    {0x38, 0x54, 0x54, 0x54, 0x18}, // 101 'e'
    {0x08, 0x7E, 0x09, 0x01, 0x02}, // 102 'f'
    {0x08, 0x54, 0x54, 0x54, 0x3C}, // 103 'g'
    {0x7F, 0x08, 0x04, 0x04, 0x78}, // 104 'h'
    {0x00, 0x44, 0x7D, 0x40, 0x00}, // 105 'i'
    {0x20, 0x40, 0x44, 0x3D, 0x00}, // 106 'j'
    {0x7F, 0x10, 0x28, 0x44, 0x00}, // 107 'k'
    {0x00, 0x41, 0x7F, 0x40, 0x00}, // 108 'l'
    {0x7C, 0x04, 0x18, 0x04, 0x78}, // 109 'm'
    {0x7C, 0x08, 0x04, 0x04, 0x78}, // 110 'n'
    {0x38, 0x44, 0x44, 0x44, 0x38}, // 111 'o'
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // 112 'p'
    {0x08, 0x14, 0x14, 0x18, 0x7C}, // 113 'q'
    {0x7C, 0x08, 0x04, 0x04, 0x08}, // 114 'r'
    {0x48, 0x54, 0x54, 0x54, 0x20}, // 115 's'
    {0x04, 0x3F, 0x44, 0x40, 0x20}, // 116 't'
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // 117 'u'
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, // 118 'v'
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, // 119 'w'
    {0x44, 0x28, 0x10, 0x28, 0x44}, // 120 'x'
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, // 121 'y'
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // 122 'z'
    {0x00, 0x08, 0x36, 0x41, 0x00}, // 123 '{'
    {0x00, 0x00, 0x7F, 0x00, 0x00}, // 124 '|'
    {0x00, 0x41, 0x36, 0x08, 0x00}, // 125 '}'
    {0x08, 0x04, 0x08, 0x10, 0x08}, // 126 '~'
};

static void csd_draw_char(uint32_t *pixels, int pitch, int startX, int startY, char c, uint32_t color) {
    if (c < 32 || c > 126) return;
    const uint8_t *glyph = s_font5x7[(int)(c - 32)];
    for (int col = 0; col < 5; ++col) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; ++row) {
            if ((bits >> row) & 1) {
                int px = startX + col;
                int py = startY + row;
                if (px >= 0 && px < window.width && py >= 0 && py < WAYLAND_TITLEBAR_HEIGHT) {
                    pixels[py * pitch + px] = color;
                }
            }
        }
    }
}

static void csd_draw_string(uint32_t *pixels, int pitch, int startX, int startY, const char *str, uint32_t color) {
    if (!str) return;
    int curX = startX;
    while (*str) {
        csd_draw_char(pixels, pitch, curX, startY, *str, color);
        curX += 6;
        str++;
    }
}

static int csd_create_shm_file(off_t size) {
    int fd = -1;
#if defined(MFD_CLOEXEC)
    fd = memfd_create("wl_csd_titlebar", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0) {
        fd = memfd_create("wl_csd_titlebar", MFD_CLOEXEC);
    }
#endif
    if (fd < 0) {
        char shm_template[] = "/tmp/wl-csd-XXXXXX";
        fd = mkstemp(shm_template);
        if (fd >= 0) {
            unlink(shm_template);
        }
    }
    if (fd >= 0) {
        if (ftruncate(fd, size) < 0) {
            close(fd);
            return -1;
        }
    }
    return fd;
}

static bool csd_allocate_buffer(int width) {
    if (width <= 0) width = 800;
    size_t size = (size_t)width * WAYLAND_TITLEBAR_HEIGHT * 4;

    if (s_wl.titlebar_buffer && s_wl.titlebar_width == width) {
        return true;
    }

    if (s_wl.titlebar_buffer) {
        wl_buffer_destroy(s_wl.titlebar_buffer);
        s_wl.titlebar_buffer = NULL;
    }
    if (s_wl.titlebar_pool) {
        wl_shm_pool_destroy(s_wl.titlebar_pool);
        s_wl.titlebar_pool = NULL;
    }
    if (s_wl.titlebar_pixels && s_wl.titlebar_shm_size > 0) {
        munmap(s_wl.titlebar_pixels, s_wl.titlebar_shm_size);
        s_wl.titlebar_pixels = NULL;
    }
    if (s_wl.titlebar_shm_fd >= 0) {
        close(s_wl.titlebar_shm_fd);
        s_wl.titlebar_shm_fd = -1;
    }

    if (!s_wl.shm) {
        return false;
    }

    s_wl.titlebar_shm_fd = csd_create_shm_file((off_t)size);
    if (s_wl.titlebar_shm_fd < 0) {
        LOG_WARN("Failed to create SHM file for Wayland CSD titlebar.");
        return false;
    }

    s_wl.titlebar_pixels = (uint32_t*)mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, s_wl.titlebar_shm_fd, 0);
    if (s_wl.titlebar_pixels == MAP_FAILED) {
        close(s_wl.titlebar_shm_fd);
        s_wl.titlebar_shm_fd = -1;
        s_wl.titlebar_pixels = NULL;
        return false;
    }

    s_wl.titlebar_shm_size = size;
    s_wl.titlebar_width = width;

    s_wl.titlebar_pool = wl_shm_create_pool(s_wl.shm, s_wl.titlebar_shm_fd, (int32_t)size);
    if (!s_wl.titlebar_pool) {
        munmap(s_wl.titlebar_pixels, size);
        close(s_wl.titlebar_shm_fd);
        s_wl.titlebar_shm_fd = -1;
        s_wl.titlebar_pixels = NULL;
        return false;
    }

    s_wl.titlebar_buffer = wl_shm_pool_create_buffer(
        s_wl.titlebar_pool, 0, width, WAYLAND_TITLEBAR_HEIGHT,
        width * 4, WL_SHM_FORMAT_ARGB8888);

    return (s_wl.titlebar_buffer != NULL);
}

static void csd_titlebar_redraw(void) {
    if (!s_wl.titlebar_surface || s_wl.server_side_decorations) {
        return;
    }
    int width = window.width;
    if (width <= 0) width = 800;

    if (!csd_allocate_buffer(width)) {
        return;
    }

    uint32_t *p = s_wl.titlebar_pixels;
    int pitch = width;

    // 1. Clear titlebar background (#18181b dark theme with #27272a bottom border)
    for (int y = 0; y < WAYLAND_TITLEBAR_HEIGHT; ++y) {
        for (int x = 0; x < width; ++x) {
            p[y * pitch + x] = (y == WAYLAND_TITLEBAR_HEIGHT - 1) ? 0xFF27272A : 0xFF18181B;
        }
    }

    // 2. Draw close button area [width - 36 .. width]
    int closeX0 = width - 36;
    int closeX1 = width;
    uint32_t closeBg = s_wl.csd_hover_close ? 0xFFEF4444 : 0xFF18181B;
    for (int y = 1; y < WAYLAND_TITLEBAR_HEIGHT - 1; ++y) {
        for (int x = closeX0; x < closeX1; ++x) {
            p[y * pitch + x] = closeBg;
        }
    }

    // Draw close '✕' glyph
    int cx = closeX0 + (closeX1 - closeX0) / 2;
    int cy = WAYLAND_TITLEBAR_HEIGHT / 2;
    for (int d = -4; d <= 4; ++d) {
        p[(cy + d) * pitch + (cx + d)]     = 0xFFFFFFFF;
        p[(cy + d) * pitch + (cx + d + 1)] = 0xFFFFFFFF;
        p[(cy + d) * pitch + (cx - d)]     = 0xFFFFFFFF;
        p[(cy + d) * pitch + (cx - d - 1)] = 0xFFFFFFFF;
    }

    // 3. Draw maximize button area [width - 72 .. width - 36]
    int maxX0 = width - 72;
    int maxX1 = width - 36;
    uint32_t maxBg = s_wl.csd_hover_maximize ? 0xFF3F3F46 : 0xFF18181B;
    for (int y = 1; y < WAYLAND_TITLEBAR_HEIGHT - 1; ++y) {
        for (int x = maxX0; x < maxX1; ++x) {
            p[y * pitch + x] = maxBg;
        }
    }

    // Draw maximize '[□]' glyph
    int qx = maxX0 + (maxX1 - maxX0) / 2;
    int qy = WAYLAND_TITLEBAR_HEIGHT / 2;
    for (int d = -4; d <= 4; ++d) {
        p[(qy - 4) * pitch + (qx + d)] = 0xFFFFFFFF;
        p[(qy + 4) * pitch + (qx + d)] = 0xFFFFFFFF;
        p[(qy + d) * pitch + (qx - 4)] = 0xFFFFFFFF;
        p[(qy + d) * pitch + (qx + 4)] = 0xFFFFFFFF;
    }

    // 4. Draw minimize button area [width - 108 .. width - 72]
    int minX0 = width - 108;
    int minX1 = width - 72;
    uint32_t minBg = s_wl.csd_hover_minimize ? 0xFF3F3F46 : 0xFF18181B;
    for (int y = 1; y < WAYLAND_TITLEBAR_HEIGHT - 1; ++y) {
        for (int x = minX0; x < minX1; ++x) {
            p[y * pitch + x] = minBg;
        }
    }

    // Draw minimize '—' glyph
    int mx = minX0 + (minX1 - minX0) / 2;
    int my = WAYLAND_TITLEBAR_HEIGHT / 2;
    for (int d = -5; d <= 5; ++d) {
        p[my * pitch + (mx + d)]       = 0xFFFFFFFF;
        p[(my + 1) * pitch + (mx + d)] = 0xFFFFFFFF;
    }

    // 5. Draw window title text
    csd_draw_string(p, pitch, 12, 11, "Vulkan Game Engine", 0xFFE4E4E7);

    // 5. Commit subsurface buffer
    wl_surface_attach(s_wl.titlebar_surface, s_wl.titlebar_buffer, 0, 0);
    wl_surface_damage(s_wl.titlebar_surface, 0, 0, width, WAYLAND_TITLEBAR_HEIGHT);
    wl_surface_commit(s_wl.titlebar_surface);
}

/* --------------------------------------------------------------------------
   XDG-Shell Protocol Listeners
   -------------------------------------------------------------------------- */
static void xdg_wm_base_handle_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    // Immediate pong response so compositor never kills the app
    xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener s_wm_base_listener = {
    .ping = xdg_wm_base_handle_ping,
};

static void xdg_surface_handle_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    xdg_surface_ack_configure(xdg_surface, serial);
    s_wl.configured = true;
    if (window.width > 0 && window.height > 0) {
        xdg_surface_set_window_geometry(xdg_surface, 0, 0, window.width, window.height);
    }
}

static const struct xdg_surface_listener s_surface_listener = {
    .configure = xdg_surface_handle_configure,
};

static void xdg_toplevel_handle_configure(void *data, struct xdg_toplevel *toplevel,
                                          int32_t width, int32_t height, struct wl_array *states) {
    (void)data; (void)toplevel;
    bool is_max = false;
    if (states && states->data) {
        uint32_t *state;
        for (state = (uint32_t *)states->data;
             (const char *)state < ((const char *)states->data + states->size);
             state++) {
            if (*state == XDG_TOPLEVEL_STATE_MAXIMIZED) {
                is_max = true;
            }
        }
    }

    if (!s_wl.is_maximized && is_max) {
        // Save unmaximized window geometry before maximizing
        s_wl.saved_width = window.width;
        s_wl.saved_height = window.height;
    }
    s_wl.is_maximized = is_max;

    int new_width = width;
    int new_height = height;

    if (new_width <= 0 || new_height <= 0) {
        if (!is_max && s_wl.saved_width > 0 && s_wl.saved_height > 0) {
            new_width = s_wl.saved_width;
            new_height = s_wl.saved_height;
        } else {
            new_width = window.width > 0 ? window.width : 800;
            new_height = window.height > 0 ? window.height : 600;
        }
    }

    if (new_width != window.width || new_height != window.height) {
        window.width = new_width;
        window.height = new_height;
        window.framebufferResized = true;

        if (!s_wl.server_side_decorations) {
            if (s_wl.titlebar_subsurface) {
                int titlebar_y = is_max ? 0 : -WAYLAND_TITLEBAR_HEIGHT;
                wl_subsurface_set_position(s_wl.titlebar_subsurface, 0, titlebar_y);
            }
            csd_titlebar_redraw();
        }
    }
}

static void xdg_toplevel_handle_close(void *data, struct xdg_toplevel *toplevel) {
    (void)data; (void)toplevel;
    window.shouldClose = true;
}

static const struct xdg_toplevel_listener s_toplevel_listener = {
    .configure = xdg_toplevel_handle_configure,
    .close     = xdg_toplevel_handle_close,
};

static void decoration_handle_configure(void *data, struct zxdg_toplevel_decoration_v1 *decoration, uint32_t mode) {
    (void)data; (void)decoration;
    if (mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE) {
        s_wl.server_side_decorations = true;
        if (s_wl.titlebar_surface) {
            wl_surface_attach(s_wl.titlebar_surface, NULL, 0, 0);
            wl_surface_commit(s_wl.titlebar_surface);
        }
    } else {
        s_wl.server_side_decorations = false;
        csd_titlebar_redraw();
    }
}

static const struct zxdg_toplevel_decoration_v1_listener s_decoration_listener = {
    .configure = decoration_handle_configure,
};

/* --------------------------------------------------------------------------
   Native System Cursor Management & Window Resizing (libwayland-cursor)
   -------------------------------------------------------------------------- */
static void wayland_cursor_init(void) {
    if (!s_wl.shm || !s_wl.compositor) return;

    int cursor_size = 24;
    const char *size_env = getenv("XCURSOR_SIZE");
    if (size_env) {
        int parsed = atoi(size_env);
        if (parsed > 0) cursor_size = parsed;
    }

    const char *theme_env = getenv("XCURSOR_THEME");
    s_wl.cursor_theme = wl_cursor_theme_load(theme_env, cursor_size, s_wl.shm);
    if (!s_wl.cursor_theme) {
        s_wl.cursor_theme = wl_cursor_theme_load("default", cursor_size, s_wl.shm);
    }

    if (s_wl.cursor_theme) {
        // Default standard pointer
        s_wl.cursors[CURSOR_DEFAULT] = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "default");
        if (!s_wl.cursors[CURSOR_DEFAULT]) {
            s_wl.cursors[CURSOR_DEFAULT] = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "left_ptr");
        }

        // Top & Bottom resize
        struct wl_cursor* ns = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "ns-resize");
        if (!ns) ns = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "v_double_arrow");
        if (!ns) ns = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "s-resize");
        if (!ns) ns = s_wl.cursors[CURSOR_DEFAULT];
        s_wl.cursors[CURSOR_RESIZE_TOP] = ns;
        s_wl.cursors[CURSOR_RESIZE_BOTTOM] = ns;

        // Left & Right resize
        struct wl_cursor* ew = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "ew-resize");
        if (!ew) ew = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "h_double_arrow");
        if (!ew) ew = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "e-resize");
        if (!ew) ew = s_wl.cursors[CURSOR_DEFAULT];
        s_wl.cursors[CURSOR_RESIZE_LEFT] = ew;
        s_wl.cursors[CURSOR_RESIZE_RIGHT] = ew;

        // Diagonal top-left / bottom-right
        struct wl_cursor* nwse = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "nwse-resize");
        if (!nwse) nwse = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "top_left_corner");
        if (!nwse) nwse = s_wl.cursors[CURSOR_DEFAULT];
        s_wl.cursors[CURSOR_RESIZE_TOP_LEFT] = nwse;
        s_wl.cursors[CURSOR_RESIZE_BOTTOM_RIGHT] = nwse;

        // Diagonal top-right / bottom-left
        struct wl_cursor* nesw = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "nesw-resize");
        if (!nesw) nesw = wl_cursor_theme_get_cursor(s_wl.cursor_theme, "top_right_corner");
        if (!nesw) nesw = s_wl.cursors[CURSOR_DEFAULT];
        s_wl.cursors[CURSOR_RESIZE_TOP_RIGHT] = nesw;
        s_wl.cursors[CURSOR_RESIZE_BOTTOM_LEFT] = nesw;
    }

    s_wl.cursor_surface = wl_compositor_create_surface(s_wl.compositor);
    s_wl.current_cursor_type = CURSOR_DEFAULT;
}

static void wayland_set_cursor(CursorType type) {
    if (!s_wl.pointer || !s_wl.cursor_surface) return;
    s_wl.current_cursor_type = type;

    struct wl_cursor* cur = s_wl.cursors[type];
    if (!cur) cur = s_wl.cursors[CURSOR_DEFAULT];
    if (!cur) return;

    struct wl_cursor_image* image = cur->images[0];
    if (!image) return;

    struct wl_buffer* buffer = wl_cursor_image_get_buffer(image);
    if (!buffer) return;

    wl_pointer_set_cursor(s_wl.pointer, s_wl.last_pointer_serial, s_wl.cursor_surface, image->hotspot_x, image->hotspot_y);
    wl_surface_attach(s_wl.cursor_surface, buffer, 0, 0);
    wl_surface_damage(s_wl.cursor_surface, 0, 0, image->width, image->height);
    wl_surface_commit(s_wl.cursor_surface);
}

#define BORDER_MARGIN 8

static uint32_t wayland_get_resize_edge(struct wl_surface *surface, double sx, double sy, CursorType *outCursor) {
    if (s_wl.is_maximized) {
        if (outCursor) *outCursor = CURSOR_DEFAULT;
        return XDG_TOPLEVEL_RESIZE_EDGE_NONE;
    }

    int w = window.width;
    int h = window.height;
    uint32_t edge = XDG_TOPLEVEL_RESIZE_EDGE_NONE;
    CursorType cur = CURSOR_DEFAULT;

    if (surface == s_wl.titlebar_surface) {
        // Over CSD Titlebar (height 30)
        // If over window control buttons, do not resize!
        if (sx >= w - 108) {
            if (outCursor) *outCursor = CURSOR_DEFAULT;
            return XDG_TOPLEVEL_RESIZE_EDGE_NONE;
        }

        if (sy < BORDER_MARGIN) {
            if (sx < BORDER_MARGIN) {
                edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT;
                cur  = CURSOR_RESIZE_TOP_LEFT;
            } else if (sx >= w - BORDER_MARGIN) {
                edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT;
                cur  = CURSOR_RESIZE_TOP_RIGHT;
            } else {
                edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP;
                cur  = CURSOR_RESIZE_TOP;
            }
        } else if (sx < BORDER_MARGIN) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_LEFT;
            cur  = CURSOR_RESIZE_LEFT;
        } else if (sx >= w - BORDER_MARGIN) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_RIGHT;
            cur  = CURSOR_RESIZE_RIGHT;
        }
    } else if (surface == s_wl.surface) {
        // Main window client area
        bool left   = (sx < BORDER_MARGIN);
        bool right  = (sx >= w - BORDER_MARGIN);
        bool bottom = (sy >= h - BORDER_MARGIN);
        bool top    = s_wl.server_side_decorations ? (sy < BORDER_MARGIN) : false;

        if (top && left) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT;
            cur  = CURSOR_RESIZE_TOP_LEFT;
        } else if (top && right) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT;
            cur  = CURSOR_RESIZE_TOP_RIGHT;
        } else if (bottom && left) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_LEFT;
            cur  = CURSOR_RESIZE_BOTTOM_LEFT;
        } else if (bottom && right) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT;
            cur  = CURSOR_RESIZE_BOTTOM_RIGHT;
        } else if (left) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_LEFT;
            cur  = CURSOR_RESIZE_LEFT;
        } else if (right) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_RIGHT;
            cur  = CURSOR_RESIZE_RIGHT;
        } else if (bottom) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM;
            cur  = CURSOR_RESIZE_BOTTOM;
        } else if (top) {
            edge = XDG_TOPLEVEL_RESIZE_EDGE_TOP;
            cur  = CURSOR_RESIZE_TOP;
        }
    }

    if (outCursor) *outCursor = cur;
    return edge;
}

/* --------------------------------------------------------------------------
   Pointer & Keyboard Input Listeners
   -------------------------------------------------------------------------- */
static void pointer_handle_enter(void *data, struct wl_pointer *pointer, uint32_t serial,
                                 struct wl_surface *surface, wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)pointer;
    s_wl.current_pointer_surface = surface;
    s_wl.last_pointer_serial = serial;

    double px = wl_fixed_to_double(sx);
    double py = wl_fixed_to_double(sy);

    CursorType targetCursor = CURSOR_DEFAULT;
    s_wl.active_resize_edge = wayland_get_resize_edge(surface, px, py, &targetCursor);
    wayland_set_cursor(targetCursor);

    if (surface == s_wl.titlebar_surface) {
        bool hoverClose = (px >= window.width - 36 && px < window.width);
        bool hoverMax   = (px >= window.width - 72 && px < window.width - 36);
        bool hoverMin   = (px >= window.width - 108 && px < window.width - 72);
        if (hoverClose != s_wl.csd_hover_close ||
            hoverMax != s_wl.csd_hover_maximize ||
            hoverMin != s_wl.csd_hover_minimize) {
            s_wl.csd_hover_close = hoverClose;
            s_wl.csd_hover_maximize = hoverMax;
            s_wl.csd_hover_minimize = hoverMin;
            csd_titlebar_redraw();
        }
        return;
    }

    g_linuxMouseX = px;
    g_linuxMouseY = py;
}

static void pointer_handle_leave(void *data, struct wl_pointer *pointer, uint32_t serial,
                                 struct wl_surface *surface) {
    (void)data; (void)pointer; (void)serial;
    if (surface == s_wl.titlebar_surface) {
        if (s_wl.csd_hover_close || s_wl.csd_hover_maximize || s_wl.csd_hover_minimize) {
            s_wl.csd_hover_close = false;
            s_wl.csd_hover_maximize = false;
            s_wl.csd_hover_minimize = false;
            csd_titlebar_redraw();
        }
    }
    s_wl.current_pointer_surface = NULL;
    s_wl.active_resize_edge = XDG_TOPLEVEL_RESIZE_EDGE_NONE;
    s_wl.mouseButtonMask = 0;
}

static void pointer_handle_motion(void *data, struct wl_pointer *pointer, uint32_t time,
                                  wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)pointer; (void)time;
    double px = wl_fixed_to_double(sx);
    double py = wl_fixed_to_double(sy);

    if (s_wl.current_pointer_surface == s_wl.titlebar_surface) {
        bool hoverClose = (px >= window.width - 36 && px < window.width);
        bool hoverMax   = (px >= window.width - 72 && px < window.width - 36);
        bool hoverMin   = (px >= window.width - 108 && px < window.width - 72);
        if (hoverClose != s_wl.csd_hover_close ||
            hoverMax != s_wl.csd_hover_maximize ||
            hoverMin != s_wl.csd_hover_minimize) {
            s_wl.csd_hover_close = hoverClose;
            s_wl.csd_hover_maximize = hoverMax;
            s_wl.csd_hover_minimize = hoverMin;
            csd_titlebar_redraw();
        }
    }

    CursorType targetCursor = CURSOR_DEFAULT;
    s_wl.active_resize_edge = wayland_get_resize_edge(s_wl.current_pointer_surface, px, py, &targetCursor);
    if (targetCursor != s_wl.current_cursor_type) {
        wayland_set_cursor(targetCursor);
    }

    if (s_wl.current_pointer_surface == s_wl.surface) {
        g_linuxMouseX = px;
        g_linuxMouseY = py;
    }
}

static void pointer_handle_button(void *data, struct wl_pointer *pointer, uint32_t serial,
                                  uint32_t time, uint32_t button, uint32_t state) {
    (void)data; (void)pointer;
    s_wl.last_pointer_serial = serial;

    if (s_wl.current_pointer_surface == s_wl.titlebar_surface) {
        if (button == EVDEV_BTN_LEFT && state == WL_POINTER_BUTTON_STATE_PRESSED) {
            // First check if active edge resize along titlebar top/corners
            if (s_wl.active_resize_edge != XDG_TOPLEVEL_RESIZE_EDGE_NONE) {
                if (s_wl.xdg_toplevel && s_wl.seat) {
                    xdg_toplevel_resize(s_wl.xdg_toplevel, s_wl.seat, serial, s_wl.active_resize_edge);
                    return;
                }
            }

            if (s_wl.csd_hover_close) {
                window.shouldClose = true;
            } else if (s_wl.csd_hover_maximize) {
                if (s_wl.xdg_toplevel) {
                    if (s_wl.is_maximized) {
                        xdg_toplevel_unset_maximized(s_wl.xdg_toplevel);
                    } else {
                        xdg_toplevel_set_maximized(s_wl.xdg_toplevel);
                    }
                }
            } else if (s_wl.csd_hover_minimize) {
                if (s_wl.xdg_toplevel) {
                    xdg_toplevel_set_minimized(s_wl.xdg_toplevel);
                }
            } else {
                // Double-click on titlebar to toggle maximize / restore
                if (time - s_wl.last_click_time_ms < 300) {
                    if (s_wl.xdg_toplevel) {
                        if (s_wl.is_maximized) {
                            xdg_toplevel_unset_maximized(s_wl.xdg_toplevel);
                        } else {
                            xdg_toplevel_set_maximized(s_wl.xdg_toplevel);
                        }
                    }
                    s_wl.last_click_time_ms = 0;
                } else {
                    s_wl.last_click_time_ms = time;
                    if (s_wl.xdg_toplevel && s_wl.seat) {
                        xdg_toplevel_move(s_wl.xdg_toplevel, s_wl.seat, serial);
                    }
                }
            }
        }
        return;
    }

    // On main window surface
    if (button == EVDEV_BTN_LEFT && state == WL_POINTER_BUTTON_STATE_PRESSED) {
        if (s_wl.active_resize_edge != XDG_TOPLEVEL_RESIZE_EDGE_NONE) {
            if (s_wl.xdg_toplevel && s_wl.seat) {
                xdg_toplevel_resize(s_wl.xdg_toplevel, s_wl.seat, serial, s_wl.active_resize_edge);
                return;
            }
        }
    }

    uint32_t btnBit = 0;
    if (button == EVDEV_BTN_LEFT) btnBit = 1;
    else if (button == EVDEV_BTN_RIGHT) btnBit = 2;
    else if (button == EVDEV_BTN_MIDDLE) btnBit = 4;

    if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
        s_wl.mouseButtonMask |= btnBit;
    } else {
        s_wl.mouseButtonMask &= ~btnBit;
    }
}

static void pointer_handle_axis(void *data, struct wl_pointer *pointer, uint32_t time,
                                uint32_t axis, wl_fixed_t value) {
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        double delta = wl_fixed_to_double(value);
        if (delta > 0) g_linuxScrollY -= 1.0;
        else if (delta < 0) g_linuxScrollY += 1.0;
    }
}

static void pointer_handle_frame(void *data, struct wl_pointer *pointer) {
    (void)data; (void)pointer;
}

static void pointer_handle_axis_source(void *data, struct wl_pointer *pointer, uint32_t axis_source) {
    (void)data; (void)pointer; (void)axis_source;
}

static void pointer_handle_axis_stop(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis) {
    (void)data; (void)pointer; (void)time; (void)axis;
}

static void pointer_handle_axis_discrete(void *data, struct wl_pointer *pointer, uint32_t axis, int32_t discrete) {
    (void)data; (void)pointer; (void)axis; (void)discrete;
}

static const struct wl_pointer_listener s_pointer_listener = {
    .enter         = pointer_handle_enter,
    .leave         = pointer_handle_leave,
    .motion        = pointer_handle_motion,
    .button        = pointer_handle_button,
    .axis          = pointer_handle_axis,
    .frame         = pointer_handle_frame,
    .axis_source   = pointer_handle_axis_source,
    .axis_stop     = pointer_handle_axis_stop,
    .axis_discrete = pointer_handle_axis_discrete,
};

static void keyboard_handle_keymap(void *data, struct wl_keyboard *keyboard,
                                   uint32_t format, int32_t fd, uint32_t size) {
    (void)data; (void)keyboard; (void)format; (void)fd; (void)size;
}

static void keyboard_handle_enter(void *data, struct wl_keyboard *keyboard,
                                  uint32_t serial, struct wl_surface *surface,
                                  struct wl_array *keys) {
    (void)data; (void)keyboard; (void)serial; (void)surface; (void)keys;
}

static void keyboard_handle_leave(void *data, struct wl_keyboard *keyboard,
                                  uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)keyboard; (void)serial; (void)surface;
    safe_memset(s_wl.keyStates, sizeof(s_wl.keyStates), 0, sizeof(s_wl.keyStates));
}

static void keyboard_handle_key(void *data, struct wl_keyboard *keyboard,
                                uint32_t serial, uint32_t time, uint32_t key, uint32_t state) {
    (void)data; (void)keyboard; (void)serial; (void)time;
    // key is raw Linux evdev scancode
    if (key < 256) {
        s_wl.keyStates[key] = (state == WL_KEYBOARD_KEY_STATE_PRESSED);
    }

    if (state == WL_KEYBOARD_KEY_STATE_PRESSED) {
        // Enqueue common ASCII characters directly from evdev codes
        if (key >= EVDEV_KEY_1 && key <= EVDEV_KEY_9) {
            linux_char_queue_push('1' + (key - EVDEV_KEY_1));
        } else if (key == EVDEV_KEY_0) {
            linux_char_queue_push('0');
        } else if (key == EVDEV_KEY_SPACE) {
            linux_char_queue_push(' ');
        }
    }
}

static void keyboard_handle_modifiers(void *data, struct wl_keyboard *keyboard,
                                      uint32_t serial, uint32_t mods_depressed,
                                      uint32_t mods_latched, uint32_t mods_locked,
                                      uint32_t group) {
    (void)data; (void)keyboard; (void)serial; (void)mods_depressed;
    (void)mods_latched; (void)mods_locked; (void)group;
}

static void keyboard_handle_repeat_info(void *data, struct wl_keyboard *keyboard, int32_t rate, int32_t delay) {
    (void)data; (void)keyboard; (void)rate; (void)delay;
}

static const struct wl_keyboard_listener s_keyboard_listener = {
    .keymap      = keyboard_handle_keymap,
    .enter       = keyboard_handle_enter,
    .leave       = keyboard_handle_leave,
    .key         = keyboard_handle_key,
    .modifiers   = keyboard_handle_modifiers,
    .repeat_info = keyboard_handle_repeat_info,
};

static void seat_handle_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    (void)data;
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !s_wl.pointer) {
        s_wl.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(s_wl.pointer, &s_pointer_listener, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && s_wl.pointer) {
        wl_pointer_destroy(s_wl.pointer);
        s_wl.pointer = NULL;
    }

    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !s_wl.keyboard) {
        s_wl.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(s_wl.keyboard, &s_keyboard_listener, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && s_wl.keyboard) {
        wl_keyboard_destroy(s_wl.keyboard);
        s_wl.keyboard = NULL;
    }
}

static void seat_handle_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data; (void)seat; (void)name;
}

static const struct wl_seat_listener s_seat_listener = {
    .capabilities = seat_handle_capabilities,
    .name         = seat_handle_name,
};

/* --------------------------------------------------------------------------
   Registry Listener (Global Object Binding)
   -------------------------------------------------------------------------- */
static void registry_handle_global(void *data, struct wl_registry *registry,
                                   uint32_t name, const char *interface, uint32_t version) {
    (void)data;
    if (strcmp(interface, "wl_compositor") == 0) {
        uint32_t v = (version < 4) ? version : 4;
        s_wl.compositor = (struct wl_compositor *)wl_registry_bind(registry, name, &wl_compositor_interface, v);
    } else if (strcmp(interface, "xdg_wm_base") == 0) {
        uint32_t v = (version < 1) ? version : 1;
        s_wl.wm_base = (struct xdg_wm_base *)wl_registry_bind(registry, name, &xdg_wm_base_interface, v);
        xdg_wm_base_add_listener(s_wl.wm_base, &s_wm_base_listener, NULL);
    } else if (strcmp(interface, "wl_seat") == 0) {
        uint32_t v = (version < 4) ? version : 4;
        s_wl.seat = (struct wl_seat *)wl_registry_bind(registry, name, &wl_seat_interface, v);
        wl_seat_add_listener(s_wl.seat, &s_seat_listener, NULL);
    } else if (strcmp(interface, "wl_subcompositor") == 0) {
        uint32_t v = (version < 1) ? version : 1;
        s_wl.subcompositor = (struct wl_subcompositor *)wl_registry_bind(registry, name, &wl_subcompositor_interface, v);
    } else if (strcmp(interface, "wl_shm") == 0) {
        uint32_t v = (version < 1) ? version : 1;
        s_wl.shm = (struct wl_shm *)wl_registry_bind(registry, name, &wl_shm_interface, v);
    } else if (strcmp(interface, "zxdg_decoration_manager_v1") == 0) {
        uint32_t v = (version < 1) ? version : 1;
        s_wl.decoration_manager = (struct zxdg_decoration_manager_v1 *)wl_registry_bind(
            registry, name, &zxdg_decoration_manager_v1_interface, v);
    }
}

static void registry_handle_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener s_registry_listener = {
    .global        = registry_handle_global,
    .global_remove = registry_handle_global_remove,
};

/* --------------------------------------------------------------------------
   Public Wayland Backend Interface
   -------------------------------------------------------------------------- */
bool wayland_create_window(void** outWindow, int width, int height) {
    safe_memset(&s_wl, sizeof(s_wl), 0, sizeof(s_wl));

    s_wl.display = wl_display_connect(NULL);
    if (!s_wl.display) {
        LOG_WARN("Could not connect to Wayland display server.");
        return false;
    }

    s_wl.registry = wl_display_get_registry(s_wl.display);
    wl_registry_add_listener(s_wl.registry, &s_registry_listener, NULL);

    // Initial roundtrip to bind compositor, wm_base, seat, subcompositor, shm, and decoration manager
    wl_display_roundtrip(s_wl.display);

    if (!s_wl.compositor || !s_wl.wm_base) {
        LOG_WARN("Wayland compositor or xdg_wm_base unavailable.");
        wl_display_disconnect(s_wl.display);
        safe_memset(&s_wl, sizeof(s_wl), 0, sizeof(s_wl));
        return false;
    }

    s_wl.surface = wl_compositor_create_surface(s_wl.compositor);
    if (!s_wl.surface) {
        LOG_FATAL("Failed to create Wayland native surface.");
        return false;
    }

    s_wl.xdg_surface = xdg_wm_base_get_xdg_surface(s_wl.wm_base, s_wl.surface);
    xdg_surface_add_listener(s_wl.xdg_surface, &s_surface_listener, NULL);

    s_wl.xdg_toplevel = xdg_surface_get_toplevel(s_wl.xdg_surface);
    xdg_toplevel_add_listener(s_wl.xdg_toplevel, &s_toplevel_listener, NULL);

    xdg_toplevel_set_title(s_wl.xdg_toplevel, "Vulkan Game Engine");
    xdg_toplevel_set_app_id(s_wl.xdg_toplevel, "vulkan_game_engine");

    // Negotiate server-side window decorations if available
    if (s_wl.decoration_manager) {
        s_wl.toplevel_decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(
            s_wl.decoration_manager, s_wl.xdg_toplevel);
        zxdg_toplevel_decoration_v1_add_listener(
            s_wl.toplevel_decoration, &s_decoration_listener, NULL);
        zxdg_toplevel_decoration_v1_set_mode(
            s_wl.toplevel_decoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }

    // Initialize Client-Side Decorations (CSD) titlebar subsurface
    if (s_wl.subcompositor && s_wl.shm) {
        s_wl.titlebar_surface = wl_compositor_create_surface(s_wl.compositor);
        if (s_wl.titlebar_surface) {
            s_wl.titlebar_subsurface = wl_subcompositor_get_subsurface(
                s_wl.subcompositor, s_wl.titlebar_surface, s_wl.surface);
            if (s_wl.titlebar_subsurface) {
                wl_subsurface_set_position(s_wl.titlebar_subsurface, 0, -WAYLAND_TITLEBAR_HEIGHT);
                wl_subsurface_set_desync(s_wl.titlebar_subsurface);
                csd_titlebar_redraw();
            }
        }
    }

    // Initialize native system cursor
    wayland_cursor_init();

    wl_surface_commit(s_wl.surface);

    // Wait for initial configure event handshake before returning
    int roundtrip_count = 0;
    while (!s_wl.configured && roundtrip_count < 10) {
        wl_display_roundtrip(s_wl.display);
        roundtrip_count++;
    }

    window.handle = (void*)s_wl.surface;
    if (outWindow) {
        *outWindow = (void*)s_wl.surface;
    }

    LOG_INFO("Native Wayland window created successfully (%d x %d)", width, height);
    return true;
}

bool wayland_process_events(void) {
    if (!s_wl.display || window.shouldClose) {
        return false;
    }

    while (wl_display_prepare_read(s_wl.display) != 0) {
        wl_display_dispatch_pending(s_wl.display);
    }
    wl_display_flush(s_wl.display);
    wl_display_read_events(s_wl.display);
    wl_display_dispatch_pending(s_wl.display);

    return !window.shouldClose;
}

void wayland_destroy_window(void* win) {
    (void)win;
    if (s_wl.cursor_surface) {
        wl_surface_destroy(s_wl.cursor_surface);
        s_wl.cursor_surface = NULL;
    }
    if (s_wl.cursor_theme) {
        wl_cursor_theme_destroy(s_wl.cursor_theme);
        s_wl.cursor_theme = NULL;
    }
    if (s_wl.titlebar_buffer) {
        wl_buffer_destroy(s_wl.titlebar_buffer);
        s_wl.titlebar_buffer = NULL;
    }
    if (s_wl.titlebar_pool) {
        wl_shm_pool_destroy(s_wl.titlebar_pool);
        s_wl.titlebar_pool = NULL;
    }
    if (s_wl.titlebar_pixels && s_wl.titlebar_shm_size > 0) {
        munmap(s_wl.titlebar_pixels, s_wl.titlebar_shm_size);
        s_wl.titlebar_pixels = NULL;
    }
    if (s_wl.titlebar_shm_fd >= 0) {
        close(s_wl.titlebar_shm_fd);
        s_wl.titlebar_shm_fd = -1;
    }
    if (s_wl.titlebar_subsurface) {
        wl_subsurface_destroy(s_wl.titlebar_subsurface);
        s_wl.titlebar_subsurface = NULL;
    }
    if (s_wl.titlebar_surface) {
        wl_surface_destroy(s_wl.titlebar_surface);
        s_wl.titlebar_surface = NULL;
    }
    if (s_wl.subcompositor) {
        wl_subcompositor_destroy(s_wl.subcompositor);
        s_wl.subcompositor = NULL;
    }
    if (s_wl.shm) {
        wl_proxy_destroy((struct wl_proxy *)s_wl.shm);
        s_wl.shm = NULL;
    }
    if (s_wl.toplevel_decoration) {
        wl_proxy_destroy((struct wl_proxy *)s_wl.toplevel_decoration);
        s_wl.toplevel_decoration = NULL;
    }
    if (s_wl.decoration_manager) {
        wl_proxy_destroy((struct wl_proxy *)s_wl.decoration_manager);
        s_wl.decoration_manager = NULL;
    }
    if (s_wl.pointer) {
        wl_pointer_destroy(s_wl.pointer);
        s_wl.pointer = NULL;
    }
    if (s_wl.keyboard) {
        wl_keyboard_destroy(s_wl.keyboard);
        s_wl.keyboard = NULL;
    }
    if (s_wl.surface) {
        wl_surface_destroy(s_wl.surface);
        s_wl.surface = NULL;
    }
    if (s_wl.display) {
        wl_display_disconnect(s_wl.display);
        s_wl.display = NULL;
    }
    safe_memset(&s_wl, sizeof(s_wl), 0, sizeof(s_wl));
}

static uint32_t evdev_from_keyname(enum KeyNames key) {
    switch (key) {
        case KEY_A: return EVDEV_KEY_A;
        case KEY_B: return EVDEV_KEY_B;
        case KEY_C: return EVDEV_KEY_C;
        case KEY_D: return EVDEV_KEY_D;
        case KEY_E: return EVDEV_KEY_E;
        case KEY_F: return EVDEV_KEY_F;
        case KEY_G: return EVDEV_KEY_G;
        case KEY_H: return EVDEV_KEY_H;
        case KEY_I: return EVDEV_KEY_I;
        case KEY_J: return EVDEV_KEY_J;
        case KEY_K: return EVDEV_KEY_K;
        case KEY_L: return EVDEV_KEY_L;
        case KEY_M: return EVDEV_KEY_M;
        case KEY_N: return EVDEV_KEY_N;
        case KEY_O: return EVDEV_KEY_O;
        case KEY_P: return EVDEV_KEY_P;
        case KEY_Q: return EVDEV_KEY_Q;
        case KEY_R: return EVDEV_KEY_R;
        case KEY_S: return EVDEV_KEY_S;
        case KEY_T: return EVDEV_KEY_T;
        case KEY_U: return EVDEV_KEY_U;
        case KEY_V: return EVDEV_KEY_V;
        case KEY_W: return EVDEV_KEY_W;
        case KEY_X: return EVDEV_KEY_X;
        case KEY_Y: return EVDEV_KEY_Y;
        case KEY_Z: return EVDEV_KEY_Z;

        case KEY_0: return EVDEV_KEY_0;
        case KEY_1: return EVDEV_KEY_1;
        case KEY_2: return EVDEV_KEY_2;
        case KEY_3: return EVDEV_KEY_3;
        case KEY_4: return EVDEV_KEY_4;
        case KEY_5: return EVDEV_KEY_5;
        case KEY_6: return EVDEV_KEY_6;
        case KEY_7: return EVDEV_KEY_7;
        case KEY_8: return EVDEV_KEY_8;
        case KEY_9: return EVDEV_KEY_9;

        case KEY_ESCAPE:    return EVDEV_KEY_ESC;
        case KEY_ENTER:     return EVDEV_KEY_ENTER;
        case KEY_SPACE:     return EVDEV_KEY_SPACE;
        case KEY_BACKSPACE: return EVDEV_KEY_BACKSPACE;
        case KEY_TAB:       return EVDEV_KEY_TAB;
        case KEY_SHIFT:     return EVDEV_KEY_LEFTSHIFT;
        case KEY_CTRL:      return EVDEV_KEY_LEFTCTRL;
        case KEY_ALT:       return EVDEV_KEY_LEFTALT;

        case KEY_ARROW_UP:    return EVDEV_KEY_UP;
        case KEY_ARROW_DOWN:  return EVDEV_KEY_DOWN;
        case KEY_ARROW_LEFT:  return EVDEV_KEY_LEFT;
        case KEY_ARROW_RIGHT: return EVDEV_KEY_RIGHT;

        default: return 0;
    }
}

enum KeyState wayland_get_key_state(enum KeyNames key) {
    uint32_t evdevCode = evdev_from_keyname(key);
    if (evdevCode > 0 && evdevCode < 256) {
        if (s_wl.keyStates[evdevCode]) return KEY_PRESSED;
        // Check right modifiers
        if (key == KEY_SHIFT && s_wl.keyStates[EVDEV_KEY_RIGHTSHIFT]) return KEY_PRESSED;
        if (key == KEY_CTRL && s_wl.keyStates[EVDEV_KEY_RIGHTCTRL]) return KEY_PRESSED;
        if (key == KEY_ALT && s_wl.keyStates[EVDEV_KEY_RIGHTALT]) return KEY_PRESSED;
        return KEY_RELEASED;
    }
    return STATE_UNKNOWN;
}

void wayland_get_mouse_position(double* x, double* y) {
    if (x) *x = g_linuxMouseX;
    if (y) *y = g_linuxMouseY;
}

enum KeyState wayland_get_mouse_button_state(int button) {
    uint32_t btnBit = 0;
    if (button == MOUSE_BUTTON_LEFT) btnBit = 1;
    else if (button == MOUSE_BUTTON_RIGHT) btnBit = 2;
    else if (button == MOUSE_BUTTON_MIDDLE) btnBit = 4;
    return (s_wl.mouseButtonMask & btnBit) ? KEY_PRESSED : KEY_RELEASED;
}

VkResult wayland_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface) {
    if (!s_wl.display || !s_wl.surface) {
        LOG_FATAL("Failed to create Vulkan Wayland surface: invalid display or surface");
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkWaylandSurfaceCreateInfoKHR createInfo;
    safe_memset(&createInfo, sizeof(createInfo), 0, sizeof(createInfo));
    createInfo.sType   = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
    createInfo.display = s_wl.display;
    createInfo.surface = s_wl.surface;

    return vkCreateWaylandSurfaceKHR(instance, &createInfo, NULL, surface);
}

#endif // defined(__linux__)
