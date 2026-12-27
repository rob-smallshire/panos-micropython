// Console input and output for the Panos port, through stdio, which both the host and Panos have.

#include <stdio.h>

#include "py/mpconfig.h"
#include "py/mphal.h"

#ifdef __panos__
// On Panos, stdin waits for a whole line, which Panos echoes and lets the user edit; MicroPython's line editor
// would then echo it a second time. Keys come instead from the MOS's OSBYTE 129, at once and unechoed, as CambZ
// reads them (acorn-32016-notes, panos/keyboard.md); the device rawkb: gives nothing until RETURN
// (acorn-32016-notes#38). The line editor does the rest, drawing with VDU codes through rawvdu:.
#include <panos.h>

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
    unsigned int r1, r2;
    int carry;
    int key;
    // While waiting for a key: ESCAPE as a key, and the cursor keys and COPY as codes 135 to 139 instead of the
    // MOS's copy editing, so that they can edit the line and recall earlier ones
    OSByte(&r1, &r2, &carry, 229, 1, 0);
    OSByte(&r1, &r2, &carry, 4, 1, 0);
    for (;;) {
        OSByte(&r1, &r2, &carry, 129, 0xff, 0x7f);  // a key, waiting at most 327 seconds
        if (carry) {
            OSByte(&r1, &r2, &carry, 126, 0, 0);    // an ESCAPE condition: acknowledge it
            key = 27;
            break;
        }
        if (r2 == 0) {
            key = r1 & 0xff;
            if (key != 135) {               // COPY does nothing
                break;
            }
        }
    }
    OSByte(&r1, &r2, &carry, 4, 0, 0);
    OSByte(&r1, &r2, &carry, 229, 0, 0);
    // The cursor keys as the line editor's CTRL keys (MICROPY_REPL_EMACS_KEYS)
    switch (key) {
        case 136:
            return 2;                       // left: CTRL-B
        case 137:
            return 6;                       // right: CTRL-F
        case 138:
            return 14;                      // down: CTRL-N, the next line in the history
        case 139:
            return 16;                      // up: CTRL-P, the line before
    }
    // ESCAPE interrupts, as CTRL-C does
    return key == 27 ? 3 : key;
    #else
    int c = getchar();
    if (c == EOF) {
        // The end of input ends the REPL as Ctrl-D does.
        return 4;
    }
    return c;
    #endif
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
