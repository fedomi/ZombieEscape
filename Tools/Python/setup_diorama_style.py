"""
Last Descent - "tactile diorama" look from STYLE.md (Tunic-inspired) for /Game/Levels/L_Dungeon.

Creates:
  * /Game/Art/Materials/MPC_WorldInteraction
        Parameter collection. AZombieEscapeCharacter writes "PlayerWorldPosition" into it every frame.
  * /Game/Art/Materials/M_Diorama_Wall
        Replaces M_ThemeWallTint on the theme walls (ADungeonRoom::DioramaWallMaterial). Kenney palette greys tinted
        with warm limestone mixed with the level colour ("Color", "LevelTint"), moss on the faces that look up,
        darker towards the floor, matte clay roughness/specular, and a dither that fades the walls standing between
        the camera and the player (masked, so the player is never hidden behind the near walls).
  * /Game/Art/Materials/M_Diorama_Floor
        Replaces M_RoomFloorTiles (ADungeonRoom::DioramaFloorMaterial): same world-space flagstones, clay specular.
And sets L_Dungeon's lighting: warm cream sun with soft shadows and contact shadows, cool teal-indigo sky fill
(no black lower hemisphere), light height fog, and the post-process volume (manual exposure, AO, colour grading,
soft bloom). The toon banding of M_PP_Toon is turned off (ToonAmount 0, see setup_toon_style.py); its status tints and
background colour stay.

Both materials are soft references in ADungeonRoom, so they are rebuilt on every run. Idempotent.
Run headless (after setup_toon_style.py and after compiling the C++ module):
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_diorama_style.py"
"""

import unreal

MAP = "/Game/Levels/L_Dungeon"
MATERIAL_PATH = "/Game/Art/Materials"
MPC_NAME = "MPC_WorldInteraction"
WALL_NAME = "M_Diorama_Wall"
FLOOR_NAME = "M_Diorama_Floor"
WALL_PALETTE = "/Game/Art/Kenney/Dungeon/T_Kenney_Dungeon_Colormap"
FLOOR_TEXTURE = "/Game/Art/Textures/T_FloorTiles"
TOON_INSTANCE = "/Game/Art/PostProcess/MI_PP_Toon"


def srgb(hex_color, alpha=1.0):
    """STYLE.md colours are sRGB hex: convert to the linear colour materials and lights expect."""
    def channel(value):
        c = value / 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    h = hex_color.lstrip("#")
    return unreal.LinearColor(channel(int(h[0:2], 16)), channel(int(h[2:4], 16)), channel(int(h[4:6], 16)), alpha)


# --- Material defaults (STYLE.md section 4) ---
CLAY_ROUGHNESS = 0.86
CLAY_SPECULAR = 0.4
WALL_PARAMS = {
    "Brightness": 1.6,         # Palette greys are dark: lifted so the limestone reads warm and sunlit.
    "TintAmount": 1.0,         # 0 = original Kenney palette, 1 = palette greys fully tinted.
    "LevelTint": 0.3,          # Level colour mixed into the limestone (ADungeonRoom sets it).
    "MossAmount": 0.75,        # Moss on the faces that look up.
    "MossSharpness": 4.0,      # Higher = only near-horizontal faces get moss.
    "GroundZ": 0.0,            # Floor height (cm).
    "GroundGradientHeight": 220.0,  # Height (cm) over which walls go from GroundDarkness to full brightness.
    "GroundDarkness": 0.55,
    "OcclusionRadius": 170.0,  # Radius (cm) of the see-through hole around the camera-to-player line.
    "OcclusionFalloff": 120.0,
    "OcclusionMargin": 80.0,   # Walls closer than this to the player (behind them) never fade.
}
STONE_COLOR = srgb("#D8CFC0")  # Warm limestone (lit).
MOSS_COLOR = srgb("#4C956C")   # Midtone turf.
FLOOR_TILE_WORLD_SIZE = 400.0
FLOOR_BRIGHTNESS = 1.3

OCCLUSION_HLSL = """
#if SHADOW_DEPTH_SHADER
return 1.0;  // Shadows ignore the dither.
#endif
float3 Seg = Player - Cam;
float Len = max(length(Seg), 1.0);
float3 Dir = Seg / Len;
float T = dot(Pos - Cam, Dir);
float Dist = length((Pos - Cam) - Dir * T);
float Fade = saturate((Dist - Radius) / max(Falloff, 1.0));
float InFront = saturate((Len - Margin - T) / 50.0);
float Visible = lerp(1.0, Fade, InFront);
float Noise = frac(52.9829189 * frac(dot(Pixel, float2(0.06711056, 0.00583715))));
return Visible - Noise + 0.5;
"""

