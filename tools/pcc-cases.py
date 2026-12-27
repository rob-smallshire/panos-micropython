"""Run the C programs of tests/pcc on the host and on emulated Panos, and compare what they print.

    uv run python tools/pcc-cases.py [CASE.c ...]

Each was a fault in PCC, its library or Panos that MicroPython met, and is kept as a regression test once fixed.
On the host each is compiled with cc -funsigned-char; for Panos with the panos-pcc that tools/pcc-cc uses, linked
there with PCC's library, and run, from a DFS floppy. A case passes when both print the same. Times are emulated.
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
PRESET = "model-b-plus-32016-copro"


def panos_pcc():
    library_filepath = subprocess.run([ROOT_DIRPATH / "tools" / "pcc-cc", "--library"], capture_output=True, text=True,
                                      check=True).stdout.strip()
    return Path(library_filepath).parent.parent / "bin" / "panos-pcc", Path(library_filepath)


def main():
    cases = [Path(name).resolve() for name in sys.argv[1:]] or sorted((ROOT_DIRPATH / "tests" / "pcc").glob("*.c"))
    compiler_filepath, library_filepath = panos_pcc()
    work_dirpath = ROOT_DIRPATH / "build" / "pcc-cases"
    shutil.rmtree(work_dirpath, ignore_errors=True)
    (work_dirpath / "console").mkdir(parents=True)

    expected = {}
    names = {}
    for number, case_filepath in enumerate(cases, 1):
        name = f"c{number:02d}"   # a DFS name has at most 7 characters
        names[case_filepath] = name
        host_filepath = work_dirpath / name
        subprocess.run(["cc", "-funsigned-char", "-w", "-o", host_filepath, case_filepath], check=True)
        expected[case_filepath] = subprocess.run([host_filepath], capture_output=True, text=True).stdout
        subprocess.run([compiler_filepath, "-o", work_dirpath / f"{name}.aof", case_filepath], check=True)

    os.environ["BEEBIUM_CONSOLE_DIRPATH"] = str(work_dirpath / "console")
    from beebium.console.session import Console
    console = Console.launch("pcc-cases", preset=PRESET, server_args=["--speed", "50"])
    failures = 0
    try:
        def panos(line, timeout=300):
            result = console.run(line, prompt="->", timeout=timeout)
            text = result.data.decode("utf-8", "replace").replace("\r", "")
            first, _, rest = text.partition("\n")
            text = rest if first.strip() == line else text
            text = text.rstrip()
            if text.endswith("->"):
                text = text[:-2]
            return text, result.at_prompt

        panos("*Panos", timeout=120)
        files = {"q.pcc": library_filepath.read_bytes()}
        for name in names.values():
            files[f"o.{name}"] = (work_dirpath / f"{name}.aof").read_bytes()
        console.put(files)
        panos("set dir dfs::0")
        for case_filepath, name in names.items():
            linked, at_prompt = panos(f"link {name} pcc,c,pas")
            actual, at_prompt = panos(name, timeout=120)
            # A DFS floppy holds only a few linked programs: make room for the next
            panos(f"delete {name}-rif -noconfirm")
            outcome = "pass" if at_prompt and actual.strip() == expected[case_filepath].strip() else "FAIL"
            failures += outcome != "pass"
            print(f"{outcome}  {case_filepath.name}")
            if outcome != "pass":
                print(f"  host:\n{expected[case_filepath]}  panos:\n{actual}\n  link: {linked}")
    finally:
        console.stop()
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
