"""WORLD v2.5: M_WorldToy can glow (lit windows, street lamps, car lamps):
   Emissive = EmissiveColor * (Glow + PerInstanceCustomData[3] * NightGlow)
EmissiveColor (vector, default black), Glow (scalar, default 0: car lamps set it), NightGlow (scalar, default 0: the
diorama's glass material sets it at night; instances with custom data 3 = 1 light up, 0 stay dark).
Run: tools/make_content.ps1 -Script v25_toy_glow.py (idempotent: skips when emissive is already connected)."""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
PATH = "/Game/World/Materials/M_WorldToy"


def log(*a):
    unreal.log("WORLDCONTENT " + " ".join(str(x) for x in a))


mat = eal.load_asset(PATH)
if mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR) is not None:
    log("glow already there")
else:
    col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 500)
    col.set_editor_property("parameter_name", "EmissiveColor")
    col.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 1))
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 650)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    night = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 750)
    night.set_editor_property("parameter_name", "NightGlow")
    night.set_editor_property("default_value", 0.0)
    cd = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -700, 850)
    cd.set_editor_property("data_index", 3)
    try:
        cd.set_editor_property("const_default_value", 0.0)
    except Exception as e:
        log("cd default", e)
    m1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 800)
    mel.connect_material_expressions(cd, "", m1, "A")
    mel.connect_material_expressions(night, "", m1, "B")
    add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -350, 700)
    mel.connect_material_expressions(glow, "", add, "A")
    mel.connect_material_expressions(m1, "", add, "B")
    m2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 550)
    mel.connect_material_expressions(col, "", m2, "A")
    mel.connect_material_expressions(add, "", m2, "B")
    mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(PATH, only_if_is_dirty=False)
    log("glow added")
log("DONE")
