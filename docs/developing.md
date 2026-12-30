# Developing MicroPython for Panos

MicroPython is cross-compiled for Panos with [PCC for Panos](https://github.com/rob-smallshire/panos-pcc-ns32k),
and linked by its `panos-pcc --link`, which makes the same programs as Acorn's linker, and is tested in the
[Beebium](https://pypi.org/project/beebium/) emulator.
Building it is also a test of that compiler: whatever MicroPython needs that PCC gets wrong is reduced to a small C
file and fixed in PCC, not worked round in MicroPython's source. Those files are kept in `tests/pcc`. MicroPython
itself, in the `micropython` submodule, is unchanged: only `ports/panos` is new.

Everything here has been run only in emulation, not on real hardware.

## What is where

| | |
|---|---|
| `micropython/` | MicroPython v1.29.0, a submodule, unchanged |
| `ports/panos/` | the port: configuration, console, start-up, and a Makefile for Panos and for the host |
| `ports/panos/variants/` | how much of MicroPython to build: `minimal`, `core` (with integers of any size), `float`, `extra` (more of the language, and extmod's `json`, `re`, `binascii`, `heapq`, `random` ...) |
| `tools/pcc-cc` | runs `panos-pcc` with the gcc-style command lines that MicroPython's Makefiles give |
| `tools/panos-test.py` | links MicroPython, runs tests on emulated Panos, and compares them with the host build |
| `tools/panos-shot.py` | runs scripts on emulated Panos and saves a picture of the screen |
| `tools/test-variant.sh` | runs one build's tests on the host and then on emulated Panos, as CI does |
| `tools/panos-link.py`, `tools/make-dist.py`, `tools/check-dist.py` | link the programs, make the discs and archive in `dist/`, and install from the discs in emulation |
| `tools/fetch-pcc.sh` | downloads a release of PCC into `tools/pcc` |
| `.github/workflows/ci.yml`, `docs/releases/` | CI, and the notes for each release (see below) |
| `panos/` | the readmes that go on the discs and in the archive |
| `README.md.j2`, `docs/installing.md.j2`, `tools/generate_readme.py` | the README and the installing guide, made with the version, the discs and the example code (see below) |
| `tools/svg-to-beeb.py` | an SVG as a program that draws it with the beeb module |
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

`SANITIZE=1` builds the host with the address and undefined-behaviour sanitizers. The objects for Panos are linked
with `panos-pcc --link` (PCC 0.8.0 or later: 0.7.0 brought the directory calls, 0.8.0 `_panosfree()`, which sizes the heap), which needs Acorn's libraries C-lib, Pas-lib and Panos-lib:
`tools/panos-test.py` and `tools/panos-link.py` take them from the Panos disc in Beebium's preset, into
`build/acorn-libraries`, and link.

## Testing

`tools/test-variant.sh VARIANT` runs MicroPython's own tests against the host build, and then the ones that pass
there on Panos, with the test directories that suit the build. It leaves out the tests that import `unittest`, which
the port doesn't have, and on Panos the slow ones, unless `PANOS_SLOW_TESTS` is set (below). It exits non-zero if a
test fails on Panos that passes on the host and isn't a known difference. Results go to `build/test-VARIANT`. By hand, for core:

```sh
uv sync
cd micropython/tests
MICROPY_MICROPYTHON=../../ports/panos/build-host-core/micropython ./run-tests.py -d basics micropython misc stress
cd ../..
VARIANT=core uv run python tools/panos-test.py --passed micropython/tests/results/_results.json
```

`panos-test.py` links MicroPython's objects, main.o and the rest as a library, with
`panos-pcc --link -o micropy.rif --map micropy.map main.aof -l mpy.lib`, in under a second. It makes a hard disc from
the one in Beebium's preset, with the program and the tests, and runs each test as `micropy NAME-py`.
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

| variant | tests that pass on the host | on Panos, with PCC 0.12.1 and the slow tests |
|---|---|---|
| minimal | 294 (`basics`) | 292 pass, 2 known console differences |
| core | 519 (`basics`, `micropython`, `misc`, `stress`, `io`) | 514 pass, 3 known console differences |
| float | 576 (the same, and `float`) | 571 pass, 3 known console differences |
| extra | 749 (the same, and `extmod`) | 740 pass, 7 known differences |

The known differences are control codes, which Panos's stdout shows as `[00]` and the like, and, in extra,
`help('modules')`, which lists `beeb`, and `float/float_format_accuracy.py`. That test allows 3 doubles in 1200 whose
`repr()` doesn't read back exactly, and the host already has 3; on Panos one more misses, because PCC's `pow()` (0.9.0
and later) is within 0.51 ulp but not always the nearest double. `basics/sys_path.py` isn't run on Panos: it opens
itself as `sys_path.py`, a name a Panos file can't have; nor is `stress/bytecode_limit.py` (below).

The NS32081 traps on any arithmetic or comparison with infinity or NaN, and on overflow. The float and extra variants
are compiled with PCC's `--ieee` option, which does float arithmetic in helpers that give IEEE results instead, so
infinity, NaN and overflow behave as on the host. Denormal numbers become zero, which no test notices.

Big integers are slow: `basics/builtin_pow3_intbig.py`, three modular powers of 1000-bit numbers, takes 42 emulated
minutes, and `float/float2int_doubleprec_intbig.py` 29. These and the other tests that take over 5 minutes on Panos
are in `tools/panos-test.py`'s `SLOW_TESTS`, with the time each took: they run only with `--slow`, and then have
twice that. `stress/bytecode_limit.py`, which takes over 30 minutes compiling, isn't run on Panos at all
(`LEFT_OUT`): it tests MicroPython's compiler, which the host build tests.

Startup takes about 10 s, mostly loading the 225 KB program; about 14 s for the extra variant, which is 397 KB. A loop at module level takes about 5 ms an iteration at
the real machine's 6 MHz.

## Versions

The version is MicroPython's, with the port's own release after it, as Debian numbers a package: `1.29.0-1` is
the first release built from MicroPython 1.29.0. A release with changes of our own, such as more in the beeb module
or a fix, raises the second number (`1.29.0-2`); moving to a new MicroPython starts again at 1 (`1.30.0-1`).
MicroPython's version comes from the submodule, and the release from `MICROPY_PANOS_RELEASE` in
`ports/panos/mpconfigport.h`. The banner shows both:

```
MicroPython v1.29.0 on 2026-12-27; Panos port 1.29.0-1, BBC Micro with 32016 Second Processor
```

## Making the discs and archive

```sh
for v in extra float core minimal; do make -C ports/panos TARGET=panos VARIANT=$v; done
uv run python tools/panos-link.py extra float core minimal   # links each: build/panos/
uv run python tools/make-dist.py                              # dist/
uv run python tools/check-dist.py                             # installs from every floppy in emulation, and runs each build
```

Which build goes on which disc, and how each installs, is in [installing.md](installing.md).
`docs/dist.json`, which `make-dist.py` writes, lists what it made, for `tools/generate_readme.py`.

No build fits on one side of a DFS floppy, which holds 199.5 KB. Each disc of a set has its own `install-cmd`: disc
1's makes `adfs::0.$.micropy` (or the directory given with `-dir`) and copies its part, the examples and the readme;
each one after copies its part, and the last joins them all with Panos's `copy`, which appends each source after the
first, and deletes the parts. Each tells you the line to type with the next disc. `-py` has no DFS letter, so on the
floppies the examples are `-txt`, and `install` renames them. An ADL's `install` copies from `adfs::4`, the first
floppy drive; `-from adfs::5.$.MicroPy` takes the second. The ADLs and the zip are laid out as Panos keeps files on
ADFS and NFS (`MicroPy._rif.micropy` for `micropy-rif`), each file with the RISC OS filetype Text and a 1986 date, as
in Cambridge Chess and CambZ.

`check-dist.py` installs every SSD set on the 6 MHz board, changing discs as a user would, and every ADL on the
Large 32016 Second Processor, the Cambridge Workstation's 10 MHz board with ADFS 1.30 (Beebium preset
`model-b-plus-large-32016-copro`), running each build from the floppy and from the hard disc. The zip has not been
tried, as Beebium has no file server set up for Panos.

## CI and releases

`.github/workflows/ci.yml` runs `tools/test-variant.sh` for all four builds on every push to master and every pull
request, in parallel, with the PCC release that `PCC_VERSION` names. The slow tests run only for a tag. The jobs run in a Debian trixie container,
because Beebium's server wheels need glibc 2.41.

A tag `vVERSION` goes on to make the discs, check that the README matches them, install from every disc in
emulation, and publish the discs as the tag's release. Running the workflow by hand with "Also make the discs" does
all but the release and keeps the discs as an artifact.

To make a release:

1. Raise `MICROPY_PANOS_RELEASE` in `ports/panos/mpconfigport.h`, or set it back to 1 for a new MicroPython.
2. Make the discs locally (above), so that `docs/dist.json` and the README have the new version, and commit them.
3. Write the release notes as `docs/releases/vVERSION.md`, and commit them.
4. Tag and push: `git tag v1.29.0-2 && git push origin master v1.29.0-2`.

The release job fails if the tag isn't the version in `docs/dist.json`, or if there are no notes for it.

## Files and the os module

`open()` works as in CPython for the modes `r`, `w`, `a` and `+`, text or binary, on C's stdio. Names are Panos's:
`data-txt` is `data` in the directory `_txt`, and directories are separated by `.`, as in `adfs::0.$.work.data-txt`.
A small `os` module has `remove`, `unlink`, `rename`, `getenv`, `system`, and, on PCC's directory calls (0.7.0 and
later), `listdir`, `ilistdir`, `stat`, `getcwd`, `chdir`, `mkdir` and `rmdir`; `os.sep` is `.`.

- A path that names a device (`adfs::0.$.work`, `dfs::1`) is absolute; one that starts with `$` is rooted on the
  current device; any other is relative to the current directory, and `^` is the directory above. `getcwd` gives
  the full form, such as `adfs::0.$.work`.
- `listdir` gives Panos's names, such as `tracker-py`. Join a directory and a name with `.`, except after a device's
  `:`; for the current directory, use the name alone.
- On DFS, a file in `$` has no type (`!BOOT`), and a DFS directory with no type in Panos's table is listed as a
  directory. Skip `&` there: Panos takes it for the main directory again, so a walk into it never ends.
- `stat` gives the mode, size and modification time (seconds since 1970, or 0 if none); the other fields are 0 or 1.
- Files and directories take memory from malloc, outside MicroPython's heap: the heap leaves 16 KB of malloc's for
  them (`MICROPY_HEAP_MARGIN`), and the C library keeps 32 KB more for Panos itself. Three files open and a
  directory read took 4 KB, measured in Beebium.

## Limits of the port, for now

- `print` goes through Panos's stdout, which shows control codes as `[00]` and the like; use `beeb.vdu` for the
  screen.
- Denormal floats become zero (see above).
- Non-local return and the garbage collector's scan of registers use setjmp, with no NS32000 assembly.
- A module name of 75 or more characters crashes Panos when it is looked for (acorn-32016-notes issue 33).

## The README

`README.md` and `docs/installing.md` are made from `README.md.j2` and `docs/installing.md.j2` by
`tools/generate_readme.py`, with the version, the discs as `docs/dist.json` lists them, and the example code from
`ports/panos/examples`. Edit the templates, not the Markdown. The pre-commit hook remakes them, and stops a commit
that changed them, to be made again with them added; `--check` also fails if a function of the beeb module is not
in `docs/beeb.md`. Install the hook with:

```sh
uv run pre-commit install
```

The screenshots in `docs/images` are taken in emulation with `tools/panos-shot.py`: `repl.png` with
`--repl docs/images/repl.txt`, which types those lines at the REPL, and the others from the examples.
