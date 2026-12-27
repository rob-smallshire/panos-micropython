// Console input and output for the Panos port, through stdio, which both the host and Panos have.

#include <stdio.h>

#include "py/mpconfig.h"
#include "py/mphal.h"

#ifdef __panos__
// On Panos, stdin waits for a whole line, which Panos echoes and lets the user edit; MicroPython's line editor
// would then echo it a second time. The device rawkb: gives each key at once, unechoed (acorn-32016-notes,
// panos/keyboard.md), and the line editor does the rest, drawing with VDU codes through rawvdu:.
static FILE *keyboard_stream;
static FILE *screen_stream;

static void screen_write(const char *data, size_t length) {
    if (screen_stream == NULL) {
        screen_stream = fopen("rawvdu:", "w");
    }
    if (screen_stream != NULL) {
        fflush(stdout);         // what was printed first must appear first
        fwrite(data, 1, length, screen_stream);
        fflush(screen_stream);
    }
}

// VDU 8 moves the cursor back a character
void mp_hal_move_cursor_back(unsigned int pos) {
    while (pos > 0) {
        unsigned int n = pos < 8 ? pos : 8;
        screen_write("\b\b\b\b\b\b\b\b", n);
        pos -= n;
    }
}

// Spaces over the rest of the line, and back again
void mp_hal_erase_line_from_cursor(unsigned int n_chars_to_erase) {
    for (unsigned int i = 0; i < n_chars_to_erase; i++) {
        screen_write(" ", 1);
    }
    mp_hal_move_cursor_back(n_chars_to_erase);
}
#endif

int mp_hal_stdin_rx_chr(void) {
    #ifdef __panos__
    if (keyboard_stream == NULL) {
        keyboard_stream = fopen("rawkb:", "r");
    }
    if (keyboard_stream != NULL) {
        int key = getc(keyboard_stream);
        if (key == EOF) {
            return 4;
        }
        if (key == 27) {
            // ESCAPE interrupts, as CTRL-C does
            return 3;
        }
        return key;
    }
    #endif
    int c = getchar();
    if (c == EOF) {
        // The end of input ends the REPL as Ctrl-D does.
        return 4;
    }
    return c;
}

mp_uint_t mp_hal_stdout_tx_strn(const char *str, size_t len) {
    size_t written = fwrite(str, 1, len, stdout);
    fflush(stdout);
    return written;
}

#include "py/stream.h"

// sys.stdout can always be written; whether a key is waiting isn't known, so stdin is never reported ready.
uintptr_t mp_hal_stdio_poll(uintptr_t poll_flags) {
    return poll_flags & MP_STREAM_POLL_WR;
}
