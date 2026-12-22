<#
.SYNOPSIS
  Real DRG client E2E verification for v0.23.0 (Stage 3, part 1: diegetic 3D screens, localized BarMenu, SubUV top-edge fix).
  Zero Synthetic Bypass: uses real BarUsable:BeginUse -> W_DGR_BarMenuPanel::HandleStartContinueClicked ->
  W_DGR_PlayerHUD click handlers (including StandUp -> Spectator view -> CounterUsable:BeginUse -> Cheer -> StopGame).
  Captures 5 real DRG window PNG screenshots into -OutDir (defaults to $env:TEMP\dgr_v23_e2e).
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [string]$OutDir = '',
    [int]$TimeoutSeconds = 180
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Mod_v023_P.pak' }
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'dgr_v23_e2e' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $OutDir 'drg_v23_e2e.log'

if (-not (Test-Path $PakPath)) { throw "v0.23.0 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_v23_drg.ps1.'
}

# Resolve real Python 3.10+ (skip broken WindowsApps alias if present)
$PyExe = 'C:\Users\OfflineJust\AppData\Local\Python\pythoncore-3.14-64\python.exe'
if (-not (Test-Path $PyExe)) { $PyExe = 'python' }

# 1. Static + post-pack integrity gate
& $PyExe (Join-Path $RepoRoot 'scripts\check_dgr_integrity.py') --stage 2 --pak $PakPath
if ($LASTEXITCODE -ne 0) { throw "check_dgr_integrity.py --stage 2 --pak failed" }

$DstDwmapi = Join-Path $BinDir 'dwmapi.dll'
$DstUe4ss = Join-Path $BinDir 'ue4ss'
$DstSteamAppId = Join-Path $BinDir 'steam_appid.txt'
$HadSteamAppId = Test-Path $DstSteamAppId
if (Test-Path $DstDwmapi) { throw "Refusing to overwrite existing $DstDwmapi" }

