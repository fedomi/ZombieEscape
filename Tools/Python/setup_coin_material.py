"""
Last Descent - glowing coin material.

Creates /Game/Art/Materials/M_CoinGlow: unlit, emissive = "Color" vector parameter. ACoinPickup tints it bright
yellow on the coin slot and dark orange on the star slot, so the embossed star reads by colour, not lighting.
Being unlit it has no G-buffer colour, so the toon post-process (M_PP_Toon) leaves it untouched and the coins
keep their full, flat brightness over the rooms.

Only created when missing: ACoinPickup's class default keeps it loaded, and rebuilding a loaded material's
graph from a commandlet asserts. Delete the asset to rebuild it. Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_coin_material.py"
"""

import unreal

MATERIAL_PATH = "/Game/Art/Materials"
MATERIAL_NAME = "M_CoinGlow"
DEFAULT_COLOR = unreal.LinearColor(1.5, 1.2, 0.0, 1.0)
# Lit coin material from an earlier attempt: the toon bands could not separate the star facets at ~20 px.
OBSOLETE_MATERIALS = ["/Game/Art/Materials/M_CoinLit"]

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def main():
    path = "%s/%s" % (MATERIAL_PATH, MATERIAL_NAME)
    for obsolete in OBSOLETE_MATERIALS:
        if eal.does_asset_exist(obsolete) and eal.delete_asset(obsolete):
            unreal.log_warning("[LD Coin] Deleted %s" % obsolete)
    if eal.does_asset_exist(path):
        unreal.log_warning("[LD Coin] %s already exists" % path)
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        MATERIAL_NAME, MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", DEFAULT_COLOR)
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    unreal.log_warning("[LD Coin] Created %s" % path)


if __name__ == "__main__":
    main()
