<#
.SYNOPSIS
  End-to-end real DRG client verification of Session 5 (SPEC.md §10 Scenario 2 + §2, §3.2, §3.3, §4.3, §6.2):
  - Zero leaked vanilla stubs (BP_PlayerController_SpaceRig, BP_JukeBox, UI_Bar_OrderMenu, BP_DrinksBox, BP_SpaceRig_Bartender, Music_JukeBox, GenericSoundAttenuation)
  - All 12 custom 1P/3P AM_DGR_* montages + ITM_DGR_ShotGlass_Item RepNotify metadata present in pak
  - Full Scenario 2 in LVL_SpaceRig:
    * Server_HandleStartOrContinueRequest -> BarCounter flips to Side B, Jukebox stops & plays DGR BGM, DanceSphere disabled
    * SeatController clears scale (1.5 -> 1.0), fixes player at (2323, -565, -625) in BP_NoMovementState, FirstPersonCamera active
    * ITM_DGR_ShotGlass_Item attached to Dwarf_HandR_AttachSocket on both FPMesh (OnlyOwnerSee) and 3P Mesh (OwnerNoSee)
    * Camera RInterpTo smoothly returns ControlRotation toward BaseControlRotation (Yaw -90)
    * All 10 paired 1P/3P montages (4 Gear_Drink + 6 custom AM_DGR_*) load and play on both 1P FPMesh and 3P Mesh (length > 0)
    * EndRoundToSideA unseats player to Walking, hides shot glass, flips counter to Side A, unlocks BP_JukeBox & DanceSphere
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
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session5_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session5_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Session 5 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session5_e2e_drg.ps1.'
}

# 1. Static pak checks: zero leaked vanilla stubs + all 12 custom AM_DGR_* montages + SeatController + ShotGlassItem
$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }

$requiredInPak = @(
    'FSD/Content/DGR_Mod/Core/BP_DGR_BarCounter.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_BeerTaps.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_JukeboxController.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_SeatController.uasset',
    'FSD/Content/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.uasset',
    'FSD/Content/DGR_Mod/UI/W_DGR_BarMenuPanel.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_Check_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_CoolOff_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_Blessing_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_Bell_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_CoinFlip_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/FP/1P_AM_DGR_PukeyKiss_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_Check_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_CoolOff_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_Blessing_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_Bell_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_CoinFlip_Montage.uasset',
    'FSD/Content/DGR_Mod/Animations/TP/3P_AM_DGR_PukeyKiss_Montage.uasset'
)
foreach ($req in $requiredInPak) {
    if ($pakList -notcontains $req) { throw "Required Session 5 asset missing from pak: $req" }
}

