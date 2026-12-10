"""
Last Descent - asset setup script (Phase 0).

Creates the Enhanced Input assets and imports the POLYGON Generic source pack
(textures, master material, one material instance per FBX slot, static meshes).

Run it from the editor (Tools > Execute Python Script) or headless:
    UnrealEditor-Cmd.exe ZombieEscape.uproject -run=pythonscript -script="<abs path>/setup_project_assets.py"

It is idempotent: existing assets are kept unless REPLACE_EXISTING is True.
"""

import os
import re

import unreal

REPLACE_EXISTING = False

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
GENERIC_SRC = os.path.join(PROJECT_DIR, "SourceArt", "Synty", "POLYGON_Generic_SourceFiles_v3")

INPUT_PATH = "/Game/Core/Input"
GENERIC_ROOT = "/Game/Art/Synty/Generic"
GENERIC_TEX = GENERIC_ROOT + "/Textures"
GENERIC_MAT = GENERIC_ROOT + "/Materials"
GENERIC_MESH = GENERIC_ROOT + "/Meshes"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[LD Setup] " + msg)


def warn(msg):
    unreal.log_warning("[LD Setup] " + msg)


def asset_exists(path):
    return eal.does_asset_exist(path)


def load_or_create(name, package_path, asset_class, factory):
    full = package_path + "/" + name
    if asset_exists(full):
        if not REPLACE_EXISTING:
            return eal.load_asset(full), False
        eal.delete_asset(full)
    return asset_tools.create_asset(name, package_path, asset_class, factory), True


# ---------------------------------------------------------------------------
# Enhanced Input
# ---------------------------------------------------------------------------

def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


def swizzle(outer):
    mod = unreal.new_object(unreal.InputModifierSwizzleAxis, outer=outer)
    mod.set_editor_property("order", unreal.InputAxisSwizzle.YXZ)
    return mod


def negate(outer):
    return unreal.new_object(unreal.InputModifierNegate, outer=outer)


def dead_zone(outer):
    # Default radial dead zone (0.2). Its thresholds are EditInstanceOnly, so they can't be set here.
    return unreal.new_object(unreal.InputModifierDeadZone, outer=outer)


def setup_input():
    actions_spec = [
        ("IA_Move", unreal.InputActionValueType.AXIS2D),
        ("IA_Aim", unreal.InputActionValueType.AXIS2D),
        ("IA_Fire", unreal.InputActionValueType.BOOLEAN),
        ("IA_SwitchWeapon", unreal.InputActionValueType.BOOLEAN),
        ("IA_Interact", unreal.InputActionValueType.BOOLEAN),
        ("IA_PlaceDynamite", unreal.InputActionValueType.BOOLEAN),
        ("IA_Reload", unreal.InputActionValueType.BOOLEAN),
        ("IA_Restart", unreal.InputActionValueType.BOOLEAN),
    ]
    actions = {}
    for name, value_type in actions_spec:
        action, created = load_or_create(name, INPUT_PATH, unreal.InputAction, unreal.InputAction_Factory())
        action.set_editor_property("value_type", value_type)
        eal.save_loaded_asset(action)
        actions[name] = action
        log("%s %s" % ("Created" if created else "Updated", name))

    imc, created = load_or_create("IMC_Default", INPUT_PATH, unreal.InputMappingContext,
                                  unreal.InputMappingContext_Factory())

    mappings = []

    def add(action_name, key_name, modifiers_fn=()):
        mapping = unreal.EnhancedActionKeyMapping()
        mapping.set_editor_property("action", actions[action_name])
        mapping.set_editor_property("key", make_key(key_name))
        mapping.set_editor_property("modifiers", [fn(imc) for fn in modifiers_fn])
        mappings.append(mapping)

    # 2D convention for Move and Aim: X = screen right, Y = screen up.
    for action_name, up, down, left, right in (
            ("IA_Move", "W", "S", "A", "D"),
            ("IA_Aim", "Up", "Down", "Left", "Right"),
            ("IA_Aim", "Gamepad_FaceButton_Top", "Gamepad_FaceButton_Bottom",
             "Gamepad_FaceButton_Left", "Gamepad_FaceButton_Right")):
        add(action_name, up, (swizzle,))
        add(action_name, down, (swizzle, negate))
        add(action_name, left, (negate,))
        add(action_name, right)

    add("IA_Move", "Gamepad_Left2D", (dead_zone,))
    add("IA_Aim", "Gamepad_Right2D", (dead_zone,))

    add("IA_Fire", "SpaceBar")
    add("IA_Fire", "LeftMouseButton")
    add("IA_Fire", "Gamepad_RightTrigger")

    add("IA_SwitchWeapon", "Tab")
    add("IA_SwitchWeapon", "MouseScrollUp")
    add("IA_SwitchWeapon", "MouseScrollDown")
    add("IA_SwitchWeapon", "Gamepad_LeftShoulder")

    add("IA_PlaceDynamite", "Q")
    add("IA_PlaceDynamite", "Gamepad_LeftTrigger")

    add("IA_Interact", "E")
    add("IA_Interact", "Gamepad_RightShoulder")

    add("IA_Reload", "R")
    add("IA_Reload", "Gamepad_Special_Left")

    add("IA_Restart", "R")
    add("IA_Restart", "Enter")
    add("IA_Restart", "Gamepad_Special_Right")

    imc.set_editor_property("mappings", mappings)
    eal.save_loaded_asset(imc)
    log("IMC_Default: %d mappings" % len(mappings))


