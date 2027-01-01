"""업데이트 안내(update.json)가 정말 우리가 만든 것인지 확인합니다. '소프트웨어 업데이트' 창과 관리자 도구가 함께 씁니다.
update.json = {"info": "<안내 JSON 글자 그대로>", "signature": "<base64>"}. 서명은 MARK + info에 Ed25519로 함.
update-keys/의 공개 열쇠 가운데 하나로 맞으면 됨 (main: 늘 쓰는 것, spare: main을 잃거나 새어 나갔을 때 쓰는 것).
안내에는 시스템 파일의 sha256이 있으므로 파일도 함께 보호됨. 비밀 열쇠는 저장소에도 사이트에도 두지 않음"""
import base64
import binascii
import glob
import json
import os
import subprocess
import tempfile

KEYS = '/usr/lib/sonogon/update-keys'
MARK = b'SonogonOS update v1\n'                          # 같은 열쇠로 한 다른 서명을 업데이트로 속이지 못하게


class NotOurs(Exception):
    """서명이 없거나 틀림"""


def verify(data, signature, keys=KEYS):
    if len(signature) != 64:
        return False
    with tempfile.TemporaryDirectory() as d:
        for name, body in (('data', MARK + data), ('signature', signature)):
            with open(f'{d}/{name}', 'wb') as f:
                f.write(body)
        return any(subprocess.run(['/usr/bin/openssl', 'pkeyutl', '-verify', '-pubin', '-inkey', key, '-rawin', '-in', d + '/data', '-sigfile', d + '/signature'],
                                  stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30).returncode == 0
                   for key in sorted(glob.glob(os.path.join(keys, '*.pem'))))


def read(raw, keys=KEYS):
    """받은 update.json → 확인된 안내. 아니면 NotOurs"""
    try:
        box = json.loads(raw)
        text = box['info'].encode()
        signature = base64.b64decode(box['signature'], validate=True)
    except (ValueError, KeyError, TypeError, AttributeError, binascii.Error) as e:
        raise NotOurs(str(e))
    if not verify(text, signature, keys):
        raise NotOurs('서명이 맞지 않음')
    return json.loads(text)


def reboot():
    """다시 시작. 프로그램이 설치되는 중이면 systemd가 거절하므로 끝나기를 1분까지 기다리고, 그래도면 그냥 다시 시작
    (끊긴 설치는 다음에 켤 때 sonogon-dpkg-repair가 마무리)"""
    import time
    end = time.monotonic() + 60
    while time.monotonic() < end:
        if subprocess.run(['/usr/bin/systemctl', 'reboot'], stderr=subprocess.DEVNULL).returncode == 0:
            return 0
        time.sleep(2)
    return subprocess.run(['/usr/bin/systemctl', 'reboot', '--check-inhibitors=no']).returncode
