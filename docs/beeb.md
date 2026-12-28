# The beeb module

`beeb` talks to the BBC Micro on the other side of the Tube, for a program that wants its screen, sound or
keyboard. It is in every build of MicroPython for Panos, and not in the host build used for testing.

Python's `print` writes to Panos's standard output, which shows control codes as `[16]` and the like and keeps
its own idea of the cursor. `beeb.vdu` sends bytes to the BBC Micro's VDU drivers unchanged, through Panos's
`rawvdu:` device, as BASIC's `VDU` and `PRINT` would. The OSBYTE and OSWORD calls go through Panos's own
`OSByte` and `OSWord`.

```python
import beeb

beeb.mode(1)
beeb.gcol(0, 2)
beeb.move(100, 100)
beeb.draw(1180, 900)
print(beeb.point(640, 500))     # 2: yellow, in MODE 1's colours
```

Coordinates are BBC graphics units, 1280 across and 1024 up from the bottom left, in every mode.

## The screen

| Function | BASIC | Does |
|---|---|---|
| `vdu(*args)` | `VDU` | sends each argument to the VDU drivers: an int as one byte, a `str`, `bytes` or `bytearray` as all of its bytes. `vdu(22, 1)` is `MODE 1`; `vdu(31, x, y, "text")` prints at a text position |
| `mode(n)` | `MODE n` | changes the screen mode (VDU 22) |
| `mode()` | `MODE` (BASIC V) | the screen mode now (OSBYTE &87) |
| `cls()` | `CLS` | clears the text window (VDU 12) |
| `clg()` | `CLG` | clears the graphics window (VDU 16) |
| `colour(c)` | `COLOUR c` | the text colour; 128 and more for the background (VDU 17) |
| `gcol(action, c)` | `GCOL action, c` | the graphics colour and how it is plotted (VDU 18) |
| `plot(k, x, y)` | `PLOT k, x, y` | any PLOT (VDU 25): 85 is a filled triangle, 69 a point |
| `move(x, y)` | `MOVE x, y` | `plot(4, x, y)` |
| `draw(x, y)` | `DRAW x, y` | `plot(5, x, y)` |
| `point(x, y)` | `POINT(x, y)` | the logical colour at a point, or -1 off the screen (OSWORD 9) |
| `cursor_char()` | none | the character at the text cursor, read off the screen, or `None` if the MOS can't tell which it is (OSBYTE &87) |

`vdu` flushes what it sends at once, so anything `print`ed before it appears before it.

## Sound

| Function | BASIC | Does |
|---|---|---|
| `sound(channel, amplitude, pitch, duration)` | `SOUND` | queues a note (OSWORD 7). `channel` may be `&HSFC`: `0x11` flushes channel 1 and plays at once. `amplitude` -15 to 0 is a volume, 1 to 16 an envelope. `duration` is in twentieths of a second; 255 plays until stopped |
| `envelope(n, t, pi1, pi2, pi3, pn1, pn2, pn3, aa, ad, as_, ar, ala, ald)` | `ENVELOPE` | defines envelope `n` (OSWORD 8). Negative values are allowed, as in BASIC. `as_` is BASIC's `AS`, which is a Python keyword |
| `adval(n)` | `ADVAL(n)` | OSBYTE 128: `adval(-5)` to `adval(-8)` are the free space in the queues of sound channels 0 to 3; `adval(1)` to `adval(4)` the analogue inputs |

A note waits behind those already in its channel's queue, and `sound` waits while the queue is full. A note of
duration 255 never ends, so a program that plays one should flush the channel the next time
(`sound(0x11, ...)`), or stop it with `osbyte(21, 4 + channel)`. `osbyte(210, 1)` turns all sound off, and
`osbyte(210, 0)` on again.

```python
beeb.envelope(1, 1, 0, 0, 0, 0, 0, 0, 63, 0, 0, -63, 126, 126)
beeb.sound(0x11, 1, 89, 40)     # A above middle C, with envelope 1, for two seconds
```

## The keyboard

| Function | BASIC | Does |
|---|---|---|
| `inkey(cs)` | `INKEY(cs)` | waits up to `cs` centiseconds (at most 32767) for a key, and gives its code, or -1 if none came |
| `inkey(-n)` | `INKEY(-n)` | whether the key with internal number `n` is down now, as `True` or `False`: `inkey(-99)` is the space bar |

A program that changes how keys behave, with OSBYTE 4 (the cursor keys), 225 (the function keys) or 229 (ESCAPE),
must put them back before it ends, or Panos is left with them.

## The MOS

| Function | Does |
|---|---|
| `osbyte(a, x=0, y=0)` | any OSBYTE, giving `(x, y)` as they are after it |
| `osword(a, block)` | any OSWORD, with a `bytearray` as its parameter block, which it changes in place |

OSWORD calls cross the Tube with blocks whose sizes Panos must know; 7, 8 and 9 have been tried, through
`sound`, `envelope` and `point`.

## Examples

The installed examples, from `ports/panos/examples`:

| | |
|---|---|
| `lines-py` | text, a box, lines and a filled triangle in MODE 1 |
| `sound-py` | three notes, one with an envelope, and the queue's free space |
| `point-py` | draws, then reads the colours back with `point`, and the mode and a character with `mode()` and `cursor_char()` |
| `logo-py` | the Python logo in outline, a trademark of the Python Software Foundation, used as its policy allows |

`beeb_curves.py`, in the README, is in the repository too. `tools/svg-to-beeb.py` turns an SVG into a program that
draws it in outline with `vdu`, which is how `logo-py` was made.
