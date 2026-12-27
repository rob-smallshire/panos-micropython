#!/usr/bin/env python3
"""Make MicroPython's discs and archive in dist/: every build, in every format.

    uv run python tools/panos-link.py extra float core minimal
    uv run python tools/make-dist.py

The version is MicroPython's and the port's release, from micropython/py/mpconfig.h and ports/panos/mpconfigport.h:
1.29.0-1 gives, with _ for . in the names:

  micropython-1_29_0-1-BUILD-N.ssd  each build on DFS floppies, as many as it needs, each with an install-cmd: the
                                    first makes the directory and copies its part, the last joins them all, as no
                                    DFS side holds a whole build
  micropython-1_29_0-1-extra.adl    ADFS L floppies, each a directory MicroPy as Panos keeps it on ADFS, with an
  ...-float.adl, ...-core-minimal.adl  install-cmd to copy it to a hard disc: for a 32016 at 8 or 10 MHz with an ADFS
                                    other than 1.40, which reads them, or to copy to a file server
  micropython-1_29_0-1.zip          every build in one directory MicroPy, for an Econet file server

How Panos names files on each filing system, and what to watch for in making these, is in acorn-32016-notes,
filing-systems/names.md and guides/discs-and-archives.md.
"""

import argparse
import json
import math
import re
import subprocess
import sys
from pathlib import Path

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
PANOS_DIRPATH = ROOT_DIRPATH / "panos"
EXAMPLES_DIRPATH = ROOT_DIRPATH / "ports" / "panos" / "examples"

# Each build, its program's name on Panos, and what it is, for the floppies' readmes
BUILDS = {
    "extra": ("micropy", "Floats in double precision, integers of any size, files, json, re,\n"
                         "struct, random, collections, array, binascii, hashlib, deflate,\n"
                         "framebuf, asyncio and more, and the beeb module."),
    "float": ("mpfloat", "MicroPython's core features, floats in double precision, integers\n"
                         "of any size, files, and the beeb module."),
    "core": ("mpcore", "MicroPython's core features, integers of any size, files, and the\n"
                       "beeb module; no floats."),
    "minimal": ("mpminimal", "The language alone, with the beeb module: no floats, files, big\n"
                             "integers or % formatting."),
}
# The ADFS floppies: 640 KB each, so the two smallest builds share one
ADL_GROUPS = [["extra"], ["float"], ["core", "minimal"]]
# Examples: the name on Panos (-py, but -txt on DFS, which has no letter for -py) and the file
EXAMPLES = {"lines": "beeb_lines.py", "sound": "beeb_sound.py", "point": "beeb_point.py", "logo": "python_logo.py"}
DIRECTORY = "adfs::0.$.micropy"
ADL_FROM = "adfs::4.$.MicroPy"
DFS_SECTORS = 800 - 2          # an 80-track side, less its catalogue
STAMP = "1986-12-20T12:00:00"  # Panos 1.40 shows no date for 2026


def licence():
    """licence-txt: the licences of everything linked into the programs, from the files themselves, as MIT and BSD
    licences ask that their notices go with every copy, and with a binary in its documentation."""
    pcc_library_filepath = Path(subprocess.run([ROOT_DIRPATH / "tools" / "pcc-cc", "--library"], capture_output=True,
                                               text=True, check=True).stdout.strip())
    pcc_licences = (pcc_library_filepath.parent.parent / "LICENSES.txt").read_text()
    # Part 2 covers PCC's library, the one part of PCC linked into the programs
    pcc_library_licence = pcc_licences[pcc_licences.index("2. THE COMMAND"):pcc_licences.index("\n3. PANASM")]
    rule = "-" * 78
    micropython_licence = (ROOT_DIRPATH / "micropython" / "LICENSE").read_text()
    # The MIT License, without the list of other ports' third-party code that follows it
    micropython_licence = micropython_licence[:micropython_licence.index("\n----")]
    text = "\n".join([
        "MICROPYTHON for Panos: the licences of what is in its programs",
        "",
        "Each program (micropy-rif, mpfloat-rif, mpcore-rif, mpminimal-rif) holds",
        "MicroPython, the work done to port it to Panos, PCC's C library, and Acorn's",
        "libraries c, pas and panos, which came with Panos. Their notices follow:",
        "the port's, MicroPython's, then PCC's library's.",
        "",
        rule,
        (ROOT_DIRPATH / "LICENSE").read_text().rstrip(),
        "",
        rule,
        "MICROPYTHON",
        "",
        micropython_licence.rstrip(),
        "",
        rule,
        "PCC: " + pcc_library_licence.rstrip(),
        "",
    ])
    text.encode("ascii")   # Panos shows only ASCII
    return text


def version():
    mpconfig = (ROOT_DIRPATH / "micropython" / "py" / "mpconfig.h").read_text()
    parts = [re.search(rf"#define MICROPY_VERSION_{part} (\d+)", mpconfig).group(1)
             for part in ("MAJOR", "MINOR", "MICRO")]
    port = (ROOT_DIRPATH / "ports" / "panos" / "mpconfigport.h").read_text()
    release = re.search(r'#define MICROPY_PANOS_RELEASE "(\w+)"', port).group(1)
    return ".".join(parts), release


