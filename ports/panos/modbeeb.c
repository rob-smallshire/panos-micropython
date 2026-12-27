// The beeb module: the BBC Micro on the other side of the Tube, for a program that wants more than Panos's stdout.
//
//   beeb.vdu(22, 1, "text", b"\x1f\x05\x06")   bytes to the VDU drivers, as BASIC's VDU and PRINT would send them
//   beeb.osbyte(a, x=0, y=0) -> (x, y)          any OSBYTE of the host's MOS
//   beeb.osword(a, block)                       any OSWORD, with a bytearray as its parameter block
//   beeb.mode() -> n                            the screen mode: OSBYTE &87, as BASIC V's MODE function
//   beeb.cursor_char() -> str or None           the character at the text cursor: OSBYTE &87; None if the MOS can't
//                                               tell which it is
//   beeb.mode(n), cls(), clg(), colour(c), gcol(action, c), plot(k, x, y), move(x, y), draw(x, y)
//   beeb.inkey(cs) -> key or -1                 BASIC's INKEY: a key within cs centiseconds; inkey(-n) asks
//                                               whether the key of internal number n is down, True or False
//   beeb.sound(channel, amplitude, pitch, duration)                    BASIC's SOUND: OSWORD 7
//   beeb.envelope(n, t, pi1, pi2, pi3, pn1, pn2, pn3, aa, ad, as_, ar, ala, ald)  BASIC's ENVELOPE: OSWORD 8
//   beeb.point(x, y) -> colour or -1             BASIC's POINT: OSWORD 9
//   beeb.adval(n) -> int                        BASIC's ADVAL: OSBYTE 128; adval(-6) is the free space in the queue
//                                               of sound channel 1, as BASIC has it
//   beeb.sprites                                sprites drawn by the host, when built with panos-beeb-host
//                                               (modbeebsprites.c)
//
// VDU bytes go to Panos's rawvdu: device, which passes every byte on (acorn-32016-notes panos/screen.md); stdout,
// which print() uses, shows control codes as [16] and the like instead. OSBYTE and OSWORD go through Panos's
// OSByte and OSWord (panos/calling-panos-from-c.md). A program that changes OSBYTE 4, 225 or 229 must put them
// back before it ends (panos/keyboard.md).

#include <stdio.h>

#include "py/runtime.h"
#include "py/mperrno.h"

#if defined(__panos__) && MICROPY_PY_BEEB

#include <panos.h>

static FILE *vdu_stream;

static void vdu_write(const void *data, size_t length) {
    if (vdu_stream == NULL) {
        vdu_stream = fopen("rawvdu:", "w");
        if (vdu_stream == NULL) {
            mp_raise_OSError(MP_EIO);
        }
    }
    fwrite(data, 1, length, vdu_stream);
}

static void vdu_flush(void) {
    if (vdu_stream != NULL) {
        fflush(vdu_stream);
    }
}

static void vdu_byte(mp_int_t value) {
    unsigned char byte = value & 0xff;
    vdu_write(&byte, 1);
}

// A coordinate, as VDU takes it: low byte, then high
static void vdu_word(mp_int_t value) {
    vdu_byte(value);
    vdu_byte(value >> 8);
}

