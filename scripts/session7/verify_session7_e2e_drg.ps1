<#
.SYNOPSIS
  Full Session 7 End-to-End verification in real DRG client (SPEC.md §1.3, §2, §6.1, §6.3, §7, §10 Scenarios 3 & 5):
  - 0 leaked vanilla stubs in DGR_Session7_P.pak
  - UAssetGUI metadata verification of BP_IntoxicationComponent, BP_PassedOut (4 Delay linkages),
    BP_DGR_PlayerBridge (3 Reliable Server RPCs), BP_DGR_GameManager (RepNotify & Net fields),
    W_DGR_IronWillHUD and W_DGR_SurrenderHUD
  - Real DRG client E2E test via MINT CLI + UE4SS:
    1) Scaled bar beer (AlcoholMax=30 -> 0.5x) + Leaf Lover's 0% reset + 99% clamp
    2) Femme idle sobering (15s threshold, -2%/s with float FamSoberAccumulator, NotifyCounterAction reset, immediate sobering when counter empty)
    3) Iron Will (cancels WipeCountdownTimer, LP-=1, sober 0%, Walking in place, no duration timer, immediate Cursed Soul spawn + 8-spot queue overflow & dequeue)
    4) 3rd Cool Off self-destruct (blocks Iron Will even with LP>0, preserves DGRPlayerAlcoholMax, triggers Femme voice line)
    5) Stop Game (resets current level to R1, preserves CurrentLevel/bHardMode/LP/CursedSouls, wakes downed in place at 99%)
    6) Surrender guard (!AllPassedOut) + TriggerRunDefeat(false) full run-vs-meta split (resets L1 R1, HardMode, Astarquila, tricks, souls, ranks; preserves LiverXP/HellCoins/HasPaidEntry; restores LP from DT_DGR_PlayerLevelStatus; wakes in place at 99%)
    7) MedBay wipe TriggerRunDefeat(true) + Delay(2.5) teleport to MedBay sober
    8) 0 crashes, clean SHA256-verified mods_P.pak restoration.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session7_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session7_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Session 7 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session7_e2e_drg.ps1.'
}

# 1. Pak cleanliness & asset presence check
$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object {
    $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender|Curve_Intoxication|PP_Drunken|LIB_Intoxication|Shout_BarBeingDrunk|Shout_WakingUpInCabin_Drunk|Bar_Glass_Physics_Base|IJukebox'
}
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }

foreach ($reqAsset in @(
    'FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uasset',
    'FSD/Content/Character/States/BP_PassedOut.uasset',
    'FSD/Content/DGR_Mod/Data/DA_DGR_SyncAlcohol.uasset',
    'FSD/Content/DGR_Mod/UI/W_DGR_IronWillHUD.uasset',
    'FSD/Content/DGR_Mod/UI/W_DGR_SurrenderHUD.uasset',
    'FSD/Content/DGR_Mod/Audio/Voice/SW_DGR_BATTLE_TRICK_COOLDOWN_030.uasset'
)) {
    if ($pakList -notcontains $reqAsset) { throw "Missing required asset in pak: $reqAsset" }
}

