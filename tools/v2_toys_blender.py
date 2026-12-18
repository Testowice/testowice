"""WORLD v2 toy models (Blender 5.2 headless, no render):
   "C:/Program Files/Blender/blender.exe" -b -P tools/v2_toys_blender.py -- <out.glb>
Makes low-poly rounded "clay toy" meshes, each object at the origin with its pivot where the game needs it:
  ToyCarBody   car without wheels, X forward, ground at z=0 (wheel centres x=+-1.35, y=+-0.82, z=0.38; wheels stick out of the 1.70 m body)
  ToyWheel     one wheel, axle along Y, centre at origin, radius 0.38
  ToyPersonBody  torso + head, feet level z=0 (hips at z=0.88, shoulders z=1.36)
  ToyPersonLeg   pivot at the hip, leg hangs down -Z (0.88 long, foot points +X)
  ToyPersonArm   pivot at the shoulder, arm hangs down -Z (0.62 long)
  ToyRoofPrism   unit gable prism: X,Y -0.5..0.5, base z=0, ridge (along X) at z=1; scale it for any roof pitch
Material slots: Clay (everything) and Dark (tyres, windows, eyes). glTF: UE y = -Blender y (models are symmetric)."""
import sys
import math
import bpy
import bmesh

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "toys.glb"

bpy.ops.wm.read_factory_settings(use_empty=True)
CLAY = bpy.data.materials.new("Clay")
CLAY.diffuse_color = (0.80, 0.78, 0.75, 1)
DARK = bpy.data.materials.new("Dark")
DARK.diffuse_color = (0.25, 0.25, 0.27, 1)


def obj_from_bm(name, bm, mat, bevel=0.0, segs=2, smooth=False):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(mat)
    if bevel > 0:
        m = ob.modifiers.new("b", "BEVEL")
        m.width = bevel
        m.segments = segs
        m.limit_method = "ANGLE"
        m.angle_limit = math.radians(40)
        m.harden_normals = False
    for p in me.polygons:
        p.use_smooth = smooth
    return ob


def box(name, cx, cy, cz, sx, sy, sz, mat=CLAY, bevel=0.0, segs=2, taper_top=None, smooth=False):
    """box centred at (cx,cy,cz) size (sx,sy,sz); taper_top=(fx0,fx1,fy) shrinks the top face (front/back x, side y)"""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        x, y, z = v.co
        if taper_top and z > 0:
            fx0, fx1, fy = taper_top
            x = x * (fx1 if x > 0 else fx0)
            y = y * fy
        v.co = (cx + x * sx, cy + y * sy, cz + z * sz)
    return obj_from_bm(name, bm, mat, bevel, segs, smooth)


def cyl(name, cx, cy, cz, r, depth, axis="Z", mat=CLAY, segs=20, bevel=0.0, r2=None):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r, radius2=r if r2 is None else r2, depth=depth)
    for v in bm.verts:
        x, y, z = v.co
        if axis == "Y":
            x, y, z = x, z, y
        elif axis == "X":
            x, y, z = z, y, x
        v.co = (cx + x, cy + y, cz + z)
    return obj_from_bm(name, bm, mat, bevel, 2, smooth=False)


