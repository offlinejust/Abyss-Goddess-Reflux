<#
.SYNOPSIS
  Real DRG client visual check of the Femme trick-gauge candelabra eyes (v0.23.0-snap.8).
  Flow: vanilla BarUsable:BeginUse -> W_DGR_BarMenuPanel::HandleStartContinueClicked (Side B, seated) ->
  RepFamRuleGauge 0 -> 1 -> 3 (visual probe of the replicated gauge the eyes read) -> StandUp (spectator) ->
  gauge 0 (eyes close) -> StopGame. Captures 5 real DRG window PNGs into -OutDir.
  After the run the freshly integrated mods_P.pak (this build) STAYS installed (INTENT.md AMENDMENT: user checks
  the build in the live client); the previous mods_P.pak is kept in dist\backups for rollback.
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
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'dgr_eye_candelabra' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'
$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $OutDir 'drg_eye_candelabra.log'

foreach ($p in @($PakPath, $MintExe, $FsdExe, $Ue4ssSrc)) { if (-not (Test-Path $p)) { throw "Missing: $p" } }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) { throw 'Steam is not running.' }

$DstDwmapi = Join-Path $BinDir 'dwmapi.dll'
$DstUe4ss = Join-Path $BinDir 'ue4ss'
$DstSteamAppId = Join-Path $BinDir 'steam_appid.txt'
$HadSteamAppId = Test-Path $DstSteamAppId
if (Test-Path $DstDwmapi) { throw "Refusing to overwrite existing $DstDwmapi" }

