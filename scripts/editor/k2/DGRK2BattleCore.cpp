#include "DGRK2BattleCore.h"
#include "DGRK2BattleCoreInternal.h"

#include "DGRBlueprintBuilder.h"
#include "DGRK2FemmeBillboard.h"
#include "infra/DGRAssetInfra.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMathLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

using namespace BattleCoreDetail;

UBlueprint* BuildBattleCoreBlueprint(UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP,
                                     UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                                     UBlueprint* GameManagerBP, FString& OutErr) {
    if (!BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP || !GameManagerBP) {
        OutErr = TEXT("Null dependency Blueprint passed to BuildBattleCoreBlueprint");
        return nullptr;
    }
    UDataTable* SkillCardsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_SkillCards.DT_DGR_SkillCards"), OutErr);
    if (!SkillCardsDT || !SkillCardsDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_SkillCards");
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BattleCore"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UClass* MathClass = BattleMathBP->GeneratedClass;
    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* VFXClass  = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass = CoinFlipBP->GeneratedClass;
    UClass* GMClass   = GameManagerBP->GeneratedClass;

    const FEdGraphPinType IntT      = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT    = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT     = FK2Emitter::PinBool();
    const FEdGraphPinType StrT      = FK2Emitter::PinString();
    const FEdGraphPinType IntArrT   = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT  = FK2Emitter::PinArray(BoolT);
    const FEdGraphPinType FloatArrT = FK2Emitter::PinArray(FloatT);

    auto AddV = [&](FName N, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, T, S, Diag);
    };

    // Subsystem references
    AddV(TEXT("OwnerGameManager"),   FK2Emitter::PinObject(GMClass));
    AddV(TEXT("DeckAndRules"),       FK2Emitter::PinObject(DeckClass));
    AddV(TEXT("DrinkVFXController"), FK2Emitter::PinObject(VFXClass), TEXT(""), true);
    AddV(TEXT("CoinFlipActor"),      FK2Emitter::PinObject(CoinClass), TEXT(""), true);
    AddV(TEXT("ActiveDrinkerChar"),  FK2Emitter::PinObject(APlayerCharacter::StaticClass()), TEXT(""), true);

    // Replicated RepNotify table state
    AddV(TEXT("BattlePhase"),             IntT,      TEXT("0"),     true, true);
    AddV(TEXT("CurrentLevel"),            IntT,      TEXT("1"),     true, true);
    AddV(TEXT("CurrentRound"),            IntT,      TEXT("1"),     true, true);
    AddV(TEXT("bHardMode"),               BoolT,     TEXT("false"), true, true);
    AddV(TEXT("FamCurrentAlcohol"),       IntT,      TEXT("0"),     true, true);
    AddV(TEXT("FamAlcoholMax"),           IntT,      TEXT("6"),     true, true);
    AddV(TEXT("FamRuleGauge"),            IntT,      TEXT("0"),     true, true);
    AddV(TEXT("FamRuleGaugeOverflow"),    IntT,      TEXT("0"),     true, true);
    AddV(TEXT("ActiveFamTrickA"),         IntT,      TEXT("0"),     true, true);
    AddV(TEXT("ActiveFamTrickB"),         IntT,      TEXT("0"),     true, true);
    AddV(TEXT("SuggestedFamTrickA"),      IntT,      TEXT("0"),     true, true);
    AddV(TEXT("SuggestedFamTrickB"),      IntT,      TEXT("0"),     true, true);
    AddV(TEXT("SuggestedBaseChangeCost"), IntT,      TEXT("0"),     true, true);
    AddV(TEXT("BoardDrinkIDs"),           IntArrT,   TEXT(""),      true, true);
    AddV(TEXT("BoardDrinkAlcohols"),      IntArrT,   TEXT(""),      true, true);
    AddV(TEXT("BoardGlassOpened"),        BoolArrT,  TEXT(""),      true, true);
    AddV(TEXT("PendingEngineerRevealGlasses"), BoolArrT, TEXT(""));
    AddV(TEXT("BoardGlassMultipliers"),   FloatArrT, TEXT(""),      true, true);
    AddV(TEXT("BoardGlassBroken"),        BoolArrT,  TEXT(""),      true, true);
    AddV(TEXT("CurrentTurnRerolls"),      IntT,      TEXT("0"),     true, true);
    AddV(TEXT("LastDeckBonus"),           IntT,      TEXT("0"),     true, true);
    AddV(TEXT("bAstarquilaUnlocked"),     BoolT,     TEXT("false"), true, true);
    AddV(TEXT("TableStateRevision"),      IntT,      TEXT("0"),     true, true);
    AddV(TEXT("ClientRepSyncCount"),      IntT,      TEXT("0"));

    // Active player battle state (SSOT lives in GM *ByKey)
    AddV(TEXT("ActivePlayerKey"),          StrT,   TEXT("DefaultPlayer"), true);
    AddV(TEXT("PlayerCurrentAlcohol"),     IntT,   TEXT("0"),     true);
    AddV(TEXT("PlayerAlcoholMax"),         IntT,   TEXT("15"),    true);
    AddV(TEXT("PlayerLiverLevel"),         IntT,   TEXT("1"),     true);
    AddV(TEXT("PlayerTrickCount"),         IntT,   TEXT("0"));
    AddV(TEXT("PlayerHandLimit"),          IntT,   TEXT("2"));
    AddV(TEXT("PlayerFreeChangeCount"),    IntT,   TEXT("0"));
    AddV(TEXT("PlayerCoinMultSoul"),       FloatT, TEXT("1.0"));
    AddV(TEXT("PlayerSoulAlcoholOffset"),  IntT,   TEXT("0"));
    AddV(TEXT("bFamRestrictionActive"),    BoolT,  TEXT("false"));

    // Per-turn & outcome state
    AddV(TEXT("AllowedTrickID"),                IntT,    TEXT("0"),     true, true);
    AddV(TEXT("bTwoHandsActive"),               BoolT,   TEXT("false"), true);
    AddV(TEXT("bTwoHandsHalfProc"),             BoolT,   TEXT("false"));
    AddV(TEXT("bMadnessBellProc"),              BoolT,   TEXT("false"), true);
    AddV(TEXT("bBreakthroughActive"),           BoolT,   TEXT("false"), true);
    AddV(TEXT("bPukeyKissActive"),              BoolT,   TEXT("false"), true);
    AddV(TEXT("PendingPukeyKissReplaceChecks"), IntT,    TEXT("-1"));
    AddV(TEXT("PendingBreakthroughChecks"),     IntT,    TEXT("0"));
    AddV(TEXT("PendingDopingCardIDs"),          IntArrT, TEXT(""));
    AddV(TEXT("PendingCoinFlipGlassIdx"),       IntT,    TEXT("-1"));
    AddV(TEXT("PlayerPickedGlass0"),            IntT,    TEXT("-1"),    true);
    AddV(TEXT("PlayerPickedGlass1"),            IntT,    TEXT("-1"),    true);
    AddV(TEXT("FamPickedGlass0"),               IntT,    TEXT("-1"),    true);
    AddV(TEXT("FamPickedGlass1"),               IntT,    TEXT("-1"),    true);
    AddV(TEXT("BartenderPlacedIdx"),            IntT,    TEXT("-1"));
    AddV(TEXT("LastPlayerDelta"),               IntT,    TEXT("0"),     true);
    AddV(TEXT("LastFamDelta"),                  IntT,    TEXT("0"),     true);
    AddV(TEXT("LastPlayerDrinkCount"),          IntT,    TEXT("0"));
    AddV(TEXT("LastFamDrinkCount"),             IntT,    TEXT("0"));
    AddV(TEXT("LastFamAlcBeforeDrink"),         IntT,    TEXT("0"),     true);
    AddV(TEXT("LastPlayerAlcBeforeDrink"),      IntT,    TEXT("0"),     true);
    AddV(TEXT("bHoldPreDrinkScreenValues"),     BoolT,   TEXT("false"), true, true);
    AddV(TEXT("LastFamDrinkID0"),               IntT,    TEXT("0"));
    AddV(TEXT("LastFamDrinkID1"),               IntT,    TEXT("0"));
    AddV(TEXT("LastPlayerDrinkID0"),            IntT,    TEXT("0"));
    AddV(TEXT("LastPlayerDrinkID1"),            IntT,    TEXT("0"));
    AddV(TEXT("bLastFamDrinkStrong"),           BoolT,   TEXT("false"));
    AddV(TEXT("LastRoundOutcome"),              IntT,    TEXT("0"),     true);
    AddV(TEXT("bLastIsOverkill"),               BoolT,   TEXT("false"), true);
    AddV(TEXT("LastVictoryReward"),             IntT,    TEXT("0"),     true);
    AddV(TEXT("LastBaseVictoryReward"),         IntT,    TEXT("0"),     true);
    AddV(TEXT("bFinalVerdictRollbackTriggered"),BoolT,   TEXT("false"));
    AddV(TEXT("CheerHoldSeconds"),              FloatT,  TEXT("4.85"));
    AddV(TEXT("LastComputedCheerHoldSec"),      FloatT,  TEXT("0.0"));

    // 0. RepNotify sync + BumpTableStateRevision + CleanupRoundVisuals + GetFullDrinkSequenceDuration
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnTableStateUpdated"), Diag);
        F.Set(TEXT("ClientRepSyncCount"), F.Var(TEXT("ClientRepSyncCount")) + 1);
        // Re-sync diegetic screens & observer card fan on remote clients whenever BattleCore arrives after GM revision
        F.If(!F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            F.TryCast(K2Ops::GetActorOfClass(F, GMClass), GMClass, [&](const FK2Val& GM) {
                F.CallOn(GM, GMClass, TEXT("OnRep_RepDiegeticScreenRevision"));
            });
        });
        F.End();
    }
    for (const TCHAR* VarNm : {
        TEXT("TableStateRevision"), TEXT("BattlePhase"), TEXT("FamCurrentAlcohol"),
        TEXT("FamAlcoholMax"), TEXT("FamRuleGauge"), TEXT("ActiveFamTrickA"),
        TEXT("ActiveFamTrickB"), TEXT("BoardDrinkIDs"), TEXT("BoardGlassOpened"),
        TEXT("BoardGlassBroken"), TEXT("BoardGlassMultipliers"),
        TEXT("AllowedTrickID"), TEXT("bHoldPreDrinkScreenValues"),
    }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, VarNm, Diag);
        R.SelfCall(TEXT("OnTableStateUpdated"));
        R.End();
    }
    if (!DGRK2::AddDrinkSequenceDuration(BP, OutErr)) return nullptr;

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("BumpTableStateRevision"), Diag);
        F.Set(TEXT("TableStateRevision"), F.Var(TEXT("TableStateRevision")) + 1);
        F.SelfCall(TEXT("OnTableStateUpdated"));
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SyncActivePlayerHUDState"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CleanupRoundVisuals"), Diag);
        F.Set(TEXT("bHoldPreDrinkScreenValues"), false);
        F.ArrClear(F.Var(TEXT("PendingEngineerRevealGlasses")));
        K2Ops::ClearSelfTimer(F, TEXT("RunPostCheerPhases"));
        K2Ops::ClearSelfTimer(F, TEXT("TriggerIntoxGainAnimation"));
        K2Ops::ClearSelfTimer(F, TEXT("TriggerDeferredPlayerDrinkVFX"));
        K2Ops::ClearSelfTimer(F, TEXT("DelayedEnterPlayDrinkToBoard"));
        K2Ops::ClearSelfTimer(F, TEXT("CompleteAcceptSuggestedRule"));
        K2Ops::ClearSelfTimer(F, TEXT("CompletePendingBustPlayer"));
        K2Ops::ClearSelfTimer(F, TEXT("RunBartenderSelectAndCheer"));
        F.If(F.Var(TEXT("DrinkVFXController")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("DrinkVFXController")), VFXClass, TEXT("ResetMaltRockbearerScale"));
            F.CallOn(F.Var(TEXT("DrinkVFXController")), VFXClass, TEXT("Multicast_ClearShotVFX"));
        });
        F.If(F.Var(TEXT("CoinFlipActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("CoinFlipActor")), CoinClass, TEXT("HideCoin"));
        });
        F.End();
    }

    // 1. HasActiveFamTrick(TrickID) -> bActive & 2. GetActiveCoinAndCostMult() -> Mult
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HasActiveFamTrick"), Diag, {
            FK2ParamSpec::In(TEXT("TrickID"), IntT),
            FK2ParamSpec::Out(TEXT("bActive"), BoolT),
        });
        FK2Val ID = F.Param(TEXT("TrickID"));
        F.Set(TEXT("bActive"), F.BoolAnd(F.BoolOr(F.Var(TEXT("ActiveFamTrickA")) == ID, F.Var(TEXT("ActiveFamTrickB")) == ID), ID > 0));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetActiveCoinAndCostMult"), Diag, {
            FK2ParamSpec::Out(TEXT("Mult"), FloatT),
        });
        F.Set(TEXT("Mult"), 1.0f);
        F.IfElse(HasTrick(F, 2), [&] {
            F.Set(TEXT("Mult"), 3.0f);
        }, [&] {
            F.If(HasTrick(F, 1), [&] { F.Set(TEXT("Mult"), 2.0f); });
        });
        F.End();
    }

    // 0b. SSOT bridge helpers (delegating to OwnerGameManager by ActivePlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_GetCoins"), Diag, { FK2ParamSpec::Out(TEXT("Coins"), IntT) });
        F.Set(TEXT("Coins"), 0);
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            FK2Val C;
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("GetPlayerCoins"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Out(C, TEXT("Coins")),
            });
            F.Set(TEXT("Coins"), C);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_SetCoins"), Diag, { FK2ParamSpec::In(TEXT("NewCoins"), IntT) });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SetPlayerCoins"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("NewCoins"),  F.Param(TEXT("NewCoins"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_GetPenalties"), Diag, {
            FK2ParamSpec::Out(TEXT("Penalty"), IntT),
            FK2ParamSpec::Out(TEXT("IcepickCount"), IntT),
            FK2ParamSpec::Out(TEXT("bIronWillBlocked"), BoolT),
        });
        F.Set(TEXT("Penalty"), 0);
        F.Set(TEXT("IcepickCount"), 0);
        F.Set(TEXT("bIronWillBlocked"), false);
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            FK2Val P, I, B;
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("GetPlayerRoundPenalties"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Out(P, TEXT("Penalty")),
                FK2Arg::Out(I, TEXT("IcepickCount")),
                FK2Arg::Out(B, TEXT("bIronWillBlocked")),
            });
            F.Set(TEXT("Penalty"), P);
            F.Set(TEXT("IcepickCount"), I);
            F.Set(TEXT("bIronWillBlocked"), B);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_SetPenalties"), Diag, {
            FK2ParamSpec::In(TEXT("Penalty"), IntT),
            FK2ParamSpec::In(TEXT("IcepickCount"), IntT),
            FK2ParamSpec::In(TEXT("bIronWillBlocked"), BoolT),
        });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SetPlayerRoundPenalties"), {
                FK2Arg::Named(TEXT("PlayerKey"),        F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("Penalty"),          F.Param(TEXT("Penalty"))),
                FK2Arg::Named(TEXT("IcepickCount"),     F.Param(TEXT("IcepickCount"))),
                FK2Arg::Named(TEXT("bIronWillBlocked"), F.Param(TEXT("bIronWillBlocked"))),
            });
        });
        F.End();
    }
    for (const auto& Pair : {
        TPair<const TCHAR*, const TCHAR*>(TEXT("SSOT_AddRunAlcPenalty"),   TEXT("AddPlayerRunAlcPenalty")),
        TPair<const TCHAR*, const TCHAR*>(TEXT("SSOT_AddRoundAlcPenalty"), TEXT("AddPlayerRoundAlcPenalty")),
    }) {
        FK2Builder F = FK2Builder::BeginFunction(BP, Pair.Key, Diag, { FK2ParamSpec::In(TEXT("Delta"), IntT) });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, Pair.Value, {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("Delta"),     F.Param(TEXT("Delta"))),
            });
        });
        F.End();
    }
    for (const auto& Pair : {
        TPair<const TCHAR*, const TCHAR*>(TEXT("SSOT_ClearRoundAlcPenalty"), TEXT("ClearPlayerRoundAlcPenalty")),
        TPair<const TCHAR*, const TCHAR*>(TEXT("SSOT_MarkParticipated"),     TEXT("MarkPlayerParticipatedInRound")),
        TPair<const TCHAR*, const TCHAR*>(TEXT("EnsureCardRanksInit"),       TEXT("EnsurePlayerProgressInitialized")),
    }) {
        FK2Builder F = FK2Builder::BeginFunction(BP, Pair.Key, Diag);
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, Pair.Value, {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_GetHand"), Diag, {
            FK2ParamSpec::Out(TEXT("Cards"),  IntArrT),
            FK2ParamSpec::Out(TEXT("Sealed"), BoolArrT),
            FK2ParamSpec::Out(TEXT("Remain"), IntArrT),
        });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            FK2Val C, S, R;
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("GetPlayerHandArrays"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Out(C, TEXT("Cards")),
                FK2Arg::Out(S, TEXT("Sealed")),
                FK2Arg::Out(R, TEXT("Remain")),
            });
            F.Set(TEXT("Cards"), C);
            F.Set(TEXT("Sealed"), S);
            F.Set(TEXT("Remain"), R);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_SetHand"), Diag, {
            FK2ParamSpec::In(TEXT("Cards"),  IntArrT),
            FK2ParamSpec::In(TEXT("Sealed"), BoolArrT),
            FK2ParamSpec::In(TEXT("Remain"), IntArrT),
        });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SetPlayerHandArrays"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("Cards"),     F.Param(TEXT("Cards"))),
                FK2Arg::Named(TEXT("Sealed"),    F.Param(TEXT("Sealed"))),
                FK2Arg::Named(TEXT("Remain"),    F.Param(TEXT("Remain"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_SyncIntox"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("AlcoholMax"),     IntT),
            FK2ParamSpec::In(TEXT("bIsBust"),        BoolT),
        });
        F.IfAnd({ [&] { return F.Var(TEXT("OwnerGameManager")).IsValidObj(); }, [&] { return F.Var(TEXT("ActiveDrinkerChar")).IsValidObj(); } }, [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SyncPlayerIntoxication"), {
                FK2Arg::Named(TEXT("TargetChar"),     F.Var(TEXT("ActiveDrinkerChar"))),
                FK2Arg::Named(TEXT("CurrentAlcohol"), F.Param(TEXT("CurrentAlcohol"))),
                FK2Arg::Named(TEXT("AlcoholMax"),     F.Param(TEXT("AlcoholMax"))),
                FK2Arg::Named(TEXT("bIsBust"),        F.Param(TEXT("bIsBust"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SSOT_BustPlayer"), Diag);
        F.IfAnd({ [&] { return F.Var(TEXT("OwnerGameManager")).IsValidObj(); }, [&] { return F.Var(TEXT("ActiveDrinkerChar")).IsValidObj(); } }, [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("BustPlayerInGame"), {
                FK2Arg::Named(TEXT("TargetChar"), F.Var(TEXT("ActiveDrinkerChar"))),
                FK2Arg::Named(TEXT("PlayerKey"),  F.Var(TEXT("ActivePlayerKey"))),
            });
        });
        F.End();
    }

    // 3. GetEffectivePlayerAlcoholMax & 4. GetSkillRank / SetSkillRank & 5. GetSkillBaseReqAlcohol / GetEffectiveCardRequirement
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetEffectivePlayerAlcoholMax"), Diag, { FK2ParamSpec::Out(TEXT("MaxAlc"), IntT) });
        FK2Val Pen;
        F.SelfCall(TEXT("SSOT_GetPenalties"), { FK2Arg::Out(Pen, TEXT("Penalty")) });
        F.Set(TEXT("MaxAlc"), K2Ops::MaxInt(F, F.Var(TEXT("PlayerAlcoholMax")) - Pen, F.Int(1)));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSkillRank"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::Out(TEXT("Rank"), IntT),
        });
        F.Set(TEXT("Rank"), 0);
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            FK2Val Rk;
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("GetPlayerSkillRank"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("SkillID"),   F.Param(TEXT("SkillID"))),
                FK2Arg::Out(Rk, TEXT("Rank")),
            });
            F.Set(TEXT("Rank"), Rk);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetSkillRank"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("Rank"), IntT),
        });
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("SetPlayerSkillRank"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("SkillID"),   F.Param(TEXT("SkillID"))),
                FK2Arg::Named(TEXT("Rank"),      F.Param(TEXT("Rank"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSkillBaseReqAlcohol"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("Rank"), IntT),
            FK2ParamSpec::Out(TEXT("BaseReq"), IntT),
            FK2ParamSpec::Out(TEXT("bOffsetFromMax"), BoolT),
        });
        F.Set(TEXT("BaseReq"), 1);
        F.Set(TEXT("bOffsetFromMax"), false);
        FK2Val ClampedRank = K2Ops::ClampInt(F, F.Param(TEXT("Rank")), F.Int(0), F.Int(3));
        F.TryRow(SkillCardsDT, K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_SkillItemV2_"), F.Param(TEXT("SkillID"))), [&](const FK2Val& Row) {
            F.Set(TEXT("BaseReq"), K2Ops::SelectInt(F, ClampedRank == 0, Row.Field(TEXT("RankReqR1")),
                K2Ops::SelectInt(F, ClampedRank == 1, Row.Field(TEXT("RankReqR2")),
                    K2Ops::SelectInt(F, ClampedRank == 2, Row.Field(TEXT("RankReqR3")), Row.Field(TEXT("RankReqR4"))))));
            F.Set(TEXT("bOffsetFromMax"), K2Ops::StringContains(F, Row.Field(TEXT("RawPropsJSON")), F.Str(TEXT("OffsetFromAlcoholMax"))));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetEffectiveCardRequirement"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("Rank"), IntT),
            FK2ParamSpec::Out(TEXT("RequiredAlcohol"), IntT),
        });
        FK2Val BaseReq, IsOff, MaxAlc;
        F.SelfCall(TEXT("GetSkillBaseReqAlcohol"), {
            FK2Arg::Named(TEXT("SkillID"), F.Param(TEXT("SkillID"))),
            FK2Arg::Named(TEXT("Rank"),    F.Param(TEXT("Rank"))),
            FK2Arg::Out(BaseReq, TEXT("BaseReq")),
            FK2Arg::Out(IsOff,   TEXT("bOffsetFromMax")),
        });
        F.SelfCall(TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(MaxAlc, TEXT("MaxAlc")) });
        F.Set(TEXT("RequiredAlcohol"), F.Call(MathClass, TEXT("CalcEffectiveRequiredAlcohol"), {
            FK2Arg::Named(TEXT("BaseReq"),               BaseReq),
            FK2Arg::Named(TEXT("Mult"),                  F.Float(1.0f)),
            FK2Arg::Named(TEXT("bOffsetFromAlcoholMax"), IsOff),
            FK2Arg::Named(TEXT("PlayerAlcoholMax"),      MaxAlc),
            FK2Arg::Named(TEXT("bBrainFogActive"),       HasTrick(F, 9)),
            FK2Arg::Named(TEXT("SoulOffset"),            F.Var(TEXT("PlayerSoulAlcoholOffset"))),
        }));
        F.End();
    }
    // ResolveUsableSkillRank(SkillID) -> (UsableRank, bHasUsableRank): matches original DGR — falls back to highest rank <= UnlockedRank that PlayerCurrentAlcohol meets
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveUsableSkillRank"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"),         IntT),
            FK2ParamSpec::Out(TEXT("UsableRank"),     IntT),
            FK2ParamSpec::Out(TEXT("bHasUsableRank"), BoolT),
        });
        F.Set(TEXT("UsableRank"),     0);
        F.Set(TEXT("bHasUsableRank"), false);
        FK2Val MaxRk;
        F.SelfCall(TEXT("GetSkillRank"), { FK2Arg::Named(TEXT("SkillID"), F.Param(TEXT("SkillID"))), FK2Arg::Out(MaxRk, TEXT("Rank")) });
        F.Local(TEXT("L_Found"), F.Bool(false));
        for (int32 r = 3; r >= 0; --r) {
            F.If(F.BoolAnd(!F.Var(TEXT("L_Found")), MaxRk >= r), [&] {
                FK2Val ReqR;
                F.SelfCall(TEXT("GetEffectiveCardRequirement"), {
                    FK2Arg::Named(TEXT("SkillID"), F.Param(TEXT("SkillID"))),
                    FK2Arg::Named(TEXT("Rank"),    F.Int(r)),
                    FK2Arg::Out(ReqR, TEXT("RequiredAlcohol")),
                });
                F.If(F.Var(TEXT("PlayerCurrentAlcohol")) >= ReqR, [&] {
                    F.Set(TEXT("UsableRank"),     r);
                    F.Set(TEXT("bHasUsableRank"), true);
                    F.Set(TEXT("L_Found"),        true);
                });
            });
        }
        F.End();
    }

    // 6. Hand manipulation: CountActiveSkillCopies, SumPassiveOffsets, AddCardToHandOrCoins, DiscardCardsFromHand, ReplaceActiveCardsInHand
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CountActiveSkillCopies"), Diag, {
            FK2ParamSpec::In(TEXT("TargetID"), IntT),
            FK2ParamSpec::Out(TEXT("Copies"), IntT),
        });
        F.Set(TEXT("Copies"), 0);
        FK2Val Cards;
        F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(Cards, TEXT("Cards")) });
        F.ForEach(Cards, [&](const FK2Val&, const FK2Val& Item) {
            F.If(Item == F.Param(TEXT("TargetID")), [&] { F.Set(TEXT("Copies"), F.Var(TEXT("Copies")) + 1); });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SumPassiveOffsets"), Diag, {
            FK2ParamSpec::Out(TEXT("DemonLiverOffset"), IntT),
            FK2ParamSpec::Out(TEXT("HeavyIntoxOffset"), IntT),
        });
        F.Set(TEXT("DemonLiverOffset"), 0);
        F.Set(TEXT("HeavyIntoxOffset"), 0);
        FK2Val Cards;
        F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(Cards, TEXT("Cards")) });
        F.ForEach(Cards, [&](const FK2Val&, const FK2Val& Elem) {
            F.IfElse(F.BoolAnd(Elem >= 101, Elem <= 104), [&] {
                F.Set(TEXT("DemonLiverOffset"), F.Var(TEXT("DemonLiverOffset")) - (Elem - 100));
            }, [&] {
                F.If(F.BoolAnd(Elem >= 201, Elem <= 204), [&] {
                    F.Set(TEXT("HeavyIntoxOffset"), F.Var(TEXT("HeavyIntoxOffset")) + (Elem - 200));
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AddCardToHandOrCoins"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("RemainTurns"), IntT),
            FK2ParamSpec::Out(TEXT("bAdded"), BoolT),
            FK2ParamSpec::Out(TEXT("CoinsAdded"), IntT),
        });
        F.Set(TEXT("bAdded"), false);
        F.Set(TEXT("CoinsAdded"), 0);
        EmitLoadHandLocals(F);
        F.If(F.ArrLen(F.Var(TEXT("Cards"))) < 10, [&] {
            F.ArrAdd(F.Var(TEXT("Cards")),  F.Param(TEXT("SkillID")));
            F.ArrAdd(F.Var(TEXT("Sealed")), F.Bool(false));
            F.ArrAdd(F.Var(TEXT("Remain")), F.Param(TEXT("RemainTurns")));
            EmitCommitHandLocals(F);
            F.Set(TEXT("bAdded"), true);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DiscardCardsFromHand"), Diag, {
            FK2ParamSpec::In(TEXT("DiscardIndices"), IntArrT),
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT),
            FK2ParamSpec::Out(TEXT("CoinsAwarded"), IntT),
        });
        F.Set(TEXT("bSuccess"), false);
        F.Set(TEXT("CoinsAwarded"), 0);
        F.If(F.Var(TEXT("BattlePhase")) == 3, [&] {
            EmitLoadHandLocals(F);
            FK2Val HandLen = F.ArrLen(F.Var(TEXT("Cards")));
            F.Local(TEXT("Ov"), HandLen - F.Var(TEXT("PlayerHandLimit")));
            FK2Val Disc = F.Param(TEXT("DiscardIndices"));
            F.IfAnd({ [&] { return F.Var(TEXT("Ov")) > 0; }, [&] { return F.ArrLen(Disc) == F.Var(TEXT("Ov")); } }, [&] {
                F.Local(TEXT("Valid"), F.Bool(true));
                F.ForRange(F.Int(0), F.ArrLen(Disc), [&](const FK2Val& I) {
                    F.If(F.Var(TEXT("Valid")), [&] {
                        FK2Val VI = F.ArrGet(Disc, I);
                        F.IfElse(F.BoolAnd(VI >= 0, VI < HandLen), [&] {
                            F.ForRange(I + 1, F.ArrLen(Disc), [&](const FK2Val& J) {
                                F.If(VI == F.ArrGet(Disc, J), [&] { F.Set(TEXT("Valid"), false); F.Break(); });
                            });
                        }, [&] { F.Set(TEXT("Valid"), false); });
                    });
                });
                F.If(F.Var(TEXT("Valid")), [&] {
                    F.DeclareLocal(TEXT("NewC"), IntArrT);
                    F.DeclareLocal(TEXT("NewS"), BoolArrT);
                    F.DeclareLocal(TEXT("NewR"), IntArrT);
                    F.ForRange(F.Int(0), HandLen, [&](const FK2Val& I) {
                        F.If(!F.ArrContains(Disc, I), [&] {
                            F.ArrAdd(F.Var(TEXT("NewC")), F.ArrGet(F.Var(TEXT("Cards")),  I));
                            F.ArrAdd(F.Var(TEXT("NewS")), F.ArrGet(F.Var(TEXT("Sealed")), I));
                            F.ArrAdd(F.Var(TEXT("NewR")), F.ArrGet(F.Var(TEXT("Remain")), I));
                        });
                    });
                    F.SelfCall(TEXT("SSOT_SetHand"), {
                        FK2Arg::Named(TEXT("Cards"),  F.Var(TEXT("NewC"))),
                        FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("NewS"))),
                        FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("NewR"))),
                    });
                    FK2Val CM = GetCoinMult(F), MaxHC;
                    F.Call(MathClass, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(MaxHC, TEXT("MaxHellCoins")) });
                    FK2Val Reward = F.Call(MathClass, TEXT("ApplyCoinGainedMultiplier"), {
                        FK2Arg::Named(TEXT("BaseCoins"), F.Var(TEXT("Ov")) * 20),
                        FK2Arg::Named(TEXT("Mult1"),     CM),
                        FK2Arg::Named(TEXT("Mult2"),     F.Var(TEXT("PlayerCoinMultSoul"))),
                    });
                    F.Set(TEXT("CoinsAwarded"), Reward);
                    FK2Val CurC;
                    F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
                    F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), K2Ops::ClampInt(F, CurC + Reward, F.Int(0), MaxHC)) });
                    F.Set(TEXT("bSuccess"), true);
                    F.SelfCall(TEXT("BumpTableStateRevision"));
                    NotifyAV(F, GMClass, TEXT("DiscardCards"), F.Var(TEXT("Ov")), F.Var(TEXT("CoinsAwarded")));
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ReplaceActiveCardsInHand"), Diag);
        F.If(F.Var(TEXT("DeckAndRules")).IsValidObj(), [&] {
            EmitLoadHandLocals(F);
            F.ForRange(F.Int(0), F.ArrLen(F.Var(TEXT("Cards"))), [&](const FK2Val& Idx) {
                FK2Val CurID = F.ArrGet(F.Var(TEXT("Cards")), Idx);
                F.If(F.BoolAnd(CurID >= 1, CurID <= 10), [&] {
                    FK2Val C1, C2, C3, Drawn;
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(1)), FK2Arg::Out(C1, TEXT("Copies")) });
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(2)), FK2Arg::Out(C2, TEXT("Copies")) });
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(3)), FK2Arg::Out(C3, TEXT("Copies")) });
                    F.CallOn(F.Var(TEXT("DeckAndRules")), DeckClass, TEXT("DrawRandomAvailableActiveCard"), {
                        FK2Arg::Named(TEXT("Copies1"), C1),
                        FK2Arg::Named(TEXT("Copies2"), C2),
                        FK2Arg::Named(TEXT("Copies3"), C3),
                        FK2Arg::Named(TEXT("Roll01"),  F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"))),
                        FK2Arg::Out(Drawn, TEXT("SkillID")),
                    });
                    F.ArrSet(F.Var(TEXT("Cards")), Idx, Drawn, true);
                    EmitCommitHandLocals(F);
                });
            });
        });
        F.End();
    }

    // Forward-declare functions called before their definition in BuildBattleCoreTricksAndBoard / BuildBattleCoreTurnsAndCheer
    FK2Builder::BeginFunction(BP, TEXT("ResolvePlayerBustOutcome"), Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("CommitPendingEngineerReveal"), Diag).End();

    FBattleCoreCtx Ctx{ BP, SkillCardsDT, MathClass, DeckClass, VFXClass, CoinClass, GMClass, &Diag };
    BuildBattleCoreTricksAndBoard(Ctx);
    BuildBattleCoreTurnsAndCheer(Ctx);

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
