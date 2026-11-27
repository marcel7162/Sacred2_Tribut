"""
Unreal Editor Python (Tools > Execute Python Script):
creates /Game/World/Materials/M_AR_Landscape, a layer-blend landscape material whose layer
names match the weightmaps written by Tools/WorldGen/generate_region.py.

If the textures from ar_import_assets.py exist (/Game/AR/Textures/T_<Layer>_D/_N/_ORM), every layer is
textured (color, normal, roughness, AO) with a second, larger tiling blended in with distance to
hide repetition. Otherwise each layer gets a flat color parameter so the landscape still reads correctly.
"""
import unreal

LAYERS = {
    # name: (fallback color, fallback roughness, tile size in cm)
    "Grass": ((0.20, 0.33, 0.09), 0.90, 400.0),
    "Meadow": ((0.34, 0.40, 0.12), 0.90, 400.0),
    "ForestFloor": ((0.10, 0.14, 0.06), 0.95, 350.0),
    "Rock": ((0.30, 0.28, 0.26), 0.80, 700.0),
    "Snow": ((0.90, 0.92, 0.95), 0.55, 600.0),
    "Sand": ((0.55, 0.48, 0.33), 0.85, 300.0),
    "Mud": ((0.18, 0.13, 0.08), 0.60, 350.0),
    "Road": ((0.33, 0.25, 0.16), 0.95, 400.0),
}
PACKAGE = "/Game/World/Materials"
NAME = "M_AR_Landscape"
TEX = "/Game/AR/Textures"

mel = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

path = f"{PACKAGE}/{NAME}"
if assets.does_asset_exist(path):
    material = assets.load_asset(path)
    mel.delete_all_material_expressions(material)
else:
    material = asset_tools.create_asset(NAME, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())


def expr(cls, x, y, **props):
    node = mel.create_material_expression(material, cls, x, y)
    for k, v in props.items():
        node.set_editor_property(k, v)
    return node


def make_blend(x, y):
    node = expr(unreal.MaterialExpressionLandscapeLayerBlend, x, y)
    inputs = []
    for layer in LAYERS:
        entry = unreal.LayerBlendInput()
        entry.set_editor_property("layer_name", layer)
        entry.set_editor_property("blend_type", unreal.LandscapeLayerBlendType.LB_WEIGHT_BLEND)
        inputs.append(entry)
    node.set_editor_property("layers", inputs)
    return node


textured = all(assets.does_asset_exist(f"{TEX}/T_{layer}_D") for layer in LAYERS)
color_blend = make_blend(-300, 0)
normal_blend = make_blend(-300, 500)
orm_blend = make_blend(-300, 1000)

if textured:
    # Distance blend factor for the macro (large) tiling: 0 near the camera, 1 far away.
    cam = expr(unreal.MaterialExpressionCameraPositionWS, -3000, -400)
    wp = expr(unreal.MaterialExpressionWorldPosition, -3000, -300)
    dist = expr(unreal.MaterialExpressionDistance, -2800, -350)
    mel.connect_material_expressions(cam, "", dist, "A")
    mel.connect_material_expressions(wp, "", dist, "B")
    far = expr(unreal.MaterialExpressionDivide, -2600, -350)
    mel.connect_material_expressions(dist, "", far, "A")
    far_c = expr(unreal.MaterialExpressionConstant, -2800, -250, r=6000.0)
    mel.connect_material_expressions(far_c, "", far, "B")
    far_sat = expr(unreal.MaterialExpressionSaturate, -2450, -350)
    mel.connect_material_expressions(far, "", far_sat, "")

for i, (layer, (color, roughness, tile)) in enumerate(LAYERS.items()):
    y = i * 360
    if textured:
        near_uv = expr(unreal.MaterialExpressionLandscapeLayerCoords, -2200, y, mapping_scale=tile / 100.0)
        far_uv = expr(unreal.MaterialExpressionLandscapeLayerCoords, -2200, y + 100, mapping_scale=tile * 4.0 / 100.0)
        samples = {}
        for kind, sampler in (("D", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                              ("N", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                              ("ORM", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)):
            tex = assets.load_asset(f"{TEX}/T_{layer}_{kind}")
            near = expr(unreal.MaterialExpressionTextureSample, -1900, y + len(samples) * 100, texture=tex, sampler_type=sampler,
                        sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
            mel.connect_material_expressions(near_uv, "", near, "UVs")
            if kind == "N":
                samples[kind] = near
                continue
            farS = expr(unreal.MaterialExpressionTextureSample, -1900, y + len(samples) * 100 + 50, texture=tex, sampler_type=sampler,
                        sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
            mel.connect_material_expressions(far_uv, "", farS, "UVs")
            mix = expr(unreal.MaterialExpressionLinearInterpolate, -1600, y + len(samples) * 100)
            mel.connect_material_expressions(near, "RGB", mix, "A")
            mel.connect_material_expressions(farS, "RGB", mix, "B")
            mel.connect_material_expressions(far_sat, "", mix, "Alpha")
            samples[kind] = mix
        mel.connect_material_expressions(samples["D"], "", color_blend, f"Layer {layer}")
        mel.connect_material_expressions(samples["N"], "RGB", normal_blend, f"Layer {layer}")
        mel.connect_material_expressions(samples["ORM"], "", orm_blend, f"Layer {layer}")
    else:
        color_param = expr(unreal.MaterialExpressionVectorParameter, -800, y, parameter_name=f"{layer}Color",
                           default_value=unreal.LinearColor(color[0], color[1], color[2], 1.0))
        mel.connect_material_expressions(color_param, "", color_blend, f"Layer {layer}")
        flat_n = expr(unreal.MaterialExpressionConstant3Vector, -800, y + 120, constant=unreal.LinearColor(0, 0, 1, 1))
        mel.connect_material_expressions(flat_n, "", normal_blend, f"Layer {layer}")
        orm_c = expr(unreal.MaterialExpressionConstant3Vector, -800, y + 240, constant=unreal.LinearColor(1, roughness, 0, 1))
        mel.connect_material_expressions(orm_c, "", orm_blend, f"Layer {layer}")

mel.connect_material_property(color_blend, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(normal_blend, "", unreal.MaterialProperty.MP_NORMAL)
for channel, prop in (("R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION), ("G", unreal.MaterialProperty.MP_ROUGHNESS)):
    mask = expr(unreal.MaterialExpressionComponentMask, 0, 1000 + 100 * (channel == "G"), r=channel == "R", g=channel == "G", b=False, a=False)
    mel.connect_material_expressions(orm_blend, "", mask, "")
    mel.connect_material_property(mask, "", prop)

mel.recompile_material(material)
assets.save_asset(path)
unreal.log(f"[AR] {path}: {'textured' if textured else 'flat-color'} layers {', '.join(LAYERS)}")
