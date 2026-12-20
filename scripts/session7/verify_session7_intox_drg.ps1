<#
.SYNOPSIS
  Real DRG client verification for Session 7 v0.14.0 (BP_IntoxicationComponent + DA_DGR_SyncAlcohol):
  - Zero leaked vanilla stubs in DGR_Session7_P.pak
  - UAssetGUI cooked metadata verification of all 13 vanilla functions, FUNC_Const on GetAlcoholPct,
    all 17 vanilla member properties + RepNotify bAtDGRCounter & DGR properties
  - Real DRG client (-nohmd -disablemodding) via MINT CLI + UE4SS:
    * Exact DGR<->DRG integer sync & 99% non-bust boundary invariant
    * Atomic drop without ReceiveDrunkEnd flicker
    * Counter mode: 0.25x Yaw/Pitch sway damping, IgnoreMovement=true, shout suppression (>1.0),
      natural sobering freeze via OnIntoxicationChanged while allowing legitimate DGR sync drops
    * Variant A regular bar beer scaling by DGRPlayerAlcoholMax (15/30 = 0.5x) & vanilla Leaf Lover's Special (-100)
    * Non-combat AlcoholMax reduction clamping (Floor(0.99 * NewMax), <= 99%)
    * SeatController integration (SeatPlayerAtCounter <-> UnseatCurrentPlayer)
  - 0 crashes, clean SHA256-verified mods_P.pak restoration.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session7_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session7_intox.log'

if (-not (Test-Path $PakPath)) { throw "Session 7 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session7_intox_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object {
    $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender|Curve_Intoxication|PP_Drunken|LIB_Intoxication|Shout_BarBeingDrunk_RandomShouts'
}
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }

foreach ($req in @(
    'FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uasset',
    'FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uexp',
    'FSD/Content/DGR_Mod/Data/DA_DGR_SyncAlcohol.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_SeatController.uasset'
)) {
    if ($pakList -notcontains $req) { throw "Required asset missing from pak: $req" }
}

# Verify cooked BP_IntoxicationComponent metadata via UAssetGUI
$MetaTmp = Join-Path $env:TEMP ("dgr_s7_intox_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/GameElements/Bar/BP_IntoxicationComponent.*" -o $MetaTmp $PakPath | Out-Null
    $u = Join-Path $MetaTmp 'FSD\Content\GameElements\Bar\BP_IntoxicationComponent.uasset'
    $j = Join-Path $MetaTmp 'BP_IntoxicationComponent.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $d = Get-Content $j -Raw | ConvertFrom-Json

    $exportNames = @($d.Exports | ForEach-Object { $_.ObjectName })
    $requiredFuncs = @(
        'ExecuteUbergraph_BP_IntoxicationComponent',
        'ReceiveDrunkBegin',
        'ReceiveDrunkEnd',
        'Lerp Post Process Strength',
        'ReceivePassOutDrunk',
        'ReceiveDrunkTick',
        'Pop Effects',
        'Push Effects',
        'Lerp Movement Stength',
        'GetAlcoholPct',
        'SetPostProcessStrength',
        'MyLerp',
        'ToPercentStr',
        'OnRep_bAtDGRCounter',
        'SetDGRCounterMode',
        'SyncDGRAlcohol',
        'CalcSyncedCurrentAlcohol',
        'ClampNonCombatAlcoholReduction'
    )
    foreach ($fn in $requiredFuncs) {
        if ($exportNames -notcontains $fn) {
            throw "BP_IntoxicationComponent missing required function: $fn"
        }
    }

    $getAlcExp = $d.Exports | Where-Object { $_.ObjectName -eq 'GetAlcoholPct' } | Select-Object -First 1
    if (-not $getAlcExp -or ([string]$getAlcExp.FunctionFlags -notmatch 'FUNC_Const')) {
        throw "BP_IntoxicationComponent::GetAlcoholPct missing FUNC_Const flag (flags=$($getAlcExp.FunctionFlags))"
    }

    $allProps = @{}
    foreach ($exp in $d.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) {
                $allProps[$p.Name] = $p
            }
        }
    }
    foreach ($vp in @(
        'Seed', 'DrunkEffectCoolDown', 'DrunkenMovementNoiseStrength', 'DrunkenYawNoiseStrength',
        'DrunkenPitchNoiseStrength', 'IgnoreMovement', 'IgnoreYaw', 'IgnorePitch', 'DrunkenEffect',
        'EffectID', 'IntoxicationVisualStrength', 'IntoxicationMovementStrength', 'DrunkenShoutCoolDown',
        'ShoutCooldownMax', 'ShoutCooldownMin', 'BeginShoutIntoxicationLimit', 'DrunkEffectPushed',
        'bIsDGRSyncInProgress', 'bUseDGRSyncOverride', 'OverrideNextAlcoholPct',
        'bAtDGRCounter', 'DGRPlayerAlcoholMax', 'DGRLastKnownPct', 'DGRSyncDrinkAsset'
    )) {
        if (-not $allProps.ContainsKey($vp)) {
            throw "BP_IntoxicationComponent missing property: $vp"
        }
    }
    $atC = $allProps['bAtDGRCounter']
    if (([string]$atC.PropertyFlags -notmatch 'CPF_Net') -or ([string]$atC.PropertyFlags -notmatch 'CPF_RepNotify') -or ($atC.RepNotifyFunc -ne 'OnRep_bAtDGRCounter')) {
        throw "bAtDGRCounter RepNotify metadata invalid: flags=$($atC.PropertyFlags) rep=$($atC.RepNotifyFunc)"
    }
    $alcM = $allProps['DGRPlayerAlcoholMax']
    if ([string]$alcM.PropertyFlags -notmatch 'CPF_Net') {
        throw "DGRPlayerAlcoholMax missing CPF_Net: flags=$($alcM.PropertyFlags)"
    }
    Write-Host 'Verified BP_IntoxicationComponent cooked metadata (13 vanilla funcs + FUNC_Const + 17 vanilla props + RepNotify bAtDGRCounter, 0 leaked stubs).'
}
finally {
    if (Test-Path $MetaTmp) { Remove-Item $MetaTmp -Recurse -Force -ErrorAction SilentlyContinue }
}

