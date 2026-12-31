# SonogonOS (리눅스판)

윈도우 PC에 **USB 없이** 설치하는 우리 운영체제입니다. Kubuntu 26.04 LTS 위에 우리 부팅 화면, 바탕화면, 시작 버튼, 창 모양을 입히고 Google Chrome과 한글 입력을 넣었습니다.
밑바닥부터 직접 만든 버전은 [`../sonogonos`](../sonogonos)에 있습니다.

## 쓰는 법

1. 윈도우에서 `SonogonOS.exe`를 실행하고 **설치하기**를 누릅니다. (약 4.5 GB를 받습니다)
2. **지금 다시 시작해서 SonogonOS 켜기**를 누릅니다.
3. 윈도우로 돌아가려면 바탕화면의 **윈도우로 돌아가기**를 누릅니다. 전원을 켜면 Windows와 SonogonOS 가운데 고르는 화면이 나오고, 10초 동안 고르지 않으면 지난번에 쓴 것이 켜집니다.
4. 지우려면 윈도우의 설정 > 앱에서 SonogonOS를 제거하거나, `SonogonOS.exe`를 다시 실행합니다.

모양을 바꾸려면 바탕화면이나 시작 메뉴의 **꾸미기**를 엽니다. 배경화면, 밝은/어두운 모드, 작업 표시줄(위치·크기·모양·투명도·숨기기), 위젯을 바꾸고 한 번에 처음 모양으로 되돌릴 수 있습니다. (`layer/usr/lib/sonogon/customize`)

필요한 것: 윈도우 10/11 64비트(인텔·AMD), UEFI, 메모리 4 GB, C 드라이브 빈 공간 약 14 GB, 인터넷.
윈도우 드라이브가 BitLocker(장치 암호화)로 암호화되어 있으면 설치하지 않고 안내만 합니다.

## 어떻게 USB 없이 켜지나

파티션을 나누거나 포맷하지 않습니다. 윈도우 드라이브에 폴더 하나를 만들고 그 안의 파일로 켭니다.

| 어디에 | 무엇을 |
|---|---|
| `C:\SonogonOS` | `base.squashfs` 우분투 공식 이미지의 시스템 부분(그대로), `sonogon.squashfs` 우리가 바꾼 것, `data.img` 사용자가 저장하는 공간, `chrome.deb` |
| EFI 구역의 `\EFI\SonogonOS` | 우분투의 서명된 부팅 파일(보안 부팅 지원), 커널, 우리가 만든 `initrd.img` (모두 약 32 MB) |
| EFI 구역의 `\boot\grub\grub.cfg` | 위 폴더의 설정을 부르는 한 줄 |
| 메인보드의 부팅 목록 | 맨 앞에 `SonogonOS` 한 줄(선택 화면). 윈도우 항목은 그 뒤에 그대로 있어서 선택 화면이 안 되면 윈도우가 켜짐. 윈도우 드라이브가 암호화되어 있으면 맨 뒤에 붙이고 선택 화면을 쓰지 않음 |

SonogonOS는 윈도우 드라이브를 **읽기 전용**으로만 엽니다. 쓰는 곳은 `data.img`가 차지한 자리뿐입니다. `boot/map.c`가 그 자리를 알아내고, 정말 그 파일의 내용이 맞는지 확인한 다음에만 씁니다. 확인이 안 되면 메모리에 저장하고(끄면 사라짐) 그 사실을 알려 줍니다.
켜는 데 실패하면 한국어 안내를 15초 보여 주고 윈도우로 돌아갑니다.

## 폴더

- `boot/` 부팅: 시동 스크립트 `init`, 저장 공간 자리 찾기 `map.c`, GRUB 설정, 선택 화면 `menu/`(지난번에 고른 것은 EFI 구역의 `choice.env`에 저장)
- `layer/` 시스템에 덮어쓰는 파일: 테마, 작업 표시줄, 부팅 화면, 한글 설정, Chrome 설치·업데이트
- `art/` 로고, 배경, 부팅 화면, 창 테두리 그림을 만드는 스크립트
- `build/` 만드는 스크립트
- `windows/` 설치 프로그램 `SonogonOS.exe` (`test/`는 wine에서 돌려 보는 시험용)

## 만들기

리눅스에서 관리자 권한으로 실행합니다. `mingw-w64`, `squashfs-tools`, `python3-fonttools`, Playwright, Pretendard 글꼴이 필요합니다.

```sh
python3 art/make.py <Pretendard의 static 폴더>    # 그림을 바꿨을 때만
# <작업>/filesystem.squashfs = Kubuntu 26.04.1 데스크톱 이미지의 casper/filesystem.squashfs
build/chroot.sh <작업> true && cp build/setup.sh <작업>/root/tmp/
build/chroot.sh <작업> bash /tmp/setup.sh         # 프로그램 넣고 빼기 (처음 한 번)
build/all.sh <작업> <출력 폴더>                   # 꾸미기, 시동 파일, 우리 층, SonogonOS.exe
```

SonogonOS E가 S의 커널을 같이 쓸 수 있으므로, 커널을 바꾸면 `../sonogonos-e`도 같이 바꿔야 합니다.
우분투 이미지가 새 버전으로 바뀌면 `windows/setup.c`의 주소, 위치, 크기, sha256을 함께 고쳐야 합니다. 값이 다르면 설치 프로그램은 설치하지 않고 멈춥니다.

## 라이선스와 이름

