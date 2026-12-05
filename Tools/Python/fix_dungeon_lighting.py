"""
Last Descent - fixed exposure for /Game/Levels/L_Dungeon.

Without a post-process volume, auto-exposure adapts to the dark dungeon and over-brightens it (washed-out
colours, visible lighting noise). Like the TopDown template map, an unbound PostProcessVolume locks the
exposure (min = max brightness). Idempotent: reuses the volume if it already exists.

Run headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/fix_dungeon_lighting.py"
"""

import unreal

MAP = "/Game/Levels/L_Dungeon"
EXPOSURE_EV100 = 0.0  # Same value as TopDownMap.


def apply_fixed_exposure(volume):
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", EXPOSURE_EV100)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", EXPOSURE_EV100)
    volume.set_editor_property("settings", settings)


def main():
    unreal.EditorLevelLibrary.load_level(MAP)
    volume = None
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if isinstance(actor, unreal.PostProcessVolume):
            volume = actor
            break
    if volume is None:
        volume = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        volume.set_actor_label("PostProcess_FixedExposure")
    apply_fixed_exposure(volume)
    unreal.EditorLevelLibrary.save_current_level()
    unreal.log_warning("[LD Lighting] L_Dungeon exposure locked at EV100 %.1f" % EXPOSURE_EV100)


if __name__ == "__main__":
    main()
