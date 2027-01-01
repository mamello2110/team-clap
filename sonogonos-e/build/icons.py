"""모든 아이콘을 같은 모양으로: elementary-xfce(GPL-2+)의 단색 그림을 우리 색 타일 위에 얹습니다. chroot 안에서 실행.
art/make.py가 직접 그린 아이콘은 그대로 두고 빈 이름만 채웁니다. 다른 회사 앱의 아이콘은 건드리지 않습니다."""
import glob, math, os, re, xml.etree.ElementTree as ET
SRC, OUT = '/usr/share/icons/elementary-xfce', '/usr/share/icons/SonogonE'
SVG = 'http://www.w3.org/2000/svg'
ET.register_namespace('', SVG)
MINT, BLUE, INDIGO, RED, SLATE, PINK, AMBER, VIOLET, NIGHT, TEAL, ORANGE = \
    '#12A67C', '#3BA7E8', '#4C6FFF', '#E8554D', '#5B6472', '#E8508A', '#F2A33A', '#8C6BE8', '#22302C', '#1FA7B8', '#E85A2A'
PAINT = re.compile(r'(fill|stroke)(\s*[:=]\s*["\']?)\s*(#[0-9a-fA-F]{3,8}|currentColor|black|white|rgb\([^)]*\))')
glyphs = {os.path.basename(p)[:-13]: p for d in ('places', 'categories', 'status', 'devices', 'actions', 'apps') for p in glob.glob(f'{SRC}/{d}/symbolic/*-symbolic.svg')}
cache, count = {}, 0


def art(name, color):
    """단색 그림을 color로 칠해 (viewBox, 내용)으로"""
    if name not in cache:
        root = ET.parse(glyphs[name]).getroot()
        for bad in [e for e in root if e.tag.split('}')[-1] in ('metadata', 'namedview', 'title', 'desc', 'style')]:
            root.remove(bad)
        for e in root.iter():
            for a in [a for a in e.attrib if a.startswith('{') or a in ('class', 'id') and '#' + e.get('id', '-') not in ET.tostring(root, 'unicode')]:
                del e.attrib[a]
        num = lambda v: float(re.match(r'[\d.]+', v or '16')[0])
        box = root.get('viewBox') or f'0 0 {num(root.get("width")):g} {num(root.get("height")):g}'
        extra = '' if root.get('fill') else ' fill="#000"'
        cache[name] = box, f'<g{extra}>' + ''.join(ET.tostring(e, 'unicode').replace(f' xmlns="{SVG}"', '') for e in root) + '</g>'
    box, body = cache[name]
    return box, PAINT.sub(lambda m: m[1] + m[2] + color, body)


def put(kind, name, text):
    global count
    path = f'{OUT}/scalable/{kind}/{name}.svg'
    if os.path.exists(path):
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)
    count += 1


def tile(kind, name, glyph, color):
    box, body = art(glyph, '#fff')
    put(kind, name, f'<svg xmlns="{SVG}" width="64" height="64" viewBox="0 0 28 28"><rect x="1" y="1" width="26" height="26" rx="7.500" fill="{color}"/>'
        f'<svg x="6.500" y="6.500" width="15" height="15" viewBox="{box}">{body}</svg></svg>')


