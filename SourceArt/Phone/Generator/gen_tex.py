import math, random, os, sys
from PIL import Image, ImageDraw, ImageFilter
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
random.seed(7)
# ---- low-poly wallpaper 720x1280
Wd, Hd = 720, 1280
step = 120
pts = {}
for gy in range(-1, Hd//step + 2):
    for gx in range(-1, Wd//step + 2):
        jx = random.uniform(-0.38, 0.38) * step if 0 < gx < Wd//step else 0
        jy = random.uniform(-0.38, 0.38) * step if 0 < gy < Hd//step else 0
        pts[(gx, gy)] = (gx*step + jx, gy*step + jy)
img = Image.new("RGB", (Wd, Hd))
d = ImageDraw.Draw(img)
def col(x, y):
    # radial hue swirl around a warm centre
    cx, cy = Wd*0.55, Hd*0.42
    a = math.atan2(y - cy, x - cx); r = math.hypot(x - cx, y - cy) / (Hd*0.7)
    h = (a / (2*math.pi) + 0.5 + r*0.35) % 1.0
    import colorsys
    l = 0.52 - 0.22*r + random.uniform(-0.06, 0.06)
    s = 0.85
    rr, gg, bb = colorsys.hls_to_rgb(h, max(min(l, 0.7), 0.12), s)
    return (int(rr*255), int(gg*255), int(bb*255))
for gy in range(-1, Hd//step + 1):
    for gx in range(-1, Wd//step + 1):
        a, b, c, e = pts[(gx, gy)], pts[(gx+1, gy)], pts[(gx+1, gy+1)], pts[(gx, gy+1)]
        if random.random() < 0.5:
            tris = [(a, b, c), (a, c, e)]
        else:
            tris = [(a, b, e), (b, c, e)]
        for t in tris:
            mx = sum(p[0] for p in t)/3; my = sum(p[1] for p in t)/3
            d.polygon(t, fill=col(mx, my))
# darken bottom/top for UI legibility
ov = Image.new("L", (Wd, Hd))
od = ImageDraw.Draw(ov)
for y in range(Hd):
    k = max(0, (y - Hd*0.78) / (Hd*0.22)) * 110 + max(0, (Hd*0.12 - y) / (Hd*0.12)) * 90
    od.line([(0, y), (Wd, y)], fill=int(k))
img = Image.composite(Image.new("RGB", (Wd, Hd), (0, 0, 0)), img, ov)
img.save(os.path.join(out, "T_Phone_Wallpaper.png"))

# ---- app icons 256x256, rounded squircle with simple white glyph
S = 256
def base(c1, c2):
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    g = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(g)
    for y in range(S):
        t = y / (S - 1)
        gd.line([(0, y), (S, y)], fill=tuple(int(c1[i]*(1-t) + c2[i]*t) for i in range(3)) + (255,))
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).rounded_rectangle([8, 8, S-9, S-9], radius=56, fill=255)
    im.paste(g, (0, 0), m)
    return im, ImageDraw.Draw(im)
W_ = (255, 255, 255, 255)
# flashlight
im, d = base((255, 196, 60), (235, 120, 20))
d.polygon([(92, 70), (164, 70), (150, 120), (106, 120)], fill=W_)       # head
d.rounded_rectangle([108, 118, 148, 200], radius=8, fill=W_)               # body
d.ellipse([120, 140, 136, 156], fill=(235, 140, 30, 255))                  # switch
for a in (-40, -15, 15, 40):
    x = 128 + 46*math.sin(math.radians(a)); y = 58 - 30*math.cos(math.radians(a))
    x2 = 128 + 70*math.sin(math.radians(a)); y2 = 58 - 52*math.cos(math.radians(a))
    d.line([(x, y + 8), (x2, y2 + 8)], fill=W_, width=9)
im.save(os.path.join(out, "T_App_Flashlight.png"))
# journal
im, d = base((120, 90, 70), (70, 50, 40))
d.rounded_rectangle([76, 56, 186, 204], radius=10, fill=W_)
d.rectangle([76, 56, 96, 204], fill=(200, 190, 180, 255))
for y in (96, 122, 148, 174):
    d.line([(112, y), (170, y)], fill=(120, 90, 70, 255), width=7)
im.save(os.path.join(out, "T_App_Journal.png"))
# messages
im, d = base((90, 220, 120), (30, 160, 70))
d.rounded_rectangle([54, 64, 202, 168], radius=40, fill=W_)
d.polygon([(84, 150), (72, 202), (124, 160)], fill=W_)
for x in (92, 128, 164):
    d.ellipse([x-11, 105, x+11, 127], fill=(40, 170, 80, 255))
im.save(os.path.join(out, "T_App_Messages.png"))
# phone
im, d = base((80, 170, 255), (30, 100, 220))
hand = Image.new("RGBA", (S, S), (0, 0, 0, 0)); hd = ImageDraw.Draw(hand)
hd.rounded_rectangle([108, 40, 148, 216], radius=20, fill=W_)
hd.rounded_rectangle([88, 40, 168, 82], radius=20, fill=W_)
hd.rounded_rectangle([88, 174, 168, 216], radius=20, fill=W_)
hand = hand.rotate(-38, resample=Image.BICUBIC, center=(128, 128))
im.alpha_composite(hand)
im.save(os.path.join(out, "T_App_Phone.png"))
print("ok")
