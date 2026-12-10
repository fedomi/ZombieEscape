"""
Last Descent - level colours and flagstone floor.

Creates:
  * /Game/Art/Textures/T_FloorTiles   imported from SourceArt/FloorTiles/T_FloorTiles.png
                                      (made by Tools/Textures/make_floor_tiles.py).
  * /Game/Art/Materials/M_RoomFloorTiles
        Lit floor: T_FloorTiles mapped in world space (one repeat every TileWorldSize cm, so the stones line up
        across rooms and never stretch with the floor box) times the "Color" parameter that ADungeonRoom sets
        (level colour in combat rooms, type colour in special rooms) times Brightness.
  * /Game/Art/Materials/M_ThemeWallTint
        Kenney dungeon palette (T_Kenney_Dungeon_Colormap) desaturated, multiplied by "Color" (the level colour)
        and Brightness, blended over the original palette by TintAmount. ADungeonRoom puts it on the theme's walls
        and door arches so each level has its own colour.

The materials are only created when missing: ADungeonRoom's class default keeps them loaded, and rebuilding a
loaded material's graph from a commandlet asserts. Delete an asset to rebuild it. The texture is re-imported
every time. Run headless (after compiling the C++ module):
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_level_style.py"
"""

import os

import unreal

PROJECT_DIR = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
TEXTURE_SOURCE = os.path.join(PROJECT_DIR, "SourceArt", "FloorTiles", "T_FloorTiles.png")
TEXTURE_PATH = "/Game/Art/Textures"
TEXTURE_NAME = "T_FloorTiles"
MATERIAL_PATH = "/Game/Art/Materials"
FLOOR_MATERIAL = "M_RoomFloorTiles"
WALL_MATERIAL = "M_ThemeWallTint"
WALL_PALETTE = "/Game/Art/Kenney/Dungeon/T_Kenney_Dungeon_Colormap"

TILE_WORLD_SIZE = 400.0    # cm covered by one repeat of the texture (about 4 x 4 stones)
FLOOR_BRIGHTNESS = 1.3     # the texture averages ~0.7: keeps the floor colours as bright as the old flat floor
FLOOR_ROUGHNESS = 0.9
WALL_BRIGHTNESS = 1.6
WALL_TINT_AMOUNT = 0.8

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log_warning("[LD LevelStyle] " + message)


def import_texture():
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", TEXTURE_SOURCE)
    task.set_editor_property("destination_path", TEXTURE_PATH)
    task.set_editor_property("destination_name", TEXTURE_NAME)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("factory", unreal.TextureFactory())  # Legacy importer: synchronous.
    asset_tools.import_asset_tasks([task])
    texture = eal.load_asset("%s/%s" % (TEXTURE_PATH, TEXTURE_NAME))
    if texture is None:
        raise RuntimeError("Texture import failed: " + TEXTURE_SOURCE)
    texture.set_editor_property("srgb", True)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
    eal.save_loaded_asset(texture)
    log("Imported %s/%s" % (TEXTURE_PATH, TEXTURE_NAME))
    return texture


def scalar(material, name, value, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def color_param(material, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", "Color")
    node.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    return node


def roughness(material, value):
    node = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 400)
    node.set_editor_property("r", value)
    mel.connect_material_property(node, "", unreal.MaterialProperty.MP_ROUGHNESS)


def create_material(name):
    path = "%s/%s" % (MATERIAL_PATH, name)
    if eal.does_asset_exist(path):
        log("%s already exists (delete it to rebuild)" % path)
        return None
    log("Creating " + path)
    return asset_tools.create_asset(name, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())


def build_floor_material(texture):
    material = create_material(FLOOR_MATERIAL)
    if material is None:
        return
    # UV = world XY / TileWorldSize.
    world = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1400, 0)
    mask = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, -1200, 0)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    mel.connect_material_expressions(world, "", mask, "")
    tile = scalar(material, "TileWorldSize", TILE_WORLD_SIZE, -1200, 150)
    uv = mel.create_material_expression(material, unreal.MaterialExpressionDivide, -1000, 0)
    mel.connect_material_expressions(mask, "", uv, "A")
    mel.connect_material_expressions(tile, "", uv, "B")

    sample = mel.create_material_expression(material, unreal.MaterialExpressionTextureSample, -800, 0)
    sample.set_editor_property("texture", texture)
    mel.connect_material_expressions(uv, "", sample, "UVs")

    tinted = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -500, 0)
    mel.connect_material_expressions(sample, "RGB", tinted, "A")
    mel.connect_material_expressions(color_param(material, -800, 300), "", tinted, "B")
    bright = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(tinted, "", bright, "A")
    mel.connect_material_expressions(scalar(material, "Brightness", FLOOR_BRIGHTNESS, -500, 200), "", bright, "B")
    mel.connect_material_property(bright, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness(material, FLOOR_ROUGHNESS)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)


def build_wall_material():
    palette = eal.load_asset(WALL_PALETTE)
    if palette is None:
        raise RuntimeError("Missing %s (run setup_kenney_assets.py)" % WALL_PALETTE)
    material = create_material(WALL_MATERIAL)
    if material is None:
        return
    sample = mel.create_material_expression(material, unreal.MaterialExpressionTextureSample, -1200, 0)
    sample.set_editor_property("texture", palette)
    sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    grey = mel.create_material_expression(material, unreal.MaterialExpressionDesaturation, -900, 100)
    mel.connect_material_expressions(sample, "RGB", grey, "")
    tinted = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -700, 100)
    mel.connect_material_expressions(grey, "", tinted, "A")
    mel.connect_material_expressions(color_param(material, -900, 300), "", tinted, "B")
    bright = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -500, 100)
    mel.connect_material_expressions(tinted, "", bright, "A")
    mel.connect_material_expressions(scalar(material, "Brightness", WALL_BRIGHTNESS, -700, 300), "", bright, "B")

    blend = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -300, 0)
    mel.connect_material_expressions(sample, "RGB", blend, "A")
    mel.connect_material_expressions(bright, "", blend, "B")
    mel.connect_material_expressions(scalar(material, "TintAmount", WALL_TINT_AMOUNT, -500, 300), "", blend, "Alpha")
    mel.connect_material_property(blend, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness(material, 1.0)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)


def main():
    texture = import_texture()
    build_floor_material(texture)
    build_wall_material()
    log("Done")


if __name__ == "__main__":
    main()
