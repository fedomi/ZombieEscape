"""
Last Descent - asset setup for phases 5 and 6.

Creates (idempotent, existing assets are refreshed):
  * The ten passive items          /Game/Items/Data/DA_Item_* (obsolete ones are deleted)
  * Weapon rarity                  /Game/Weapons/Data/DA_Weapon_* (Flamethrower and ToxicRifle are rare)
  * Pause input action + mappings  /Game/Core/Input/IA_Pause (Escape, P, gamepad Start)
  * Procedural sound effects       SourceArt/Audio/Generated/*.wav -> /Game/Audio/SFX
  * Menu music (procedural drone)  /Game/Audio/Music/MUS_Menu
  * Niagara effects                /Game/Art/FX/NS_* (copies of the engine's Niagara templates)
  * Hit flash overlay material     /Game/Art/FX/M_HitFlash
  * Feedback data asset            /Game/Core/DA_GameFeedback (sounds, music, FX)
  * Main menu map                  /Game/Levels/L_MainMenu
  * Recoil values on the weapon Data Assets

Requires the C++ module compiled. Run in the editor (Tools > Execute Python Script) or headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_phase56_assets.py"
Pass "items" after the script path to refresh only the passive items and weapon rarity.
"""

import math
import os
import random
import struct
import sys
import wave

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
GENERATED_AUDIO_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Audio", "Generated")

ITEM_PATH = "/Game/Items/Data"
INPUT_PATH = "/Game/Core/Input"
SFX_PATH = "/Game/Audio/SFX"
MUSIC_PATH = "/Game/Audio/Music"
FX_PATH = "/Game/Art/FX"
FEEDBACK_ASSET = "/Game/Core/DA_GameFeedback"
MENU_MAP = "/Game/Levels/L_MainMenu"
REPLACE_MENU_MAP = False

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[LD Phase56] " + msg)


def warn(msg):
    unreal.log_warning("[LD Phase56] " + msg)


def data_asset(name, path, cls):
    full = path + "/" + name
    if eal.does_asset_exist(full):
        return eal.load_asset(full)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, path, cls, factory)


# ---------------------------------------------------------------------------
# Passive items (list from the design document, see TASKS.md)
# ---------------------------------------------------------------------------

def modifier(stat, op, value):
    m = unreal.StatModifier()
    m.set_editor_property("stat", stat)
    m.set_editor_property("operation", op)
    m.set_editor_property("value", value)
    return m


S = unreal.PlayerStat
ADD = unreal.StatModifierOp.ADD
PCT = unreal.StatModifierOp.ADD_PERCENT

# key, name, description, modifiers, heal on pickup, price, color.
# Extra max health always comes filled, so the vest needs no heal_on_pickup.
ITEMS = [
    ("RunnerBoots", "Botas de corredor", "+15% velocidad de movimiento.",
     [modifier(S.MOVE_SPEED, PCT, 0.15)], 0, 12, (0.2, 0.7, 1.0)),
    ("TacticalVest", "Chaleco tactico", "+25 de vida maxima.",
     [modifier(S.MAX_HEALTH, ADD, 25.0)], 0, 15, (0.3, 0.35, 0.45)),
    ("ExtendedMag", "Cargador ampliado", "+50% de municion maxima.",
     [modifier(S.MAX_AMMO, PCT, 0.5)], 0, 14, (0.5, 0.45, 0.25)),
    ("LightTrigger", "Gatillo ligero", "+20% cadencia de disparo.",
     [modifier(S.FIRE_RATE, PCT, 0.2)], 0, 18, (1.0, 0.85, 0.2)),
    ("Scope", "Mira telescopica", "+30% alcance.",
     [modifier(S.RANGE, PCT, 0.3)], 0, 14, (0.2, 0.9, 0.6)),
    ("HollowPoints", "Balas huecas", "+25% de dano con todas las armas.",
     [modifier(S.DAMAGE, PCT, 0.25)], 0, 22, (0.85, 0.3, 0.1)),
    ("ExperimentalVaccine", "Vacuna experimental", "Inmunidad al veneno.",
     [modifier(S.POISON_IMMUNITY, ADD, 1.0)], 0, 16, (0.4, 1.0, 0.8)),
    ("ScrapMagnet", "Iman de chatarra", "Atrae la municion y las monedas cercanas.",
     [modifier(S.MAGNET_RADIUS, ADD, 600.0)], 0, 15, (0.7, 0.7, 0.75)),
    ("Adrenaline", "Adrenalina", "Recuperas 25 de vida al matar a un jefe.",
     [modifier(S.LIFE_ON_BOSS_KILL, ADD, 25.0)], 0, 20, (0.9, 0.1, 0.4)),
    ("LuckyPlate", "Placa de la suerte", "Las armas raras salen el doble.",
     [modifier(S.RARE_WEAPON_CHANCE, PCT, 1.0)], 0, 15, (0.3, 1.0, 0.3)),
]

