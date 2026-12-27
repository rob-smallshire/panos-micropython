#!/usr/bin/env python3
"""Install MicroPython from the floppies in dist/ on emulated Panos, as a user would, and run it.

    uv run python tools/check-dist.py

On a fresh copy of the preset's hard disc, with disc 1 in drive 0: dfs::0.install; then disc 2 in its place and
the line disc 1's install gives. Then, in the directory it made, each example and a few lines of Python, which
must give what is expected. The ADFS floppy and the zip are not tried: Beebium 0.30.0 has no 32016 that reads an
ADFS floppy, and no file server preset with a 32016 set up for Panos.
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

CHECK_PY = b"""import sys
print(sys.implementation.name, 2**100, 1/3, float('inf'), -float('inf') < 0)
with open('check-txt', 'w') as f:
    f.write('written on Panos')
print(open('check-txt').read())
"""

EXPECTED = {
    "point-py": "POINT(600, 600) = 2",
    "sound-py": "free in queue 3:",
    "lines-py": "",
    "check-py": "micropython 1267650600228229401496703205376 0.3333333333333333 inf True\nwritten on Panos",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "check-dist")
    parser.add_argument("--speed", default="50")
    arguments = parser.parse_args()
    version = (ROOT_DIRPATH / "panos" / "VERSION").read_text().strip().replace(".", "_")
    disc_filepaths = [ROOT_DIRPATH / "dist" / f"micropython-{version}-{n}.ssd" for n in (1, 2)]

    work_dirpath = arguments.work.resolve()
    if work_dirpath.exists():
        shutil.rmtree(work_dirpath)
    (work_dirpath / "console").mkdir(parents=True)
    panos_test.make_disc(work_dirpath, [])
    from oaknut.adfs import ADFS
    with ADFS.from_file(work_dirpath / "disc.dat") as disc:
        (disc.root / "work" / "_py").mkdir()
        (disc.root / "work" / "_py" / "check").write_bytes(CHECK_PY)
    # Copies, as the guest may write to a disc
    copies = []
    for disc_filepath in disc_filepaths:
        copies.append(work_dirpath / disc_filepath.name)
        shutil.copyfile(disc_filepath, copies[-1])

    panos = panos_test.Panos(work_dirpath, arguments.speed)
    failures = 0
    try:
        panos.console = panos.Console.launch("check-dist", preset=panos_test.PRESET, server_args=[
            "--speed", arguments.speed, "--scsi-hdd", f"id=disc:image={work_dirpath / 'disc.dat'}",
            "--floppy", f"0:{copies[0]}"])
        panos.run("*Panos", timeout=120)

        def step(line, timeout=600):
            text, at_prompt, seconds = panos.run(line, timeout=timeout)
            print(f"-> {line}    ({seconds:.0f} s)\n{text.rstrip()}")
            if not at_prompt:
                sys.exit("check-dist: no prompt")
            return text

        step("dfs::0.install")
        drive = panos.console._bbc.disc.drive(0)
        drive.eject()
        drive.wait_for_eject()
        drive.insert(copies[1])
        step("dfs::0.install -dir adfs::0.$.micropy")
        step("copy adfs::0.$.work.check-py -to check-py")
        for name, expected in EXPECTED.items():
            text = step(f"micropy {name}")
            if expected not in text.replace("\r", "") or "Error" in text:
                print(f"check-dist: {name} did not give {expected!r}")
                failures += 1
    finally:
        panos.stop()
    print("check-dist: all as expected" if failures == 0 else f"check-dist: {failures} failed")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
