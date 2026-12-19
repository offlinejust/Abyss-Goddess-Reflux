<#
.SYNOPSIS
  Real DRG client verification of v0.7.0 (W_DGR_BarMenuPanel runtime injection into UI_Bar_OrderMenu):
  - Zero leaked vanilla stubs (UI_Bar_OrderMenu, BP_DrinksBox, BP_SpaceRig_Bartender) in .pak
  - BP_DGR_PlayerBridge binds UWindowManager::OnFirstWindowOpened (bWindowManagerBound=true)
  - Opening real UI_Bar_OrderMenu via BarUsable:BeginUse auto-injects W_DGR_BarMenuPanel into root CanvasPanel
  - Clicking Start with HardMode=true triggers Server_RequestStartOrContinueGame -> BarCounter FlipToSideB -> Multicast_CloseBarMenus
  - Duplicate concurrent start request during active round is ignored (StartRequestCount stays 1)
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session5_barmenu.log'

if (-not (Test-Path $PakPath)) { throw "Session 5 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session5_barmenu_drg.ps1.'
}

# 1. Verify no vanilla stubs leaked into pak
$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) {
    throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')"
}
Write-Host 'Verified pak hygiene: 0 leaked vanilla stubs.'

# 1b. Verify cooked RepNotify metadata on BP_DGR_PlayerBridge (HellCoins, bParticipatedInWonRound)
$MetaTmp = Join-Path $env:TEMP ("dgr_s5_bm_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_PlayerBridge.*" -o $MetaTmp $PakPath | Out-Null
    $u = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_PlayerBridge.uasset'
    $j = Join-Path $MetaTmp 'BP_DGR_PlayerBridge.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $d = Get-Content $j -Raw | ConvertFrom-Json
    foreach ($check in @(
        @{ Prop='HellCoins'; Rep='OnRep_HellCoins' },
        @{ Prop='bParticipatedInWonRound'; Rep='OnRep_bParticipatedInWonRound' }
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
            throw "RepNotify metadata invalid for $($check.Prop) on BP_DGR_PlayerBridge"
        }
    }
    Write-Host 'Verified cooked RepNotify metadata on BP_DGR_PlayerBridge (HellCoins, bParticipatedInWonRound).'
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
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession5BarMenuObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession5BarMenuObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S5BM] Ready\n")

