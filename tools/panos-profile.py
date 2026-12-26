"""Profile a Panos command by sampling the 32016's program counter, in emulation.

    uv run python tools/panos-profile.py DISC.dat COMMAND [--skip SECONDS] [--samples N] [--period CLOCKS]

DISC.dat is a hard disc with the program on it, such as build/panos-test/disc.dat after tools/panos-test.py has
linked MicroPython there; it is copied, and the copy used. COMMAND is typed in $.work. After --skip emulated seconds,
the PC is read every --period coprocessor clocks (a prime, so as not to beat with a loop), with both processors
stopped, so the program's own timing is not disturbed. The histogram of PCs, by 16-byte block, is written to
build/profile/samples.json and summarised, and the RAM to build/profile/ram.bin, for tools/panos-map.py.
"""

import argparse
import json
import os
import shutil
from collections import Counter
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
PRESET = "model-b-plus-32016-copro"
COPRO_HZ = 6_000_000


def widen_breakpoints(debugger):
    """Beebium 0.30.0's run_to_cycle stops with a breakpoint on 0-FFFF, the 6502's address space, so on the 32016 it
    fires only while the PC happens to be below 64 KB. Cover the 32016's 24-bit space instead."""
    original = debugger.breakpoint

    def breakpoint(address, *, end_address=0, **options):
        if address == 0 and end_address == 0x10000:
            end_address = 0x1000000
        return original(address, end_address=end_address, **options)

    debugger.breakpoint = breakpoint


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("disc", type=Path)
    parser.add_argument("command")
    parser.add_argument("--skip", type=float, default=12.0)
    parser.add_argument("--samples", type=int, default=3000)
    parser.add_argument("--period", type=int, default=5987)
    parser.add_argument("--dump", type=lambda text: int(text, 0), default=0x100000,
                        help="bytes of RAM, from 0, to write to build/profile/ram.bin after sampling (default 1 MB)")
    arguments = parser.parse_args()

    work_dirpath = ROOT_DIRPATH / "build" / "profile"
    shutil.rmtree(work_dirpath, ignore_errors=True)
    (work_dirpath / "console").mkdir(parents=True)
    shutil.copy(arguments.disc, work_dirpath / "disc.dat")
    shutil.copy(arguments.disc.with_suffix(".dsc"), work_dirpath / "disc.dsc")
    os.environ["BEEBIUM_CONSOLE_DIRPATH"] = str(work_dirpath / "console")
    from beebium.console.session import Console

    console = Console.launch("profile", preset=PRESET, server_args=[
        "--speed", "50", "--scsi-hdd", f"id=disc:image={work_dirpath / 'disc.dat'}"])
    try:
        console.run("*Panos", prompt="->", timeout=120)
        console.run("set dir adfs::0.$.work", prompt="->")
        console.run(arguments.command, wait=False)
        copro = console._bbc.connect_coprocessor()
        widen_breakpoints(copro.debugger)
        resume = lambda: console._bbc.debugger.run(run_counterpart=True)
        console._bbc.debugger.stop()   # run_to_cycle resumes the machine itself
        target = copro.debugger.cycle_count + int(arguments.skip * COPRO_HZ)
        copro.debugger.run_to_cycle(target, clock_hz=COPRO_HZ, wall_timeout=600, stop_counterpart=True, resume=resume)
        samples = Counter()
        for _ in range(arguments.samples):
            copro.debugger.run_to_cycle(copro.debugger.cycle_count + arguments.period, clock_hz=COPRO_HZ,
                                        wall_timeout=30, stop_counterpart=True, resume=resume)
            samples[copro.cpu.registers["PC"]] += 1
        if arguments.dump:
            ram = copro.memory.region("ram").peek
            chunks = [ram.read(address, 0x10000) for address in range(0, arguments.dump, 0x10000)]
            (work_dirpath / "ram.bin").write_bytes(b"".join(bytes(chunk) for chunk in chunks))
        resume()
    finally:
        console.stop()

    (work_dirpath / "samples.json").write_text(json.dumps({f"{pc:06x}": n for pc, n in samples.most_common()}))
    total = sum(samples.values())
    rom = sum(n for pc, n in samples.items() if pc >= 0xF00000)
    print(f"{total} samples; {100 * rom / total:.1f}% in Pandora's ROM (F00000 up)")
    blocks = Counter()
    for pc, n in samples.items():
        blocks[pc & ~0xFF] += n
    print("by 256-byte block:")
    for block, n in blocks.most_common(25):
        print(f"  {block:06x}  {n:5d}  {100 * n / total:5.1f}%")


if __name__ == "__main__":
    main()
