"""켤 때의 그림: 고르는 화면(boot/menu)과 부팅 로고(plymouth). 시동 때는 한글 글꼴이 없으므로 글자도 그림으로.   python3 art/boot.py"""
import json, os, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); MENU = HERE + '/../boot/menu/'; PLY = HERE + '/../boot/plymouth/'
os.makedirs(MENU, exist_ok=True); os.makedirs(PLY, exist_ok=True)
MINT = '#12A67C'
E = lambda s: f'<b style="display:inline-grid;place-items:center;width:{s}px;height:{s}px;border-radius:{s * .26:.1f}px;background:#fff;color:#000;font-size:{s * .74:.1f}px;line-height:1;margin-left:{s * .5:.1f}px">E</b>'
box = lambda w, h, body, css='': f'<div style="width:{w}px;height:{h}px;display:flex;align-items:center;justify-content:center;white-space:nowrap;color:#fff;{css}">{body}</div>'
word = lambda k: f'<span style="font-weight:700;font-size:{66 * k:.1f}px;letter-spacing:-.5px">SonogonOS</span>'
name = lambda k: word(k) + E(56 * k)
jobs = [(PLY + 'name.png', 580, 100, box(580, 100, name(1))), (PLY + 'track.png', 480, 8, '<div style="width:480px;height:8px;border-radius:4px;background:#23332e"></div>'), (PLY + 'fill.png', 480, 8, f'<div style="width:480px;height:8px;border-radius:4px;background:{MINT}"></div>'),
        (MENU + 'name.png', 300, 52, box(300, 52, word(.56)))]
for f, w, t in (('msg-disk', 760, '디스크를 읽지 못했습니다. 잠시 뒤 윈도우로 돌아갑니다.'), ('msg-files', 1000, 'SonogonOS E 파일이 없거나 손상되었습니다. 잠시 뒤 윈도우로 돌아갑니다.'), ('msg-check', 760, '저장 공간을 검사하고 있습니다. 끄지 말고 기다려 주세요.')):
    jobs.append((PLY + f + '.png', w, 48, box(w, 48, t, 'font-size:28px;color:#c8c8c8')))
# 고른 단추의 색을 운영체제마다 다르게: GRUB은 고른 항목의 바탕 그림(pick_*)을 하나만 쓸 수 있음. 그래서 그 그림을 위로 길게 만들어
# 색이 다른 단추를 여러 개 넣어 두고, 항목 사이를 넓게(H) 벌려서 j번째 항목을 고르면 j번째 색만 보이는 자리(j*P)에 오게 함.
# 나머지 색은 화면에서 가려 둔 자리(cover.png)에 옴. 이름: <있는 것들>_*  w 윈도우, s SonogonOS S, e SonogonOS E
KINDS = {'w': ('Windows', '#3B7DF0'), 's': ('SonogonOS S', '#FF5B2E'), 'e': ('SonogonOS E', MINT)}
W, BH, P, H, R = 290, 52, 58, 168, 10                # 단추 너비, 높이, 단추 간격, 항목 간격(2P+BH 이상), 모서리
STEP = H - P                                         # 다음 색은 이만큼 위에
rect = lambda w, h, x, y, ww, hh, c: f'<svg style="display:block;position:absolute;left:0;top:0" width="{w}" height="{h}"><rect x="{x}" y="{y}" width="{ww}" height="{hh}" rx="{R}" fill="{c}"/></svg>'
jobs.append((MENU + 'cover.png', 8, 8, '<div style="width:8px;height:8px;background:#000"></div>'))
for have in ('wse', 'we', 'se', 'e'):
    n, zone = len(have), P * len(have)
    jobs.append((f'{MENU}{have}_off.png', W, zone, ''.join(rect(W, zone, 0, P * i, W, BH, '#262626') for i in range(n))))
    jobs.append((f'{MENU}{have}_text.png', W, zone, ''.join(f'<div style="position:absolute;left:0;top:{P * i}px;width:{W}px;line-height:{BH}px;text-align:center;font-size:16px;font-weight:700;color:#fff">{KINDS[k][0]}</div>' for i, k in enumerate(have))))
    up = STEP * (n - 1)                              # 항목 위로 나온 길이
    for part, x, w in (('w', 0, R), ('', R, 4), ('e', W - R, R)):
        for row, y, h in (('n', 0, up + 24), ('', up + 24, 4), ('s', up + 28, 24)):
            jobs.append((f'{MENU}{have}_pick_{row + part or "c"}.png', w, h, f'<svg style="display:block" width="{w}" height="{h}" viewBox="{x} {y} {w} {h}">' + ''.join(f'<rect x="0" y="{up - STEP * j}" width="{W}" height="{BH}" rx="{R}" fill="{KINDS[k][1]}"/>' for j, k in enumerate(have)) + '</svg>'))
    top = -91                                        # 화면 가운데에서 첫 단추까지
    at = lambda v: f'50%{v:+d}'
    low = H * (n - 1) + BH - zone                    # 단추 아래에서 가릴 길이
    with open(f'{MENU}theme_{have}.txt', 'w') as f:
        f.write(f"""# SonogonOS E: 전원을 켤 때 운영체제를 고르는 화면. 이 파일과 그림은 art/boot.py가 만듦
title-text: ""
desktop-color: "#000000"
# 뒤에 적은 것이 아래에 깔림
+ image {{ left = 50%-250 top = {at(top + zone + 64)} file = "hint.png" }}
+ progress_bar {{ id = "__timeout__" left = 50%-100 top = {at(top + zone + 22)} width = 160 height = 3 text = "" fg_color = "#FFFFFF" bg_color = "#3A3A3A" border_color = "#3A3A3A" show_text = false }}
+ image {{ left = 50%-150 top = 50%-165 file = "name.png" }}
+ image {{ left = {at(-W // 2)} top = {at(top)} file = "{have}_text.png" }}
+ image {{ left = {at(-W // 2 - 10)} top = {at(top + zone - P + BH)} width = {W + 20} height = {low + P} file = "cover.png" }}
+ image {{ left = {at(-W // 2 - 10)} top = {at(top - up - 4)} width = {W + 20} height = {up + 4} file = "cover.png" }}
+ boot_menu {{
  left = {at(-W // 2)}
  top = {at(top - up)}
  width = {W + 2}
  height = {up + H * (n - 1) + BH}
  item_height = 4
  item_padding = 0
  item_spacing = {H - 4}
  item_icon_space = 180
  icon_width = 0
  icon_height = 0
  item_color = "#000000"
  selected_item_color = "#000000"
  selected_item_pixmap_style = "{have}_pick_*.png"
  scrollbar = false
}}
+ image {{ left = {at(-W // 2)} top = {at(top)} file = "{have}_off.png" }}
""")
jobs.append((MENU + 'hint.png', 500, 26, box(500, 26, '방향키로 고르고 Enter를 누르세요. 그냥 두면 지난번에 쓴 것이 켜집니다.', 'font-size:14.500px;color:#a8a8a8')))
js = """const {chromium}=require('playwright');(async()=>{const jobs=JSON.parse(require('fs').readFileSync(0,'utf8'));const b=await chromium.launch();const p=await b.newPage();
for(const [f,w,h,s] of jobs){await p.setViewportSize({width:w,height:h});await p.setContent('<body style="margin:0;overflow:hidden;background:transparent;font-family:\\'Noto Sans CJK KR\\',sans-serif">'+s);await p.screenshot({path:f,omitBackground:true})}await b.close()})()"""
subprocess.run(['node', '-e', js], input=json.dumps(jobs), text=True, check=True)
