<#
.SYNOPSIS
  Real DRG client E2E verification for Stage 1 (PLAN.md Stage 1, SPEC.md §10 Scenario 1 & Bar entry part of Scenario 2).
  Zero Synthetic Bypass: uses real BarUsable:BeginUse, real W_DGR_BarMenuPanel click -> Server_RequestStartOrContinueGame RPC,
  and real TipJarUsable:BeginUse. Verifies standing T_FAM_STAND pose -> combat SubUV tabletop framing,
  Side A -> Side B counter flip, BarUsable lock, Jukebox BGM + DanceSphere disable, and dwarf seating.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Mod_Stage1_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_stage1_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Stage 1 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_stage1_bar_drg.ps1.'
}

# 1. Static integrity gate & pak hygiene
& python (Join-Path $RepoRoot 'scripts\check_dgr_integrity.py') --stage 1
if ($LASTEXITCODE -ne 0) { throw "check_dgr_integrity.py --stage 1 failed" }

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender|BP_JukeBox|BP_PlayerController_SpaceRig|Music_JukeBox|GenericSoundAttenuation' }
if ($leakedStubs) {
    throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')"
}
$hasStand1 = ($pakList | Where-Object { $_ -match 'T_FAM_STAND1_I_TYPEA\.uasset$' }).Count -ge 1
$hasStand2 = ($pakList | Where-Object { $_ -match 'T_FAM_STAND2_I_TYPEA\.uasset$' }).Count -ge 1
if (-not $hasStand1 -or -not $hasStand2) {
    throw "Missing T_FAM_STAND sprites in pak (stand1=$hasStand1, stand2=$hasStand2)"
}
Write-Host 'Verified pak hygiene: 0 leaked vanilla stubs, T_FAM_STAND1/2 present.'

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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRStage1Observer\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRStage1Observer\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_ST1] Ready\n")
local tested = false

