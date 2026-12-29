# SonogonOS 공용 함수. Setup.ps1 / Restore.ps1 / 테스트에서 불러옵니다.
# 주의: Windows PowerShell 5.1이 한글을 읽으려면 이 파일은 "UTF-8 (BOM)"으로 저장해야 합니다.

# ---------- Windows를 직접 건드리는 부분 ----------

function Get-RegValue([string]$Path, [string]$Name) {
    # 값이 없으면 $null, 있으면 종류와 값을 돌려줍니다.
    if (-not (Test-Path -LiteralPath $Path)) { return $null }
    $key = Get-Item -LiteralPath $Path
    if ($key.GetValueNames() -notcontains $Name) { return $null }
    return @{
        Kind  = [string]$key.GetValueKind($Name)
        Value = $key.GetValue($Name, $null, 'DoNotExpandEnvironmentNames')
    }
}

function Set-RegValue([string]$Path, [string]$Name, $Value, [string]$Kind) {
    # 이미 있는 키에 New-Item -Force를 쓰면 다른 값까지 지워지므로 없을 때만 만듭니다.
    if (-not (Test-Path -LiteralPath $Path)) { New-Item -Path $Path -Force | Out-Null }
    New-ItemProperty -LiteralPath $Path -Name $Name -Value $Value -PropertyType $Kind -Force | Out-Null
}

function Remove-RegValue([string]$Path, [string]$Name) {
    if (Get-RegValue $Path $Name) { Remove-ItemProperty -LiteralPath $Path -Name $Name }
}

function Test-Winget { return [bool](Get-Command winget -ErrorAction SilentlyContinue) }

function Test-AppInstalled([string]$Id) {
    winget list --id $Id --exact --accept-source-agreements | Out-Null
    return ($LASTEXITCODE -eq 0)
}

function Install-App([string]$Id) {
    winget install --id $Id --exact --source winget --silent --accept-package-agreements --accept-source-agreements | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "winget 오류 코드 $LASTEXITCODE" }
}

function Get-StoreApp([string]$Package) { return Get-AppxPackage -Name $Package }

function Remove-StoreApp($App) { $App | Remove-AppxPackage }

function Set-Wallpaper([string]$File) {
    if (-not ('SonogonOS.Native' -as [type])) {
        Add-Type -Namespace SonogonOS -Name Native -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
public static extern bool SystemParametersInfo(int action, int param, string value, int flags);
'@
    }
    # 20 = SPI_SETDESKWALLPAPER, 3 = 저장하고 즉시 반영
    if (-not [SonogonOS.Native]::SystemParametersInfo(20, 0, $File, 3)) { throw '배경화면을 바꾸지 못했습니다.' }
}

