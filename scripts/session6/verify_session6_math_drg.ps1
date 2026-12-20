<#
.SYNOPSIS
  Real DRG client verification of BPFL_DGR_BattleMath (v0.10.0, SPEC.md §5):
  - Zero leaked vanilla stubs in DGR_Session6_P.pak
  - Executes all 19 functions on BPFL_DGR_BattleMath inside real FSD-Win64-Shipping.exe:
    * GetFamAlcoholMax (L1..L8 Normal & Hard Mode x1.5)
    * GetRerollCostBase & GetRerollCost (free rerolls, multipliers)
    * ApplyCoinGainedMultiplier & CalcDrinkDeckBonus (1/2/3 same, truncation toward zero, specials, multipliers)
    * CalcVictoryCoinReward (normal win, overkill excess >= 10, player bust suppresses overkill)
    * GetFamRuleChangeCost, GetRandomPairBaseChangeCost (70%), GetTrickUseCoinCost (100 * mult)
    * CalcBaseDrinkRate (cap 60 vs 0), CalcHandCountDrawWeight (0.7^N)
    * CalcEffectiveRequiredAlcohol (Absolute vs OffsetFromAlcoholMax for 0009, BrainFog +20, SoulOffset -3)
    * CalcGlassAlcoholDelta (4-stage Stage 1+2: normal vs Water bIgnorePerGlassEffects, Demon's Liver, Heavy Intoxication)
    * CalcTurnAlcoholDeltas & ApplyAlcoholDelta (Stage 3+4: Two Hands x0.5, Pukey Kiss positive & Water, Demon's Decree positive & Water)
    * AddFamRuleGauge & ConsumeFamRuleGaugeTrigger (overflow carry-over)
    * CalcLiverLevelFromXP (live DT_DGR_PlayerLevelStatus Normal & Hard, levels 1..20)
    * SelectGlassBartenderAI (unopened random, center <=1 roll/low player/near limit, bartender placed, exceed limit exclusion)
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
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session6_math.log'

if (-not (Test-Path $PakPath)) { throw "Session 6 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session6_math_drg.ps1.'
}

# 1. Static pak checks
$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }
if ($pakList -notcontains 'FSD/Content/DGR_Mod/Core/BPFL_DGR_BattleMath.uasset') {
    throw 'BPFL_DGR_BattleMath.uasset missing from pak'
}
if ($pakList -notcontains 'FSD/Content/DGR_Mod/Data/Tables/DT_DGR_PlayerLevelStatus.uasset') {
    throw 'DT_DGR_PlayerLevelStatus.uasset missing from pak'
}
Write-Host 'Verified Session 6 pak contains BPFL_DGR_BattleMath & DT_DGR_PlayerLevelStatus (0 leaked stubs).'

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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession6Math\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession6Math\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S6MATH] Ready\n")
local tested = false

