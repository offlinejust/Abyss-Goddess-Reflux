<#
.SYNOPSIS
  Read-only verification of all Pre-Session 2 deliverables (SPEC.md §9.1 & PLAN.md):
  Blender source scripts/.blend, 26 FBX exports (10 meshes + 2 shot-glass liquid anims + 2 dwarf rigs + 12 1P/3P gestures),
  22 Blender preview renders + 17 shaded UE 4.27.2 D3D11 preview renders (meshes, rigs, and animations),
  UE 4.27.2 imported .uassets, bUsedWithSkeletalMesh, 0 FBX IMPORT TRANSFORM ERRORs,
  exact bounds/UVs/collisions/skeletons/montages in dgr_session2_import_report.json, and 0-error cook log.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$failures = @()

Add-Type -AssemblyName System.Drawing

function Check-Condition([bool]$Cond, [string]$Label) {
    if ($Cond) {
        Write-Host "[PASS] $Label"
    } else {
        Write-Host "[FAIL] $Label"
        $script:failures += $Label
    }
}

function Test-ImageNonEmpty([string]$Path) {
    if (-not (Test-Path $Path)) { return $false }
    if ((Get-Item $Path).Length -le 5000) { return $false }
    $bmp = [System.Drawing.Bitmap]::FromFile($Path)
    try {
        $minL = 255; $maxL = 0
        $stepX = [Math]::Max(1, [int]($bmp.Width / 24))
        $stepY = [Math]::Max(1, [int]($bmp.Height / 24))
        for ($x = 0; $x -lt $bmp.Width; $x += $stepX) {
            for ($y = 0; $y -lt $bmp.Height; $y += $stepY) {
                $c = $bmp.GetPixel($x, $y)
                $lum = [int](0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B)
                if ($lum -lt $minL) { $minL = $lum }
                if ($lum -gt $maxL) { $maxL = $lum }
            }
        }
        return (($maxL - $minL) -ge 25)
    } finally {
        $bmp.Dispose()
    }
}

# 1. Blender source scripts & .blend files
foreach ($rel in @(
    'assets_src\blender\build_dgr_meshes.py',
    'assets_src\blender\build_dgr_animations.py',
    'assets_src\blender\dgr_meshes.blend',
    'assets_src\blender\dgr_gestures_1p.blend',
    'assets_src\blender\dgr_gestures_3p.blend'
)) {
    $p = Join-Path $RepoRoot $rel
    Check-Condition ((Test-Path $p) -and ((Get-Item $p).Length -gt 0)) "Blender source exists: $rel"
}

# 2. Mesh & ShotGlass animation FBXs (12 files)
foreach ($fbx in @(
    'SM_DGR_ShotGlass.fbx',
    'SK_DGR_ShotGlass.fbx',
    'ANIM_DGR_ShotGlass_Drink.fbx',
    'ANIM_DGR_ShotGlass_Fill.fbx',
    'SM_DGR_Tray.fbx',
    'SM_DGR_Coin.fbx',
    'SM_DGR_BarCounter_Base.fbx',
    'SM_DGR_BarCounter_Lid.fbx',
    'SM_DGR_BeerTaps.fbx',
    'SM_DGR_BeerTaps_MugNozzles.fbx',
    'SM_DGR_BeerTaps_ShotNozzles.fbx',
    'SM_DGR_ScreenFrame.fbx'
)) {
    $p = Join-Path $RepoRoot "assets_src\fbx\meshes\$fbx"
    Check-Condition ((Test-Path $p) -and ((Get-Item $p).Length -gt 0)) "Mesh/ShotAnim FBX exists: $fbx"
}

