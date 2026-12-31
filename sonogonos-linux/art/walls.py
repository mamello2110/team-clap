#!/usr/bin/env python3
"""배경화면 다섯 가지를 그려 layer/ 안에 넣습니다.     python3 art/walls.py        (Node.js + Playwright 필요)"""
import json, math, random, subprocess
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / 'layer/usr/share/wallpapers'
W, H = 3840, 2160
random.seed(7)


def grad(i, stops, x1=0, y1=0, x2=0, y2=1, kind='linear', extra=''):
    s = ''.join(f'<stop offset="{o}" stop-color="{c}" stop-opacity="{a}"/>' for o, c, a in [(*t, 1)[:3] for t in stops])
    where = f'x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}"' if kind == 'linear' else ''
    return f'<{kind}Gradient id="{i}" {where} {extra}>{s}</{kind}Gradient>'


def blur(i, d):
    return f'<filter id="{i}" x="-50%" y="-50%" width="200%" height="200%" color-interpolation-filters="sRGB"><feGaussianBlur stdDeviation="{d}"/></filter>'


def shadow(i, dy, d, a, c='#000'):
    return f'<filter id="{i}" x="-20%" y="-30%" width="140%" height="160%" color-interpolation-filters="sRGB"><feDropShadow dx="0" dy="{dy}" stdDeviation="{d}" flood-color="{c}" flood-opacity="{a}"/></filter>'


def ridge(base, waves, bottom=H, step=40):
    """사인 곡선 여러 개를 더한 부드러운 능선. waves: (높이, 길이, 밀림)"""
    pts = [(x, base + sum(a * math.sin(2 * math.pi * x / l + p) for a, l, p in waves)) for x in range(-80, W + 81, step)]
    d = f'M{pts[0][0]} {pts[0][1]:.1f}'
    for (x0, y0), (x1, y1), (x2, y2), (x3, y3) in zip(pts, pts[1:], pts[2:], pts[3:]):
        d += f'C{x1 + (x2 - x0) / 6 - 0:.1f} {y1 + (y2 - y0) / 6:.1f} {x2 - (x3 - x1) / 6:.1f} {y2 - (y3 - y1) / 6:.1f} {x2} {y2:.1f}' if d.count('C') else f'L{x1} {y1:.1f}C{x1 + (x2 - x0) / 6:.1f} {y1 + (y2 - y0) / 6:.1f} {x2 - (x3 - x1) / 6:.1f} {y2 - (y3 - y1) / 6:.1f} {x2} {y2:.1f}'
    return d + f'V{bottom + 100}H-80z'


def sunset():                                         # 노을 언덕: 동심원 해와 겹겹의 언덕
    defs = grad('sky', [(0, '#3B1A3F'), (.38, '#A83A44'), (.62, '#FF6B3A'), (.85, '#FFC08A')]) + blur('b', 90)
    out = '<rect width="3840" height="2160" fill="url(#sky)"/>'
    sx, sy = 2560, 1130
    out += f'<circle cx="{sx}" cy="{sy}" r="760" fill="#FFB36B" opacity=".35" filter="url(#b)"/>'
    for r, a in ((820, .10), (620, .16), (430, .30), (250, 1)):
        out += f'<circle cx="{sx}" cy="{sy}" r="{r}" fill="#FFE9CF" opacity="{a}"/>'
    hills = [(1240, [(70, 2600, .4), (36, 1100, 2)], '#F0704A', '#E45A3E'), (1390, [(90, 2300, 2.4), (30, 900, 1)], '#C9443E', '#AE3440'),
             (1560, [(110, 2900, 4.2), (34, 1000, .3)], '#8F2C43', '#6F2141'), (1760, [(100, 2500, 1.1), (30, 1200, 3)], '#571B3B', '#3C1431'), (1960, [(80, 3100, 3.2), (24, 1300, 1)], '#2A0F28', '#190A1B')]
    for i, (b, w, c1, c2) in enumerate(hills):
        defs += grad(f'h{i}', [(0, c1), (1, c2)])
        out += f'<path d="{ridge(b, w)}" fill="url(#h{i})"/>'
    return defs, out


