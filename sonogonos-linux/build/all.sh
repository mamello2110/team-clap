#!/bin/bash
# 꾸미기부터 EXE까지 한 번에:  sudo build/all.sh <작업 폴더> <출력 폴더>
# 처음에는 먼저 setup.sh를 한 번 실행해 두어야 합니다 (README 참고).
set -eu -o pipefail
L=$(realpath "$(dirname "$0")/.."); W=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2")
"$L/build/chroot.sh" "$W" true                       # 작업 층을 겹쳐 놓음
mkdir -p "$W/root/tmp/boot"
cp -r --no-preserve=ownership "$L/layer/." "$W/root/"
"$L/kcm/build.sh" "$W" "$O/kcm.so"; install -m 644 "$O/kcm.so" "$W/root/usr/lib/sonogon/kcm.so"
cp "$L"/build/{dress,initrd}.sh "$W/root/tmp/"; cp "$L/build/sddm-fix.py" "$W/root/tmp/"; cp "$L/boot/init" "$W/root/tmp/boot/"; cp "$L/layer/etc/xdg/kcm-about-distrorc" "$W/root/tmp/"
gcc -static -Os -Wall -Wextra -s -o "$W/root/tmp/boot/sonogon-map" "$L/boot/map.c"
"$L/build/chroot.sh" "$W" bash /tmp/dress.sh
"$L/build/chroot.sh" "$W" bash /tmp/initrd.sh /tmp/boot /tmp/initrd.img
python3 "$L/build/legal.py" "$W" "$W/root/tmp/initrd.packages" "$O"
"$L/build/layer.sh" "$W" "$O/sonogon.squashfs"
cp "$W/root/tmp/initrd.img" "$O/"
"$L/windows/build.sh" "$O/sonogon.squashfs" "$O/initrd.img" "$O/SonogonOS.exe"
mkdir -p "$O/vbox"; python3 "$L/build/esp.py" "$O/initrd.img" "$O/vbox"
"$L/windows/build.sh" "$O/sonogon.squashfs" "$O/vbox/esp.img" "$O/SonogonOS-VirtualBox.exe"
