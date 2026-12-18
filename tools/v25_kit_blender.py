"""WORLD v2.5 town kit (Blender 5.2 headless, no render):
   "C:/Program Files/Blender/blender.exe" -b -P tools/v25_kit_blender.py -- WORLD/robocze/v25_work/world_kit.glb
Low-poly white-clay pieces for the diorama (all in metres, origin where the game puts them):
  KitWindow     window for a wall: front = +X, wall plane x=0, sill top z=0, opening 0.95 x 1.25 m; the glass sits
                10 cm behind the frame front (recessed) but 1.5 cm in front of the wall. Slots Clay, Glass
  KitDoor       door: front = +X, wall plane x=0, floor z=0, opening 1.1 x 2.15; leaf recessed, step below. Slots Clay, Door
  KitPorch      canopy on two posts + deck in front of a door: front = +X, wall plane x=0, floor z=0. Slots Clay, Roof
  KitFence      2 m picket fence segment along Y, centred, ground z=0. Slot Clay
  KitLamp       street lamp: post at origin, arm and head toward +X, head 4.1 m up. Slots Clay, Glass
  KitBench      1.8 m bench along Y, sitter faces +X, ground z=0. Slots Clay, Wood
  KitFootbridge arched footbridge 16 m along X, 2.2 m wide, ends at z=0, top of deck +1.0 m. Slots Clay, Wood
  KitRailing    2 m bridge parapet segment along X, centred, base z=0. Slot Clay
  KitTreeRound, KitTreePine, KitTreePoplar, KitTreeBirch, KitBush   trees at the origin on the ground. Slots Trunk, Crown
  KitCarDoor    driver's door of the toy car (UE left side), hinge at the origin, door runs back along -X. Slots Clay, Dark
Material slots are looked up by name in the game. glTF: UE y = -Blender y (pieces are symmetric in y, except the car door,
which is modelled for the UE left side)."""
import sys
import math
import bpy
import bmesh

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "kit.glb"

bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = {}


def mat(name):
    if name not in MATS:
        m = bpy.data.materials.new(name)
        m.diffuse_color = (0.8, 0.8, 0.8, 1)
        MATS[name] = m
    return MATS[name]


def obj_from_bm(name, bm, m, bevel=0.0, segs=2, smooth=False):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(mat(m))
    if bevel > 0:
        md = ob.modifiers.new("b", "BEVEL")
        md.width = bevel
        md.segments = segs
        md.limit_method = "ANGLE"
        md.angle_limit = math.radians(40)
    for p in me.polygons:
        p.use_smooth = smooth
    return ob


def box(name, x0, x1, y0, y1, z0, z1, m="Clay", bevel=0.0, segs=2, top_scale=None):
    """axis box from corners; top_scale=(sx, sy) shrinks the top face around its centre (tapers)"""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    for v in bm.verts:
        x, y, z = v.co
        if top_scale and z > 0:
            x *= top_scale[0]
            y *= top_scale[1]
        v.co = (cx + x * (x1 - x0), cy + y * (y1 - y0), (z0 + z1) / 2 + z * (z1 - z0))
    return obj_from_bm(name, bm, m, bevel, segs)


def cyl(name, cx, cy, cz, r, depth, axis="Z", m="Clay", segs=12, r2=None, bevel=0.0, smooth=False):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r, radius2=r if r2 is None else r2, depth=depth)
    for v in bm.verts:
        x, y, z = v.co
        if axis == "Y":
            x, y, z = x, z, y
        elif axis == "X":
            x, y, z = z, y, x
        v.co = (cx + x, cy + y, cz + z)
    return obj_from_bm(name, bm, m, bevel, 2, smooth)


def blob(name, cx, cy, cz, r, m="Crown", sx=1, sy=1, sz=1, sub=2, seed=0, lump=0.08):
    """lumpy clay ball (icosphere with a little noise), smooth shaded"""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=r)
    for i, v in enumerate(bm.verts):
        n = 1.0 + lump * math.sin(v.co.x * 7.1 + seed) * math.sin(v.co.y * 6.3 + seed * 1.7) * math.sin(v.co.z * 5.9 + seed * 0.6)
        v.co = (cx + v.co.x * sx * n, cy + v.co.y * sy * n, cz + v.co.z * sz * n)
    return obj_from_bm(name, bm, m, smooth=True)


def join(name, parts):
    for o in parts:
        bpy.context.view_layer.objects.active = o
        for md in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=md.name)
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = name
    ob.data.name = name
    return ob


