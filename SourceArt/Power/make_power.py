"""Builds the power test meshes (glTF 2.0 .glb, meters, +Y up) into the folder given as argv[1]:

  SM_LightSwitch_Plate  + SM_LightSwitch_Rocker   shared origin = rocker pivot (plate front, centre)
  SM_Lamp_Pendant       + SM_Lamp_Bulb            shared origin = ceiling mount point; bulb centre at Y -0.69
  SM_FuseBox_Body       + SM_FuseBox_Door         shared origin = door hinge axis, bottom of the box

Wall pieces: the wall side is -Z, the front faces +Z. Pairs share their origin, so the second mesh
goes at relative location 0 and rotates around its own pivot (rocker tilt, door hinge)."""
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

# ------------------------------------------------------------------ light switch
# old 80x120 mm plate, rocker 26x44 mm. Origin = rocker pivot on the plate's front face.
PW, PH, PT = 0.080, 0.120, 0.009
plate = Prim()
plate.add((-PW/2,-PH/2,-PT),(PW/2,PH/2,-0.0015))                 # plate
plate.add((-PW/2+0.004,-PH/2+0.004,-0.0015),(PW/2-0.004,PH/2-0.004,0.0))   # raised centre
# bezel around the rocker opening
OW, OH, B = 0.030, 0.048, 0.003
plate.add((-OW/2-B,-OH/2-B,0.0),(OW/2+B,-OH/2,0.003))
plate.add((-OW/2-B, OH/2,0.0),(OW/2+B, OH/2+B,0.003))
plate.add((-OW/2-B,-OH/2,0.0),(-OW/2,OH/2,0.003))
plate.add(( OW/2,-OH/2,0.0),( OW/2+B,OH/2,0.003))
# screws
screw = Prim()
for y in (-0.045, 0.045):
    screw.lathe([(0,0.0017),(0.0035,0.0017),(0.0035,0)], segs=12, center=(0,y,0))
plastic = mat("M_Switch_Plastic",(0.80,0.76,0.66),0.0,0.55)
save("SM_LightSwitch_Plate",[(plate,0),(screw,1)],[plastic, mat("M_Switch_Screw",(0.6,0.58,0.55),1.0,0.4)])

# rocker: rotate it around its width axis (about +-10 deg) for on / off
rocker = Prim()
rocker.add((-0.013,-0.022,-0.005),(0.013,0.022,0.006))
rocker.add((-0.0125,0.004,0.006),(0.0125,0.020,0.008))          # raised upper half = "press here"
save("SM_LightSwitch_Rocker",[(rocker,0)],[plastic])

# ------------------------------------------------------------------ pendant lamp
# origin = ceiling mount point, hangs down -Y. Enamel shade, cloth cord, bakelite socket.
lamp_metal, lamp_dark = Prim(), Prim()
lamp_dark.lathe([(0,0),(0.055,0),(0.055,-0.006),(0.045,-0.028),(0,-0.028)], segs=32)      # canopy
lamp_dark.lathe([(0.004,-0.028),(0.004,-0.585)], segs=10)                                   # cord
lamp_dark.lathe([(0,-0.585),(0.012,-0.585),(0.019,-0.600),(0.019,-0.655),(0.016,-0.660),(0,-0.660)], segs=24) # socket
# shade, a closed loop (= real thickness): collar top, outside down, rim, inside up, back to the collar
outer = [(0.024,-0.612),(0.045,-0.635),(0.090,-0.690),(0.160,-0.770),(0.185,-0.800)]
inner = [(0.157,-0.773),(0.087,-0.693),(0.042,-0.638),(0.020,-0.615)]
lamp_metal.lathe([(0.020,-0.600),(0.024,-0.600)]+outer+[(0.182,-0.802)]+inner+[(0.020,-0.600)], segs=40)
save("SM_Lamp_Pendant",[(lamp_metal,0),(lamp_dark,1)],
     [mat("M_Lamp_Shade",(0.12,0.22,0.16),0.2,0.35), mat("M_Lamp_Dark",(0.04,0.035,0.03),0.0,0.6)])

# bulb: separate mesh so it can skip shadows (the light sits inside it). Centre at Y -0.69
bulb, base = Prim(), Prim()
# walk from the neck down the outside of the glass (a sphere r 0.03 around y -0.695) to the bottom tip
prof=[(0.013,-0.658),(0.014,-0.664)]
for i in range(1,17):
    a=math.pi*i/16
    r=0.030*math.sin(a); y=-0.695+0.030*math.cos(a)
    if y < -0.672: prof.append((r,y))
bulb.lathe(prof, segs=28, smooth=True)
base.lathe([(0,-0.640),(0.0135,-0.640),(0.0135,-0.658),(0.012,-0.660)], segs=20)
save("SM_Lamp_Bulb",[(bulb,0),(base,1)],
     [mat("M_Lamp_Bulb",(1.0,0.92,0.75),0.0,0.2,emissive=(1.0,0.85,0.6)), mat("M_Lamp_BulbBase",(0.7,0.65,0.5),1.0,0.4)])

