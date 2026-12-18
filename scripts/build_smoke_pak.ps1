<#
.SYNOPSIS
  Builds, cooks, and packages the minimal InitSpacerig_C smoke test mod (.pak) for DRG (UE 4.27.2).
#>
[CmdletBinding()]
param(
    [string]$UE4Root = 'C:\Program Files\Epic Games\UE_4.27',
    [switch]$RebuildEditorModule,
    [switch]$SkipGenerate
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$TemplateDir = Join-Path $RepoRoot 'FSD-Template'
$UProject = Join-Path $TemplateDir 'FSD.uproject'
$UECmd = Join-Path $UE4Root 'Engine\Binaries\Win64\UE4Editor-Cmd.exe'
$BuildBat = Join-Path $UE4Root 'Engine\Build\BatchFiles\Build.bat'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'

if (-not (Test-Path $UECmd)) { throw "UE 4.27.2 not found at $UECmd" }
if (-not (Test-Path $UProject)) { throw "FSD-Template not found at $UProject" }
if (-not (Test-Path $RepakExe)) { throw "repak.exe not found at $RepakExe" }

# Sync Editor commandlet sources
$CmdSrcDir = Join-Path $PSScriptRoot 'editor'
$CmdDstDir = Join-Path $TemplateDir 'Source\FSDSDKEditor\Private'
Copy-Item (Join-Path $CmdSrcDir 'DGRInitSmokeCommandlet.h') $CmdDstDir -Force
Copy-Item (Join-Path $CmdSrcDir 'DGRInitSmokeCommandlet.cpp') $CmdDstDir -Force

# Ensure GameSingletonClassName does not emit missing-vanilla-asset error during headless cook
$IniPath = Join-Path $TemplateDir 'Config\DefaultEngine.ini'
$IniText = Get-Content $IniPath -Raw
if ($IniText -match '(?m)^GameSingletonClassName=') {
    $IniText = $IniText -replace '(?m)^(GameSingletonClassName=.*)$', '; $1'
    Set-Content -Path $IniPath -Value $IniText -NoNewline
}

if ($RebuildEditorModule) {
    Write-Host '=== Building FSDEditor ==='
    & $BuildBat FSDEditor Win64 Development $UProject -WaitMutex -NoHotReload
    if ($LASTEXITCODE -ne 0) { throw "FSDEditor build failed with exit code $LASTEXITCODE" }
}

if (-not $SkipGenerate) {
    Write-Host '=== Running DGRInitSmoke commandlet ==='
    $SmokeLog = Join-Path $TemplateDir 'Saved\Logs\dgr_init_smoke.log'
    & $UECmd $UProject -run=DGRInitSmoke -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$SmokeLog" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "DGRInitSmoke commandlet failed with exit code $LASTEXITCODE. See $SmokeLog" }
}

Write-Host '=== Cooking WindowsNoEditor ==='
$CookLog = Join-Path $TemplateDir 'Saved\Logs\dgr_cook.log'
& $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookLog" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 Cook failed with exit code $LASTEXITCODE. See $CookLog" }

$CookedModDir = Join-Path $TemplateDir 'Saved\Cooked\WindowsNoEditor\FSD\Content\DGR_Mod'
$CookedUasset = Join-Path $CookedModDir 'InitSpacerig.uasset'
$CookedUexp = Join-Path $CookedModDir 'InitSpacerig.uexp'
if (-not (Test-Path $CookedUasset) -or -not (Test-Path $CookedUexp)) {
    throw "Cooked InitSpacerig files not found in $CookedModDir"
}

Write-Host '=== Packaging DGR_InitSmoke_P.pak via repak ==='
$DistDir = Join-Path $RepoRoot 'dist'
$StagingDir = Join-Path $DistDir 'staging_smoke'
$PakPath = Join-Path $DistDir 'DGR_InitSmoke_P.pak'

if (Test-Path $StagingDir) { Remove-Item $StagingDir -Recurse -Force }
$TargetContentDir = Join-Path $StagingDir 'FSD\Content\DGR_Mod'
New-Item -ItemType Directory -Force -Path $TargetContentDir | Out-Null
Copy-Item $CookedUasset $TargetContentDir -Force
Copy-Item $CookedUexp $TargetContentDir -Force

if (Test-Path $PakPath) { Remove-Item $PakPath -Force }
& $RepakExe pack --version V11 --mount-point '../../../' $StagingDir $PakPath
if ($LASTEXITCODE -ne 0) { throw "repak pack failed with exit code $LASTEXITCODE" }
Remove-Item $StagingDir -Recurse -Force

Write-Host '=== Verifying pak contents ==='
& $RepakExe info $PakPath
& $RepakExe list $PakPath
Write-Host "BUILD_PAK_SUCCESS: $PakPath"
