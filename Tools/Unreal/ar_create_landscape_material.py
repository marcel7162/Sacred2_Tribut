"""
Unreal Editor Python (Tools > Execute Python Script):
creates /Game/World/Materials/M_AR_Landscape, a layer-blend landscape material whose layer
names match the weightmaps written by Tools/WorldGen/generate_region.py.

Each layer gets a color parameter (<Layer>Color) and a roughness so the landscape reads
correctly immediately. Artists later replace the colors with texture sets inside the same
layer slots without touching the painted / imported weights.
"""
import unreal

LAYERS = {
    # name: (base color, roughness)
    "Grass": ((0.20, 0.33, 0.09), 0.90),
    "Meadow": ((0.34, 0.40, 0.12), 0.90),
    "ForestFloor": ((0.10, 0.14, 0.06), 0.95),
    "Rock": ((0.30, 0.28, 0.26), 0.80),
    "Snow": ((0.90, 0.92, 0.95), 0.55),
    "Sand": ((0.55, 0.48, 0.33), 0.85),
    "Mud": ((0.18, 0.13, 0.08), 0.60),
    "Road": ((0.33, 0.25, 0.16), 0.95),
}
PACKAGE = "/Game/World/Materials"
NAME = "M_AR_Landscape"

mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

path = f"{PACKAGE}/{NAME}"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    material = unreal.EditorAssetLibrary.load_asset(path)
    mel.delete_all_material_expressions(material)
else:
    material = asset_tools.create_asset(NAME, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())


def make_blend(x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionLandscapeLayerBlend, x, y)
    inputs = []
    for layer in LAYERS:
        entry = unreal.LayerBlendInput()
        entry.set_editor_property("layer_name", layer)
        entry.set_editor_property("blend_type", unreal.LandscapeLayerBlendType.LB_WEIGHT_BLEND)
        inputs.append(entry)
    node.set_editor_property("layers", inputs)
    return node


color_blend = make_blend(-300, 0)
rough_blend = make_blend(-300, 600)

for i, (layer, (color, roughness)) in enumerate(LAYERS.items()):
    color_param = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -800, i * 140)
    color_param.set_editor_property("parameter_name", f"{layer}Color")
    color_param.set_editor_property("default_value", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    mel.connect_material_expressions(color_param, "", color_blend, f"Layer {layer}")

    rough_param = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -800, 1300 + i * 90)
    rough_param.set_editor_property("parameter_name", f"{layer}Roughness")
    rough_param.set_editor_property("default_value", roughness)
    mel.connect_material_expressions(rough_param, "", rough_blend, f"Layer {layer}")

mel.connect_material_property(color_blend, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(rough_blend, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(material)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log(f"[AR] Created {path} with layers: {', '.join(LAYERS)}")