// vdu(*args): an int is one byte; a str, bytes or bytearray is all of its bytes
static mp_obj_t beeb_vdu(size_t n_args, const mp_obj_t *args) {
    for (size_t i = 0; i < n_args; i++) {
        if (mp_obj_is_int(args[i])) {
            vdu_byte(mp_obj_get_int(args[i]));
        } else {
            mp_buffer_info_t buffer;
            mp_get_buffer_raise(args[i], &buffer, MP_BUFFER_READ);
            vdu_write(buffer.buf, buffer.len);
        }
    }
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(beeb_vdu_obj, 0, beeb_vdu);

static void osbyte(mp_int_t a, mp_int_t x, mp_int_t y, unsigned *x_out, unsigned *y_out) {
    vdu_flush();
    int carry;
    if (OSByte(x_out, y_out, &carry, a & 0xff, x & 0xff, y & 0xff) < 0) {
        mp_raise_OSError(MP_EIO);
    }
}

static mp_obj_t beeb_osbyte(size_t n_args, const mp_obj_t *args) {
    unsigned x, y;
    osbyte(mp_obj_get_int(args[0]), n_args > 1 ? mp_obj_get_int(args[1]) : 0,
        n_args > 2 ? mp_obj_get_int(args[2]) : 0, &x, &y);
    mp_obj_t result[2] = { MP_OBJ_NEW_SMALL_INT(x & 0xff), MP_OBJ_NEW_SMALL_INT(y & 0xff) };
    return mp_obj_new_tuple(2, result);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beeb_osbyte_obj, 1, 3, beeb_osbyte);

static mp_obj_t beeb_osword(mp_obj_t a_in, mp_obj_t block_in) {
    mp_buffer_info_t block;
    mp_get_buffer_raise(block_in, &block, MP_BUFFER_RW);
    vdu_flush();
    if (OSWord(mp_obj_get_int(a_in) & 0xff, block.buf) < 0) {
        mp_raise_OSError(MP_EIO);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(beeb_osword_obj, beeb_osword);

// mode(): OSBYTE &87, which gives the screen mode in Y. mode(n): VDU 22, n.
static mp_obj_t beeb_mode(size_t n_args, const mp_obj_t *args) {
    if (n_args == 0) {
        unsigned x, y;
        osbyte(0x87, 0, 0, &x, &y);
        return MP_OBJ_NEW_SMALL_INT(y & 0xff);
    }
    vdu_byte(22);
    vdu_byte(mp_obj_get_int(args[0]));
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beeb_mode_obj, 0, 1, beeb_mode);

// cursor_char(): OSBYTE &87, which reads the character at the text cursor off the screen into X, or 0 if it can't
// recognise it.
static mp_obj_t beeb_cursor_char(void) {
    unsigned x, y;
    osbyte(0x87, 0, 0, &x, &y);
    if ((x & 0xff) == 0) {
        return mp_const_none;
    }
    char c = x & 0xff;
    return mp_obj_new_str(&c, 1);
}
static MP_DEFINE_CONST_FUN_OBJ_0(beeb_cursor_char_obj, beeb_cursor_char);

static mp_obj_t beeb_cls(void) {
    vdu_byte(12);
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(beeb_cls_obj, beeb_cls);

static mp_obj_t beeb_clg(void) {
    vdu_byte(16);
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(beeb_clg_obj, beeb_clg);

static mp_obj_t beeb_colour(mp_obj_t colour_in) {
    vdu_byte(17);
    vdu_byte(mp_obj_get_int(colour_in));
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(beeb_colour_obj, beeb_colour);

static mp_obj_t beeb_gcol(mp_obj_t action_in, mp_obj_t colour_in) {
    vdu_byte(18);
    vdu_byte(mp_obj_get_int(action_in));
    vdu_byte(mp_obj_get_int(colour_in));
    vdu_flush();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(beeb_gcol_obj, beeb_gcol);

static void plot(mp_int_t k, mp_obj_t x_in, mp_obj_t y_in) {
    vdu_byte(25);
    vdu_byte(k);
    vdu_word(mp_obj_get_int(x_in));
    vdu_word(mp_obj_get_int(y_in));
    vdu_flush();
}

static mp_obj_t beeb_plot(mp_obj_t k_in, mp_obj_t x_in, mp_obj_t y_in) {
    plot(mp_obj_get_int(k_in), x_in, y_in);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(beeb_plot_obj, beeb_plot);

static mp_obj_t beeb_move(mp_obj_t x_in, mp_obj_t y_in) {
    plot(4, x_in, y_in);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(beeb_move_obj, beeb_move);

static mp_obj_t beeb_draw(mp_obj_t x_in, mp_obj_t y_in) {
    plot(5, x_in, y_in);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(beeb_draw_obj, beeb_draw);

// inkey(cs): OSBYTE 129. With cs >= 0, a key within cs centiseconds (at most 32767), or -1. With cs < 0, whether
// the key that BASIC calls INKEY(cs) is down now, as True or False.
static mp_obj_t beeb_inkey(mp_obj_t time_in) {
    mp_int_t time = mp_obj_get_int(time_in);
    unsigned x, y;
    if (time < 0) {
        osbyte(129, time & 0xff, 0xff, &x, &y);
        return mp_obj_new_bool((x & 0xff) == 0xff);
    }
    if (time > 0x7fff) {
        time = 0x7fff;
    }
    osbyte(129, time & 0xff, time >> 8, &x, &y);
    if ((y & 0xff) != 0) {
        return MP_OBJ_NEW_SMALL_INT(-1);
    }
    return MP_OBJ_NEW_SMALL_INT(x & 0xff);
}
static MP_DEFINE_CONST_FUN_OBJ_1(beeb_inkey_obj, beeb_inkey);

// sound(channel, amplitude, pitch, duration): OSWORD 7, whose block is the four as 16-bit words, low byte first. As
// in BASIC, channel can be &HSFC (hold, synchronise, flush, channel), and amplitude -15 to 0 is a volume, 1 to 16 an
// envelope.
static mp_obj_t beeb_sound(size_t n_args, const mp_obj_t *args) {
    unsigned char block[8];
    for (size_t i = 0; i < 4; i++) {
        mp_int_t value = mp_obj_get_int(args[i]);
        block[2 * i] = value & 0xff;
        block[2 * i + 1] = (value >> 8) & 0xff;
    }
    vdu_flush();
    if (OSWord(7, block) < 0) {
        mp_raise_OSError(MP_EIO);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beeb_sound_obj, 4, 4, beeb_sound);

// envelope(n, t, pi1, pi2, pi3, pn1, pn2, pn3, aa, ad, as_, ar, ala, ald): OSWORD 8, whose block is the fourteen as
// bytes. Negative values, such as a falling pitch or amplitude, go as their two's complement, as in BASIC.
static mp_obj_t beeb_envelope(size_t n_args, const mp_obj_t *args) {
    unsigned char block[14];
    for (size_t i = 0; i < 14; i++) {
        block[i] = mp_obj_get_int(args[i]) & 0xff;
    }
    vdu_flush();
    if (OSWord(8, block) < 0) {
        mp_raise_OSError(MP_EIO);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beeb_envelope_obj, 14, 14, beeb_envelope);

// point(x, y): OSWORD 9. Its block is x and y as 16-bit words, low byte first, and the MOS puts the logical colour
// of that point in the fifth byte, or 255 if it is off the screen, which BASIC's POINT gives as -1.
static mp_obj_t beeb_point(mp_obj_t x_in, mp_obj_t y_in) {
    mp_int_t x = mp_obj_get_int(x_in), y = mp_obj_get_int(y_in);
    unsigned char block[5] = { x & 0xff, (x >> 8) & 0xff, y & 0xff, (y >> 8) & 0xff, 0 };
    vdu_flush();
    if (OSWord(9, block) < 0) {
        mp_raise_OSError(MP_EIO);
    }
    return MP_OBJ_NEW_SMALL_INT(block[4] == 0xff ? -1 : block[4]);
}
static MP_DEFINE_CONST_FUN_OBJ_2(beeb_point_obj, beeb_point);

// adval(n): OSBYTE 128 with X = n, giving X + 256 * Y. For n from -1 to -9, the number of bytes in an input buffer or
// the free space in an output buffer: -5 to -8 are the queues of sound channels 0 to 3.
static mp_obj_t beeb_adval(mp_obj_t n_in) {
    unsigned x, y;
    osbyte(128, mp_obj_get_int(n_in) & 0xff, 0, &x, &y);
    return MP_OBJ_NEW_SMALL_INT((x & 0xff) | (y & 0xff) << 8);
}
static MP_DEFINE_CONST_FUN_OBJ_1(beeb_adval_obj, beeb_adval);

#if MICROPY_PY_BEEB_SPRITES
extern const mp_obj_module_t beeb_sprites_module;  // modbeebsprites.c
#endif

static const mp_rom_map_elem_t beeb_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_beeb) },
    { MP_ROM_QSTR(MP_QSTR_vdu), MP_ROM_PTR(&beeb_vdu_obj) },
    { MP_ROM_QSTR(MP_QSTR_osbyte), MP_ROM_PTR(&beeb_osbyte_obj) },
    { MP_ROM_QSTR(MP_QSTR_osword), MP_ROM_PTR(&beeb_osword_obj) },
    { MP_ROM_QSTR(MP_QSTR_mode), MP_ROM_PTR(&beeb_mode_obj) },
    { MP_ROM_QSTR(MP_QSTR_cls), MP_ROM_PTR(&beeb_cls_obj) },
    { MP_ROM_QSTR(MP_QSTR_clg), MP_ROM_PTR(&beeb_clg_obj) },
    { MP_ROM_QSTR(MP_QSTR_colour), MP_ROM_PTR(&beeb_colour_obj) },
    { MP_ROM_QSTR(MP_QSTR_gcol), MP_ROM_PTR(&beeb_gcol_obj) },
    { MP_ROM_QSTR(MP_QSTR_plot), MP_ROM_PTR(&beeb_plot_obj) },
    { MP_ROM_QSTR(MP_QSTR_move), MP_ROM_PTR(&beeb_move_obj) },
    { MP_ROM_QSTR(MP_QSTR_draw), MP_ROM_PTR(&beeb_draw_obj) },
    { MP_ROM_QSTR(MP_QSTR_inkey), MP_ROM_PTR(&beeb_inkey_obj) },
    { MP_ROM_QSTR(MP_QSTR_sound), MP_ROM_PTR(&beeb_sound_obj) },
    { MP_ROM_QSTR(MP_QSTR_envelope), MP_ROM_PTR(&beeb_envelope_obj) },
    { MP_ROM_QSTR(MP_QSTR_adval), MP_ROM_PTR(&beeb_adval_obj) },
    { MP_ROM_QSTR(MP_QSTR_point), MP_ROM_PTR(&beeb_point_obj) },
    { MP_ROM_QSTR(MP_QSTR_cursor_char), MP_ROM_PTR(&beeb_cursor_char_obj) },
    #if MICROPY_PY_BEEB_SPRITES
    { MP_ROM_QSTR(MP_QSTR_sprites), MP_ROM_PTR(&beeb_sprites_module) },
    #endif
};
static MP_DEFINE_CONST_DICT(beeb_module_globals, beeb_module_globals_table);

const mp_obj_module_t beeb_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&beeb_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_beeb, beeb_module);

#endif
