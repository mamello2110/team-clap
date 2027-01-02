"""S의 설치 프로그램(sonogonos-linux/windows/setup.c)에서 이름, 폴더, 받을 파일만 바꿔 E의 것을 만듭니다.   edition.py <복사해 둔 폴더>
고칠 곳을 못 찾으면 멈춥니다: S의 설치 프로그램이 바뀌었으면 여기도 봐야 합니다."""
import os
import re
import sys

root = sys.argv[1]
VERSION = open(root + '/version').read().split()[1]


def swap(t, a, b, n=None):
    assert t.count(a) == n if n else a in t, (a, t.count(a))
    return t.replace(a, b)


p = root + '/windows/setup.c'
t = open(p, encoding='utf-8').read()
for a, b, n in (
    ('/kubuntu/releases/26.04/release/kubuntu-26.04.1-desktop-amd64.iso', '/xubuntu/releases/26.04/release/xubuntu-26.04.1-desktop-amd64.iso', 1),
    ('4700ULL * 2048, 4381224960ULL, "a03245935d78ef2fe755d504e6a4000d14100193dd4724150d8bdf340d0d05f7"', '55319ULL * 2048, 1730998272ULL, "45bd506206d7fac652648d034d8cb686cffa3c18d07fcb2e39223719cfa99c02"', 1),
    ('2198914ULL', '2016877ULL', 1), ('2199387ULL', '2017350ULL', 1), ('2200558ULL', '2018521ULL', 1), ('2190406ULL', '2008331ULL', 1),
    # 폴더, 부팅 항목, 윈도우의 프로그램 목록
    ('L"%lsSonogonOS%ls%ls"', 'L"%lsSonogonOS-E%ls%ls"', 1), ('L"%lsEFI\\\\SonogonOS%ls%ls"', 'L"%lsEFI\\\\SonogonOS-E%ls%ls"', 1), ('L"\\\\EFI\\\\SonogonOS\\\\shimx64.efi"', 'L"\\\\EFI\\\\SonogonOS-E\\\\shimx64.efi"', 1),
    ('WCHAR name[10];', 'WCHAR name[12];', 1), ('L"SonogonOS",\n            { 4, 1,', 'L"SonogonOS E",\n            { 4, 1,', 1), ('"/SonogonOS")', '"/SonogonOS-E")', 1), ('Uninstall\\\\SonogonOS"', 'Uninstall\\\\SonogonOS-E"', 2),
    ('(BYTE *)L"SonogonOS", 20', '(BYTE *)L"SonogonOS E", 24', 1), ('L"SonogonOS.exe"', 'L"SonogonOS-E.exe"', 3), ('L"SonogonOS-remove-%lu.exe"', 'L"SonogonOS-E-remove-%lu.exe"', 1), ('Global\\\\SonogonOS-setup', 'Global\\\\SonogonOS-E-setup', 2),
    ('%lsSonogonOS 폴더', '%lsSonogonOS-E 폴더', 2),
    # 고르는 화면: 시작 설정은 S의 것보다 먼저 읽히는 자리에
    ('boot\\\\grub\\\\grub.cfg', 'boot\\\\grub\\\\x86_64-efi\\\\grub.cfg', None), ('L"EFI\\\\SonogonOS", L"boot", L"boot\\\\grub" };\n    for (int i = 0; i < 4; i++)', 'L"EFI\\\\SonogonOS-E", L"boot", L"boot\\\\grub", L"boot\\\\grub\\\\x86_64-efi" };\n    for (int i = 0; i < 5; i++)', 1),
    ('    swprintf(path, MAX_PATH, L"%lsboot\\\\grub", esp.root);             // 비어', '    swprintf(path, MAX_PATH, L"%lsboot\\\\grub\\\\x86_64-efi", esp.root);\n    RemoveDirectoryW(path);\n    swprintf(path, MAX_PATH, L"%lsboot\\\\grub", esp.root);             // 비어', 1),
    ('"# SonogonOS";', '"# SonogonOS E";', 1), ('L"2.9.10"', f'L"{VERSION}"', 2),
    # 말
    ('SonogonOS.exe가', 'SonogonOS-E.exe가', 1),
    ('약 4.5 GB를 받습니다. 인터넷에 따라 10분에서 1시간쯤', '약 1.9 GB를 받습니다. 인터넷에 따라 5분에서 30분쯤', 1), ('Windows와 SonogonOS 가운데', 'Windows와 SonogonOS E 가운데', 2),
    ('memory.ullTotalPhys < 3400 * MB', 'memory.ullTotalPhys < 1800 * MB', 1), ('메모리(RAM)가 4GB 이상', '메모리(RAM)가 2GB 이상', 1),
):
    t = swap(t, a, b, n)
