"""WORLD v2.6 debris (Blender 5.2 headless): pre-broken pieces of the breakable town props + loose clay chunks.
   "C:/Program Files/Blender/blender.exe" -b -P tools/v26_debris_blender.py -- WORLD/robocze/v25_work/world_kit.glb WORLD/robocze/v26_work/world_debris.glb
Reads the v2.5 kit (tools/v25_kit_blender.py output) and for KitFence, KitLamp, KitBench, KitPorch, KitRailing:
  - splits the prop into its loose parts (posts, rails, pickets, planks, slabs...),
  - glues tiny parts (< 12 cm) to the nearest bigger part (picket tips, caps, collars),
  - cuts parts longer than 1.1 m in half (closed cut faces), until they are short enough.
Pieces keep the PROP's origin (Kit<Prop>_Pnn): the game puts every piece at the broken instance's transform, so
together they look exactly like the prop, then lets them fly. Plus KitChunk0..3: lumpy clay bits (wall chips).
Material slots keep their kit names (Clay, Glass, Wood, Roof)."""
import sys
import math
import random
import bpy
import bmesh
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = args[0], args[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
for ob in list(bpy.context.scene.objects):
    if ob.type != "MESH":
        bpy.data.objects.remove(ob)
PROPS = ["KitFence", "KitLamp", "KitBench", "KitPorch", "KitRailing"]
for ob in list(bpy.context.scene.objects):
    if ob.name not in PROPS:
        bpy.data.objects.remove(ob)


def apply_all(ob):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def dims(ob):
    vs = [v.co for v in ob.data.vertices]
    mn = Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs)))
    mx = Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
    return mn, mx


def cut_half(ob):
    """cut a piece in two across its longest side (both halves closed); returns the two objects"""
    mn, mx = dims(ob)
    size = mx - mn
    axis = max(range(3), key=lambda i: size[i])
    no = Vector((0, 0, 0)); no[axis] = 1.0
    # a slightly slanted cut reads more like a break
    no[(axis + 1) % 3] = random.uniform(-0.35, 0.35)
    no.normalize()
    co = (mn + mx) * 0.5
    other = ob.copy()
    other.data = ob.data.copy()
    bpy.context.scene.collection.objects.link(other)
    for o, keep_outer in ((ob, False), (other, True)):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        r = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, clear_inner=keep_outer, clear_outer=not keep_outer)
        cut = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if cut:
            bmesh.ops.holes_fill(bm, edges=cut, sides=0)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        bm.to_mesh(o.data)
        bm.free()
    return [ob, other]


random.seed(26)
out_count = {}
for name in PROPS:
    ob = bpy.data.objects[name]
    apply_all(ob)
    # glTF stores flat-shaded faces with their own vertices: weld them back so loose parts = real parts
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0005)
    bm.to_mesh(ob.data)
    bm.free()
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    parts = [o for o in bpy.context.selected_objects]
    # glue tiny parts to the nearest big one
    def big(o):
        mn, mx = dims(o)
        return max(mx - mn) >= 0.12
    bigs = [o for o in parts if big(o)]
    smalls = [o for o in parts if not big(o)]
    for s in smalls:
        smn, smx = dims(s)
        c = (smn + smx) * 0.5
        best = min(bigs, key=lambda o: ((dims(o)[0] + dims(o)[1]) * 0.5 - c).length)
        bpy.ops.object.select_all(action="DESELECT")
        s.select_set(True)
        best.select_set(True)
        bpy.context.view_layer.objects.active = best
        bpy.ops.object.join()
    # long parts in halves
    todo = list(bigs)
    done = []
    while todo:
        o = todo.pop()
        mn, mx = dims(o)
        if max(mx - mn) > 1.1 and len(done) + len(todo) < 40:
            todo.extend(cut_half(o))
        else:
            done.append(o)
    for i, o in enumerate(sorted(done, key=lambda o: tuple(dims(o)[0]))):
        o.name = "%s_P%02d" % (name, i)
        o.data.name = o.name
    out_count[name] = len(done)

# loose clay chunks for wall chips
clay = bpy.data.materials.get("Clay") or bpy.data.materials.new("Clay")
for k in range(4):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1.0)
    rnd = random.Random(100 + k)
    sx, sy, sz = (rnd.uniform(0.10, 0.22) for _ in range(3))
    for v in bm.verts:
        f = rnd.uniform(0.75, 1.15)
        v.co = Vector((v.co.x * sx * f, v.co.y * sy * f, v.co.z * sz * f))
    me = bpy.data.meshes.new("KitChunk%d" % k)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(clay)
    ob = bpy.data.objects.new("KitChunk%d" % k, me)
    bpy.context.scene.collection.objects.link(ob)
    for p in me.polygons:
        p.use_smooth = False

print("DEBRIS pieces", out_count)
for ob in bpy.context.scene.objects:
    ob.location = (0, 0, 0)
bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=False, export_apply=True, export_yup=True)
print("DEBRIS DONE", OUT, len(bpy.context.scene.objects), "objects")
