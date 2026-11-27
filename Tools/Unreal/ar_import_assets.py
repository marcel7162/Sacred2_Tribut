"""
Unreal Editor Python (Tools > Execute Python Script):
imports the generated source art from SourceArt/ and builds the project materials.

  SourceArt/Textures/T_<Set>_{D,N,ORM}.png  ->  /Game/AR/Textures
  SourceArt/Meshes/<Category>/SM_*.glb      ->  /Game/AR/Meshes/<Category>
  master materials + instances              ->  /Game/AR/Materials

Master materials
  M_AR_Surface       UV mapped (props, trees, weapons, rocks)
  M_AR_Foliage       two-sided, alpha-masked leaf / needle cards
  M_AR_WorldAligned  triplanar in world space (buildings, roads, paving: their boxes are scaled
                     instances, so mesh UVs would stretch)
All expose Tint (vector), and the gameplay code tints per building through it.

Run Tools/AssetGen/textures.py and meshes.py first if SourceArt/ is missing (it is committed).
Safe to re-run: assets are replaced.
"""
import glob
import os

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE = os.path.join(PROJECT, "SourceArt")
TEX_DIR = "/Game/AR/Textures"
MAT_DIR = "/Game/AR/Materials"
MESH_DIR = "/Game/AR/Meshes"

mel = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


# ------------------------------------------------------------------------------------------------
# Import helpers
# ------------------------------------------------------------------------------------------------

def import_files(files, destination):
    tasks = []
    for f in files:
        task = unreal.AssetImportTask()
        task.filename = f
        task.destination_path = destination
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    imported = []
    for t in tasks:
        imported += list(t.imported_object_paths)
    return imported


def import_textures():
    files = sorted(glob.glob(os.path.join(SOURCE, "Textures", "T_*.png")))
    import_files(files, TEX_DIR)
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        tex = assets.load_asset(f"{TEX_DIR}/{name}")
        if tex is None:
            unreal.log_warning(f"[AR] texture {name} missing after import")
            continue
        if name.endswith("_N"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif name.endswith("_ORM"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        else:
            tex.set_editor_property("srgb", True)
        assets.save_loaded_asset(tex)
    unreal.log(f"[AR] imported {len(files)} textures")


def texture(name):
    return assets.load_asset(f"{TEX_DIR}/{name}")


# ------------------------------------------------------------------------------------------------
# Master materials
# ------------------------------------------------------------------------------------------------

def new_material(name):
    path = f"{MAT_DIR}/{name}"
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        mel.delete_all_material_expressions(mat)
        return mat
    return tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y, **props):
    node = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        node.set_editor_property(k, v)
    return node


def texture_param(mat, name, default, sampler, x, y):
    return expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y,
                parameter_name=name, texture=default, sampler_type=sampler)


