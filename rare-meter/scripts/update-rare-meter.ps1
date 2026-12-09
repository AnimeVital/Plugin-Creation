# Rare Meter — Windows 1-Click Installer & Auto-Updater
# Keeps the plugin binary 100% offline/network-free while syncing builds from GitHub Releases.

param(
    [switch]$InstallAutoUpdate,
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$Repo = "AnimeVital/Plugin-Creation"
$Tag = "latest"
$StateDir = Join-Path $env:LOCALAPPDATA "RareMeter"
$VersionFile = Join-Path $StateDir "version.txt"

New-Item -ItemType Directory -Force -Path $StateDir | Out-Null

if ($InstallAutoUpdate) {
    $ScriptPath = $MyInvocation.MyCommand.Path
    $Action = New-ScheduledTaskAction -Execute "powershell.exe" -Argument "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$ScriptPath`""
    $Trigger = New-ScheduledTaskTrigger -AtLogOn
    Register-ScheduledTask -TaskName "RareMeterAutoUpdate" -Action $Action -Trigger $Trigger -Description "Silently updates Rare Meter plugins at Windows logon when DAWs are closed." -Force | Out-Null
    Write-Host "Auto-update enabled! Rare Meter will check for updates automatically at Windows login (only when DAWs are closed)." -ForegroundColor Green
    exit 0
}

# Safety check: never overwrite plugins while a DAW is open
$DawProcesses = @("FL64", "FL", "Ableton Live*", "reaper", "Bitwig Studio", "Studio One")
foreach ($pattern in $DawProcesses) {
    if (Get-Process -Name $pattern -ErrorAction SilentlyContinue) {
        Write-Host "Skipping update: a DAW ($pattern) is currently running. Close your DAW and run again." -ForegroundColor Yellow
        exit 0
    }
}

$TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("rare-meter-update-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $TmpDir | Out-Null

function Download-Asset {
    param([string]$AssetName, [string]$DestDir)
    $gh = Get-Command gh -ErrorAction SilentlyContinue
    if ($gh) {
        & gh auth status 2>$null | Out-Null
        if ($LASTEXITCODE -eq 0) {
            & gh release download $Tag --repo $Repo --pattern $AssetName --dir $DestDir --clobber
            if ($LASTEXITCODE -eq 0) { return }
        }
    }
    $url = "https://github.com/$Repo/releases/download/$Tag/$AssetName"
    Invoke-WebRequest -Uri $url -OutFile (Join-Path $DestDir $AssetName)
}

try {
    Write-Host "Checking Rare Meter ($Tag) for Windows..." -ForegroundColor Cyan
    try {
        Download-Asset -AssetName "version.txt" -DestDir $TmpDir
    } catch {
        Write-Host "Could not fetch release info. For private repos, install GitHub CLI (winget install GitHub.cli) and run: gh auth login" -ForegroundColor Red
        exit 1
    }

    $RemoteVer = (Get-Content (Join-Path $TmpDir "version.txt") -Raw).Trim()
    $LocalVer = if (Test-Path $VersionFile) { (Get-Content $VersionFile -Raw).Trim() } else { "" }

    if (-not $Force -and $LocalVer -and ($LocalVer -eq $RemoteVer)) {
        Write-Host "Rare Meter is already up to date ($LocalVer)." -ForegroundColor Green
        exit 0
    }

    Write-Host "Downloading Rare Meter Windows x64 build ($RemoteVer)..." -ForegroundColor Cyan
    Download-Asset -AssetName "Rare-Meter-Windows-x64.zip" -DestDir $TmpDir

    $Unpacked = Join-Path $TmpDir "unpacked"
    Expand-Archive -Path (Join-Path $TmpDir "Rare-Meter-Windows-x64.zip") -DestinationPath $Unpacked -Force

    # Standard per-user VST3 & CLAP directories (scanned by FL Studio, Ableton, Reaper, Bitwig, Studio One without Admin UAC)
    $Vst3Dir = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
    $ClapDir = Join-Path $env:LOCALAPPDATA "Programs\Common\CLAP"
    New-Item -ItemType Directory -Force -Path $Vst3Dir, $ClapDir | Out-Null

    $vst3Src = Get-ChildItem -Path $Unpacked -Recurse -Filter "Rare Meter.vst3" | Select-Object -First 1
    if ($vst3Src) {
        $vst3Dst = Join-Path $Vst3Dir "Rare Meter.vst3"
        if (Test-Path $vst3Dst) { Remove-Item -Recurse -Force $vst3Dst }
        Copy-Item -Recurse -Force $vst3Src.FullName $vst3Dst
        Write-Host "  Installed: $vst3Dst" -ForegroundColor Green
    }

    $clapSrc = Get-ChildItem -Path $Unpacked -Recurse -Filter "Rare Meter.clap" | Select-Object -First 1
    if ($clapSrc) {
        $clapDst = Join-Path $ClapDir "Rare Meter.clap"
        if (Test-Path $clapDst) { Remove-Item -Recurse -Force $clapDst }
        Copy-Item -Recurse -Force $clapSrc.FullName $clapDst
        Write-Host "  Installed: $clapDst" -ForegroundColor Green
    }

    $exeSrc = Get-ChildItem -Path $Unpacked -Recurse -Filter "Rare Meter.exe" | Select-Object -First 1
    if ($exeSrc) {
        $exeDst = Join-Path $StateDir "Rare Meter.exe"
        Copy-Item -Force $exeSrc.FullName $exeDst
        Write-Host "  Installed: $exeDst" -ForegroundColor Green
    }

    Set-Content -Path $VersionFile -Value $RemoteVer
    Write-Host "Rare Meter updated to $RemoteVer! Open your DAW and you're ready to go." -ForegroundColor Green
}
finally {
    if (Test-Path $TmpDir) { Remove-Item -Recurse -Force $TmpDir }
}
