#!/usr/bin/env python3
"""Draw the Muse Radio controls diagram in two styles from one layout:
   muse-radio-controls.svg        website (Snack Pop: yellow, black outlines, hard shadows)
   muse-radio-controls-plain.svg  README (sober: white panel, thin gray lines, works in light and dark mode)
Run: python3 docs/make_controls_svg.py"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 1400, 820
FONT = '"Bricolage Grotesque", system-ui, -apple-system, "Segoe UI", Roboto, sans-serif'

THEMES = {
    'web': dict(bg='#ffe14d', frame=None, title_size=46, title='MUSE RADIO CONTROLS', title_case=True,
                sub_color='#111', body='#1c1c1c', body_stroke='#111', body_sw=6, shadow=12, panel='#262626',
                grille_bg='#202020', hole='#0b0b0b', teal='#2fc7b5', knob='#2b2b2b', knob_top='#3a3a3a',
                btn='#8e8e8e', btn_stroke='#111', check='#1fa64a', line='#111', line_w=4, halo='#ffe14d',
                card='#fff', card_stroke='#111', card_sw=3, card_shadow=6, accent_card='#1fa64a', text='#111',
                key_weight=800, title_weight=800, card_title_size=23),
    'plain': dict(bg='#ffffff', frame='#d0d7de', title_size=30, title='Muse Radio controls', title_case=False,
                  sub_color='#57606a', body='#3a3a3a', body_stroke='#2a2a2a', body_sw=2, shadow=0, panel='#444',
                  grille_bg='#3f3f3f', hole='#2a2a2a', teal='#3aa99c', knob='#2e2e2e', knob_top='#555',
                  btn='#9a9a9a', btn_stroke='#2a2a2a', check='#2da44e', line='#57606a', line_w=2, halo='#ffffff',
                  card='#f6f8fa', card_stroke='#d0d7de', card_sw=1.5, card_shadow=0, accent_card='#f6f8fa', text='#1f2328',
                  key_weight=700, title_weight=700, card_title_size=20),
}

# layout (shared)
RX, RY, RW, RH = 300, 150, 800, 470          # radio front
GRILLE = (330, 182, 360, 406)                # x, y, w, h
DIV_X = 706                                   # grille / control panel divider
SCREEN = (738, 212, 210, 158)
COL = [764, 843, 922]                         # button columns
ROW = [440, 512]                              # button rows
KNOB1, KNOB2 = (1010, 302), (1004, 470)
BTN_R, JACK_R = 21, 15


def build(t):
    o = []
    a = o.append
    a(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
      f'font-family=\'{FONT}\' role="img" aria-label="Muse Radio controls: what each knob and button does">')
    a('<defs>'
      f'<pattern id="holes" width="15" height="15" patternUnits="userSpaceOnUse">'
      f'<rect width="15" height="15" fill="{t["grille_bg"]}"/>'
      f'<path d="M7.5 3.5L11.5 7.5L7.5 11.5L3.5 7.5Z" fill="{t["hole"]}"/></pattern>'
      '<linearGradient id="knobg" x1="0" y1="0" x2="1" y2="1">'
      f'<stop offset="0" stop-color="{t["knob_top"]}"/><stop offset="1" stop-color="{t["knob"]}"/></linearGradient>'
      '</defs>')
    if t['frame']:
        a(f'<rect x="1" y="1" width="{W-2}" height="{H-2}" rx="16" fill="{t["bg"]}" stroke="{t["frame"]}" stroke-width="2"/>')
    else:
        a(f'<rect width="{W}" height="{H}" fill="{t["bg"]}"/>')

    # title
    a(f'<text x="40" y="{30 + t["title_size"]}" font-size="{t["title_size"]}" font-weight="{t["title_weight"]}" '
      f'fill="{t["text"]}" letter-spacing="{-1.5 if t["title_case"] else -0.3}">{t["title"]}</text>')
    a(f'<text x="42" y="{64 + t["title_size"]}" font-size="18" font-weight="600" fill="{t["sub_color"]}">'
      'Squeezelite for Muse Radio · plain Squeezebox interface · hold = 1 second</text>')

    # radio
    if t['shadow']:
        a(f'<rect x="{RX+t["shadow"]}" y="{RY+t["shadow"]}" width="{RW}" height="{RH}" rx="48" fill="#111"/>')
    a(f'<rect x="{RX}" y="{RY}" width="{RW}" height="{RH}" rx="48" fill="{t["body"]}" stroke="{t["body_stroke"]}" stroke-width="{t["body_sw"]}"/>')
    gx, gy, gw, gh = GRILLE
    a(f'<rect x="{gx}" y="{gy}" width="{gw}" height="{gh}" rx="22" fill="url(#holes)"/>')
    a(f'<path d="M{DIV_X} {RY+18}V{RY+RH-18}" stroke="#000" stroke-width="3" opacity=".7"/>')
    a(f'<rect x="{DIV_X+4}" y="{RY+16}" width="{RX+RW-DIV_X-22}" height="{RH-32}" rx="20" fill="{t["panel"]}" opacity=".55"/>')

    # screen with a classic LMS picture
    sx, sy, sw, sh = SCREEN
    a(f'<rect x="{sx-8}" y="{sy-8}" width="{sw+16}" height="{sh+16}" rx="8" fill="#111" stroke="#555" stroke-width="1.5"/>')
    a(f'<rect x="{sx}" y="{sy}" width="{sw}" height="{sh}" rx="3" fill="#000"/>')
    a(f'<text x="{sx+10}" y="{sy+22}" font-size="12" fill="#fff">Favorites (2 of 4)</text>')
    a(f'<path d="M{sx+10} {sy+30}h{sw-20}" stroke="#fff" stroke-width="1" opacity=".35"/>')
    a(f'<text x="{sx+10}" y="{sy+74}" font-size="24" font-weight="700" fill="#fff">RAI Radio 3</text>')
    a(f'<text x="{sx+10}" y="{sy+96}" font-size="12" fill="#fff" opacity=".7">Rome, Italy · Classical</text>')
    for i, hh in enumerate([14, 24, 10, 20, 12, 22, 8, 16]):
        a(f'<rect x="{sx+10+i*9}" y="{sy+sh-12-hh}" width="6" height="{hh}" fill="#1fa64a"/>')

    # jacks, buttons, IR window
    def jack(x, y):
        a(f'<circle cx="{x}" cy="{y}" r="{JACK_R}" fill="#111" stroke="#666" stroke-width="2"/>')
        a(f'<circle cx="{x}" cy="{y}" r="6" fill="#000" stroke="#444" stroke-width="1.5"/>')

    def button(x, y, label, color=None):
        a(f'<circle cx="{x}" cy="{y}" r="{BTN_R}" fill="{color or t["btn"]}" stroke="{t["btn_stroke"]}" stroke-width="3"/>')
        a(f'<text x="{x}" y="{y+7}" font-size="19" font-weight="800" text-anchor="middle" fill="{"#fff" if color else "#1b1b1b"}">{label}</text>')

    jack(COL[0], ROW[0])
    button(COL[1], ROW[0], '✓', t['check'])
    jack(COL[2], ROW[0])
    for x, label in zip(COL, '123'):
        button(x, ROW[1], label)
    a(f'<circle cx="964" cy="566" r="13" fill="#1a1a1a" stroke="#555" stroke-width="2"/>')

    # knobs: top with a teal arc, +, play/pause; lower with teal ticks
    import math
    kx, ky = KNOB1
    r = 50
    p1 = (kx + r * math.cos(math.radians(140)), ky + r * math.sin(math.radians(140)))
    p2 = (kx + r * math.cos(math.radians(40)), ky + r * math.sin(math.radians(40)))
    a(f'<path d="M{p1[0]:.1f} {p1[1]:.1f}A{r} {r} 0 1 1 {p2[0]:.1f} {p2[1]:.1f}" fill="none" stroke="{t["teal"]}" stroke-width="4" stroke-linecap="round"/>')
    a(f'<text x="{kx-44}" y="{ky+64}" font-size="20" font-weight="700" fill="#e8e8e8">+</text>')
    a(f'<text x="{kx+12}" y="{ky+68}" font-size="15" font-weight="700" fill="#e8e8e8">▶❚❚</text>')
    kx2, ky2 = KNOB2
    for deg in range(140, 400, 20):
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        a(f'<path d="M{kx2+50*c:.1f} {ky2+50*s:.1f}L{kx2+(60 if deg % 60 == 20 else 56)*c:.1f} {ky2+(60 if deg % 60 == 20 else 56)*s:.1f}" '
          f'stroke="{t["teal"]}" stroke-width="3" stroke-linecap="round"/>')
    for x, y in (KNOB1, KNOB2):
        a(f'<circle cx="{x}" cy="{y}" r="38" fill="url(#knobg)" stroke="#000" stroke-width="3"/>')
        a(f'<circle cx="{x+6}" cy="{y+6}" r="27" fill="none" stroke="#000" stroke-width="1.5" opacity=".45"/>')

    # callouts
    def line(pts):
        d = 'M' + ' L'.join(f'{x} {y}' for x, y in pts)
        if t['line_w'] > 2:
            a(f'<path d="{d}" fill="none" stroke="{t["halo"]}" stroke-width="{t["line_w"]+5}" stroke-linecap="round" stroke-linejoin="round" opacity=".9"/>')
        a(f'<path d="{d}" fill="none" stroke="{t["line"]}" stroke-width="{t["line_w"]}" stroke-linecap="round" stroke-linejoin="round"/>')
        a(f'<circle cx="{pts[0][0]}" cy="{pts[0][1]}" r="{t["line_w"]+3}" fill="{t["line"]}" stroke="{t["halo"]}" stroke-width="2"/>')

    def card(x, y, w, title, rows, accent=False):
        h = 44 + 25 * len(rows)
        fill = t['accent_card'] if accent else t['card']
        ink = '#fff' if accent and t['accent_card'] != t['card'] else t['text']
        if t['card_shadow']:
            a(f'<rect x="{x+t["card_shadow"]}" y="{y+t["card_shadow"]}" width="{w}" height="{h}" rx="14" fill="#111"/>')
        a(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{14 if t["card_shadow"] else 10}" fill="{fill}" '
          f'stroke="{t["card_stroke"]}" stroke-width="{t["card_sw"]}"/>')
        if accent and t['accent_card'] == t['card']:
            a(f'<rect x="{x}" y="{y+10}" width="5" height="{h-20}" rx="2" fill="{t["check"]}"/>')
        a(f'<text x="{x+16}" y="{y+31}" font-size="{t["card_title_size"]}" font-weight="{t["title_weight"]}" fill="{ink}">{title}</text>')
        for i, (k, v) in enumerate(rows):
            a(f'<text x="{x+16}" y="{y+60+25*i}" font-size="17" fill="{ink}"><tspan font-weight="{t["key_weight"]}">{k}</tspan> {v}</text>')

    up = (lambda s: s.upper()) if t['title_case'] else (lambda s: s)

    # left: screen and the check button (lines cross the grille)
    line([(SCREEN[0] - 8, 262), (290, 262)])
    card(30, 196, 260, up('Screen'), [('LMS', 'menus, Now Playing'), ('Hold 1', 'at start:'), ('', 'calibration')])
    line([(COL[1], ROW[0] - BTN_R), (COL[1], 398), (290, 398)])
    card(30, 352, 260, '✓ · ' + up('Play'), [('Press', 'play selected'), ('Hold', 'add to Favorites')], accent=True)

    # right: knobs
    line([(KNOB1[0] + 38, KNOB1[1] - 20), (1140, 236), (1150, 236)])
    card(1150, 176, 225, up('Top knob'), [('Turn', 'volume'), ('Click', 'play / pause')])
    line([(KNOB2[0] + 38, KNOB2[1] + 10), (1140, 480), (1150, 480)])
    card(1150, 410, 225, up('Lower knob'), [('Turn', 'move in the list'), ('Click', 'open'), ('Hold', 'add to queue')])

    # bottom: buttons 1-3
    cy = 690
    for x, cx, n, name, rows in [
            (COL[0], 330, '1', 'Home', [('Press', 'Home menu'), ('Hold', 'power on/off')]),
            (COL[1], 700, '2', 'Now Playing', [('Press', 'Now Playing'), ('Hold', 'Favorites')]),
            (COL[2], 1070, '3', 'Back', [('Press', 'back'), ('Hold', 'jump to Home')])]:
        line([(x, ROW[1] + BTN_R), (x, 645), (cx, 660), (cx, cy)])
        card(cx - 150, cy, 300, f'{n} · {up(name)}', rows)

    a('</svg>')
    return '\n'.join(o)


for name, theme in [('muse-radio-controls.svg', 'web'), ('muse-radio-controls-plain.svg', 'plain')]:
    with open(os.path.join(HERE, name), 'w') as f:
        f.write(build(THEMES[theme]) + '\n')
    print('wrote', name)