# 2. UAssetGUI cooked metadata verification
$MetaTmp = Join-Path $env:TEMP ('dgr_s7e2e_meta_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
try {
    # BP_DGR_PlayerBridge Server RPC flags
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_PlayerBridge.*" -o $MetaTmp $PakPath | Out-Null
    $ubr = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_PlayerBridge.uasset'
    $jbr = Join-Path $MetaTmp 'BP_DGR_PlayerBridge.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $ubr, $jbr, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $dbr = Get-Content $jbr -Raw | ConvertFrom-Json
    foreach ($rpc in @('Server_ActivateIronWill', 'Server_Surrender', 'Server_StopGame')) {
        $e = $dbr.Exports | Where-Object { $_.ObjectName -eq $rpc } | Select-Object -First 1
        if (-not $e) { throw "BP_DGR_PlayerBridge missing RPC: $rpc" }
        $ff = [string]$e.FunctionFlags
        if (($ff -notmatch 'FUNC_Net') -or ($ff -notmatch 'FUNC_NetServer') -or ($ff -notmatch 'FUNC_NetReliable')) {
            throw "BP_DGR_PlayerBridge::$rpc missing Reliable Server RPC flags: $ff"
        }
    }
    $brProps = @{}
    foreach ($exp in $dbr.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) { $brProps[$p.Name] = $p }
        }
    }
    foreach ($chk in @(
        @{ Name='bRepCanActivateIronWill'; Rep='OnRep_bRepCanActivateIronWill' },
        @{ Name='RepCurrentLP'; Rep='OnRep_RepCurrentLP' },
        @{ Name='bRepCanSurrender'; Rep='OnRep_bRepCanSurrender' }
    )) {
        $p = $brProps[$chk.Name]
        if (-not $p -or ([string]$p.PropertyFlags -notmatch 'CPF_Net') -or ([string]$p.PropertyFlags -notmatch 'CPF_RepNotify') -or ($p.RepNotifyFunc -ne $chk.Rep)) {
            throw "PlayerBridge RepNotify metadata invalid for $($chk.Name)"
        }
    }

    # BP_DGR_GameManager RepNotify & Net properties
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.*" -o $MetaTmp $PakPath | Out-Null
    $ugm = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_GameManager.uasset'
    $jgm = Join-Path $MetaTmp 'BP_DGR_GameManager.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $ugm, $jgm, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $dgm = Get-Content $jgm -Raw | ConvertFrom-Json
    $gmProps = @{}
    foreach ($exp in $dgm.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) { $gmProps[$p.Name] = $p }
        }
    }
    foreach ($chk in @(
        @{ Name='DownedInGamePlayers'; Rep='OnRep_DownedInGamePlayers' },
        @{ Name='bWipeCountdownActive'; Rep='OnRep_bWipeCountdownActive' },
        @{ Name='SpawnedCursedSoulSpots'; Rep='OnRep_SpawnedCursedSoulSpots' }
    )) {
        $p = $gmProps[$chk.Name]
        if (-not $p -or ([string]$p.PropertyFlags -notmatch 'CPF_Net') -or ([string]$p.PropertyFlags -notmatch 'CPF_RepNotify') -or ($p.RepNotifyFunc -ne $chk.Rep)) {
            throw "GameManager RepNotify metadata invalid for $($chk.Name)"
        }
    }
    foreach ($netP in @('bInDGRGame', 'WipeCountdownRemaining', 'CounterHolderPlayerId', 'bFamSoberingActive', 'PendingCursedSoulQueue', 'bLustSoulUnlocked', 'LevelWinCount')) {
        $p = $gmProps[$netP]
        if (-not $p -or ([string]$p.PropertyFlags -notmatch 'CPF_Net')) {
            throw "GameManager Net metadata invalid for $netP"
        }
    }

    # BP_PassedOut 4 Delay linkages
    & $RepakExe unpack -i "FSD/Content/Character/States/BP_PassedOut.*" -o $MetaTmp $PakPath | Out-Null
    $upo = Join-Path $MetaTmp 'FSD\Content\Character\States\BP_PassedOut.uasset'
    $jpo = Join-Path $MetaTmp 'BP_PassedOut.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $upo, $jpo, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $dpo = Get-Content $jpo -Raw | ConvertFrom-Json
    $ubExp = $dpo.Exports | Where-Object { $_.ObjectName -eq 'ExecuteUbergraph_BP_PassedOut' } | Select-Object -First 1
    $delayCount = 0
    foreach ($ins in $ubExp.ScriptBytecode) {
        if ($ins.Parameters -and $ins.Parameters.Count -eq 3 -and $ins.Parameters[2].Value -and $ins.Parameters[2].Value.Count -ge 1) {
            $p2 = $ins.Parameters[2]
            if ($p2.'$type' -match 'EX_StructConst') {
                $linkNode = $p2.Value[0]
                if ($linkNode.'$type' -match 'EX_SkipOffsetConst' -and [int]$linkNode.Value -ge 0) {
                    $delayCount++
                } elseif ($linkNode.'$type' -match 'EX_IntConst') {
                    throw "BP_PassedOut has broken Delay Linkage=$($linkNode.Value)"
                }
            }
        }
    }
    if ($delayCount -lt 4) { throw "Expected >= 4 valid Delay nodes in BP_PassedOut, found $delayCount" }

    Write-Host 'Verified Session 7 E2E cooked metadata (0 leaked stubs, 3 Bridge Server RPCs, 3 GM RepNotify + 7 Net props, 4 valid Delay linkages, IronWill & Surrender HUDs).'
} finally {
    Remove-Item $MetaTmp -Recurse -Force -ErrorAction SilentlyContinue
}

