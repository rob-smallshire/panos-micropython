"""Link MicroPython on emulated Panos, run tests there, and compare their output with the host build's.

    uv run python tools/panos-test.py [options] TEST.py ...
    uv run python tools/panos-test.py [options] --passed micropython/tests/results/_results.json

The second form runs the tests that passed on the host in that run of MicroPython's run-tests.py.

It links MicroPython's objects from ports/panos/build-panos-VARIANT on this machine, with panos-pcc --link (main.o,
and the others joined as a library, with PCC's library and Acorn's, from the preset's disc), and makes a hard disc from
the one in Beebium's preset with the program as $.work.micropy-rif and the tests in $.work, in groups as
g01.t0001-py. On Panos it runs each test as `micropy NAME-py`. Each test's output is
compared with what ports/panos/build-host-VARIANT/micropython gives for the same file: a difference is a fault in the compiler,
its library, or the port, as the source is the same. Results go to build/panos-test: OUTPUT.txt for each test, and
results.json.

VARIANT, in the environment, is the variant of the build, minimal by default. Times are emulated seconds. Nothing here has run on real hardware.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
import zipfile
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
PORT_DIRPATH = ROOT_DIRPATH / "ports" / "panos"
TESTS_DIRPATH = ROOT_DIRPATH / "micropython" / "tests"
PRESET = "model-b-plus-32016-copro"
# Which build of ports/panos: make VARIANT=... (see its Makefile)
VARIANT = os.environ.get("VARIANT", "minimal")


# Tests whose output differs on Panos for a reason that is not a fault of the compiler or the port, with the reason.
# They are run, and reported as "known" when they differ.
# Tests that take more than 5 minutes on a 6 MHz NS32016, and the emulated seconds each took in full. They are left
# out unless --slow, as CI does but for a release; then each may take twice as long as it did.
SLOW_TESTS = {
    "basics/builtin_pow3_intbig.py": 2771,              # three 1000-bit modular powers
    "float/float2int_doubleprec_intbig.py": 1934,       # int(2.0**i) and bin() up to 2**1023
    "float/string_format_modulo2_intbig.py": 860,
    "stress/list_sort.py": 672,
    "float/float_format_accuracy.py": 661,
    "extmod/framebuf_ellipse.py": 551,
    "extmod/framebuf_polygon.py": 399,
    "basics/memoryview_gc.py": 328,
}

# Tests not run on Panos, as too slow to be worth it: the host build runs them, and they test nothing of the port's
LEFT_OUT = {
    "stress/bytecode_limit.py": "compiles four functions of some 400 nested blocks: over 30 minutes at 6 MHz",
    "basics/sys_path.py": "opens itself as sys_path.py, a name a Panos file can't have: on Panos it is sys_path-py, "
                          "and the test skips itself",
}

KNOWN_DIFFERENCES = {
    "basics/string_strip.py": "prints NUL, which Panos's stdout shows as [00] (acorn-32016-notes panos/screen.md)",
    "basics/string_upperlow.py": "prints tab, VT and FF, which Panos's stdout expands or shows as [0B], [0C]",
    "basics/string_format_modulo.py": "prints chr(0) and chr(1), which Panos's stdout shows as [00] and [01]",
    "extmod/json_loads.py": "prints backspace, form feed and tab, which Panos's stdout shows as [08], [0C] and spaces",
    "extmod/re_namedclass.py": "prints tab, which Panos's stdout expands to spaces",
    "basics/builtin_help.py": "help('modules') lists beeb, which only the Panos build has",
    "float/float_format_accuracy.py": "pow() on Panos (PCC 0.9.0 and later) is within 0.51 ulp, not always the nearest "
                                      "double, so one more value in 1200 than on the host doesn't round-trip",
}


def parse_arguments():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("tests", nargs="*", type=Path, help="test scripts")
    parser.add_argument("--passed", type=Path, help="run-tests.py's _results.json: run the tests that passed")
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "panos-test", help="where results go")
    parser.add_argument("--speed", default="50", help="emulated speed, times the real machine's")
    parser.add_argument("--timeout", type=float, default=600, help="emulated seconds for each test")
    parser.add_argument("--keep", action="store_true", help="leave the machine running at the end")
    parser.add_argument("--slow", action="store_true", help="run the slow tests too (SLOW_TESTS)")
    parser.add_argument("--failed", type=Path, help="a results.json of this script: run the tests that did not pass")
    return parser.parse_args()


def choose_tests(arguments):
    tests = [path.resolve() for path in arguments.tests]
    if arguments.passed:
        results = json.loads(arguments.passed.read_text())
        tests += [TESTS_DIRPATH / name for name, outcome, _ in results["results"] if outcome == "pass"]
    if arguments.failed:
        results = json.loads(arguments.failed.read_text())
        tests += [TESTS_DIRPATH / result["test"] for result in results if result["outcome"] != "pass"]
    if not tests:
        sys.exit("panos-test: no tests")
    for test in tests:
        label = test.relative_to(TESTS_DIRPATH).as_posix() if test.is_relative_to(TESTS_DIRPATH) else test.name
        if label in LEFT_OUT:
            print(f"left out: {label}: {LEFT_OUT[label]}")
        elif label in SLOW_TESTS and not arguments.slow:
            print(f"left out: {label}: slow, {SLOW_TESTS[label] // 60} minutes: --slow runs it")
    return [test for test in tests if not test.is_relative_to(TESTS_DIRPATH) or
            (label := test.relative_to(TESTS_DIRPATH).as_posix()) not in LEFT_OUT and
            (arguments.slow or label not in SLOW_TESTS)]


def preset_disc_filepaths(dirpath, stem="disc"):
    """The preset's hard disc, copied into DIRPATH as STEM.dat and STEM.dsc."""
    import beebium.server

    preset_filepath = Path(beebium.server.preset_dirpath()) / f"{PRESET}.beebium-preset"
    with zipfile.ZipFile(preset_filepath) as preset:
        for name in preset.namelist():
            if Path(name).suffix in (".dat", ".dsc"):
                (dirpath / (stem + Path(name).suffix)).write_bytes(preset.read(name))
    return dirpath / f"{stem}.dat"