# ---------------- window (front +X, wall plane x=0, sill top z=0) ----------------
W, H, F, D = 0.95, 1.25, 0.11, 0.12   # opening, frame width, frame depth
p = []
p.append(box("stileL", 0, D, -W / 2 - F, -W / 2, 0, H, bevel=0.015))
p.append(box("stileR", 0, D, W / 2, W / 2 + F, 0, H, bevel=0.015))
p.append(box("head", 0, D + 0.02, -W / 2 - F - 0.05, W / 2 + F + 0.05, H, H + 0.13, bevel=0.02))      # lintel
p.append(box("sill", 0, D + 0.07, -W / 2 - F - 0.06, W / 2 + F + 0.06, -0.07, 0.0, bevel=0.02))      # sill sticks out
p.append(box("glass", 0.005, 0.015, -W / 2, W / 2, 0, H, m="Glass"))
p.append(box("mullion", 0.015, 0.05, -0.022, 0.022, 0, H, bevel=0.006))                               # glazing bars
p.append(box("transom", 0.015, 0.05, -W / 2, W / 2, H * 0.62 - 0.022, H * 0.62 + 0.022, bevel=0.006))
join("KitWindow", p)

# ---------------- door ----------------
DW, DH = 1.1, 2.15
p = []
p.append(box("jambL", 0, 0.12, -DW / 2 - 0.12, -DW / 2, 0, DH, bevel=0.015))
p.append(box("jambR", 0, 0.12, DW / 2, DW / 2 + 0.12, 0, DH, bevel=0.015))
p.append(box("head", 0, 0.15, -DW / 2 - 0.18, DW / 2 + 0.18, DH, DH + 0.16, bevel=0.02))
p.append(box("leaf", 0.005, 0.03, -DW / 2, DW / 2, 0, DH, m="Door"))
for z0, z1 in ((0.2, 0.95), (1.15, 1.95)):
    for y0, y1 in ((-0.45, -0.06), (0.06, 0.45)):
        p.append(box("panel", 0.03, 0.055, y0, y1, z0, z1, m="Door", bevel=0.012))
p.append(cyl("knob", 0.07, 0.38, 1.02, 0.035, 0.08, axis="X", m="Clay", segs=8))
p.append(box("step", 0, 0.45, -DW / 2 - 0.2, DW / 2 + 0.2, -0.36, -0.18, bevel=0.03))
p.append(box("step2", 0, 0.2, -DW / 2 - 0.1, DW / 2 + 0.1, -0.18, 0.0, bevel=0.02))
join("KitDoor", p)

# ---------------- porch canopy ----------------
p = []
for s in (-1, 1):
    p.append(box("post", 1.0, 1.12, s * 0.78 - 0.06, s * 0.78 + 0.06, 0, 2.45, bevel=0.02))
p.append(box("deck", 0, 1.3, -1.0, 1.0, -0.36, 0.0, bevel=0.03))
p.append(box("beam", 0, 1.2, -0.95, 0.95, 2.45, 2.6, bevel=0.02))
for s in (-1, 1):
    # two roof boards from the ridge (y=0) down to each side
    ang = math.radians(28)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    L = 1.12 / math.cos(ang)
    for v in bm.verts:
        x, y, z = v.co
        x, y, z = x * 1.45, (y + 0.5) * L, z * 0.07
        yy = y * math.cos(ang) - z * math.sin(ang)
        zz = y * math.sin(ang) + z * math.cos(ang)
        v.co = (0.62 + x, s * yy, 2.6 + math.sin(ang) * L - zz + 0.02)
    p.append(obj_from_bm("roof", bm, "Roof"))
# gable triangle
bm = bmesh.new()
h = 1.12 * math.tan(math.radians(28))
vs = [bm.verts.new(c) for c in ((1.18, -1.0, 2.6), (1.18, 1.0, 2.6), (1.18, 0, 2.6 + h), (1.12, -1.0, 2.6), (1.12, 1.0, 2.6), (1.12, 0, 2.6 + h))]
for f in ((0, 1, 2), (3, 5, 4), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0)):
    bm.faces.new([vs[i] for i in f])
bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
p.append(obj_from_bm("gable", bm, "Clay"))
join("KitPorch", p)

# ---------------- picket fence (2 m along Y) ----------------
p = []
for s in (-1, 1):
    p.append(box("post", -0.05, 0.05, s * 1.0 - 0.05, s * 1.0 + 0.05, 0, 1.0, bevel=0.015, top_scale=(0.7, 0.7)))
for z in (0.28, 0.66):
    p.append(box("rail", -0.035, 0.0, -1.0, 1.0, z, z + 0.07))
