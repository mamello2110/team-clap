#!/usr/bin/env python3
"""로고, 배경화면, 부팅 화면, 창 테두리 그림을 만들어 layer/ 안에 넣습니다.

    python3 art/make.py <Pretendard otf 폴더>        (fontTools, Node.js + Playwright 필요)
"""
import json, subprocess, sys
from pathlib import Path
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

HERE = Path(__file__).resolve().parent
SHARE = HERE.parent / 'layer/usr/share'
FONTS = {w: TTFont(Path(sys.argv[1]) / f'Pretendard-{w}.otf') for w in ('Bold', 'Regular')}
CAP = FONTS['Bold']['OS/2'].sCapHeight / FONTS['Bold']['head'].unitsPerEm


def word(s, size, x=0, base=0, spacing=0, weight='Bold'):
    """글자를 SVG 경로로. (경로, 너비)"""
    font = FONTS[weight]
    glyphs, cmap, hmtx = font.getGlyphSet(), font.getBestCmap(), font['hmtx']
    k, at, out = size / font['head'].unitsPerEm, x, ''
    for ch in s:
        pen = SVGPathPen(glyphs, ntos=lambda v: f'{v:.3f}'.rstrip('0').rstrip('.'))
        glyphs[cmap[ord(ch)]].draw(TransformPen(pen, (k, 0, 0, -k, at, base)))
        out += pen.getCommands()
        at += hmtx[cmap[ord(ch)]][0] * k + spacing
    return out, at - x - spacing


def badge(x, y, size, fill, ink):                    # 네모 안의 S
    s = size * .74
    path, w = word('S', s)
    path = word('S', s, x + (size - w) / 2, y + size / 2 + CAP * s / 2)[0]
    return f'<rect x="{x:g}" y="{y:g}" width="{size:g}" height="{size:g}" rx="{size * .25:g}" fill="{fill}"/><path d="{path}" fill="{ink}"/>'


def svg(w, h, body, box=None):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{box or f"0 0 {w} {h}"}">{body}</svg>'


def put(path, text):
    p = SHARE / path
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, 'utf-8')


def pngs(jobs):                                      # [(svg, 너비, 높이, 파일)]
    js = """const {chromium}=require('playwright');(async()=>{const jobs=JSON.parse(require('fs').readFileSync(0,'utf8'));
const b=await chromium.launch();const p=await b.newPage();for(const [s,w,h,f] of jobs){await p.setViewportSize({width:w,height:h});
await p.setContent('<body style="margin:0;background:transparent"><img style="display:block" width='+w+' height='+h+' src="data:image/svg+xml;base64,'+Buffer.from(s).toString('base64')+'">');
await p.waitForTimeout(60);await p.screenshot({path:f,omitBackground:true,type:'png'})}await b.close()})()"""
    for j in jobs:
        (SHARE / j[3]).parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['node', '-e', js], check=True, text=True, input=json.dumps([[s, w, h, str(SHARE / f)] for s, w, h, f in jobs]))


ORANGE = '#FF5B2E'
arc = lambda r, op: f'<path d="M{44 - r} 44A{r} {r} 0 0 1 44 {44 - r}V33.5A10.5 10.5 0 0 1 33.5 44z" fill="#fff" fill-opacity="{op}"/>'
MARK = f'<rect x="4" y="4" width="40" height="40" rx="10.5" fill="{ORANGE}"/>' + arc(33, .26) + arc(23, .45) + arc(13, 1)
BACK = ('<rect x="4" y="4" width="40" height="40" rx="8" fill="#2F6FDE"/><path d="M31 32.5h-6.5a8 8 0 0 1 0-16H16m5.5-5.5L16 16.5l5.5 5.5" transform="translate(0 1.5)" '
        'fill="none" stroke="#fff" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/>')

# 로고, 그리고 시작 단추에 쓰는 로고 + 네모 S
put('icons/hicolor/scalable/apps/sonogon.svg', svg(48, 48, MARK))
put('icons/hicolor/scalable/apps/sonogon-back.svg', svg(48, 48, BACK))
# 어두운/밝은 작업 표시줄 어디서나 보이도록 흰 네모에 옅은 테두리
SPARK = lambda x, y, r: f'M{x} {y - r}Q{x} {y} {x + r} {y}Q{x} {y} {x} {y + r}Q{x} {y} {x - r} {y}Q{x} {y} {x} {y - r}z'
put('icons/hicolor/scalable/apps/sonogon-ai.svg', svg(48, 48, f'<rect x="3" y="3" width="42" height="42" rx="11" fill="#E85022"/><path d="{SPARK(21, 26, 13)}{SPARK(34, 14, 7)}" fill="#fff"/>'))
put('sonogon/start.svg', svg(82, 48, MARK + '<rect x="50" y="9" width="30" height="30" rx="7.5" fill="#8C8C8C"/>' + badge(51, 10, 28, '#FFFFFF', '#1B1B1B')))