# Items of the provisional design that are no longer in the game.
OBSOLETE_ITEMS = ["RunningShoes", "KevlarVest", "Bandages", "HairTrigger", "GasCan", "AmmoBelt", "LuckyCharm"]

RARE_WEAPONS = ["Flamethrower", "ToxicRifle"]
ALL_WEAPONS = ["Pistol", "Shotgun", "Bat", "Flamethrower", "ToxicRifle"]


def setup_items():
    for key, name, desc, mods, heal, price, color in ITEMS:
        asset = data_asset("DA_Item_" + key, ITEM_PATH, unreal.PassiveItemData)
        asset.set_editor_property("display_name", name)
        asset.set_editor_property("description", desc)
        asset.set_editor_property("modifiers", mods)
        asset.set_editor_property("bonus_hit_effects", [])
        asset.set_editor_property("heal_on_pickup", heal)
        asset.set_editor_property("price", price)
        asset.set_editor_property("color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
        eal.save_loaded_asset(asset)
    for key in OBSOLETE_ITEMS:
        path = ITEM_PATH + "/DA_Item_" + key
        if eal.does_asset_exist(path):
            if eal.delete_asset(path):
                log("Deleted obsolete item " + path)
            else:
                warn("Could not delete " + path)
    log("Passive items: %d" % len(ITEMS))


def setup_weapon_rarity():
    for name in ALL_WEAPONS:
        path = "/Game/Weapons/Data/DA_Weapon_" + name
        if eal.does_asset_exist(path):
            asset = eal.load_asset(path)
            rarity = unreal.WeaponRarity.RARE if name in RARE_WEAPONS else unreal.WeaponRarity.COMMON
            asset.set_editor_property("rarity", rarity)
            eal.save_loaded_asset(asset)
    log("Rare weapons: " + ", ".join(RARE_WEAPONS))


def setup_weapon_recoil():
    for name, recoil in (("Pistol", 1.0), ("Shotgun", 2.2), ("Bat", 0.5), ("Flamethrower", 0.25), ("ToxicRifle", 0.9)):
        path = "/Game/Weapons/Data/DA_Weapon_" + name
        if eal.does_asset_exist(path):
            asset = eal.load_asset(path)
            asset.set_editor_property("recoil_strength", recoil)
            eal.save_loaded_asset(asset)


# ---------------------------------------------------------------------------
# Pause input
# ---------------------------------------------------------------------------

def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


def setup_pause_input():
    path = INPUT_PATH + "/IA_Pause"
    if eal.does_asset_exist(path):
        action = eal.load_asset(path)
    else:
        action = asset_tools.create_asset("IA_Pause", INPUT_PATH, unreal.InputAction, unreal.InputAction_Factory())
    action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    action.set_editor_property("trigger_when_paused", True)
    eal.save_loaded_asset(action)

    imc = eal.load_asset(INPUT_PATH + "/IMC_Default")
    mappings = list(imc.get_editor_property("mappings"))
    existing = set()
    for m in mappings:
        if m.get_editor_property("action") == action:
            existing.add(m.get_editor_property("key").export_text())
    for key_name in ("Escape", "P", "Gamepad_Special_Right"):
        if key_name in existing:
            continue
        mapping = unreal.EnhancedActionKeyMapping()
        mapping.set_editor_property("action", action)
        mapping.set_editor_property("key", make_key(key_name))
        mappings.append(mapping)
    imc.set_editor_property("mappings", mappings)
    eal.save_loaded_asset(imc)
    log("IA_Pause mapped")


# ---------------------------------------------------------------------------
# Procedural audio
# ---------------------------------------------------------------------------

RATE = 22050


def env(t, attack, decay):
    if t < attack:
        return t / max(attack, 1e-6)
    return math.exp(-(t - attack) / max(decay, 1e-6))


def lowpass(samples, alpha):
    out, y = [], 0.0
    for s in samples:
        y += alpha * (s - y)
        out.append(y)
    return out


def tone(freq_fn, duration, wave_fn=math.sin, amp_fn=lambda t: 1.0):
    out, phase = [], 0.0
    for i in range(int(duration * RATE)):
        t = i / RATE
        phase += 2.0 * math.pi * freq_fn(t) / RATE
        out.append(wave_fn(phase) * amp_fn(t))
    return out


def noise(duration, amp_fn=lambda t: 1.0, seed=1):
    rnd = random.Random(seed)
    return [rnd.uniform(-1.0, 1.0) * amp_fn(i / RATE) for i in range(int(duration * RATE))]


def mix(*tracks):
    length = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(length)]