n = 9
for i in range(n):
    y = -0.8 + i * 0.2
    p.append(box("picket", 0.0, 0.025, y - 0.035, y + 0.035, 0.08, 0.82))
    bm = bmesh.new()
    vs = [bm.verts.new(c) for c in ((0.0, y - 0.035, 0.82), (0.0, y + 0.035, 0.82), (0.0, y, 0.9), (0.025, y - 0.035, 0.82), (0.025, y + 0.035, 0.82), (0.025, y, 0.9))]
    for f in ((0, 2, 1), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)):
        bm.faces.new([vs[k] for k in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    p.append(obj_from_bm("tip", bm, "Clay"))
join("KitFence", p)

# ---------------- street lamp ----------------
p = []
p.append(cyl("base", 0, 0, 0.22, 0.15, 0.44, segs=12, r2=0.11, bevel=0.02))
p.append(cyl("post", 0, 0, 2.2, 0.065, 3.6, segs=10, r2=0.05))
p.append(cyl("collar", 0, 0, 3.95, 0.08, 0.1, segs=10))
p.append(box("arm", 0.0, 0.85, -0.035, 0.035, 4.0, 4.07, bevel=0.01))
p.append(box("brace", 0.05, 0.45, -0.02, 0.02, 3.78, 3.83, bevel=0.005))
p.append(cyl("head", 0.85, 0, 4.03, 0.12, 0.22, segs=12, r2=0.26))        # shade, wide at the bottom
p.append(cyl("glass", 0.85, 0, 3.86, 0.2, 0.14, m="Glass", segs=12, r2=0.22))
p.append(cyl("cap", 0.85, 0, 4.17, 0.05, 0.06, segs=8))
join("KitLamp", [o for o in p if o is not None])

# ---------------- bench ----------------
p = []
for s in (-1, 1):
    p.append(box("legF", 0.12, 0.2, s * 0.75 - 0.04, s * 0.75 + 0.04, 0, 0.42, bevel=0.01))
    p.append(box("legB", -0.24, -0.16, s * 0.75 - 0.04, s * 0.75 + 0.04, 0, 0.9, bevel=0.01))
    p.append(box("arm", -0.24, 0.22, s * 0.75 - 0.04, s * 0.75 + 0.04, 0.6, 0.66, bevel=0.01))
for i in range(3):
    x = 0.17 - i * 0.15
    p.append(box("seat", x - 0.065, x + 0.065, -0.9, 0.9, 0.42, 0.47, m="Wood", bevel=0.01))
for z in (0.58, 0.74):
    p.append(box("back", -0.25, -0.21, -0.9, 0.9, z, z + 0.12, m="Wood", bevel=0.01))
join("KitBench", p)

# ---------------- footbridge (16 m along X, arched) ----------------
p = []
L2, Wd, Rise, Segs = 8.0, 1.1, 1.0, 16


def arch_z(x):
    return Rise * (1.0 - (x / L2) ** 2)


for i in range(Segs):
    xa, xb = -L2 + 2 * L2 * i / Segs, -L2 + 2 * L2 * (i + 1) / Segs
    za, zb = arch_z(xa), arch_z(xb)
    bm = bmesh.new()
    vs = []
    for (x, z) in ((xa, za), (xb, zb)):
        for y in (-Wd, Wd):
            vs.append(bm.verts.new((x, y, z)))
            vs.append(bm.verts.new((x, y, z - 0.22)))
    # vs: a(-y top, -y bot, +y top, +y bot), b(...)
    def f(*ix):
        bm.faces.new([vs[k] for k in ix])
    f(0, 2, 6, 4)     # top
    f(1, 5, 7, 3)     # bottom
    f(0, 4, 5, 1)     # side -y
    f(2, 3, 7, 6)     # side +y
    if i == 0:
        f(0, 1, 3, 2)
    if i == Segs - 1:
        f(4, 6, 7, 5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    p.append(obj_from_bm("deck", bm, "Wood"))
for s in (-1, 1):
    for i in range(9):
        x = -L2 + 2 * L2 * i / 8
        p.append(box("bpost", x - 0.06, x + 0.06, s * (Wd - 0.06) - 0.06, s * (Wd - 0.06) + 0.06, arch_z(x) - 0.1, arch_z(x) + 1.0, bevel=0.015))
    for i in range(Segs):
        xa, xb = -L2 + 2 * L2 * i / Segs, -L2 + 2 * L2 * (i + 1) / Segs
        for hz in (0.95, 0.5):
            bm = bmesh.new()
            y0, y1 = s * (Wd - 0.06) - 0.035, s * (Wd - 0.06) + 0.035
            vv = [bm.verts.new(c) for c in (
                (xa, y0, arch_z(xa) + hz), (xa, y1, arch_z(xa) + hz), (xa, y1, arch_z(xa) + hz + 0.07), (xa, y0, arch_z(xa) + hz + 0.07),
                (xb, y0, arch_z(xb) + hz), (xb, y1, arch_z(xb) + hz), (xb, y1, arch_z(xb) + hz + 0.07), (xb, y0, arch_z(xb) + hz + 0.07))]
            for ff in ((0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)):
                bm.faces.new([vv[k] for k in ff])
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
            p.append(obj_from_bm("rail", bm, "Clay"))
# abutments at both ends
for s in (-1, 1):
    p.append(box("abut", s * L2 - 0.6, s * L2 + 0.6, -Wd - 0.15, Wd + 0.15, -0.8, 0.0, bevel=0.04))
join("KitFootbridge", p)

# ---------------- road bridge parapet (2 m along X) ----------------
p = []
p.append(box("wall", -1.0, 1.0, -0.12, 0.12, 0, 0.55, bevel=0.02))
p.append(box("cope", -1.0, 1.0, -0.17, 0.17, 0.55, 0.68, bevel=0.03))
for s in (-1, 1):
    p.append(box("pier", s * 1.0 - 0.14, s * 1.0 + 0.14, -0.19, 0.19, 0, 0.82, bevel=0.03, top_scale=(0.8, 0.8)))
join("KitRailing", p)

# ---------------- trees ----------------
p = [cyl("trunk", 0, 0, 1.15, 0.2, 2.3, m="Trunk", segs=10, r2=0.12)]
p.append(cyl("branch", 0.32, 0, 2.15, 0.07, 0.9, axis="X", m="Trunk", segs=6))
p.append(blob("c0", 0, 0, 3.5, 1.45, seed=1, sz=0.92))
p.append(blob("c1", 0.9, 0.35, 3.0, 0.95, seed=2))
p.append(blob("c2", -0.75, -0.6, 3.15, 1.0, seed=3))
p.append(blob("c3", -0.2, 0.85, 3.9, 0.85, seed=4))
p.append(blob("c4", 0.3, -0.5, 4.4, 0.8, seed=5))
join("KitTreeRound", p)

p = [cyl("trunk", 0, 0, 0.6, 0.17, 1.2, m="Trunk", segs=8, r2=0.13)]
for i, (z, r, hgt) in enumerate(((1.0, 1.55, 2.0), (2.3, 1.2, 1.8), (3.45, 0.85, 1.6), (4.5, 0.5, 1.2))):
    p.append(cyl("tier", 0, 0, z + hgt / 2, r, hgt, m="Crown", segs=9, r2=0.02, bevel=0.06))
join("KitTreePine", p)

p = [cyl("trunk", 0, 0, 0.7, 0.16, 1.4, m="Trunk", segs=8, r2=0.12)]
p.append(blob("c0", 0, 0, 4.1, 0.95, seed=6, sz=3.0, lump=0.1))
p.append(blob("c1", 0.25, 0.1, 2.6, 0.75, seed=7, sz=1.6))
join("KitTreePoplar", p)

p = [cyl("trunk", 0, 0, 2.0, 0.11, 4.0, m="Trunk", segs=8, r2=0.06)]
p.append(cyl("twig", 0.2, 0.1, 3.0, 0.04, 0.6, axis="X", m="Trunk", segs=5))
p.append(blob("c0", 0.1, 0, 4.3, 0.9, seed=8, sz=1.3, lump=0.14))
p.append(blob("c1", -0.55, 0.3, 3.6, 0.7, seed=9, lump=0.14))
p.append(blob("c2", 0.6, -0.35, 3.4, 0.6, seed=10, lump=0.14))
join("KitTreeBirch", p)

p = [blob("b0", 0, 0, 0.45, 0.7, seed=11, sz=0.75), blob("b1", 0.6, 0.25, 0.35, 0.5, seed=12, sz=0.8),
     blob("b2", -0.5, 0.35, 0.38, 0.55, seed=13, sz=0.8), blob("b3", 0.1, -0.55, 0.32, 0.48, seed=14, sz=0.8)]
join("KitBush", p)

# ---------------- car door (UE left side; Blender +y = UE -y = outward) ----------------
p = []
p.append(box("panel", -1.3, 0.0, 0.0, 0.05, 0.45, 1.02, bevel=0.035))
p.append(box("frame", -1.12, -0.05, -0.16, -0.11, 1.02, 1.5, bevel=0.02, top_scale=(0.8, 1.0)))
p.append(box("glass", -1.02, -0.13, -0.11, -0.095, 1.06, 1.44, m="Dark", top_scale=(0.8, 1.0)))
p.append(box("handle", -1.12, -0.95, 0.05, 0.075, 0.86, 0.9, bevel=0.01))
join("KitCarDoor", p)

for ob in bpy.context.scene.objects:
    ob.location = (0, 0, 0)
    bb = [ob.matrix_world @ v.co for v in ob.data.vertices]
    print("KIT", ob.name, len(ob.data.polygons), "faces",
          "min %.2f %.2f %.2f" % tuple(min(v[i] for v in bb) for i in range(3)),
          "max %.2f %.2f %.2f" % tuple(max(v[i] for v in bb) for i in range(3)),
          [m.name for m in ob.data.materials])

bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=False, export_apply=True, export_yup=True)
print("KIT DONE", OUT)