def build_uv_material(name, foliage):
    mat = new_material(name)
    if foliage:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("opacity_mask_clip_value", 0.4)
    coords = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    scale = expr(mat, unreal.MaterialExpressionScalarParameter, -1200, 120, parameter_name="UVScale", default_value=1.0)
    uv = expr(mat, unreal.MaterialExpressionMultiply, -1000, 40)
    mel.connect_material_expressions(coords, "", uv, "A")
    mel.connect_material_expressions(scale, "", uv, "B")
    base = "Leaves" if foliage else "Planks"
    color = texture_param(mat, "BaseColorMap", texture(f"T_{base}_D"), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -800, -200)
    normal = texture_param(mat, "NormalMap", texture(f"T_{base}_N"), unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -800, 100)
    orm = texture_param(mat, "ORMMap", texture(f"T_{base}_ORM"), unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -800, 400)
    for s in (color, normal, orm):
        mel.connect_material_expressions(uv, "", s, "UVs")
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -600, -350, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    tinted = expr(mat, unreal.MaterialExpressionMultiply, -400, -200)
    mel.connect_material_expressions(color, "RGB", tinted, "A")
    mel.connect_material_expressions(tint, "RGB", tinted, "B")
    mel.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    mel.connect_material_property(orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(orm, "B", unreal.MaterialProperty.MP_METALLIC)
    if foliage:
        mel.connect_material_property(color, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


def build_world_aligned_material():
    """Triplanar mapping: three planar projections of world position, blended by |normal|^4."""
    mat = new_material("M_AR_WorldAligned")
    world = expr(mat, unreal.MaterialExpressionWorldPosition, -2000, 0)
    tile = expr(mat, unreal.MaterialExpressionScalarParameter, -2000, 150, parameter_name="TileSize", default_value=250.0)
    scaled = expr(mat, unreal.MaterialExpressionDivide, -1800, 50)
    mel.connect_material_expressions(world, "", scaled, "A")
    mel.connect_material_expressions(tile, "", scaled, "B")
    planes = {
        "XY": expr(mat, unreal.MaterialExpressionComponentMask, -1600, -200, r=True, g=True, b=False, a=False),
        "XZ": expr(mat, unreal.MaterialExpressionComponentMask, -1600, 0, r=True, g=False, b=True, a=False),
        "YZ": expr(mat, unreal.MaterialExpressionComponentMask, -1600, 200, r=False, g=True, b=True, a=False),
    }
    for p in planes.values():
        mel.connect_material_expressions(scaled, "", p, "")

    # Blend weights w = |n|^4 / sum.
    normal_ws = expr(mat, unreal.MaterialExpressionVertexNormalWS, -2000, 600)
    absn = expr(mat, unreal.MaterialExpressionAbs, -1800, 600)
    mel.connect_material_expressions(normal_ws, "", absn, "")
    sq = expr(mat, unreal.MaterialExpressionMultiply, -1650, 600)
    mel.connect_material_expressions(absn, "", sq, "A")
    mel.connect_material_expressions(absn, "", sq, "B")
    p4 = expr(mat, unreal.MaterialExpressionMultiply, -1500, 600)
    mel.connect_material_expressions(sq, "", p4, "A")
    mel.connect_material_expressions(sq, "", p4, "B")
    ones = expr(mat, unreal.MaterialExpressionConstant3Vector, -1500, 750, constant=unreal.LinearColor(1, 1, 1, 1))
    total = expr(mat, unreal.MaterialExpressionDotProduct, -1350, 700)
    mel.connect_material_expressions(p4, "", total, "A")
    mel.connect_material_expressions(ones, "", total, "B")
    weights = expr(mat, unreal.MaterialExpressionDivide, -1200, 650)
    mel.connect_material_expressions(p4, "", weights, "A")
    mel.connect_material_expressions(total, "", weights, "B")
    w = {}
    for axis, (r, g, b) in {"X": (1, 0, 0), "Y": (0, 1, 0), "Z": (0, 0, 1)}.items():
        mask = expr(mat, unreal.MaterialExpressionComponentMask, -1050, 550 + 100 * len(w), r=bool(r), g=bool(g), b=bool(b), a=False)
        mel.connect_material_expressions(weights, "", mask, "")
        w[axis] = mask
    # Plane facing the X axis uses YZ, facing Y uses XZ, facing Z uses XY.
    plane_for = {"X": "YZ", "Y": "XZ", "Z": "XY"}

    def triplanar(param, default, sampler, y, output):
        tex_obj = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1400, y, parameter_name=param, texture=default)
        acc = None
        for i, axis in enumerate(("X", "Y", "Z")):
            sample = expr(mat, unreal.MaterialExpressionTextureSample, -1100, y + i * 120, sampler_type=sampler)
            mel.connect_material_expressions(tex_obj, "", sample, "Tex")
            mel.connect_material_expressions(planes[plane_for[axis]], "", sample, "UVs")
            weighted = expr(mat, unreal.MaterialExpressionMultiply, -900, y + i * 120)
            mel.connect_material_expressions(sample, output, weighted, "A")
            mel.connect_material_expressions(w[axis], "", weighted, "B")
            if acc is None:
                acc = weighted
            else:
                add = expr(mat, unreal.MaterialExpressionAdd, -750, y + i * 120)
                mel.connect_material_expressions(acc, "", add, "A")
                mel.connect_material_expressions(weighted, "", add, "B")
                acc = add
        return acc

    color = triplanar("BaseColorMap", texture("T_Plaster_D"), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1200, "RGB")
    normal = triplanar("NormalMap", texture("T_Plaster_N"), unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -700, "RGB")
    orm = triplanar("ORMMap", texture("T_Plaster_ORM"), unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -200, "RGB")
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -600, -1400, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    tinted = expr(mat, unreal.MaterialExpressionMultiply, -450, -1250)
    mel.connect_material_expressions(color, "", tinted, "A")
    mel.connect_material_expressions(tint, "RGB", tinted, "B")
    mel.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    for channel, prop in (("R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION), ("G", unreal.MaterialProperty.MP_ROUGHNESS),
                          ("B", unreal.MaterialProperty.MP_METALLIC)):
        m = expr(mat, unreal.MaterialExpressionComponentMask, -450, -100 + 80 * "RGB".index(channel),
                 r=channel == "R", g=channel == "G", b=channel == "B", a=False)
        mel.connect_material_expressions(orm, "", m, "")
        mel.connect_material_property(m, "", prop)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


def build_emissive_material():
    """Glowing cores, gems and runes: GlowColor * EmissiveStrength with a slow pulse."""
    mat = new_material("M_AR_Emissive")
    color = expr(mat, unreal.MaterialExpressionVectorParameter, -800, -100, parameter_name="GlowColor",
                 default_value=unreal.LinearColor(1.0, 0.4, 0.1, 1))
    strength = expr(mat, unreal.MaterialExpressionScalarParameter, -800, 50, parameter_name="EmissiveStrength", default_value=18.0)
    time = expr(mat, unreal.MaterialExpressionTime, -1000, 200)
    speed = expr(mat, unreal.MaterialExpressionScalarParameter, -1000, 300, parameter_name="PulseSpeed", default_value=1.5)
    t = expr(mat, unreal.MaterialExpressionMultiply, -850, 220)
    mel.connect_material_expressions(time, "", t, "A")
    mel.connect_material_expressions(speed, "", t, "B")
    sine = expr(mat, unreal.MaterialExpressionSine, -700, 220)
    mel.connect_material_expressions(t, "", sine, "")
    pulse = expr(mat, unreal.MaterialExpressionLinearInterpolate, -550, 220,
                 const_a=0.75, const_b=1.0)
    mel.connect_material_expressions(sine, "", pulse, "Alpha")
    glow = expr(mat, unreal.MaterialExpressionMultiply, -500, 0)
    mel.connect_material_expressions(color, "RGB", glow, "A")
    mel.connect_material_expressions(strength, "", glow, "B")
    pulsed = expr(mat, unreal.MaterialExpressionMultiply, -350, 80)
    mel.connect_material_expressions(glow, "", pulsed, "A")
    mel.connect_material_expressions(pulse, "", pulsed, "B")
    base = expr(mat, unreal.MaterialExpressionMultiply, -350, -150)
    mel.connect_material_expressions(color, "RGB", base, "A")
    half = expr(mat, unreal.MaterialExpressionConstant, -500, -250, r=0.35)
    mel.connect_material_expressions(half, "", base, "B")
    rough = expr(mat, unreal.MaterialExpressionConstant, -350, 300, r=0.25)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(pulsed, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


ELEMENTS = {
    # element: (glow color, steel tint, trim tint)
    "Fire": ((1.0, 0.35, 0.05), (0.35, 0.3, 0.3), (1.25, 0.95, 0.35)),
    "Ice": ((0.3, 0.75, 1.0), (1.15, 1.2, 1.3), (1.3, 1.35, 1.45)),
    "Poison": ((0.35, 1.0, 0.15), (0.4, 0.45, 0.3), (0.85, 0.65, 0.3)),
    "Arcane": ((0.65, 0.25, 1.0), (0.45, 0.45, 0.6), (1.2, 1.2, 1.35)),
}


def make_emissive_instance(name, parent, color, strength=18.0):
    path = f"{MAT_DIR}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    mel.set_material_instance_vector_parameter_value(mi, "GlowColor", unreal.LinearColor(color[0], color[1], color[2], 1))
    mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", strength)
    assets.save_loaded_asset(mi)
    return mi


def make_instance(name, parent, set_name, tint=(1, 1, 1), scalars=None, world_aligned=False):
    path = f"{MAT_DIR}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    mel.set_material_instance_texture_parameter_value(mi, "BaseColorMap", texture(f"T_{set_name}_D"))
    mel.set_material_instance_texture_parameter_value(mi, "NormalMap", texture(f"T_{set_name}_N"))
    mel.set_material_instance_texture_parameter_value(mi, "ORMMap", texture(f"T_{set_name}_ORM"))
    mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    assets.save_loaded_asset(mi)
    return mi


# ------------------------------------------------------------------------------------------------
# Meshes
# ------------------------------------------------------------------------------------------------

def import_meshes(slot_materials):
    folders = sorted(glob.glob(os.path.join(SOURCE, "Meshes", "*")))
    for folder in folders:
        category = os.path.basename(folder)
        files = sorted(glob.glob(os.path.join(folder, "*.glb")))
        destination = f"{MESH_DIR}/{category}"
        import_files(files, destination)
        for f in files:
            name = os.path.splitext(os.path.basename(f))[0]
            mesh = assets.load_asset(f"{destination}/{name}")
            if not isinstance(mesh, unreal.StaticMesh):
                unreal.log_warning(f"[AR] {name} did not import as a static mesh")
                continue
            static_materials = mesh.get_editor_property("static_materials")
            leaf_sections = []
            for i, sm in enumerate(static_materials):
                slot = str(sm.get_editor_property("material_slot_name"))
                key = slot if slot in slot_materials else next((k for k in sorted(slot_materials, key=len, reverse=True) if slot.startswith(k)), None)
                if key:
                    mesh.set_material(i, slot_materials[key])
                if key in ("MI_Leaves", "MI_Needles"):
                    leaf_sections.append(i)
            # Collision: rocks and trees collide with their real shape (leaf cards excluded),
            # props get a simple box, weapons none.
            body = mesh.get_editor_property("body_setup")
            if category in ("Rocks", "Trees"):
                if body:
                    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                for section in leaf_sections:
                    unreal.EditorStaticMeshLibrary.enable_section_collision(mesh, False, 0, section)
            elif category == "Props":
                unreal.EditorStaticMeshLibrary.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
            elif category == "Foliage":
                for section in leaf_sections:
                    unreal.EditorStaticMeshLibrary.enable_section_collision(mesh, False, 0, section)
            if category == "Rocks":
                nanite = mesh.get_editor_property("nanite_settings")
                nanite.set_editor_property("enabled", True)
                mesh.set_editor_property("nanite_settings", nanite)
            assets.save_loaded_asset(mesh)
        unreal.log(f"[AR] imported {len(files)} meshes into {destination}")


def main():
    if not os.path.isdir(SOURCE):
        unreal.log_error(f"[AR] {SOURCE} not found")
        return
    import_textures()
    surface = build_uv_material("M_AR_Surface", foliage=False)
    foliage = build_uv_material("M_AR_Foliage", foliage=True)
    world = build_world_aligned_material()
    emissive = build_emissive_material()

    slots = {
        "MI_Bark": make_instance("MI_Bark", surface, "Bark", scalars={"UVScale": 1.0}),
        "MI_Leaves": make_instance("MI_Leaves", foliage, "Leaves"),
        "MI_Needles": make_instance("MI_Needles", foliage, "Needles"),
        "MI_Rock": make_instance("MI_Rock", surface, "Rock", scalars={"UVScale": 0.6}),
        "MI_Planks": make_instance("MI_Planks", surface, "Planks"),
        "MI_Timber": make_instance("MI_Timber", surface, "Timber"),
        "MI_Metal": make_instance("MI_Metal", surface, "Metal", scalars={"UVScale": 3.0}),
        "MI_Leather": make_instance("MI_Leather", surface, "Leather", scalars={"UVScale": 4.0}),
        "MI_Cloth": make_instance("MI_Cloth", surface, "Cloth", scalars={"UVScale": 2.0}),
        "MI_Crystal": make_instance("MI_Crystal", surface, "Metal", tint=(0.3, 0.6, 1.4), scalars={"UVScale": 2.0}),
        "MI_Wrap": make_instance("MI_Wrap", surface, "Leather", tint=(0.8, 0.55, 0.45), scalars={"UVScale": 6.0}),
    }
    # Elemental weapon materials: dark/silver steel, gold/silver trim, glowing cores.
    for element, (glow, steel_tint, trim_tint) in ELEMENTS.items():
        slots[f"MI_Steel_{element}"] = make_instance(f"MI_Steel_{element}", surface, "Metal", tint=steel_tint, scalars={"UVScale": 3.0})
        slots[f"MI_Trim_{element}"] = make_instance(f"MI_Trim_{element}", surface, "Metal", tint=trim_tint, scalars={"UVScale": 4.0})
        slots[f"MI_Glow_{element}"] = make_emissive_instance(f"MI_Glow_{element}", emissive, glow)
    # World-aligned instances used by buildings, roads and the market (names referenced from C++).
    make_instance("MI_Plaster", world, "Plaster", scalars={"TileSize": 300.0})
    make_instance("MI_Timber_World", world, "Timber", scalars={"TileSize": 200.0})
    make_instance("MI_RoofTiles", world, "RoofTiles", scalars={"TileSize": 250.0})
    make_instance("MI_Thatch", world, "Thatch", scalars={"TileSize": 300.0})
    make_instance("MI_Rock_World", world, "Rock", scalars={"TileSize": 350.0})
    make_instance("MI_Planks_World", world, "Planks", scalars={"TileSize": 200.0})
    make_instance("MI_Road_World", world, "Road", scalars={"TileSize": 420.0})
    make_instance("MI_Cobblestone_World", world, "Cobblestone", scalars={"TileSize": 250.0})
    make_instance("MI_Cloth_World", world, "Cloth", tint=(0.9, 0.35, 0.25), scalars={"TileSize": 150.0})

    import_meshes(slots)
    unreal.log("[AR] asset import finished. Re-run ar_create_landscape_material.py to use the textures on the landscape.")


main()
