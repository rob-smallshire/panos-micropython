<!-- Made from docs/installing.md.j2 by tools/generate_readme.py: edit that, not this. -->
# Installing MicroPython on Panos

Version 1.29.0-1: MicroPython 1.29.0, release 1 of the port. The discs and the archive
are published with each [release](https://github.com/rob-smallshire/panos-micropython/releases). Every build needs
a 32016 Second Processor with 1 MB of memory.

## The builds

Each build is its own program, so any of them can be installed beside the others in one directory:

| Program | Build | Size | Has |
|---|---|---|---|
| `micropy` | extra | 442 KB | floats in double precision, integers of any size, files, `json`, `re`, `struct`, `random`, `collections`, `array`, `binascii`, `hashlib`, `deflate`, `framebuf`, `asyncio`, `cmath` and more |
| `mpfloat` | float | 341 KB | MicroPython's core features, floats in double precision, integers of any size and files |
| `mpcore` | core | 287 KB | as `mpfloat`, without floats |
| `mpminimal` | minimal | 246 KB | the language alone: no floats, files, big integers or `%` formatting |

Every build has the `beeb` module and the examples: `lines-py`, `sound-py`, `point-py`, `logo-py`.

## From DFS floppies, to a hard disc

No build fits on one side of a DFS floppy, which holds 199.5 KB, so each comes on two or three floppies, 80-track
and single-sided:

| Build | Floppies |
|---|---|
| `micropy` | `micropython-1_29_0-1-extra-1.ssd`, `micropython-1_29_0-1-extra-2.ssd`, `micropython-1_29_0-1-extra-3.ssd` |
| `mpfloat` | `micropython-1_29_0-1-float-1.ssd`, `micropython-1_29_0-1-float-2.ssd`, `micropython-1_29_0-1-float-3.ssd` |
| `mpcore` | `micropython-1_29_0-1-core-1.ssd`, `micropython-1_29_0-1-core-2.ssd` |
| `mpminimal` | `micropython-1_29_0-1-minimal-1.ssd`, `micropython-1_29_0-1-minimal-2.ssd` |

Put the first floppy of a build in drive 0 and type at the Panos prompt:

```
-> dfs::0.install
```

That makes `adfs::0.$.micropy` and copies into it the first part of the program, the examples, `readme-txt` and
`licence-txt`. For another directory, add for example `-dir adfs::0.$.python`; the directory above it must exist.
It then gives the line to type with the next floppy, such as

```
-> dfs::0.install -dir adfs::0.$.micropy
```

Each floppy after the first copies its part, and the last joins them all into the program and deletes the parts.
Then, in that directory:

```
-> micropy                 the REPL
-> micropy logo-py         a script
```

Install as many builds as you like into the same directory. Installing a second gives "Error in create ...
Already exists" for the directory, and goes on.

Each floppy also has a `readme-txt` for that floppy and a `licence-txt`; Panos's `copy readme-txt`, with no
destination, prints a file.

## From ADFS floppies, with an 8 or 10 MHz board

Panos reads ADFS floppies on a 32016 at 8 or 10 MHz, such as the Cambridge Workstation's Large 32016 Second
Processor, with any ADFS but 1.40, which was made for the 6 MHz board and has no floppy driver. The ADFS L floppies,
640 KB each, hold:

| Floppy | Programs |
|---|---|
| `micropython-1_29_0-1-extra.adl` | `micropy` |
| `micropython-1_29_0-1-float.adl` | `mpfloat` |
| `micropython-1_29_0-1-core-minimal.adl` | `mpcore`, `mpminimal` |

Each has a directory `MicroPy` with the programs, the examples, `readme-txt`, `licence-txt` and `install-cmd`. With
the floppy in the first drive, which Panos calls `adfs::4`, run a program straight from it, or copy it to the hard
disc:

```
-> adfs::4.$.MicroPy.micropy            the REPL, from the floppy
-> adfs::4.$.MicroPy.install            or copy it to adfs::0.$.micropy
```

`install` takes `-dir` as the DFS one does, and `-from adfs::5.$.MicroPy` for the second drive. In Beebium, the
preset "Model B+, Large 32016 Copro (10 MHz)" has ADFS 1.30.

## From an Econet file server

`micropython-1_29_0-1.zip` holds every build in one directory `MicroPy`, laid out as Panos keeps files on a file server: the file
`micropy-rif` is `micropy` in a directory `_rif`, and so on. Each file has the RISC OS filetype Text, which is what
Panos gives every file, and a date in 1986, as Panos 1.40 shows a 2026 date in hexadecimal. Unpack it on the server
with an archiver that keeps Acorn file information, such as !SparkFS or !SparkPlug, then, from Panos on a
station:

```
-> set dir nfs:$.MicroPy
-> micropy
```

The zip has not yet been tried on a file server.

## How it was checked

`tools/check-dist.py` installs every set of DFS floppies on Beebium's 6 MHz board, changing floppies as a user would,
and every ADFS floppy on its 10 MHz board, running each build from the floppy and from the hard disc. It runs the
examples and a short check of each build. Nothing has yet been tried on a real machine.
