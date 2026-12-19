"""
Last Descent - toon (cel) shading look for /Game/Levels/L_Dungeon.

Builds a post-process material that flattens the lighting into a few bands and can make the surface colours
pastel or more vivid, then sets the dungeon map up for it: no Lumen GI/reflections. ToonAmount (0 by default) blends the
bands over the lit image; lights, AO, bloom and exposure belong to setup_diorama_style.py (STYLE.md). It also creates M_RoomFloor (flat colour with a "Color"
parameter, tinted by ADungeonRoom) and gives each room theme a vivid floor colour for its combat rooms.

How the material works (HDR scene colour, before tonemapping):
    light   = luminance(SceneColor) / luminance(DiffuseColor)     # lighting received by the pixel
    band    = clamp(ceil(saturate(light / LightReference) * Bands), 1, Bands)
    level   = lerp(ShadowFloor, 1, (band - 1) / (Bands - 1))      # 3 flat levels by default
    pastel  = desaturate(lerp(DiffuseColor, white, PastelAmount), Desaturation)
    output  = pastel * level * LightReference * Brightness
Pixels without a G-buffer colour (unlit effects) keep the original image. The sky (anything farther than
BackgroundDepth) is painted BackgroundColor, black by default, so only the rooms show; the sky light still captures
the real sky, so the ambient light does not change.

Tune MI_PP_Toon's parameters in the editor; re-running this script resets the parent material but keeps the
instance's overrides. Poisoned / burning characters (custom stencil 1 / 2) are tinted green / red. Idempotent.

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_toon_style.py"
"""

import unreal

MAP = "/Game/Levels/L_Dungeon"
PP_PATH = "/Game/Art/PostProcess"
MATERIAL_NAME = "M_PP_Toon"
INSTANCE_NAME = "MI_PP_Toon"

# Default values of the material parameters.
PARAMS = {
    "ToonAmount": 0.0,       # 0 = plain lit image (diorama look, setup_diorama_style.py), 1 = full toon bands.
    "Bands": 3.0,           # Flat lighting levels.
    "LightReference": 1.6,   # Scene light that counts as "fully lit" (sun 4 lux at EV100 0, plus sky).
    "ShadowFloor": 0.45,     # Brightness of the darkest band (soft, pastel shadows).
    "PastelAmount": 0.0,     # How much every colour is lifted towards white (pastel).
    "Desaturation": -0.4,    # Saturation removed; negative values make colours more vivid.
    "Brightness": 0.9,       # Final multiplier.
    "BackgroundDepth": 100000.0,  # Pixels farther than this (cm) are background: the sky around the rooms.
    "StatusTintAmount": 0.8,  # How strongly poisoned / burning characters take their status colour.
    "StatusTintBrightness": 2.0,  # Brightness of the status colour (times the pixel's toon luminance).
}
# Status colours by custom stencil value, written by UStatusEffectComponent::RefreshStatusTint (r.CustomDepth=3).
STATUS_TINTS = {
    "PoisonTint": (1, unreal.LinearColor(0.25, 1.0, 0.15, 1.0)),
    "BurnTint": (2, unreal.LinearColor(1.0, 0.18, 0.06, 1.0)),
}
BACKGROUND_COLOR = unreal.LinearColor(0.0091, 0.0123, 0.0203, 1.0)  # Dark slate #181D27 (STYLE.md).

# Room floor: material tinted per room, and combat-room floor colour of each theme (linear colour).
FLOOR_MATERIAL_PATH = "/Game/Art/Materials"
FLOOR_MATERIAL_NAME = "M_RoomFloor"
FLOOR_ROUGHNESS = 0.9
THEME_PATH = "/Game/Levels/Themes"
THEME_FLOOR_COLORS = {
    "DA_Theme_Forest": (0.10, 0.13, 0.08),     # Muted moss green.
    "DA_Theme_Graveyard": (0.11, 0.10, 0.13),  # Muted dusk violet.
    "DA_Theme_Dungeon": (0.15, 0.12, 0.09),    # Muted sandstone.
}

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
LUMINANCE = unreal.LinearColor(0.2126, 0.7152, 0.0722, 0.0)


