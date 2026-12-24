"""Three first-round logo concepts. Output: ../explore/concept-*.svg"""
import math, sys, pathlib
from glyphs import Face

OUT = pathlib.Path(__file__).resolve().parent.parent / "explore"
BONE, INK, CRIMSON, EMBER = "#E6DCC6", "#0B0E1A", "#B8332E", "#F0A04B"
face = Face(sys.argv[1])


def wordmark(x, baseline, cap, fill, tracking=80):
    run, end = face.run("SHADOWSTRING", cap, x, baseline, tracking)
    return "".join(f'<path d="{d}"/>' for _, d, _, _ in run), end


def concept_a():
    # Sword hung like a marionette from two shadow strings; the right one is cut.
    s = []
    s.append(f'<g stroke="{CRIMSON}" stroke-width="3" stroke-linecap="butt" fill="none">'
             '<path d="M52 4V81"/><path d="M188 4V38"/><path d="M188 52V81"/></g>')
    # cut ends: small diagonal chips
    s.append(f'<g fill="{EMBER}"><path d="M185 38l6 -4v4z"/><path d="M185 52l6 4v-4z"/></g>')
    s.append(f'<g fill="{BONE}">'
             '<path d="M120 22l10 14-10 14-10-14z"/>'          # pommel
             '<rect x="114" y="52" width="12" height="32"/>'   # grip
             '<rect x="44" y="84" width="152" height="10"/>'   # guard / control bar
             '<circle cx="52" cy="89" r="9"/><circle cx="188" cy="89" r="9"/>'
             '<path d="M106 94h28v104l-14 36-14-36z"/>'          # blade
             '</g>')
    s.append(f'<g fill="{INK}"><circle cx="52" cy="89" r="3.5"/><circle cx="188" cy="89" r="3.5"/>'
             '<rect x="118.5" y="104" width="3" height="88"/></g>')
    return "".join(s)


def concept_b():
    # A moon cleaved by one slash; the string that held it is cut on the same line.
    a = math.radians(-32)
    cx, cy, r = 120, 134, 86
    # slash line through centre, direction (cos a, sin a); halves pushed apart along normal
    nx, ny = -math.sin(a), math.cos(a)
    gap = 5
    def half(sign):
        ox, oy = nx * gap * sign, ny * gap * sign
        # clip each half with a big polygon on its side of the line
        dx, dy = math.cos(a) * 400, math.sin(a) * 400
        px, py = nx * 400 * sign, ny * 400 * sign
        poly = f"{cx-dx},{cy-dy} {cx+dx},{cy+dy} {cx+dx+px},{cy+dy+py} {cx-dx+px},{cy-dy+py}"
        return (f'<clipPath id="h{sign}"><polygon points="{poly}"/></clipPath>'
                f'<g transform="translate({ox:.2f} {oy:.2f})" clip-path="url(#h{sign})">'
                f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{BONE}"/>'
                f'<circle cx="{cx+26}" cy="{cy-18}" r="{r-8}" fill="{INK}"/></g>')
    s = [half(1), half(-1)]
    s.append(f'<path d="M120 0V60" stroke="{CRIMSON}" stroke-width="3"/>')
    s.append(f'<path d="M{cx-120*math.cos(a):.1f} {cy-120*math.sin(a):.1f}L{cx+120*math.cos(a):.1f} {cy+120*math.sin(a):.1f}" stroke="{EMBER}" stroke-width="1.6"/>')
    return "".join(s)


def concept_c():
    # Crescent moon, thorn vine, and the puppeteer's cross hanging inside.
    s = []
    s.append(f'<path fill="{BONE}" fill-rule="evenodd" d="M120 30a90 90 0 1 0 .1 0zM146 38a78 78 0 1 1-.1 0z"/>')
    thorns = []
    for i in range(7):
        t = math.radians(200 - i * 22)
        x, y = 120 + 96 * math.cos(t), 120 + 96 * math.sin(t)
        thorns.append(f'<path d="M{x:.1f} {y:.1f}l{8*math.cos(t+0.6):.1f} {8*math.sin(t+0.6):.1f}" />')
    s.append(f'<g stroke="{BONE}" stroke-width="3" fill="none"><path d="M30 150Q120 250 210 150"/>{"".join(thorns)}</g>')
    s.append(f'<g stroke="{CRIMSON}" stroke-width="2.4"><path d="M120 0V92"/><path d="M96 104V170"/><path d="M144 104V150"/><path d="M144 158V170"/></g>')
    s.append(f'<g fill="{BONE}"><rect x="90" y="92" width="60" height="9"/><rect x="115.5" y="80" width="9" height="36"/></g>')
    return "".join(s)


def board(name, mark):
    words, end = wordmark(300, 150, 44, BONE)
    w = end + 40
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w:.0f} 240">'
           f'<rect width="100%" height="100%" fill="{INK}"/>{mark}'
           f'<g fill="{BONE}">{words}</g></svg>')
    (OUT / f"concept-{name}.svg").write_text(svg, encoding="utf-8")


board("a-hung-blade", concept_a())
board("b-cleaved-moon", concept_b())
board("c-thorn-moon", concept_c())
print("ok")
