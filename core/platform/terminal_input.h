#ifndef TERMINAL_INPUT_H
#define TERMINAL_INPUT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TerminalKeyEvent {
    int  key;               // ASCII key code (e.g. '0'..'9', 'c', 27 for ESC)
    bool pressed;           // true = key down, false = key up (release)
    bool isRepeat;          // true = OS auto-repeat while key is held
    bool hasReleaseSupport; // true = terminal delivers real key-up events
} TerminalKeyEvent;

// Enables raw non-blocking stdin + Kitty key-release protocol + Ctrl+C + atexit cleanup
void terminal_input_create(void);

// Restores original terminal mode (idempotent, safe to call multiple times)
void terminal_input_destroy(void);

// Reads next key press/release event; returns false if no event is pending
bool terminal_input_read_event(TerminalKeyEvent* outEvent);

// Convenience: returns pressed ASCII key (0..255) on key-down, or -1 if none pending
int  terminal_input_read_key(void);

// Returns true if SIGINT (Ctrl+C) was received
bool terminal_input_should_quit(void);

// Cross-platform millisecond sleep for terminal loops
void terminal_sleep_ms(int ms);

#ifdef __cplusplus
}
#endif

#endif // TERMINAL_INPUT_H
