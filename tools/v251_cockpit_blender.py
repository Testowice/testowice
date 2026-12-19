"""WORLD v2.5.1 car inside view (Blender 5.2 headless):
   "C:/Program Files/Blender/blender.exe" -b -P tools/v251_cockpit_blender.py -- WORLD/robocze/v251_work/world_cockpit.glb
Two meshes in the toy car's own coordinates (X forward, ground z=0, same as ToyCarBody from v2_toys_blender.py):
  KitCarShell  the car body without the cabin: bonnet, boot, wings, bumpers, lamps, and a HOLLOW middle (floor + sides)
               so you can sit in it. Slots Clay, Dark.
  KitCockpit   the cabin seen from inside: roof, A/B/C pillars, windscreen frame, dashboard with dials, steering column,
               seats, door trims, mirror, and glass panes (windscreen, side and rear windows). Slots Clay, Dark, Glass.
  KitSteeringWheel (v2.5.2) wheel + spokes, centre at the origin, axis X; the game places it at (24, -36, 99) cm, pitch 25, roll = steer.
The game shows these instead of ToyCarBody + door only in the first-person view in the car.
glTF: UE y = -Blender y; the driver sits on UE -y (left) = Blender +y."""
import sys
import math
import bpy
import bmesh
from mathutils import Vector, Matrix

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "cockpit.glb"
bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = {}


def mat(name):
    if name not in MATS:
        m = bpy.data.materials.new(name)
        m.diffuse_color = (0.8, 0.8, 0.8, 1)
        MATS[name] = m
    return MATS[name]


def obj_from_bm(name, bm, m="Clay", bevel=0.0, segs=2):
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
        p.use_smooth = False
    return ob


def box(name, cx, cy, cz, sx, sy, sz, m="Clay", bevel=0.0, segs=2, taper_top=None):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        x, y, z = v.co
        if taper_top and z > 0:
            fx0, fx1, fy = taper_top
            x = x * (fx1 if x > 0 else fx0)
            y = y * fy
        v.co = (cx + x * sx, cy + y * sy, cz + z * sz)
    return obj_from_bm(name, bm, m, bevel, segs)


def beam(name, p0, p1, w, d=None, m="Clay", up=(0, 0, 1)):
    """square-ish bar from p0 to p1, w wide, d deep"""
    p0, p1 = Vector(p0), Vector(p1)
    ax = (p1 - p0)
    L = ax.length
    ax.normalize()
    u = Vector(up)
    if abs(ax.dot(u)) > 0.9:
        u = Vector((1, 0, 0))
    s = ax.cross(u).normalized()
    t = s.cross(ax).normalized()
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    d = w if d is None else d
    for v in bm.verts:
        x, y, z = v.co
        v.co = (p0 + p1) * 0.5 + ax * (x * L) + s * (y * w) + t * (z * d)
    return obj_from_bm(name, bm, m)


