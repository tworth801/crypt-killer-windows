"""Draws res/icon.ico from scratch (own artwork, nothing from the game): a skull in a crypt doorway with a crosshair."""
import math, sys
from PIL import Image, ImageDraw, ImageFilter
N = 1024
def draw(small):
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    def arch(m, c): d.pieslice((m, m, N - m, N - m), 180, 360, fill=c); d.rectangle((m, N // 2, N - m, N - m // 2), fill=c)
    arch(24, (28, 24, 34, 255)); arch(48, (112, 106, 124, 255))
    if not small:                                             # joints between the stones of the arch
        for a in range(200, 341, 28): d.line([(512 + r * math.cos(math.radians(a)), 512 + r * math.sin(math.radians(a))) for r in (360, 464)], fill=(58, 52, 68, 255), width=12)
        for y in (512, 660, 808): d.line((48, y, 152, y), fill=(58, 52, 68, 255), width=12); d.line((872, y, 976, y), fill=(58, 52, 68, 255), width=12)
    arch(104 if small else 150, (24, 16, 30, 255))
    glow = Image.new('RGBA', (N, N), (0, 0, 0, 0)); ImageDraw.Draw(glow).ellipse((250, 260, 774, 860), fill=(120, 40, 190, 230)); glow = glow.filter(ImageFilter.GaussianBlur(70))
    mask = Image.new('L', (N, N), 0); md = ImageDraw.Draw(mask); m = 104 if small else 150; md.pieslice((m, m, N - m, N - m), 180, 360, fill=255); md.rectangle((m, 512, N - m, N - m // 2), fill=255)
    im.paste(Image.alpha_composite(im, glow), (0, 0), mask); d = ImageDraw.Draw(im)
    k = 1.22 if small else 1; P = lambda x, y: (512 + (x - 512) * k, 560 + (y - 560) * k); B = lambda a, b, c, e: P(a, b) + P(c, e)
    bone, shade, dark = (240, 230, 204, 255), (190, 174, 142, 255), (26, 14, 30, 255)
    d.rounded_rectangle(B(384, 640, 640, 836), 60, fill=shade); d.ellipse(B(280, 288, 744, 716), fill=shade)
    d.rounded_rectangle(B(392, 630, 624, 818), 50, fill=bone); d.ellipse(B(290, 284, 726, 696), fill=bone)
    d.ellipse(B(344, 470, 488, 626), fill=dark); d.ellipse(B(536, 470, 680, 626), fill=dark)
    d.polygon([P(512, 612), P(472, 692), P(552, 692)], fill=dark)
    for x in ((460, 512, 564) if not small else (512,)): d.line([P(x, 744), P(x, 822)], fill=dark, width=int((16 if not small else 40) * k))
    red, w = (232, 44, 36, 255), 70 if small else 34; r = 330 if small else 300; c = (512, 548)
    if not small: d.ellipse((c[0] - r, c[1] - r, c[0] + r, c[1] + r), outline=red, width=w)
    a, b = (r - 40, r + 110) if small else (r - 90, r + 70)
    for x, y in ((1, 0), (-1, 0), (0, 1), (0, -1)): d.line((c[0] + x * a, c[1] + y * a, c[0] + x * b, c[1] + y * b), fill=red, width=w)
    e = 44 if small else 26; q = P(608, 548); d.ellipse((q[0] - e, q[1] - e, q[0] + e, q[1] + e), fill=red); q = P(416, 548); d.ellipse((q[0] - e, q[1] - e, q[0] + e, q[1] + e), fill=red)
    return im
sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]; big, tiny = draw(False), draw(True)
ims = [(tiny if s < 40 else big).resize((s, s), Image.LANCZOS) for s in sizes]
ims[-1].save(sys.argv[1], format='ICO', sizes=[(s, s) for s in sizes], append_images=ims[:-1])
if len(sys.argv) > 2:
    c = Image.new('RGB', (1000, 480), (240, 240, 240)); ImageDraw.Draw(c).rectangle((500, 0, 1000, 480), fill=(30, 32, 38))
    for X in (0, 500):
        c.paste(ims[-1], (X + 5, 5), ims[-1]); x = X + 5
        for i in ims[:-2]: c.paste(i, (x, 280), i); x += i.width + 8
        for n, Y in ((0, 5), (3, 180)): z = ims[n].resize((160, 160), 0); c.paste(z, (X + 290, Y), z)
    c.save(sys.argv[2])
