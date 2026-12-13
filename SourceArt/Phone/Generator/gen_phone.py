"""Generates SM_Phone.obj/.mtl: a generic slab smartphone (no logo).
Design frame (cm): u = width (right), v = length (up), w = thickness (toward viewer, screen side +w).
OBJ output is written for Unreal's Z-up frame (UE imports OBJ as Z-up, cm, with a Y flip for handedness):
OBJ (x, y, z) = (-w, -u, v) -> in UE the screen faces -X, width runs along Y (right = +Y), length along Z.
Pivot = centre of the body.
Material slots: Body, Front, Screen, Details. Screen quad has UV 0..1 (u right, v up -> top-left = (0,0) in UE UV space after flip)."""
import math, sys, os

W, H, D = 7.2, 14.2, 0.81
R = 0.95             # corner radius of outline
SCR_W, SCR_H = 6.34, 11.27   # 5.1" 16:9
SCR_CY = 0.15        # screen centre offset (up)
N_CORNER = 10        # segments per corner

verts, uvs, norms = [], [], []
groups = {"Body": [], "Front": [], "Screen": [], "Details": []}

def V(p):
    verts.append(p); return len(verts)
def T(t):
    uvs.append(t); return len(uvs)
def N(n):
    l = math.sqrt(sum(c*c for c in n)) or 1.0
    norms.append(tuple(c/l for c in n)); return len(norms)
def face(mat, idx):  # idx: list of (v, t, n)
    groups[mat].append(idx)

def rrect(w, h, r, inset, cx=0.0, cy=0.0, n=N_CORNER):
    """Rounded rectangle outline CCW (seen from +w). Returns list of (u, v, nu, nv)."""
    w2, h2 = w/2 - inset, h/2 - inset
    r = max(r - inset, 0.001)
    pts = []
    centres = [(w2 - r, h2 - r, 0), (-(w2 - r), h2 - r, 90), (-(w2 - r), -(h2 - r), 180), ((w2 - r), -(h2 - r), 270)]
    for (ccx, ccy, a0) in centres:
        for i in range(n + 1):
            a = math.radians(a0 + 90.0 * i / n)
            nu, nv = math.cos(a), math.sin(a)
            p = (cx + ccx + r*nu, cy + ccy + r*nv, nu, nv)
            if pts and abs(pts[-1][0] - p[0]) < 1e-6 and abs(pts[-1][1] - p[1]) < 1e-6:
                continue
            pts.append(p)
    if abs(pts[0][0] - pts[-1][0]) < 1e-6 and abs(pts[0][1] - pts[-1][1]) < 1e-6:
        pts.pop()
    return pts

def ray_rrect(ang, w, h, r, inset):
    """Distance from centre along angle to rounded-rect outline (bisection)."""
    w2, h2 = w/2 - inset, h/2 - inset
    rr = max(r - inset, 0.001)
    def inside(x, y):
        dx = max(abs(x) - (w2 - rr), 0); dy = max(abs(y) - (h2 - rr), 0)
        return dx*dx + dy*dy <= rr*rr and abs(x) <= w2 and abs(y) <= h2
    lo, hi = 0.0, 20.0
    c, s = math.cos(ang), math.sin(ang)
    for _ in range(60):
        m = (lo + hi) / 2
        if inside(c*m, s*m): lo = m
        else: hi = m
    return lo

def ray_rect(ang, w, h, cy):
    """Ray from origin to axis-aligned rect centred at (0, cy) (origin inside)."""
    c, s = math.cos(ang), math.sin(ang)
    ts = []
    if abs(c) > 1e-9:
        for x in (w/2, -w/2):
            t = x / c
            if t > 0: ts.append(t)
    if abs(s) > 1e-9:
        for y in (cy + h/2, cy - h/2):
            t = y / s
            if t > 0: ts.append(t)
    return min(ts)

# ---- body side profile: (inset, w) from back to front
prof = [(0.30, -D/2), (0.10, -D/2 + 0.04), (0.02, -D/2 + 0.13), (0.0, -D/2 + 0.25),
        (0.0, D/2 - 0.17), (0.03, D/2 - 0.06), (0.10, D/2 - 0.01), (0.16, D/2)]
# profile normals in (radial, w)
def prof_normal(i):
    a = prof[max(i-1, 0)]; b = prof[min(i+1, len(prof)-1)]
    dr = -(b[0] - a[0]); dw = b[1] - a[1]   # tangent (radial grows outward when inset shrinks)
    return (dw, -dr)                          # rotate -90 -> outward

rings = [rrect(W, H, R, ins) for ins, _ in prof]
nring = len(rings[0])
ring_ids = []
for k, ((ins, w), ring) in enumerate(zip(prof, rings)):
    pr, pw = prof_normal(k)
    ids = []
    for (u, v, nu, nv) in ring:
        vi = V((u, v, w)); ni = N((nu*pr, nv*pr, pw))
        ids.append((vi, ni))
    ring_ids.append(ids)
