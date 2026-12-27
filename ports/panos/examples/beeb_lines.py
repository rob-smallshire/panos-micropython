# Draws on the BBC Micro's screen with the beeb module: MODE 1, coloured text, a box, lines and a filled triangle.
# On Panos: micropy beeb_lines-py
import beeb

beeb.mode(1)
beeb.colour(1)
beeb.vdu(31, 2, 1, "Hello from MicroPython")
beeb.colour(2)
beeb.vdu(31, 2, 3, "on the 32016")

beeb.gcol(0, 3)
beeb.move(100, 100)
for x, y in ((1180, 100), (1180, 700), (100, 700), (100, 100)):
    beeb.draw(x, y)

beeb.gcol(0, 1)
for i in range(0, 600, 50):
    beeb.move(100 + i, 100)
    beeb.draw(1180, 100 + i)
beeb.plot(85, 640, 400)   # a triangle, from the last two points to this one

column, row = beeb.osbyte(134)
beeb.vdu(31, 0, 30)
print("The text cursor was at column", column, "row", row)
