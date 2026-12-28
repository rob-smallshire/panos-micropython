// MicroPython for Acorn Panos: the REPL, or a script named on the command line.
//
//     micropython            the REPL, reading the keyboard
//     micropython FILE ...   run FILE, then stop: the batch mode that the tests use; sys.argv is FILE and the rest
//     micropython -X NAME=VALUE ... FILE   the same: the options are ignored
//
// The same source is built for the host, as the reference that the Panos build is tested against.

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "py/builtin.h"
#include "py/compile.h"
#include "py/gc.h"
#include "py/lexer.h"
#include "py/mperrno.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "shared/runtime/gchelper.h"
#include "shared/runtime/pyexec.h"

int main(int argc, char **argv) {
    mp_stack_ctrl_init();
    #if MICROPY_STACK_CHECK
    // The same on the host as on Panos, so that a deep recursion fails alike
    mp_stack_set_limit(MICROPY_STACK_LIMIT);
    #endif

    #if MICROPY_ENABLE_GC
    char *heap = malloc(MICROPY_HEAP_SIZE);
    if (heap == NULL) {
        fprintf(stderr, "micropython: no memory for a heap of %d bytes\n", (int)MICROPY_HEAP_SIZE);
        return 1;
    }
    gc_init(heap, heap + MICROPY_HEAP_SIZE);
    #endif
    mp_init();

    // Options of the form -X NAME=VALUE, which MicroPython's test runner gives, are accepted and ignored: this port
    // has only the bytecode emitter, and a fixed heap.
    int index = 1;
    while (index + 1 < argc && strcmp(argv[index], "-X") == 0) {
        index += 2;
    }

    // sys.argv: the script's name and its arguments, as CPython has them; empty for the REPL
    mp_obj_list_init(MP_OBJ_TO_PTR(mp_sys_argv), 0);
    for (int i = index; i < argc; i++) {
        mp_obj_list_append(mp_sys_argv, MP_OBJ_NEW_QSTR(qstr_from_str(argv[i])));
    }

    int status = 0;
    if (index < argc) {
        // pyexec_file gives 1 for success; an uncaught exception has been printed already.
        status = pyexec_file(argv[index]) ? 0 : 1;
    } else {
        pyexec_friendly_repl();
    }

    mp_deinit();
    return status;
}

#if MICROPY_ENABLE_GC
void gc_collect(void) {
    // With PCC's --keep-registers, callers' variables can be in R4-R7, which Acorn's setjmp doesn't keep in its
    // jmp_buf. Calling setjmp here, which the compiler takes to change every register, makes this function save all
    // four in its own frame, which lies above the stack that gc_helper_collect_regs_and_stack scans from; that
    // helper must stay a separate function, not inlined. Without the option this costs almost nothing.
    jmp_buf registers;
    setjmp(registers);
    gc_collect_start();
    gc_helper_collect_regs_and_stack();
    gc_collect_end();
}
#endif

// Scripts are read whole into the heap, with stdio, and lexed from there.
mp_lexer_t *mp_lexer_new_from_file(qstr filename) {
    const char *name = qstr_str(filename);
    FILE *file = fopen(name, "rb");
    if (file == NULL) {
        mp_raise_OSError(MP_ENOENT);
    }
    vstr_t text;
    vstr_init(&text, 512);
    char chunk[256];
    size_t length;
    while ((length = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        vstr_add_strn(&text, chunk, length);
    }
    fclose(file);
    size_t text_length = text.len;
    return mp_lexer_new_from_str_len(filename, vstr_null_terminated_str(&text), text_length, text.alloc);
}

mp_import_stat_t mp_import_stat(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return MP_IMPORT_STAT_NO_EXIST;
    }
    fclose(file);
    return MP_IMPORT_STAT_FILE;
}

// open() is in file.c

void nlr_jump_fail(void *val) {
    // An exception that nothing caught: say what it was, with stdio, as MicroPython's own printing may be what failed.
    mp_obj_t exception = MP_OBJ_FROM_PTR(val);
    fprintf(stderr, "micropython: uncaught exception %s", mp_obj_get_type_str(exception));
    if (mp_obj_is_exception_instance(exception)) {
        mp_obj_t args = mp_obj_exception_get_value(exception);
        if (mp_obj_is_str(args)) {
            fprintf(stderr, ": %s", mp_obj_str_get_str(args));
        }
    }
    fprintf(stderr, "\n");
    exit(1);
}

void MP_NORETURN __fatal_error(const char *msg) {
    fprintf(stderr, "micropython: fatal error: %s\n", msg);
    exit(1);
}

#ifndef NDEBUG
void MP_WEAK __assert_func(const char *file, int line, const char *func, const char *expr) {
    fprintf(stderr, "Assertion '%s' failed, at file %s:%d\n", expr, file, line);
    __fatal_error("Assertion failed");
}
#endif