def square(phase):
    return 1.0 if math.sin(phase) >= 0 else -1.0


def saw(phase):
    return 2.0 * ((phase / (2.0 * math.pi)) % 1.0) - 1.0


def notes(freqs, note_len, wave_fn=math.sin, decay=0.15):
    out = []
    for f in freqs:
        out += tone(lambda t, f=f: f, note_len, wave_fn, lambda t: env(t, 0.005, decay) * 0.6)
    return out


def write_wav(name, samples, peak=0.85):
    os.makedirs(GENERATED_AUDIO_DIR, exist_ok=True)
    biggest = max(1e-6, max(abs(s) for s in samples))
    scale = peak / biggest
    path = os.path.join(GENERATED_AUDIO_DIR, name + ".wav")
    with wave.open(path, "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(RATE)
        handle.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * scale)) * 32767)) for s in samples))
    return path


def build_sounds():
    s = {}
    s["SFX_Shot"] = mix(lowpass(noise(0.18, lambda t: env(t, 0.001, 0.035), 2), 0.5),
                        tone(lambda t: 140 - 300 * t, 0.12, math.sin, lambda t: env(t, 0.001, 0.03) * 0.8))
    s["SFX_Swing"] = lowpass(noise(0.25, lambda t: math.sin(math.pi * t / 0.25) ** 2, 3), 0.12)
    s["SFX_Hit"] = mix(tone(lambda t: 160 - 200 * t, 0.12, math.sin, lambda t: env(t, 0.001, 0.04)),
                       lowpass(noise(0.05, lambda t: env(t, 0.0, 0.01), 4), 0.6))
    s["SFX_EnemyDeath"] = mix(tone(lambda t: 260 * math.exp(-3.0 * t) + 50, 0.6, saw, lambda t: env(t, 0.01, 0.2) * 0.5),
                              lowpass(noise(0.6, lambda t: env(t, 0.01, 0.15) * 0.6, 5), 0.15))
    s["SFX_PlayerHurt"] = mix(tone(lambda t: 220 - 150 * t, 0.25, square, lambda t: env(t, 0.002, 0.08) * 0.4),
                              lowpass(noise(0.2, lambda t: env(t, 0.0, 0.05), 6), 0.4))
    s["SFX_Pickup"] = notes([660, 990], 0.07)
    s["SFX_Coin"] = notes([1320, 1760], 0.06, square, 0.08)
    s["SFX_Purchase"] = notes([523, 659, 784, 1047], 0.07, square, 0.1)
    s["SFX_Denied"] = tone(lambda t: 110, 0.25, square, lambda t: env(t, 0.005, 0.12) * 0.5)
    s["SFX_DoorClose"] = mix(tone(lambda t: 70 - 30 * t, 0.45, math.sin, lambda t: env(t, 0.002, 0.12)),
                             lowpass(noise(0.4, lambda t: env(t, 0.0, 0.08), 7), 0.08))
    s["SFX_DoorOpen"] = lowpass(noise(0.5, lambda t: math.sin(math.pi * t / 0.5) * 0.8, 8), 0.05)
    s["SFX_BossRoar"] = mix(tone(lambda t: 70 + 15 * math.sin(2 * math.pi * 7 * t), 1.2, saw, lambda t: env(t, 0.15, 0.5) * 0.6),
                            lowpass(noise(1.2, lambda t: env(t, 0.1, 0.4) * 0.5, 9), 0.1))
    s["SFX_LevelComplete"] = notes([392, 523, 659, 784, 1047], 0.12, square, 0.2)
    s["SFX_UIClick"] = tone(lambda t: 1100, 0.035, math.sin, lambda t: env(t, 0.001, 0.01))

    # Menu music: a slow A-minor drone that loops seamlessly (16 s, whole number of beats of every partial).
    duration = 16.0
    chord = [110.0, 130.81, 164.81, 220.0]
    track = []
    for i in range(int(duration * RATE)):
        t = i / RATE
        swell = 0.6 + 0.4 * math.sin(2 * math.pi * t / duration)
        v = sum(math.sin(2 * math.pi * f * t + k) * (0.5 / (k + 1)) for k, f in enumerate(chord))
        v += 0.15 * math.sin(2 * math.pi * 55.0 * t) * (0.5 + 0.5 * math.sin(2 * math.pi * t / 4.0))
        track.append(v * swell)
    s["MUS_Menu"] = track
    return s


