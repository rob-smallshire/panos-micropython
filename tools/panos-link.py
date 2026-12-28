#!/usr/bin/env python3
"""Link MicroPython for Panos, on this machine, for the discs and archives in dist/.

    uv run python tools/panos-link.py float extra

For each variant, which must be built first (make TARGET=panos VARIANT=... in ports/panos), this links the objects
with panos-pcc --link as tools/panos-test.py does, and writes build/panos/micropy-VARIANT-rif, the program, and
build/panos/micropy-VARIANT-map, the link map (panlink's, not in the form of Acorn's linker's).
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


def link(variant, work_dirpath, out_dirpath, speed=None):
    """VARIANT linked in WORK_DIRPATH, and copied to OUT_DIRPATH as micropy-VARIANT-rif and micropy-VARIANT-map.
    SPEED is not used: the link runs on this machine."""
    if work_dirpath.exists():
        shutil.rmtree(work_dirpath)
    panos_test.VARIANT = variant
    seconds = panos_test.link(work_dirpath)
    sizes = {}
    for kind in ("rif", "map"):
        data = (work_dirpath / f"micropy.{kind}").read_bytes()
        (out_dirpath / f"micropy-{variant}-{kind}").write_bytes(data)
        sizes[kind] = len(data)
    print(f"{variant}: micropy-{variant}-rif, {sizes['rif']} bytes, linked in {seconds:.1f} s")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("variants", nargs="+")
    parser.add_argument("--out", type=Path, default=ROOT_DIRPATH / "build" / "panos")
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "panos-link")
    parser.add_argument("--speed", default="50", help="not used: kept for scripts that give it")
    arguments = parser.parse_args()
    arguments.out.mkdir(parents=True, exist_ok=True)
    for variant in arguments.variants:
        link(variant, arguments.work.resolve() / variant, arguments.out.resolve(), arguments.speed)


if __name__ == "__main__":
    main()
