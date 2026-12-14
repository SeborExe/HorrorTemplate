# Camera and Gallery app icons (256x256), same style as gen_tex.py. Usage: python gen_icons_camera.py <out dir>
import os, sys
from PIL import Image, ImageDraw
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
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
# camera: body, bump, lens
im, d = base((120, 125, 135), (60, 62, 70))
d.rounded_rectangle([46, 84, 210, 196], radius=22, fill=W_)
d.rounded_rectangle([96, 62, 160, 96], radius=10, fill=W_)
d.ellipse([88, 100, 168, 180], fill=(70, 72, 80, 255))
d.ellipse([102, 114, 154, 166], fill=W_)
d.ellipse([116, 128, 140, 152], fill=(70, 72, 80, 255))
d.ellipse([176, 98, 192, 114], fill=(70, 72, 80, 255))
im.save(os.path.join(out, "T_App_Camera.png"))
# gallery: picture frame with mountains and sun
im, d = base((255, 120, 150), (200, 60, 160))
d.rounded_rectangle([50, 64, 206, 192], radius=16, fill=W_)
d.rounded_rectangle([64, 78, 192, 178], radius=8, fill=(215, 80, 150, 255))
d.polygon([(64, 178), (112, 116), (146, 158), (162, 140), (192, 178)], fill=W_)
d.ellipse([150, 90, 176, 116], fill=W_)
im.save(os.path.join(out, "T_App_Gallery.png"))
print("ok")
