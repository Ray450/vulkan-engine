#include "terminal_input.h"

#include <signal.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

static volatile sig_atomic_t s_quitRequested = 0;
static bool s_terminalActive = false;
static bool s_atexitRegistered = false;

#ifdef _WIN32
static HANDLE s_hStdin = INVALID_HANDLE_VALUE;
static DWORD  s_origConsoleMode = 0;
#else
static struct termios s_origTermios;
static int  s_origFlags = 0;
static bool s_kittyEnabled = false;
#endif

static void terminal_sigint_handler(int sig) {
    (void)sig;
    s_quitRequested = 1;
}

void terminal_input_create(void) {
    s_quitRequested = 0;
    signal(SIGINT, terminal_sigint_handler);

    if (s_terminalActive) return;

#ifdef _WIN32
    s_hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (s_hStdin != INVALID_HANDLE_VALUE) {
        GetConsoleMode(s_hStdin, &s_origConsoleMode);
        DWORD rawMode = s_origConsoleMode & ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
        SetConsoleMode(s_hStdin, rawMode);
    }
#else
    if (tcgetattr(STDIN_FILENO, &s_origTermios) == 0) {
        struct termios raw = s_origTermios;
        raw.c_lflag &= ~(unsigned int)(ICANON | ECHO);
        raw.c_cc[VMIN]  = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
    s_origFlags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (s_origFlags >= 0) {
        fcntl(STDIN_FILENO, F_SETFL, s_origFlags | O_NONBLOCK);
    }
    // Request Kitty keyboard protocol (flags=3: disambiguate + report press/repeat/release)
    // Terminals that don't support it silently ignore this sequence.
    if (isatty(STDOUT_FILENO)) {
        const char* seq = "\033[>3u";
        ssize_t ignored = write(STDOUT_FILENO, seq, 5);
        (void)ignored;
        s_kittyEnabled = true;
    }
#endif

    s_terminalActive = true;
    if (!s_atexitRegistered) {
        atexit(terminal_input_destroy);
        s_atexitRegistered = true;
    }
}

void terminal_input_destroy(void) {
    if (!s_terminalActive) return;
#ifdef _WIN32
    if (s_hStdin != INVALID_HANDLE_VALUE) {
        SetConsoleMode(s_hStdin, s_origConsoleMode);
    }
#else
    if (s_kittyEnabled && isatty(STDOUT_FILENO)) {
        const char* seq = "\033[<u";
        ssize_t ignored = write(STDOUT_FILENO, seq, 4);
        (void)ignored;
        s_kittyEnabled = false;
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &s_origTermios);
    if (s_origFlags >= 0) {
        fcntl(STDIN_FILENO, F_SETFL, s_origFlags);
    }
#endif
    s_terminalActive = false;
}

#ifndef _WIN32
// Parses Kitty CSI u sequence: ESC [ <codepoint> [; <mods> [: <event_type>]] u
// event_type: 1 = press (default), 2 = repeat, 3 = release
static bool parse_kitty_csi_u(const char* buf, int len, TerminalKeyEvent* outEv) {
    if (len < 2 || buf[len - 1] != 'u') return false;

    int codepoint = 0;
    int eventType = 1;
    int i = 0;

    while (i < len - 1 && buf[i] >= '0' && buf[i] <= '9') {
        codepoint = codepoint * 10 + (buf[i] - '0');
        i++;
    }
    if (codepoint <= 0) return false;

    // Skip optional shifted/base key sub-params (e.g. "97:65")
    while (i < len - 1 && buf[i] != ';') i++;

    if (i < len - 1 && buf[i] == ';') {
        i++;
        // Skip modifier number until ':' or 'u'
        while (i < len - 1 && buf[i] >= '0' && buf[i] <= '9') i++;
        if (i < len - 1 && buf[i] == ':') {
            i++;
            eventType = 0;
            while (i < len - 1 && buf[i] >= '0' && buf[i] <= '9') {
                eventType = eventType * 10 + (buf[i] - '0');
                i++;
            }
            if (eventType == 0) eventType = 1;
        }
    }

    outEv->key               = codepoint;
    outEv->pressed           = (eventType != 3);
    outEv->isRepeat          = (eventType == 2);
    outEv->hasReleaseSupport = true;
    return true;
}
#endif

bool terminal_input_read_event(TerminalKeyEvent* outEvent) {
    if (!outEvent) return false;
    memset(outEvent, 0, sizeof(*outEvent));

#ifdef _WIN32
    if (s_hStdin == INVALID_HANDLE_VALUE) return false;
    DWORD count = 0;
    while (GetNumberOfConsoleInputEvents(s_hStdin, &count) && count > 0) {
        INPUT_RECORD rec;
        DWORD readCount = 0;
        if (!ReadConsoleInput(s_hStdin, &rec, 1, &readCount) || readCount == 0) {
            return false;
        }
        if (rec.EventType == KEY_EVENT) {
            char ch = rec.Event.KeyEvent.uChar.AsciiChar;
            if (ch == 0 && rec.Event.KeyEvent.wVirtualKeyCode == VK_ESCAPE) {
                ch = 27;
            }
            if (ch != 0) {
                outEvent->key               = (unsigned char)ch;
                outEvent->pressed           = (rec.Event.KeyEvent.bKeyDown != FALSE);
                outEvent->isRepeat          = false;
                outEvent->hasReleaseSupport = true;
                return true;
            }
        }
    }
    return false;
#else
    unsigned char ch = 0;
    ssize_t n = read(STDIN_FILENO, &ch, 1);
    if (n != 1) return false;

    if (ch == 27) { // ESC or start of CSI sequence
        unsigned char next = 0;
        if (read(STDIN_FILENO, &next, 1) != 1) {
            // Standalone ESC key
            outEvent->key               = 27;
            outEvent->pressed           = true;
            outEvent->isRepeat          = false;
            outEvent->hasReleaseSupport = false;
            return true;
        }
        if (next == '[') {
            char seq[32];
            int  seqLen = 0;
            while (seqLen < (int)sizeof(seq) - 1) {
                unsigned char c = 0;
                if (read(STDIN_FILENO, &c, 1) != 1) break;
                seq[seqLen++] = (char)c;
                if (c >= 0x40 && c <= 0x7E) break; // CSI final byte
            }
            seq[seqLen] = '\0';
            if (parse_kitty_csi_u(seq, seqLen, outEvent)) {
                return true;
            }
            return false; // Ignore other escape sequences (e.g. arrow keys)
        }
        return false;
    }

    // Plain ASCII byte (terminal does not have Kitty protocol active)
    outEvent->key               = (int)ch;
    outEvent->pressed           = true;
    outEvent->isRepeat          = false;
    outEvent->hasReleaseSupport = false;
    return true;
#endif
}

int terminal_input_read_key(void) {
    TerminalKeyEvent ev;
    while (terminal_input_read_event(&ev)) {
        if (ev.pressed && !ev.isRepeat) {
            return ev.key;
        }
    }
    return -1;
}

bool terminal_input_should_quit(void) {
    return s_quitRequested != 0;
}

void terminal_sleep_ms(int ms) {
    if (ms <= 0) return;
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}
