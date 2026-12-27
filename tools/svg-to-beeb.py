#!/usr/bin/env python3
"""Turn an SVG into a MicroPython program that draws it on the BBC Micro, in outline, with the beeb module.

    uv run python tools/svg-to-beeb.py picture.svg -o picture.py [--mode 1] [--palette 0,3,4,7]

Every shape of the SVG, with its transforms, is flattened into lines in BBC graphics coordinates (1280 by 1024),
scaled to fit the screen with a margin and kept in proportion. Each shape is drawn in the logical colour nearest its
fill, or its stroke if it has no fill, among the physical colours of --palette, which the program sets with VDU 19:
by default 0 black, 3 yellow, 4 blue and 7 white, for MODE 1's logical colours 0 to 3. The background is logical
colour 0, so a shape nearest it is drawn in the brightest colour instead.

The program holds the drawing as VDU bytes, MOVE and DRAW (VDU 25, 4 and 5) and GCOL, and sends them with beeb.vdu,
so it needs no floats and runs in every build.

Shapes are picked by their SVG id, with shell-style patterns (path4[68], text*), each option repeatable:

    --skip PATTERN            leave them out, such as a background rectangle
    --colour PATTERN=N        draw them in logical colour N, whatever their own colour
    --move PATTERN=DX,DY      move them by DX, DY in the SVG's own units, before fitting to the screen

The picture is fitted to the screen as a 4:3 monitor shows it: a graphics unit is 1280/1024 * 3/4 of its height
wide, so x is scaled by 15/16 to keep circles round.
"""

import argparse
import fnmatch
import sys
from pathlib import Path

# The BBC Micro's physical colours, as RGB
PHYSICAL = {0: (0, 0, 0), 1: (255, 0, 0), 2: (0, 255, 0), 3: (255, 255, 0), 4: (0, 0, 255), 5: (255, 0, 255),
            6: (0, 255, 255), 7: (255, 255, 255)}
WIDTH, HEIGHT = 1280, 1024
ASPECT = 15 / 16   # the width of a graphics unit, in heights, on a 4:3 screen, inverted


def nearest_logical(rgb, palette):
    """The logical colour, 1 to 3, whose physical colour in PALETTE is nearest RGB, by squared distance."""
    def distance(logical):
        return sum((a - b) ** 2 for a, b in zip(PHYSICAL[palette[logical]], rgb))
    best = min(range(len(palette)), key=distance)
    if best == 0:   # the background: use the brightest colour instead
        best = max(range(1, len(palette)), key=lambda logical: sum(PHYSICAL[palette[logical]]))
    return best


def matches(element_id, patterns):
    return any(fnmatch.fnmatchcase(element_id or "", pattern) for pattern in patterns)


