"""Build every Shadowstring logo file from one set of numbers.

Usage: python build.py <path to Cinzel-Bold.ttf>
Cinzel (SIL OFL 1.1) is only read here; all letters are written out as
paths, so the SVG files need no font. PNG exports are made by render.js.
"""
import math
import pathlib
import sys

from glyphs import Face

BRAND = pathlib.Path(__file__).resolve().parent.parent

# Palette (see docs/ART_DIRECTION.md, "Palet UI global")
INK = "#0B0E1A"      # Tinta malam
BONE = "#E6DCC6"     # Tulang
BONE_SH = "#A89D88"  # Tulang, sisi bayangan
INK_SH = "#3A3F52"   # shadow side when the blade is drawn in ink
CRIMSON = "#B8332E"  # Benang dalang
EMBER = "#F0A04B"    # Bara
LAMP = "#FFD9A0"     # Kelir, pusat cahaya

face = Face(sys.argv[1])

# ---------------------------------------------------------------- mark
# 240 x 240 grid, centre line x = 120. Module m = 14 (guard thickness).
def ring(cx, cy, R, r):
    return (f'M{cx} {cy-R}a{R} {R} 0 1 1 0 {2*R}a{R} {R} 0 1 1 0-{2*R}z'
            f'M{cx} {cy-r}a{r} {r} 0 1 0 0 {2*r}a{r} {r} 0 1 0 0-{2*r}z')


def blade_parts(light, shade):
    return (
        f'<g fill="{light}" fill-rule="evenodd">'
        # pommel ring: the marionette's head hook
        f'<path d="{ring(120, 26, 10.5, 4.2)}"/>'
        # grip in three wraps with true gaps, widening toward the guard
        f'<path d="M114.6 38.5h10.8l.5 12h-11.8zM114 53h12l.5 11.5h-13zM113.4 67h13.2l.5 11h-14.2z"/>'
        # guard = the puppeteer's control bar; quillons droop to the eyelets
        f'<path d="M110 80h20l52 6.2v7.6L130 98h-20l-52-4.2v-7.6z"/>'
        f'<path d="{ring(49, 89.5, 10, 4)}"/><path d="{ring(191, 89.5, 10, 4)}"/>'
        # blade, lit half
        f'<path d="M107 98h13v137l-11.5-34.5L107 108z"/>'
        f'</g>'
        # blade, shadow half: the ridge splits light from shadow
        f'<path fill="{shade}" d="M120 98h13v10l-1.5 92.5L120 235z"/>'
    )


def strings(color, top=0):
    # Three strings like a marionette control. Left and centre are whole.
    # The right one is cut on a single slash: the upper end hangs, the stub
    # still tied to the eyelet swings outward.
    w = 1.6
    return (
        f'<g fill="{color}">'
        f'<path d="M{120-w} {top}h{2*w}V16h-{2*w}z"/>'
        f'<path d="M{49-w} {top}h{2*w}V80h-{2*w}z"/>'
        f'<path d="M{191-w} {top}h{2*w}V44.5l-{2*w} 3.8z"/>'
        f'<path transform="rotate(24 191 80)" d="M{191-w} 62.6l{2*w}-3.8V80h-{2*w}z"/>'
        f'</g>'
    )


def mark(light=BONE, shade=BONE_SH, string=CRIMSON, top=0):
    return strings(string, top) + blade_parts(light, shade)


def svg(w, h, body, extra=""):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w:g} {h:g}" '
            f'width="{w:g}" height="{h:g}"{extra}>{body}</svg>\n')


def write(name, text):
    (BRAND / name).write_text(text, encoding="utf-8")


# ------------------------------------------------------------ wordmark
CAP = 70.0
TRACK = 64  # /1000 em
KERN = {"AD": -10, "DO": 0, "OW": -26, "WS": -6, "ST": -14, "TR": -10, "RI": 4}


def t_sword(x, baseline, s, fill, shade):
    """The T of STRING redrawn as the mark's sword: the bar is the control
    bar with its two eyelets, the stem is the blade. Font units, 0..667."""
    def P(u, v):
        return f"{x + u * s:.2f} {baseline - v * s:.2f}"
    def rg(cu, cv, R, r):
        cx, cy = x + cu * s, baseline - cv * s
        R, r = R * s, r * s
        return (f"M{cx:.2f} {cy-R:.2f}a{R:.2f} {R:.2f} 0 1 1 0 {2*R:.2f}a{R:.2f} {R:.2f} 0 1 1 0-{2*R:.2f}z"
                f"M{cx:.2f} {cy-r:.2f}a{r:.2f} {r:.2f} 0 1 0 0 {2*r:.2f}a{r:.2f} {r:.2f} 0 1 0 0-{2*r:.2f}z")
    guard = (f"M{P(254, 722)}L{P(414, 722)}L{P(580, 704)}L{P(580, 640)}L{P(414, 624)}"
             f"L{P(254, 624)}L{P(88, 640)}L{P(88, 704)}z")
    lit = f"M{P(259, 624)}L{P(334, 624)}L{P(334, -18)}L{P(259, 170)}z"
    dark = f"M{P(334, 624)}L{P(409, 624)}L{P(409, 170)}L{P(334, -18)}z"
    return (f'<path fill="{fill}" fill-rule="evenodd" d="{guard}{rg(62, 672, 62, 24)}{rg(606, 672, 62, 24)}{lit}"/>'
            f'<path fill="{shade}" d="{dark}"/>')