class Graph:
    """Small helper to lay out and wire material expressions."""

    def __init__(self, material):
        self.material = material
        self.row = 0

    def node(self, cls, x, **props):
        expression = mel.create_material_expression(self.material, cls, x, self.row * 130)
        self.row += 1
        for name, value in props.items():
            expression.set_editor_property(name, value)
        return expression

    @staticmethod
    def link(source, target, target_input="", source_output=""):
        if not mel.connect_material_expressions(source, source_output, target, target_input):
            raise RuntimeError("Could not connect %s -> %s.%s" % (source.get_name(), target.get_name(), target_input))

    def param(self, name, x):
        return self.node(unreal.MaterialExpressionScalarParameter, x, parameter_name=name, default_value=PARAMS[name])

    def scene_rgb(self, texture_id, x):
        texture = self.node(unreal.MaterialExpressionSceneTexture, x, scene_texture_id=texture_id)
        mask = self.node(unreal.MaterialExpressionComponentMask, x + 250, r=True, g=True, b=True, a=False)
        self.link(texture, mask, "", "Color")
        return mask

    def luminance(self, rgb, x):
        weights = self.node(unreal.MaterialExpressionConstant3Vector, x, constant=LUMINANCE)
        dot = self.node(unreal.MaterialExpressionDotProduct, x + 200)
        self.link(rgb, dot, "A")
        self.link(weights, dot, "B")
        return dot


