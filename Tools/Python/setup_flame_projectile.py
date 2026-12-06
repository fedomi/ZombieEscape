"""
Last Descent - flamethrower flames.

Imports SourceArt/Flame/SM_Flame.fbx (low-poly flame made in Blender: head 50 cm in radius pointing +X, tail towards
-X; slot 0 = orange shell, slot 1 = yellow core) to /Game/Art/Flame/SM_Flame, with M_CoinGlow (unlit) on both slots
and no collision. Then makes DA_Weapon_Flamethrower fire AFlameProjectile, which uses that mesh, tints it and makes
it grow and flicker. Run setup_coin_material.py first and build the C++ (AFlameProjectile) before running this.

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_flame_projectile.py"
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
FBX_PATH = os.path.join(PROJECT_DIR, "SourceArt", "Flame", "SM_Flame.fbx")
DEST_PATH = "/Game/Art/Flame"
MESH_NAME = "SM_Flame"
MATERIAL_PATH = "/Game/Art/Materials/M_CoinGlow"
WEAPON_PATH = "/Game/Weapons/Data/DA_Weapon_Flamethrower"

eal = unreal.EditorAssetLibrary


def import_mesh():
    if not os.path.isfile(FBX_PATH):
        raise RuntimeError("Missing %s" % FBX_PATH)

    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_animations", False)
    data = options.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", FBX_PATH)
    task.set_editor_property("destination_path", DEST_PATH)
    task.set_editor_property("destination_name", MESH_NAME)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    mesh = eal.load_asset("%s/%s" % (DEST_PATH, MESH_NAME))
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError("Import failed: %s" % FBX_PATH)
    material = eal.load_asset(MATERIAL_PATH)
    if material is None:
        unreal.log_warning("[LD Flame] %s missing: run setup_coin_material.py" % MATERIAL_PATH)
    else:
        for index in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(index, material)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    eal.save_loaded_asset(mesh)

    box = mesh.get_bounding_box()
    unreal.log_warning("[LD Flame] %s imported: min (%.1f, %.1f, %.1f) max (%.1f, %.1f, %.1f)" % (
        MESH_NAME, box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z))


def set_weapon_projectile():
    weapon = eal.load_asset(WEAPON_PATH)
    if weapon is None:
        raise RuntimeError("Missing %s (run setup_gameplay_assets.py)" % WEAPON_PATH)
    weapon.set_editor_property("projectile_class", unreal.FlameProjectile)
    eal.save_loaded_asset(weapon)
    unreal.log_warning("[LD Flame] %s fires FlameProjectile" % WEAPON_PATH)


def main():
    import_mesh()
    set_weapon_projectile()


if __name__ == "__main__":
    main()
