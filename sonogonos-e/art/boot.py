"""켤 때의 그림: 고르는 화면(boot/menu)과 부팅 로고(plymouth). 시동 때는 한글 글꼴이 없으므로 글자도 그림으로.   python3 art/boot.py"""
import json, os, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); MENU = HERE + '/../boot/menu/'; PLY = HERE + '/../boot/plymouth/'
os.makedirs(MENU, exist_ok=True); os.makedirs(PLY, exist_ok=True)
MINT = '#12A67C'
E = lambda s: f'<b style="display:inline-grid;place-items:center;width:{s}px;height:{s}px;border-radius:{s * .26:.1f}px;background:#fff;color:#000;font-size:{s * .74:.1f}px;line-height:1;margin-left:{s * .5:.1f}px">E</b>'
box = lambda w, h, body, css='': f'<div style="width:{w}px;height:{h}px;display:flex;align-items:center;justify-content:center;white-space:nowrap;color:#fff;{css}">{body}</div>'
name = lambda k: f'<span style="font-weight:700;font-size:{66 * k:.1f}px;letter-spacing:-.5px">SonogonOS</span>{E(56 * k)}'
jobs = [(PLY + 'name.png', 580, 100, box(580, 100, name(1))), (PLY + 'track.png', 480, 8, '<div style="width:480px;height:8px;border-radius:4px;background:#23332e"></div>'), (PLY + 'fill.png', 480, 8, f'<div style="width:480px;height:8px;border-radius:4px;background:{MINT}"></div>'),
        (MENU + 'name.png', 300, 52, box(300, 52, name(.52)))]
for f, w, t in (('msg-disk', 760, '디스크를 읽지 못했습니다. 잠시 뒤 윈도우로 돌아갑니다.'), ('msg-files', 1000, 'SonogonOS E 파일이 없거나 손상되었습니다. 잠시 뒤 윈도우로 돌아갑니다.'), ('msg-check', 760, '저장 공간을 검사하고 있습니다. 끄지 말고 기다려 주세요.')):
    jobs.append((PLY + f + '.png', w, 48, box(w, 48, t, 'font-size:28px;color:#c8c8c8')))
for f, t in (('windows', 'Windows'), ('sonogonos', 'SonogonOS E'), ('sonogons', 'SonogonOS S')):      # 단추(260) 가운데에 오도록 그림(190) 안에서 오른쪽으로 치우침
    jobs.append((MENU + f + '.png', 190, 42, f'<div style="position:relative;width:190px;height:42px"><span style="position:absolute;left:136px;top:0;line-height:42px;transform:translateX(-50%);white-space:nowrap;font-size:16px;letter-spacing:-.2px;font-weight:700;color:#fff">{t}</span></div>'))
jobs.append((MENU + 'hint.png', 500, 26, box(500, 26, '방향키로 고르고 Enter를 누르세요. 그냥 두면 지난번에 쓴 것이 켜집니다.', 'font-size:14.500px;color:#a8a8a8')))
for kind, color in (('item', '#22302c'), ('pick', MINT)):
    for part, (px, py) in {'nw': (0, 0), 'n': (10, 0), 'ne': (14, 0), 'w': (0, 10), 'c': (10, 10), 'e': (14, 10), 'sw': (0, 14), 's': (10, 14), 'se': (14, 14)}.items():
        w, h = 4 if part in ('n', 's', 'c') else 10, 4 if part in ('w', 'e', 'c') else 10
        jobs.append((f'{MENU}{kind}_{part}.png', w, h, f'<svg style="display:block" width="{w}" height="{h}" viewBox="{px} {py} {w} {h}"><rect width="24" height="24" rx="10" fill="{color}"/></svg>'))
js = """const {chromium}=require('playwright');(async()=>{const jobs=JSON.parse(require('fs').readFileSync(0,'utf8'));const b=await chromium.launch();const p=await b.newPage();
for(const [f,w,h,s] of jobs){await p.setViewportSize({width:w,height:h});await p.setContent('<body style="margin:0;overflow:hidden;background:transparent;font-family:\\'Noto Sans CJK KR\\',sans-serif">'+s);await p.screenshot({path:f,omitBackground:true})}await b.close()})()"""
subprocess.run(['node', '-e', js], input=json.dumps(jobs), text=True, check=True)