def dawn():                                           # 새벽 바다: 달과 물에 비친 빛
    defs = grad('sky', [(0, '#071427'), (.5, '#123B5C'), (.8, '#3F7F95'), (1, '#9CC6C4')]) + grad('sea', [(0, '#5FA3AC'), (.25, '#1F5A74'), (1, '#061425')]) + blur('b', 80) + blur('s', 7)
    hor = 1340
    out = f'<rect width="3840" height="{hor}" fill="url(#sky)"/>'
    for _ in range(170):
        x, y = random.uniform(0, W), random.uniform(0, 900) ** 1.0
        out += f'<circle cx="{x:.0f}" cy="{y:.0f}" r="{random.choice((1.6, 2, 2.6, 3.4))}" fill="#fff" opacity="{random.uniform(.15, .8) * (1 - y / 1000):.2f}"/>'
    mx, my = 1180, 760
    out += f'<circle cx="{mx}" cy="{my}" r="520" fill="#BFE6E4" opacity=".22" filter="url(#b)"/>'
    for r, a in ((440, .07), (320, .11), (210, .97)):
        out += f'<circle cx="{mx}" cy="{my}" r="{r}" fill="#F3FBF6" opacity="{a}"/>'
    out += f'<path d="{ridge(1290, [(46, 1900, 1.2), (22, 700, 2)], hor)}" fill="#1B4A62" opacity=".75"/>'
    out += f'<path d="{ridge(1322, [(40, 1500, 3.9), (14, 520, 1)], hor)}" fill="#0E3148"/>'
    out += f'<rect y="{hor}" width="3840" height="{H - hor}" fill="url(#sea)"/>'
    y = hor + 10
    while y < H:                                      # 달빛: 아래로 갈수록 넓고 듬성듬성
        t = (y - hor) / (H - hor)
        for _ in range(3):
            w = random.uniform(60, 300) * (.6 + 1.5 * t)
            x = mx + random.gauss(0, 60 + 220 * t)
            out += f'<rect x="{x - w / 2:.0f}" y="{y:.0f}" width="{w:.0f}" height="{4 + 9 * t:.1f}" rx="{2 + 4.5 * t:.1f}" fill="#E9FAF4" opacity="{random.uniform(.25, .75) * (1 - .75 * t):.2f}"/>'
        y += 13 + 34 * t
    for _ in range(90):
        y = hor + (random.random() ** 1.6) * (H - hor)
        t = (y - hor) / (H - hor)
        w = random.uniform(120, 520) * (.4 + t)
        out += f'<rect x="{random.uniform(-100, W):.0f}" y="{y:.0f}" width="{w:.0f}" height="{2 + 5 * t:.1f}" rx="3" fill="#8FD0D2" opacity="{.16 * (1 - .5 * t):.2f}"/>'
    return defs, out


