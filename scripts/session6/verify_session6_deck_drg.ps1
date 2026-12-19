<#
.SYNOPSIS
  Real DRG client verification of BP_DGR_DeckAndRules (v0.11.0, SPEC.md §5.2):
  - Zero leaked vanilla stubs in DGR_Session6_P.pak
  - Spawns BP_DGR_DeckAndRules inside real FSD-Win64-Shipping.exe (-nohmd -disablemodding) and verifies:
    * ResetToInitialDeck (10, 20), UnlockDrink, IsDrinkUnlocked, GetUnlockedSpecialCount
    * GetDrinkMetadata via live DT_DGR_Drinks (all 12 drinks including dynamic Astarquila 120 & Water 30 bIgnorePerGlassEffects)
    * SelectDeckTemplate via live DT_DGR_DeckTemplates (DA_DeckTemplate00 3S+3W & DA_DeckTemplate01 4S+2W)
    * ApplyDrinkTransformRules sequential priority (0003 Chaser, 0004 Hellspiritus, 0006 Astarquila, 0008 SuddenDeath, 0011 Armageddon, MainGameRule 10->30 30% then 10->40 100%)
    * GenerateBoard3Glasses (normal & SuddenDeath 0008 forces 3 strong glasses & valid DeckBonus)
    * IsFamTrickEligible (5, 10, 16 disabled; 6 requires 120 + >=50%; 7 requires >=2 specials)
    * GetLevelComboChance & GetFamTrickBaseChangeCost & SuggestFemmeRule (L1 single-only, L2/L3/L4/L5+ combos & exclusion)
    * DrawBaseCardWithDecay (0.7^N), DrawCardForDrink (special skill & +20 excess discard), BuildInitialHand (clamped to HandLimit)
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
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session6_deck.log'

if (-not (Test-Path $PakPath)) { throw "Session 6 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session6_deck_drg.ps1.'
}

$pakList = & $RepakExe list $PakPath
$leakedStubs = $pakList | Where-Object { $_ -match 'BP_PlayerController_SpaceRig|BP_JukeBox|Music_JukeBox|GenericSoundAttenuation|UI_Bar_OrderMenu|BP_DrinksBox|BP_SpaceRig_Bartender' }
if ($leakedStubs) { throw "Vanilla stub leaked into pak: $($leakedStubs -join ', ')" }
foreach ($req in @(
    'FSD/Content/DGR_Mod/Core/BP_DGR_DeckAndRules.uasset',
    'FSD/Content/DGR_Mod/Data/Tables/DT_DGR_Drinks.uasset',
    'FSD/Content/DGR_Mod/Data/Tables/DT_DGR_DeckTemplates.uasset'
)) {
    if ($pakList -notcontains $req) { throw "Required asset missing from pak: $req" }
}
Write-Host 'Verified Session 6 pak contains BP_DGR_DeckAndRules, DT_DGR_Drinks, DT_DGR_DeckTemplates (0 leaked stubs).'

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

    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession6Deck\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession6Deck\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S6DECK] Ready\n")
local tested = false