def shapes(svg_filepath, tolerance, skip=(), moves=()):
    """(id, rgb, [polyline, ...]) for each shape, in the SVG's own coordinates, its transforms applied."""
    import svgelements

    svg = svgelements.SVG.parse(str(svg_filepath))
    for element in svg.elements():
        if not isinstance(element, svgelements.Shape) or matches(element.id, skip):
            continue
        colour = element.fill if element.fill is not None and element.fill.value is not None else element.stroke
        if colour is None or colour.value is None:
            continue
        path = svgelements.Path(element)
        path.reify()
        for pattern, (dx, dy) in moves:
            if matches(element.id, [pattern]):
                path *= f"translate({dx}, {dy})"
                path.reify()
        polylines = []
        for subpath in path.as_subpaths():
            points = []
            for segment in subpath:
                if isinstance(segment, svgelements.Move):
                    points = [segment.end]
                    polylines.append(points)
                    continue
                if segment.start is None or segment.end is None:
                    continue
                if isinstance(segment, (svgelements.Line, svgelements.Close)):
                    points.append(segment.end)
                else:
                    steps = max(2, int(segment.length(error=1e-3) / tolerance))
                    points.extend(segment.point(i / steps) for i in range(1, steps + 1))
        polylines = [line for line in polylines if len(line) > 1]
        if polylines:
            yield element.id, (colour.red, colour.green, colour.blue), polylines


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("svg", type=Path)
    parser.add_argument("-o", "--out", type=Path, required=True, help="the MicroPython program to write")
    parser.add_argument("--mode", type=int, default=1, help="the screen mode: 1 by default, four colours")
    parser.add_argument("--palette", default="0,3,4,7", help="the physical colour of each logical colour")
    parser.add_argument("--margin", type=int, default=64, help="graphics units to leave at each edge")
    parser.add_argument("--skip", action="append", default=[], metavar="PATTERN")
    parser.add_argument("--colour", action="append", default=[], metavar="PATTERN=N")
    parser.add_argument("--move", action="append", default=[], metavar="PATTERN=DX,DY")
    arguments = parser.parse_args()
    palette = [int(value) for value in arguments.palette.split(",")]
    colours = [(pattern, int(value)) for pattern, value in (option.split("=") for option in arguments.colour)]
    moves = [(pattern, tuple(float(v) for v in value.split(",")))
             for pattern, value in (option.split("=") for option in arguments.move)]

    found = list(shapes(arguments.svg, tolerance=1.0, skip=arguments.skip, moves=moves))
    if not found:
        sys.exit("svg-to-beeb: no shapes with a colour")
    xs = [point.x for _, _, lines in found for line in lines for point in line]
    ys = [point.y for _, _, lines in found for line in lines for point in line]
    left, top, right, bottom = min(xs), min(ys), max(xs), max(ys)
    scale = min((WIDTH - 2 * arguments.margin) / ((right - left) * ASPECT),
                (HEIGHT - 2 * arguments.margin) / (bottom - top))
    x_offset = (WIDTH - (right - left) * scale * ASPECT) / 2
    y_offset = (HEIGHT - (bottom - top) * scale) / 2

    def screen(point):
        # SVG's y grows down the page, the BBC's up the screen
        return round(x_offset + (point.x - left) * scale * ASPECT), round(y_offset + (bottom - point.y) * scale)

    stream = bytearray()
    counts = {}
    for element_id, rgb, lines in found:
        chosen = [value for pattern, value in colours if matches(element_id, [pattern])]
        logical = chosen[-1] if chosen else nearest_logical(rgb, palette)
        stream += bytes((18, 0, logical))
        for line in lines:
            previous = None
            for index, point in enumerate(line):
                x, y = screen(point)
                # A pixel in MODE 1 is 4 graphics units across and 4 high: closer points add nothing
                if previous is not None and abs(x - previous[0]) < 4 and abs(y - previous[1]) < 4 \
                        and index != len(line) - 1:
                    continue
                stream += bytes((25, 4 if previous is None else 5, x & 0xff, x >> 8, y & 0xff, y >> 8))
                previous = (x, y)
                counts[logical] = counts.get(logical, 0) + 1

    setup = bytes([22, arguments.mode]) + b"".join(bytes((19, logical, physical, 0, 0, 0))
                                                   for logical, physical in enumerate(palette))
    chunks = [stream[i:i + 60] for i in range(0, len(stream), 60)]
    lines = [
        f"# {arguments.svg.name}, in outline, made by tools/svg-to-beeb.py: MODE {arguments.mode}, logical colours 0 to "
        f"{len(palette) - 1} as physical {', '.join(map(str, palette))}.",
        "import beeb",
        "",
        f"beeb.vdu({setup!r})",
        "DRAWING = (",
        *[f"    {bytes(chunk)!r}" for chunk in chunks],
        ")",
        "for chunk in DRAWING:",
        "    beeb.vdu(chunk)",
        "beeb.vdu(31, 0, 31)   # the text cursor to the bottom line",
        "",
    ]
    arguments.out.write_text("\n".join(lines))
    print(f"svg-to-beeb: {arguments.out}: {len(found)} shapes, {sum(counts.values())} points, "
          f"{len(stream)} bytes of VDU", file=sys.stderr)


if __name__ == "__main__":
    main()
