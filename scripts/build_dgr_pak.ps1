<#
.SYNOPSIS
  Unified build, static integrity check, cook, and .pak packager for DRG x Drunken Goddess Reflux.
  Runs scripts/check_dgr_integrity.py --stage N automatically before building/packaging.
#>
[CmdletBinding()]
param(
    [ValidateRange(1, 4)]
    [int]$Stage = 1,
    [string]$UE4Root = 'C:\Program Files\Epic Games\UE_4.27',
    [switch]$RebuildEditorModule,
    [switch]$SkipGenerate,
    [switch]$RebuildOverrides,
    [switch]$IncludeMedia,
    [string]$OutPak = ''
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

# 0. Mandatory deterministic static integrity check (PLAN.md §1.4)
Write-Host "=== Running check_dgr_integrity.py --stage $Stage ==="
& python (Join-Path $RepoRoot 'scripts\check_dgr_integrity.py') --stage $Stage
if ($LASTEXITCODE -ne 0) { throw "check_dgr_integrity.py --stage $Stage failed with exit code $LASTEXITCODE" }

# 1. Sync FSDSDKEditor.Build.cs and unified editor sources (removing obsolete legacy session commandlets)
$BuildCsPath = Join-Path $TemplateDir 'Source\FSDSDKEditor\FSDSDKEditor.Build.cs'
$BuildCsContent = @'
using UnrealBuildTool;

public class FSDSDKEditor : ModuleRules {
    public FSDSDKEditor(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        OptimizeCode = CodeOptimization.Never;
        bUseUnity = false;
        PrivateIncludePaths.Add(ModuleDirectory + "/Private");
        if (System.IO.Directory.Exists(ModuleDirectory + "/Private/k2")) {
            PrivateIncludePaths.Add(ModuleDirectory + "/Private/k2");
        }
        PrivateDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "AudioEditor", "BlueprintGraph", "Kismet", "KismetCompiler",
            "AssetTools", "AssetRegistry", "Json", "ImageWrapper", "RenderCore", "RHI",
            "FSD", "UMG", "UMGEditor", "Slate", "SlateCore", "Niagara", "InputCore"
        });
    }
}
'@
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
if (-not [System.IO.File]::Exists($BuildCsPath) -or
    [System.IO.File]::ReadAllText($BuildCsPath) -cne $BuildCsContent) {
    [System.IO.File]::WriteAllText($BuildCsPath, $BuildCsContent, $utf8NoBom)
}

$CmdSrcDir = Join-Path $RepoRoot 'scripts\editor'
$CmdDstDir = Join-Path $TemplateDir 'Source\FSDSDKEditor\Private'

foreach ($obsolete in @(
    'DGRBuildSession4Commandlet.h', 'DGRBuildSession4Commandlet.cpp',
    'DGRBuildSession5Commandlet.h', 'DGRBuildSession5Commandlet.cpp',
    'DGRBuildSession6Commandlet.h', 'DGRBuildSession6Commandlet.cpp',
    'DGRBuildSession7Commandlet.h', 'DGRBuildSession7Commandlet.cpp',
    'DGRBuildPassedOutManager.h', 'DGRBuildSession7Systems.h',
    'DGRBuildSession5Stubs.h', 'DGRBuildSession7Stubs.h'
)) {
    $obsPath = Join-Path $CmdDstDir $obsolete
    if (Test-Path $obsPath) { Remove-Item $obsPath -Force }
}

