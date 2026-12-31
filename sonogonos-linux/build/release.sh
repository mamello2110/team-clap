#!/bin/bash
# 업데이트를 사이트에 올릴 모양으로 만듭니다.   release.sh <all.sh의 출력 폴더> <사이트의 update 폴더> "바뀐 점 1" "바뀐 점 2" …
# 서명할 비밀 열쇠가 필요합니다: SONOGON_KEY=<열쇠 파일> release.sh …   열쇠는 절대로 저장소나 사이트에 넣지 말 것!
# 만든 것을 올리면(push) 모든 SonogonOS가 새 버전으로 알게 됩니다. 먼저 가상 PC에서 켜 볼 것!
set -eu
O=$1 D=$2; shift 2
K=${SONOGON_KEY:?서명할 열쇠 파일을 SONOGON_KEY로 알려 주세요}
KEYS=$(dirname "$0")/../layer/usr/lib/sonogon/update-keys
MINE=$(openssl pkey -in "$K" -pubout)
for k in "$KEYS"/*.pem; do [ "$(cat "$k")" = "$MINE" ] && OK=1; done
[ "${OK:-}" ] || { echo "이 열쇠는 update-keys에 없습니다" >&2; exit 1; }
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
# 2.9.4부터는 서명된 update.json만 봄. latest.json은 2.9.3까지의 버전이 새 버전으로 넘어올 수 있게 남겨 둠
python3 -I - "$D" "$K" "$KEYS" <<'P'
import base64, json, os, subprocess, sys, tempfile
d, key, keys = sys.argv[1:]
sys.dont_write_bytecode = True
sys.path.append(os.path.dirname(os.path.abspath(keys)))
import signed_info
text = open(d + '/latest.json', encoding='utf-8').read()
with tempfile.TemporaryDirectory() as t:
    open(t + '/data', 'wb').write(signed_info.MARK + text.encode())
    subprocess.run(['openssl', 'pkeyutl', '-sign', '-inkey', key, '-rawin', '-in', t + '/data', '-out', t + '/sig'], check=True)
    signature = open(t + '/sig', 'rb').read()
out = json.dumps({'info': text, 'signature': base64.b64encode(signature).decode()}, ensure_ascii=False, indent=1)
assert signed_info.read(out, keys) == json.loads(text)
open(d + '/update.json', 'w', encoding='utf-8').write(out)
print('서명함')
P
