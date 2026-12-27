MICROPYTHON for Panos on the Acorn 32016 Second Processor
Version @VERSION@: MicroPython @MPVERSION@, release @RELEASE@ of the port

Python 3 for small machines. Four builds, each its own program, all of
them needing 1 Mbyte of 32016 memory:

micropy     the extra build, @SIZE_extra@ KB: floats in double precision,
            integers of any size, files, json, re, struct, random,
            collections, array, binascii, hashlib, deflate, framebuf,
            asyncio, cmath and more
mpfloat     the float build, @SIZE_float@ KB: MicroPython's core features,
            floats in double precision, integers of any size and files
mpcore      the core build, @SIZE_core@ KB: as mpfloat, without floats
mpminimal   the minimal build, @SIZE_minimal@ KB: the language alone, with
            no floats, files, big integers or % formatting

In the directory that holds them:

   micropy              the REPL; CTRL-D leaves it
   micropy lines-py     runs a script; so do sound-py and point-py

At the >>> prompt the cursor keys edit the line: left and right move
along it, up and down bring back the last eight lines. ESCAPE abandons
the line.

Starting takes 10 to 16 seconds at 6 MHz, loading the program. Files
have Panos names: open("notes-txt", "w") is notes in the directory
_txt on ADFS or a file server. The os module has remove, rename,
getenv and system; there is no listdir.

Every build has the beeb module, for the BBC Micro itself:
beeb.vdu(...)    bytes to the screen, as BASIC's VDU; print shows
                 control codes as [16] and the like instead
beeb.mode(n), cls(), clg(), colour(c), gcol(a, c), move(x, y),
draw(x, y), plot(k, x, y), point(x, y), sound(c, a, p, d),
envelope(...), inkey(t), adval(n): as in BASIC; mode() reads the mode
beeb.cursor_char()          the character at the text cursor
beeb.osbyte(a, x, y), beeb.osword(a, block)    any OSBYTE or OSWORD

lines-py    draws in MODE 1
sound-py    plays three notes
point-py    reads back colours with POINT
logo-py     draws the Python logo, a trademark of the Python Software
            Foundation, used as its policy allows

MicroPython by Damien George and others. Panos port by Dr Robert
Smallshire and Claude Opus, 2026, compiled with PCC.