# Verify cooked RepNotify metadata on ITM_DGR_ShotGlass_Item & BP_DGR_SeatController
$MetaTmp = Join-Path $env:TEMP ("dgr_s5_e2e_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.*" -o $MetaTmp $PakPath | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_SeatController.*" -o $MetaTmp $PakPath | Out-Null
    foreach ($assetCheck in @(
        @{ Rel='FSD\Content\DGR_Mod\Items\ITM_DGR_ShotGlass_Item.uasset'; Json='ITM_DGR_ShotGlass_Item.json'; Props=@(@{ Prop='AttachedCharacter'; Rep='OnRep_AttachedCharacter' }, @{ Prop='bShotGlassVisible'; Rep='OnRep_bShotGlassVisible' }) },
        @{ Rel='FSD\Content\DGR_Mod\Core\BP_DGR_SeatController.uasset'; Json='BP_DGR_SeatController.json'; Props=@(@{ Prop='SeatedCharacter'; Rep='OnRep_SeatedCharacter' }) }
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
    Write-Host 'Verified Session 5 pak contents, 12 custom AM_DGR_* montages, ShotGlass & SeatController RepNotify metadata (0 leaked stubs).'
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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession5E2E\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession5E2E\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S5E2E] Ready\n")
local tested = false

local function RunE2E()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bcs = FindAllOf("BP_DGR_BarCounter_C")
    local bts = FindAllOf("BP_DGR_BeerTaps_C")
    local jcs = FindAllOf("BP_DGR_JukeboxController_C")
    local scs = FindAllOf("BP_DGR_SeatController_C")
    local sgs = FindAllOf("ITM_DGR_ShotGlass_Item_C")
    local jbs = FindAllOf("BP_JukeBox_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or not bcs or not bts or not jcs or not scs or not sgs or not jbs or not pcs or #pcs == 0 then return end
    local pc = pcs[1]
    local ps = pc.PlayerState
    local pawn = pc.Pawn
    if not ps or not ps:IsValid() or not pawn or not pawn:IsValid() then return end

    tested = true
    local gm = gms[1]
    local bc = bcs[1]
    local jc = jcs[1]
    local sc = scs[1]
    local sg = sgs[1]
    local jb = jbs[1]
    print(string.format("[DGR_S5E2E] Counts GM=%d BC=%d BT=%d JB=%d SC=%d SG=%d VanJB=%d\n",
        #gms, #bcs, #bts, #jcs, #scs, #sgs, #jbs))

    -- Ensure Music volume > 0 for playback test (EVolumeType::Music = 3)
    local settings = StaticFindObject("/Script/FSD.Default__FSDGameUserSettings"):GetFSDGameUserSettings()
    local origVol = settings:GetVolume(3)
    if origVol < 0.1 then settings:SetVolume(3, 0.8) end

    -- Verify CounterUsableCollider is NoCollision (0) in Side A before round start
    local preCCol = bc.CounterUsableCollider:GetCollisionEnabled()

    -- Simulate Malt Rockbearer scale (1.5) before seating to verify scale reset
    pawn:SetActorScale3D({ X = 1.5, Y = 1.5, Z = 1.5 })
    local preScale = pawn:GetActorScale3D().X

    -- Start round via real GameManager entry point (Scenario 2)
    gm:Server_HandleStartOrContinueRequest(ps, false)

    ExecuteWithDelay(450, function()
        ExecuteInGameThread(function()
            local loc = pawn:K2_GetActorLocation()
            local distXY = math.sqrt((loc.X - 2323.0)^2 + (loc.Y + 565.0)^2)
            local dz = math.abs(loc.Z + 625.0)
            local postScale = pawn:GetActorScale3D().X
            local stateObj = pawn.ActiveCharacterState
            local stateName = (stateObj and stateObj:IsValid()) and stateObj:GetClass():GetFName():ToString() or "NIL"
            local camMode = pawn.CameraMode or -1
            local cColB = bc.CounterUsableCollider:GetCollisionEnabled()
            -- Verify RepNotify OnRep_SeatedCharacter restores FirstPerson (0) from ThirdPerson (1) on owning client
            pawn:SetCameraMode(1)
            local camMid = pawn.CameraMode or -1
            sc:OnRep_SeatedCharacter()
            local camRep = pawn.CameraMode or -1
            local fpSock = sg.FPShotMesh:GetAttachSocketName():ToString()
            local tpSock = sg.TPShotMesh:GetAttachSocketName():ToString()
            local fpOwnerOnly = sg.FPShotMesh.bOnlyOwnerSee
            local tpOwnerNo = sg.TPShotMesh.bOwnerNoSee
            local dgrPlay = jc.BgmAudioA:IsPlaying() or jc.BgmAudioB:IsPlaying()
            print(string.format("[DGR_S5E2E] Seated SideB=%s CUsable=%s PreCCol=%d CColB=%d Seated=%s DistXY=%.1f dZ=%.1f PreScale=%.2f PostScale=%.2f State=%s Cam=%d CamMid=%d CamRep=%d ShotVis=%s FPSock=%s TPSock=%s OnlyOwn=%s OwnNo=%s JBIdx=%d DGRPlay=%s\n",
                tostring(bc.bIsSideB), tostring(bc.CounterUsable.Usable), preCCol or -1, cColB or -1, tostring(sc.bIsSeated), distXY, dz, preScale, postScale,
                stateName, camMode, camMid, camRep, tostring(sg.bShotGlassVisible), fpSock, tpSock, tostring(fpOwnerOnly), tostring(tpOwnerNo),
                jb.MusicIndex or -99, tostring(dgrPlay)))

            -- Test RInterpTo camera return: offset Yaw to -35 deg and verify it interpolates toward -90 deg
            pc:SetControlRotation({ Pitch = 10.0, Yaw = -35.0, Roll = 0.0 })
            ExecuteWithDelay(350, function()
                ExecuteInGameThread(function()
                    local cr = pc:GetControlRotation()
                    print(string.format("[DGR_S5E2E] CamInterp Pitch=%.1f Yaw=%.1f\n", cr.Pitch, cr.Yaw))

                    -- Test all 10 paired 1P/3P montages (4 Gear_Drink + 6 custom AM_DGR_*)
                    local gestures = {
                        "GrabMug", "Cheers", "Drinking", "ThrowMug",
                        "Check", "CoolOff", "Blessing", "Bell", "CoinFlip", "PukeyKiss"
                    }
                    local okCount = 0
                    local failList = {}
                    for _, g in ipairs(gestures) do
                        sc.LastFPMontageLength = 0.0
                        sc.LastTPMontageLength = 0.0
                        sc:Multicast_PlayDGRGesture(FName(g), true)
                        local fpL = sc.LastFPMontageLength or 0.0
                        local tpL = sc.LastTPMontageLength or 0.0
                        if fpL > 0.0 and tpL > 0.0 then
                            okCount = okCount + 1
                        else
                            table.insert(failList, string.format("%s(%.2f/%.2f)", g, fpL, tpL))
                        end
                    end
                    print(string.format("[DGR_S5E2E] Gestures OK=%d/%d Fails=%s\n",
                        okCount, #gestures, #failList == 0 and "NONE" or table.concat(failList, ",")))

                    -- End round via EndRoundToSideA -> verify clean unseat, Side A, Jukebox unlock
                    gm:EndRoundToSideA()
                    ExecuteWithDelay(350, function()
                        ExecuteInGameThread(function()
                            settings:SetVolume(3, origVol)
                            local endStateObj = pawn.ActiveCharacterState
                            local endStateName = (endStateObj and endStateObj:IsValid()) and endStateObj:GetClass():GetFName():ToString() or "NIL"
                            local endCCol = bc.CounterUsableCollider:GetCollisionEnabled()
                            print(string.format("[DGR_S5E2E] Restored SideB=%s EndCCol=%d Seated=%s EndState=%s ShotVis=%s JBUsable=%s DanceOv=%s\n",
                                tostring(bc.bIsSideB), endCCol or -1, tostring(sc.bIsSeated), endStateName, tostring(sg.bShotGlassVisible),
                                tostring(jb.InstantUsable.Usable), tostring(jb.DanceSphere:GetGenerateOverlapEvents())))
                        end)
                    end)
                end)
            end)
        end)
    end)
end

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(4000, function() ExecuteInGameThread(RunE2E) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S5E2E] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe for Session 5 E2E verification (Scenario 2) ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS5E2E {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $ueLog = Join-Path $DstUe4ss 'UE4SS.log'
    $done = $false
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        if (Test-Path $ueLog) {
            $fs = [System.IO.File]::Open($ueLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()

            if ($txt -match '\[DGR_S5E2E\] Restored ') { $done = $true; break }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS5E2E]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS5E2E]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
        if ($DrgProc.HasExited) { break }
    }

    if ($DrgProc -and -not $DrgProc.HasExited) {
        $null = $DrgProc.CloseMainWindow()
        if (-not $DrgProc.WaitForExit(8000)) { Stop-Process -Id $DrgProc.Id -Force -ErrorAction SilentlyContinue }
    }
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    if (-not (Test-Path $ueLog)) { throw "Observer log not created at $ueLog" }
    Copy-Item $ueLog $OutLogCopy -Force
    Select-String -Path $OutLogCopy -Pattern 'DGR_S5E2E|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) { throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')" }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for Session 5 E2E Restored completion in LVL_SpaceRig.' }
    if ($logText -notmatch 'Counts GM=1 BC=1 BT=1 JB=1 SC=1 SG=1 VanJB=1') { throw 'Session 5 actor counts check failed' }
    if ($logText -notmatch 'Seated SideB=true CUsable=true PreCCol=0 CColB=1 Seated=true DistXY=0\.\d dZ=([0-9\.]+) PreScale=1\.50 PostScale=1\.00 State=BP_NoMovementState_C Cam=0 CamMid=1 CamRep=0 ShotVis=true FPSock=Dwarf_HandR_AttachSocket TPSock=Dwarf_HandR_AttachSocket OnlyOwn=true OwnNo=true JBIdx=-1 DGRPlay=true') {
        throw 'Seated / CounterUsableCollider / RepNotify FirstPersonCamera / ScaleReset / NoMovementState / ShotGlass / SideB / BGM check failed'
    }
    if ([double]$Matches[1] -gt 20.0) { throw "Seated Z offset too large: dZ=$($Matches[1])" }
    if ($logText -match 'CamInterp Pitch=([\-\d\.]+) Yaw=([\-\d\.]+)') {
        $yaw = [double]$Matches[2]
        if ($yaw -gt -55.0 -and $yaw -lt 250.0) { throw "Camera RInterpTo did not return toward Yaw=-90 (got Yaw=$yaw)" }
    } else {
        throw 'CamInterp log line missing'
    }
    if ($logText -notmatch 'Gestures OK=10/10 Fails=NONE') { throw '1P/3P paired montage check failed (expected 10/10)' }
    if ($logText -notmatch 'Restored SideB=false EndCCol=0 Seated=false EndState=BP_WalkingState_C ShotVis=false JBUsable=true DanceOv=true') {
        throw 'EndRoundToSideA unseat / SideA / CounterUsableCollider NoCollision / Jukebox restore check failed'
    }

    Write-Host 'DRG_SESSION5_E2E_PASS: Scenario2=OK, Seat(NoMovement+ScaleReset+CamRInterpTo)=OK, ShotGlass(FP+TP Socket)=OK, Montages(10/10 1P+3P)=OK, Restore=OK, Crashes=0!'
}
finally {
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak -and (Test-Path $BackupPak)) {
        Copy-Item $BackupPak $ModsPak -Force
        if ((Get-FileHash $ModsPak -Algorithm SHA256).Hash -eq $BackupHash) {
            Remove-Item $BackupPak -Force
        }
    } elseif (-not $HadModsPak -and (Test-Path $ModsPak)) {
        Remove-Item $ModsPak -Force
    }
}
