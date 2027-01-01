#!/bin/bash
# S와 함께 쓰는 파일을 sonogonos-linux에서 그대로 가져와 E의 층에 넣음 (같은 것을 두 벌 두지 않으려고).   shared.sh <풀어 놓은 뿌리>
set -eu
S=$(realpath "$(dirname "$0")/../../sonogonos-linux/layer") R=$1
cd "$S"
cp -r --parents --no-preserve=ownership usr/lib/sonogon/{setup,set-password,update,update-system,signed_info.py,update-keys,reset,reset-system,market,market-apt,install-chrome,update-chrome,swap,update-good} \
    usr/share/sonogon/market usr/share/plymouth/themes/sonogon usr/share/polkit-1/actions/org.sonogon.{market,password,reset,update}.policy usr/local/share/applications/google-chrome.desktop \
    usr/share/applications/sonogon-market.desktop etc/systemd/system/sonogon-{chrome,swap,update-good}.service etc/systemd/system/sonogon-chrome-update.{service,timer} etc/systemd/system/{reboot,poweroff,halt}.target.d etc/systemd/system/{user@,unattended-upgrades}.service.d etc/systemd/{system,user,logind}.conf.d etc/systemd/system/sonogon-dpkg-repair.service etc/sysctl.d/99-sonogon.conf etc/skel/.config/fcitx5 "$R/"
mkdir -p "$R/usr/share/sonogon/lock"; K=usr/share/plasma/shells/org.kde.plasma.desktop/contents/lockscreen; cp --no-preserve=ownership $K/Sonogon{Face,Calendar,Note,Dday}.qml "$R/usr/share/sonogon/lock/"
python3 - "$R" <<'P'
"""E에서 다른 곳만 바꿈. 원래 글이 달라져서 못 찾으면 멈춤"""
import re, sys
root = sys.argv[1] + '/'


def edit(path, *pairs):
    t = open(root + path, encoding='utf-8').read()
    for a, b in pairs:
        assert a in t, (path, a)
        t = t.replace(a, b)
    open(root + path, 'w', encoding='utf-8').write(t)


L = 'usr/lib/sonogon/'
edit(L + 'update-good', ('pgrep -x -u 1000 plasmashell', 'pgrep -x -u 1000 xfce4-panel'))
edit(L + 'update', ('SonogonOS {', 'SonogonOS E {'), ('SonogonOS.exe', 'SonogonOS-E.exe'), ("    if '--watch' in sys.argv:\n        watch()\n", """    if '--new' in sys.argv:                              # 새 버전이 있으면 그 이름을 적음 (update-notice)
        try:
            info = latest()
        except Exception:
            sys.exit(1)
        if info['number'] <= int(NUMBER) or info['number'] in (failed(), waiting()):
            sys.exit(1)
        print(info['version'])
"""))
Q = 'usr/share/sonogon/lock/Sonogon'                     # 잠금 화면의 시계와 위젯: KDE의 부품을 빼고 민트색으로
edit(Q + 'Face.qml', ('import org.kde.kirigami as Kirigami\n', ''), ('                Kirigami.Theme.inherit: false                 // 음악과 배터리는 KDE의 부품이라 테마 색을 씀\n', ''),
     ('                Kirigami.Theme.colorSet: face.light ? Kirigami.Theme.Window : Kirigami.Theme.Complementary\n', ''), ('                Kirigami.Theme.textColor: face.tone.ink\n', ''),
     ('    SystemPalette { id: palette }\n', ''), ('palette.window.hslLightness > 0.5', 'host.light'),
     ('ink: "#1a1a1a", soft: "#5c5c5c", accent: "#C23A10", track: "#d8d8d8"', 'ink: "#16211F", soft: "#51635D", accent: "#0B7D5C", track: "#D3DCD8"'), ('box: "#d91a1a1a"', 'box: "#d91A2522"'), ('#FF8A68', '#5FD9B5'),
     ('"#3a3a3a"', '"#33413C"'), ('#FF5B2E', '#12A67C'), ('"#1a1a1a" : "#fff"', '"#0C5943" : "#fff"'))