$BackupPak = Join-Path $env:TEMP ("drg_mods_P_backup_v23_{0}.pak" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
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

public static class Win32DRGCaptureV23 {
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
                    ok = PrintWindow(hWnd, hdc, 2);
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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRV23Observer\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRV23Observer\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_V23] Ready\n")
local tested = false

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
    local seats = FindAllOf("BP_DGR_SeatController_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local pcs = FindAllOf("PlayerController")
    if not gms or #gms < 1 or not cores or #cores < 1 or not bridges or #bridges < 1
       or not femmes or #femmes < 1 or not counters or #counters < 1
       or not seats or #seats < 1 or not bars or #bars < 1 or not pcs or #pcs < 1 then
        print(string.format("[DGR_V23] Waiting gm=%d cr=%d br=%d fm=%d bc=%d sc=%d bar=%d pc=%d\n",
            gms and #gms or 0, cores and #cores or 0, bridges and #bridges or 0,
            femmes and #femmes or 0, counters and #counters or 0, seats and #seats or 0,
            bars and #bars or 0, pcs and #pcs or 0))
        return
    end
    tested = true

    local gm, cr, br, fm, bc, sc, bar, pc = gms[1], cores[1], bridges[1], femmes[1], counters[1], seats[1], bars[1], pcs[1]
    local pawn = pc:K2_GetPawn()
    print(string.format("[DGR_V23] Init LloydHidden=%d CombatMode=%s BackroomState=%d CounterPrompt='%s'\n",
        safeNum(function() return gm.LloydHiddenCount end, 0),
        safeStr(function() return fm.bCombatMode end, "ERR"),
        safeNum(function() return fm.BackroomState end, -1),
        safeStr(function() return bc.CounterUsable.UseText:ToString() end, "")))

    -- 1. Open real UI_Bar_OrderMenu via vanilla BarUsable:BeginUse
    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then
        bar.BarUsable:BeginUse(pawn, 0)
    end

    ExecuteWithDelay(1100, function()
        ExecuteInGameThread(function()
            local panel = br.InjectedBarMenuPanel
            local pValid = (panel and panel:IsValid()) and true or false
            local sTxt = pValid and safeText(panel.StartContinueText) or ""
            local hTxt = pValid and safeText(panel.HardModeLabel) or ""
            local cTxt = pValid and safeText(panel.CashOutText) or ""
            print(string.format("[DGR_V23] BarMenu PanelValid=%s Start='%s' Hard='%s' Cash='%s'\n",
                tostring(pValid), sTxt, hTxt, cTxt))
            print("[DGR_V23] CAPTURE_1\n")
            if not pValid then print("[DGR_V23] DONE\n"); return end

            -- 2. Wait 800ms so CAPTURE_1 catches the open BarMenu before starting round
            ExecuteWithDelay(800, function()
                ExecuteInGameThread(function()
                    panel:HandleStartContinueClicked()

                    ExecuteWithDelay(2600, function()
                        ExecuteInGameThread(function()
                            local hud = br.PlayerHUDWidget
                            local hValid = (hud and hud:IsValid()) and true or false
                            local gfl = StaticFindObject("/Script/FSD.Default__GameFunctionLibrary")
                            local wm = (gfl and gfl:IsValid()) and gfl:GetWindowManager(pc) or nil
                            local wmOpen1 = (wm and wm:IsValid() and hValid) and safeStr(function() return wm:IsWindowOpen(hud) end, "ERR") or "NO_WM"
                            local inVP1 = hValid and safeStr(function() return hud:IsInViewport() end, "ERR") or "false"
                            local hVis1 = hValid and safeNum(function() return hud:GetVisibility() end, -1) or -1
                            local botVis1 = hValid and safeNum(function() return hud.BottomPanel:GetVisibility() end, -1) or -1
                            local playVis1 = hValid and safeNum(function() return hud.BtnPlayBoard:GetVisibility() end, -1) or -1
                            local playTxt1 = hValid and safeText(hud.TxtPlayBoard) or ""
                            local lVis = safeStr(function() return bc.LeftScreenWidget:IsVisible() end, "false")
                            local rVis = safeStr(function() return bc.RightScreenWidget:IsVisible() end, "false")
                            local lObj = safeStr(function() local u = bc.LeftScreenWidget:GetUserWidgetObject(); return (u and u:IsValid()) and "true" or "false" end, "false")
                            local rObj = safeStr(function() local u = bc.RightScreenWidget:GetUserWidgetObject(); return (u and u:IsValid()) and "true" or "false" end, "false")
                            local b0 = bc.GlassBadge0:GetUserWidgetObject()
                            local b1 = bc.GlassBadge1:GetUserWidgetObject()
                            local b2 = bc.GlassBadge2:GetUserWidgetObject()
                            local gt0 = (b0 and b0:IsValid()) and safeStr(function() return b0.LastDrinkName:ToString() end, "") or ""
                            local gt1 = (b1 and b1:IsValid()) and safeStr(function() return b1.LastDrinkName:ToString() end, "") or ""
                            local gt2 = (b2 and b2:IsValid()) and safeStr(function() return b2.LastDrinkName:ToString() end, "") or ""
                            local bVis = string.format("%s,%s,%s",
                                safeStr(function() return bc.GlassBadge0:IsVisible() end, "false"),
                                safeStr(function() return bc.GlassBadge1:IsVisible() end, "false"),
                                safeStr(function() return bc.GlassBadge2:IsVisible() end, "false"))
                            print(string.format("[DGR_V23] Phase1 IsSideB=%s Seated=%s HudValid=%s WMOpen=%s InVP=%s Vis=%d BotVis=%d PlayVis=%d PlayTxt='%s' ScrRef=%d ScrRev=%d HasSeat=%s PlCoins=%d LVis=%s RVis=%s LObj=%s RObj=%s BVis=%s TxtG='%s','%s','%s'\n",
                                safeStr(function() return bc.bIsSideB end),
                                safeStr(function() return sc.bIsSeated end),
                                tostring(hValid),
                                wmOpen1,
                                inVP1, hVis1, botVis1, playVis1, playTxt1,
                                safeNum(function() return bc.DiegeticScreenRefreshCount end, 0),
                                safeNum(function() return gm.RepDiegeticScreenRevision end, 0),
                                safeStr(function() return gm.bRepHasSeatedPlayer end, "false"),
                                safeNum(function() return gm.RepActivePlayerCoins end, -1),
                                lVis, rVis, lObj, rObj, bVis, gt0, gt1, gt2))
                    -- Log any nearby unhidden actors with 'banner/yule/xmas/snow/garland' in name (diagnostics)
                    pcall(function()
                        local all = FindAllOf("Actor")
                        if all then
                            for _, a in ipairs(all) do
                                if a and a:IsValid() then
                                    local nm = a:GetFName():ToString()
                                    local nl = nm:lower()
                                    if (nl:find("yule") or nl:find("banner") or nl:find("xmas") or nl:find("holiday") or nl:find("garland")) then
                                        print(string.format("[DGR_V23] SeaActor '%s' Hidden=%s\n", nm, tostring(a.bHidden)))
                                    end
                                    if not a.bHidden and not nl:find("bp_dgr_") and not nl:find("bp_spacerig_bar") and not nl:find("sm_bar_2") then
                                        local l = a:K2_GetActorLocation()
                                        local dx, dy, dz = l.X - 2180.0, l.Y - (-690.0), l.Z - (-680.0)
                                        if (dx*dx + dy*dy + dz*dz) <= (220.0 * 220.0) then
                                            print(string.format("[DGR_V23] RightEdgeActor '%s' (%.0f,%.0f,%.0f)\n", nm, l.X, l.Y, l.Z))
                                        end
                                    end
                                end
                            end
                        end
                    end)
                    print("[DGR_V23] CAPTURE_2\n")
                    if not hValid then print("[DGR_V23] DONE\n"); return end

                    -- 3. Stand Up in safe window (Phase 1) via bound BtnStandUp.OnClicked delegate -> spectator view!
                    ExecuteWithDelay(1000, function()
                        ExecuteInGameThread(function()
                            hud.BtnStandUp.OnClicked:Broadcast()

                            ExecuteWithDelay(1200, function()
                                ExecuteInGameThread(function()
                                    local wmOpen3 = (wm and wm:IsValid()) and safeStr(function() return wm:IsWindowOpen(hud) end, "ERR") or "NO_WM"
                                    print(string.format("[DGR_V23] Spectator IsSideB=%s Seated=%s HudVis=%s WMOpen=%s LVis=%s RVis=%s ScrRef=%d\n",
                                        safeStr(function() return bc.bIsSideB end),
                                        safeStr(function() return sc.bIsSeated end),
                                        safeStr(function() return hud.bLastVisible end),
                                        wmOpen3,
                                        safeStr(function() return bc.LeftScreenWidget:IsVisible() end, "false"),
                                        safeStr(function() return bc.RightScreenWidget:IsVisible() end, "false"),
                                        safeNum(function() return bc.DiegeticScreenRefreshCount end, 0)))
                                    print("[DGR_V23] CAPTURE_3\n")

                                    -- Wait 900ms after CAPTURE_3 so screenshot finishes BEFORE re-seating!
                                    ExecuteWithDelay(900, function()
                                        ExecuteInGameThread(function()
                                            -- 4. Re-seat via real CounterUsable:BeginUse -> BtnPlayBoard.OnClicked -> BtnProceedGlass.OnClicked -> Hover(1) -> Click(0)
                                            local p2 = pc:K2_GetPawn()
                                            if p2 and p2:IsValid() and bc.CounterUsable and bc.CounterUsable:IsValid() then
                                                bc.CounterUsable:BeginUse(p2, 0)
                                            end

                                            ExecuteWithDelay(1200, function()
                                                ExecuteInGameThread(function()
                                                    hud.BtnPlayBoard.OnClicked:Broadcast()

                                                    ExecuteWithDelay(1000, function()
                                                        ExecuteInGameThread(function()
                                                            hud.BtnProceedGlass.OnClicked:Broadcast()

                                                            ExecuteWithDelay(900, function()
                                                                ExecuteInGameThread(function()
                                                                    -- Test real hover ring + 3D glass lift on middle shot (index 1)
                                                                    hud:HandleGlassHovered(1)

                                                                    ExecuteWithDelay(650, function()
                                                                        ExecuteInGameThread(function()
                                                                            local ring1 = safeStr(function() return bc.ShotRing1:IsVisible() end, "false")
                                                                            local z1 = safeNum(function() return bc.ShotGlass1.RelativeLocation.Z end, -1)
                                                                            local hovIdx = safeNum(function() return bc.RepHoveredGlassIdx end, -9)
                                                                            print(string.format("[DGR_V23] Hover Ph=%d HovIdx=%d Ring1=%s Shot1Z=%.2f Sub='%s'\n",
                                                                                safeNum(function() return cr.BattlePhase end),
                                                                                hovIdx, ring1, z1,
                                                                                safeStr(function() return gm.SubtitlesWidget.LastDisplayedText:ToString() end, "")))
                                                                            print("[DGR_V23] CAPTURE_4_HOVER\n")

                                                                            -- Wait 900ms so screenshot captures the glowing ring + lifted glass BEFORE clicking!
                                                                            ExecuteWithDelay(900, function()
                                                                                ExecuteInGameThread(function()
                                                                                    local refBefore = safeNum(function() return bc.DiegeticScreenRefreshCount end, 0)
                                                                                    hud:HandleGlassUnhovered(1)
                                                                                    hud.BtnGlass0.OnClicked:Broadcast()

                                                                                    ExecuteWithDelay(900, function()
                                                                                        ExecuteInGameThread(function()
                                                                                            local refAfter = safeNum(function() return bc.DiegeticScreenRefreshCount end, 0)
                                                                                            print(string.format("[DGR_V23] Cheer Ph=%d RefBefore=%d RefAfter=%d FamAlc=%d ShotHeld=%s Clip='%s'\n",
                                                                                                safeNum(function() return cr.BattlePhase end),
                                                                                                refBefore, refAfter,
                                                                                                safeNum(function() return cr.FamCurrentAlcohol end),
                                                                                                safeStr(function() return sc.bShotGlassHeld end),
                                                                                                safeStr(function() return fm.CurrentClipRowName:ToString() end)))
                                                                                            print("[DGR_V23] CAPTURE_4_CHEER\n")

                                                                                            -- 5. Stop Game via bound BtnStopGame.OnClicked delegate -> Side A, screens hidden
                                                                                            ExecuteWithDelay(900, function()
                                                                                                ExecuteInGameThread(function()
                                                                                                    hud.BtnStopGame.OnClicked:Broadcast()

                                                                                                    ExecuteWithDelay(1400, function()
                                                                                                        ExecuteInGameThread(function()
                                                                                                            local subVis = safeNum(function() return gm.SubtitlesWidget.SubtitleContainer:GetVisibility() end, -1)
                                                                                                            print(string.format("[DGR_V23] AfterStop RoundAct=%s IsSideB=%s LVis=%s RVis=%s Combat=%s Backroom=%d SubVis=%d\n",
                                                                                                                safeStr(function() return gm.bRoundActive end),
                                                                                                                safeStr(function() return bc.bIsSideB end),
                                                                                                                safeStr(function() return bc.LeftScreenWidget:IsVisible() end, "false"),
                                                                                                                safeStr(function() return bc.RightScreenWidget:IsVisible() end, "false"),
                                                                                                                safeStr(function() return fm.bCombatMode end),
                                                                                                                safeNum(function() return fm.BackroomState end, -1),
                                                                                                                subVis))
                                                                                                            print("[DGR_V23] CAPTURE_5\n")
                                                                                                            print("[DGR_V23] DONE\n")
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
    ExecuteWithDelay(7000, function() ExecuteInGameThread(runTest) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    print(string.format("[DGR_V23] PrintString: %s\n", InString:get():ToString()))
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
        'CAPTURE_1'       = '01_barmenu_side_a.png'
        'CAPTURE_2'       = '02_phase1_3d_screens.png'
        'CAPTURE_3'       = '03_spectator_3d_screens.png'
        'CAPTURE_4_HOVER' = '04_hover_ring_lift.png'
        'CAPTURE_4_CHEER' = '04b_cheer_screens_femme.png'
        'CAPTURE_5'       = '05_after_stop_side_a.png'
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
                if (-not $captured[$marker] -and $txt -match "\[DGR_V23\] $marker") {
                    $proc.Refresh()
                    $hwnd = $proc.MainWindowHandle
                    $pngPath = Join-Path $OutDir $captureMap[$marker]
                    $ok = [Win32DRGCaptureV23]::CaptureWindow($hwnd, $pngPath)
                    $captured[$marker] = $true
                    Write-Host "Captured $marker -> $pngPath (ok=$ok)"
                }
            }

            if ($txt -match '\[DGR_V23\] DONE') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 6 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32DRGCaptureV23]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32DRGCaptureV23]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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

    $lines = @($logText -split "`r?`n" | Where-Object { $_ -match '\[DGR_V23\]' })
    Write-Host '=== Observer Output ==='
    $lines | ForEach-Object { Write-Host $_ }

    if ($newCrashes.Count -gt 0) { throw "DRG crashed during v0.23.0 verification ($($newCrashes.Count) new crash dir(s))." }
    if (-not $done) { throw "v0.23.0 observer did not reach DONE within ${TimeoutSeconds}s. See $OutLogCopy" }

    $initLine = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] Init ' } | Select-Object -First 1)
    $menuLine = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] BarMenu ' } | Select-Object -First 1)
    $ph1Line  = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] Phase1 ' } | Select-Object -First 1)
    $spcLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] Spectator ' } | Select-Object -First 1)
    $hovLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] Hover ' } | Select-Object -First 1)
    $chrLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] Cheer ' } | Select-Object -First 1)
    $stpLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V23\] AfterStop ' } | Select-Object -First 1)
    $missingRows = @($lines | Where-Object { $_ -match 'Missing DataTable row' })

    $failures = @()
    if (-not $initLine -or $initLine -notmatch 'LloydHidden=([1-9]\d*)' -or $initLine -notmatch 'CombatMode=false' -or $initLine -notmatch 'BackroomState=0' -or $initLine -notmatch "CounterPrompt='[^']+'") {
        $failures += "Init state mismatch: '$initLine'"
    }
    if (-not $menuLine -or $menuLine -notmatch 'PanelValid=true' -or $menuLine -notmatch "Start='[^']+'") {
        $failures += "BarMenuPanel mismatch: '$menuLine'"
    }
    if (-not $ph1Line -or $ph1Line -notmatch 'IsSideB=true' -or $ph1Line -notmatch 'Seated=true' -or $ph1Line -notmatch 'HudValid=true' -or $ph1Line -notmatch 'WMOpen=true' -or $ph1Line -notmatch 'InVP=true' -or $ph1Line -notmatch 'LVis=true' -or $ph1Line -notmatch 'RVis=true' -or $ph1Line -notmatch 'LObj=true' -or $ph1Line -notmatch 'RObj=true' -or $ph1Line -notmatch 'ScrRef=([1-9]\d*)' -or $ph1Line -notmatch 'ScrRev=([1-9]\d*)' -or $ph1Line -notmatch 'HasSeat=true' -or $ph1Line -notmatch 'PlCoins=100') {
        $failures += "Phase1 3D screens mismatch: '$ph1Line'"
    }
    if ($ph1Line -match "TxtG='([^']*)','([^']*)','([^']*)'") {
        foreach ($gn in @($Matches[1], $Matches[2], $Matches[3])) {
            if (-not $gn -or $gn -eq '?' -or $gn -match '\u0425\u0435\u043b\u043b\u043c\u043e\u0442|\u0425\u0435\u043b\u043b\u0442\u0435\u043a\u0438\u043b\u0430|Hellmouth|Hellquila') {
                $failures += "Phase1 drink name violates MOD_DESIGN_DOC §3.1: '$gn'"
            }
        }
    }
    if (-not $spcLine -or $spcLine -notmatch 'IsSideB=true' -or $spcLine -notmatch 'Seated=false' -or $spcLine -notmatch 'HudVis=false' -or $spcLine -notmatch 'WMOpen=false' -or $spcLine -notmatch 'LVis=true' -or $spcLine -notmatch 'RVis=true') {
        $failures += "Spectator view mismatch: '$spcLine'"
    }
    if (-not $hovLine -or $hovLine -notmatch 'Ring1=true' -or $hovLine -notmatch 'HovIdx=1') {
        $failures += "Hover ring/lift mismatch: '$hovLine'"
    }
    if (-not $chrLine -or $chrLine -notmatch 'Ph=7 ' -or $chrLine -notmatch 'ShotHeld=true') {
        $failures += "Cheer state mismatch: '$chrLine'"
    }
    if ($chrLine -match 'RefBefore=(\d+)\s+RefAfter=(\d+)' -and [int]$Matches[2] -le [int]$Matches[1]) {
        $failures += "DiegeticScreenRefreshCount did not increment after Cheer: '$chrLine'"
    }
    if (-not $stpLine -or $stpLine -notmatch 'RoundAct=false' -or $stpLine -notmatch 'IsSideB=false' -or $stpLine -notmatch 'LVis=false' -or $stpLine -notmatch 'RVis=false' -or $stpLine -notmatch 'Combat=false' -or $stpLine -notmatch 'SubVis=1') {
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
        throw ("v0.23.0 E2E assertions failed:`n - " + ($failures -join "`n - "))
    }

    Write-Host "VERIFY_V23_DRG_PASS (out=$OutDir)"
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
