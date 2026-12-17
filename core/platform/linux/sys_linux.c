#if defined(__linux__)
#include "sys_linux.h"
#include "../../memory/safe_memory.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

double g_linuxMouseX = 0.0;
double g_linuxMouseY = 0.0;
double g_linuxScrollY = 0.0;
int g_linuxBufferScale = 1;

WindowContext window = {0};
clock_t lastTime = 0;
int frameCount = 0;
float fps = 0.0f;

#define MAX_CHARS 256
static unsigned int s_charQueue[MAX_CHARS];
static int s_charCount = 0;
static int s_charReadIndex = 0;

void linux_char_queue_push(unsigned int ch) {
    if (s_charCount < MAX_CHARS) {
        s_charQueue[s_charCount++] = ch;
    }
}

void sys_clear_scroll(void) {
    g_linuxScrollY = 0.0;
}

double sys_get_mouse_scroll(void) {
    return g_linuxScrollY;
}

void sys_clear_char_queue(void) {
    s_charCount = 0;
    s_charReadIndex = 0;
}

unsigned int sys_get_next_char(void) {
    if (s_charReadIndex < s_charCount) {
        return s_charQueue[s_charReadIndex++];
    }
    return 0;
}

void sys_start_time(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        window.startTime = (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
        window.perfFrequency = 1000000000LL;
    } else {
        window.startTime = (int64_t)clock();
        window.perfFrequency = (int64_t)CLOCKS_PER_SEC;
    }
}

void sys_control_frameRate(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == 0 && window.perfFrequency > 0) {
        int64_t currentNs = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
        double elapsedMs = (double)(currentNs - window.startTime) / 1000000.0;
        int sleepMs = TARGET_FRAME_TIME_MS - (int)elapsedMs;
        if (sleepMs > 0) {
            struct timespec req;
            req.tv_sec = sleepMs / 1000;
            req.tv_nsec = (long)((sleepMs % 1000) * 1000000LL);
            nanosleep(&req, NULL);
        }
    }
}

float sys_platform_get_elapsed_time(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == 0 && window.perfFrequency > 0) {
        int64_t currentNs = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
        return (float)((double)(currentNs - window.startTime) / 1000000000.0);
    }
    clock_t currentTime = clock();
    return (float)(currentTime - window.startTime) / CLOCKS_PER_SEC;
}

typedef enum {
    LINUX_BACKEND_NONE = 0,
    LINUX_BACKEND_WAYLAND,
    LINUX_BACKEND_X11
} LinuxBackendType;

static LinuxBackendType s_activeBackend = LINUX_BACKEND_NONE;

void sys_create_window(void** outWindow, int width, int height) {
    safe_memset(&window, sizeof(window), 0, sizeof(window));
    window.width = width;
    window.height = height;
    window.framebufferResized = false;
    window.shouldClose = false;
    g_linuxBufferScale = 1;
    s_activeBackend = LINUX_BACKEND_NONE;

    // Search for Wayland first
    LOG_INFO("Checking for Wayland display server...");
    if (wayland_create_window(outWindow, width, height)) {
        s_activeBackend = LINUX_BACKEND_WAYLAND;
        sys_start_time();
        return;
    }

    // Fall back to X11 only if Wayland is not found
    LOG_WARN("Wayland display server unavailable. Falling back to X11...");
    if (x11_create_window(outWindow, width, height)) {
        s_activeBackend = LINUX_BACKEND_X11;
        sys_start_time();
        return;
    }

    LOG_FATAL("Failed to create Linux window (neither Wayland nor X11 is available).");
    if (outWindow) *outWindow = NULL;
}

bool sys_process_events(void) {
    if (window.shouldClose) return false;

    sys_clear_char_queue();
    sys_clear_scroll();

    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        return wayland_process_events();
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        return x11_process_events();
    }
    return false;
}

void sys_wait_events(void) {
    // Event waiting dispatched
}

void sys_destroy_window(void* win) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        wayland_destroy_window(win);
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        x11_destroy_window(win);
    }
    s_activeBackend = LINUX_BACKEND_NONE;
    window.handle = NULL;
}

enum KeyState sys_get_key_state(enum KeyNames key) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        return wayland_get_key_state(key);
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        return x11_get_key_state(key);
    }
    return STATE_UNKNOWN;
}

enum KeyNames sys_get_key(void) {
    for (int k = (int)KEY_A; k <= (int)KEY_ARROW_RIGHT; k++) {
        if (sys_get_key_state((enum KeyNames)k) == KEY_PRESSED) {
            return (enum KeyNames)k;
        }
    }
    return KEY_UNKNOWN;
}

void sys_get_mouse_position(double* x, double* y) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        wayland_get_mouse_position(x, y);
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        x11_get_mouse_position(x, y);
    }
}

enum KeyState sys_get_mouse_button_state(int button) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        return wayland_get_mouse_button_state(button);
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        return x11_get_mouse_button_state(button);
    }
    return STATE_UNKNOWN;
}

void sys_get_framebuffer_size(void* win, int* width, int* height) {
    (void)win;
    int scale = (g_linuxBufferScale > 0) ? g_linuxBufferScale : 1;
    if (width) *width = window.width * scale;
    if (height) *height = window.height * scale;
}

const char** sys_get_required_instance_extensions(uint32_t* count) {
    static const char* extensions[2];
    extensions[0] = VK_KHR_SURFACE_EXTENSION_NAME;
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        extensions[1] = "VK_KHR_wayland_surface";
    } else {
        extensions[1] = "VK_KHR_xlib_surface";
    }
    if (count) *count = 2;
    return extensions;
}

VkResult sys_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        return wayland_create_surface(instance, win, surface);
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        return x11_create_surface(instance, win, surface);
    }
    LOG_FATAL("Cannot create Vulkan surface: no active platform backend.");
    return VK_ERROR_INITIALIZATION_FAILED;
}

void sys_print_info(void) {
    if (s_activeBackend == LINUX_BACKEND_WAYLAND) {
        LOG_INFO("Platform: Linux (Native Wayland)");
    } else if (s_activeBackend == LINUX_BACKEND_X11) {
        LOG_INFO("Platform: Linux (X11 / Xlib)");
    } else {
        LOG_INFO("Platform: Linux (None)");
    }
}

#endif // defined(__linux__)
