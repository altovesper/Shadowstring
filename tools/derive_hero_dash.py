"""Recolor the Hero Knight 2 dash strip into the Hero Knight palette.

The Dash animation only exists in Hero Knight 2, whose knight wears purple
and orange. The game's hero is the Hero Knight (steel and dark red), so the
strip is remapped color by color. Output: assets/derived/hero-dash.png.

Usage: python tools/derive_hero_dash.py  (needs Pillow)
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "assets/hero/hero-knight-2/Sprites/Dash.png"
DST = ROOT / "assets/derived/hero-dash.png"

# Hero Knight 2 color -> Hero Knight color, picked by role (armor, leather, cloth).
EXPLICIT = {
    (68, 43, 97): (65, 78, 83),      # armor shadow
    (98, 80, 126): (102, 121, 128),  # armor mid
    (129, 112, 154): (146, 156, 160),
    (160, 150, 209): (164, 174, 178),  # armor light
    (195, 203, 219): (201, 201, 201),
    (121, 57, 10): (76, 90, 95),     # leather shadow
    (145, 88, 22): (102, 102, 102),  # leather
    (206, 175, 71): (181, 181, 181), # buckle
    (138, 11, 65): (113, 48, 48),    # cloth shadow
    (206, 32, 56): (136, 54, 54),    # cloth
    (37, 42, 50): (51, 60, 63),
    (20, 22, 31): (46, 52, 56),
    (50, 34, 46): (60, 73, 77),
    (252, 252, 252): (246, 244, 244),
}

STEEL = [(51, 60, 63), (65, 78, 83), (76, 90, 95), (102, 121, 128),
         (146, 156, 160), (164, 174, 178), (201, 201, 201), (246, 244, 244)]


def luma(c):
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def nearest_steel(c):
    return min(STEEL, key=lambda s: abs(luma(s) - luma(c)))


def main():
    im = Image.open(SRC).convert("RGBA")
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            nr, ng, nb = EXPLICIT.get((r, g, b)) or nearest_steel((r, g, b))
            px[x, y] = (nr, ng, nb, a)
    DST.parent.mkdir(parents=True, exist_ok=True)
    im.save(DST)
    print(f"wrote {DST.relative_to(ROOT)} ({im.width}x{im.height})")


if __name__ == "__main__":
    main()
