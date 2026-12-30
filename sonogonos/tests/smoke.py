#!/usr/bin/env python3
"""SonogonOS를 QEMU로 부팅하고 실제로 눌러 보며 점검합니다.

    python3 tests/smoke.py build        (또는 make test)

화면 글자를 읽을 수는 없으므로, 터미널의 write/파일 앱 등으로 생긴 결과를
시리얼 로그와 화면 픽셀로 확인합니다. 캡처는 build/shots에 남습니다.
"""
import sys, time
from pathlib import Path
from vm import VM

build = Path(sys.argv[1] if len(sys.argv) > 1 else 'build')
shots = build / 'shots'
shots.mkdir(exist_ok=True)
FLOPPY = ('-drive', f'file={build}/sonogonos.img,format=raw,if=floppy,snapshot=on', '-boot', 'a')
ORANGE, BLUE, BACK = (0xFF, 0x5B, 0x2E), (0x2E, 0x7B, 0xFF), (0x11, 0x11, 0x11)
failed = []


def check(name, ok):
    print(('  통과  ' if ok else '  실패  ') + name)
    if not ok:
        failed.append(name)


def boot(*drive, **kw):
    vm = VM(*drive, **kw)
    vm.ready = vm.wait('ready', 60)
    time.sleep(0.6)
    vm.shot()
    return vm


def files(vm):
    """시리얼에 마지막으로 적힌 파일 목록 (터미널의 ls가 남김)"""
    vm.type('ls\n')
    time.sleep(0.2)
    names = []
    for line in vm.serial().split('ls:')[-1].splitlines():
        if line.startswith('  '):
            names.append(line.strip())
    return names


def task(i):
    return (357 if i else 344) + 48 * i, 743                         # 작업표시줄 단추 (1024x768)


def same(a, b, box):
    return a.crop(box).tobytes() == b.crop(box).tobytes()


print('부팅')
for name, drive in {
    '플로피 이미지': FLOPPY,
    'CD(ISO)': ('-cdrom', str(build / 'sonogonos.iso'), '-boot', 'd'),
    '하드디스크': ('-drive', f'file={build}/sonogonos.img,format=raw,if=ide,snapshot=on', '-boot', 'c'),
    '메모리 32MB': FLOPPY,
}.items():
    vm = boot(*drive, mem=32 if '32' in name else 128)
    im = vm.shot(shots / f'boot-{len(name)}.png')
    check(name, vm.ready and im.getpixel((1015, 700)) == ORANGE and 'PANIC' not in vm.serial())
    vm.close()

vm = boot(*FLOPPY)
print('창')
im = vm.shot()
check('환영 창이 열려 있음', im.getpixel((600, 500)) == (255, 255, 255))
vm.drag((488, 149), (500, 180), (520, 200))
check('제목줄을 끌면 옮겨짐', im.getpixel((235, 300)) != BACK and vm.shot().getpixel((235, 300)) == BACK)
vm.click(620, 200, times=2)
im = vm.shot(shots / 'maximized.png')
check('제목줄 두 번 누르면 최대화', im.getpixel((5, 715)) == (255, 255, 255) and im.getpixel((1020, 715)) == (255, 255, 255))
vm.click(620, 18, times=2)
check('다시 두 번 누르면 원래대로', vm.shot().getpixel((5, 715)) == BACK)
vm.drag((620, 200), (300, 100), (0, 200))
im = vm.shot(shots / 'snapped.png')
check('왼쪽 끝에 놓으면 절반 크기', im.getpixel((250, 700)) == (255, 255, 255) and im.getpixel((600, 60)) == BACK)
vm.keys('alt-f4')
check('Alt+F4로 닫힘', vm.shot().getpixel((250, 700)) == BACK)

print('메모장')
vm.click(*task(2))
vm.keys('shift-spc')
vm.type('dkssud')                                     # 안녕
vm.keys('shift-spc')
vm.type(' ok')
one = vm.shot(shots / 'notepad.png')
vm.keys('ctrl-z')
vm.keys('ctrl-z')
vm.type(' ok')
vm.keys('ctrl-s')
time.sleep(0.2)
vm.shot(shots / 'save-as.png')
vm.keys('ctrl-a', 'end')
for _ in range(12):
    vm.keys('backspace')
vm.type('memo\n')
vm.type('zz')
vm.keys('alt-f4')
time.sleep(0.2)
im = vm.shot(shots / 'confirm.png')
check('저장 안 한 창은 닫기 전에 물음', any(im.getpixel((500, y)) == (0xFF, 0xEF, 0xEB) for y in range(60, 700)))
vm.keys('ret')
time.sleep(0.2)

