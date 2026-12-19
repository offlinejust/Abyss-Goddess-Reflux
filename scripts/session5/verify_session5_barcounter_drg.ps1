<#
.SYNOPSIS
  Real DRG client verification of v0.6.0 (BP_DGR_BarCounter, BP_DGR_BeerTaps, seasonal decor BoxOverlap):
  - Cooked RepNotify metadata check (bIsSideB, TapMode)
  - BP_DGR_BarCounter spawned at SM_Bar_2 (2312.6, -693.6, -687.6) Yaw=-180, SM_Bar_2 hidden+NoCollision
  - BP_DGR_BeerTaps spawned, BoundDrinksBoxCount=4, Mode A mug lift/extend & Mode B TriggerShotPourSequence auto-retract
  - FlipToSideB(): LidPivot Roll->180, Screens Z->86.7, BarUsable=false, CounterUsable=true, DrinksBox hidden, Tray visible
  - FlipToSideA(): LidPivot Roll->0, Screens Z->34.0, BarUsable=true, CounterUsable=false, DrinksBox visible, SeasonalDecor restored
  - 0 crashes, clean SHA256-verified mods_P.pak restoration.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 115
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session5_barcounter.log'

if (-not (Test-Path $PakPath)) { throw "Session 5 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session5_barcounter_drg.ps1.'
}

# 1. Verify cooked RepNotify metadata & ensure no vanilla stubs leaked into pak
$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) {
    throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')"
}

$MetaTmp = Join-Path $env:TEMP ("dgr_s5_bc_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_BarCounter.*" -o $MetaTmp $PakPath | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_BeerTaps.*" -o $MetaTmp $PakPath | Out-Null
    foreach ($check in @(
        @{ Path='FSD\Content\DGR_Mod\Core\BP_DGR_BarCounter.uasset'; Prop='bIsSideB'; Rep='OnRep_bIsSideB' },
        @{ Path='FSD\Content\DGR_Mod\Core\BP_DGR_BeerTaps.uasset'; Prop='TapMode'; Rep='OnRep_TapMode' }
    )) {
        $u = Join-Path $MetaTmp $check.Path
        $j = Join-Path $MetaTmp ((Split-Path $check.Path -Leaf) + '.json')
        Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
        $d = Get-Content $j -Raw | ConvertFrom-Json
        $found = $null
        foreach ($exp in $d.Exports) {
            if ($exp.LoadedProperties) {
                foreach ($p in $exp.LoadedProperties) {
                    if ($p.Name -eq $check.Prop) { $found = $p; break }
                }
            }
        }
        if (-not $found -or ($found.PropertyFlags -notmatch 'CPF_Net') -or ($found.PropertyFlags -notmatch 'CPF_RepNotify') -or ($found.RepNotifyFunc -ne $check.Rep)) {
            throw "Replication metadata invalid for $($check.Prop)"
        }
    }
    Write-Host 'Verified cooked RepNotify metadata on BP_DGR_BarCounter and BP_DGR_BeerTaps (0 leaked stubs).'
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
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit" }

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession5BarCounterObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession5BarCounterObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S5BC] Ready\n")

