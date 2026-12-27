# MicroPython for Acorn Panos

MicroPython for the BBC Micro with Acorn's 32016 Second Processor, running Panos 1.40, compiled with
[PCC for Panos](https://github.com/rob-smallshire/panos-pcc-ns32k). Building it is also a test of that compiler:
whatever MicroPython needs that PCC gets wrong is reduced to a small C file and fixed in PCC, not worked round in
MicroPython's source. Those files are kept in `tests/pcc`.

Everything here has been run only in emulation, in [Beebium](https://pypi.org/project/beebium/), not on real hardware.

## What is where

| | |
|---|---|
| `micropython/` | MicroPython v1.29.0, a submodule, unchanged |
| `ports/panos/` | the port: configuration, console, start-up, and a Makefile for Panos and for the host |
| `ports/panos/variants/` | how much of MicroPython to build: `minimal`, `core` (with integers of any size), `float`, `extra` (more of the language, and extmod's `json`, `re`, `binascii`, `heapq`, `random` ...) |
| `tools/pcc-cc` | runs `panos-pcc` with the gcc-style command lines that MicroPython's Makefiles give |
| `tools/panos-test.py` | links MicroPython on emulated Panos, runs tests there, and compares them with the host build |
| `tools/panos-shot.py` | runs scripts on emulated Panos and saves a picture of the screen |
| `tools/panos-link.py`, `tools/make-dist.sh`, `tools/check-dist.py` | link the programs, make the discs and archive in `dist/`, and install from the discs in emulation |
| `panos/` | what goes on the discs beside the program: install command files, readmes, the version |
| `tools/panos-profile.py`, `tools/panos-map.py` | a profile by function, from samples of the 32016's program counter |
| `tests/pcc/` | small C programs that showed faults in PCC, its library, or Panos |

## Building

You need PCC's cross-compiler. `tools/pcc-cc` uses, in this order, the command that `PANOS_PCC` names, a local build
in `~/Code/panos-pcc-ns32k/build/local/panos-pcc`, or a release unpacked by `tools/fetch-pcc.sh`.

```sh
git submodule update --init micropython
make -C ports/panos VARIANT=core TARGET=host     # the reference, ports/panos/build-host-core/micropython
make -C ports/panos VARIANT=core                 # objects for Panos, in ports/panos/build-panos-core
```

`SANITIZE=1` builds the host with the address and undefined-behaviour sanitizers. The objects for Panos can only be
linked on Panos, by Acorn's linker. `tools/panos-test.py` does that.

## Testing

First run MicroPython's own tests against the host build, and then the ones that pass there on Panos:

```sh
uv sync
cd micropython/tests
MICROPY_MICROPYTHON=../../ports/panos/build-host-core/micropython ./run-tests.py -d basics micropython misc stress
cd ../..
VARIANT=core uv run python tools/panos-test.py --passed micropython/tests/results/_results.json
```

`panos-test.py` makes a hard disc from the one in Beebium's preset. It puts PCC's library and MicroPython's objects
on it, links them with `link micropy mpy,PanosLib:pcc,panos,c,pas -biglink -map`, and runs each test as `micropy NAME-py`.
It compares the output with the host build's. Outputs and `results.json` go to `build/panos-test`.

A test that passes on the host and fails on Panos points to the compiler, its library, or the port. The tests that
differ for known reasons, such as Panos's console showing control codes as `[00]`, are listed in
`KNOWN_DIFFERENCES` in `panos-test.py`.

## Running it by hand

```sh
export BEEBIUM_CONSOLE_DIRPATH=$PWD/build/console
uv run beebium-console launch --preset model-b-plus-32016-copro -- --speed 50 --scsi-hdd "id=disc:image=$PWD/build/panos-test/disc.dat"
uv run beebium-console run '*Panos' --prompt '->' --timeout 120
uv run beebium-console run 'set dir adfs::0.$.work' --prompt '->'
uv run beebium-console run 'micropy' --prompt '>>>' --timeout 120
uv run beebium-console run 'print(2**100)' --prompt '>>>'
uv run beebium-console stop
```

`micropy FILE` runs a script and stops. `micropy` alone starts the REPL.

## Results so far, in emulation

| variant | tests that pass on the host | on Panos, with PCC 0.5.5 |
|---|---|---|
| minimal | 292 (`basics`) | 290 pass, 2 known console differences |
| core | 513 (`basics`, `micropython`, `misc`, `stress`, `io`) | 510 pass, 3 known console differences |
| float | 570 (the same, and `float`) | 567 pass, 3 known console differences |
| extra | 743 (the same, and `extmod`) | 737 pass, 6 known differences |

The known differences are control codes, which Panos's stdout shows as `[00]` and the like, and, in extra,
`help('modules')`, which lists `beeb`.

The NS32081 traps on any arithmetic or comparison with infinity or NaN, and on overflow. The float and extra variants
are compiled with PCC's `--ieee` option, which does float arithmetic in helpers that give IEEE results instead, so
infinity, NaN and overflow behave as on the host. Denormal numbers become zero, which no test notices.

Big integers are slow: `basics/builtin_pow3_intbig.py`, three modular powers of 1000-bit numbers, takes 46 emulated
minutes, and `float/float2int_doubleprec_intbig.py` 32, so the test driver gives them longer than the rest.

Startup takes about 10 s, mostly loading the 250 KB program; about 16 s for the extra variant, which is 456 KB. A loop at module level takes about 5 ms an iteration at
the real machine's 6 MHz.

## Discs and archive

```sh
make -C ports/panos TARGET=panos VARIANT=float && make -C ports/panos TARGET=panos VARIANT=extra
uv run python tools/panos-link.py float extra    # links each on emulated Panos: build/panos/micropy-*-rif
tools/make-dist.sh                               # dist/, for the version in panos/VERSION
uv run python tools/check-dist.py                # installs from the two floppies in emulation, and runs it
```

| File | Holds | For |
|---|---|---|
| `micropython-2026_1-1.ssd`, `-2.ssd` | the float build, 341 KB, in two halves, with `install-cmd` on each | a hard disc, from DFS floppies |
| `micropython-2026_1.adl` | the extra build, 442 KB, in a directory `MicroPy`, with `install-cmd` | an ADFS floppy, on a 32016 at 8 or 10 MHz with an ADFS other than 1.40, or to copy to a hard disc or file server |
| `micropython-2026_1.zip` | the same, without `install-cmd` | an Econet file server |

Neither build fits on one side of a DFS floppy, which holds 199.5 KB. So disc 1's `install` copies the first half
and the examples to `adfs::0.$.micropy` (or the directory given with `-dir`), and then disc 2's joins the second
half to it with Panos's `copy`, which appends each source after the first. `-py` has no DFS letter, so on the
floppies the examples are `-txt`, and `install` renames them. Every build needs a 32016 with 1 MB. The tree on the
ADL and in the zip is laid out as Panos keeps files on ADFS and NFS (`MicroPy._rif.micropy` for `micropy-rif`),
each file with the RISC OS filetype Text and a 1986 date, as in Cambridge Chess and CambZ.

`check-dist.py` tries only the floppies. The ADL's `install` assumes that Panos calls the floppy `adfs::4`, and
neither it nor the zip has been tried: Beebium 0.30.0 has no 32016 that reads an ADFS floppy, nor a file server set
up for Panos.

## Files and the os module

`open()` works as in CPython for the modes `r`, `w`, `a` and `+`, text or binary, on C's stdio. Names are Panos's:
`data-txt` is `data` in the directory `_txt`, and directories are separated by `.`, as in `adfs::0.$.work.data-txt`.
A small `os` module has `remove`, `unlink`, `rename`, `getenv` and `system`. There is no `os.listdir` or `os.stat`:
PCC's library has no way to read a directory.

## The beeb module

Python's `print` goes to Panos's stdout, which shows control codes as `[16]` and the like. The `beeb` module talks
to the BBC Micro itself, for a program that wants its screen, sound or keyboard:

| | |
|---|---|
| `beeb.vdu(*args)` | bytes to the VDU drivers, through Panos's `rawvdu:`: an int is one byte, a str or bytes all of its bytes, as BASIC's `VDU` |
| `beeb.osbyte(a, x=0, y=0)` | any OSBYTE of the BBC Micro's MOS; gives `(x, y)` after it |
| `beeb.osword(a, block)` | any OSWORD, with a bytearray as its parameter block, which it changes in place |
| `beeb.mode`, `cls`, `clg`, `colour`, `gcol`, `plot`, `move`, `draw` | as in BBC BASIC |
| `beeb.inkey(cs)` | as BASIC's `INKEY`: a key within `cs` centiseconds, or -1; `inkey(-n)` is whether that key is down |
| `beeb.sound(channel, amplitude, pitch, duration)` | as BASIC's `SOUND` (OSWORD 7), channel `&HSFC` included |
| `beeb.envelope(n, t, pi1, pi2, pi3, pn1, pn2, pn3, aa, ad, as_, ar, ala, ald)` | as BASIC's `ENVELOPE` (OSWORD 8) |
| `beeb.point(x, y)` | as BASIC's `POINT` (OSWORD 9): the logical colour at a point, or -1 off the screen |
| `beeb.mode()` | with no argument, the screen mode, as BASIC V's `MODE` function (OSBYTE &87) |
| `beeb.cursor_char()` | the character at the text cursor, read off the screen (OSBYTE &87), or None if the MOS can't tell |
| `beeb.adval(n)` | as BASIC's `ADVAL` (OSBYTE 128): `adval(-5)` to `adval(-8)` are the free space in the sound queues |

`ports/panos/examples/beeb_lines.py` draws with it, and `beeb_sound.py` plays three notes, and
`beeb_point.py` reads back what it draws.
`tools/panos-shot.py` runs scripts on emulated Panos and saves a picture of the screen after each, and prints the
state of the sound chip. OSBYTE 21 (`beeb.osbyte(21, 4 + channel)`) stops a channel's sound. A program that changes OSBYTE 4, 225 or 229 (cursor keys, function keys,
ESCAPE) must put them back before it ends. The module is on Panos only, not in the host build.

## Limits of the port, for now

- No `os.listdir` or `os.stat`.
- `print` goes through Panos's stdout, which shows control codes as `[00]` and the like; use `beeb.vdu` for the
  screen.
- Denormal floats become zero (see above).
- Non-local return and the garbage collector's scan of registers use setjmp, with no NS32000 assembly.
- A module name of 75 or more characters crashes Panos when it is looked for (acorn-32016-notes issue 33).
