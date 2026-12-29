// MicroPython for Acorn Panos: the REPL, or a script named on the command line.
//
//     micropython            the REPL, reading the keyboard
//     micropython FILE ...   run FILE, then stop: the batch mode that the tests use; sys.argv is FILE and the rest.
//                            FILE is Python, or bytecode from mpy-cross if its name ends -mpy (or .mpy)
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
#include "py/persistentcode.h"
#include "py/reader.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "shared/runtime/gchelper.h"
#include "shared/runtime/pyexec.h"

// MicroPython names a module's file mod.py, mod.mpy or pkg/mod.py; Panos keeps a file's type after a hyphen and
// separates directories with dots, so on Panos these are mod-py, mod-mpy and pkg.mod-py. Names in Panos's own
// form, such as a script's classwar-py, are left as they are, and so is every name on the host.
static const char *system_name(const char *name, char *buffer, size_t size) {
    #ifdef __panos__
    size_t length = strlen(name);
    if (length >= size) {
        return name;
    }
    memcpy(buffer, name, length + 1);
    for (size_t i = 0; i < length; i++) {
        if (buffer[i] == '/') {
            buffer[i] = '.';
        }
    }
    if (length > 3 && strcmp(buffer + length - 3, ".py") == 0) {
        buffer[length - 3] = '-';
    } else if (length > 4 && strcmp(buffer + length - 4, ".mpy") == 0) {
        buffer[length - 4] = '-';
    }
    return buffer;
    #else
    (void)buffer;
    (void)size;
    return name;
    #endif
}

static FILE *open_file(const char *name) {
    char buffer[MICROPY_ALLOC_PATH_MAX];
    return fopen(system_name(name, buffer, sizeof(buffer)), "rb");
}

// A whole file, read into the heap with stdio
static void read_file(qstr filename, vstr_t *text) {
    FILE *file = open_file(qstr_str(filename));
    if (file == NULL) {
        mp_raise_OSError(MP_ENOENT);
    }
    vstr_init(text, 512);
    char chunk[256];
    size_t length;
    while ((length = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        vstr_add_strn(text, chunk, length);
    }
    fclose(file);
}

static bool is_bytecode(const char *name) {
    size_t length = strlen(name);
    return length > 4 && (strcmp(name + length - 4, "-mpy") == 0 || strcmp(name + length - 4, ".mpy") == 0);
}

// A script of bytecode, run as pyexec_file runs one of Python: 0 when it succeeds, 1 after printing an exception
static int run_bytecode(const char *name) {
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_compiled_module_t compiled;
        compiled.context = m_new_obj(mp_module_context_t);
        compiled.context->module.globals = mp_globals_get();
        mp_raw_code_load_file(qstr_from_str(name), &compiled);
        mp_obj_t function = mp_make_function_from_proto_fun(compiled.rc, compiled.context, NULL);
        mp_call_function_0(function);
        nlr_pop();
        return 0;
    }
    if (mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(((mp_obj_base_t *)nlr.ret_val)->type),
        MP_OBJ_FROM_PTR(&mp_type_SystemExit))) {
        return 0;
    }
    mp_obj_print_exception(&mp_plat_print, MP_OBJ_FROM_PTR(nlr.ret_val));
    return 1;
}

int main(int argc, char **argv) {
    mp_stack_ctrl_init();
    #if MICROPY_STACK_CHECK
    // The same on the host as on Panos, so that a deep recursion fails alike
    mp_stack_set_limit(MICROPY_STACK_LIMIT);
    #endif

    #if MICROPY_ENABLE_GC
    // One block, as large as Panos can give, up to MICROPY_HEAP_MOST and at least MICROPY_HEAP_SIZE. The garbage
    // collector never moves an object, so long-lived ones split the heap's free space: the larger the heap, the larger
    // the pieces left free. Not all there is, though: on Panos the C library's malloc gives nothing while Panos could
    // no longer give _panosreserve, 32 KB, for itself (panos-pcc 0.8.0), and the files and directories the program
    // opens are malloc's too, outside the heap: MICROPY_HEAP_MARGIN leaves room for them. Measured in Beebium:
    // three files open and a directory read took 4 KB; the Class Warfare build (400 KB) has a heap of 358 KB with
    // 1 MB, and of 3.3 MB with 4 MB.
    #ifdef __panos__
    long room = _panosfree() - MICROPY_HEAP_MARGIN;
    size_t heap_size = room < (long)MICROPY_HEAP_SIZE ? MICROPY_HEAP_SIZE
        : room > (long)MICROPY_HEAP_MOST ? MICROPY_HEAP_MOST : (size_t)room;
    #else
    size_t heap_size = MICROPY_HEAP_MOST;
    #endif
    char *heap = malloc(heap_size);
    if (heap == NULL) {
        fprintf(stderr, "micropython: no memory for a heap of %d bytes\n", (int)heap_size);
        return 1;
    }
    gc_init(heap, heap + heap_size);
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

    // sys.path: the script's directory first, in place of "", as in CPython, so that its modules beside it are found
    // from anywhere. On Panos a directory ends at the last dot (adfs::0.$.ClassWar.classwar-mpy); a host-style
    // suffix, .py or .mpy, isn't one. A script in the current directory leaves "", which is it
    if (index < argc) {
        const char *script = argv[index];
        size_t length = strlen(script);
        #ifdef __panos__
        const char separator = '.';
        if (length > 3 && strcmp(script + length - 3, ".py") == 0) {
            length -= 3;
        } else if (length > 4 && strcmp(script + length - 4, ".mpy") == 0) {
            length -= 4;
        }
        #else
        const char separator = '/';
        #endif
        while (length > 0 && script[length - 1] != separator) {
            length--;
        }
        if (length > 1) {
            mp_obj_list_store(mp_sys_path, MP_OBJ_NEW_SMALL_INT(0), mp_obj_new_str_via_qstr(script, length - 1));
        }
    }

    int status = 0;
    if (index < argc) {
        // pyexec_file gives 1 for success; an uncaught exception has been printed already.
        if (is_bytecode(argv[index])) {
            status = run_bytecode(argv[index]);
        } else {
            status = pyexec_file(argv[index]) ? 0 : 1;
        }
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

// Scripts are lexed straight from the file, a byte at a time through stdio's buffer, so that the source takes no room
// in the heap while it is compiled: a long script's text and its parse together can be more than the heap holds.
static mp_uint_t file_readbyte(void *data) {
    int c = getc((FILE *)data);
    return c == EOF ? MP_READER_EOF : (mp_uint_t)c;
}

static void file_close(void *data) {
    fclose((FILE *)data);
}

mp_lexer_t *mp_lexer_new_from_file(qstr filename) {
    FILE *file = open_file(qstr_str(filename));
    if (file == NULL) {
        mp_raise_OSError(MP_ENOENT);
    }
    mp_reader_t reader;
    reader.data = file;
    reader.readbyte = file_readbyte;
    reader.close = file_close;
    return mp_lexer_new(filename, reader);
}

// Bytecode (.mpy) is read whole the same way, and loaded from there.
void mp_reader_new_file(mp_reader_t *reader, qstr filename) {
    vstr_t data;
    read_file(filename, &data);
    mp_reader_new_mem(reader, (const byte *)data.buf, data.len, data.alloc);
}

mp_import_stat_t mp_import_stat(const char *path) {
    FILE *file = open_file(path);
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
