"""WORLD v2.5.1: imports robocze/v251_work/world_cockpit.glb (tools/v251_cockpit_blender.py) -> /Game/World/Cockpit/SM_Kit*, and makes M_WorldGlass (translucent) if missing.
Run: tools/make_content.ps1 -Script v251_import.py. Replaces the folder each time. Every slot gets M_WorldToy (the game
puts its own instances on the slots by name). Collision: complex as simple (walk on the footbridge, bump into fences)."""
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
GLB = os.path.join(os.path.dirname(os.path.dirname(HERE)), "robocze", "v251_work", "world_cockpit.glb")
DEST = "/Game/World/Cockpit"
eal = unreal.EditorAssetLibrary


def log(*a):
    unreal.log("WORLDCONTENT " + " ".join(str(x) for x in a))


def main():
    if eal.does_directory_exist(DEST):
        eal.delete_directory(DEST)
    p = unreal.InterchangeGenericAssetsPipeline()
    mp = p.get_editor_property("mesh_pipeline")
    mp.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    mp.set_editor_property("build_nanite", False)
    for k, v in (("import_collision", False), ("generate_lightmap_u_vs", False)):
        try:
            mp.set_editor_property(k, v)
        except Exception as e:
            log("mesh_pipeline no", k, e)
    matp = p.get_editor_property("material_pipeline")
    no = [n for n in dir(unreal.InterchangeMaterialImportOption) if n.isupper() and n.startswith("DO_NOT")]
    if no:
        matp.set_editor_property("material_import", getattr(unreal.InterchangeMaterialImportOption, no[0]))
    t = unreal.AssetImportTask()
    t.filename = GLB
    t.destination_path = DEST
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.options = p
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    toy = eal.load_asset("/Game/World/Materials/M_WorldToy")
    for a in eal.list_assets(DEST, recursive=True, include_folder=False):
        if eal.find_asset_data(a).asset_class_path.asset_name != "StaticMesh":
            continue
        name = a.split("/")[-1].split(".")[0]
        while name.startswith("SM_"):
            name = name[3:]
        new = DEST + "/SM_" + name
        if a.split(".")[0] != new:
            eal.rename_asset(a, new)
    for a in eal.list_assets(DEST, recursive=True, include_folder=False):
        if eal.find_asset_data(a).asset_class_path.asset_name != "StaticMesh":
            continue
        sm = eal.load_asset(a)
        mats = sm.get_editor_property("static_materials")
        for m in mats:
            m.set_editor_property("material_interface", toy)
        sm.set_editor_property("static_materials", mats)
        try:
            bs = sm.get_editor_property("body_setup")
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        except Exception as e:
            log("collision", a, e)
        eal.save_asset(a, only_if_is_dirty=False)
        b = sm.get_bounding_box()
        log("mesh", a, [str(m.get_editor_property("material_slot_name")) for m in mats],
            "min %.0f %.0f %.0f max %.0f %.0f %.0f" % (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z))
    log("DONE")


def glass():
    path = "/Game/World/Materials/M_WorldGlass"
    if eal.does_asset_exist(path):
        log("glass exists")
        return
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_WorldGlass", "/Game/World/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    try:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    except Exception as e:
        log("glass lighting mode", e)
    col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, -100)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.72, 0.82, 0.88, 1))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    op = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 100)
    op.set_editor_property("parameter_name", "Opacity")
    op.set_editor_property("default_value", 0.16)
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 200)
    r.set_editor_property("r", 0.05)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    sp = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 300)
    sp.set_editor_property("r", 1.0)
    mel.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(m)
    eal.save_asset(path, only_if_is_dirty=False)
    log("glass made")


glass()
main()
