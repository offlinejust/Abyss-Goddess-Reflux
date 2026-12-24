<#
.SYNOPSIS
  Real DRG client E2E verification for v0.24.0 (DGR dwarf hand animations, hand choice UI, trick props, candelabra symmetry).
  Uses real BarUsable:BeginUse -> W_DGR_BarMenuPanel::HandleStartContinueClicked -> W_DGR_PlayerHUD hand choice buttons.
  Captures real DRG window PNG screenshots into -OutDir (defaults to $env:TEMP\dgr_v24_e2e).
  Per AMENDMENT 7: leaves -PakPath integrated in mods_P.pak after cleanup of temporary UE4SS observer files.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [string]$OutDir = '',
    [int]$TimeoutSeconds = 200
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Mod_v024_P.pak' }
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'dgr_v24_e2e' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $OutDir 'drg_v24_e2e.log'

if (-not (Test-Path $PakPath)) { throw "v0.24.0 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_v24_drg.ps1.'
}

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
if (Test-Path $DstUe4ss) { throw "Refusing to reuse existing observer directory $DstUe4ss; remove the previous test observer first." }
if (Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue) { throw 'DRG is already running; close it before starting verification.' }

$StartTime = Get-Date
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$proc = $null

Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class Win32DRGCaptureV24 {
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
    Write-Host "=== Integrating $PakPath via MINT CLI (will stay installed per AMENDMENT 7) ==="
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
        if ([string]::IsNullOrWhiteSpace($ini)) { throw "Observer configuration is empty: $iniPath" }
        $ini = $ini -replace 'GuiConsoleEnabled\s*=\s*1', 'GuiConsoleEnabled = 0'
        $ini = $ini -replace 'GuiConsoleVisible\s*=\s*1', 'GuiConsoleVisible = 0'
        $ini = $ini -replace 'ConsoleEnabled\s*=\s*1', 'ConsoleEnabled = 0'
        [System.IO.File]::WriteAllText($iniPath, $ini, $utf8NoBom)
    }

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRV24Observer\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRV24Observer\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_V24] Ready\n")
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

local function step(delayMs, fn)
    ExecuteWithDelay(delayMs, function()
        ExecuteInGameThread(function()
            local ok, err = pcall(fn)
            if not ok then
                print(string.format("[DGR_V24] LUA_ERR: %s\n", tostring(err)))
                print("[DGR_V24] DONE\n")
            end
        end)
    end)
end