# 3. Dwarf rig & 6 paired 1P/3P gesture FBXs (14 files)
$gestures = @('AM_DGR_Check', 'AM_DGR_CoolOff', 'AM_DGR_Blessing', 'AM_DGR_Bell', 'AM_DGR_CoinFlip', 'AM_DGR_PukeyKiss')
foreach ($rig in @('1P', '3P')) {
    $rp = Join-Path $RepoRoot "assets_src\fbx\animations\SK_${rig}_Dwarf_Rig.fbx"
    Check-Condition ((Test-Path $rp) -and ((Get-Item $rp).Length -gt 0)) "Reference rig FBX exists: SK_${rig}_Dwarf_Rig.fbx"
    foreach ($g in $gestures) {
        $ap = Join-Path $RepoRoot "assets_src\fbx\animations\${rig}_${g}.fbx"
        Check-Condition ((Test-Path $ap) -and ((Get-Item $ap).Length -gt 0)) "Gesture FBX exists: ${rig}_${g}.fbx"
    }
}

# 4. Preview renders: Blender (meshes + shot drain + 1P/3P gestures) & UE 4.27.2 D3D11 (meshes + rigs + anims)
$blenderMeshPrevs = @(
    'SM_DGR_ShotGlass.png', 'SK_DGR_ShotGlass_Drink_Full.png', 'SK_DGR_ShotGlass_Drink_Half.png',
    'SK_DGR_ShotGlass_Drink_Empty.png', 'SM_DGR_Tray.png', 'SM_DGR_Coin_Heaven.png',
    'SM_DGR_Coin_Hell.png', 'SM_DGR_BeerTaps.png', 'SM_DGR_ScreenFrame.png', 'DGR_BarCounter_Assembled_SideB.png'
)
foreach ($png in $blenderMeshPrevs) {
    $p = Join-Path $RepoRoot "assets_src\previews\meshes\$png"
    Check-Condition (Test-ImageNonEmpty $p) "Blender mesh preview non-empty: $png"
}
foreach ($rig in @('1P', '3P')) {
    foreach ($g in $gestures) {
        $p = Join-Path $RepoRoot "assets_src\previews\animations\${rig}_${g}_peak.png"
        Check-Condition (Test-ImageNonEmpty $p) "Blender gesture preview non-empty: ${rig}_${g}_peak.png"
    }
}
$ue4Prevs = @(
    'SM_DGR_ShotGlass_ue4.png', 'SK_DGR_ShotGlass_ue4.png', 'SM_DGR_Tray_ue4.png', 'SM_DGR_Coin_ue4.png',
    'SM_DGR_BarCounter_Base_ue4.png', 'SM_DGR_BarCounter_Lid_ue4.png', 'SM_DGR_BeerTaps_ue4.png',
    'SM_DGR_BeerTaps_MugNozzles_ue4.png', 'SM_DGR_BeerTaps_ShotNozzles_ue4.png',
    'SM_DGR_ScreenFrame_ue4.png', 'SK_1P_Dwarf_Rig_ue4.png', 'SK_3P_Dwarf_Rig_ue4.png',
    'ANIM_DGR_ShotGlass_Drink_ue4.png', '1P_AM_DGR_Blessing_ue4.png', '1P_AM_DGR_CoinFlip_ue4.png',
    '3P_AM_DGR_Blessing_ue4.png', '3P_AM_DGR_CoinFlip_ue4.png'
)
foreach ($png in $ue4Prevs) {
    $p = Join-Path $RepoRoot "assets_src\previews\ue4\$png"
    Check-Condition (Test-ImageNonEmpty $p) "UE 4.27.2 shaded D3D11 preview non-empty: $png"
}

