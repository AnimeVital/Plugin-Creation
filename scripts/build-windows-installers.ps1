$ErrorActionPreference = "Stop"

$Root = (Get-Location).Path
$ArtifactsRoot = Join-Path $Root "downloaded-artifacts"
$OutDir = Join-Path $Root "dist-installers-windows"
$WorkDir = Join-Path $Root "inno-work"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null

$Iscc = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $Iscc) {
    $cmd = Get-Command iscc.exe -ErrorAction SilentlyContinue
    if ($cmd) { $Iscc = $cmd.Source }
}
if (-not $Iscc) {
    throw "Inno Setup (ISCC.exe) not found."
}
Write-Host "Using Inno Setup: $Iscc"

$Plugins = @(
    @{ Id="raremeter";  Prefix="Rare-Meter";  Name="Rare Meter";  Source="rare-meter-Windows";        Flat=$true;  Desc="All-in-one ITU-R BS.1770-4 / EBU R128 loudness, stereo field, FFT spectrum, streaming preview, and playhead-synced Reference A/B." },
    @{ Id="rarevinyl";  Prefix="Rare-Vinyl";  Name="Rare Vinyl";  Source="rare-suite-Windows-batch1"; Flat=$false; Desc="Lo-fi vinyl noise (crackle, hiss, rumble) and wow/flutter with deterministic seeded renders." },
    @{ Id="raretape";   Prefix="Rare-Tape";   Name="Rare Tape";   Source="rare-suite-Windows-batch1"; Flat=$false; Desc="Multi-character tape saturator (Studio 15, Studio 30, Cassette, Worn) with oversampling." },
    @{ Id="rarecrunch"; Prefix="Rare-Crunch"; Name="Rare Crunch"; Source="rare-suite-Windows-batch1"; Flat=$false; Desc="Sampler-style bit and sample-rate crusher with Clean, Old Sampler, and Console converter modes." },
    @{ Id="rarestop";   Prefix="Rare-Stop";   Name="Rare Stop";   Source="rare-suite-Windows-batch1"; Flat=$false; Desc="Tempo-synced tape stop, spin-up, rewind, backspin, and vinyl scratch performance effect." },
    @{ Id="rareduck";   Prefix="Rare-Duck";   Name="Rare Duck";   Source="rare-suite-Windows-batch2"; Flat=$false; Desc="Tempo-synced sidechain / ducker with drawable pump curve, external sidechain, and internal low-end detect." },
    @{ Id="raredrive";  Prefix="Rare-Drive";  Name="Rare Drive";  Source="rare-suite-Windows-batch2"; Flat=$false; Desc="Fast, punchy FET-style character compressor with 4/8/12/20/All ratios and original Rare UI." },
    @{ Id="rareeq";     Prefix="Rare-EQ";     Name="Rare EQ";     Source="rare-suite-Windows-batch2"; Flat=$false; Desc="Up to 24-band parametric EQ with live pre/post spectrum, per-band M/S/L/R routing, and original Rare UI." },
    @{ Id="rarewobble"; Prefix="Rare-Wobble"; Name="Rare Wobble"; Source="rare-suite-Windows-batch2"; Flat=$false; Desc="Pitch drift and tape wobble with stereo spread and randomness for keys, samples, and beats." }
)

function Get-PluginPaths($p) {
    $base = Join-Path $ArtifactsRoot $p.Source
    if ($p.Flat) {
        return @{
            Vst3 = Join-Path $base "$($p.Name).vst3"
            Clap = Join-Path $base "$($p.Name).clap"
            Exe  = Join-Path $base "$($p.Name).exe"
        }
    } else {
        return @{
            Vst3 = Join-Path (Join-Path $base "VST3") "$($p.Name).vst3"
            Clap = Join-Path (Join-Path $base "CLAP") "$($p.Name).clap"
            Exe  = Join-Path (Join-Path $base "Standalone") "$($p.Name).exe"
        }
    }
}

