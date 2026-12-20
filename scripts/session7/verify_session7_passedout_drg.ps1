<#
.SYNOPSIS
  Real DRG client verification for Session 7 v0.15.0 (BP_PassedOut + ExecuteMedBaySequence +
  BustPlayerInGame + 4 Safe Fall Spots + ReceiveTeamPassedOut / WipeCountdownTimer 10s + TriggerRunDefeat):
  - Zero leaked vanilla stubs in DGR_Session7_P.pak
  - UAssetGUI cooked metadata verification of BP_PassedOut (all 9 vanilla functions + ExecuteMedBaySequence,
    BeginFadeToBlack Client Reliable RPC, Start Transform & WakeInBed) and BP_DGR_GameManager RepNotify fields
  - Real DRG client (-nohmd -disablemodding -ResX=800 -ResY=600 -windowed) via MINT CLI + UE4SS
  - 0 crashes, clean SHA256-verified mods_P.pak restoration.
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session7_passedout.log'

if (-not (Test-Path $PakPath)) { throw "Session 7 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session7_passedout_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object {
    $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender|Curve_Intoxication|PP_Drunken|LIB_Intoxication|Shout_BarBeingDrunk|Shout_WakingUpInCabin_Drunk|Bar_Glass_Physics_Base|IJukebox'
}
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }

foreach ($req in @(
    'FSD/Content/Character/States/BP_PassedOut.uasset',
    'FSD/Content/Character/States/BP_PassedOut.uexp',
    'FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.uasset'
)) {
    if ($pakList -notcontains $req) { throw "Required asset missing from pak: $req" }
}

# Verify cooked BP_PassedOut & BP_DGR_GameManager metadata via UAssetGUI
$MetaTmp = Join-Path $env:TEMP ("dgr_s7_po_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/Character/States/BP_PassedOut.*" -o $MetaTmp $PakPath | Out-Null
    $u = Join-Path $MetaTmp 'FSD\Content\Character\States\BP_PassedOut.uasset'
    $j = Join-Path $MetaTmp 'BP_PassedOut.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $d = Get-Content $j -Raw | ConvertFrom-Json

    $exportNames = @($d.Exports | ForEach-Object { $_.ObjectName })
    foreach ($fn in @(
        'ExecuteUbergraph_BP_PassedOut',
        'ReceiveTeamPassedOut',
        'Remove Drinking Mugs',
        'Turn Off Juke Box',
        'ReceiveStateExit',
        'ReceiveStateEnter',
        'BeginFadeToBlack',
        'ReceiveBeginPlay',
        'AllPassedOut',
        'ExecuteMedBaySequence'
    )) {
        if ($exportNames -notcontains $fn) { throw "BP_PassedOut missing function: $fn" }
    }

    $fadeExp = $d.Exports | Where-Object { $_.ObjectName -eq 'BeginFadeToBlack' } | Select-Object -First 1
    $ff = [string]$fadeExp.FunctionFlags
    if (($ff -notmatch 'FUNC_Net') -or ($ff -notmatch 'FUNC_NetClient') -or ($ff -notmatch 'FUNC_NetReliable')) {
        throw "BP_PassedOut::BeginFadeToBlack missing Client Reliable RPC flags: $ff"
    }

    $poProps = @{}
    foreach ($exp in $d.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) { $poProps[$p.Name] = $p }
        }
    }
    foreach ($vp in @('Start Transform', 'WakeInBed')) {
        if (-not $poProps.ContainsKey($vp)) { throw "BP_PassedOut missing property: $vp" }
    }

    # Verify all 4 Delay calls in ExecuteUbergraph_BP_PassedOut have valid Linkage (EX_SkipOffsetConst >= 0, not EX_IntConst -1)
    $ubExp = $d.Exports | Where-Object { $_.ObjectName -eq 'ExecuteUbergraph_BP_PassedOut' } | Select-Object -First 1
    $delayCount = 0
    foreach ($ins in $ubExp.ScriptBytecode) {
        if ($ins.Parameters -and $ins.Parameters.Count -eq 3 -and $ins.Parameters[2].Value -and $ins.Parameters[2].Value.Count -ge 1) {
            $p2 = $ins.Parameters[2]
            if ($p2.'$type' -match 'EX_StructConst') {
                $linkNode = $p2.Value[0]
                if ($linkNode.'$type' -match 'EX_SkipOffsetConst') {
                    if ([int]$linkNode.Value -lt 0) {
                        throw "BP_PassedOut has negative Delay Linkage=$($linkNode.Value) in ExecuteUbergraph_BP_PassedOut!"
                    }
                    $delayCount++
                } elseif ($linkNode.'$type' -match 'EX_IntConst') {
                    throw "BP_PassedOut has broken Delay Linkage=$($linkNode.Value) (EX_IntConst) in ExecuteUbergraph_BP_PassedOut!"
                }
            }
        }
    }
    if ($delayCount -lt 4) { throw "Expected >= 4 Delay nodes in ExecuteUbergraph_BP_PassedOut, found $delayCount" }

    # Verify GameManager RepNotify metadata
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
        @{ Name='bWipeCountdownActive'; Rep='OnRep_bWipeCountdownActive' }
    )) {
        $p = $gmProps[$chk.Name]
        if (-not $p -or ([string]$p.PropertyFlags -notmatch 'CPF_Net') -or ([string]$p.PropertyFlags -notmatch 'CPF_RepNotify') -or ($p.RepNotifyFunc -ne $chk.Rep)) {
            throw "GameManager RepNotify metadata invalid for $($chk.Name)"
        }
    }
    foreach ($netP in @('bInDGRGame', 'WipeCountdownRemaining', 'CounterHolderPlayerId')) {
        $p = $gmProps[$netP]
        if (-not $p -or ([string]$p.PropertyFlags -notmatch 'CPF_Net')) {
            throw "GameManager missing CPF_Net on $netP"
        }
    }
    Write-Host 'Verified BP_PassedOut (9 vanilla funcs + ExecuteMedBaySequence + Client Reliable BeginFadeToBlack) and GameManager RepNotify metadata, 0 leaked stubs.'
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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession7PassedOut\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession7PassedOut\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S7PO] Ready\n")
local tested = false

