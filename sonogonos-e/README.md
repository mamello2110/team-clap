# SonogonOS E

가볍게 쓰는 보급형 SonogonOS입니다. Xubuntu 26.04 LTS(Xfce) 위에 우리 디자인(민트색, 얇은 위쪽 줄, 가운데 떠 있는 독, 둥근 물결 배경)을 입혔습니다. 큰 형은 [`../sonogonos-linux`](../sonogonos-linux)(SonogonOS S)입니다.

## 쓰는 법

1. 윈도우에서 `SonogonOS-E.exe`를 실행하고 **설치하기**를 누릅니다. (약 1.9 GB를 받습니다)
2. 다시 켜면 Windows, SonogonOS S(있으면), SonogonOS E 가운데 고르는 화면이 나옵니다. 방향키로 고르면 고른 것의 색으로 바뀝니다.
3. 처음 켤 때 S가 있으면 **S에서 내 파일을** 복사해 올 수 있습니다. S의 파일은 그대로 남습니다. 앱과 설정은 옮기지 않습니다. 나중에는 메뉴의 'S에서 내 파일 가져오기'.
4. 지우려면 윈도우의 설정 > 앱에서 SonogonOS E를 제거합니다. S와 윈도우는 그대로입니다.

필요한 것: 윈도우 10/11 64비트(인텔·AMD), UEFI, 메모리 2 GB, C 드라이브 빈 공간 약 11 GB, 인터넷. BitLocker로 암호화된 드라이브에는 설치하지 않습니다.

## S와 다른 점

- 바탕이 KDE가 아니라 Xfce입니다. AI 기능은 없습니다.
- `C:\SonogonOS-E`와 `\EFI\SonogonOS-E`만 씁니다. S의 파일은 건드리지 않습니다. 선택 화면은 `\boot\grub\x86_64-efi\grub.cfg`에 둡니다. 우분투의 서명된 GRUB은 이 파일을 `\boot\grub\grub.cfg`(S의 것)보다 먼저 읽으므로, E를 지우면 저절로 S의 선택 화면으로 돌아갑니다.
- 윈도우의 부팅 구역(보통 100 MB)에 자리가 모자라면 큰 파일(커널과 `initrd.img`)을 S와 같이 씁니다. E만의 것은 `share.img`(약 0.3 MB)에 있습니다. 커널이 똑같을 때만 되므로 **S의 커널을 바꾸면 E도 같이 바꿔야 합니다.** 이때 S를 지우면 E가 켜지지 않는데, `SonogonOS-E.exe`의 '고치기'를 누르면 자기 파일을 넣습니다.
- S와 같은 도구(업데이트, 마켓, 암호, 초기화, 첫 설정)는 따로 두지 않고 `build/shared.sh`가 S에서 가져와 글과 색만 바꿉니다. 부팅 스크립트와 설치 프로그램도 S의 것을 고쳐 씁니다(`build/all.sh`, `windows/edition.py`). S가 바뀌어 고칠 곳을 못 찾으면 만들기가 멈춥니다.

## 잠금 화면과 창 움직임

- 잠금 화면은 S와 같은 모양(시계, 달력, 시스템, 음악)입니다. 켤 때, 10분 동안 안 쓸 때(영상을 볼 때는 빼고), 절전에 들어갈 때 나옵니다. 암호가 없으면 아무 키나 누르면 열립니다. 시간은 설정 > 잠금과 암호.
- 잠그는 일과 암호 확인은 `xsecurelock`과 PAM이 하고, 우리 것(`layer/usr/lib/sonogon/lock-face`)은 그림만 그립니다. 그림이 죽어도 잠금은 풀리지 않고 기본 암호 칸이 나옵니다.
- 창 움직임은 `picom`이 합니다. 설정 > 창 움직임 켜기 / 끄기. 1.1에서 실제 노트북의 화면이 멈춘 적이 있어서, `motion`이 화면이 정말 그려지는지 계속 확인하고 멈추면 스스로 끕니다. `xrender`를 씁니다: `glx`는 그래픽 가속이 없는 컴퓨터에서 화면이 굳었습니다.

## 폴더

- `art/` `make.py` 로고·아이콘·창 테두리·배경, `boot.py` 선택 화면과 부팅 화면, `panel.css` 창 안의 모양
- `boot/` 선택 화면(GRUB)과 부팅 화면 그림
- `layer/` 시스템에 덮어쓰는 파일
- `build/` 만드는 스크립트
- `windows/` S의 설치 프로그램을 E의 것으로 바꾸는 `edition.py`

## 만들기

S와 같은 도구가 필요합니다.

```sh
# <작업>/filesystem.squashfs = Xubuntu 26.04 데스크톱 이미지의 casper/minimal.squashfs
../sonogonos-linux/build/chroot.sh <작업> true && cp build/setup.sh <작업>/root/tmp/
../sonogonos-linux/build/chroot.sh <작업> bash /tmp/setup.sh     # 처음 한 번
build/all.sh <작업> <출력 폴더>
```

업데이트 사이트는 `../sonogon/update-e`(https://mamello2110.github.io/team-clap/sonogon/update-e/)입니다. 올릴 때는 `layer/usr/lib/sonogon/release`의 번호를 올려 다시 만들고, `../sonogonos-linux/build/release.sh <출력 폴더> ../sonogon/update-e "바뀐 점"`을 쓰고(서명 열쇠 필요, 페이지의 목록은 저절로 바뀜), EXE와 `라이선스.txt`, `소스코드.zip`을 묶어 `../sonogon/download/SonogonOS-E.zip`으로 둡니다.

우리가 만든 부분은 GPL 3판 또는 그 이후 판입니다. SonogonOS는 Canonical, Xubuntu, Xfce, Google, Microsoft, Flathub와 관계가 없습니다.
