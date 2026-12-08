"""Builds the hiding spot test meshes (glTF 2.0 .glb, meters, +Y up) into the folder given as argv[1]:

  SM_Wardrobe_Body + SM_Wardrobe_DoorA + SM_Wardrobe_DoorB
      1.0 wide x 2.0 high x 0.6 deep, front faces +Z, back to the wall at Z -0.6.
      Body origin = DoorA's hinge (front-left bottom corner). DoorA sits at relative 0.
      DoorB's own origin is its hinge (front-right bottom corner): place it 1.0 m along the body's width.
      A 1.5 cm slit between the closed doors to peek through.
  SM_Bed  2.0 long (X) x 1.0 wide (Z), origin on the floor in the middle; ~30 cm of space under the frame,
      the blanket hangs down to 36 cm, so the view from under the bed is a strip along the floor."""
import json, math, struct, sys
import numpy as np

# ------------------------------------------------------------------ geometry helpers

def box(mn, mx):
    """24 verts (flat normals), UVs in meters projected on each face, 36 indices"""
    x0,y0,z0 = mn; x1,y1,z1 = mx
    faces = [
        ((1,0,0),  [(x1,y0,z1),(x1,y0,z0),(x1,y1,z0),(x1,y1,z1)], (2,1), (-1,1)),
        ((-1,0,0), [(x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0)], (2,1), (1,1)),
        ((0,1,0),  [(x0,y1,z1),(x1,y1,z1),(x1,y1,z0),(x0,y1,z0)], (0,2), (1,-1)),
        ((0,-1,0), [(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)], (0,2), (1,1)),
        ((0,0,1),  [(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)], (0,1), (1,1)),
        ((0,0,-1), [(x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)], (0,1), (-1,1)),
    ]
    P,N,UV,I = [],[],[],[]
    for n,corners,(a,b),(sa,sb) in faces:
        base = len(P)
        for c in corners:
            P.append(c); N.append(n)
            UV.append((sa*c[a], -sb*c[b]))
        I += [base,base+1,base+2, base,base+2,base+3]
    return P,N,UV,I

class Prim:
    def __init__(self): self.P=[];self.N=[];self.UV=[];self.I=[]

    def add(self, mn, mx):
        mn = tuple(min(a,b) for a,b in zip(mn,mx)); mx = tuple(max(a,b) for a,b in zip(mn,mx))
        P,N,UV,I = box(mn,mx); off=len(self.P)
        self.P+=P; self.N+=N; self.UV+=UV; self.I+=[i+off for i in I]

    def tri(self, a, b, c):
        """adds a triangle, wound so its face normal agrees with the vertex normals"""
        pa,pb,pc = (np.array(self.P[i]) for i in (a,b,c))
        face = np.cross(pb-pa, pc-pa)
        if np.linalg.norm(face) < 1e-12:
            return
        avg = np.array(self.N[a])+np.array(self.N[b])+np.array(self.N[c])
        self.I += [a,b,c] if np.dot(face,avg) >= 0 else [a,c,b]

    def lathe(self, profile, segs=24, smooth=False, center=(0.0,0.0,0.0)):
        """Revolves a profile of (radius, y) around the vertical axis through center.
        Walk the profile so the outside is on your right when going down the outer surface
        (start at the axis on top, go out, down, back in). smooth: shared normals along the profile."""
        cx,cy,cz = center
        prof = [(float(r),float(y)) for r,y in profile]
        # 2D normal of each edge: (-dy, dr) points outwards for this walking direction
        edge_n = []
        for (r0,y0),(r1,y1) in zip(prof, prof[1:]):
            n = np.array([-(y1-y0), r1-r0]); edge_n.append(n/(np.linalg.norm(n) or 1))
        length = np.concatenate([[0],np.cumsum([math.dist(a,b) for a,b in zip(prof,prof[1:])])])
        for e,((r0,y0),(r1,y1)) in enumerate(zip(prof, prof[1:])):
            if smooth:
                n0 = edge_n[e] + (edge_n[e-1] if e>0 else 0); n0/=np.linalg.norm(n0)
                n1 = edge_n[e] + (edge_n[e+1] if e+1<len(edge_n) else 0); n1/=np.linalg.norm(n1)
            else:
                n0 = n1 = edge_n[e]
            base = len(self.P)
            for s in range(segs+1):
                a = 2*math.pi*s/segs; ca,sa = math.cos(a), math.sin(a)
                for (r,y),n,v in (((r0,y0),n0,length[e]),((r1,y1),n1,length[e+1])):
                    self.P.append((cx+r*ca, cy+y, cz+r*sa))
                    self.N.append((n[0]*ca, n[1], n[0]*sa))
                    self.UV.append((a*0.1, -v))
            for s in range(segs):
                i00, i01 = base+2*s, base+2*s+1
                i10, i11 = base+2*(s+1), base+2*(s+1)+1
                self.tri(i00,i01,i11); self.tri(i00,i11,i10)

    def tris(self): return len(self.I)//3