# 5. UE 4.27.2 imported .uassets (Meshes, Materials, Skeletons, Animations, Montages)
$uassetChecks = @(
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_ShotGlass.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SK_DGR_ShotGlass.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SK_DGR_ShotGlass_Skeleton.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_Tray.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_Coin.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BarCounter_Base.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BarCounter_Lid.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps_MugNozzles.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps_ShotNozzles.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_ScreenFrame.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Materials\M_DGR_ShotGlass_Glass.uasset',
    'FSD-Template\Content\DGR_Mod\Art\Materials\M_DGR_ShotGlass_Liquid.uasset',
    'FSD-Template\Content\DGR_Mod\Animations\ShotGlass\ANIM_DGR_ShotGlass_Drink.uasset',
    'FSD-Template\Content\DGR_Mod\Animations\ShotGlass\ANIM_DGR_ShotGlass_Fill.uasset',
    'FSD-Template\Content\CharacterStructure\Rig\1P_Dwarf_Rig_Skeleton.uasset',
    'FSD-Template\Content\CharacterStructure\Rig\3P_Dwarf_Rig_Skeleton.uasset'
)
foreach ($rel in $uassetChecks) {
    $p = Join-Path $RepoRoot $rel
    Check-Condition (Test-Path $p) "UE 4.27.2 asset exists: $rel"
}
foreach ($g in $gestures) {
    Check-Condition (Test-Path (Join-Path $RepoRoot "FSD-Template\Content\DGR_Mod\Animations\FP\1P_${g}.uasset")) "UE4 FP anim exists: 1P_${g}"
    Check-Condition (Test-Path (Join-Path $RepoRoot "FSD-Template\Content\DGR_Mod\Animations\FP\1P_${g}_Montage.uasset")) "UE4 FP montage exists: 1P_${g}_Montage"
    Check-Condition (Test-Path (Join-Path $RepoRoot "FSD-Template\Content\DGR_Mod\Animations\TP\3P_${g}.uasset")) "UE4 TP anim exists: 3P_${g}"
    Check-Condition (Test-Path (Join-Path $RepoRoot "FSD-Template\Content\DGR_Mod\Animations\TP\3P_${g}_Montage.uasset")) "UE4 TP montage exists: 3P_${g}_Montage"
}

