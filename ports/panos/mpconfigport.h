// MicroPython configuration for Acorn Panos on the NS32016 Second Processor.
//
// The same configuration is built for the host, as the reference that the Panos build is tested against, so
// everything here that depends on the target is under __panos__.

#include <stdint.h>

// The variant, from variants/VARIANT, chooses the level of features: make VARIANT=minimal, or core.
#include "mpconfigvariant.h"

#define MICROPY_ENABLE_COMPILER     (1)
#define MICROPY_ENABLE_GC           (1)
#define MICROPY_HELPER_REPL         (1)
#define MICROPY_ENABLE_EXTERNAL_IMPORT (1)
#define MICROPY_ALLOC_PATH_MAX      (256)
#define MICROPY_ALLOC_PARSE_CHUNK_INIT (16)

// Portable versions of non-local return and of finding roots in registers, with setjmp, until there is NS32000
// assembly for them.
#define MICROPY_NLR_SETJMP          (1)
#define MICROPY_GCREGS_SETJMP       (1)

// Scripts are read whole with stdio, which both host and Panos have (see main.c).
#define MICROPY_PY_SYS_MODULES      (0)
#define MICROPY_PY_SYS_EXIT         (0)
#define MICROPY_PY_SYS_PATH         (0)
#define MICROPY_PY_SYS_ARGV         (0)

// The heap, allocated once at start-up: Acorn's malloc doesn't join freed pieces, so one large block is best.
#ifndef MICROPY_HEAP_SIZE
#define MICROPY_HEAP_SIZE           (128 * 1024)
#endif

// How much of the C stack Python may use, when the variant checks it (the extra variant does)
#ifndef MICROPY_STACK_LIMIT
#define MICROPY_STACK_LIMIT         (32 * 1024)
#endif

#define MICROPY_HW_BOARD_NAME "BBC Micro with 32016 Second Processor"
#define MICROPY_HW_MCU_NAME "NS32016"

#ifdef __panos__
#define MICROPY_PY_SYS_PLATFORM "panos"
// PCC parses __attribute__((weak)), but panasm rejects the .weak that it makes, so weak definitions are ordinary ones.
#define MP_WEAK
#endif

// The beeb module (modbeeb.c): VDU, OSBYTE and OSWORD on the BBC Micro, on Panos only
#ifndef MICROPY_PY_BEEB
#define MICROPY_PY_BEEB (1)
#endif

// printf and the like are the C library's, as in the Unix port: PCC's on Panos, the host's on the host
#define MICROPY_USE_INTERNAL_PRINTF (0)

// Panos has no POSIX error numbers, so MicroPython's own are used, on the host too so that output is the same.
#define MICROPY_USE_INTERNAL_ERRNO  (1)

typedef long mp_off_t;

// alloca, for mp_local_alloc. PCC has it built in, but no alloca.h.
#ifdef __panos__
#define alloca __builtin_alloca
#else
#include <alloca.h>
#endif

#define MP_STATE_PORT MP_STATE_VM