def write_glb(path, mesh_name, prims, materials):
    """prims: list of (Prim, material index) -> one mesh with several primitives (= material slots in UE)"""
    bin_data = bytearray(); views=[]; accessors=[]; gl_prims=[]
    def add_view(data, target):
        while len(bin_data) % 4: bin_data.append(0)
        off=len(bin_data); bin_data.extend(data)
        views.append({"buffer":0,"byteOffset":off,"byteLength":len(data),"target":target})
        return len(views)-1
    for prim, mat in prims:
        P=np.array(prim.P,np.float32); N=np.array(prim.N,np.float32)
        UV=np.array(prim.UV,np.float32); I=np.array(prim.I,np.uint32)
        acc={}
        for key,arr,typ in (("POSITION",P,"VEC3"),("NORMAL",N,"VEC3"),("TEXCOORD_0",UV,"VEC2")):
            v=add_view(arr.tobytes(),34962)
            a={"bufferView":v,"componentType":5126,"count":len(arr),"type":typ}
            if key=="POSITION": a["min"]=P.min(0).tolist(); a["max"]=P.max(0).tolist()
            accessors.append(a); acc[key]=len(accessors)-1
        v=add_view(I.tobytes(),34963)
        accessors.append({"bufferView":v,"componentType":5125,"count":len(I),"type":"SCALAR"})
        gl_prims.append({"attributes":acc,"indices":len(accessors)-1,"material":mat,"mode":4})
    while len(bin_data) % 4: bin_data.append(0)
    gltf={"asset":{"version":"2.0","generator":"HorrorTemplate power builder"},
          "scene":0,"scenes":[{"nodes":[0]}],
          "nodes":[{"name":mesh_name,"mesh":0}],
          "meshes":[{"name":mesh_name,"primitives":gl_prims}],
          "materials":materials,
          "buffers":[{"byteLength":len(bin_data)}],
          "bufferViews":views,"accessors":accessors}
    js=json.dumps(gltf,separators=(",",":")).encode()
    while len(js)%4: js+=b" "
    out=struct.pack("<III",0x46546C67,2,12+8+len(js)+8+len(bin_data))
    out+=struct.pack("<II",len(js),0x4E4F534A)+js
    out+=struct.pack("<II",len(bin_data),0x004E4942)+bytes(bin_data)
    open(path,"wb").write(out)
    return sum(p.tris() for p,_ in prims)

def mat(name, rgb, metallic=0.0, rough=0.8, emissive=None):
    m={"name":name,"pbrMetallicRoughness":{"baseColorFactor":[*rgb,1.0],"metallicFactor":metallic,"roughnessFactor":rough}}
    if emissive: m["emissiveFactor"]=list(emissive)
    return m

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
MESHES = {}   # name -> list of (Prim, rgb) for the preview

def save(name, parts, materials):
    tris = write_glb(f"{OUT}/{name}.glb", name, parts, materials)
    MESHES[name] = [(p, materials[m]["pbrMetallicRoughness"]["baseColorFactor"][:3]) for p,m in parts]
    print(f"{name}: {tris} tris")


OUT = sys.argv[1] if len(sys.argv) > 1 else "."
MESHES = {}

def save(name, parts, materials):
    tris = write_glb(f"{OUT}/{name}.glb", name, parts, materials)
    MESHES[name] = [(p, materials[m]["pbrMetallicRoughness"]["baseColorFactor"][:3]) for p,m in parts]
    print(f"{name}: {tris} tris")

# ------------------------------------------------------------------ wardrobe
W, H, D, t = 1.00, 2.00, 0.60, 0.02
PLINTH = 0.08
body, metal = Prim(), Prim()
body.add((0, 0, -D), (W, H, -D + t))                 # back
body.add((0, 0, -D), (t, H, 0))                       # left side
body.add((W - t, 0, -D), (W, H, 0))                   # right side
body.add((0, H - t, -D), (W, H, 0))                   # top
body.add((t, PLINTH, -D), (W - t, PLINTH + t, 0))     # floor of the cabinet
body.add((t, 0, -0.04), (W - t, PLINTH, -0.02))       # plinth front, set back
body.add((-0.015, H, -D - 0.015), (W + 0.015, H + 0.04, 0.03))   # cornice
body.add((W / 2 - 0.01, PLINTH + t, -D + t), (W / 2 + 0.01, PLINTH + 0.25, -0.05))  # low middle divider (drawer front)
for x in (t, W - t):                                  # clothes rod brackets
    metal.add((x - 0.005 if x > W / 2 else x, 1.66, -D / 2 - 0.02), (x + 0.005 if x < W / 2 else x, 1.74, -D / 2 + 0.02))
