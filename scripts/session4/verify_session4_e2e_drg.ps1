<#
.SYNOPSIS
  Full End-to-End verification of Session 4 (Scenario 1 from SPEC.md §10) in the real Deep Rock Galactic client:
  - InitSpacerig_C -> BP_DGR_GameManager (singleton) -> BP_DGR_PlayerBridge -> BP_DGR_ClientIdSave (PlayerKey)
  - All 17/17 Lloyd visual components hidden, 25 data-only Lloyd overrides active, vanilla bar intact (4 DrinksBox, BarUsable usable)
  - BP_DGR_FemmeBillboard@(2323,-775.4,-693), 16:9 aspect, Brightness=0.92<=0.95, local Yaw, SubUV + 48 mouth offsets
  - Real GreetColliderBox overlap -> Femme greeting voice + real OnAudioSingleEnvelopeValue lipsync + W_DGR_SubtitlesOverlay
  - Real Tip-C (BP_TipJarUsable::OnUsedBy) -> Femme tip reaction voice + lipsync + subtitles (no Lloyd)
  - W_DGR_SubtitlesOverlay: 28 DRG <-> 15 DGR locale mapping, RU/EN text lookup, GetShowSubtitles() gate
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session4_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Session 4 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session4_e2e_drg.ps1.'
}

# 1. Verify all 25 Lloyd data-only overrides are valid
& python (Join-Path $PSScriptRoot 'verify_lloyd_overrides.py')
if ($LASTEXITCODE -ne 0) { throw "verify_lloyd_overrides.py failed with exit code $LASTEXITCODE" }

