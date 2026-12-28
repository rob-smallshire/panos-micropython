#!/usr/bin/env python3
"""Install every build of MicroPython from its floppies in dist/ on emulated Panos, as a user would, and run them.

    uv run python tools/check-dist.py

On a fresh copy of the 6 MHz preset's hard disc: for each build, disc 1 in drive 0 and dfs::0.install, then each
next disc in its place and the line the one before gives. Then, in the directory they made, each program runs the
examples and a few lines of Python, which must give what is expected.

Then on the Large 32016 Second Processor, the Cambridge Workstation's 10 MHz board, whose preset has ADFS 1.30,
which reads ADFS floppies (1.40, for the 6 MHz board, has no floppy driver): each ADFS floppy in drive 0, which
Panos calls adfs::4, and its install; each program run from the floppy, and from the hard disc. The zip is not
tried, as Beebium has no file server set up for Panos.
"""

import argparse
import importlib.util
import shutil
import sys
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("panos_test", ROOT_DIRPATH / "tools" / "panos-test.py")
panos_test = importlib.util.module_from_spec(spec)
spec.loader.exec_module(panos_test)

# A script for each build, and what it must print
CHECKS = {
    "micropy": (b"""import sys
print(sys.implementation.name, 2**100, 1/3, float('inf'), -float('inf') < 0)
with open('check-txt', 'w') as f:
    f.write('written on Panos')
print(open('check-txt').read())
import json, re
print(json.dumps({'a': [1, 2.5]}), re.match('a+', 'aaab').group(0))
""", "micropython 1267650600228229401496703205376 0.3333333333333333 inf True\nwritten on Panos\n"
     '{"a": [1, 2.5]} aaa'),
    "mpfloat": (b"""print(2**100, 1/3, float('inf'))
with open('check-txt', 'w') as f:
    f.write('written on Panos')
print(open('check-txt').read())
""", "1267650600228229401496703205376 0.3333333333333333 inf\nwritten on Panos"),
    "mpcore": (b"""print(2**100)
with open('check-txt', 'w') as f:
    f.write('written on Panos')
print(open('check-txt').read())
""", "1267650600228229401496703205376\nwritten on Panos"),
    "mpminimal": (b"print(6 * 7, 'x' * 3)\n", "42 xxx"),
}
EXAMPLES = {"point-py": "POINT(600, 600) = 2", "sound-py": "free in queue 3:", "lines-py": "", "logo-py": ""}
LARGE_PRESET = "model-b-plus-large-32016-copro"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "check-dist")
    parser.add_argument("--speed", default="50")
    parser.add_argument("--adfs-only", action="store_true", help="only the ADFS floppies, on the 10 MHz board")
    arguments = parser.parse_args()
    spec = importlib.util.spec_from_file_location("make_dist", ROOT_DIRPATH / "tools" / "make-dist.py")
    make_dist = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(make_dist)
    mp_version, release = make_dist.version()
    stem = f"micropython-{mp_version}-{release}".replace(".", "_")

    work_dirpath = arguments.work.resolve()
    if work_dirpath.exists():
        shutil.rmtree(work_dirpath)
    (work_dirpath / "console").mkdir(parents=True)
    # Copies, as the guest may write to a disc
    sets = {}
    for build in make_dist.BUILDS:
        sets[build] = []
        for disc_filepath in sorted((ROOT_DIRPATH / "dist").glob(f"{stem}-{build}-*.ssd")):
            sets[build].append(work_dirpath / disc_filepath.name)
            shutil.copyfile(disc_filepath, sets[build][-1])
        if not sets[build]:
            sys.exit(f"check-dist: no {stem}-{build}-*.ssd in dist: run tools/make-dist.py")

    failures = 0

    def machine(preset, body):
        """Start PRESET on a fresh copy of its hard disc, with the check scripts in $.work, start Panos, and run BODY."""
        nonlocal failures
        machine_dirpath = work_dirpath / preset
        (machine_dirpath / "console").mkdir(parents=True)
        panos_test.PRESET = preset
        panos_test.make_disc(machine_dirpath, [], program=False)
        from oaknut.adfs import ADFS
        with ADFS.from_file(machine_dirpath / "disc.dat") as disc:
            (disc.root / "work" / "_py").mkdir()
            for program, (script, _) in CHECKS.items():
                (disc.root / "work" / "_py" / program).write_bytes(script)
        panos = panos_test.Panos(machine_dirpath, arguments.speed)
        try:
            panos.console = panos.Console.launch(f"check-dist-{preset}", preset=preset, server_args=[
                "--speed", arguments.speed, "--scsi-hdd", f"id=disc:image={machine_dirpath / 'disc.dat'}"])
            panos.run("*Panos", timeout=120)

            def step(line, timeout=600):
                text, at_prompt, seconds = panos.run(line, timeout=timeout)
                print(f"-> {line}    ({seconds:.0f} s)\n{text.rstrip()}", flush=True)
                if not at_prompt:
                    sys.exit("check-dist: no prompt")
                return text.replace("\r", "")

            def expect(text, expected, what):
                nonlocal failures
                # Installing a build in a directory another made already gives "Error in create", and goes on
                errors = text.replace("Error in create", "")
                if expected not in text or "Error" in errors or "Traceback" in text:
                    print(f"check-dist: {what} did not give {expected!r}")
                    failures += 1

            def insert(disc_filepath):
                drive = panos.console._bbc.disc.drive(0)
                if not drive.is_empty:
                    drive.eject()
                    drive.wait_for_eject()
                drive.insert(disc_filepath)

            def run_programs(programs, where):
                for program in programs:
                    step(f"copy adfs::0.$.work.{program}-py -to {where}check-py -force")
                    expect(step(f"{where}{program} {where}check-py"), CHECKS[program][1], f"{where}{program} check-py")
                    for name, expected in EXAMPLES.items():
                        expect(step(f"{where}{program} {where}{name}"), expected, f"{where}{program} {name}")

            body(step, expect, insert, run_programs)
        finally:
            panos.stop()

    def floppies(step, expect, insert, run_programs):
        for build, disc_filepaths in sets.items():
            program = make_dist.BUILDS[build][0]
            for number, disc_filepath in enumerate(disc_filepaths, 1):
                insert(disc_filepath)
                text = step("dfs::0.install" if number == 1 else "dfs::0.install -dir adfs::0.$.micropy")
            expect(text, f"{program} is in adfs::0.$.micropy", f"installing {build}")
            run_programs([program], "")
        # copy with no destination prints a file
        expect(step("copy adfs::0.$.micropy.licence-txt"), "BSD 2-Clause License", "licence-txt")

    def adfs_floppies(step, expect, insert, run_programs):
        for builds in make_dist.ADL_GROUPS:
            programs = [make_dist.BUILDS[build][0] for build in builds]
            insert(work_dirpath / f"{stem}-{'-'.join(builds)}.adl")
            run_programs(programs, "adfs::4.$.MicroPy.")
            text = step("adfs::4.$.MicroPy.install")
            expect(text, "MicroPython is in adfs::0.$.micropy", f"installing {', '.join(programs)}")
            run_programs(programs, "")
        expect(step("copy adfs::0.$.micropy.licence-txt"), "BSD 2-Clause License", "licence-txt")

    for builds in make_dist.ADL_GROUPS:
        name = f"{stem}-{'-'.join(builds)}.adl"
        shutil.copyfile(ROOT_DIRPATH / "dist" / name, work_dirpath / name)
    if not arguments.adfs_only:
        machine(panos_test.PRESET, floppies)
    machine(LARGE_PRESET, adfs_floppies)
    print("check-dist: all as expected" if failures == 0 else f"check-dist: {failures} failed")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
