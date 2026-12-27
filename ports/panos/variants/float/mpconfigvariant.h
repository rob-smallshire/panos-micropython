// The core features with integers of any size, and floating point in double precision, on the NS32081.
#define MICROPY_CONFIG_ROM_LEVEL (MICROPY_CONFIG_ROM_LEVEL_CORE_FEATURES)
#define MICROPY_LONGINT_IMPL (MICROPY_LONGINT_IMPL_MPZ)
#define MICROPY_FLOAT_IMPL (MICROPY_FLOAT_IMPL_DOUBLE)
// Hash floats by their bits. The other hash, (mp_int_t)value, is undefined in C for values that don't fit, and the
// NS32081 traps on it: hash(1e16) stopped the program.
#define MICROPY_FLOAT_HIGH_QUALITY_HASH (1)