# ---------------------------------------------------------------------------
# POLYGON Generic import
# ---------------------------------------------------------------------------

def parse_material_list():
    """Returns ({slot: {"albedo"|"emission"|"normal": file}}, {prefab: [slot, ...] in mesh order})."""
    slots = {}
    prefab_slots = {}
    prefab = None
    current = None
    path = os.path.join(GENERIC_SRC, "MaterialList_PolygonGeneric.txt")
    with open(path, "r", encoding="utf-8", errors="ignore") as handle:
        for line in handle:
            line = line.strip()
            match = re.match(r"Prefab Name:\s*(\S+)", line)
            if match:
                prefab = prefab_slots.setdefault(match.group(1), [])
                continue
            match = re.match(r"Slot:\s*(\S+)", line)
            if match:
                current = slots.setdefault(match.group(1), {})
                if prefab is not None:
                    prefab.append(match.group(1))
                continue
            match = re.match(r"(Albedo|Emission|Normal):\s*(\S+)", line)
            if match and current is not None:
                current.setdefault(match.group(1).lower(), match.group(2))
    return slots, prefab_slots


def find_texture_file(file_name):
    for root, _dirs, files in os.walk(os.path.join(GENERIC_SRC, "Textures")):
        if file_name in files:
            return os.path.join(root, file_name)
    return None


def import_texture(file_path):
    base = os.path.splitext(os.path.basename(file_path))[0]
    dest_name = "T_" + base
    full = GENERIC_TEX + "/" + dest_name
    if asset_exists(full) and not REPLACE_EXISTING:
        return eal.load_asset(full)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", file_path)
    task.set_editor_property("destination_path", GENERIC_TEX)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])

    texture = eal.load_asset(full)
    if texture is None:
        warn("Texture import failed: " + file_path)
        return None
    if "normal" in base.lower():
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        texture.set_editor_property("srgb", False)
    eal.save_loaded_asset(texture)
    return texture


def create_master_material():
    material, created = load_or_create("M_Synty_Generic", GENERIC_MAT, unreal.Material, unreal.MaterialFactoryNew())
    if not created:
        return material

    def tex_param(name, default_path, x, y, sampler=None):
        node = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("texture", unreal.load_asset(default_path))
        if sampler is not None:
            node.set_editor_property("sampler_type", sampler)
        return node

    def scalar_param(name, value, x, y):
        node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", value)
        return node

    base = tex_param("BaseColor", "/Engine/EngineResources/DefaultTexture.DefaultTexture", -600, -200)
    mel.connect_material_property(base, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    emissive = tex_param("Emissive", "/Engine/EngineResources/Black.Black", -600, 100)
    strength = scalar_param("EmissiveStrength", 1.0, -600, 350)
    multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 150)
    mel.connect_material_expressions(emissive, "RGB", multiply, "A")
    mel.connect_material_expressions(strength, "", multiply, "B")
    mel.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    normal = tex_param("Normal", "/Engine/EngineMaterials/FlatNormal.FlatNormal", -600, 450,
                       unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)

    roughness = scalar_param("Roughness", 0.85, -300, 400)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("Created M_Synty_Generic")
    return material


def create_slot_instances(master, slots):
    instances = {}
    for slot, maps in sorted(slots.items()):
        name = "MI_" + slot
        mi, created = load_or_create(name, GENERIC_MAT, unreal.MaterialInstanceConstant,
                                     unreal.MaterialInstanceConstantFactoryNew())
        instances[slot] = mi
        mel.set_material_instance_parent(mi, master)
        for param, key in (("BaseColor", "albedo"), ("Emissive", "emission"), ("Normal", "normal")):
            file_name = maps.get(key)
            if not file_name:
                continue
            file_path = find_texture_file(file_name)
            if file_path is None:
                warn("Missing texture %s for slot %s" % (file_name, slot))
                continue
            texture = import_texture(file_path)
            if texture is not None:
                mel.set_material_instance_texture_parameter_value(mi, param, texture)
        eal.save_loaded_asset(mi)
    log("Material instances: %d" % len(instances))
    return instances


