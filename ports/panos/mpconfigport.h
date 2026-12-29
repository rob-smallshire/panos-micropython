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
// A file that the program leaves open is closed when the garbage collector frees it, as in CPython: its FILE and
// buffer are malloc's, outside the heap, and without this they stay until the program ends, and with a large heap
// the few kilobytes left to malloc run out (open(name).read() in a loop is enough)
#define MICROPY_ENABLE_FINALISER    (1)

// Portable versions of non-local return and of finding roots in registers, with setjmp, until there is NS32000
// assembly for them.
#define MICROPY_NLR_SETJMP          (1)
#define MICROPY_GCREGS_SETJMP       (1)

// Scripts are read whole with stdio, which both host and Panos have (see main.c).
// Bytecode from mpy-cross, as scripts and modules: mod.mpy, which is mod-mpy on Panos
#define MICROPY_PERSISTENT_CODE_LOAD (1)
#define MICROPY_HAS_FILE_READER     (1)
#define MICROPY_PY_SYS_MODULES      (0)
#define MICROPY_PY_SYS_EXIT         (0)
// sys.path, whose first entry is the script's own directory, as in CPython: a program's modules beside it are found
// wherever it is run from (main.c)
#define MICROPY_PY_SYS_PATH         (1)
// Big integers' digits of 16 bits, as on Panos, which is 32-bit, on the host too: the same arithmetic, and frozen
// bytecode's big integer constants, which mpy-tool writes as 16-bit digits, read right (64-bit would choose 32)
#define MPZ_DIG_SIZE                (16)
// sys.argv: the script and what follows it on the command line, such as the robots a game is given
#define MICROPY_PY_SYS_ARGV         (1)
// Line numbers in tracebacks and syntax errors, which the core features leave out: without them an error says only
// which file, or which function. mpy-cross puts the lines in bytecode anyway; reading them costs about 2 KB of code.
// And compile(), so that a program running Python it has read can name the file in its errors
#define MICROPY_ENABLE_SOURCE_LINE  (1)
#define MICROPY_PY_BUILTINS_COMPILE (1)

// The heap, allocated once at start-up, in one block: the C library's malloc takes memory from Panos (Allocate, in
// multiples of 4 KB) and never gives it back, even when freed, and a large block wastes less of it (acorn-32016-notes,
// languages/c/language-and-library.md). On Panos, as much as Panos can give less MICROPY_HEAP_MARGIN, for the files
// and directories the program opens, up to MICROPY_HEAP_MOST and at least MICROPY_HEAP_SIZE (main.c); on the host,
// MICROPY_HEAP_MOST.
#ifndef MICROPY_HEAP_SIZE
#define MICROPY_HEAP_SIZE           (128 * 1024)
#endif
#ifndef MICROPY_HEAP_MOST
#ifdef __panos__
#define MICROPY_HEAP_MOST           (16 * 1024 * 1024)
#else
#define MICROPY_HEAP_MOST           (320 * 1024)
#endif
#endif
#ifndef MICROPY_HEAP_MARGIN
#define MICROPY_HEAP_MARGIN         (16 * 1024)
#endif

// How much of the C stack Python may use, when the variant checks it (the extra variant does)
#ifndef MICROPY_STACK_LIMIT
#define MICROPY_STACK_LIMIT         (32 * 1024)
#endif

#define MICROPY_HW_BOARD_NAME "BBC Micro with 32016 Second Processor"
#define MICROPY_HW_MCU_NAME "NS32016"

// This port's release of the MicroPython version it is built from, as Debian numbers a package: 1.29.0-1 is the
// first of MicroPython 1.29.0. Raise it for every release with changes of the port's own, such as additions to the
// beeb module or fixes, and go back to 1 with a new version of MicroPython. The discs and archive carry the whole
// version (tools/make-dist.py), and the banner shows it.
#define MICROPY_PANOS_RELEASE "1"
#define MICROPY_BANNER_MACHINE "Panos port " MICROPY_VERSION_STRING "-" MICROPY_PANOS_RELEASE ", " MICROPY_HW_BOARD_NAME

// The line editor's CTRL keys in every build: on Panos the cursor keys give them (hal.c), for moving along the
// line and through its history
#define MICROPY_REPL_EMACS_KEYS     (1)

#ifdef __panos__
#define MICROPY_PY_SYS_PLATFORM "panos"
// The screen is the BBC Micro's, which takes VDU codes, not VT100's: the REPL edits lines with hal.c's
#define MICROPY_HAL_HAS_VT100       (0)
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
