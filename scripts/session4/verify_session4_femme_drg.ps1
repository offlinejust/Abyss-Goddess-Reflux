<#
.SYNOPSIS
  End-to-end verification of BP_DGR_FemmeBillboard (v0.4.0) in the real Deep Rock Galactic client:
  spawn position (2323,-775.4,-693), 16:9 billboard scale, SubUV MID (Brightness<=0.95),
  loaded atlas & mouth textures from DT_DGR_FamAnims/DT_DGR_FamMouthTable, live frame progression,
  2-page SubUV Cols/Rows switching (DA_FamAnim_Puke_03: 8x8 -> 4x3), local Yaw toward camera,
  and real audio playback via PlayVoiceLine triggering native UAudioComponent::OnAudioSingleEnvelopeValue
  and updating MouthEnable/MouthPosV on BillboardMID (with real Audio Mixer, no -nosound).
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 110
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session4_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session4_femme.log'

if (-not (Test-Path $PakPath)) { throw "Session 4 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session4_femme_drg.ps1.'
}

# Static metadata check on BP_DGR_FemmeBillboard.CurrentClipRowName
$MetaTmp = Join-Path $env:TEMP ("dgr_s4_femme_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_FemmeBillboard.*" -o $MetaTmp $PakPath | Out-Null
    $fbUasset = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_FemmeBillboard.uasset'
    $fbJson = Join-Path $MetaTmp 'BP_DGR_FemmeBillboard.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $fbUasset, $fbJson, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $fbData = Get-Content $fbJson -Raw | ConvertFrom-Json
    $clipProp = $null
    foreach ($exp in $fbData.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) {
                if ($p.Name -eq 'CurrentClipRowName') { $clipProp = $p; break }
            }
        }
    }
    if (-not $clipProp -or ($clipProp.PropertyFlags -notmatch 'CPF_Net') -or ($clipProp.PropertyFlags -notmatch 'CPF_RepNotify') -or ($clipProp.RepNotifyFunc -ne 'OnRep_CurrentClipRowName')) {
        throw "BP_DGR_FemmeBillboard.CurrentClipRowName replication metadata invalid"
    }
    Write-Host "Verified BP_DGR_FemmeBillboard.CurrentClipRowName: Flags=$($clipProp.PropertyFlags) RepNotifyFunc=$($clipProp.RepNotifyFunc)"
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
    Write-Host "Backed up mods_P.pak -> $BackupPak (SHA256: $BackupHash)"
}

try {
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    $mintOut | ForEach-Object { Write-Host $_ }
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit" }

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession4FemmeObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession4FemmeObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S4F_OBS] Ready\n")

