"""
Last Descent - low-poly models of the passive items, the ammo box and the weapons without a model.

Run inside Blender 5.3 (through the MCP for Blender server, or the Scripting tab):
    exec(open(r"<project>/Tools/Blender/build_item_models.py").read()); build_all()      # every model
    exec(open(r"<project>/Tools/Blender/build_item_models.py").read()); build_all(["Scope"])  # some of them

Each model is built in an empty scene from boxes, cylinders, extruded outlines and swept bars, all in one mesh with
one material slot per colour, then saved as SourceArt/<Name>/SM_<Name>.blend and exported as SM_<Name>.fbx.
Units are metres (1 Blender unit = 1 m = 100 UE cm). Tools/Python/setup_item_meshes.py imports the FBX files and
puts the lit "Color" material on every slot; the data assets give the colour of each slot (MeshSlotColors), so the
colours here are only a preview.

Items, the ammo box: pivot in the centre of the bounding box, laid out to read from the top-down camera.
Weapons: pivot on the grip (where the hand socket holds it, like the Synty revolver), barrel towards -Y (+Y in UE),
grip downwards.
"""

import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector

PROJECT_DIR = r"D:\Gamedev Projects\Unreal Engine\ZombieEscape"


class Builder:
    """Accumulates primitives in one bmesh; every primitive gets a material index."""

    def __init__(self):
        self.bm = bmesh.new()

    def _new_verts(self, before):
        return [v for v in self.bm.verts if v not in before]

    def _place(self, verts, mat, center=(0, 0, 0), rot=None):
        if rot is not None:
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=rot, verts=verts)
        bmesh.ops.translate(self.bm, vec=Vector(center), verts=verts)
        for face in {f for v in verts for f in v.link_faces}:
            face.material_index = mat

    def box(self, center, size, mat, bevel=0.0, rot=None):
        before = set(self.bm.verts)
        verts = bmesh.ops.create_cube(self.bm, size=1.0)["verts"]
        bmesh.ops.scale(self.bm, vec=Vector(size), verts=verts)
        if bevel > 0:
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=edges + verts, offset=bevel, segments=1, affect="EDGES")
        self._place(self._new_verts(before), mat, center, rot)

    def cylinder(self, center, radius, length, mat, axis="Z", radius2=None, segments=12, rot=None):
        """Cylinder (or cone with radius2) centred on center, along axis. radius is at the -axis end."""
        before = set(self.bm.verts)
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments, radius1=radius,
                              radius2=radius if radius2 is None else radius2, depth=length)
        verts = self._new_verts(before)
        if axis == "X":
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=Matrix.Rotation(math.pi / 2, 4, "Y"), verts=verts)
        elif axis == "Y":
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=Matrix.Rotation(-math.pi / 2, 4, "X"), verts=verts)
        elif axis == "-Y":
            bmesh.ops.rotate(self.bm, cent=Vector((0, 0, 0)), matrix=Matrix.Rotation(math.pi / 2, 4, "X"), verts=verts)
        self._place(verts, mat, center, rot)

    def prism(self, points, z0, z1, mat, rot=None, center=(0, 0, 0)):
        """Outline in XY (concave is fine) extruded from z0 to z1."""
        before = set(self.bm.verts)
        bottom = [self.bm.verts.new((x, y, z0)) for x, y in points]
        top = [self.bm.verts.new((x, y, z1)) for x, y in points]
        caps = [self.bm.faces.new(bottom[::-1]), self.bm.faces.new(top)]
        count = len(points)
        for i in range(count):
            j = (i + 1) % count
            self.bm.faces.new((bottom[i], bottom[j], top[j], top[i]))
        bmesh.ops.triangulate(self.bm, faces=caps, quad_method="BEAUTY", ngon_method="BEAUTY")
        self._place(self._new_verts(before), mat, center, rot)

    def ring(self, r_in, r_out, z0, z1, mat, segments=32):
        """Flat ring (annulus) around the Z axis from z0 to z1."""
        before = set(self.bm.verts)
        loops = []
        for r, z in ((r_out, z0), (r_out, z1), (r_in, z1), (r_in, z0)):
            loops.append([self.bm.verts.new((r * math.cos(2 * math.pi * i / segments),
                                             r * math.sin(2 * math.pi * i / segments), z)) for i in range(segments)])
        for k in range(4):
            a, b = loops[k], loops[(k + 1) % 4]
            for i in range(segments):
                j = (i + 1) % segments
                self.bm.faces.new((a[i], a[j], b[j], b[i]))
        self._place(self._new_verts(before), mat)

    def sweep(self, points, width, height, mat, closed=False, z=0.0):
        """Bar of width x height section along a path in the XY plane (at height z)."""
        before = set(self.bm.verts)
        count = len(points)
        rings = []
        for i, p in enumerate(points):
            a = points[i - 1] if (i > 0 or closed) else p
            b = points[(i + 1) % count] if (i < count - 1 or closed) else p
            tangent = Vector((b[0] - a[0], b[1] - a[1], 0.0)).normalized()
            normal = Vector((-tangent.y, tangent.x, 0.0))
            c = Vector((p[0], p[1], z))
            rings.append([self.bm.verts.new(c + normal * sx * width / 2 + Vector((0, 0, sz * height / 2)))
                          for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        for i in range(count if closed else count - 1):
            r0, r1 = rings[i], rings[(i + 1) % count]
            for k in range(4):
                self.bm.faces.new((r0[k], r0[(k + 1) % 4], r1[(k + 1) % 4], r1[k]))
        if not closed:
            self.bm.faces.new(rings[0][::-1])
            self.bm.faces.new(rings[-1])
        self._place(self._new_verts(before), mat)


def circle(cx, cy, r, segments=16, a0=0.0, a1=2 * math.pi, include_end=False):
    steps = segments if not include_end else segments + 1
    return [(cx + r * math.cos(a0 + (a1 - a0) * i / segments), cy + r * math.sin(a0 + (a1 - a0) * i / segments))
            for i in range(steps)]


def rounded_rect(w, h, r, segments=4):
    pts = []
    for cx, cy, a in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180),
                      (w / 2 - r, -h / 2 + r, 270)):
        pts += circle(cx, cy, r, segments, math.radians(a), math.radians(a + 90), include_end=True)
    return pts


