<#
.SYNOPSIS
  Builds, cooks, and packages Session 6 mod assets (.pak) for DRG (UE 4.27.2),
  combining Session 4, Session 5, and Session 6 Blueprints, 3D meshes/materials/animations,
  DataTables, and the 25 data-only Lloyd overrides.
#>
[CmdletBinding()]
param(
    [string]$UE4Root = 'C:\Program Files\Epic Games\UE_4.27',
    [switch]$RebuildEditorModule,
    [switch]$SkipGenerate,
    [switch]$RebuildOverrides,
    [switch]$IncludeMedia,
    [string]$OutPak = ''
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$TemplateDir = Join-Path $RepoRoot 'FSD-Template'
$UProject = Join-Path $TemplateDir 'FSD.uproject'
$UECmd = Join-Path $UE4Root 'Engine\Binaries\Win64\UE4Editor-Cmd.exe'
$BuildBat = Join-Path $UE4Root 'Engine\Build\BatchFiles\Build.bat'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'

if (-not (Test-Path $UECmd)) { throw "UE 4.27.2 not found at $UECmd" }
if (-not (Test-Path $UProject)) { throw "FSD-Template not found at $UProject" }
if (-not (Test-Path $RepakExe)) { throw "repak.exe not found at $RepakExe" }

# 1. Sync FSDSDKEditor.Build.cs and commandlet sources
$BuildCsPath = Join-Path $TemplateDir 'Source\FSDSDKEditor\FSDSDKEditor.Build.cs'
$BuildCsContent = @'
using UnrealBuildTool;

public class FSDSDKEditor : ModuleRules {
    public FSDSDKEditor(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "AudioEditor", "BlueprintGraph", "Kismet", "KismetCompiler",
            "AssetTools", "AssetRegistry", "Json", "ImageWrapper", "RenderCore", "RHI",
            "FSD", "UMG", "UMGEditor", "Slate", "SlateCore", "Niagara"
        });
    }
}
'@
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText($BuildCsPath, $BuildCsContent, $utf8NoBom)

$CmdSrcDir = Join-Path $RepoRoot 'scripts\editor'
$CmdDstDir = Join-Path $TemplateDir 'Source\FSDSDKEditor\Private'
foreach ($f in @(
    'DGRBlueprintBuilder.h',
    'DGRBuildFemmeBillboard.h',
    'DGRBuildSubtitlesWidget.h',
    'DGRBuildSession4Commandlet.h',
    'DGRBuildSession4Commandlet.cpp',
    'DGRBuildSession5Stubs.h',
    'DGRBuildBarCounter.h',
    'DGRBuildBarMenuPanel.h',
    'DGRBuildJukeboxController.h',
    'DGRBuildSeatAndHands.h',
    'DGRBuildSession5Commandlet.h',
    'DGRBuildSession5Commandlet.cpp',
    'DGRBuildBattleMath.h',
    'DGRBuildDeckAndRules.h',
    'DGRBuildVFXAndCoin.h',
    'DGRBuildBattleCore.h',
    'DGRBuildSession6Commandlet.h',
    'DGRBuildSession6Commandlet.cpp'
)) {
    $src = Join-Path $CmdSrcDir $f
    if (Test-Path $src) { Copy-Item $src $CmdDstDir -Force }
}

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
    Write-Host '=== Running DGRBuildSession6 commandlet ==='
    $GenLog = Join-Path $TemplateDir 'Saved\Logs\dgr_build_session6.log'
    & $UECmd $UProject -run=DGRBuildSession6 -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$GenLog"
    if ($LASTEXITCODE -ne 0) { throw "DGRBuildSession6 commandlet failed with exit code $LASTEXITCODE. See $GenLog" }
}

Write-Host '=== Cooking WindowsNoEditor ==='
$CookLog = Join-Path $TemplateDir 'Saved\Logs\dgr_cook_session6.log'
& $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookLog" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 Cook failed with exit code $LASTEXITCODE. See $CookLog" }

$CookedModDir = Join-Path $TemplateDir 'Saved\Cooked\WindowsNoEditor\FSD\Content\DGR_Mod'
$RequiredCooked = @(
    'InitSpacerig.uasset',
    'Core\BP_DGR_ClientIdSave.uasset',
    'Core\BP_DGR_PlayerBridge.uasset',
    'Core\BP_DGR_FemmeBillboard.uasset',
    'Core\BP_DGR_GameManager.uasset',
    'Core\BP_DGR_BeerTaps.uasset',
    'Core\BP_DGR_BarCounter.uasset',
    'Core\BP_DGR_JukeboxController.uasset',
    'Core\BP_DGR_SeatController.uasset',
    'Core\BPFL_DGR_BattleMath.uasset',
    'Core\BP_DGR_DeckAndRules.uasset',
    'Core\BP_DGR_DrinkVFXController.uasset',
    'Core\BP_DGR_CoinFlipActor.uasset',
    'Core\BP_DGR_BattleCore.uasset',
    'Items\ITM_DGR_ShotGlass_Item.uasset',
    'UI\W_DGR_SubtitlesOverlay.uasset',
    'UI\W_DGR_BarMenuPanel.uasset'
)
foreach ($rel in $RequiredCooked) {
    $u = Join-Path $CookedModDir $rel
    $e = [System.IO.Path]::ChangeExtension($u, '.uexp')
    if (-not (Test-Path $u) -or -not (Test-Path $e)) {
        throw "Cooked asset missing: $u"
    }
}