def orbit():                                          # 궤도: 어두운 바탕, 우리 동심원이 행성과 궤도로
    defs = ''.join([grad('bg', [(0, '#1C1A20'), (.6, '#101013'), (1, '#0A0A0C')], kind='radial', extra='cx="72%" cy="62%" r="80%"'), grad('p', [(0, '#FFB08E'), (.45, '#FF5B2E'), (1, '#7A1E0A')], kind='radial', extra='cx="32%" cy="28%" r="80%"'),
                    grad('q', [(0, '#fff'), (.6, '#D9D4D0'), (1, '#6E6864')], kind='radial', extra='cx="32%" cy="28%" r="80%"'), grad('n', [(0, '#A9C7FF'), (.5, '#3F72D8'), (1, '#152C60')], kind='radial', extra='cx="32%" cy="28%" r="80%"'), blur('b', 130)])
    cx, cy = 2700, 1260
    out = f'<rect width="3840" height="2160" fill="url(#bg)"/><circle cx="{cx}" cy="{cy}" r="560" fill="#FF5B2E" opacity=".30" filter="url(#b)"/>'
    for _ in range(230):
        out += f'<circle cx="{random.uniform(0, W):.0f}" cy="{random.uniform(0, H):.0f}" r="{random.choice((1.3, 1.8, 2.4, 3))}" fill="#fff" opacity="{random.uniform(.08, .55):.2f}"/>'
    for r, a, w in ((560, .55, 5), (850, .32, 4), (1210, .2, 4), (1650, .13, 3), (2160, .08, 3)):
        out += f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="#FF8A68" stroke-width="{w}" opacity="{a}"/>'
    out += f'<circle cx="{cx}" cy="{cy}" r="330" fill="url(#p)"/>'
    for r, deg, size, f in ((560, 208, 34, 'q'), (850, 318, 62, 'n'), (1210, 160, 96, 'q'), (1650, 196, 52, 'p'), (2160, 172, 120, 'n')):
        out += f'<circle cx="{cx + r * math.cos(math.radians(deg)):.0f}" cy="{cy + r * math.sin(math.radians(deg)):.0f}" r="{size}" fill="url(#{f})"/>'
    return defs, out


def paper():                                          # 종이 물결: 밝은 화면에 어울리는 겹친 종이
    defs = grad('bg', [(0, '#FFF9F1'), (1, '#FBE6D6')]) + shadow('d', -10, 34, .17, '#7A2E10')
    out = '<rect width="3840" height="2160" fill="url(#bg)"/>'
    for i, (r, c1, c2) in enumerate(((2350, '#FFF3E6', '#FFE7D3'), (1950, '#FFE0C6', '#FFD2B0'), (1560, '#FFC59E', '#FFB184'), (1190, '#FF9F6E', '#FF8A55'), (840, '#FF7A45', '#FF6A36'), (500, '#FF5B2E', '#E8481D'))):
        defs += grad(f'g{i}', [(0, c1), (1, c2)])
        n = 160                                       # 가장자리가 살짝 물결치는 원
        pts = []
        for k in range(n):
            t = 2 * math.pi * k / n
            q = r * (1 + .022 * math.sin(5 * t + i * 1.3) + .014 * math.sin(9 * t + i * 2.1))
            pts.append(f'{W - 200 + q * math.cos(t):.1f} {H + 120 + q * math.sin(t):.1f}')
        out += f'<path d="M{"L".join(pts)}z" fill="url(#g{i})" filter="url(#d)"/>'
    return defs, out


