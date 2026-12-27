// Fixed in PCC d11169e2d0 (the library refuses the name). Panos: fopen("rb") of a file that doesn't exist, with a long name, stops the program with
// "+++ Panos internal error: Address translation trap (or null procedure called)" instead of giving NULL.
// In emulation, 70 characters give NULL and 75 crash, on DFS and ADFS alike. MicroPython's import of a module with a
// 100-character name meets it (tests/stress/qstr_limit.py).
//
// Expected output: "length N: NULL" for every length.

#include <stdio.h>

int main(void) {
    static const int lengths[] = {10, 60, 70, 75, 80, 100, 200, 256};
    char name[300];
    for (unsigned i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        int n = lengths[i];
        for (int j = 0; j < n; j++) {
            name[j] = 'a' + j % 26;
        }
        name[n] = 0;
        printf("length %d: ", n);
        fflush(stdout);
        FILE *f = fopen(name, "rb");
        printf("%s\n", f == NULL ? "NULL" : "opened");
        fflush(stdout);
        if (f != NULL) {
            fclose(f);
        }
    }
    return 0;
}