# --- Lighting (STYLE.md section 5) ---
SUN_COLOR = srgb("#FFF1D0")
SUN_INTENSITY = 7.0
SUN_ROTATION = unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0)  # From behind the camera, a bit to the left: lights the faces it sees.
CONTACT_SHADOW_LENGTH = 0.12
SKY_COLOR = unreal.LinearColor(0.85, 0.9, 1.0, 1.0)  # Light #3E5C76 tint over the captured (already blue) sky.
SKY_INTENSITY = 1.4
SKY_LOWER_HEMISPHERE = srgb("#2B3A55")
FOG_DENSITY = 0.002
FOG_COLOR = srgb("#A8DADC")
FOG_START = 4000.0  # The camera is ~44 m away: the rooms stay clear.
EXPOSURE_BIAS = 0.3
POST_PROCESS = {
    "auto_exposure_method": unreal.AutoExposureMethod.AEM_MANUAL,
    "auto_exposure_apply_physical_camera_exposure": False,
    "auto_exposure_bias": EXPOSURE_BIAS,
    "ambient_occlusion_intensity": 0.85,
    "ambient_occlusion_radius": 45.0,
    "film_slope": 0.95,
    "film_toe": 0.60,
    "film_shoulder": 0.22,
    "color_gain_shadows": unreal.Vector4(0.92, 0.98, 1.06, 1.0),
    "color_gain_highlights": unreal.Vector4(1.04, 1.01, 0.94, 1.0),
    "bloom_method": unreal.BloomMethod.BM_SOG,
    "bloom_intensity": 0.35,
    "bloom_threshold": 1.2,
    "vignette_intensity": 0.25,
}
TOON_OVERRIDES = {
    "ToonAmount": 0.0,
}
BACKGROUND_COLOR = srgb("#181D27")  # Dark slate table under the diorama.

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log_warning("[LD Diorama] " + message)


class Graph:
    """Small helper to lay out and wire material expressions."""

    def __init__(self, material):
        self.material = material
        self.row = 0

    def node(self, cls, x, **props):
        expression = mel.create_material_expression(self.material, cls, x, self.row * 120)
        self.row += 1
        for name, value in props.items():
            expression.set_editor_property(name, value)
        return expression

    @staticmethod
    def link(source, target, target_input="", source_output=""):
        if not mel.connect_material_expressions(source, source_output, target, target_input):
            raise RuntimeError("Could not connect %s -> %s.%s" % (source.get_name(), target.get_name(), target_input))

    def scalar(self, name, value, x):
        return self.node(unreal.MaterialExpressionScalarParameter, x, parameter_name=name, default_value=value)

    def vector(self, name, value, x):
        return self.node(unreal.MaterialExpressionVectorParameter, x, parameter_name=name, default_value=value)

    def mask(self, source, x, r=False, g=False, b=False, a=False, output=""):
        node = self.node(unreal.MaterialExpressionComponentMask, x, r=r, g=g, b=b, a=a)
        self.link(source, node, "", output)
        return node

    def op(self, cls, x, a, b=None, a_out="", b_out="", **props):
        node = self.node(cls, x, **props)
        self.link(a, node, "A", a_out)
        if b is not None:
            self.link(b, node, "B", b_out)
        return node

    def constant(self, value, x):
        return self.node(unreal.MaterialExpressionConstant, x, r=value)

    def clay(self):
        mel.connect_material_property(self.constant(CLAY_ROUGHNESS, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(self.constant(CLAY_SPECULAR, 0), "", unreal.MaterialProperty.MP_SPECULAR)
        mel.connect_material_property(self.constant(0.0, 0), "", unreal.MaterialProperty.MP_METALLIC)


def get_or_create_material(name):
    path = "%s/%s" % (MATERIAL_PATH, name)
    if eal.does_asset_exist(path):
        material = eal.load_asset(path)
        mel.delete_all_material_expressions(material)
        return material
    return asset_tools.create_asset(name, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())


def build_collection():
    path = "%s/%s" % (MATERIAL_PATH, MPC_NAME)
    if eal.does_asset_exist(path):
        # AZombieEscapeCharacter's class default keeps it loaded: only created once (delete it to rebuild).
        return eal.load_asset(path)
    collection = asset_tools.create_asset(MPC_NAME, MATERIAL_PATH, unreal.MaterialParameterCollection,
                                          unreal.MaterialParameterCollectionFactoryNew())
    parameter = unreal.CollectionVectorParameter()
    parameter.set_editor_property("parameter_name", "PlayerWorldPosition")
    parameter.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, -100000.0, 0.0))
    collection.set_editor_property("vector_parameters", [parameter])
    eal.save_loaded_asset(collection)
    log("Created " + path)
    return collection


