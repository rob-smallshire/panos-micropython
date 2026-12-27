// beeb.sprites: sprites and bullets drawn by the host's 6502, from panos-beeb-host's beebsprites library. Built in
// when the port is made with BEEB_HOST_DIRPATH naming a copy of panos-beeb-host; it needs a B+, for its private RAM,
// in the shadow MODE 1 (beeb.mode(129)).
//
//   sprites.open()                              put the drawing code in the host
//   sprites.screen()                            after anything that moves the screen: a mode change, or scrolling
//   sprites.picture(n, rows)                    picture n, 0 to 15, from 12 strings of 12 characters: '.' clear,
//                                               'p' the sprite's ink, 'o' its contrast ink
//   sprites.turn(rows) -> rows                  the picture turned a quarter anticlockwise
//   sprites.colours(sprite, ink, contrast)
//   sprites.start(), sprites.stop()             the host moving and drawing them at each vertical sync, and not
//   sprites.rate(fields)                        a frame every 1, 2 (the default) or 3 fields
//   sprites.target(moves, tick=False)           moves: (sprite, x, y, picture[, fields[, flags]]) each; fields 0
//                                               (the default) for the number predicted; tick if these begin a tick
//                                               of the simulation
//   sprites.bullets(moves)                      the same, for bullets 0 to 23, with the colour, 0 to 3, as picture
//   sprites.fire(shots)                         shots: (bullet, x, y, colour, dx, dy) each, dx and dy in sixteenths
//                                               of a pixel a field; the bullet flies on until stopped or it leaves
//   sprites.area(left, top, right, bottom)      where bullets may fly
//   sprites.status() -> (fields, skipped, late, predicted, last_interval, frame_time, longest, deferred, clock)
//   sprites.forget()                            after clearing the screen: nothing is drawn now
//   sprites.HIDDEN, sprites.JUMP, sprites.VANISH   flags for a move: take it off, put it there at once, take it
//                                               off when it gets there
//
// A sequence of moves is sent to the host in one call: give a tick's moves together. Range errors raise
// ValueError; failures to reach the host, OSError.

#include "py/runtime.h"
#include "py/objstr.h"

#if defined(__panos__) && MICROPY_PY_BEEB_SPRITES

#include "beebsprites.h"

#define FLAG_HIDDEN 1
#define FLAG_JUMP 2
#define FLAG_VANISH 4

static void check(int status) {
    if (status == BS_ERANGE) {
        mp_raise_ValueError(MP_ERROR_TEXT("out of range"));
    }
    if (status == BS_ENOPRIVATE) {
        mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("no private RAM: not a B+"));
    }
    if (status < 0) {
        mp_raise_OSError(-status);
    }
}

static mp_obj_t sprites_open(void) {
    check(bh_open());
    check(bs_open());
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_open_obj, sprites_open);

static mp_obj_t sprites_screen(void) {
    check(bs_screen());
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_screen_obj, sprites_screen);

static mp_obj_t sprites_forget(void) {
    check(bs_forget());
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_forget_obj, sprites_forget);

// The 12 rows of a picture, as C strings of 12 characters
static void get_rows(mp_obj_t rows_in, const char *rows[BS_SIZE]) {
    size_t n, length;
    mp_obj_t *items;
    int i;
    mp_obj_get_array(rows_in, &n, &items);
    if (n != BS_SIZE) {
        mp_raise_ValueError(MP_ERROR_TEXT("a picture is 12 rows"));
    }
    for (i = 0; i < BS_SIZE; i++) {
        rows[i] = mp_obj_str_get_data(items[i], &length);
        if (length != BS_SIZE) {
            mp_raise_ValueError(MP_ERROR_TEXT("a row is 12 characters"));
        }
    }
}

static mp_obj_t sprites_picture(mp_obj_t n_in, mp_obj_t rows_in) {
    const char *rows[BS_SIZE];
    get_rows(rows_in, rows);
    check(bs_picture(mp_obj_get_int(n_in), rows));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprites_picture_obj, sprites_picture);