# 배경화면: 가운데 이름과 네모 S, 오른쪽 아래 동심원
W, H = 3840, 2160
size, side, gap = 228, 174, 72
_, tw = word('SonogonOS', size, spacing=-4)
left, mid = (W - tw - gap - side) / 2, H * .42
name = word('SonogonOS', size, left, mid + CAP * size / 2, -4)[0]
rings = ''.join(f'<circle cx="{W}" cy="{H}" r="{H * r / 72:g}" fill="{ORANGE}" fill-opacity="{a}"/>' for r, a in ((50, .156), (35, .352), (20, 1)))
wall = svg(W, H, f'<path d="M0 0h{W}v{H}H0z" fill="#111"/>{rings}<path d="{name}" fill="#fff"/>' + badge(left + tw + gap, mid - side / 2, side, '#fff', '#111'))
pics = [(wall, W, H, 'wallpapers/SonogonOS/contents/images/3840x2160.png'),
        (wall, 800, 450, 'wallpapers/SonogonOS/contents/screenshot.png')]
put('wallpapers/SonogonOS/metadata.json', json.dumps({'KPlugin': {'Id': 'SonogonOS', 'Name': 'SonogonOS', 'License': 'CC0-1.0', 'Authors': [{'Name': 'SonogonOS'}]}}, indent=2))

# 부팅 화면: 글자와 그 옆의 네모 S만 (로고 그림 없음). 진행 막대는 얇은 흰 줄
bs, base, box = 88, 76, 66                             # 글자 크기, 기준선, 네모 크기
path, tw = word('SonogonOS', bs, 4, base, -1.5)
bw, bh = round(tw) + 4 + 26 + box + 4, 100
text = svg(bw, bh, f'<path d="{path}" fill="#fff"/>' + badge(tw + 4 + 26, base - CAP * bs / 2 - box / 2, box, '#fff', '#000'))
bar = lambda c: svg(480, 8, f'<rect width="480" height="8" rx="4" fill="{c}"/>')
for folder in ('plymouth/themes/sonogon', 'plasma/look-and-feel/org.sonogon.desktop/contents/splash/images'):
    pics += [(text, bw, bh, f'{folder}/name.png'), (bar('#3a3a3a'), 480, 8, f'{folder}/track.png'), (bar('#ffffff'), 480, 8, f'{folder}/fill.png')]
# 시동 파일 안에는 한글 글꼴이 없으므로 안내 글을 그림으로 (boot/init의 picture)
notes = {'msg-disk': '디스크를 읽지 못했습니다. 잠시 뒤 윈도우로 돌아갑니다.',
         'msg-files': 'SonogonOS 파일이 없거나 손상되었습니다. 잠시 뒤 윈도우로 돌아갑니다.',
         'msg-check': '저장 공간을 검사하고 있습니다. 끄지 말고 기다려 주세요.'}
for name, line in notes.items():
    path, lw = word(line, 34, 2, 36, weight='Regular')
    pics.append((svg(round(lw) + 4, 48, f'<path d="{path}" fill="#c8c8c8"/>'), round(lw) + 4, 48, f'plymouth/themes/sonogon/{name}.png'))
# 전원을 켤 때 운영체제를 고르는 화면(boot/menu): 이름표, 둥근 단추 조각, 안내. GRUB에는 우리 글꼴이 없으므로 모두 그림으로.
# GRUB은 그림 오른쪽에 글자 자리를 남겨 두므로, 이름은 단추(290) 가운데에 오도록 그림(190) 안에서 오른쪽으로 치우쳐 그림
MENU = '../../../boot/menu'
nw = 300
nh = round(nw * bh / bw)
pics.append((svg(nw, nh, text.split('>', 1)[1].removesuffix('</svg>'), f'0 0 {bw} {bh}'), nw, nh, f'{MENU}/name.png'))
for name in ('Windows', 'SonogonOS'):
    path, lw = word(name, 18, base=27)
    pics.append((svg(190, 42, f'<path transform="translate({136 - lw / 2:.2f})" d="{path}" fill="#fff"/>'), 190, 42, f'{MENU}/{name.lower()}.png'))
