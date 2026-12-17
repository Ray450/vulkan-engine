#ifndef SYS_LINUX_H
#define SYS_LINUX_H

#include "../sys.h"
#include "../../memory/safe_memory.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern double g_linuxMouseX;
extern double g_linuxMouseY;
extern double g_linuxScrollY;
extern int g_linuxBufferScale;

void linux_char_queue_push(unsigned int ch);

// Native Wayland Platform API
bool wayland_create_window(void** outWindow, int width, int height);
bool wayland_process_events(void);
void wayland_destroy_window(void* win);
enum KeyState wayland_get_key_state(enum KeyNames key);
void wayland_get_mouse_position(double* x, double* y);
enum KeyState wayland_get_mouse_button_state(int button);
VkResult wayland_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface);

// Native X11 Platform API
bool x11_create_window(void** outWindow, int width, int height);
bool x11_process_events(void);
void x11_destroy_window(void* win);
enum KeyState x11_get_key_state(enum KeyNames key);
void x11_get_mouse_position(double* x, double* y);
enum KeyState x11_get_mouse_button_state(int button);
VkResult x11_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface);

#ifdef __cplusplus
}
#endif

#endif // SYS_LINUX_H