# 부팅 구역이 좁으면 S의 커널과 initrd를 같이 씀 (커널이 정말 같은 것일 때만)
t = swap(t, 'static bool install(void)\n', '''static ULONGLONG boot_need(bool sharing)              // 부팅 구역에 필요한 크기
{
    DWORD n = 0;
    resource(sharing ? L"SHARE" : L"INITRD", &n);
    ULONGLONG need = n + (sharing ? 1 : 2) * MB;
    for (unsigned i = 0; i < BOOTS; i++) if (!sharing || wcscmp(boots[i].name, L"vmlinuz")) need += boots[i].size;
    return need;
}

static ULONGLONG boot_room(void)                     // 비어 있는 자리 + 다시 넣을 우리 파일의 자리
{
    WCHAR path[MAX_PATH];
    ULONGLONG room = esp.left;
    for (unsigned i = 0; i < BOOTS; i++) { in_esp(path, boots[i].name); room += size_of(path); }
    in_esp(path, L"initrd.img");
    return room + size_of(path);
}

static bool can_share(void)                          // S의 폴더 이름을 둘로 나눠 적은 것은 아래에서 E로 바뀌지 않게
{
    WCHAR path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%lsEFI\\\\%ls\\\\initrd.img", esp.root, L"Sonogon" L"OS");
    if (size_of(path) < 5 * MB) return false;
    swprintf(path, MAX_PATH, L"%lsEFI\\\\%ls\\\\vmlinuz", esp.root, L"Sonogon" L"OS");
    for (unsigned i = 0; i < BOOTS; i++) if (!wcscmp(boots[i].name, L"vmlinuz")) return intact(path, &boots[i]);
    return false;
}

static bool install(void)
''', 1)
t = swap(t, '''        in_esp(path, boots[i].name);
        if (intact(path, &boots[i])) continue;
''', '''        in_esp(path, boots[i].name);
        if (sharing && !wcscmp(boots[i].name, L"vmlinuz")) { DeleteFileW(path); continue; }
        if (intact(path, &boots[i])) continue;
''', 1)
t = swap(t, '''    for (unsigned i = 0; i < BOOTS; i++) {
        in_folder(temp, boots[i].name);
''', '''    bool sharing = boot_room() < boot_need(false) && can_share();
    in_esp(path, sharing ? L"initrd.img" : L"share.img");       // 쓰지 않을 쪽을 먼저 지워 자리를 만듦
    DeleteFileW(path);
    for (unsigned i = 0; i < BOOTS; i++) {
        in_folder(temp, boots[i].name);
''', 1)
t = swap(t, '''    in_esp(path, L"initrd.img");
    data = resource(L"INITRD", &size);
''', '''    in_esp(path, sharing ? L"share.img" : L"initrd.img");
    data = resource(sharing ? L"SHARE" : L"INITRD", &size);
''', 1)
t = swap(t, 'L"initrd.img", L"initrd.img.new", ', 'L"initrd.img", L"initrd.img.new", L"share.img", L"share.img.new", ', 1)
t, n = re.subn(r'    DWORD initrd;\n    resource\(L"INITRD", &initrd\);\n.*?    if \(esp\.left \+ put < boot\) \{\n.*?\n', lambda _: '''    ULONGLONG room = boot_room();
    if (room < boot_need(false) && !(can_share() && room >= boot_need(true))) {
        swprintf(text, 1400, L"윈도우의 부팅 구역(EFI)에 빈자리가 모자랍니다. %llu MB가 필요한데 %llu MB만 남아 있습니다.", boot_need(can_share()) / MB, room / MB);
''', t, flags=re.S)
assert n == 1
menu = sorted(os.listdir(root + '/boot/menu'))              # 고르는 화면의 파일
t, n = re.subn(r'MENU\[\] = \{.*?\};', lambda _: 'MENU[] = { ' + ', '.join(f'L"{m}"' for m in menu) + ' };', t, flags=re.S)
assert n == 1
# 남은 것은 화면에 나오는 말: "SonogonOS를" → "SonogonOS E를"
lines = []
for line in t.split('\n'):
    if 'L"' in line:
        line = re.sub(r'SonogonOS(?=[가-힣 ")\\])(?! E)', 'SonogonOS E', line)
    lines.append(line)
t = '\n'.join(lines)
left = [x for x in re.findall(r'SonogonOS(?! E|-E).{0,30}', '\n'.join(x for x in lines if 'L"' in x and not x.lstrip().startswith('//')))]
assert not left, left
open(p, 'w', encoding='utf-8').write(t)
p = root + '/windows/setup.rc'
t = open(p, encoding='utf-8').read()
t = re.sub(r'MENU_\w+ RCDATA .*\n', '', t)
t = swap(t, 'START RCDATA "../boot/grub-start.cfg"\n', 'START RCDATA "../boot/grub-start.cfg"\n' + ''.join(f'MENU_{m.split(".")[0].upper()} RCDATA "../boot/menu/{m}"\n' for m in menu), 1)
t = swap(t, 'START RCDATA', 'SHARE RCDATA "../boot/share.img"\nSTART RCDATA', 1)
t = swap(swap(t, '"SonogonOS 설치"', '"SonogonOS E 설치"', 1), '"SonogonOS.exe"', '"SonogonOS-E.exe"', 1)
t = swap(t, '"ProductName", "SonogonOS"', '"ProductName", "SonogonOS E"', 1)
t = t.replace('2.9.10', VERSION).replace('2,9,10,0', (VERSION.replace('.', ',') + ',0,0,0')[:7])
open(p, 'w', encoding='utf-8').write(t)
