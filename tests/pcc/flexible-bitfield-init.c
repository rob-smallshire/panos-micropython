// Fixed in PCC after 0.5.0. PCC 0.5.0: the second static initialiser of a struct that has a bit-field and a flexible array member loses the
// bit-field's storage unit, so every member after it lands 4 bytes early. MicroPython's qstr pools are such structs.
//
// Expected output:  x 0 1 7 / y 2 1 3

#include <stdio.h>

struct s {
    unsigned a : 31;
    unsigned b : 1;
    int c[];
};

struct s x = {0, 1, {7}};
struct s y = {2, 1, {3}};

int main(void) {
    printf("x %u %u %d\n", x.a, x.b, x.c[0]);
    printf("y %u %u %d\n", y.a, y.b, y.c[0]);
    return 0;
}