local function runTest()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local femmes = FindAllOf("BP_DGR_FemmeBillboard_C")
    local counters = FindAllOf("BP_DGR_BarCounter_C")
    local jbs = FindAllOf("BP_DGR_JukeboxController_C")
    local seats = FindAllOf("BP_DGR_SeatController_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local pcs = FindAllOf("PlayerController")
    if not gms or #gms < 1 or not bridges or #bridges < 1 or not femmes or #femmes < 1
       or not counters or #counters < 1 or not jbs or #jbs < 1 or not seats or #seats < 1
       or not bars or #bars < 1 or not pcs or #pcs < 1 then
        print(string.format("[DGR_ST1] Waiting gm=%d br=%d fm=%d bc=%d jb=%d sc=%d bar=%d pc=%d\n",
            gms and #gms or 0, bridges and #bridges or 0, femmes and #femmes or 0,
            counters and #counters or 0, jbs and #jbs or 0, seats and #seats or 0,
            bars and #bars or 0, pcs and #pcs or 0))
        return
    end
    tested = true

    local gm = gms[1]
    local br = bridges[1]
    local fm = femmes[1]
    local bc = counters[1]
    local jb = jbs[1]
    local sc = seats[1]
    local bar = bars[1]
    local pc = pcs[1]
    local pawn = pc:K2_GetPawn()
    local wm = pc.WindowManager

    -- 1. Check initial non-combat Abyss Bar state (Lloyd hidden, standing T_FAM_STAND pose)
    local mesh = fm.BillboardMesh
    local relLoc = mesh.RelativeLocation
    local relScl = mesh.RelativeScale3D
    print(string.format("[DGR_ST1] Init LloydHidden=%d CombatMode=%s TotFr=%d RelZ=%.1f SclX=%.2f SclY=%.2f Bright=%.2f WMBound=%s\n",
        gm.LloydHiddenCount or 0, tostring(fm.bCombatMode), fm.TotalFrames or -1,
        relLoc.Z, relScl.X, relScl.Y, fm.Brightness or -1.0, tostring(br.bWindowManagerBound)))

    -- 2. Trigger real Tip-C jar interaction
    if pawn and pawn:IsValid() and gm.TipJarUsable and gm.TipJarUsable:IsValid() then
        gm.TipJarUsable:BeginUse(pawn, 0)
    end

    ExecuteWithDelay(450, function()
        ExecuteInGameThread(function()
            local subValid = (gm.SubtitlesWidget and gm.SubtitlesWidget:IsValid())
            local tLoc = fm.BillboardMesh.RelativeLocation
            print(string.format("[DGR_ST1] AfterTip TipCnt=%d SubValid=%s CombatMode=%s TotFr=%d RelZ=%.1f\n",
                gm.TipReactionCount or 0, tostring(subValid), tostring(fm.bCombatMode), fm.TotalFrames or -1, tLoc.Z))

            -- 2b. Order normal beer on Side A and verify BP_DGR_BeerTaps Mode A deployment + beer stream + auto-retract
            local tapsList = FindAllOf("BP_DGR_BeerTaps_C")
            local drinks = FindAllOf("DrinkableDataAsset")
            local tap = (tapsList and #tapsList >= 1) and tapsList[1] or nil
            local drink = (drinks and #drinks >= 1) and drinks[1] or nil
            if drink then bar:SpawnDrinks(drink) end

            ExecuteWithDelay(4500, function()
                ExecuteInGameThread(function()
                    local tapModeP = tap and tap.TapMode or -1
                    local manZP = tap and tap.ManifoldMesh.RelativeLocation.Z or -1
                    local manWLocP = tap and tap.ManifoldMesh:K2_GetComponentLocation() or nil
                    local manWYP = manWLocP and manWLocP.Y or -999
                    local manWZP = manWLocP and manWLocP.Z or -999
                    local mugYP = tap and tap.MugNozzlesMesh.RelativeLocation.Y or -99
                    local mugSclYP = tap and tap.MugNozzlesMesh.RelativeScale3D.Y or -1
                    local mugVisP = tap and tap.MugNozzlesMesh:IsVisible() or false
                    local mugStrP = tap and tap.bMugStreamActive or false
                    local rightV = tap and tap.MugNozzlesMesh:GetRightVector() or nil
                    local rightY = rightV and rightV.Y or 0
                    local sm = tap and tap.MugNozzlesMesh.StaticMesh or nil
                    local bb = (sm and sm:IsValid()) and sm:GetBoundingBox() or nil
                    local nozMaxWY = (bb and manWLocP) and (manWYP + bb.Max.Y * rightY * mugSclYP) or -999
                    local nozMinWY = (bb and manWLocP) and (manWYP + bb.Min.Y * rightY * mugSclYP) or -999
                    print(string.format("[DGR_ST1] BeerPour TapMode=%d ManZ=%.1f ManWY=%.1f ManWZ=%.1f MugY=%.1f MugSclY=%.2f NozMinWY=%.1f NozMaxWY=%.1f MugVis=%s MugStr=%s\n",
                        tapModeP, manZP, manWYP, manWZP, mugYP, mugSclYP, nozMinWY, nozMaxWY, tostring(mugVisP), tostring(mugStrP)))

                    ExecuteWithDelay(5600, function()
                        ExecuteInGameThread(function()
                            local tapModeR = tap and tap.TapMode or -1
                            local manZR = tap and tap.ManifoldMesh.RelativeLocation.Z or -1
                            local manWLocR = tap and tap.ManifoldMesh:K2_GetComponentLocation() or nil
                            local manWZR = manWLocR and manWLocR.Z or -999
                            local mugVisR = tap and tap.MugNozzlesMesh:IsVisible() or false
                            local mugStrR = tap and tap.bMugStreamActive or false
                            print(string.format("[DGR_ST1] BeerRetract TapMode=%d ManZ=%.1f ManWZ=%.1f MugVis=%s MugStr=%s\n",
                                tapModeR, manZR, manWZR, tostring(mugVisR), tostring(mugStrR)))

                            -- Consume/clear the poured mug so vanilla DRG solo bar re-enables BarUsable
                            local boxes = FindAllOf("BP_DrinksBox_C")
                            if boxes then
                                for j = 1, #boxes do
                                    local da = boxes[j].DrinkableActor
                                    if da and da:IsValid() then da:K2_DestroyActor() end
                                end
                            end

                            ExecuteWithDelay(400, function()
                                ExecuteInGameThread(function()
                                    -- 3. Open real UI_Bar_OrderMenu via vanilla BarUsable:BeginUse
                                    if pawn and pawn:IsValid() and bar.BarUsable and bar.BarUsable:IsValid() then
                                        bar.BarUsable:BeginUse(pawn, 0)
                                    end

                                    ExecuteWithDelay(900, function()
                                ExecuteInGameThread(function()
                                    local anyOpen1 = wm and wm:AnyWindowsOpen() or false
                                    local panel = br.InjectedBarMenuPanel
                                    local pValid = (panel and panel:IsValid())
                                    local parName = (pValid and panel:GetParent() and panel:GetParent():IsValid())
                                        and panel:GetParent():GetClass():GetFName():ToString() or "NIL"
                                    local hasStart = false
                                    local hardEn = false
                                    local cashEn = true
                                    local fontOk = false
                                    if pValid then
                                        hasStart = (panel.BtnStartContinue and panel.BtnStartContinue:IsValid()) and true or false
                                        if panel.ChkHardMode and panel.ChkHardMode:IsValid() then
                                            hardEn = panel.ChkHardMode:GetIsEnabled()
                                        end
                                        if panel.BtnCashOut and panel.BtnCashOut:IsValid() then
                                            cashEn = panel.BtnCashOut:GetIsEnabled()
                                        end
                                        if panel.StartContinueText and panel.StartContinueText:IsValid()
                                           and panel.StartContinueText.Font and panel.StartContinueText.Font.FontObject
                                           and panel.StartContinueText.Font.FontObject:IsValid() then
                                            fontOk = true
                                        end
                                    end
                                    print(string.format("[DGR_ST1] AfterOpen AnyOpen=%s InjCnt=%d PanelValid=%s ParentCls=%s HasStart=%s HardEn=%s CashEn=%s FontOk=%s\n",
                                        tostring(anyOpen1), br.BarMenuInjectionCount or 0, tostring(pValid), parName,
                                        tostring(hasStart), tostring(hardEn), tostring(cashEn), tostring(fontOk)))

                                    if not pValid then
                                        print("[DGR_ST1] DONE\n")
                                        return
                                    end

                                    -- 4. Click Start via real W_DGR_BarMenuPanel UI button handler -> Server_RequestStartOrContinueGame RPC
                                    panel:HandleStartContinueClicked()

                                    ExecuteWithDelay(1100, function()
                                        ExecuteInGameThread(function()
                                            local anyOpen2 = wm and wm:AnyWindowsOpen() or false
                                            local cLoc = fm.BillboardMesh.RelativeLocation
                                            local cScl = fm.BillboardMesh.RelativeScale3D
                                            local barCanUse = true
                                            if bar.BarUsable and bar.BarUsable:IsValid() then
                                                barCanUse = bar.BarUsable.Usable
                                            end
                                            local danceColl = -1
                                            local vjbs = FindAllOf("BP_JukeBox_C")
                                            if vjbs and #vjbs >= 1 and vjbs[1].DanceSphere and vjbs[1].DanceSphere:IsValid() then
                                                danceColl = vjbs[1].DanceSphere:GetCollisionEnabled()
                                            end
                                            local shotValid = (sc.ShotGlassItem and sc.ShotGlassItem:IsValid())
                                            local shotHeld = sc.bShotGlassHeld and true or false
                                            local curVis = pc.bShowMouseCursor and true or false
                                            local lookIgn = pc:IsLookInputIgnored() and true or false
                                            local pLoc = (pawn and pawn:IsValid()) and pawn:K2_GetActorLocation() or nil
                                            local seatX = pLoc and pLoc.X or -999
                                            local seatY = pLoc and pLoc.Y or -999
                                            print(string.format("[DGR_ST1] AfterStart RoundAct=%s RunInProg=%s IsSideB=%s BarCanUse=%s AnyOpen=%s MusicCode=%d DanceColl=%d CombatMode=%s TotFr=%d RelZ=%.1f SclX=%.2f SclY=%.2f Seated=%s SeatX=%.1f SeatY=%.1f ShotValid=%s ShotHeld=%s Cursor=%s LookIgn=%s\n",
                                                tostring(gm.bRoundActive), tostring(gm.bRunInProgress), tostring(bc.bIsSideB),
                                                tostring(barCanUse), tostring(anyOpen2), jb.MusicStateCode or -1, danceColl,
                                                tostring(fm.bCombatMode), fm.TotalFrames or -1,
                                                cLoc.Z, cScl.X, cScl.Y, tostring(sc.bIsSeated), seatX, seatY, tostring(shotValid),
                                                tostring(shotHeld), tostring(curVis), tostring(lookIgn)))
                                            print("[DGR_ST1] DONE\n")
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
    print(string.format("[DGR_ST1] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host "=== Launching FSD-Win64-Shipping.exe (timeout=${TimeoutSeconds}s) ==="
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderST1 {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $done = $false
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()

            if ($txt -match '\[DGR_ST1\] DONE') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderST1]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderST1]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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

    $lines = @($logText -split "`r?`n" | Where-Object { $_ -match '\[DGR_ST1\]' })
    Write-Host '=== Observer Output ==='
    $lines | ForEach-Object { Write-Host $_ }

    if ($newCrashes.Count -gt 0) { throw "DRG crashed during Stage 1 verification ($($newCrashes.Count) new crash dir(s))." }
    if (-not $done) { throw "Stage 1 observer did not reach DONE within ${TimeoutSeconds}s. See $OutLogCopy" }

    $initLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] Init ' } | Select-Object -First 1)
    $tipLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] AfterTip ' } | Select-Object -First 1)
    $pourLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] BeerPour ' } | Select-Object -First 1)
    $retractLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] BeerRetract ' } | Select-Object -First 1)
    $openLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] AfterOpen ' } | Select-Object -First 1)
    $startLine = [string]($lines | Where-Object { $_ -match '\[DGR_ST1\] AfterStart ' } | Select-Object -First 1)

    $failures = @()
    if (-not $initLine -or $initLine -notmatch 'LloydHidden=([1-9]\d*)' -or $initLine -notmatch 'CombatMode=false' -or $initLine -notmatch 'TotFr=1 ' -or $initLine -notmatch 'RelZ=95\.0' -or $initLine -notmatch 'SclX=0\.98' -or $initLine -notmatch 'SclY=1\.90') {
        $failures += "Init standing state mismatch: '$initLine'"
    }
    if (-not $tipLine -or $tipLine -notmatch 'TipCnt=[1-9]' -or $tipLine -notmatch 'SubValid=true' -or $tipLine -notmatch 'CombatMode=false' -or $tipLine -notmatch 'TotFr=1 ' -or $tipLine -notmatch 'RelZ=95\.0') {
        $failures += "Tip-C reaction mismatch: '$tipLine'"
    }
    if (-not $pourLine -or $pourLine -notmatch 'TapMode=1' -or $pourLine -notmatch 'ManZ=43\.5' -or $pourLine -notmatch 'ManWY=-731\.5' -or $pourLine -notmatch 'ManWZ=-600\.9' -or $pourLine -notmatch 'MugY=0\.0' -or $pourLine -notmatch 'MugSclY=1\.00' -or $pourLine -notmatch 'NozMinWY=-72[0-9]\.' -or $pourLine -notmatch 'NozMaxWY=-69[0-5]\.' -or $pourLine -notmatch 'MugVis=true' -or $pourLine -notmatch 'MugStr=true') {
        $failures += "Normal beer pour taps mismatch: '$pourLine'"
    }
    if (-not $retractLine -or $retractLine -notmatch 'TapMode=0' -or $retractLine -notmatch 'ManZ=0\.0' -or $retractLine -notmatch 'ManWZ=-644\.4' -or $retractLine -notmatch 'MugVis=false' -or $retractLine -notmatch 'MugStr=false') {
        $failures += "Normal beer taps auto-retract mismatch: '$retractLine'"
    }
    if (-not $openLine -or $openLine -notmatch 'AnyOpen=true' -or $openLine -notmatch 'InjCnt=[1-9]' -or $openLine -notmatch 'PanelValid=true' -or $openLine -notmatch 'ParentCls=CanvasPanel' -or $openLine -notmatch 'HasStart=true' -or $openLine -notmatch 'HardEn=true' -or $openLine -notmatch 'CashEn=false' -or $openLine -notmatch 'FontOk=true') {
        $failures += "BarMenuPanel injection mismatch: '$openLine'"
    }
    if (-not $startLine -or $startLine -notmatch 'RoundAct=true' -or $startLine -notmatch 'RunInProg=true' -or $startLine -notmatch 'IsSideB=true' -or $startLine -notmatch 'BarCanUse=false' -or $startLine -notmatch 'AnyOpen=false' -or $startLine -notmatch 'MusicCode=[1-9]' -or $startLine -notmatch 'DanceColl=0' -or $startLine -notmatch 'CombatMode=true' -or $startLine -notmatch 'TotFr=([2-9]|[1-9]\d+)' -or $startLine -notmatch 'RelZ=134\.0' -or $startLine -notmatch 'SclX=2\.24' -or $startLine -notmatch 'SclY=1\.26' -or $startLine -notmatch 'Seated=true' -or $startLine -notmatch 'SeatX=2312\.6' -or $startLine -notmatch 'SeatY=-565\.' -or $startLine -notmatch 'ShotValid=true' -or $startLine -notmatch 'ShotHeld=false' -or $startLine -notmatch 'Cursor=true' -or $startLine -notmatch 'LookIgn=true') {
        $failures += "Start round / Side B / Combat pose mismatch: '$startLine'"
    }

    if ($failures.Count -gt 0) {
        throw ("Stage 1 E2E assertions failed:`n - " + ($failures -join "`n - "))
    }

    Write-Host 'VERIFY_STAGE1_BAR_DRG_PASS'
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