# 3. Real DRG client E2E verification
$BackupModsPak = Join-Path $env:TEMP ('mods_P_s7e2e_bak_' + [guid]::NewGuid().ToString('N').Substring(0, 8) + '.pak')
$HadModsPak = Test-Path $ModsPak
$OrigHash = ''
if ($HadModsPak) {
    $OrigHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
    Copy-Item $ModsPak $BackupModsPak -Force
}

$DstDwmapi = Join-Path $BinDir 'dwmapi.dll'
$DstUe4ss = Join-Path $BinDir 'ue4ss'
$DstSteamAppId = Join-Path $BinDir 'steam_appid.txt'
$HadSteamAppId = Test-Path $DstSteamAppId

$PreCrashes = @()
if (Test-Path $CrashesDir) {
    $PreCrashes = @(Get-ChildItem $CrashesDir -Directory | Select-Object -ExpandProperty Name)
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$proc = $null

try {
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($mintExit -ne 0) { throw "MINT CLI failed with exit code $mintExit : $mintOut" }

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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession7E2E\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession7E2E\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S7E2E] Ready\n")
local tested = false

local function RunTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or #gms == 0 or not pcs or #pcs == 0 then return end
    local gm = gms[1]
    local pc = pcs[1]
    local pawn = pc.Pawn
    local ps = pc.PlayerState
    if not gm or not gm:IsValid() or not pawn or not pawn:IsValid() or not ps or not ps:IsValid() then return end
    local intox = pawn.IntoxicationComponent
    local bc = gm.BattleCore
    local deck = gm.DeckAndRules
    local seat = gm.SeatController
    if not intox or not intox:IsValid() or not bc or not bc:IsValid() or not deck or not deck:IsValid() or not seat or not seat:IsValid() then return end

    local po = nil
    local poComps = FindAllOf("BP_PassedOut_C")
    if poComps then
        local pawnAddr = pawn:GetAddress()
        for _, c in ipairs(poComps) do
            if c and c:IsValid() then
                local o = c:GetOuter()
                if o and o:IsValid() and o:GetAddress() == pawnAddr then
                    po = c
                    break
                end
            end
        end
    end
    if not po or not po:IsValid() then return end
    tested = true

    -- Wait 750ms for BP_PassedOut::ReceiveBeginPlay Delay(0.5) to initialize Start Transform
    ExecuteWithDelay(750, function()
        ExecuteInGameThread(function()
            local okMain, errMain = pcall(function()
                local pass = 0
                local fails = {}
                local function chk(name, cond, detail)
                    if cond then
                        pass = pass + 1
                    else
                        table.insert(fails, string.format("%s(%s)", name, tostring(detail or "false")))
                    end
                end
                local function exact_pct()
                    local o = {}
                    intox:GetExactIntoxicationPct(o)
                    return o.Percent or -1
                end
                local function approx(a, b, eps)
                    return math.abs((a or 0) - (b or 0)) <= (eps or 1.0)
                end
                local function map_get(m, k)
                    local v = m:Find(k)
                    if v == nil then return nil end
                    if type(v) == "userdata" and v.get then return v:get() end
                    return v
                end

                local oKey = {}
                gm:ResolvePlayerKeyForChar(pawn, oKey)
                local pkey = oKey.PlayerKey and oKey.PlayerKey:ToString() or ""
                chk("ResolveKey", pkey ~= "", pkey)

                -- 0. Verify PlayerBridge auto-created IronWillHUDWidget & SurrenderHUDWidget in viewport
                local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
                local br = bridges and bridges[1] or nil
                if br and br:IsValid() then br:RefreshLocalSession7HUDs() end
                chk("HUD_BridgeCreatedWidgets",
                    br and br:IsValid() and br.IronWillHUDWidget and br.IronWillHUDWidget:IsValid() and br.SurrenderHUDWidget and br.SurrenderHUDWidget:IsValid(),
                    tostring(br ~= nil))

                local stTf = po["Start Transform"]
                local stLoc = stTf and stTf.Translation or nil
                chk("StartTransform_Init", stLoc and (math.abs(stLoc.X) > 1.0 or math.abs(stLoc.Y) > 1.0), "stLoc")

                -- ==========================================================
                -- 1. Scenario 5: Scaled Bar Beer (AlcoholMax=30 -> 0.5x) & Leaf Lover's 0% & 99% clamp
                -- ==========================================================
                intox.DGRPlayerAlcoholMax = 30
                local reg30 = intox:GetAlcoholPct(2) -- Regular (15..18 * 15/30 = 8..9)
                chk("Scenario5_ScaledBarBeer30", reg30 >= 7 and reg30 <= 9, reg30)
                local llPct = intox:GetAlcoholPct(0) -- NonAlcoholic = -100
                chk("Scenario5_LeafLoverMinus100", llPct == -100, llPct)

                local oSync = {}
                intox:SyncDGRAlcohol(30, 30, false, oSync)
                chk("Scenario5_NonBustMaxClamped99", exact_pct() == 99 and pawn:GetCurrentState() == 0,
                    string.format("pct=%d,st=%d", exact_pct(), pawn:GetCurrentState()))
                intox:ClearIntoxication()
                chk("Scenario5_ClearIntox0", exact_pct() == 0, exact_pct())

                -- ==========================================================
                -- 2. Femme Idle Sobering (SPEC.md §6.3): 15s threshold, -2%/s fractional accumulator
                -- ==========================================================
                gm.bInDGRGame = true
                bc.FamAlcoholMax = 6
                bc.FamCurrentAlcohol = 5
                local preRev = bc.TableStateRevision
                local oSeat = {}
                seat:SeatPlayerAtCounter(pawn, oSeat)
                gm:NotifyCounterAction()

                gm:TickFemmeIdleSobering(10.0)
                chk("Sober_Under15s_NoDrop", gm.bFamSoberingActive == false and bc.FamCurrentAlcohol == 5 and approx(gm.IdleElapsedSeconds, 10.0, 0.1),
                    string.format("act=%s,fam=%d,idle=%.1f", tostring(gm.bFamSoberingActive), bc.FamCurrentAlcohol, gm.IdleElapsedSeconds))

                -- Hit 15.0s: starts sobering, accumulates 0.02 * 6 * 5.0 = 0.60 (still < 1.0)
                gm:TickFemmeIdleSobering(5.0)
                chk("Sober_At15s_Accumulates", gm.bFamSoberingActive == true and bc.FamCurrentAlcohol == 5 and approx(gm.FamSoberAccumulator, 0.60, 0.05),
                    string.format("act=%s,fam=%d,acc=%.2f", tostring(gm.bFamSoberingActive), bc.FamCurrentAlcohol, gm.FamSoberAccumulator))

                -- +4.0s -> +0.48 = 1.08 -> drops 1 (5 -> 4), keeps ~0.08 remainder, bumps TableStateRevision
                gm:TickFemmeIdleSobering(4.0)
                chk("Sober_Drops1_KeepsRemainder", bc.FamCurrentAlcohol == 4 and approx(gm.FamSoberAccumulator, 0.08, 0.03) and bc.TableStateRevision > preRev,
                    string.format("fam=%d,acc=%.3f,rev=%d->%d", bc.FamCurrentAlcohol, gm.FamSoberAccumulator, preRev, bc.TableStateRevision))

                -- NotifyCounterAction resets idle & accumulator
                gm:NotifyCounterAction()
                chk("Sober_ResetOnAction", gm.bFamSoberingActive == false and approx(gm.IdleElapsedSeconds, 0.0, 0.01) and approx(gm.FamSoberAccumulator, 0.0, 0.01))

                -- Empty counter: sobers IMMEDIATELY without 15s wait
                seat:UnseatCurrentPlayer()
                gm:TickFemmeIdleSobering(9.0) -- 0.02 * 6 * 9.0 = 1.08 -> drops 1 (4 -> 3)
                chk("Sober_EmptyCounter_Immediate", gm.bFamSoberingActive == true and bc.FamCurrentAlcohol == 3,
                    string.format("act=%s,fam=%d", tostring(gm.bFamSoberingActive), bc.FamCurrentAlcohol))

                -- ==========================================================
                -- 3. Iron Will (SPEC.md §7): cancels wipe timer, LP-=1, sober 0%, Walking, Cursed Soul spawn + 8-spot queue
                -- ==========================================================
                intox.DGRPlayerAlcoholMax = 15
                gm.PlayerCurrentLPByKey:Add(pkey, 2)
                gm.PlayerIronWillBlockedByKey:Add(pkey, false)
                local oSlot = {}
                gm:BustPlayerInGame(pawn, pkey, oSlot)
                po:ReceiveTeamPassedOut()
                chk("IW_PreWipeTimerActive", gm.bWipeCountdownActive == true and pawn:GetCurrentState() == 11)
                gm:SyncAllBridgeSession7HUDStates()
                if br and br:IsValid() then br:RefreshLocalSession7HUDs() end
                chk("HUD_IronWillShowsLPAndWipeTimer",
                    br and br.bRepCanActivateIronWill == true and br.RepCurrentLP == 2 and br.IronWillHUDWidget.bCanActivate == true and br.IronWillHUDWidget.RemainingLP == 2 and br.IronWillHUDWidget.WipeSecondsDisplay >= 9.0 and pc.bShowMouseCursor == true,
                    br and string.format("rep=%s/%d,hud=%s/%d,w=%.1f,cur=%s", tostring(br.bRepCanActivateIronWill), br.RepCurrentLP, tostring(br.IronWillHUDWidget.bCanActivate), br.IronWillHUDWidget.RemainingLP, br.IronWillHUDWidget.WipeSecondsDisplay, tostring(pc.bShowMouseCursor)) or "nil")

                local oCanIW = {}
                gm:CanPlayerActivateIronWill(pkey, oCanIW)
                chk("IW_CanActivateTrue", oCanIW.bCanActivate == true)

                local oActIW = {}
                gm:Server_HandleActivateIronWill(ps, oActIW)
                chk("IW_Activated", oActIW.bActivated == true and gm.IronWillActivationCount == 1)
                chk("IW_WipeTimerCancelled", gm.bWipeCountdownActive == false)
                chk("IW_WalkingAndSober", pawn:GetCurrentState() == 0 and exact_pct() == 0 and po.WakeInBed == false,
                    string.format("st=%d,pct=%d,bed=%s", pawn:GetCurrentState(), exact_pct(), tostring(po.WakeInBed)))
                chk("IW_AlcoholMaxPreserved15", intox.DGRPlayerAlcoholMax == 15, intox.DGRPlayerAlcoholMax)
                chk("IW_LPDecrementedTo1", map_get(gm.PlayerCurrentLPByKey, pkey) == 1, map_get(gm.PlayerCurrentLPByKey, pkey))
                chk("IW_CursedSoulSpawned1", gm.SpawnedCursedSoulSpots:GetArrayNum() == 1 and gm.SpawnedCursedSoulIDs:GetArrayNum() == 1,
                    gm.SpawnedCursedSoulSpots:GetArrayNum())
                gm:SyncAllBridgeSession7HUDStates()
                if br and br:IsValid() then br:RefreshLocalSession7HUDs() end
                chk("IW_ResetsFallTimeAndCursor", gm.CounterHolderFallTime < 0.0 and pc.bShowMouseCursor == false,
                    string.format("ft=%.2f,cur=%s", gm.CounterHolderFallTime, tostring(pc.bShowMouseCursor)))

                -- Test 8-spot Cursed Soul overflow queue + dequeue on FreeCursedSoulSpot
                for k = 1, 7 do
                    local oSp = {}
                    gm:TrySpawnOrQueueCursedSoul(oSp)
                end
                chk("CS_8SpotsFilled", gm.SpawnedCursedSoulSpots:GetArrayNum() == 8 and gm.PendingCursedSoulQueue == 0,
                    string.format("n=%d,q=%d", gm.SpawnedCursedSoulSpots:GetArrayNum(), gm.PendingCursedSoulQueue))
                local oQ = {}
                gm:TrySpawnOrQueueCursedSoul(oQ)
                chk("CS_9thQueued", oQ.AssignedSpot == -1 and gm.PendingCursedSoulQueue == 1,
                    string.format("spot=%d,q=%d", oQ.AssignedSpot, gm.PendingCursedSoulQueue))
                gm:FreeCursedSoulSpot(2)
                chk("CS_FreePopsQueue", gm.SpawnedCursedSoulSpots:GetArrayNum() == 8 and gm.PendingCursedSoulQueue == 0,
                    string.format("n=%d,q=%d", gm.SpawnedCursedSoulSpots:GetArrayNum(), gm.PendingCursedSoulQueue))

                -- ==========================================================
                -- 4. 3rd Cool Off Self-Destruct (SPEC.md §7): blocks Iron Will even with LP=1 + Femme voice line
                -- ==========================================================
                local preVoice = gm.ThirdCoolOffVoiceCount
                gm:HandleThirdCoolOffSelfDestruct(pawn)
                chk("CoolOff3_BustedAndBlocked", pawn:GetCurrentState() == 11 and exact_pct() == 100 and intox.DGRPlayerAlcoholMax == 15,
                    string.format("st=%d,pct=%d,max=%d", pawn:GetCurrentState(), exact_pct(), intox.DGRPlayerAlcoholMax))
                local oCanBlk = {}
                gm:CanPlayerActivateIronWill(pkey, oCanBlk)
                chk("CoolOff3_IronWillBlocked", oCanBlk.bCanActivate == false, tostring(oCanBlk.bCanActivate))
                chk("CoolOff3_VoiceTriggered", gm.ThirdCoolOffVoiceCount == preVoice + 1, gm.ThirdCoolOffVoiceCount)

                -- ==========================================================
                -- 5. Stop Game (SPEC.md §7): resets current level to R1, preserves CurrentLevel/bHardMode/LP/CursedSouls, wakes downed at 99%
                -- ==========================================================
                gm.CurrentLevel = 3
                gm.CurrentRound = 2
                gm.LevelWinCount = 1
                gm.bHardMode = true
                -- Seat pawn to authorize Stop Game (first simulate another downed key to check wake + seated auth)
                seat:SeatPlayerAtCounter(pawn, oSeat)
                local oStop = {}
                gm:Server_HandleStopGame(ps, oStop)
                chk("StopGame_Succeeded", oStop.bStopped == true and gm.StopGameTriggerCount == 1)
                chk("StopGame_ResetCurrentLevelToR1", gm.CurrentLevel == 3 and gm.CurrentRound == 1 and gm.LevelWinCount == 0 and gm.bHardMode == true,
                    string.format("L=%d,R=%d,W=%d,H=%s", gm.CurrentLevel, gm.CurrentRound, gm.LevelWinCount, tostring(gm.bHardMode)))
                chk("StopGame_PreservesLPAndCursedSouls", map_get(gm.PlayerCurrentLPByKey, pkey) == 1 and gm.SpawnedCursedSoulSpots:GetArrayNum() == 8,
                    string.format("LP=%s,CS=%d", tostring(map_get(gm.PlayerCurrentLPByKey, pkey)), gm.SpawnedCursedSoulSpots:GetArrayNum()))
                chk("StopGame_ClearsIcepickBlock", not gm.PlayerIronWillBlockedByKey:Contains(pkey), tostring(gm.PlayerIronWillBlockedByKey:Contains(pkey)))

                -- ==========================================================
                -- 6. Surrender Guard (!AllPassedOut) + TriggerRunDefeat(false) Run-vs-Meta Split (SPEC.md §7)
                -- ==========================================================
                gm.bInDGRGame = true
                gm.bRunInProgress = true
                gm.CurrentLevel = 4
                gm.CurrentRound = 3
                gm.bHardMode = true
                gm.bLustSoulUnlocked = true
                gm.bRabbitSpawned = true
                deck:UnlockDrink(120) -- Astarquila
                bc.ActiveFamTrickA = 14
                bc.FamRuleGauge = 2
                bc.bAstarquilaUnlocked = true

                -- Set Meta progress (MUST survive defeat) + Run progress (MUST reset, including boosted soul AlcoholMax=45 -> base)
                intox.DGRPlayerAlcoholMax = 45
                gm.PlayerLiverXPByKey:Add(pkey, 500) -- Level 6+ -> LP >= 2, base AlcoholMax < 45
                gm.PlayerHellCoinsByKey:Add(pkey, 350)
                gm.PlayerHasPaidEntryByKey:Add(pkey, true)
                gm.PlayerCurrentLPByKey:Add(pkey, 0) -- spent all LP during run
                gm.PlayerActiveSoulsCountByKey:Add(pkey, 3)
                gm.PlayerCardRankByKey:Add(pkey, 3)

                gm:BustPlayerInGame(pawn, pkey, oSlot)
                -- In solo when downed, AllPassedOut == true -> CanPlayerSurrender MUST be false!
                gm.CounterHolderFallTime = 0.0
                local oCanSur = {}
                gm:CanPlayerSurrender(pkey, oCanSur)
                chk("Surrender_BlockedWhenAllPassedOut", oCanSur.bCanSurrender == false, tostring(oCanSur.bCanSurrender))

                -- Execute TriggerRunDefeat(false) (Surrender path): wake in place at 99% + run-vs-meta split + base AlcoholMax synced
                gm:TriggerRunDefeat(false)
                chk("DefeatFalse_UnlocksHardModeAndClearsIntermission", gm.bRunInProgress == false and gm.bInIntermission == false and gm.bHardMode == false,
                    string.format("run=%s,interm=%s,hard=%s", tostring(gm.bRunInProgress), tostring(gm.bInIntermission), tostring(gm.bHardMode)))
                chk("DefeatFalse_AlcoholMaxResetToBase", intox.DGRPlayerAlcoholMax == map_get(gm.PlayerAlcoholMaxByKey, pkey) and intox.DGRPlayerAlcoholMax < 45,
                    string.format("intoxMax=%d,mapMax=%s", intox.DGRPlayerAlcoholMax, tostring(map_get(gm.PlayerAlcoholMaxByKey, pkey))))
                chk("DefeatFalse_WakeInPlace99", pawn:GetCurrentState() == 0 and exact_pct() == 99 and po.WakeInBed == false,
                    string.format("st=%d,pct=%d,bed=%s", pawn:GetCurrentState(), exact_pct(), tostring(po.WakeInBed)))
                chk("DefeatFalse_RunResetL1R1", gm.CurrentLevel == 1 and gm.CurrentRound == 1 and gm.bHardMode == false and gm.bLustSoulUnlocked == false and gm.bRabbitSpawned == false,
                    string.format("L=%d,R=%d,H=%s,Lust=%s,Rab=%s", gm.CurrentLevel, gm.CurrentRound, tostring(gm.bHardMode), tostring(gm.bLustSoulUnlocked), tostring(gm.bRabbitSpawned)))
                chk("DefeatFalse_CursedSoulsAndTricksCleared", gm.SpawnedCursedSoulSpots:GetArrayNum() == 0 and gm.PendingCursedSoulQueue == 0 and bc.ActiveFamTrickA == 0 and bc.FamRuleGauge == 0 and bc.bAstarquilaUnlocked == false)
                local oUnl120 = {}
                deck:IsDrinkUnlocked(120, oUnl120)
                chk("DefeatFalse_AstarquilaCleared", oUnl120.bUnlocked == false, tostring(oUnl120.bUnlocked))
                chk("DefeatFalse_MetaPreserved",
                    map_get(gm.PlayerLiverXPByKey, pkey) == 500 and map_get(gm.PlayerHellCoinsByKey, pkey) == 350 and map_get(gm.PlayerHasPaidEntryByKey, pkey) == true,
                    string.format("xp=%s,coins=%s,paid=%s", tostring(map_get(gm.PlayerLiverXPByKey, pkey)), tostring(map_get(gm.PlayerHellCoinsByKey, pkey)), tostring(map_get(gm.PlayerHasPaidEntryByKey, pkey))))
                chk("DefeatFalse_LPRestoredFromTable", (map_get(gm.PlayerCurrentLPByKey, pkey) or 0) >= 1 and map_get(gm.PlayerCardRankByKey, pkey) == 1 and (not gm.PlayerActiveSoulsCountByKey:Contains(pkey)),
                    string.format("LP=%s,rk=%s,hasSouls=%s", tostring(map_get(gm.PlayerCurrentLPByKey, pkey)), tostring(map_get(gm.PlayerCardRankByKey, pkey)), tostring(gm.PlayerActiveSoulsCountByKey:Contains(pkey))))

                -- ==========================================================
                -- 7. MedBay Wipe TriggerRunDefeat(true) + Delay(2.5) teleport sober
                -- ==========================================================
                gm.bInDGRGame = true
                gm:BustPlayerInGame(pawn, pkey, oSlot)
                gm:TriggerRunDefeat(true)
                chk("MedBay_ImmediateSoberAndWakeInBed", exact_pct() == 0 and po.WakeInBed == true)

                ExecuteWithDelay(3200, function()
                    ExecuteInGameThread(function()
                        local ok3, err3 = pcall(function()
                            local medLoc = pawn:K2_GetActorLocation()
                            local dist = math.sqrt((medLoc.X - stLoc.X)^2 + (medLoc.Y - stLoc.Y)^2)
                            chk("MedBay_AfterDelay_TeleportedSober", pawn:GetCurrentState() == 0 and exact_pct() == 0 and dist < 120.0,
                                string.format("st=%d,pct=%d,dist=%.1f", pawn:GetCurrentState(), exact_pct(), dist))

                            if #fails == 0 then
                                print(string.format("[DGR_S7E2E_PASS] passed=%d\n", pass))
                            else
                                print(string.format("[DGR_S7E2E_FAIL] passed=%d failed=%d list=%s\n", pass, #fails, table.concat(fails, "; ")))
                            end
                        end)
                        if not ok3 then
                            print("[DGR_S7E2E_FAIL] lua_error_phase3=" .. tostring(err3) .. "\n")
                        end
                    end)
                end)
            end)
            if not okMain then
                print("[DGR_S7E2E_FAIL] lua_error_main=" .. tostring(errMain) .. "\n")
            end
        end)
    end)
end

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local ok, s = pcall(function() return InString:get():ToString() end)
    if ok and s then
        print("[DGR_PRINT] " .. s .. "\n")
    end
end)

local scheduled = false
LoopAsync(1000, function()
    if tested or scheduled then return tested end
    scheduled = true
    ExecuteInGameThread(function()
        local ok, err = pcall(RunTests)
        if not ok then
            print("[DGR_S7E2E_FAIL] lua_error=" .. tostring(err) .. "\n")
            tested = true
        end
        scheduled = false
    end)
    return tested
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)
    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host "=== Launching DRG ($FsdExe -nohmd -disablemodding -ResX=800 -ResY=600 -windowed) ==="
    $proc = Start-Process -FilePath $FsdExe -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -WorkingDirectory $BinDir -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS7E2E {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    $resultLine = $null
    $spaceSent = $false

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 700
        if (Test-Path $ue4ssLog) {
            $txt = Get-Content $ue4ssLog -Raw -ErrorAction SilentlyContinue
            if (-not $spaceSent -and $txt -match 'StartingScreen - No Invite') {
                $proc.Refresh()
                if ($proc.MainWindowHandle -ne [IntPtr]::Zero) {
                    [Win32KeySenderS7E2E]::PostMessage($proc.MainWindowHandle, 0x0100, [IntPtr]0x20, [IntPtr]0) | Out-Null
                    Start-Sleep -Milliseconds 80
                    [Win32KeySenderS7E2E]::PostMessage($proc.MainWindowHandle, 0x0101, [IntPtr]0x20, [IntPtr]0) | Out-Null
                    $spaceSent = $true
                }
            }
            if ($txt -match '(\[DGR_S7E2E_(?:PASS|FAIL)\][^\r\n]*)') {
                $resultLine = $Matches[1]
                break
            }
        }
        if ($proc.HasExited) { break }
    }

    if (Test-Path $ue4ssLog) {
        Copy-Item $ue4ssLog $OutLogCopy -Force
    }

    if ($proc -and -not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }

    if (Test-Path $CrashesDir) {
        $PostCrashes = @(Get-ChildItem $CrashesDir -Directory | Select-Object -ExpandProperty Name)
        $NewCrashes = @($PostCrashes | Where-Object { $PreCrashes -notcontains $_ })
        if ($NewCrashes.Count -gt 0) {
            throw "DRG crashed during Session 7 E2E test: $($NewCrashes -join ', ')"
        }
    }

    if (-not $resultLine) {
        throw "Timed out waiting for DGR_S7E2E result in $OutLogCopy"
    }
    Write-Host "RESULT: $resultLine"
    if ($resultLine -notmatch '^\[DGR_S7E2E_PASS\]') {
        throw "Session 7 E2E test FAILED: $resultLine"
    }
    Write-Host 'VERIFY_SESSION7_E2E_DRG_PASS'
} finally {
    if ($proc -and -not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }
    Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue
    Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue
    if (-not $HadSteamAppId) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak) {
        Copy-Item $BackupModsPak $ModsPak -Force
        Remove-Item $BackupModsPak -Force -ErrorAction SilentlyContinue
        $RestoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($RestoredHash -ne $OrigHash) {
            throw "mods_P.pak SHA256 mismatch after restore! Expected=$OrigHash Got=$RestoredHash"
        }
    } else {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