class Disc:
    """oaknut's disc command, from the environment uv runs this in."""

    def __init__(self):
        self.command = Path(sys.executable).parent / "disc"

    def __call__(self, *arguments):
        subprocess.run([self.command, *map(str, arguments)], check=True, stdout=subprocess.DEVNULL)


def sectors(length):
    return max(1, math.ceil(length / 256))


def cmd(lines):
    return "".join(line + "\n" for line in lines).encode("ascii")


def ssd_installers(program, build, count):
    """install-cmd for each of COUNT floppies of PROGRAM."""
    installers = []
    for number in range(1, count + 1):
        lines = [
            f"$ .key Dir[{DIRECTORY}]",
            f"$ . Install {program}, MicroPython's {build} build, on a hard disc from its",
            f"$ . {count} floppies. This is disc {number}; with it in drive 0:",
            f"$ .    install                         to {DIRECTORY}",
            "$ .    install -dir adfs::0.$.python   or to another directory",
        ]
        if number == 1:
            # Without -force, a directory that is there already gives "Already exists" and the command file goes
            # on; with it, create would replace the directory, and refuse one with files in it (CambZ)
            lines.append("$ create -dir <Dir>")
            lines += [f"$ copy dfs::0.{name}-txt -to <Dir>.{name}-py -force" for name in EXAMPLES]
            lines.append("$ copy dfs::0.guide-txt -to <Dir>.readme-txt -force")
            lines.append("$ copy dfs::0.licence-txt -to <Dir>.licence-txt -force")
        if number < count:
            lines += [
                f"$ copy dfs::0.part{number}-rif -to <Dir>.{program}{number}-rif -force",
                f"$ .echo Now put disc {number + 1} in drive 0, and type: dfs::0.install -dir <Dir>",
            ]
        else:
            # copy appends each file after the first to the one it makes
            parts = [f"<Dir>.{program}{n}-rif" for n in range(1, count)] + [f"dfs::0.part{count}-rif"]
            lines.append(f"$ copy {','.join(parts)} -to <Dir>.{program}-rif -force")
            lines += [f"$ delete <Dir>.{program}{n}-rif -noconfirm" for n in range(1, count)]
            lines += [
                "$ set dir <Dir>",
                f"$ .echo {program} is in <Dir>, now the current directory. Type: {program}",
            ]
        installers.append(cmd(lines))
    return installers


