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
    OSByte(&r1, &r2, &carry, 229, 1, 0);        // ESCAPE as a key while waiting for one
    for (;;) {
        OSByte(&r1, &r2, &carry, 129, 0xff, 0x7f);  // a key, waiting at most 327 seconds
        if (carry) {
            OSByte(&r1, &r2, &carry, 126, 0, 0);    // an ESCAPE condition: acknowledge it
            key = 27;
            break;
        }
        if (r2 == 0) {
            key = r1 & 0xff;
            break;
        }
    }
    OSByte(&r1, &r2, &carry, 229, 0, 0);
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
