"""v1.1: M_WorldToy is used on instanced meshes (AWorldDiorama ISMs): set the usage flag, recompile, save."""
import unreal
path = "/Game/World/Materials/M_WorldToy"
mat = unreal.EditorAssetLibrary.load_asset(path)
mat.set_editor_property("used_with_instanced_static_meshes", True)
unreal.MaterialEditingLibrary.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
unreal.log("WORLDCONTENT flags set " + path)