local function RunTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or #gms == 0 or not pcs or #pcs == 0 then return end
    local gm = gms[1]
    local pawn = pcs[1].Pawn
    if not gm or not gm:IsValid() or not pawn or not pawn:IsValid() then return end
    local intox = pawn.IntoxicationComponent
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
    if not intox or not intox:IsValid() or not po or not po:IsValid() then return end
    tested = true
    -- Give ReceiveBeginPlay's Delay(0.5) time to finish before inspecting Start Transform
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
        return math.abs((a or 0) - (b or 0)) <= (eps or 2.0)
    end

    -- 0. Verify Start Transform was initialized by ReceiveBeginPlay Delay(0.5) to MedBay (non-zero!)
    local stTf = po["Start Transform"]
    local stLoc = stTf and stTf.Translation or nil
    local stNonZero = stLoc and (math.abs(stLoc.X) > 1.0 or math.abs(stLoc.Y) > 1.0 or math.abs(stLoc.Z) > 1.0)
    chk("BeginPlay_StartTransform_MedBay", stNonZero == true,
        stLoc and string.format("%.1f,%.1f,%.1f", stLoc.X, stLoc.Y, stLoc.Z) or "nil")

    -- 1. Verify 4 safe fall coordinates (SPEC.md §2)
    local expLocs = {
        [0] = {2170.0, -540.0, -625.0},
        [1] = {2120.0, -450.0, -625.0},
        [2] = {2480.0, -540.0, -625.0},
        [3] = {2560.0, -470.0, -625.0},
    }
    for s = 0, 3 do
        local loc = gm:GetSafeFallLocation(s)
        local e = expLocs[s]
        chk("SafeFallLoc_" .. s,
            loc and approx(loc.X, e[1], 0.5) and approx(loc.Y, e[2], 0.5) and approx(loc.Z, e[3], 0.5),
            loc and string.format("%.1f,%.1f,%.1f", loc.X, loc.Y, loc.Z) or "nil")
    end

    -- Verify slot allocation uniqueness for 4 distinct keys, then clear
    local s0, s1, s2, s3 = {}, {}, {}, {}
    gm:AllocateSafeFallSlot("TestA", s0)
    gm:AllocateSafeFallSlot("TestB", s1)
    gm:AllocateSafeFallSlot("TestC", s2)
    gm:AllocateSafeFallSlot("TestD", s3)
    chk("AllocSlots_0123", s0.AssignedSlot == 0 and s1.AssignedSlot == 1 and s2.AssignedSlot == 2 and s3.AssignedSlot == 3,
        string.format("%s,%s,%s,%s", tostring(s0.AssignedSlot), tostring(s1.AssignedSlot), tostring(s2.AssignedSlot), tostring(s3.AssignedSlot)))
    gm.DownedFallSlotByKey:Empty()

    -- Resolve real key for local pawn
    local oKey = {}
    gm:ResolvePlayerKeyForChar(pawn, oKey)
    local pkey = oKey.PlayerKey and oKey.PlayerKey:ToString() or ""
    chk("ResolveKey_NonEmpty", pkey ~= "", tostring(pkey))

    -- 2. Strictly check LP over DownedInGamePlayers only
    gm.PlayerCurrentLPByKey:Add("BystanderKey", 2)
    local oLP0 = {}
    gm:HasAnyDownedPlayerAvailableLP(oLP0)
    chk("LP_BystanderIgnored", oLP0.bHasLP == false, tostring(oLP0.bHasLP))

    -- Give real player LP=1 and bust them in game (preserving DGRPlayerAlcoholMax=15)
    intox.DGRPlayerAlcoholMax = 15
    gm.bInDGRGame = true
    gm.PlayerCurrentLPByKey:Add(pkey, 1)
    gm.PlayerIronWillBlockedByKey:Add(pkey, false)

    local oSlot = {}
    gm:BustPlayerInGame(pawn, pkey, oSlot)
    chk("Bust_Slot0", oSlot.AssignedSlot == 0, tostring(oSlot.AssignedSlot))
    chk("Bust_StatePassedOut", pawn:GetCurrentState() == 11, pawn:GetCurrentState())
    chk("Bust_Intox100", exact_pct() == 100, exact_pct())
    chk("Bust_PreservesAlcoholMax15", intox.DGRPlayerAlcoholMax == 15, intox.DGRPlayerAlcoholMax)
    chk("Bust_CounterHolderPreserved", gm.CounterHolderPlayerId:ToString() == pkey, gm.CounterHolderPlayerId:ToString())
    chk("Bust_UsableBlocked", pawn.UsableComponent.Usable == false, tostring(pawn.UsableComponent.Usable))
    local locAfter = pawn:K2_GetActorLocation()
    chk("Bust_AtSafeFallSpot0", approx(locAfter.X, 2170.0, 15.0) and approx(locAfter.Y, -540.0, 15.0),
        string.format("%.1f,%.1f,%.1f", locAfter.X, locAfter.Y, locAfter.Z))

    local oDown = {}
    gm:IsPlayerDownedInGame(pkey, oDown)
    chk("Bust_InDownedSet", oDown.bIsDowned == true, tostring(oDown.bIsDowned))

    local oAllPO = {}
    gm:IsAllPlayersPassedOut(oAllPO)
    chk("Bust_AllPassedOutTrue", oAllPO.bAllPassedOut == true, tostring(oAllPO.bAllPassedOut))

    local oPOPure = {}
    po:AllPassedOut(oPOPure)
    chk("BP_PassedOut_AllPassedOutTrue", oPOPure.AllPassedOut == true, tostring(oPOPure.AllPassedOut))

    local oLP1 = {}
    gm:HasAnyDownedPlayerAvailableLP(oLP1)
    chk("Bust_HasAvailableLP", oLP1.bHasLP == true, tostring(oLP1.bHasLP))

    -- Check Icepick block suppresses HasAnyDownedPlayerAvailableLP
    gm.PlayerIronWillBlockedByKey:Add(pkey, true)
    local oLPBlk = {}
    gm:HasAnyDownedPlayerAvailableLP(oLPBlk)
    chk("IcepickBlock_SuppressesLP", oLPBlk.bHasLP == false, tostring(oLPBlk.bHasLP))
    gm.PlayerIronWillBlockedByKey:Add(pkey, false)

    -- 2b. Verify SeatPlayerAtCounter transfers CounterHolderPlayerId & resets CounterHolderFallTime
    local seat = gm.SeatController
    if seat and seat:IsValid() then
        gm.CounterHolderPlayerId = "OldDownedPlayerKey"
        gm.CounterHolderFallTime = 123.0
        local oSeat = {}
        seat:SeatPlayerAtCounter(pawn, oSeat)
        chk("Seat_TransfersCounterHolder",
            oSeat.bSuccess == true and gm.CounterHolderPlayerId:ToString() == pkey and approx(gm.CounterHolderFallTime, -1.0, 0.01),
            string.format("ok=%s,holder=%s,fallT=%.1f", tostring(oSeat.bSuccess), gm.CounterHolderPlayerId:ToString(), gm.CounterHolderFallTime))
        seat:UnseatCurrentPlayer()
        -- UnseatCurrentPlayer restores pawn to Walking; re-bust so pawn is PassedOut for ReceiveTeamPassedOut test
        gm:BustPlayerInGame(pawn, pkey, oSlot)
    else
        chk("Seat_Valid", false, "nil")
    end

    -- 3. Trigger native BP_PassedOut::ReceiveTeamPassedOut() with LP=1 -> starts 10s WipeCountdownTimer (NOT immediate MedBay)
    po:ReceiveTeamPassedOut()
    chk("WipeTimer_Active", gm.bWipeCountdownActive == true, tostring(gm.bWipeCountdownActive))
    chk("WipeTimer_Remaining10s", gm.WipeCountdownRemaining >= 9.5 and gm.WipeCountdownRemaining <= 10.0, gm.WipeCountdownRemaining)
    chk("WipeTimer_NoImmediateWakeInBed", po.WakeInBed == false, tostring(po.WakeInBed))

    -- Wait 600ms to confirm repeating 0.25s timer ticks down WipeCountdownRemaining
    ExecuteWithDelay(600, function()
        ExecuteInGameThread(function()
            local ok2, err2 = pcall(function()
                chk("WipeTimer_TickedDown", gm.bWipeCountdownActive == true and gm.WipeCountdownRemaining < 9.9,
                    string.format("act=%s,rem=%.2f", tostring(gm.bWipeCountdownActive), gm.WipeCountdownRemaining))

                -- 3b. Late Join / non-AllPassedOut cancels WipeCountdownTimer automatically on next tick
                pawn:ChangeState(0) -- Walking -> IsAllPlayersPassedOut() becomes false
                ExecuteWithDelay(400, function()
                    ExecuteInGameThread(function()
                        local ok2b, err2b = pcall(function()
                            chk("WipeTimer_CancelledOnNotAllPassedOut", gm.bWipeCountdownActive == false, tostring(gm.bWipeCountdownActive))

                            -- Re-bust for Test 4 (TriggerRunDefeat(false): wake in place at 99%)
                            gm:BustPlayerInGame(pawn, pkey, oSlot)
                            local preDefCnt = gm.DefeatTriggerCount
                            gm:TriggerRunDefeat(false)
                            chk("DefeatNoMedBay_Triggered", gm.DefeatTriggerCount == preDefCnt + 1 and gm.LastDefeatUsedMedBay == false)
                            chk("DefeatNoMedBay_TimerCancelled", gm.bWipeCountdownActive == false and gm.bInDGRGame == false)
                            chk("DefeatNoMedBay_StateWalking", pawn:GetCurrentState() == 0, pawn:GetCurrentState())
                            chk("DefeatNoMedBay_Intox99", exact_pct() == 99, exact_pct())
                            chk("DefeatNoMedBay_PreservesAlcoholMax15", intox.DGRPlayerAlcoholMax == 15, intox.DGRPlayerAlcoholMax)
                            chk("DefeatNoMedBay_WakeInBedFalse", po.WakeInBed == false, tostring(po.WakeInBed))
                            chk("DefeatNoMedBay_DownedCleared", gm.DownedInGamePlayers:GetArrayNum() == 0, gm.DownedInGamePlayers:GetArrayNum())
                            local locWake = pawn:K2_GetActorLocation()
                            chk("DefeatNoMedBay_StayedInPlace", approx(locWake.X, 2170.0, 30.0) and approx(locWake.Y, -540.0, 30.0),
                                string.format("%.1f,%.1f,%.1f", locWake.X, locWake.Y, locWake.Z))

                            -- 5. Disconnect of last LP holder during WipeCountdownTimer -> immediate MedBay defeat + full 2.5s Delay teleport!
                            gm.bInDGRGame = true
                            gm.PlayerCurrentLPByKey:Add(pkey, 1)
                            gm:BustPlayerInGame(pawn, pkey, oSlot)
                            po:ReceiveTeamPassedOut()
                            chk("WipeTimer2_Active", gm.bWipeCountdownActive == true)
                            gm:HandlePlayerDisconnectedDuringWipe(pkey)
                            chk("DisconnectLastLP_TriggersMedBayDefeat",
                                gm.DefeatTriggerCount == preDefCnt + 2 and gm.LastDefeatUsedMedBay == true and gm.bWipeCountdownActive == false,
                                string.format("cnt=%d,med=%s,act=%s", gm.DefeatTriggerCount, tostring(gm.LastDefeatUsedMedBay), tostring(gm.bWipeCountdownActive)))
                            chk("MedBayDefeat_SoberZero", exact_pct() == 0, exact_pct())
                            chk("MedBayDefeat_WakeInBedTrue", po.WakeInBed == true, tostring(po.WakeInBed))
                            chk("MedBayDefeat_UsableRestored", pawn.UsableComponent.Usable == true, tostring(pawn.UsableComponent.Usable))

                            -- Wait 3.2s for ExecuteMedBaySequence Delay(2.5) to complete teleport to Start Transform + Walking
                            ExecuteWithDelay(3200, function()
                                ExecuteInGameThread(function()
                                    local ok3, err3 = pcall(function()
                                        local medLoc = pawn:K2_GetActorLocation()
                                        local distToMed = math.sqrt((medLoc.X - stLoc.X)^2 + (medLoc.Y - stLoc.Y)^2)
                                        chk("MedBayAfterDelay_WalkingAndSober",
                                            pawn:GetCurrentState() == 0 and exact_pct() == 0 and intox.DGRPlayerAlcoholMax == 15,
                                            string.format("state=%d,pct=%d,max=%d", pawn:GetCurrentState(), exact_pct(), intox.DGRPlayerAlcoholMax))
                                        chk("MedBayAfterDelay_TeleportedToMedBay",
                                            distToMed < 120.0,
                                            string.format("medLoc=%.1f,%.1f,%.1f stLoc=%.1f,%.1f,%.1f dist=%.1f",
                                                medLoc.X, medLoc.Y, medLoc.Z, stLoc.X, stLoc.Y, stLoc.Z, distToMed))

                                        if #fails == 0 then
                                            print(string.format("[DGR_S7PO_PASS] passed=%d\n", pass))
                                        else
                                            print(string.format("[DGR_S7PO_FAIL] passed=%d failed=%d list=%s\n", pass, #fails, table.concat(fails, "; ")))
                                        end
                                    end)
                                    if not ok3 then
                                        print("[DGR_S7PO_FAIL] lua_error_phase3=" .. tostring(err3) .. "\n")
                                    end
                                end)
                            end)
                        end)
                        if not ok2b then
                            print("[DGR_S7PO_FAIL] lua_error_phase2b=" .. tostring(err2b) .. "\n")
                        end
                    end)
                end)
            end)
            if not ok2 then
                print("[DGR_S7PO_FAIL] lua_error_phase2=" .. tostring(err2) .. "\n")
            end
        end)
    end)
            end)
            if not okMain then
                print("[DGR_S7PO_FAIL] lua_error_main=" .. tostring(errMain) .. "\n")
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
            print("[DGR_S7PO_FAIL] lua_error=" .. tostring(err) .. "\n")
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
public static class Win32KeySenderS7PO {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $ue4ssLog = Join-Path $DstUe4ss 'UE4SS.log'
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    $resultLine = $null

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        if ($proc.HasExited) { break }
        if (Test-Path $ue4ssLog) {
            $fs = [System.IO.File]::Open($ue4ssLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()
            if ($txt -and $txt -match '\[DGR_S7PO_(PASS|FAIL)\][^\r\n]*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS7PO]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS7PO]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
    }

    if (Test-Path $ue4ssLog) { Copy-Item $ue4ssLog $OutLogCopy -Force }
    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 800
    }

    $newCrashes = @()
    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object { $_.CreationTime -gt $StartTime }
    }
    if ($newCrashes.Count -gt 0) {
        throw "DRG crashed during Session 7 PassedOut test: $($newCrashes.Name -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for DGR_S7PO result in $OutLogCopy"
    }
    Write-Host "RESULT: $resultLine"
    if ($resultLine -notmatch '^\[DGR_S7PO_PASS\]') {
        throw "Session 7 PassedOut test FAILED: $resultLine"
    }
    Write-Host "VERIFY_SESSION7_PASSEDOUT_DRG_PASS"
}
finally {
    Get-Process FSD-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 800
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak -and (Test-Path $BackupPak)) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) { throw "SHA256 mismatch restoring mods_P.pak!" }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (-not $HadModsPak -and (Test-Path $ModsPak)) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
