// Fixed in PCC d11169e2d0 (asm labels). PCC's math.h renamed its functions with object-like macros, such as #define exp ansi_exp, so any other use of the
// name after the header changes too. Here a struct member called exp, declared before math.h, can't be found after
// it: "member 'ansi_exp' not declared". MicroPython's mp_float_union_t (py/misc.h) has such a member, used in
// py/formatfloat.c and py/parsenum.c. The same holds for the 16 names in math.h, 30 in stdio.h and 5 in stdlib.h.
//
// Expected output: 1023

#include <stdio.h>

struct parts {
    unsigned exp : 11;
};

#include <math.h>

int main(void) {
    struct parts p = { 1023 };
    printf("%u\n", p.exp);
    return 0;
}