$BackupDir = Join-Path $RepoRoot 'dist\backups'
New-Item -ItemType Directory -Force -Path $BackupDir | Out-Null
if (Test-Path $ModsPak) {
    $BackupPak = Join-Path $BackupDir ("mods_P_before_eye_candelabra_{0}.pak" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
    Copy-Item $ModsPak $BackupPak -Force
    Write-Host "Backup of previous mods_P.pak: $BackupPak"
}
$StartTime = Get-Date
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Win32DRGCaptureEye {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    public static bool CaptureWindow(IntPtr hWnd, string path) {
        if (hWnd == IntPtr.Zero) return false;
        RECT r; if (!GetWindowRect(hWnd, out r)) return false;
        int w = r.Right - r.Left, h = r.Bottom - r.Top;
        if (w < 100 || h < 100) return false;
        using (Bitmap bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
            bool ok;
            using (Graphics g = Graphics.FromImage(bmp)) { IntPtr hdc = g.GetHdc(); try { ok = PrintWindow(hWnd, hdc, 2); } finally { g.ReleaseHdc(hdc); } }
            if (!ok) { SetForegroundWindow(hWnd); using (Graphics g2 = Graphics.FromImage(bmp)) { g2.CopyFromScreen(r.Left, r.Top, 0, 0, new Size(w, h)); } }
            bmp.Save(path, ImageFormat.Png);
            return true;
        }
    }
}
'@ -ReferencedAssemblies System.Drawing -ErrorAction SilentlyContinue

try {
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE; $ErrorActionPreference = $prevEap
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit : $mintOut" }

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $iniPath = Join-Path $DstUe4ss 'UE4SS-settings.ini'
    if (Test-Path $iniPath) {
        $ini = Get-Content $iniPath -Raw
        $ini = $ini -replace 'GuiConsoleEnabled\s*=\s*1', 'GuiConsoleEnabled = 0' -replace 'GuiConsoleVisible\s*=\s*1', 'GuiConsoleVisible = 0' -replace 'ConsoleEnabled\s*=\s*1', 'ConsoleEnabled = 0'
        [System.IO.File]::WriteAllText($iniPath, $ini, $utf8NoBom)
    }
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGREyeObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGREyeObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_EYE] Ready\n")
local tested = false
local function safeStr(fn, def) local ok, v = pcall(fn); if ok and v ~= nil then return tostring(v) end; return def or "" end
local function safeNum(fn, def) local ok, v = pcall(fn); if ok and type(v) == "number" then return v end; return def or -1 end

local function eyeState(bc, tag)
    local parts = {}
    for i = 0, 2 do
        local a = safeNum(function() return bc["EyeOpenAlpha" .. i] end, -1)
        local u = safeNum(function() return bc["EyeUpperLid" .. i].RelativeRotation.Roll end, -999)
        local l = safeNum(function() return bc["EyeLowerLid" .. i].RelativeRotation.Roll end, -999)
        local vis = safeStr(function() return bc["EyeBall" .. i]:IsVisible() end, "ERR")
        local mesh = safeStr(function() return bc["EyeBall" .. i].StaticMesh:GetFName():ToString() end, "NONE")
        parts[#parts + 1] = string.format("E%d(a=%.2f up=%.1f lo=%.1f vis=%s mesh=%s)", i, a, u, l, vis, mesh)
    end
    local cand = safeStr(function() return bc.Candelabra.StaticMesh:GetFName():ToString() end, "NONE")
    local cvis = safeStr(function() return bc.Candelabra:IsVisible() end, "ERR")
    local wl = "?"
    pcall(function() local v = bc.Candelabra:K2_GetComponentLocation(); wl = string.format("%.1f,%.1f,%.1f", v.X, v.Y, v.Z) end)
    print(string.format("[DGR_EYE] %s SideB=%s Gauge=%d Cand=%s CandVis=%s CandLoc=%s %s\n", tag,
        safeStr(function() return bc.bIsSideB end), safeNum(function() return bc.RepFamRuleGauge end, -1),
        cand, cvis, wl, table.concat(parts, " ")))
end

local function runTest()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local counters = FindAllOf("BP_DGR_BarCounter_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local pcs = FindAllOf("PlayerController")
    if not gms or not bridges or not counters or not bars or not pcs then
        print("[DGR_EYE] Waiting\n"); return
    end
    tested = true
    local gm, br, bc, bar, pc = gms[1], bridges[1], counters[1], bars[1], pcs[1]
    local pawn = pc:K2_GetPawn()
    eyeState(bc, "Init")
    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then bar.BarUsable:BeginUse(pawn, 0) end

    local steps = {}
    local function chain(i)
        if i > #steps then print("[DGR_EYE] DONE\n"); return end
        ExecuteWithDelay(steps[i][1], function() ExecuteInGameThread(function()
            local ok, err = pcall(steps[i][2])
            if not ok then print("[DGR_EYE] StepError " .. i .. " " .. tostring(err) .. "\n") end
            chain(i + 1)
        end) end)
    end
    local hud = nil
    steps = {
        {1200, function() local panel = br.InjectedBarMenuPanel; panel:HandleStartContinueClicked() end},
        {3200, function() hud = br.PlayerHUDWidget; eyeState(bc, "SeatedG0"); print("[DGR_EYE] CAPTURE_G0\n") end},
        {900,  function() bc.RepFamRuleGauge = 1 end},
        {1600, function() eyeState(bc, "SeatedG1"); print("[DGR_EYE] CAPTURE_G1\n") end},
        {900,  function() bc.RepFamRuleGauge = 3 end},
        {1600, function() eyeState(bc, "SeatedG3"); print("[DGR_EYE] CAPTURE_G3\n") end},
        {900,  function() hud.BtnStandUp.OnClicked:Broadcast() end},
        {1600, function() eyeState(bc, "SpectatorG3"); print("[DGR_EYE] CAPTURE_SPEC_G3\n") end},
        {900,  function() bc.RepFamRuleGauge = 0 end},
        {1600, function() eyeState(bc, "SpectatorG0"); print("[DGR_EYE] CAPTURE_SPEC_G0\n") end},
        {900,  function()
            local p2 = pc:K2_GetPawn()
            if p2 and p2:IsValid() then bc.CounterUsable:BeginUse(p2, 0) end
        end},
        {1400, function() hud.BtnStopGame.OnClicked:Broadcast() end},
        {1500, function() eyeState(bc, "AfterStop") end},
    }
    chain(1)
end

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(7000, function() ExecuteInGameThread(runTest) end)
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)
    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host "=== Launching DRG (timeout=${TimeoutSeconds}s, out=$OutDir) ==="
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=1280','-ResY=720','-windowed' -PassThru
    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $done = $false
    $captured = @{}
    $captureMap = [ordered]@{
        'CAPTURE_G0'      = '01_seated_gauge0_closed.png'
        'CAPTURE_G1'      = '02_seated_gauge1.png'
        'CAPTURE_G3'      = '03_seated_gauge3_open.png'
        'CAPTURE_SPEC_G3' = '04_spectator_gauge3_open.png'
        'CAPTURE_SPEC_G0' = '05_spectator_gauge0_closed.png'
    }
    $lastSkipSentAt = [datetime]::MinValue; $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 300
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, 'Open', 'Read', 'ReadWrite'); $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd(); $sr.Close(); $fs.Close()
            foreach ($marker in $captureMap.Keys) {
                if (-not $captured[$marker] -and $txt -match "\[DGR_EYE\] $marker\b") {
                    $proc.Refresh()
                    $ok = [Win32DRGCaptureEye]::CaptureWindow($proc.MainWindowHandle, (Join-Path $OutDir $captureMap[$marker]))
                    $captured[$marker] = $true
                    Write-Host "Captured $marker (ok=$ok)"
                }
            }
            if ($txt -match '\[DGR_EYE\] DONE') { $done = $true; break }
            if ($skipAttempts -lt 6 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh(); $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++; $lastSkipSentAt = Get-Date
                    [void][Win32DRGCaptureEye]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32DRGCaptureEye]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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
    $lines = @((Get-Content $OutLogCopy -Raw) -split "`r?`n" | Where-Object { $_ -match '\[DGR_EYE\]' })
    Write-Host '=== Observer Output ==='
    $lines | ForEach-Object { Write-Host $_ }

    $newCrashes = @(if (Test-Path $CrashesDir) { Get-ChildItem $CrashesDir -Directory | Where-Object { $_.LastWriteTime -gt $StartTime } })
    $failures = @()
    if ($newCrashes.Count -gt 0) { $failures += "DRG crashed ($($newCrashes.Count) new crash dir(s))" }
    if (-not $done) { $failures += "Observer did not reach DONE within ${TimeoutSeconds}s" }
    $g0 = [string]($lines | Where-Object { $_ -match 'SeatedG0 ' } | Select-Object -First 1)
    $g3 = [string]($lines | Where-Object { $_ -match 'SeatedG3 ' } | Select-Object -First 1)
    $s0 = [string]($lines | Where-Object { $_ -match 'SpectatorG0 ' } | Select-Object -First 1)
    if ($g0 -notmatch 'SideB=true' -or $g0 -notmatch 'Cand=SM_DGR_Candelabra' -or $g0 -notmatch 'CandVis=true' -or $g0 -notmatch 'E0\(a=0\.00') { $failures += "Seated gauge 0 state mismatch: '$g0'" }
    if ($g3 -notmatch 'E0\(a=(0\.9\d|1\.00) up=7\d' -or $g3 -notmatch 'E2\(a=(0\.9\d|1\.00)') { $failures += "Gauge 3 eyes not open: '$g3'" }
    if ($s0 -notmatch 'E0\(a=0\.0\d' -or $s0 -notmatch 'E2\(a=0\.0\d') { $failures += "Gauge 0 eyes not closed again: '$s0'" }
    foreach ($png in $captureMap.Values) {
        $p = Join-Path $OutDir $png
        if (-not (Test-Path $p) -or (Get-Item $p).Length -lt 5000) { $failures += "Screenshot missing or empty: $p" }
    }
    if ($failures.Count -gt 0) { throw ("Eye candelabra check failed:`n - " + ($failures -join "`n - ")) }
    Write-Host "VERIFY_EYE_CANDELABRA_DRG_PASS (out=$OutDir)"
}
finally {
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if (Test-Path $ModsPak) { Write-Host "Installed mods_P.pak (this build) left in place: $((Get-FileHash $ModsPak).Hash)" }
}
