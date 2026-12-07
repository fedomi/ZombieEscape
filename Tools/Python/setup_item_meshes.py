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
    SM_<Item>    One model per passive item (Tools/Blender/build_item_models.py), 30-50 cm, pivot in the centre.
                 Assigned to DA_Item_<Item> with the colour of each slot (ITEM_PRESENTATION).
    SM_AmmoBox   Olive crate full of rounds (crate, rounds, yellow band). Used by AAmmoPickup.
    SM_Dynamite  27 cm bundle of three red sticks along X with two bands and a fuse at +X; pivot in the centre.
                 Slots: sticks, bands, fuse, fuse tip. Used by ADynamite (placed with Q) and ADynamitePickup.
    SM_TrapdoorHalf  Half of the round boss room trapdoor (97 cm radius, covers +X); pivot at the middle of its flat
                     edge, on the bottom. Slots: wood, iron, plank seams. Used twice by ALevelExitPortal.
    SM_TrapdoorRim   Stone ring around the trapdoor, 2.3 m wide, 7 cm tall; pivot in the centre, on the floor.
    SM_Padlock   50 x 70 cm padlock (brass body, steel shackle, keyhole on both faces); pivot in the centre. Hangs on
                 locked treasure room doors (ADungeonRoom). Slots: body, shackle, keyhole.
    SM_<Weapon>  Shotgun, bat, flamethrower and toxic rifle: pivot on the grip, barrel towards +Y like the Synty
                 revolver of the pistol. Assigned to DA_Weapon_<Weapon> with its scale and slot colours
                 (WEAPON_PRESENTATION).

Only meshes that do not exist yet are imported (reimporting rewrites the assets for nothing): delete one to
reimport it. The data assets are updated every time.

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
    ("AmmoBox/SM_AmmoBox.fbx", "/Game/Art/AmmoBox", "SM_AmmoBox", LIT_MATERIAL),
    ("Dynamite/SM_Dynamite.fbx", "/Game/Art/Dynamite", "SM_Dynamite", LIT_MATERIAL),
    ("TrapdoorHalf/SM_TrapdoorHalf.fbx", "/Game/Art/Trapdoor", "SM_TrapdoorHalf", LIT_MATERIAL),
    ("TrapdoorRim/SM_TrapdoorRim.fbx", "/Game/Art/Trapdoor", "SM_TrapdoorRim", LIT_MATERIAL),
    ("Padlock/SM_Padlock.fbx", "/Game/Art/Padlock", "SM_Padlock", LIT_MATERIAL),
]

ITEM_MESH_PATH = "/Game/Art/Items"
WEAPON_MESH_PATH = "/Game/Art/Weapons"

# Passive item -> colour of each material slot of its model (same order as in build_item_models.py).
ITEM_PRESENTATION = {
    "RunnerBoots": [(0.1, 0.5, 1.0), (0.95, 0.95, 0.95)],                       # upper, sole
    "TacticalVest": [(0.22, 0.27, 0.36), (0.1, 0.11, 0.08)],                    # body, pouches
    "ExtendedMag": [(0.16, 0.16, 0.18), (1.0, 0.75, 0.1)],                      # body, band and rounds
    "LightTrigger": [(1.0, 0.78, 0.1), (0.14, 0.14, 0.16)],                     # blade, frame
    "Scope": [(0.14, 0.15, 0.17), (0.2, 0.9, 0.6)],                             # tube, lenses
    "HollowPoints": [(0.9, 0.62, 0.18), (0.8, 0.32, 0.12), (0.04, 0.04, 0.04)],  # case, tip, hollow
    "ExperimentalVaccine": [(0.85, 0.95, 0.95), (0.25, 1.0, 0.55), (0.45, 0.45, 0.5)],  # barrel, serum, metal
    "ScrapMagnet": [(0.85, 0.06, 0.05), (0.8, 0.8, 0.85)],                      # body, poles
    "Adrenaline": [(0.9, 0.08, 0.35), (1.0, 0.85, 0.1)],                        # heart, bolt
    "LuckyPlate": [(0.72, 0.75, 0.78), (0.15, 0.85, 0.15)],                     # plate, clover
}

# Weapon -> (uniform scale in the hand; the floor pickup shows it 1.5x, colour of each slot).
WEAPON_PRESENTATION = {
    "Shotgun": (0.8, [(0.16, 0.16, 0.18), (0.45, 0.24, 0.1)]),                  # metal, wood
    "Bat": (1.0, [(0.6, 0.38, 0.18), (0.6, 0.6, 0.62), (0.08, 0.08, 0.08)]),    # wood, nails, tape
    "Flamethrower": (1.0, [(0.16, 0.16, 0.18), (0.85, 0.18, 0.04), (1.0, 0.55, 0.1)]),  # metal, tank, igniter
    "ToxicRifle": (0.8, [(0.16, 0.16, 0.18), (0.35, 1.0, 0.15)]),               # metal, canisters
}

eal = unreal.EditorAssetLibrary


def import_mesh(fbx_relative, dest_path, name, material_path):
    if eal.does_asset_exist("%s/%s" % (dest_path, name)):
        return eal.load_asset("%s/%s" % (dest_path, name))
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
    return mesh


def colors(values):
    return [unreal.LinearColor(r, g, b, 1.0) for r, g, b in values]


def setup_items():
    for key, slot_colors in ITEM_PRESENTATION.items():
        mesh = import_mesh("%s/SM_%s.fbx" % (key, key), ITEM_MESH_PATH, "SM_" + key, LIT_MATERIAL)
        asset = eal.load_asset("/Game/Items/Data/DA_Item_" + key)
        if asset is None:
            unreal.log_error("[LD Items] DA_Item_%s missing" % key)
            continue
        asset.set_editor_property("mesh", mesh)
        asset.set_editor_property("mesh_slot_colors", colors(slot_colors))
        eal.save_loaded_asset(asset)


def setup_weapons():
    for name, (scale, slot_colors) in WEAPON_PRESENTATION.items():
        mesh = import_mesh("%s/SM_%s.fbx" % (name, name), WEAPON_MESH_PATH, "SM_" + name, LIT_MATERIAL)
        asset = eal.load_asset("/Game/Weapons/Data/DA_Weapon_" + name)
        if asset is None:
            unreal.log_error("[LD Items] DA_Weapon_%s missing" % name)
            continue
        asset.set_editor_property("mesh", mesh)
        asset.set_editor_property("mesh_scale", unreal.Vector(scale, scale, scale))
        asset.set_editor_property("mesh_slot_colors", colors(slot_colors))
        eal.save_loaded_asset(asset)


def main():
    for entry in MESHES:
        import_mesh(*entry)
    setup_items()
    setup_weapons()


if __name__ == "__main__":
    main()
