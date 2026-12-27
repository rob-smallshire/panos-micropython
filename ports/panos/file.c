// open() for Panos: Python's file objects, kept on C's stdio, as Panos has no directories for MicroPython's VFS
// (no dirent.h). The same code runs on the host, so the tests compare like with like.
//
// Modelled on MicroPython's extmod/vfs_posix_file.c, which keeps a POSIX file descriptor instead.

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "py/runtime.h"
#include "py/mperrno.h"
#include "py/stream.h"
#include "py/builtin.h"

#if MICROPY_PY_IO

typedef struct _panos_file_obj_t {
    mp_obj_base_t base;
    FILE *file;                 // NULL once closed
    // C's stdio needs a seek between reading and writing a file open for both (ISO C 7.21.5.3)
    enum { LAST_NONE, LAST_READ, LAST_WRITE } last;
    // What the mode allows: Python raises OSError for the rest, whether or not C's stdio would fail
    bool readable, writable;
} panos_file_obj_t;

extern const mp_obj_type_t panos_type_fileio;
extern const mp_obj_type_t panos_type_textio;

static void check_open(const panos_file_obj_t *self) {
    if (self->file == NULL) {
        mp_raise_ValueError(MP_ERROR_TEXT("I/O operation on closed file"));
    }
}

static void switch_direction(panos_file_obj_t *self, int next) {
    if (self->last != LAST_NONE && self->last != next) {
        fseek(self->file, 0, SEEK_CUR);
    }
    self->last = next;
}

static void panos_file_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind;
    panos_file_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "<io.%s %p>", mp_obj_get_type_str(self_in), self->file);
}

// The error for an OSError: errno if it is one of MicroPython's, which PCC's library uses where it can, FALLBACK
// if there is none, and EIO for anything else, such as a Panos error code (negative) that the library passed on.
static int file_error(int fallback) {
    if (errno == 0) {
        return fallback;
    }
    return errno > 0 && errno < 128 ? errno : MP_EIO;
}

static mp_uint_t panos_file_read(mp_obj_t self_in, void *buf, mp_uint_t size, int *errcode) {
    panos_file_obj_t *self = MP_OBJ_TO_PTR(self_in);
    check_open(self);
    if (!self->readable) {
        *errcode = MP_EBADF;
        return MP_STREAM_ERROR;
    }
    switch_direction(self, LAST_READ);
    size_t count = fread(buf, 1, size, self->file);
    if (count < size && ferror(self->file)) {
        clearerr(self->file);
        *errcode = file_error(MP_EIO);
        return MP_STREAM_ERROR;
    }
    return count;
}

static mp_uint_t panos_file_write(mp_obj_t self_in, const void *buf, mp_uint_t size, int *errcode) {
    panos_file_obj_t *self = MP_OBJ_TO_PTR(self_in);
    check_open(self);
    if (!self->writable) {
        *errcode = MP_EBADF;
        return MP_STREAM_ERROR;
    }
    switch_direction(self, LAST_WRITE);
    size_t count = fwrite(buf, 1, size, self->file);
    if (count < size) {
        clearerr(self->file);
        *errcode = file_error(MP_EIO);
        return MP_STREAM_ERROR;
    }
    return count;
}

static mp_uint_t panos_file_ioctl(mp_obj_t self_in, mp_uint_t request, uintptr_t arg, int *errcode) {
    panos_file_obj_t *self = MP_OBJ_TO_PTR(self_in);
    switch (request) {
        case MP_STREAM_FLUSH:
            check_open(self);
            if (fflush(self->file) != 0) {
                *errcode = file_error(MP_EIO);
                return MP_STREAM_ERROR;
            }
            return 0;
        case MP_STREAM_SEEK: {
            check_open(self);
            struct mp_stream_seek_t *seek = (struct mp_stream_seek_t *)arg;
            errno = 0;
            if (fseek(self->file, seek->offset, seek->whence) != 0) {
                *errcode = file_error(MP_EINVAL);
                return MP_STREAM_ERROR;
            }
            self->last = LAST_NONE;
            seek->offset = ftell(self->file);
            return 0;
        }
        case MP_STREAM_CLOSE:
            if (self->file != NULL) {
                fclose(self->file);
                self->file = NULL;
            }
            return 0;
        default:
            *errcode = MP_EINVAL;
            return MP_STREAM_ERROR;
    }
}

