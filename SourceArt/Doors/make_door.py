"""Builds SM_Door_Leaf.glb and SM_Door_Frame.glb (glTF 2.0, meters, +Y up).
Door pivot = hinge edge, floor level, centre of the thickness. Frame shares the same origin."""
import json, struct, sys
import numpy as np

def box(mn, mx):
    """24 verts (flat normals), UVs in meters projected on each face, 36 indices"""
    x0,y0,z0 = mn; x1,y1,z1 = mx
    faces = [
        # normal, 4 corners (CCW seen from outside), uv axes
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
            # glTF UV origin is top-left: flip V so "up" on the face is up in the texture
            UV.append((sa*c[a], -sb*c[b]))
        I += [base,base+1,base+2, base,base+2,base+3]
    return P,N,UV,I

class Prim:
    def __init__(self): self.P=[];self.N=[];self.UV=[];self.I=[]
    def add(self, mn, mx):
        P,N,UV,I = box(mn,mx); off=len(self.P)
        self.P+=P; self.N+=N; self.UV+=UV; self.I+=[i+off for i in I]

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
    gltf={"asset":{"version":"2.0","generator":"HorrorTemplate door builder"},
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

def mat(name, rgb, metallic=0.0, rough=0.8):
    return {"name":name,"pbrMetallicRoughness":{"baseColorFactor":[*rgb,1.0],"metallicFactor":metallic,"roughnessFactor":rough}}

# ---------------- dimensions (meters)
W, H, T = 0.90, 2.03, 0.04        # leaf width, height, thickness
BOTTOM = 0.008                     # floor gap
HINGE_GAP, LATCH_GAP, TOP_GAP = 0.022, 0.006, 0.010
JAMB, DEPTH = 0.025, 0.14          # jamb board thickness, wall depth
CASING_W, CASING_T = 0.09, 0.015   # trim on both wall faces

# ---------------- leaf
wood=Prim(); metal=Prim()
z=T/2
wood.add((0,BOTTOM,-z),(W,BOTTOM+H,z))
# raised panels on both faces: 2 columns x (lower tall, upper short)
stile, mid, rail_b, rail_m, rail_t = 0.12, 0.10, 0.24, 0.12, 0.16
pw=(W-2*stile-mid)/2
low=(BOTTOM+rail_b, BOTTOM+1.00); up=(BOTTOM+1.00+rail_m, BOTTOM+H-rail_t)
for side in (1,-1):
    for cx in (stile, stile+pw+mid):
        for (ya,yb) in (low,up):
            z0,z1 = (z, z+0.006) if side>0 else (-z-0.006, -z)
            wood.add((cx,ya,z0),(cx+pw,yb,z1))
# lever handles both sides, on the latch edge, pointing towards the hinge
hx, hy = W-0.075, BOTTOM+1.00
for side in (1,-1):
    s=side
    def zz(a,b): return (min(s*a,s*b), max(s*a,s*b))
    metal.add((hx-0.022,hy-0.06,zz(z,z+0.008)[0]),(hx+0.022,hy+0.06,zz(z,z+0.008)[1]))   # rosette
    metal.add((hx-0.008,hy-0.008,zz(z+0.008,z+0.055)[0]),(hx+0.008,hy+0.008,zz(z+0.008,z+0.055)[1]))  # neck
    metal.add((hx-0.12,hy-0.009,zz(z+0.04,z+0.058)[0]),(hx+0.008,hy+0.009,zz(z+0.04,z+0.058)[1]))     # lever
write_glb(sys.argv[1]+"/SM_Door_Leaf.glb","SM_Door_Leaf",[(wood,0),(metal,1)],
          [mat("M_Door_Wood",(0.23,0.14,0.08),0.0,0.7), mat("M_Door_Metal",(0.55,0.53,0.5),1.0,0.35)])

# ---------------- frame (same origin as the leaf's hinge)
frame=Prim()
x_in0, x_in1 = -HINGE_GAP, W+LATCH_GAP          # opening
y_top = BOTTOM+H+TOP_GAP
d=DEPTH/2
frame.add((x_in0-JAMB,0,-d),(x_in0,y_top+JAMB,d))          # hinge jamb
frame.add((x_in1,0,-d),(x_in1+JAMB,y_top+JAMB,d))          # latch jamb
frame.add((x_in0-JAMB,y_top,-d),(x_in1+JAMB,y_top+JAMB,d)) # head
for side in (1,-1):
    z0,z1 = (d, d+CASING_T) if side>0 else (-d-CASING_T, -d)
    frame.add((x_in0-CASING_W,0,z0),(x_in0,y_top+CASING_W,z1))
    frame.add((x_in1,0,z0),(x_in1+CASING_W,y_top+CASING_W,z1))
    frame.add((x_in0-CASING_W,y_top,z0),(x_in1+CASING_W,y_top+CASING_W,z1))
write_glb(sys.argv[1]+"/SM_Door_Frame.glb","SM_Door_Frame",[(frame,0)],
          [mat("M_Door_Frame",(0.42,0.34,0.25),0.0,0.75)])
print("leaf tris", (len(wood.I)+len(metal.I))//3, "frame tris", len(frame.I)//3)
print("opening", x_in0, x_in1, "top", y_top)
