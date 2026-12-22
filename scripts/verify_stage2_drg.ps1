<#
.SYNOPSIS
  Real DRG client E2E verification for Stage 2 (PLAN.md Stage 2, W_DGR_PlayerHUD + combat AV + Bridge RPCs).
  Zero Synthetic Bypass: uses real BarUsable:BeginUse, real W_DGR_BarMenuPanel click -> Server_RequestStartOrContinueGame,
  and real W_DGR_PlayerHUD click handlers -> BP_DGR_PlayerBridge Reliable Server RPCs -> BattleCore/GameManager/AV.
  Captures real DRG window screenshots of key phases into -OutDir (defaults to $env:TEMP\dgr_stage2_e2e).
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [string]$OutDir = '',
    [int]$TimeoutSeconds = 150
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Mod_Stage2_P.pak' }
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'dgr_stage2_e2e' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $OutDir 'drg_stage2_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Stage 2 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_stage2_drg.ps1.'
}

# 1. Static + post-pack integrity gate
& python (Join-Path $RepoRoot 'scripts\check_dgr_integrity.py') --stage 2 --pak $PakPath
if ($LASTEXITCODE -ne 0) { throw "check_dgr_integrity.py --stage 2 --pak failed" }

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

Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class Win32DRGCaptureST2 {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    public static bool CaptureWindow(IntPtr hWnd, string path) {
        if (hWnd == IntPtr.Zero) return false;
        RECT r;
        if (!GetWindowRect(hWnd, out r)) return false;
        int w = r.Right - r.Left;
        int h = r.Bottom - r.Top;
        if (w < 100 || h < 100) return false;
        using (Bitmap bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
            bool ok = false;
            using (Graphics g = Graphics.FromImage(bmp)) {
                IntPtr hdc = g.GetHdc();
                try {
                    ok = PrintWindow(hWnd, hdc, 2); // PW_RENDERFULLCONTENT
                } finally {
                    g.ReleaseHdc(hdc);
                }
            }
            if (!ok) {
                SetForegroundWindow(hWnd);
                using (Graphics g2 = Graphics.FromImage(bmp)) {
                    g2.CopyFromScreen(r.Left, r.Top, 0, 0, new Size(w, h));
                }
            }
            bmp.Save(path, ImageFormat.Png);
            return true;
        }
    }
}
'@ -ReferencedAssemblies System.Drawing -ErrorAction SilentlyContinue

try {
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit : $mintOut" }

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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRStage2Observer\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRStage2Observer\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_ST2] Ready\n")
local tested = false

local function safeVis(w)
    if not w then return -1 end
    local ok, v = pcall(function() return w:IsValid() and w:GetVisibility() or -1 end)
    return ok and v or -1
end

local function safeText(w)
    if not w then return "" end
    local ok, s = pcall(function() return w:IsValid() and w:GetText():ToString() or "" end)
    return ok and s or ""
end

local function safeStr(fn, def)
    local ok, v = pcall(fn)
    if ok and v ~= nil then return tostring(v) end
    return def or ""
end

local function safeNum(fn, def)
    local ok, v = pcall(fn)
    if ok and type(v) == "number" then return v end
    return def or -1
end