local function inspectFemme()
    local fbs = FindAllOf("BP_DGR_FemmeBillboard_C")
    local gms = FindAllOf("BP_DGR_GameManager_C")
    print(string.format("[DGR_S4F_OBS] Counts GameManager=%d FemmeBillboard=%d\n",
        gms and #gms or 0, fbs and #fbs or 0))
    if not fbs or #fbs < 1 then return end

    local fb = fbs[1]
    local loc = fb:K2_GetActorLocation()
    local rot = fb:K2_GetActorRotation()
    local mesh = fb.BillboardMesh
    local sc = mesh:K2_GetComponentScale()
    local aspect = (sc.Y > 0.001) and (sc.X / sc.Y) or 0.0
    print(string.format("[DGR_S4F_OBS] FemmeLoc=(%.1f,%.1f,%.1f) Yaw=%.1f Scale=(%.2f,%.2f,%.2f) Aspect=%.4f\n",
        loc.X, loc.Y, loc.Z, rot.Yaw, sc.X, sc.Y, sc.Z, aspect))

    local mid = fb.BillboardMID
    local a0 = fb.CurrentAtlas0
    local ms = fb.MouthSmallTex
    local ml = fb.MouthLargeTex
    local hasMouth = fb.bHasMouthData
    local brightMid = mid:K2_GetScalarParameterValue(FName("Brightness"))
    local el1 = fb.AnimElapsed
    local fr1 = fb.CurrentFrameIdx
    local tot = fb.TotalFrames
    local c0 = fb.Cols0
    local r0 = fb.Rows0
    local offSmall = fb.SmallOffsetYStrings
    local offCount = offSmall and #offSmall or 0

    print(string.format("[DGR_S4F_OBS] MID=%s Brightness=%.2f Atlas0=%s Cols=%d Rows=%d Total=%d Elapsed1=%.2f Frame1=%d\n",
        (mid and mid:IsValid()) and "VALID" or "NIL",
        brightMid or -1,
        (a0 and a0:IsValid()) and a0:GetFName():ToString() or "NIL",
        c0 or 0, r0 or 0, tot or 0, el1 or -1, fr1 or -1))

    print(string.format("[DGR_S4F_OBS] Mouth hasData=%s Small=%s Large=%s Offsets=%d\n",
        tostring(hasMouth),
        (ms and ms:IsValid()) and ms:GetFName():ToString() or "NIL",
        (ml and ml:IsValid()) and ml:GetFName():ToString() or "NIL",
        offCount))

    -- Check camera yaw alignment
    local pcs = FindAllOf("PlayerController")
    if pcs and #pcs >= 1 then
        local cm = pcs[1].PlayerCameraManager
        if cm and cm:IsValid() then
            local camLoc = cm:GetCameraLocation()
            local dx = camLoc.X - loc.X
            local dy = camLoc.Y - loc.Y
            local expectedYaw = math.deg(math.atan(dy, dx))
            local diff = math.abs(((rot.Yaw - expectedYaw + 180) % 360) - 180)
            print(string.format("[DGR_S4F_OBS] YawCheck actual=%.1f expected=%.1f diff=%.1f\n", rot.Yaw, expectedYaw, diff))
        end
    end

    -- Move local player pawn in front of Abyss Bar (2323, -565, -625) so listener is within bar 3D audio attenuation radius (~210 uu)
    if pcs and #pcs >= 1 then
        local pawn = pcs[1]:K2_GetPawn()
        if pawn and pawn:IsValid() then
            pawn:K2_SetActorLocation({X = 2323.0, Y = -565.0, Z = -625.0}, false, {}, true)
        end
    end

    -- Real audio playback via PlayVoiceByPath -> PlayVoiceLine (triggers native UAudioComponent::OnAudioSingleEnvelopeValue)
    local okPlay, errPlay = pcall(function()
        fb:PlayVoiceByPath("/Game/DGR_Mod/Audio/Voice/SW_DGR_BAR_F_START000_PHASE000_000.SW_DGR_BAR_F_START000_PHASE000_000", FName("None"))
    end)
    local va = fb.VoiceAudio
    local isPlaying = (va and va:IsValid()) and va:IsPlaying() or false
    print(string.format("[DGR_S4F_OBS] TriggeredPlayVoiceByPath ok=%s err=%s bIsSpeaking=%s isPlaying=%s\n",
        tostring(okPlay), tostring(errPlay), tostring(fb.bIsSpeaking), tostring(isPlaying)))

    local maxMouthEnable = 0.0
    local sampleMouthPosV = -1.0
    local sampleSteps = {150, 300, 450, 600, 800, 1000}
    for _, msDelay in ipairs(sampleSteps) do
        ExecuteWithDelay(msDelay, function()
            ExecuteInGameThread(function()
                local me = mid:K2_GetScalarParameterValue(FName("MouthEnable"))
                if me and me > maxMouthEnable then
                    maxMouthEnable = me
                    sampleMouthPosV = mid:K2_GetScalarParameterValue(FName("MouthPosV"))
                end
            end)
        end)
    end

    ExecuteWithDelay(1400, function()
        ExecuteInGameThread(function()
            local el2 = fb.AnimElapsed
            local fr2 = fb.CurrentFrameIdx
            print(string.format("[DGR_S4F_OBS] RealLipsync envCount=%d peakEnv=%.4f maxMouthEnable=%.2f mouthPosV=%.4f\n",
                fb.EnvelopeCallbackCount or 0, fb.PeakEnvelopeValue or 0.0, maxMouthEnable, sampleMouthPosV))
            print(string.format("[DGR_S4F_OBS] FrameProgress el1=%.2f el2=%.2f fr1=%d fr2=%d\n", el1, el2, fr1, fr2))

            -- Test 2-page SubUV atlas Cols/Rows switching (DA_FamAnim_Puke_03: Page0=8x8, Page1=4x3)
            fb:ApplyClipByRowName(FName("DA_FamAnim_Puke_03"))
            local p0Cols = mid:K2_GetScalarParameterValue(FName("Cols"))
            local p0Rows = mid:K2_GetScalarParameterValue(FName("Rows"))
            fb.AnimElapsed = 4.4
            ExecuteWithDelay(200, function()
                ExecuteInGameThread(function()
                    local p1Cols = mid:K2_GetScalarParameterValue(FName("Cols"))
                    local p1Rows = mid:K2_GetScalarParameterValue(FName("Rows"))
                    print(string.format("[DGR_S4F_OBS] TwoPageCheck p0=(%.0fx%.0f) p1=(%.0fx%.0f)\n",
                        p0Cols or 0, p0Rows or 0, p1Cols or 0, p1Rows or 0))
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
                local ok, err = pcall(inspectFemme)
                if not ok then
                    print(string.format("[DGR_S4F_OBS] LUA_ERROR: %s\n", tostring(err)))
                end
            end)
        end)
    end
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S4F_OBS] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) {
        [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom)
    }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe with real Audio Mixer (-nohmd -disablemodding) ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS4F2 {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $WM_KEYDOWN = [uint32]0x0100
    $WM_KEYUP   = [uint32]0x0101
    $VK_SPACE   = [IntPtr]0x20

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

            if ($txt -match '\[DGR_S4F_OBS\] TwoPageCheck ') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    Write-Host "Detected LVL_StartingScreen ready (attempt $skipAttempts) — sending Space..."
                    [void][Win32KeySenderS4F2]::PostMessage($hwnd, $WM_KEYDOWN, $VK_SPACE, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS4F2]::PostMessage($hwnd, $WM_KEYUP, $VK_SPACE, [IntPtr]::Zero)
                }
            }
        }
        if ($DrgProc.HasExited) {
            Write-Warning "FSD-Win64-Shipping.exe exited early with code $($DrgProc.ExitCode)"
            break
        }
    }

    if ($DrgProc -and -not $DrgProc.HasExited) {
        $null = $DrgProc.CloseMainWindow()
        if (-not $DrgProc.WaitForExit(8000)) {
            Stop-Process -Id $DrgProc.Id -Force -ErrorAction SilentlyContinue
        }
    }
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    if (-not (Test-Path $ueLog)) { throw "Observer log not created at $ueLog" }
    Copy-Item $ueLog $OutLogCopy -Force
    Write-Host "=== Observer log lines ($OutLogCopy) ==="
    Select-String -Path $OutLogCopy -Pattern 'DGR_S4F_OBS|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) {
            throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')"
        }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for FemmeBillboard inspection in LVL_SpaceRig.' }
    if ($logText -notmatch 'Counts GameManager=1 FemmeBillboard=1') { throw 'Expected GameManager=1 FemmeBillboard=1' }
    if ($logText -notmatch 'FemmeLoc=\(2323\.0,-775\.4,-693\.0\).*Aspect=1\.7778') {
        throw 'FemmeBillboard location or 16:9 aspect ratio mismatch (expected 2323.0,-775.4,-693.0 and Aspect=1.7778)'
    }
    if ($logText -notmatch 'MID=VALID Brightness=0\.92 Atlas0=T_DGR_SubUV_T_FAM_STANDBY_A_TYPEA_01 Cols=6 Rows=5 Total=30') {
        throw 'FemmeBillboard MID/SubUV atlas check failed'
    }
    if ($logText -notmatch 'Mouth hasData=true Small=T_FamMouth_STANDBY_A_TYPEA_01_A1 Large=T_FamMouth_STANDBY_A_TYPEA_01_A2 Offsets=48') {
        throw 'FemmeBillboard mouth table/textures check failed'
    }
    if ($logText -match 'RealLipsync envCount=(\d+) peakEnv=([0-9]+\.[0-9]+) maxMouthEnable=([0-9]+\.[0-9]+) mouthPosV=([0-9]+\.[0-9]+)') {
        $envCount = [int]$Matches[1]
        $peakEnv = [double]$Matches[2]
        $maxME = [double]$Matches[3]
        if ($envCount -lt 1 -or $peakEnv -lt 0.03 -or $maxME -lt 0.99) {
            throw "Real OnAudioSingleEnvelopeValue lipsync check failed: envCount=$envCount peakEnv=$peakEnv maxMouthEnable=$maxME"
        }
    } else {
        throw 'RealLipsync line missing or invalid in log'
    }
    if ($logText -notmatch 'TwoPageCheck p0=\(8x8\) p1=\(4x3\)') {
        throw 'Two-page SubUV Cols/Rows switching failed (expected p0=(8x8) p1=(4x3))'
    }
    if ($logText -match 'YawCheck actual=.* diff=([0-9]+\.[0-9]+)') {
        $diff = [double]$Matches[1]
        if ($diff -gt 5.0) { throw "Billboard Yaw alignment error too large: diff=$diff deg" }
    } else {
        throw 'YawCheck line missing in log'
    }
    if ($logText -match 'FrameProgress el1=([0-9]+\.[0-9]+) el2=([0-9]+\.[0-9]+) fr1=(\d+) fr2=(\d+)') {
        if ([double]$Matches[2] -le [double]$Matches[1]) { throw 'AnimElapsed did not advance' }
    } else {
        throw 'FrameProgress line missing in log'
    }

    Write-Host 'DRG_SESSION4_FEMME_VERIFY_PASS: FemmeBillboard=1@(2323,-775.4,-693), Aspect=16:9, MID=VALID(0.92), SubUV=30f@15fps, TwoPage=8x8->4x3, RealEnvelopeLipsync=OK, YawAligned=OK, Crashes=0!'
}
finally {
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak -and (Test-Path $BackupPak)) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) {
            Write-Error "CRITICAL: Restored mods_P.pak hash mismatch! Backup kept at $BackupPak"
        } else {
            Remove-Item $BackupPak -Force
            Write-Host 'Restored original mods_P.pak cleanly (SHA256 verified).'
        }
    } elseif (-not $HadModsPak -and (Test-Path $ModsPak)) {
        Remove-Item $ModsPak -Force
        Write-Host 'Removed temporary mods_P.pak.'
    }
}
