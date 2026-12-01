"""Procedural low-poly flashlight for Unreal Engine.

Conventions:
- Built in Blender meters (1 m = 100 UE units after FBX import).
- Long axis = +X (beam points +X, Unreal forward). Z up.
- Pivot (origin) in the middle of the grip, where the hand holds it.
- Material slots: Metal, Rubber, Bezel, Lens.
- UCX_ convex collision + SOCKET_Light empty at the lens, pointing +X.
"""
import math
import sys
import bpy
import bmesh
from mathutils import Vector

OUT_DIR = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/tmp"
CM = 0.01
SEG = 24  # radial segments

MAT_METAL, MAT_RUBBER, MAT_BEZEL, MAT_LENS = range(4)

# ---------------------------------------------------------------- profile
# (x cm, radius cm, material of the band from this point to the next one)
profile = [
    (-12.0, 0.00, MAT_RUBBER),   # tail centre
    (-12.0, 1.35, MAT_RUBBER),
    (-11.7, 1.75, MAT_RUBBER),
    (-10.2, 1.75, MAT_RUBBER),
    (-10.0, 1.62, MAT_METAL),    # tail cap -> body
    (-7.6, 1.62, MAT_METAL),
]
# knurled grip: alternating ridges
x = -7.6
ridge = True
while x < 1.0 - 1e-6:
    r = 1.70 if ridge else 1.58
    profile.append((x + 0.05, r, MAT_RUBBER))
    profile.append((x + 0.75, r, MAT_RUBBER))
    x += 0.8
    ridge = not ridge
profile += [
    (1.1, 1.62, MAT_METAL),
    (3.2, 1.62, MAT_METAL),      # neck
    (5.0, 2.05, MAT_METAL),      # flare
    (7.2, 2.55, MAT_METAL),
    (9.4, 2.60, MAT_BEZEL),      # head
    (9.5, 2.78, MAT_BEZEL),      # bezel ring
    (10.35, 2.78, MAT_BEZEL),
    (10.35, 2.40, MAT_LENS),     # lens recess
    (10.15, 2.40, MAT_LENS),
    (10.15, 0.00, MAT_LENS),     # lens centre
]

# ---------------------------------------------------------------- scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def make_material(name, rgba, metallic, roughness, emission=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if emission:
        bsdf.inputs["Emission Color"].default_value = emission
        bsdf.inputs["Emission Strength"].default_value = 3.0
    m.diffuse_color = rgba
    return m


mats = [
    make_material("M_Flashlight_Metal", (0.08, 0.085, 0.09, 1), 0.9, 0.35),
    make_material("M_Flashlight_Rubber", (0.02, 0.02, 0.02, 1), 0.0, 0.8),
    make_material("M_Flashlight_Bezel", (0.6, 0.6, 0.62, 1), 1.0, 0.2),
    make_material("M_Flashlight_Lens", (0.9, 0.92, 0.85, 1), 0.0, 0.05, (1.0, 0.95, 0.8, 1)),
]

# ---------------------------------------------------------------- lathe body
bm = bmesh.new()
uv_layer = bm.loops.layers.uv.new("UVMap")

# cumulative profile length for V coordinate
lengths = [0.0]
for (x0, r0, _), (x1, r1, _) in zip(profile, profile[1:]):
    lengths.append(lengths[-1] + math.hypot(x1 - x0, r1 - r0))
total_len = lengths[-1]

rings = []
for (px, pr, _) in profile:
    if pr == 0.0:
        rings.append([bm.verts.new((px * CM, 0.0, 0.0))])
    else:
        ring = []
        for i in range(SEG):
            a = 2 * math.pi * i / SEG
            ring.append(bm.verts.new((px * CM, pr * CM * math.cos(a), pr * CM * math.sin(a))))
        rings.append(ring)

