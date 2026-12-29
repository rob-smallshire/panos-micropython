<!-- Made from README.md.j2 by tools/generate_readme.py: edit that, not this. -->
# MicroPython for Acorn Panos

![MicroPython's REPL at the Panos prompt](docs/images/repl.png)

Python 3 on the BBC Micro with Acorn's 32016 Second Processor, under Panos 1.40:
[MicroPython](https://micropython.org) 1.29.0, compiled with
[PCC for Panos](https://github.com/rob-smallshire/panos-pcc-ns32k), with integers of any size, floats in double
precision, files, `json`, `re` and more, and a `beeb` module for the BBC Micro's screen, sound and keyboard.

It has been developed and tested in the [Beebium](https://pypi.org/project/beebium/) emulator, and not yet tried on
a real machine.

## Quick start

You need a 32016 Second Processor with 1 MB, Panos on a hard disc, and a disc drive. Download the three floppies of
the extra build from the [latest release](https://github.com/rob-smallshire/panos-micropython/releases/latest):
`micropython-1_29_0-1-extra-1.ssd`, `micropython-1_29_0-1-extra-2.ssd`, `micropython-1_29_0-1-extra-3.ssd`.
Put the first in drive 0 and type at the Panos prompt:

```
-> dfs::0.install
```

It copies the first part to `adfs::0.$.micropy` and asks for the next disc; each disc's `install` gives the line
to type, and the last joins the parts. Then:

```
-> micropy
>>> print("Hello from the 32016")
```

At the `>>>` prompt the cursor keys edit the line: left and right move along it, and up and down bring back the last
eight lines. DELETE rubs out the character before the cursor, ESCAPE abandons the line, and CTRL-D at an empty prompt
leaves MicroPython.

`micropy NAME-py` runs a script. In Beebium, choose the preset "Model B+, 32016 Copro (6 MHz)", which has Panos on
its hard disc. For the other builds, ADFS floppies for the 8 and 10 MHz boards, and a zip for an Econet file
server, see [Installing](docs/installing.md).

## Modules and bytecode

`import name` finds `name-py`, or `name-mpy`, in the current directory. A `-mpy` file is bytecode, already compiled,
so it starts without MicroPython compiling it on the 32016, which is slow for a long program. Make one on another
computer with `mpy-cross` from MicroPython 1.29:

```
pip install mpy-cross==1.29.0.post2
mpy-cross game.py
```

and copy `game.mpy` to Panos as `game-mpy`. `micropy game-mpy` runs it as a script, and `import game` imports it.
A `-py` file of the same name is preferred to it.

## Examples

Python files have the Panos type `-py`, and Panos names throughout: `open("notes-txt", "w")` makes `notes-txt`,
kept as `notes` in the directory `_txt` on ADFS.

```python
>>> import json
>>> json.dumps(["BBC Micro", 32016, 2.5, None, True])
'["BBC Micro", 32016, 2.5, null, true]'
>>> json.loads('{"cpu": "NS32016"}')["cpu"]
'NS32016'
>>> sum(n for n in range(1000) if n % 3 == 0 or n % 5 == 0)
233168
>>> import beeb
>>> beeb.sound(1, -15, 89, 20)      # A above middle C for a second
```

### Graphics with the beeb module

`print` goes through Panos, which shows control codes as `[16]` and the like. The `beeb` module talks to the
BBC Micro itself: VDU codes, BASIC's `MODE`, `GCOL`, `MOVE`, `DRAW`, `PLOT`, `POINT`, `SOUND` and `ENVELOPE`, any
OSBYTE or OSWORD. This is `ports/panos/examples/beeb_curves.py`, which needs nothing but integers:

```python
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
```

![Curves of straight lines in MODE 1](docs/images/curves.png)

The installed examples include `logo-py`, which draws the Python logo in outline
([`python_logo.py`](ports/panos/examples/python_logo.py)). The Python logo is a trademark of the Python Software
Foundation, used as its policy allows for Python-related work.

![The Python logo in MODE 1](docs/images/logo.png)

The whole module is described in [The beeb module](docs/beeb.md).

## The builds

Each build is its own program, so all four can be installed side by side:

| Program | Build | Size | Has |
|---|---|---|---|
| `micropy` | extra | 443 KB | floats in double precision, integers of any size, files, `json`, `re`, `struct`, `random`, `collections`, `array`, `binascii`, `hashlib`, `deflate`, `framebuf`, `asyncio`, `cmath` and more |
| `mpfloat` | float | 341 KB | MicroPython's core features, floats in double precision, integers of any size and files |
| `mpcore` | core | 287 KB | as `mpfloat`, without floats |
| `mpminimal` | minimal | 247 KB | the language alone: no floats, files, big integers or `%` formatting |

Each starts in 10 to 16 seconds at 6 MHz, most of it loading the program, and needs 1 MB of 32016 memory. Python's
heap is what memory Panos can spare when the program starts, less a little for files: the smaller the program, the
larger the heap. For a 400 KB program it is about 360 KB with 1 MB, and about 3.3 MB on a 4 MB Large Second
Processor. `gc.mem_free()` takes time to count a large heap: about 25 seconds for 3.3 MB at 10 MHz.

## Limits

- `os` reads directories (`listdir`, `stat`, `getcwd`, `chdir`, `mkdir`, `rmdir`) with names as Panos has them: `os.sep` is `.`, and `getcwd()` gives `adfs::0.$.work`.
- `print` shows control codes as `[00]` and the like: use `beeb.vdu` to send them to the screen.
- Denormal floats become zero.
- A 6 MHz NS32016 is slow: a loop at module level takes about 5 ms an iteration, and big integers take their time.

## More

- [Installing](docs/installing.md): every build, on DFS and ADFS floppies and an Econet file server
- [The beeb module](docs/beeb.md): its functions, with BASIC's equivalents
- [Developing](docs/developing.md): building with PCC, testing in emulation against the host, results, making the
  discs
- Version 1.29.0-1 is MicroPython 1.29.0, release 1 of this port; the banner shows both.

Building MicroPython has also been a test of PCC: whatever it got wrong was reduced to a small C program, fixed in
PCC, and kept in `tests/pcc`.

## Licence

The port is under the MIT License, as MicroPython is; see [LICENSE](LICENSE). Every disc has a `licence-txt` with the
notices of everything in the programs.
