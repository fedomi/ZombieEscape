"""
Last Descent - natural obstacles along the edges of the open-air levels (1: forest, 2: cemetery).

  * /Game/Art/Materials/M_Diorama_VertexColor
        Lit material that takes the base colour from the mesh vertex colours (the Blender models are coloured per
        face; the importer stores them as sRGB, VertexColorGamma decodes them), matte clay roughness/specular from
        STYLE.md. Rebuilt on every run.
  * /Game/Art/Boundary/SM_<Name>
        One static mesh per FBX of SourceArt/Boundary (Tools/Blender/build_boundary_models.py), vertex colours
        replaced from the file, simple box collision, M_Diorama_VertexColor. Re-imported on every run.
  * DA_Theme_Forest and DA_Theme_Graveyard (Content/Levels/Themes)
        bNaturalBoundary on, tall pieces for the edges away from the camera, low ones for the near edges, the barrier
        that fills a doorway while the room fights and the colour of the ground around the room.

Run after setup_kenney_assets.py and after compiling the C++ module. Headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_boundary_props.py"
or in the open editor: python Tools/Python/ue_remote.py --file Tools/Python/setup_boundary_props.py
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Boundary")
MESH_PATH = "/Game/Art/Boundary"
MATERIAL_PATH = "/Game/Art/Materials"
MATERIAL_NAME = "M_Diorama_VertexColor"
THEME_PATH = "/Game/Levels/Themes"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[LD Boundary] " + msg)


def warn(msg):
    unreal.log_warning("[LD Boundary] " + msg)


# Piece: (mesh name, weight, (min scale, max scale), aligned to the edge, gap after it along the edge in cm)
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
        # Shaded moss, darker than the room floor so the room reads as the lit clearing.
        "ground": (0.022, 0.075, 0.035),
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
        # Cold, desaturated grass.
        "ground": (0.028, 0.04, 0.034),
    },
}


def make_material():
    path = "%s/%s" % (MATERIAL_PATH, MATERIAL_NAME)
    # Rebuilt from scratch: clearing the expressions of the existing one asserts in the commandlet. The meshes get
    # it back below.
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())
    vertex = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -600, 0)
    brightness = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 150)
    brightness.set_editor_property("parameter_name", "Brightness")
    brightness.set_editor_property("default_value", 1.0)
    # The FBX importer stores the vertex colours as sRGB bytes: decode them back to the linear palette.
    gamma = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, -150)
    gamma.set_editor_property("parameter_name", "VertexColorGamma")
    gamma.set_editor_property("default_value", 2.2)
    power = mel.create_material_expression(material, unreal.MaterialExpressionPower, -450, 0)
    mel.connect_material_expressions(vertex, "", power, "Base")
    mel.connect_material_expressions(gamma, "", power, "Exp")
    multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(power, "", multiply, "A")
    mel.connect_material_expressions(brightness, "", multiply, "B")
    mel.connect_material_property(multiply, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 200)
    roughness.set_editor_property("r", 0.85)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    specular = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 300)
    specular.set_editor_property("r", 0.4)
    mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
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
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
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


def entries(pieces, meshes):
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


def main():
    material = make_material()
    names = sorted({p[0] for t in THEMES.values() for p in t["tall"] + t["low"]} | {t["barrier"] for t in THEMES.values()})
    meshes = {}
    for name in names:
        mesh = import_mesh(name, material)
        if mesh is not None:
            meshes[name] = mesh
    log("Imported %d of %d meshes" % (len(meshes), len(names)))

    for asset_name, setup in THEMES.items():
        theme = eal.load_asset("%s/%s" % (THEME_PATH, asset_name))
        if theme is None:
            warn("Missing theme %s (run setup_kenney_assets.py)" % asset_name)
            continue
        theme.set_editor_property("natural_boundary", True)
        theme.set_editor_property("tall_boundary_props", entries(setup["tall"], meshes))
        theme.set_editor_property("low_boundary_props", entries(setup["low"], meshes))
        theme.set_editor_property("boundary_door_barrier_mesh", meshes.get(setup["barrier"]))
        r, g, b = setup["ground"]
        theme.set_editor_property("boundary_ground_color", unreal.LinearColor(r, g, b, 1.0))
        eal.save_loaded_asset(theme)
        log("%s: %d tall, %d low pieces" % (asset_name, len(setup["tall"]), len(setup["low"])))
    log("Done")


main()
