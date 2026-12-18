<#
.SYNOPSIS
  Read-only verification of all Pre-session 1 deliverables (UE 4.27.2, FSD-Template 1.40, repak, UAssetGUI,
  Git repository + .gitignore, cooked InitSpacerig_C, packaged DGR_InitSmoke_P.pak, and Space Rig run log).
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$failures = @()

function Check-Condition([bool]$Cond, [string]$Label) {
    if ($Cond) {
        Write-Host "[PASS] $Label"
    } else {
        Write-Host "[FAIL] $Label"
        $script:failures += $Label
    }
}

# 1. UE 4.27.2 installation
$ueCmd = 'C:\Program Files\Epic Games\UE_4.27\Engine\Binaries\Win64\UE4Editor-Cmd.exe'
$unrealPak = 'C:\Program Files\Epic Games\UE_4.27\Engine\Binaries\Win64\UnrealPak.exe'
Check-Condition (Test-Path $ueCmd) "UE 4.27.2 UE4Editor-Cmd.exe present"
Check-Condition (Test-Path $unrealPak) "UE 4.27.2 UnrealPak.exe present"

# 2. FSD-Template 1.40
$uproj = Join-Path $RepoRoot 'FSD-Template\FSD.uproject'
$simpleUgc = Join-Path $RepoRoot 'FSD-Template\Plugins\SimpleUGC\SimpleUGC.uplugin'
$intoxH = Join-Path $RepoRoot 'FSD-Template\Source\FSD\Public\CharacterIntoxicationComponent.h'
$passedOutH = Join-Path $RepoRoot 'FSD-Template\Source\FSD\Public\PassedOutStateComponent.h'
Check-Condition (Test-Path $uproj) "FSD-Template FSD.uproject present"
Check-Condition (Test-Path $simpleUgc) "FSD-Template SimpleUGC plugin present"
Check-Condition ((Test-Path $intoxH) -and (Test-Path $passedOutH)) "FSD-Template key DRG 1.40 headers present"

# 3. Tools: repak & UAssetGUI
$repak = Join-Path $RepoRoot 'tools\repak\repak.exe'
$uag = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
Check-Condition (Test-Path $repak) "repak.exe present"
Check-Condition (Test-Path $uag) "UAssetGUI.exe present"
if (Test-Path $repak) {
    $rVer = & $repak --version 2>&1
    Check-Condition ($LASTEXITCODE -eq 0 -and ($rVer -match 'repak')) "repak --version OK ($rVer)"
}

# 4. Git repository & .gitignore
Check-Condition (Test-Path (Join-Path $RepoRoot '.git')) "Git repository initialized"
$gitignore = Get-Content (Join-Path $RepoRoot '.gitignore') -Raw
foreach ($pat in @('drg_extracted/', 'extracted/', 'tools/', 'Saved/', 'Intermediate/', '*.pak')) {
    Check-Condition ($gitignore.Contains($pat)) ".gitignore excludes $pat"
}

# 5. Cook log & smoke commandlet log (0 errors)
$cookLog = Join-Path $RepoRoot 'FSD-Template\Saved\Logs\dgr_cook.log'
$smokeLog = Join-Path $RepoRoot 'FSD-Template\Saved\Logs\dgr_init_smoke.log'
Check-Condition (Test-Path $cookLog) "UE 4.27.2 cook log exists"
if (Test-Path $cookLog) {
    $cookTxt = Get-Content $cookLog -Raw
    Check-Condition ($cookTxt -match 'Success - 0 error\(s\)') "UE 4.27.2 cook succeeded with 0 errors"
}
Check-Condition (Test-Path $smokeLog) "DGRInitSmoke commandlet log exists"
if (Test-Path $smokeLog) {
    $smokeTxt = Get-Content $smokeLog -Raw
    Check-Condition ($smokeTxt -match 'DGR_INIT_SMOKE_PASS:.*InitSpacerig_C errors=0 warnings=0') "InitSpacerig_C compiled with 0 errors and 0 warnings"
}

# 6. Packaged .pak integrity
$pakPath = Join-Path $RepoRoot 'dist\DGR_InitSmoke_P.pak'
Check-Condition (Test-Path $pakPath) "dist/DGR_InitSmoke_P.pak exists"
if ((Test-Path $pakPath) -and (Test-Path $repak)) {
    $pakInfo = (& $repak info $pakPath) -join "`n"
    $pakList = & $repak list $pakPath
    Check-Condition ($pakInfo -match 'mount point: \.\./\.\./\.\./' -and $pakInfo -match 'version: V11') "Pak format V11 with mount point ../../../"
    Check-Condition (($pakList -contains 'FSD/Content/DGR_Mod/InitSpacerig.uasset') -and ($pakList -contains 'FSD/Content/DGR_Mod/InitSpacerig.uexp')) "Pak contains cooked InitSpacerig.uasset and .uexp"
}

# 7. Real DRG client Space Rig smoke log (must be generated from current DGR_InitSmoke_P.pak)
$drgLog = Join-Path $RepoRoot 'dist\drg_smoke_test.log'
Check-Condition (Test-Path $drgLog) "Real DRG client run log (dist/drg_smoke_test.log) exists"
if ((Test-Path $drgLog) -and (Test-Path $pakPath)) {
    $pakTime = (Get-Item $pakPath).LastWriteTimeUtc
    $logTime = (Get-Item $drgLog).LastWriteTimeUtc
    Check-Condition ($logTime -ge $pakTime) "DRG smoke log timestamp ($($logTime.ToString('s'))) >= current pak timestamp ($($pakTime.ToString('s')))"
}
if (Test-Path $drgLog) {
    $drgTxt = Get-Content $drgLog -Raw
    Check-Condition ($drgTxt -match 'World=World /Game/Maps/SpaceRig/LVL_SpaceRig\.LVL_SpaceRig') "DRG loaded LVL_SpaceRig.umap"
    Check-Condition ($drgTxt.Contains('[DGR_MOD] InitSpacerig_C spawned in SpaceRig!')) "InitSpacerig_C logged diagnostic message in Space Rig"
    Check-Condition ($drgTxt -match 'PostDelay4s InitSpacerig_C count=1') "InitSpacerig_C actor persisted in Space Rig"
    Check-Condition ($drgTxt -match 'PostDelay4s BP_SpaceRig_Bartender_C count=1') "Vanilla Abyss Bar (BP_SpaceRig_Bartender_C) intact"
}

if ($failures.Count -gt 0) {
    Write-Error ("SESSION 1 CHECK FAILED ({0} failures): {1}" -f $failures.Count, ($failures -join '; '))
    exit 1
}
Write-Host "SESSION_1_ENV_CHECK_PASS: All checks passed."
exit 0
