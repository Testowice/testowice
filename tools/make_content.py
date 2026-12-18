"""WORLD content made by script (run by tools/make_content.ps1, UE 5.9 commandlet).
Output: /Game/World/Materials/M_WorldToy (matte toy material, params Color, Roughness)
        /Game/World/Maps/Diorama (map with AWorldDiorama + AWorldLighting)
Existing assets are kept (never overwritten)."""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()


def log(*a):
    unreal.log("WORLDCONTENT " + " ".join(str(x) for x in a))


def make_material():
    path = "/Game/World/Materials/M_WorldToy"
    if eal.does_asset_exist(path):
        log("material exists", path)
        return
    mat = at.create_asset("M_WorldToy", "/Game/World/Materials", unreal.Material, unreal.MaterialFactoryNew())
    col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.8, 1.0))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 250)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.7)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 400)
    spec.set_editor_property("r", 0.3)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("material", path)


def make_map():
    path = "/Game/World/Maps/Diorama"
    if eal.does_asset_exist(path):
        log("map exists", path)
        return
    at.create_asset("Diorama", "/Game/World/Maps", unreal.World, unreal.WorldFactory())
    eal.save_asset(path, only_if_is_dirty=False)
    world = unreal.EditorLoadingAndSavingUtils.load_map(path)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    d = eas.spawn_actor_from_class(unreal.WorldDiorama, unreal.Vector(0, 0, 0))
    l = eas.spawn_actor_from_class(unreal.WorldLighting, unreal.Vector(0, 0, 0))
    log("spawned", d, l)
    unreal.EditorLoadingAndSavingUtils.save_map(world, path)
    log("map", path)


make_material()
make_map()
log("DONE")
