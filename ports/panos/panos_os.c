// A small os module (not modos.c: Acorn's linker refuses two modules of the same name, and extmod has one), for the port's files (file.c): MicroPython's own (extmod/modos.c) has remove and rename
// only with a VFS, and Panos has no directories for one. Names are Panos's, such as "adfs::0.$.work.data-txt".

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "py/runtime.h"
#include "py/mperrno.h"

#if MICROPY_PY_IO && !MICROPY_PY_OS

static void raise_errno(void) {
    mp_raise_OSError(errno ? errno : MP_EIO);
}

static mp_obj_t os_remove(mp_obj_t name_in) {
    errno = 0;
    if (remove(mp_obj_str_get_str(name_in)) != 0) {
        raise_errno();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_remove_obj, os_remove);

static mp_obj_t os_rename(mp_obj_t old_in, mp_obj_t new_in) {
    errno = 0;
    if (rename(mp_obj_str_get_str(old_in), mp_obj_str_get_str(new_in)) != 0) {
        raise_errno();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(os_rename_obj, os_rename);

// getenv(name, default=None): on Panos, the value of a variable such as cli$resultcode
static mp_obj_t os_getenv(size_t n_args, const mp_obj_t *args) {
    const char *value = getenv(mp_obj_str_get_str(args[0]));
    if (value == NULL) {
        return n_args > 1 ? args[1] : mp_const_none;
    }
    return mp_obj_new_str_from_cstr(value);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(os_getenv_obj, 1, 2, os_getenv);

// system(command): runs a command line, and gives its result
static mp_obj_t os_system(mp_obj_t command_in) {
    return mp_obj_new_int(system(mp_obj_str_get_str(command_in)));
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_system_obj, os_system);

static const mp_rom_map_elem_t os_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_os) },
    { MP_ROM_QSTR(MP_QSTR_remove), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_unlink), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_rename), MP_ROM_PTR(&os_rename_obj) },
    { MP_ROM_QSTR(MP_QSTR_getenv), MP_ROM_PTR(&os_getenv_obj) },
    { MP_ROM_QSTR(MP_QSTR_system), MP_ROM_PTR(&os_system_obj) },
};
static MP_DEFINE_CONST_DICT(os_module_globals, os_module_globals_table);

const mp_obj_module_t panos_module_os = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&os_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_os, panos_module_os);

#endif