# 앱과 설정 화면
APPS = '''org.xfce.settings.appearance preferences-desktop-theme|format-text-larger|PINK
org.xfce.settings.display preferences-desktop-display xfce4-display|video-display|BLUE
org.xfce.settings.keyboard preferences-desktop-keyboard fcitx org.fcitx.Fcitx5|input-keyboard|SLATE
org.xfce.settings.mouse preferences-desktop-mouse|input-mouse|SLATE
org.xfce.settings.color preferences-color xiccd|preferences-color|ORANGE
org.xfce.settings.accessibility preferences-desktop-accessibility|preferences-desktop-accessibility|INDIGO
org.xfce.settings.default-applications preferences-desktop-default-applications|starred|AMBER
org.xfce.settings.editor|document-edit|SLATE
org.xfce.xfdesktop preferences-desktop-wallpaper|video-display|PINK
org.xfce.xfwm4 preferences-system-windows|view-restore|INDIGO
org.xfce.xfwm4-tweaks preferences-desktop-effects|view-dual|VIOLET
org.xfce.workspaces org.xfce.panel.pager|view-grid|INDIGO
org.xfce.panel|panel-left|TEAL
org.xfce.appfinder org.xfce.catfish preferences-system-search|system-search|MINT
org.xfce.notification preferences-desktop-notification|notification|RED
org.xfce.powermanager preferences-system-power xfce4-battery-plugin|battery-full|MINT
org.xfce.ScreenSaver preferences-desktop-screensaver system-lock-screen gnome-lockscreen locked|system-lock-screen|NIGHT
org.xfce.session preferences-system-session|application-exit|RED
org.xfce.volman xfce-mount|drive-removable-media|TEAL
org.xfce.terminal-settings|utilities-terminal|SLATE
org.xfce.taskmanager utilities-system-monitor|utilities-system-monitor|TEAL
org.xfce.about org.gnome.Yelp help-browser help info|help-browser|BLUE
org.xfce.mailreader internet-mail xfce-mail|internet-mail|BLUE
org.xfce.parole multimedia-video-player parole|media-playback-start|PINK
multimedia-volume-control preferences-desktop-sound preferences-desktop-multimedia xfce4-pulseaudio-plugin org.pulseaudio.pavucontrol|audio-speakers|PINK
accessories-calculator calc|accessories-calculator|AMBER
accessories-character-map gucharmap|accessories-character-map|VIOLET
software-properties|software-update-available|SLATE
synaptic system-software-update livepatch|system-software-update|MINT
jockey|drive-harddisk-system|SLATE
nm-device-wireless preferences-system-network preferences-system-network-proxy network-workgroup|network-wireless-signal-excellent|BLUE
input-keyboard|input-keyboard|SLATE
mini.xterm|utilities-terminal|NIGHT
gvim vim|document-edit|MINT
xfsm-logout system-log-out xfsm-switch-user|application-exit|RED
system-shutdown xfsm-shutdown|system-shutdown|RED
system-reboot xfsm-reboot|system-reboot|AMBER
system-suspend xfsm-suspend system-hibernate xfsm-hibernate system-suspend-hibernate xfsm-lock|weather-clear-night|INDIGO
system-users preferences-desktop-user|system-users|TEAL
system-config-printer|printer|SLATE
preferences-desktop-locale system-config-language|preferences-desktop-locale|INDIGO
preferences-system-time org.xfce.panel.clock|preferences-system-time|SLATE
preferences-desktop-font|format-text-bold|VIOLET
preferences-bluetooth blueman bluetooth|bluetooth-active|INDIGO
office-calendar org.xfce.orage|office-calendar|RED
menulibre xfce4-panel-menu org.xfce.panel.applicationsmenu|open-menu|MINT
application-x-executable application-default-icon application-x-desktop image-missing exec|application-menu|SLATE
security-high security-medium security-low|security-high|MINT
sonogon-back|go-previous|BLUE
sonogon-lock|system-lock-screen|NIGHT
sonogon-reset|view-refresh|RED
sonogon-update|system-software-update|MINT
sonogon-files|folder|BLUE
sonogon-mode|weather-clear-night|VIOLET
sonogon-motion|view-restore|TEAL'''
for row in APPS.split('\n'):
    names, glyph, color = row.split('|')
    for n in names.split():
        tile('apps', n, glyph, globals()[color])
