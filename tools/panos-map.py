"""Find where each function of MicroPython is in the 32016's memory, and attribute a profile's samples to them.

    uv run python tools/panos-map.py [--ram build/profile/ram.bin] [--samples build/profile/samples.json]

Acorn's linker writes no map, so this makes one. Each source of ports/panos/build-panos-VARIANT/objects.txt (VARIANT from the environment, minimal by default) is compiled again
with panos-pcc -S, and assembled by panasm (from ~/Code/panasm) with a listing, which gives the offset and bytes of each
function in the module's code. Windows of those bytes are looked for in a dump of RAM (tools/panos-profile.py --dump);
the module's base is where most of them agree. The map goes to build/profile/map.json, and with samples, a profile by
function is printed.
"""

import argparse
import os
import json
import re
import subprocess
import sys
import tempfile
from bisect import bisect_right
from collections import Counter
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
PORT_DIRPATH = ROOT_DIRPATH / "ports" / "panos"
VARIANT = os.environ.get("VARIANT", "minimal")
BUILD_DIRPATH = PORT_DIRPATH / f"build-panos-{VARIANT}"
PANASM_PROJECT_DIRPATH = Path.home() / "Code" / "panasm"
WINDOW = 24
LISTING_LINE = re.compile(r"^([0-9A-F]{6})?\s*((?:[0-9A-F]{2} )*)\s*\d+\s+(.*)$")


def source_for(object_filepath):
    relative = object_filepath.relative_to(BUILD_DIRPATH).with_suffix(".c")
    for candidate in (PORT_DIRPATH / relative, ROOT_DIRPATH / "micropython" / relative):
        if candidate.is_file():
            return candidate
    sys.exit(f"panos-map: no source for {object_filepath}")


def listing(source_filepath, work_dirpath):
    """The module's code bytes, and its functions as (offset, name), from panasm's listing."""
    panos_pcc = subprocess.run([ROOT_DIRPATH / "tools" / "pcc-cc", "--library"], capture_output=True, text=True,
                               check=True).stdout.strip()
    panos_pcc = str(Path(panos_pcc).parent.parent / "bin" / "panos-pcc")
    includes = [f"-I{PORT_DIRPATH / 'variants' / VARIANT}", f"-I{PORT_DIRPATH}", f"-I{ROOT_DIRPATH / 'micropython'}", f"-I{BUILD_DIRPATH}"]
    subprocess.run([panos_pcc, "-S", *includes, "-o", work_dirpath / "m.s", source_filepath], check=True)
    subprocess.run(["uv", "run", "--quiet", "--project", PANASM_PROJECT_DIRPATH, "panasm", "asm", work_dirpath / "m.s",
                    "--format", "aof", "-o", work_dirpath / "m.aof", "-l", work_dirpath / "m.lst"], check=True,
                   capture_output=True)
    code = bytearray()
    functions = []
    section = None
    for line in (work_dirpath / "m.lst").read_text().splitlines():
        match = LISTING_LINE.match(line)
        if not match:
            continue
        address = int(match.group(1), 16) if match.group(1) else None
        data, text = match.group(2).split(), match.group(3).strip()
        if text.startswith("."):
            word = text.split()[0]
            if word in (".program", ".static", ".bss", ".data"):
                section = word
        if section != ".program" or address is None:
            continue
        if text.endswith(":") and not text.startswith(".L") and " " not in text:
            functions.append((address, text[:-1].lstrip("_")))
        if data:
            code[address:address + len(data)] = bytes(int(value, 16) for value in data)
    return bytes(code), functions


def find_base(code, ram):
    votes = Counter()
    for offset in range(0, max(len(code) - WINDOW, 1), WINDOW):
        window = code[offset:offset + WINDOW]
        if len(window) < WINDOW or window.count(0) > WINDOW // 2:
            continue
        found = ram.find(window)
        if found >= 0 and ram.find(window, found + 1) < 0:
            votes[found - offset] += 1
    if not votes:
        return None, 0
    base, count = votes.most_common(1)[0]
    return base, count


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ram", type=Path, default=ROOT_DIRPATH / "build" / "profile" / "ram.bin")
    parser.add_argument("--samples", type=Path, default=ROOT_DIRPATH / "build" / "profile" / "samples.json")
    parser.add_argument("--top", type=int, default=40)
    arguments = parser.parse_args()
    ram = arguments.ram.read_bytes()

    entries = []  # (address, function, module)
    with tempfile.TemporaryDirectory(prefix="panos-map.") as work:
        for line in (BUILD_DIRPATH / "objects.txt").read_text().split():
            object_filepath = (PORT_DIRPATH / line).resolve()
            code, functions = listing(source_for(object_filepath), Path(work))
            if not functions:
                continue
            base, votes = find_base(code, ram)
            module = str(object_filepath.relative_to(BUILD_DIRPATH))
            if base is None:
                print(f"panos-map: {module} not found in RAM", file=sys.stderr)
                continue
            for offset, name in functions:
                entries.append((base + offset, name, module))
            entries.append((base + len(code), "(end of " + module + ")", module))
    entries.sort()
    map_filepath = ROOT_DIRPATH / "build" / "profile" / "map.json"
    map_filepath.write_text(json.dumps([[f"{a:06x}", n, m] for a, n, m in entries], indent=0))
    print(f"{len(entries)} symbols mapped; {map_filepath}")

    if arguments.samples.is_file():
        samples = {int(pc, 16): n for pc, n in json.loads(arguments.samples.read_text()).items()}
        addresses = [entry[0] for entry in entries]
        by_function = Counter()
        for pc, n in samples.items():
            index = bisect_right(addresses, pc) - 1
            name = "(outside)" if index < 0 or entries[index][1].startswith("(end") else entries[index][1]
            by_function[name] += n
        total = sum(samples.values())
        for name, n in by_function.most_common(arguments.top):
            print(f"  {100 * n / total:5.1f}%  {n:5d}  {name}")


if __name__ == "__main__":
    main()
