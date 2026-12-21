"""
Last Descent - look of the open-air levels (1: forest, 2: cemetery), made to match the Synty POLYGON assets (ASSETS.md).

  * /Game/Art/Materials/M_LD_Atlas
        Master material for Synty-style atlas meshes: "BaseColor" atlas, optional "Emissive"/"Normal" maps (same
        parameter names as M_Synty_Generic), STYLE.md clay roughness/specular and two grading knobs shared by every
        atlas mesh, "Saturation" and "Brightness". Every MI_* of /Game/Art/Synty/Generic/Materials is re-parented to
        it, so the Synty Generic meshes and our own Blender models get exactly the same shading.
  * /Game/Art/Synty/Generic/Textures/T_Generic_Grass + /Game/Art/Materials/M_LD_Ground
        Synty's grass texture (POLYGON Generic Generic_Grass.png, kept with the rest of the Synty content) tiled in
        world space and tinted through "Color":
        the floor of the open-air rooms and the ground around them (URoomThemeData::GroundMaterial).
  * /Game/Art/Boundary/SM_<Name>
        One static mesh per FBX of SourceArt/Boundary (Tools/Blender/build_boundary_models.py). The models are UV-mapped
        onto the Synty Generic atlas, so they use MI_Generic_01_A. Simple box collision. Re-imported on every run.
  * DA_Theme_Forest and DA_Theme_Graveyard (Content/Levels/Themes)
        Natural boundary on: tall pieces for the edges away from the camera, low ones for the near edges, the barrier
        that fills a doorway while the room fights; the props inside the rooms (Synty Generic nature plus our
        cemetery models, instead of the Kenney kits); the ground material and colours.

Run after setup_project_assets.py (Synty Generic import), setup_kenney_assets.py (themes) and after compiling the C++
module. Headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_boundary_props.py"
or in the open editor: python Tools/Python/ue_remote.py --file Tools/Python/setup_boundary_props.py
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Boundary")
GRASS_SOURCE = os.path.join(PROJECT_DIR, "SourceArt", "Synty", "POLYGON_Generic_SourceFiles_v3", "Textures",
                            "Generic_Grass.png")
MESH_PATH = "/Game/Art/Boundary"
MATERIAL_PATH = "/Game/Art/Materials"
THEME_PATH = "/Game/Levels/Themes"
SYNTY_MATERIALS = "/Game/Art/Synty/Generic/Materials"
SYNTY_ENV = "/Game/Art/Synty/Generic/Meshes/Environment"
SYNTY_TEXTURES = "/Game/Art/Synty/Generic/Textures"
ATLAS_MASTER = "M_LD_Atlas"
ATLAS_INSTANCE = SYNTY_MATERIALS + "/MI_Generic_01_A"
GROUND_MATERIAL = "M_LD_Ground"
GRASS_TEXTURE = "T_Generic_Grass"
# Assets of earlier versions of this script, removed when found.
OLD_ASSETS = ["/Game/Art/Materials/M_Diorama_VertexColor", "/Game/Art/Textures/T_LD_Grass"]

# --- Material defaults (STYLE.md section 4 + ASSETS.md) ---
CLAY_ROUGHNESS = 0.86
CLAY_SPECULAR = 0.4
# Synty's palette is muted: a little more saturation and light brings it towards STYLE.md's sunlit diorama, the same
# for every atlas mesh, so Synty and our models stay identical.
ATLAS_SATURATION = 1.25
ATLAS_BRIGHTNESS = 1.1
GROUND_TILE_WORLD_SIZE = 900.0  # cm covered by one repeat of the grass texture.
GROUND_BRIGHTNESS = 1.0
GROUND_SATURATION = 0.85  # The grass covers the screen: kept calmer than the props on it.

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[LD OpenAir] " + msg)


def warn(msg):
    unreal.log_warning("[LD OpenAir] " + msg)


# Edge pieces: (mesh name, weight, (min scale, max scale), aligned to the edge, gap after it along the edge in cm)
# Room props: (mesh, weight, (min scale, max scale), blocks movement); a mesh name without a path is one of ours.
THEMES = {
    "DA_Theme_Forest": {
        "tall": [
            ("Pine_A", 2.0, (0.9, 1.15), False, 0),
            ("Pine_B", 2.0, (0.9, 1.2), False, 0),
            ("Pine_C", 1.2, (0.9, 1.2), False, 0),
            ("RoundTree_A", 2.0, (0.9, 1.15), False, 0),
            ("RoundTree_B", 1.5, (0.9, 1.2), False, 0),
            ("Bush_A", 0.8, (1.0, 1.3), False, 0),
        ],
        "low": [
            ("FallenLog", 2.0, (0.9, 1.1), True, 30),
            ("Stump", 1.0, (0.9, 1.2), False, 0),
            ("Bush_A", 1.2, (0.8, 1.0), False, 0),
            ("Bush_B", 2.0, (0.9, 1.2), False, 0),
            ("Rock_A", 1.5, (0.8, 1.1), False, 0),
            ("Rock_B", 1.5, (0.9, 1.2), False, 0),
        ],
        "barrier": "LogBarrier",
        "props": [
            (SYNTY_ENV + "/SM_Gen_Env_Tree_01", 1.0, (0.4, 0.48), True),
            (SYNTY_ENV + "/SM_Gen_Env_Tree_03", 1.0, (0.45, 0.55), True),
            (SYNTY_ENV + "/SM_Gen_Env_Tree_Pine_02", 1.0, (0.45, 0.55), True),
            (SYNTY_ENV + "/SM_Gen_Env_Rock_03", 1.2, (0.4, 0.55), True),
            (SYNTY_ENV + "/SM_Gen_Env_Rock_01", 0.8, (0.3, 0.4), True),
            (SYNTY_ENV + "/SM_Gen_Env_Bush_02", 1.2, (0.4, 0.5), True),
            (SYNTY_ENV + "/SM_Gen_Env_Bush_04", 1.0, (0.35, 0.45), True),
            (SYNTY_ENV + "/SM_Gen_Env_Stump_03", 1.0, (0.8, 1.0), True),
            ("FallenLog", 0.8, (0.8, 0.95), True),
            (SYNTY_ENV + "/SM_Gen_Env_Fern_01", 2.0, (0.8, 1.1), False),
            (SYNTY_ENV + "/SM_Gen_Env_Fern_02", 1.5, (0.7, 0.9), False),
            (SYNTY_ENV + "/SM_Gen_Env_Mushroom_01", 1.0, (0.9, 1.3), False),
            (SYNTY_ENV + "/SM_Gen_Env_Mushroom_03", 0.8, (0.9, 1.2), False),
            (SYNTY_ENV + "/SM_Gen_Env_Flowers_01", 1.5, (0.9, 1.2), False),
            (SYNTY_ENV + "/SM_Gen_Env_Grass_Tall_01", 2.0, (1.0, 1.4), False),
            (SYNTY_ENV + "/SM_Gen_Env_Twig_02", 1.0, (1.0, 1.3), False),
        ],
        # Synty grass tinted a touch towards STYLE.md's midtone turf; the outside is darker, the lit clearing reads.
        "floor": (0.82, 0.9, 0.86),
        "ground": (0.5, 0.56, 0.54),
    },
    "DA_Theme_Graveyard": {
        "tall": [
            ("Pine_Dark", 2.0, (0.9, 1.15), False, 0),
            ("DeadTree", 1.6, (1.0, 1.3), False, 0),
            ("NicheWall", 1.0, (1.0, 1.0), True, 0),
            ("IronFence", 2.5, (1.0, 1.0), True, 0),
            ("Hedge", 1.2, (1.0, 1.0), True, 0),
        ],
        "low": [
            ("TombRound", 2.0, (1.0, 1.15), True, 60),
            ("TombCross", 1.5, (1.0, 1.1), True, 60),
            ("TombSlab", 1.5, (1.0, 1.0), True, 50),
            ("HedgeLow", 1.5, (1.0, 1.0), True, 0),
            ("StoneWallBroken", 1.5, (1.0, 1.0), True, 0),
        ],
        "barrier": "IronGate",
        "props": [
            ("Crypt", 0.6, (0.9, 1.0), True),
            ("TombRound", 2.0, (1.0, 1.2), True),
            ("TombCross", 2.0, (1.0, 1.15), True),
            ("TombSlab", 1.2, (1.0, 1.05), True),
            ("Coffin", 0.8, (0.95, 1.05), True),
            ("StoneWallBroken", 0.6, (0.8, 0.9), True),
            ("DeadTree", 1.0, (0.7, 0.85), True),
            (SYNTY_ENV + "/SM_Gen_Env_Rock_03", 0.8, (0.35, 0.45), True),
            ("GraveMound", 1.5, (1.0, 1.1), False),
            ("Candles", 1.2, (1.2, 1.5), False),
            ("Pumpkin", 1.0, (1.0, 1.4), False),
            (SYNTY_ENV + "/SM_Gen_Env_Mushroom_02", 0.8, (0.9, 1.2), False),
            (SYNTY_ENV + "/SM_Gen_Env_Grass_Tall_02", 1.5, (1.0, 1.3), False),
            (SYNTY_ENV + "/SM_Gen_Env_Twig_03", 1.0, (1.0, 1.3), False),
        ],
        # Dusky moss: the tint pulls the yellow-green Synty grass towards grey-blue; darker outside.
        "floor": (0.72, 0.62, 1.3),
        "ground": (0.43, 0.37, 0.78),
    },
}


def scalar(material, name, value, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def texture_param(material, name, path, x, y, sampler=None):
    node = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("texture", unreal.load_asset(path))
    if sampler is not None:
        node.set_editor_property("sampler_type", sampler)
    return node


def clay(material):
    roughness = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 300)
    roughness.set_editor_property("r", CLAY_ROUGHNESS)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    specular = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 400)
    specular.set_editor_property("r", CLAY_SPECULAR)
    mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)


def fresh_material(name):
    """Rebuilt from scratch: clearing the expressions of an existing material asserts in the commandlet."""
    path = "%s/%s" % (MATERIAL_PATH, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return asset_tools.create_asset(name, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())


def graded(material, color, color_out, x, saturation_value, brightness_value):
    """color -> Desaturation (Saturation > 1 pushes colours away from grey) -> x Brightness."""
    saturation = scalar(material, "Saturation", saturation_value, x - 300, 120)
    one_minus = mel.create_material_expression(material, unreal.MaterialExpressionOneMinus, x - 150, 120)
    mel.connect_material_expressions(saturation, "", one_minus, "")
    desat = mel.create_material_expression(material, unreal.MaterialExpressionDesaturation, x, 0)
    mel.connect_material_expressions(color, color_out, desat, "")
    mel.connect_material_expressions(one_minus, "", desat, "Fraction")
    brightness = scalar(material, "Brightness", brightness_value, x, 160)
    multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, x + 200, 0)
    mel.connect_material_expressions(desat, "", multiply, "A")
    mel.connect_material_expressions(brightness, "", multiply, "B")
    return multiply


def make_atlas_master():
    material = fresh_material(ATLAS_MASTER)
    base = texture_param(material, "BaseColor", "/Engine/EngineResources/DefaultTexture.DefaultTexture", -1100, 0)
    final = graded(material, base, "RGB", -700, ATLAS_SATURATION, ATLAS_BRIGHTNESS)
    mel.connect_material_property(final, "", unreal.MaterialProperty.MP_BASE_COLOR)

    emissive = texture_param(material, "Emissive", "/Engine/EngineResources/Black.Black", -700, 450)
    strength = scalar(material, "EmissiveStrength", 1.0, -700, 650)
    glow = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -400, 500)
    mel.connect_material_expressions(emissive, "RGB", glow, "A")
    mel.connect_material_expressions(strength, "", glow, "B")
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    normal = texture_param(material, "Normal", "/Engine/EngineMaterials/FlatNormal.FlatNormal", -700, 750,
                           unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    clay(material)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("Built %s/%s" % (MATERIAL_PATH, ATLAS_MASTER))
    return material


def reparent_synty_instances(master):
    """Every Synty Generic instance onto M_LD_Atlas. An instance with no colour texture gets the one of its slot
    (MI_<Slot> -> T_<Slot>, as setup_project_assets.py names them); it is set through the parameter list, because
    set_material_instance_texture_parameter_value fails on these instances in the commandlet."""
    count = 0
    for path in eal.list_assets(SYNTY_MATERIALS, recursive=False):
        asset = eal.load_asset(path)
        if not isinstance(asset, unreal.MaterialInstanceConstant):
            continue
        parent = asset.get_editor_property("parent")
        if parent is not None and parent.get_name() not in ("M_Synty_Generic", ATLAS_MASTER):
            continue
        mel.set_material_instance_parent(asset, master)
        values = list(asset.get_editor_property("texture_parameter_values"))
        if not any(str(v.parameter_info.name) == "BaseColor" and v.parameter_value is not None for v in values):
            texture_path = "%s/T_%s" % (SYNTY_TEXTURES, asset.get_name()[3:])
            texture = eal.load_asset(texture_path) if eal.does_asset_exist(texture_path) else None
            if isinstance(texture, unreal.Texture):
                info = unreal.MaterialParameterInfo()
                info.set_editor_property("name", "BaseColor")
                value = unreal.TextureParameterValue()
                value.set_editor_property("parameter_info", info)
                value.set_editor_property("parameter_value", texture)
                values = [v for v in values if str(v.parameter_info.name) != "BaseColor"] + [value]
                asset.set_editor_property("texture_parameter_values", values)
        eal.save_asset(asset.get_path_name(), only_if_is_dirty=False)
        count += 1
    log("Synty Generic instances on %s: %d" % (ATLAS_MASTER, count))


def import_grass():
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", GRASS_SOURCE)
    task.set_editor_property("destination_path", SYNTY_TEXTURES)
    task.set_editor_property("destination_name", GRASS_TEXTURE)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("factory", unreal.TextureFactory())  # Legacy importer: synchronous.
    asset_tools.import_asset_tasks([task])
    texture = eal.load_asset("%s/%s" % (SYNTY_TEXTURES, GRASS_TEXTURE))
    if texture is None:
        raise RuntimeError("Grass texture import failed: " + GRASS_SOURCE)
    eal.save_loaded_asset(texture)
    return texture


def make_ground_material(texture):
    material = fresh_material(GROUND_MATERIAL)
    world = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1500, 0)
    world_xy = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, -1300, 0)
    world_xy.set_editor_property("r", True)
    world_xy.set_editor_property("g", True)
    world_xy.set_editor_property("b", False)
    world_xy.set_editor_property("a", False)
    mel.connect_material_expressions(world, "", world_xy, "")
    tile = scalar(material, "GroundTileSize", GROUND_TILE_WORLD_SIZE, -1300, 150)
    uv = mel.create_material_expression(material, unreal.MaterialExpressionDivide, -1100, 0)
    mel.connect_material_expressions(world_xy, "", uv, "A")
    mel.connect_material_expressions(tile, "", uv, "B")
    sample = mel.create_material_expression(material, unreal.MaterialExpressionTextureSample, -900, 0)
    sample.set_editor_property("texture", texture)
    mel.connect_material_expressions(uv, "", sample, "UVs")
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, 250)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    tinted = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -650, 0)
    mel.connect_material_expressions(sample, "RGB", tinted, "A")
    mel.connect_material_expressions(color, "", tinted, "B")
    final = graded(material, tinted, "", -400, GROUND_SATURATION, GROUND_BRIGHTNESS)
    mel.connect_material_property(final, "", unreal.MaterialProperty.MP_BASE_COLOR)
    clay(material)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("Built %s/%s" % (MATERIAL_PATH, GROUND_MATERIAL))
    return material


def import_mesh(name, material):
    source = os.path.join(SOURCE_DIR, "SM_%s.fbx" % name)
    if not os.path.exists(source):
        warn("Missing " + source + " (run Tools/Blender/build_boundary_models.py)")
        return None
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
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", MESH_PATH)
    task.set_editor_property("destination_name", "SM_" + name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    asset_tools.import_asset_tasks([task])
    mesh = eal.load_asset("%s/SM_%s" % (MESH_PATH, name))
    if not isinstance(mesh, unreal.StaticMesh):
        warn("Import failed: " + source)
        return None
    for index in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(index, material)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    unreal.EditorStaticMeshLibrary.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
    eal.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    log("SM_%s: %.0f x %.0f x %.0f cm" % (name, box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z))
    return mesh


def resolve(name, meshes, blocks):
    """Our model by name, or a Synty mesh by path (given box collision when it blocks and has none)."""
    if not name.startswith("/"):
        return meshes.get(name)
    mesh = eal.load_asset(name)
    if not isinstance(mesh, unreal.StaticMesh):
        warn("Missing Synty mesh %s (run setup_project_assets.py)" % name)
        return None
    if blocks and unreal.EditorStaticMeshLibrary.get_simple_collision_count(mesh) == 0:
        unreal.EditorStaticMeshLibrary.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
        eal.save_loaded_asset(mesh)
        log("Box collision added to %s" % name)
    return mesh


def edge_entries(pieces, meshes):
    result = []
    for name, weight, scale, aligned, gap in pieces:
        mesh = meshes.get(name)
        if mesh is None:
            continue
        entry = unreal.RoomPropEntry()
        entry.set_editor_property("mesh", mesh)
        entry.set_editor_property("weight", weight)
        entry.set_editor_property("scale_range", unreal.Vector2D(scale[0], scale[1]))
        entry.set_editor_property("blocks_movement", False)
        entry.set_editor_property("align_to_edge", aligned)
        entry.set_editor_property("edge_gap", float(gap))
        result.append(entry)
    return result


def prop_entries(props, meshes):
    result = []
    for name, weight, scale, blocks in props:
        mesh = resolve(name, meshes, blocks)
        if mesh is None:
            continue
        entry = unreal.RoomPropEntry()
        entry.set_editor_property("mesh", mesh)
        entry.set_editor_property("weight", weight)
        entry.set_editor_property("scale_range", unreal.Vector2D(scale[0], scale[1]))
        entry.set_editor_property("blocks_movement", blocks)
        result.append(entry)
    return result


def main():
    master = make_atlas_master()
    reparent_synty_instances(master)
    atlas = eal.load_asset(ATLAS_INSTANCE)
    if atlas is None:
        raise RuntimeError("Missing %s (run setup_project_assets.py)" % ATLAS_INSTANCE)
    ground = make_ground_material(import_grass())

    names = set()
    for setup in THEMES.values():
        names |= {p[0] for p in setup["tall"] + setup["low"]}
        names |= {p[0] for p in setup["props"] if not p[0].startswith("/")}
        names.add(setup["barrier"])
    meshes = {}
    for name in sorted(names):
        mesh = import_mesh(name, atlas)
        if mesh is not None:
            meshes[name] = mesh
    log("Imported %d of %d meshes" % (len(meshes), len(names)))

    for asset_name, setup in THEMES.items():
        theme = eal.load_asset("%s/%s" % (THEME_PATH, asset_name))
        if theme is None:
            warn("Missing theme %s (run setup_kenney_assets.py)" % asset_name)
            continue
        theme.set_editor_property("natural_boundary", True)
        theme.set_editor_property("tall_boundary_props", edge_entries(setup["tall"], meshes))
        theme.set_editor_property("low_boundary_props", edge_entries(setup["low"], meshes))
        theme.set_editor_property("boundary_door_barrier_mesh", meshes.get(setup["barrier"]))
        props = prop_entries(setup["props"], meshes)
        theme.set_editor_property("props", props)
        theme.set_editor_property("ground_material", ground)
        theme.set_editor_property("floor_color", unreal.LinearColor(*setup["floor"], 1.0))
        theme.set_editor_property("boundary_ground_color", unreal.LinearColor(*setup["ground"], 1.0))
        eal.save_loaded_asset(theme)
        log("%s: %d tall, %d low edge pieces, %d room props" % (asset_name, len(setup["tall"]), len(setup["low"]),
                                                               len(props)))

    for path in OLD_ASSETS:
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
            log("Deleted unused %s" % path)
    log("Done")


main()
