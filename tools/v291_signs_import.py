"""WORLD v2.9.1: town boards from the author's design (E-17a entry, E-18a exit made by tools/v291_sign_exit.ps1).
Imports WORLD/zasoby/tablice/Testowice-E-17a.png and -E-18a.png to /Game/World/Signs/T_Sign_Entry / T_Sign_Exit and
makes M_Sign (texture parameter Tex -> base colour, roughness 0.5). Run: tools/make_content.ps1 -Script v291_signs_import.py"""
import os
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(HERE, "zasoby", "tablice")
DST = "/Game/World/Signs"


def log(*a):
    unreal.log("WORLDCONTENT " + " ".join(str(x) for x in a))


tasks = []
for f, name in (("Testowice-E-17a.png", "T_Sign_Entry"), ("Testowice-E-18a.png", "T_Sign_Exit")):
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f)
    t.destination_path = DST
    t.destination_name = name
    t.automated = True
    t.replace_existing = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    log("imported", t.get_editor_property("imported_object_paths"))

mp = DST + "/M_Sign"
if eal.does_asset_exist(mp):
    eal.delete_asset(mp)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Sign", DST, unreal.Material, unreal.MaterialFactoryNew())
tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
tex.set_editor_property("parameter_name", "Tex")
tex.set_editor_property("texture", eal.load_asset(DST + "/T_Sign_Entry"))
mel.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 250)
r.set_editor_property("r", 0.5)
mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat)
eal.save_asset(mp)
log("material", mp)