CATS = {'accessories': ('applications-utilities', TEAL), 'utilities': ('applications-utilities', TEAL), 'development': ('applications-development', NIGHT), 'games': ('applications-games', RED),
        'graphics': ('applications-graphics', AMBER), 'internet': ('applications-internet', INDIGO), 'multimedia': ('applications-multimedia', PINK), 'office': ('applications-office', VIOLET),
        'other': ('applications-other', SLATE), 'science': ('applications-science', BLUE), 'education': ('applications-education', BLUE), 'system': ('system-devices', SLATE), 'engineering': ('applications-engineering', ORANGE)}
for n, (g, c) in CATS.items():
    tile('categories', 'applications-' + n, g, c)
for n, g, c in (('preferences-desktop-personal', 'user-info', PINK), ('preferences-desktop-peripherals', 'input-mouse', TEAL), ('preferences-other', 'preferences-other', SLATE),
                ('user-bookmarks', 'starred', AMBER), ('starred', 'starred', AMBER), ('emblem-favorite', 'starred', AMBER), ('document-open-recent', 'document-open-recent', BLUE), ('view-list', 'view-grid', MINT), ('avatar-default', 'avatar-default', MINT)):
    tile('categories', n, g, c)
    if n == 'document-open-recent':
        tile('places', 'folder-recent', g, c)
# 알림과 상태
for names, g, c in (('dialog-error gtk-dialog-error error process-stop process-error computer-fail network-error', 'dialog-error', RED), ('dialog-warning gtk-dialog-warning', 'dialog-warning', AMBER),
                    ('dialog-information gtk-dialog-info', 'dialog-information', BLUE), ('dialog-question gtk-dialog-question', 'dialog-question', MINT), ('dialog-password gtk-dialog-authentication', 'dialog-password', NIGHT)):
    for n in names.split():
        tile('status', n, g, c)
BY = (('avatar', MINT), ('battery', MINT), ('audio', PINK), ('network', BLUE), ('nm-', BLUE), ('bluetooth', INDIGO), ('weather', BLUE), ('mail', BLUE), ('security', MINT), ('printer', SLATE), ('media', VIOLET), ('drive', SLATE), ('input', SLATE),
      ('camera', AMBER), ('video', BLUE), ('phone', TEAL), ('computer', BLUE), ('notification', TEAL), ('display', AMBER), ('microphone', PINK), ('software', MINT), ('process-completed', MINT))
for d in ('status', 'devices', 'categories', 'apps'):
    for p in glob.glob(f'{SRC}/{d}/48/*'):
        n = os.path.splitext(os.path.basename(p))[0]
        base = n.removeprefix('notification-') if n.startswith('notification-') else n
        g = next((x for x in (base, n, base.rsplit('-', 1)[0], base.rsplit('-', 2)[0]) if x in glyphs), None)
        if g and not n.endswith('-symbolic') and (d != 'apps' or re.match('preferences|system|utilities|accessories|multimedia|internet|office|help', n)):
            tile(d, n, g, next((c for k, c in BY if base.startswith(k)), SLATE))
tile('devices', 'gnome-dev-harddisk', 'drive-harddisk', SLATE)
# 도구 막대의 작은 단추: 타일 없이 진한 단색
for d in ('actions',):
    for n in sorted({os.path.splitext(os.path.basename(p))[0] for p in glob.glob(f'{SRC}/{d}/*/*') if '/symbolic/' not in p} | {n for n, p in glyphs.items() if '/actions/' in p}):
        if n in glyphs:
            for theme, ink in (('SonogonE', '#3F4F4A'), ('SonogonE-dark', '#D5E0DC')):
                OUT = '/usr/share/icons/' + theme
                box, body = art(n, ink)
                put(d, n, f'<svg xmlns="{SVG}" width="24" height="24" viewBox="0 0 24 24"><svg x="4" y="4" width="16" height="16" viewBox="{box}">{body}</svg></svg>')
