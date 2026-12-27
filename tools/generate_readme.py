"""Make README.md and docs/installing.md from their templates, so that what they say is what was built.

    uv run python tools/generate_readme.py            remake them
    uv run python tools/generate_readme.py --check    fail if either is out of date, or docs/beeb.md misses a
                                                      function of the beeb module

They take the version and the discs from docs/dist.json, which tools/make-dist.py writes, and the code of the
graphics example from ports/panos/examples. The pre-commit hook (.pre-commit-config.yaml) runs this before each
commit.
"""

import json
import re
import sys
from pathlib import Path

import jinja2

ROOT_DIRPATH = Path(__file__).resolve().parent.parent
TEMPLATES = {
    ROOT_DIRPATH / "README.md.j2": ROOT_DIRPATH / "README.md",
    ROOT_DIRPATH / "docs" / "installing.md.j2": ROOT_DIRPATH / "docs" / "installing.md",
}
MANIFEST_FILEPATH = ROOT_DIRPATH / "docs" / "dist.json"
CURVES_FILEPATH = ROOT_DIRPATH / "ports" / "panos" / "examples" / "beeb_curves.py"
BEEB_SOURCE_FILEPATH = ROOT_DIRPATH / "ports" / "panos" / "modbeeb.c"
BEEB_DOCUMENT_FILEPATH = ROOT_DIRPATH / "docs" / "beeb.md"

# What each build has, for the tables of builds
BUILD_NOTES = {
    "extra": "floats in double precision, integers of any size, files, `json`, `re`, `struct`, `random`, "
             "`collections`, `array`, `binascii`, `hashlib`, `deflate`, `framebuf`, `asyncio`, `cmath` and more",
    "float": "MicroPython's core features, floats in double precision, integers of any size and files",
    "core": "as `mpfloat`, without floats",
    "minimal": "the language alone: no floats, files, big integers or `%` formatting",
}


def documents():
    """{output filepath: text} for each template."""
    manifest = json.loads(MANIFEST_FILEPATH.read_text())
    environment = jinja2.Environment(
        loader=jinja2.FileSystemLoader(ROOT_DIRPATH),
        undefined=jinja2.StrictUndefined,
        keep_trailing_newline=True,
        autoescape=False,
    )
    values = dict(manifest, build_notes=BUILD_NOTES,
                  curves_filename=CURVES_FILEPATH.relative_to(ROOT_DIRPATH).as_posix(),
                  curves_source=CURVES_FILEPATH.read_text())
    return {output_filepath: environment.get_template(template_filepath.relative_to(ROOT_DIRPATH).as_posix())
            .render(**values)
            for template_filepath, output_filepath in TEMPLATES.items()}


def undocumented_beeb_functions():
    """The names in modbeeb.c's table of the module's globals that docs/beeb.md doesn't give as `name(`."""
    source = BEEB_SOURCE_FILEPATH.read_text()
    names = re.findall(r"MP_ROM_QSTR\(MP_QSTR_(\w+)\), MP_ROM_PTR", source)
    document = BEEB_DOCUMENT_FILEPATH.read_text()
    # A function as `name(...)`; a submodule, such as sprites, as `name.function(...)`
    return [name for name in names if f"`{name}(" not in document and f"`{name}." not in document]


def main(argv):
    if argv not in ([], ["--check"]):
        print(__doc__, file=sys.stderr)
        return 2
    made = documents()
    if argv == ["--check"]:
        status = 0
        for output_filepath, text in made.items():
            if not output_filepath.exists() or output_filepath.read_text() != text:
                print(f"{output_filepath.relative_to(ROOT_DIRPATH)} is out of date: run uv run python "
                      "tools/generate_readme.py", file=sys.stderr)
                status = 1
        missing = undocumented_beeb_functions()
        if missing:
            print(f"docs/beeb.md does not describe: {', '.join(missing)}", file=sys.stderr)
            status = 1
        return status
    for output_filepath, text in made.items():
        if not output_filepath.exists() or output_filepath.read_text() != text:
            output_filepath.write_text(text)
            print(f"made {output_filepath.relative_to(ROOT_DIRPATH)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