$DstDwmapi = Join-Path $BinDir 'dwmapi.dll'
$DstUe4ss = Join-Path $BinDir 'ue4ss'
$DstSteamAppId = Join-Path $BinDir 'steam_appid.txt'
$HadSteamAppId = Test-Path $DstSteamAppId
if (Test-Path $DstDwmapi) { throw "Refusing to overwrite existing $DstDwmapi" }

$BackupPak = Join-Path $env:TEMP ("drg_mods_P_backup_{0}.pak" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
$HadModsPak = Test-Path $ModsPak
$BackupHash = $null
$StartTime = Get-Date
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

if ($HadModsPak) {
    Copy-Item $ModsPak $BackupPak -Force
    $BackupHash = (Get-FileHash $BackupPak -Algorithm SHA256).Hash
}

try {
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($mintExit -ne 0) { throw "MINT CLI failed with exit code $mintExit : $mintOut" }

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $iniPath = Join-Path $DstUe4ss 'UE4SS-settings.ini'
    if (Test-Path $iniPath) {
        $ini = Get-Content $iniPath -Raw
        $ini = $ini -replace 'GuiConsoleEnabled\s*=\s*1', 'GuiConsoleEnabled = 0'
        $ini = $ini -replace 'GuiConsoleVisible\s*=\s*1', 'GuiConsoleVisible = 0'
        $ini = $ini -replace 'ConsoleEnabled\s*=\s*1', 'ConsoleEnabled = 0'
        [System.IO.File]::WriteAllText($iniPath, $ini, $utf8NoBom)
    }

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession7Intox\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession7Intox\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S7INTOX] Ready\n")
local tested = false

local function RunTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or #gms == 0 or not pcs or #pcs == 0 then return end
    local gm = gms[1]
    local pawn = pcs[1].Pawn
    if not gm or not gm:IsValid() or not pawn or not pawn:IsValid() then return end
    local intox = pawn.IntoxicationComponent
    if not intox or not intox:IsValid() then return end
    tested = true

    local pass = 0
    local fails = {}
    local function chk(name, cond, detail)
        if cond then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(%s)", name, tostring(detail or "false")))
        end
    end
    local function approx(a, b, eps)
        return math.abs((a or 0) - (b or 0)) <= (eps or 0.015)
    end
    local function exact_pct()
        local o = {}
        intox:GetExactIntoxicationPct(o)
        return o.Percent or -1
    end

    -- 0. CDO defaults & DGRSyncDrinkAsset
    chk("Intox_ClassIsBP", string.find(intox:GetFullName(), "BP_IntoxicationComponent") ~= nil, intox:GetFullName())
    chk("CDO_YawNoise_0_5", approx(intox.DrunkenYawNoiseStrength, 0.5, 0.001), intox.DrunkenYawNoiseStrength)
    chk("CDO_PitchNoise_0_5", approx(intox.DrunkenPitchNoiseStrength, 0.5, 0.001), intox.DrunkenPitchNoiseStrength)
    chk("CDO_ShoutLimit_0_5", approx(intox.BeginShoutIntoxicationLimit, 0.5, 0.001), intox.BeginShoutIntoxicationLimit)
    chk("CDO_SyncDrinkValid", intox.DGRSyncDrinkAsset ~= nil and intox.DGRSyncDrinkAsset:IsValid())

    -- 1. Exact integer sync & 99% non-bust boundary invariant
    local outPct = {}
    gm:SyncPlayerIntoxication(pawn, 7, 15, false, outPct)
    local p1 = exact_pct()
    chk("Sync_7of15_Pct47", outPct.AppliedTargetPct == 47 and p1 == 47,
        string.format("out=%s,exact=%d", tostring(outPct.AppliedTargetPct), p1))
    chk("Sync_FlagsReset", intox.bIsDGRSyncInProgress == false and intox.bUseDGRSyncOverride == false)

    gm:SyncPlayerIntoxication(pawn, 15, 15, false, outPct)
    local p2 = exact_pct()
    chk("Sync_15of15_NonBust99", outPct.AppliedTargetPct == 99 and p2 == 99 and intox:IsPassOutDrunk() == false,
        string.format("out=%s,exact=%d,passout=%s", tostring(outPct.AppliedTargetPct), p2, tostring(intox:IsPassOutDrunk())))

    local outPull = {}
    gm:PullCurrentAlcoholFromDRG(pawn, 15, outPull)
    chk("Pull_99pct_of15_Is15", outPull.CurrentAlcohol == 15, outPull.CurrentAlcohol)

    -- 2. Atomic drop without flicker to 0 (same-frame back-to-back sync!)
    gm:SyncPlayerIntoxication(pawn, 6, 15, false, outPct)
    local p3 = exact_pct()
    chk("Sync_Drop_6of15_40pct", outPct.AppliedTargetPct == 40 and p3 == 40,
        string.format("out=%s,exact=%d", tostring(outPct.AppliedTargetPct), p3))

    -- 3. Counter mode: 0.25x damping, shout suppression, sobering freeze
    gm:SetPlayerCounterIntoxicationMode(pawn, true)
    chk("Counter_FlagTrue", intox.bAtDGRCounter == true)
    chk("Counter_IgnoreFlags", intox.IgnoreMovement == true and intox.IgnoreYaw == false and intox.IgnorePitch == false)
    chk("Counter_DampYaw_0_125", approx(intox.DrunkenYawNoiseStrength, 0.125, 0.001), intox.DrunkenYawNoiseStrength)
    chk("Counter_DampPitch_0_125", approx(intox.DrunkenPitchNoiseStrength, 0.125, 0.001), intox.DrunkenPitchNoiseStrength)
    chk("Counter_ShoutSuppressed", intox.BeginShoutIntoxicationLimit > 1.0, intox.BeginShoutIntoxicationLimit)

    -- Simulate natural -1% sobering tick while seated (bIsDGRSyncInProgress == false):
    -- Drop 1% using override without bIsDGRSyncInProgress, then let UE4 TickComponent broadcast OnIntoxicationChanged
    intox.bUseDGRSyncOverride = true
    intox.OverrideNextAlcoholPct = -1
    intox:Consume(intox.DGRSyncDrinkAsset)
    intox.bUseDGRSyncOverride = false

    ExecuteWithDelay(350, function()
        ExecuteInGameThread(function()
            local ok2, err2 = pcall(function()
                local pFrozen = exact_pct()
                chk("Counter_SoberFreeze_Compensated", pFrozen == 40, string.format("exact=%d", pFrozen))

                -- Legitimate DGR sync drop while seated (bIsDGRSyncInProgress == true) must NOT be reverted
                gm:SyncPlayerIntoxication(pawn, 3, 15, false, outPct)
                local pLegitDrop = exact_pct()
                chk("Counter_LegitDrop_20pct", outPct.AppliedTargetPct == 20 and pLegitDrop == 20,
                    string.format("out=%s,exact=%d", tostring(outPct.AppliedTargetPct), pLegitDrop))

                -- Regression: ClearIntoxication() while seated at counter (e.g. BustBoth) must stay 0% after tick
                intox:ClearIntoxication()
                ExecuteWithDelay(350, function()
                    ExecuteInGameThread(function()
                        local ok3, err3 = pcall(function()
                            chk("Counter_ClearIntoxication_StaysZero", exact_pct() == 0 and intox.DGRLastKnownPct == 0,
                                string.format("exact=%d,last=%d", exact_pct(), intox.DGRLastKnownPct))

                            gm:SetPlayerCounterIntoxicationMode(pawn, false)
                            chk("Unseat_RestoredDefaults",
                                intox.bAtDGRCounter == false and approx(intox.DrunkenYawNoiseStrength, 0.5, 0.001)
                                and approx(intox.DrunkenPitchNoiseStrength, 0.5, 0.001) and approx(intox.BeginShoutIntoxicationLimit, 0.5, 0.001))

                            -- 4. Variant A regular bar beer scaling & vanilla Leaf Lover's Special (-100)
                            -- Vanilla LIB_Intoxication ranges: Regular=15..18, Strong=20..25, NonAlcoholic=-100
                            -- At AlcoholMax=30 (15/30 = 0.5x): Regular=8..9, Strong=10..13, NonAlcoholic=-100
                            intox.DGRPlayerAlcoholMax = 15
                            local baseReg = intox:GetAlcoholPct(2) -- EDrinkableAlcoholStrength::Regular = 2
                            local baseStrong = intox:GetAlcoholPct(3) -- Strong = 3
                            local leaf15 = intox:GetAlcoholPct(0) -- NonAlcoholic = 0
                            intox.DGRPlayerAlcoholMax = 30
                            local scaledReg30 = intox:GetAlcoholPct(2)
                            local scaledStrong30 = intox:GetAlcoholPct(3)
                            local leaf30 = intox:GetAlcoholPct(0)
                            chk("BarBeer_BaseRange", baseReg >= 15 and baseReg <= 18 and baseStrong >= 20 and baseStrong <= 25,
                                string.format("reg=%d,strong=%d", baseReg, baseStrong))
                            chk("BarBeer_ScaledHalf_30", scaledReg30 >= 8 and scaledReg30 <= 9 and scaledStrong30 >= 10 and scaledStrong30 <= 13,
                                string.format("reg30=%d,str30=%d", scaledReg30, scaledStrong30))
                            chk("LeafLover_VanillaMinus100", leaf15 == -100 and leaf30 == -100,
                                string.format("l15=%d,l30=%d", leaf15, leaf30))

                            -- 5. Non-combat AlcoholMax reduction clamping (Floor(0.99 * NewMax), <= 99%, no PassOut)
                            local outClmp = {}
                            gm:ApplyNonCombatAlcoholMaxReduction(pawn, 25, 20, outClmp)
                            local pClmp = exact_pct()
                            chk("NonCombatClamp_25to20_Is19", outClmp.ClampedAlcohol == 19 and pClmp == 95 and intox:IsPassOutDrunk() == false,
                                string.format("clamped=%s,exact=%d,passout=%s", tostring(outClmp.ClampedAlcohol), pClmp, tostring(intox:IsPassOutDrunk())))

                            gm:ApplyNonCombatAlcoholMaxReduction(pawn, 10, 20, outClmp)
                            chk("NonCombatClamp_10to20_Unchanged", outClmp.ClampedAlcohol == 10, outClmp.ClampedAlcohol)

                            -- 6. SeatController integration
                            local seat = gm.SeatController
                            if seat and seat:IsValid() then
                                local oSeat = {}
                                seat:SeatPlayerAtCounter(pawn, oSeat)
                                chk("SeatCtrl_SetsCounterMode", oSeat.bSuccess == true and intox.bAtDGRCounter == true and approx(intox.DrunkenYawNoiseStrength, 0.125, 0.001),
                                    string.format("ok=%s,atC=%s,yaw=%.3f", tostring(oSeat.bSuccess), tostring(intox.bAtDGRCounter), intox.DrunkenYawNoiseStrength))
                                seat:UnseatCurrentPlayer()
                                chk("SeatCtrl_ClearsCounterMode", intox.bAtDGRCounter == false and approx(intox.DrunkenYawNoiseStrength, 0.5, 0.001),
                                    string.format("atC=%s,yaw=%.3f", tostring(intox.bAtDGRCounter), intox.DrunkenYawNoiseStrength))
                            else
                                chk("SeatCtrl_Valid", false, "nil")
                            end

                            -- Reset clean
                            intox:ClearIntoxication()
                            chk("ClearIntoxication_Zero", exact_pct() == 0, exact_pct())

                            if #fails == 0 then
                                print(string.format("[DGR_S7INTOX_PASS] passed=%d\n", pass))
                            else
                                print(string.format("[DGR_S7INTOX_FAIL] passed=%d failed=%d list=%s\n", pass, #fails, table.concat(fails, "; ")))
                            end
                        end)
                        if not ok3 then
                            print("[DGR_S7INTOX_FAIL] lua_error_phase3=" .. tostring(err3) .. "\n")
                        end
                    end)
                end)
            end)
            if not ok2 then
                print("[DGR_S7INTOX_FAIL] lua_error_phase2=" .. tostring(err2) .. "\n")
            end
        end)
    end)
end

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local ok, s = pcall(function() return InString:get():ToString() end)
    if ok and s then
        print("[DGR_PRINT] " .. s .. "\n")
    end
end)

local scheduled = false
LoopAsync(1000, function()
    if tested or scheduled then return tested end
    scheduled = true
    ExecuteInGameThread(function()
        local ok, err = pcall(RunTests)
        if not ok then
            print("[DGR_S7INTOX_FAIL] lua_error=" .. tostring(err) .. "\n")
            tested = true
        end
        scheduled = false
    end)
    return tested
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)
    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host "=== Launching DRG ($FsdExe -nohmd -disablemodding -ResX=800 -ResY=600 -windowed) ==="
    $proc = Start-Process -FilePath $FsdExe -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -WorkingDirectory $BinDir -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS7Intox {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    $resultLine = $null

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        if ($proc.HasExited) { break }
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()
            if ($txt -and $txt -match '\[DGR_S7INTOX_(PASS|FAIL)\][^\r\n]*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS7Intox]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS7Intox]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
    }

    if (Test-Path $ue4ssLog) {
        Copy-Item $ue4ssLog $OutLogCopy -Force
    }
    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 800
    }

    # Check for new crashes
    $newCrashes = @()
    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object { $_.CreationTime -gt $StartTime }
    }
    if ($newCrashes.Count -gt 0) {
        throw "DRG crashed during Session 7 intox test: $($newCrashes.Name -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for DGR_S7INTOX result in $OutLogCopy"
    }
    Write-Host "RESULT: $resultLine"
    if ($resultLine -notmatch '^\[DGR_S7INTOX_PASS\]') {
        throw "Session 7 Intoxication test FAILED: $resultLine"
    }
    Write-Host "VERIFY_SESSION7_INTOX_DRG_PASS"
}
finally {
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak -and (Test-Path $BackupPak)) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) { throw "SHA256 mismatch restoring mods_P.pak!" }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (-not $HadModsPak -and (Test-Path $ModsPak)) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