def sphere(name, cx, cy, cz, r, mat=CLAY, sx=1, sy=1, sz=1, segs=16):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=max(6, segs // 2), radius=r)
    for v in bm.verts:
        v.co = (cx + v.co.x * sx, cy + v.co.y * sy, cz + v.co.z * sz)
    return obj_from_bm(name, bm, mat, smooth=True)


def join(name, parts):
    for o in parts:
        bpy.context.view_layer.objects.active = o
        for m in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = name
    ob.data.name = name
    # merge material slots of the same name
    return ob


# ---------------- car ----------------
L, W = 4.2, 1.70
parts = []
parts.append(box("lower", 0, 0, 0.72, L, W, 0.62, bevel=0.22, segs=3))                     # chunky body z 0.41..1.03
parts.append(box("cabin", -0.35, 0, 1.30, 2.0, 1.48, 0.56, bevel=0.2, segs=3, taper_top=(0.86, 0.62, 0.9)))  # z 1.02..1.58
# windows: dark panels just proud of the cabin sides / front / back
for s in (-1, 1):
    parts.append(box("winside", -0.38, s * 0.695, 1.30, 1.55, 0.04, 0.34, mat=DARK, bevel=0.015, taper_top=(0.9, 0.72, 1.0)))
parts.append(box("winfront", 0.50, 0, 1.31, 0.05, 1.20, 0.34, mat=DARK, bevel=0.015))
parts.append(box("winback", -1.20, 0, 1.31, 0.05, 1.20, 0.32, mat=DARK, bevel=0.015))
# lamps, bumpers, wheel arches
for s in (-1, 1):
    parts.append(cyl("lamp", 2.08, s * 0.62, 0.84, 0.15, 0.1, axis="X", segs=16))
    parts.append(cyl("tail", -2.08, s * 0.66, 0.86, 0.1, 0.08, axis="X", mat=DARK, segs=12))
    for x in (1.35, -1.35):
        parts.append(box("fender", x, s * 0.80, 0.86, 1.0, 0.36, 0.14, bevel=0.06))   # flare over the wheel
parts.append(box("bumperF", 2.12, 0, 0.52, 0.18, 1.62, 0.2, bevel=0.08))
parts.append(box("bumperR", -2.12, 0, 0.52, 0.18, 1.62, 0.2, bevel=0.08))
parts.append(box("grille", 2.11, 0, 0.74, 0.04, 0.7, 0.16, mat=DARK, bevel=0.02))
car = join("ToyCarBody", parts)

# ---------------- wheel ----------------
wp = [cyl("tyre", 0, 0, 0, 0.38, 0.28, axis="Y", mat=DARK, segs=24, bevel=0.07)]
for s in (-1, 1):
    wp.append(cyl("hub", 0, s * 0.13, 0, 0.2, 0.05, axis="Y", segs=16, bevel=0.015))
    wp.append(cyl("cap", 0, s * 0.16, 0, 0.07, 0.04, axis="Y", segs=10))
join("ToyWheel", wp)

# ---------------- person (toy peg figure, 1.9 m) ----------------
pp = [box("torso", 0, 0, 1.12, 0.32, 0.54, 0.56, bevel=0.12, segs=3, taper_top=(1.0, 1.0, 0.92)),
      box("hips", 0, 0, 0.88, 0.30, 0.44, 0.14, bevel=0.06),
      cyl("neck", 0, 0, 1.45, 0.07, 0.12, segs=10),
      sphere("head", 0, 0, 1.66, 0.22, sz=1.05)]
for s in (-1, 1):
    pp.append(sphere("eye", 0.20, s * 0.075, 1.69, 0.03, mat=DARK, segs=8))
pp.append(cyl("hatbrim", 0, 0, 1.83, 0.27, 0.03, segs=20))
pp.append(cyl("hat", 0, 0, 1.9, 0.17, 0.14, segs=16, r2=0.15))
join("ToyPersonBody", pp)

lp = [cyl("leg", 0, 0, -0.40, 0.095, 0.80, segs=10),
      box("foot", 0.06, 0, -0.84, 0.26, 0.15, 0.09, mat=DARK, bevel=0.04)]
join("ToyPersonLeg", lp)

ap = [cyl("arm", 0, 0, -0.27, 0.07, 0.54, segs=10),
      sphere("hand", 0, 0, -0.58, 0.075)]
join("ToyPersonArm", ap)

# ---------------- roof prism ----------------
bm = bmesh.new()
vs = [bm.verts.new(c) for c in ((-0.5, -0.5, 0), (-0.5, 0.5, 0), (-0.5, 0, 1), (0.5, -0.5, 0), (0.5, 0.5, 0), (0.5, 0, 1))]
for f in ((0, 2, 1), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (0, 3, 5, 2)):
    bm.faces.new([vs[i] for i in f])
bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
obj_from_bm("ToyRoofPrism", bm, CLAY)

# smooth shading off for hard toy edges, except spheres already smoothed (joined meshes keep per-face flags)
for ob in bpy.context.scene.objects:
    ob.location = (0, 0, 0)
    bb = [ob.matrix_world @ v.co for v in ob.data.vertices]
    print("TOY", ob.name, len(ob.data.polygons), "faces",
          "min %.2f %.2f %.2f" % tuple(min(v[i] for v in bb) for i in range(3)),
          "max %.2f %.2f %.2f" % tuple(max(v[i] for v in bb) for i in range(3)),
          [m.name for m in ob.data.materials])

bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=False, export_apply=True, export_yup=True)
print("TOY DONE", OUT)
