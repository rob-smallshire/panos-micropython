# beeb.sprites: eight robots circling, firing as they go, moved and drawn by the host's 6502 at 25 frames a second
# while this program only says, a few times a second, where each should be next. Needs a B+ (for its private RAM)
# and MicroPython built with panos-beeb-host (make BEEB_HOST_DIRPATH=...).

import beeb
from beeb import sprites

ROBOT = [            # facing east: tracks above and below, a turret, a gun
    "............",
    ".pppppppp...",
    ".poooooop...",
    ".pppppppp...",
    "..pooooop...",
    "..poppoooooo",
    "..poppoooooo",
    "..pooooop...",
    ".pppppppp...",
    ".poooooop...",
    ".pppppppp...",
    "............",
]

# 24 * cos and 24 * sin of a sixteenth of a turn, from east, anticlockwise
COS = [24, 22, 17, 9, 0, -9, -17, -22, -24, -22, -17, -9, 0, 9, 17, 22]
SIN = [0, 9, 17, 22, 24, 22, 17, 9, 0, -9, -17, -22, -24, -22, -17, -9]

ARENA_LINES = 224    # above a text window of the bottom 4 rows
TICK = 6             # fields between ticks of the "simulation"


def arena():
    beeb.mode(129)
    beeb.vdu(28, 0, 31, 39, 28)      # text window: the bottom 4 rows
    for i, colour in enumerate((0, 1, 2, 3)):
        beeb.gcol(0, colour)
        x0, x1 = i * 320, i * 320 + 316
        beeb.move(x0, 1023)
        beeb.move(x1, 1023)
        beeb.plot(85, x0, 1024 - ARENA_LINES * 4)
        beeb.plot(85, x1, 1024 - ARENA_LINES * 4)


def wait_until(field):
    while (sprites.status()[0] - field) & 0xFFFF > 0x8000:
        pass


def main():
    arena()
    sprites.open()
    rows = ROBOT
    for facing in range(4):          # east, north, west, south
        sprites.picture(facing, rows)
        rows = sprites.turn(rows)
    for robot in range(8):
        sprites.colours(robot, 1 + robot % 3, 0 if robot < 4 else 3)
    sprites.area(0, 0, 318, ARENA_LINES - 2)
    sprites.start()

    phase = [robot * 5 for robot in range(8)]
    shots = 0
    field = sprites.status()[0]
    for tick in range(60):
        moves = []
        fire = []
        for robot in range(8):
            phase[robot] = (phase[robot] + 1) % 16
            k = phase[robot]
            cx, cy = 40 + 80 * (robot % 4), 56 + 112 * (robot // 4)
            x, y = cx - 6 + COS[k], cy - 6 - SIN[k]
            facing = ((k + 2) // 4 + 1) % 4          # the way it goes: a quarter turn on from where it is
            moves.append((robot, x, y, facing))
            if (tick + robot) % 8 == 0:              # fire outwards, from the middle of the robot
                dx, dy = COS[k] * 2, -SIN[k] * 2     # sixteenths of a pixel a field: 3 pixels a field
                fire.append((shots % sprites.BULLETS, x + 5, y + 5, 3 - robot % 3, dx, dy))
                shots += 1
        sprites.target(moves, tick=True)
        if fire:
            sprites.fire(fire)
        field += TICK
        wait_until(field)

    status = sprites.status()
    print("fields", status[0], "late", status[2], "deferred", status[7])
    print("predicted %d.%02d fields a tick" % (status[3] // 16, status[3] % 16 * 100 // 16))
    print("shots", shots)
    sprites.stop()


main()
