"""
Last Descent - Kenney environment kits (CC0) for the dungeon rooms.

Imports (idempotent, existing assets are re-imported):
  * Static meshes from Content/Kenney/<pack>/Models/FBX format -> /Game/Art/Kenney/<Theme>/SM_<name>
    (only the models listed below; one shared material per pack built from its colormap texture).
  * Simple box collision on the props that block movement.
  * One URoomThemeData per theme in /Game/Levels/Themes (walls, doors and props):
      DA_Theme_Forest (level 1), DA_Theme_Graveyard (level 2), DA_Theme_Dungeon (levels 3-5).

Requires the C++ module compiled. Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_kenney_assets.py"
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KENNEY_DIR = os.path.join(PROJECT_DIR, "Content", "Kenney")
ART_PATH = "/Game/Art/Kenney"
THEME_PATH = "/Game/Levels/Themes"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[LD Kenney] " + msg)


def warn(msg):
    unreal.log_warning("[LD Kenney] " + msg)


# The FBX files import at real size (1 Kenney unit = 1 m = 100 cm): a prop's scale range multiplies it.

PACKS = {
    "Dungeon": "kenney_modular-dungeon-kit_1.0",
    "Forest": "kenney_mini-forest_1.0",
    "Graveyard": "kenney_graveyard-kit_5.0",
}

# Architecture (no collision: the room keeps its invisible collision boxes).
DUNGEON_PIECES = ["template-wall", "template-wall-detail-a", "gate", "gate-metal-bars"]

# Props per theme: name, weight, (min scale, max scale), blocks movement.
PROPS = {
    "Forest": [
        ("tree", 3.0, (1.3, 1.7), True),
        ("tree-high", 2.0, (1.3, 1.6), True),
        ("rocks-high", 1.0, (0.9, 1.2), True),
        ("rocks-low", 1.5, (1.0, 1.4), True),
        ("stones", 1.5, (0.9, 1.3), True),
        ("tent", 0.5, (1.5, 1.8), True),
        ("target", 0.5, (1.2, 1.4), True),
        ("fence", 1.0, (1.4, 1.6), True),
        ("patch-grass", 3.0, (1.2, 2.0), False),
        ("patch-dirt", 1.5, (1.2, 2.0), False),
        ("plant", 2.5, (1.5, 2.5), False),
    ],
    "Graveyard": [
        ("pine", 2.0, (1.4, 1.8), True),
        ("pine-crooked", 1.5, (1.4, 1.8), True),
        ("gravestone-cross", 2.0, (1.2, 1.5), True),
        ("gravestone-round", 2.0, (1.2, 1.5), True),
        ("gravestone-broken", 1.5, (1.2, 1.5), True),
        ("crypt", 0.7, (2.0, 2.4), True),
        ("coffin", 0.8, (1.4, 1.6), True),
        ("iron-fence", 1.0, (1.5, 1.7), True),
        ("stone-wall", 1.0, (1.5, 1.7), True),
        ("lightpost-single", 0.6, (1.6, 1.8), True),
        ("grave", 1.5, (1.3, 1.5), False),
        ("pumpkin", 1.0, (1.3, 1.8), False),
        ("pumpkin-carved", 0.8, (1.3, 1.8), False),
        ("debris", 1.5, (1.2, 1.6), False),
        ("candle-multiple", 0.8, (1.5, 2.0), False),
    ],
    "Dungeon": [
        ("template-detail", 2.0, (0.7, 0.8), True),
        ("template-wall-corner", 1.5, (0.7, 0.8), True),
        ("template-wall-half", 1.0, (0.6, 0.7), True),
    ],
}

# Dungeon-kit walls and doors are fitted by the room to its wall segments; props use Kenney's own size.
THEMES = [
    # asset name, prop set
    ("DA_Theme_Forest", "Forest"),
    ("DA_Theme_Graveyard", "Graveyard"),
    ("DA_Theme_Dungeon", "Dungeon"),
]


def fbx_path(theme, name):
    return os.path.join(KENNEY_DIR, PACKS[theme], "Models", "FBX format", name + ".fbx")


def mesh_path(theme, name):
    return "%s/%s/SM_%s" % (ART_PATH, theme, name.replace("-", "_"))


def import_texture(theme):
    source = os.path.join(KENNEY_DIR, PACKS[theme], "Models", "FBX format", "Textures", "colormap.png")
    dest = "%s/%s" % (ART_PATH, theme)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", "T_Kenney_%s_Colormap" % theme)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("factory", unreal.TextureFactory())  # Legacy importer: synchronous (Interchange is async).
    asset_tools.import_asset_tasks([task])
    texture = eal.load_asset("%s/T_Kenney_%s_Colormap" % (dest, theme))
    if texture is None:
        warn("Texture import failed: " + source)
        return None
    # Palette texture: no filtering, mips or compression, or neighbouring colours bleed.
    texture.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    eal.save_loaded_asset(texture)
    return texture


def make_material(theme, texture):
    path = "%s/%s/M_Kenney_%s" % (ART_PATH, theme, theme)
    if eal.does_asset_exist(path):
        material = eal.load_asset(path)
    else:
        material = asset_tools.create_asset("M_Kenney_%s" % theme, "%s/%s" % (ART_PATH, theme), unreal.Material,
                                            unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    sample = mel.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 0)
    sample.set_editor_property("texture", texture)
    sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    mel.connect_material_property(sample, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 200)
    roughness.set_editor_property("r", 0.9)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    return material


def import_mesh(theme, name, material, collision):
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
    task.set_editor_property("filename", fbx_path(theme, name))
    task.set_editor_property("destination_path", "%s/%s" % (ART_PATH, theme))
    task.set_editor_property("destination_name", "SM_" + name.replace("-", "_"))
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    asset_tools.import_asset_tasks([task])

    mesh = eal.load_asset(mesh_path(theme, name))
    if not isinstance(mesh, unreal.StaticMesh):
        warn("Import failed: " + fbx_path(theme, name))
        return None
    for index in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(index, material)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    if collision:
        unreal.EditorStaticMeshLibrary.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
    eal.save_loaded_asset(mesh)
    return mesh


def describe(mesh):
    box = mesh.get_bounding_box()
    return "min (%.0f, %.0f, %.0f) max (%.0f, %.0f, %.0f)" % (box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z)


def import_all():
    meshes = {}
    for theme in PACKS:
        texture = import_texture(theme)
        material = make_material(theme, texture) if texture else None
        names = [(n, blocks) for n, _, _, blocks in PROPS[theme]]
        if theme == "Dungeon":
            names += [(n, False) for n in DUNGEON_PIECES]
        for name, blocks in names:
            mesh = import_mesh(theme, name, material, blocks)
            if mesh is not None:
                meshes[(theme, name)] = mesh
                log("%s/%s %s" % (theme, name, describe(mesh)))
    log("Imported %d meshes" % len(meshes))
    return meshes


def make_theme(asset_name, prop_set, meshes):
    path = THEME_PATH + "/" + asset_name
    if eal.does_asset_exist(path):
        theme = eal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.RoomThemeData)
        theme = asset_tools.create_asset(asset_name, THEME_PATH, unreal.RoomThemeData, factory)

    theme.set_editor_property("wall_meshes", [meshes[("Dungeon", "template-wall")], meshes[("Dungeon", "template-wall-detail-a")]])
    theme.set_editor_property("door_frame_mesh", meshes[("Dungeon", "gate")])
    theme.set_editor_property("door_closed_mesh", meshes[("Dungeon", "gate-metal-bars")])

    props = []
    for name, weight, scale, blocks in PROPS[prop_set]:
        mesh = meshes.get((prop_set, name))
        if mesh is None:
            continue
        entry = unreal.RoomPropEntry()
        entry.set_editor_property("mesh", mesh)
        entry.set_editor_property("weight", weight)
        entry.set_editor_property("scale_range", unreal.Vector2D(scale[0], scale[1]))
        entry.set_editor_property("blocks_movement", blocks)
        props.append(entry)
    theme.set_editor_property("props", props)
    eal.save_loaded_asset(theme)
    log("%s: %d props" % (asset_name, len(props)))


def main():
    meshes = import_all()
    if not hasattr(unreal, "RoomThemeData"):
        warn("RoomThemeData not found: compile the C++ module, then run again to create the themes")
        return
    for asset_name, prop_set in THEMES:
        make_theme(asset_name, prop_set, meshes)
    log("Done")


main()
