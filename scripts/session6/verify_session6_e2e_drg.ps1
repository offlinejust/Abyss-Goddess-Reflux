<#
.SYNOPSIS
  End-to-End verification of Session 6 (v0.13.0) in real DRG client:
  - Zero leaked vanilla stubs in DGR_Session6_P.pak
  - UAssetGUI RepNotify metadata verification on BP_DGR_BattleCore (BattlePhase, FamCurrentAlcohol,
    FamAlcoholMax, FamRuleGauge, ActiveFamTrickA, ActiveFamTrickB, BoardDrinkIDs, BoardGlassOpened,
    TableStateRevision) and Server_StopCoinFlip RPC on BP_DGR_PlayerBridge
  - Real DRG client (-nohmd -disablemodding) test via MINT CLI + UE4SS:
    * GameManager -> BattleCore / DeckAndRules / DrinkVFXController / CoinFlipActor auto-spawn & wiring
    * Level progression L1-L5+ and Hard Mode (x1.5)
    * Full Turn State Machine: PlayDrinkToBoard -> RerollBoard -> PlayBoard -> SelectTrickCard ->
      CoinFlip -> SelectGlassPlayer -> SelectGlassBartender -> Cheer -> BustCheck -> DrawCard ->
      SuggestChangeRules -> ReduceAlcohol
    * All 8 CanUseTrick checks, all 10 active cards + 2 passive cards, 3rd Cool Off self-destruct,
      Pukey Kiss victory unlocking Astarquila (120) + Overkill reward, Final Verdict (0014) rollback,
      Demon's Decree (0013), Femme's Blessing (0017), BustBoth draw, +20 discard coins, Liver XP,
      safe VFX of all 12 drinks (no teleport/impulse/InstantPassout/loadout swap)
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
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session6_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session6_e2e.log'

