"""WORLD v2.3: M_WorldToy gets a per-instance tint: BaseColor = Color * PerInstanceCustomData3Vector(index 0, default 1,1,1).
Instanced diorama parts set their own grey/tint (AWorldDiorama Put tone); other meshes get the default 1 (no change).
Run: tools/make_content.ps1 -Script v23_toy_tint.py (idempotent: skips when the node is already there)."""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
PATH = "/Game/World/Materials/M_WorldToy"


def log(*a):
    unreal.log("WORLDCONTENT " + " ".join(str(x) for x in a))


mat = eal.load_asset(PATH)
col = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
log("base colour input", col)
if col is not None and col.get_class().get_name() == "MaterialExpressionMultiply":
    log("tint already there")
else:
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -500, -200)
    tint.set_editor_property("data_index", 0)
    log("props", [p for p in dir(tint) if "default" in p.lower() or "const" in p.lower()])
    tint.set_editor_property("const_default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, -50)
    mel.connect_material_expressions(col, "", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(PATH, only_if_is_dirty=False)
    log("tint added")
log("DONE")
