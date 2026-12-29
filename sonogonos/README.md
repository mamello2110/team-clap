# SonogonOS

부트로더부터 창, 마우스, 한글 입력까지 직접 만든 32비트 PC 운영체제입니다.
윈도우나 리눅스 위에서 도는 프로그램이 아니라, 컴퓨터(또는 가상 PC)를 켜면 바로 뜨는 OS입니다.

## 실행

`build/sonogonos.iso`가 필요합니다. 아래 "빌드"로 만들 수 있습니다.

**VirtualBox (윈도우)**

1. 새로 만들기 → 종류 `Other`, 버전 `Other/Unknown` (64비트 아님), 메모리 64MB 이상, 하드디스크 없음
2. 설정 → 시스템 → 포인팅 장치를 **PS/2 마우스**로, EFI는 **꺼짐**으로
3. 설정 → 저장소 → 광학 드라이브에 `sonogonos.iso`를 넣고 시작

**QEMU**

    qemu-system-i386 -m 128 -rtc base=localtime -cdrom sonogonos.iso

**웹 브라우저**

`make web`으로 만든 `build/web/`을 웹 서버에 올리면 휴대폰에서도 열립니다. 부팅 과정만 빼고 같은 커널과 앱을
브라우저용(WebAssembly)으로 컴파일한 버전입니다.

QEMU에서만 시험했습니다. VirtualBox와 실제 PC에서는 아직 시험하지 않았습니다. UEFI만 지원하는 PC나 USB 키보드/마우스는 지원하지 않습니다.

## 들어 있는 것

- 앱: 파일, 메모장, 터미널, 계산기, 그림판, 지뢰찾기, 설정
- 창 이동, 크기 조절, 최대화, 가장자리에 붙이기, 작업표시줄, 시작 메뉴, 달력
- 두벌식 한글 입력: 한/영, 오른쪽 Alt, Shift+Space, 또는 작업표시줄의 `한`/`A`

## 아직 없는 것

- 디스크 저장: 파일은 메모리에만 있어서 **끄면 사라집니다**
- 인터넷, 소리, USB, 윈도우 프로그램 실행
- 프로그램끼리의 보호: 앱 하나가 잘못되면 OS 전체가 멈춥니다

## 빌드

리눅스(또는 WSL)에서 `gcc`(32비트 지원), `nasm`, `make`, `xorriso`가 필요합니다.

    make          # build/sonogonos.img, build/sonogonos.iso
    make run      # QEMU로 실행
    make test     # QEMU로 부팅해 자동 점검 (Python, Pillow 필요)
    make web      # build/web에 브라우저 버전 (clang, lld 필요)

## 구조

| 위치 | 하는 일 |
|---|---|
| `boot/boot.asm` | BIOS가 처음 읽는 코드. 커널을 메모리에 올리고 그래픽 모드를 켬 |
| `pc/` | PC 하드웨어: 인터럽트, 타이머, 전원, PS/2 키보드와 마우스, 시계 |
| `web/` | 브라우저가 `pc/`를 대신하는 부분과 웹 페이지 |
| `kernel/input.c`, `ime.c` | 키와 마우스 신호 해석, 한글 조합 |
| `kernel/gfx.c`, `wm.c`, `ui.c` | 그리기, 창과 작업표시줄, 단추와 입력칸 |
| `kernel/fs.c`, `mem.c`, `time.c` | 메모리 파일 저장소, 메모리 관리, 달력 계산 |
| `apps/` | 앱. 새 앱은 `struct app` 하나를 만들고 `kernel/main.c`의 목록에 추가 |
| `assets/` | 아이콘(SVG)과 변환된 비트맵. `tools/gen_assets.py`로 다시 만듦 |

글꼴은 Pretendard와 JetBrains Mono이며 라이선스는 `licenses/`에 있습니다.