OUT = '/usr/share/icons/SonogonE'
with open('/usr/share/icons/SonogonE-dark/index.theme', 'w') as f:
    f.write('[Icon Theme]\nName=SonogonE-dark\nInherits=SonogonE,elementary-xfce-dark,Adwaita,hicolor\nDirectories=scalable/actions\n\n[scalable/actions]\nSize=64\nMinSize=8\nMaxSize=512\nType=Scalable\nContext=Actions\n')
# 파일 종류: 모서리를 접은 흰 종이 + 색 그림
KIND = (('pdf|postscript', 'document-print', RED), ('audio|ogg|playlist', 'folder-music', PINK), ('video|movie', 'media-playback-start', VIOLET), ('image|illustrator|graphics|photo', 'folder-pictures', AMBER),
        ('zip|rar|tar|compress|archive|7z|cab|package|cd-image|iso|efi', 'application-add', ORANGE), ('spreadsheet|excel|csv|sheet', 'view-grid', MINT), ('presentation|powerpoint|slideshow', 'display-projector', ORANGE),
        ('executable|appimage|flatpak|x-ms|shared', 'application-menu', SLATE), ('font', 'format-text-bold', VIOLET), ('certificate|pgp|pkix', 'dialog-password', MINT),
        ('script|json|xml|html|x-c|java|python|css|sql|toml|dart|x-', 'applications-development', NIGHT), ('', 'folder-documents', BLUE))
for p in glob.glob(f'{SRC}/mimetypes/48/*') + ['x/text-x-generic.', 'x/application-x-generic.', 'x/unknown.']:
    n = os.path.splitext(os.path.basename(p))[0]
    if n in ('application-x-executable',):
        continue
    glyph, color = ('folder-documents', BLUE) if n in ('text-x-generic', 'text-plain', 'unknown') else next((g, c) for k, g, c in KIND if re.search(k, n))
    if glyph not in glyphs:
        glyph = 'folder-documents'
    box, body = art(glyph, color)
    put('mimetypes', n, f'<svg xmlns="{SVG}" width="64" height="64" viewBox="0 0 28 28"><path d="M7.500 2H17l6 6v15.500a2.500 2.500 0 0 1-2.500 2.500h-13A2.500 2.500 0 0 1 5 23.500v-19A2.500 2.500 0 0 1 7.500 2z" fill="#fff" stroke="#C9D5D0" stroke-width=".8"/>'
        f'<path d="M17 2l6 6h-4a2 2 0 0 1-2-2z" fill="{color}" opacity=".55"/><svg x="8" y="11" width="12" height="12" viewBox="{box}">{body}</svg></svg>')


# ---- 막대의 단색 표시: 와이파이, 소리, 배터리 (GTK가 색을 칠하므로 면으로만 그림)
def ring(cx, cy, r, w, a, b, more=''):
    """부채꼴 띠: 각도 a~b (위쪽이 0도)"""
    pt = lambda q, t: f'{cx + q * math.sin(math.radians(t)):.2f} {cy - q * math.cos(math.radians(t)):.2f}'
    return f'<path d="M{pt(r + w / 2, a)}A{r + w / 2} {r + w / 2} 0 0 1 {pt(r + w / 2, b)}A{w / 2} {w / 2} 0 0 1 {pt(r - w / 2, b)}A{r - w / 2} {r - w / 2} 0 0 0 {pt(r - w / 2, a)}A{w / 2} {w / 2} 0 0 1 {pt(r + w / 2, a)}z"{more}/>'


def mono(names, body):
    for n in names.split():
        put('status', n + '-symbolic', f'<svg xmlns="{SVG}" width="16" height="16" viewBox="0 0 16 16"><g fill="#3c3c3c">{body}</g></svg>')