tdummy = T((0.5, 0.5))
# body side strips (outward normals). Body slot = everything except the chrome rim rings 4..6 -> Details for a metallic rim
for k in range(len(prof) - 1):
    mat = "Details" if k in (4, 5, 6) else "Body"
    if k == 6: mat = "Front"   # last thin bevel into the glass
    for i in range(nring):
        j = (i + 1) % nring
        a, b = ring_ids[k][i], ring_ids[k][j]
        c, d = ring_ids[k+1][j], ring_ids[k+1][i]
        face(mat, [(a[0], tdummy, a[1]), (b[0], tdummy, b[1]), (c[0], tdummy, c[1]), (d[0], tdummy, d[1])])

# back cap: fan (normal -w)
nb = N((0, 0, -1))
cb = V((0, 0, -D/2))
back = ring_ids[0]
for i in range(nring):
    j = (i + 1) % nring
    # seen from -w the ring is CW, so reverse for outward winding
    face("Body", [(cb, tdummy, nb), (back[j][0], tdummy, nb), (back[i][0], tdummy, nb)])

# front glass (Front slot) between outer ring (inset 0.16) and screen rect, built by angles
nf = N((0, 0, 1))
front_ins = prof[-1][0]
angs = [math.atan2(v, u) for (u, v, _, _) in rings[-1]]
for (cx, cy) in ((SCR_W/2, SCR_CY + SCR_H/2), (-SCR_W/2, SCR_CY + SCR_H/2), (-SCR_W/2, SCR_CY - SCR_H/2), (SCR_W/2, SCR_CY - SCR_H/2)):
    angs.append(math.atan2(cy, cx))
angs = sorted(set(round(a % (2*math.pi), 9) for a in angs))
outer, inner = [], []
zf = D/2
for a in angs:
    ro = ray_rrect(a, W, H, R, front_ins); ri = ray_rect(a, SCR_W, SCR_H, SCR_CY)
    outer.append(V((ro*math.cos(a), ro*math.sin(a), zf)))
    inner.append(V((ri*math.cos(a), ri*math.sin(a), zf)))
for i in range(len(angs)):
    j = (i + 1) % len(angs)
    face("Front", [(outer[i], tdummy, nf), (outer[j], tdummy, nf), (inner[j], tdummy, nf), (inner[i], tdummy, nf)])

# screen quad, UV 0..1 ; UE convention: V=0 at top
s = [V((SCR_W/2, SCR_CY - SCR_H/2, zf)), V((SCR_W/2, SCR_CY + SCR_H/2, zf)),
     V((-SCR_W/2, SCR_CY + SCR_H/2, zf)), V((-SCR_W/2, SCR_CY - SCR_H/2, zf))]
t = [T((1, 0)), T((1, 1)), T((0, 1)), T((0, 0))]   # OBJ V up; importers flip to UE V-down -> top = 0
face("Screen", [(s[0], t[0], nf), (s[1], t[1], nf), (s[2], t[2], nf), (s[3], t[3], nf)])

# ---- helper: closed box / pill extruded along +-w from a 2D outline
def extrude(mat, outline, w0, w1, cap_front=True, cap_back=False, flip=False):
    """outline: CCW (u,v,nu,nv) seen from +w. Extrude between w0<w1. Side normals from outline."""
    n = len(outline)
    lo = [V((u, v, w0)) for (u, v, _, _) in outline]
    hi = [V((u, v, w1)) for (u, v, _, _) in outline]
    ns = [N((nu, nv, 0)) for (_, _, nu, nv) in outline]
    for i in range(n):
        j = (i + 1) % n
        face(mat, [(lo[i], tdummy, ns[i]), (lo[j], tdummy, ns[j]), (hi[j], tdummy, ns[j]), (hi[i], tdummy, ns[i])])
    if cap_front:
        c = V((sum(o[0] for o in outline)/n, sum(o[1] for o in outline)/n, w1)); nn = N((0, 0, 1))
        for i in range(n):
            j = (i + 1) % n
            face(mat, [(c, tdummy, nn), (hi[i], tdummy, nn), (hi[j], tdummy, nn)])
    if cap_back:
        c = V((sum(o[0] for o in outline)/n, sum(o[1] for o in outline)/n, w0)); nn = N((0, 0, -1))
        for i in range(n):
            j = (i + 1) % n
            face(mat, [(c, tdummy, nn), (lo[j], tdummy, nn), (lo[i], tdummy, nn)])

def rr_at(w, h, r, cx, cy, n=6):
    return rrect(w, h, r, 0.0, cx, cy, n)

def mirror_w(outline):
    """Outline CCW seen from -w (for back-facing details)."""
    return list(reversed(outline))

