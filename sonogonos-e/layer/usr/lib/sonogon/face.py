"""잠금 화면(lock-face)과 로그인 화면(greeter)이 함께 쓰는 것: 화면(Lock.qml)에 보여 줄 값"""
import glob
import json
import os
import pwd

from PyQt6.QtCore import QObject, QTimer, QUrl, pyqtProperty, pyqtSignal, pyqtSlot

QML = '/usr/share/sonogon/lock/Lock.qml'
WALL = '/usr/share/backgrounds/sonogon/mint-%s.png'


def text(path):
    try:
        with open(path, encoding='utf-8') as f:
            return f.read().strip()
    except (OSError, UnicodeDecodeError):
        return ''


def shared(folder):
    """look-share가 적어 둔 색과 배경"""
    try:
        light = bool(json.loads(text(folder + '/look.json'))['light'])
    except (ValueError, KeyError, TypeError):
        light = True
    return light, folder + '/wallpaper'


class Host(QObject):
    passed = pyqtSignal()                                # 맞음: 화면이 사라지는 동작을 한 뒤 finished()를 부름
    refused = pyqtSignal(str)
    shown = pyqtSignal()
    changed = pyqtSignal()
    looked = pyqtSignal()

    def __init__(self, user, needs_password, fresh):
        super().__init__()
        self._user, self._needs, self._fresh = user, needs_password, fresh
        self._light, self._wall = True, WALL % 'light'
        self._v = dict(cpu=0.0, memory=0.0, battery=-1, charging=False, online=False, song='', singer='', playing=False, caps=False)
        self._last = (0, 0)
        self._clock = QTimer(self, interval=2000, timeout=self.measure)

    def look(self, light, wall):
        from PyQt6.QtGui import QImageReader
        self._light, self._wall = light, wall if QImageReader(wall).canRead() else WALL % ('light' if light else 'dark')
        self.looked.emit()

    def start(self):
        self.measure()
        self._clock.start()

    def measure(self):
        v = self._v
        n = [int(x) for x in text('/proc/stat').split('\n')[0].split()[1:9]]
        total, idle = sum(n), n[3] + n[4]
        if self._last[0] and total > self._last[0]:
            v['cpu'] = 100 * (1 - (idle - self._last[1]) / (total - self._last[0]))
        self._last = (total, idle)
        m = {l.split(':')[0]: int(l.split()[1]) for l in text('/proc/meminfo').split('\n')[:5]}
        v['memory'] = 100 * (1 - m['MemAvailable'] / m['MemTotal'])
        v['battery'], v['charging'] = -1, False
        for b in glob.glob('/sys/class/power_supply/*'):
            if text(b + '/type') == 'Battery' and text(b + '/scope') != 'Device' and text(b + '/capacity').isdigit():
                v['battery'], v['charging'] = int(text(b + '/capacity')), text(b + '/status') == 'Charging'
        v['online'] = any(l.split()[1] == '00000000' for l in text('/proc/net/route').split('\n')[1:] if l)
        v['caps'] = any(text(p) not in ('', '0') for p in glob.glob('/sys/class/leds/*capslock/brightness'))
        self.extra(v)
        self.changed.emit()

    def extra(self, v):
        pass

    light = pyqtProperty(bool, lambda s: s._light, notify=looked)
    wallpaper = pyqtProperty(QUrl, lambda s: QUrl.fromLocalFile(s._wall), notify=looked)
    face = pyqtProperty(str, lambda s: json.dumps(dict(dark=s._light, color='#0F9A72' if s._light else '#3CCB9F', hour='#0C5943' if s._light else '#FFFFFF')), notify=looked)
    userName = pyqtProperty(str, lambda s: s._user, constant=True)
    needsPassword = pyqtProperty(bool, lambda s: s._needs, constant=True)
    fresh = pyqtProperty(bool, lambda s: s._fresh, constant=True)
    canPowerOff = pyqtProperty(bool, lambda s: s.power, constant=True)
    power = False
    cpu = pyqtProperty(float, lambda s: s._v['cpu'], notify=changed)
    memory = pyqtProperty(float, lambda s: s._v['memory'], notify=changed)
    battery = pyqtProperty(int, lambda s: s._v['battery'], notify=changed)
    charging = pyqtProperty(bool, lambda s: s._v['charging'], notify=changed)
    online = pyqtProperty(bool, lambda s: s._v['online'], notify=changed)
    caps = pyqtProperty(bool, lambda s: s._v['caps'], notify=changed)
    song = pyqtProperty(str, lambda s: s._v['song'], notify=changed)
    singer = pyqtProperty(str, lambda s: s._v['singer'], notify=changed)
    playing = pyqtProperty(bool, lambda s: s._v['playing'], notify=changed)

    @pyqtSlot(str)
    def submit(self, text): pass

    @pyqtSlot()
    def finished(self): pass

    @pyqtSlot()
    def sleep(self): pass

    @pyqtSlot()
    def powerOff(self): pass

    @pyqtSlot(str)
    def music(self, what): pass


def full_name(name):
    try:
        return pwd.getpwnam(name).pw_gecos.split(',')[0] or name
    except KeyError:
        return name


def view(host):
    from PyQt6.QtGui import QColor
    from PyQt6.QtQuick import QQuickView
    v = QQuickView()
    v.setColor(QColor('#000000'))
    v.setResizeMode(QQuickView.ResizeMode.SizeRootObjectToView)
    v.rootContext().setContextProperty('host', host)
    v.setSource(QUrl.fromLocalFile(QML))
    if v.status() != QQuickView.Status.Ready:
        raise SystemExit('\n'.join(e.toString() for e in v.errors()) or 'Lock.qml')
    return v
