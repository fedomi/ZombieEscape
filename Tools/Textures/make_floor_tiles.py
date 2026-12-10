"""
Last Descent - low-poly flagstone floor texture.

Writes SourceArt/FloorTiles/T_FloorTiles.png: a seamless 1024 x 1024 greyscale texture of staggered flagstones,
each stone a chamfered polygon split into flat-shaded triangles around a raised centre (faceted low-poly look),
separated by grout. Deliberately low contrast (big stones, light grout, faint facets) so enemies, pickups and
projectiles stay easy to read on top of it. M_RoomFloorTiles maps it in world space (one repeat every TileWorldSize cm; ADungeonRoom
sets 900: about 3 x 3 stones of 3 m) and multiplies it by the room's floor colour, so the same texture serves every level.

Plain Python (Pillow + numpy), no editor needed. Deterministic (fixed seed). Then import it with
Tools/Python/setup_level_style.py.
    python Tools/Textures/make_floor_tiles.py
"""

import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

SIZE = 1024
SUPERSAMPLE = 2
ROWS = 3
MIN_STONE, MAX_STONE = 260, 420      # stone width in px (final resolution)
GROUT = 6                            # gap between stones in px
CHAMFER = (8, 24)                   # corner cut range in px
STONE_TONE = (0.76, 0.84)            # base brightness of a stone
GROUT_TONE = 0.6
FACET_STRENGTH = 0.025               # brightness swing between lit and shaded facets
CENTRE_JITTER = 0.25                 # raised centre offset, fraction of the stone size
LIGHT = (-0.5, -0.7, 0.9)            # light direction (x right, y down, z up)
SEED = 7

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "FloorTiles", "T_FloorTiles.png")


def normalize(v):
    length = math.sqrt(sum(c * c for c in v))
    return tuple(c / length for c in v)


def chamfered_rect(x0, y0, x1, y1, rng):
    cuts = [rng.uniform(*CHAMFER) for _ in range(4)]
    return [
        (x0 + cuts[0], y0), (x1 - cuts[1], y0), (x1, y0 + cuts[1]), (x1, y1 - cuts[2]),
        (x1 - cuts[2], y1), (x0 + cuts[3], y1), (x0, y1 - cuts[3]), (x0, y0 + cuts[0]),
    ]


def facet_shade(a, b, apex):
    """Brightness offset of the triangle (a, b, apex) where the apex is raised: flat shading by its normal."""
    u = (b[0] - a[0], b[1] - a[1], 0.0)
    v = (apex[0] - a[0], apex[1] - a[1], apex[2])
    n = normalize((u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]))
    if n[2] < 0:
        n = tuple(-c for c in n)
    light = normalize(LIGHT)
    flat = light[2]
    return (sum(n[i] * light[i] for i in range(3)) - flat) * FACET_STRENGTH / 0.35


def main():
    rng = random.Random(SEED)
    s = SUPERSAMPLE
    image = Image.new("L", (SIZE * s, SIZE * s), int(GROUT_TONE * 255))
    draw = ImageDraw.Draw(image)
    row_height = SIZE / ROWS

    for row in range(ROWS):
        # Stone widths summing to SIZE, so the row wraps seamlessly; random offset staggers the joints.
        widths = []
        while sum(widths) < SIZE:
            widths.append(rng.uniform(MIN_STONE, MAX_STONE))
        widths = [w * SIZE / sum(widths) for w in widths]
        x = rng.uniform(0, SIZE)
        y0 = row * row_height + GROUT * 0.5
        y1 = (row + 1) * row_height - GROUT * 0.5
        for width in widths:
            x0, x1 = x + GROUT * 0.5, x + width - GROUT * 0.5
            x += width
            polygon = chamfered_rect(x0, y0, x1, y1, rng)
            tone = rng.uniform(*STONE_TONE)
            height = min(x1 - x0, y1 - y0) * 0.12
            apex = ((x0 + x1) * 0.5 + rng.uniform(-1, 1) * CENTRE_JITTER * (x1 - x0),
                    (y0 + y1) * 0.5 + rng.uniform(-1, 1) * CENTRE_JITTER * (y1 - y0), height)
            for i in range(len(polygon)):
                a, b = polygon[i], polygon[(i + 1) % len(polygon)]
                value = max(0.0, min(1.0, tone + facet_shade(a, b, apex)))
                for dx in (-SIZE, 0, SIZE):
                    for dy in (-SIZE, 0, SIZE):
                        tri = [((p[0] + dx) * s, (p[1] + dy) * s) for p in (a, b, apex[:2])]
                        draw.polygon(tri, fill=int(value * 255))

    image = image.resize((SIZE, SIZE), Image.LANCZOS).filter(ImageFilter.SMOOTH)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    image.convert("RGB").save(OUT)
    print("Wrote " + os.path.normpath(OUT))


if __name__ == "__main__":
    main()
