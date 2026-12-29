# 가짜 레지스트리로 설치/되돌리기 흐름을 검사합니다. 실제 PC 설정은 바꾸지 않습니다.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
. (Join-Path $root 'lib/SonogonOS.ps1')

$reg = @{}; $log = New-Object System.Collections.ArrayList
function Get-RegValue($Path, $Name) { return $reg["$Path|$Name"] }
function Set-RegValue($Path, $Name, $Value, $Kind) {
    if ($Name -eq $script:Broken) { throw '접근 거부' }
    $reg["$Path|$Name"] = @{ Kind = $Kind; Value = $Value }
}
function Remove-RegValue($Path, $Name) { $reg.Remove("$Path|$Name") }
function Test-Winget { $true }
function Test-AppInstalled($Id) { $Id -eq 'Google.Chrome' }
function Install-App($Id) { [void]$log.Add("install $Id") }
function Get-StoreApp($Package) { if ($Package -eq 'Microsoft.BingNews') { $Package } }
function Remove-StoreApp($App) { [void]$log.Add("remove $App") }
function New-WallpaperImage($Spec, $File) { }
function Set-Wallpaper($File) { [void]$log.Add("wallpaper $File") }
function Assert($Ok, $What) { if (-not $Ok) { throw "FAIL: $What" }; Write-Host "PASS: $What" }
function Snapshot { ($reg.Keys | Sort-Object | ForEach-Object { "$_=$($reg[$_].Kind):$($reg[$_].Value)" }) -join "`n" }

$config = Read-JsonFile (Join-Path $root 'config.json')
$dir = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid())
New-Item -ItemType Directory $dir | Out-Null
try {
    $pic = Join-Path $dir 'mine.jpg'; Set-Content $pic 'original'
    $adv = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced'
    $reg["$adv|HideFileExt"] = @{ Kind = 'DWord'; Value = 1 }
    $reg['HKCU:\Control Panel\Desktop|WallPaper'] = @{ Kind = 'String'; Value = $pic }
    $reg['HKCU:\Control Panel\Desktop|WallpaperStyle'] = @{ Kind = 'String'; Value = '6' }
    $before = Snapshot
    $bad = @($config.settings | Where-Object { $_.path -notlike 'HKCU:\*' -or $_.value -isnot [ValueType] })
    Assert ($bad.Count -eq 0) '모든 설정이 현재 사용자(HKCU) 숫자 값이다'

    $script:Broken = 'LaunchTo'
    Invoke-SonogonSetup $config $dir
    Assert (($script:Failures -join ',') -like '*내 PC*' -and $script:Failures.Count -eq 1) '한 항목이 실패해도 나머지는 진행한다'
    $script:Broken = $null
    Invoke-SonogonSetup $config $dir
    Assert ($script:Failures.Count -eq 0) '재실행이 성공한다'
    foreach ($s in $config.settings) {
        $v = $reg["$($s.path)|$($s.name)"]
        if ($s.enabled) { if ($v.Value -ne $s.value) { throw "FAIL: $($s.label)" } }
        elseif ($v) { throw "FAIL: 꺼진 항목이 적용됨 $($s.label)" }
    }
    Assert ($log -contains 'install Kakao.KakaoTalk') '없는 앱은 설치한다'
    Assert ($log -notcontains 'install Google.Chrome') '이미 있는 앱은 건너뛴다'
    Assert ($log -notcontains 'install Discord.Discord') '꺼진 앱은 설치하지 않는다'
    Assert ($log -contains 'remove Microsoft.BingNews') '기본 앱을 제거한다'

    Invoke-SonogonRestore $dir
    Assert ($script:Failures.Count -eq 0 -and (Snapshot) -eq $before) '두 번 설치한 뒤에도 원래 값으로 돌아간다'
    $copy = $log[$log.Count - 1] -replace '^wallpaper ', ''
    Assert ((Get-Content $copy) -eq 'original') '원래 배경화면 사본으로 되돌린다'
    Assert (-not (Test-Path (Join-Path $dir 'backup.json'))) '되돌린 뒤 백업을 비켜 둔다'
}
finally { Remove-Item $dir -Recurse -Force }
Write-Host '모든 테스트 통과'
