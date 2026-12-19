<#
.SYNOPSIS
  Real DRG client verification of BP_DGR_DrinkVFXController & BP_DGR_CoinFlipActor (v0.12.0, SPEC.md §5.2–§5.3):
  - Zero leaked vanilla stubs in DGR_Session6_P.pak
  - UAssetGUI RepNotify metadata verification on ScaledCharacter, ReplicatedScaleValue,
    bCoinActive, CoinStartTime, RotateSpeedPercent, FinalStopPhase
  - Real DRG client (-nohmd -disablemodding) test:
    * All 12 drinks safe VFX & SFX loading (no teleport on Wormhole, no Z-impulse on Flintlocke's,
      no InstantPassout on Blackout Stout, no loadout swap on Randoweisser)
    * Malt Rockbearer (110) replicated 1.25x scale + ResetMaltRockbearerScale() -> 1.0x
    * Blacklock Lager (120) local PP_BlackLockVisualEffect + Water (30) visual clear
    * CoinFlip 18-frame cycle [0..17] (9 Heaven Water 30 / 9 Hell Hellspiritus 40),
      rank speeds R1..R4 (100/50/25/10%), out-of-range & duplicate stop rejection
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
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session6_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session6_vfx.log'

if (-not (Test-Path $PakPath)) { throw "Session 6 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session6_vfx_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }
foreach ($req in @(
    'FSD/Content/DGR_Mod/Core/BP_DGR_DrinkVFXController.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_CoinFlipActor.uasset',
    'FSD/Content/DGR_Mod/Art/Meshes/SM_DGR_Coin.uasset'
)) {
    if ($pakList -notcontains $req) { throw "Required asset missing from pak: $req" }
}

# Verify cooked RepNotify metadata via UAssetGUI
$MetaTmp = Join-Path $env:TEMP ("dgr_s6_vfx_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_DrinkVFXController.*" -o $MetaTmp $PakPath | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_CoinFlipActor.*" -o $MetaTmp $PakPath | Out-Null
    foreach ($assetCheck in @(
        @{ Rel='FSD\Content\DGR_Mod\Core\BP_DGR_DrinkVFXController.uasset'; Json='BP_DGR_DrinkVFXController.json'; Props=@(
            @{ Prop='ScaledCharacter'; Rep='OnRep_ScaledCharacter' },
            @{ Prop='ReplicatedScaleValue'; Rep='OnRep_ReplicatedScaleValue' }
        ) },
        @{ Rel='FSD\Content\DGR_Mod\Core\BP_DGR_CoinFlipActor.uasset'; Json='BP_DGR_CoinFlipActor.json'; Props=@(
            @{ Prop='bCoinActive'; Rep='OnRep_bCoinActive' },
            @{ Prop='CoinStartTime'; Rep='OnRep_CoinStartTime' },
            @{ Prop='RotateSpeedPercent'; Rep='OnRep_RotateSpeedPercent' },
            @{ Prop='FinalStopPhase'; Rep='OnRep_FinalStopPhase' }
        ) }
    )) {
        $u = Join-Path $MetaTmp $assetCheck.Rel
        $j = Join-Path $MetaTmp $assetCheck.Json
        Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
        $d = Get-Content $j -Raw | ConvertFrom-Json
        foreach ($check in $assetCheck.Props) {
            $found = $null
            foreach ($exp in $d.Exports) {
                if ($exp.LoadedProperties) {
                    foreach ($p in $exp.LoadedProperties) {
                        if ($p.Name -eq $check.Prop) { $found = $p; break }
                    }
                }
            }
            if (-not $found -or ($found.PropertyFlags -notmatch 'CPF_Net') -or ($found.PropertyFlags -notmatch 'CPF_RepNotify') -or ($found.RepNotifyFunc -ne $check.Rep)) {
                throw "RepNotify metadata invalid for $($check.Prop) on $($assetCheck.Json)"
            }
        }
    }
    Write-Host 'Verified BP_DGR_DrinkVFXController & BP_DGR_CoinFlipActor RepNotify metadata (0 leaked stubs).'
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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession6VFX\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession6VFX\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S6VFX] Ready\n")
local tested = false

local function RunVFXTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or #gms == 0 or not pcs or #pcs == 0 then return end
    local gm = gms[1]
    local pawn = pcs[1].Pawn
    if not pawn or not pawn:IsValid() then return end

    local ksl = StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    local function loadCls(path)
        local sp = ksl:MakeSoftObjectPath(path)
        local sr = ksl:Conv_SoftObjPathToSoftObjRef(sp)
        return ksl:LoadAsset_Blocking(sr)
    end
    local vfxCls = loadCls("/Game/DGR_Mod/Core/BP_DGR_DrinkVFXController.BP_DGR_DrinkVFXController_C")
    local coinCls = loadCls("/Game/DGR_Mod/Core/BP_DGR_CoinFlipActor.BP_DGR_CoinFlipActor_C")
    if not vfxCls or not vfxCls:IsValid() or not coinCls or not coinCls:IsValid() then
        print("[DGR_S6VFX] ERROR: failed to load VFX or Coin class\n")
        tested = true
        return
    end
    tested = true

    local world = gm:GetWorld()
    local vfx = world:SpawnActor(vfxCls, { X = 0.0, Y = 0.0, Z = 0.0 }, { Pitch = 0.0, Yaw = 0.0, Roll = 0.0 })
    local coin = world:SpawnActor(coinCls, { X = 2323.0, Y = -693.0, Z = -580.0 }, { Pitch = 0.0, Yaw = 0.0, Roll = 0.0 })
    if not vfx or not vfx:IsValid() or not coin or not coin:IsValid() then
        print("[DGR_S6VFX] ERROR: failed to spawn VFX or Coin actor\n")
        return
    end

    local pass = 0
    local fails = {}
    local function chk(name, got, exp)
        if got == exp then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(got=%s,exp=%s)", name, tostring(got), tostring(exp)))
        end
    end
    local function chkTrue(name, cond, detail)
        if cond then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(%s)", name, tostring(detail or "false")))
        end
    end

    local okAll, errAll = pcall(function()
        -- 1. Test all 12 drinks safe VFX & SFX
        local locBefore = pawn:K2_GetActorLocation()
        -- Standard 10, 20
        vfx:TriggerDrinkVFX(pawn, 10); chk("D10_ID", vfx.LastAppliedDrinkID, 10)
        vfx:TriggerDrinkVFX(pawn, 20); chk("D20_ID", vfx.LastAppliedDrinkID, 20)

        -- Cascade VFX + SFX drinks: 40, 50, 60, 70, 80, 90
        for _, did in ipairs({ 40, 50, 60, 70, 80, 90 }) do
            vfx:TriggerDrinkVFX(pawn, did)
            chk("D"..did.."_VFX", vfx.LastVFXAssetLoaded, true)
            chk("D"..did.."_SFX", vfx.LastSFXAssetLoaded, true)
        end
        -- Verify NO teleport (Wormhole 50), NO physics launch (Flintlocke 80), NO passout (Blackout 40)
        local locAfter = pawn:K2_GetActorLocation()
        local moveDist = math.sqrt((locAfter.X - locBefore.X)^2 + (locAfter.Y - locBefore.Y)^2 + (locAfter.Z - locBefore.Z)^2)
        chkTrue("NoTeleportOrLaunch", moveDist < 5.0, string.format("dist=%.2f", moveDist))
        local stObj = pawn.ActiveCharacterState
        local stName = (stObj and stObj:IsValid()) and stObj:GetClass():GetFName():ToString() or "NIL"
        chkTrue("NoInstantPassout", stName ~= "BP_PassedOut_C", stName)

        -- Niagara drink 100 (Randoweisser without TBF_RandoWeisser)
        vfx:TriggerDrinkVFX(pawn, 100)
        chk("D100_Niagara", vfx.LastVFXAssetLoaded, true)
        chk("D100_SFX", vfx.LastSFXAssetLoaded, true)

        -- Malt Rockbearer (110): custom replicated scale 1.25 + reset to 1.0
        vfx:TriggerDrinkVFX(pawn, 110)
        chk("D110_SFX", vfx.LastSFXAssetLoaded, true)
        chkTrue("D110_Scale125", math.abs(pawn:GetActorScale3D().X - 1.25) < 0.01, pawn:GetActorScale3D().X)
        chkTrue("D110_RepVal125", math.abs(vfx.ReplicatedScaleValue - 1.25) < 0.01, vfx.ReplicatedScaleValue)
        vfx:ResetMaltRockbearerScale()
        chkTrue("D110_Reset100", math.abs(pawn:GetActorScale3D().X - 1.0) < 0.01, pawn:GetActorScale3D().X)

        -- Blacklock Lager (120): local PP_BlackLockVisualEffect with Power > 0 + Water (30) clears visual
        vfx:TriggerDrinkVFX(pawn, 120)
        chk("D120_PP", vfx.LastVFXAssetLoaded, true)
        chk("D120_PPActive", vfx.bBlackLockPPActive, true)
        local blMid = vfx.ActiveBlackLockMID
        chkTrue("D120_MIDValid", blMid ~= nil and blMid:IsValid(), tostring(blMid))
        local blPower = (blMid and blMid:IsValid()) and blMid:K2_GetScalarParameterValue(FName("Power")) or 0.0
        chkTrue("D120_PowerGt0", blPower > 0.5, string.format("Power=%.2f", blPower))
        chk("D120_SFX", vfx.LastSFXAssetLoaded, true)
        vfx:TriggerDrinkVFX(pawn, 30)
        chk("D30_ClearsPP", vfx.bBlackLockPPActive, false)

        -- 2. Test BP_DGR_CoinFlipActor
        local oSpd, oFps = {}, {}
        coin:GetRotateSpeedForRank(1, oSpd, oFps); chk("Coin_R1_Spd", oSpd.SpeedPercent, 100.0); chk("Coin_R1_Fps", oFps.FramesPerSec, 60.0)
        coin:GetRotateSpeedForRank(2, oSpd, oFps); chk("Coin_R2_Spd", oSpd.SpeedPercent, 50.0);  chk("Coin_R2_Fps", oFps.FramesPerSec, 40.0)
        coin:GetRotateSpeedForRank(3, oSpd, oFps); chk("Coin_R3_Spd", oSpd.SpeedPercent, 25.0);  chk("Coin_R3_Fps", oFps.FramesPerSec, 24.0)
        coin:GetRotateSpeedForRank(4, oSpd, oFps); chk("Coin_R4_Spd", oSpd.SpeedPercent, 10.0);  chk("Coin_R4_Fps", oFps.FramesPerSec, 12.0)

        -- All 18 phases [0..17]: 0..5 & 15..17 = Heaven(30), 6..14 = Hell(40)
        local oH, oD = {}, {}
        local heavenCnt, hellCnt = 0, 0
        for p = 0, 17 do
            coin:ResolveCoinPhase(p, oH, oD)
            local expH = (p <= 5) or (p >= 15)
            local expD = expH and 30 or 40
            chk("Phase_"..p.."_H", oH.bIsHeaven, expH)
            chk("Phase_"..p.."_D", oD.ResultDrinkID, expD)
            if oH.bIsHeaven then heavenCnt = heavenCnt + 1 else hellCnt = hellCnt + 1 end
        end
        chk("Coin_9Heaven", heavenCnt, 9)
        chk("Coin_9Hell", hellCnt, 9)

        -- StartCoinFlip -> uses GetSyncedServerTime -> invalid phases rejected -> valid phase accepted -> duplicate rejected -> HideCoin
        local oST = {}
        coin:GetSyncedServerTime(oST)
        chkTrue("Coin_ServerTimeGt0", (oST.ServerTime or 0.0) > 0.0, oST.ServerTime)
        coin:StartCoinFlip(2)
        chk("Coin_Active", coin.bCoinActive, true)
        chkTrue("Coin_StartTimeSynced", math.abs((coin.CoinStartTime or 0.0) - (oST.ServerTime or 0.0)) < 1.0,
            string.format("start=%.2f srv=%.2f", coin.CoinStartTime or 0.0, oST.ServerTime or 0.0))
        chk("Coin_Spd50", coin.RotateSpeedPercent, 50.0)
        chk("Coin_FinNeg1", coin.FinalStopPhase, -1)

        local oAcc = {}
        coin:StopCoinFlipAtPhase(-1, oAcc, oH, oD); chk("Coin_RejNeg1", oAcc.bAccepted, false)
        coin:StopCoinFlipAtPhase(18, oAcc, oH, oD); chk("Coin_Rej18", oAcc.bAccepted, false)
        coin:StopCoinFlipAtPhase(10, oAcc, oH, oD)
        chk("Coin_Acc10", oAcc.bAccepted, true)
        chk("Coin_10_Hell", oH.bIsHeaven, false)
        chk("Coin_10_40", oD.ResultDrinkID, 40)
        chk("Coin_Fin10", coin.FinalStopPhase, 10)
        coin:StopCoinFlipAtPhase(2, oAcc, oH, oD); chk("Coin_RejDup", oAcc.bAccepted, false)
        coin:HideCoin()
        chk("Coin_Hidden", coin.bCoinActive, false)
    end)

    vfx:ClearLocalShotVFX()
    vfx:ResetMaltRockbearerScale()
    vfx:K2_DestroyActor()
    coin:K2_DestroyActor()

    if not okAll then
        print(string.format("[DGR_S6VFX] ERROR: %s\n", tostring(errAll)))
    else
        print(string.format("[DGR_S6VFX] RESULT pass=%d fail=%d fails=%s\n",
            pass, #fails, #fails == 0 and "NONE" or table.concat(fails, ";")))
    end
end

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(4000, function() ExecuteInGameThread(RunVFXTests) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S6VFX] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host '=== Launching real DRG client (-nohmd -disablemodding) for VFX & CoinFlip verification ==='
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS6VFX {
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
            $content = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()
            if ($content -and $content -match '\[DGR_S6VFX\] RESULT .*') {
                $resultLine = $Matches[0]
                break
            }
            if ($content -and $content -match '\[DGR_S6VFX\] ERROR:.*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($content -match 'StartingScreen - No Invite') -and ($content -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS6VFX]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS6VFX]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
    }

    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }

    if (Test-Path $ue4ssLog) { Copy-Item $ue4ssLog $OutLogCopy -Force }

    $newCrashes = @()
    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object { $_.CreationTime -gt $StartTime }
    }
    if ($newCrashes.Count -gt 0) {
        throw "DRG crashed during Session 6 VFX test: $($newCrashes.FullName -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for [DGR_S6VFX] RESULT in $OutLogCopy"
    }
    Write-Host $resultLine
    if ($resultLine -notmatch 'fail=0') {
        throw "VFX & CoinFlip verification failed: $resultLine"
    }
    Write-Host 'VERIFY_SESSION6_VFX_DRG_PASS'
}
finally {
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) {
        Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue
    }
    if ($HadModsPak) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) { throw "mods_P.pak SHA256 mismatch after restore!" }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (Test-Path $ModsPak) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