def adl_installer(programs):
    lines = [
        f"$ .key Dir[{DIRECTORY}],From[{ADL_FROM}]",
        f"$ . Copy {', '.join(programs)} from this ADFS floppy to a hard disc:",
        f"$ .    install                         to {DIRECTORY}",
        "$ .    install -dir adfs::0.$.python   or to another directory",
        "$ .    install -from adfs::5.$.MicroPy from the second floppy drive",
        "$ create -dir <Dir>",
    ]
    # One copy for each: copy with several sources joins them
    lines += [f"$ copy <From>.{program}-rif -to <Dir> -force" for program in programs]
    lines += [f"$ copy <From>.{name}-py -to <Dir> -force" for name in EXAMPLES]
    lines += [
        "$ copy <From>.readme-txt -to <Dir> -force",
        "$ copy <From>.licence-txt -to <Dir> -force",
        "$ set dir <Dir>",
        f"$ .echo MicroPython is in <Dir>, now the current directory. Type: {programs[0]}",
    ]
    return cmd(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--programs", type=Path, default=ROOT_DIRPATH / "build" / "panos",
                        help="where tools/panos-link.py wrote micropy-BUILD-rif")
    parser.add_argument("--out", type=Path, default=ROOT_DIRPATH / "dist")
    arguments = parser.parse_args()
    mp_version, release = version()
    full_version = f"{mp_version}-{release}"
    stem = f"micropython-{full_version.replace('.', '_')}"
    programs = {}
    for build in BUILDS:
        filepath = arguments.programs / f"micropy-{build}-rif"
        if not filepath.exists():
            sys.exit(f"make-dist: no {filepath}: run tools/panos-link.py {' '.join(BUILDS)}")
        programs[build] = filepath.read_bytes()
    work_dirpath = ROOT_DIRPATH / "build" / "dist"
    work_dirpath.mkdir(parents=True, exist_ok=True)
    arguments.out.mkdir(parents=True, exist_ok=True)
    for old_filepath in arguments.out.glob("micropython-*"):
        old_filepath.unlink()
    disc = Disc()

    def file(name, data):
        filepath = work_dirpath / name
        filepath.write_bytes(data)
        return filepath

    guide = (PANOS_DIRPATH / "readme.txt").read_text()
    guide = guide.replace("@VERSION@", full_version).replace("@MPVERSION@", mp_version).replace("@RELEASE@", release)
    for build, data in programs.items():
        guide = guide.replace(f"@SIZE_{build}@", str(round(len(data) / 1024)))
    guide_filepath = file("guide.txt", guide.encode("ascii"))
    licence_filepath = file("licence.txt", licence().encode("ascii"))
    example_filepaths = {name: EXAMPLES_DIRPATH / filename for name, filename in EXAMPLES.items()}
    made = []

    # DFS floppies: on DFS a Panos file name-type is t.name, t a letter for the type: r for -rif, e for -cmd, t for
    # -txt. Disc 1 also has the examples and the guide; every disc its install and readme.
    for build, (program, about) in BUILDS.items():
        data = programs[build]
        first_disc_sectors = 2 * 4 + sectors(licence_filepath.stat().st_size) + sectors(len(guide)) + sum(sectors(path.stat().st_size)
                                                                 for path in example_filepaths.values())
        count = 2
        while sectors(math.ceil(len(data) / count)) + first_disc_sectors > DFS_SECTORS:
            count += 1
        part_length = math.ceil(len(data) / count)
        installers = ssd_installers(program, build, count)
        for number in range(1, count + 1):
            image_filepath = arguments.out / f"{stem}-{build}-{number}.ssd"
            disc("create", image_filepath, "--title", f"MPY {build.upper()[:5]} {number}")

            def add(inner, filepath):
                disc("put", "--meta-format", "none", f"{image_filepath}:{inner}", filepath)

            readme = (PANOS_DIRPATH / "disc.txt").read_text()
            for key, value in (("VERSION", full_version), ("PROGRAM", program), ("BUILD", build),
                               ("DISC", str(number)), ("DISCS", str(count)), ("ABOUT", about)):
                readme = readme.replace(f"@{key}@", value)
            add("e.install", file(f"install-{build}-{number}.cmd", installers[number - 1]))
            add("t.readme", file(f"readme-{build}-{number}.txt", readme.encode("ascii")))
            add("t.licence", licence_filepath)
            add(f"r.part{number}", file(f"{build}-part{number}", data[(number - 1) * part_length:number * part_length]))
            if number == 1:
                add("t.guide", guide_filepath)
                for name, filepath in example_filepaths.items():
                    add(f"t.{name}", filepath)
            made.append(image_filepath)

    # ADFS and NFS keep name-type as _type.name: the file name in the directory _type, with the RISC OS filetype
    # &FFF, which Panos gives every file, and a date in the 1980s
    def tree(image_filepath, builds, install):
        disc("create", image_filepath)
        kinds = ["rif", "txt", "py"] + (["cmd"] if install else [])
        for directory in ["MicroPy"] + [f"MicroPy._{kind}" for kind in kinds]:
            disc("mkdir", f"{image_filepath}:{directory}")
            disc("set-datestamp", f"{image_filepath}:{directory}", STAMP)

        def put(inner, filepath):
            disc("put", "--meta-format", "none", "--filetype", "0xfff", "--datestamp", STAMP, "--access", "WR/R",
                 f"{image_filepath}:MicroPy.{inner}", filepath)

        names = [BUILDS[build][0] for build in builds]
        for build, program in zip(builds, names):
            put(f"_rif.{program}", arguments.programs / f"micropy-{build}-rif")
        put("_txt.readme", guide_filepath)
        put("_txt.licence", licence_filepath)
        for name, filepath in example_filepaths.items():
            put(f"_py.{name}", filepath)
        if install:
            put("_cmd.install", file(f"install-{'-'.join(builds)}.cmd", adl_installer(names)))
        made.append(image_filepath)

    for builds in ADL_GROUPS:
        tree(arguments.out / f"{stem}-{'-'.join(builds)}.adl", builds, install=True)
    tree(arguments.out / f"{stem}.zip", list(BUILDS), install=False)

    for filepath in made:
        print(f"{filepath.stat().st_size:8d}  {filepath.relative_to(ROOT_DIRPATH)}")

    # What was made, for tools/generate_readme.py, so that the documents name the discs as they are
    manifest = {
        "version": full_version,
        "micropython_version": mp_version,
        "release": release,
        "file_version": full_version.replace(".", "_"),
        "builds": [{"build": build, "program": program, "kilobytes": round(len(programs[build]) / 1024),
                    "ssds": [path.name for path in made if path.name.startswith(f"{stem}-{build}-")
                             and path.suffix == ".ssd"]}
                   for build, (program, _) in BUILDS.items()],
        "adls": [{"name": f"{stem}-{'-'.join(builds)}.adl", "programs": [BUILDS[build][0] for build in builds]}
                 for builds in ADL_GROUPS],
        "zip": f"{stem}.zip",
        "examples": {f"{name}-py": filename for name, filename in EXAMPLES.items()},
    }
    (ROOT_DIRPATH / "docs" / "dist.json").write_text(json.dumps(manifest, indent=1) + "\n")


if __name__ == "__main__":
    main()