for kind, color in (('item', '#262626'), ('pick', ORANGE)):
    for part, (px, py) in {'nw': (0, 0), 'n': (10, 0), 'ne': (14, 0), 'w': (0, 10), 'c': (10, 10), 'e': (14, 10), 'sw': (0, 14), 's': (10, 14), 'se': (14, 14)}.items():
        pw, ph = 4 if part in ('n', 's', 'c') else 10, 4 if part in ('w', 'e', 'c') else 10
        pics.append((svg(pw, ph, f'<rect width="24" height="24" rx="10" fill="{color}"/>', f'{px} {py} {pw} {ph}'), pw, ph, f'{MENU}/{kind}_{part}.png'))
path, lw = word('방향키로 고르고 Enter를 누르세요. 그냥 두면 지난번에 쓴 것이 켜집니다.', 16, 2, 19, weight='Regular')
pics.append((svg(round(lw) + 4, 26, f'<path d="{path}" fill="#a8a8a8"/>'), round(lw) + 4, 26, f'{MENU}/hint.png'))
print('안내 그림 너비', round(lw) + 4, '이름 크기', nw, nh)
pics.append((svg(256, 256, MARK, '1 1 46 46'), 256, 256, '../../etc/skel/.face'))
pngs(pics)

# 창 테두리 (Aurorae): 윈도우처럼 오른쪽 끝에 붙은 단추, 둥근 위쪽 모서리, 부드러운 그림자
PL, PT, PB, R, TB, B = 26, 18, 36, 8, 32, 1          # 그림자 여백(좌우, 위, 아래), 모서리, 제목줄, 테두리


