#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_win32.h>
#endif

#include "../sys.h"
#include "../../memory/safe_memory.h"
#include <string.h>
#include <stdio.h>

WindowContext window = {0};
clock_t lastTime = 0;
int frameCount = 0;
float fps = 0.0f;

#define MAX_CHARS 256
static unsigned int s_charQueue[MAX_CHARS];
static int s_charCount = 0;
static int s_charReadIndex = 0;

static double s_scrollY = 0.0;
static double s_mouseX = 0.0;
static double s_mouseY = 0.0;

#if defined(_WIN32)
static const wchar_t* WINDOW_CLASS_NAME = L"VulkanWindowClass";

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CLOSE:
            window.shouldClose = true;
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                int width = (int)LOWORD(lParam);
                int height = (int)HIWORD(lParam);
                window.width = width;
                window.height = height;
                window.framebufferResized = true;
            }
            return 0;

        case WM_CHAR:
            if (s_charCount < MAX_CHARS) {
                s_charQueue[s_charCount++] = (unsigned int)wParam;
            }
            return 0;

        case WM_MOUSEMOVE:
            s_mouseX = (double)GET_X_LPARAM(lParam);
            s_mouseY = (double)GET_Y_LPARAM(lParam);
            return 0;

        case WM_MOUSEWHEEL:
            s_scrollY += (double)GET_WHEEL_DELTA_WPARAM(wParam) / (double)WHEEL_DELTA;
            return 0;

        default:
            return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }
}
#endif

void sys_clear_scroll(void) {
    s_scrollY = 0.0;
}

double sys_get_mouse_scroll(void) {
    return s_scrollY;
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

void sys_create_window(void** outWindow, int width, int height) {
#if defined(_WIN32)
    HINSTANCE hInstance = GetModuleHandleW(NULL);

    WNDCLASSEXW wc;
    safe_memset(&wc, sizeof(wc), 0, sizeof(wc));
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = WINDOW_CLASS_NAME;
    RegisterClassExW(&wc);

    RECT rect = {0, 0, (LONG)width, (LONG)height};
    AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0);

    HWND hwnd = CreateWindowExW(
        0, WINDOW_CLASS_NAME, L"Vulkan",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) {
        LOG_FATAL("Failed to create Win32 window");
        return;
    }

    window.handle = hwnd;
    window.width = width;
    window.height = height;
    window.framebufferResized = false;
    window.shouldClose = false;

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    window.perfFrequency = (int64_t)freq.QuadPart;

    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    window.startTime = (int64_t)now.QuadPart;
    window.lastTime = (int64_t)now.QuadPart;

    if (outWindow) {
        *outWindow = hwnd;
    }

    LOG_INFO("Win32 window created successfully (%d x %d)", width, height);
#endif
}

bool sys_process_events(void) {
#if defined(_WIN32)
    if (window.shouldClose) {
        return false;
    }

    sys_clear_char_queue();
    sys_clear_scroll();

    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            window.shouldClose = true;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return !window.shouldClose;
#else
    return false;
#endif
}

void sys_wait_events(void) {
#if defined(_WIN32)
    WaitMessage();
#endif
}

void sys_start_time(void) {
#if defined(_WIN32)
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    window.startTime = (int64_t)now.QuadPart;
#else
    window.startTime = clock();
#endif
}

void sys_control_frameRate(void) {
#if defined(_WIN32)
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (window.perfFrequency > 0) {
        double elapsedMs = ((double)(now.QuadPart - window.startTime) * 1000.0) / (double)window.perfFrequency;
        int sleepMs = TARGET_FRAME_TIME_MS - (int)elapsedMs;
        if (sleepMs > 0) {
            Sleep((DWORD)sleepMs);
        }
    }
#endif
}

float sys_platform_get_elapsed_time(void) {
#if defined(_WIN32)
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (window.perfFrequency > 0) {
        return (float)((double)(now.QuadPart - window.startTime) / (double)window.perfFrequency);
    }
    return 0.0f;
#else
    clock_t currentTime = clock();
    return (float)(currentTime - window.startTime) / CLOCKS_PER_SEC;
#endif
}

void sys_destroy_window(void* win) {
#if defined(_WIN32)
    HWND hwnd = win ? (HWND)win : (HWND)window.handle;
    if (hwnd) {
        DestroyWindow(hwnd);
        window.handle = NULL;
    }
    UnregisterClassW(WINDOW_CLASS_NAME, GetModuleHandleW(NULL));
#endif
}

