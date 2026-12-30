"""QEMU를 화면 없이 띄우고 마우스, 키보드, 화면 캡처를 조종합니다. (smoke.py가 사용)"""
import json, os, shutil, socket, subprocess, tempfile, time
from PIL import Image


def uefi(usb, *extra, secure=False):
    """요즘 PC처럼 UEFI로 켜고, usb 이미지를 USB 메모리로 꽂은 가상 PC의 옵션"""
    vars_ = tempfile.mktemp(suffix='.fd')
    kind = '.ms' if secure else ''
    shutil.copy(f'/usr/share/OVMF/OVMF_VARS_4M{kind}.fd', vars_)
    return ('-machine', 'q35,smm=on',
            '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M{kind or ""}.fd',
            '-drive', f'if=pflash,format=raw,unit=1,file={vars_}',
            '-drive', f'if=none,id=usb,format=raw,snapshot=on,file={usb}',
            '-device', 'qemu-xhci', '-device', 'usb-storage,drive=usb', '-net', 'none', *extra)


class VM:
    def __init__(self, *drive, mem=128, extra=(), exe='qemu-system-i386'):
        self.dir = tempfile.mkdtemp()
        self.log = os.path.join(self.dir, 'serial.log')
        sock = os.path.join(self.dir, 'qmp')
        self.proc = subprocess.Popen(
            [exe, '-m', str(mem), '-display', 'none', '-serial', 'file:' + self.log,
             '-qmp', f'unix:{sock},server,nowait', '-rtc', 'base=2026-12-29T15:04:00', *drive, *extra])
        for _ in range(100):
            try:
                self.sock = socket.socket(socket.AF_UNIX)
                self.sock.connect(sock)
                break
            except OSError:
                time.sleep(0.05)
        self.io = self.sock.makefile('rw')
        self.io.readline()
        self.cmd('qmp_capabilities')

    def cmd(self, name, **args):
        self.io.write(json.dumps({'execute': name, 'arguments': args}) + '\n')
        self.io.flush()
        while True:
            r = json.loads(self.io.readline())
            if 'error' in r:
                raise RuntimeError(r['error'])
            if 'return' in r:
                return r['return']

    def serial(self):
        return open(self.log, errors='replace').read() if os.path.exists(self.log) else ''

    def wait(self, text, seconds=30):
        end = time.time() + seconds
        while time.time() < end:
            if text in self.serial():
                return True
            time.sleep(0.05)
        return False

    def shot(self, path=None, settle=0.3):
        time.sleep(settle)                           # 창이 움직이는 애니메이션이 끝나기를 기다림
        ppm = os.path.join(self.dir, 's.ppm')
        self.cmd('screendump', filename=ppm)
        im = Image.open(ppm).convert('RGB')
        im.load()
        self.size = im.size
        if path:
            im.save(path)
        return im

    def _send(self, *events):
        self.cmd('input-send-event', events=list(events))

    def move(self, x, y):
        w, h = self.size
        self._send({'type': 'abs', 'data': {'axis': 'x', 'value': round(x * 32767 / (w - 1))}},
                   {'type': 'abs', 'data': {'axis': 'y', 'value': round(y * 32767 / (h - 1))}})
        time.sleep(0.03)

    def button(self, down, which='left'):
        self._send({'type': 'btn', 'data': {'down': down, 'button': which}})
        time.sleep(0.03)

    def click(self, x, y, which='left', times=1):
        self.move(x, y)
        for _ in range(times):
            self.button(True, which)
            self.button(False, which)
        time.sleep(0.1)

    def drag(self, *points):
        self.move(*points[0])
        self.button(True)
        for p in points[1:]:
            self.move(*p)
        self.button(False)
        time.sleep(0.1)

    def keys(self, *combos):
        """'a', 'shift-a', 'ret' 같은 QEMU 키 이름"""
        for c in combos:
            ks = [{'type': 'qcode', 'data': k} for k in c.split('-')]
            self.cmd('send-key', keys=ks, **{'hold-time': 20})
            time.sleep(0.05)

    def type(self, text):
        names = {' ': 'spc', '\n': 'ret', '.': 'dot', ',': 'comma', '-': 'minus', '/': 'slash', '=': 'equal'}
        shifted = {'?': 'shift-slash', '!': 'shift-1', '*': 'shift-8', '+': 'shift-equal', '%': 'shift-5'}
        for ch in text:
            if ch == '-':
                self.cmd('send-key', keys=[{'type': 'qcode', 'data': 'minus'}])
                time.sleep(0.05)
            elif ch in shifted:
                self.keys(shifted[ch])
            elif ch.isupper():
                self.keys('shift-' + ch.lower())
            else:
                self.keys(names.get(ch, ch))

    def close(self):
        self.proc.kill()
        self.proc.wait()
        try:
            self.io.close()
        except OSError:
            pass
        self.sock.close()
        shutil.rmtree(self.dir, ignore_errors=True)