$OverridesDir = Join-Path $RepoRoot 'dist\overrides_lloyd'
if ($RebuildOverrides -or -not (Test-Path (Join-Path $OverridesDir 'FSD\Content\Character\Shouts\NewJan2021\Shout_TippingLloyd.uasset'))) {
    Write-Host '=== Building Lloyd data-only overrides ==='
    & python (Join-Path $RepoRoot 'scripts\session4\build_lloyd_overrides.py') --out-dir $OverridesDir
    if ($LASTEXITCODE -ne 0) { throw "build_lloyd_overrides.py failed with exit code $LASTEXITCODE" }
}

$DistDir = Join-Path $RepoRoot 'dist'
$StagingDir = Join-Path $DistDir 'staging_session6'
$PakPath = if ($OutPak) { $OutPak } else { Join-Path $DistDir 'DGR_Session6_P.pak' }

if (Test-Path $StagingDir) { Remove-Item $StagingDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $StagingDir 'FSD\Content\DGR_Mod') | Out-Null

# Stage cooked mod files (NEVER stage vanilla stubs outside FSD/Content/DGR_Mod!)
if ($IncludeMedia) {
    Copy-Item (Join-Path $CookedModDir '*') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Recurse -Force
} else {
    Copy-Item (Join-Path $CookedModDir 'InitSpacerig.uasset') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Force
    Copy-Item (Join-Path $CookedModDir 'InitSpacerig.uexp') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Force
    foreach ($sub in @('Core', 'Items', 'UI', 'Art', 'Animations', 'Data', 'Media\Materials', 'Media\Sprites\Mouth')) {
        $srcSub = Join-Path $CookedModDir $sub
        $dstSub = Join-Path $StagingDir ("FSD\Content\DGR_Mod\" + $sub)
        if (Test-Path $srcSub) {
            New-Item -ItemType Directory -Force -Path (Split-Path $dstSub) | Out-Null
            Copy-Item $srcSub $dstSub -Recurse -Force
        }
    }
    $subuvSrc = Join-Path $CookedModDir 'Media\SubUV\FamMP4'
    $subuvDst = Join-Path $StagingDir 'FSD\Content\DGR_Mod\Media\SubUV\FamMP4'
    New-Item -ItemType Directory -Force -Path $subuvDst | Out-Null
    Get-ChildItem $subuvSrc -Filter 'T_DGR_SubUV_T_FAM_STANDBY_A_TYPEA_0*' | Copy-Item -Destination $subuvDst -Force
    Get-ChildItem $subuvSrc -Filter 'T_DGR_SubUV_T_FAM_BOW_A*' | Copy-Item -Destination $subuvDst -Force
    Get-ChildItem $subuvSrc -Filter 'T_DGR_SubUV_T_FAM_PUKE_A_04*' | Copy-Item -Destination $subuvDst -Force
    $voiceSrc = Join-Path $CookedModDir 'Audio\Voice'
    $voiceDst = Join-Path $StagingDir 'FSD\Content\DGR_Mod\Audio\Voice'
    if (Test-Path $voiceSrc) {
        New-Item -ItemType Directory -Force -Path $voiceDst | Out-Null
        Get-ChildItem $voiceSrc -Filter 'SW_DGR_BAR_F_*' | Copy-Item -Destination $voiceDst -Force
    }
    $bgmSrc = Join-Path $CookedModDir 'Audio\BGM'
    $bgmDst = Join-Path $StagingDir 'FSD\Content\DGR_Mod\Audio\BGM'
    if (Test-Path $bgmSrc) {
        New-Item -ItemType Directory -Force -Path $bgmDst | Out-Null
        Copy-Item (Join-Path $bgmSrc '*') $bgmDst -Force
    }
    $seSrc = Join-Path $CookedModDir 'Audio\SE'
    $seDst = Join-Path $StagingDir 'FSD\Content\DGR_Mod\Audio\SE'
    if (Test-Path $seSrc) {
        New-Item -ItemType Directory -Force -Path $seDst | Out-Null
        Get-ChildItem $seSrc -Filter 'SW_DGR_Trick_HeavenHell_Water*' | Copy-Item -Destination $seDst -Force
    }
}

# Stage 25 Lloyd data-only overrides
Copy-Item (Join-Path $OverridesDir 'FSD') $StagingDir -Recurse -Force

Write-Host "=== Packaging $PakPath via repak ==="
if (Test-Path $PakPath) { Remove-Item $PakPath -Force }
& $RepakExe pack --version V11 --mount-point '../../../' $StagingDir $PakPath
if ($LASTEXITCODE -ne 0) { throw "repak pack failed with exit code $LASTEXITCODE" }
Remove-Item $StagingDir -Recurse -Force

$pakFiles = & $RepakExe list $PakPath
$pakSizeMB = [math]::Round((Get-Item $PakPath).Length / 1MB, 2)
Write-Host "BUILD_SESSION6_PAK_PASS: pak=$PakPath files=$($pakFiles.Count) size_mb=$pakSizeMB"