local function RunMathTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    if not gms or #gms == 0 then return end

    local ksl = StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    local softPath = ksl:MakeSoftObjectPath("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.BPFL_DGR_BattleMath_C")
    local softObj = ksl:Conv_SoftObjPathToSoftObjRef(softPath)
    local cls = ksl:LoadAsset_Blocking(softObj)
    local cdo = StaticFindObject("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.Default__BPFL_DGR_BattleMath_C")
    if not cdo or not cdo:IsValid() then
        print(string.format("[DGR_S6MATH] ERROR: CDO not found (cls=%s)\n", tostring(cls and cls:IsValid())))
        tested = true
        return
    end
    tested = true

    local gm = gms[1]
    local pass = 0
    local fails = {}
    local function chk(name, got, exp)
        if got == exp then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(got=%s,exp=%s)", name, tostring(got), tostring(exp)))
        end
    end
    local function chkFloat(name, got, exp, eps)
        if math.abs((got or -9999) - exp) <= (eps or 0.001) then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(got=%.4f,exp=%.4f)", name, got or -9999, exp))
        end
    end

    -- Helper for single-output BPFL functions (BPFL adds hidden __WorldContext param; single ReturnValue is CPF_OutParm or CPF_ReturnParm)
    local function call1(fnName, ...)
        local args = { ... }
        table.insert(args, gm)
        local ok, r1 = pcall(cdo[fnName], cdo, table.unpack(args))
        if ok then return r1 end
        local outTbl = {}
        table.insert(args, outTbl)
        local ok2, r2 = pcall(cdo[fnName], cdo, table.unpack(args))
        if not ok2 then error(fnName .. ": " .. tostring(r2)) end
        if r2 ~= nil then return r2 end
        for _, v in pairs(outTbl) do return v end
        return nil
    end

    local okAll, errAll = pcall(function()
        -- 1. GetFamAlcoholMax (L1..L8 Normal & Hard)
        chk("FamMax_L1R1", call1("GetFamAlcoholMax", 1, 1, false), 6)
        chk("FamMax_L1R3", call1("GetFamAlcoholMax", 1, 3, false), 18)
        chk("FamMax_L2R2", call1("GetFamAlcoholMax", 2, 2, false), 42)
        chk("FamMax_L3R3", call1("GetFamAlcoholMax", 3, 3, false), 78)
        chk("FamMax_L4R1", call1("GetFamAlcoholMax", 4, 1, false), 108)
        chk("FamMax_L4R3", call1("GetFamAlcoholMax", 4, 3, false), 168)
        chk("FamMax_L5R1", call1("GetFamAlcoholMax", 5, 1, false), 186)
        chk("FamMax_L5R3", call1("GetFamAlcoholMax", 5, 3, false), 198)
        chk("FamMax_L6R1", call1("GetFamAlcoholMax", 6, 1, false), 216)
        chk("FamMax_L8R3", call1("GetFamAlcoholMax", 8, 3, false), 288)
        chk("FamMax_L1R1_H", call1("GetFamAlcoholMax", 1, 1, true), 9)
        chk("FamMax_L4R3_H", call1("GetFamAlcoholMax", 4, 3, true), 252)
        chk("FamMax_L5R1_H", call1("GetFamAlcoholMax", 5, 1, true), 279)

        -- 2 & 3. Reroll costs
        chk("RerollBase_L1", call1("GetRerollCostBase", 1), 10)
        chk("RerollBase_L5", call1("GetRerollCostBase", 5), 50)
        chk("RerollBase_L9", call1("GetRerollCostBase", 9), 60)
        chk("Reroll_Free", call1("GetRerollCost", 1, 1, 20, 1.0), 0)
        chk("Reroll_Paid2_Double", call1("GetRerollCost", 3, 1, 20, 2.0), 80)
        chk("Reroll_InvalidMult0", call1("GetRerollCost", 3, 1, 20, 0.0), 40)
        chk("Reroll_InvalidMultNeg", call1("GetRerollCost", 3, 1, 20, -2.0), 40)

        -- 4 & 5. Coin multipliers & CalcDrinkDeckBonus
        chk("CoinMult_Neg", call1("ApplyCoinGainedMultiplier", -5, 2.0, 2.0), 0)
        chk("CoinMult_Pos", call1("ApplyCoinGainedMultiplier", 15, 2.0, 2.0), 60)
        chk("CoinMult_ZeroNorm", call1("ApplyCoinGainedMultiplier", 15, 0.0, 2.0), 30)
        chk("CoinMult_DoubleNegNorm", call1("ApplyCoinGainedMultiplier", 15, -2.0, -2.0), 15)
        chk("DeckBonus_Distinct", call1("CalcDrinkDeckBonus", 1, 5, 9, 0, 1.0, 1.0), 15)
        chk("DeckBonus_InvalidMult", call1("CalcDrinkDeckBonus", 1, 5, 9, 0, 0.0, -3.0), 15)
        chk("DeckBonus_Pair", call1("CalcDrinkDeckBonus", 1, 1, 5, 1, 1.0, 1.0), 18)
        chk("DeckBonus_Triple", call1("CalcDrinkDeckBonus", 1, 1, 1, 0, 2.0, 2.0), 24)
        chk("DeckBonus_NegClamp", call1("CalcDrinkDeckBonus", -3, -3, -3, 0, 1.0, 1.0), 0)
        chk("DeckBonus_Trunc", call1("CalcDrinkDeckBonus", 5, 5, 1, 0, 1.0, 1.0), 16)

        -- 6. CalcVictoryCoinReward
        local outRew, outEx, outOK = {}, {}, {}
        cdo:CalcVictoryCoinReward(10, 20, 18, false, 1.0, 1.0, gm, outRew, outEx, outOK)
        chk("Win_Normal_Rew", outRew.Reward, 60)
        chk("Win_Normal_Ex", outEx.OverkillExcess, 2)
        chk("Win_Normal_OK", outOK.bIsFamOverkill, false)
        cdo:CalcVictoryCoinReward(10, 28, 18, false, 2.0, 1.0, gm, outRew, outEx, outOK)
        chk("Win_OK_Rew", outRew.Reward, 252)
        chk("Win_OK_Ex", outEx.OverkillExcess, 10)
        chk("Win_OK_Flag", outOK.bIsFamOverkill, true)
        cdo:CalcVictoryCoinReward(10, 28, 18, true, 1.0, 1.0, gm, outRew, outEx, outOK)
        chk("Win_BustNoOK_Rew", outRew.Reward, 76)
        chk("Win_BustNoOK_Flag", outOK.bIsFamOverkill, false)
        cdo:CalcVictoryCoinReward(10, 20, 18, false, -2.0, -2.0, gm, outRew, outEx, outOK)
        chk("Win_InvalidMult_Rew", outRew.Reward, 60)

        -- 7, 8, 9. Rule change & trick tax costs
        chk("RuleCost_Double", call1("GetFamRuleChangeCost", 200, 2.0), 400)
        chk("RuleCost_InvalidMult", call1("GetFamRuleChangeCost", 200, 0.0), 200)
        chk("RandPair_70pct", call1("GetRandomPairBaseChangeCost", 100, 200), 210)
        chk("TrickTax_Off", call1("GetTrickUseCoinCost", false, 2.0), 0)
        chk("TrickTax_Triple", call1("GetTrickUseCoinCost", true, 3.0), 300)
        chk("TrickTax_InvalidMult", call1("GetTrickUseCoinCost", true, -1.0), 100)

        -- 10 & 11. BaseDrinkRate & HandCountDrawWeight
        chk("BaseRate_0", call1("CalcBaseDrinkRate", 0, false), 100)
        chk("BaseRate_3", call1("CalcBaseDrinkRate", 3, false), 70)
        chk("BaseRate_6_Cap", call1("CalcBaseDrinkRate", 6, false), 60)
        chk("BaseRate_6_NoCap", call1("CalcBaseDrinkRate", 6, true), 40)
        chkFloat("Decay_0", call1("CalcHandCountDrawWeight", 20.0, 0.7, 0), 20.0)
        chkFloat("Decay_2", call1("CalcHandCountDrawWeight", 20.0, 0.7, 2), 9.8)

        -- 12. CalcEffectiveRequiredAlcohol
        chk("EffReq_Abs_Fog_Soul", call1("CalcEffectiveRequiredAlcohol", 10, 1.0, false, 15, true, -3), 27)
        chk("EffReq_Kiss_R1", call1("CalcEffectiveRequiredAlcohol", -4, 1.0, true, 15, false, 0), 11)
        chk("EffReq_Kiss_R4_Soul", call1("CalcEffectiveRequiredAlcohol", -1, 1.0, true, 15, false, -3), 11)

        -- 13. CalcGlassAlcoholDelta (Stage 1 + 2)
        chk("Glass_Norm", call1("CalcGlassAlcoholDelta", 5, 2.0, false, -4, 1), 7)
        chk("Glass_NormFloor", call1("CalcGlassAlcoholDelta", 1, 1.0, false, -4, 0), 0)
        chk("Glass_Water_DL_HI", call1("CalcGlassAlcoholDelta", -3, 1.0, true, -4, 1), -2)
        chk("Glass_Water_Double", call1("CalcGlassAlcoholDelta", -3, 2.0, true, -4, 0), -6)

        -- 14 & 15. CalcTurnAlcoholDeltas & ApplyAlcoholDelta (Stage 3 + 4)
        local outPD, outFD = {}, {}
        cdo:CalcTurnAlcoholDeltas(9, 5, 10, true, false, false, gm, outPD, outFD)
        chk("Turn_TwoHands_P", outPD.OutPlayerDelta, 4)
        chk("Turn_TwoHands_F", outFD.OutFamDelta, 5)
        cdo:CalcTurnAlcoholDeltas(9, 5, 10, false, true, false, gm, outPD, outFD)
        chk("Turn_KissPos_P", outPD.OutPlayerDelta, 0)
        chk("Turn_KissPos_F", outFD.OutFamDelta, 14)
        cdo:CalcTurnAlcoholDeltas(-3, 0, 10, false, true, false, gm, outPD, outFD)
        chk("Turn_KissWater_P", outPD.OutPlayerDelta, 0)
        chk("Turn_KissWater_F", outFD.OutFamDelta, 0)
        cdo:CalcTurnAlcoholDeltas(1, 9, 4, false, false, true, gm, outPD, outFD)
        chk("Turn_DecreePos_F", outFD.OutFamDelta, -4)
        cdo:CalcTurnAlcoholDeltas(1, -3, 4, false, false, true, gm, outPD, outFD)
        chk("Turn_DecreeWater_F", outFD.OutFamDelta, 3)
        cdo:CalcTurnAlcoholDeltas(9, 5, 20, false, true, true, gm, outPD, outFD)
        chk("Turn_DecreeAndKiss_Pos_P", outPD.OutPlayerDelta, 0)
        chk("Turn_DecreeAndKiss_Pos_F", outFD.OutFamDelta, 4)
        cdo:CalcTurnAlcoholDeltas(5, -3, 10, false, true, true, gm, outPD, outFD)
        chk("Turn_DecreeAndKiss_Water_F", outFD.OutFamDelta, 8)
        cdo:CalcTurnAlcoholDeltas(9, 5, 2, false, true, true, gm, outPD, outFD)
        chk("Turn_DecreeAndKiss_Clamp_F", outFD.OutFamDelta, 7)
        chk("ApplyAlc_Floor", call1("ApplyAlcoholDelta", 2, -5), 0)
        chk("ApplyAlc_Pos", call1("ApplyAlcoholDelta", 2, 5), 7)

        -- 16 & 17. FamRuleGauge + Overflow
        local ng, no, nt = {}, {}, {}
        cdo:AddFamRuleGauge(2, 0, 2, gm, ng, no, nt)
        chk("Gauge_Add_G", ng.NewGauge, 3)
        chk("Gauge_Add_O", no.NewOverflow, 1)
        chk("Gauge_Add_T", nt.bTriggered, true)
        local cg, co = {}, {}
        cdo:ConsumeFamRuleGaugeTrigger(no.NewOverflow, gm, cg, co)
        chk("Gauge_Carry_G", cg.NewGauge, 1)
        chk("Gauge_Carry_O", co.NewOverflow, 0)

        -- 18. CalcLiverLevelFromXP (live DT_DGR_PlayerLevelStatus)
        local lv, am, tc, hl, lp, sc, nx = {}, {}, {}, {}, {}, {}, {}
        cdo:CalcLiverLevelFromXP(0, false, gm, lv, am, tc, hl, lp, sc, nx)
        chk("XP_L1_Lvl", lv.Level, 1)
        chk("XP_L1_Alc", am.AlcoholMax, 15)
        chk("XP_L1_Hnd", hl.HandLimit, 2)
        chk("XP_L1_LP", lp.LP, 0)
        chk("XP_L1_Next", nx.XPToNextLevel, 30)
        cdo:CalcLiverLevelFromXP(63, false, gm, lv, am, tc, hl, lp, sc, nx)
        chk("XP_L3N_Lvl", lv.Level, 3)
        chk("XP_L3N_Alc", am.AlcoholMax, 17)
        chk("XP_L3N_LP", lp.LP, 1)
        chk("XP_L3N_Next", nx.XPToNextLevel, 37)
        cdo:CalcLiverLevelFromXP(63, true, gm, lv, am, tc, hl, lp, sc, nx)
        chk("XP_L2H_Lvl", lv.Level, 2)
        chk("XP_L2H_Next", nx.XPToNextLevel, 8)
        cdo:CalcLiverLevelFromXP(99999, false, gm, lv, am, tc, hl, lp, sc, nx)
        chk("XP_L20_Lvl", lv.Level, 20)
        chk("XP_L20_Alc", am.AlcoholMax, 34)
        chk("XP_L20_Trk", tc.TrickCount, 2)
        chk("XP_L20_Hnd", hl.HandLimit, 7)
        chk("XP_L20_LP", lp.LP, 3)
        chk("XP_L20_Soul", sc.SoulCapacity, 7)
        chk("XP_L20_Next", nx.XPToNextLevel, 0)

        -- 19. SelectGlassBartenderAI
        chk("AI_Unopened", call1("SelectGlassBartenderAI", 5, 1, 5, false, false, false, 0, -1, -1, 10, 0, 18, 0.9, 0.9), 2)
        chk("AI_CenterLow_R50", call1("SelectGlassBartenderAI", 5, 1, 5, false, true, false, 0, -1, -1, 10, 0, 18, 0.2, 0.9), 1)
        chk("AI_CenterLow_P3", call1("SelectGlassBartenderAI", 5, 1, 5, false, true, false, 0, -1, -1, 3, 0, 18, 0.9, 0.9), 1)
        chk("AI_CenterLow_Near", call1("SelectGlassBartenderAI", 5, 1, 5, false, true, false, 0, -1, -1, 10, 14, 18, 0.9, 0.9), 1)
        chk("AI_BartenderLess", call1("SelectGlassBartenderAI", 1, 5, 9, false, true, false, 0, -1, 2, 10, 10, 18, 0.9, 0.9), 1)
        chk("AI_ExceedExclCenter", call1("SelectGlassBartenderAI", 1, 9, 5, false, true, false, 0, -1, -1, 10, 15, 18, 0.9, 0.0), 2)
    end)

    if not okAll then
        print(string.format("[DGR_S6MATH] ERROR: %s\n", tostring(errAll)))
    else
        print(string.format("[DGR_S6MATH] RESULT pass=%d fail=%d fails=%s\n",
            pass, #fails, #fails == 0 and "NONE" or table.concat(fails, ";")))
    end
end

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(4000, function() ExecuteInGameThread(RunMathTests) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S6MATH] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) {
        [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom)
    }

    Write-Host '=== Launching real DRG client (-nohmd -disablemodding) for BPFL_DGR_BattleMath verification ==='
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS6Math {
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
            if ($content -and $content -match '\[DGR_S6MATH\] RESULT .*') {
                $resultLine = $Matches[0]
                break
            }
            if ($content -and $content -match '\[DGR_S6MATH\] ERROR:.*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($content -match 'StartingScreen - No Invite') -and ($content -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS6Math]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS6Math]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
                }
            }
        }
    }

    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }

    if (Test-Path $ue4ssLog) {
        Copy-Item $ue4ssLog $OutLogCopy -Force
    }

    $newCrashes = @()
    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object { $_.CreationTime -gt $StartTime }
    }
    if ($newCrashes.Count -gt 0) {
        throw "DRG crashed during Session 6 math test: $($newCrashes.FullName -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for [DGR_S6MATH] RESULT in $OutLogCopy"
    }
    Write-Host $resultLine
    if ($resultLine -notmatch 'fail=0') {
        throw "BPFL_DGR_BattleMath verification failed: $resultLine"
    }
    Write-Host 'VERIFY_SESSION6_MATH_DRG_PASS'
}
finally {
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) {
        Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue
    }
    if ($HadModsPak) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) {
            throw "mods_P.pak SHA256 mismatch after restore!"
        }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (Test-Path $ModsPak) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