def acorn_libraries_dirpath():
    """Acorn's C-lib, Pas-lib and Panos-lib, which panos-pcc --link needs: from PanosLib on the preset's disc."""
    import tempfile
    from oaknut.adfs import ADFS

    libraries_dirpath = ROOT_DIRPATH / "build" / "acorn-libraries" / PRESET
    if all((libraries_dirpath / f"{name}-lib").is_file() for name in ("C", "Pas", "Panos")):
        return libraries_dirpath
    libraries_dirpath.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="panos-test.") as temporary_dirpath:
        with ADFS.from_file(preset_disc_filepaths(Path(temporary_dirpath))) as disc:
            entries = {entry.name.lower(): entry for entry in (disc.root / "PanosLib" / "_lib").iterdir()}
            for name in ("C", "Pas", "Panos"):
                (libraries_dirpath / f"{name}-lib").write_bytes(entries[name.lower()].read_bytes())
    return libraries_dirpath


def panos_pcc_filepath():
    """The panos-pcc that compiled the objects, as tools/pcc-cc finds it."""
    library_filepath = subprocess.run([ROOT_DIRPATH / "tools" / "pcc-cc", "--library"], capture_output=True, text=True,
                                      check=True).stdout.strip()
    return Path(library_filepath).parent.parent / "bin" / "panos-pcc"


