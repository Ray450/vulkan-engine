#if defined(__linux__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#define VK_USE_PLATFORM_XLIB_KHR
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_xlib.h>

#include "sys_linux.h"
#include "../../memory/safe_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Display* display;
    Window window;
    Atom wmDeleteWindow;
    int screen;
    bool keyStates[KEY_UNKNOWN + 1];
    uint32_t mouseButtonMask;
} X11Context;

static X11Context s_x11 = {0};

static enum KeyNames x11_keysym_to_keyname(KeySym sym) {
    if (sym >= XK_a && sym <= XK_z) {
        return (enum KeyNames)(KEY_A + (sym - XK_a));
    }
    if (sym >= XK_A && sym <= XK_Z) {
        return (enum KeyNames)(KEY_A + (sym - XK_A));
    }
    if (sym >= XK_0 && sym <= XK_9) {
        return (enum KeyNames)(KEY_0 + (sym - XK_0));
    }

    switch (sym) {
        case XK_Escape:      return KEY_ESCAPE;
        case XK_Return:      return KEY_ENTER;
        case XK_space:       return KEY_SPACE;
        case XK_BackSpace:   return KEY_BACKSPACE;
        case XK_Tab:         return KEY_TAB;
        case XK_Shift_L:
        case XK_Shift_R:     return KEY_SHIFT;
        case XK_Control_L:
        case XK_Control_R:   return KEY_CTRL;
        case XK_Alt_L:
        case XK_Alt_R:       return KEY_ALT;
        case XK_Up:          return KEY_ARROW_UP;
        case XK_Down:        return KEY_ARROW_DOWN;
        case XK_Left:        return KEY_ARROW_LEFT;
        case XK_Right:       return KEY_ARROW_RIGHT;
        default:             return KEY_UNKNOWN;
    }
}

