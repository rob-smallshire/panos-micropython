#!/usr/bin/env python3
"""Link MicroPython on emulated Panos and copy the program out, for the discs and archives in dist/.

    uv run python tools/panos-link.py float extra

For each variant, which must be built first (make TARGET=panos VARIANT=... in ports/panos), this links the objects
with Acorn's linker as tools/panos-test.py does, on a fresh copy of the preset's hard disc, and writes
build/panos/micropy-VARIANT-rif, the program, and build/panos/micropy-VARIANT-map, the link map.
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


def link(variant, work_dirpath, out_dirpath, speed):
    from oaknut.adfs import ADFS

    if work_dirpath.exists():
        shutil.rmtree(work_dirpath)
    (work_dirpath / "console").mkdir(parents=True)
    panos_test.VARIANT = variant
    panos_test.make_disc(work_dirpath, [])
    panos = panos_test.Panos(work_dirpath, speed)
    try:
        panos.start()
        text, at_prompt, seconds = panos.run(panos_test.LINK_COMMAND, timeout=1800)
        code = panos.result_code()
        if not at_prompt or code != "16_0":
            sys.exit(f"panos-link: the link of {variant} failed: {code}: {text.strip()}")
    finally:
        panos.stop()
    with ADFS.from_file(work_dirpath / "disc.dat") as disc:
        sizes = {}
        for kind in ("rif", "map"):
            data = (disc.root / "work" / f"_{kind}" / "micropy").read_bytes()
            (out_dirpath / f"micropy-{variant}-{kind}").write_bytes(data)
            sizes[kind] = len(data)
    print(f"{variant}: micropy-{variant}-rif, {sizes['rif']} bytes, linked in {seconds:.0f} emulated seconds")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("variants", nargs="+")
    parser.add_argument("--out", type=Path, default=ROOT_DIRPATH / "build" / "panos")
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "panos-link")
    parser.add_argument("--speed", default="50")
    arguments = parser.parse_args()
    arguments.out.mkdir(parents=True, exist_ok=True)
    for variant in arguments.variants:
        link(variant, arguments.work.resolve() / variant, arguments.out.resolve(), arguments.speed)


if __name__ == "__main__":
    main()