# 6. UE 4.27.2 Import Report JSON & Import Log invariants
$reportPath = Join-Path $RepoRoot 'FSD-Template\Saved\Logs\dgr_session2_import_report.json'
Check-Condition (Test-Path $reportPath) "UE 4.27.2 import report JSON exists"
if (Test-Path $reportPath) {
    $rep = Get-Content $reportPath -Raw | ConvertFrom-Json
    Check-Condition ($rep.error_count -eq 0) "UE4 import report error_count == 0"
    Check-Condition ($rep.shotglass_glass_skeletal_usage -eq $true) "M_DGR_ShotGlass_Glass has bUsedWithSkeletalMesh = true"
    Check-Condition ($rep.shotglass_liquid_skeletal_usage -eq $true) "M_DGR_ShotGlass_Liquid has bUsedWithSkeletalMesh = true"
    Check-Condition ($rep.static_meshes.Count -eq 9) "UE4 imported 9 StaticMeshes (including modular BeerTaps Mug/Shot nozzles)"
    Check-Condition ($rep.skeletal_meshes.Count -eq 3) "UE4 imported 3 SkeletalMeshes (SK_DGR_ShotGlass + 1P + 3P)"
    Check-Condition ($rep.animations.Count -eq 14) "UE4 imported 14 AnimSequences (2 ShotGlass + 6 FP + 6 TP)"

    foreach ($sm in $rep.static_meshes) {
        Check-Condition ($sm.uv_channels -ge 1 -and $sm.collision_convex -ge 1 -and $sm.materials -ge 2) "SM $($sm.name): UV=$($sm.uv_channels) col=$($sm.collision_convex) mats=$($sm.materials)"
    }

    $shot = $rep.static_meshes | Where-Object { $_.name -eq 'SM_DGR_ShotGlass' }
    Check-Condition ([Math]::Abs($shot.size_x_uu - 6.0) -le 0.5 -and [Math]::Abs($shot.size_z_uu - 8.0) -le 0.5) "SM_DGR_ShotGlass size ~ 6x6x8 uu ($([Math]::Round($shot.size_x_uu,2))x$([Math]::Round($shot.size_y_uu,2))x$([Math]::Round($shot.size_z_uu,2)))"

    $bar = $rep.static_meshes | Where-Object { $_.name -eq 'SM_DGR_BarCounter_Base' }
    Check-Condition ([Math]::Abs($bar.size_x_uu - 257.3) -le 0.2 -and [Math]::Abs($bar.size_y_uu - 88.1) -le 0.2 -and [Math]::Abs($bar.size_z_uu - 86.7) -le 0.2) "SM_DGR_BarCounter_Base exact SM_Bar_2 envelope 257.3x88.1x86.7 uu"

    $scr = $rep.static_meshes | Where-Object { $_.name -eq 'SM_DGR_ScreenFrame' }
    Check-Condition ($scr.size_x_uu -le 36.0 -and $scr.size_y_uu -le 12.0 -and $scr.size_z_uu -le 48.0) "SM_DGR_ScreenFrame fits cleanly inside 22x42x52.7 uu counter side slot ($([Math]::Round($scr.size_x_uu,1))x$([Math]::Round($scr.size_y_uu,1))x$([Math]::Round($scr.size_z_uu,1)) uu)"

    $skShot = $rep.skeletal_meshes | Where-Object { $_.name -eq 'SK_DGR_ShotGlass' }
    Check-Condition ($skShot.bones -eq 2 -and $skShot.materials -eq 2) "SK_DGR_ShotGlass has clean 2-bone liquid rig (bones=$($skShot.bones), mats=$($skShot.materials))"
    Check-Condition ($skShot.box_min_z_uu -le -7.5 -and $skShot.box_max_z_uu -le 0.5 -and $skShot.root_quat_abs_w -ge 0.9999) "SK_DGR_ShotGlass oriented along -Z for Dwarf_HandR_AttachSocket (Z=[$([Math]::Round($skShot.box_min_z_uu,2))..$([Math]::Round($skShot.box_max_z_uu,2))], rootW=$([Math]::Round($skShot.root_quat_abs_w,4)))"

    $sk1p = $rep.skeletal_meshes | Where-Object { $_.name -eq 'SK_1P_Dwarf_Rig' }
    $sk3p = $rep.skeletal_meshes | Where-Object { $_.name -eq 'SK_3P_Dwarf_Rig' }
    Check-Condition ($sk1p.bones -eq 61 -and $sk1p.root_bone -eq 'Dwarf_RootBone' -and $sk1p.skeleton -match '1P_Dwarf_Rig_Skeleton') "1P_Dwarf_Rig_Skeleton exact 61 bones, root Dwarf_RootBone"
    Check-Condition ($sk3p.bones -eq 83 -and $sk3p.root_bone -eq 'Dwarf_RootBone' -and $sk3p.skeleton -match '3P_Dwarf_Rig_Skeleton') "3P_Dwarf_Rig_Skeleton exact 83 core bones, root Dwarf_RootBone"
    Check-Condition ($rep.bone_pose_parity_1p.checked_bones -eq 61 -and $rep.bone_pose_parity_1p.mismatched_bones -eq 0) "1P_Dwarf_Rig_Skeleton FinalRefBonePose 100% vanilla parity (checked=$($rep.bone_pose_parity_1p.checked_bones), mismatched=$($rep.bone_pose_parity_1p.mismatched_bones), maxPosErr=$([Math]::Round($rep.bone_pose_parity_1p.max_pos_err_uu,4)), minQDot=$([Math]::Round($rep.bone_pose_parity_1p.min_quat_dot,6)))"
    Check-Condition ($rep.bone_pose_parity_3p.checked_bones -eq 83 -and $rep.bone_pose_parity_3p.mismatched_bones -eq 0) "3P_Dwarf_Rig_Skeleton FinalRefBonePose 100% vanilla parity (checked=$($rep.bone_pose_parity_3p.checked_bones), mismatched=$($rep.bone_pose_parity_3p.mismatched_bones), maxPosErr=$([Math]::Round($rep.bone_pose_parity_3p.max_pos_err_uu,4)), minQDot=$([Math]::Round($rep.bone_pose_parity_3p.min_quat_dot,6)))"
}