$expectedRelPaths = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
$treeTopologyChanged = $false
Get-ChildItem -Path $CmdSrcDir -File -Recurse | Where-Object { $_.Extension -in '.h', '.cpp' } | ForEach-Object {
    $relPath = $_.FullName.Substring($CmdSrcDir.Length).TrimStart('\', '/')
    [void]$expectedRelPaths.Add($relPath)
    $dstPath = Join-Path $CmdDstDir $relPath
    $dstParent = Split-Path -Parent $dstPath
    if (-not (Test-Path -LiteralPath $dstParent)) {
        New-Item -ItemType Directory -Force -Path $dstParent | Out-Null
    }
    $existed = Test-Path -LiteralPath $dstPath
    $sourceChanged = -not $existed
    if (-not $sourceChanged) {
        $sourceChanged = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash -ne
                         (Get-FileHash -LiteralPath $dstPath -Algorithm SHA256).Hash
    }
    if ($sourceChanged) {
        Copy-Item -LiteralPath $_.FullName -Destination $dstPath -Force
        # Restored/previously edited source can be older than its compiled object.
        # UBT must see changed contents as new input, regardless of the source timestamp.
        (Get-Item -LiteralPath $dstPath).LastWriteTime = Get-Date
        if (-not $existed) { $treeTopologyChanged = $true }
    }
}

# Prune stale synced files inside managed subdirs (k2/, tu/) that were deleted in scripts/editor/
foreach ($managedSub in @('k2', 'tu')) {
    $subDst = Join-Path $CmdDstDir $managedSub
    if (Test-Path -LiteralPath $subDst) {
        Get-ChildItem -Path $subDst -File -Recurse | Where-Object { $_.Extension -in '.h', '.cpp' } | ForEach-Object {
            $relPath = $_.FullName.Substring($CmdDstDir.Length).TrimStart('\', '/')
            if (-not $expectedRelPaths.Contains($relPath)) {
                Remove-Item -LiteralPath $_.FullName -Force
                $treeTopologyChanged = $true
            }
        }
    }
}
if ($treeTopologyChanged) {
    (Get-Item -LiteralPath $BuildCsPath).LastWriteTime = Get-Date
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
    Write-Host '=== Running DGRBuildMod commandlet ==='
    $GenLog = Join-Path $TemplateDir 'Saved\Logs\dgr_build_mod.log'
    & $UECmd $UProject -run=DGRBuildMod -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$GenLog"
    if ($LASTEXITCODE -ne 0) { throw "DGRBuildMod commandlet failed with exit code $LASTEXITCODE. See $GenLog" }
}

Write-Host '=== Cooking WindowsNoEditor ==='
$CookLog = Join-Path $TemplateDir 'Saved\Logs\dgr_cook_mod.log'
& $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookLog" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 Cook failed with exit code $LASTEXITCODE. See $CookLog" }

# Cook intentional native overrides outside /Game/DGR_Mod via -cooksinglepackagenorefs
$GameIniPath = Join-Path $TemplateDir 'Config\DefaultGame.ini'
$OrigGameIni = Get-Content $GameIniPath -Raw
try {
    $PatchedGameIni = $OrigGameIni `
        -replace '(?m)^\+DirectoriesToNeverCook=\(Path="/Game/GameElements"\)\r?\n?', '' `
        -replace '(?m)^\+DirectoriesToNeverCook=\(Path="/Game/Character"\)\r?\n?', ''
    [System.IO.File]::WriteAllText($GameIniPath, $PatchedGameIni, $utf8NoBom)

    $CookIntoxLog = Join-Path $TemplateDir 'Saved\Logs\dgr_cook_intox.log'
    & $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -cooksinglepackagenorefs -map=/Game/GameElements/Bar/BP_IntoxicationComponent -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookIntoxLog" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Cook of BP_IntoxicationComponent failed with exit code $LASTEXITCODE. See $CookIntoxLog" }

    $CookPassedOutLog = Join-Path $TemplateDir 'Saved\Logs\dgr_cook_passedout.log'
    & $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -cooksinglepackagenorefs -map=/Game/Character/States/BP_PassedOut -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookPassedOutLog" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Cook of BP_PassedOut failed with exit code $LASTEXITCODE. See $CookPassedOutLog" }
}
finally {
    [System.IO.File]::WriteAllText($GameIniPath, $OrigGameIni, $utf8NoBom)
}

