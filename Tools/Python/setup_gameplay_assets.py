"""
Last Descent - gameplay asset setup (phases 2-4).

Creates:
  * Weapon Data Assets in /Game/Weapons/Data (pistol, shotgun, bat, flamethrower, toxic rifle).
    Firearms have a magazine (magazine_size, reload with R); max_ammo is the reserve outside it.
  * The dungeon map /Game/Levels/L_Dungeon (DungeonGenerator, PlayerStart, lights).

Requires the C++ module to be compiled first (UWeaponData, ADungeonGenerator...).

Run it from the editor (Tools > Execute Python Script) or headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_gameplay_assets.py"

Idempotent: existing weapon assets get their values refreshed; the map is only created if missing
(set REPLACE_MAP = True to rebuild it).
"""

import os

import unreal

REPLACE_MAP = False

WEAPON_PATH = "/Game/Weapons/Data"
MAP_PATH = "/Game/Levels/L_Dungeon"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[LD Gameplay] " + msg)


def warn(msg):
    unreal.log_warning("[LD Gameplay] " + msg)


# ---------------------------------------------------------------------------
# Weapons
# ---------------------------------------------------------------------------

def effect(effect_class, duration, magnitude, chance=1.0):
    spec = unreal.StatusEffectSpec()
    spec.set_editor_property("effect_class", effect_class.static_class())
    spec.set_editor_property("duration", duration)
    spec.set_editor_property("magnitude", magnitude)
    spec.set_editor_property("chance", chance)
    return spec


# Values are a first pass: final balance is a phase 6 task (see "Pendientes" in Docs/TDD-00.md).
WEAPONS = [
    {
        "name": "DA_Weapon_Pistol",
        "display_name": "Revolver",
        "fire_mode": unreal.WeaponFireMode.PROJECTILE,
        "damage": 12.0, "fire_rate": 4.0, "range": 1200.0,
        "projectile_speed": 1800.0, "projectile_radius": 10.0,
        "infinite_ammo": True, "max_ammo": 1,
        "magazine_size": 8, "reload_time": 1.0,
        "can_drop": False,
        # One-handed: the player raises the arm while firing it.
        "raise_arm_when_firing": True,
        "color": unreal.LinearColor(1.0, 0.85, 0.3, 1.0),
        # Real mesh (POLYGON Explorer revolver) assigned by setup_player_explorer.py: keep its scale at 1.
        "mesh_scale": unreal.Vector(1.0, 1.0, 1.0),
        "effects": [],
    },
    {
        "name": "DA_Weapon_Shotgun",
        "display_name": "Escopeta",
        "fire_mode": unreal.WeaponFireMode.TRACE,
        "damage": 9.0, "fire_rate": 1.1, "range": 750.0,
        "pellets_per_shot": 7, "spread_angle": 30.0,
        "max_ammo": 30,
        "magazine_size": 6, "reload_time": 1.6,
        # Bump: pushed harder the closer the zombie (2.5x at the muzzle, 0.3x at max range).
        "knockback_scales_with_distance": True,
        "point_blank_knockback_multiplier": 2.5, "max_range_knockback_multiplier": 0.3,
        "color": unreal.LinearColor(0.9, 0.5, 0.2, 1.0),
        "mesh_scale": unreal.Vector(0.8, 0.8, 0.8),  # Blender model (setup_item_meshes.py)
        "effects": [lambda: effect(unreal.KnockbackStatusEffect, 0.0, 450.0)],
    },
    {
        "name": "DA_Weapon_Bat",
        "display_name": "Bate",
        "fire_mode": unreal.WeaponFireMode.MELEE,
        "damage": 30.0, "fire_rate": 1.8, "range": 190.0,
        "melee_arc_angle": 110.0,
        "infinite_ammo": True, "max_ammo": 1,
        "color": unreal.LinearColor(0.6, 0.4, 0.2, 1.0),
        "mesh_scale": unreal.Vector(1.0, 1.0, 1.0),  # Blender model (setup_item_meshes.py)
        "effects": [lambda: effect(unreal.KnockbackStatusEffect, 0.0, 750.0)],
    },
    {
        "name": "DA_Weapon_Flamethrower",
        "display_name": "Lanzallamas",
        "fire_mode": unreal.WeaponFireMode.PROJECTILE,
        "damage": 4.0, "fire_rate": 12.0, "range": 550.0,
        "projectile_speed": 900.0, "projectile_radius": 22.0, "spread_angle": 14.0,
        "max_ammo": 150,
        "magazine_size": 50, "reload_time": 2.0,
        "color": unreal.LinearColor(1.0, 0.35, 0.05, 1.0),
        "mesh_scale": unreal.Vector(1.0, 1.0, 1.0),  # Blender model (setup_item_meshes.py)
        "effects": [lambda: effect(unreal.BurnStatusEffect, 3.0, 6.0, 0.5)],
    },
    {
        "name": "DA_Weapon_ToxicRifle",
        "display_name": "Rifle toxico",
        "fire_mode": unreal.WeaponFireMode.TRACE,
        "damage": 14.0, "fire_rate": 3.0, "range": 1500.0, "spread_angle": 3.0,
        "max_ammo": 45,
        "magazine_size": 15, "reload_time": 1.5,
        "color": unreal.LinearColor(0.4, 1.0, 0.2, 1.0),
        "mesh_scale": unreal.Vector(0.8, 0.8, 0.8),  # Blender model (setup_item_meshes.py)
        "effects": [lambda: effect(unreal.PoisonStatusEffect, 4.0, 4.0)],
    },
]