enum KeyState sys_get_key_state(enum KeyNames key) {
#if defined(_WIN32)
    int vk = 0;
    switch (key) {
        case KEY_A: vk = 'A'; break;
        case KEY_B: vk = 'B'; break;
        case KEY_C: vk = 'C'; break;
        case KEY_D: vk = 'D'; break;
        case KEY_E: vk = 'E'; break;
        case KEY_F: vk = 'F'; break;
        case KEY_G: vk = 'G'; break;
        case KEY_H: vk = 'H'; break;
        case KEY_I: vk = 'I'; break;
        case KEY_J: vk = 'J'; break;
        case KEY_K: vk = 'K'; break;
        case KEY_L: vk = 'L'; break;
        case KEY_M: vk = 'M'; break;
        case KEY_N: vk = 'N'; break;
        case KEY_O: vk = 'O'; break;
        case KEY_P: vk = 'P'; break;
        case KEY_Q: vk = 'Q'; break;
        case KEY_R: vk = 'R'; break;
        case KEY_S: vk = 'S'; break;
        case KEY_T: vk = 'T'; break;
        case KEY_U: vk = 'U'; break;
        case KEY_V: vk = 'V'; break;
        case KEY_W: vk = 'W'; break;
        case KEY_X: vk = 'X'; break;
        case KEY_Y: vk = 'Y'; break;
        case KEY_Z: vk = 'Z'; break;

        case KEY_0: vk = '0'; break;
        case KEY_1: vk = '1'; break;
        case KEY_2: vk = '2'; break;
        case KEY_3: vk = '3'; break;
        case KEY_4: vk = '4'; break;
        case KEY_5: vk = '5'; break;
        case KEY_6: vk = '6'; break;
        case KEY_7: vk = '7'; break;
        case KEY_8: vk = '8'; break;
        case KEY_9: vk = '9'; break;

        case KEY_ESCAPE:    vk = VK_ESCAPE; break;
        case KEY_ENTER:     vk = VK_RETURN; break;
        case KEY_SPACE:     vk = VK_SPACE; break;
        case KEY_BACKSPACE: vk = VK_BACK; break;
        case KEY_TAB:       vk = VK_TAB; break;
        case KEY_SHIFT:     vk = VK_SHIFT; break;
        case KEY_CTRL:      vk = VK_CONTROL; break;
        case KEY_ALT:       vk = VK_MENU; break;

        case KEY_ARROW_UP:    vk = VK_UP; break;
        case KEY_ARROW_DOWN:  vk = VK_DOWN; break;
        case KEY_ARROW_LEFT:  vk = VK_LEFT; break;
        case KEY_ARROW_RIGHT: vk = VK_RIGHT; break;

        default: return STATE_UNKNOWN;
    }

    return (GetAsyncKeyState(vk) & 0x8000) ? KEY_PRESSED : KEY_RELEASED;
#else
    return STATE_UNKNOWN;
#endif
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
#if defined(_WIN32)
    if (window.handle) {
        POINT pt;
        if (GetCursorPos(&pt)) {
            ScreenToClient((HWND)window.handle, &pt);
            if (x) *x = (double)pt.x;
            if (y) *y = (double)pt.y;
            return;
        }
    }
#endif
    if (x) *x = s_mouseX;
    if (y) *y = s_mouseY;
}

enum KeyState sys_get_mouse_button_state(int button) {
#if defined(_WIN32)
    int vk = VK_LBUTTON;
    if (button == MOUSE_BUTTON_RIGHT) vk = VK_RBUTTON;
    else if (button == MOUSE_BUTTON_MIDDLE) vk = VK_MBUTTON;
    return (GetAsyncKeyState(vk) & 0x8000) ? KEY_PRESSED : KEY_RELEASED;
#else
    return KEY_RELEASED;
#endif
}

void sys_get_framebuffer_size(void* win, int* width, int* height) {
#if defined(_WIN32)
    HWND target = win ? (HWND)win : (HWND)window.handle;
    if (target) {
        RECT rect;
        if (GetClientRect(target, &rect)) {
            if (width) *width = (int)(rect.right - rect.left);
            if (height) *height = (int)(rect.bottom - rect.top);
            return;
        }
    }
#endif
    if (width) *width = window.width;
    if (height) *height = window.height;
}

static const char* s_requiredExtensions[] = {
    VK_KHR_SURFACE_EXTENSION_NAME,
#if defined(_WIN32)
    VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
#endif
};

const char** sys_get_required_instance_extensions(uint32_t* count) {
    if (count) {
        *count = (uint32_t)(sizeof(s_requiredExtensions) / sizeof(s_requiredExtensions[0]));
    }
    return s_requiredExtensions;
}

VkResult sys_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface) {
#if defined(_WIN32)
    HWND target = win ? (HWND)win : (HWND)window.handle;
    VkWin32SurfaceCreateInfoKHR createInfo;
    safe_memset(&createInfo, sizeof(createInfo), 0, sizeof(createInfo));
    createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    createInfo.hinstance = GetModuleHandleW(NULL);
    createInfo.hwnd = target;
    return vkCreateWin32SurfaceKHR(instance, &createInfo, NULL, surface);
#else
    return VK_ERROR_INITIALIZATION_FAILED;
#endif
}

void sys_print_info(void) {
    LOG_INFO("=== System Info ===");
#if defined(_WIN32)
    LOG_INFO("  OS Platform   : Windows (Native Win32)");
#elif defined(__linux__)
    LOG_INFO("  OS Platform   : Linux");
#elif defined(__APPLE__)
    LOG_INFO("  OS Platform   : macOS");
#else
    LOG_INFO("  OS Platform   : Unknown");
#endif

#if defined(__x86_64__) || defined(_M_X64)
    LOG_INFO("  Architecture  : x86_64");
#elif defined(__aarch64__) || defined(_M_ARM64)
    LOG_INFO("  Architecture  : ARM64");
#else
    LOG_INFO("  Architecture  : Unknown");
#endif

    if (window.handle) {
        int w = 0, h = 0;
        sys_get_framebuffer_size(window.handle, &w, &h);
        LOG_INFO("  Window Size   : %d x %d", w, h);
        LOG_INFO("  Window Handle : %p", (void*)window.handle);
    } else {
        LOG_INFO("  Window Status : Headless / None");
    }
}
