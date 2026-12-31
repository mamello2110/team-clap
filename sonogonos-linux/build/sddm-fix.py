"""로그인 프로그램 sddm(GPL-2.0-or-later)의 실행 파일에서 사용자 전환을 막는 버그 두 가지를 고칩니다:  python3 sddm-fix.py /usr/bin/sddm
원본은 src/daemon/Display.cpp. 기계어의 모양이 예상과 다르면 아무것도 바꾸지 않고 멈춥니다.

1. isTtyInUse("tty" STRINGIFY(SDDM_INITIAL_VT)): 매크로가 펼쳐지지 않아 "tty1" 대신 "ttySDDM_INITIAL_VT"를 찾음. 언제나 첫 화면이 비어 있다고
   여겨, 쓰던 화면에 로그인 화면을 겹쳐 켜다가 둘 다 망가뜨림 → 글자를 "tty1"로.
2. session.service() == "sddm": 자동 로그인으로 켠 세션("sddm-autologin")을 못 찾아, 돌아가는 대신 같은 사람의 바탕화면을 하나 더 켜다가 멈춤
   → 앞의 네 글자만 비교 (길이가 4와 "같으면"을 "4 이상이면"으로. 비교하는 길이는 원래 4로 정해져 있음)."""
import os
import re
import struct
import sys


def points(d, at, start, end):
    """start와 end 사이에 at의 주소를 읽는 명령(lea reg, [rip+n])이 있는지. 이 파일의 글자와 코드는 파일의 자리와 메모리의 자리가 같음"""
    return any(d[i] == 0x48 and d[i + 1] == 0x8d and d[i + 2] & 0xc7 == 5 and i + 7 + struct.unpack_from('<i', d, i + 3)[0] == at for i in range(start, end))


def main(path):
    d = bytearray(open(path, 'rb').read())
    bad = 'ttySDDM_INITIAL_VT'.encode('utf-16-le')
    if bad in d:
        at = d.index(bad)
        assert d.count(bad) == 1, '1: 글자'
        # mov QWORD PTR [rbp-N], 18 바로 뒤에서 그 글자를 읽는 곳
        size = [m.start() for m in re.finditer(rb'\x48\xc7\x45.\x12\0\0\0', d, re.S) if points(d, at, m.end(), m.end() + 24)]
        assert len(size) == 1, f'1: 코드 {size}'
        d[size[0] + 4] = 4
        d[at:at + len(bad)] = 'tty1'.encode('utf-16-le').ljust(len(bad), b'\0')

        name = d.index(b'\0sddm\0') + 1
        # cmp QWORD PTR [rbp-N], 4 / je X, 그리고 X에서 "sddm"과 "online"을 차례로 비교하는 곳
        found = []
        for m in re.finditer(rb'\x48\x83\xbd....\x04\x0f\x84(....)', d, re.S):
            to = m.end() + struct.unpack('<i', m[1])[0]
            if 0 < to < len(d) - 200 and points(d, name, to, to + 24) and points(d, d.index(b'\0online\0') + 1, to, to + 160):
                found.append(m.end() - 5)
        assert len(found) == 1, f'2: 코드 {found}'
        assert d[found[0]] == 0x84
        d[found[0]] = 0x83                               # je → jae
        with open(path + '.new', 'wb') as f:
            f.write(d)
        os.chmod(path + '.new', 0o755)
        os.replace(path + '.new', path)


main(sys.argv[1])