print('터미널')
vm.click(*task(3))
vm.type('write a.txt hello\n')
names = files(vm)
check('메모장에서 저장한 파일이 보임', 'memo.txt' in names)
check('write로 만든 파일이 보임', 'a.txt' in names)
vm.type('rm a.txt\n')
check('rm으로 지워짐', 'a.txt' not in files(vm))
vm.type('open calc')
vm.keys('ret')
moving = [vm.shot(settle=0.03).tobytes() for _ in range(3)]
check('창이 움직이며 열림', len({*moving, vm.shot().tobytes()}) >= 3)
vm.type('12*12=')
vm.shot(shots / 'calc.png')
vm.keys('alt-f4')
vm.keys('alt-f4')

print('그림판')
vm.click(*task(5))
time.sleep(0.2)
im = vm.shot()
left = min(x for x in range(1024) if im.getpixel((x, 400)) == (255, 255, 255))
vm.drag((left + 200, 300), (left + 300, 380), (left + 420, 320))
im = vm.shot(shots / 'paint.png')
check('선이 그려짐', im.getpixel((left + 300, 380)) == ORANGE)
vm.keys('ctrl-z')
check('되돌리기', vm.shot().getpixel((left + 300, 380)) == (255, 255, 255))
vm.drag((left + 200, 300), (left + 300, 380))
vm.keys('ctrl-s', 'alt-f4')
time.sleep(0.2)
vm.click(56, 60 + 96 * 2, times=2)                    # 바탕화면: 파일 앱, memo.txt, 그림 1.pic
time.sleep(0.3)
im = vm.shot(shots / 'picture.png')
check('저장한 그림을 다시 열면 그대로', sum(im.getpixel((x, y)) == ORANGE for x in range(150, 700, 2) for y in range(200, 600, 2)) > 200)
vm.keys('alt-f4')

print('설정과 지뢰찾기')
vm.click(*task(7))
time.sleep(0.2)
im = vm.shot()
spots = [(x, y) for y in range(100, 600, 3) for x in range(100, 900, 3) if im.getpixel((x, y)) == BLUE]
vm.click(*spots[len(spots) // 2])
time.sleep(0.4)
im = vm.shot(shots / 'settings-blue.png')
check('강조 색을 바꾸면 배경도 바뀜', im.getpixel((1015, 700)) == BLUE)
blue_x = (min(x for x, _ in spots) + max(x for x, _ in spots)) // 2
blue_y = (min(y for _, y in spots) + max(y for _, y in spots)) // 2
vm.click(blue_x + 117, blue_y + 111)                  # 동작 애니메이션: 끄기
vm.shot(shots / 'settings-still.png')
vm.click(*task(4))
first = vm.shot(settle=0)
check('애니메이션을 끄면 바로 열림', first.tobytes() == vm.shot().tobytes())
vm.keys('alt-f4')
vm.click(blue_x + 33, blue_y + 111)                   # 다시 켜기
vm.keys('alt-f4')
vm.click(*task(6))
time.sleep(0.2)
a = vm.shot()
vm.click(512, 400)
check('지뢰찾기 칸이 열림', not same(a, vm.shot(shots / 'mines.png'), (380, 250, 660, 560)))
vm.keys('alt-f4')
for _ in range(20):                                   # 창을 많이 열고 닫아도 버티는지
    vm.click(*task(4))
    vm.click(*task(5))
    vm.keys('alt-f4', 'alt-f4')
check('창 40번 열고 닫기', 'PANIC' not in vm.serial() and vm.shot().getpixel((512, 100)) == BACK)

print('전원')
vm.click(*task(3))
vm.type('crash\n')
time.sleep(0.3)
vm.shot(shots / 'panic.png')
check('오류 화면', 'PANIC' in vm.serial())
vm.keys('ret')
time.sleep(4)
check('아무 키나 누르면 다시 부팅', vm.serial().count('ready') == 2)
vm.click(*task(0))
time.sleep(0.2)
vm.shot(shots / 'start.png')
try:
    vm.click(700, 684)
except OSError:                                       # 누르는 순간 꺼지면 연결이 끊김
    pass
for _ in range(40):
    if vm.proc.poll() is not None:
        break
    time.sleep(0.1)
check('시작 메뉴의 끄기', vm.proc.poll() is not None)
vm.close()

print(f'\n{len(failed)}개 실패: {", ".join(failed)}' if failed else '\n모두 통과')
sys.exit(bool(failed))