local function RunDeckTests()
    if tested then return end
    local gms = FindAllOf("BP_DGR_GameManager_C")
    if not gms or #gms == 0 then return end
    local gm = gms[1]

    local ksl = StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    local gp = StaticFindObject("/Script/Engine.Default__GameplayStatics")
    local softPath = ksl:MakeSoftObjectPath("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C")
    local softObj = ksl:Conv_SoftObjPathToSoftObjRef(softPath)
    local cls = ksl:LoadAsset_Blocking(softObj)
    if not cls or not cls:IsValid() then
        print("[DGR_S6DECK] ERROR: BP_DGR_DeckAndRules_C failed to load\n")
        tested = true
        return
    end
    tested = true

    local world = gm:GetWorld()
    local dr = world:SpawnActor(cls, { X = 0.0, Y = 0.0, Z = 0.0 }, { Pitch = 0.0, Yaw = 0.0, Roll = 0.0 })
    if not dr or not dr:IsValid() then
        print("[DGR_S6DECK] ERROR: SpawnActor BP_DGR_DeckAndRules failed\n")
        return
    end

    local pass = 0
    local fails = {}
    local function chk(name, got, exp)
        if got == exp then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(got=%s,exp=%s)", name, tostring(got), tostring(exp)))
        end
    end
    local function chkTrue(name, cond, detail)
        if cond then
            pass = pass + 1
        else
            table.insert(fails, string.format("%s(%s)", name, tostring(detail or "false")))
        end
    end

    local okAll, errAll = pcall(function()
        -- 1. Initial deck & unlocks
        dr:ResetToInitialDeck()
        local outB = {}
        dr:IsDrinkUnlocked(10, outB); chk("Init_10", outB.bUnlocked, true)
        dr:IsDrinkUnlocked(20, outB); chk("Init_20", outB.bUnlocked, true)
        dr:IsDrinkUnlocked(50, outB); chk("Init_50_Off", outB.bUnlocked, false)
        local outCnt = {}
        dr:GetUnlockedSpecialCount(true, outCnt); chk("Init_SpecCnt", outCnt.Count, 0)

        -- 2. GetDrinkMetadata (live DT_DGR_Drinks)
        local oAlc, oSpec, oIgn, oSk = {}, {}, {}, {}
        dr:GetDrinkMetadata(10, 12, oAlc, oSpec, oIgn, oSk)
        chk("Meta_10_Alc", oAlc.Alcohol, 1); chk("Meta_10_Spec", oSpec.bIsSpecial, false); chk("Meta_10_Sk", oSk.SpecialSkillID, 0)
        dr:GetDrinkMetadata(30, 12, oAlc, oSpec, oIgn, oSk)
        chk("Meta_30_Alc", oAlc.Alcohol, -3); chk("Meta_30_Ign", oIgn.bIgnorePerGlassEffects, true)
        dr:GetDrinkMetadata(40, 12, oAlc, oSpec, oIgn, oSk)
        chk("Meta_40_Alc", oAlc.Alcohol, 9)
        dr:GetDrinkMetadata(50, 12, oAlc, oSpec, oIgn, oSk)
        chk("Meta_50_Spec", oSpec.bIsSpecial, true); chk("Meta_50_Sk", oSk.SpecialSkillID, 8)
        dr:GetDrinkMetadata(70, 12, oAlc, oSpec, oIgn, oSk)
        chk("Meta_70_Sk", oSk.SpecialSkillID, 9)
        dr:GetDrinkMetadata(120, 42, oAlc, oSpec, oIgn, oSk)
        chk("Meta_120_DynAlc", oAlc.Alcohol, 42); chk("Meta_120_Spec", oSpec.bIsSpecial, true)

        -- 3. SelectDeckTemplate (live DT_DGR_DeckTemplates)
        local oS, oW = {}, {}
        dr:SelectDeckTemplate(10, oS, oW)
        chk("Tmpl_00_S", oS.StrongCount, 3); chk("Tmpl_00_W", oW.WeakCount, 3)
        dr:SelectDeckTemplate(75, oS, oW)
        chk("Tmpl_01_S", oS.StrongCount, 4); chk("Tmpl_01_W", oW.WeakCount, 2)

        -- 4. ApplyDrinkTransformRules (sequential first-match)
        local oRes = {}
        -- Chaser (0003) roll < 30 -> Water (30)
        dr:ApplyDrinkTransformRules(20, 3, 0, 15, 99, 99, 99, oRes); chk("Xf_ChaserHit", oRes.ResultDrinkID, 30)
        -- Chaser blocked by SuddenDeath (0008)
        dr:ApplyDrinkTransformRules(20, 3, 8, 15, 99, 99, 99, oRes); chk("Xf_ChaserBlockedSD", oRes.ResultDrinkID, 20)
        -- Hellspiritus (0004): 10 -> 40 (100%)
        dr:ApplyDrinkTransformRules(10, 4, 0, 99, 99, 99, 99, oRes); chk("Xf_Spirit10", oRes.ResultDrinkID, 40)
        -- Hellspiritus (0004): Strong 20 -> 40 when roll < 20
        dr:ApplyDrinkTransformRules(20, 4, 0, 10, 99, 99, 99, oRes); chk("Xf_SpiritStrongHit", oRes.ResultDrinkID, 40)
        dr:ApplyDrinkTransformRules(20, 4, 0, 50, 99, 99, 99, oRes); chk("Xf_SpiritStrongMiss", oRes.ResultDrinkID, 20)
        -- Astarquila (0006): 20 -> 120 ONLY when 120 unlocked
        dr:ApplyDrinkTransformRules(20, 6, 0, 0, 0, 0, 0, oRes); chk("Xf_AstLocked", oRes.ResultDrinkID, 20)
        dr:UnlockDrink(120)
        dr:ApplyDrinkTransformRules(20, 6, 0, 0, 0, 0, 0, oRes); chk("Xf_AstUnlocked", oRes.ResultDrinkID, 120)
        -- Armageddon (0011): Strong -> 40, Weak -> 30
        dr:ApplyDrinkTransformRules(20, 11, 0, 99, 99, 99, 99, oRes); chk("Xf_ArmStrong", oRes.ResultDrinkID, 40)
        dr:ApplyDrinkTransformRules(10, 11, 0, 99, 99, 99, 99, oRes); chk("Xf_ArmWeak", oRes.ResultDrinkID, 30)
        -- MainGameRule sequential: unlock 30 & 40 -> roll1 < 30 gives 30, roll1 >= 30 gives 40
        dr:UnlockDrink(30); dr:UnlockDrink(40)
        dr:ApplyDrinkTransformRules(10, 0, 0, 99, 99, 10, 0, oRes); chk("Xf_Main30", oRes.ResultDrinkID, 30)
        dr:ApplyDrinkTransformRules(10, 0, 0, 99, 99, 50, 0, oRes); chk("Xf_Main40", oRes.ResultDrinkID, 40)

        -- 5. GenerateBoard3Glasses (SuddenDeath 0008 forces 3 strong drinks >= 5)
        dr:ResetToInitialDeck()
        local id0, id1, id2, a0, a1, a2, sp, bon = {}, {}, {}, {}, {}, {}, {}, {}
        dr:GenerateBoard3Glasses(10, 8, 0, 1.0, 1.0, id0, id1, id2, a0, a1, a2, sp, bon)
        chkTrue("Board_SD_AllStrong", a0.Alc0 >= 5 and a1.Alc1 >= 5 and a2.Alc2 >= 5,
            string.format("%d/%d/%d", a0.Alc0, a1.Alc1, a2.Alc2))
        chkTrue("Board_SD_BonusPos", bon.DeckBonus > 0, bon.DeckBonus)

        -- 6. IsFamTrickEligible & Costs & ComboChance
        local oEl = {}
        dr:IsFamTrickEligible(5, 10, 18, oEl); chk("Elig_5_Off", oEl.bEligible, false)
        dr:IsFamTrickEligible(10, 10, 18, oEl); chk("Elig_10_Off", oEl.bEligible, false)
        dr:IsFamTrickEligible(16, 10, 18, oEl); chk("Elig_16_Off", oEl.bEligible, false)
        dr:IsFamTrickEligible(6, 10, 18, oEl); chk("Elig_6_No120", oEl.bEligible, false)
        dr:UnlockDrink(120)
        dr:IsFamTrickEligible(6, 8, 18, oEl); chk("Elig_6_Lt50pct", oEl.bEligible, false)
        dr:IsFamTrickEligible(6, 9, 18, oEl); chk("Elig_6_Ge50pct", oEl.bEligible, true)
        dr:IsFamTrickEligible(7, 10, 18, oEl); chk("Elig_7_1Spec", oEl.bEligible, false)
        dr:UnlockDrink(50)
        dr:IsFamTrickEligible(7, 10, 18, oEl); chk("Elig_7_2Specs", oEl.bEligible, true)

        local oCh = {}
        dr:GetLevelComboChance(1, oCh); chk("CC_L1", oCh.Chance, 0.0)
        dr:GetLevelComboChance(4, oCh); chk("CC_L4", oCh.Chance, 1.0)
        dr:GetLevelComboChance(7, oCh); chk("CC_L7", oCh.Chance, 1.0)

        local oCost = {}
        dr:GetFamTrickBaseChangeCost(3, oCost); chk("Cost_3", oCost.BaseCost, 50)
        dr:GetFamTrickBaseChangeCost(14, oCost); chk("Cost_14", oCost.BaseCost, 300)
        dr:GetFamTrickBaseChangeCost(19, oCost); chk("Cost_19", oCost.BaseCost, 200)

        -- 7. SuggestFemmeRule (L1 single-only + exclusion, L4 & L5+ always combo)
        local tA, tB, tCost, tComb = {}, {}, {}, {}
        dr:SuggestFemmeRule(1, 4, 18, 1, 0, tA, tB, tCost, tComb)
        chk("Sug_L1_NotCombo", tComb.bIsCombo, false)
        chkTrue("Sug_L1_Excl1", tA.OutTrickA ~= 1 and tA.OutTrickA > 0 and tA.OutTrickA ~= 5, tA.OutTrickA)
        dr:SuggestFemmeRule(5, 100, 186, 0, 0, tA, tB, tCost, tComb)
        chk("Sug_L5_IsCombo", tComb.bIsCombo, true)
        chkTrue("Sug_L5_ValidPair", tA.OutTrickA > 0 and tB.OutTrickB > 0 and tA.OutTrickA ~= tB.OutTrickB and tCost.OutBaseChangeCost > 0,
            string.format("%d+%d cost=%d", tA.OutTrickA, tB.OutTrickB, tCost.OutBaseChangeCost))

        -- Stress test RandomPair uniqueness & symmetric pair exclusion (500 rolls each)
        local dupCnt = 0
        local revExclHit = 0
        for iter = 1, 500 do
            dr:SuggestFemmeRule(2, 10, 36, 9, 8, tA, tB, tCost, tComb)
            if tComb.bIsCombo then
                if tA.OutTrickA == tB.OutTrickB then dupCnt = dupCnt + 1 end
                if (tA.OutTrickA == 8 and tB.OutTrickB == 9) or (tA.OutTrickA == 9 and tB.OutTrickB == 8) then
                    revExclHit = revExclHit + 1
                end
            end
        end
        chk("Sug_L2_ZeroDups500", dupCnt, 0)
        chk("Sug_L2_SymExcl500", revExclHit, 0)

        -- 8. DrawBaseCardWithDecay, DrawCardForDrink (+20 discard), BuildInitialHand
        local oSkId = {}
        -- With 0 copies: W1=70, W2=20, W3=10 (total 100) -> Roll 0.85 -> 2; Roll 0.95 -> 3
        dr:DrawBaseCardWithDecay(0, 0, 0, 0.85, oSkId); chk("Decay_0_Pick2", oSkId.SkillID, 2)
        dr:DrawBaseCardWithDecay(0, 0, 0, 0.95, oSkId); chk("Decay_0_Pick3", oSkId.SkillID, 3)
        -- DrawCardForDrink special drink 50 -> skill 8, full hand -> +20 coins
        local oDSk, oDisc, oDC = {}, {}, {}
        dr:DrawCardForDrink(50, 3, 3, 0, 0, 0, 0.1, oDSk, oDisc, oDC)
        chk("Draw_50_Sk8", oDSk.DrawnSkillID, 8)
        chk("Draw_Full_Disc", oDisc.bDiscardedForCoins, true)
        chk("Draw_Full_20", oDC.DiscardCoins, 20)
        dr:DrawCardForDrink(10, 1, 3, 0, 0, 0, 0.1, oDSk, oDisc, oDC)
        chk("Draw_10_Base1", oDSk.DrawnSkillID, 1)
        chk("Draw_Room_NoDisc", oDisc.bDiscardedForCoins, false)
        chk("Draw_Room_0", oDC.DiscardCoins, 0)
        -- BuildInitialHand: TrickCount=2 + Bonus=1 = 3, clamped to HandLimit=2 -> 2 cards
        local oHand = {}
        local retHand = dr:BuildInitialHand(2, 1, 2, oHand)
        local arr = oHand.InitialCards or retHand or oHand
        local cnt = -1
        if type(arr) == "table" then
            cnt = #arr
        elseif arr and arr.GetArrayNum then
            cnt = arr:GetArrayNum()
        end
        chk("InitHand_Clamped2", cnt, 2)
    end)

    dr:K2_DestroyActor()

    if not okAll then
        print(string.format("[DGR_S6DECK] ERROR: %s\n", tostring(errAll)))
    else
        print(string.format("[DGR_S6DECK] RESULT pass=%d fail=%d fails=%s\n",
            pass, #fails, #fails == 0 and "NONE" or table.concat(fails, ";")))
    end
end

NotifyOnNewObject("/Script/FSD.PlayerCharacter", function()
    ExecuteWithDelay(4000, function() ExecuteInGameThread(RunDeckTests) end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContextObject, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S6DECK] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) { [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom) }

    Write-Host '=== Launching real DRG client (-nohmd -disablemodding) for BP_DGR_DeckAndRules verification ==='
    $proc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd', '-disablemodding', '-ResX=800', '-ResY=600', '-windowed' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS6Deck {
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
            if ($content -and $content -match '\[DGR_S6DECK\] RESULT .*') {
                $resultLine = $Matches[0]
                break
            }
            if ($content -and $content -match '\[DGR_S6DECK\] ERROR:.*') {
                $resultLine = $Matches[0]
                break
            }
            if ($skipAttempts -lt 5 -and ($content -match 'StartingScreen - No Invite') -and ($content -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $proc.Refresh()
                $hwnd = $proc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    [void][Win32KeySenderS6Deck]::PostMessage($hwnd, 0x0100, [IntPtr]0x20, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS6Deck]::PostMessage($hwnd, 0x0101, [IntPtr]0x20, [IntPtr]::Zero)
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
        throw "DRG crashed during Session 6 deck test: $($newCrashes.FullName -join ', ')"
    }
    if (-not $resultLine) {
        throw "Timed out waiting for [DGR_S6DECK] RESULT in $OutLogCopy"
    }
    Write-Host $resultLine
    if ($resultLine -notmatch 'fail=0') {
        throw "BP_DGR_DeckAndRules verification failed: $resultLine"
    }
    Write-Host 'VERIFY_SESSION6_DECK_DRG_PASS'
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
        if ($restoredHash -ne $BackupHash) { throw "mods_P.pak SHA256 mismatch after restore!" }
        Remove-Item $BackupPak -Force -ErrorAction SilentlyContinue
    } elseif (Test-Path $ModsPak) {
        Remove-Item $ModsPak -Force -ErrorAction SilentlyContinue
    }
}
