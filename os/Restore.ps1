#Requires -Version 5.1
# 되돌리기: Setup.ps1이 바꾸기 전에 저장해 둔 값으로 설정과 배경화면을 복구합니다.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\SonogonOS.ps1')

$dir = Join-Path $env:LOCALAPPDATA 'SonogonOS'
if (-not (Test-Path -LiteralPath (Join-Path $dir 'backup.json'))) { Write-Host '되돌릴 백업이 없습니다.'; exit }
Write-Host '설정과 배경화면을 설치 전으로 되돌립니다. 새로 설치한 앱은 그대로 둡니다.'
Write-Host '파일 탐색기를 다시 시작하므로 열려 있는 폴더 창이 닫힙니다.'
if ((Read-Host '진행할까요? (Y/N)').Trim() -ne 'Y') { Write-Host '취소했습니다.'; exit }

Invoke-SonogonRestore $dir
Restart-Explorer
Show-Result '되돌리기가 끝났습니다.'