def rot_x(deg):
    return Matrix.Rotation(math.radians(deg), 4, "X")


def rot_z(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Z")


# ---------------------------------------------------------------------------
# Passive items
# ---------------------------------------------------------------------------

def runner_boots(b):
    """Pair of sneakers: blue upper, white sole, collar and side stripe. Toes towards -Y."""
    for x in (-0.075, 0.075):
        b.box((x, 0.0, 0.015), (0.12, 0.30, 0.03), 1, bevel=0.01)
        b.box((x, 0.055, 0.08), (0.105, 0.16, 0.10), 0, bevel=0.02)
        b.box((x, -0.07, 0.055), (0.105, 0.15, 0.05), 0, bevel=0.02)
        b.box((x, 0.085, 0.14), (0.09, 0.09, 0.025), 1, bevel=0.005)
        side = 1 if x > 0 else -1
        b.box((x + side * 0.054, 0.0, 0.065), (0.006, 0.17, 0.022), 1)


def tactical_vest(b):
    """Vest lying flat (front up): body outline with neck V and armholes, three pouches and a belt."""
    outline = [(-0.17, -0.20), (0.17, -0.20), (0.17, 0.07), (0.12, 0.11), (0.115, 0.20), (0.055, 0.20),
               (0.0, 0.09), (-0.055, 0.20), (-0.115, 0.20), (-0.12, 0.11), (-0.17, 0.07)]
    b.prism(outline, 0.0, 0.06, 0)
    for x in (-0.105, 0.0, 0.105):
        b.box((x, -0.095, 0.075), (0.085, 0.09, 0.04), 1, bevel=0.008)
    b.box((0.0, -0.18, 0.065), (0.345, 0.03, 0.015), 1)
    for x in (-0.085, 0.085):
        b.box((x, 0.165, 0.065), (0.05, 0.06, 0.012), 1)


def extended_mag(b):
    """Magazine lying on its side with a longer, angled extension, a yellow seam band and two rounds on top."""
    b.box((0.0, 0.08, 0.0), (0.10, 0.24, 0.04), 0, bevel=0.006)
    b.box((0.02, -0.15, 0.0), (0.10, 0.24, 0.04), 0, bevel=0.006, rot=rot_z(10))
    b.box((0.003, -0.035, 0.0), (0.108, 0.03, 0.047), 1, rot=rot_z(5))
    b.box((0.04, -0.27, 0.0), (0.125, 0.025, 0.05), 0, bevel=0.005, rot=rot_z(10))
    for x, z in ((-0.018, 0.0), (0.018, 0.004)):
        b.cylinder((x, 0.215, z), 0.014, 0.03, 1, axis="-Y")
        b.cylinder((x, 0.245, z), 0.014, 0.03, 1, axis="-Y", radius2=0.004)


def light_trigger(b):
    """Trigger lying flat: dark frame and guard, curved golden blade."""
    b.box((0.0, 0.125, 0.0), (0.34, 0.06, 0.05), 1, bevel=0.008)
    guard = [(0.14, 0.10), (0.14, -0.02)] + circle(0.0, -0.02, 0.14, 10, 0.0, -math.pi, include_end=True)[1:] \
        + [(-0.14, 0.10)]
    b.sweep(guard, 0.03, 0.04, 1)
    outer = circle(0.12, 0.0, 0.17, 8, math.radians(140), math.radians(220), include_end=True)
    inner = circle(0.12, 0.0, 0.10, 8, math.radians(140), math.radians(220), include_end=True)
    b.prism(outer + inner[::-1], -0.018, 0.018, 0)


def scope(b):
    """Telescopic sight along X: dark tube, wide objective, eyepiece, turrets, mounts and green lenses."""
    b.cylinder((0.0, 0.0, 0.0), 0.035, 0.30, 0, axis="X", segments=16)
    b.cylinder((0.18, 0.0, 0.0), 0.035, 0.06, 0, axis="X", radius2=0.058, segments=16)
    b.cylinder((0.23, 0.0, 0.0), 0.058, 0.04, 0, axis="X", segments=16)
    b.cylinder((-0.175, 0.0, 0.0), 0.035, 0.05, 0, axis="X", segments=16)
    b.cylinder((-0.215, 0.0, 0.0), 0.046, 0.04, 0, axis="X", segments=16)
    b.cylinder((0.252, 0.0, 0.0), 0.05, 0.006, 1, axis="X", segments=16)
    b.cylinder((-0.237, 0.0, 0.0), 0.038, 0.006, 1, axis="X", segments=16)
    b.cylinder((0.0, 0.0, 0.052), 0.022, 0.04, 0)
    b.cylinder((0.0, 0.052, 0.0), 0.02, 0.035, 0, axis="-Y")
    for x in (-0.08, 0.08):
        b.box((x, 0.0, -0.04), (0.03, 0.05, 0.03), 0)


def hollow_points(b):
    """Three big rounds lying side by side: brass case, copper tip with a dark hollow at the point."""
    for x, y in ((-0.085, 0.02), (0.0, -0.02), (0.085, 0.02)):
        b.cylinder((x, y + 0.085, 0.0), 0.038, 0.014, 0, axis="-Y")
        b.cylinder((x, y, 0.0), 0.035, 0.16, 0, axis="-Y")
        b.cylinder((x, y - 0.115, 0.0), 0.035, 0.07, 1, axis="-Y", radius2=0.022)
        b.cylinder((x, y - 0.152, 0.0), 0.013, 0.006, 2, axis="-Y")


def experimental_vaccine(b):
    """Syringe along X: pale barrel with green serum, grey flange, plunger and needle."""
    b.cylinder((0.0, 0.0, 0.0), 0.035, 0.24, 0, axis="X", segments=14)
    b.cylinder((0.035, 0.0, 0.0), 0.037, 0.15, 1, axis="X", segments=14)
    b.box((-0.125, 0.0, 0.0), (0.015, 0.13, 0.03), 2, bevel=0.004)
    b.cylinder((-0.175, 0.0, 0.0), 0.012, 0.10, 2, axis="X")
    b.cylinder((-0.23, 0.0, 0.0), 0.034, 0.012, 2, axis="X", segments=14)
    b.cylinder((0.135, 0.0, 0.0), 0.022, 0.03, 2, axis="X", radius2=0.009)
    b.cylinder((0.19, 0.0, 0.0), 0.005, 0.08, 2, axis="X", segments=6)


def scrap_magnet(b):
    """Horseshoe magnet lying flat: red bend, silver pole tips."""
    path = [(0.10, 0.11)] + circle(0.0, 0.0, 0.10, 12, 0.0, -math.pi, include_end=True) + [(-0.10, 0.11)]
    b.sweep(path, 0.075, 0.075, 0)
    for x in (-0.10, 0.10):
        b.box((x, 0.145, 0.0), (0.077, 0.07, 0.077), 1)


def adrenaline(b):
    """Pink heart with a yellow lightning bolt on top."""
    heart = []
    for i in range(40):
        t = 2 * math.pi * i / 40
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        heart.append((x * 0.011, y * 0.011))
    b.prism(heart, 0.0, 0.08, 0)
    bolt = [(0.035, 0.12), (-0.06, -0.005), (0.0, -0.005), (-0.035, -0.14), (0.07, 0.03), (0.01, 0.03), (0.06, 0.12)]
    b.prism(bolt, 0.08, 0.10, 1, center=(0.0, -0.02, 0.0))


def lucky_plate(b):
    """Dog tag lying flat with a raised four-leaf clover and a ring at the top."""
    b.prism(rounded_rect(0.22, 0.32, 0.05), 0.0, 0.02, 0)
    b.sweep(circle(0.0, 0.18, 0.03, 12), 0.008, 0.008, 0, closed=True, z=0.01)
    cy = -0.01
    for dx, dy in ((0.0, 0.042), (0.0, -0.042), (0.042, 0.0), (-0.042, 0.0)):
        b.prism(circle(dx, cy + dy, 0.035, 14), 0.02, 0.035, 1)
    b.box((0.02, cy - 0.085, 0.027), (0.014, 0.07, 0.014), 1)


# ---------------------------------------------------------------------------
# Pickups
# ---------------------------------------------------------------------------

def ammo_box(b):
    """Olive crate full of standing rounds, with a yellow band around it."""
    b.box((0.0, 0.0, 0.0), (0.36, 0.24, 0.14), 0, bevel=0.01)
    b.box((0.0, 0.0, 0.045), (0.366, 0.246, 0.025), 2)
    for ix in range(5):
        for iy in range(3):
            x, y = -0.13 + ix * 0.065, -0.065 + iy * 0.065
            b.cylinder((x, y, 0.09), 0.022, 0.04, 1)
            b.cylinder((x, y, 0.125), 0.022, 0.03, 1, radius2=0.006)


def dynamite(b):
    """Bundle of three red sticks lying along X (two below, one on top), two dark bands and a fuse bent upwards."""
    for y, z in ((-0.023, 0.0), (0.023, 0.0), (0.0, 0.038)):
        b.cylinder((0.0, y, z), 0.022, 0.2, 0, axis="X", segments=10)
    for x in (-0.055, 0.055):
        b.box((x, 0.0, 0.017), (0.024, 0.098, 0.084), 1)
    b.cylinder((0.115, 0.0, 0.038), 0.006, 0.03, 2, axis="X", segments=6)
    # Second piece tilted 50 degrees up, starting where the straight one ends (x 0.13); spark at its tip.
    b.cylinder((0.146, 0.0, 0.057), 0.006, 0.05, 2, axis="X", segments=6, rot=Matrix.Rotation(math.radians(-50), 4, "Y"))
    b.cylinder((0.164, 0.0, 0.078), 0.012, 0.016, 3, segments=6)


# ---------------------------------------------------------------------------
# Boss room trapdoor (pivot not centred: see each model)
# ---------------------------------------------------------------------------

TRAPDOOR_RADIUS = 0.97


def trapdoor_half(b):
    """Half of the round trapdoor over the exit: wooden planks running along Y, two iron straps and a ring handle.
    Covers x >= 0 (the flat edge on the Y axis, 5 mm off it); pivot at the middle of the flat edge, on the bottom.
    The hinge is at the far edge (x = TRAPDOOR_RADIUS)."""
    r, gap, thick = TRAPDOOR_RADIUS, 0.005, 0.05
    outline = [(max(x, gap), y) for x, y in circle(0, 0, r, 24, -math.pi / 2, math.pi / 2, include_end=True)]
    b.prism(outline, 0.0, thick, 0)
    # Seams between planks: thin dark strips across the top.
    for x in (0.25, 0.5, 0.75):
        half_chord = math.sqrt(r * r - x * x) - 0.01
        b.box((x, 0.0, thick + 0.001), (0.014, 2 * half_chord, 0.004), 2)
    # Iron straps from the split to the rim, and a ring handle by the split.
    for y in (-0.42, 0.42):
        x_end = math.sqrt(r * r - y * y) - 0.02
        b.box(((gap + 0.02 + x_end) / 2, y, thick + 0.008), (x_end - gap - 0.02, 0.08, 0.016), 1)
    b.box((0.14, 0.0, thick + 0.012), (0.05, 0.22, 0.024), 1)


def padlock(b):
    """Big padlock hung on the treasure room doors: brass body with a keyhole on both faces (towards -Y and +Y)
    and a steel shackle on top. 50 cm wide, about 70 cm tall; pivot in the centre."""
    b.box((0.0, 0.0, 0.0), (0.5, 0.18, 0.4), 0, bevel=0.03)
    # Shackle: two legs going into the body and a half circle of short straight pieces in the XZ plane.
    radius, top, section = 0.15, 0.32, 0.065
    for x in (-radius, radius):
        b.cylinder((x, 0.0, (0.15 + top) / 2), section / 2, top - 0.15, 1, segments=8)
    steps = 9
    points = [(radius * math.cos(math.pi * i / steps), top + radius * math.sin(math.pi * i / steps)) for i in range(steps + 1)]
    for (x0, z0), (x1, z1) in zip(points, points[1:]):
        length = math.hypot(x1 - x0, z1 - z0) + 0.012
        b.box(((x0 + x1) / 2, 0.0, (z0 + z1) / 2), (length, section, section), 1,
              rot=Matrix.Rotation(-math.atan2(z1 - z0, x1 - x0), 4, "Y"))
    # Keyhole on both faces: round top and a slot below.
    for y in (-0.091, 0.091):
        b.cylinder((0.0, y, 0.04), 0.04, 0.012, 2, axis="Y", segments=12)
        b.box((0.0, y, -0.03), (0.035, 0.012, 0.11), 2)


def trapdoor_rim(b):
    """Stone ring around the trapdoor, 7 cm tall, from just outside the doors to 1.15 m; pivot in the centre, on the floor."""
    b.ring(TRAPDOOR_RADIUS + 0.01, 1.15, 0.0, 0.07, 0, segments=40)


# ---------------------------------------------------------------------------
# Weapons (pivot on the grip, barrel towards -Y)
# ---------------------------------------------------------------------------

def shotgun(b):
    """Pump shotgun: dark barrel, tube and receiver; wooden pump, grip and stock."""
    b.cylinder((0.0, -0.33, 0.03), 0.022, 0.54, 0, axis="-Y")
    b.cylinder((0.0, -0.28, -0.012), 0.017, 0.40, 0, axis="-Y")
    b.box((0.0, -0.36, -0.015), (0.05, 0.14, 0.05), 1, bevel=0.008)
    b.box((0.0, -0.02, 0.01), (0.05, 0.16, 0.08), 0, bevel=0.006)
    b.box((0.0, 0.035, -0.06), (0.04, 0.05, 0.11), 1, bevel=0.006)
    b.box((0.0, 0.19, -0.035), (0.045, 0.24, 0.075), 1, bevel=0.008)


def bat(b):
    """Wooden bat with taped handle and nails near the end, held at the handle."""
    b.cylinder((0.0, 0.055, 0.0), 0.028, 0.02, 0, axis="-Y")
    b.cylinder((0.0, -0.33, 0.0), 0.018, 0.75, 0, axis="-Y", radius2=0.045)
    b.cylinder((0.0, -0.715, 0.0), 0.045, 0.02, 0, axis="-Y", radius2=0.035)
    b.cylinder((0.0, 0.0, 0.0), 0.021, 0.10, 2, axis="-Y")
    # Nails sticking out radially: built pointing up at the bat's radius, then turned around the bat (Y axis).
    for y, angle in ((-0.55, 0), (-0.58, 120), (-0.61, 240), (-0.64, 60), (-0.67, 180), (-0.62, 300)):
        before = set(b.bm.verts)
        bmesh.ops.create_cone(b.bm, cap_ends=True, cap_tris=False, segments=6, radius1=0.005, radius2=0.005, depth=0.06)
        verts = b._new_verts(before)
        bmesh.ops.translate(b.bm, vec=Vector((0.0, 0.0, 0.05)), verts=verts)
        b._place(verts, 1, (0.0, y, 0.0), Matrix.Rotation(math.radians(angle), 4, "Y"))


def flamethrower(b):
    """Dark nozzle and grips, red fuel tank under the barrel, orange igniter at the tip."""
    b.cylinder((0.0, -0.25, 0.03), 0.025, 0.40, 0, axis="-Y")
    b.cylinder((0.0, -0.475, 0.03), 0.025, 0.05, 0, axis="-Y", radius2=0.036)
    b.cylinder((0.0, -0.505, 0.03), 0.038, 0.012, 2, axis="-Y")
    b.box((0.0, -0.02, 0.02), (0.06, 0.14, 0.07), 0, bevel=0.008)
    b.box((0.0, 0.02, -0.06), (0.04, 0.05, 0.11), 0, bevel=0.006)
    b.box((0.0, -0.31, -0.03), (0.035, 0.04, 0.09), 0, bevel=0.006)
    b.cylinder((0.0, -0.17, -0.06), 0.06, 0.22, 1, axis="-Y", segments=14)
    b.cylinder((0.0, -0.17, -0.06), 0.062, 0.02, 0, axis="-Y", segments=14)


def toxic_rifle(b):
    """Dark rifle with glowing green canisters on top and as the magazine."""
    b.box((0.0, -0.10, 0.02), (0.05, 0.32, 0.08), 0, bevel=0.006)
    b.cylinder((0.0, -0.43, 0.03), 0.015, 0.34, 0, axis="-Y")
    b.cylinder((0.0, -0.60, 0.03), 0.024, 0.035, 1, axis="-Y")
    b.cylinder((0.0, -0.12, 0.085), 0.03, 0.17, 1, axis="-Y", segments=12)
    for y in (-0.205, -0.035):
        b.cylinder((0.0, y, 0.085), 0.034, 0.015, 0, axis="-Y", segments=12)
    b.cylinder((0.0, -0.17, -0.07), 0.028, 0.11, 1)
    b.box((0.0, 0.02, -0.05), (0.04, 0.05, 0.10), 0, bevel=0.006)
    b.box((0.0, 0.17, 0.0), (0.04, 0.22, 0.07), 0, bevel=0.008)


# name: (builder, centre the pivot?, [(slot name, preview colour)])
METAL = (0.18, 0.18, 0.2, 1)
MODELS = {
    "RunnerBoots": (runner_boots, True, [("Upper", (0.15, 0.55, 1, 1)), ("Sole", (0.95, 0.95, 0.95, 1))]),
    "TacticalVest": (tactical_vest, True, [("Body", (0.25, 0.3, 0.38, 1)), ("Pouches", (0.12, 0.13, 0.1, 1))]),
    "ExtendedMag": (extended_mag, True, [("Body", METAL), ("Band", (1, 0.75, 0.1, 1))]),
    "LightTrigger": (light_trigger, True, [("Blade", (1, 0.8, 0.15, 1)), ("Frame", METAL)]),
    "Scope": (scope, True, [("Tube", METAL), ("Lens", (0.2, 0.9, 0.6, 1))]),
    "HollowPoints": (hollow_points, True, [("Case", (0.9, 0.65, 0.2, 1)), ("Tip", (0.8, 0.35, 0.15, 1)),
                                           ("Hollow", (0.05, 0.05, 0.05, 1))]),
    "ExperimentalVaccine": (experimental_vaccine, True, [("Barrel", (0.85, 0.95, 0.95, 1)),
                                                         ("Serum", (0.3, 1, 0.6, 1)), ("Metal", (0.5, 0.5, 0.55, 1))]),
    "ScrapMagnet": (scrap_magnet, True, [("Body", (0.85, 0.08, 0.06, 1)), ("Poles", (0.8, 0.8, 0.85, 1))]),
    "Adrenaline": (adrenaline, True, [("Heart", (0.9, 0.1, 0.35, 1)), ("Bolt", (1, 0.85, 0.1, 1))]),
    "LuckyPlate": (lucky_plate, True, [("Plate", (0.75, 0.78, 0.8, 1)), ("Clover", (0.2, 0.85, 0.2, 1))]),
    "AmmoBox": (ammo_box, True, [("Crate", (0.3, 0.38, 0.15, 1)), ("Rounds", (0.9, 0.65, 0.2, 1)),
                                 ("Band", (1, 0.8, 0.1, 1))]),
    "Dynamite": (dynamite, True, [("Stick", (0.85, 0.1, 0.06, 1)), ("Band", (0.12, 0.1, 0.08, 1)),
                                  ("Fuse", (0.85, 0.8, 0.65, 1)), ("Spark", (1, 0.7, 0.1, 1))]),
    "TrapdoorHalf": (trapdoor_half, False, [("Wood", (0.36, 0.22, 0.12, 1)), ("Iron", (0.2, 0.2, 0.22, 1)),
                                            ("Seam", (0.12, 0.07, 0.04, 1))]),
    "Padlock": (padlock, True, [("Body", (0.95, 0.65, 0.1, 1)), ("Shackle", (0.7, 0.72, 0.75, 1)),
                                ("Keyhole", (0.03, 0.03, 0.03, 1))]),
    "TrapdoorRim": (trapdoor_rim, False, [("Stone", (0.4, 0.38, 0.35, 1))]),
    "Shotgun": (shotgun, False, [("Metal", METAL), ("Wood", (0.45, 0.25, 0.12, 1))]),
    "Bat": (bat, False, [("Wood", (0.6, 0.4, 0.2, 1)), ("Nails", (0.6, 0.6, 0.62, 1)), ("Tape", (0.1, 0.1, 0.1, 1))]),
    "Flamethrower": (flamethrower, False, [("Metal", METAL), ("Tank", (0.85, 0.2, 0.05, 1)),
                                           ("Igniter", (1, 0.55, 0.1, 1))]),
    "ToxicRifle": (toxic_rifle, False, [("Metal", METAL), ("Canister", (0.4, 1, 0.2, 1))]),
}


def build(name):
    builder_fn, centred, slots = MODELS[name]
    bpy.ops.wm.read_homefile(use_empty=True)
    b = Builder()
    builder_fn(b)
    bm = b.bm
    if centred:
        lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
        hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
        bmesh.ops.translate(bm, vec=-(lo + hi) / 2, verts=list(bm.verts))
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    mesh_name = "SM_" + name
    me = bpy.data.meshes.new(mesh_name)
    bm.to_mesh(me)
    bm.free()
    for poly in me.polygons:
        poly.use_smooth = False
    for slot_name, color in slots:
        mat = bpy.data.materials.new("M_%s_%s" % (name, slot_name))
        mat.use_nodes = True
        next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = color
        me.materials.append(mat)
    ob = bpy.data.objects.new(mesh_name, me)
    bpy.context.scene.collection.objects.link(ob)

    folder = os.path.join(PROJECT_DIR, "SourceArt", name)
    os.makedirs(folder, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, mesh_name + ".blend"))
    bpy.ops.export_scene.fbx(filepath=os.path.join(folder, mesh_name + ".fbx"), object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True, bake_anim=False)
    dims = tuple(round(d, 3) for d in ob.dimensions)
    used = sorted({p.material_index for p in me.polygons})
    return "%s: %d faces, size %s m, slots used %s of %d" % (mesh_name, len(me.polygons), dims, used, len(slots))


def build_all(names=None):
    for name in names or list(MODELS):
        print(build(name))
