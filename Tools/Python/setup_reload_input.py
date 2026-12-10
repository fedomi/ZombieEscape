"""
Last Descent - input for reloading.

Creates /Game/Core/Input/IA_Reload (bool) and maps it in IMC_Default:
    IA_Reload  R, Gamepad_Special_Left        (AZombieEscapeCharacter::OnReload)
R is also IA_Restart, which only acts on the death/victory screen, when the player can no longer reload.
Every other mapping is kept. Safe to run again. setup_project_assets.py builds the same mappings from scratch.

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_reload_input.py"
or in the open editor:
    python Tools/Python/ue_remote.py --file Tools/Python/setup_reload_input.py
"""

import unreal

INPUT_PATH = "/Game/Core/Input"
RELOAD_KEYS = ["R", "Gamepad_Special_Left"]

eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log_warning("[LD Reload] " + message)


def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


def main():
    path = INPUT_PATH + "/IA_Reload"
    if eal.does_asset_exist(path):
        action = eal.load_asset(path)
    else:
        action = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "IA_Reload", INPUT_PATH, unreal.InputAction, unreal.InputAction_Factory())
        log("Created %s" % path)
    action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    # Both R actions (reload, restart) must fire: neither may swallow the key.
    action.set_editor_property("consume_input", False)
    eal.save_loaded_asset(action)
    restart = eal.load_asset(INPUT_PATH + "/IA_Restart")
    if restart is not None:
        restart.set_editor_property("consume_input", False)
        eal.save_loaded_asset(restart)

    imc = eal.load_asset(INPUT_PATH + "/IMC_Default")
    if imc is None:
        raise RuntimeError("IMC_Default missing: run setup_project_assets.py first")

    kept = [m for m in imc.get_editor_property("mappings") if m.get_editor_property("action") != action]
    added = []
    for name in RELOAD_KEYS:
        mapping = unreal.EnhancedActionKeyMapping()
        mapping.set_editor_property("action", action)
        mapping.set_editor_property("key", make_key(name))
        added.append(mapping)
    imc.set_editor_property("mappings", kept + added)
    eal.save_loaded_asset(imc)

    for mapping in imc.get_editor_property("mappings"):
        log("%s -> %s" % (mapping.get_editor_property("action").get_name(), mapping.get_editor_property("key").export_text()))


if __name__ == "__main__":
    main()