def aurora():                                         # 오로라: 밤하늘의 빛 커튼과 침엽수 숲
    defs = grad('sky', [(0, '#050B1E'), (.55, '#0B2440'), (1, '#1B4A5A')]) + blur('b', 60) + blur('c', 22)
    out = '<rect width="3840" height="2160" fill="url(#sky)"/>'
    for _ in range(260):
        y = random.uniform(0, 1300)
        out += f'<circle cx="{random.uniform(0, W):.0f}" cy="{y:.0f}" r="{random.choice((1.4, 1.9, 2.5, 3.2))}" fill="#fff" opacity="{random.uniform(.15, .8) * (1 - y / 1500):.2f}"/>'
    for i, (base, amp, l, ph, top, c1, c2, op) in enumerate(((900, 150, 2700, .5, 700, '#38F0B0', '#6B5BFF', .50), (1130, 130, 2100, 2.6, 620, '#7CFFCB', '#2FB6FF', .55), (760, 120, 3300, 4.4, 520, '#FF7A9C', '#8B5BFF', .32))):
        defs += grad(f'a{i}', [(0, c2, 0), (.45, c2, .45), (.9, c1, 1), (1, c1, 0)])
        curtain = ''
        for x in range(-100, W + 100, 26):            # 세로 빛줄기를 이어 붙여 커튼처럼
            y = base + amp * math.sin(2 * math.pi * x / l + ph) + 46 * math.sin(2 * math.pi * x / 610 + ph * 2)
            k = .55 + .45 * math.sin(x / 97 + i) * math.sin(x / 41 + ph)
            tall = top * (.75 + .35 * math.sin(x / 330 + ph))
            curtain += f'<rect x="{x}" y="{y - tall:.0f}" width="30" height="{tall:.0f}" fill="url(#a{i})" opacity="{.35 + .65 * max(0, k):.2f}"/>'
        out += f'<g filter="url(#b)" opacity="{op}">{curtain}</g><g filter="url(#c)" opacity="{op * .75}">{curtain}</g>'
    out += f'<path d="{ridge(1640, [(80, 2700, .8), (40, 900, 2)])}" fill="#0C2B3B"/>'
    for base, size, color, gap in ((1800, 190, '#081E2B', 74), (1990, 290, '#04101A', 108)):
        trees = ''
        x = -40
        while x < W + 60:
            h = size * random.uniform(.65, 1.35)
            y = base + 60 * math.sin(x / 520 + size)
            w = h * .36
            t = f'M{x:.0f} {y - h:.0f}'
            n = 5
            right = [(x + w / 2 * (k + 1) / n, y - h + h * (k + 1) / n, x + w / 2 * (k + 1) / n * .55) for k in range(n)]
            t += ''.join(f'L{a:.0f} {b:.0f}L{c:.0f} {b - 4:.0f}' for a, b, c in right)
            t += ''.join(f'L{2 * x - c:.0f} {b - 4:.0f}L{2 * x - a:.0f} {b:.0f}' for a, b, c in reversed(right))
            trees += t + 'z'
            x += gap * random.uniform(.55, 1.2)
        out += f'<path d="{ridge(base - 12, [(60, 3267, size)])}" fill="{color}"/><path d="{trees}" fill="{color}"/>'
    return defs, out


WALLS = (('SonogonSunset', '노을 언덕', sunset), ('SonogonDawn', '새벽 바다', dawn), ('SonogonOrbit', '궤도', orbit), ('SonogonPaper', '종이 물결', paper), ('SonogonAurora', '오로라', aurora))
GRAIN = '<filter id="grain"><feTurbulence type="fractalNoise" baseFrequency=".8" numOctaves="2" seed="3"/><feColorMatrix values="0 0 0 0 .5  0 0 0 0 .5  0 0 0 0 .5  0 0 0 1.2 -.35"/></filter>'          # 옅은 알갱이: 색이 띠처럼 끊겨 보이지 않게
jobs = []
for folder, name, draw in WALLS:
    defs, body = draw()
    text = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}"><defs>{defs}{GRAIN}</defs>{body}<rect width="{W}" height="{H}" filter="url(#grain)" opacity=".05"/></svg>'
    (OUT / folder / 'contents/images').mkdir(parents=True, exist_ok=True)
    (OUT / folder / 'metadata.json').write_text(json.dumps({'KPlugin': {'Id': folder, 'Name': name, 'License': 'CC0-1.0', 'Authors': [{'Name': 'SonogonOS'}]}}, indent=2, ensure_ascii=False), 'utf-8')
    jobs.append([text, str(OUT / folder / 'contents')])
js = """const {chromium}=require('playwright');(async()=>{const jobs=JSON.parse(require('fs').readFileSync(0,'utf8'));const b=await chromium.launch();
await Promise.all(jobs.map(async([s,f])=>{const p=await b.newPage({viewport:{width:3840,height:2160}});await p.setContent('<style>body{margin:0}svg{display:block}</style>'+s);await p.screenshot({path:f+'/images/3840x2160.jpg',type:'jpeg',quality:90,timeout:90000});
await p.setViewportSize({width:800,height:450});await p.evaluate(()=>{const s=document.querySelector('svg');s.setAttribute('width',800);s.setAttribute('height',450)});await p.screenshot({path:f+'/screenshot.jpg',type:'jpeg',quality:88,timeout:90000})}));await b.close()})()"""
subprocess.run(['node', '-e', js], check=True, text=True, input=json.dumps(jobs))
print('배경화면', len(jobs))