def build_material():
    path = "%s/%s" % (PP_PATH, MATERIAL_NAME)
    material = eal.load_asset(path) if eal.does_asset_exist(path) else asset_tools.create_asset(
        MATERIAL_NAME, PP_PATH, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    material.set_editor_property("blendable_location", unreal.BlendableLocation.BL_BEFORE_TONEMAPPING)

    g = Graph(material)
    scene = g.scene_rgb(unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, -2400)
    diffuse = g.scene_rgb(unreal.SceneTextureId.PPI_DIFFUSE_COLOR, -2400)

    # Received light, normalised to 0..1.
    scene_lum = g.luminance(scene, -1900)
    diffuse_lum = g.luminance(diffuse, -1900)
    safe_diffuse = g.node(unreal.MaterialExpressionMax, -1500, const_b=0.01)
    g.link(diffuse_lum, safe_diffuse, "A")
    light = g.node(unreal.MaterialExpressionDivide, -1300)
    g.link(scene_lum, light, "A")
    g.link(safe_diffuse, light, "B")
    reference = g.param("LightReference", -1300)
    normalised = g.node(unreal.MaterialExpressionDivide, -1100)
    g.link(light, normalised, "A")
    g.link(reference, normalised, "B")
    saturated = g.node(unreal.MaterialExpressionSaturate, -900)
    g.link(normalised, saturated)

    # Band index 1..Bands, then a level between ShadowFloor and 1.
    bands = g.param("Bands", -900)
    scaled = g.node(unreal.MaterialExpressionMultiply, -700)
    g.link(saturated, scaled, "A")
    g.link(bands, scaled, "B")
    ceil = g.node(unreal.MaterialExpressionCeil, -500)
    g.link(scaled, ceil)
    band = g.node(unreal.MaterialExpressionClamp, -300, min_default=1.0)
    g.link(ceil, band, "")
    g.link(bands, band, "Max")
    band_from_zero = g.node(unreal.MaterialExpressionSubtract, -100, const_b=1.0)
    g.link(band, band_from_zero, "A")
    last_band = g.node(unreal.MaterialExpressionSubtract, -300, const_b=1.0)
    g.link(bands, last_band, "A")
    safe_last_band = g.node(unreal.MaterialExpressionMax, -100, const_b=1.0)
    g.link(last_band, safe_last_band, "A")
    band_alpha = g.node(unreal.MaterialExpressionDivide, 100)
    g.link(band_from_zero, band_alpha, "A")
    g.link(safe_last_band, band_alpha, "B")
    floor = g.param("ShadowFloor", 100)
    level = g.node(unreal.MaterialExpressionLinearInterpolate, 300, const_b=1.0)
    g.link(floor, level, "A")
    g.link(band_alpha, level, "Alpha")

    # Pastel surface colour.
    pastel_amount = g.param("PastelAmount", -900)
    lifted = g.node(unreal.MaterialExpressionLinearInterpolate, -700, const_b=1.0)
    g.link(diffuse, lifted, "A")
    g.link(pastel_amount, lifted, "Alpha")
    desaturation = g.param("Desaturation", -700)
    pastel = g.node(unreal.MaterialExpressionDesaturation, -500)
    g.link(lifted, pastel, "")
    g.link(desaturation, pastel, "Fraction")

    # Toon colour = pastel * level * LightReference * Brightness.
    lit = g.node(unreal.MaterialExpressionMultiply, 500)
    g.link(pastel, lit, "A")
    g.link(level, lit, "B")
    with_reference = g.node(unreal.MaterialExpressionMultiply, 700)
    g.link(lit, with_reference, "A")
    g.link(reference, with_reference, "B")
    brightness = g.param("Brightness", 700)
    toon = g.node(unreal.MaterialExpressionMultiply, 900)
    g.link(with_reference, toon, "A")
    g.link(brightness, toon, "B")

    # Status colours: characters whose custom stencil is 1 (poisoned) or 2 (burning) are recoloured green / red,
    # keeping their toon shading (luminance).
    stencil_tex = g.node(unreal.MaterialExpressionSceneTexture, 500, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_STENCIL)
    stencil = g.node(unreal.MaterialExpressionComponentMask, 700, r=True, g=False, b=False, a=False)
    g.link(stencil_tex, stencil, "", "Color")
    # Toon bands blended over the plain lit image (ToonAmount 0 keeps the diorama lighting).
    toon_amount = g.param("ToonAmount", 900)
    mixed = g.node(unreal.MaterialExpressionLinearInterpolate, 1000)
    g.link(scene, mixed, "A")
    g.link(toon, mixed, "B")
    g.link(toon_amount, mixed, "Alpha")
    toon_lum = g.luminance(mixed, 900)
    tint_amount = g.param("StatusTintAmount", 900)
    tint_brightness = g.param("StatusTintBrightness", 900)
    shaded = g.node(unreal.MaterialExpressionMultiply, 1100)
    g.link(toon_lum, shaded, "A")
    g.link(tint_brightness, shaded, "B")
    status = mixed
    for name, (value, color) in STATUS_TINTS.items():
        offset = g.node(unreal.MaterialExpressionSubtract, 1100, const_b=float(value))
        g.link(stencil, offset, "A")
        distance = g.node(unreal.MaterialExpressionAbs, 1300)
        g.link(offset, distance)
        clamped = g.node(unreal.MaterialExpressionSaturate, 1500)
        g.link(distance, clamped)
        match = g.node(unreal.MaterialExpressionOneMinus, 1700)
        g.link(clamped, match)
        weight = g.node(unreal.MaterialExpressionMultiply, 1900)
        g.link(match, weight, "A")
        g.link(tint_amount, weight, "B")
        tint = g.node(unreal.MaterialExpressionVectorParameter, 1100, parameter_name=name, default_value=color)
        tint_rgb = g.node(unreal.MaterialExpressionComponentMask, 1300, r=True, g=True, b=True, a=False)
        g.link(tint, tint_rgb)
        coloured = g.node(unreal.MaterialExpressionMultiply, 1500)
        g.link(tint_rgb, coloured, "A")
        g.link(shaded, coloured, "B")
        blended = g.node(unreal.MaterialExpressionLinearInterpolate, 2100)
        g.link(status, blended, "A")
        g.link(coloured, blended, "B")
        g.link(weight, blended, "Alpha")
        status = blended

    # Keep the original image where there is no G-buffer colour (sky, unlit effects).
    has_surface = g.node(unreal.MaterialExpressionMultiply, -1300, const_b=1000.0)
    g.link(diffuse_lum, has_surface, "A")
    surface_mask = g.node(unreal.MaterialExpressionSaturate, -1100)
    g.link(has_surface, surface_mask)
    result = g.node(unreal.MaterialExpressionLinearInterpolate, 1100)
    g.link(scene, result, "A")
    g.link(status, result, "B")
    g.link(surface_mask, result, "Alpha")

    # Background (sky, far away): flat BackgroundColor instead of the blue atmosphere.
    depth = g.node(unreal.MaterialExpressionSceneTexture, 700, scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH)
    depth_r = g.node(unreal.MaterialExpressionComponentMask, 900, r=True, g=False, b=False, a=False)
    g.link(depth, depth_r, "", "Color")
    background_depth = g.param("BackgroundDepth", 900)
    beyond = g.node(unreal.MaterialExpressionSubtract, 1100)
    g.link(depth_r, beyond, "A")
    g.link(background_depth, beyond, "B")
    background_mask = g.node(unreal.MaterialExpressionSaturate, 1300)
    g.link(beyond, background_mask)
    background_color = g.node(unreal.MaterialExpressionVectorParameter, 1100,
                              parameter_name="BackgroundColor", default_value=BACKGROUND_COLOR)
    background_rgb = g.node(unreal.MaterialExpressionComponentMask, 1300, r=True, g=True, b=True, a=False)
    g.link(background_color, background_rgb)
    final = g.node(unreal.MaterialExpressionLinearInterpolate, 1500)
    g.link(result, final, "A")
    g.link(background_rgb, final, "B")
    g.link(background_mask, final, "Alpha")
    mel.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    return material


def build_instance(material):
    path = "%s/%s" % (PP_PATH, INSTANCE_NAME)
    instance = eal.load_asset(path) if eal.does_asset_exist(path) else asset_tools.create_asset(
        INSTANCE_NAME, PP_PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(instance, material)
    mel.update_material_instance(instance)
    eal.save_loaded_asset(instance)
    return instance


def build_floor_material():
    # Only created once: ADungeonRoom's class default keeps it loaded (rooted), and rebuilding a rooted
    # material's graph from a commandlet asserts. Delete the asset to rebuild it.
    path = "%s/%s" % (FLOOR_MATERIAL_PATH, FLOOR_MATERIAL_NAME)
    if eal.does_asset_exist(path):
        return
    material = asset_tools.create_asset(FLOOR_MATERIAL_NAME, FLOOR_MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 200)
    roughness.set_editor_property("r", FLOOR_ROUGHNESS)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)


def set_theme_floor_colors():
    for name, (r, g, b) in THEME_FLOOR_COLORS.items():
        path = "%s/%s" % (THEME_PATH, name)
        if not eal.does_asset_exist(path):
            unreal.log_warning("[LD Toon] Missing theme %s (run setup_kenney_assets.py)" % path)
            continue
        theme = eal.load_asset(path)
        theme.set_editor_property("floor_color", unreal.LinearColor(r, g, b, 1.0))
        eal.save_loaded_asset(theme)


def setup_map(instance):
    unreal.EditorLevelLibrary.load_level(MAP)
    volume = None
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if volume is None and isinstance(actor, unreal.PostProcessVolume):
            volume = actor
    if volume is None:
        raise RuntimeError("L_Dungeon has no PostProcessVolume: run fix_dungeon_lighting.py first")

    settings = volume.get_editor_property("settings")
    overrides = {
        "dynamic_global_illumination_method": unreal.DynamicGlobalIlluminationMethod.NONE,
        "reflection_method": unreal.ReflectionMethod.NONE,
    }
    for name, value in overrides.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    blendable = unreal.WeightedBlendable()
    blendable.set_editor_property("weight", 1.0)
    blendable.set_editor_property("object", instance)
    blendables = unreal.WeightedBlendables()
    blendables.set_editor_property("array", [blendable])
    settings.set_editor_property("weighted_blendables", blendables)
    volume.set_editor_property("settings", settings)

    unreal.EditorLevelLibrary.save_current_level()


def main():
    material = build_material()
    instance = build_instance(material)
    build_floor_material()
    set_theme_floor_colors()
    setup_map(instance)
    unreal.log_warning("[LD Toon] Toon style applied to %s" % MAP)


if __name__ == "__main__":
    main()