def mesh_subfolder(fbx_name, source_dir):
    if os.path.basename(source_dir) == "Base":
        return "Base"
    for prefix, folder in (("SM_Gen_Bld_", "Buildings"), ("SM_Gen_Env_", "Environment"),
                           ("SM_Gen_Prop_", "Props"), ("SM_Gen_Chr_", "CharacterAttachments")):
        if fbx_name.startswith(prefix):
            return folder
    return "Misc"


def import_meshes():
    sources = []
    for sub in ("Models", os.path.join("Models", "Base")):
        directory = os.path.join(GENERIC_SRC, sub)
        for file_name in sorted(os.listdir(directory)):
            # Generic_Characters.fbx bundles ~30 rigged bodies on a Synty skeleton without
            # animations; it is left in SourceArt until a player avatar is chosen.
            if file_name.lower().endswith(".fbx") and file_name != "Generic_Characters.fbx":
                sources.append((directory, file_name))

    tasks = []
    for directory, file_name in sources:
        name = os.path.splitext(file_name)[0]
        dest = GENERIC_MESH + "/" + mesh_subfolder(name, directory)
        if asset_exists(dest + "/" + name) and not REPLACE_EXISTING:
            continue
        options = unreal.FbxImportUI()
        options.set_editor_property("import_mesh", True)
        options.set_editor_property("import_as_skeletal", False)
        options.set_editor_property("import_materials", False)
        options.set_editor_property("import_textures", False)
        options.set_editor_property("import_animations", False)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        sm_data = options.static_mesh_import_data
        sm_data.set_editor_property("combine_meshes", True)
        sm_data.set_editor_property("auto_generate_collision", True)
        sm_data.set_editor_property("generate_lightmap_u_vs", True)
        sm_data.set_editor_property("remove_degenerates", True)

        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(directory, file_name))
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        task.set_editor_property("options", options)
        tasks.append(task)

    log("Importing %d meshes..." % len(tasks))
    batch = 40
    for start in range(0, len(tasks), batch):
        asset_tools.import_asset_tasks(tasks[start:start + batch])
        log("  %d / %d" % (min(start + batch, len(tasks)), len(tasks)))



def assign_materials(instances, prefab_slots):
    """Synty FBX slot names are unreliable, so slots are assigned in the order of the material list."""
    unknown, mismatched = [], []
    for path in eal.list_assets(GENERIC_MESH, recursive=True, include_folder=False):
        mesh = eal.load_asset(path)
        if not isinstance(mesh, unreal.StaticMesh):
            continue
        listed = prefab_slots.get(mesh.get_name())
        if not listed:
            unknown.append(mesh.get_name())
            continue
        count = len(mesh.get_editor_property("static_materials"))
        if count != len(listed) and len(set(listed)) != 1:
            mismatched.append("%s (%d slots, list %d)" % (mesh.get_name(), count, len(listed)))
        for index in range(count):
            slot = listed[min(index, len(listed) - 1)]
            mi = instances.get(slot)
            if mi is not None:
                mesh.set_material(index, mi)
        eal.save_loaded_asset(mesh)
    if unknown:
        warn("Meshes not in material list: " + ", ".join(sorted(unknown)))
    if mismatched:
        warn("Slot count mismatch (check in editor): " + ", ".join(sorted(mismatched)))


def report_scale():
    for path in (GENERIC_MESH + "/Base/SM_Bld_Base_Wall_01", GENERIC_MESH + "/Base/SM_Bld_Base_Floor_01",
                 GENERIC_MESH + "/Base/SM_Bld_Base_Door_01"):
        mesh = eal.load_asset(path)
        if mesh:
            box = mesh.get_bounding_box()
            log("Bounds %s: min=%s max=%s" % (path.split("/")[-1], box.min, box.max))


def setup_generic():
    if not os.path.isdir(GENERIC_SRC):
        warn("Generic source folder not found: " + GENERIC_SRC)
        return
    # UE 5.3 routes PNG/TGA through Interchange (async, ignores destination_name): use the classic importer.
    for fmt in ("PNG", "TGA"):
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.%s 0" % fmt)
    slots, prefab_slots = parse_material_list()
    master = create_master_material()
    instances = create_slot_instances(master, slots)
    # Alternate palettes (Generic_0X_B/C...) for later recolouring.
    for file_name in sorted(os.listdir(os.path.join(GENERIC_SRC, "Textures", "Alts"))):
        import_texture(os.path.join(GENERIC_SRC, "Textures", "Alts", file_name))
    import_meshes()
    assign_materials(instances, prefab_slots)
    report_scale()


def main():
    setup_input()
    setup_generic()
    log("Done")


main()