def quad(name, a, b, c, dd, m="Glass", thick=0.008):
    """thin pane through four corners (both faces drawn: a closed slab)"""
    bm = bmesh.new()
    pts = [Vector(p) for p in (a, b, c, dd)]
    n = (pts[1] - pts[0]).cross(pts[3] - pts[0]).normalized() * thick * 0.5
    vs = [bm.verts.new(p + n) for p in pts] + [bm.verts.new(p - n) for p in pts]
    for f in ((0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)):
        bm.faces.new([vs[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return obj_from_bm(name, bm, m)


def cyl(name, cx, cy, cz, r, depth, axis="Z", m="Clay", segs=16):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r, radius2=r, depth=depth)
    for v in bm.verts:
        x, y, z = v.co
        if axis == "X":
            x, y, z = z, y, x
        elif axis == "Y":
            x, y, z = x, z, y
        v.co = (cx + x, cy + y, cz + z)
    return obj_from_bm(name, bm, m)


def torus(name, c, R, r, tilt_deg, m="Dark"):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=28, minor_segments=8)
    ob = bpy.context.active_object
    ob.name = name
    # ring faces the driver (-X), leaning back by tilt
    ob.rotation_euler = (0, math.radians(90 - tilt_deg), 0)
    ob.location = c
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.data.materials.append(mat(m))
    return ob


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


# ---------------- shell: ToyCarBody without the cabin, hollow in the middle ----------------
# ToyCarBody: lower body 4.2 x 1.70, z 0.41..1.03; cabin x -1.35..0.65 at the bottom
p = []
p.append(box("bonnet", 1.38, 0, 0.72, 1.44, 1.70, 0.62, bevel=0.2, segs=3))      # x 0.66..2.10
p.append(box("boot", -1.73, 0, 0.72, 0.74, 1.70, 0.62, bevel=0.2, segs=3))       # x -2.10..-1.36
for s in (-1, 1):
    p.append(box("side", -0.35, s * 0.78, 0.72, 2.06, 0.14, 0.62, bevel=0.04))  # walls of the seat well
    for x in (1.35, -1.35):
        p.append(box("fender", x, s * 0.80, 0.86, 1.0, 0.36, 0.14, bevel=0.06))
    p.append(box("lamp", 2.08, s * 0.62, 0.84, 0.1, 0.30, 0.30, bevel=0.04))
    p.append(box("tail", -2.08, s * 0.66, 0.86, 0.08, 0.2, 0.2, m="Dark", bevel=0.02))
p.append(box("floor", -0.35, 0, 0.46, 2.06, 1.50, 0.10))
p.append(box("bulkhead", 0.62, 0, 0.72, 0.10, 1.50, 0.62))
p.append(box("rearwall", -1.32, 0, 0.72, 0.10, 1.50, 0.62))
p.append(box("bumperF", 2.12, 0, 0.52, 0.18, 1.62, 0.2, bevel=0.08))
p.append(box("bumperR", -2.12, 0, 0.52, 0.18, 1.62, 0.2, bevel=0.08))
p.append(box("grille", 2.11, 0, 0.74, 0.04, 0.7, 0.16, m="Dark", bevel=0.02))
join("KitCarShell", p)

# ---------------- cockpit ----------------
# cabin corners: bottom x -1.35..0.65, y +-0.74 at z 1.03; top x -1.21..0.27, y +-0.666 at z 1.58
c = []
c.append(box("roof", -0.47, 0, 1.575, 1.50, 1.36, 0.05))
c.append(box("headliner", -0.47, 0, 1.545, 1.40, 1.26, 0.02, m="Dark"))
for s in (-1, 1):
    c.append(beam("Apillar", (0.64, s * 0.71, 1.03), (0.28, s * 0.645, 1.57), 0.08, 0.06))
    c.append(beam("Bpillar", (-0.44, s * 0.725, 1.03), (-0.46, s * 0.655, 1.57), 0.09, 0.06))
    c.append(beam("Cpillar", (-1.30, s * 0.70, 1.03), (-1.16, s * 0.62, 1.57), 0.20, 0.06))
    c.append(beam("roofrail", (0.28, s * 0.655, 1.565), (-1.20, s * 0.655, 1.565), 0.06, 0.05))
    c.append(box("sill", -0.35, s * 0.71, 1.03, 2.0, 0.08, 0.06))                         # belt line
    c.append(box("doortrim", -0.35, s * 0.69, 0.78, 1.9, 0.04, 0.46))
    c.append(box("armrest", -0.05, s * 0.64, 0.86, 0.55, 0.08, 0.05))
    c.append(box("handle", 0.15, s * 0.665, 0.93, 0.12, 0.02, 0.03, m="Dark"))
    # glass: front side window, rear side window
    c.append(quad("sideglassF", (0.60, s * 0.735, 1.06), (-0.41, s * 0.735, 1.06), (-0.43, s * 0.67, 1.53), (0.31, s * 0.67, 1.53)))
    c.append(quad("sideglassR", (-0.48, s * 0.73, 1.06), (-1.20, s * 0.71, 1.06), (-1.10, s * 0.645, 1.53), (-0.49, s * 0.665, 1.53)))
    # seats (front pair) and their backs
    c.append(box("seat", -0.30, s * 0.36, 0.62, 0.52, 0.50, 0.14, bevel=0.04))
    c.append(beam("seatback", (-0.56, s * 0.36, 0.66), (-0.66, s * 0.36, 1.18), 0.50, 0.12))
    c.append(box("headrest", -0.68, s * 0.36, 1.27, 0.08, 0.28, 0.16, bevel=0.03))
c.append(beam("header", (0.30, -0.65, 1.55), (0.30, 0.65, 1.55), 0.06, 0.08))
c.append(beam("cowl", (0.66, -0.72, 1.04), (0.66, 0.72, 1.04), 0.07, 0.06))
c.append(beam("rearheader", (-1.18, -0.62, 1.55), (-1.18, 0.62, 1.55), 0.06, 0.08))
c.append(quad("windscreen", (0.645, -0.70, 1.06), (0.645, 0.70, 1.06), (0.30, 0.63, 1.53), (0.30, -0.63, 1.53)))
c.append(quad("rearglass", (-1.31, -0.62, 1.07), (-1.31, 0.62, 1.07), (-1.18, 0.58, 1.52), (-1.18, -0.58, 1.52)))
# dashboard: a long shelf, the dial hood in front of the driver, two dials, a radio
c.append(box("dash", 0.50, 0, 0.93, 0.30, 1.42, 0.22, bevel=0.04))
c.append(box("dashtop", 0.55, 0, 1.045, 0.22, 1.40, 0.03, m="Dark"))
c.append(box("dialhood", 0.38, 0.36, 1.06, 0.12, 0.36, 0.08, bevel=0.02))
for k, y in enumerate((0.28, 0.44)):
    c.append(cyl("dial", 0.335, y, 1.02, 0.055, 0.012, axis="X", m="Dark"))
c.append(box("radio", 0.36, -0.02, 0.92, 0.04, 0.22, 0.08, m="Dark"))
c.append(box("glovebox", 0.355, -0.38, 0.95, 0.02, 0.36, 0.10))
# steering wheel on the driver's side (Blender +y), column, three spokes
wc = Vector((0.24, 0.36, 0.99))
# the wheel itself is its own mesh (KitSteeringWheel, below) so the game can turn it; here only the column
c.append(beam("column", wc + Vector((0.04, 0, -0.02)), (0.45, 0.36, 0.86), 0.05))
# mirror, gear lever, rear bench
c.append(box("mirror", 0.26, 0, 1.48, 0.03, 0.17, 0.05, m="Dark", bevel=0.01))
c.append(beam("mirrorstem", (0.26, 0, 1.51), (0.28, 0, 1.55), 0.02))
c.append(beam("gear", (0.12, 0.0, 0.52), (0.08, 0.0, 0.80), 0.025, m="Dark"))
c.append(box("knob", 0.08, 0.0, 0.81, 0.05, 0.05, 0.05, m="Dark"))
c.append(box("tunnel", 0.05, 0, 0.55, 0.9, 0.22, 0.12))
c.append(box("bench", -1.00, 0, 0.62, 0.45, 1.30, 0.14, bevel=0.04))
c.append(beam("benchback", (-1.20, -0.65, 0.95), (-1.20, 0.65, 0.95), 0.12, 0.55))
join("KitCockpit", c)

# ---------------- steering wheel: centre at the origin, axis along X (the game tilts it 25 deg and turns it) ----------------
w = [torus("wheel", Vector((0, 0, 0)), 0.17, 0.02, 0.0)]
for a in (90, 210, 330):
    d = Vector((0, math.cos(math.radians(a)), math.sin(math.radians(a))))
    w.append(beam("spoke", Vector((0, 0, 0)), d * 0.16, 0.022, 0.018, m="Dark"))
w.append(box("hub", 0.01, 0, 0, 0.03, 0.08, 0.08, m="Dark"))
join("KitSteeringWheel", w)

for ob in bpy.context.scene.objects:
    ob.location = (0, 0, 0)
    bb = [ob.matrix_world @ v.co for v in ob.data.vertices]
    print("KIT", ob.name, len(ob.data.polygons), "faces",
          "min %.2f %.2f %.2f" % tuple(min(v[i] for v in bb) for i in range(3)),
          "max %.2f %.2f %.2f" % tuple(max(v[i] for v in bb) for i in range(3)),
          [m.name for m in ob.data.materials])
bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=False, export_apply=True, export_yup=True)
print("KIT DONE", OUT)