def decoration(prefix, bar_color, line, dark):
    fall = lambda rev=False: ''.join(f'<stop offset="{(1 - t if rev else t):.3f}" stop-color="#000" stop-opacity="{dark * (1 - t) ** 2.4:.4f}"/>' for t in (sorted((i / 8 for i in range(9)), reverse=rev)))
    CW, CT, CB = PL + 14, PT + 14, PB + 14           # 모서리 조각 크기
    MW, MH = 40, 60
    w, h = CW * 2 + MW, CT + MH + CB
    x0, y0, x1, y1 = PL, PT, w - PL, h - PB          # 창 자리
    sy0, sy1 = y0 + 8, y1 + 6                        # 그림자는 조금 아래로
    defs, out, s, drop = '', '', PL, PB - 6
    ids = iter(range(100))

    def lin(ax, ay, bx, by, rev):
        nonlocal defs
        n = f'{prefix or "a"}{next(ids)}'
        defs += f'<linearGradient id="{n}" gradientUnits="userSpaceOnUse" x1="{ax}" y1="{ay}" x2="{bx}" y2="{by}">{fall(rev)}</linearGradient>'
        return f'url(#{n})'

    def rad(cx, cy, ry):                             # 가로 s, 세로 ry인 타원 모양으로 옅어짐
        nonlocal defs
        n = f'{prefix or "a"}{next(ids)}'
        defs += f'<radialGradient id="{n}" gradientUnits="userSpaceOnUse" cx="0" cy="0" r="1" gradientTransform="translate({cx} {cy}) scale({s} {ry})">{fall()}</radialGradient>'
        return f'url(#{n})'

    def part(name, x, y, pw, ph, body):              # 투명한 네모로 조각의 크기를 고정
        nonlocal out
        out += f'<g id="decoration{prefix}-{name}"><rect x="{x}" y="{y}" width="{pw}" height="{ph}" fill="#000" fill-opacity="0"/>{body}</g>'

    top_l = f'M{x0} {CT}V{y0 + R}a{R} {R} 0 0 1 {R} {-R}H{CW}V{CT}z'
    top_r = f'M{x1} {CT}V{y0 + R}a{R} {R} 0 0 0 {-R} {-R}H{w - CW}V{CT}z'
    q = R - 1                                        # 테두리 선도 채운 도형으로 (stroke는 조각 크기를 바꿔 틈이 생김)
    edge_l = f'M{x0} {CT}V{y0 + R}a{R} {R} 0 0 1 {R} {-R}H{CW}V{y0 + 1}H{x0 + R}a{q} {q} 0 0 0 {-q} {q}V{CT}z'
    edge_r = f'M{x1} {CT}V{y0 + R}a{R} {R} 0 0 0 {-R} {-R}H{w - CW}V{y0 + 1}H{x1 - R}a{q} {q} 0 0 1 {q} {q}V{CT}z'
    stroke = f'fill="#000" fill-opacity="{line}"'
    part('topleft', 0, 0, CW, CT, f'<path d="M0 0H{x0}V{sy0}H0z" fill="{rad(x0, sy0, sy0)}"/><path d="M0 {sy0}H{x0}V{CT}H0z" fill="{lin(x0, 0, x0 - s, 0, False)}"/>'
         f'<path d="M{x0} 0H{CW}V{y0}H{x0 + R}L{x0} {y0 + R}z" fill="{lin(0, sy0, 0, 0, False)}"/><path d="{top_l}" fill="{bar_color}"/><path d="{edge_l}" {stroke}/>')
    part('topright', w - CW, 0, CW, CT, f'<path d="M{w} 0H{x1}V{sy0}H{w}z" fill="{rad(x1, sy0, sy0)}"/><path d="M{w} {sy0}H{x1}V{CT}H{w}z" fill="{lin(x1, 0, x1 + s, 0, False)}"/>'
         f'<path d="M{x1} 0H{w - CW}V{y0}H{x1 - R}L{x1} {y0 + R}z" fill="{lin(0, sy0, 0, 0, False)}"/><path d="{top_r}" fill="{bar_color}"/><path d="{edge_r}" {stroke}/>')
    part('top', CW, 0, MW, CT, f'<path d="M{CW} 0h{MW}V{y0}h{-MW}z" fill="{lin(0, sy0, 0, 0, False)}"/><path d="M{CW} {y0}h{MW}V{CT}h{-MW}z" fill="{bar_color}"/><path d="M{CW} {y0}h{MW}v1h{-MW}z" fill="#000" fill-opacity="{line}"/>')
    side_l = lambda y, hh: f'<path d="M0 {y}H{x0}v{hh}H0z" fill="{lin(x0, 0, x0 - s, 0, False)}"/><path d="M{x0} {y}H{CW}v{hh}H{x0}z" fill="{bar_color}"/><path d="M{x0} {y}h1v{hh}h-1z" fill="#000" fill-opacity="{line}"/>'
    side_r = lambda y, hh: f'<path d="M{w} {y}H{x1}v{hh}H{w}z" fill="{lin(x1, 0, x1 + s, 0, False)}"/><path d="M{x1} {y}H{w - CW}v{hh}H{x1}z" fill="{bar_color}"/><path d="M{x1 - 1} {y}h1v{hh}h-1z" fill="#000" fill-opacity="{line}"/>'
    part('left', 0, CT, CW, MH, side_l(CT, MH))
    part('right', w - CW, CT, CW, MH, side_r(CT, MH))
    part('center', CW, CT, MW, MH, f'<path d="M{CW} {CT}h{MW}v{MH}h{-MW}z" fill="{bar_color}"/>')
    yb = h - CB
    part('bottomleft', 0, yb, CW, CB, f'<path d="M0 {yb}H{x0}V{y1}H0z" fill="{lin(x0, 0, x0 - s, 0, False)}"/><path d="M0 {y1}H{x0}V{h}H0z" fill="{rad(x0, y1, drop)}"/><path d="M{x0} {y1}H{CW}V{h}H{x0}z" fill="{lin(0, y1, 0, y1 + drop, False)}"/>'
         f'<path d="M{x0} {yb}H{CW}V{y1}H{x0}z" fill="{bar_color}"/><path d="M{x0} {yb}h1V{y1 - 1}H{CW}v1H{x0}z" fill="#000" fill-opacity="{line}"/>')
    part('bottomright', w - CW, yb, CW, CB, f'<path d="M{w} {yb}H{x1}V{y1}H{w}z" fill="{lin(x1, 0, x1 + s, 0, False)}"/><path d="M{w} {y1}H{x1}V{h}H{w}z" fill="{rad(x1, y1, drop)}"/><path d="M{x1} {y1}H{w - CW}V{h}H{x1}z" fill="{lin(0, y1, 0, y1 + drop, False)}"/>'
         f'<path d="M{x1} {yb}H{w - CW}V{y1}H{x1}z" fill="{bar_color}"/><path d="M{x1} {yb}h-1V{y1 - 1}H{w - CW}v1H{x1}z" fill="#000" fill-opacity="{line}"/>')
    part('bottom', CW, yb, MW, CB, f'<path d="M{CW} {y1}h{MW}V{h}h{-MW}z" fill="{lin(0, y1, 0, y1 + drop, False)}"/><path d="M{CW} {yb}h{MW}V{y1}h{-MW}z" fill="{bar_color}"/><path d="M{CW} {y1 - 1}h{MW}v1h{-MW}z" fill="#000" fill-opacity="{line}"/>')
    return w, h, f'<defs>{defs}</defs>{out}'