def wordmark_body(x0, baseline, cap, fill, string, shade=None):
    run, end = face.run("SHADOWSTRING", cap, x0, baseline, TRACK, KERN)
    s = cap / face.cap
    parts = [f'<g fill="{fill}">']
    for i, (ch, d, x, adv) in enumerate(run):
        if i == 7:   # the T of STRING
            continue
        parts.append(f'<path d="{d}"/>')
    parts.append("</g>")
    parts.append(t_sword(run[7][2], baseline, s, fill, shade or fill))
    return "".join(parts), end


def wordmark(fill, string, shade=None):
    pad = 6
    body, end = wordmark_body(4, pad + CAP, CAP, fill, string, shade)
    return svg(end + 4, CAP + 2 * pad + 3, body)


# -------------------------------------------------------------- lockup
def lockup(light, shade, string, word):
    # Mark at 216 units tall, 0.75m gap, wordmark cap = 0.32 of mark height,
    # cap middle on the mark's optical centre (guard line, y = 91).
    k = 0.9
    mark_w = 240 * k
    cap = 0.32 * 240 * k
    gap = 30
    mid = 91 * k + 0
    baseline = mid + cap / 2
    body, end = wordmark_body(mark_w + gap, baseline, cap, word, string, shade)
    w = end + 6
    h = 240 * k
    return svg(w, h, f'<g transform="scale({k})">{mark(light, shade, string)}</g>{body}')


# -------------------------------------------------------------- emblem
def arch(inset=0.0, xl=20.0, xr=220.0, spring=150.0, bottom=318.0, k=0.78):
    """Pointed (drop) arch. Both arcs keep their centres when inset, so the
    keyline and the lit screen stay exactly parallel."""
    span = xr - xl
    R = k * span
    c_left, c_right = xl + R, xr - R          # centre of left arc lies right
    r = R - inset
    x0, x1 = xl + inset, xr - inset
    mid = (xl + xr) / 2
    apex_y = spring - math.sqrt(r * r - (mid - c_right) ** 2)
    b = bottom - inset
    return (f"M{x0:.2f} {b:.2f}V{spring:.2f}A{r:.2f} {r:.2f} 0 0 1 {mid:.2f} {apex_y:.2f}"
            f"A{r:.2f} {r:.2f} 0 0 1 {x1:.2f} {spring:.2f}V{b:.2f}z")


def screen_defs(pid):
    return (f'<defs><radialGradient id="{pid}" cx="50%" cy="40%" r="64%">'
            f'<stop offset="0" stop-color="{LAMP}"/><stop offset=".42" stop-color="{EMBER}"/>'
            f'<stop offset=".8" stop-color="#7A321A"/><stop offset="1" stop-color="#26110C"/>'
            f'</radialGradient></defs>')


def emblem():
    # A lancet window lit from behind: the shadow-play screen and the
    # cathedral in one frame. The sword hangs on it as a silhouette.
    inner = arch(9)
    body = (screen_defs("g")
            + f'<clipPath id="c"><path d="{inner}"/></clipPath>'
            + f'<path d="{arch(0)}" fill="none" stroke="{BONE}" stroke-width="3.5"/>'
            + f'<path d="{inner}" fill="url(#g)"/>'
            + f'<g clip-path="url(#c)"><g transform="translate(25.5 70) scale(.7875)">{mark(INK, INK, INK, -100)}</g>'
            + '</g>')
    return svg(240, 320, body)


def app_icon(size=512):
    k = size / 240
    body = (screen_defs("a")
            + f'<rect width="240" height="240" fill="url(#a)"/>'
            + f'<g transform="translate(27 20) scale(.775)">{mark(INK, "#20130F", INK, -40)}</g>')
    return svg(240, 240, body).replace('width="240" height="240"', f'width="{size}" height="{size}"', 1)


def favicon():
    # Redrawn on a 32 grid in whole pixels, not shrunk. Strings and ring
    # holes go; the cut string stays as a 2 px stub because it is the idea.
    body = (f'<rect width="32" height="32" rx="3" fill="{INK}"/>'
            f'<g fill="{BONE}">'
            f'<rect x="15" y="2" width="2" height="3"/>'
            f'<rect x="14" y="5" width="4" height="5"/>'
            f'<rect x="5" y="10" width="22" height="3"/>'
            f'<rect x="14" y="13" width="2" height="13"/>'
            f'<path d="M14 26h2v4z"/>'
            f'</g>'
            f'<g fill="{BONE_SH}"><rect x="16" y="13" width="2" height="13"/><path d="M16 26h2l-2 4z"/></g>'
            f'<g fill="{CRIMSON}"><rect x="5" y="2" width="2" height="8"/><rect x="25" y="2" width="2" height="3"/><path d="M25 7h2v3h-2z" transform="rotate(20 26 10)"/></g>')
    return svg(32, 32, body)


# --------------------------------------------------------------- write
write("shadowstring-mark.svg", svg(240, 240, mark()))
write("shadowstring-mark-ink.svg", svg(240, 240, mark(INK, INK_SH, CRIMSON)))
write("shadowstring-mark-mono.svg", svg(240, 240, mark("currentColor", "currentColor", "currentColor")))
write("shadowstring-wordmark.svg", wordmark(BONE, CRIMSON, BONE_SH))
write("shadowstring-wordmark-ink.svg", wordmark(INK, CRIMSON, INK_SH))
write("shadowstring-lockup.svg", lockup(BONE, BONE_SH, CRIMSON, BONE))
write("shadowstring-lockup-ink.svg", lockup(INK, INK_SH, CRIMSON, INK))
write("shadowstring-emblem.svg", emblem())
write("shadowstring-app-icon.svg", app_icon())
write("favicon.svg", favicon())
print("ok")