$CookedRoot = Join-Path $TemplateDir 'Saved\Cooked\WindowsNoEditor\FSD\Content'
$CookedModDir = Join-Path $CookedRoot 'DGR_Mod'
$RequiredCookedMod = @(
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
    'Core\BPFL_DGR_Localization.uasset',
    'Core\BPFL_DGR_SoulCatalog.uasset',
    'Core\BP_DGR_SoulActor.uasset',
    'Core\BP_DGR_RabbitActor.uasset',
    'Core\BP_DGR_SoulAndRabbitManager.uasset',
    'Core\BP_DGR_DeckAndRules.uasset',
    'Core\BP_DGR_DrinkVFXController.uasset',
    'Core\BP_DGR_CoinFlipActor.uasset',
    'Core\BP_DGR_BattleCore.uasset',
    'Data\DA_DGR_SyncAlcohol.uasset',
    'Items\ITM_DGR_ShotGlass_Item.uasset',
    'UI\W_DGR_SubtitlesOverlay.uasset',
    'UI\W_DGR_BarMenuPanel.uasset',
    'UI\W_DGR_IronWillHUD.uasset',
    'UI\W_DGR_SurrenderHUD.uasset',
    'UI\W_DGR_SoulReplaceHUD.uasset',
    'UI\W_DGR_PlayerHUD.uasset',
    'UI\W_DGR_ScreenLeft.uasset',
    'UI\W_DGR_ScreenRight.uasset',
    'Media\Sprites\FamStand\T_FAM_STAND1_I_TYPEA.uasset',
    'Media\Sprites\FamStand\T_FAM_STAND2_I_TYPEA.uasset',
    'Art\Meshes\Props\SM_DGR_Prop_Lighter.uasset',
    'UI\HandChoice\T_DGR_HandObi_Normal_1W_L.uasset',
    'UI\HandChoice\T_DGR_HandObi_Coin.uasset',
    'UI\Common\T_DGR_UI_DialogueBox.uasset',
    'UI\Common\T_DGR_UI_Btn_Normal.uasset',
    'Animations\FP\1P_DGR_HoldShot_Montage.uasset',
    'Animations\FP\1P_DGR_ChoiceIdle_Both_Montage.uasset'
)
foreach ($rel in $RequiredCookedMod) {
    $u = Join-Path $CookedModDir $rel
    $e = [System.IO.Path]::ChangeExtension($u, '.uexp')
    if (-not (Test-Path $u) -or -not (Test-Path $e)) {
        throw "Cooked mod asset missing: $u"
    }
}

$CookedIntox = Join-Path $CookedRoot 'GameElements\Bar\BP_IntoxicationComponent.uasset'
$CookedIntoxExp = Join-Path $CookedRoot 'GameElements\Bar\BP_IntoxicationComponent.uexp'
if (-not (Test-Path $CookedIntox) -or -not (Test-Path $CookedIntoxExp)) {
    throw "Cooked BP_IntoxicationComponent missing: $CookedIntox"
}

$CookedPassedOut = Join-Path $CookedRoot 'Character\States\BP_PassedOut.uasset'
$CookedPassedOutExp = Join-Path $CookedRoot 'Character\States\BP_PassedOut.uexp'
if (-not (Test-Path $CookedPassedOut) -or -not (Test-Path $CookedPassedOutExp)) {
    throw "Cooked BP_PassedOut missing: $CookedPassedOut"
}

$OverridesDir = Join-Path $RepoRoot 'dist\overrides_lloyd'
if ($RebuildOverrides -or -not (Test-Path (Join-Path $OverridesDir 'FSD\Content\Character\Shouts\NewJan2021\Shout_TippingLloyd.uasset'))) {
    Write-Host '=== Building Lloyd data-only overrides ==='
    & python (Join-Path $RepoRoot 'scripts\session4\build_lloyd_overrides.py') --out-dir $OverridesDir
    if ($LASTEXITCODE -ne 0) { throw "build_lloyd_overrides.py failed with exit code $LASTEXITCODE" }
}

$DistDir = Join-Path $RepoRoot 'dist'
$StagingDir = Join-Path $DistDir "staging_stage$Stage"
$PakPath = if ($OutPak) { $OutPak } else { Join-Path $DistDir "DGR_Mod_Stage${Stage}_P.pak" }

if (Test-Path $StagingDir) { Remove-Item $StagingDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $StagingDir 'FSD\Content\DGR_Mod') | Out-Null