local function runTest()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local cores = FindAllOf("BP_DGR_BattleCore_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local femmes = FindAllOf("BP_DGR_FemmeBillboard_C")
    local counters = FindAllOf("BP_DGR_BarCounter_C")
    local jbs = FindAllOf("BP_DGR_JukeboxController_C")
    local seats = FindAllOf("BP_DGR_SeatController_C")
    local taps = FindAllOf("BP_DGR_BeerTaps_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local pcs = FindAllOf("PlayerController")
    if not gms or #gms < 1 or not cores or #cores < 1 or not bridges or #bridges < 1
       or not femmes or #femmes < 1 or not counters or #counters < 1 or not jbs or #jbs < 1
       or not seats or #seats < 1 or not taps or #taps < 1 or not bars or #bars < 1
       or not pcs or #pcs < 1 then
        print(string.format("[DGR_ST2] Waiting gm=%d cr=%d br=%d fm=%d bc=%d jb=%d sc=%d tp=%d bar=%d pc=%d\n",
            gms and #gms or 0, cores and #cores or 0, bridges and #bridges or 0,
            femmes and #femmes or 0, counters and #counters or 0, jbs and #jbs or 0,
            seats and #seats or 0, taps and #taps or 0, bars and #bars or 0, pcs and #pcs or 0))
        return
    end
    tested = true

    local gm = gms[1]
    local cr = cores[1]
    local br = bridges[1]
    local fm = femmes[1]
    local bc = counters[1]
    local jb = jbs[1]
    local sc = seats[1]
    local tp = taps[1]
    local bar = bars[1]
    local pc = pcs[1]
    local pawn = pc:K2_GetPawn()

    print(string.format("[DGR_ST2] Init LloydHidden=%d CombatMode=%s\n",
        safeNum(function() return gm.LloydHiddenCount end, 0),
        safeStr(function() return fm.bCombatMode end, "ERR")))

    -- 1. Open real UI_Bar_OrderMenu via vanilla BarUsable:BeginUse
    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then
        bar.BarUsable:BeginUse(pawn, 0)
    end

    ExecuteWithDelay(900, function()
        ExecuteInGameThread(function()
            local panel = br.InjectedBarMenuPanel
            local pValid = (panel and panel:IsValid()) and true or false
            print(string.format("[DGR_ST2] BarMenu PanelValid=%s\n", tostring(pValid)))
            if not pValid then
                print("[DGR_ST2] DONE\n")
                return
            end

            -- 2. Click Start via W_DGR_BarMenuPanel -> Server_RequestStartOrContinueGame RPC
            panel:HandleStartContinueClicked()

            ExecuteWithDelay(2400, function()
                ExecuteInGameThread(function()
                    local hud = br.PlayerHUDWidget
                    local hValid = (hud and hud:IsValid()) and true or false
                    local lScr = bc.LeftScreenWidget:GetUserWidgetObject()
                    local rScr = bc.RightScreenWidget:GetUserWidgetObject()
                    local b0 = bc.GlassBadge0:GetUserWidgetObject()
                    local b1 = bc.GlassBadge1:GetUserWidgetObject()
                    local b2 = bc.GlassBadge2:GetUserWidgetObject()
                    local g0Vis = (bc.GlassBadge0:IsVisible()) and 0 or 1
                    local g1Vis = (bc.GlassBadge1:IsVisible()) and 0 or 1
                    local g2Vis = (bc.GlassBadge2:IsVisible()) and 0 or 1
                    local gt0 = (b0 and b0:IsValid()) and safeStr(function() return b0.LastDrinkName:ToString() end, "") or ""
                    local gt1 = (b1 and b1:IsValid()) and safeStr(function() return b1.LastDrinkName:ToString() end, "") or ""
                    local gt2 = (b2 and b2:IsValid()) and safeStr(function() return b2.LastDrinkName:ToString() end, "") or ""
                    local coinTxt = (rScr and rScr:IsValid()) and safeText(rScr.TxtHellCoins) or ""
                    local lpTxt = (rScr and rScr:IsValid()) and safeText(rScr.TxtCurrentLP) or ""
                    local famTxt = (lScr and lScr:IsValid()) and safeText(lScr.TxtFamAlcohol) or ""
                    local handLen = safeNum(function() return br.RepHandCards:GetArrayNum() end, -1)
                    print(string.format("[DGR_ST2] Phase1 RoundAct=%s IsSideB=%s MusicCode=%d Seated=%s Cursor=%s HudValid=%s HudVis=%s RefCnt=%d Phase=%d PourCnt=%d ImgG=%d,%d,%d TxtG='%s','%s','%s' Hand=%d Coins='%s' LP='%s' Fam='%s'\n",
                        safeStr(function() return gm.bRoundActive end),
                        safeStr(function() return bc.bIsSideB end),
                        safeNum(function() return jb.MusicStateCode end),
                        safeStr(function() return sc.bIsSeated end),
                        safeStr(function() return pc.bShowMouseCursor end),
                        tostring(hValid),
                        hValid and safeStr(function() return hud.bLastVisible end) or "false",
                        hValid and safeNum(function() return hud.RefreshCount end) or 0,
                        safeNum(function() return cr.BattlePhase end),
                        safeNum(function() return tp.ShotPourCount end),
                        g0Vis, g1Vis, g2Vis, gt0, gt1, gt2, handLen, coinTxt, lpTxt, famTxt))
                    print("[DGR_ST2] CAPTURE_1\n")

                    if not hValid then
                        print("[DGR_ST2] DONE\n")
                        return
                    end

                    -- 3. Click Lock In (HandlePlayBoardClicked -> Server_PlayBoard) -> Phase 3, hidden glass icons
                    ExecuteWithDelay(1200, function()
                        ExecuteInGameThread(function()
                            hud:HandlePlayBoardClicked()

                            ExecuteWithDelay(1200, function()
                                ExecuteInGameThread(function()
                                    local g0V3 = bc.GlassBadge0:IsVisible() and 0 or 1
                                    local g1V3 = bc.GlassBadge1:IsVisible() and 0 or 1
                                    local g2V3 = bc.GlassBadge2:IsVisible() and 0 or 1
                                    local t0 = g0V3 == 1 and "?" or ""
                                    local t1 = g1V3 == 1 and "?" or ""
                                    local t2 = g2V3 == 1 and "?" or ""
                                    local hLen3 = safeNum(function() return br.RepHandCards:GetArrayNum() end, -1)
                                    local lScr3 = bc.LeftScreenWidget:GetUserWidgetObject()
                                    print(string.format("[DGR_ST2] Phase3 Phase=%d ImgG=%d,%d,%d TxtG='%s','%s','%s' Hand=%d ActTricks='%s' SugRule='%s'\n",
                                        safeNum(function() return cr.BattlePhase end),
                                        g0V3, g1V3, g2V3, t0, t1, t2, hLen3,
                                        (lScr3 and lScr3:IsValid()) and safeText(lScr3.TxtActiveTricks) or "",
                                        safeText(hud.TxtSuggestedRule)))
                                    print("[DGR_ST2] CAPTURE_2\n")

                                    -- 4. Proceed to SelectGlass (Phase 5) -> Pick glass 0 -> Cheer AV
                                    ExecuteWithDelay(1200, function()
                                        ExecuteInGameThread(function()
                                            local avBefore = safeNum(function() return gm.AVEventCount end, 0)
                                            hud:HandleProceedGlassClicked()

                                            ExecuteWithDelay(800, function()
                                                ExecuteInGameThread(function()
                                                    local ph5 = safeNum(function() return cr.BattlePhase end)
                                                    hud:HandleGlassClicked(0)

                                                    ExecuteWithDelay(700, function()
                                                        ExecuteInGameThread(function()
                                                            local avAfter = safeNum(function() return gm.AVEventCount end, 0)
                                                            local lastSnd = safeStr(function() return gm.LastPlayedCombatSoundPath:ToString() end, "")
                                                            local lastEv = safeStr(function() return gm.LastAVEventName:ToString() end, "")
                                                            local shotVis3 = safeStr(function() return sc.bShotGlassHeld end)
                                                            local seated3 = safeStr(function() return sc.bIsSeated end)
                                                            local pitch3 = safeNum(function() return pc:GetControlRotation().Pitch end, -999)
                                                            print(string.format("[DGR_ST2] AfterCheer Ph5=%d PhNow=%d AVBefore=%d AVAfter=%d LastEv='%s' LastSnd='%s' ShotVis=%s Seated=%s Pitch=%.1f\n",
                                                                ph5, safeNum(function() return cr.BattlePhase end),
                                                                avBefore, avAfter, lastEv, lastSnd, shotVis3, seated3, pitch3))
                                                            print("[DGR_ST2] CAPTURE_3\n")

                                                            -- 4b. Wait for CheerHoldSeconds timer (1.8s) to advance naturally into next turn
                                                            ExecuteWithDelay(2200, function()
                                                                ExecuteInGameThread(function()
                                                                    local handNext = safeNum(function() return br.RepHandCards:GetArrayNum() end, -1)
                                                                    local shotVisN = safeStr(function() return sc.bShotGlassHeld end)
                                                                    local lastEvN = safeStr(function() return gm.LastAVEventName:ToString() end, "")
                                                                    local lastSndN = safeStr(function() return gm.LastPlayedCombatSoundPath:ToString() end, "")
                                                                    local seatedN = safeStr(function() return sc.bIsSeated end)
                                                                    local pitchN = safeNum(function() return pc:GetControlRotation().Pitch end, -999)
                                                                    print(string.format("[DGR_ST2] NextTurn Phase=%d Hand=%d ShotVis=%s LastEv='%s' LastSnd='%s' Seated=%s Pitch=%.1f\n",
                                                                        safeNum(function() return cr.BattlePhase end),
                                                                        handNext, shotVisN, lastEvN, lastSndN, seatedN, pitchN))
                                                                    print("[DGR_ST2] CAPTURE_3B\n")

                                                                    -- 5. Click Stop Game -> Side A, HUD collapsed
                                                                    ExecuteWithDelay(1000, function()
                                                                        ExecuteInGameThread(function()
                                                                            hud:HandleStopGameClicked()

                                                                            ExecuteWithDelay(1200, function()
                                                                                ExecuteInGameThread(function()
                                                                                    local seated4 = safeStr(function() return sc.bIsSeated end)
                                                                                    local pitch4 = safeNum(function() return pc:GetControlRotation().Pitch end, -999)
                                                                                    print(string.format("[DGR_ST2] AfterStop RoundAct=%s IsSideB=%s HudVis=%s Seated=%s Pitch=%.1f\n",
                                                                                        safeStr(function() return gm.bRoundActive end),
                                                                                        safeStr(function() return bc.bIsSideB end),
                                                                                        safeStr(function() return hud.bLastVisible end),
                                                                                        seated4, pitch4))
                                                                                    print("[DGR_ST2] CAPTURE_4\n")
                                                                                    print("[DGR_ST2] DONE\n")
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

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(4000, function() ExecuteInGameThread(runTest) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_ST2] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host "=== Launching FSD-Win64-Shipping.exe (timeout=${TimeoutSeconds}s, out=$OutDir) ==="
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=1280','-ResY=720','-windowed' -PassThru

    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $done = $false
    $captured = @{}
    $captureMap = @{
        'CAPTURE_1'  = '01_phase1_board_hud.png'
        'CAPTURE_2'  = '02_phase3_shuffled_hud.png'
        'CAPTURE_3'  = '03_after_cheer_hud.png'
        'CAPTURE_3B' = '03b_next_turn_hand.png'
        'CAPTURE_4'  = '04_after_stop_game.png'
    }
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 350
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()

            foreach ($marker in $captureMap.Keys) {
                if (-not $captured[$marker] -and $txt -match "\[DGR_ST2\] $marker") {
                    $proc.Refresh()
                    $hwnd = $proc.MainWindowHandle
                    $pngPath = Join-Path $OutDir $captureMap[$marker]
                    $ok = [Win32DRGCaptureST2]::CaptureWindow($hwnd, $pngPath)
                    $captured[$marker] = $true
                    Write-Host "Captured $marker -> $pngPath (ok=$ok)"
                }
            }

            if ($txt -match '\[DGR_ST2\] DONE') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 6 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32DRGCaptureST2]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32DRGCaptureST2]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
        if ($proc.HasExited) { break }
    }

    if ($proc -and -not $proc.HasExited) {
        $null = $proc.CloseMainWindow()
        if (-not $proc.WaitForExit(8000)) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
    }
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    if (-not (Test-Path $ue4ssLog)) { throw "Observer log not created at $ue4ssLog" }
    Copy-Item $ue4ssLog $OutLogCopy -Force
    $logText = Get-Content $OutLogCopy -Raw

    $newCrashes = if (Test-Path $CrashesDir) {
        Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
    } else { @() }

    $lines = @($logText -split "`r?`n" | Where-Object { $_ -match '\[DGR_ST2\]' })
    Write-Host '=== Observer Output ==='
    $lines | ForEach-Object { Write-Host $_ }

    if ($newCrashes.Count -gt 0) { throw "DRG crashed during Stage 2 verification ($($newCrashes.Count) new crash dir(s))." }
    if (-not $done) { throw "Stage 2 observer did not reach DONE within ${TimeoutSeconds}s. See $OutLogCopy" }

    $initLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] Init ' } | Select-Object -First 1)
    $menuLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] BarMenu ' } | Select-Object -First 1)
    $ph1Line  = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] Phase1 ' } | Select-Object -First 1)
    $ph3Line  = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] Phase3 ' } | Select-Object -First 1)
    $chrLine  = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] AfterCheer ' } | Select-Object -First 1)
    $nxtLine  = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] NextTurn ' } | Select-Object -First 1)
    $stpLine  = [string]($lines | Where-Object { $_ -match '\[DGR_ST2\] AfterStop ' } | Select-Object -First 1)
    $missingRows = @($lines | Where-Object { $_ -match 'Missing DataTable row' })

    $failures = @()
    if (-not $initLine -or $initLine -notmatch 'LloydHidden=([1-9]\d*)' -or $initLine -notmatch 'CombatMode=false') {
        $failures += "Init state mismatch: '$initLine'"
    }
    if (-not $menuLine -or $menuLine -notmatch 'PanelValid=true') {
        $failures += "BarMenuPanel mismatch: '$menuLine'"
    }
    if (-not $ph1Line -or $ph1Line -notmatch 'RoundAct=true' -or $ph1Line -notmatch 'IsSideB=true' -or $ph1Line -notmatch 'MusicCode=[1-9]' -or $ph1Line -notmatch 'Seated=true' -or $ph1Line -notmatch 'Cursor=true' -or $ph1Line -notmatch 'HudValid=true' -or $ph1Line -notmatch 'HudVis=true' -or $ph1Line -notmatch 'Phase=1 ' -or $ph1Line -notmatch 'PourCnt=[1-9]' -or $ph1Line -notmatch 'ImgG=0,0,0' -or $ph1Line -notmatch 'Hand=\d+' -or $ph1Line -notmatch "Coins='.*100'" -or $ph1Line -notmatch "LP='.*0'" -or $ph1Line -notmatch "Fam='.*0 / 6'") {
        $failures += "Phase1 HUD/board mismatch: '$ph1Line'"
    }
    if ($ph1Line -match "TxtG='([^']*)','([^']*)','([^']*)'") {
        $glassNames = @($Matches[1], $Matches[2], $Matches[3])
        foreach ($gn in $glassNames) {
            if (-not $gn -or $gn -eq '?' -or $gn -match '\u0425\u0435\u043b\u043b\u043c\u043e\u0442|\u0425\u0435\u043b\u043b\u0442\u0435\u043a\u0438\u043b\u0430|Hellmouth|Hellquila') {
                $failures += "Phase1 drink name violates MOD_DESIGN_DOC §3.1 (DRG beer required): '$gn' ('$ph1Line')"
            }
        }
    } else {
        $failures += "Phase1 missing TxtG: '$ph1Line'"
    }
    if ($ph1Line -match 'RefCnt=(\d+)') {
        $refCnt = [int]$Matches[1]
        if ($refCnt -lt 1 -or $refCnt -gt 60) {
            $failures += "Phase1 RefCnt out of expected range [1..60]: $refCnt ('$ph1Line')"
        }
    } else {
        $failures += "Phase1 missing RefCnt: '$ph1Line'"
    }
    if (-not $ph3Line -or $ph3Line -notmatch 'Phase=3 ' -or $ph3Line -notmatch 'ImgG=1,1,1' -or $ph3Line -notmatch "TxtG='\?','\?','\?'" -or $ph3Line -notmatch 'Hand=\d+') {
        $failures += "Phase3 shuffled HUD mismatch: '$ph3Line'"
    }
    if (-not $chrLine -or $chrLine -notmatch 'Ph5=5 ' -or $chrLine -notmatch 'PhNow=7 ' -or $chrLine -notmatch "LastEv='Cheer'" -or $chrLine -notmatch "LastSnd='.*SW_DGR_CheersReaction" -or $chrLine -notmatch 'ShotVis=true' -or $chrLine -notmatch 'Seated=true') {
        $failures += "AfterCheer mismatch: '$chrLine'"
    }
    if ($chrLine -match 'AVBefore=(\d+)\s+AVAfter=(\d+)') {
        if ([int]$Matches[2] -le [int]$Matches[1]) {
            $failures += "AVEventCount did not increment after Cheer: '$chrLine'"
        }
    }
    if (-not $nxtLine -or $nxtLine -notmatch 'Phase=(1|10) ' -or $nxtLine -notmatch 'Hand=([1-9]\d*)' -or $nxtLine -notmatch 'ShotVis=false' -or $nxtLine -notmatch 'Seated=true') {
        $failures += "NextTurn mismatch: '$nxtLine'"
    }
    if (-not $stpLine -or $stpLine -notmatch 'RoundAct=false' -or $stpLine -notmatch 'IsSideB=false' -or $stpLine -notmatch 'HudVis=false' -or $stpLine -notmatch 'Seated=false') {
        $failures += "AfterStop mismatch: '$stpLine'"
    }
    if ($missingRows.Count -gt 0) {
        $failures += "Missing DataTable row errors logged: $($missingRows -join ' | ')"
    }
    foreach ($png in $captureMap.Values) {
        $p = Join-Path $OutDir $png
        if (-not (Test-Path $p) -or (Get-Item $p).Length -lt 5000) {
            $failures += "Screenshot missing or empty: $p"
        }
    }

    if ($failures.Count -gt 0) {
        throw ("Stage 2 E2E assertions failed:`n - " + ($failures -join "`n - "))
    }

    Write-Host "VERIFY_STAGE2_DRG_PASS (out=$OutDir)"
}
finally {
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }

    if ($HadModsPak) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) {
            throw "CRITICAL: mods_P.pak restore SHA256 mismatch!"
        }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
        Write-Host "Restored original mods_P.pak (SHA256 verified: $restoredHash)."
    } else {
        if (Test-Path $ModsPak) { Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue }
    }
}
