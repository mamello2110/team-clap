#Requires -Version 5.1
# 설치: 계획을 보여주고, Y를 눌러야만 실제로 바꿉니다. 바꿀 내용은 config.json에서 고르세요.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\SonogonOS.ps1')

$config = Read-JsonFile (Join-Path $PSScriptRoot 'config.json')
Show-Plan $config
Write-Host '앱은 각 앱의 사용 약관에 동의한 것으로 처리하고 설치합니다.'
Write-Host '마지막에 파일 탐색기를 다시 시작하므로 열려 있는 폴더 창이 닫힙니다.'
if ((Read-Host '진행할까요? (Y/N)').Trim() -ne 'Y') { Write-Host '취소했습니다. 바뀐 것은 없습니다.'; exit }

Invoke-SonogonSetup $config (Join-Path $env:LOCALAPPDATA 'SonogonOS')
Restart-Explorer
Show-Result "$($config.name) 설치가 끝났습니다."