static mp_obj_t sprites_turn(mp_obj_t rows_in) {
    const char *rows[BS_SIZE];
    static char turned_rows[BS_SIZE][BS_SIZE + 1];
    char *turned[BS_SIZE];
    mp_obj_t result[BS_SIZE];
    int i;
    get_rows(rows_in, rows);
    for (i = 0; i < BS_SIZE; i++) {
        turned[i] = turned_rows[i];
    }
    bs_turn(turned, rows);
    for (i = 0; i < BS_SIZE; i++) {
        result[i] = mp_obj_new_str(turned_rows[i], BS_SIZE);
    }
    return mp_obj_new_list(BS_SIZE, result);
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprites_turn_obj, sprites_turn);

static mp_obj_t sprites_colours(mp_obj_t sprite_in, mp_obj_t ink_in, mp_obj_t contrast_in) {
    check(bs_colours(mp_obj_get_int(sprite_in), mp_obj_get_int(ink_in), mp_obj_get_int(contrast_in)));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(sprites_colours_obj, sprites_colours);

static mp_obj_t sprites_start(void) {
    check(bs_start());
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_start_obj, sprites_start);

static mp_obj_t sprites_stop(void) {
    bs_stop();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_stop_obj, sprites_stop);

static mp_obj_t sprites_rate(mp_obj_t fields_in) {
    check(bs_rate(mp_obj_get_int(fields_in)));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprites_rate_obj, sprites_rate);

// Moves from a sequence of tuples, sent in batches as large as the library takes at once
#define BATCH BS_BULLETS
static int send_moves(mp_obj_t moves_in, int flags, int bullets) {
    static struct bs_target batch[BATCH];
    mp_obj_t iterable = mp_getiter(moves_in, NULL);
    mp_obj_t item;
    size_t n;
    mp_obj_t *fields;
    int count = 0, first = 1, move_flags;
    struct bs_target *target;
    while ((item = mp_iternext(iterable)) != MP_OBJ_STOP_ITERATION) {
        mp_obj_get_array(item, &n, &fields);
        if (n < 4 || n > 6) {
            mp_raise_ValueError(MP_ERROR_TEXT("a move is (sprite, x, y, picture[, fields[, flags]])"));
        }
        target = &batch[count];
        target->sprite = mp_obj_get_int(fields[0]);
        target->x = mp_obj_get_int(fields[1]);
        target->y = mp_obj_get_int(fields[2]);
        target->picture = mp_obj_get_int(fields[3]);
        target->fields = n > 4 ? mp_obj_get_int(fields[4]) : 0;
        move_flags = n > 5 ? mp_obj_get_int(fields[5]) : 0;
        target->hidden = (move_flags & FLAG_HIDDEN) != 0;
        target->jump = (move_flags & FLAG_JUMP) != 0;
        target->vanish = (move_flags & FLAG_VANISH) != 0;
        if (++count == BATCH) {
            check(bullets ? bs_bullets(batch, count, 0) : bs_target(batch, count, first ? flags : 0));
            count = 0;
            first = 0;
        }
    }
    if (count > 0 || first) {
        check(bullets ? bs_bullets(batch, count, 0) : bs_target(batch, count, first ? flags : 0));
    }
    return 0;
}

static mp_obj_t sprites_target(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_moves, ARG_tick };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_moves, MP_ARG_REQUIRED | MP_ARG_OBJ, {.u_obj = MP_OBJ_NULL} },
        { MP_QSTR_tick, MP_ARG_BOOL, {.u_bool = false} },
    };
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, pos_args, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);
    send_moves(args[ARG_moves].u_obj, args[ARG_tick].u_bool ? BS_TICK : 0, 0);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(sprites_target_obj, 1, sprites_target);

static mp_obj_t sprites_bullets(mp_obj_t moves_in) {
    send_moves(moves_in, 0, 1);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprites_bullets_obj, sprites_bullets);