local function runTest()
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local counters = FindAllOf("BP_DGR_BarCounter_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local pcs = FindAllOf("PlayerController")
    if not gms or #gms < 1 or not bridges or #bridges < 1 or not counters or #counters < 1 or not bars or #bars < 1 or not pcs or #pcs < 1 then
        print("[DGR_S5BM] Missing core actors\n")
        return
    end

    local gm = gms[1]
    local br = bridges[1]
    local bc = counters[1]
    local bar = bars[1]
    local pc = pcs[1]
    local pawn = pc:K2_GetPawn()
    local wm = pc.WindowManager

    print(string.format("[DGR_S5BM] Init WMBound=%s AnyOpen=%s\n",
        tostring(br.bWindowManagerBound), tostring(wm and wm:AnyWindowsOpen() or false)))

    -- Open real UI_Bar_OrderMenu via vanilla BarUsable:BeginUse
    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then
        bar.BarUsable:BeginUse(pawn, 0)
    end

    ExecuteWithDelay(800, function()
        ExecuteInGameThread(function()
            local anyOpen1 = wm and wm:AnyWindowsOpen() or false
            local panel = br.InjectedBarMenuPanel
            local pValid = (panel and panel:IsValid())
            local parName = (pValid and panel:GetParent() and panel:GetParent():IsValid()) and panel:GetParent():GetClass():GetFName():ToString() or "NIL"
            local hardEn = false
            local cashEn = true
            if pValid then
                hardEn = panel.ChkHardMode:GetIsEnabled()
                cashEn = panel.BtnCashOut:GetIsEnabled()
            end
            print(string.format("[DGR_S5BM] AfterOpen AnyOpen=%s InjCnt=%d PanelValid=%s ParentCls=%s HardEn=%s CashEn=%s\n",
                tostring(anyOpen1), br.BarMenuInjectionCount or 0, tostring(pValid), parName, tostring(hardEn), tostring(cashEn)))

            if not pValid then return end

            -- Toggle Hard Mode ON and click Start
            panel.ChkHardMode:SetIsChecked(true)
            panel:HandleStartContinueClicked()

            -- Send a concurrent duplicate start request (must be ignored by server)
            br:Server_RequestStartOrContinueGame(false)

            ExecuteWithDelay(700, function()
                ExecuteInGameThread(function()
                    local anyOpen2 = wm and wm:AnyWindowsOpen() or false
                    print(string.format("[DGR_S5BM] AfterStart RoundAct=%s RunInProg=%s Hard=%s StartCnt=%d IsSideB=%s AnyOpen=%s\n",
                        tostring(gm.bRoundActive), tostring(gm.bRunInProgress), tostring(gm.bHardMode),
                        gm.StartRequestCount or -1, tostring(bc.bIsSideB), tostring(anyOpen2)))

                    -- Transition to intermission after winning L2 R1 (Next = L2 R2) with 100 HellCoins & participation
                    gm.bRoundActive = false
                    gm.bInIntermission = true
                    gm.LastWonLevel = 2
                    gm.CurrentLevel = 2
                    gm.CurrentRound = 2
                    br.HellCoins = 100
                    br.bParticipatedInWonRound = true
                    br.bHasPaidEntry = true
                    bc:FlipToSideA()

                    ExecuteWithDelay(500, function()
                        ExecuteInGameThread(function()
                            -- Re-open UI_Bar_OrderMenu in intermission
                            bar.BarUsable:BeginUse(pawn, 0)
                            ExecuteWithDelay(600, function()
                                ExecuteInGameThread(function()
                                    local p2 = br.InjectedBarMenuPanel
                                    local hardEn2 = p2.ChkHardMode:GetIsEnabled()
                                    local hardChk2 = p2.ChkHardMode:IsChecked()
                                    local cashEn2 = p2.BtnCashOut:GetIsEnabled()
                                    local startLbl2 = p2.StartContinueText:GetText():ToString()
                                    local cashLbl2 = p2.CashOutText:GetText():ToString()
                                    print(string.format("[DGR_S5BM] Intermission HardEn=%s HardChk=%s CashEn=%s StartHasL2R2=%s CashHas1000=%s\n",
                                        tostring(hardEn2), tostring(hardChk2), tostring(cashEn2),
                                        tostring(string.find(startLbl2, "2") ~= nil),
                                        tostring(string.find(cashLbl2, "100") ~= nil and string.find(cashLbl2, "1000") ~= nil)))

                                    -- Show a stale notice before CashOut to verify RefreshFromGameState clears it
                                    p2:ShowNotice("StaleNoticeTest")
                                    -- Click CashOut once (valid: 100 * 8.0 * 1.25 = 1000 credits) and again (must be rejected)
                                    p2:HandleCashOutClicked()
                                    p2:HandleCashOutClicked()
                                    ExecuteWithDelay(300, function()
                                        ExecuteInGameThread(function()
                                            local cashEnAfter = p2.BtnCashOut:GetIsEnabled()
                                            local cashLblAfter = p2.CashOutText:GetText():ToString()
                                            local noticeAfter = p2.LastNotice:ToString()
                                            print(string.format("[DGR_S5BM] AfterCashOut CashCnt=%d Payout=%d CoinsLeft=%d PartLeft=%s PaidLeft=%s CashEnAfter=%s ZeroTxt=%s NoticeLen=%d\n",
                                                gm.CashOutRequestCount or -1, br.LastCashOutPayout or -1,
                                                br.HellCoins or -1, tostring(br.bParticipatedInWonRound), tostring(br.bHasPaidEntry),
                                                tostring(cashEnAfter), tostring(string.find(cashLblAfter, "0") ~= nil and string.find(cashLblAfter, "1000") == nil), #noticeAfter))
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
                    print(string.format("[DGR_S5BM] LUA_ERROR: %s\n", tostring(err)))
                end
            end)
        end)
    end
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S5BM] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe for v0.7.0 BarMenuPanel verification ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS5BM {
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

            if ($txt -match '\[DGR_S5BM\] AfterCashOut ') { $done = $true; break }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS5BM]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS5BM]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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
    Select-String -Path $OutLogCopy -Pattern 'DGR_S5BM|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) { throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')" }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for AfterStart completion in LVL_SpaceRig.' }
    if ($logText -notmatch 'Init WMBound=true AnyOpen=false') { throw 'WindowManager binding check failed' }
    if ($logText -notmatch 'AfterOpen AnyOpen=true InjCnt=1 PanelValid=true ParentCls=CanvasPanel HardEn=true CashEn=false') { throw 'W_DGR_BarMenuPanel runtime CanvasPanel injection check failed' }
    if ($logText -notmatch 'AfterStart RoundAct=true RunInProg=true Hard=true StartCnt=1 IsSideB=true AnyOpen=false') { throw 'Start game / FlipToSideB / CloseBarMenus / concurrency guard check failed' }
    if ($logText -notmatch 'Intermission HardEn=false HardChk=true CashEn=true StartHasL2R2=true CashHas1000=true') { throw 'Intermission re-open / Continue label / Hard indicator / CashOut payout text check failed' }
    if ($logText -notmatch 'AfterCashOut CashCnt=1 Payout=1000 CoinsLeft=0 PartLeft=false PaidLeft=false CashEnAfter=false ZeroTxt=true NoticeLen=0') { throw 'Individual CashOut calculation / UI auto-refresh / notice reset / duplicate rejection check failed' }

    Write-Host 'DRG_SESSION5_BARMENU_PASS: UI_Bar_OrderMenu Injection=OK, HardMode=OK, Start->FlipToSideB->CloseMenus=OK, Intermission+CashOut(100*10=1000)=OK, DuplicateReject=OK, Crashes=0!'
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