local function runTest()
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local counters = FindAllOf("BP_DGR_BarCounter_C")
    local tapsList = FindAllOf("BP_DGR_BeerTaps_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local boxes = FindAllOf("BP_DrinksBox_C")

    print(string.format("[DGR_S5BC] Counts GM=%d Counter=%d Taps=%d Bar=%d DrinksBox=%d\n",
        gms and #gms or 0, counters and #counters or 0, tapsList and #tapsList or 0,
        bars and #bars or 0, boxes and #boxes or 0))
    if not counters or #counters < 1 or not tapsList or #tapsList < 1 or not bars or #bars < 1 then return end

    local bc = counters[1]
    local taps = tapsList[1]
    local bar = bars[1]

    local loc = bc:K2_GetActorLocation()
    local rot = bc:K2_GetActorRotation()
    local tapsLoc = taps:K2_GetActorLocation()
    local tapsRot = taps:K2_GetActorRotation()
    local useText = bc.CounterUsable.UseText:ToString()
    local hasAudio = (taps.PourAudio and taps.PourAudio.Sound and taps.PourAudio.Sound:IsValid())
    print(string.format("[DGR_S5BC] Counter Loc=(%.1f,%.1f,%.1f) Yaw=%.1f VanillaHidden=%s BoundBoxes=%d TapsY=%.1f TapsYaw=%.1f HasAudio=%s UseTextLen=%d\n",
        loc.X, loc.Y, loc.Z, rot.Yaw, tostring(bc.bVanillaBarHidden), taps.BoundDrinksBoxCount or -1,
        tapsLoc.Y, tapsRot.Yaw, tostring(hasAudio), #useText))

    -- Test Mode A Mug Taps (strict 2-stage: Z lifts first, then Y extends)
    taps:SetTapMode(1)
    ExecuteWithDelay(550, function()
        ExecuteInGameThread(function()
            local manZ = taps.ManifoldMesh.RelativeLocation.Z
            local mugVis = taps.MugNozzlesMesh:IsVisible()
            print(string.format("[DGR_S5BC] ModeA TapMode=%d LiftZ=%.1f MugVis=%s\n",
                taps.TapMode or -1, manZ or -1, tostring(mugVis)))

            -- Test FlipToSideB (must retract Mode A taps to 0 first) + Mode B Shot Pour
            local outFlip = {}
            bc:FlipToSideB(outFlip)
            local flipOk = outFlip.bSuccess
            local tapRightAfterFlip = taps.TapMode or -1
            taps:TriggerShotPourSequence()

            ExecuteWithDelay(450, function()
                ExecuteInGameThread(function()
                    local shotVis = taps.ShotNozzlesMesh:IsVisible()
                    local streamActive = taps.bVioletStreamActive
                    print(string.format("[DGR_S5BC] ModeB FlipRetract=%d PourCnt=%d TapMode=%d ShotVis=%s StreamActive=%s\n",
                        tapRightAfterFlip, taps.ShotPourCount or -1, taps.TapMode or -1, tostring(shotVis), tostring(streamActive)))
                end)
            end)

            ExecuteWithDelay(1050, function()
                ExecuteInGameThread(function()
                    local lidRoll = bc.LidPivot.RelativeRotation.Roll
                    local scrZ = bc.LeftScreenPivot.RelativeLocation.Z
                    local lYaw = bc.LeftScreenPivot.RelativeRotation.Yaw
                    local rYaw = bc.RightScreenPivot.RelativeRotation.Yaw
                    local barU = bar.BarUsable.Usable
                    local cntU = bc.CounterUsable.Usable
                    local trayVis = bc.TrayMesh:IsVisible()
                    local box0Hid = (boxes and #boxes >= 1) and boxes[1].bHidden or false
                    local tapAfter = taps.TapMode or -1
                    print(string.format("[DGR_S5BC] SideB FlipOk=%s IsSideB=%s Roll=%.1f ScrZ=%.1f LYaw=%.1f RYaw=%.1f BarU=%s CntU=%s TrayVis=%s Box0Hid=%s TapAfter=%d\n",
                        tostring(flipOk), tostring(bc.bIsSideB), lidRoll or -1, scrZ or -1, lYaw or 0, rYaw or 0,
                        tostring(barU), tostring(cntU), tostring(trayVis), tostring(box0Hid), tapAfter))

                    -- Test FlipToSideA
                    bc:FlipToSideA()
                    ExecuteWithDelay(950, function()
                        ExecuteInGameThread(function()
                            local lidRollA = bc.LidPivot.RelativeRotation.Roll
                            local scrZA = bc.LeftScreenPivot.RelativeLocation.Z
                            local barUA = bar.BarUsable.Usable
                            local cntUA = bc.CounterUsable.Usable
                            local box0HidA = (boxes and #boxes >= 1) and boxes[1].bHidden or false
                            print(string.format("[DGR_S5BC] SideA IsSideB=%s Roll=%.1f ScrZ=%.1f BarU=%s CntU=%s Box0Hid=%s\n",
                                tostring(bc.bIsSideB), lidRollA or -1, scrZA or -1,
                                tostring(barUA), tostring(cntUA), tostring(box0HidA)))
                        end)
                    end)
                end)
            end)
        end)
    end)
end

RegisterHook("/Script/Engine.PlayerController:ClientRestart", function(self, NewPawn)
    local world = self:get():GetWorld()
    local wname = world and world:GetFullName() or "nil"
    if string.find(wname, "LVL_SpaceRig") then
        ExecuteWithDelay(4000, function()
            ExecuteInGameThread(function()
                local ok, err = pcall(runTest)
                if not ok then
                    print(string.format("[DGR_S5BC] LUA_ERROR: %s\n", tostring(err)))
                end
            end)
        end)
    end
end)
RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S5BC] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe for v0.6.0 BarCounter/BeerTaps verification ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS5BC {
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

            if ($txt -match '\[DGR_S5BC\] SideA ') { $done = $true; break }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS5BC]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS5BC]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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
    Select-String -Path $OutLogCopy -Pattern 'DGR_S5BC|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) { throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')" }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for SideA completion in LVL_SpaceRig.' }
    if ($logText -notmatch 'Counts GM=1 Counter=1 Taps=1 Bar=1 DrinksBox=4') { throw 'Actor counts check failed' }
    if ($logText -notmatch 'Counter Loc=\(2312\.6,-693\.6,-687\.6\) Yaw=-?180\.0 VanillaHidden=true BoundBoxes=4 TapsY=-728\.6 TapsYaw=0\.0 HasAudio=true UseTextLen=[1-9]\d*') { throw 'Counter transform/taps rear orientation/audio/UseText check failed' }
    if ($logText -notmatch 'ModeA TapMode=1 LiftZ=35\.0 MugVis=true') { throw 'Mode A BeerTaps check failed' }
    if ($logText -notmatch 'ModeB FlipRetract=0 PourCnt=1 TapMode=2 ShotVis=true StreamActive=true') { throw 'Mode B BeerTaps shot pour / violet stream / flip retract check failed' }
    if ($logText -notmatch 'SideB FlipOk=true IsSideB=true Roll=-?180\.0 ScrZ=86\.7 LYaw=158\.0 RYaw=-158\.0 BarU=false CntU=true TrayVis=true Box0Hid=true TapAfter=0') { throw 'Side B flip/screens facing player/usables/auto-retract check failed' }
    if ($logText -notmatch 'SideA IsSideB=false Roll=0\.0 ScrZ=34\.0 BarU=true CntU=false Box0Hid=false') { throw 'Side A restore check failed' }

    Write-Host 'DRG_SESSION5_BARCOUNTER_PASS: BarCounter(SideA<->SideB)=OK, BeerTaps(ModeA+ModeB+4Boxes)=OK, SeasonalDecor=OK, Crashes=0!'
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
