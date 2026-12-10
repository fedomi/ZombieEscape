"""
Last Descent - UI textures.

Imports into /Game/UI/Textures (re-imported every run):
    T_MenuBackground_1..4   main menu backgrounds (one at random per game launch), cut from the concept sheet
                            by Tools/Textures/split_menu_backgrounds.py
    T_Icon_<Name>           HUD icons (health, coins, keys, dynamite, ammo, weapon, boss, level, item, reload,
                            male, female) rendered from the POLYGON Icons pack: BakeHudIcons console command, then
                            Tools/Textures/finish_ui_icons.py
All as UI textures: no mipmaps, UI LOD group, uncompressed UserInterface2D (keeps the icon's alpha edges clean).

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_ui_textures.py"
"""

import glob
import os

import unreal

PROJECT_DIR = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DEST = "/Game/UI/Textures"
SOURCES = [os.path.join(PROJECT_DIR, "SourceArt", "MenuBackgrounds", "T_MenuBackground_%d.png" % i) for i in range(1, 5)]
SOURCES += sorted(glob.glob(os.path.join(PROJECT_DIR, "SourceArt", "UI", "Icons", "T_Icon_*.png")))

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log_warning("[LD UI] " + message)


def import_texture(source):
    name = os.path.splitext(os.path.basename(source))[0]
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("factory", unreal.TextureFactory())  # Legacy importer: synchronous.
    asset_tools.import_asset_tasks([task])
    texture = eal.load_asset("%s/%s" % (DEST, name))
    if texture is None:
        raise RuntimeError("Import failed: " + source)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    eal.save_loaded_asset(texture)
    log("Imported %s/%s" % (DEST, name))


def main():
    for source in SOURCES:
        import_texture(source)


if __name__ == "__main__":
    main()