# 밝은 테두리와 어두운 테두리: 제목줄 색(앞, 뒤), 단추 그림(앞, 뒤, 꺼짐), 단추 바탕(올림, 누름), 제목 글자(앞, 뒤)
for theme, bar, idle, ink0, dim, off, over, press, text, text2 in (
        ('SonogonOS', '#F3F3F3', '#F9F9F9', '#1B1B1B', '#9A9A9A', '#C4C4C4', '#E2E2E2', '#D3D3D3', '27,27,27', '130,130,130'),
        ('SonogonOSDark', '#292C30', '#202326', '#F2F2F2', '#8A8D90', '#5A5D60', '#3B3F44', '#4A4E54', '242,242,242', '140,143,146')):
    T = f'aurorae/themes/{theme}'
    w, h, a = decoration('', bar, .26, .34)
    _, _, b = decoration('-inactive', idle, .16, .20)
    _, _, m = decoration('-maximized', bar, 0, 0)
    _, _, n = decoration('-maximized-inactive', idle, 0, 0)
    put(f'{T}/decoration.svg', svg(w * 2 + 10, h * 2 + 10, a + f'<g transform="translate({w + 10} 0)">{b}</g><g transform="translate(0 {h + 10})">{m}</g><g transform="translate({w + 10} {h + 10})">{n}</g>'))
    BW, BH = 46, 32
    shapes = {
        'minimize': '<path d="M18 16.5h10" {s}/>', 'maximize': '<rect x="18.5" y="11.5" width="9" height="9" rx="1.2" {s}/>',
        'restore': '<rect x="18.5" y="13.5" width="7" height="7" rx="1" {s}/><path d="M20.5 11.5h5a2 2 0 0 1 2 2v5" {s}/>',
        'close': '<path d="M18.5 11.5l9 9M27.5 11.5l-9 9" {s}/>',
    }
    for name, shape in shapes.items():
        red = name == 'close'
        states = {'active': (None, ink0), 'inactive': (None, dim), 'hover': ('#C42B1C' if red else over, '#FFF' if red else ink0),
                  'hover-inactive': ('#C42B1C' if red else over, '#FFF' if red else ink0), 'pressed': ('#B4382B' if red else press, '#FFF' if red else ink0),
                  'deactivated': (None, off), 'deactivated-inactive': (None, off)}
        body = ''
        for i, (state, (back, ink)) in enumerate(states.items()):
            corner = f'<path d="M0 0H{BW - R}a{R} {R} 0 0 1 {R} {R}V{BH}H0z" fill="{back}"/>' if red else f'<path d="M0 0H{BW}V{BH}H0z" fill="{back}"/>'
            body += (f'<g transform="translate({i * 50} 0)"><g id="{state}-center"><rect width="{BW}" height="{BH}" fill="#000" fill-opacity="0"/>{corner if back else ""}'
                     + shape.replace('{s}', f'fill="none" stroke="{ink}" stroke-width="1.05" stroke-linecap="round"') + '</g></g>')
        put(f'{T}/{name}.svg', svg(50 * len(states), BH, body))
    put(f'{T}/{theme}rc', f"""[General]
ActiveTextColor={text},255
InactiveTextColor={text2},255
TitleAlignment=Left
TitleVerticalAlignment=Center
Animation=90
Shadow=true

[Layout]
BorderLeft={B}
BorderRight={B}
BorderBottom={B}
TitleEdgeTop=0
TitleEdgeBottom=0
TitleEdgeLeft=10
TitleEdgeRight=0
TitleEdgeTopMaximized=0
TitleEdgeBottomMaximized=0
TitleEdgeLeftMaximized=10
TitleEdgeRightMaximized=0
TitleBorderLeft=8
TitleBorderRight=8
TitleHeight={TB}
ButtonWidth={BW}
ButtonHeight={BH}
ButtonSpacing=0
ButtonMarginTop=0
ExplicitButtonSpacer=10
PaddingTop={PT}
PaddingBottom={PB}
PaddingLeft={PL}
PaddingRight={PL}
""")
    put(f'{T}/metadata.json', json.dumps({'KPlugin': {'Id': theme, 'Name': theme, 'License': 'GPL-2.0-or-later'}}, indent=2))
    put(f'{T}/metadata.desktop', f'[Desktop Entry]\nName={theme}\nType=Service\nX-KDE-PluginInfo-Name={theme}\nX-KDE-PluginInfo-License=GPL\n')
print('그림을 만들었습니다:', SHARE)
