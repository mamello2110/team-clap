#!/bin/bash
# 설치 파일에 든 다른 사람의 프로그램의 소스 코드를 한꺼번에 받습니다 (리눅스 커널 포함, 약 수백 MB).
#   build/sources.sh <라이선스.txt 또는 sources.txt> <받을 폴더>
# 널리 배포할 때는 이 폴더를 설치 파일과 같은 곳에 함께 올려 두는 것이 안전합니다.
set -eu -o pipefail
list=$(realpath "$1"); mkdir -p "$2"; cd "$2"
tr -d '\r' < "$list" | grep -o 'https://launchpad.net/ubuntu/+source/[^ ]*' | sort -u | while read -r page; do
    name=$(echo "$page" | cut -d/ -f6); version=$(echo "$page" | cut -d/ -f7)
    curl -fsSL --retry 3 "$page" | grep -oE 'https?://launchpad.net/ubuntu/\+archive/primary/\+sourcefiles/[^"]+' | sort -u > .files || true
    [ -s .files ] || { echo "찾지 못함: $name $version" >&2; echo "$page" >> 찾지-못한-것.txt; continue; }
    while read -r file; do
        to="$name/$(basename "$file" | sed 's/%7E/~/g; s/%2B/+/g')"; mkdir -p "$name"
        [ -s "$to" ] || curl -fsSL --retry 3 -o "$to" "$file"
    done < .files
    echo "$name $version"
done
rm -f .files
