"""
Last Descent - low-poly obstacles that mark the edges of the open rooms of level 1 (forest) and level 2 (cemetery).

Run in the background (reproducible, no Blender window needed):
    blender -b --factory-startup --python Tools/Blender/build_boundary_models.py            # every model
    blender -b --factory-startup --python Tools/Blender/build_boundary_models.py -- Pine_A   # some of them
or inside Blender 5.3 (MCP for Blender, Scripting tab):
    exec(open(r"<project>/Tools/Blender/build_boundary_models.py").read()); build_all()

Every model is one mesh coloured per face through a linear float colour attribute "Col" (exported to FBX as linear
vertex colours; the UE material M_Diorama_VertexColor reads them). Flat shading, faceted silhouettes and the
STYLE.md palette: foliage #4C956C / #2C6E49 / #7CB518, stone #D8CFC0 / #7D8597, warm wood, iron #1E222D.
Each facet gets a small random brightness change so the diorama light reads on it.

Units are metres (1 Blender unit = 100 UE cm). Pivot: centre of the footprint, on the ground. Pieces meant to run
along a room edge (fence, hedge, walls, niches, graves) are laid out along X with their front towards -Y, like the
Kenney walls: the room turns them so -Y faces the inside.
Output: SourceArt/Boundary/SM_<Name>.fbx, plus SourceArt/Boundary/Boundary.blend with every model side by side.
Tools/Python/setup_boundary_props.py imports them into /Game/Art/Boundary and fills the level themes.
"""

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

PROJECT_DIR = r"D:\Gamedev Projects\Unreal Engine\ZombieEscape"
OUT_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Boundary")


def srgb(hex_color):
    """STYLE.md hex (sRGB) -> linear RGBA."""
    hex_color = hex_color.lstrip("#")

    def channel(i):
        c = int(hex_color[i:i + 2], 16) / 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    return (channel(0), channel(2), channel(4), 1.0)


# Palette (STYLE.md) plus a few warm woods and greys derived from it.
LEAF_MID = srgb("#4C956C")
LEAF_DARK = srgb("#2C6E49")
LEAF_TIP = srgb("#7CB518")
PINE_DARK = srgb("#24533E")
PINE_NIGHT = srgb("#1D3B33")
PINE_NIGHT_TIP = srgb("#2B5446")
STONE_LIT = srgb("#D8CFC0")
STONE_MID = srgb("#B5AEA3")
STONE_SHADE = srgb("#7D8597")
IRON = srgb("#1E222D")
NICHE_HOLE = srgb("#161A22")
BARK = srgb("#7A4E2D")
BARK_DARK = srgb("#5C3A22")
END_GRAIN = srgb("#D9B47A")
DEAD_BARK = srgb("#6E6259")
DEAD_BARK_LIT = srgb("#8A7E72")
MOSS = srgb("#4C956C")
FLOWER = srgb("#FFF8EB")


