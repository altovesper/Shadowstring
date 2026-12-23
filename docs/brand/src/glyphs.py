"""Turn Cinzel glyph outlines into SVG path data so no font is needed at runtime."""
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen


class Face:
    def __init__(self, path):
        self.font = TTFont(path)
        self.gs = self.font.getGlyphSet()
        self.cmap = self.font.getBestCmap()
        self.upm = self.font["head"].unitsPerEm
        self.cap = self.font["OS/2"].sCapHeight

    def run(self, text, cap_px, x0, baseline, tracking=0.0, kern=None):
        """Lay out text; returns (list of (char, d, x, advance)), end x.
        tracking is in em/1000 of the font size implied by cap_px."""
        s = cap_px / self.cap
        out, x = [], x0
        for i, ch in enumerate(text):
            g = self.cmap[ord(ch)]
            pen = SVGPathPen(self.gs)
            tp = TransformPen(pen, (s, 0, 0, -s, x, baseline))
            self.gs[g].draw(tp)
            adv = self.gs[g].width * s
            out.append((ch, pen.getCommands(), x, adv))
            x += adv + tracking * self.upm / 1000 * s
            if kern and i + 1 < len(text):
                x += kern.get(ch + text[i + 1], 0) * s
        return out, x - tracking * self.upm / 1000 * s