def import_sound(file_path, dest_path, looping=False):
    name = os.path.splitext(os.path.basename(file_path))[0]
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", file_path)
    task.set_editor_property("destination_path", dest_path)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    sound = eal.load_asset(dest_path + "/" + name)
    if sound is None:
        warn("Import failed: " + file_path)
        return None
    sound.set_editor_property("looping", looping)
    eal.save_loaded_asset(sound)
    return sound


def setup_audio():
    sounds = {}
    for name, samples in build_sounds().items():
        path = write_wav(name, samples)
        is_music = name.startswith("MUS_")
        sounds[name] = import_sound(path, MUSIC_PATH if is_music else SFX_PATH, looping=is_music)
    log("Generated %d sounds" % len(sounds))

    game_music = eal.load_asset("/Game/StarterContent/Audio/Starter_Music01")
    if game_music is not None:
        game_music.set_editor_property("looping", True)
        eal.save_loaded_asset(game_music)
    explosion = eal.load_asset("/Game/StarterContent/Audio/Explosion_Cue")
    return sounds, game_music, explosion


# ---------------------------------------------------------------------------
# Effects
# ---------------------------------------------------------------------------

NIAGARA_TEMPLATES = "/Niagara/DefaultAssets/Templates/Systems/"


def duplicate_niagara(template, name):
    dest = FX_PATH + "/" + name
    if eal.does_asset_exist(dest):
        return eal.load_asset(dest)
    # Plugin content is not always in the asset registry of a commandlet: load it directly.
    source = unreal.load_asset(NIAGARA_TEMPLATES + template + "." + template)
    if source is None:
        warn("Niagara template missing: " + NIAGARA_TEMPLATES + template)
        return None
    asset = asset_tools.duplicate_asset(name, FX_PATH, source)
    if asset is not None:
        eal.save_loaded_asset(asset)
    return asset


