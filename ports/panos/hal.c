// Console input and output for the Panos port, through stdio, which both the host and Panos have.

#include <stdio.h>

#include "py/mpconfig.h"
#include "py/mphal.h"

int mp_hal_stdin_rx_chr(void) {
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
