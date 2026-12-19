"""WORLD v2.6: the toy car body may be read by the game (CPU access) so the car can be dented (a procedural copy of
the body whose vertices are pushed in on impacts). Run: tools/make_content.ps1 -Script v26_cpu_access.py"""
import unreal

for p in ["/Game/World/Toys/SM_ToyCarBody"]:
    sm = unreal.EditorAssetLibrary.load_asset(p)
    sm.set_editor_property("allow_cpu_access", True)
    unreal.EditorAssetLibrary.save_loaded_asset(sm)
    unreal.log("WORLDCONTENT cpu access %s %s" % (p, sm.get_editor_property("allow_cpu_access")))
unreal.log("WORLDCONTENT DONE")
