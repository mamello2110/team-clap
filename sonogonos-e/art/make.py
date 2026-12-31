"""SonogonOS E의 그림을 모두 만듭니다: 아이콘, 로고, 창 테두리(xfwm4), 배경화면.   python3 art/make.py  (Pillow, node+playwright 필요)
물결 무늬와 네모 상자 로고는 S와 같은 가족이고, 색은 민트입니다."""
import json
import os
import subprocess
import tempfile

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '../layer/usr/share')
MINT = '#12A67C'


def save(path, text):
    path = os.path.join(OUT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)


# ------------------------------------------------------------------ 아이콘 (28칸 위에 그림)
def line(d, w=2, more=''):
    return f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"{more}/>'


ICONS = {      # 이름: (바탕색, 그림, 이 그림을 쓸 다른 이름들)
    'files': ('#3BA7E8', '<path d="M5 9.5A2.5 2.5 0 0 1 7.5 7h4L14 9.5h6.500A2.500 2.500 0 0 1 23 12v7a2.500 2.500 0 0 1-2.500 2.500h-13A2.500 2.500 0 0 1 5 19z" fill="#fff"/>', 'org.xfce.thunar Thunar system-file-manager org.xfce.filemanager file-manager'),
    'web': ('#4C6FFF', '<circle cx="14" cy="14" r="7.500" fill="none" stroke="#fff" stroke-width="2"/>' + line('M6.500 14h15M14 6.500c-5 5-5 10 0 15M14 6.500c5 5 5 10 0 15', 1.7), 'web-browser org.xfce.webbrowser internet-web-browser'),
    'market': ('#E85A2A', '<path d="M7 11h14l-1 10H8z" fill="#fff"/>' + line('M10.500 13V10a3.500 3.500 0 0 1 7 0v3'), 'sonogon-market system-software-install'),
    'settings': ('#5B6472', line('M7 10h14M7 18h14') + '<circle cx="17.500" cy="10" r="2.800" fill="#fff"/><circle cx="10.500" cy="18" r="2.800" fill="#fff"/>', 'org.xfce.settings.manager preferences-system preferences-desktop'),
    'music': ('#E8508A', line('M11.500 19.500V9l9-2v10.500') + '<circle cx="9.300" cy="19.500" r="2.500" fill="#fff"/><circle cx="18.300" cy="17.500" r="2.500" fill="#fff"/>', 'multimedia-audio-player org.xfce.parole org.xfce.Parole parole'),
    'photo': ('#F2A33A', '<rect x="6" y="8" width="16" height="12.500" rx="2.500" fill="none" stroke="#fff" stroke-width="2"/><path d="M8 19l4.500-5 3 3 2-2 3 4z" fill="#fff"/>', 'org.xfce.ristretto ristretto multimedia-photo-viewer'),
    'note': ('#8C6BE8', '<rect x="8" y="6" width="12" height="16" rx="2" fill="#fff"/><path d="M10.500 11h7M10.500 14h7M10.500 17h4" stroke="#8C6BE8" stroke-width="1.500"/>', 'org.xfce.mousepad mousepad accessories-text-editor'),
    'terminal': ('#22302C', line('M8 10l4 4-4 4M14.500 18.500H20', 2.2), 'org.xfce.terminal org.xfce.terminalemulator utilities-terminal xfce4-terminal'),
    'shot': ('#1FA7B8', line('M8 11V8h3M17 8h3v3M20 17v3h-3M11 20H8v-3') + '<circle cx="14" cy="14" r="2.800" fill="#fff"/>', 'org.xfce.screenshooter applets-screenshooter'),
}
WAVES = '<path d="M6 27A21 21 0 0 1 27 6v14a7 7 0 0 1-7 7z" fill="#fff" opacity=".28"/><path d="M12.500 27A14.500 14.500 0 0 1 27 12.500V20a7 7 0 0 1-7 7z" fill="#fff" opacity=".5"/><path d="M19 27a8 8 0 0 1 8-8v1a7 7 0 0 1-7 7z" fill="#fff"/>'
MARK = f'<rect x="1" y="1" width="26" height="26" rx="7.500" fill="{MINT}"/>{WAVES}'
BOX = '<rect x="32.500" y="4" width="20" height="20" rx="5.500" fill="#fff" stroke="#8c8c8c"/><path d="M38.500 9h8.500v2.600h-5.600v1.900h5v2.500h-5v2h5.600V20.600h-8.500z" transform="translate(-.3 -.8)" fill="#16211f"/>'


