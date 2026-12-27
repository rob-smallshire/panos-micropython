// Bit-fields of uint64_t over a double, as MicroPython's mp_float_union_t (py/misc.h) has them: a 52-bit fraction,
// an 11-bit exponent across the two halves of the word, and a sign. py/parsenum.c parses 1e16 as
// `res.p.exp += 16` and then a multiplication by pow(5, 16), and on Panos that stops with a floating point error trap.
//
// Expected output:
//   exp 1023 frc 0 sgn 0
//   2^16 = 65536
//   1e16 = 10000000000000000
//   -2.5: exp 1024 frc 4000000000000 sgn 1

#include <math.h>
#include <stdint.h>
#include <stdio.h>

typedef union {
    double f;
    struct {
        uint64_t frc : 52;
        uint64_t exp : 11;
        uint64_t sgn : 1;
    } p;
    uint64_t i;
} float_union;

int main(void) {
    float_union u = {1.0};
    printf("exp %u frc %llx sgn %u\n", (unsigned)u.p.exp, (unsigned long long)u.p.frc, (unsigned)u.p.sgn);
    u.p.exp += 16;
    printf("2^16 = %.0f\n", u.f);
    u.f *= pow(5, 16);
    printf("1e16 = %.0f\n", u.f);
    float_union v = {-2.5};
    printf("-2.5: exp %u frc %llx sgn %u\n", (unsigned)v.p.exp, (unsigned long long)v.p.frc, (unsigned)v.p.sgn);
    return 0;
}
