#!/usr/bin/env python3
"""Run Python scripts on emulated Panos and take a picture of the BBC Micro's screen after each.

    VARIANT=extra uv run python tools/panos-shot.py SCRIPT.py... [--out build/shots]

For what a script draws through the beeb module, which a test of its text can't see. Links MicroPython as
tools/panos-test.py does (and with its disc), runs each script with `micropy`, then saves the frame as
OUT/NAME.png, at 640 by 512 so that it looks as on a monitor, and prints what the script printed and the state
of each sound channel that isn't silent, as the script left it.
"""

import argparse
import importlib.util
import sys
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("panos_test", ROOT_DIRPATH / "tools" / "panos-test.py")
panos_test = importlib.util.module_from_spec(spec)
spec.loader.exec_module(panos_test)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("scripts", nargs="*", type=Path)
    parser.add_argument("--repl", type=Path, action="append", default=[],
                        help="a file of lines to type at the REPL, one at a time, as Python: a blank line ends a block; "
                             "the picture is NAME.png")
    parser.add_argument("--program", default="micropy", help="the program's name on the disc (always linked as micropy)")
    parser.add_argument("--out", type=Path, default=ROOT_DIRPATH / "build" / "shots")
    parser.add_argument("--work", type=Path, default=ROOT_DIRPATH / "build" / "panos-shot")
    parser.add_argument("--speed", default="50")
    parser.add_argument("--timeout", type=float, default=600, help="emulated seconds for each script")
    arguments = parser.parse_args()

    work_dirpath = arguments.work.resolve()
    if work_dirpath.exists():
        import shutil
        shutil.rmtree(work_dirpath)
    (work_dirpath / "console").mkdir(parents=True)
    arguments.out.mkdir(parents=True, exist_ok=True)
    scripts = [path.resolve() for path in arguments.scripts]
    names = panos_test.make_disc(work_dirpath, scripts)

    panos = panos_test.Panos(work_dirpath, arguments.speed)
    try:
        panos.start()
        text, at_prompt, seconds = panos.run(panos_test.LINK_COMMAND, timeout=1800)
        code = panos.result_code()
        if not at_prompt or code != "16_0":
            sys.exit(f"panos-shot: the link failed: {code}: {text.strip()}")
        for script_filepath, name in names.items():
            text, at_prompt, seconds = panos.run(f"micropy {name}-py", timeout=arguments.timeout)
            image = panos.console._bbc.video.capture_frame().to_pil_image().convert("RGB")
            image = image.resize((640, 512))   # as on a 4:3 monitor, whatever the mode's pixels
            png_filepath = arguments.out / f"{script_filepath.stem}.png"
            image.save(png_filepath)
            state = "" if at_prompt else " (still running)"
            print(f"== {script_filepath.name}: {seconds:.1f} s{state}, {png_filepath}")
            print(text.rstrip())
            for channel in panos.console._bbc.sound.state().channels:
                if not channel.is_silent:
                    print(f"  sound channel {channel.mos_channel}: {channel}")
        for repl_filepath in arguments.repl:
            # The REPL, as a user would start it
            panos.run("set dir adfs::0.$.work")
            panos.console.run("micropy", prompt=">>>", timeout=arguments.timeout)
            in_block = False
            for line in repl_filepath.read_text().splitlines():
                if in_block and not line.strip():
                    # A blank line ends the block: DELETE takes away the indent the REPL put in, then RETURN
                    panos.console._bbc.keyboard.press_delete()
                    line, prompt, in_block = "", ">>>", False
                else:
                    # The REPL indents a line in a block itself (one level deep)
                    in_block = in_block or line.rstrip().endswith(":")
                    line, prompt = line.strip(), "..." if in_block else ">>>"
                result = panos.console.run(line, prompt=prompt, timeout=arguments.timeout)
                if not result.at_prompt:
                    sys.exit(f"panos-shot: no {prompt} after {line!r}")
            image = panos.console._bbc.video.capture_frame().to_pil_image().convert("RGB")
            png_filepath = arguments.out / f"{repl_filepath.stem}.png"
            image.resize((640, 512)).save(png_filepath)
            print(f"== {repl_filepath.name}: {png_filepath}")
            # Beebium can't type CTRL-D, which leaves the REPL: start again, with the linked program on the disc
            panos.stop()
            panos.start()
    finally:
        panos.stop()


if __name__ == "__main__":
    main()
