"""Recolor the Hero Knight 2 dash strip into the Hero Knight palette.

The Dash animation only exists in Hero Knight 2, whose knight wears purple
and orange. The game's hero is the Hero Knight (steel and dark red), so the
strip is remapped color by color. Hero Knight 2 is also drawn smaller (its
idle figure is 39 px tall against 51 px for the Hero Knight), so each frame
is scaled by 4/3 with nearest-neighbour sampling to match the figure
height. Output: assets/derived/hero-dash.png and, from the spin slash used
as the third hit of the ground combo, assets/derived/hero-spin.png (both
187 x 187 frames).

Usage: python tools/derive_hero_dash.py  (needs Pillow)
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
JOBS = [
    (ROOT / "assets/hero/hero-knight-2/Sprites/Dash.png", ROOT / "assets/derived/hero-dash.png"),
    (ROOT / "assets/hero/hero-knight-2/Sprites/Attack.png", ROOT / "assets/derived/hero-spin.png"),
]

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


FRAME_OUT = 187  # 140 * 4 / 3, rounded


def luma(c):
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def nearest_steel(c):
    return min(STEEL, key=lambda s: abs(luma(s) - luma(c)))


def main():
    for src, dst in JOBS:
        derive(src, dst)


def derive(SRC, DST):
    im = Image.open(SRC).convert("RGBA")
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            nr, ng, nb = EXPLICIT.get((r, g, b)) or nearest_steel((r, g, b))
            px[x, y] = (nr, ng, nb, a)
    # Match the Hero Knight figure height: 39 px * 4/3 = 52 px against 51 px.
    frame, scaled = im.height, FRAME_OUT
    out = Image.new("RGBA", (scaled * (im.width // frame), scaled), (0, 0, 0, 0))
    for k in range(im.width // frame):
        cell = im.crop((k * frame, 0, (k + 1) * frame, frame)).resize((scaled, scaled), Image.NEAREST)
        out.paste(cell, (k * scaled, 0))
    im = out
    DST.parent.mkdir(parents=True, exist_ok=True)
    im.save(DST)
    print(f"wrote {DST.relative_to(ROOT)} ({im.width}x{im.height})")


if __name__ == "__main__":
    main()