bool x11_create_window(void** outWindow, int width, int height) {
    safe_memset(&s_x11, sizeof(s_x11), 0, sizeof(s_x11));

    s_x11.display = XOpenDisplay(NULL);
    if (!s_x11.display) {
        LOG_WARN("Could not connect to X11 display server.");
        return false;
    }

    s_x11.screen = DefaultScreen(s_x11.display);
    Window root = RootWindow(s_x11.display, s_x11.screen);

    XSetWindowAttributes swa;
    safe_memset(&swa, sizeof(swa), 0, sizeof(swa));
    swa.event_mask = StructureNotifyMask | KeyPressMask | KeyReleaseMask |
                     PointerMotionMask | ButtonPressMask | ButtonReleaseMask |
                     FocusChangeMask;

    s_x11.window = XCreateWindow(
        s_x11.display, root,
        0, 0, (unsigned int)width, (unsigned int)height, 0,
        CopyFromParent, InputOutput,
        CopyFromParent,
        CWEventMask, &swa
    );

    if (!s_x11.window) {
        LOG_FATAL("Failed to create X11 window.");
        XCloseDisplay(s_x11.display);
        s_x11.display = NULL;
        return false;
    }

    XStoreName(s_x11.display, s_x11.window, "Vulkan Game Engine");

    s_x11.wmDeleteWindow = XInternAtom(s_x11.display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(s_x11.display, s_x11.window, &s_x11.wmDeleteWindow, 1);

    XMapWindow(s_x11.display, s_x11.window);
    XFlush(s_x11.display);

    window.handle = (void*)(uintptr_t)s_x11.window;
    if (outWindow) {
        *outWindow = (void*)(uintptr_t)s_x11.window;
    }

    LOG_INFO("Native X11 window created successfully (%d x %d)", width, height);
    return true;
}

bool x11_process_events(void) {
    if (!s_x11.display || window.shouldClose) {
        return false;
    }

    while (XPending(s_x11.display) > 0) {
        XEvent event;
        XNextEvent(s_x11.display, &event);

        switch (event.type) {
            case ClientMessage: {
                if ((Atom)event.xclient.data.l[0] == s_x11.wmDeleteWindow) {
                    window.shouldClose = true;
                }
                break;
            }

            case ConfigureNotify: {
                int newWidth = event.xconfigure.width;
                int newHeight = event.xconfigure.height;
                if (newWidth != window.width || newHeight != window.height) {
                    window.width = newWidth;
                    window.height = newHeight;
                    window.framebufferResized = true;
                }
                break;
            }

            case KeyPress: {
                char str[32];
                KeySym sym = NoSymbol;
                int len = XLookupString(&event.xkey, str, sizeof(str) - 1, &sym, NULL);
                enum KeyNames key = x11_keysym_to_keyname(sym);
                if (key != KEY_UNKNOWN) {
                    s_x11.keyStates[key] = true;
                }

                if (len > 0) {
                    for (int i = 0; i < len; i++) {
                        linux_char_queue_push((unsigned char)str[i]);
                    }
                }
                break;
            }

            case KeyRelease: {
                if (XEventsQueued(s_x11.display, QueuedAfterReading)) {
                    XEvent nextEvent;
                    XPeekEvent(s_x11.display, &nextEvent);
                    if (nextEvent.type == KeyPress &&
                        nextEvent.xkey.time == event.xkey.time &&
                        nextEvent.xkey.keycode == event.xkey.keycode) {
                        break;
                    }
                }

                KeySym sym = XLookupKeysym(&event.xkey, 0);
                enum KeyNames key = x11_keysym_to_keyname(sym);
                if (key != KEY_UNKNOWN) {
                    s_x11.keyStates[key] = false;
                }
                break;
            }

            case MotionNotify: {
                g_linuxMouseX = (double)event.xmotion.x;
                g_linuxMouseY = (double)event.xmotion.y;
                break;
            }

            case ButtonPress: {
                if (event.xbutton.button == Button1) {
                    s_x11.mouseButtonMask |= 1;
                } else if (event.xbutton.button == Button3) {
                    s_x11.mouseButtonMask |= 2;
                } else if (event.xbutton.button == Button2) {
                    s_x11.mouseButtonMask |= 4;
                } else if (event.xbutton.button == Button4) {
                    g_linuxScrollY += 1.0;
                } else if (event.xbutton.button == Button5) {
                    g_linuxScrollY -= 1.0;
                }
                break;
            }

            case ButtonRelease: {
                if (event.xbutton.button == Button1) {
                    s_x11.mouseButtonMask &= ~1;
                } else if (event.xbutton.button == Button3) {
                    s_x11.mouseButtonMask &= ~2;
                } else if (event.xbutton.button == Button2) {
                    s_x11.mouseButtonMask &= ~4;
                }
                break;
            }

            case DestroyNotify: {
                window.shouldClose = true;
                break;
            }

            default:
                break;
        }
    }

    return !window.shouldClose;
}

void x11_destroy_window(void* win) {
    (void)win;
    if (s_x11.display) {
        if (s_x11.window) {
            XDestroyWindow(s_x11.display, s_x11.window);
            s_x11.window = 0;
        }
        XCloseDisplay(s_x11.display);
        s_x11.display = NULL;
    }
    safe_memset(&s_x11, sizeof(s_x11), 0, sizeof(s_x11));
}

enum KeyState x11_get_key_state(enum KeyNames key) {
    if (key >= 0 && key <= KEY_UNKNOWN) {
        return s_x11.keyStates[key] ? KEY_PRESSED : KEY_RELEASED;
    }
    return STATE_UNKNOWN;
}

void x11_get_mouse_position(double* x, double* y) {
    if (x) *x = g_linuxMouseX;
    if (y) *y = g_linuxMouseY;
}

enum KeyState x11_get_mouse_button_state(int button) {
    uint32_t btnBit = 0;
    if (button == MOUSE_BUTTON_LEFT) btnBit = 1;
    else if (button == MOUSE_BUTTON_RIGHT) btnBit = 2;
    else if (button == MOUSE_BUTTON_MIDDLE) btnBit = 4;
    return (s_x11.mouseButtonMask & btnBit) ? KEY_PRESSED : KEY_RELEASED;
}

VkResult x11_create_surface(VkInstance instance, void* win, VkSurfaceKHR* surface) {
    (void)win;
    if (!s_x11.display || !s_x11.window) {
        LOG_FATAL("Failed to create Vulkan X11 surface: invalid display or window");
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkXlibSurfaceCreateInfoKHR createInfo;
    safe_memset(&createInfo, sizeof(createInfo), 0, sizeof(createInfo));
    createInfo.sType  = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    createInfo.dpy    = s_x11.display;
    createInfo.window = s_x11.window;

    return vkCreateXlibSurfaceKHR(instance, &createInfo, NULL, surface);
}

#endif // defined(__linux__)