def icons():
    base = 'icons/SonogonE/scalable/apps/'
    for name, (color, body, others) in ICONS.items():
        svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 28 28"><rect x="1" y="1" width="26" height="26" rx="7.500" fill="{color}"/>{body}</svg>\n'
        for n in others.split():
            save(base + n + '.svg', svg)
    save(base + 'sonogon.svg', f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 28 28">{MARK}</svg>\n')
    save('sonogon/menu.svg', f'<svg xmlns="http://www.w3.org/2000/svg" width="108" height="56" viewBox="0 0 54 28">{MARK}{BOX}</svg>\n')
    def folder(inner, a=MINT, b='#2DB88F'):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64"><path d="M6 18a6 6 0 0 1 6-6h13l6 6h21a6 6 0 0 1 6 6v24a6 6 0 0 1-6 6H12a6 6 0 0 1-6-6z" fill="{a}"/>'
                f'<path d="M6 26h52v22a6 6 0 0 1-6 6H12a6 6 0 0 1-6-6z" fill="{b}"/>{inner}</svg>\n')

    def white(d):
        return f'<path d="{d}" fill="none" stroke="#fff" stroke-width="3.2" stroke-linecap="round" stroke-linejoin="round"/>'
    PLACES = {'folder inode-directory folder-publicshare folder-templates': '', 'user-home folder-home': white('M22 41l10-9 10 9M25 39v8h14v-8'), 'user-desktop folder-desktop': white('M22 33h20v12H22zM28 49h8'),
              'folder-documents': white('M25 33h14M25 39.500h14M25 46h8'), 'folder-download folder-downloads': white('M32 31v14M26 40l6 6 6-6'),
              'folder-music': white('M28 45V34l9-2v11') + '<circle cx="25.500" cy="45" r="3" fill="#fff"/><circle cx="34.500" cy="43" r="3" fill="#fff"/>',
              'folder-pictures': white('M22 46l7-8 5 5 3-3 5 6') + '<circle cx="39" cy="34" r="2.500" fill="#fff"/>', 'folder-videos': '<path d="M28 32l11 7.500L28 47z" fill="#fff"/>'}
    for names, inner in PLACES.items():
        for n in names.split():
            save('icons/SonogonE/scalable/places/' + n + '.svg', folder(inner))
    for n, lid in (('user-trash', ''), ('user-trash-full', '<path d="M22 15l7-7 5 6 6-5 3 6z" fill="#BDE8D7"/>')):
        save(f'icons/SonogonE/scalable/places/{n}.svg', f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">{lid}<path d="M15 20h34l-3 32a5 5 0 0 1-5 4.500H23a5 5 0 0 1-5-4.500z" fill="#fff" stroke="#9FB5AD" stroke-width="1.500"/><rect x="11" y="13.500" width="42" height="7.500" rx="3.700" fill="{MINT}"/><path d="M27 29v18M37 29v18" stroke="#9FB5AD" stroke-width="3" stroke-linecap="round"/></svg>\n')


# ------------------------------------------------------------------ 창 테두리. 4배로 그려서 줄임
def frames(theme, k, dark):
    bar, edge, ink, dot = ('#1B2523', '#35433F', '#E7EFEC', '#3A4844') if dark else ('#F4F7F6', '#CBD5D1', '#2B3734', '#C9D2CF')
    side = '#1B2523' if dark else '#FFFFFF'
    path = os.path.join(OUT, 'themes', theme, 'xfwm4')
    os.makedirs(path, exist_ok=True)
    s = 4
    H, R = round(34 * k), round(11 * k)

    def new(w, h, color=None):
        return Image.new('RGBA', (w * s, h * s), color or (0, 0, 0, 0))

    def put(im, name):
        im = im.convert('RGBa').resize((im.width // s, im.height // s), Image.BOX).convert('RGBA')
        im.putalpha(im.getchannel('A').point(lambda a: 255 if a >= 128 else 0))      # xfwm4의 모서리는 반투명을 못 씀
        im.save(os.path.join(path, name + '.png'), optimize=True)
    for state in ('active', 'inactive'):
        faint = state == 'inactive'
        whole = new(80, H * 2)
        d = ImageDraw.Draw(whole)
        d.rounded_rectangle((0, 0, 80 * s - 1, H * 2 * s), R * s, fill=edge)
        d.rounded_rectangle((s, s, 79 * s - 1, H * 2 * s), (R - 1) * s, fill=bar)
        put(whole.crop((0, 0, R * s, H * s)), 'top-left-' + state)
        put(whole.crop(((80 - R) * s, 0, 80 * s, H * s)), 'top-right-' + state)
        for i in range(1, 6):
            put(whole.crop((36 * s, 0, 40 * s, H * s)), f'title-{i}-{state}')
        for name in ('left', 'right'):
            put(new(1, 8, edge), f'{name}-{state}')
        B = round(10 * k)
        low = new(80, H)
        d = ImageDraw.Draw(low)
        d.rounded_rectangle((0, -H * s, 80 * s - 1, B * s - 1), B * s, fill=edge)
        d.rounded_rectangle((s, -H * s, 79 * s - 1, (B - 1) * s - 1), (B - 1) * s, fill=bar)
        put(low.crop((36 * s, 0, 44 * s, B * s)), 'bottom-' + state)
        put(low.crop((0, 0, B * s, B * s)), 'bottom-left-' + state)
        put(low.crop(((80 - B) * s, 0, 80 * s, B * s)), 'bottom-right-' + state)
        for name in ('hide', 'maximize', 'maximize-toggled', 'close', 'menu'):
            for mood in (state,) if faint else ('active', 'prelight', 'pressed'):
                W, c = round(22 * k), None
                im = new(W, H, bar)
                ImageDraw.Draw(im).rectangle((0, 0, W * s, s - 1), fill=edge)
                d = ImageDraw.Draw(im)
                cx, cy, r = W * s / 2, H * s / 2 + s * .5, 7 * k * s
                hot = mood in ('prelight', 'pressed')
                fill = {'close': '#E8554D', 'hide': '#F2A33A'}.get(name, MINT) if hot else dot
                if name != 'menu':
                    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)
                c, w, q = '#FFFFFF' if hot else (edge if faint and dark else '#8A9893' if faint else ink), round(1.5 * k * s), 2.6 * k * s
                if not hot:                              # 그림처럼 점만. 마우스를 올리면 모양이 나옴
                    name_ = ''
                else:
                    name_ = name
                if name_ == 'close':
                    d.line((cx - q, cy - q, cx + q, cy + q), fill=c, width=w)
                    d.line((cx - q, cy + q, cx + q, cy - q), fill=c, width=w)
                elif name_ == 'hide':
                    d.line((cx - q, cy, cx + q, cy), fill=c, width=w)
                elif name_ == 'maximize':
                    d.rounded_rectangle((cx - q, cy - q, cx + q, cy + q), 1.2 * k * s, outline=c, width=w)
                elif name_ == 'maximize-toggled':
                    d.rounded_rectangle((cx - q, cy - q * .3, cx + q * .3, cy + q), k * s, outline=c, width=w)
                    d.line((cx - q * .2, cy - q, cx + q, cy - q, cx + q, cy + q * .2), fill=c, width=w)
                put(im, f'{name}-{mood}')
    with open(os.path.join(path, 'themerc'), 'w') as f:
        f.write(f'active_text_color={ink}\ninactive_text_color=#8A9893\nbutton_layout=|HMC\nbutton_offset=8\nbutton_spacing=0\nfull_width_title=true\ntitle_alignment=left\ntitle_horizontal_offset=6\n'
                'title_shadow_active=false\ntitle_shadow_inactive=false\ntitle_vertical_offset_active=1\ntitle_vertical_offset_inactive=1\n'
                'show_app_icon=false\nshadow_delta_height=2\nshadow_delta_width=0\nshadow_delta_x=0\nshadow_delta_y=-2\nshadow_opacity=45\nmaximized_offset=0\n')


# ------------------------------------------------------------------ 배경화면
def walls():
    def svg(bg, rings):
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="2560" height="1600" viewBox="0 0 1280 800">' + f'<rect width="1280" height="800" fill="{bg}"/>'
                + ''.join(f'<circle cx="640" cy="866" r="{r}" fill="{c}"/>' for r, c in rings) + '</svg>')
    sets = {'mint-light': svg('#F3FBF8', [(866, '#DDF3EA'), (684, '#BDE8D7'), (500, '#8FD9BD'), (318, '#4CC39A'), (160, '#12A67C')]),
            'mint-dark': svg('#0C1614', [(866, '#10211D'), (684, '#133029'), (500, '#154439'), (318, '#13624F'), (160, '#12A67C')])}
    path = os.path.join(OUT, 'backgrounds/sonogon')
    os.makedirs(path, exist_ok=True)
    with tempfile.TemporaryDirectory() as t:
        for n, x in sets.items():
            with open(f'{t}/{n}.html', 'w') as f:
                f.write('<style>*{margin:0}svg{display:block}</style>' + x)
        code = "const {chromium}=require('playwright');(async()=>{const b=await chromium.launch(),p=await b.newPage({viewport:{width:2560,height:1600}});for(const [a,o] of %s){await p.goto('file://'+a);await p.screenshot({path:o})}await b.close()})()"
        with open(t + '/s.js', 'w') as f:
            f.write(code % json.dumps([[f'{t}/{n}.html', f'{path}/{n}.png'] for n in sets]))
        subprocess.run(['node', t + '/s.js'], check=True)
    for n in sets:                                       # 색이 몇 개 없으므로 작게 줄어듦
        im = Image.open(f'{path}/{n}.png').convert('RGB').quantize(128, dither=0)
        im.save(f'{path}/{n}.png', optimize=True)


icons()
for name, k, dark in (('SonogonE', 1, False), ('SonogonE-dark', 1, True), ('SonogonE-hdpi', 1.5, False), ('SonogonE-dark-hdpi', 1.5, True)):
    frames(name, k, dark)
walls()