# 6b. Timestamp freshness: every imported .uasset must be >= its source .fbx
$fbxToUasset = @(
    @('assets_src\fbx\meshes\SM_DGR_ShotGlass.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_ShotGlass.uasset'),
    @('assets_src\fbx\meshes\SK_DGR_ShotGlass.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SK_DGR_ShotGlass.uasset'),
    @('assets_src\fbx\meshes\ANIM_DGR_ShotGlass_Drink.fbx', 'FSD-Template\Content\DGR_Mod\Animations\ShotGlass\ANIM_DGR_ShotGlass_Drink.uasset'),
    @('assets_src\fbx\meshes\ANIM_DGR_ShotGlass_Fill.fbx', 'FSD-Template\Content\DGR_Mod\Animations\ShotGlass\ANIM_DGR_ShotGlass_Fill.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_Tray.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_Tray.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_Coin.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_Coin.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_BarCounter_Base.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BarCounter_Base.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_BarCounter_Lid.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BarCounter_Lid.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_BeerTaps.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_BeerTaps_MugNozzles.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps_MugNozzles.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_BeerTaps_ShotNozzles.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_BeerTaps_ShotNozzles.uasset'),
    @('assets_src\fbx\meshes\SM_DGR_ScreenFrame.fbx', 'FSD-Template\Content\DGR_Mod\Art\Meshes\SM_DGR_ScreenFrame.uasset'),
    @('assets_src\fbx\animations\SK_1P_Dwarf_Rig.fbx', 'FSD-Template\Content\CharacterStructure\Rig\1P_Dwarf_Rig_Skeleton.uasset'),
    @('assets_src\fbx\animations\SK_3P_Dwarf_Rig.fbx', 'FSD-Template\Content\CharacterStructure\Rig\3P_Dwarf_Rig_Skeleton.uasset')
)
foreach ($g in $gestures) {
    $fbxToUasset += ,@("assets_src\fbx\animations\1P_${g}.fbx", "FSD-Template\Content\DGR_Mod\Animations\FP\1P_${g}.uasset")
    $fbxToUasset += ,@("assets_src\fbx\animations\3P_${g}.fbx", "FSD-Template\Content\DGR_Mod\Animations\TP\3P_${g}.uasset")
}
$staleCount = 0
foreach ($pair in $fbxToUasset) {
    $fp = Join-Path $RepoRoot $pair[0]
    $up = Join-Path $RepoRoot $pair[1]
    if ((Test-Path $fp) -and (Test-Path $up)) {
        if ((Get-Item $up).LastWriteTimeUtc -lt (Get-Item $fp).LastWriteTimeUtc) {
            $staleCount++
            Write-Host "  [STALE] $($pair[1]) older than $($pair[0])"
        }
    }
}
Check-Condition ($staleCount -eq 0) "All 26 imported .uassets are up-to-date (>= source .fbx timestamps, stale=$staleCount)"

$importLog = Join-Path $RepoRoot 'FSD-Template\Saved\Logs\dgr_session2_import.log'
Check-Condition (Test-Path $importLog) "UE 4.27.2 Session 2 import log exists"
if (Test-Path $importLog) {
    $iteCount = (Select-String -Path $importLog -Pattern 'IMPORT TRANSFORM ERROR').Count
    Check-Condition ($iteCount -eq 0) "Zero FBX IMPORT TRANSFORM ERROR warnings in UE4 import log (count=$iteCount)"
}

# 7. UE 4.27.2 Cook Log (0 errors)
$cookLog = Join-Path $RepoRoot 'FSD-Template\Saved\Logs\dgr_session2_cook.log'
Check-Condition (Test-Path $cookLog) "UE 4.27.2 Session 2 cook log exists"
if (Test-Path $cookLog) {
    $cookTxt = Get-Content $cookLog -Raw
    Check-Condition ($cookTxt -match 'Success - 0 error\(s\)') "UE 4.27.2 Session 2 cook succeeded with 0 errors"
}

if ($failures.Count -gt 0) {
    Write-Error ("SESSION 2 CHECK FAILED ({0} failures): {1}" -f $failures.Count, ($failures -join '; '))
    exit 1
}
Write-Host "SESSION_2_ASSETS_CHECK_PASS: All checks passed."
exit 0
