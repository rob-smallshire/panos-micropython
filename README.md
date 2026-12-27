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
on it, links them with `link micropy mpy,PanosLib:pcc,c,pas -biglink -map`, and runs each test as `micropy NAME-py`.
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

| variant | tests that pass on the host | on Panos, with PCC 0.5.4 |
|---|---|---|
| minimal | 292 (`basics`) | 290 pass, 2 known console differences |
| core | 501 (`basics`, `micropython`, `misc`, `stress`) | 498 pass, 3 known console differences |
| float | 558 (the same, and `float`) | 535 pass, 3 console differences, 20 stop at inf or NaN |
| extra | 730 (the same, and `extmod`) | 698 pass, 5 console differences, 27 stop at inf or NaN |

The NS32081 traps on any arithmetic or comparison with infinity or NaN, so a Python program that makes one stops with
"Floating point error trap". In the 20 float tests that stop this way, the output matches the host's up to the
trap. It also traps on overflow, which IEEE hardware turns into infinity, so `print(1e308)` stops too: to find the
decimal exponent, MicroPython's float formatting compares the number with 10**309. In the extra variant, `-math.inf`
anywhere in a program stops it before it starts, as the compiler folds the constant. Whether to make inf and NaN
work, with checks in MicroPython's float code, is still to be decided.

Big integers are slow: `basics/builtin_pow3_intbig.py`, three modular powers of 1000-bit numbers, takes 46 emulated
minutes, so the test driver gives it and one other test longer than the rest.

Startup takes about 10 s, mostly loading the 250 KB program; about 16 s for the extra variant, which is 456 KB. A loop at module level takes about 5 ms an iteration at
the real machine's 6 MHz.

## Limits of the port, for now

- No files: `open()` raises an error. Scripts given on the command line are read with stdio.
- Output goes through Panos's stdout, which shows control codes as `[00]` and the like. Whether it should go to
  `rawvdu:`, so that Python can drive the BBC Micro's screen, is still to be decided.
- Infinity and NaN stop the program (see above).
- Non-local return and the garbage collector's scan of registers use setjmp, with no NS32000 assembly.
- A module name of 75 or more characters crashes Panos when it is looked for (acorn-32016-notes issue 33).
