#!/bin/bash
# 우리가 바꾼 부분(작업 폴더의 upper)만 sonogon.squashfs로 묶습니다.   layer.sh <작업 폴더> <출력 파일>
set -eu
W=$1 OUT=$2; rm -f "$OUT"
mksquashfs "$W/upper" "$OUT" -comp xz -b 1M -no-progress -quiet -wildcards -e \
    'tmp/*' 'run/*' 'proc' 'sys' 'dev' 'root/.*' 'var/tmp/*' 'var/log/*' 'var/crash/*' 'var/cache/apt/*' 'var/cache/debconf/*-old' \
    'var/lib/apt/lists/*' 'var/lib/dpkg/*-old' 'var/cache/fontconfig/*' 'etc/*-' 'etc/resolv.conf' 'var/lib/systemd/random-seed'
ls -l "$OUT"