def link(link_dirpath):
    """VARIANT's MicroPython linked on this machine, with panos-pcc --link: LINK_DIRPATH/micropy.rif and its map,
    micropy.map. The time in seconds."""
    object_filepaths = [PORT_DIRPATH / line for line in (PORT_DIRPATH / f"build-panos-{VARIANT}" / "objects.txt").read_text().split()]
    main_filepaths = [path for path in object_filepaths if path.name == "main.o"]
    if len(main_filepaths) != 1:
        sys.exit(f"panos-test: objects.txt must have one main.o; run make VARIANT={VARIANT} in ports/panos")
    link_dirpath.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(main_filepaths[0], link_dirpath / "main.aof")
    (link_dirpath / "mpy.lib").write_bytes(b"".join(path.read_bytes() for path in object_filepaths
                                                    if path not in main_filepaths))
    environment = dict(os.environ, PANOS_LIBRARIES_DIRPATH=str(acorn_libraries_dirpath()))
    started = time.time()
    result = subprocess.run([panos_pcc_filepath(), "--link", "-o", "micropy.rif", "--map", "micropy.map", "main.aof",
                             "-l", "mpy.lib"], cwd=link_dirpath, env=environment, capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(f"panos-test: the link failed:\n{result.stdout}{result.stderr}")
    return time.time() - started


def make_disc(work_dirpath, tests, program=True):
    """The hard disc, with Panos, PCC's library, MicroPython linked as work.micropy-rif unless not PROGRAM, and the
    tests as t0001-py, t0002-py ..."""
    from oaknut.adfs import ADFS

    preset_disc_filepaths(work_dirpath)
    if program:
        seconds = link(work_dirpath / "link")
        print(f"link: micropy-rif, {(work_dirpath / 'link' / 'micropy.rif').stat().st_size} bytes, in {seconds:.1f} s",
              flush=True)
    # The library of the same compiler as the objects, for programs linked on Panos
    pcc_library_filepath = Path(subprocess.run([ROOT_DIRPATH / "tools" / "pcc-cc", "--library"], capture_output=True,
                                               text=True, check=True).stdout.strip())

    names = {}
    with ADFS.from_file(work_dirpath / "disc.dat") as disc:
        def put(panos_name, data):
            *directories, leaf = panos_name.split(".")
            name, _, kind = leaf.rpartition("-")
            path = disc.root
            for directory in [*directories, "_" + kind]:
                path = path / directory
                if not path.exists():
                    path.mkdir()
            (path / name).write_bytes(data)

        def put_untyped(panos_name, data):
            *directories, leaf = panos_name.split(".")
            path = disc.root
            for directory in directories:
                path = path / directory
                if not path.exists():
                    path.mkdir()
            (path / leaf).write_bytes(data)

        put("PanosLib.pcc-lib", pcc_library_filepath.read_bytes())
        # The files that tests/io reads, as work.data.file1 and so on: Panos names have no type here
        for data_filepath in sorted((TESTS_DIRPATH / "io" / "data").iterdir()):
            put_untyped(f"work.data.{data_filepath.name}", data_filepath.read_bytes())
        if program:
            put("work.micropy-rif", (work_dirpath / "link" / "micropy.rif").read_bytes())
        # An ADFS directory holds at most 47 entries, so the tests are in groups of 40: g01.t0001-py ...
        for number, test_filepath in enumerate(tests, 1):
            name = f"g{(number - 1) // 40 + 1:02d}.t{number:04d}"
            names[test_filepath] = name
            put(f"work.{name}-py", panos_source(test_filepath))
    return names


def panos_source(test_filepath):
    """The test as Panos runs it: a test in tests/io names its data "data/file1", which on Panos is data.file1."""
    source = test_filepath.read_bytes()
    if test_filepath.parent.name == "io":
        source = source.replace(b'"data/', b'"data.')
    return source


def normalise(text, file_name):
    """Output as the test sees it: the name of the script, and how Panos ends a failing program, taken out."""
    lines = text.replace("\r", "").split("\n")
    lines = [line for line in lines if not line.startswith("+++ Error")]
    return "\n".join(lines).replace(file_name, "FILE")


def host_output(test_filepath):
    host_filepath = PORT_DIRPATH / f"build-host-{VARIANT}" / "micropython"
    try:
        result = subprocess.run([host_filepath, test_filepath.name], cwd=test_filepath.parent, capture_output=True,
                                timeout=60)
        text = result.stdout.decode("utf-8", "replace") + result.stderr.decode("utf-8", "replace")
    except subprocess.TimeoutExpired:
        text = "TIMEOUT on the host\n"
    return normalise(text, test_filepath.name)


class Panos:
    def __init__(self, work_dirpath, speed):
        os.environ["BEEBIUM_CONSOLE_DIRPATH"] = str(work_dirpath / "console")
        from beebium.console.session import Console
        self.Console = Console
        self.work_dirpath = work_dirpath
        self.speed = speed
        self.console = None

    def start(self):
        self.console = self.Console.launch("panos-test", preset=PRESET, server_args=[
            "--speed", self.speed, "--scsi-hdd", f"id=disc:image={self.work_dirpath / 'disc.dat'}"])
        self.run("*Panos", timeout=120)
        self.run("set dir adfs::0.$.work")

    def stop(self):
        if self.console is not None:
            self.console.stop()
            self.console = None

    def seconds(self):
        bbc = self.console._bbc
        return bbc.debugger.cycle_count / (bbc.system.clock_speed_hz or 2_000_000)

    def run(self, line, timeout=60):
        """Type LINE; give what it printed, without the echo or the prompt, whether it came back, and the time."""
        start = self.seconds()
        result = self.console.run(line, prompt="->", timeout=timeout)
        # The bytes as Panos sent them: the text form shows control codes as [XX], and acts on VDU codes
        text = result.data.decode("utf-8", "replace").replace("\r", "")
        first, _, rest = text.partition("\n")
        if first.strip() == line:
            text = rest
        if result.at_prompt and text.rstrip().endswith("->"):
            text = text.rstrip()[:-2]
        return text, result.at_prompt, self.seconds() - start

    def result_code(self):
        text, _, _ = self.run("show var cli$resultcode")
        return text.split('"')[1] if '"' in text else text.strip()


def main():
    arguments = parse_arguments()
    tests = choose_tests(arguments)
    work_dirpath = arguments.work.resolve()
    shutil.rmtree(work_dirpath, ignore_errors=True)
    (work_dirpath / "console").mkdir(parents=True)
    (work_dirpath / "outputs").mkdir()
    names = make_disc(work_dirpath, tests)

    panos = Panos(work_dirpath, arguments.speed)
    results = []
    started = time.time()
    try:
        panos.start()

        for test_filepath, name in names.items():
            label = str(test_filepath.relative_to(TESTS_DIRPATH)) if test_filepath.is_relative_to(TESTS_DIRPATH) \
                else str(test_filepath)
            expected = host_output(test_filepath)
            text, at_prompt, seconds = panos.run(f"micropy {name}-py", timeout=max(arguments.timeout, 2 * SLOW_TESTS.get(label, 0)))
            actual = normalise(text, f"{name}-py")
            if not at_prompt:
                outcome = "timeout"
                panos.stop()   # whatever state it is in, start again: the linked program is on the disc
                panos.start()
            elif actual.strip() == expected.strip():
                outcome = "pass"
            elif label in KNOWN_DIFFERENCES:
                outcome = "known"
            else:
                outcome = "fail"
            (work_dirpath / "outputs" / f"{name.split('.')[-1]}.txt").write_text(
                f"# {label}\n# {outcome}, {seconds:.1f} emulated seconds\n"
                f"# ---- host\n{expected}\n# ---- panos\n{actual}\n")
            results.append({"test": label, "name": name, "outcome": outcome, "seconds": round(seconds, 1)})
            print(f"{outcome:7} {seconds:6.1f} s  {name}  {label}", flush=True)
    finally:
        if not arguments.keep:
            panos.stop()
        (work_dirpath / "results.json").write_text(json.dumps(results, indent=1) + "\n")

    counts = {}
    for result in results:
        counts[result["outcome"]] = counts.get(result["outcome"], 0) + 1
    print(f"\n{len(results)} tests: " + ", ".join(f"{n} {outcome}" for outcome, n in sorted(counts.items()))
          + f"; {time.time() - started:.0f} s of real time. Outputs in {work_dirpath / 'outputs'}")
    for result in results:
        if result["outcome"] == "known":
            print(f"known difference: {result['test']}: {KNOWN_DIFFERENCES[result['test']]}")
    sys.exit(0 if counts.get("pass", 0) + counts.get("known", 0) == len(results) else 1)


if __name__ == "__main__":
    main()
