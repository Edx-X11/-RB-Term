"""Inno Setup wizard pictures in E_DX Rose: the tall side picture and the small header icon, at 100% and 200%."""
import subprocess, sys, os
from PIL import Image, ImageDraw, ImageFont
svg, name, out = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(out, exist_ok=True)
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FONT2 = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
def icon(px):
    subprocess.run(["rsvg-convert", "-w", str(px), "-h", str(px), svg, "-o", "/tmp/art/i.png"], check=True)
    return Image.open("/tmp/art/i.png").convert("RGBA")
def side(scale):
    w, h = 164 * scale, 314 * scale
    img = Image.new("RGB", (w, h))
    top, bot = (0x24, 0x13, 0x1b), (0x0f, 0x08, 0x0c)
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / (h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)))
    # soft glass panes, like the RBiPlane wallpaper
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    for x, y, s, a in ((-30, 200, 120, 26), (70, 236, 110, 20)):
        ld.rounded_rectangle([x * scale, y * scale, (x + s) * scale, (y + s * 0.7) * scale], radius=10 * scale,
                             fill=(0xe7, 0xa3, 0xad, a), outline=(0xe7, 0xa3, 0xad, a + 30), width=scale)
    img.paste(layer, (0, 0), layer)
    ic = icon(96 * scale)
    img.paste(ic, ((w - ic.width) // 2, 40 * scale), ic)
    d = ImageDraw.Draw(img)
    f = ImageFont.truetype(FONT, 17 * scale)
    tw = d.textlength(name, font=f)
    d.text(((w - tw) / 2, 150 * scale), name, font=f, fill=(0xf3, 0xc1, 0xc9))
    f2 = ImageFont.truetype(FONT2, 9 * scale)
    sub = "RBIndustries · E_DX Rose"
    d.text(((w - d.textlength(sub, font=f2)) / 2, 176 * scale), sub, font=f2, fill=(0xc4, 0x6b, 0x78))
    return img
def small(scale):
    s = 55 * scale
    img = Image.new("RGB", (s, s), (255, 255, 255))
    ic = icon(s)
    img.paste(ic, (0, 0), ic)
    return img
for scale in (1, 2):
    side(scale).save(f"{out}/wizard{'' if scale == 1 else '-200'}.bmp")
    small(scale).save(f"{out}/wizard-small{'' if scale == 1 else '-200'}.bmp")