function New-WallpaperImage($Spec, [string]$File) {
    Add-Type -AssemblyName System.Drawing
    $w = 3840; $h = 2160
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    try {
        $g.SmoothingMode = 'AntiAlias'
        $g.TextRenderingHint = 'AntiAlias'
        $accent = [System.Drawing.ColorTranslator]::FromHtml($Spec.accent)
        $g.Clear([System.Drawing.ColorTranslator]::FromHtml($Spec.background))

        # 오른쪽 아래 모서리의 동심원
        foreach ($ring in @(@(1500, 40), @(1050, 90), @(600, 255))) {
            $radius = $ring[0]
            $brush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb($ring[1], $accent))
            $g.FillEllipse($brush, ($w - $radius), ($h - $radius), (2 * $radius), (2 * $radius))
            $brush.Dispose()
        }

        $font = New-Object System.Drawing.Font 'Malgun Gothic', 150, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
        $g.DrawString([string]$Spec.text, $font, [System.Drawing.Brushes]::White, 1500, 900)
        $font.Dispose()
        $bmp.Save($File, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally { $g.Dispose(); $bmp.Dispose() }
}

function Restart-Explorer { Get-Process explorer -ErrorAction SilentlyContinue | Stop-Process -Force }

# ---------- 설정 파일 / 백업 ----------

function Read-JsonFile([string]$File) {
    return Get-Content -LiteralPath $File -Raw -Encoding UTF8 | ConvertFrom-Json
}

function Read-Backup([string]$Dir) {
    $file = Join-Path $Dir 'backup.json'
    if (Test-Path -LiteralPath $file) {
        $b = Read-JsonFile $file
        return @{ registry = @($b.registry); wallpaper = $b.wallpaper; removed = @($b.removed) }
    }
    return @{ registry = @(); wallpaper = $null; removed = @() }
}

function Save-Backup($Backup, [string]$Dir) {
    # 저장 도중 꺼져도 기존 백업이 깨지지 않게 임시 파일에 쓴 뒤 바꿉니다.
    $file = Join-Path $Dir 'backup.json'
    ConvertTo-Json -InputObject $Backup -Depth 5 | Set-Content -LiteralPath "$file.tmp" -Encoding UTF8
    Move-Item -LiteralPath "$file.tmp" -Destination $file -Force
}

function Add-RegistryBackup($Backup, [string]$Dir, [string]$Path, [string]$Name) {
    # 여러 번 실행해도 "맨 처음" 값만 보관합니다.
    if (@($Backup.registry | Where-Object { $_.path -eq $Path -and $_.name -eq $Name }).Count) { return }
    $old = Get-RegValue $Path $Name
    $entry = [pscustomobject]@{ path = $Path; name = $Name; existed = [bool]$old; kind = $null; value = $null }
    if ($old) { $entry.kind = $old.Kind; $entry.value = $old.Value }
    $Backup.registry = @($Backup.registry) + $entry
    Save-Backup $Backup $Dir
}

# ---------- 실행 ----------

function Invoke-Step([string]$Label, [scriptblock]$Action) {
    # 하나가 실패해도 나머지는 계속 진행합니다.
    try {
        & $Action
        Write-Host "  [완료] $Label" -ForegroundColor Green
    }
    catch {
        $script:Failures += $Label
        Write-Host "  [실패] $Label - $($_.Exception.Message)" -ForegroundColor Red
    }
}

function Show-Plan($Config) {
    Write-Host "`n=== $($Config.name) 설치 계획 ===" -ForegroundColor Cyan
    if ($Config.wallpaper.enabled) { Write-Host "`n배경화면: `"$($Config.wallpaper.text)`"로 변경" }
    foreach ($group in @(@('설정 변경', 'settings'), @('앱 설치', 'install'), @('기본 앱 제거', 'remove'))) {
        Write-Host "`n$($group[0]):"
        foreach ($item in @($Config.($group[1]) | Where-Object { $_.enabled })) { Write-Host "  - $($item.label)" }
    }
    Write-Host ''
}

function Invoke-SonogonSetup($Config, [string]$Dir) {
    $script:Failures = @()
    New-Item -ItemType Directory -Path $Dir -Force | Out-Null
    $backup = Read-Backup $Dir

    Write-Host '설정 적용'
    foreach ($s in @($Config.settings | Where-Object { $_.enabled })) {
        Invoke-Step $s.label {
            Add-RegistryBackup $backup $Dir $s.path $s.name
            Set-RegValue $s.path $s.name $s.value 'DWord'
        }
    }

    if ($Config.wallpaper.enabled) {
        Invoke-Step '배경화면' {
            $desktop = 'HKCU:\Control Panel\Desktop'
            if (-not $backup.wallpaper) {
                # 원본 파일이 나중에 지워지거나 덮어써질 수 있어 사본을 보관합니다.
                $old = Get-RegValue $desktop 'WallPaper'
                $copy = ''
                if ($old -and $old.Value -and (Test-Path -LiteralPath $old.Value)) {
                    $copy = Join-Path $Dir 'original-wallpaper'
                    Copy-Item -LiteralPath $old.Value -Destination $copy -Force
                }
                $backup.wallpaper = [pscustomobject]@{ file = $copy }
                Save-Backup $backup $Dir
            }
            foreach ($n in 'WallpaperStyle', 'TileWallpaper') { Add-RegistryBackup $backup $Dir $desktop $n }
            $image = Join-Path $Dir 'wallpaper.png'
            New-WallpaperImage $Config.wallpaper $image
            Set-RegValue $desktop 'WallpaperStyle' '10' 'String'
            Set-RegValue $desktop 'TileWallpaper' '0' 'String'
            Set-Wallpaper $image
        }
    }

    $apps = @($Config.install | Where-Object { $_.enabled })
    if ($apps.Count) {
        Write-Host "`n앱 설치"
        if (Test-Winget) {
            foreach ($a in $apps) {
                Invoke-Step $a.label { if (-not (Test-AppInstalled $a.id)) { Install-App $a.id } }
            }
        }
        else {
            $script:Failures += '앱 설치'
            Write-Host '  [실패] winget이 없습니다. Microsoft Store에서 "앱 설치 관리자"를 설치한 뒤 다시 실행하세요.' -ForegroundColor Red
        }
    }

    $removals = @($Config.remove | Where-Object { $_.enabled })
    if ($removals.Count) {
        Write-Host "`n기본 앱 제거"
        foreach ($r in $removals) {
            Invoke-Step $r.label {
                $found = Get-StoreApp $r.package
                if ($found) {
                    Remove-StoreApp $found
                    if ($backup.removed -notcontains $r.label) {
                        $backup.removed = @($backup.removed) + $r.label
                        Save-Backup $backup $Dir
                    }
                }
            }
        }
    }
}

function Invoke-SonogonRestore([string]$Dir) {
    $script:Failures = @()
    $backup = Read-Backup $Dir

    Write-Host '설정 되돌리기'
    foreach ($e in $backup.registry) {
        Invoke-Step $e.name {
            if ($e.existed) { Set-RegValue $e.path $e.name $e.value $e.kind }
            else { Remove-RegValue $e.path $e.name }
        }
    }
    if ($backup.wallpaper) { Invoke-Step '배경화면' { Set-Wallpaper $backup.wallpaper.file } }

    if ($backup.removed.Count) {
        Write-Host "`n제거했던 앱은 자동으로 다시 설치되지 않습니다. 필요하면 Microsoft Store에서 받으세요:"
        foreach ($r in $backup.removed) { Write-Host "  - $r" }
    }
    if ($script:Failures.Count -eq 0) {
        # 다음 설치 때 그 시점의 값을 새로 백업하도록 비켜 둡니다.
        Move-Item -LiteralPath (Join-Path $Dir 'backup.json') -Destination (Join-Path $Dir 'backup.restored.json') -Force
    }
}

function Show-Result([string]$DoneMessage) {
    if ($script:Failures.Count) {
        Write-Host "`n실패한 항목 $($script:Failures.Count)개: $($script:Failures -join ', ')" -ForegroundColor Yellow
        Write-Host '다시 실행하면 실패한 항목을 재시도합니다.'
    }
    else { Write-Host "`n$DoneMessage" -ForegroundColor Cyan }
    Write-Host '일부 설정은 로그아웃했다가 다시 로그인해야 보입니다.'
}