local function runCompletionProbes(br, fm, cr, pawn)
    br:Client_NotifyLiverLevelUp(1, 2, 15, 16, 3, 3, 1, 1, 1, 1, 3, 3)
    fm:PlayVfxFlipbook(FName("PF_FAM_TRICK_TYPE_RULE"))
    step(500, function()
        local toast = br.LevelUpToastWidget
        print(string.format("[DGR_V24] FinalToastVfx toast=%s lines=%d vfx=%s\n",
            safeStr(function() return toast.bToastActive end),
            safeNum(function() return toast.ActiveLineCount end),
            safeStr(function() return fm.bVfxPlaying end)))
        print("[DGR_V24] CAPTURE_FINAL_TOAST_VFX\n")
        step(2000, function()
            fm:StartNormalDefeatPuke(1, 1)
            local duration = fm.TotalFrames / fm.CurrentFPS
            local controllers = FindAllOf("BP_DGR_DrinkVFXController_C")
            if not controllers or #controllers < 1 then error("Missing DrinkVFXController") end
            local vfx = controllers[1]
            vfx:Multicast_PlayDrinkVFX(pawn, 40)
            step(500, function()
                local audio = vfx.ActiveAudioComp
                local started = audio and audio:IsValid() and audio:IsPlaying() or false
                cr:CleanupRoundVisuals()
                local cleared = not vfx.ActiveAudioComp or not vfx.ActiveAudioComp:IsValid()
                print(string.format("[DGR_V24] FinalShotAudio started=%s cleared=%s\n", tostring(started), tostring(cleared)))
                print(string.format("[DGR_V24] FinalDefeat active=%s looping=%s duration=%.3f\n",
                    safeStr(function() return fm.bDefeatSequenceActive end),
                    safeStr(function() return fm.bCurrentLooping end), duration))
                print("[DGR_V24] CAPTURE_FINAL_DEFEAT\n")
                step(math.max(100, math.ceil(duration * 1000)), function()
                    print(string.format("[DGR_V24] FinalDrunkHold active=%s looping=%s remaining=%.2f\n",
                        safeStr(function() return fm.bDefeatSequenceActive end),
                        safeStr(function() return fm.bCurrentLooping end),
                        safeNum(function() return fm.DefeatHoldRemaining end)))
                    print("[DGR_V24] CAPTURE_FINAL_DRUNK_HOLD\n")
                    step(5500, function()
                        print(string.format("[DGR_V24] FinalStanding active=%s combat=%s\n",
                            safeStr(function() return fm.bDefeatSequenceActive end),
                            safeStr(function() return fm.bCombatMode end)))
                        print("[DGR_V24] DONE\n")
                    end)
                end)
            end)
        end)
    end)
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
        return
    end
    tested = true

    local gm, cr, br, fm, bc, sc, bar, pc = gms[1], cores[1], bridges[1], femmes[1], counters[1], seats[1], bars[1], pcs[1]
    local pawn = pc:K2_GetPawn()
    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then
        bar.BarUsable:BeginUse(pawn, 0)
    end

    step(1200, function()
        local panel = br.InjectedBarMenuPanel
        if not panel or not panel:IsValid() then
            print("[DGR_V24] BarMenu invalid\n")
            print("[DGR_V24] DONE\n")
            return
        end
        panel:HandleStartContinueClicked()

        step(2800, function()
            local hud = br.PlayerHUDWidget
            local hValid = (hud and hud:IsValid()) and true or false
            if not hValid then
                print("[DGR_V24] HUD invalid\n")
                print("[DGR_V24] DONE\n")
                return
            end

            print(string.format("[DGR_V24] Phase1 Ph=%d Mode=%d LBoxVis=%d RBoxVis=%d LTxt='%s' RTxt='%s' CoinVis=%d Cost='%s' PlayOldVis=%d RrOldVis=%d\n",
                safeNum(function() return cr.BattlePhase end),
                safeNum(function() return hud.ActiveChoiceMode end),
                safeNum(function() return hud.BoxHandChoiceLeft:GetVisibility() end),
                safeNum(function() return hud.BoxHandChoiceRight:GetVisibility() end),
                safeText(hud.TxtHandLeft),
                safeText(hud.TxtHandRight),
                safeNum(function() return hud.BoxCoinLeft:GetVisibility() end),
                safeText(hud.TxtCoinLeft),
                safeNum(function() return hud.BtnPlayBoard:GetVisibility() end),
                safeNum(function() return hud.BtnRerollBoard:GetVisibility() end)))
            print("[DGR_V24] CAPTURE_P1_IDLE\n")

            -- Hover left hand
            step(900, function()
                hud.BtnHandLeft.OnHovered:Broadcast()
                step(600, function()
                    print(string.format("[DGR_V24] HoverL hov=%s alpha=%.2f\n",
                        safeStr(function() return hud.bHandLeftHovered end),
                        safeNum(function() return hud.HandLeftHoverAlpha end)))
                    print("[DGR_V24] CAPTURE_P1_HOVER_L\n")

                    -- Unhover left, hover right
                    step(800, function()
                        hud.BtnHandLeft.OnUnhovered:Broadcast()
                        hud.BtnHandRight.OnHovered:Broadcast()
                        step(600, function()
                            print(string.format("[DGR_V24] HoverR hov=%s alpha=%.2f\n",
                                safeStr(function() return hud.bHandRightHovered end),
                                safeNum(function() return hud.HandRightHoverAlpha end)))
                            print("[DGR_V24] CAPTURE_P1_HOVER_R\n")

                            -- Click right hand ("Play") -> Phase 3 right-only hand + 3D card fan
                            step(800, function()
                                hud.BtnHandRight.OnClicked:Broadcast()
                                step(1500, function()
                                    print(string.format("[DGR_V24] Phase3 Ph=%d Mode=%d LBoxVis=%d RBoxVis=%d RTxt='%s' ProcOldVis=%d HandLen=%d\n",
                                        safeNum(function() return cr.BattlePhase end),
                                        safeNum(function() return hud.ActiveChoiceMode end),
                                        safeNum(function() return hud.BoxHandChoiceLeft:GetVisibility() end),
                                        safeNum(function() return hud.BoxHandChoiceRight:GetVisibility() end),
                                        safeText(hud.TxtHandRight),
                                        safeNum(function() return hud.BtnProceedGlass:GetVisibility() end),
                                        safeNum(function() return hud.LocalHandLen end)))
                                    print("[DGR_V24] CAPTURE_P3_RIGHT_ONLY\n")

                                    -- Click right hand ("Сыграть") -> Phase 5 select shot
                                    step(900, function()
                                        hud.BtnHandRight.OnClicked:Broadcast()
                                        step(1100, function()
                                            hud:HandleGlassClicked(0)
                                            step(450, function()
                                                print(string.format("[DGR_V24] Cheer Ph=%d ShotHeld=%s\n",
                                                    safeNum(function() return cr.BattlePhase end),
                                                    safeStr(function() return sc.bShotGlassHeld end)))
                                                print("[DGR_V24] CAPTURE_CHEER\n")

                                                step(1050, function()
                                                    print("[DGR_V24] CAPTURE_DRINK\n")

                                                    -- Direct gesture visual probes for 3D trick props (Check=Lighter, Breakthrough=Hammer, CoolOff=Icepick)
                                                    step(1600, function()
                                                        sc:Multicast_PlayDGRGesture(FName("Check"), false)
                                                        step(900, function()
                                                            print("[DGR_V24] PROBE_CHECK\n")
                                                            print("[DGR_V24] CAPTURE_PROP_LIGHTER\n")

                                                            step(1200, function()
                                                                sc:Multicast_PlayDGRGesture(FName("Breakthrough"), false)
                                                                step(900, function()
                                                                    print("[DGR_V24] PROBE_BREAKTHROUGH\n")
                                                                    print("[DGR_V24] CAPTURE_PROP_HAMMER\n")

                                                                    step(1200, function()
                                                                        sc:Multicast_PlayDGRGesture(FName("CoolOff"), false)
                                                                        step(900, function()
                                                                            print("[DGR_V24] PROBE_COOLOFF\n")
                                                                            print("[DGR_V24] CAPTURE_PROP_ICEPICK\n")

                                                                            -- Stop game via confirmation modal hand choices (StopGame -> ConfirmStopYes)
                                                                            step(1000, function()
                                                                                hud.BtnStopGame.OnClicked:Broadcast()
                                                                                step(500, function()
                                                                                    print(string.format("[DGR_V24] ConfirmStop Mode=%d L='%s' R='%s'\n",
                                                                                        safeNum(function() return hud.ActiveChoiceMode end),
                                                                                        safeText(hud.TxtHandLeft),
                                                                                        safeText(hud.TxtHandRight)))
                                                                                    hud.BtnHandRight.OnClicked:Broadcast()
                                                                                    step(1200, function()
                                                                                        print(string.format("[DGR_V24] AfterStop RoundAct=%s IsSideB=%s\n",
                                                                                            safeStr(function() return gm.bRoundActive end),
                                                                                            safeStr(function() return bc.bIsSideB end)))
                                                                                        runCompletionProbes(br, fm, cr, pawn)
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
    ExecuteWithDelay(7500, function() ExecuteInGameThread(runTest) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    print(string.format("[DGR_V24] PrintString: %s\n", InString:get():ToString()))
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
        'CAPTURE_P1_IDLE'       = '01_phase1_hands_idle.png'
        'CAPTURE_P1_HOVER_L'    = '02_phase1_hover_left.png'
        'CAPTURE_P1_HOVER_R'    = '03_phase1_hover_right.png'
        'CAPTURE_P3_RIGHT_ONLY' = '04_phase3_right_only_fan.png'
        'CAPTURE_CHEER'         = '05_cheer_shot.png'
        'CAPTURE_DRINK'         = '06_drink_shot.png'
        'CAPTURE_PROP_LIGHTER'  = '07_prop_lighter.png'
        'CAPTURE_PROP_HAMMER'   = '08_prop_hammer.png'
        'CAPTURE_PROP_ICEPICK'  = '09_prop_icepick.png'
        'CAPTURE_FINAL_TOAST_VFX' = '10_levelup_trick_vfx.png'
        'CAPTURE_FINAL_DEFEAT' = '11_femme_full_defeat.png'
        'CAPTURE_FINAL_DRUNK_HOLD' = '12_femme_drunk_hold.png'
    }
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 200
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()

            foreach ($marker in $captureMap.Keys) {
                if (-not $captured[$marker] -and $txt -match "\[DGR_V24\] $marker") {
                    $proc.Refresh()
                    $hwnd = $proc.MainWindowHandle
                    $pngPath = Join-Path $OutDir $captureMap[$marker]
                    $ok = [Win32DRGCaptureV24]::CaptureWindow($hwnd, $pngPath)
                    $captured[$marker] = $true
                    Write-Host "Captured $marker -> $pngPath (ok=$ok)"
                }
            }

            if ($txt -match '\[DGR_V24\] DONE') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 6 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32DRGCaptureV24]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32DRGCaptureV24]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
        if ($proc.HasExited) { break }
    }

    if ($proc -and -not $proc.HasExited) {
        $null = $proc.CloseMainWindow()
        if (-not $proc.WaitForExit(8000)) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
    }
    Start-Sleep -Seconds 2

    if (-not (Test-Path $ue4ssLog)) { throw "Observer log not created at $ue4ssLog" }
    Copy-Item $ue4ssLog $OutLogCopy -Force
    $logText = Get-Content $OutLogCopy -Raw

    $newCrashes = if (Test-Path $CrashesDir) {
        Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
    } else { @() }

    $lines = @($logText -split "`r?`n" | Where-Object { $_ -match '\[DGR_V24\]' })
    Write-Host '=== Observer Output ==='
    $lines | ForEach-Object { Write-Host $_ }

    if ($newCrashes.Count -gt 0) { throw "DRG crashed during v0.24.0 verification ($($newCrashes.Count) new crash dir(s))." }
    if (-not $done) { throw "v0.24.0 observer did not reach DONE within ${TimeoutSeconds}s. See $OutLogCopy" }

    $p1Line   = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] Phase1 ' } | Select-Object -First 1)
    $hovLLine = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] HoverL ' } | Select-Object -First 1)
    $hovRLine = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] HoverR ' } | Select-Object -First 1)
    $p3Line   = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] Phase3 ' } | Select-Object -First 1)
    $chrLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] Cheer ' } | Select-Object -First 1)
    $cfmLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] ConfirmStop ' } | Select-Object -First 1)
    $stpLine  = [string]($lines | Where-Object { $_ -match '\[DGR_V24\] AfterStop ' } | Select-Object -First 1)
    $errLines = @($lines | Where-Object { $_ -match 'LUA_ERR' })

    $failures = @()
    foreach ($expect in @(
        'FinalToastVfx toast=true lines=2 vfx=true',
        'FinalShotAudio started=true cleared=true',
        'FinalDefeat active=true looping=false',
        'FinalDrunkHold active=true looping=true',
        'FinalStanding active=false combat=false'
    )) {
        if (-not ($lines | Where-Object { $_.Contains($expect) })) { $failures += "Missing completion probe: $expect" }
    }
    if ($errLines.Count -gt 0) { $failures += "Lua errors: $($errLines -join ' | ')" }
    if (-not $p1Line -or $p1Line -notmatch 'Mode=2' -or $p1Line -notmatch 'LBoxVis=4' -or $p1Line -notmatch 'RBoxVis=4' -or $p1Line -notmatch 'PlayOldVis=1' -or $p1Line -notmatch 'RrOldVis=1') {
        $failures += "Phase1 hand choice mismatch: '$p1Line'"
    }
    if (-not $hovLLine -or $hovLLine -notmatch 'hov=true') {
        $failures += "HoverL mismatch: '$hovLLine'"
    }
    if (-not $hovRLine -or $hovRLine -notmatch 'hov=true') {
        $failures += "HoverR mismatch: '$hovRLine'"
    }
    if (-not $p3Line -or $p3Line -notmatch 'Mode=5' -or $p3Line -notmatch 'LBoxVis=1' -or $p3Line -notmatch 'RBoxVis=4' -or $p3Line -notmatch 'ProcOldVis=1') {
        $failures += "Phase3 right-only mismatch: '$p3Line'"
    }
    if (-not $chrLine -or $chrLine -notmatch 'ShotHeld=true') {
        $failures += "Cheer shot mismatch: '$chrLine'"
    }
    if (-not $cfmLine -or $cfmLine -notmatch 'Mode=1') {
        $failures += "ConfirmStop hand choice mismatch: '$cfmLine'"
    }
    if (-not $stpLine -or $stpLine -notmatch 'RoundAct=false' -or $stpLine -notmatch 'IsSideB=false') {
        $failures += "AfterStop mismatch: '$stpLine'"
    }
    foreach ($png in $captureMap.Values) {
        $p = Join-Path $OutDir $png
        if (-not (Test-Path $p) -or (Get-Item $p).Length -lt 5000) {
            $failures += "Screenshot missing or empty: $p"
        }
    }

    if ($failures.Count -gt 0) {
        throw ("v0.24.0 E2E assertions failed:`n - " + ($failures -join "`n - "))
    }

    $installedHash = if (Test-Path $ModsPak) { (Get-FileHash $ModsPak -Algorithm SHA256).Hash } else { 'MISSING' }
}
finally {
    if ($proc -and -not $proc.HasExited) {
        $null = $proc.CloseMainWindow()
        if (-not $proc.WaitForExit(8000)) {
            Stop-Process -Id $proc.Id -Force -ErrorAction Stop
            $null = $proc.WaitForExit(5000)
        }
    }
    $cleanupRoot = [System.IO.Path]::GetFullPath($DstUe4ss)
    $expectedParent = [System.IO.Path]::GetFullPath($BinDir)
    if ((Split-Path $cleanupRoot -Parent) -ne $expectedParent -or (Split-Path $cleanupRoot -Leaf) -ne 'ue4ss') {
        throw "Unexpected observer cleanup path: $cleanupRoot"
    }
    if (Test-Path -LiteralPath $DstDwmapi) { Remove-Item -LiteralPath $DstDwmapi -Force -ErrorAction Stop }
    if (Test-Path -LiteralPath $DstUe4ss) { Remove-Item -LiteralPath $DstUe4ss -Recurse -Force -ErrorAction Stop }
    if (-not $HadSteamAppId -and (Test-Path -LiteralPath $DstSteamAppId)) { Remove-Item -LiteralPath $DstSteamAppId -Force -ErrorAction Stop }
    Write-Host "Cleaned temporary UE4SS observer files; mods_P.pak retained per AMENDMENT 7."
}
Write-Host "VERIFY_V24_DRG_PASS (out=$OutDir, mods_P.pak kept installed, SHA256=$installedHash)"
