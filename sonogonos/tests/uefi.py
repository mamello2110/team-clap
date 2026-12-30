#!/usr/bin/env python3
"""요즘 PC(UEFI)에 USB를 꽂고 켜는 상황을 점검합니다. (make test가 부름, ovmf와 qemu-system-x86 필요)

    python3 tests/uefi.py build [다른 USB 이미지]
"""
import sys, threading, time
from pathlib import Path
from vm import VM, uefi

build = Path(sys.argv[1] if len(sys.argv) > 1 else 'build')
usb = sys.argv[2] if len(sys.argv) > 2 else build / 'usb.img'
shots = build / 'shots'
shots.mkdir(exist_ok=True)
failed = []


def check(name, ok):
    print(('  통과  ' if ok else '  실패  ') + name + '\n', end='', flush=True)
    if not ok:
        failed.append(name)


def boot(*extra, machine='', secure=False, seconds=60, drive=usb):
    opt = list(uefi(drive, *extra, secure=secure))
    opt[1] += machine
    vm = VM(*opt, mem=256, exe='qemu-system-x86_64')
    vm.ready = vm.wait('ready', seconds)
    time.sleep(0.8)
    vm.shot()
    vm.task = lambda i: (vm.size[0] // 2 - (155 if i else 168) + 48 * i, vm.size[1] - 25)
    return vm


def off(vm, act):
    try:
        act()
    except OSError:                                   # 누르는 순간 꺼지면 연결이 끊김
        pass
    for _ in range(50):
        if vm.proc.poll() is not None:
            return True
        time.sleep(0.1)
    return False


def everyday():
    vm = boot()
    check('USB로 부팅', vm.ready)
    vm.click(*vm.task(3))
    vm.keys('alt_r')
    vm.type('dkssud')
    vm.keys('alt_r')
    vm.type('.txt')
    vm.keys('home')
    vm.type('write ')
    vm.keys('end')
    vm.type(' hi\n')
    vm.type('ls\n')
    time.sleep(0.4)
    vm.shot(shots / 'uefi-terminal.png')
    check('한/영 키와 한글로 파일 만들기', '안녕.txt' in vm.serial().split('ls:')[-1])
    vm.type('crash\n')
    time.sleep(0.5)
    vm.shot(shots / 'uefi-panic.png')
    check('오류 화면', 'PANIC' in vm.serial())
    vm.keys('ret')
    for _ in range(150):
        if vm.serial().count('ready') == 2:
            break
        time.sleep(0.1)
    check('아무 키나 누르면 다시 부팅', vm.serial().count('ready') == 2)
    time.sleep(1)
    vm.click(*vm.task(0))
    time.sleep(0.3)
    check('시작 메뉴의 끄기', off(vm, lambda: vm.click(vm.size[0] // 2 + 140, vm.size[1] - 84)))
    vm.close()


def ps2_mouse():
    vm = boot(machine=',vmport=off')
    a = vm.shot()
    for _ in range(10):
        vm._send({'type': 'rel', 'data': {'axis': 'x', 'value': 19}}, {'type': 'rel', 'data': {'axis': 'y', 'value': -28}})
        time.sleep(0.03)
    check('일반 마우스, 터치패드 방식', vm.shot(shots / 'uefi-mouse.png').tobytes() != a.tobytes())
    vm.close()


def no_mouse():
    vm = boot('-device', 'usb-kbd', machine=',i8042=off')
    a = vm.shot()
    vm.keys('meta_l')
    time.sleep(0.4)
    b = vm.shot()
    check('USB 키보드', a.tobytes() != b.tobytes())
    for _ in range(12):
        vm.keys('down')
    check('마우스가 없으면 방향키로 움직임', vm.shot(shots / 'uefi-keys.png').tobytes() != b.tobytes())
    vm.close()


def secure_boot():
    vm = boot(secure=True, seconds=15)
    check('보안 부팅이 켜져 있으면 거부됨 (EXE가 미리 알려 줌)', not vm.ready and 'Access Denied' in vm.serial())
    vm.close()


def cd():
    opt = list(uefi(usb))
    cut = opt.index('-net')
    opt = opt[:cut - 4 - 2] + ['-cdrom', str(build / 'sonogonos.iso')] + opt[cut:]
    vm = VM(*opt, mem=256, exe='qemu-system-x86_64')
    check('같은 ISO로 UEFI 부팅', vm.wait('ready', 60))
    vm.close()


def run(f):
    try:
        f()
    except Exception as e:
        check(f'{f.__name__}: {e!r}', False)


print('UEFI')
jobs = [threading.Thread(target=run, args=(f,)) for f in (everyday, ps2_mouse, no_mouse, secure_boot, cd)]
for j in jobs:
    j.start()
for j in jobs:
    j.join()
print(f'\n{len(failed)}개 실패: {", ".join(failed)}' if failed else '\n모두 통과')
sys.exit(bool(failed))
