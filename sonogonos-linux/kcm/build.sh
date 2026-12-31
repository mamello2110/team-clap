#!/bin/bash
# 설정 앱의 연결 부품(kcm.cpp)을 만듦:  sudo kcm/build.sh <작업 폴더> <만들 파일>
# 개발용 꾸러미가 제품에 섞이지 않게, 작업 층 위에 따로 겹친 폴더(<작업 폴더>-dev)에서 만듭니다.
set -eu -o pipefail
H=$(realpath "$(dirname "$0")"); W=$(realpath "$1"); D=$W-dev; R=$D/root
[ -s "$2" ] && [ "$2" -nt "$H/kcm.cpp" ] && exit 0
mkdir -p "$D"/{upper,work,root}
mountpoint -q "$R" || mount -t overlay overlay -o "lowerdir=$W/upper:$W/base,upperdir=$D/upper,workdir=$D/work" "$R"
mountpoint -q "$R/proc" || mount -t proc proc "$R/proc"
mountpoint -q "$R/dev" || mount --rbind /dev "$R/dev"
mountpoint -q "$R/run" || mount -t tmpfs tmpfs "$R/run"
mkdir -p "$R/run/systemd/resolve"; cp -L /etc/resolv.conf "$R/run/systemd/resolve/stub-resolv.conf"
cp "$H/kcm.cpp" "$R/root/kcm.cpp"
chroot "$R" /usr/bin/env -i HOME=/root PATH=/usr/sbin:/usr/bin:/sbin:/bin DEBIAN_FRONTEND=noninteractive \
    http_proxy="${http_proxy:-}" https_proxy="${https_proxy:-}" bash -euc '
    [ -e /usr/include/KF6/KCMUtils/kcmodule.h ] || { apt-get update -q; apt-get install -y -q --no-install-recommends g++ libkf6kcmutils-dev; }
    I=/usr/include/x86_64-linux-gnu/qt6
    g++ -std=c++20 -O2 -fPIC -shared -s -Wall -Wextra -fvisibility=hidden -isystem $I -isystem $I/QtCore -isystem $I/QtGui -isystem $I/QtWidgets -isystem $I/QtQml -isystem $I/QtNetwork \
        -isystem /usr/include/KF6/KCMUtils -isystem /usr/include/KF6/KCMUtilsCore -isystem /usr/include/KF6/KCoreAddons -isystem /usr/include/KF6/KConfig -isystem /usr/include/KF6/KConfigCore \
        /root/kcm.cpp -o /root/kcm.so -lKF6KCMUtils -lKF6KCMUtilsCore -lKF6CoreAddons -lQt6Widgets -lQt6Gui -lQt6Core'
cp "$R/root/kcm.so" "$2"
