# Battlezone's app icon (icons/app.png) redrawn at full size for Android:
#   python3 tools/make_android_icons.py android/app/src/main/res
import sys
from PIL import Image, ImageDraw, ImageFilter
res = sys.argv[1]
GREEN = (120, 255, 136, 255)
# Measured from icons/app.png (128 px): apex, left, right, front corners.
P = {'apex': (63.5, 41), 'left': (21.5, 78), 'right': (105.5, 78), 'front': (63.5, 89.5)}
EDGES = [('apex', 'left'), ('apex', 'right'), ('left', 'front'), ('front', 'right'), ('apex', 'front')]

def pyramid(size, span):
    """The pyramid on transparent, `span` px wide, centred in a size x size square."""
    k = 8
    big = size * k
    s = span / (105.5 - 21.5) * k
    cx, cy = (21.5 + 105.5) / 2, (41 + 89.5) / 2
    pt = lambda n: (big / 2 + (P[n][0] - cx) * s, big / 2 + (P[n][1] - cy) * s)
    w = max(1, round(2.6 * s))
    glow = Image.new('RGBA', (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(glow)
    for a, b in EDGES:
        d.line([pt(a), pt(b)], fill=(70, 200, 85, 150), width=w * 4)
    glow = glow.filter(ImageFilter.GaussianBlur(w * 2))
    d = ImageDraw.Draw(glow)
    for a, b in EDGES:
        d.line([pt(a), pt(b)], fill=GREEN, width=w)
    for n in P:
        x, y = pt(n)
        d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=GREEN)
    return glow.resize((size, size), Image.LANCZOS)

# Adaptive icon foreground: 432 px, the launcher's mask keeps the middle 288.
pyramid(432, 230).save(f'{res}/drawable-nodpi/ic_launcher_foreground.png')

# Older launchers: a rounded black square as on desktop.
size = 144
k = 4
icon = Image.new('RGBA', (size * k, size * k), (0, 0, 0, 0))
ImageDraw.Draw(icon).rounded_rectangle([0, 0, size * k - 1, size * k - 1], radius=26 * k, fill=(0, 0, 0, 255))
icon = icon.resize((size, size), Image.LANCZOS)
icon.alpha_composite(pyramid(size, 96))
icon.save(f'{res}/mipmap-xxhdpi/ic_launcher.png')