for k in range(len(profile) - 1):
    ra, rb = rings[k], rings[k + 1]
    mat = profile[k][2]
    va, vb = lengths[k] / total_len, lengths[k + 1] / total_len
    for i in range(SEG):
        j = (i + 1) % SEG
        ua, ub = i / SEG, (i + 1) / SEG
        if len(ra) == 1:
            verts, uvs = [ra[0], rb[j], rb[i]], [((ua + ub) / 2, va), (ub, vb), (ua, vb)]
        elif len(rb) == 1:
            verts, uvs = [ra[i], ra[j], rb[0]], [(ua, va), (ub, va), ((ua + ub) / 2, vb)]
        else:
            verts, uvs = [ra[i], ra[j], rb[j], rb[i]], [(ua, va), (ub, va), (ub, vb), (ua, vb)]
        f = bm.faces.new(verts)
        f.material_index = mat
        for loop, uv in zip(f.loops, uvs):
            loop[uv_layer].uv = (uv[0], uv[1] * 0.5)  # body uses lower half of UV space

# ---------------------------------------------------------------- switch button
# small box on top of the grip front, rubber
bx0, bx1 = 1.4 * CM, 2.6 * CM
by = 0.45 * CM
bz0, bz1 = 1.45 * CM, 1.95 * CM
res = bmesh.ops.create_cube(bm, size=1.0)
for v in res["verts"]:
    v.co.x = bx0 if v.co.x < 0 else bx1
    v.co.y = -by if v.co.y < 0 else by
    v.co.z = bz0 if v.co.z < 0 else bz1
btn_faces = {f for v in res["verts"] for f in v.link_faces}
for f in btn_faces:
    f.material_index = MAT_RUBBER
    for loop in f.loops:  # small box projected into the upper half of UV space
        co = loop.vert.co
        loop[uv_layer].uv = (0.05 + (co.x - bx0) / (bx1 - bx0) * 0.2,
                             0.55 + (co.y + by) / (2 * by) * 0.2)

bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

# hard edges where the surface bends sharply, smooth elsewhere
for f in bm.faces:
    f.smooth = True
for e in bm.edges:
    if e.is_manifold and e.calc_face_angle(0.0) > math.radians(35):
        e.smooth = False

mesh = bpy.data.meshes.new("SM_Flashlight")
bm.to_mesh(mesh)
bm.free()
obj = bpy.data.objects.new("SM_Flashlight", mesh)
scene.collection.objects.link(obj)
for m in mats:
    mesh.materials.append(m)

# ---------------------------------------------------------------- UCX collision (convex)
cbm = bmesh.new()
for (cx, cr) in [(-12.0, 1.8), (3.2, 1.8), (7.2, 2.6), (10.35, 2.8)]:
    for i in range(8):
        a = 2 * math.pi * i / 8
        cbm.verts.new((cx * CM, cr * CM * math.cos(a), cr * CM * math.sin(a)))
bmesh.ops.convex_hull(cbm, input=cbm.verts)
cmesh = bpy.data.meshes.new("UCX_SM_Flashlight_00")
cbm.to_mesh(cmesh)
cbm.free()
cobj = bpy.data.objects.new("UCX_SM_Flashlight_00", cmesh)
scene.collection.objects.link(cobj)

# ---------------------------------------------------------------- socket for the light
sock = bpy.data.objects.new("SOCKET_Light", None)
sock.empty_display_type = "ARROWS"
sock.empty_display_size = 0.03
sock.location = (10.45 * CM, 0.0, 0.0)
scene.collection.objects.link(sock)

# stats
print("verts", len(mesh.vertices), "tris", sum(len(p.vertices) - 2 for p in mesh.polygons))
print("bounds cm", [round(v * 100, 2) for v in obj.dimensions])

# ---------------------------------------------------------------- export
bpy.ops.wm.save_as_mainfile(filepath=f"{OUT_DIR}/SM_Flashlight.blend")
bpy.ops.object.select_all(action="DESELECT")
for o in (obj, cobj, sock):
    o.select_set(True)
bpy.ops.export_scene.fbx(
    filepath=f"{OUT_DIR}/SM_Flashlight.fbx",
    use_selection=True,
    object_types={"MESH", "EMPTY"},
    apply_unit_scale=True,
    mesh_smooth_type="FACE",
    use_mesh_modifiers=True,
    add_leaf_bones=False,
    bake_anim=False,
    axis_forward="-Z",
    axis_up="Y",
)
print("exported", f"{OUT_DIR}/SM_Flashlight.fbx")
