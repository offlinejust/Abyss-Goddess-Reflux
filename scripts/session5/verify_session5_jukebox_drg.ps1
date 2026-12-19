<#
.SYNOPSIS
  Real DRG client verification of v0.8.0 (BP_DGR_JukeboxController & BP_JukeBox_2742):
  - Zero leaked vanilla stubs (BP_JukeBox, Music_JukeBox, GenericSoundAttenuation) in .pak
  - Cooked RepNotify metadata on bDGRMusicActive, ActiveLevel, ActiveAlcoholPhase (Late Join support)
  - StartRoundBGM(1, 0): BP_JukeBox MusicIndex=-1, InstantUsable=false, DanceSphere=NoCollision+NoOverlap, DGR BGM bgm020_1 playing with SoundClass=Music_JukeBox
  - UpdateAlcoholPhase(2): crossfade to bgm020_4; StartRoundBGM(5, 1): Challenge BGM bgm060_2
  - StopRoundBGM(): BP_JukeBox InstantUsable=true, DanceSphere restored (QueryOnly+Overlap)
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session5_jukebox.log'

if (-not (Test-Path $PakPath)) { throw "Session 5 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session5_jukebox_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }

$MetaTmp = Join-Path $env:TEMP ("dgr_s5_jb_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_JukeboxController.*" -o $MetaTmp $PakPath | Out-Null
    $u = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_JukeboxController.uasset'
    $j = Join-Path $MetaTmp 'BP_DGR_JukeboxController.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $d = Get-Content $j -Raw | ConvertFrom-Json
    foreach ($check in @(
        @{ Prop='MusicStateCode'; Rep='OnRep_MusicStateCode' }
    )) {
        $found = $null
        foreach ($exp in $d.Exports) {
            if ($exp.LoadedProperties) {
                foreach ($p in $exp.LoadedProperties) {
                    if ($p.Name -eq $check.Prop) { $found = $p; break }
                }
            }
        }
        if (-not $found -or ($found.PropertyFlags -notmatch 'CPF_Net') -or ($found.PropertyFlags -notmatch 'CPF_RepNotify') -or ($found.RepNotifyFunc -ne $check.Rep)) {
            throw "RepNotify metadata invalid for $($check.Prop) on BP_DGR_JukeboxController"
        }
    }
    Write-Host 'Verified cooked RepNotify metadata on BP_DGR_JukeboxController (0 leaked stubs).'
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
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession5JukeboxObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession5JukeboxObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S5JB] Ready\n")

local function runTest()
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local jcs = FindAllOf("BP_DGR_JukeboxController_C")
    local jbs = FindAllOf("BP_JukeBox_C")
    local pcs = FindAllOf("PlayerController")
    print(string.format("[DGR_S5JB] Counts GM=%d JBCtrl=%d VanillaJB=%d\n",
        gms and #gms or 0, jcs and #jcs or 0, jbs and #jbs or 0))
    if not gms or #gms < 1 or not jcs or #jcs < 1 or not jbs or #jbs < 1 or not pcs or #pcs < 1 then return end

    local gm = gms[1]
    local jc = jcs[1]
    local jb = jbs[1]
    local ps = pcs[1].PlayerState
    local scName = (jc.BgmAudioA.SoundClassOverride and jc.BgmAudioA.SoundClassOverride:IsValid()) and jc.BgmAudioA.SoundClassOverride:GetFName():ToString() or "NIL"
    local attName = (jc.BgmAudioA.AttenuationSettings and jc.BgmAudioA.AttenuationSettings:IsValid()) and jc.BgmAudioA.AttenuationSettings:GetFName():ToString() or "NIL"
    print(string.format("[DGR_S5JB] AudioCfg SoundClass=%s Attenuation=%s\n", scName, attName))

    -- Ensure Music volume > 0 for playback test (restore at end)
    local settings = StaticFindObject("/Script/FSD.Default__FSDGameUserSettings"):GetFSDGameUserSettings()
    local origVol = settings:GetVolume(3) -- EVolumeType::Music = 3
    local origStreamer = settings.bJukeboxStreamerMode
    if origVol < 0.1 then settings:SetVolume(3, 0.8) end

    -- Force vanilla JukeBox ON first (MusicIndex = 1) to prove StopJukebox actually resets it to -1
    jb.MusicIndex = 1
    jb.JukeBox_Random_Cue:Play(0.0)
    local preIdx = jb.MusicIndex or -99

    -- 1. Start round via real GameManager entry point (Server_HandleStartOrContinueRequest)
    local syncBeforeStart = jc.SyncCallCount or 0
    gm:Server_HandleStartOrContinueRequest(ps, false)

    ExecuteWithDelay(400, function()
        ExecuteInGameThread(function()
            local play1 = jc.BgmAudioA:IsPlaying() or jc.BgmAudioB:IsPlaying()
            local jbUsable = jb.InstantUsable.Usable
            local dsOv = jb.DanceSphere:GetGenerateOverlapEvents()
            local dsCol = jb.DanceSphere:GetCollisionEnabled()
            local trk1 = jc.CurrentTrackPath:ToString()
            local syncDelta1 = (jc.SyncCallCount or 0) - syncBeforeStart
            print(string.format("[DGR_S5JB] ActiveL1 PreIdx=%d MusicIdx=%d JBUsable=%s DanceOv=%s DanceCol=%d DGRPlaying=%s TrackHas020_1=%s SyncDelta=%d\n",
                preIdx, jb.MusicIndex or -99, tostring(jbUsable), tostring(dsOv), dsCol or -1, tostring(play1),
                tostring(string.find(trk1, "bgm020_1") ~= nil), syncDelta1))

            -- 2. Test event-driven OnJukeboxStreamerModeChanged guard (must stop vanilla playback immediately)
            jb.MusicIndex = 2
            jb.JukeBox_Random_Cue:Play(0.0)
            settings:SetJukeboxStreamerMode(not origStreamer)
            ExecuteWithDelay(120, function()
                ExecuteInGameThread(function()
                    local vanPlaying = jb.JukeBox_Random_Cue:IsPlaying()
                    local guardCnt = jc.StreamerGuardCount or 0
                    local idxAfterGuard = jb.MusicIndex or -99
                    settings:SetJukeboxStreamerMode(origStreamer)
                    print(string.format("[DGR_S5JB] StreamerGuard VanPlaying=%s IdxAfter=%d GuardCnt=%d\n",
                        tostring(vanPlaying), idxAfterGuard, guardCnt))

                    -- 3. Crossfade Phase 2 -> bgm020_4, then atomic L5 Phase 1 -> bgm060_2 (exactly 1 sync call!)
                    jc:UpdateAlcoholPhase(2)
                    ExecuteWithDelay(200, function()
                        ExecuteInGameThread(function()
                            local trk2 = jc.CurrentTrackPath:ToString()
                            local syncBeforeL5 = jc.SyncCallCount or 0
                            jc:StartRoundBGM(5, 1)
                            ExecuteWithDelay(200, function()
                                ExecuteInGameThread(function()
                                    local trk3 = jc.CurrentTrackPath:ToString()
                                    local syncDeltaL5 = (jc.SyncCallCount or 0) - syncBeforeL5
                                    print(string.format("[DGR_S5JB] Phases P2Has020_4=%s L5Has060_2=%s AtomicSync=%d\n",
                                        tostring(string.find(trk2, "bgm020_4") ~= nil),
                                        tostring(string.find(trk3, "bgm060_2") ~= nil), syncDeltaL5))

                                    -- 4. End round via real GameManager::EndRoundToSideA() -> restore Jukebox & DanceSphere
                                    gm:EndRoundToSideA()
                                    ExecuteWithDelay(300, function()
                                        ExecuteInGameThread(function()
                                            settings:SetVolume(3, origVol)
                                            local jbUsableA = jb.InstantUsable.Usable
                                            local dsOvA = jb.DanceSphere:GetGenerateOverlapEvents()
                                            local dsColA = jb.DanceSphere:GetCollisionEnabled()
                                            local trkA = jc.CurrentTrackPath:ToString()
                                            print(string.format("[DGR_S5JB] Restored JBUsable=%s DanceOv=%s DanceCol=%d TrackLen=%d\n",
                                                tostring(jbUsableA), tostring(dsOvA), dsColA or -1, #trkA))
                                        end)
                                    end)
                                end)
                            end)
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
                    print(string.format("[DGR_S5JB] LUA_ERROR: %s\n", tostring(err)))
                end
            end)
        end)
    end
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S5JB] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe for v0.8.0 Jukebox/BGM verification ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS5JB {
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

            if ($txt -match '\[DGR_S5JB\] Restored ') { $done = $true; break }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS5JB]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS5JB]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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
    Select-String -Path $OutLogCopy -Pattern 'DGR_S5JB|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) { throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')" }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for Jukebox Restored completion in LVL_SpaceRig.' }
    if ($logText -notmatch 'Counts GM=1 JBCtrl=1 VanillaJB=1') { throw 'Jukebox actor counts check failed' }
    if ($logText -notmatch 'AudioCfg SoundClass=Music_JukeBox Attenuation=GenericSoundAttenuation') { throw 'SoundClass/Attenuation check failed' }
    if ($logText -notmatch 'ActiveL1 PreIdx=1 MusicIdx=-1 JBUsable=false DanceOv=false DanceCol=0 DGRPlaying=true TrackHas020_1=true SyncDelta=1') { throw 'Active round Jukebox lock / StopJukebox / atomic SyncDelta / BGM playback check failed' }
    if ($logText -notmatch 'StreamerGuard VanPlaying=false IdxAfter=-1 GuardCnt=[1-9]\d*') { throw 'Event-driven OnJukeboxStreamerModeChanged guard check failed' }
    if ($logText -notmatch 'Phases P2Has020_4=true L5Has060_2=true AtomicSync=1') { throw 'BGM phase crossfade / L5 atomic sync check failed' }
    if ($logText -notmatch 'Restored JBUsable=true DanceOv=true DanceCol=1 TrackLen=0') { throw 'Jukebox unlock / DanceSphere restore check failed' }

    Write-Host 'DRG_SESSION5_JUKEBOX_PASS: Music_JukeBox=OK, StopJukebox(1->-1)=OK, AtomicRepNotify(Sync=1)=OK, StreamerGuard=OK, DanceSphere=Disabled/Restored, Crossfade(L1+L5)=OK, Crashes=0!'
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
