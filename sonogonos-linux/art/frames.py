"""창(메뉴, 달력, 알림 영역)과 말풍선의 둥근 틀을 그려 Plasma 테마 'sonogon'을 만듭니다. 나머지 그림은 KDE의 기본 테마를 씁니다.
  python3 art/frames.py"""
import gzip
import json
import os

OUT = os.path.join(os.path.dirname(__file__), '../layer/usr/share/plasma/desktoptheme/sonogon')
STYLE = '<style type="text/css" id="current-color-scheme">.ColorScheme-Text{color:#232629}.ColorScheme-Background{color:#f3f3f3}</style>'


def frame(r, pad, alpha, shade):
    """r: 모서리, pad: 안쪽 여백, alpha: 바탕의 진하기, shade: 그림자의 너비. 조각마다 id가 있고, 놓인 자리는 상관없음"""
    out, x = [], [0]

    def put(name, w, h, body):
        out.append(f'<g id="{name}" transform="translate({x[0]},0)"><rect width="{w}" height="{h}" fill="none"/>{body}</g>')
        x[0] += w + 4
    fill = f'class="ColorScheme-Background" fill="currentColor" fill-opacity="{alpha}"'
    line = 'class="ColorScheme-Text" fill="currentColor" fill-opacity="0.14"'      # 선(stroke)으로 그리면 조각의 크기가 달라져 이음매가 보임
    side = 32
    q = r - 1
    quarter = {                                                          # 모서리: (채우기, 1픽셀 테두리)
        'topleft': (f'M{r} {r}V0A{r} {r} 0 0 0 0 {r}z', f'M{r} 0A{r} {r} 0 0 0 0 {r}H1A{q} {q} 0 0 1 {r} 1z'),
        'topright': (f'M0 {r}V0A{r} {r} 0 0 1 {r} {r}z', f'M0 0A{r} {r} 0 0 1 {r} {r}H{q}A{q} {q} 0 0 0 0 1z'),
        'bottomright': (f'M0 0H{r}A{r} {r} 0 0 1 0 {r}z', f'M{r} 0A{r} {r} 0 0 1 0 {r}V{q}A{q} {q} 0 0 0 {q} 0z'),
        'bottomleft': (f'M{r} 0V{r}A{r} {r} 0 0 1 0 0z', f'M0 0A{r} {r} 0 0 0 {r} {r}V{q}A{q} {q} 0 0 1 1 0z')}
    edge = {'top': (side, r, f'M0 0H{side}V1H0z'), 'bottom': (side, r, f'M0 {q}H{side}V{r}H0z'), 'left': (r, side, f'M0 0H1V{side}H0z'), 'right': (r, side, f'M{q} 0H{r}V{side}H{q}z')}
    for name, (a, b) in quarter.items():
        put(name, r, r, f'<path d="{a}" {fill}/><path d="{b}" {line}/>')
        put('mask-' + name, r, r, f'<path d="{a}" fill="#000"/>')
    for name, (w, h, b) in edge.items():
        put(name, w, h, f'<rect width="{w}" height="{h}" {fill}/><path d="{b}" {line}/>')
        put('mask-' + name, w, h, f'<rect width="{w}" height="{h}" fill="#000"/>')
    put('center', side, side, f'<rect width="{side}" height="{side}" {fill}/>')
    put('mask-center', side, side, f'<rect width="{side}" height="{side}" fill="#000"/>')
    defs = ''
    if shade:
        t = shade + r                                                    # 그림자 조각은 창의 모서리까지 덮음
        steps = [(0, .20), (.18, .13), (.4, .065), (.65, .022), (1, 0)]
        stops = ''.join(f'<stop offset="{(r + p * shade) / t:.4f}" stop-color="#000" stop-opacity="{a}"/>' for p, a in steps)
        flat = ''.join(f'<stop offset="{p}" stop-color="#000" stop-opacity="{a}"/>' for p, a in steps)
        hole = f'<stop offset="{(r - .75) / t:.4f}" stop-color="#000" stop-opacity="0"/>'
        for name, cx, cy in (('topleft', t, t), ('topright', 0, t), ('bottomright', 0, 0), ('bottomleft', t, 0)):
            defs += f'<radialGradient id="c-{name}" gradientUnits="userSpaceOnUse" cx="{cx}" cy="{cy}" r="{t}">{hole}{stops}</radialGradient>'
            put('shadow-' + name, t, t, f'<rect width="{t}" height="{t}" fill="url(#c-{name})"/>')
        for name, w, h, a in (('top', side, t, f'x1="0" x2="0" y1="{shade}" y2="0"'), ('bottom', side, t, f'x1="0" x2="0" y1="{r}" y2="{t}"'),
                              ('left', t, side, f'x1="{shade}" x2="0" y1="0" y2="0"'), ('right', t, side, f'x1="{r}" x2="{t}" y1="0" y2="0"')):
            defs += f'<linearGradient id="s-{name}" gradientUnits="userSpaceOnUse" {a}>{flat}</linearGradient>'
            spot = {'top': (0, 0, side, shade), 'bottom': (0, r, side, shade), 'left': (0, 0, shade, side), 'right': (r, 0, shade, side)}[name]
            put('shadow-' + name, w, h, '<rect x="{}" y="{}" width="{}" height="{}" fill="url(#s-{})"/>'.format(*spot, name))
        put('shadow-center', side, side, '')

    def hint(name, w, h):
        out.append(f'<rect id="{name}" x="{x[0]}" width="{w}" height="{h}" fill="#f0f"/>')
        x[0] += w + 4
    for name in ('hint-stretch-borders', 'shadow-hint-stretch-borders', 'mask-hint-stretch-borders'):
        hint(name, 4, 4)                                                 # 가장자리를 이어 붙이지 않고 늘여서 그림
    for name in ('top', 'bottom', 'left', 'right'):
        flat_way = name in ('top', 'bottom')
        hint(f'hint-{name}-margin', *((4, pad) if flat_way else (pad, 4)))
        if shade:
            for kind in ('margin', 'inset'):
                hint(f'shadow-hint-{name}-{kind}', *((4, shade) if flat_way else (shade, 4)))
    height = max(side, r + shade)
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{x[0]}" height="{height}" viewBox="0 0 {x[0]} {height}"><defs>{STYLE}{defs}</defs>{"".join(out)}</svg>'


def main():
    for kind, alpha in (('', .95), ('translucent', .95), ('opaque', 1), ('solid', 1)):
        for path, svg in (('dialogs/background', frame(18, 6, alpha, 22)), ('widgets/tooltip', frame(12, 6, alpha, 14))):
            f = os.path.join(OUT, kind, path + '.svgz')
            os.makedirs(os.path.dirname(f), exist_ok=True)
            with open(f, 'wb') as o:
                o.write(gzip.compress(svg.encode(), mtime=0))
    with open(OUT + '/metadata.json', 'w') as f:
        json.dump({'KPackageStructure': 'Plasma/Theme', 'KPlugin': {'Id': 'sonogon', 'Name': 'SonogonOS', 'Name[ko]': 'SonogonOS', 'License': 'GPL', 'Version': '1'}, 'X-Plasma-API': '5.0'}, f, ensure_ascii=False, indent=1)
    with open(OUT + '/plasmarc', 'w') as f:
        f.write('[ContrastEffect]\nenabled=true\ncontrast=1.0\nsaturation=1.5\n\n[AdaptiveTransparency]\nenabled=true\n')


main()
