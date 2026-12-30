"""우리 배포 파일 안에 든 다른 사람의 프로그램과, 그 소스 코드를 받는 주소를 적습니다.
legal.py <작업 폴더> <initrd에 든 패키지 목록> <출력 폴더>      출력: 작업 층의 sources.txt, <출력>/라이선스.txt, <출력>/소스코드.zip"""
import os
import re
import subprocess
import sys
from urllib.parse import quote

work, boot, out = sys.argv[1:]
here = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))


def packages(path):
    found = {}
    with open(path, encoding='utf-8') as f:
        for block in f.read().split('\n\n'):
            x = dict(re.findall(r'^(Package|Version|Status|Source): (.*)', block, re.M))
            if 'installed' in x.get('Status', '').split():
                source = re.fullmatch(r'(\S+)(?: \((.*)\))?', x.get('Source', x['Package']))
                found[x['Package']] = (x['Version'], source[1], source[2] or x['Version'])
    return found


base, now = packages(f'{work}/base/var/lib/dpkg/status'), packages(f'{work}/root/var/lib/dpkg/status')
layer = {p for p in now if base.get(p, (None,))[0] != now[p][0]}
with open(boot) as f:
    start = set(f.read().split())
missing = start - set(now)
assert layer and start and not missing, missing
lines = ['SonogonOS 설치 파일에 들어 있는 다른 사람의 프로그램과 소스 코드',
         '우분투가 만든 그대로이며, 정확히 같은 버전의 소스 코드를 아래 주소에서 받을 수 있습니다.',
         '한꺼번에 받으려면: 소스코드.zip 안의 build/sources.sh', '']
for title, group in (('[시스템에 더한 프로그램]', layer), ('[시동 파일(initrd)에 든 프로그램]', start)):
    lines.append(title)
    sources = {}
    for p in group:
        sources.setdefault(now[p][1:], []).append(p)
    for (name, version), names in sorted(sources.items()):
        lines += [f'{name} {version}', f'    프로그램: {", ".join(sorted(names))}', f'    https://launchpad.net/ubuntu/+source/{quote(name)}/{quote(version, safe=":~+")}']
    lines.append('')
text = '\n'.join(lines)
legal = f'{work}/root/usr/share/sonogon/legal/'
with open(legal + 'sources.txt', 'w', encoding='utf-8') as f:
    f.write(text)
with open(legal + 'notice.txt', encoding='utf-8') as f:
    notice = f.read()
with open(f'{here}/LICENSE', encoding='utf-8') as f:
    gpl = f.read()
with open(f'{out}/라이선스.txt', 'w', encoding='utf-8-sig', newline='\r\n') as f:
    f.write('\n\n'.join((notice, text, gpl)))
archive = f'{out}/소스코드.zip'
if os.path.exists(archive):
    os.remove(archive)
files = subprocess.run(['git', '-C', here, 'ls-files', '-co', '--exclude-standard', '.'], capture_output=True, text=True, check=True, env={**os.environ, 'GIT_CONFIG_COUNT': '1', 'GIT_CONFIG_KEY_0': 'core.quotePath', 'GIT_CONFIG_VALUE_0': 'false'}).stdout
subprocess.run(['zip', '-q', '-X', archive, '-@'], input=files, text=True, check=True, cwd=here)
print(f'라이선스 안내: 더한 프로그램 {len(layer)}개, 시동 파일의 프로그램 {len(start)}개')
