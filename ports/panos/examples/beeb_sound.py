# SOUND and ENVELOPE as in BBC BASIC, through the beeb module.
import beeb

# Envelope 1: no change of pitch; attack to 126 at 63 a step, sustain there
beeb.envelope(1, 1, 0, 0, 0, 0, 0, 0, 63, 0, 0, -63, 126, 126)

# Channel &1n flushes channel n first, as in BASIC: without it a note would wait behind one still playing from an
# earlier run, and once the queue was full, sound() would wait for ever behind a note of duration 255.
beeb.sound(0x11, -15, 53, 255)  # middle C at full volume, until stopped
beeb.sound(0x12, 1, 89, 255)    # A above, with envelope 1
beeb.sound(0x13, -8, 101, 200)  # C an octave up at half volume, for 10 seconds
for i in range(2):              # and two more, which wait in channel 3's queue
    beeb.sound(3, -8, 101, 200)
print("free in queue 3:", beeb.adval(-8))