// open(file, mode='r', ...): the other arguments are accepted, as CPython has them, and ignored
mp_obj_t mp_builtin_open(size_t n_args, const mp_obj_t *args, mp_map_t *kwargs) {
    enum { ARG_file, ARG_mode };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_file, MP_ARG_OBJ | MP_ARG_REQUIRED, {.u_rom_obj = MP_ROM_NONE} },
        { MP_QSTR_mode, MP_ARG_OBJ, {.u_rom_obj = MP_ROM_QSTR(MP_QSTR_r)} },
        { MP_QSTR_buffering, MP_ARG_OBJ, {.u_rom_obj = MP_ROM_NONE} },
        { MP_QSTR_encoding, MP_ARG_OBJ, {.u_rom_obj = MP_ROM_NONE} },
    };
    mp_arg_val_t parsed[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, args, kwargs, MP_ARRAY_SIZE(allowed_args), allowed_args, parsed);

    const char *name = mp_obj_str_get_str(parsed[ARG_file].u_obj);
    const char *mode_s = mp_obj_str_get_str(parsed[ARG_mode].u_obj);

    // Python's mode to C's: one of r, w, a, then + if asked, then b if asked
    char access = 0;
    bool update = false, binary = false;
    for (const char *m = mode_s; *m; m++) {
        switch (*m) {
            case 'r': case 'w': case 'a':
                if (access) {
                    goto bad_mode;
                }
                access = *m;
                break;
            case '+':
                update = true;
                break;
            case 'b':
                binary = true;
                break;
            case 't':
                break;
            default:
                goto bad_mode;
        }
    }
    if (!access) {
        access = 'r';
    }
    char c_mode[4];
    char *c = c_mode;
    *c++ = access;
    if (update) {
        *c++ = '+';
    }
    if (binary) {
        *c++ = 'b';
    }
    *c = '\0';

    panos_file_obj_t *self = mp_obj_malloc_with_finaliser(panos_file_obj_t,
        binary ? &panos_type_fileio : &panos_type_textio);
    self->file = NULL;
    self->last = LAST_NONE;
    self->readable = access == 'r' || update;
    self->writable = access != 'r' || update;
    errno = 0;
    self->file = fopen(name, c_mode);
    if (self->file == NULL) {
        mp_raise_OSError(file_error(MP_ENOENT));
    }
    return MP_OBJ_FROM_PTR(self);

bad_mode:
    mp_raise_ValueError(MP_ERROR_TEXT("invalid mode"));
}
MP_DEFINE_CONST_FUN_OBJ_KW(mp_builtin_open_obj, 1, mp_builtin_open);

static const mp_rom_map_elem_t panos_file_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&mp_stream_read_obj) },
    { MP_ROM_QSTR(MP_QSTR_readinto), MP_ROM_PTR(&mp_stream_readinto_obj) },
    { MP_ROM_QSTR(MP_QSTR_readline), MP_ROM_PTR(&mp_stream_unbuffered_readline_obj) },
    { MP_ROM_QSTR(MP_QSTR_readlines), MP_ROM_PTR(&mp_stream_unbuffered_readlines_obj) },
    { MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&mp_stream_write_obj) },
    { MP_ROM_QSTR(MP_QSTR_seek), MP_ROM_PTR(&mp_stream_seek_obj) },
    { MP_ROM_QSTR(MP_QSTR_tell), MP_ROM_PTR(&mp_stream_tell_obj) },
    { MP_ROM_QSTR(MP_QSTR_flush), MP_ROM_PTR(&mp_stream_flush_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR___enter__), MP_ROM_PTR(&mp_identity_obj) },
    { MP_ROM_QSTR(MP_QSTR___exit__), MP_ROM_PTR(&mp_stream___exit___obj) },
};
static MP_DEFINE_CONST_DICT(panos_file_locals_dict, panos_file_locals_dict_table);

static const mp_stream_p_t panos_fileio_stream_p = {
    .read = panos_file_read,
    .write = panos_file_write,
    .ioctl = panos_file_ioctl,
};

MP_DEFINE_CONST_OBJ_TYPE(
    panos_type_fileio,
    MP_QSTR_FileIO,
    MP_TYPE_FLAG_ITER_IS_STREAM,
    print, panos_file_print,
    protocol, &panos_fileio_stream_p,
    locals_dict, &panos_file_locals_dict
    );

static const mp_stream_p_t panos_textio_stream_p = {
    .read = panos_file_read,
    .write = panos_file_write,
    .ioctl = panos_file_ioctl,
    .is_text = true,
};

MP_DEFINE_CONST_OBJ_TYPE(
    panos_type_textio,
    MP_QSTR_TextIOWrapper,
    MP_TYPE_FLAG_ITER_IS_STREAM,
    print, panos_file_print,
    protocol, &panos_textio_stream_p,
    locals_dict, &panos_file_locals_dict
    );

#endif // MICROPY_PY_IO
