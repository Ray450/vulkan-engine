#ifndef SYS_H
#define SYS_H

#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <stdlib.h>
#include "logger.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TARGET_FPS 60
#define TARGET_FRAME_TIME_MS (1000 / TARGET_FPS)
#define WIDTH 800
#define HEIGHT 600

typedef struct {
    void* handle;
    bool shouldClose;
    int64_t perfFrequency;
    int64_t startTime;
    int width;
    int height;
    bool framebufferResized;
    clock_t lastTime;
    int frameCount;
    float fps;
} WindowContext;

extern WindowContext window;
extern clock_t lastTime;
extern int frameCount;
extern float fps;

void sys_create_window(void** window, int width, int height);
bool sys_process_events(void);
void sys_wait_events(void);
void sys_start_time(void);
void sys_control_frameRate(void);
float sys_platform_get_elapsed_time(void);
void sys_destroy_window(void* window);
void sys_print_info(void);
void sys_get_framebuffer_size(void* window, int* width, int* height);
const char** sys_get_required_instance_extensions(uint32_t* count);
VkResult sys_create_surface(VkInstance instance, void* window, VkSurfaceKHR* surface);

// Character input queue for UI text fields
void sys_clear_char_queue(void);
unsigned int sys_get_next_char(void);

enum KeyState {
    KEY_RELEASED = 0,
    KEY_PRESSED = 1,
    STATE_UNKNOWN = -1
};

enum MouseButton {
    MOUSE_BUTTON_LEFT = 0,
    MOUSE_BUTTON_RIGHT = 1,
    MOUSE_BUTTON_MIDDLE = 2
};

enum KeyNames {
    KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
    KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
    KEY_ESCAPE, KEY_ENTER, KEY_SPACE, KEY_BACKSPACE, KEY_TAB, KEY_SHIFT, KEY_CTRL, KEY_ALT,
    KEY_ARROW_UP, KEY_ARROW_DOWN, KEY_ARROW_LEFT, KEY_ARROW_RIGHT, KEY_UNKNOWN
};

enum KeyNames sys_get_key(void);
enum KeyState sys_get_key_state(enum KeyNames key);

void sys_get_mouse_position(double* x, double* y);
enum KeyState sys_get_mouse_button_state(int button);

void sys_clear_scroll(void);
double sys_get_mouse_scroll(void);

#ifdef __cplusplus
}
#endif

#endif // SYS_H