def setup_hit_flash_material():
    path = FX_PATH + "/M_HitFlash"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    material = asset_tools.create_asset("M_HitFlash", FX_PATH, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = mel.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, 0)
    color.set_editor_property("constant", unreal.LinearColor(1.5, 1.4, 1.3, 1.0))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    return material


def setup_effects():
    effects = {
        unreal.FeedbackEffect.HIT: duplicate_niagara("DirectionalBurst", "NS_Hit"),
        unreal.FeedbackEffect.DEATH: duplicate_niagara("RadialBurst", "NS_Death"),
        unreal.FeedbackEffect.EXPLOSION: duplicate_niagara("SimpleExplosion", "NS_Explosion"),
        unreal.FeedbackEffect.POISON: duplicate_niagara("RadialBurst", "NS_Poison"),
        unreal.FeedbackEffect.PICKUP: duplicate_niagara("DirectionalBurst", "NS_Pickup"),
    }
    log("Niagara effects: %d" % len([e for e in effects.values() if e]))
    return {k: v for k, v in effects.items() if v is not None}, setup_hit_flash_material()


# ---------------------------------------------------------------------------
# Feedback data asset
# ---------------------------------------------------------------------------

def setup_feedback(sounds, game_music, explosion, effects, flash):
    F = unreal.FeedbackSound
    mapping = {
        F.SHOT: "SFX_Shot", F.SWING: "SFX_Swing", F.HIT: "SFX_Hit", F.ENEMY_DEATH: "SFX_EnemyDeath",
        F.PLAYER_HURT: "SFX_PlayerHurt", F.PICKUP: "SFX_Pickup", F.COIN: "SFX_Coin", F.PURCHASE: "SFX_Purchase",
        F.DENIED: "SFX_Denied", F.DOOR_CLOSE: "SFX_DoorClose", F.DOOR_OPEN: "SFX_DoorOpen",
        F.BOSS_ROAR: "SFX_BossRoar", F.LEVEL_COMPLETE: "SFX_LevelComplete", F.UI_CLICK: "SFX_UIClick",
    }
    sound_map = {key: sounds[name] for key, name in mapping.items() if sounds.get(name)}
    if explosion is not None:
        sound_map[F.EXPLOSION] = explosion

    asset = data_asset("DA_GameFeedback", "/Game/Core", unreal.GameFeedbackData)
    asset.set_editor_property("sounds", sound_map)
    asset.set_editor_property("game_music", game_music)
    asset.set_editor_property("menu_music", sounds.get("MUS_Menu"))
    asset.set_editor_property("effects", effects)
    asset.set_editor_property("hit_flash_material", flash)
    eal.save_loaded_asset(asset)
    log("DA_GameFeedback: %d sounds, %d effects" % (len(sound_map), len(effects)))


# ---------------------------------------------------------------------------
# Main menu map
# ---------------------------------------------------------------------------

def setup_menu_map():
    if eal.does_asset_exist(MENU_MAP) and not REPLACE_MENU_MAP:
        log("L_MainMenu already exists")
        return
    if not unreal.EditorLevelLibrary.new_level(MENU_MAP):
        warn("Could not create " + MENU_MAP)
        return
    world = unreal.EditorLevelLibrary.get_editor_world()
    settings = world.get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.MainMenuGameMode.static_class())
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    sun = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(-8, 30, 0))
    sun.light_component.set_editor_property("light_color", unreal.Color(255, 90, 60, 255))
    unreal.EditorLevelLibrary.save_current_level()
    log("Created " + MENU_MAP)


def main():
    setup_items()
    setup_weapon_rarity()
    if "items" in sys.argv[1:]:
        log("Done (items only)")
        return
    setup_weapon_recoil()
    setup_pause_input()
    sounds, game_music, explosion = setup_audio()
    effects, flash = setup_effects()
    setup_feedback(sounds, game_music, explosion, effects, flash)
    setup_menu_map()
    log("Done")


main()
