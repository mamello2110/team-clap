# SonogonOS

정품 Windows 10/11을 한 번에 꾸며 주는 스크립트입니다. Windows 자체를 바꾸거나 배포하지 않습니다.

## 사용법

1. 이 `os` 폴더를 통째로 Windows PC에 내려받고 압축을 풉니다.
2. `config.json`을 메모장으로 열어, 원하지 않는 항목의 `"enabled"`를 `false`로 바꿉니다.
3. `Setup.cmd`를 더블클릭합니다. 계획이 나오고 **Y를 눌러야** 적용됩니다. N이면 아무것도 바뀌지 않습니다.
4. 되돌리려면 `Restore.cmd`를 더블클릭합니다.

"Windows의 PC 보호" 창이 뜨면 `추가 정보 > 실행`을 누르세요. 서명하지 않은 파일이라 나오는 경고입니다.
관리자 권한으로 실행할 필요는 없습니다. 앱 설치 중에 Windows가 권한을 따로 물을 수 있습니다.

## 하는 일

| 구분 | 내용 | 되돌리기 |
|---|---|---|
| 배경화면 | SonogonOS 배경화면 생성 | 자동 (Windows 추천/슬라이드쇼는 그림 한 장으로 복구) |
| 설정 | 다크 모드, 작업표시줄, 탐색기, 광고 끄기 | 자동 |
| 앱 설치 | winget으로 Chrome, 카카오톡, 7-Zip, VLC | 직접 제거 |
| 앱 제거 | Bing 뉴스, 솔리테어, 피드백 허브 | Microsoft Store에서 재설치 |

현재 로그인한 사용자에게만 적용됩니다. 백업은 `%LOCALAPPDATA%\SonogonOS`에 있습니다.

## 항목 추가

- 앱: 명령 프롬프트에서 `winget search 이름`으로 ID를 찾아 `install`에 추가합니다.
- 제거할 앱: PowerShell의 `Get-AppxPackage | Select Name`으로 이름을 찾아 `remove`에 추가합니다.

## 테스트

`powershell -ExecutionPolicy Bypass -File tests\Test.ps1` (가짜 레지스트리를 쓰므로 PC 설정은 그대로입니다)

`.ps1` 파일은 UTF-8 (BOM)으로 저장해야 한글이 깨지지 않습니다.