#define FIRE_BATCH 15
static mp_obj_t sprites_fire(mp_obj_t shots_in) {
    static struct bs_shot batch[FIRE_BATCH];
    mp_obj_t iterable = mp_getiter(shots_in, NULL);
    mp_obj_t item;
    size_t n;
    mp_obj_t *fields;
    int count = 0;
    struct bs_shot *shot;
    while ((item = mp_iternext(iterable)) != MP_OBJ_STOP_ITERATION) {
        mp_obj_get_array(item, &n, &fields);
        if (n != 6) {
            mp_raise_ValueError(MP_ERROR_TEXT("a shot is (bullet, x, y, colour, dx, dy)"));
        }
        shot = &batch[count];
        shot->bullet = mp_obj_get_int(fields[0]);
        shot->x = mp_obj_get_int(fields[1]);
        shot->y = mp_obj_get_int(fields[2]);
        shot->colour = mp_obj_get_int(fields[3]);
        shot->dx = mp_obj_get_int(fields[4]);
        shot->dy = mp_obj_get_int(fields[5]);
        if (++count == FIRE_BATCH) {
            check(bs_fire(batch, count));
            count = 0;
        }
    }
    if (count > 0) {
        check(bs_fire(batch, count));
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprites_fire_obj, sprites_fire);

static mp_obj_t sprites_area(size_t n_args, const mp_obj_t *args) {
    (void)n_args;
    check(bs_area(mp_obj_get_int(args[0]), mp_obj_get_int(args[1]), mp_obj_get_int(args[2]),
                  mp_obj_get_int(args[3])));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprites_area_obj, 4, 4, sprites_area);

static mp_obj_t sprites_status(void) {
    struct bs_status status;
    mp_obj_t items[9];
    check(bs_status(&status));
    items[0] = mp_obj_new_int(status.fields);
    items[1] = mp_obj_new_int(status.skipped);
    items[2] = mp_obj_new_int(status.overruns);
    items[3] = mp_obj_new_int(status.predicted);
    items[4] = mp_obj_new_int(status.last_interval);
    items[5] = mp_obj_new_int(status.field_time);
    items[6] = mp_obj_new_int(status.field_longest);
    items[7] = mp_obj_new_int(status.deferred);
    items[8] = mp_obj_new_int(status.clock);
    return mp_obj_new_tuple(9, items);
}
static MP_DEFINE_CONST_FUN_OBJ_0(sprites_status_obj, sprites_status);

static const mp_rom_map_elem_t sprites_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_sprites) },
    { MP_ROM_QSTR(MP_QSTR_open), MP_ROM_PTR(&sprites_open_obj) },
    { MP_ROM_QSTR(MP_QSTR_screen), MP_ROM_PTR(&sprites_screen_obj) },
    { MP_ROM_QSTR(MP_QSTR_forget), MP_ROM_PTR(&sprites_forget_obj) },
    { MP_ROM_QSTR(MP_QSTR_picture), MP_ROM_PTR(&sprites_picture_obj) },
    { MP_ROM_QSTR(MP_QSTR_turn), MP_ROM_PTR(&sprites_turn_obj) },
    { MP_ROM_QSTR(MP_QSTR_colours), MP_ROM_PTR(&sprites_colours_obj) },
    { MP_ROM_QSTR(MP_QSTR_start), MP_ROM_PTR(&sprites_start_obj) },
    { MP_ROM_QSTR(MP_QSTR_stop), MP_ROM_PTR(&sprites_stop_obj) },
    { MP_ROM_QSTR(MP_QSTR_rate), MP_ROM_PTR(&sprites_rate_obj) },
    { MP_ROM_QSTR(MP_QSTR_target), MP_ROM_PTR(&sprites_target_obj) },
    { MP_ROM_QSTR(MP_QSTR_bullets), MP_ROM_PTR(&sprites_bullets_obj) },
    { MP_ROM_QSTR(MP_QSTR_fire), MP_ROM_PTR(&sprites_fire_obj) },
    { MP_ROM_QSTR(MP_QSTR_area), MP_ROM_PTR(&sprites_area_obj) },
    { MP_ROM_QSTR(MP_QSTR_status), MP_ROM_PTR(&sprites_status_obj) },
    { MP_ROM_QSTR(MP_QSTR_HIDDEN), MP_ROM_INT(FLAG_HIDDEN) },
    { MP_ROM_QSTR(MP_QSTR_JUMP), MP_ROM_INT(FLAG_JUMP) },
    { MP_ROM_QSTR(MP_QSTR_VANISH), MP_ROM_INT(FLAG_VANISH) },
    { MP_ROM_QSTR(MP_QSTR_SPRITES), MP_ROM_INT(BS_SPRITES) },
    { MP_ROM_QSTR(MP_QSTR_BULLETS), MP_ROM_INT(BS_BULLETS) },
    { MP_ROM_QSTR(MP_QSTR_PICTURES), MP_ROM_INT(BS_PICTURES) },
};
static MP_DEFINE_CONST_DICT(sprites_module_globals, sprites_module_globals_table);

const mp_obj_module_t beeb_sprites_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&sprites_module_globals,
};

#endif