class Builder:
    """Accumulates primitives in one bmesh; each face keeps an index into self.colors."""

    def __init__(self, seed, facet_jitter=0.06):
        self.bm = bmesh.new()
        self.layer = self.bm.faces.layers.int.new("cidx")
        self.colors = []
        self.rng = random.Random(seed)
        self.facet_jitter = facet_jitter

    def _color_index(self, color):
        self.colors.append(color)
        return len(self.colors) - 1

    def _new(self, before):
        return [v for v in self.bm.verts if v not in before]

    def _finish(self, verts, color, center=(0, 0, 0), rot=None, top=None, bottom=None):
        if rot is not None:
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=rot, verts=verts)
        bmesh.ops.translate(self.bm, vec=Vector(center), verts=verts)
        faces = {f for v in verts for f in v.link_faces}
        for face in faces:
            face.normal_update()
            c = color
            if top is not None and face.normal.z > 0.55:
                c = top
            elif bottom is not None and face.normal.z < -0.35:
                c = bottom
            face[self.layer] = self._color_index(c)
        return faces

    def recolor(self, faces, predicate, color):
        for face in faces:
            face.normal_update()
            if predicate(face):
                face[self.layer] = self._color_index(color)

    def box(self, center, size, color, bevel=0.0, rot=None, top=None):
        before = set(self.bm.verts)
        verts = bmesh.ops.create_cube(self.bm, size=1.0)["verts"]
        bmesh.ops.scale(self.bm, vec=Vector(size), verts=verts)
        if bevel > 0:
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=edges + verts, offset=bevel, segments=1, affect="EDGES")
        return self._finish(self._new(before), color, center, rot, top)

    def cone(self, center, r1, r2, depth, color, segments=8, rot=None, top=None, bottom=None, twist=0.0):
        """Cylinder/cone along Z centred on center (r1 at the bottom)."""
        before = set(self.bm.verts)
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments, radius1=r1, radius2=r2,
                              depth=depth)
        verts = self._new(before)
        if twist:
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=Matrix.Rotation(twist, 4, "Z"), verts=verts)
        return self._finish(verts, color, center, rot, top, bottom)

    def blob(self, center, radius, color, scale=(1, 1, 1), jitter=0.12, subdiv=1, top=None, bottom=None, flat_base=None):
        """Faceted lump (icosphere pushed around at random). flat_base: clamp vertices below this local z."""
        before = set(self.bm.verts)
        bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=radius)
        verts = self._new(before)
        for v in verts:
            v.co *= 1.0 + self.rng.uniform(-jitter, jitter)
            v.co.x *= scale[0]
            v.co.y *= scale[1]
            v.co.z *= scale[2]
            if flat_base is not None and v.co.z < flat_base:
                v.co.z = flat_base
        return self._finish(verts, color, center, None, top, bottom)

    def branch(self, points, r0, r1, color, sides=5):
        """Tapered tube along a 3D polyline (radius r0 at the start, r1 at the end), capped."""
        before = set(self.bm.verts)
        count = len(points)
        pts = [Vector(p) for p in points]
        rings = []
        for i, p in enumerate(pts):
            a = pts[max(i - 1, 0)]
            b = pts[min(i + 1, count - 1)]
            tangent = (b - a).normalized()
            helper = Vector((0, 0, 1)) if abs(tangent.z) < 0.9 else Vector((1, 0, 0))
            n1 = tangent.cross(helper).normalized()
            n2 = tangent.cross(n1).normalized()
            r = r0 + (r1 - r0) * i / (count - 1)
            rings.append([self.bm.verts.new(p + (n1 * math.cos(2 * math.pi * k / sides) +
                                                 n2 * math.sin(2 * math.pi * k / sides)) * r) for k in range(sides)])
        for i in range(count - 1):
            for k in range(sides):
                j = (k + 1) % sides
                self.bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
        self.bm.faces.new(rings[0][::-1])
        self.bm.faces.new(rings[-1])
        return self._finish(self._new(before), color)

    def prism_xz(self, outline, y0, y1, color, center=(0, 0, 0)):
        """Outline in the XZ plane (x, z) extruded along Y from y0 to y1 (front face at y0 = -Y side)."""
        before = set(self.bm.verts)
        front = [self.bm.verts.new((x, y0, z)) for x, z in outline]
        back = [self.bm.verts.new((x, y1, z)) for x, z in outline]
        caps = [self.bm.faces.new(front), self.bm.faces.new(back[::-1])]
        n = len(outline)
        for i in range(n):
            j = (i + 1) % n
            self.bm.faces.new((front[j], front[i], back[i], back[j]))
        bmesh.ops.triangulate(self.bm, faces=caps, quad_method="BEAUTY", ngon_method="BEAUTY")
        return self._finish(self._new(before), color, center)


def rot_x(deg):
    return Matrix.Rotation(math.radians(deg), 4, "X")


