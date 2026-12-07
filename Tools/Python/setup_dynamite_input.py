"""
Last Descent - input for the dynamite.

Creates /Game/Core/Input/IA_PlaceDynamite (bool) and changes IMC_Default:
    IA_PlaceDynamite  Q, Gamepad_LeftTrigger        (AZombieEscapeCharacter::PlaceDynamite)
    IA_SwitchWeapon   Tab, mouse wheel up and down, Gamepad_LeftShoulder (Q is no longer mapped to it)
Every other mapping is kept. Safe to run again. setup_project_assets.py builds the same mappings from scratch.

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_dynamite_input.py"
or in the open editor:
    python Tools/Python/ue_remote.py --file Tools/Python/setup_dynamite_input.py
"""

import unreal

INPUT_PATH = "/Game/Core/Input"
SWITCH_WEAPON_KEYS = ["Tab", "MouseScrollUp", "MouseScrollDown", "Gamepad_LeftShoulder"]
PLACE_DYNAMITE_KEYS = ["Q", "Gamepad_LeftTrigger"]

eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log_warning("[LD Dynamite] " + message)


def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


def key_name(mapping):
    return mapping.get_editor_property("key").export_text()


def main():
    path = INPUT_PATH + "/IA_PlaceDynamite"
    if eal.does_asset_exist(path):
        place_action = eal.load_asset(path)
    else:
        place_action = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "IA_PlaceDynamite", INPUT_PATH, unreal.InputAction, unreal.InputAction_Factory())
        log("Created %s" % path)
    place_action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    eal.save_loaded_asset(place_action)

    switch_action = eal.load_asset(INPUT_PATH + "/IA_SwitchWeapon")
    imc = eal.load_asset(INPUT_PATH + "/IMC_Default")
    if switch_action is None or imc is None:
        raise RuntimeError("IA_SwitchWeapon or IMC_Default missing: run setup_project_assets.py first")

    # Drop the old mappings of both actions and add the new ones, keeping the rest in order.
    kept = [m for m in imc.get_editor_property("mappings")
            if m.get_editor_property("action") not in (switch_action, place_action)]
    added = []
    for action, keys in ((switch_action, SWITCH_WEAPON_KEYS), (place_action, PLACE_DYNAMITE_KEYS)):
        for name in keys:
            mapping = unreal.EnhancedActionKeyMapping()
            mapping.set_editor_property("action", action)
            mapping.set_editor_property("key", make_key(name))
            added.append(mapping)
    imc.set_editor_property("mappings", kept + added)
    eal.save_loaded_asset(imc)

    for mapping in imc.get_editor_property("mappings"):
        action = mapping.get_editor_property("action")
        if action in (switch_action, place_action):
            log("%s -> %s" % (action.get_name(), key_name(mapping)))
    log("IMC_Default: %d mappings" % len(imc.get_editor_property("mappings")))


if __name__ == "__main__":
    main()
