# POINT as in BBC BASIC, through the beeb module: the logical colour at a point, or -1 off the screen. And the
# screen mode and the character at the text cursor, which OSBYTE &87 reads.
import beeb

beeb.mode(1)
beeb.gcol(0, 1)                         # red
beeb.move(100, 100)
beeb.draw(1100, 100)                    # a line along y = 100
beeb.gcol(0, 2)                         # yellow: a filled triangle
beeb.move(400, 500)
beeb.move(800, 500)
beeb.plot(85, 600, 900)
beeb.vdu(31, 10, 2, "Hello", 31, 11, 2)  # "Hello" at column 10 of row 2, then the cursor back on its "e"
under_cursor = beeb.cursor_char()
beeb.vdu(31, 0, 4)
print("mode", beeb.mode(), "and under the cursor", repr(under_cursor))
for x, y in ((600, 100), (600, 300), (600, 600), (1279, 1023), (1280, 500), (-4, 500)):
    print("POINT(" + str(x) + ", " + str(y) + ") = " + str(beeb.point(x, y)))   # no %: the minimal build lacks it