if (-not (Test-Path $PakPath)) { throw "Session 6 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session6_e2e_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }
foreach ($req in @(
    'FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_PlayerBridge.uasset',
    'FSD/Content/DGR_Mod/Core/BPFL_DGR_BattleMath.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_DeckAndRules.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_DrinkVFXController.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_CoinFlipActor.uasset',
    'FSD/Content/DGR_Mod/Core/BP_DGR_BattleCore.uasset'
)) {
    if ($pakList -notcontains $req) { throw "Required asset missing from pak: $req" }
}

# Verify cooked RepNotify metadata on BP_DGR_BattleCore via UAssetGUI
$MetaTmp = Join-Path $env:TEMP ("dgr_s6_e2e_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_BattleCore.*" -o $MetaTmp $PakPath | Out-Null
    $u = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_BattleCore.uasset'
    $j = Join-Path $MetaTmp 'BP_DGR_BattleCore.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $u, $j, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $d = Get-Content $j -Raw | ConvertFrom-Json
    foreach ($check in @(
        @{ Prop='BattlePhase'; Rep='OnRep_BattlePhase' },
        @{ Prop='FamCurrentAlcohol'; Rep='OnRep_FamCurrentAlcohol' },
        @{ Prop='FamAlcoholMax'; Rep='OnRep_FamAlcoholMax' },
        @{ Prop='FamRuleGauge'; Rep='OnRep_FamRuleGauge' },
        @{ Prop='ActiveFamTrickA'; Rep='OnRep_ActiveFamTrickA' },
        @{ Prop='ActiveFamTrickB'; Rep='OnRep_ActiveFamTrickB' },
        @{ Prop='BoardDrinkIDs'; Rep='OnRep_BoardDrinkIDs' },
        @{ Prop='BoardGlassOpened'; Rep='OnRep_BoardGlassOpened' },
        @{ Prop='TableStateRevision'; Rep='OnRep_TableStateRevision' }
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
            throw "RepNotify metadata invalid for $($check.Prop) on BP_DGR_BattleCore"
        }
    }
    Write-Host 'Verified BP_DGR_BattleCore RepNotify metadata (9 core RepNotify properties, 0 leaked stubs).'

    # Verify Server_StopCoinFlip RPC flags on BP_DGR_PlayerBridge
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_PlayerBridge.*" -o $MetaTmp $PakPath | Out-Null
    $ub = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_PlayerBridge.uasset'
    $jb = Join-Path $MetaTmp 'BP_DGR_PlayerBridge.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $ub, $jb, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $db = Get-Content $jb -Raw | ConvertFrom-Json
    $rpcFound = $false
    foreach ($exp in $db.Exports) {
        if ($exp.ObjectName -eq 'Server_StopCoinFlip') {
            $ff = [string]$exp.FunctionFlags
            if (($ff -match 'FUNC_Net') -and ($ff -match 'FUNC_NetServer') -and ($ff -match 'FUNC_NetReliable')) {
                $rpcFound = $true
                break
            }
        }
    }
    if (-not $rpcFound) { throw "BP_DGR_PlayerBridge::Server_StopCoinFlip missing FUNC_Net|FUNC_NetServer|FUNC_NetReliable" }
    Write-Host 'Verified BP_DGR_PlayerBridge::Server_StopCoinFlip Server Reliable RPC metadata.'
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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession6E2E\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession6E2E\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S6E2E] Ready\n")
local tested = false

local function arr_len(a)
    if not a then return 0 end
    local ok, n = pcall(function() return a:GetArrayNum() end)
    if ok and n then return n end
    local ok2, n2 = pcall(function() return #a end)
    if ok2 and n2 then return n2 end
    return 0
end

local function set_hand(core, cards, sealed, rems)
    core.HandCards = cards
    core.HandSealed = sealed
    core.HandRemainTurns = rems
end

local function push_hand(core, cardId, rem)
    local n = arr_len(core.HandCards)
    local c, s, r = {}, {}, {}
    for i = 1, n do
        c[i] = core.HandCards[i]
        s[i] = core.HandSealed[i]
        r[i] = core.HandRemainTurns[i]
    end
    c[n + 1] = cardId
    s[n + 1] = false
    r[n + 1] = rem or 0
    core.HandCards = c
    core.HandSealed = s
    core.HandRemainTurns = r
end

local function RunE2ETests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local pcs = FindAllOf("BP_PlayerController_SpaceRig_C")
    if not gms or #gms == 0 or not pcs or #pcs == 0 then return end
    local gm = gms[1]
    local core = gm.BattleCore
    local pawn = pcs[1].Pawn
    if not core or not core:IsValid() or not pawn or not pawn:IsValid() then return end
    tested = true

    local pass = 0
    local fails = {}
    local function chk(name, cond, detail)
        if cond then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(%s)", name, tostring(detail or "false")))
        end
    end

    local deck = core.DeckAndRules
    local vfx = core.DrinkVFXController
    local coin = core.CoinFlipActor
    chk("GM_HasBattleCore", core ~= nil and core:IsValid())
    chk("Core_HasDeckAndRules", deck ~= nil and deck:IsValid())
    chk("Core_HasDrinkVFXController", vfx ~= nil and vfx:IsValid())
    chk("Core_HasCoinFlipActor", coin ~= nil and coin:IsValid())
    core.ActiveDrinkerChar = pawn

    -- 1. Level progression L1-L5+ and Hard Mode (x1.5)
    local expectedMax = {
        {1,1,false,6}, {1,3,false,18}, {2,2,false,42}, {3,3,false,78},
        {4,1,false,108}, {4,3,false,168}, {5,1,false,186}, {5,3,false,198},
        {6,2,false,222}, {1,1,true,9}, {4,3,true,252}, {5,1,true,279}
    }
    for _, tc in ipairs(expectedMax) do
        core:StartBattleRound(tc[1], tc[2], tc[3], 15, 0, 2, 100, 0)
        chk(string.format("FamMax_L%dR%d_H%s", tc[1], tc[2], tostring(tc[3])),
            core.FamAlcoholMax == tc[4],
            string.format("got=%d,exp=%d", core.FamAlcoholMax, tc[4]))
    end

    -- 2. Turn State Machine: PlayDrinkToBoard -> RerollBoard -> PlayBoard -> SelectTrickCard
    core:StartBattleRound(2, 1, false, 20, 2, 4, 200, 0)
    chk("Start_Phase1", core.BattlePhase == 1, core.BattlePhase)
    chk("Start_Board3", arr_len(core.BoardDrinkIDs) == 3, arr_len(core.BoardDrinkIDs))
    chk("Start_InitHand2", arr_len(core.HandCards) == 2, arr_len(core.HandCards))
    local revBefore = core.TableStateRevision

    local oOk, oCost = {}, {}
    core:RerollBoard(oOk, oCost)
    chk("Reroll_L2_Cost20", oOk.bSuccess == true and oCost.CostPaid == 20 and core.PlayerCoins == 180,
        string.format("ok=%s,cost=%s,coins=%d", tostring(oOk.bSuccess), tostring(oCost.CostPaid), core.PlayerCoins))
    chk("Reroll_Count1", core.CurrentTurnRerolls == 1, core.CurrentTurnRerolls)
    chk("RepNotify_RevInc", core.TableStateRevision > revBefore, core.TableStateRevision)

    local expBonus = core.LastDeckBonus
    local cPrePlay = core.PlayerCoins
    local oPlayOk, oPlayBon = {}, {}
    core:PlayBoard(oPlayOk, oPlayBon)
    chk("PlayBoard_Phase3", oPlayOk.bSuccess == true and core.BattlePhase == 3, core.BattlePhase)
    chk("PlayBoard_DeckBonus", core.PlayerCoins == math.min(999, cPrePlay + expBonus),
        string.format("coins=%d,exp=%d", core.PlayerCoins, math.min(999, cPrePlay + expBonus)))

    -- 3. CanUseTrick: ALL 8 failure reasons + OK
    local oCan, oReas = {}, {}
    core:CanUseTrick(99, oCan, oReas)
    chk("CanUse_1_InvalidItem", oCan.bCanUse == false and oReas.FailReason == 1, oReas.FailReason)

    set_hand(core, {101, 1, 9, 4}, {false, false, false, false}, {2, 0, 0, 0})

    core:CanUseTrick(0, oCan, oReas)
    chk("CanUse_2_NotSelectable", oCan.bCanUse == false and oReas.FailReason == 2, oReas.FailReason)

    core.HandSealed = {false, true, false, false}
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_3_Sealed", oCan.bCanUse == false and oReas.FailReason == 3, oReas.FailReason)
    core.HandSealed = {false, false, false, false}

    core.BoardGlassOpened = {true, true, true}
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_4_NoTargetGlass", oCan.bCanUse == false and oReas.FailReason == 4, oReas.FailReason)
    core.BoardGlassOpened = {false, false, false}

    core.PlayerAlcoholMax = 20; core.RoundAlcoholMaxPenalty = 0; core.PlayerCurrentAlcohol = 10
    core:CanUseTrick(2, oCan, oReas)
    chk("CanUse_5_ReqAlc_PukeyKiss", oCan.bCanUse == false and oReas.FailReason == 5, oReas.FailReason)
    core.PlayerCurrentAlcohol = 16; core.ActiveFamTrickA = 9
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_5_BrainFog_Plus20", oCan.bCanUse == false and oReas.FailReason == 5, oReas.FailReason)
    core.ActiveFamTrickA = 0

    core.bFamRestrictionActive = true; core.PlayerCurrentAlcohol = 5; core.FamCurrentAlcohol = 10
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_6_FamRestriction", oCan.bCanUse == false and oReas.FailReason == 6, oReas.FailReason)
    core.bFamRestrictionActive = false

    core.ActiveFamTrickA = 12; core.AllowedTrickID = 4; core.PlayerCurrentAlcohol = 16
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_7_TrickTypeLocked", oCan.bCanUse == false and oReas.FailReason == 7, oReas.FailReason)
    core.ActiveFamTrickA = 0; core.AllowedTrickID = 0

    core.ActiveFamTrickA = 19; core.PlayerCoins = 50; core.PlayerCurrentAlcohol = 16
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_8_CoinShortage", oCan.bCanUse == false and oReas.FailReason == 8, oReas.FailReason)

    core.PlayerCoins = 150
    core:CanUseTrick(1, oCan, oReas)
    chk("CanUse_0_OK", oCan.bCanUse == true and oReas.FailReason == 0, oReas.FailReason)
    core.ActiveFamTrickA = 0

    -- 4. Active Cards: 0001 Check, 0004 Demon's Blessing, 0008 CoinFlip, 0010 Reset-Shot
    local oUseOk, oUseF = {}, {}
    core:UseTrickCard(1, 0, oUseOk, oUseF)
    chk("Card0001_Check_Opens0", oUseOk.bSuccess == true and core.BoardGlassOpened[1] == true)

    -- Check (0001) on already-opened glass 0 must fail with FailReason=4 without consuming card
    push_hand(core, 1, 0)
    local hLenPreChk = arr_len(core.HandCards)
    core:UseTrickCard(hLenPreChk - 1, 0, oUseOk, oUseF)
    chk("Card0001_RejectAlreadyOpenedGlass", oUseOk.bSuccess == false and oUseF.FailReason == 4 and arr_len(core.HandCards) == hLenPreChk,
        string.format("ok=%s,f=%s,len=%d", tostring(oUseOk.bSuccess), tostring(oUseF.FailReason), arr_len(core.HandCards)))
    -- Remove test card 1 from end so subsequent indices stay unchanged
    core:UseTrickCard(hLenPreChk - 1, 1, oUseOk, oUseF)
    core.BoardGlassOpened = {true, false, false}

    core:SetSkillRank(4, 2) -- R3 => x4 (requires 34 alcohol)
    core.PlayerCurrentAlcohol = 40
    core:UseTrickCard(2, 1, oUseOk, oUseF)
    chk("Card0004_DemonBlessing_R3_x4", oUseOk.bSuccess == true and math.abs(core.BoardGlassMultipliers[2] - 4.0) < 0.01, core.BoardGlassMultipliers[2])

    -- Test CoinFlip rank speeds R1..R4 (100/50/25/10%) via UseTrickCard(0008)
    local coinSpeeds = { {0, 100.0}, {1, 50.0}, {2, 25.0}, {3, 10.0} }
    local oCfAcc, oCfId = {}, {}
    core.PlayerCurrentAlcohol = 50
    for _, cs in ipairs(coinSpeeds) do
        core:SetSkillRank(8, cs[1])
        push_hand(core, 8, 0)
        core:UseTrickCard(arr_len(core.HandCards) - 1, 2, oUseOk, oUseF)
        chk("Card0008_Speed_R" .. tostring(cs[1] + 1),
            oUseOk.bSuccess == true and core.BattlePhase == 4 and math.abs(coin.RotateSpeedPercent - cs[2]) < 0.01,
            string.format("got=%.1f,exp=%.1f", coin.RotateSpeedPercent, cs[2]))
        core:CompleteCoinFlip(cs[1] == 0 and 3 or 10, oCfAcc, oCfId)
    end
    chk("Card0008_Phase10_Hellspiritus", oCfAcc.bAccepted == true and oCfId.ResultDrinkID == 40 and core.BoardDrinkIDs[3] == 40 and core.BoardDrinkAlcohols[3] == 9)

    -- Test ShuffleDrinksOnBoard actually permutes 3 glasses while preserving ID<->Alcohol pairing
    local slotSeen = { [1]=false, [2]=false, [3]=false }
    local shufIntact = true
    for _ = 1, 60 do
        core.BattlePhase = 1
        core.BoardDrinkIDs = {10, 20, 40}
        core.BoardDrinkAlcohols = {1, 5, 9}
        core:PlayBoard(oPlayOk, oPlayBon)
        local found40 = 0
        for s = 1, 3 do
            local id = core.BoardDrinkIDs[s]
            local al = core.BoardDrinkAlcohols[s]
            if (id == 10 and al ~= 1) or (id == 20 and al ~= 5) or (id == 40 and al ~= 9) then shufIntact = false end
            if id == 40 then found40 = s end
        end
        if found40 > 0 then slotSeen[found40] = true else shufIntact = false end
    end
    chk("ShuffleDrinksOnBoard_RealPermutation", shufIntact and slotSeen[1] and slotSeen[2] and slotSeen[3],
        string.format("intact=%s,slots=%s/%s/%s", tostring(shufIntact), tostring(slotSeen[1]), tostring(slotSeen[2]), tostring(slotSeen[3])))

    push_hand(core, 10, 0)
    core:UseTrickCard(arr_len(core.HandCards) - 1, 0, oUseOk, oUseF)
    chk("Card0010_ResetShot_PreservesPassive101", oUseOk.bSuccess == true and core.HandCards[1] == 101, core.HandCards[1])

    -- 5. Card 0003 Cool Off: 1st, 2nd, 3rd self-destruct -> bIronWillBlockedByIcepick
    core:StartBattleRound(1, 3, false, 20, 0, 4, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 12
    set_hand(core, {3, 3, 3}, {false, false, false}, {0, 0, 0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    chk("Card0003_CoolOff_1st", oUseOk.bSuccess == true and core.PlayerCurrentAlcohol == 4 and core.RoundAlcoholMaxPenalty == 3)
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    chk("Card0003_CoolOff_2nd", oUseOk.bSuccess == true and core.PlayerCurrentAlcohol == 0 and core.RoundAlcoholMaxPenalty == 6)
    core.PlayerCurrentAlcohol = 5
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    chk("Card0003_CoolOff_3rd_SelfDestruct", oUseOk.bSuccess == true and core.bIronWillBlockedByIcepick == true and core.LastRoundOutcome == 3 and core.BattlePhase == 12)

    -- 6. Card 0009 Pukey Kiss victory -> unlocks Astarquila (120) + Overkill reward (137)
    core:StartBattleRound(1, 1, false, 20, 0, 4, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 17; core.FamCurrentAlcohol = 5
    core.BoardDrinkIDs = {40, 20, 20}; core.BoardDrinkAlcohols = {9, 5, 5}
    set_hand(core, {9}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    chk("Card0009_ForcesPhase5", oUseOk.bSuccess == true and core.BattlePhase == 5, core.BattlePhase)
    local subOut = {}
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Card0009_Win_UnlocksAstarquila", core.LastRoundOutcome == 2 and core.bAstarquilaUnlocked == true and core.PlayerCurrentAlcohol == 17 and core.FamCurrentAlcohol == 19)
    local unlOut = {}
    deck:IsDrinkUnlocked(120, unlOut)
    chk("Deck_Astarquila120_Unlocked", unlOut.bUnlocked == true)
    chk("Overkill_Reward_137", core.bLastIsOverkill == true and core.LastVictoryReward == 137, core.LastVictoryReward)

    -- 7. Trick 0014 Final Verdict rollback (< Max + 10 -> Max - 6)
    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0) -- FamMax = 66
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 14; core.FamCurrentAlcohol = 65
    core.BoardDrinkIDs = {10, 20, 20}; core.BoardDrinkAlcohols = {1, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Trick0014_FinalVerdict_Rollback60", core.bFinalVerdictRollbackTriggered == true and core.FamCurrentAlcohol == 60 and core.LastRoundOutcome == 0,
        string.format("flag=%s,fam=%d,out=%d", tostring(core.bFinalVerdictRollbackTriggered), core.FamCurrentAlcohol, core.LastRoundOutcome))

    -- 8. Trick 0013 Demon's Decree & 0017 Femme's Blessing
    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 13; core.FamCurrentAlcohol = 10
    core.BoardDrinkIDs = {10, 20, 20}; core.BoardDrinkAlcohols = {1, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Trick0013_DemonDecree_Fam5", core.FamCurrentAlcohol == 5, core.FamCurrentAlcohol)

    -- Water (30, -3) sobering Femme normally (10 -> 7) and inverting to +3 under Demon's Decree 0013 (10 -> 13)
    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 0; core.FamCurrentAlcohol = 10
    core.BoardDrinkIDs = {10, 30, 30}; core.BoardDrinkAlcohols = {1, -3, -3}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("FamWater_SobersTo7", core.LastFamDelta == -3 and core.FamCurrentAlcohol == 7,
        string.format("delta=%d,fam=%d", core.LastFamDelta, core.FamCurrentAlcohol))

    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 13; core.FamCurrentAlcohol = 10
    core.BoardDrinkIDs = {10, 30, 30}; core.BoardDrinkAlcohols = {1, -3, -3}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("FamWater_DemonDecree_InvertsTo13", core.LastFamDelta == 3 and core.FamCurrentAlcohol == 13,
        string.format("delta=%d,fam=%d", core.LastFamDelta, core.FamCurrentAlcohol))

    -- 8b. Demon's Decree (0013) + Pukey Kiss (0009): InvertAlcohol applies only to Fam's own drink, KissTransfer adds after
    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 13; core.FamCurrentAlcohol = 20; core.PlayerCurrentAlcohol = 26
    set_hand(core, {9}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    core.BoardDrinkIDs = {40, 20, 20}; core.BoardDrinkAlcohols = {9, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("DemonDecree_Plus_PukeyKiss_Pos",
        oUseOk.bSuccess == true and core.LastPlayerDelta == 0 and core.LastFamDelta == 4 and core.FamCurrentAlcohol == 24,
        string.format("ok=%s,pD=%d,fD=%d,fam=%d", tostring(oUseOk.bSuccess), core.LastPlayerDelta, core.LastFamDelta, core.FamCurrentAlcohol))

    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 13; core.FamCurrentAlcohol = 10; core.PlayerCurrentAlcohol = 26
    set_hand(core, {9}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    core.BoardDrinkIDs = {20, 30, 30}; core.BoardDrinkAlcohols = {5, -3, -3}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("DemonDecree_Plus_PukeyKiss_Water",
        oUseOk.bSuccess == true and core.LastPlayerDelta == 0 and core.LastFamDelta == 8 and core.FamCurrentAlcohol == 18,
        string.format("ok=%s,pD=%d,fD=%d,fam=%d", tostring(oUseOk.bSuccess), core.LastPlayerDelta, core.LastFamDelta, core.FamCurrentAlcohol))

    core:StartBattleRound(3, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 13; core.FamCurrentAlcohol = 2; core.PlayerCurrentAlcohol = 26
    set_hand(core, {9}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    core.BoardDrinkIDs = {40, 20, 20}; core.BoardDrinkAlcohols = {9, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("DemonDecree_Plus_PukeyKiss_FloorClamp",
        oUseOk.bSuccess == true and core.LastPlayerDelta == 0 and core.LastFamDelta == 7 and core.FamCurrentAlcohol == 9,
        string.format("ok=%s,pD=%d,fD=%d,fam=%d", tostring(oUseOk.bSuccess), core.LastPlayerDelta, core.LastFamDelta, core.FamCurrentAlcohol))

    core:StartBattleRound(4, 1, false, 30, 0, 4, 200, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.ActiveFamTrickA = 17
    core.BoardDrinkIDs = {10, 20, 20}; core.BoardDrinkAlcohols = {1, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Trick0017_FemmeBlessing_Pen10", core.RoundAlcoholMaxPenalty == 10, core.RoundAlcoholMaxPenalty)

    -- 9. BustBoth (Draw) -> both 0, outcome 1, restarted phase 1
    core:StartBattleRound(1, 1, false, 15, 0, 4, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 14; core.FamCurrentAlcohol = 5
    core.BoardDrinkIDs = {20, 20, 20}; core.BoardDrinkAlcohols = {5, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("BustBoth_Draw_Reset0", core.LastRoundOutcome == 1 and core.PlayerCurrentAlcohol == 0 and core.FamCurrentAlcohol == 0 and core.BattlePhase == 1)

    -- 10. Card 0007 Doping (Demon's Liver 101), Liver XP, +20 Discard, 0006 Breakthrough, 0005 Madness Bell
    core:StartBattleRound(2, 1, false, 30, 0, 2, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 5
    set_hand(core, {7}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    chk("Card0007_Doping_Rank1", oUseOk.bSuccess == true and core.DopingRankLevel == 1)
    core.BoardDrinkIDs = {20, 10, 10}; core.BoardDrinkAlcohols = {5, 1, 1}
    core:ProceedToSelectGlass()
    local xpPre = core.PlayerTotalXP
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("LiverXP_Plus5", core.PlayerTotalXP == xpPre + 5, core.PlayerTotalXP)
    local has101 = false
    local rem101 = 0
    for i = 1, arr_len(core.HandCards) do
        if core.HandCards[i] == 101 then has101 = true; rem101 = core.HandRemainTurns[i] end
    end
    chk("Card0007_GrantedPassive101_2Turns", has101 == true and rem101 == 2, rem101)

    local oAddB, oAddC = {}, {}
    local cPreD = core.PlayerCoins
    core:AddCardToHandOrCoins(1, 0, oAddB, oAddC)
    chk("DiscardOverflow_Plus20", oAddB.bAdded == false and oAddC.CoinsAdded == 20 and core.PlayerCoins == cPreD + 20)

    -- Verify 101 survives Turn 1 (RemainTurns 2->1) and expires after Turn 2 (1->0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.BoardDrinkIDs = {10, 10, 10}; core.BoardDrinkAlcohols = {1, 1, 1}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    local remAfterT1 = -1
    for i = 1, arr_len(core.HandCards) do
        if core.HandCards[i] == 101 then remAfterT1 = core.HandRemainTurns[i] end
    end
    chk("Passive101_AfterTurn1_Remain1", remAfterT1 == 1, remAfterT1)

    core:PlayBoard(oPlayOk, oPlayBon)
    core.BoardDrinkIDs = {10, 10, 10}; core.BoardDrinkAlcohols = {1, 1, 1}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    if core.BattlePhase == 10 then
        local tmpAcc = {}
        core:AcceptSuggestedRule(tmpAcc)
    end
    local stillHas101 = false
    for i = 1, arr_len(core.HandCards) do
        if core.HandCards[i] == 101 then stillHas101 = true end
    end
    chk("Passive101_AfterTurn2_Expired", stillHas101 == false)

    core:StartBattleRound(2, 1, false, 60, 0, 4, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 40; core:SetSkillRank(6, 3)
    set_hand(core, {6}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Card0006_Breakthrough_R4_2Checks", core.LastPlayerDrinkCount == 0 and arr_len(core.HandCards) == 2 and core.HandCards[1] == 1 and core.HandCards[2] == 1)

    core:StartBattleRound(3, 1, false, 60, 0, 4, 100, 0)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 50; core:SetSkillRank(5, 3)
    set_hand(core, {5}, {false}, {0})
    core:UseTrickCard(0, 0, oUseOk, oUseF)
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("Card0005_MadnessBell_R4_Fam2", core.LastFamDrinkCount == 2, core.LastFamDrinkCount)

    -- 11. FamRuleGauge -> SuggestChangeRules(10) -> RerollSuggestedRule -> AcceptSuggestedRule
    core:StartBattleRound(2, 1, false, 40, 0, 4, 500, 0)
    core.PlayerCurrentAlcohol = 5
    core:PlayBoard(oPlayOk, oPlayBon)
    core.FamRuleGauge = 2
    core.BoardDrinkIDs = {10, 10, 10}; core.BoardDrinkAlcohols = {1, 1, 1}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut)
    chk("FamRuleGauge_Phase10", core.BattlePhase == 10 and core.SuggestedFamTrickA > 0,
        string.format("ph=%d,sugA=%d", core.BattlePhase, core.SuggestedFamTrickA))

    local sA1 = core.SuggestedFamTrickA; local sB1 = core.SuggestedFamTrickB
    local oRrOk, oRrCost = {}, {}
    core:RerollSuggestedRule(oRrOk, oRrCost)
    chk("SuggestRules_RerollChanged", oRrOk.bSuccess == true and oRrCost.CostPaid > 0 and (core.SuggestedFamTrickA ~= sA1 or core.SuggestedFamTrickB ~= sB1))

    local accR = {}
    core:AcceptSuggestedRule(accR)
    chk("SuggestRules_AcceptNextTurn", accR.bSuccess == true and core.ActiveFamTrickA > 0 and core.BattlePhase == 1)

    -- Server_HandleStopCoinFlip owner validation (reject invalid/non-owner, accept ActiveDrinkerChar->PlayerState)
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 50
    core:SetSkillRank(8, 0)
    push_hand(core, 8, 0)
    core:UseTrickCard(arr_len(core.HandCards) - 1, 2, oUseOk, oUseF)
    chk("CoinFlip_RPC_EnteredPhase4", oUseOk.bSuccess == true and core.BattlePhase == 4)
    gm:Server_HandleStopCoinFlip(CreateInvalidObject(), 3)
    chk("CoinFlip_RPC_RejectsNullRequester", core.BattlePhase == 4, core.BattlePhase)
    gm:Server_HandleStopCoinFlip(pawn.PlayerState, 3)
    chk("CoinFlip_RPC_AcceptsActiveDrinkerPS", core.BattlePhase == 3 and core.BoardDrinkIDs[3] == 30,
        string.format("ph=%d,id=%d", core.BattlePhase, core.BoardDrinkIDs[3]))

    -- DrinkDeckPatterns 45/45/5/5 distribution over 400 rolls
    local c0S, c1S, c2S, c3S = 0, 0, 0, 0
    local gId0, gId1, gId2, gA0, gA1, gA2, gSp, gBon = {}, {}, {}, {}, {}, {}, {}, {}
    for _ = 1, 400 do
        deck:GenerateBoard3Glasses(0, 0, 0, 1.0, 1.0, gId0, gId1, gId2, gA0, gA1, gA2, gSp, gBon)
        local sc = ((gA0.Alc0 >= 4) and 1 or 0) + ((gA1.Alc1 >= 4) and 1 or 0) + ((gA2.Alc2 >= 4) and 1 or 0)
        if sc == 0 then c0S = c0S + 1 elseif sc == 1 then c1S = c1S + 1 elseif sc == 2 then c2S = c2S + 1 else c3S = c3S + 1 end
    end
    chk("DrinkDeckPatterns_45_45_5_5_Stats", c3S >= 8 and c0S >= 8 and c1S >= 130 and c2S >= 130,
        string.format("0S=%d,1S=%d,2S=%d,3S=%d", c0S, c1S, c2S, c3S))

    -- ReplaceActiveCardsInHand includes unlocked special cards (4..10) and preserves passive 101
    for _, did in ipairs({50, 60, 70, 80, 90, 100, 110}) do deck:UnlockDrink(did) end
    local sawSpecialCard = false
    local keptPassive = true
    set_hand(core, {101, 1}, {false, false}, {2, 0})
    for _ = 1, 40 do
        core:ReplaceActiveCardsInHand()
        if core.HandCards[1] ~= 101 then keptPassive = false end
        if core.HandCards[2] >= 4 and core.HandCards[2] <= 10 then sawSpecialCard = true end
    end
    chk("ReplaceActiveCards_IncludesSpecialsAndKeepsPassive", keptPassive and sawSpecialCard,
        string.format("kept=%s,spec=%s", tostring(keptPassive), tostring(sawSpecialCard)))
    deck:ResetToInitialDeck()

    -- SelectDeckTemplate / InitRoundDrinkDeck 6-bottle pool used by GenerateBoard3Glasses
    chk("StartBattleRound_DeckTemplateInitialized",
        (core.RoundDeckTemplateStrong + core.RoundDeckTemplateWeak) == 6 and core.RoundDeckTemplateStrong >= 3 and
        arr_len(deck.RoundDeckStrongPool) == core.RoundDeckTemplateStrong and arr_len(deck.RoundDeckWeakPool) == core.RoundDeckTemplateWeak,
        string.format("S=%d/%d,W=%d/%d", core.RoundDeckTemplateStrong, arr_len(deck.RoundDeckStrongPool), core.RoundDeckTemplateWeak, arr_len(deck.RoundDeckWeakPool)))

    -- Verify DT_DGR_DeckTemplates weights: roll=0 -> 00 (3S+3W), roll=75 -> 01 (4S+2W), and empty WeakPool fallback -> all Strong
    local oTplS, oTplW = {}, {}
    deck:InitRoundDrinkDeck(0, oTplS, oTplW)
    local tpl00Ok = (oTplS.StrongCount == 3 and oTplW.WeakCount == 3 and arr_len(deck.RoundDeckStrongPool) == 3 and arr_len(deck.RoundDeckWeakPool) == 3)
    deck:InitRoundDrinkDeck(75, oTplS, oTplW)
    local tpl01Ok = (oTplS.StrongCount == 4 and oTplW.WeakCount == 2 and arr_len(deck.RoundDeckStrongPool) == 4 and arr_len(deck.RoundDeckWeakPool) == 2)
    deck.RoundDeckStrongPool = {20, 20, 20, 20, 20, 20}
    deck.RoundDeckWeakPool = {}
    local allStrongEmptyWeak = true
    for _ = 1, 15 do
        deck:GenerateBoard3Glasses(0, 0, 0, 1.0, 1.0, gId0, gId1, gId2, gA0, gA1, gA2, gSp, gBon)
        if gA0.Alc0 < 4 or gA1.Alc1 < 4 or gA2.Alc2 < 4 then allStrongEmptyWeak = false end
    end
    chk("RoundDeckPool_Templates00_01_AndEmptyWeakFallback", tpl00Ok and tpl01Ok and allStrongEmptyWeak)

    -- Verify GenerateBoard3Glasses draws directly from RoundDeckStrongPool / RoundDeckWeakPool
    deck.RoundDeckStrongPool = {90}
    deck.RoundDeckWeakPool = {50}
    local poolOnlyOk = true
    for _ = 1, 15 do
        deck:GenerateBoard3Glasses(0, 0, 0, 1.0, 1.0, gId0, gId1, gId2, gA0, gA1, gA2, gSp, gBon)
        for _, id in ipairs({gId0.ID0, gId1.ID1, gId2.ID2}) do
            if id ~= 90 and id ~= 50 then poolOnlyOk = false end
        end
    end
    chk("RoundDeckPool_DrawsFromRoundPool", poolOnlyOk)
    deck:InitRoundDrinkDeck(0, oTplS, oTplW)

    -- Mid-round Liver Level-up in Cheer (L1 -> L2 at XP 25+5=30): AlcoholMax 15->16 prevents false BustPlayer at 16 & HandLimit 2->3 allows 3rd card draw
    core:StartBattleRound(2, 1, false, 15, 0, 2, 100, 25) -- L1: AlcMax=15, HandLimit=2, XP=25
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 11
    set_hand(core, {1, 1}, {false, false}, {0, 0}) -- 2 cards in hand (full at L1, space for 3rd at L2)
    core.BoardDrinkIDs = {20, 10, 10}; core.BoardDrinkAlcohols = {5, 1, 1}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut) -- +5 alc -> Cur=16, XP=30 -> L2 (AlcMax=16, HandLimit=3) BEFORE BustCheck & DrawCard!
    chk("MidRoundLiverLevelUp_NoFalseBustAndHandLimit3",
        core.PlayerLiverLevel == 2 and core.PlayerAlcoholMax == 16 and core.PlayerHandLimit == 3 and
        core.LastRoundOutcome == 0 and arr_len(core.HandCards) == 3,
        string.format("lv=%d,max=%d,hlim=%d,out=%d,cards=%d",
            core.PlayerLiverLevel, core.PlayerAlcoholMax, core.PlayerHandLimit, core.LastRoundOutcome, arr_len(core.HandCards)))

    -- BattleCore Victory updates GameManager (LastWonLevel, CurrentRound/Level, EndRoundToSideA)
    -- and Server_HandleStartOrContinueRequest preserves accumulated PlayerCoins & PlayerTotalXP
    gm.CurrentLevel = 1; gm.CurrentRound = 3; gm.LastWonLevel = 0; gm.bRoundActive = true; gm.bInIntermission = false
    core:StartBattleRound(1, 3, false, 20, 0, 4, 250, 0) -- FamMax = 18
    core:PlayBoard(oPlayOk, oPlayBon)
    core.PlayerCurrentAlcohol = 5; core.FamCurrentAlcohol = 17
    core.BoardDrinkIDs = {10, 20, 20}; core.BoardDrinkAlcohols = {1, 5, 5}
    core:ProceedToSelectGlass()
    core:SubmitPlayerGlassChoice(0, -1, subOut) -- Fam 17+5=22 > 18 -> Win on L1 R3 -> GM advances to L2 R1 + EndRoundToSideA!
    chk("GM_Feedback_VictoryAdvancesL1R3ToL2R1",
        gm.LastWonLevel == 1 and gm.CurrentLevel == 2 and gm.CurrentRound == 1 and gm.bRoundActive == false and gm.bInIntermission == true,
        string.format("won=%d,lvl=%d,rnd=%d,act=%s,int=%s", gm.LastWonLevel, gm.CurrentLevel, gm.CurrentRound, tostring(gm.bRoundActive), tostring(gm.bInIntermission)))

    core.PlayerCoins = 345
    core.PlayerTotalXP = 100 -- Lv 4 => AlcoholMax=18, HandLimit=3
    gm:Server_HandleStartOrContinueRequest(pawn.PlayerState, false)
    chk("GM_StartPreservesCoinsAndXP",
        core.PlayerCoins == 345 and core.PlayerTotalXP == 100 and core.PlayerAlcoholMax == 18 and core.PlayerHandLimit == 3,
        string.format("coins=%d,xp=%d,max=%d,hlim=%d", core.PlayerCoins, core.PlayerTotalXP, core.PlayerAlcoholMax, core.PlayerHandLimit))
    gm:EndRoundToSideA()

    -- 12. Safe VFX of ALL 12 drinks (no teleport, no impulse, no crash)
    local locBefore = pawn:K2_GetActorLocation()
    local allDrinks = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120}
    local vfxOk = true
    for _, did in ipairs(allDrinks) do
        local ok = pcall(function() vfx:TriggerDrinkVFX(pawn, did) end)
        if not ok then vfxOk = false end
    end
    local locAfter = pawn:K2_GetActorLocation()
    local dx = math.abs(locAfter.X - locBefore.X)
    local dy = math.abs(locAfter.Y - locBefore.Y)
    local dz = math.abs(locAfter.Z - locBefore.Z)
    chk("SafeVFX_All12_NoTeleport", vfxOk and dx < 10.0 and dy < 10.0 and dz < 10.0,
        string.format("ok=%s,d=(%.1f,%.1f,%.1f)", tostring(vfxOk), dx, dy, dz))
    vfx:ResetMaltRockbearerScale()

    print(string.format("[DGR_S6E2E] RESULT pass=%d fail=%d details=%s\n",
        pass, #fails, (#fails == 0) and "ALL_OK" or table.concat(fails, "; ")))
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
        local ok, err = pcall(RunE2ETests)
        if not ok then
            print("[DGR_S6E2E] ERROR: " .. tostring(err) .. "\n")
            tested = true
        end
        scheduled = false
    end)
    return tested
end)
'@

    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)
    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host "=== Launching DRG (-nohmd -disablemodding) for Session 6 E2E ==="
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir `
        -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS6E2E {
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
            $content = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()
            if ($content -and $content -match '\[DGR_S6E2E\] RESULT .*') {
                $resultLine = $Matches[0]
                break
            }
            if ($content -and $content -match '\[DGR_S6E2E\] ERROR:.*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($content -match 'StartingScreen - No Invite') -and ($content -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS6E2E]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS6E2E]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
    }

    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }

    if (Test-Path $ue4ssLog) { Copy-Item $ue4ssLog $OutLogCopy -Force }

    $newCrashes = @()
    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object { $_.CreationTime -gt $StartTime }
    }
    if ($newCrashes.Count -gt 0) {
        throw "DRG crashed during Session 6 E2E test: $($newCrashes.FullName -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for [DGR_S6E2E] RESULT in $OutLogCopy"
    }
    Write-Host $resultLine
    if ($resultLine -notmatch 'fail=0') {
        throw "Session 6 E2E verification failed: $resultLine"
    }
    Write-Host 'VERIFY_SESSION6_E2E_DRG_PASS'
}
finally {
    Get-Process FSD-Win64-Shipping -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) {
        Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue
    }
    if ($HadModsPak) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) { throw "mods_P.pak SHA256 mismatch after restore!" }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (Test-Path $ModsPak) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