metal.add((t, 1.695, -D / 2 - 0.012), (W - t, 1.715, -D / 2 + 0.012))   # clothes rod
save("SM_Wardrobe_Body", [(body, 0), (metal, 1)],
     [mat("M_Wardrobe_Wood", (0.30, 0.20, 0.12), 0.0, 0.65), mat("M_Wardrobe_Metal", (0.5, 0.48, 0.45), 1.0, 0.4)])

DT = 0.02
GAP = 0.0075                                          # half of the 1.5 cm slit
def door(sign):
    """sign +1: hinge at x=0, door towards +x (DoorA). -1: hinge at x=0, door towards -x (DoorB)"""
    leaf, knob = Prim(), Prim()
    x0, x1 = 0.003, W / 2 - GAP
    lo, hi = (x0, x1) if sign > 0 else (-x1, -x0)
    leaf.add((lo, PLINTH + 0.005, 0.0), (hi, H - 0.03, DT))
    # raised panels on the front: tall lower, short upper
    px0, px1 = (x0 + 0.07, x1 - 0.07)
    plo, phi = (px0, px1) if sign > 0 else (-px1, -px0)
    leaf.add((plo, PLINTH + 0.12, DT), (phi, 1.30, DT + 0.008))
    leaf.add((plo, 1.40, DT), (phi, H - 0.12, DT + 0.008))
    # knob near the slit
    kx = (x1 - 0.05) * sign
    knob.lathe([(0, 0.022), (0.012, 0.022), (0.014, 0.012), (0.006, 0.0), (0, 0)], segs=16, center=(0, 0, 0))
    # lathe makes a vertical knob; rebuild it pointing forward (+Z): rotate points (x,y,z) -> (x, z, -y)
    P = [(kx + p[0], 1.05 + p[2], DT + 0.008 + p[1]) for p in knob.P]
    N = [(n[0], n[2], n[1]) for n in knob.N]
    knob.P, knob.N = P, N
    # re-wind every triangle against its normals after the rotation
    I = knob.I; knob.I = []
    for k in range(0, len(I), 3):
        knob.tri(I[k], I[k+1], I[k+2])
    return leaf, knob

for name, sign in (("SM_Wardrobe_DoorA", 1), ("SM_Wardrobe_DoorB", -1)):
    leaf, knob = door(sign)
    save(name, [(leaf, 0), (knob, 1)],
         [mat("M_Wardrobe_Wood", (0.30, 0.20, 0.12), 0.0, 0.65), mat("M_Wardrobe_Metal", (0.5, 0.48, 0.45), 1.0, 0.4)])

# ------------------------------------------------------------------ bed
L, BW = 2.0, 1.0
wood, cloth, blanket = Prim(), Prim(), Prim()
for x in (-L / 2, L / 2 - 0.07):
    for z in (-BW / 2, BW / 2 - 0.07):
        wood.add((x, 0, z), (x + 0.07, 0.42, z + 0.07))                 # legs
wood.add((-L / 2, 0.30, -BW / 2), (L / 2, 0.42, -BW / 2 + 0.03))        # side rails
wood.add((-L / 2, 0.30, BW / 2 - 0.03), (L / 2, 0.42, BW / 2))
wood.add((-L / 2 + 0.07, 0.38, -BW / 2), (L / 2 - 0.07, 0.40, BW / 2))  # slats board
wood.add((-L / 2 - 0.04, 0.0, -BW / 2), (-L / 2, 1.00, BW / 2))         # headboard
wood.add((L / 2, 0.0, -BW / 2), (L / 2 + 0.04, 0.62, BW / 2))           # footboard
cloth.add((-L / 2 + 0.02, 0.40, -BW / 2 + 0.02), (L / 2 - 0.02, 0.58, BW / 2 - 0.02))   # mattress
cloth.add((-L / 2 + 0.06, 0.58, -0.32), (-L / 2 + 0.42, 0.68, 0.32))    # pillow
blanket.add((-L / 2 + 0.45, 0.58, -BW / 2 - 0.02), (L / 2 - 0.0, 0.615, BW / 2 + 0.02))  # top
blanket.add((-L / 2 + 0.45, 0.36, -BW / 2 - 0.035), (L / 2 - 0.0, 0.615, -BW / 2 - 0.02)) # hanging sides
blanket.add((-L / 2 + 0.45, 0.36, BW / 2 + 0.02), (L / 2 - 0.0, 0.615, BW / 2 + 0.035))
save("SM_Bed", [(wood, 0), (cloth, 1), (blanket, 2)],
     [mat("M_Bed_Wood", (0.28, 0.18, 0.11), 0.0, 0.7), mat("M_Bed_Linen", (0.80, 0.78, 0.72), 0.0, 0.9),
      mat("M_Bed_Blanket", (0.35, 0.12, 0.10), 0.0, 0.95)])