def build_wall_material(collection):
    palette = eal.load_asset(WALL_PALETTE)
    if palette is None:
        raise RuntimeError("Missing %s (run setup_kenney_assets.py)" % WALL_PALETTE)
    material = get_or_create_material(WALL_NAME)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("opacity_mask_clip_value", 0.5)
    g = Graph(material)

    # Palette greys tinted with limestone mixed with the level colour.
    sample = g.node(unreal.MaterialExpressionTextureSample, -2200, texture=palette,
                    sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    grey = g.node(unreal.MaterialExpressionDesaturation, -1900)
    g.link(sample, grey, "", "RGB")
    stone = g.vector("StoneColor", STONE_COLOR, -2200)
    level = g.vector("Color", unreal.LinearColor(0.5, 0.5, 0.5, 1.0), -2200)
    level_tint = g.scalar("LevelTint", WALL_PARAMS["LevelTint"], -2200)
    tint = g.node(unreal.MaterialExpressionLinearInterpolate, -1900)
    g.link(stone, tint, "A")
    g.link(level, tint, "B")
    g.link(level_tint, tint, "Alpha")
    tinted = g.op(unreal.MaterialExpressionMultiply, -1700, grey, tint)
    brightness = g.scalar("Brightness", WALL_PARAMS["Brightness"], -1700)
    lifted = g.op(unreal.MaterialExpressionMultiply, -1500, tinted, brightness)
    tint_amount = g.scalar("TintAmount", WALL_PARAMS["TintAmount"], -1500)
    base = g.node(unreal.MaterialExpressionLinearInterpolate, -1300)
    g.link(sample, base, "A", "RGB")
    g.link(lifted, base, "B")
    g.link(tint_amount, base, "Alpha")

    # Moss on the faces that look up (world normal Z).
    normal = g.node(unreal.MaterialExpressionVertexNormalWS, -1500)
    normal_z = g.mask(normal, -1300, b=True)
    up = g.node(unreal.MaterialExpressionSaturate, -1100)
    g.link(normal_z, up)
    sharpness = g.scalar("MossSharpness", WALL_PARAMS["MossSharpness"], -1100)
    up_sharp = g.node(unreal.MaterialExpressionPower, -900)
    g.link(up, up_sharp, "Base")
    g.link(sharpness, up_sharp, "Exp")
    moss_amount = g.scalar("MossAmount", WALL_PARAMS["MossAmount"], -900)
    moss_alpha = g.op(unreal.MaterialExpressionMultiply, -700, up_sharp, moss_amount)
    moss_color = g.vector("MossColor", MOSS_COLOR, -900)
    moss_rgb = g.mask(moss_color, -700, r=True, g=True, b=True)
    mossy = g.node(unreal.MaterialExpressionLinearInterpolate, -500)
    g.link(base, mossy, "A")
    g.link(moss_rgb, mossy, "B")
    g.link(moss_alpha, mossy, "Alpha")

    # Darker towards the floor, so the walls sit on the ground.
    world = g.node(unreal.MaterialExpressionWorldPosition, -1100)
    world_z = g.mask(world, -900, b=True)
    ground_z = g.scalar("GroundZ", WALL_PARAMS["GroundZ"], -900)
    height = g.op(unreal.MaterialExpressionSubtract, -700, world_z, ground_z)
    gradient_height = g.scalar("GroundGradientHeight", WALL_PARAMS["GroundGradientHeight"], -700)
    height_alpha = g.op(unreal.MaterialExpressionDivide, -500, height, gradient_height)
    height_sat = g.node(unreal.MaterialExpressionSaturate, -300)
    g.link(height_alpha, height_sat)
    darkness = g.scalar("GroundDarkness", WALL_PARAMS["GroundDarkness"], -300)
    shade = g.node(unreal.MaterialExpressionLinearInterpolate, -100, const_b=1.0)
    g.link(darkness, shade, "A")
    g.link(height_sat, shade, "Alpha")
    final_color = g.op(unreal.MaterialExpressionMultiply, 100, mossy, shade)
    mel.connect_material_property(final_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    g.clay()

    # Camera occlusion dither (the HLSL returns 1 in the shadow depth pass).
    custom = g.node(unreal.MaterialExpressionCustom, -100, code=OCCLUSION_HLSL,
                    output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="OcclusionDither")
    input_names = ["Pos", "Cam", "Player", "Pixel", "Radius", "Falloff", "Margin"]
    inputs = []
    for input_name in input_names:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", input_name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)
    camera = g.node(unreal.MaterialExpressionCameraPositionWS, -500)
    player = g.node(unreal.MaterialExpressionCollectionParameter, -500, collection=collection,
                    parameter_name="PlayerWorldPosition")
    player_xyz = g.mask(player, -300, r=True, g=True, b=True)
    screen = g.node(unreal.MaterialExpressionScreenPosition, -500)
    g.link(world, custom, "Pos")
    g.link(camera, custom, "Cam")
    g.link(player_xyz, custom, "Player")
    g.link(screen, custom, "Pixel", "PixelPosition")
    g.link(g.scalar("OcclusionRadius", WALL_PARAMS["OcclusionRadius"], -300), custom, "Radius")
    g.link(g.scalar("OcclusionFalloff", WALL_PARAMS["OcclusionFalloff"], -300), custom, "Falloff")
    g.link(g.scalar("OcclusionMargin", WALL_PARAMS["OcclusionMargin"], -300), custom, "Margin")
    mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("Built %s/%s" % (MATERIAL_PATH, WALL_NAME))


def build_floor_material():
    texture = eal.load_asset(FLOOR_TEXTURE)
    if texture is None:
        raise RuntimeError("Missing %s (run setup_level_style.py)" % FLOOR_TEXTURE)
    material = get_or_create_material(FLOOR_NAME)
    g = Graph(material)
    world = g.node(unreal.MaterialExpressionWorldPosition, -1400)
    world_xy = g.mask(world, -1200, r=True, g=True)
    tile = g.scalar("TileWorldSize", FLOOR_TILE_WORLD_SIZE, -1200)
    uv = g.op(unreal.MaterialExpressionDivide, -1000, world_xy, tile)
    sample = g.node(unreal.MaterialExpressionTextureSample, -800, texture=texture)
    g.link(uv, sample, "UVs")
    color = g.vector("Color", unreal.LinearColor(0.5, 0.5, 0.5, 1.0), -800)
    tinted = g.op(unreal.MaterialExpressionMultiply, -500, sample, color, a_out="RGB")
    brightness = g.scalar("Brightness", FLOOR_BRIGHTNESS, -500)
    final_color = g.op(unreal.MaterialExpressionMultiply, -300, tinted, brightness)
    mel.connect_material_property(final_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    g.clay()
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("Built %s/%s" % (MATERIAL_PATH, FLOOR_NAME))


def set_toon_instance():
    instance = eal.load_asset(TOON_INSTANCE)
    if instance is None:
        log("Missing %s (run setup_toon_style.py)" % TOON_INSTANCE)
        return
    for name, value in TOON_OVERRIDES.items():
        mel.set_material_instance_scalar_parameter_value(instance, name, value)
    mel.set_material_instance_vector_parameter_value(instance, "BackgroundColor", BACKGROUND_COLOR)
    mel.update_material_instance(instance)
    eal.save_loaded_asset(instance)


def setup_map():
    unreal.EditorLevelLibrary.load_level(MAP)
    volume = None
    fog = None
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if isinstance(actor, unreal.DirectionalLight):
            actor.set_actor_rotation(SUN_ROTATION, False)
            light = actor.get_component_by_class(unreal.DirectionalLightComponent)
            light.set_editor_property("intensity", SUN_INTENSITY)
            light.set_light_color(SUN_COLOR)
            light.set_editor_property("cast_shadows", True)
            light.set_editor_property("cast_dynamic_shadows", True)
            light.set_editor_property("contact_shadow_length", CONTACT_SHADOW_LENGTH)
            log("Sun: %s" % actor.get_actor_label())
        elif isinstance(actor, unreal.SkyLight):
            sky = actor.get_component_by_class(unreal.SkyLightComponent)
            sky.set_editor_property("real_time_capture", False)
            sky.set_editor_property("intensity", SKY_INTENSITY)
            sky.set_light_color(SKY_COLOR)
            sky.set_editor_property("lower_hemisphere_is_black", False)
            sky.set_editor_property("lower_hemisphere_color", SKY_LOWER_HEMISPHERE)
            sky.set_editor_property("cast_shadows", True)
            log("Sky light: %s" % actor.get_actor_label())
        elif isinstance(actor, unreal.ExponentialHeightFog):
            fog = actor
        elif volume is None and isinstance(actor, unreal.PostProcessVolume):
            volume = actor
    if volume is None:
        raise RuntimeError("L_Dungeon has no PostProcessVolume: run fix_dungeon_lighting.py first")

    if fog is not None:
        fog_component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        fog_component.set_editor_property("fog_density", FOG_DENSITY)
        fog_component.set_editor_property("fog_inscattering_luminance", FOG_COLOR)
        fog_component.set_editor_property("start_distance", FOG_START)

    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    # Manual exposure replaces the old min = max brightness lock.
    for name in ("auto_exposure_min_brightness", "auto_exposure_max_brightness"):
        settings.set_editor_property("override_" + name, False)
    for name, value in POST_PROCESS.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)
    unreal.EditorLevelLibrary.save_current_level()
    log("L_Dungeon lighting and post process set")


def main():
    collection = build_collection()
    build_wall_material(collection)
    build_floor_material()
    set_toon_instance()
    setup_map()
    log("Done")


if __name__ == "__main__":
    main()
