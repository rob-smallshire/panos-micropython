#!/bin/sh
# Make MicroPython's discs and archive in dist/, from the programs tools/panos-link.py writes in build/panos.
#
#   uv run python tools/panos-link.py float extra
#   tools/make-dist.sh
#
# gives, for version 2026.1 (panos/VERSION):
#
#   micropython-2026_1-1.ssd, -2.ssd   the float build, in two halves: no DFS side holds the whole program, so
#                                      disc 1's install copies the first and disc 2's joins the second to it
#   micropython-2026_1.adl             the extra build in a directory MicroPy, on an ADFS L floppy: for a 32016
#                                      at 8 or 10 MHz with an ADFS other than 1.40, or to copy to a file server
#   micropython-2026_1.zip             the same, for an Econet file server
#
# How Panos names files on each filing system, and what to watch for in making these, is in acorn-32016-notes,
# filing-systems/names.md and guides/discs-and-archives.md.
set -eu
cd "$(dirname "$0")/.."
version=$(cat panos/VERSION)
file_version=$(echo "$version" | tr . _)
float_filepath=build/panos/micropy-float-rif
extra_filepath=build/panos/micropy-extra-rif
for filepath in $float_filepath $extra_filepath; do
    test -f $filepath || { echo "make-dist: no $filepath: run tools/panos-link.py float extra" >&2; exit 1; }
done
mkdir -p dist build/dist
disc() { uv run --quiet --locked disc "$@"; }

# The readmes, with the version
for name in disc1 disc2 tree; do
    sed "s/@VERSION@/$version/" panos/$name.txt > build/dist/$name.txt
done
# The examples
cp ports/panos/examples/beeb_lines.py build/dist/lines.py
cp ports/panos/examples/beeb_sound.py build/dist/sound.py
cp ports/panos/examples/beeb_point.py build/dist/point.py

# The two halves of the float build: about 170 KB each, where a side of an 80-track DFS floppy holds 199.5 KB
size=$(wc -c < $float_filepath)
half=$(( (size + 1) / 2 ))
head -c $half $float_filepath > build/dist/part1
tail -c +$((half + 1)) $float_filepath > build/dist/part2

# On DFS a Panos file name-type is t.name, t a letter for the type: r for -rif, e for -cmd, t for -txt. -py has
# no letter, so the examples go as -txt and install renames them.
add() { disc put --meta-format none "$1:$2" "$3"; }
disc1_filepath=dist/micropython-$file_version-1.ssd
disc2_filepath=dist/micropython-$file_version-2.ssd
rm -f $disc1_filepath $disc2_filepath
disc create $disc1_filepath --title "MICROPY 1"
add $disc1_filepath e.install panos/install1.cmd
add $disc1_filepath t.readme build/dist/disc1.txt
add $disc1_filepath r.part1 build/dist/part1
add $disc1_filepath t.lines build/dist/lines.py
add $disc1_filepath t.sound build/dist/sound.py
add $disc1_filepath t.point build/dist/point.py
disc create $disc2_filepath --title "MICROPY 2"
add $disc2_filepath e.install panos/install2.cmd
add $disc2_filepath t.readme build/dist/disc2.txt
add $disc2_filepath r.part2 build/dist/part2

# On ADFS and NFS name-type is _type.name: the file name in the directory _type, with the RISC OS filetype &FFF,
# which Panos gives every file, and a date in the 1980s, as Panos 1.40 shows no date for 2026.
stamp=1986-12-20T12:00:00
tree() {
    image_filepath=$1
    rm -f "$image_filepath"
    disc create "$image_filepath"
    directories="MicroPy MicroPy._rif MicroPy._txt MicroPy._py"
    test "${2:-}" = install && directories="$directories MicroPy._cmd"
    for directory in $directories; do
        disc mkdir "$image_filepath:$directory"
        disc set-datestamp "$image_filepath:$directory" "$stamp"
    done
    put() {
        disc put --meta-format none --filetype 0xfff --datestamp "$stamp" --access WR/R \
            "$image_filepath:MicroPy._$1" "$2"
    }
    put rif.micropy $extra_filepath
    put txt.readme build/dist/tree.txt
    put py.lines build/dist/lines.py
    put py.sound build/dist/sound.py
    put py.point build/dist/point.py
    test "${2:-}" = install && put cmd.install panos/installadl.cmd
    return 0
}
tree dist/micropython-$file_version.adl install
tree dist/micropython-$file_version.zip

ls -l dist/micropython-$file_version*