# Stage cooked mod files (never include K2Tests!)
if ($IncludeMedia) {
    Copy-Item (Join-Path $CookedModDir '*') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Recurse -Force
    $k2TestStage = Join-Path $StagingDir 'FSD\Content\DGR_Mod\K2Tests'
    if (Test-Path -LiteralPath $k2TestStage) { Remove-Item -LiteralPath $k2TestStage -Recurse -Force }
} else {
    Copy-Item (Join-Path $CookedModDir 'InitSpacerig.uasset') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Force
    Copy-Item (Join-Path $CookedModDir 'InitSpacerig.uexp') (Join-Path $StagingDir 'FSD\Content\DGR_Mod') -Force
    foreach ($sub in @('Core', 'Items', 'UI', 'Art', 'Animations', 'Data', 'Media\Materials', 'Media\Sprites\Mouth', 'Media\Sprites\FamStand')) {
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
        Get-ChildItem $voiceSrc -Filter 'SW_DGR_BATTLE_TRICK_COOLDOWN_*' | Copy-Item -Destination $voiceDst -Force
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

# Stage intentional native overrides: BP_IntoxicationComponent & BP_PassedOut (NEVER stage stubs!)
$IntoxStageDir = Join-Path $StagingDir 'FSD\Content\GameElements\Bar'
New-Item -ItemType Directory -Force -Path $IntoxStageDir | Out-Null
Copy-Item $CookedIntox $IntoxStageDir -Force
Copy-Item $CookedIntoxExp $IntoxStageDir -Force

$PassedOutStageDir = Join-Path $StagingDir 'FSD\Content\Character\States'
New-Item -ItemType Directory -Force -Path $PassedOutStageDir | Out-Null
Copy-Item $CookedPassedOut $PassedOutStageDir -Force
Copy-Item $CookedPassedOutExp $PassedOutStageDir -Force

# Stage AssetRegistry.bin with InitSpacerig_C registration (PLAN.md §1.4)
$AssetRegistryPath = Join-Path $TemplateDir 'Saved\Cooked\WindowsNoEditor\FSD\AssetRegistry.bin'
if (-not (Test-Path $AssetRegistryPath)) {
    throw "Cooked AssetRegistry.bin missing: $AssetRegistryPath"
}
$arBytes = [System.IO.File]::ReadAllBytes($AssetRegistryPath)
$arAscii = [System.Text.Encoding]::ASCII.GetString($arBytes)
if (-not $arAscii.Contains('InitSpacerig_C')) {
    throw "Cooked AssetRegistry.bin does not contain InitSpacerig_C: $AssetRegistryPath"
}
Copy-Item $AssetRegistryPath (Join-Path $StagingDir 'FSD\AssetRegistry.bin') -Force

# Stage 25 Lloyd data-only overrides
Copy-Item (Join-Path $OverridesDir 'FSD') $StagingDir -Recurse -Force

Write-Host "=== Packaging $PakPath via repak ==="
if (Test-Path $PakPath) { Remove-Item $PakPath -Force }
& $RepakExe pack --version V11 --compression Zlib --mount-point '../../../' $StagingDir $PakPath
if ($LASTEXITCODE -ne 0) { throw "repak pack failed with exit code $LASTEXITCODE" }
Remove-Item $StagingDir -Recurse -Force

Write-Host "=== Running post-pack check_dgr_integrity.py --stage $Stage --pak $PakPath ==="
& python (Join-Path $RepoRoot 'scripts\check_dgr_integrity.py') --stage $Stage --pak $PakPath
if ($LASTEXITCODE -ne 0) { throw "Post-pack check_dgr_integrity.py failed with exit code $LASTEXITCODE" }

$pakFiles = & $RepakExe list $PakPath
$pakSizeMB = [math]::Round((Get-Item $PakPath).Length / 1MB, 2)
Write-Host "BUILD_DGR_PAK_PASS: stage=$Stage pak=$PakPath files=$($pakFiles.Count) size_mb=$pakSizeMB include_media=$($IncludeMedia.IsPresent)"