edit(Q + 'Calendar.qml', ('#E85022', '#0F9A72'), ('#FF8A68', '#5FD9B5'))
edit('usr/local/share/applications/google-chrome.desktop', ('Icon=google-chrome', 'Icon=web-browser'))       # 크롬이 설치되기 전에도 그림이 보이게
edit(L + 'setup', ('#FF5A2C', '#12A67C'), ('#FF9A73', '#0B7D5C'), ('color: #140A06', 'color: #FFFFFF'), ('color: #F4F1EE; font-size', 'color: #16211F; font-size'), ('#B9B3AE', '#51635D'),
     ('background: #242220; border: 1px solid #45403C', 'background: #FFFFFF; border: 1px solid #BFD3CB'), ('border: 1px solid #5A544F', 'background: #FFFFFF; border: 1px solid #BFD3CB'), ('border-color: #F4F1EE', 'border-color: #12A67C'),
     ('border: 2px solid #F4F1EE', 'border: 2px solid #0B7D5C'), ('background: #3A3532; border-color: #3A3532; color: #8C857F', 'background: #CFE3DB; border-color: #CFE3DB; color: #7E948C'), ('border: 3px solid #45403C', 'border: 3px solid #BFD3CB'),
     ('background: #F4F1EE; color: #171412', 'background: #F3FBF8; color: #16211F'), ('background: #0B0A0A; }', 'background: #0C1614; color: #FFFFFF; }'),
     ("QColor('#121110')", "QColor('#F3FBF8')"), ("(.62, '#371C14'), (.44, '#7D3220'), (.25, '#12A67C')", "(.86, '#DDF3EA'), (.66, '#BDE8D7'), (.46, '#8FD9BD'), (.26, '#12A67C')"),
     ('SonogonOS에 오신 것을', 'SonogonOS E에 오신 것을'), ("button = 'SonogonOS 시작'", "button = '시작하기'"), ("'크롬과 소노곤 마켓, AI는 인터넷이", "'크롬과 소노곤 마켓은 인터넷이"),
     ("설정의 \\'잠금과 암호\\'에서", "설정의 \\'암호\\'에서"), ("나중에 \\'꾸미기\\'에서 배경화면과 작업 표시줄까지 바꿀 수 있습니다.", "나중에 설정에서 바꿀 수 있습니다."),
     ("앱은 \\'소노곤 마켓\\'에서 받고, 궁금한 것은 \\'소노곤 AI\\'에게 물어보세요.", "앱은 아래쪽 독의 \\'소노곤 마켓\\'에서 받을 수 있습니다."),
     ("lock, looks = tool('lock-settings'), tool('customize')", "lock, looks, bring = tool('lock-settings'), tool('customize'), tool('bring')"),
     ('class Done(Page):', '''class Bring(Page):
    button, skip = '가져오기', '건너뛰기'

    def __init__(self, window):
        super().__init__(window, 'S에서 내 파일을\\n가져올까요?', '이 컴퓨터의 SonogonOS S에 저장한 사진과 문서를 복사합니다. S에 있는 원래 파일은 그대로 남습니다.')
        self.end()
        self.found, self.over = None, False

    def enter(self):
        if self.found is None:
            self.note.setText('찾는 중입니다…')
            self.finding = Later(bring.look, self.show_found)
            self.finding.start()

    def show_found(self, out):
        self.found = out or (0, 0)
        self.note.setText(f'파일 {self.found[0]}개, {bring.words(self.found[1])}' if self.found[0] else '가져올 파일이 없습니다. 건너뛰어 주세요.')
        self.window_.look()

    def ready(self):
        return bool(self.found and self.found[0])

    def go(self):
        if self.over:
            return True
        self.window_.busy(True)
        self.work = bring.Copy()
        self.work.moved.connect(lambda n: self.note.setText(f'가져오는 중입니다… {n}%'))
        self.work.done.connect(self.copied)
        self.work.start()

    def copied(self, code):
        self.work.wait()
        self.over = code == 0
        self.window_.busy(False)
        self.note.setText(bring.SAY.get(code, bring.SAY[1]))
        if self.over:
            self.window_.next.setText('다음')
            self.window_.skip.hide()


class Done(Page):'''),
     ('for kind in (Welcome, Name, Network, Password, Look, Done):', "self.kinds = [Welcome, Name, Network, Password, Look] + [Bring] * os.path.exists('/run/sonogon/host/SonogonOS/data.img') + [Done]\n        for kind in self.kinds:"),
     ('if self.pages.count() == 6:', 'if self.pages.count() == len(self.kinds):'))
# 작은 창과 마켓을 E의 모양으로 (style.py)
for f, more in (('update', ''), ('reset', ''), ('market', ', False')):
    text = open(root + L + f, encoding='utf-8').read()
    text, n = re.subn(r'^( *)(app = QApplication\(.*\))$', rf'\1\2\n\1import style\n\1style.dress(app{more})', text, flags=re.M)
    assert n == 1, f
    # 창의 이름을 .desktop 파일과 같게 해야 독이 어느 앱의 창인지 알아봄
    text, n = re.subn(r"setApplicationName\('[^']*'\)(\s+app\.setDesktopFileName\('([^']*)'\))", r"setApplicationName('\2')\1", text)
    assert n == 1, f
    open(root + L + f, 'w', encoding='utf-8').write(text)
edit('usr/share/sonogon/market/Main.qml', *((a, b) for a, b in (
    ('width: 1080; height: 720', 'width: Math.min(1080, Screen.desktopAvailableWidth - 40); height: Math.min(720, Screen.desktopAvailableHeight - 60)'),
    ('color: "#1B1B1B" } GradientStop { position: 1; color: "#3A1C13"', 'color: "#15211E" } GradientStop { position: 1; color: "#123A2E"'),
    ('"#C9400F" : area.hovered ? "#F05E30"', '"#0B7D5C" : area.hovered ? "#19B98B"'), ('text: "S"; color: win.side', 'text: "E"; color: win.side'), ('point: "#E85022"', 'point: "#12A67C"'),
    ('"#121212" : "#F6F5F3"', '"#141D1B" : "#F4F7F6"'), ('"#191919"', '"#18221F"'), ('"#1E1E1E"', '"#1F2A27"'), ('"#292929" : "#F0EDEA"', '"#29403A" : "#EAF5F1"'),
    ('"#2C2C2C" : "#E6E2DE"', '"#33413C" : "#D9E3DF"'), ('"#FF8258" : "#C43D12"', '"#5FD0AB" : "#0B7D5C"'), ('글자로 쓰는 주황', '글자로 쓰는 민트'),
    ('[[300, "#5A2A1A"], [215, "#A83C1C"], [130, "#FF5B2E"]]', '[[300, "#14513F"], [215, "#0F7A5A"], [130, "#12A67C"]]'), ('color: "#FF8258"; font', 'color: "#8FDCC0"; font'))))
P
