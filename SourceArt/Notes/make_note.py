"""Builds SM_Note_Paper.glb (glTF 2.0, meters, +Y up) into the folder given as argv[1]:
an A5 sheet (14.8 x 21 cm) lying flat, slightly curled, pivot in its centre. Two sides (front +Y, back -Y),
each with full 0..1 UVs, so a paper / handwriting texture maps onto the front. Material slots: front, back."""
import json, math, struct, sys
import numpy as np

class Prim:
    def __init__(self): self.P=[];self.N=[];self.UV=[];self.I=[]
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


def mat(name, rgb, rough=0.9):
    return {"name":name,"pbrMetallicRoughness":{"baseColorFactor":[*rgb,1.0],"metallicFactor":0.0,"roughnessFactor":rough}}

W, L, T = 0.148, 0.210, 0.0003      # width (X), length (Z), half gap between the two sides
NX, NZ = 8, 12
def height(x, z):
    """gentle curl: the long edges lift a little, one corner is dog-eared upwards"""
    h = 0.004*((2*x/W)**2) + 0.002*math.sin(math.pi*(z/L+0.5))
    cx, cz = x - W/2, z - L/2
    d = (cx + cz)                     # corner at +X +Z
    if d > -0.04: h += 6.0*(d+0.04)**2   # up to ~1 cm at the corner
    return h

def sheet(side):
    p = Prim()
    grid = np.zeros((NX+1, NZ+1, 3))
    for i in range(NX+1):
        for k in range(NZ+1):
            x = -W/2 + W*i/NX; z = -L/2 + L*k/NZ
            grid[i,k] = (x, height(x,z), z)
    # normals from the grid (central differences)
    for i in range(NX+1):
        for k in range(NZ+1):
            dx = grid[min(i+1,NX),k]-grid[max(i-1,0),k]; dz = grid[i,min(k+1,NZ)]-grid[i,max(k-1,0)]
            n = np.cross(dz, dx); n /= np.linalg.norm(n)
            if side < 0: n = -n
            p.P.append(tuple(grid[i,k] + n*T)); p.N.append(tuple(n))
            u = i/NX if side > 0 else 1-i/NX
            p.UV.append((u, 1-k/NZ))
    idx = lambda i,k: i*(NZ+1)+k
    for i in range(NX):
        for k in range(NZ):
            a,b,c,d = idx(i,k), idx(i+1,k), idx(i+1,k+1), idx(i,k+1)
            for tri in ((a,b,c),(a,c,d)):
                pa,pb,pc = (np.array(p.P[j]) for j in tri)
                f = np.cross(pb-pa, pc-pa)
                p.I += list(tri) if np.dot(f, p.N[tri[0]]) >= 0 else [tri[0],tri[2],tri[1]]
    return p

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
tris = write_glb(f"{OUT}/SM_Note_Paper.glb", "SM_Note_Paper", [(sheet(1),0),(sheet(-1),1)],
                 [mat("M_Note_Front",(0.86,0.82,0.70)), mat("M_Note_Back",(0.80,0.76,0.64))])
print("SM_Note_Paper:", tris, "tris")
