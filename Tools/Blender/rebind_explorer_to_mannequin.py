"""
Last Descent - rebind the POLYGON Explorer characters onto the UE4 mannequin rig.

Why: the Explorer FBX (SourceArt/Synty/POLYGON_Explorer_Kit_SourceFiles_v3) uses Synty's own rig. Bone names and
positions match the UE4 mannequin, but the bone axes don't (pelvis/spine turned 180 deg, arms ~70, legs ~90-170),
so mannequin animations played on it twist the body. The City Zombies come already rigged to the mannequin.

What: in a new scene of the open Blender, import a mannequin-rigged zombie exported from Unreal
(SourceArt/Player/Ref_UE4Mannequin_Zombie.fbx) and the Explorer, rename the Explorer's vertex groups to the
mannequin bone names (fingers mapped onto the mannequin's index/middle chains), skin the Explorer mesh to the
zombie's armature and export it alone with that armature to SourceArt/Player/SK_Explorer_<Gender>_01_UE4.fbx.
Tools/Python/setup_player_explorer.py imports those files onto UE4_Mannequin_Skeleton.

Run in Blender (MCP for Blender or the Text editor):
    exec(open(r"<project>/Tools/Blender/rebind_explorer_to_mannequin.py").read()); run_all(r"<project>")
"""

import os
import re

import bpy

# Explorer finger chains -> mannequin chains (the mannequin has 3 bones per finger, the Explorer 4).
FINGER_MAP = {
    "indexfinger_01": "index_01", "indexfinger_02": "index_02", "indexfinger_03": "index_03", "indexfinger_04": "index_03",
    "finger_01": "middle_01", "finger_02": "middle_02", "finger_03": "middle_03", "finger_04": "middle_03",
}


def import_fbx(path, ignore_leaf_bones):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path, use_anim=False, ignore_leaf_bones=ignore_leaf_bones,
                             automatic_bone_orientation=False)
    return [o for o in bpy.data.objects if o not in before]


def target_bone_name(group_name, mannequin_bones):
    key = group_name.lower()
    match = re.match(r"(.+?)_(l|r)$", key)
    if match and match.group(1) in FINGER_MAP:
        key = "%s_%s" % (FINGER_MAP[match.group(1)], match.group(2))
    return mannequin_bones.get(key)


def merge_groups(mesh_obj, source, target):
    """Adds the weights of vertex group source into target and removes source."""
    src = mesh_obj.vertex_groups[source]
    dst = mesh_obj.vertex_groups.get(target) or mesh_obj.vertex_groups.new(name=target)
    for vertex in mesh_obj.data.vertices:
        for g in vertex.groups:
            if g.group == src.index and g.weight > 0.0:
                dst.add([vertex.index], g.weight, "ADD")
    mesh_obj.vertex_groups.remove(src)


def rebind(project, gender):
    fbx_in = os.path.join(project, "SourceArt", "Synty", "POLYGON_Explorer_Kit_SourceFiles_v3", "FBX", "Characters",
                          "SK_Chr_Explorer_%s_01.fbx" % gender)
    ref = os.path.join(project, "SourceArt", "Player", "Ref_UE4Mannequin_Zombie.fbx")
    fbx_out = os.path.join(project, "SourceArt", "Player", "SK_Explorer_%s_01_UE4.fbx" % gender)

    scene = bpy.data.scenes.new("Rebind_" + gender)
    bpy.context.window.scene = scene

    # Keep the mannequin's leaf bones (thumb_03, index_03, middle_03, ball): they are real, skinned bones.
    ref_objects = import_fbx(ref, False)
    mannequin = next(o for o in ref_objects if o.type == "ARMATURE")
    for o in ref_objects:
        if o.type == "MESH":
            bpy.data.objects.remove(o, do_unlink=True)

    # The Explorer's leaf bones are Synty's "_end" markers: drop them.
    explorer_objects = import_fbx(fbx_in, True)
    explorer_rig = next(o for o in explorer_objects if o.type == "ARMATURE")
    meshes = [o for o in explorer_objects if o.type == "MESH"]

    # Both rigs should line up: report the pelvis of each (world space) as a check.
    def pelvis(rig):
        bone = next(b for b in rig.data.bones if b.name.lower() == "pelvis")
        return rig.matrix_world @ bone.head_local
    print("%s pelvis: mannequin %s explorer %s" % (gender, tuple(round(v, 3) for v in pelvis(mannequin)),
                                                    tuple(round(v, 3) for v in pelvis(explorer_rig))))

    mannequin_bones = {b.name.lower(): b.name for b in mannequin.data.bones}
    for mesh_obj in meshes:
        unmapped = []
        for group in list(mesh_obj.vertex_groups):
            target = target_bone_name(group.name, mannequin_bones)
            if target is None:
                unmapped.append(group.name)
                continue
            if group.name == target:
                continue
            if target in mesh_obj.vertex_groups:
                merge_groups(mesh_obj, group.name, target)
            else:
                group.name = target
        world = mesh_obj.matrix_world.copy()
        mesh_obj.parent = mannequin
        mesh_obj.matrix_world = world
        for modifier in mesh_obj.modifiers:
            if modifier.type == "ARMATURE":
                modifier.object = mannequin
        if not any(m.type == "ARMATURE" for m in mesh_obj.modifiers):
            mesh_obj.modifiers.new("Armature", "ARMATURE").object = mannequin
        print("%s: %d vertex groups, unmapped %s" % (mesh_obj.name, len(mesh_obj.vertex_groups), unmapped))

    bpy.data.objects.remove(explorer_rig, do_unlink=True)
    # Blender read the mannequin's "root" bone as the armature object itself (child of an empty named after the
    # Unreal asset). Drop the empty, keeping the transform, and name the object "root": the exporter writes it
    # as the root bone again, so Unreal finds a single root matching UE4_Mannequin_Skeleton.
    world = mannequin.matrix_world.copy()
    holder = mannequin.parent
    mannequin.parent = None
    mannequin.matrix_world = world
    if holder is not None:
        bpy.data.objects.remove(holder, do_unlink=True)
    mannequin.name = "root"

    bpy.ops.object.select_all(action="DESELECT")
    mannequin.select_set(True)
    for mesh_obj in meshes:
        mesh_obj.select_set(True)
    bpy.context.view_layer.objects.active = mannequin
    bpy.ops.export_scene.fbx(filepath=fbx_out, use_selection=True, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False)
    print("Wrote " + fbx_out)
    return scene


def remove_rebind_scenes():
    for scene in [s for s in bpy.data.scenes if s.name.startswith("Rebind_")]:
        for obj in list(scene.objects):
            bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.scenes.remove(scene)


def run_all(project):
    original = bpy.context.window.scene
    if original.name.startswith("Rebind_"):
        original = next(s for s in bpy.data.scenes if not s.name.startswith("Rebind_"))
        bpy.context.window.scene = original
    remove_rebind_scenes()
    for gender in ("Male", "Female"):
        # One scene at a time: object names are global, the next armature must be able to take "root" too.
        rebind(project, gender)
        bpy.context.window.scene = original
        remove_rebind_scenes()
