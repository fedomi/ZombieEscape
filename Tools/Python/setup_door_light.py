"""
Last Descent - light through open doors.

Creates two unlit materials used by ADungeonRoom on the planes of its open doorways:
  * /Game/Art/Materials/M_DoorLight       opaque: a strip of light on the floor beyond the doorway. Rooms other
                                          than the current one are hidden and the background is black, so a
                                          gradient to black reads as light fading out. Being opaque it writes
                                          depth, so the toon post-process does not paint it with the background.
  * /Game/Art/Materials/M_DoorLightSpill  additive translucent: a soft glow on the room's own floor.

Both are brightest at U = 0 (the door) and fade along U and towards the sides along V, and flicker slowly.
Parameters: Color (tinted per room through UCombatLibrary::TintMesh), Falloff, SideSoftness, FlickerAmount,
FlickerSpeed.

Only created when missing: ADungeonRoom's class default keeps them loaded, and rebuilding a loaded material's
graph from a commandlet asserts. Delete the assets to rebuild them. Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_door_light.py"
"""

import unreal

MATERIAL_PATH = "/Game/Art/Materials"
DEFAULT_COLOR = unreal.LinearColor(1.0, 0.85, 0.6, 1.0)
PARAMS = {
    "Falloff": 1.6,        # Power of the fade along the strip (higher = shorter light).
    "SideSoftness": 3.0,   # How fast the sides fade (higher = harder edges).
    "FlickerAmount": 0.12, # Fraction of the brightness lost at the bottom of the flicker.
    "FlickerSpeed": 2.5,   # Radians per second of the flicker.
}

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def expr(material, cls, x, y):
    return mel.create_material_expression(material, cls, x, y)


def scalar(material, name, x, y):
    node = expr(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", PARAMS[name])
    return node


def binary(material, cls, a, b, x, y, a_pin="A", b_pin="B"):
    node = expr(material, cls, x, y)
    mel.connect_material_expressions(a, "", node, a_pin)
    mel.connect_material_expressions(b, "", node, b_pin)
    return node


def unary(material, cls, source, x, y):
    node = expr(material, cls, x, y)
    mel.connect_material_expressions(source, "", node, "")
    return node


def constant(material, value, x, y):
    node = expr(material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def build_graph(material):
    uv = expr(material, unreal.MaterialExpressionTextureCoordinate, -1600, 0)
    u = unary(material, unreal.MaterialExpressionComponentMask, uv, -1400, -100)
    u.set_editor_property("r", True)
    u.set_editor_property("g", False)
    v = unary(material, unreal.MaterialExpressionComponentMask, uv, -1400, 100)
    v.set_editor_property("r", False)
    v.set_editor_property("g", True)

    # Along the strip: U is 0 at the door, so the light is (1 - U) ^ Falloff.
    along = unary(material, unreal.MaterialExpressionOneMinus, u, -1200, -100)
    fade = binary(material, unreal.MaterialExpressionPower, along, scalar(material, "Falloff", -1200, -200),
                  -1000, -100, "Base", "Exponent")

    # Across: 1 in the middle, 0 at both edges, sharpened by SideSoftness.
    centred = binary(material, unreal.MaterialExpressionSubtract,
                     binary(material, unreal.MaterialExpressionMultiply, v, constant(material, 2.0, -1200, 200), -1200, 100),
                     constant(material, 1.0, -1100, 200), -1000, 100)
    edge = unary(material, unreal.MaterialExpressionOneMinus,
                 unary(material, unreal.MaterialExpressionAbs, centred, -900, 100), -800, 100)
    side = unary(material, unreal.MaterialExpressionSaturate,
                 binary(material, unreal.MaterialExpressionMultiply, edge, scalar(material, "SideSoftness", -800, 200),
                        -700, 100), -600, 100)

    # Slow flicker: 1 - FlickerAmount * (0.5 + 0.5 * sin(Time * FlickerSpeed)).
    time = expr(material, unreal.MaterialExpressionTime, -1200, 400)
    wave = unary(material, unreal.MaterialExpressionSine,
                 binary(material, unreal.MaterialExpressionMultiply, time, scalar(material, "FlickerSpeed", -1200, 500),
                        -1000, 400), -900, 400)
    wave01 = binary(material, unreal.MaterialExpressionAdd,
                    binary(material, unreal.MaterialExpressionMultiply, wave, constant(material, 0.5, -900, 500), -800, 400),
                    constant(material, 0.5, -800, 500), -700, 400)
    flicker = unary(material, unreal.MaterialExpressionOneMinus,
                    binary(material, unreal.MaterialExpressionMultiply, wave01,
                           scalar(material, "FlickerAmount", -700, 500), -600, 400), -500, 400)

    color = expr(material, unreal.MaterialExpressionVectorParameter, -600, -300)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", DEFAULT_COLOR)
    mask = binary(material, unreal.MaterialExpressionMultiply,
                  binary(material, unreal.MaterialExpressionMultiply, fade, side, -500, 0), flicker, -400, 100)
    emissive = binary(material, unreal.MaterialExpressionMultiply, color, mask, -200, 0)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def create(name, blend_mode):
    path = "%s/%s" % (MATERIAL_PATH, name)
    if eal.does_asset_exist(path):
        unreal.log_warning("[LD DoorLight] %s already exists" % path)
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", blend_mode)
    build_graph(material)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    unreal.log_warning("[LD DoorLight] Created %s" % path)


def main():
    create("M_DoorLight", unreal.BlendMode.BLEND_OPAQUE)
    create("M_DoorLightSpill", unreal.BlendMode.BLEND_ADDITIVE)


if __name__ == "__main__":
    main()
