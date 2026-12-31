#!/bin/bash
# 꾸미기부터 EXE까지 한 번에:  sudo build/all.sh <작업 폴더> <출력 폴더> [층까지만: layer]
# 처음에는 작업 폴더에 Xubuntu의 minimal.squashfs를 filesystem.squashfs로 두고 setup.sh를 한 번 실행해 두어야 함 (README 참고)
set -eu -o pipefail
E=$(realpath "$(dirname "$0")/.."); L=$(realpath "$E/../sonogonos-linux"); W=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2")
"$L/build/chroot.sh" "$W" true
R=$W/root; mkdir -p "$R/tmp/boot"
"$E/build/shared.sh" "$R"
cp -r --no-preserve=ownership "$E/layer/." "$R/"
cp --no-preserve=ownership "$E"/boot/plymouth/*.png "$R/usr/share/plymouth/themes/sonogon/"
cp "$E"/build/{dress,theme,names}.sh "$E/build/icons.py" "$E/art/panel.css" "$L/build/initrd.sh" "$R/tmp/"
# 시동 파일은 S와 같은 것. 첫 설정 표시만 다름 (잠금 화면이 KDE의 것이 아님)
python3 - "$L/boot/init" "$R/tmp/boot/init" <<'P'
import sys
t = open(sys.argv[1]).read()
for a, b in (("    printf '[Daemon]\\nLockOnStart=false\\n' > $c/kscreenlockerrc\n", ''), (' $c/kscreenlockerrc\nfi', '\nfi'), ('folder=${folder:-/SonogonOS}', 'folder=${folder:-/SonogonOS-E}')):
    assert t.count(a) == 1, a
    t = t.replace(a, b)
open(sys.argv[2], 'w').write(t)
P
gcc -static -Os -Wall -Wextra -s -o "$R/tmp/boot/sonogon-map" "$L/boot/map.c"
"$L/build/chroot.sh" "$W" bash /tmp/dress.sh
"$L/build/chroot.sh" "$W" bash /tmp/initrd.sh /tmp/boot /tmp/initrd.img
X=$(mktemp -d); mkdir -p "$X"/{etc,usr/bin,usr/share/plymouth/themes}      # share.img: S의 initrd.img 위에 덮을 E만의 것 (boot/grub.cfg)
cp "$R/usr/lib/os-release" "$X/etc/"; cp -r "$R/usr/share/plymouth/themes/sonogon" "$X/usr/share/plymouth/themes/"
install -m 755 "$R/tmp/boot/sonogon-map" "$X/usr/bin/"; install -m 755 "$R/tmp/boot/init" "$X/init"
(cd "$X" && find . -mindepth 1 -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --quiet -R 0:0) | xz -9 --check=crc32 > "$O/share.img"; rm -r "$X"
python3 "$L/build/legal.py" "$W" "$R/tmp/initrd.packages" "$O"
sed -i '1,/^\xef\xbb\xbf\?SonogonOS /s/^\(\xef\xbb\xbf\)\?SonogonOS 설치/\1SonogonOS E 설치/' "$O/라이선스.txt"
(cd "$E/.." && git ls-files -co --exclude-standard sonogonos-e | zip -q -X "$O/소스코드.zip" -@)
"$L/build/layer.sh" "$W" "$O/sonogon.squashfs"
cp "$R/tmp/initrd.img" "$O/"
[ "${3:-}" = layer ] && exit
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT           # 설치 프로그램: S의 것을 복사해 이름과 폴더만 바꿈
cp -r "$L"/{windows,boot} "$T/"; cp "$E/layer/usr/lib/sonogon/release" "$T/version"; rm -r "$T/boot/menu"; cp -r "$E/boot/." "$T/boot/"
cp "$O/share.img" "$T/boot/"
python3 "$E/windows/edition.py" "$T"; [ -e "$E/windows/logo.ico" ] && cp "$E/windows/logo.ico" "$T/windows/"
"$T/windows/build.sh" "$O/sonogon.squashfs" "$O/initrd.img" "$O/SonogonOS-E.exe"