# ------------------------------------------------------------------ fuse box
# painted steel box 30x40x11 cm, open front, two DIN rows of breakers + main switch.
# origin = door hinge axis (front-left edge of the box), bottom. Box spans X 0..W, Z -D..0.
W, H, D, t = 0.30, 0.40, 0.11, 0.008
body, plast, accent, toggles = Prim(), Prim(), Prim(), Prim()
body.add((0,0,-D),(W,H,-D+t))            # back
body.add((0,0,-D),(t,H,0))               # left
body.add((W-t,0,-D),(W,H,0))             # right
body.add((0,0,-D),(W,t,0))               # bottom
body.add((0,H-t,-D),(W,H,0))             # top
body.add((t,t,-0.004),(W-t,t+0.006,0))   # front lip, bottom (stops the door)
body.add((0.10,H,-0.075),(0.13,H+0.30,-0.045))           # conduit going up the wall
body.add((0.09,H,-0.085),(0.14,H+0.02,-0.035))           # gland
zb, zf = -D+t, -D+t+0.062                # breaker depth range
for ry in (0.235, 0.085):
    body.add((t+0.004,ry+0.020,zb),(W-t-0.004,ry+0.035,zb+0.008))   # DIN rail
for row, ry in enumerate((0.235, 0.085)):
    x = t+0.016
    if row == 0:                          # main switch, 3 modules wide, red lever
        plast.add((x,ry,zb),(x+0.054,ry+0.090,zf))
        accent.add((x+0.012,ry+0.040,zf),(x+0.042,ry+0.050,zf+0.010))
        accent.add((x+0.012,ry+0.048,zf+0.010),(x+0.042,ry+0.060,zf+0.022))
        x += 0.060
    while x+0.018 <= W-t-0.012:
        plast.add((x,ry,zb),(x+0.0175,ry+0.090,zf))
        plast.add((x+0.002,ry+0.012,zf),(x+0.0155,ry+0.020,zf+0.002))   # label window
        toggles.add((x+0.0055,ry+0.041,zf),(x+0.012,ry+0.054,zf+0.010)) # toggle
        x += 0.018
save("SM_FuseBox_Body",[(body,0),(plast,1),(accent,2),(toggles,3)],
     [mat("M_FuseBox_Paint",(0.33,0.36,0.32),0.6,0.55), mat("M_FuseBox_Plastic",(0.82,0.80,0.74),0.0,0.5),
      mat("M_FuseBox_Accent",(0.55,0.04,0.03),0.0,0.45), mat("M_FuseBox_Toggle",(0.06,0.06,0.06),0.0,0.5)])

# door: hinge on the left edge (X 0), opens outwards. Handle + warning sign on the front
door, sign, handle = Prim(), Prim(), Prim()
DT = 0.010
door.add((0.002,0.004,0.0),(W,H-0.004,DT))
door.add((W-0.012,0.03,DT),(W,H-0.03,DT+0.004))             # folded edge, latch side
for hy in (0.06, H-0.10):                                    # hinge knuckles
    handle.lathe([(0,0.04),(0.006,0.04),(0.006,0),(0,0)], segs=12, center=(0,hy,0.003))
handle.add((W-0.045,H/2-0.04,DT),(W-0.025,H/2+0.04,DT+0.006))           # latch base
handle.add((W-0.040,H/2-0.010,DT+0.006),(W-0.030,H/2+0.035,DT+0.020))   # latch handle
sign.add((W/2-0.05,H-0.13,DT),(W/2+0.05,H-0.05,DT+0.001))               # yellow warning sign
save("SM_FuseBox_Door",[(door,0),(handle,1),(sign,2)],
     [mat("M_FuseBox_Paint",(0.33,0.36,0.32),0.6,0.55), mat("M_FuseBox_Handle",(0.08,0.08,0.08),0.3,0.5),
      mat("M_FuseBox_Sign",(0.95,0.75,0.08),0.0,0.6)])

# ------------------------------------------------------------------ optional preview (python make_power.py out --preview)
if "--preview" in sys.argv:
    import matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    groups = [("Switch",["SM_LightSwitch_Plate","SM_LightSwitch_Rocker"],(25,-60)),
              ("Lamp",["SM_Lamp_Pendant","SM_Lamp_Bulb"],(15,-60)),
              ("Lamp (below)",["SM_Lamp_Pendant","SM_Lamp_Bulb"],(-35,-60)),
              ("Fuse box",["SM_FuseBox_Body","SM_FuseBox_Door"],(20,-35))]
    fig = plt.figure(figsize=(16,5))
    L = np.array([0.4,0.8,0.5]); L/=np.linalg.norm(L)
    for k,(title,names,(el,az)) in enumerate(groups):
        ax = fig.add_subplot(1,len(groups),k+1,projection="3d")
        allp=[]
        for nm in names:
            for p,rgb in MESHES[nm]:
                P=np.array(p.P); I=np.array(p.I).reshape(-1,3)
                if nm=="SM_FuseBox_Door":     # show it opened 110 deg around the hinge (Y axis)
                    a=math.radians(-110); R=np.array([[math.cos(a),0,math.sin(a)],[0,1,0],[-math.sin(a),0,math.cos(a)]])
                    P=P@R.T
                tri=P[I]; allp.append(P)
                n=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-12
                shade=np.clip(0.35+0.65*np.abs(n@L),0,1)[:,None]
                # matplotlib is Z-up: show glTF (x,y,z) as (x,-z,y)
                tri=tri[:,:,[0,2,1]]; tri[:,:,1]*=-1
                ax.add_collection3d(Poly3DCollection(tri,facecolors=np.array(rgb)*shade,edgecolors="none"))
        allp=np.vstack(allp)[:,[0,2,1]]; allp[:,1]*=-1
        c=(allp.max(0)+allp.min(0))/2; r=(allp.max(0)-allp.min(0)).max()/2
        ax.set_xlim(c[0]-r,c[0]+r); ax.set_ylim(c[1]-r,c[1]+r); ax.set_zlim(c[2]-r,c[2]+r)
        ax.view_init(el,az); ax.set_title(title); ax.set_axis_off()
    plt.tight_layout(); plt.savefig(f"{OUT}/preview.png",dpi=110)
    print("preview.png")
