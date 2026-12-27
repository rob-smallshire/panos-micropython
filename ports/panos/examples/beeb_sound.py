# SOUND and ENVELOPE as in BBC BASIC, through the beeb module.
import beeb

# Envelope 1: no change of pitch; attack to 126 at 63 a step, sustain there
beeb.envelope(1, 1, 0, 0, 0, 0, 0, 0, 63, 0, 0, -63, 126, 126)

beeb.sound(1, -15, 53, 255)     # middle C at full volume, until stopped
beeb.sound(2, 1, 89, 255)       # A above, with envelope 1
for i in range(3):              # one C an octave up at half volume plays, and two wait in channel 3's queue
    beeb.sound(3, -8, 101, 200)
print("free in queue 3:", beeb.adval(-8))
