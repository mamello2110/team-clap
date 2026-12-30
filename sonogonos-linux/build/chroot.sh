#!/bin/bash
# 순정 이미지(읽기 전용) 위에 작업 층을 겹쳐서 그 안에서 명령을 실행합니다.
#   sudo build/chroot.sh <작업 폴더> <명령...>     작업 폴더/filesystem.squashfs가 필요함
set -eu
W=$(realpath "$1"); shift
mkdir -p "$W"/{base,upper,work,root}
mountpoint -q "$W/base" || mount -t squashfs -o loop,ro "$W/filesystem.squashfs" "$W/base"
mountpoint -q "$W/root" || mount -t overlay overlay -o "lowerdir=$W/base,upperdir=$W/upper,workdir=$W/work" "$W/root"
mountpoint -q "$W/root/proc" || mount -t proc proc "$W/root/proc"
mountpoint -q "$W/root/sys" || mount --rbind /sys "$W/root/sys"
mountpoint -q "$W/root/dev" || mount --rbind /dev "$W/root/dev"
mountpoint -q "$W/root/run" || mount -t tmpfs tmpfs "$W/root/run"
mkdir -p "$W/root/run/systemd/resolve"; cp -L /etc/resolv.conf "$W/root/run/systemd/resolve/stub-resolv.conf"
exec chroot "$W/root" /usr/bin/env -i HOME=/root PATH=/usr/sbin:/usr/bin:/sbin:/bin TERM=dumb \
    http_proxy="${http_proxy:-}" https_proxy="${https_proxy:-}" APT_OPTS="${APT_OPTS:-}" "$@"
