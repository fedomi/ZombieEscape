"""
Last Descent - low-poly obstacles for the open rooms of level 1 (forest) and level 2 (cemetery): the pieces that mark
the room edges, the scenery outside them and a few cemetery props for inside the rooms.

Style rules: ASSETS.md (made to match the Synty POLYGON packs of the project).

Run in the background (reproducible, no Blender window needed):
    blender -b --factory-startup --python Tools/Blender/build_boundary_models.py            # every model
    blender -b --factory-startup --python Tools/Blender/build_boundary_models.py -- Pine_A   # some of them
or inside Blender 5.3 (MCP for Blender, Scripting tab):
    exec(open(r"<project>/Tools/Blender/build_boundary_models.py").read()); build_all()

Colour: like Synty, every face is UV-mapped onto one flat colour swatch of the POLYGON Generic atlas
(Generic_01_A.png), so in Unreal the models share the Synty material MI_Generic_01_A and its palette. The palette
below names the colour each part should have; the closest flat swatch of the atlas is picked for it.
Flat shading (hard normals), faceted silhouettes, Synty-like polygon budgets (ASSETS.md).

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
import numpy as np
from mathutils import Matrix, Vector

PROJECT_DIR = r"D:\Gamedev Projects\Unreal Engine\ZombieEscape"
OUT_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Boundary")
ATLAS_PATH = os.path.join(PROJECT_DIR, "SourceArt", "Synty", "POLYGON_Generic_SourceFiles_v3", "Textures", "Alts",
                          "Generic_01_A.png")
MATERIAL_SLOT = "MI_Generic_01_A"  # Same slot name as the Synty Generic meshes.

# Palette (ASSETS.md): sRGB targets. Nature uses the very swatches of the Synty Generic trees, bushes, rocks and
# stumps; stone and iron use the atlas swatches closest to STYLE.md's limestone and obsidian.
LEAF_LIT = "#6A7B52"      # Synty tree canopy, lit.
LEAF_MID = "#586644"      # Synty tree canopy, shade.
LEAF_DARK = "#4E543D"     # Synty pine / bush.
PINE_MID = "#5E654A"      # Synty pine, lit.
PINE_NIGHT = "#3F4535"    # Darker pine of the cemetery.
STONE_LIT = "#8E8A80"     # Limestone (STYLE.md #D8CFC0) at Synty's value range: the warm sun brings it up.
STONE_MID = "#77736B"
STONE_SHADE = "#5E5B56"
ROCK_LIT = "#5C5B57"      # Synty rock.
ROCK_SHADE = "#4C4B48"
IRON = "#3F4247"          # Synty metal barrel.
NICHE_HOLE = "#25221F"
BARK = "#6B5E4E"          # Synty stump / trunk.
BARK_DARK = "#574C3F"
END_GRAIN = "#9B835A"
DEAD_BARK = "#39342D"     # Synty dead tree.
DEAD_BARK_LIT = "#554B40"
MOSS = "#586644"
FLOWER = "#DBC7A9"
WAX = "#DBC7A9"
FLAME = "#E8A33C"
DIRT = "#5A4A3A"
PUMPKIN = "#9A5A2E"


class Atlas:
    """Flat colour swatches of the Synty atlas and the UV of the closest one to a colour."""

    def __init__(self, path, step=8, radius=6):
        image = bpy.data.images.load(path, check_existing=True)
        image.colorspace_settings.name = "Non-Color"  # Raw sRGB values, compared with the sRGB targets.
        w, h = image.size
        pixels = np.empty(w * h * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        rgb = pixels.reshape(h, w, 4)[:, :, :3]
        self.image = image
        self.uvs = []
        self.colors = []
        for y in range(radius, h - radius, step):
            for x in range(radius, w - radius, step):
                patch = rgb[y - radius:y + radius + 1, x - radius:x + radius + 1]
                if float((patch.max(axis=(0, 1)) - patch.min(axis=(0, 1))).max()) < 1.5 / 255:
                    self.uvs.append(((x + 0.5) / w, (y + 0.5) / h))
                    self.colors.append(rgb[y, x])
        self.colors = np.array(self.colors)
        self.cache = {}

    def uv(self, hex_color):
        if hex_color not in self.cache:
            h = hex_color.lstrip("#")
            target = np.array([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])
            index = int(np.argmin(((self.colors - target) ** 2).sum(axis=1)))
            self.cache[hex_color] = (self.uvs[index], "#%02X%02X%02X" % tuple(int(round(c * 255)) for c in self.colors[index]))
        return self.cache[hex_color]


class Builder:
    """Accumulates primitives in one bmesh; each face keeps an index into self.colors."""

    def __init__(self, seed):
        self.bm = bmesh.new()
        self.layer = self.bm.faces.layers.int.new("cidx")
        self.tag = self.bm.verts.layers.int.new("built")  # 1 once a vertex belongs to a finished primitive.
        self.colors = []
        self.rng = random.Random(seed)

    def _color_index(self, color):
        self.colors.append(color)
        return len(self.colors) - 1

    def _new(self, before=None):
        """Vertices of the primitive being built: those not yet tagged by _finish. (Identity sets and vertex counts
        both break: operators such as bevel, cone apexes or icosphere subdivision free and reuse vertex slots.)"""
        return [v for v in self.bm.verts if v[self.tag] == 0]

    def _finish(self, verts, color, center=(0, 0, 0), rot=None, top=None, bottom=None):
        if rot is not None:
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=rot, verts=verts)
        bmesh.ops.translate(self.bm, vec=Vector(center), verts=verts)
        for v in verts:
            v[self.tag] = 1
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
        before = len(self.bm.verts)
        verts = bmesh.ops.create_cube(self.bm, size=1.0)["verts"]
        bmesh.ops.scale(self.bm, vec=Vector(size), verts=verts)
        if bevel > 0:
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=edges + verts, offset=bevel, segments=1, affect="EDGES")
        return self._finish(self._new(before), color, center, rot, top)

    def cone(self, center, r1, r2, depth, color, segments=8, rot=None, top=None, bottom=None, twist=0.0, jag=0.0,
             wobble=0.0):
        """Cylinder/cone along Z centred on center (r1 at the bottom).
        jag: every other bottom-rim vertex drops by jag * depth (Synty-style ragged pine tiers).
        wobble: random radial change of the rim vertices (0.1 = +-10%)."""
        before = len(self.bm.verts)
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments, radius1=r1, radius2=r2,
                              depth=depth)
        verts = self._new(before)
        if jag or wobble:
            bottom_ring = sorted((v for v in verts if v.co.z < -depth / 2 + 1e-4 and v.co.xy.length > 1e-4),
                                 key=lambda v: math.atan2(v.co.y, v.co.x))
            for i, v in enumerate(bottom_ring):
                if i % 2:
                    v.co.z -= jag * depth
                v.co.x *= 1.0 + self.rng.uniform(-wobble, wobble)
                v.co.y *= 1.0 + self.rng.uniform(-wobble, wobble)
        if twist:
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=Matrix.Rotation(twist, 4, "Z"), verts=verts)
        return self._finish(verts, color, center, rot, top, bottom)

    def blob(self, center, radius, color, scale=(1, 1, 1), jitter=0.12, subdiv=2, top=None, bottom=None, flat_base=None):
        """Faceted lump (icosphere pushed around at random). flat_base: clamp vertices below this local z."""
        before = len(self.bm.verts)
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
        before = len(self.bm.verts)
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
        before = len(self.bm.verts)
        front = [self.bm.verts.new((x, y0, z)) for x, z in outline]
        back = [self.bm.verts.new((x, y1, z)) for x, z in outline]
        caps = [self.bm.faces.new(front), self.bm.faces.new(back[::-1])]
        n = len(outline)
        for i in range(n):
            j = (i + 1) % n
            self.bm.faces.new((front[j], front[i], back[i], back[j]))
        bmesh.ops.triangulate(self.bm, faces=caps, quad_method="BEAUTY", ngon_method="BEAUTY")
        return self._finish(self._new(before), color, center)



    def tier(self, center, r1, r2, depth, color, segments=12, top=None, bottom=None, twist=0.0, jag=0.18, bulge=0.08):
        """Pine tier: ragged cone with a middle ring pushed out, so its sides read rounded but faceted."""
        bm = self.bm
        mid_r = (r1 + r2) * 0.5 * (1.0 + bulge)
        rings = []
        for k_ring, (r, z) in enumerate(((r1, -depth / 2), (mid_r, 0.0), (r2, depth / 2))):
            ring = []
            for k in range(segments):
                a = 2 * math.pi * k / segments + twist
                rr = r
                zz = z
                if k_ring == 0:
                    rr *= 1.0 + self.rng.uniform(-0.07, 0.07)
                    zz -= jag * depth if k % 2 else 0.0
                ring.append(bm.verts.new((math.cos(a) * rr, math.sin(a) * rr, zz)))
            rings.append(ring)
        verts = [v for ring in rings for v in ring]
        for i in range(2):
            for k in range(segments):
                j = (k + 1) % segments
                bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
        bm.faces.new(rings[0][::-1])
        if r2 > 1e-4:
            bm.faces.new(rings[2])
        else:
            apex = bm.verts.new((0.0, 0.0, depth / 2))
            verts.append(apex)
            for k in range(segments):
                bm.faces.new((rings[1][k], rings[1][(k + 1) % segments], apex))
            for v in rings[2]:
                bm.verts.remove(v)
            verts = [v for v in verts if v.is_valid]
        return self._finish(verts, color, center, None, top, bottom)


def rot_x(deg):
    return Matrix.Rotation(math.radians(deg), 4, "X")


def rot_y(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Y")


def rot_z(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Z")


def arch_outline(width, height, segments=8):
    """Headstone outline in XZ: straight sides and a round top."""
    r = width / 2
    pts = [(-r, 0.0), (r, 0.0)]
    for i in range(segments + 1):
        a = math.pi * i / segments
        pts.append((r * math.cos(a), height - r + r * math.sin(a)))
    return pts


def lift(b, faces, dz):
    bmesh.ops.translate(b.bm, vec=Vector((0, 0, dz)), verts=list({v for f in faces for v in f.verts}))


# ---------------------------------------------------------------------------
# Forest
# ---------------------------------------------------------------------------

def make_pine(height, tiers, body, tip, under, seed_twist):
    def build(b):
        b.cone((0, 0, height * 0.12), 0.17, 0.11, height * 0.24, BARK, segments=7, bottom=BARK_DARK)
        base_r = height * 0.26
        z = height * 0.16
        tier_h = (height - z) / (tiers * 0.7)
        for t in range(tiers):
            r = base_r * (1.0 - t / (tiers + 0.5))
            top_r = r * 0.22 if t < tiers - 1 else 0.0
            b.tier((0, 0, z + tier_h / 2), r, top_r, tier_h, body, top=tip, bottom=under, twist=seed_twist * (t + 1))
            z += tier_h * 0.7
    return build


def make_round_tree(height, canopy_radius, extra_blobs):
    def build(b):
        trunk_h = height * 0.5
        b.branch([(0, 0, 0), (0.05, 0.02, trunk_h * 0.5), (-0.03, 0.04, trunk_h)], 0.24, 0.13, BARK, sides=7)
        b.branch([(0, 0.02, trunk_h * 0.6), (0.45, 0.12, trunk_h * 0.95), (0.6, 0.2, trunk_h * 1.1)], 0.09, 0.04,
                 BARK, sides=5)
        b.branch([(0, 0.02, trunk_h * 0.7), (-0.4, -0.2, trunk_h * 1.0)], 0.08, 0.04, BARK, sides=5)
        for k in range(4):
            a = 2 * math.pi * k / 4 + 0.4
            b.branch([(math.cos(a) * 0.12, math.sin(a) * 0.12, 0.25), (math.cos(a) * 0.45, math.sin(a) * 0.45, 0.0)],
                     0.12, 0.05, BARK_DARK, sides=4)
        cz = height - canopy_radius * 0.95
        b.blob((0, 0, cz), canopy_radius, LEAF_MID, scale=(1, 1, 0.82), jitter=0.1, top=LEAF_LIT, bottom=LEAF_DARK)
        for dx, dy, dz, r in extra_blobs:
            b.blob((dx, dy, cz + dz), canopy_radius * r, LEAF_MID, scale=(1, 1, 0.85), jitter=0.1, top=LEAF_LIT,
                   bottom=LEAF_DARK)
    return build


def fallen_log(b):
    faces = b.cone((0, 0, 0), 0.3, 0.26, 2.5, BARK, segments=11, rot=rot_y(90), twist=0.2, wobble=0.05)
    lift(b, faces, 0.27)
    b.recolor(faces, lambda f: abs(f.normal.x) > 0.9, END_GRAIN)
    b.recolor(faces, lambda f: f.normal.z < -0.5, BARK_DARK)
    b.branch([(0.4, 0.05, 0.45), (0.55, -0.25, 0.75), (0.6, -0.35, 0.95)], 0.07, 0.03, BARK)
    b.branch([(-0.7, 0.1, 0.4), (-0.9, 0.45, 0.6)], 0.06, 0.025, BARK)
    b.blob((-0.35, 0.0, 0.55), 0.3, MOSS, scale=(1.4, 0.8, 0.25), jitter=0.1, top=LEAF_LIT)
    b.blob((0.95, 0.32, 0.12), 0.26, LEAF_MID, scale=(1, 1, 0.7), top=LEAF_LIT, flat_base=-0.1)
    for dx in (-0.2, 0.15):
        b.cone((dx, -0.29, 0.32), 0.09, 0.07, 0.03, FLOWER, segments=7, rot=rot_x(90))


def stump(b):
    faces = b.cone((0, 0, 0.25), 0.42, 0.36, 0.5, BARK, segments=12, twist=0.1, wobble=0.06)
    b.recolor(faces, lambda f: f.normal.z > 0.9, END_GRAIN)
    b.cone((0, 0, 0.505), 0.25, 0.25, 0.01, BARK_DARK, segments=10)
    b.cone((0, 0, 0.51), 0.12, 0.12, 0.01, END_GRAIN, segments=8)
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.3
        b.branch([(math.cos(a) * 0.3, math.sin(a) * 0.3, 0.22), (math.cos(a) * 0.64, math.sin(a) * 0.64, 0.02)],
                 0.11, 0.05, BARK_DARK, sides=5)
    b.blob((0.12, -0.05, 0.52), 0.14, MOSS, scale=(1.3, 1, 0.3), top=LEAF_LIT)


def bush_a(b):
    for dx, dy, dz, r in ((0, 0, 0.55, 0.62), (0.55, 0.15, 0.4, 0.45), (-0.5, -0.1, 0.42, 0.48),
                          (0.1, 0.45, 0.35, 0.4), (-0.15, -0.42, 0.33, 0.38)):
        b.blob((dx, dy, dz), r, LEAF_MID, scale=(1, 1, 0.85), top=LEAF_LIT, bottom=LEAF_DARK, flat_base=-dz)


def bush_b(b):
    for dx, dy, dz, r in ((0, 0, 0.3, 0.55), (0.6, 0.1, 0.22, 0.4), (-0.55, 0.05, 0.25, 0.42), (0.1, 0.35, 0.2, 0.35)):
        b.blob((dx, dy, dz), r, LEAF_DARK, scale=(1.1, 1, 0.6), top=LEAF_MID, flat_base=-dz)
    for k in range(7):
        a = b.rng.uniform(0, 2 * math.pi)
        r = b.rng.uniform(0.15, 0.7)
        b.cone((math.cos(a) * r, math.sin(a) * r * 0.6, 0.5 + b.rng.uniform(-0.05, 0.05)), 0.06, 0.03, 0.05,
               FLOWER, segments=5)


def rock_a(b):
    faces = b.blob((0, 0, 0.25), 0.7, ROCK_SHADE, scale=(1.25, 0.9, 0.62), jitter=0.15, subdiv=3, top=ROCK_LIT,
                   flat_base=-0.35)
    b.blob((0.15, 0.05, 0.6), 0.3, MOSS, scale=(1.4, 1.0, 0.25), jitter=0.1, top=LEAF_LIT)


def rock_b(b):
    for dx, dy, r, s in ((0, 0, 0.45, (1.1, 1, 0.8)), (0.55, 0.2, 0.3, (1, 1, 0.9)), (-0.45, 0.25, 0.25, (1, 0.9, 0.8))):
        b.blob((dx, dy, r * 0.45), r, ROCK_SHADE, scale=s, jitter=0.18, top=ROCK_LIT, flat_base=-r * 0.5)


def log_barrier(b):
    """Pile of logs blocking a 3.2 m doorway while the room fights: two at the bottom, one on top, two stakes."""
    for y, z, r, twist in ((-0.27, 0.27, 0.27, 0.1), (0.27, 0.27, 0.27, 0.5), (0.0, 0.72, 0.25, 0.3)):
        faces = b.cone((0, 0, 0), r, r * 0.92, 3.5, BARK, segments=11, rot=rot_y(90), twist=twist, wobble=0.04)
        bmesh.ops.translate(b.bm, vec=Vector((0, y, z)), verts=list({v for f in faces for v in f.verts}))
        b.recolor(faces, lambda f: abs(f.normal.x) > 0.9, END_GRAIN)
        b.recolor(faces, lambda f: f.normal.z < -0.5, BARK_DARK)
    for x in (-1.45, 1.45):
        for y in (-0.58, 0.58):
            b.cone((x, y, 0.55), 0.07, 0.02, 1.1, BARK_DARK, segments=6)
    b.blob((-0.6, -0.05, 0.98), 0.28, MOSS, scale=(1.5, 0.7, 0.25), top=LEAF_LIT)


# ---------------------------------------------------------------------------
# Cemetery
# ---------------------------------------------------------------------------

def dead_tree(b):
    trunk = [(0, 0, 0), (0.1, 0.05, 1.0), (-0.05, 0.1, 2.0), (0.15, 0.0, 2.9), (0.05, -0.1, 3.6)]
    b.branch(trunk, 0.3, 0.07, DEAD_BARK, sides=7)
    limbs = [
        [(0.05, 0.07, 1.6), (0.7, 0.2, 2.3), (1.2, 0.1, 3.0), (1.35, 0.3, 3.4)],
        [(-0.02, 0.1, 2.1), (-0.7, 0.0, 2.7), (-1.1, -0.2, 3.5)],
        [(0.12, 0.02, 2.7), (0.3, -0.6, 3.3), (0.2, -0.95, 3.9)],
        [(0.0, 0.05, 1.2), (-0.5, 0.45, 1.6), (-0.8, 0.7, 2.2)],
    ]
    for limb in limbs:
        b.branch(limb, 0.11, 0.025, DEAD_BARK_LIT, sides=5)
    twigs = [[(1.0, 0.15, 2.75), (1.35, -0.2, 2.95)], [(-0.85, -0.05, 3.0), (-0.9, 0.35, 3.3)],
             [(0.25, -0.5, 3.2), (0.6, -0.6, 3.45)], [(-0.6, 0.55, 1.85), (-0.55, 0.95, 2.05)],
             [(0.9, 0.18, 2.6), (1.0, 0.6, 2.8)], [(-0.4, 0.02, 2.5), (-0.5, -0.4, 2.75)]]
    for twig in twigs:
        b.branch(twig, 0.04, 0.015, DEAD_BARK_LIT, sides=4)
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.5
        b.branch([(math.cos(a) * 0.15, math.sin(a) * 0.15, 0.3), (math.cos(a) * 0.65, math.sin(a) * 0.65, 0.0)],
                 0.13, 0.05, DEAD_BARK, sides=5)


def tomb_round(b):
    b.box((0, 0, 0.06), (0.85, 0.42, 0.12), STONE_SHADE, bevel=0.02, top=STONE_MID)
    b.prism_xz(arch_outline(0.62, 0.95), -0.08, 0.08, STONE_LIT, center=(0, 0, 0.12))
    b.box((0, -0.085, 0.62), (0.34, 0.01, 0.3), STONE_SHADE)
    b.box((0, -0.085, 0.86), (0.06, 0.012, 0.16), STONE_SHADE)
    b.box((0, -0.085, 0.88), (0.14, 0.012, 0.045), STONE_SHADE)
    b.blob((-0.2, -0.05, 0.14), 0.13, MOSS, scale=(1.4, 1, 0.3), top=LEAF_LIT)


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
    b.blob((0.25, -0.75, 0.25), 0.15, MOSS, scale=(1.3, 1, 0.3), top=LEAF_LIT)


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
    b.box((0, 0, 3.25), (0.12, 0.12, 0.6), STONE_LIT, bevel=0.01)
    b.box((0, 0, 3.35), (0.4, 0.12, 0.12), STONE_LIT, bevel=0.01)
    b.blob((-1.2, -0.3, 2.85), 0.3, MOSS, scale=(1.4, 1, 0.25), top=LEAF_LIT)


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
        before = len(b.bm.verts)
        res = bmesh.ops.create_cube(b.bm, size=1.0)
        verts = res["verts"]
        bmesh.ops.scale(b.bm, vec=Vector((length, depth, height)), verts=verts)
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.subdivide_edges(b.bm, edges=edges, cuts=3, use_grid_fill=True)
        verts = b._new(before)
        for v in verts:
            if v.co.z > -height / 2 + 0.01:
                v.co.x += b.rng.uniform(-0.05, 0.05)
                v.co.y += b.rng.uniform(-0.06, 0.06)
                v.co.z += b.rng.uniform(-0.05, 0.07) * (1 if v.co.z > 0 else 0.4)
        bmesh.ops.bevel(b.bm, geom=list({e for v in verts for e in v.link_edges if e.calc_face_angle(0) > 0.6}),
                        offset=0.04, segments=1, affect="EDGES")
        b._finish(b._new(before), PINE_NIGHT, (0, 0, height / 2), None, LEAF_DARK, NICHE_HOLE)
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
    b.blob((-0.9, 0.0, 0.66), 0.22, MOSS, scale=(1.4, 1, 0.25), top=LEAF_LIT)


# --- Cemetery props for inside the rooms (replace the Kenney graveyard kit) ---

def crypt(b):
    """Small mausoleum, 2.4 x 2.8 m, 3 m tall: plinth, walls, two columns, gabled roof, dark door, cross."""
    b.box((0, 0, 0.12), (2.6, 3.0, 0.24), STONE_SHADE, bevel=0.03, top=STONE_MID)
    b.box((0, 0.15, 1.2), (2.2, 2.5, 1.95), STONE_LIT, bevel=0.03)
    roof = [(-1.35, 0.0), (1.35, 0.0), (0.0, 0.85)]
    b.prism_xz(roof, -1.45, 1.55, STONE_MID, center=(0, 0, 2.17))
    b.box((0, 0.05, 2.2), (2.5, 3.0, 0.12), STONE_SHADE, bevel=0.02, top=STONE_MID)
    for x in (-0.85, 0.85):
        b.cone((x, -1.2, 1.2), 0.14, 0.12, 1.95, STONE_LIT, segments=8)
        b.box((x, -1.2, 2.13), (0.34, 0.34, 0.1), STONE_MID, bevel=0.01)
    b.box((0, -1.1, 0.95), (0.9, 0.06, 1.45), NICHE_HOLE)
    b.box((0, -1.13, 0.95), (0.06, 0.02, 1.4), IRON)
    b.box((0, -1.2, 3.2), (0.1, 0.1, 0.55), STONE_LIT, bevel=0.01)
    b.box((0, -1.2, 3.3), (0.34, 0.1, 0.1), STONE_LIT, bevel=0.01)
    b.box((0, -1.4, 0.32), (1.2, 0.35, 0.16), STONE_MID, bevel=0.02, top=STONE_LIT)
    b.blob((0.8, 0.9, 2.5), 0.4, MOSS, scale=(1.5, 1.2, 0.3), top=LEAF_LIT)


def coffin(b):
    """Old wooden coffin lying on the ground, 1.9 m long, along X."""
    outline = [(-0.27, 0.0), (0.27, 0.0), (0.34, 0.12), (0.22, 0.3), (-0.22, 0.3), (-0.34, 0.12)]
    faces = b.prism_xz(outline, -0.95, 0.95, BARK_DARK)
    bmesh.ops.rotate(b.bm, cent=Vector((0, 0, 0)), matrix=rot_z(90), verts=list({v for f in faces for v in f.verts}))
    b.recolor(faces, lambda f: f.normal.z > 0.8, BARK)
    b.box((0.35, 0, 0.31), (0.06, 0.4, 0.02), END_GRAIN)
    b.box((0.2, 0, 0.31), (0.06, 0.18, 0.025), END_GRAIN)


def candles(b):
    """Cluster of melted candles on a low stone."""
    b.blob((0, 0, 0.04), 0.3, STONE_SHADE, scale=(1.2, 1, 0.3), jitter=0.12, top=STONE_MID, flat_base=-0.04)
    for dx, dy, h in ((0, 0, 0.32), (0.16, 0.08, 0.22), (-0.14, 0.06, 0.26), (0.05, -0.16, 0.17), (-0.08, -0.12, 0.12)):
        b.cone((dx, dy, 0.08 + h / 2), 0.045, 0.04, h, WAX, segments=6)
        b.cone((dx, dy, 0.08 + h + 0.035), 0.022, 0.0, 0.07, FLAME, segments=5)


def grave_mound(b):
    """Fresh grave: low mound of earth with a leaning wooden cross at the +Y end. Walkable."""
    b.blob((0, -0.1, 0.0), 0.6, DIRT, scale=(0.75, 1.55, 0.28), jitter=0.12, subdiv=2, flat_base=-0.02)
    b.box((0.0, 0.95, 0.45), (0.07, 0.07, 0.9), BARK, rot=rot_x(-8))
    b.box((0.0, 0.92, 0.65), (0.45, 0.06, 0.07), BARK, rot=rot_x(-8))


def pumpkin(b):
    """Ribbed pumpkin: three overlapping squashed lumps, stem and a leaf."""
    for dx, dy, r in ((0.0, 0.0, 0.3), (0.1, 0.06, 0.24), (-0.09, -0.05, 0.25)):
        b.blob((dx, dy, 0.2), r, PUMPKIN, scale=(1, 1, 0.75), jitter=0.06, flat_base=-0.2)
    b.cone((0, 0, 0.45), 0.04, 0.03, 0.12, BARK_DARK, segments=5)
    b.blob((0.12, 0.05, 0.42), 0.08, LEAF_MID, scale=(1.4, 1, 0.3))


# name: (builder, sink below the ground in m, seed)
MODELS = {
    # Forest: tall (far sides).
    "Pine_A": (make_pine(5.6, 5, LEAF_DARK, PINE_MID, PINE_NIGHT, 0.35), 0.0, 1),
    "Pine_B": (make_pine(4.4, 4, LEAF_DARK, PINE_MID, PINE_NIGHT, 0.6), 0.0, 2),
    "Pine_C": (make_pine(3.4, 4, PINE_MID, LEAF_LIT, LEAF_DARK, 0.2), 0.0, 3),
    "RoundTree_A": (make_round_tree(4.6, 1.3, [(0.85, 0.3, -0.25, 0.65), (-0.75, -0.35, -0.15, 0.7),
                                               (0.1, -0.7, -0.35, 0.55), (-0.3, 0.75, -0.3, 0.6),
                                               (0.2, 0.1, 0.55, 0.55)]), 0.0, 4),
    "RoundTree_B": (make_round_tree(3.8, 1.15, [(0.6, -0.5, -0.25, 0.6), (-0.65, 0.3, -0.2, 0.62),
                                                (0.1, 0.55, 0.3, 0.5)]), 0.0, 5),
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
    "Pine_Dark": (make_pine(5.0, 5, PINE_NIGHT, LEAF_DARK, NICHE_HOLE, 0.45), 0.0, 14),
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
    # Cemetery: inside the rooms.
    "Crypt": (crypt, 0.0, 24),
    "Coffin": (coffin, 0.0, 25),
    "Candles": (candles, 0.0, 26),
    "GraveMound": (grave_mound, 0.0, 27),
    "Pumpkin": (pumpkin, 0.02, 28),
}

_ATLAS = None


def atlas():
    global _ATLAS
    if _ATLAS is None:
        _ATLAS = Atlas(ATLAS_PATH)
    return _ATLAS


def atlas_material():
    """Preview material: the Synty atlas through the UVs (in Unreal the slot gets MI_Generic_01_A)."""
    mat = bpy.data.materials.get(MATERIAL_SLOT)
    if mat is None:
        mat = bpy.data.materials.new(MATERIAL_SLOT)
        mat.use_nodes = True
        nodes = mat.node_tree.nodes
        bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        image = bpy.data.images.load(ATLAS_PATH, check_existing=False)
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = image
        tex.interpolation = "Closest"
        mat.node_tree.links.new(tex.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.86
    return mat


def build(name, offset_x=0.0):
    builder_fn, sink, seed = MODELS[name]
    b = Builder(seed)
    builder_fn(b)
    bm = b.bm
    # Pivot: centre of the footprint, ground at z = 0 (minus the sink).
    lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
    hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
    bmesh.ops.translate(bm, vec=Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z - sink)), verts=list(bm.verts))
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))

    # Synty-style texturing: every face's UVs sit on one flat swatch of the atlas.
    uv_layer = bm.loops.layers.uv.new("UVMap")
    used = set()
    for face in bm.faces:
        target = b.colors[face[b.layer]]
        uv, swatch = atlas().uv(target)
        used.add((target, swatch))
        for loop in face.loops:
            loop[uv_layer].uv = uv

    mesh_name = "SM_" + name
    me = bpy.data.meshes.new(mesh_name)
    bm.to_mesh(me)
    bm.free()
    for poly in me.polygons:
        poly.use_smooth = False
    me.materials.append(atlas_material())
    ob = bpy.data.objects.new(mesh_name, me)
    bpy.context.scene.collection.objects.link(ob)

    os.makedirs(OUT_DIR, exist_ok=True)
    for other in bpy.context.scene.objects:
        other.select_set(other == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT_DIR, mesh_name + ".fbx"), use_selection=True,
                             object_types={"MESH"}, mesh_smooth_type="FACE", apply_unit_scale=True, bake_anim=False,
                             path_mode="STRIP")
    ob.location.x = offset_x
    me.calc_loop_triangles()
    dims = tuple(round(d, 2) for d in ob.dimensions)
    swatches = " ".join("%s->%s" % pair for pair in sorted(used))
    return ob, "%s: %d tris, size %s m | %s" % (mesh_name, len(me.loop_triangles), dims, swatches)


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