- 우리가 만든 부분은 GPL 3판 또는 그 이후 판입니다 (`LICENSE`). PyQt6가 GPL이라 이것을 쓰는 프로그램도 GPL이어야 합니다.
- 우분투 본체, 커널, 부팅 파일, Google Chrome은 EXE에 들어 있지 않고 사용자의 PC가 각 공식 서버에서 받습니다.
- EXE 안의 다른 사람의 프로그램(한글 입력기, Flatpak, 시동 파일의 도구)은 `build/legal.py`가 버전과 소스 코드 주소를 적어 `라이선스.txt`로 만듭니다. **배포할 때는 `라이선스.txt`와 `소스코드.zip`을 EXE와 함께 주세요.** 널리 배포할 때는 `build/sources.sh`로 받은 소스도 같은 곳에 올려 두는 것이 안전합니다.
- `build/dress.sh`가 우분투와 쿠분투의 이름, 로고, 배경화면, 테마를 뺍니다. 바탕이 무엇인지는 'SonogonOS 정보'에 사실로만 적습니다.
- SonogonOS는 Canonical, KDE, Google, Microsoft, Oracle, Flathub와 관계가 없습니다.

## 소노곤 마켓

`usr/lib/sonogon/market`(PyQt6 + QML). Flathub 앱은 사용자 폴더에 Flatpak으로, 우분투 저장소의 앱은 `market-apt`(pkexec)로 설치합니다. `market-apt`는 저장소에 등록된 화면 있는 앱만 설치하고 마켓이 설치한 것만 지웁니다. 추천 목록은 `usr/share/sonogon/market/picks.json`.

## 버추얼박스용: SonogonOS-VirtualBox.exe

윈도우에서 실행하면 시스템 파일을 받고 버추얼박스 가상 머신을 만들어 켭니다. 관리자 권한이 필요 없고 부팅 설정을 건드리지 않습니다. 버추얼박스가 없으면 설치를 권합니다.

- `windows/vbox.c`: 설치, 업데이트, 제거. 받은 파일들을 `system.vmdk`로 이어 붙여 디스크 하나로 보이게 하고, 저장은 `data.vdi`에 합니다. 가상 머신은 고유 번호로만 다뤄서 이름이 같은 다른 가상 머신을 건드리지 않습니다.
- `build/esp.py`, `boot/grub-vm.cfg`: 부팅 구역. `boot/init`은 `sonogon=vm`일 때 디스크 구역에서 시스템을 읽습니다.
- 확인한 것: 설치와 제거(wine + 리눅스용 VBoxManage 7.0), 만들어진 디스크의 부팅과 크롬 설치(QEMU). 윈도우 11과 버추얼박스 7.2에서 설치하고 3D 가속으로 켜는 것.

## 소노곤 AI와 잠금 화면

- `usr/lib/sonogon/ai`: 정해진 컴퓨터 기능(소리, 모드, 위젯, 타이머 등)은 안에서 바로 실행하고, 나머지 질문은 고른 온라인 AI의 창으로 넘깁니다. 알아듣기 시험은 `tests/ai.py`.
- 잠금 화면은 `lockscreen/LockScreenUi.qml`. 암호를 정하지 않았으면 아무 키나 누를 때 열립니다. `etc/pam.d/kde`에서 KWallet을 빼야 이것이 됩니다.
- 암호와 자동 잠금은 시스템 설정의 "잠금과 암호"(`lib/sonogon/lock-settings`)에서 정합니다. 암호는 `set-password`가 지금 암호를 확인한 뒤 바꿉니다. 잠금 화면에서 한글을 넣을 수 없어 영문, 숫자, 기호만 받습니다.
- 첫 설정(`lib/sonogon/setup`)은 저장 공간이 비어 있을 때만 나옵니다. `boot/init`이 `~/.config/sonogon-setup` 표시를 남기고, 마치면 지웁니다.
- 컴퓨터 초기화(`lib/sonogon/reset`, `reset-system`)는 저장 공간에 `reset-request`를 남기고 다시 시작합니다. 지우는 일은 `boot/init`이 합니다. 덮어써서 지우는 것은 아닙니다.
- 설정 앱(`lib/sonogon/settings`)은 자주 쓰는 것을 kscreen-doctor, nmcli, bluetoothctl, pactl로 바꿉니다. 더 자세한 것은 KDE의 설정 화면(KCM)을 `kcm/kcm.cpp`로 만든 `kcm.so`로 불러 같은 창 안에 보여 줍니다. 목록은 `MORE`. `/usr/local/bin/systemsettings`가 KDE 시스템 설정 대신 우리 앱을 엽니다. `kcm/build.sh`는 `<작업 폴더>-dev`에서 따로 만들어 개발용 꾸러미가 제품에 섞이지 않게 합니다.
- 소프트웨어 업데이트(`lib/sonogon/update`, `update-system`)는 `update-site`의 `update.json`을 보고, 안의 서명이 `lib/sonogon/update-keys`의 공개 열쇠와 맞을 때만 새 층을 저장 공간의 `update/`에 받습니다. `boot/init`이 더 새것을 골라 켜고, 세 번 실패하면 이전 것으로 돌아갑니다. 새 버전은 `lib/sonogon/release`의 숫자를 올리고 `build/all.sh`, `SONOGON_KEY=<비밀 열쇠> build/release.sh` 차례로 만듭니다. 비밀 열쇠는 저장소에 넣지 않습니다. main을 잃거나 새어 나가면 spare로 서명한 업데이트에서 `update-keys/main.pem`을 새 것으로 바꿉니다.
- 와인은 받는 양이 209MB라 층에 넣지 않고(사이트의 파일은 100MB까지), `sonogon-wine.timer`가 켜진 지 3분 뒤 우분투 저장소에서 한 번 설치합니다. `.exe .msi .lnk`는 `lib/sonogon/exe`가 엽니다.