function Write-PluginReadme($path, $title, $desc) {
    $text = @"
$title — Rare Music / 8 Bit Engineering
$desc

INSTALLED LOCATIONS (WINDOWS)
- VST3:        C:\Program Files\Common Files\VST3\
- CLAP:        C:\Program Files\Common Files\CLAP\
- Standalone:  C:\Program Files\Rare Music\ (with Start menu shortcut)

RESCAN IN YOUR DAW
- FL Studio: Options > Manage Plugins > Find installed plugins
- Ableton:   Settings > Plug-Ins > Rescan

UNSIGNED BUILD NOTE
These are new, unsigned builds, so Windows Defender or SmartScreen may warn you the first time.
If blocked, click More info > Run anyway, or allow it in Windows Security > Protection history.
"@
    Set-Content -Path $path -Value $text -Encoding UTF8
}

# Locate standalone Rare Updater.exe (bundled from batch1)
$UpdaterExe = Join-Path (Join-Path (Join-Path $ArtifactsRoot "rare-suite-Windows-batch1") "Standalone") "Rare Updater.exe"
$HasUpdater = Test-Path $UpdaterExe
if ($HasUpdater) { Write-Host "Bundling Rare Updater: $UpdaterExe" }

# 1. Build per-plugin installers
foreach ($p in $Plugins) {
    $paths = Get-PluginPaths $p
    foreach ($k in @("Vst3", "Clap", "Exe")) {
        if (-not (Test-Path $paths[$k])) {
            throw "Missing $($p.Name) $k at $($paths[$k])"
        }
    }

    $readmePath = Join-Path $WorkDir "$($p.Prefix)-README.txt"
    Write-PluginReadme $readmePath $p.Name $p.Desc

    $updaterFileLine = if ($HasUpdater) { "Source: `"$UpdaterExe`"; DestDir: `"{app}`"; Flags: ignoreversion" } else { "" }
    $updaterIconLine = if ($HasUpdater) { "Name: `"{group}\Rare Updater`"; Filename: `"{app}\Rare Updater.exe`"" } else { "" }

    $issPath = Join-Path $WorkDir "$($p.Prefix).iss"
    $iss = @"
[Setup]
AppId={{raremusic-$($p.Id)}}
AppName=$($p.Name)
AppVersion=0.3.0
AppPublisher=Rare Music / 8 Bit Engineering
AppPublisherURL=https://raremusic.net
DefaultDirName={autopf64}\Rare Music
DefaultGroupName=Rare Music
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=$OutDir
OutputBaseFilename=$($p.Prefix)-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes
InfoAfterFile=$readmePath

[Files]
Source: "$($paths.Vst3)\*"; DestDir: "{commoncf64}\VST3\$($p.Name).vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "$($paths.Clap)"; DestDir: "{commoncf64}\CLAP"; Flags: ignoreversion
Source: "$($paths.Exe)"; DestDir: "{app}"; Flags: ignoreversion
$updaterFileLine
Source: "$readmePath"; DestDir: "{app}"; DestName: "$($p.Prefix)-README.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\$($p.Name)"; Filename: "{app}\$($p.Name).exe"
$updaterIconLine
Name: "{group}\Uninstall $($p.Name)"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\$($p.Prefix)-README.txt"; Description: "View README.txt"; Flags: postinstall shellexec skipifsilent unchecked

[Code]
procedure RemoveLegacyPluginFile(const FilePath: String);
begin
  if FileExists(FilePath) and (not DirExists(FilePath)) then
    DeleteFile(FilePath);
end;

procedure RemoveExistingClap(const ClapPath: String);
begin
  if FileExists(ClapPath) and (not DirExists(ClapPath)) then
    DeleteFile(ClapPath)
  else if DirExists(ClapPath) then
    DelTree(ClapPath, True, True, True);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
  begin
    RemoveLegacyPluginFile(ExpandConstant('{commoncf64}\VST3\$($p.Name).vst3'));
    RemoveExistingClap(ExpandConstant('{commoncf64}\CLAP\$($p.Name).clap'));
  end;
end;
"@
    Set-Content -Path $issPath -Value $iss -Encoding UTF8
    Write-Host "Building $($p.Prefix)-Setup.exe..."
    & $Iscc $issPath
    if ($LASTEXITCODE -ne 0) { throw "ISCC failed for $($p.Name)" }
}

# 2. Build Rare-Bundle-Setup.exe with a checkbox per plugin (all checked by default)
$bundleReadme = Join-Path $WorkDir "Rare-Bundle-README.txt"
Write-PluginReadme $bundleReadme "Rare Music Plugin Bundle (All 9 Plugins + Rare Updater)" "Includes Rare Meter, Rare Vinyl, Rare Tape, Rare Crunch, Rare Stop, Rare Duck, Rare Drive, Rare EQ, Rare Wobble, and Rare Updater (VST3, CLAP, and Standalone)."

$compLines = @()
$fileLines = @()
$iconLines = @()
$cleanupLines = @()

foreach ($p in $Plugins) {
    $paths = Get-PluginPaths $p
    $compLines += "Name: `"$($p.Id)`"; Description: `"$($p.Name)`"; Types: full"
    $fileLines += "Source: `"$($paths.Vst3)\*`"; DestDir: `"{commoncf64}\VST3\$($p.Name).vst3`"; Components: $($p.Id); Flags: ignoreversion recursesubdirs createallsubdirs"
    $fileLines += "Source: `"$($paths.Clap)`"; DestDir: `"{commoncf64}\CLAP`"; Components: $($p.Id); Flags: ignoreversion"
    $fileLines += "Source: `"$($paths.Exe)`"; DestDir: `"{app}`"; Components: $($p.Id); Flags: ignoreversion"
    $iconLines += "Name: `"{group}\$($p.Name)`"; Filename: `"{app}\$($p.Name).exe`"; Components: $($p.Id)"
    $cleanupLines += "    if WizardIsComponentSelected('$($p.Id)') then begin RemoveLegacyPluginFile(ExpandConstant('{commoncf64}\VST3\$($p.Name).vst3')); RemoveExistingClap(ExpandConstant('{commoncf64}\CLAP\$($p.Name).clap')); end;"
}

if ($HasUpdater) {
    $fileLines += "Source: `"$UpdaterExe`"; DestDir: `"{app}`"; Flags: ignoreversion"
    $iconLines += "Name: `"{group}\Rare Updater`"; Filename: `"{app}\Rare Updater.exe`""
}

$bundleIssPath = Join-Path $WorkDir "Rare-Bundle.iss"
$bundleIss = @"
[Setup]
AppId={{raremusic-plugin-bundle}}
AppName=Rare Music Plugin Bundle
AppVersion=0.3.0
AppPublisher=Rare Music / 8 Bit Engineering
AppPublisherURL=https://raremusic.net
DefaultDirName={autopf64}\Rare Music
DefaultGroupName=Rare Music
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=$OutDir
OutputBaseFilename=Rare-Bundle-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes
InfoAfterFile=$bundleReadme

[Types]
Name: "full"; Description: "Full installation (all 9 plugins)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
$($compLines -join "`n")

[Files]
$($fileLines -join "`n")
Source: "$bundleReadme"; DestDir: "{app}"; DestName: "Rare-Bundle-README.txt"; Flags: ignoreversion

[Icons]
$($iconLines -join "`n")
Name: "{group}\Uninstall Rare Music Plugin Bundle"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Rare-Bundle-README.txt"; Description: "View README.txt"; Flags: postinstall shellexec skipifsilent unchecked

[Code]
procedure RemoveLegacyPluginFile(const FilePath: String);
begin
  if FileExists(FilePath) and (not DirExists(FilePath)) then
    DeleteFile(FilePath);
end;

procedure RemoveExistingClap(const ClapPath: String);
begin
  if FileExists(ClapPath) and (not DirExists(ClapPath)) then
    DeleteFile(ClapPath)
  else if DirExists(ClapPath) then
    DelTree(ClapPath, True, True, True);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
  begin
$($cleanupLines -join "`n")
  end;
end;
"@
Set-Content -Path $bundleIssPath -Value $bundleIss -Encoding UTF8
Write-Host "Building Rare-Bundle-Setup.exe..."
& $Iscc $bundleIssPath
if ($LASTEXITCODE -ne 0) { throw "ISCC failed for Rare-Bundle" }

Write-Host "=== Windows Installers Built ==="
Get-ChildItem $OutDir -Filter "*.exe" | ForEach-Object {
    $hash = (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower()
    $mb = [math]::Round($_.Length / 1MB, 2)
    Write-Host "$($_.Name)  ${mb}MB  ($($_.Length) bytes)  $hash"
}
