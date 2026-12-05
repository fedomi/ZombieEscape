"""
Last Descent - creates /Game/Player/BP_Player, a Blueprint child of AZombieEscapeCharacter.

The game mode spawns BP_Player when it exists, so camera (CameraBoom: Target Arm Length, rotation,
Target Offset), movement, health, starting weapon and player model can be tuned in the editor
without compiling C++. Idempotent: an existing BP_Player is left untouched.
"""

import unreal

PATH = "/Game/Player"
NAME = "BP_Player"


def main():
    eal = unreal.EditorAssetLibrary
    if eal.does_asset_exist(PATH + "/" + NAME):
        unreal.log_warning("[LD BP_Player] already exists, left untouched")
        return

    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.ZombieEscapeCharacter)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Blueprint, factory)
    if blueprint is None:
        unreal.log_error("[LD BP_Player] could not create the Blueprint")
        return
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    eal.save_loaded_asset(blueprint)
    unreal.log_warning("[LD BP_Player] created " + PATH + "/" + NAME)


main()
