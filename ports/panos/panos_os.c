// A small os module (not modos.c: Acorn's linker refuses two modules of the same name, and extmod has one), for the port's files (file.c): MicroPython's own (extmod/modos.c) has remove and rename
// only with a VFS, which the port doesn't have. Names are Panos's, such as "adfs::0.$.work.data-txt": a path that
// names a device ("adfs::0.$.work", "dfs::1") is absolute, one that starts with $ is rooted on the current device,
// and any other is relative to the current directory. A directory and a name are joined with sep, ".", except after
// a device's ":". The directory calls are PCC's library's (0.7.0 and later) on Panos, and POSIX's on the host.

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "py/runtime.h"
#include "py/mperrno.h"
#include "py/objstr.h"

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

// The directory to read when none is given: the current one. On Panos "." names it alone, though not joined to a name.
static const char *directory_name(size_t n_args, const mp_obj_t *args) {
    return n_args > 0 ? mp_obj_str_get_str(args[0]) : ".";
}

// The entries of a directory, as names, or as (name, type, inode) for ilistdir, type 0x4000 a directory and 0x8000
// a file: with "." and ".." left out, which the host's readdir gives
static mp_obj_t read_directory(const char *name, bool with_types) {
    errno = 0;
    DIR *directory = opendir(name);
    if (directory == NULL) {
        raise_errno();
    }
    mp_obj_t entries = mp_obj_new_list(0, NULL);
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        mp_obj_t entry_name = mp_obj_new_str_from_cstr(entry->d_name);
        if (with_types) {
            mp_obj_t fields[3] = {
                entry_name,
                MP_OBJ_NEW_SMALL_INT(entry->d_type == DT_DIR ? 0x4000 : 0x8000),
                MP_OBJ_NEW_SMALL_INT(0),
            };
            entry_name = mp_obj_new_tuple(3, fields);
        }
        mp_obj_list_append(entries, entry_name);
    }
    closedir(directory);
    return entries;
}

// listdir(path="."): the names in a directory, such as "tracker-py"
static mp_obj_t os_listdir(size_t n_args, const mp_obj_t *args) {
    return read_directory(directory_name(n_args, args), false);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(os_listdir_obj, 0, 1, os_listdir);

// ilistdir(path="."): (name, type, inode) for each entry, type 0x4000 for a directory and 0x8000 for a file
static mp_obj_t os_ilistdir(size_t n_args, const mp_obj_t *args) {
    return mp_getiter(read_directory(directory_name(n_args, args), true), NULL);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(os_ilistdir_obj, 0, 1, os_ilistdir);

// stat(path): (mode, inode, device, links, user, group, size, accessed, modified, changed), as CPython's tuple. On
// Panos the times are all the modification time, seconds since 1970, or 0 if there is none.
static mp_obj_t os_stat(mp_obj_t name_in) {
    struct stat status;
    errno = 0;
    if (stat(mp_obj_str_get_str(name_in), &status) != 0) {
        raise_errno();
    }
    mp_obj_t fields[10] = {
        mp_obj_new_int_from_uint(status.st_mode),
        mp_obj_new_int_from_uint(status.st_ino),
        mp_obj_new_int_from_uint(status.st_dev),
        MP_OBJ_NEW_SMALL_INT(1),
        MP_OBJ_NEW_SMALL_INT(0),
        MP_OBJ_NEW_SMALL_INT(0),
        mp_obj_new_int_from_uint(status.st_size),
        mp_obj_new_int_from_uint(status.st_mtime),
        mp_obj_new_int_from_uint(status.st_mtime),
        mp_obj_new_int_from_uint(status.st_mtime),
    };
    return mp_obj_new_tuple(10, fields);
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_stat_obj, os_stat);

// getcwd(): the current directory, in full, such as "adfs::0.$.work"
static mp_obj_t os_getcwd(void) {
    char name[256];
    errno = 0;
    if (getcwd(name, sizeof name) == NULL) {
        raise_errno();
    }
    return mp_obj_new_str_from_cstr(name);
}
static MP_DEFINE_CONST_FUN_OBJ_0(os_getcwd_obj, os_getcwd);

static mp_obj_t os_chdir(mp_obj_t name_in) {
    errno = 0;
    if (chdir(mp_obj_str_get_str(name_in)) != 0) {
        raise_errno();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_chdir_obj, os_chdir);

static mp_obj_t os_mkdir(mp_obj_t name_in) {
    errno = 0;
    if (mkdir(mp_obj_str_get_str(name_in), 0777) != 0) {
        raise_errno();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_mkdir_obj, os_mkdir);

static mp_obj_t os_rmdir(mp_obj_t name_in) {
    errno = 0;
    if (rmdir(mp_obj_str_get_str(name_in)) != 0) {
        raise_errno();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_rmdir_obj, os_rmdir);

// What separates the names in a path
#ifdef __panos__
static MP_DEFINE_STR_OBJ(os_sep_obj, ".");
#else
static MP_DEFINE_STR_OBJ(os_sep_obj, "/");
#endif

static const mp_rom_map_elem_t os_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_os) },
    { MP_ROM_QSTR(MP_QSTR_remove), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_unlink), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_rename), MP_ROM_PTR(&os_rename_obj) },
    { MP_ROM_QSTR(MP_QSTR_getenv), MP_ROM_PTR(&os_getenv_obj) },
    { MP_ROM_QSTR(MP_QSTR_system), MP_ROM_PTR(&os_system_obj) },
    { MP_ROM_QSTR(MP_QSTR_listdir), MP_ROM_PTR(&os_listdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_ilistdir), MP_ROM_PTR(&os_ilistdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_stat), MP_ROM_PTR(&os_stat_obj) },
    { MP_ROM_QSTR(MP_QSTR_getcwd), MP_ROM_PTR(&os_getcwd_obj) },
    { MP_ROM_QSTR(MP_QSTR_chdir), MP_ROM_PTR(&os_chdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_mkdir), MP_ROM_PTR(&os_mkdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_rmdir), MP_ROM_PTR(&os_rmdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_sep), MP_ROM_PTR(&os_sep_obj) },
};
static MP_DEFINE_CONST_DICT(os_module_globals, os_module_globals_table);

const mp_obj_module_t panos_module_os = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&os_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_os, panos_module_os);

#endif