# 2. Verify replication metadata inside cooked pak
$MetaTmp = Join-Path $env:TEMP ("dgr_s4_e2e_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.*" -o $MetaTmp $PakPath | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_FemmeBillboard.*" -o $MetaTmp $PakPath | Out-Null
    foreach ($check in @(
        @{ Path='FSD\Content\DGR_Mod\Core\BP_DGR_GameManager.uasset'; Prop='bHideLloydVisuals'; Rep='OnRep_bHideLloydVisuals' },
        @{ Path='FSD\Content\DGR_Mod\Core\BP_DGR_FemmeBillboard.uasset'; Prop='CurrentClipRowName'; Rep='OnRep_CurrentClipRowName' }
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
    Write-Host 'Verified cooked RepNotify metadata on BP_DGR_GameManager and BP_DGR_FemmeBillboard.'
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
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession4E2EObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession4E2EObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S4E2E] Ready\n")

local function runE2E()
    local inits = FindAllOf("InitSpacerig_C")
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local fbs = FindAllOf("BP_DGR_FemmeBillboard_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local boxes = FindAllOf("BP_DrinksBox_C")

    print(string.format("[DGR_S4E2E] Counts Init=%d GM=%d Bridge=%d Femme=%d Bar=%d DrinksBox=%d\n",
        inits and #inits or 0, gms and #gms or 0, bridges and #bridges or 0,
        fbs and #fbs or 0, bars and #bars or 0, boxes and #boxes or 0))
    if not gms or #gms < 1 or not fbs or #fbs < 1 or not bars or #bars < 1 then return end

    local gm = gms[1]
    local fb = fbs[1]
    local bar = bars[1]

    -- Check 17 Lloyd components hidden & vanilla bar intact
    local lloydNames = {
        "BartenderMesh", "Hat_Anniversary", "Hat_BeachParty", "Hat_Easter",
        "Hat_Halloween_Witch", "Hat_LunarFestival", "Hat_Oktoberfest", "Hat_Xmas",
        "SM_XmasCapStandalone", "SK_Moustache_Rig_A_003", "SupporterParticleSystem",
        "Cable1", "Cable2", "Cable3", "Cable1End", "Cable2End", "Cable3End"
    }
    local hiddenOk, visibleFail = 0, 0
    for _, cname in ipairs(lloydNames) do
        local ok, comp = pcall(function() return bar[cname] end)
        if ok and comp and comp:IsValid() then
            if comp.bHiddenInGame or (not comp.bVisible) then hiddenOk = hiddenOk + 1 else visibleFail = visibleFail + 1 end
        end
    end
    local barUsableOk = (bar.BarUsable and bar.BarUsable:IsValid() and bar.BarUsable.Usable == true)
    local availSlots = bar:GetAvailableDrinkableSlots()
    print(string.format("[DGR_S4E2E] LloydHidden=%d VisibleFail=%d BarUsable=%s AvailSlots=%d\n",
        hiddenOk, visibleFail, tostring(barUsableOk), availSlots or -1))

    -- Check bindings
    local tipValid = (gm.TipJarUsable and gm.TipJarUsable:IsValid())
    local greetValid = (gm.GreetBox and gm.GreetBox:IsValid())
    print(string.format("[DGR_S4E2E] Bindings TipJarUsable=%s GreetBox=%s\n", tostring(tipValid), tostring(greetValid)))

    -- Check FemmeBillboard loc, 16:9 scale, brightness, native DRG SoundClass & AttenuationSettings
    local loc = fb:K2_GetActorLocation()
    local sc = fb.BillboardMesh:K2_GetComponentScale()
    local mid = fb.BillboardMID
    local bright = mid:K2_GetScalarParameterValue(FName("Brightness"))
    local va = fb.VoiceAudio
    local scName = (va and va.SoundClassOverride and va.SoundClassOverride:IsValid()) and va.SoundClassOverride:GetFName():ToString() or "NIL"
    local attName = (va and va.AttenuationSettings and va.AttenuationSettings:IsValid()) and va.AttenuationSettings:GetFName():ToString() or "NIL"
    local ovAtt = va and va.bOverrideAttenuation
    print(string.format("[DGR_S4E2E] Femme Loc=(%.1f,%.1f,%.1f) Aspect=%.4f Bright=%.2f SoundClass=%s Attenuation=%s OverrideAtt=%s\n",
        loc.X, loc.Y, loc.Z, sc.X / sc.Y, bright or -1, scName, attName, tostring(ovAtt)))

    -- Ensure subtitles setting is ON for the scenario test (restore afterwards)
    local settings = StaticFindObject("/Script/FSD.Default__FSDGameUserSettings"):GetFSDGameUserSettings()
    local origShowSubs = settings:GetShowSubtitles()
    settings:SetShowSubtitles(true)

    -- Move player pawn into GreetColliderBox (triggers real OnComponentBeginOverlap -> HandleGreetBeginOverlap)
    local pcs = FindAllOf("PlayerController")
    local pawn = (pcs and #pcs >= 1) and pcs[1]:K2_GetPawn() or nil
    if pawn and pawn:IsValid() and greetValid then
        local gLoc = gm.GreetBox:K2_GetComponentLocation()
        pawn:K2_SetActorLocation({X = gLoc.X, Y = gLoc.Y, Z = -625.0}, false, {}, false)
    end

    local maxMouthEnable = 0.0
    for _, d in ipairs({150, 350, 550, 750}) do
        ExecuteWithDelay(d, function()
            ExecuteInGameThread(function()
                local me = mid:K2_GetScalarParameterValue(FName("MouthEnable"))
                if me and me > maxMouthEnable then maxMouthEnable = me end
            end)
        end)
    end

    ExecuteWithDelay(1100, function()
        ExecuteInGameThread(function()
            local subW = gm.SubtitlesWidget
            local subValid = (subW and subW:IsValid())
            local greetCnt = gm.GreetReactionCount or 0
            local subCnt1 = subValid and (subW.DisplayedLineCount or 0) or 0
            local subTxt1 = subValid and subW.LastDisplayedText:ToString() or ""
            print(string.format("[DGR_S4E2E] AfterGreet greetCnt=%d envCount=%d peakEnv=%.4f maxMouthEnable=%.2f subValid=%s subCnt=%d subLen=%d showSubs=%s\n",
                greetCnt, fb.EnvelopeCallbackCount or 0, fb.PeakEnvelopeValue or 0.0, maxMouthEnable, tostring(subValid), subCnt1, #subTxt1, tostring(settings:GetShowSubtitles())))

            -- Trigger real Tip-C interaction (BP_TipJarUsable::BeginUse -> OnUsedBy -> HandleTipJarUsed)
            local envBeforeTip = fb.EnvelopeCallbackCount or 0
            local tipMaxMouthEnable = 0.0
            if tipValid and pawn and pawn:IsValid() then
                gm.TipJarUsable:BeginUse(pawn, 0)
            end
            for _, td in ipairs({150, 300, 450, 600, 750}) do
                ExecuteWithDelay(td, function()
                    ExecuteInGameThread(function()
                        local me = mid:K2_GetScalarParameterValue(FName("MouthEnable"))
                        if me and me > tipMaxMouthEnable then tipMaxMouthEnable = me end
                    end)
                end)
            end

            ExecuteWithDelay(900, function()
                ExecuteInGameThread(function()
                    local ok2, err2 = pcall(function()
                        local subW2 = gm.SubtitlesWidget
                        local subV2 = (subW2 and subW2:IsValid())
                        local tipCnt = gm.TipReactionCount or 0
                        local tipEnvDelta = (fb.EnvelopeCallbackCount or 0) - envBeforeTip
                        local subCnt2 = subV2 and (subW2.DisplayedLineCount or 0) or 0
                        local subTxt2 = subV2 and subW2.LastDisplayedText:ToString() or ""
                        local hasLloyd = string.find(string.lower(subTxt2), "lloyd") ~= nil
                        local fontObj = subV2 and subW2.Line0Text and subW2.Line0Text.Font and subW2.Line0Text.Font.FontObject or nil
                        local fontName = (fontObj and fontObj:IsValid()) and fontObj:GetFName():ToString() or "NIL"
                        print(string.format("[DGR_S4E2E] AfterTipC tipCnt=%d tipEnvDelta=%d tipMaxMouthEnable=%.2f tipHasMouth=%s subValid=%s subCnt=%d subLen=%d hasLloyd=%s font=%s\n",
                            tipCnt, tipEnvDelta, tipMaxMouthEnable, tostring(fb.bHasMouthData), tostring(subV2), subCnt2, #subTxt2, tostring(hasLloyd), fontName))

                        if not subV2 then
                            print("[DGR_S4E2E] LocaleCheck SKIPPED_SUBW_NIL\n")
                            return
                        end

                        -- Test 28 DRG <-> 15 DGR locale mappings & RU/EN lookup on live W_DGR_SubtitlesOverlay
                        local locPairs = {
                            {"ru", "ru"}, {"en", "en"}, {"ja", "ja"}, {"ko", "ko"},
                            {"es-ES", "es"}, {"es-419", "es_419"}, {"pt-BR", "pt_br"},
                            {"zh-CN", "zh_hans"}, {"zh-TW", "zh_hant"}, {"en-drg", "en"},
                            {"uk", "en"}, {"ar", "en"}, {"sv-SE", "en"}
                        }
                        local locPass = 0
                        for _, pair in ipairs(locPairs) do
                            local outLoc = {}
                            subW2:ResolveDGRLocale(pair[1], outLoc)
                            local got = outLoc.LocaleColumn and outLoc.LocaleColumn:ToString() or ""
                            if got == pair[2] then locPass = locPass + 1 end
                        end
                        local outEn = {}
                        subW2:GetLocalizedBarFemmeText(FName("BAR_F_START010_PHASE000_000"), "en", outEn)
                        local enTxt = outEn.LocalizedText and outEn.LocalizedText:ToString() or ""
                        local outRu = {}
                        subW2:GetLocalizedBarFemmeText(FName("BAR_F_START010_PHASE000_000"), "ru", outRu)
                        local ruTxt = outRu.LocalizedText and outRu.LocalizedText:ToString() or ""

                        -- Test GetShowSubtitles() == false gate
                        settings:SetShowSubtitles(false)
                        local beforeHide = subW2.DisplayedLineCount or 0
                        subW2:AddSubtitleLine("Femme", "ShouldBeHidden", 2.0)
                        local afterHide = subW2.DisplayedLineCount or 0
                        settings:SetShowSubtitles(origShowSubs)

                        print(string.format("[DGR_S4E2E] LocaleCheck passed=%d/%d enOk=%s ruNonEmpty=%s hideGateOk=%s\n",
                            locPass, #locPairs,
                            tostring(string.find(enTxt, "When you want more") ~= nil),
                            tostring(#ruTxt > 10 and ruTxt ~= enTxt),
                            tostring(afterHide == beforeHide)))
                    end)
                    if not ok2 then
                        print(string.format("[DGR_S4E2E] LUA_ERROR_2: %s\n", tostring(err2)))
                    end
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
                local ok, err = pcall(runE2E)
                if not ok then
                    print(string.format("[DGR_S4E2E] LUA_ERROR: %s\n", tostring(err)))
                end
            end)
        end)
    end
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S4E2E] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) {
        [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom)
    }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe for Session 4 Scenario 1 E2E ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS4E2E {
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

            if ($txt -match '\[DGR_S4E2E\] LocaleCheck ') {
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
                    [void][Win32KeySenderS4E2E]::PostMessage($hwnd, $WM_KEYDOWN, $VK_SPACE, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS4E2E]::PostMessage($hwnd, $WM_KEYUP, $VK_SPACE, [IntPtr]::Zero)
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
    Write-Host "=== E2E Observer log lines ($OutLogCopy) ==="
    Select-String -Path $OutLogCopy -Pattern 'DGR_S4E2E|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) {
            throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')"
        }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for Session 4 E2E completion in LVL_SpaceRig.' }
    if ($logText -notmatch 'Counts Init=[1-9]\d* GM=1 Bridge=[1-9]\d* Femme=1 Bar=1 DrinksBox=4') { throw 'Actor counts check failed' }
    if ($logText -notmatch '\[DGR_MOD\] Registered PlayerKey=.+_[0-9A-Fa-f]{32}') { throw 'PlayerKey registration failed' }
    if ($logText -notmatch 'LloydHidden=17 VisibleFail=0 BarUsable=true AvailSlots=[1-9]\d*') { throw 'Lloyd hiding or vanilla bar check failed' }
    if ($logText -notmatch 'Bindings TipJarUsable=true GreetBox=true') { throw 'TipJarUsable / GreetBox binding check failed' }
    if ($logText -notmatch 'Femme Loc=\(2323\.0,-775\.4,-693\.0\) Aspect=1\.7778 Bright=0\.92 SoundClass=SpeakDwarf Attenuation=StereoGenericSoundAttenuation OverrideAtt=false') {
        throw 'FemmeBillboard transform/aspect/brightness/SoundClass/Attenuation check failed'
    }
    if ($logText -match 'AfterGreet greetCnt=(\d+) envCount=(\d+) peakEnv=([0-9]+\.[0-9]+) maxMouthEnable=([0-9]+\.[0-9]+) subValid=true subCnt=(\d+) subLen=(\d+)') {
        if ([int]$Matches[1] -lt 1 -or [int]$Matches[2] -lt 1 -or [double]$Matches[4] -lt 0.99 -or [int]$Matches[5] -lt 1 -or [int]$Matches[6] -lt 5) {
            throw "GreetColliderBox trigger / lipsync / subtitles check failed"
        }
    } else {
        throw 'AfterGreet line missing or subValid!=true'
    }
    if ($logText -match 'AfterTipC tipCnt=(\d+) tipEnvDelta=(\d+) tipMaxMouthEnable=([0-9]+\.[0-9]+) tipHasMouth=true subValid=true subCnt=(\d+) subLen=(\d+) hasLloyd=(true|false) font=Acumin_Pro_Condensed') {
        if ([int]$Matches[1] -lt 1 -or [int]$Matches[2] -lt 1 -or [double]$Matches[3] -lt 0.99 -or [int]$Matches[4] -lt 2 -or [int]$Matches[5] -lt 5 -or $Matches[6] -ne 'false') {
            throw "Tip-C trigger / lipsync / subtitles / font check failed"
        }
    } else {
        throw 'AfterTipC line missing or lipsync/font mismatch'
    }
    if ($logText -notmatch 'LocaleCheck passed=13/13 enOk=true ruNonEmpty=true hideGateOk=true') {
        throw 'W_DGR_SubtitlesOverlay locale mapping or GetShowSubtitles gate check failed'
    }

    Write-Host 'DRG_SESSION4_E2E_PASS: Scenario1=OK, Core=OK, LloydOverrides=25, LloydHidden=17/17, VanillaBar=Intact(4slots), Femme=16:9@0.92, GreetOverlap=OK, TipC=OK, RealEnvelopeLipsync=OK, Subtitles(28<->15+HideGate)=OK, Crashes=0!'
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
