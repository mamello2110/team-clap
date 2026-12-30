#!/bin/bash
# SonogonOS.exe 만들기: build.sh <sonogon.squashfs> <initrd.img> <결과.exe> [test]
# <initrd.img> 자리에 build/esp.py가 만든 esp.img를 주면 버추얼박스용(SonogonOS-VirtualBox.exe)을 만듭니다.
# test를 붙이면 wine에서 돌려 볼 수 있는 시험용(가짜 서버와 가짜 메인보드)으로 만듭니다.
set -eu -o pipefail
cd "$(dirname "$0")"
work=$(mktemp -d); trap 'rm -r "$work"' EXIT
sed "s#LAYER_FILE#\"$(realpath "$1")\"#; s#INITRD_FILE#\"$(realpath "$2")\"#" setup.rc > "$work/setup.rc"
flags=() source=setup.c
if [ "$(basename "$2")" = esp.img ]; then
    source=vbox.c; flags=(-I "$(realpath "$(dirname "$2")")")
    sed -i "s#ESP_FILE#\"$(realpath "$2")\"#; 1i #define VBOX" "$work/setup.rc"
    sed 's/requireAdministrator/asInvoker/' setup.manifest > "$work/setup.manifest"
    sed -i "s#\"setup.manifest\"#\"$work/setup.manifest\"#; s/SonogonOS 설치/SonogonOS 버추얼박스용 설치/; s/SonogonOS.exe/SonogonOS-VirtualBox.exe/" "$work/setup.rc"
fi
if [ "${4:-}" = test ]; then
    flags+=(-DTEST)
    sed 's/requireAdministrator/asInvoker/' setup.manifest > "$work/setup.manifest"
    sed -i "s#\"setup.manifest\"#\"$work/setup.manifest\"#" "$work/setup.rc"
fi
x86_64-w64-mingw32-windres -c 65001 -I . "$work/setup.rc" "$work/res.o"
x86_64-w64-mingw32-gcc "${flags[@]}" -municode -mwindows -O2 -s -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 \
    -I . "$source" "$work/res.o" -o "$3" -static -lcomctl32 -lwinhttp -lbcrypt -lole32 -luuid -lshell32 -ladvapi32
ls -l "$3"