# Front details: home button (pill), earpiece slot, front camera, sensors
face_z = D/2
extrude("Details", rr_at(1.25, 0.36, 0.17, 0, -(H/2) + 0.68), face_z - 0.02, face_z + 0.025)
extrude("Details", rr_at(1.10, 0.10, 0.05, 0, (H/2) - 0.55), face_z - 0.02, face_z + 0.004)
extrude("Details", rr_at(0.22, 0.22, 0.11, 1.15, (H/2) - 0.55, 8), face_z - 0.02, face_z + 0.004)
extrude("Details", rr_at(0.14, 0.14, 0.07, -1.25, (H/2) - 0.55, 6), face_z - 0.02, face_z + 0.004)
extrude("Details", rr_at(0.14, 0.14, 0.07, -1.55, (H/2) - 0.55, 6), face_z - 0.02, face_z + 0.004)
# capacitive key marks
extrude("Details", rr_at(0.40, 0.06, 0.03, -2.15, -(H/2) + 0.68), face_z - 0.01, face_z + 0.003)
extrude("Details", rr_at(0.40, 0.06, 0.03, 2.15, -(H/2) + 0.68), face_z - 0.01, face_z + 0.003)

# Back details: camera bump, LED (flash), heart-rate style sensor -> generic
back_z = -D/2
def extrude_back(mat, outline, depth):
    # build as extrusion from back_z+0.02 down to back_z-depth, capping the -w side
    extrude(mat, outline, back_z - depth, back_z + 0.02, cap_front=False, cap_back=True)
extrude_back("Details", rr_at(1.30, 1.30, 0.62, 0, (H/2) - 1.55, 10), 0.12)   # camera ring
extrude_back("Front",   rr_at(0.86, 0.86, 0.42, 0, (H/2) - 1.55, 10), 0.14)   # lens glass (dark)
extrude_back("Details", rr_at(0.55, 0.75, 0.22, 0, (H/2) - 2.75, 6), 0.03)    # LED / flash window
# side buttons (Body): power on +u side, volume on -u side
def side_button(sign, v0, length):
    u_out = sign * (W/2)
    pts = rr_at(0.25, length, 0.10, 0, 0, 4)    # in (thickness, length) plane, centred
    # map: local u -> w, local v -> v ; extrude along u from inside to outside
    n = len(pts)
    inner = [V((u_out - sign*0.05, v0 + p[1], p[0]*0.9)) for p in pts]
    outer = [V((u_out + sign*0.06, v0 + p[1], p[0]*0.9)) for p in pts]
    ns = [N((0, p[3], p[2])) for p in pts]
    for i in range(n):
        j = (i + 1) % n
        q = [(inner[i], tdummy, ns[i]), (inner[j], tdummy, ns[j]), (outer[j], tdummy, ns[j]), (outer[i], tdummy, ns[i])]
        if sign > 0: q = list(reversed(q))
        face("Details", q)
    cn = N((sign, 0, 0)); c = V((u_out + sign*0.06, v0, 0))
    for i in range(n):
        j = (i + 1) % n
        q = [(c, tdummy, cn), (outer[i], tdummy, cn), (outer[j], tdummy, cn)]
        if sign > 0: q = list(reversed(q))
        face("Details", q)
side_button(+1, 2.8, 1.2)
side_button(-1, 3.4, 2.0)

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, "SM_Phone.mtl"), "w", newline="\n") as f:
    f.write("# Generic phone materials\n")
    for name, kd in (("Body", "0.06 0.07 0.08"), ("Front", "0.01 0.01 0.012"), ("Screen", "0.0 0.0 0.0"), ("Details", "0.55 0.57 0.60")):
        f.write(f"newmtl {name}\nKd {kd}\nKs 0.5 0.5 0.5\nNs 80\nd 1\nillum 2\n\n")
with open(os.path.join(out, "SM_Phone.obj"), "w", newline="\n") as f:
    f.write("# SM_Phone - generic smartphone, generated (no logo). Units: cm. Z up (Unreal frame), screen faces -X.\n")
    f.write(f"# Size {W} x {H} x {D} cm. Pivot at body centre.\nmtllib SM_Phone.mtl\no SM_Phone\n")
    for (pu, pv, pw) in verts: f.write("v %.5f %.5f %.5f\n" % (-pw, -pu, pv))
    for t in uvs: f.write("vt %.5f %.5f\n" % t)
    for (nu, nv, nw) in norms: f.write("vn %.5f %.5f %.5f\n" % (-nw, -nu, nv))
    f.write("s off\n")
    for name, faces in groups.items():
        f.write(f"g {name}\nusemtl {name}\n")
        for fc in faces:
            f.write("f " + " ".join(f"{a}/{b}/{c}" for a, b, c in fc) + "\n")
print("verts", len(verts), "faces", sum(len(v) for v in groups.values()), {k: len(v) for k, v in groups.items()})
