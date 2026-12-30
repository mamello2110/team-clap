#!/bin/bash
# 업데이트를 사이트에 올릴 모양으로 만듭니다.   release.sh <all.sh의 출력 폴더> <사이트의 update 폴더> "바뀐 점 1" "바뀐 점 2" …
# 만든 것을 올리면(push) 모든 SonogonOS가 새 버전으로 알게 됩니다. 먼저 가상 PC에서 켜 볼 것!
set -eu
O=$1 D=$2; shift 2
read -r N V < <(unsquashfs -cat "$O/sonogon.squashfs" usr/lib/sonogon/release)
mkdir -p "$D"; rm -f "$D"/sonogon-*.squashfs; F=sonogon-$V.squashfs; cp "$O/sonogon.squashfs" "$D/$F"
B=$(grep -oP '^echo \K[0-9]+(?= > \$S/boot)' "$(dirname "$0")/../boot/init")
python3 - "$D" "$N" "$V" "$F" "$B" "$@" <<'P'
import datetime, hashlib, json, os, sys
d, n, v, f, b, *notes = sys.argv[1:]
data = open(f'{d}/{f}', 'rb').read()
past = json.load(open(d + '/history.json')) if os.path.exists(d + '/history.json') else []
one = {'number': int(n), 'version': v, 'date': datetime.date.today().isoformat(), 'notes': notes}
json.dump([one] + [p for p in past if p['number'] != int(n)], open(d + '/history.json', 'w'), ensure_ascii=False, indent=1)
json.dump({**one, 'boot': int(b), 'file': f, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}, open(d + '/latest.json', 'w'), ensure_ascii=False, indent=1)
print(v, len(data))
P
