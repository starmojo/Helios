#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's logo: the sun of HOME as an engraving, gold on black (specs/screen.md), 128 x 128.
Writes assets/logo.svg and assets/logo.png (Pillow, drawn 4x and scaled down).
  python3 tools/gen_logo.py"""
import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
GROUND, GOLD, GILT, BRONZE = "#0a0907", "#d4af37", "#fade8c", "#5c4620"
C = 64.0                                          # the centre
SUN_R, ORBIT = 19.0, (56.0, 17.5)                 # the sun's radius; the orbit's radii (the screen's 5 / 16)
PLANET_A = math.radians(28)                       # where the ringed planet stands on the orbit (near half)


def rays():
    """(r0, r1, width, colour) along each angle: 60 fine rays, 12 long ones between them"""
    out = []
    for i in range(60):
        a = 2 * math.pi * i / 60
        out.append((a, SUN_R + 3, SUN_R + (9 if i % 2 else 12), 0.9, GOLD))
    for i in range(12):
        a = 2 * math.pi * (i + 0.5) / 12
        out.append((a, SUN_R + 3, SUN_R + (25 if i % 2 else 33), 1.6, GILT))
    return out


def ellipse_pts(cx, cy, rx, ry, a0, a1, n=96):
    return [(cx + rx * math.cos(a0 + (a1 - a0) * k / n), cy + ry * math.sin(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]


def planet_xy():
    return C + ORBIT[0] * math.cos(PLANET_A), C + ORBIT[1] * math.sin(PLANET_A)


def svg():
    px, py = planet_xy()
    L = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">',
         '  <!-- Helios: the sun of HOME, an engraving in gold on black (tools/gen_logo.py) -->',
         '  <defs><radialGradient id="s" cx="0.42" cy="0.36" r="0.7">'
         f'<stop offset="0" stop-color="{GILT}"/><stop offset="1" stop-color="{GOLD}"/></radialGradient></defs>',
         f'  <rect width="128" height="128" rx="26" fill="{GROUND}"/>',
         f'  <path d="M{C - ORBIT[0]},{C} A{ORBIT[0]},{ORBIT[1]} 0 0 1 {C + ORBIT[0]},{C}" fill="none" stroke="{BRONZE}" '
         'stroke-width="1.2" stroke-dasharray="2.5 2.5"/>']
    for a, r0, r1, w, c in rays():
        L.append(f'  <line x1="{C + r0 * math.cos(a):.2f}" y1="{C + r0 * math.sin(a):.2f}" x2="{C + r1 * math.cos(a):.2f}" '
                 f'y2="{C + r1 * math.sin(a):.2f}" stroke="{c}" stroke-width="{w}" stroke-linecap="round"/>')
    L += [f'  <circle cx="{C}" cy="{C}" r="{SUN_R}" fill="url(#s)" stroke="{GILT}" stroke-width="1"/>',
          f'  <path d="M{C + ORBIT[0]},{C} A{ORBIT[0]},{ORBIT[1]} 0 0 1 {C - ORBIT[0]},{C}" fill="none" stroke="{BRONZE}" '
          'stroke-width="1.4"/>',
          f'  <ellipse cx="{px:.2f}" cy="{py:.2f}" rx="10" ry="3" fill="none" stroke="{GILT}" stroke-width="1"/>',
          f'  <circle cx="{px:.2f}" cy="{py:.2f}" r="5" fill="{GOLD}" stroke="{GILT}" stroke-width="1"/>',
          f'  <path d="M{px - 10:.2f},{py:.2f} A10,3 0 0 0 {px + 10:.2f},{py:.2f}" fill="none" stroke="{GILT}" stroke-width="1"/>',
          '</svg>', '']
    return "\n".join(L)


def png():
    S = 4
    im = Image.new("RGBA", (128 * S, 128 * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, 128 * S - 1, 128 * S - 1), radius=26 * S, fill=GROUND)
    far = ellipse_pts(C, C, *ORBIT, math.pi, 2 * math.pi)
    for k in range(0, len(far) - 1, 2):           # (dashed)
        d.line([(x * S, y * S) for x, y in far[k:k + 2]], fill=BRONZE, width=round(1.2 * S))
    for a, r0, r1, w, c in rays():
        d.line(((C + r0 * math.cos(a)) * S, (C + r0 * math.sin(a)) * S, (C + r1 * math.cos(a)) * S,
                (C + r1 * math.sin(a)) * S), fill=c, width=round(w * S))
    r = SUN_R * S
    d.ellipse((C * S - r, C * S - r, C * S + r, C * S + r), fill=GOLD, outline=GILT, width=S)
    r2 = r * 0.55                                 # (the highlight, as the gradient)
    d.ellipse((C * S - r * 0.62 - r2 / 2, C * S - r * 0.55 - r2 / 2, C * S - r * 0.62 + r2, C * S - r * 0.55 + r2),
              fill="#e8c766")
    near = ellipse_pts(C, C, *ORBIT, 0, math.pi)
    d.line([(x * S, y * S) for x, y in near], fill=BRONZE, width=round(1.4 * S))
    px, py = planet_xy()
    d.ellipse(((px - 10) * S, (py - 3) * S, (px + 10) * S, (py + 3) * S), outline=GILT, width=S)
    d.ellipse(((px - 5) * S, (py - 5) * S, (px + 5) * S, (py + 5) * S), fill=GOLD, outline=GILT, width=S)
    d.line([(x * S, y * S) for x, y in ellipse_pts(px, py, 10, 3, 0, math.pi, 24)], fill=GILT, width=S)
    return im.resize((128, 128), Image.LANCZOS)


if __name__ == "__main__":
    (ROOT / "assets/logo.svg").write_text(svg(), newline="\n")
    png().save(ROOT / "assets/logo.png")
    print("assets/logo.svg, assets/logo.png")
