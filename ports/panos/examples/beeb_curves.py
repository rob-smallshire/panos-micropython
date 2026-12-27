# Curves of straight lines in MODE 1, with the beeb module. Integers only, so it runs in every build.
import beeb

beeb.mode(1)                            # 320 x 256 in four colours: black, red, yellow, white
beeb.vdu(23, 1, 0, 0, 0, 0, 0, 0, 0, 0) # hide the text cursor
for i in range(0, 1024, 32):
    j = i * 5 // 4                      # the same step along the 1280 units of the width
    beeb.gcol(0, 1)
    beeb.move(0, 1023 - i)
    beeb.draw(j, 0)                     # red: from the left edge to the bottom
    beeb.gcol(0, 2)
    beeb.move(j, 1023)
    beeb.draw(1279, 1023 - i)           # yellow: from the top to the right edge
beeb.colour(3)
beeb.vdu(31, 14, 16, "MicroPython")     # white text at column 14, row 16
beeb.vdu(23, 1, 1, 0, 0, 0, 0, 0, 0, 0) # the cursor back
beeb.vdu(31, 0, 31)
