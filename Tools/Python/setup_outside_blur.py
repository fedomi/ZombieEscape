"""
Last Descent - blur of what lies outside the current room on the open-air levels (1: forest, 2: cemetery).

Creates /Game/Art/PostProcess/M_PP_OutsideBlur (post process, after tonemapping). A pixel is blurred when its visible
surface is in custom stencil "Stencil": the rooms put the ground around them, the back row of their edge and the
instanced scenery outside in that stencil (ADungeonRoom::MarkAsOutside). The custom depth must match the scene depth,
so whatever stands in front of the outside (the edge row, the player, enemies, pickups) stays sharp; the HUD is drawn
after post-processing. The blur is a 32-tap disc of radius "Radius" pixels at 1080p, mixed with "Tint" by "TintAmount".
ADungeonGenerator adds an instance to the player camera on open-air levels and sets the parameters
(Dungeon|OutsideBlur). Needs r.CustomDepth=3 (custom stencil), already set for the status tints.

Rebuilt from scratch on every run (the generator loads it by soft path). Headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_outside_blur.py"
"""

import unreal

PP_PATH = "/Game/Art/PostProcess"
MATERIAL_NAME = "M_PP_OutsideBlur"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

BLUR_HLSL = r"""
float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float3 Center = CenterColor;
// Outside: the custom stencil says so and the custom-depth surface is the one we see (nothing sharp in front).
bool bOutside = abs(StencilIn - StencilValue) < 0.5 && CustomDepthIn <= SceneDepthIn * 1.002 + 2.0;
if (!bOutside)
{
    return Center;
}
float PixelScale = View.ViewSizeAndInvSize.y / 1080.0;
float2 Step = InvSize * Radius * PixelScale;
float3 Sum = Center;
const int Taps = 32;
for (int i = 1; i <= Taps; ++i)
{
    float T = (float)i / Taps;
    float Angle = i * 2.39996323;
    Sum += SceneTextureLookup(UV + float2(cos(Angle), sin(Angle)) * sqrt(T) * Step, PPI_PostProcessInput0, true).rgb;
}
float3 Blurred = Sum / (Taps + 1);
return lerp(Blurred, Tint, TintAmount);
"""


def main():
    path = "%s/%s" % (PP_PATH, MATERIAL_NAME)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    material = asset_tools.create_asset(MATERIAL_NAME, PP_PATH, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    location = getattr(unreal.BlendableLocation, "BL_SCENE_COLOR_AFTER_TONEMAPPING", None) or \
        getattr(unreal.BlendableLocation, "BL_AFTER_TONEMAPPING")
    material.set_editor_property("blendable_location", location)

    def node(cls, x, y, **props):
        expression = mel.create_material_expression(material, cls, x, y)
        for name, value in props.items():
            expression.set_editor_property(name, value)
        return expression

    def scene(texture_id, y):
        return node(unreal.MaterialExpressionSceneTexture, -900, y, scene_texture_id=texture_id)

    def scalar(name, value, y):
        return node(unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=value)

    stencil = scene(unreal.SceneTextureId.PPI_CUSTOM_STENCIL, -300)
    custom_depth = scene(unreal.SceneTextureId.PPI_CUSTOM_DEPTH, -150)
    scene_depth = scene(unreal.SceneTextureId.PPI_SCENE_DEPTH, 0)
    post_input = scene(unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, 150)
    stencil_value = scalar("Stencil", 4.0, 300)
    radius = scalar("Radius", 12.0, 400)
    tint = node(unreal.MaterialExpressionVectorParameter, -900, 500, parameter_name="Tint",
                default_value=unreal.LinearColor(0.049, 0.107, 0.181, 1.0))
    tint_amount = scalar("TintAmount", 0.2, 650)

    def mask(source, y, rgb=False):
        m = node(unreal.MaterialExpressionComponentMask, -650, y, r=True, g=rgb, b=rgb, a=False)
        mel.connect_material_expressions(source, "Color", m, "")
        return m

    custom = node(unreal.MaterialExpressionCustom, -300, 0, code=BLUR_HLSL,
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="OutsideBlur")
    names = ["CenterColor", "StencilIn", "CustomDepthIn", "SceneDepthIn", "InvSize", "StencilValue", "Radius", "Tint", "TintAmount"]
    inputs = []
    for name in names:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)

    tint_rgb = node(unreal.MaterialExpressionComponentMask, -650, 500, r=True, g=True, b=True, a=False)
    mel.connect_material_expressions(tint, "", tint_rgb, "")
    links = [
        (mask(post_input, 150, rgb=True), "", "CenterColor"),
        (mask(stencil, -300), "", "StencilIn"),
        (mask(custom_depth, -150), "", "CustomDepthIn"),
        (mask(scene_depth, 0), "", "SceneDepthIn"),
        (post_input, "InvSize", "InvSize"),
        (stencil_value, "", "StencilValue"),
        (radius, "", "Radius"),
        (tint_rgb, "", "Tint"),
        (tint_amount, "", "TintAmount"),
    ]
    for source, output, input_name in links:
        if not mel.connect_material_expressions(source, output, custom, input_name):
            raise RuntimeError("Could not connect %s" % input_name)
    mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    unreal.log("[LD OutsideBlur] %s built" % path)


main()