def setup_weapons():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.WeaponData)

    for spec in WEAPONS:
        full = WEAPON_PATH + "/" + spec["name"]
        if eal.does_asset_exist(full):
            asset = eal.load_asset(full)
            created = False
        else:
            asset = asset_tools.create_asset(spec["name"], WEAPON_PATH, unreal.WeaponData, factory)
            created = True
        if asset is None:
            warn("Could not create " + full)
            continue

        for key, value in spec.items():
            if key in ("name", "effects"):
                continue
            asset.set_editor_property(key, value)
        asset.set_editor_property("status_effects", [make() for make in spec["effects"]])

        eal.save_loaded_asset(asset)
        log("%s %s" % ("Created" if created else "Updated", spec["name"]))


# ---------------------------------------------------------------------------
# Dungeon map
# ---------------------------------------------------------------------------

def spawn(actor_class, location, rotation=None):
    rotation = rotation or unreal.Rotator(0.0, 0.0, 0.0)
    return unreal.EditorLevelLibrary.spawn_actor_from_class(actor_class, location, rotation)


def setup_dungeon_map():
    if eal.does_asset_exist(MAP_PATH) and not REPLACE_MAP:
        log("L_Dungeon already exists (set REPLACE_MAP = True to rebuild it)")
        return

    if not unreal.EditorLevelLibrary.new_level(MAP_PATH):
        warn("Could not create " + MAP_PATH)
        return

    generator = spawn(unreal.DungeonGenerator, unreal.Vector(0.0, 0.0, 0.0))
    generator.set_actor_label("DungeonGenerator")

    # The start room is centred on the generator; its floor top is at Z = 0.
    player_start = spawn(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 120.0))
    player_start.set_actor_label("PlayerStart")

    sun = spawn(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 2000.0), unreal.Rotator(-20.0, -55.0, 0.0))
    sun.set_actor_label("Sun")
    sun.light_component.set_editor_property("intensity", 4.0)
    sun.light_component.set_editor_property("light_color", unreal.Color(255, 228, 200, 255))

    sky_light = spawn(unreal.SkyLight, unreal.Vector(0.0, 0.0, 1500.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_editor_property("intensity", 1.0)

    atmosphere = spawn(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    atmosphere.set_actor_label("SkyAtmosphere")

    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, -500.0))
    fog.set_actor_label("HeightFog")

    # Locked exposure (as in the TopDown template): without it auto-exposure washes the dungeon out.
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from fix_dungeon_lighting import apply_fixed_exposure
    post = spawn(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    post.set_actor_label("PostProcess_FixedExposure")
    apply_fixed_exposure(post)

    unreal.EditorLevelLibrary.save_current_level()
    log("Created " + MAP_PATH)


def main():
    setup_weapons()
    setup_dungeon_map()
    log("Done")


main()
