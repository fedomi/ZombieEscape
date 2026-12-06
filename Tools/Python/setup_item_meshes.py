"""
Last Descent - item meshes made in Blender.

Imports each model of MESHES from SourceArt/ (FBX exported from the .blend next to it) as a static mesh, puts its
material on every slot and removes the collision (pickups overlap through their own sphere). The C++ pickups load
the meshes by path and tint each slot through the material's "Color" parameter.

    SM_Medkit  40 x 30 x 20 cm white box with a raised red cross on top and on the long sides; pivot in the centre.
               Slot 0 = box, slot 1 = cross. Used by AHealthPickup.
    SM_Key     40 cm key lying flat (bow towards -X, teeth at +X), 4 cm thick. Used by AKeyPickup, unlit.
    SM_Pedestal  55 cm stone pedestal (octagonal plinth, column and top slab, 60 cm wide); pivot on the floor.
                 Under shop articles and treasure items (APickupBase::SetOnPedestal).

Run setup_toon_style.py and setup_coin_material.py first (they create M_RoomFloor, the lit "Color" material,
and M_CoinGlow, the unlit one). Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_item_meshes.py"
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LIT_MATERIAL = "/Game/Art/Materials/M_RoomFloor"
UNLIT_MATERIAL = "/Game/Art/Materials/M_CoinGlow"

# (FBX path relative to SourceArt, destination folder, asset name, material on every slot)
MESHES = [
    ("Medkit/SM_Medkit.fbx", "/Game/Art/Medkit", "SM_Medkit", LIT_MATERIAL),
    ("Key/SM_Key.fbx", "/Game/Art/Key", "SM_Key", UNLIT_MATERIAL),
    ("Pedestal/SM_Pedestal.fbx", "/Game/Art/Pedestal", "SM_Pedestal", LIT_MATERIAL),
]

eal = unreal.EditorAssetLibrary


def import_mesh(fbx_relative, dest_path, name, material_path):
    fbx_path = os.path.join(PROJECT_DIR, "SourceArt", *fbx_relative.split("/"))
    if not os.path.isfile(fbx_path):
        raise RuntimeError("Missing %s" % fbx_path)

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
    task.set_editor_property("filename", fbx_path)
    task.set_editor_property("destination_path", dest_path)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    mesh = eal.load_asset("%s/%s" % (dest_path, name))
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError("Import failed: %s" % fbx_path)
    material = eal.load_asset(material_path)
    if material is None:
        unreal.log_warning("[LD Items] %s missing" % material_path)
    else:
        for index in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(index, material)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    eal.save_loaded_asset(mesh)

    box = mesh.get_bounding_box()
    unreal.log_warning("[LD Items] %s imported: min (%.1f, %.1f, %.1f) max (%.1f, %.1f, %.1f)" % (
        name, box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z))


def main():
    for entry in MESHES:
        import_mesh(*entry)


if __name__ == "__main__":
    main()