DIM = ' opacity=".3"'
SLASH = '<path d="M2.300 1.600l12 12-1 1-12-12z"/>'
for level, names in ((0, 'nm-signal-00 network-wireless-signal-none network-wireless-signal-weak'), (1, 'nm-signal-25 nm-signal-50 network-wireless-signal-ok network-wireless-signal-okay'),
                     (2, 'nm-signal-75 nm-signal-100 network-wireless-signal-good network-wireless-signal-excellent network-wireless network-wireless-connected')):
    wifi = '<circle cx="8" cy="12.600" r="1.600"/>' + ring(8, 13, 5.2, 1.7, -42, 42, DIM if level < 1 else '') + ring(8, 13, 9, 1.7, -42, 42, DIM if level < 2 else '')
    mono(names + ' ' + ' '.join(n + '-secure' for n in names.split()), wifi)
off = '<g opacity=".4"><circle cx="8" cy="12.600" r="1.600"/>' + ring(8, 13, 5.2, 1.7, -42, 42) + ring(8, 13, 9, 1.7, -42, 42) + '</g>'
mono('nm-no-connection network-offline network-wireless-offline network-wireless-disconnected network-wired-offline network-wired-disconnected', off + SLASH)
speaker = '<path d="M1.500 5.800h2.700L8 2.600v10.800L4.200 10.200H1.500z"/>'
mono('audio-volume-low', speaker + ring(7.5, 8, 3, 1.5, 50, 130) + ring(7.5, 8, 5.9, 1.5, 48, 132, DIM))
mono('audio-volume-medium audio-volume-high audio-volume-overamplified', speaker + ring(7.5, 8, 3, 1.5, 50, 130) + ring(7.5, 8, 5.9, 1.5, 48, 132))
mono('audio-volume-muted audio-volume-muted-blocking audio-volume-off', speaker + '<path d="M10 5.900l1-1 4.300 4.300-1 1zM14.300 4.900l1 1L11 10.200l-1-1z"/>')


def battery(names, part, charging):
    w = max(0.8, 8.6 * part)
    case = '<path fill-rule="evenodd" d="M2.800 4h8.900A1.800 1.800 0 0 1 13.500 5.800v4.400A1.800 1.800 0 0 1 11.700 12H2.800A1.800 1.800 0 0 1 1 10.200V5.800A1.800 1.800 0 0 1 2.800 4zM2.900 5.300a.6.600 0 0 0-.6.600v4.200a.6.600 0 0 0 .6.600h8.700a.6.600 0 0 0 .6-.6V5.900a.6.600 0 0 0-.6-.6z"/><path d="M14.200 6.500h.4a.8.800 0 0 1 .8.800v1.400a.8.800 0 0 1-.8.800h-.4z"/>'
    bolt = '<path d="M8.300 5.700L4.900 8.500h2l-.7 1.900L9.700 7.500h-2z"/>'
    mono(names, case + (bolt if charging else f'<rect x="2.950" y="6" width="{w:.2f}" height="4" rx=".5"/>'))


for i in range(0, 101, 10):
    battery(f'battery-level-{i}', i / 100, False)
    battery(f'battery-level-{i}-charging', i / 100, True)
for n, p in (('full', 1), ('good', .7), ('low', .25), ('caution', .15), ('empty', 0)):
    battery('battery-' + n, p, False)
    battery(f'battery-{n}-charging', p, True)
battery('battery-full-charged battery-level-100-charged', 1, True)

sizes = [d for d in ('apps', 'places', 'categories', 'status', 'devices', 'actions', 'mimetypes')]
ctx = {'apps': 'Applications', 'places': 'Places', 'categories': 'Categories', 'status': 'Status', 'devices': 'Devices', 'actions': 'Actions', 'mimetypes': 'MimeTypes'}
with open(OUT + '/index.theme', 'w') as f:
    f.write('[Icon Theme]\nName=SonogonE\nInherits=elementary-xfce,Adwaita,hicolor\nDirectories=' + ','.join('scalable/' + d for d in sizes) + '\n')
    for d in sizes:
        f.write(f'\n[scalable/{d}]\nSize=64\nMinSize=8\nMaxSize=512\nType=Scalable\nContext={ctx[d]}\n')
print('아이콘', count, '개')