def rot_y(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Y")


def rot_z(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Z")


def arch_outline(width, height, segments=6):
    """Headstone outline in XZ: straight sides and a round top."""
    r = width / 2
    pts = [(-r, 0.0), (r, 0.0)]
    for i in range(segments + 1):
        a = math.pi * i / segments
        pts.append((r * math.cos(a), height - r + r * math.sin(a)))
    return pts


# ---------------------------------------------------------------------------
# Forest
# ---------------------------------------------------------------------------

def make_pine(height, tiers, body, tip, seed_twist):
    def build(b):
        b.cone((0, 0, height * 0.12), 0.16, 0.11, height * 0.24, BARK, segments=6)
        base_r = height * 0.27
        z = height * 0.18
        tier_h = (height - z) / (tiers * 0.72)
        for t in range(tiers):
            r = base_r * (1.0 - t / (tiers + 0.6))
            top_r = r * 0.18 if t < tiers - 1 else 0.0
            b.cone((0, 0, z + tier_h / 2), r, top_r, tier_h, body, segments=7, top=tip, bottom=PINE_DARK,
                   twist=seed_twist * (t + 1))
            z += tier_h * 0.72
    return build


def make_round_tree(height, canopy_radius, extra_blobs):
    def build(b):
        trunk_h = height * 0.45
        b.cone((0, 0, trunk_h / 2), 0.22, 0.13, trunk_h, BARK, segments=6)
        b.branch([(0, 0, trunk_h * 0.6), (0.35, 0.1, trunk_h * 0.95)], 0.08, 0.05, BARK, sides=5)
        cz = height - canopy_radius * 0.9
        b.blob((0, 0, cz), canopy_radius, LEAF_MID, scale=(1, 1, 0.85), top=LEAF_TIP, bottom=LEAF_DARK)
        for dx, dy, dz, r in extra_blobs:
            b.blob((dx, dy, cz + dz), canopy_radius * r, LEAF_MID, scale=(1, 1, 0.85), top=LEAF_TIP, bottom=LEAF_DARK)
    return build


def fallen_log(b):
    faces = b.cone((0, 0, 0), 0.3, 0.26, 2.5, BARK, segments=8, rot=rot_y(90) @ rot_x(0), twist=0.2)
    bmesh.ops.translate(b.bm, vec=Vector((0, 0, 0.27)), verts=list({v for f in faces for v in f.verts}))
    b.recolor(faces, lambda f: abs(f.normal.x) > 0.9, END_GRAIN)
    b.recolor(faces, lambda f: f.normal.z < -0.5, BARK_DARK)
    b.branch([(0.4, 0.05, 0.45), (0.55, -0.25, 0.75), (0.6, -0.35, 0.95)], 0.07, 0.03, BARK)
    b.box((-0.35, 0.0, 0.56), (0.7, 0.32, 0.06), MOSS, bevel=0.02, top=LEAF_TIP)
    b.blob((0.95, 0.32, 0.12), 0.22, LEAF_MID, scale=(1, 1, 0.7), top=LEAF_TIP, flat_base=-0.1)


def stump(b):
    faces = b.cone((0, 0, 0.25), 0.42, 0.36, 0.5, BARK, segments=9, twist=0.1)
    b.recolor(faces, lambda f: f.normal.z > 0.9, END_GRAIN)
    b.cone((0, 0, 0.505), 0.24, 0.24, 0.01, srgb("#C49A62"), segments=9)
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.3
        b.branch([(math.cos(a) * 0.3, math.sin(a) * 0.3, 0.22), (math.cos(a) * 0.62, math.sin(a) * 0.62, 0.02)],
                 0.11, 0.05, BARK_DARK, sides=4)
    b.box((0.1, -0.05, 0.53), (0.25, 0.18, 0.04), MOSS, bevel=0.01)


def bush_a(b):
    for dx, dy, dz, r in ((0, 0, 0.55, 0.62), (0.55, 0.15, 0.4, 0.45), (-0.5, -0.1, 0.42, 0.48), (0.1, 0.45, 0.35, 0.4)):
        b.blob((dx, dy, dz), r, LEAF_MID, scale=(1, 1, 0.85), top=LEAF_TIP, bottom=LEAF_DARK, flat_base=-dz)


def bush_b(b):
    for dx, dy, dz, r in ((0, 0, 0.3, 0.55), (0.6, 0.1, 0.22, 0.4), (-0.55, 0.05, 0.25, 0.42)):
        b.blob((dx, dy, dz), r, LEAF_DARK, scale=(1.1, 1, 0.6), top=LEAF_MID, flat_base=-dz)
    for k in range(7):
        a = b.rng.uniform(0, 2 * math.pi)
        r = b.rng.uniform(0.15, 0.7)
        b.box((math.cos(a) * r, math.sin(a) * r * 0.6, 0.5 + b.rng.uniform(-0.05, 0.05)), (0.08, 0.08, 0.05), FLOWER)


def rock_a(b):
    faces = b.blob((0, 0, 0.25), 0.7, STONE_SHADE, scale=(1.25, 0.9, 0.62), jitter=0.16, top=STONE_LIT,
                   flat_base=-0.35)
    b.recolor(faces, lambda f: 0.2 < f.normal.z <= 0.55, STONE_MID)
    b.box((0.1, 0.05, 0.62), (0.45, 0.35, 0.04), MOSS, bevel=0.015)


def rock_b(b):
    for dx, dy, r, s in ((0, 0, 0.45, (1.1, 1, 0.8)), (0.55, 0.2, 0.3, (1, 1, 0.9)), (-0.45, 0.25, 0.25, (1, 0.9, 0.8))):
        faces = b.blob((dx, dy, r * 0.45), r, STONE_SHADE, scale=s, jitter=0.18, top=STONE_LIT, flat_base=-r * 0.5)
        b.recolor(faces, lambda f: 0.2 < f.normal.z <= 0.55, STONE_MID)


def log_barrier(b):
    """Pile of logs blocking a 3.2 m doorway while the room fights: two at the bottom, one on top, two stakes."""
    for y, z, r, twist in ((-0.27, 0.27, 0.27, 0.1), (0.27, 0.27, 0.27, 0.5), (0.0, 0.72, 0.25, 0.3)):
        faces = b.cone((0, 0, 0), r, r * 0.92, 3.5, BARK, segments=8, rot=rot_y(90), twist=twist)
        bmesh.ops.translate(b.bm, vec=Vector((0, y, z)), verts=list({v for f in faces for v in f.verts}))
        b.recolor(faces, lambda f: abs(f.normal.x) > 0.9, END_GRAIN)
    for x in (-1.45, 1.45):
        for y in (-0.58, 0.58):
            b.cone((x, y, 0.55), 0.07, 0.02, 1.1, BARK_DARK, segments=5)
    b.box((-0.6, -0.05, 0.98), (0.6, 0.25, 0.05), MOSS, bevel=0.015)


# ---------------------------------------------------------------------------
# Cemetery
# ---------------------------------------------------------------------------

def dead_tree(b):
    trunk = [(0, 0, 0), (0.1, 0.05, 1.0), (-0.05, 0.1, 2.0), (0.15, 0.0, 2.9), (0.05, -0.1, 3.6)]
    b.branch(trunk, 0.3, 0.07, DEAD_BARK, sides=6)
    limbs = [
        [(0.05, 0.07, 1.6), (0.7, 0.2, 2.3), (1.2, 0.1, 3.0), (1.35, 0.3, 3.4)],
        [(-0.02, 0.1, 2.1), (-0.7, 0.0, 2.7), (-1.1, -0.2, 3.5)],
        [(0.12, 0.02, 2.7), (0.3, -0.6, 3.3), (0.2, -0.95, 3.9)],
        [(0.0, 0.05, 1.2), (-0.5, 0.45, 1.6), (-0.8, 0.7, 2.2)],
    ]
    for limb in limbs:
        b.branch(limb, 0.11, 0.025, DEAD_BARK_LIT, sides=5)
    twigs = [[(1.0, 0.15, 2.75), (1.35, -0.2, 2.95)], [(-0.85, -0.05, 3.0), (-0.9, 0.35, 3.3)],
             [(0.25, -0.5, 3.2), (0.6, -0.6, 3.45)], [(-0.6, 0.55, 1.85), (-0.55, 0.95, 2.05)]]
    for twig in twigs:
        b.branch(twig, 0.04, 0.015, DEAD_BARK_LIT, sides=4)
    for k in range(4):
        a = 2 * math.pi * k / 4 + 0.5
        b.branch([(math.cos(a) * 0.15, math.sin(a) * 0.15, 0.3), (math.cos(a) * 0.6, math.sin(a) * 0.6, 0.0)],
                 0.13, 0.05, DEAD_BARK, sides=4)


def tomb_round(b):
    b.box((0, 0, 0.06), (0.85, 0.42, 0.12), STONE_SHADE, bevel=0.02, top=STONE_MID)
    b.prism_xz(arch_outline(0.62, 0.95), -0.08, 0.08, STONE_LIT, center=(0, 0, 0.12))
    b.box((0, -0.085, 0.62), (0.34, 0.01, 0.3), STONE_SHADE)
    b.box((0, -0.085, 0.86), (0.06, 0.012, 0.16), STONE_SHADE)
    b.box((0, -0.085, 0.88), (0.14, 0.012, 0.045), STONE_SHADE)
    b.box((-0.2, -0.0, 0.14), (0.22, 0.2, 0.05), MOSS, bevel=0.015)


def tomb_cross(b):
    b.box((0, 0, 0.08), (0.7, 0.5, 0.16), STONE_SHADE, bevel=0.02, top=STONE_MID)
    b.box((0, 0, 0.24), (0.45, 0.32, 0.16), STONE_MID, bevel=0.015, top=STONE_LIT)
    b.box((0, 0, 0.32 + 0.55), (0.16, 0.14, 1.1), STONE_LIT, bevel=0.012)
    b.box((0, 0, 1.12), (0.62, 0.14, 0.16), STONE_LIT, bevel=0.012)
    b.box((0, -0.075, 1.12), (0.14, 0.01, 0.12), STONE_SHADE)


def tomb_slab(b):
    """Grave along Y (perpendicular to the edge): slab, lid and a small headstone at the outer (+Y) end."""
    b.box((0, -0.1, 0.1), (0.95, 1.7, 0.2), STONE_SHADE, bevel=0.025, top=STONE_MID)
    b.box((0, -0.12, 0.25), (0.78, 1.5, 0.1), STONE_LIT, bevel=0.02)
    b.box((0, -0.3, 0.305), (0.08, 0.5, 0.012), STONE_SHADE)
    b.box((0, -0.2, 0.305), (0.32, 0.08, 0.012), STONE_SHADE)
    b.prism_xz(arch_outline(0.75, 0.75), 0.72, 0.86, STONE_LIT, center=(0, 0, 0.0))
    b.box((0.25, -0.75, 0.2), (0.3, 0.25, 0.05), MOSS, bevel=0.012)


def niche_wall(b):
    """Cemetery wall of niches, 3.2 m long, 2.7 m tall, front (-Y) towards the room: 4 x 3 niches."""
    width, depth, height = 3.2, 1.0, 2.6
    b.box((0, 0, 0.1), (width + 0.2, depth + 0.15, 0.2), STONE_SHADE, bevel=0.02, top=STONE_MID)
    b.box((0, 0, 0.2 + height / 2), (width, depth, height), STONE_LIT, bevel=0.03)
    b.box((0, 0, 0.2 + height + 0.08), (width + 0.25, depth + 0.25, 0.16), STONE_MID, bevel=0.03, top=STONE_LIT)
    b.box((0, 0, 0.2 + height + 0.24), (width - 0.3, depth - 0.2, 0.16), STONE_LIT, bevel=0.03)
    cols, rows = 4, 3
    cell_w = width / cols
    cell_h = (height - 0.2) / rows
    sealed = {(0, 1), (2, 0), (3, 2), (1, 2), (3, 0)}
    for c in range(cols):
        for r in range(rows):
            x = -width / 2 + cell_w * (c + 0.5)
            z = 0.35 + cell_h * (r + 0.5)
            b.box((x, -depth / 2 - 0.015, z), (cell_w - 0.12, 0.03, cell_h - 0.12), STONE_MID, bevel=0.01)
            if (c, r) in sealed:
                b.box((x, -depth / 2 - 0.035, z), (cell_w - 0.3, 0.02, cell_h - 0.3), STONE_SHADE)
                b.box((x, -depth / 2 - 0.05, z), (0.12, 0.01, 0.04), IRON)
            else:
                b.box((x, -depth / 2 - 0.035, z), (cell_w - 0.26, 0.02, cell_h - 0.26), NICHE_HOLE)
    # Cross on top.
    b.box((0, 0, 3.25), (0.12, 0.12, 0.6), STONE_LIT, bevel=0.01)
    b.box((0, 0, 3.35), (0.4, 0.12, 0.12), STONE_LIT, bevel=0.01)
    b.box((-1.2, -0.3, 2.83), (0.5, 0.4, 0.05), MOSS, bevel=0.015)


def iron_fence(b):
    """2.6 m section: stone kerb, stone pillar at the -X end, iron bars with spear tips. Tiles along X."""
    length = 2.6
    b.box((0, 0, 0.15), (length, 0.36, 0.3), STONE_SHADE, bevel=0.02, top=STONE_MID)
    px = -length / 2 + 0.24
    b.box((px, 0, 1.0), (0.46, 0.46, 2.0), STONE_LIT, bevel=0.025)
    b.box((px, 0, 2.06), (0.56, 0.56, 0.12), STONE_MID, bevel=0.02, top=STONE_LIT)
    b.cone((px, 0, 2.24), 0.3, 0.0, 0.24, STONE_LIT, segments=4, twist=math.pi / 4)
    x = px + 0.36
    while x < length / 2 - 0.05:
        b.box((x, 0, 1.15), (0.035, 0.035, 1.7), IRON)
        b.cone((x, 0, 2.06), 0.04, 0.0, 0.12, IRON, segments=4)
        x += 0.16
    for z in (0.6, 1.75):
        b.box(((px + 0.23 + length / 2) / 2, 0, z), (length / 2 - px - 0.23, 0.05, 0.05), IRON)


def iron_gate(b):
    """Closed double iron gate across a 3.2 m doorway (shown while the room fights)."""
    width = 3.3
    for x in (-width / 2, width / 2):
        b.box((x, 0, 1.15), (0.12, 0.12, 2.3), IRON)
        b.cone((x, 0, 2.38), 0.1, 0.0, 0.16, IRON, segments=4)
    x = -width / 2 + 0.16
    while x < width / 2 - 0.1:
        top = 1.9 + 0.3 * math.cos(math.pi * x / width) - (0.25 if abs(x) < 0.1 else 0.0)
        b.box((x, 0, top / 2 + 0.05), (0.04, 0.04, top - 0.1), IRON)
        b.cone((x, 0, top + 0.05), 0.045, 0.0, 0.14, IRON, segments=4)
        x += 0.15
    for z in (0.25, 1.2):
        b.box((0, 0, z), (width, 0.06, 0.06), IRON)
    b.box((0, 0, 1.75), (0.06, 0.07, 0.4), IRON)
    b.cone((0, -0.04, 1.2), 0.14, 0.14, 0.05, IRON, segments=8, rot=rot_x(90))


def make_hedge(length, depth, height):
    def build(b):
        before = set(b.bm.verts)
        res = bmesh.ops.create_cube(b.bm, size=1.0)
        verts = res["verts"]
        bmesh.ops.scale(b.bm, vec=Vector((length, depth, height)), verts=verts)
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.subdivide_edges(b.bm, edges=edges, cuts=2, use_grid_fill=True)
        verts = b._new(before)
        for v in verts:
            if v.co.z > -height / 2 + 0.01:
                v.co.x += b.rng.uniform(-0.05, 0.05)
                v.co.y += b.rng.uniform(-0.06, 0.06)
                v.co.z += b.rng.uniform(-0.05, 0.07) * (1 if v.co.z > 0 else 0.4)
        bmesh.ops.bevel(b.bm, geom=list({e for v in verts for e in v.link_edges if e.calc_face_angle(0) > 0.6}),
                        offset=0.04, segments=1, affect="EDGES")
        b._finish(b._new(before), LEAF_DARK, (0, 0, height / 2), None, LEAF_MID, srgb("#21573A"))
    return build


def stone_wall_broken(b):
    """Low ruined wall, 2.4 m long and up to 0.9 m tall, with a couple of fallen blocks in front."""
    rng = b.rng
    length, depth, course = 2.4, 0.42, 0.3
    tops = [3, 3, 2, 2, 1, 2, 3, 2, 1, 1]
    shades = (STONE_LIT, STONE_MID, STONE_LIT, STONE_SHADE)
    for row in range(3):
        x = -length / 2 + (0.0 if row % 2 == 0 else 0.22)
        if row % 2:
            b.box((-length / 2 + 0.11, 0, course * row + course / 2), (0.2, depth, course - 0.02), STONE_MID, bevel=0.02)
        i = 0
        while x < length / 2 - 0.1:
            w = min(rng.uniform(0.38, 0.55), length / 2 - x)
            idx = min(int((x + length / 2) / length * len(tops)), len(tops) - 1)
            if row < tops[idx]:
                b.box((x + w / 2, rng.uniform(-0.02, 0.02), course * row + course / 2), (w - 0.03, depth, course - 0.02),
                      shades[(i + row) % len(shades)], bevel=0.025, top=STONE_LIT)
            x += w
            i += 1
    b.box((0.3, -0.55, 0.11), (0.45, 0.3, 0.22), STONE_MID, bevel=0.025, rot=rot_z(20), top=STONE_LIT)
    b.box((-0.7, -0.5, 0.1), (0.35, 0.28, 0.2), STONE_SHADE, bevel=0.025, rot=rot_z(-35), top=STONE_MID)
    b.box((-0.9, 0.0, 0.64), (0.4, 0.3, 0.05), MOSS, bevel=0.015)


# name: (builder, sink below the ground in m, seed)
MODELS = {
    # Forest: tall (far sides).
    "Pine_A": (make_pine(5.6, 4, LEAF_DARK, LEAF_MID, 0.35), 0.0, 1),
    "Pine_B": (make_pine(4.4, 3, LEAF_DARK, LEAF_MID, 0.6), 0.0, 2),
    "Pine_C": (make_pine(3.4, 3, srgb("#336F4E"), LEAF_TIP, 0.2), 0.0, 3),
    "RoundTree_A": (make_round_tree(4.6, 1.35, [(0.85, 0.3, -0.2, 0.65), (-0.7, -0.35, -0.1, 0.7)]), 0.0, 4),
    "RoundTree_B": (make_round_tree(3.8, 1.2, [(0.6, -0.5, -0.25, 0.6)]), 0.0, 5),
    # Forest: low (near sides).
    "FallenLog": (fallen_log, 0.04, 6),
    "Stump": (stump, 0.02, 7),
    "Bush_A": (bush_a, 0.02, 8),
    "Bush_B": (bush_b, 0.02, 9),
    "Rock_A": (rock_a, 0.08, 10),
    "Rock_B": (rock_b, 0.05, 11),
    "LogBarrier": (log_barrier, 0.03, 12),
    # Cemetery: tall.
    "DeadTree": (dead_tree, 0.0, 13),
    "Pine_Dark": (make_pine(5.0, 4, PINE_NIGHT, PINE_NIGHT_TIP, 0.45), 0.0, 14),
    "NicheWall": (niche_wall, 0.0, 15),
    "IronFence": (iron_fence, 0.0, 16),
    "Hedge": (make_hedge(2.0, 0.85, 1.4), 0.0, 17),
    # Cemetery: low.
    "TombRound": (tomb_round, 0.0, 18),
    "TombCross": (tomb_cross, 0.0, 19),
    "TombSlab": (tomb_slab, 0.0, 20),
    "HedgeLow": (make_hedge(2.0, 0.7, 0.6), 0.0, 21),
    "StoneWallBroken": (stone_wall_broken, 0.0, 22),
    "IronGate": (iron_gate, 0.0, 23),
}


def build(name, offset_x=0.0):
    builder_fn, sink, seed = MODELS[name]
    b = Builder(seed)
    builder_fn(b)
    bm = b.bm
    rng = random.Random(seed * 7919)
    # Pivot: centre of the footprint, ground at z = 0 (minus the sink).
    lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
    hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
    bmesh.ops.translate(bm, vec=Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z - sink)), verts=list(bm.verts))
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))

    col = bm.loops.layers.float_color.new("Col")
    for face in bm.faces:
        base = b.colors[face[b.layer]]
        k = 1.0 + rng.uniform(-b.facet_jitter, b.facet_jitter)
        c = (min(base[0] * k, 1.0), min(base[1] * k, 1.0), min(base[2] * k, 1.0), 1.0)
        for loop in face.loops:
            loop[col] = c

    mesh_name = "SM_" + name
    me = bpy.data.meshes.new(mesh_name)
    bm.to_mesh(me)
    bm.free()
    for poly in me.polygons:
        poly.use_smooth = False
    me.color_attributes.active_color_name = "Col"
    me.color_attributes.render_color_index = me.color_attributes.active_color_index
    mat = bpy.data.materials.get("M_Boundary_VertexColor")
    if mat is None:
        mat = bpy.data.materials.new("M_Boundary_VertexColor")
        mat.use_nodes = True
        nodes = mat.node_tree.nodes
        bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        attr = nodes.new("ShaderNodeVertexColor")
        attr.layer_name = "Col"
        mat.node_tree.links.new(attr.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
    me.materials.append(mat)
    ob = bpy.data.objects.new(mesh_name, me)
    bpy.context.scene.collection.objects.link(ob)

    os.makedirs(OUT_DIR, exist_ok=True)
    for other in bpy.context.scene.objects:
        other.select_set(other == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT_DIR, mesh_name + ".fbx"), use_selection=True,
                             object_types={"MESH"}, mesh_smooth_type="FACE", colors_type="LINEAR",
                             apply_unit_scale=True, bake_anim=False)
    ob.location.x = offset_x
    dims = tuple(round(d, 2) for d in ob.dimensions)
    return ob, "%s: %d faces, size %s m" % (mesh_name, len(me.polygons), dims)


def build_all(names=None):
    bpy.ops.wm.read_homefile(use_empty=True)
    x = 0.0
    for name in names or list(MODELS):
        ob, info = build(name)
        width = ob.dimensions.x
        ob.location.x = x + width / 2
        x += width + 1.0
        print(info)
    if names is None:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_DIR, "Boundary.blend"))


if __name__ == "__main__" and bpy.app.background:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    build_all(argv or None)
