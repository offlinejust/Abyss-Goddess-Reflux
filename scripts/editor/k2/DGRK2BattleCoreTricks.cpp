#include "DGRK2BattleCoreInternal.h"

namespace DGRK2 {
namespace BattleCoreDetail {

void BuildBattleCoreTricksAndBoard(const FBattleCoreCtx& C) {
    UBlueprint* BP = C.BP;
    FK2Diag& Diag  = *C.Diag;
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT   = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);

    // 7. CanUseTrick(HandIndex) -> (bCanUse, FailReason) — ALL 8 checks in strict SPEC order
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CanUseTrick"), Diag, {
            FK2ParamSpec::In(TEXT("HandIndex"),   IntT),
            FK2ParamSpec::Out(TEXT("bCanUse"),    BoolT),
            FK2ParamSpec::Out(TEXT("FailReason"), IntT),
        });
        F.Set(TEXT("bCanUse"), F.Bool(false));
        F.Set(TEXT("FailReason"), F.Int(1));
        auto Fail = [&](int32 Code) { F.Set(TEXT("FailReason"), F.Int(Code)); F.Return(); };

        FK2Val Cards, Sealed;
        F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(Cards, TEXT("Cards")), FK2Arg::Out(Sealed, TEXT("Sealed")) });
        FK2Val Idx = F.Param(TEXT("HandIndex"));

        // 1. Valid HandIndex & SkillID in [1..10] or >= 101
        F.If(!BAnd(F, Idx >= F.Int(0), Idx < F.ArrLen(Cards)), [&] { Fail(1); });
        F.DeclareLocal(TEXT("SkillID"), IntT); F.Set(TEXT("SkillID"), F.ArrGet(Cards, Idx));
        FK2Val SID = F.Var(TEXT("SkillID"));
        F.If(!BAnd(F, SID >= F.Int(1), BOr(F, SID <= F.Int(10), SID >= F.Int(101))), [&] { Fail(1); });

        // 2. bCanSelect (SkillID <= 10)
        F.If(!(SID <= F.Int(10)), [&] { Fail(2); });

        // 3. !bIsSealed
        F.If(BAnd(F, Idx < F.ArrLen(Sealed), F.ArrGet(Sealed, Idx)), [&] { Fail(3); });

        // 4. bRequiresUnopenedGlass live from DT_DGR_SkillCards
        F.TryRow(C.SkillCardsDT, Make4DigitRow(F, TEXT("DA_SkillItemV2_"), SID), [&](const FK2Val& Row) {
            FK2Val Op = F.Var(TEXT("BoardGlassOpened"));
            FK2Val AllOpen = BAnd(F, BAnd(F, F.ArrGet(Op, F.Int(0)), F.ArrGet(Op, F.Int(1))), F.ArrGet(Op, F.Int(2)));
            F.If(BAnd(F, Row.Field(TEXT("bRequiresUnopenedGlass")), AllOpen), [&] { Fail(4); });
        });

        // 5. PlayerCurrentAlcohol >= GetEffectiveCardRequirement
        FK2Val Rank, ReqAlc;
        F.SelfCall(TEXT("GetSkillRank"), { FK2Arg::Named(TEXT("SkillID"), SID), FK2Arg::Out(Rank, TEXT("Rank")) });
        F.SelfCall(TEXT("GetEffectiveCardRequirement"), {
            FK2Arg::Named(TEXT("SkillID"), SID), FK2Arg::Named(TEXT("Rank"), Rank),
            FK2Arg::Out(ReqAlc, TEXT("RequiredAlcohol")),
        });
        F.If(!(F.Var(TEXT("PlayerCurrentAlcohol")) >= ReqAlc), [&] { Fail(5); });

        // 6. FamRestriction
        F.If(BAnd(F, F.Var(TEXT("bFamRestrictionActive")), F.Var(TEXT("PlayerCurrentAlcohol")) < F.Var(TEXT("FamCurrentAlcohol"))), [&] { Fail(6); });

        // 7. 0012 Limit
        F.If(BAnd(F, HasTrick(F, 12), BAnd(F, F.Var(TEXT("AllowedTrickID")) > F.Int(0), SID != F.Var(TEXT("AllowedTrickID")))), [&] { Fail(7); });

        // 8. 0019 Trick Tax
        FK2Val TaxAct = HasTrick(F, 19);
        FK2Val CM     = GetCoinMult(F);
        FK2Val TaxCost = F.Call(C.MathClass, TEXT("GetTrickUseCoinCost"), {
            FK2Arg::Named(TEXT("bTaxActive"), TaxAct), FK2Arg::Named(TEXT("CostCoinMultiplier"), CM),
        });
        FK2Val CurC; F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
        F.If(CurC < TaxCost, [&] { Fail(8); });

        F.Set(TEXT("bCanUse"), F.Bool(true));
        F.Set(TEXT("FailReason"), F.Int(0));
        F.End();
    }

    // 8. EnterPlayDrinkToBoard()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("EnterPlayDrinkToBoard"), Diag);
        F.Set(TEXT("CurrentTurnRerolls"),            F.Int(0));
        F.Set(TEXT("AllowedTrickID"),                F.Int(0));
        F.Set(TEXT("bTwoHandsActive"),               F.Bool(false));
        F.Set(TEXT("bTwoHandsHalfProc"),             F.Bool(false));
        F.Set(TEXT("bMadnessBellProc"),              F.Bool(false));
        F.Set(TEXT("bBreakthroughActive"),           F.Bool(false));
        F.Set(TEXT("bPukeyKissActive"),              F.Bool(false));
        F.Set(TEXT("PendingPukeyKissReplaceChecks"), F.Int(-1));
        F.Set(TEXT("PendingBreakthroughChecks"),     F.Int(0));
        F.ArrClear(F.Var(TEXT("PendingDopingCardIDs")));
        F.Set(TEXT("PendingCoinFlipGlassIdx"),       F.Int(-1));
        F.Set(TEXT("PlayerPickedGlass0"),            F.Int(-1));
        F.Set(TEXT("PlayerPickedGlass1"),            F.Int(-1));
        F.Set(TEXT("FamPickedGlass0"),               F.Int(-1));
        F.Set(TEXT("FamPickedGlass1"),               F.Int(-1));
        F.Set(TEXT("BartenderPlacedIdx"),            RandI(F, F.Int(0), F.Int(2)));

        FK2Val CM = GetCoinMult(F);
        F.If(F.Var(TEXT("DeckAndRules")).IsValidObj(), [&] {
            FK2Val ID0, ID1, ID2, A0, A1, A2, Bonus;
            F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("GenerateBoard3Glasses"), {
                FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("ActiveTrickA"),      F.Var(TEXT("ActiveFamTrickA"))),
                FK2Arg::Named(TEXT("ActiveTrickB"),      F.Var(TEXT("ActiveFamTrickB"))),
                FK2Arg::Named(TEXT("CoinMult1"),         CM),
                FK2Arg::Named(TEXT("CoinMult2"),         F.Var(TEXT("PlayerCoinMultSoul"))),
                FK2Arg::Out(ID0, TEXT("ID0")), FK2Arg::Out(ID1, TEXT("ID1")), FK2Arg::Out(ID2, TEXT("ID2")),
                FK2Arg::Out(A0,  TEXT("Alc0")), FK2Arg::Out(A1, TEXT("Alc1")), FK2Arg::Out(A2, TEXT("Alc2")),
                FK2Arg::Out(Bonus, TEXT("DeckBonus")),
            });
            F.ArrClear(F.Var(TEXT("BoardDrinkIDs")));
            F.ArrAdd(F.Var(TEXT("BoardDrinkIDs")), ID0); F.ArrAdd(F.Var(TEXT("BoardDrinkIDs")), ID1); F.ArrAdd(F.Var(TEXT("BoardDrinkIDs")), ID2);
            F.ArrClear(F.Var(TEXT("BoardDrinkAlcohols")));
            F.ArrAdd(F.Var(TEXT("BoardDrinkAlcohols")), A0); F.ArrAdd(F.Var(TEXT("BoardDrinkAlcohols")), A1); F.ArrAdd(F.Var(TEXT("BoardDrinkAlcohols")), A2);
            F.ArrClear(F.Var(TEXT("BoardGlassOpened")));
            F.ArrClear(F.Var(TEXT("BoardGlassMultipliers")));
            F.ArrClear(F.Var(TEXT("BoardGlassBroken")));
            for (int32 i = 0; i < 3; ++i) {
                F.ArrAdd(F.Var(TEXT("BoardGlassOpened")),      F.Bool(false));
                F.ArrAdd(F.Var(TEXT("BoardGlassMultipliers")), F.Float(1.0f));
                F.ArrAdd(F.Var(TEXT("BoardGlassBroken")),      F.Bool(false));
            }
            F.Set(TEXT("LastDeckBonus"), Bonus);
        });
        F.Set(TEXT("BattlePhase"), F.Int(1));
        F.SelfCall(TEXT("BumpTableStateRevision"));
        NotifyAV(F, C.GMClass, TEXT("PlayDrinkToBoard"), F.Int(0), F.Int(0));
        F.End();
    }

    // 9. StartBattleRound(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartBattleRound"), Diag, {
            FK2ParamSpec::In(TEXT("Level"),              IntT),
            FK2ParamSpec::In(TEXT("Round"),              IntT),
            FK2ParamSpec::In(TEXT("bInHardMode"),        BoolT),
            FK2ParamSpec::In(TEXT("InPlayerAlcMax"),     IntT),
            FK2ParamSpec::In(TEXT("InPlayerTrickCount"), IntT),
            FK2ParamSpec::In(TEXT("InPlayerHandLimit"),  IntT),
            FK2ParamSpec::In(TEXT("InPlayerCoins"),      IntT),
            FK2ParamSpec::In(TEXT("InPlayerTotalXP"),    IntT),
        });
        NotifyCounterAction(F, C.GMClass);
        ClearSelfTimer(F, TEXT("RunPostCheerPhases"));
        ClearSelfTimer(F, TEXT("DelayedEnterPlayDrinkToBoard"));
        ClearSelfTimer(F, TEXT("CompleteAcceptSuggestedRule"));
        F.SelfCall(TEXT("EnsureCardRanksInit"));

        F.Set(TEXT("CurrentLevel"), F.Param(TEXT("Level")));
        F.Set(TEXT("CurrentRound"), F.Param(TEXT("Round")));
        F.Set(TEXT("bHardMode"),    F.Param(TEXT("bInHardMode")));
        F.Set(TEXT("FamAlcoholMax"), F.Call(C.MathClass, TEXT("GetFamAlcoholMax"), {
            FK2Arg::Named(TEXT("Level"), F.Param(TEXT("Level"))),
            FK2Arg::Named(TEXT("Round"), F.Param(TEXT("Round"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bInHardMode"))),
        }));
        F.Set(TEXT("FamCurrentAlcohol"),       F.Int(0));
        F.Set(TEXT("FamRuleGauge"),            F.Int(0));
        F.Set(TEXT("FamRuleGaugeOverflow"),    F.Int(0));
        F.Set(TEXT("ActiveFamTrickA"),         F.Int(0));
        F.Set(TEXT("ActiveFamTrickB"),         F.Int(0));
        F.Set(TEXT("SuggestedFamTrickA"),      F.Int(0));
        F.Set(TEXT("SuggestedFamTrickB"),      F.Int(0));
        F.SelfCall(TEXT("SSOT_ClearRoundAlcPenalty"));
        F.SelfCall(TEXT("SSOT_SetPenalties"), {
            FK2Arg::Named(TEXT("Penalty"), F.Int(0)),
            FK2Arg::Named(TEXT("IcepickCount"), F.Int(0)),
            FK2Arg::Named(TEXT("bIronWillBlocked"), F.Bool(false)),
        });
        F.Set(TEXT("LastRoundOutcome"),               F.Int(0));
        F.Set(TEXT("bLastIsOverkill"),                F.Bool(false));
        F.Set(TEXT("LastVictoryReward"),              F.Int(0));
        F.Set(TEXT("LastBaseVictoryReward"),          F.Int(0));
        F.Set(TEXT("bFinalVerdictRollbackTriggered"), F.Bool(false));
        F.Set(TEXT("PlayerAlcoholMax"), MaxI(F, F.Param(TEXT("InPlayerAlcMax")), F.Int(1)));
        F.Set(TEXT("PlayerTrickCount"), F.Param(TEXT("InPlayerTrickCount")));
        F.Set(TEXT("PlayerHandLimit"),  MaxI(F, F.Param(TEXT("InPlayerHandLimit")), F.Int(1)));

        FK2Val MaxHC;
        F.Call(C.MathClass, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(MaxHC, TEXT("MaxHellCoins")) });
        F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("InPlayerCoins")), F.Int(0), MaxHC })) });

        FK2Val Lv;
        F.Call(C.MathClass, TEXT("CalcLiverLevelFromXP"), {
            FK2Arg::Named(TEXT("TotalXP"), MaxI(F, F.Param(TEXT("InPlayerTotalXP")), F.Int(0))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bInHardMode"))),
            FK2Arg::Out(Lv, TEXT("Level")),
        });
        F.Set(TEXT("PlayerLiverLevel"), Lv);

        F.IfElse(F.Var(TEXT("DeckAndRules")).IsValidObj(), [&] {
            FK2Val InitC;
            F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("BuildInitialHand"), {
                FK2Arg::Named(TEXT("TrickCount"),      F.Param(TEXT("InPlayerTrickCount"))),
                FK2Arg::Named(TEXT("TrickCountBonus"), F.Int(0)),
                FK2Arg::Named(TEXT("HandLimit"),       F.Var(TEXT("PlayerHandLimit"))),
                FK2Arg::Out(InitC, TEXT("InitialCards")),
            });
            F.DeclareLocal(TEXT("InitS"), BoolArrT);
            F.DeclareLocal(TEXT("InitR"), IntArrT);
            F.ForRange(F.Int(0), F.ArrLen(InitC), [&](const FK2Val&) {
                F.ArrAdd(F.Var(TEXT("InitS")), F.Bool(false));
                F.ArrAdd(F.Var(TEXT("InitR")), F.Int(0));
            });
            F.SelfCall(TEXT("SSOT_SetHand"), {
                FK2Arg::Named(TEXT("Cards"), InitC),
                FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("InitS"))),
                FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("InitR"))),
            });
        }, [&] {
            F.Print(F.Str(TEXT("[DGR ERROR] StartBattleRound: DeckAndRules is invalid, skipping hand init")), false);
        });
        F.SelfCall(TEXT("EnterPlayDrinkToBoard"));
        F.End();
    }

    // 10. RerollBoard() -> (bSuccess, CostPaid)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RerollBoard"), Diag, {
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT), FK2ParamSpec::Out(TEXT("CostPaid"), IntT),
        });
        F.Set(TEXT("bSuccess"), F.Bool(false)); F.Set(TEXT("CostPaid"), F.Int(0));
        F.If(F.Var(TEXT("BattlePhase")) == F.Int(1), [&] {
            FK2Val Base = F.Call(C.MathClass, TEXT("GetRerollCostBase"), {
                FK2Arg::Named(TEXT("Level"), F.Var(TEXT("CurrentLevel"))),
                FK2Arg::Named(TEXT("Round"), F.Var(TEXT("CurrentRound"))),
            });
            FK2Val CM = GetCoinMult(F);
            FK2Val NextR = F.Var(TEXT("CurrentTurnRerolls")) + F.Int(1);
            FK2Val Cost = F.Call(C.MathClass, TEXT("GetRerollCost"), {
                FK2Arg::Named(TEXT("TurnRerolls"),            NextR),
                FK2Arg::Named(TEXT("FreeChangeCountPerTurn"), F.Var(TEXT("PlayerFreeChangeCount"))),
                FK2Arg::Named(TEXT("RerollCostBase"),         Base),
                FK2Arg::Named(TEXT("CostCoinMultiplier"),     CM),
            });
            F.Set(TEXT("CostPaid"), Cost);
            FK2Val CurC; F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
            F.If(CurC >= Cost, [&] {
                F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), CurC - Cost) });
                F.Set(TEXT("CurrentTurnRerolls"), NextR);
                FK2Val ID0, ID1, ID2, A0, A1, A2, Bonus;
                F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("GenerateBoard3Glasses"), {
                    FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Named(TEXT("ActiveTrickA"),      F.Var(TEXT("ActiveFamTrickA"))),
                    FK2Arg::Named(TEXT("ActiveTrickB"),      F.Var(TEXT("ActiveFamTrickB"))),
                    FK2Arg::Named(TEXT("CoinMult1"),         CM),
                    FK2Arg::Named(TEXT("CoinMult2"),         F.Var(TEXT("PlayerCoinMultSoul"))),
                    FK2Arg::Out(ID0, TEXT("ID0")), FK2Arg::Out(ID1, TEXT("ID1")), FK2Arg::Out(ID2, TEXT("ID2")),
                    FK2Arg::Out(A0, TEXT("Alc0")), FK2Arg::Out(A1, TEXT("Alc1")), FK2Arg::Out(A2, TEXT("Alc2")),
                    FK2Arg::Out(Bonus, TEXT("DeckBonus")),
                });
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")), F.Int(0), ID0, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")), F.Int(1), ID1, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")), F.Int(2), ID2, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Int(0), A0, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Int(1), A1, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Int(2), A2, true);
                F.Set(TEXT("LastDeckBonus"), Bonus);
                F.Set(TEXT("BartenderPlacedIdx"), RandI(F, F.Int(0), F.Int(2)));
                F.Set(TEXT("bSuccess"), F.Bool(true));
                NotifyCounterAction(F, C.GMClass);
                F.SelfCall(TEXT("BumpTableStateRevision"));
                NotifyAV(F, C.GMClass, TEXT("PlayDrinkToBoard"), F.Int(1), F.Int(0));
            });
        });
        F.End();
    }

    // 11. PlayBoard() -> (bSuccess, BonusAwarded) — Shuffle + 0018 Prohibition + 0012 Limit
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayBoard"), Diag, {
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT), FK2ParamSpec::Out(TEXT("BonusAwarded"), IntT),
        });
        F.Set(TEXT("bSuccess"), F.Bool(false)); F.Set(TEXT("BonusAwarded"), F.Int(0));
        F.If(F.Var(TEXT("BattlePhase")) == F.Int(1), [&] {
            NotifyCounterAction(F, C.GMClass);
            FK2Val MaxHC, CurC;
            F.Call(C.MathClass, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(MaxHC, TEXT("MaxHellCoins")) });
            F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
            F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { CurC + F.Var(TEXT("LastDeckBonus")), F.Int(0), MaxHC })) });
            F.Set(TEXT("BonusAwarded"), F.Var(TEXT("LastDeckBonus")));
            F.Set(TEXT("BattlePhase"), F.Int(2));

            // Fisher-Yates shuffle on 3 glasses (IDs, Alcohols & BartenderPlacedIdx in sync)
            F.DeclareLocal(TEXT("SwapJ"), IntT); F.DeclareLocal(TEXT("TmpID"), IntT); F.DeclareLocal(TEXT("TmpAlc"), IntT);
            for (int32 SwapI : { 2, 1 }) {
                F.Set(TEXT("SwapJ"),  RandI(F, F.Int(0), F.Int(SwapI)));
                F.Set(TEXT("TmpID"),  F.ArrGet(F.Var(TEXT("BoardDrinkIDs")), F.Int(SwapI)));
                F.Set(TEXT("TmpAlc"), F.ArrGet(F.Var(TEXT("BoardDrinkAlcohols")), F.Int(SwapI)));
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")),      F.Int(SwapI), F.ArrGet(F.Var(TEXT("BoardDrinkIDs")), F.Var(TEXT("SwapJ"))), true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Int(SwapI), F.ArrGet(F.Var(TEXT("BoardDrinkAlcohols")), F.Var(TEXT("SwapJ"))), true);
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")),      F.Var(TEXT("SwapJ")), F.Var(TEXT("TmpID")), true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Var(TEXT("SwapJ")), F.Var(TEXT("TmpAlc")), true);
                FK2Val CurBP = F.Var(TEXT("BartenderPlacedIdx"));
                FK2Val IfJ   = SelI(F, CurBP == F.Var(TEXT("SwapJ")), F.Int(SwapI), CurBP);
                F.Set(TEXT("BartenderPlacedIdx"), SelI(F, CurBP == F.Int(SwapI), F.Var(TEXT("SwapJ")), IfJ));
            }

            F.Set(TEXT("BattlePhase"), F.Int(3));
            F.Set(TEXT("AllowedTrickID"), F.Int(0));

            FK2Val Proh = HasTrick(F, 18);
            F.DeclareLocal(TEXT("Cards"), IntArrT); F.DeclareLocal(TEXT("Sealed"), BoolArrT); F.DeclareLocal(TEXT("Remain"), IntArrT);
            F.DeclareLocal(TEXT("ActIds"), IntArrT);
            FK2Val C0, S0, R0;
            F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(C0, TEXT("Cards")), FK2Arg::Out(S0, TEXT("Sealed")), FK2Arg::Out(R0, TEXT("Remain")) });
            F.Set(TEXT("Cards"), C0); F.Set(TEXT("Sealed"), S0); F.Set(TEXT("Remain"), R0);
            F.ForEach(F.Var(TEXT("Cards")), [&](const FK2Val& Idx, const FK2Val& CurID) {
                FK2Val IsAct = BAnd(F, CurID >= F.Int(1), CurID <= F.Int(10));
                FK2Val Thr   = SelF(F, CurID == F.Int(1), F.Float(0.25f), F.Float(0.33333334f));
                FK2Val Roll  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"));
                FK2Val DoS   = BAnd(F, Proh, BAnd(F, IsAct, Roll < Thr));
                F.ArrSet(F.Var(TEXT("Sealed")), Idx, DoS, true);
                F.If(IsAct, [&] { F.ArrAdd(F.Var(TEXT("ActIds")), CurID); });
            });
            F.SelfCall(TEXT("SSOT_SetHand"), {
                FK2Arg::Named(TEXT("Cards"), F.Var(TEXT("Cards"))),
                FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("Sealed"))),
                FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("Remain"))),
            });

            // 0012 Limit
            FK2Val Lim = HasTrick(F, 12);
            F.If(BAnd(F, Lim, F.ArrLen(F.Var(TEXT("ActIds"))) > F.Int(0)), [&] {
                FK2Val LastI = F.ArrLen(F.Var(TEXT("ActIds"))) - F.Int(1);
                F.Set(TEXT("AllowedTrickID"), F.ArrGet(F.Var(TEXT("ActIds")), RandI(F, F.Int(0), LastI)));
                FK2Val ReRoll = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"));
                F.If(BAnd(F, F.Var(TEXT("AllowedTrickID")) == F.Int(1), ReRoll < F.Float(0.33333334f)), [&] {
                    F.Set(TEXT("AllowedTrickID"), F.ArrGet(F.Var(TEXT("ActIds")), RandI(F, F.Int(0), LastI)));
                });
            });
            F.Set(TEXT("bSuccess"), F.Bool(true));
            F.SelfCall(TEXT("BumpTableStateRevision"));
            NotifyAV(F, C.GMClass, TEXT("Shuffle"), F.Int(0), F.Int(0));
        });
        F.End();
    }

    // 12. UseTrickCard(HandIndex, TargetGlassIdx) -> (bSuccess, FailReason) — ALL 10 active cards (0001..0010)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UseTrickCard"), Diag, {
            FK2ParamSpec::In(TEXT("HandIndex"),      IntT),
            FK2ParamSpec::In(TEXT("TargetGlassIdx"), IntT),
            FK2ParamSpec::Out(TEXT("bSuccess"),      BoolT),
            FK2ParamSpec::Out(TEXT("FailReason"),    IntT),
        });
        F.Set(TEXT("bSuccess"), F.Bool(false)); F.Set(TEXT("FailReason"), F.Int(1));

        F.If(F.Var(TEXT("BattlePhase")) != F.Int(3), [&] { F.Return(); });
        FK2Val PreC; F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(PreC, TEXT("Cards")) });
        F.If(F.ArrLen(PreC) > F.Var(TEXT("PlayerHandLimit")), [&] { F.Return(); });

        FK2Val CanUse, FailR;
        F.SelfCall(TEXT("CanUseTrick"), {
            FK2Arg::Named(TEXT("HandIndex"), F.Param(TEXT("HandIndex"))),
            FK2Arg::Out(CanUse, TEXT("bCanUse")), FK2Arg::Out(FailR, TEXT("FailReason")),
        });
        F.Set(TEXT("FailReason"), FailR);
        F.If(!CanUse, [&] { F.Return(); });

        F.DeclareLocal(TEXT("Cards"), IntArrT); F.DeclareLocal(TEXT("Sealed"), BoolArrT); F.DeclareLocal(TEXT("Remain"), IntArrT);
        FK2Val C0, S0, R0;
        F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(C0, TEXT("Cards")), FK2Arg::Out(S0, TEXT("Sealed")), FK2Arg::Out(R0, TEXT("Remain")) });
        F.Set(TEXT("Cards"), C0); F.Set(TEXT("Sealed"), S0); F.Set(TEXT("Remain"), R0);
        F.DeclareLocal(TEXT("SkillID"), IntT); F.Set(TEXT("SkillID"), F.ArrGet(F.Var(TEXT("Cards")), F.Param(TEXT("HandIndex"))));
        F.DeclareLocal(TEXT("GIdx"),    IntT); F.Set(TEXT("GIdx"),    ClampI(F, F.Param(TEXT("TargetGlassIdx")), 0, 2));

        // Check(0001) must target an unopened glass
        F.If(BAnd(F, F.Var(TEXT("SkillID")) == F.Int(1), F.ArrGet(F.Var(TEXT("BoardGlassOpened")), F.Var(TEXT("GIdx")))), [&] {
            F.Set(TEXT("FailReason"), F.Int(4));
            F.Return();
        });

        NotifyCounterAction(F, C.GMClass);
        FK2Val TaxAct = HasTrick(F, 19);
        FK2Val CM     = GetCoinMult(F);
        FK2Val TaxC   = F.Call(C.MathClass, TEXT("GetTrickUseCoinCost"), {
            FK2Arg::Named(TEXT("bTaxActive"), TaxAct), FK2Arg::Named(TEXT("CostCoinMultiplier"), CM),
        });
        FK2Val CurC; F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
        F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), MaxI(F, CurC - TaxC, F.Int(0))) });

        F.DeclareLocal(TEXT("Rank"), IntT);
        FK2Val GotRk; F.SelfCall(TEXT("GetSkillRank"), { FK2Arg::Named(TEXT("SkillID"), F.Var(TEXT("SkillID"))), FK2Arg::Out(GotRk, TEXT("Rank")) });
        F.Set(TEXT("Rank"), GotRk);

        F.ArrRemoveAt(F.Var(TEXT("Cards")),  F.Param(TEXT("HandIndex")));
        F.ArrRemoveAt(F.Var(TEXT("Sealed")), F.Param(TEXT("HandIndex")));
        F.ArrRemoveAt(F.Var(TEXT("Remain")), F.Param(TEXT("HandIndex")));
        F.SelfCall(TEXT("SSOT_SetHand"), {
            FK2Arg::Named(TEXT("Cards"), F.Var(TEXT("Cards"))),
            FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("Sealed"))),
            FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("Remain"))),
        });
        F.Set(TEXT("bSuccess"), F.Bool(true)); F.Set(TEXT("FailReason"), F.Int(0));

        FK2Val SID = F.Var(TEXT("SkillID")), Rk = F.Var(TEXT("Rank"));
        // Card 0001: Check
        F.If(SID == F.Int(1), [&] {
            F.ArrSet(F.Var(TEXT("BoardGlassOpened")), F.Var(TEXT("GIdx")), F.Bool(true), true);
            F.If(RandI(F, F.Int(0), F.Int(99)) < (Rk * F.Int(30)), [&] {
                F.DeclareLocal(TEXT("Unopen"), IntArrT);
                for (int32 gi = 0; gi < 3; ++gi) {
                    F.If(!F.ArrGet(F.Var(TEXT("BoardGlassOpened")), F.Int(gi)), [&] { F.ArrAdd(F.Var(TEXT("Unopen")), F.Int(gi)); });
                }
                F.If(F.ArrLen(F.Var(TEXT("Unopen"))) > F.Int(0), [&] {
                    FK2Val G2 = F.ArrGet(F.Var(TEXT("Unopen")), RandI(F, F.Int(0), F.ArrLen(F.Var(TEXT("Unopen"))) - F.Int(1)));
                    F.ArrSet(F.Var(TEXT("BoardGlassOpened")), G2, F.Bool(true), true);
                });
            });
        });
        // Card 0002: Two Hands
        F.If(SID == F.Int(2), [&] {
            F.Set(TEXT("bTwoHandsActive"), F.Bool(true));
            FK2Val Ch = SelI(F, Rk >= F.Int(3), F.Int(50), SelI(F, Rk == F.Int(2), F.Int(25), SelI(F, Rk == F.Int(1), F.Int(10), F.Int(0))));
            F.Set(TEXT("bTwoHandsHalfProc"), RandI(F, F.Int(0), F.Int(99)) < Ch);
            F.Set(TEXT("BattlePhase"), F.Int(5));
        });
        // Card 0003: Cool Off
        F.If(SID == F.Int(3), [&] {
            FK2Val Pen, Ice, Blk;
            F.SelfCall(TEXT("SSOT_GetPenalties"), { FK2Arg::Out(Pen, TEXT("Penalty")), FK2Arg::Out(Ice, TEXT("IcepickCount")), FK2Arg::Out(Blk, TEXT("bIronWillBlocked")) });
            F.DeclareLocal(TEXT("NewIce"), IntT); F.Set(TEXT("NewIce"), Ice + F.Int(1));
            F.IfElse(F.Var(TEXT("NewIce")) >= F.Int(3), [&] {
                F.SelfCall(TEXT("SSOT_SetPenalties"), {
                    FK2Arg::Named(TEXT("Penalty"), Pen), FK2Arg::Named(TEXT("IcepickCount"), F.Var(TEXT("NewIce"))),
                    FK2Arg::Named(TEXT("bIronWillBlocked"), F.Bool(true)),
                });
                F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("HandleThirdCoolOffSelfDestruct"), {
                        FK2Arg::Named(TEXT("TargetChar"), F.Var(TEXT("ActiveDrinkerChar"))),
                    });
                });
                FK2Val EM; F.SelfCall(TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EM, TEXT("MaxAlc")) });
                F.Set(TEXT("PlayerCurrentAlcohol"), EM + F.Int(1));
                F.Set(TEXT("LastRoundOutcome"), F.Int(3));
                F.Set(TEXT("BattlePhase"), F.Int(12));
                F.SelfCall(TEXT("CleanupRoundVisuals"));
                F.SelfCall(TEXT("BumpTableStateRevision"));
                NotifyAV(F, C.GMClass, TEXT("RoundBustPlayer"), F.Int(0), F.Int(0));
                F.Return();
            }, [&] {
                FK2Val Red = SelI(F, Rk >= F.Int(3), F.Int(10), F.Int(8));
                FK2Val PA  = SelI(F, Rk == F.Int(0), F.Int(3), SelI(F, Rk == F.Int(1), F.Int(2), F.Int(1)));
                F.Set(TEXT("PlayerCurrentAlcohol"), MaxI(F, F.Var(TEXT("PlayerCurrentAlcohol")) - Red, F.Int(0)));
                F.SelfCall(TEXT("SSOT_SetPenalties"), {
                    FK2Arg::Named(TEXT("Penalty"), Pen), FK2Arg::Named(TEXT("IcepickCount"), F.Var(TEXT("NewIce"))),
                    FK2Arg::Named(TEXT("bIronWillBlocked"), Blk),
                });
                F.SelfCall(TEXT("SSOT_AddRunAlcPenalty"), { FK2Arg::Named(TEXT("Delta"), PA) });
                FK2Val EM; F.SelfCall(TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EM, TEXT("MaxAlc")) });
                F.IfElse(F.Var(TEXT("PlayerCurrentAlcohol")) >= EM, [&] {
                    F.Set(TEXT("LastRoundOutcome"), F.Int(3));
                    F.SelfCall(TEXT("SSOT_BustPlayer"));
                    F.Set(TEXT("BattlePhase"), F.Int(12));
                    F.SelfCall(TEXT("CleanupRoundVisuals"));
                    F.SelfCall(TEXT("BumpTableStateRevision"));
                    NotifyAV(F, C.GMClass, TEXT("RoundBustPlayer"), F.Int(0), F.Int(0));
                    F.Return();
                }, [&] {
                    F.SelfCall(TEXT("SSOT_SyncIntox"), {
                        FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
                        FK2Arg::Named(TEXT("AlcoholMax"),     F.Var(TEXT("PlayerAlcoholMax"))),
                        FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
                    });
                });
            });
        });
        // Card 0004: Demon's Blessing
        F.If(SID == F.Int(4), [&] {
            FK2Val CurM = F.ArrGet(F.Var(TEXT("BoardGlassMultipliers")), F.Var(TEXT("GIdx")));
            FK2Val AddF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Rk + F.Int(2) });
            F.ArrSet(F.Var(TEXT("BoardGlassMultipliers")), F.Var(TEXT("GIdx")), CurM * AddF, true);
        });
        // Card 0005: Madness Bell
        F.If(SID == F.Int(5), [&] {
            FK2Val Thr = ClampI(F, Rk * F.Int(20) + F.Int(50), 50, 100);
            F.Set(TEXT("bMadnessBellProc"), RandI(F, F.Int(0), F.Int(99)) < Thr);
            F.Set(TEXT("BattlePhase"), F.Int(5));
        });
        // Card 0006: Breakthrough
        F.If(SID == F.Int(6), [&] {
            F.Set(TEXT("bBreakthroughActive"), F.Bool(true));
            FK2Val R2C = SelI(F, RandI(F, F.Int(0), F.Int(99)) < F.Int(50), F.Int(1), F.Int(0));
            FK2Val Chk = SelI(F, Rk >= F.Int(3), F.Int(2), SelI(F, Rk == F.Int(2), F.Int(1), SelI(F, Rk == F.Int(1), R2C, F.Int(0))));
            F.Set(TEXT("PendingBreakthroughChecks"), Chk);
            F.Set(TEXT("BattlePhase"), F.Int(5));
        });
        // Card 0007: Doping
        F.If(SID == F.Int(7), [&] { F.ArrAdd(F.Var(TEXT("PendingDopingCardIDs")), Rk + F.Int(101)); });
        // Card 0008: Heaven & Hell
        F.If(SID == F.Int(8), [&] {
            F.Set(TEXT("PendingCoinFlipGlassIdx"), F.Var(TEXT("GIdx")));
            F.Set(TEXT("BattlePhase"), F.Int(4));
            F.If(F.Var(TEXT("CoinFlipActor")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("CoinFlipActor")), C.CoinClass, TEXT("StartCoinFlip"), { FK2Arg::Named(TEXT("SkillRank"), Rk + F.Int(1)) });
            });
        });
        // Card 0009: Pukey Kiss
        F.If(SID == F.Int(9), [&] {
            F.Set(TEXT("bPukeyKissActive"), F.Bool(true));
            F.Set(TEXT("PendingPukeyKissReplaceChecks"), Rk);
            F.Set(TEXT("BattlePhase"), F.Int(5));
        });
        // Card 0010: Reset-Shot
        F.If(SID == F.Int(10), [&] {
            F.SelfCall(TEXT("ReplaceActiveCardsInHand"));
            FK2Val Ch = SelI(F, Rk >= F.Int(3), F.Int(100), SelI(F, Rk == F.Int(2), F.Int(50), SelI(F, Rk == F.Int(1), F.Int(25), F.Int(0))));
            F.If(RandI(F, F.Int(0), F.Int(99)) < Ch, [&] {
                F.SelfCall(TEXT("AddCardToHandOrCoins"), { FK2Arg::Named(TEXT("SkillID"), F.Int(1)), FK2Arg::Named(TEXT("RemainTurns"), F.Int(0)) });
            });
        });

        F.SelfCall(TEXT("BumpTableStateRevision"));
        NotifyAV(F, C.GMClass, TEXT("UseTrickCard"), SID, F.Int(0));
        F.End();
    }

    // 13. CompleteCoinFlip(ClientStopPhase) -> (bAccepted, ResultDrinkID)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CompleteCoinFlip"), Diag, {
            FK2ParamSpec::In(TEXT("ClientStopPhase"), IntT),
            FK2ParamSpec::Out(TEXT("bAccepted"),      BoolT),
            FK2ParamSpec::Out(TEXT("ResultDrinkID"),  IntT),
        });
        F.Set(TEXT("bAccepted"), F.Bool(false)); F.Set(TEXT("ResultDrinkID"), F.Int(0));
        F.IfAnd({ [&] { return F.Var(TEXT("BattlePhase")) == F.Int(4); }, [&] { return F.Var(TEXT("CoinFlipActor")).IsValidObj(); } }, [&] {
            FK2Val Acc, ResDID;
            F.CallOn(F.Var(TEXT("CoinFlipActor")), C.CoinClass, TEXT("StopCoinFlipAtPhase"), {
                FK2Arg::Named(TEXT("ClientStopPhase"), F.Param(TEXT("ClientStopPhase"))),
                FK2Arg::Out(Acc, TEXT("bAccepted")), FK2Arg::Out(ResDID, TEXT("ResultDrinkID")),
            });
            F.If(Acc, [&] {
                NotifyCounterAction(F, C.GMClass);
                FK2Val Alc;
                F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("GetDrinkMetadata"), {
                    FK2Arg::Named(TEXT("DrinkID"), ResDID),
                    FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Out(Alc, TEXT("Alcohol")),
                });
                F.ArrSet(F.Var(TEXT("BoardDrinkIDs")),      F.Var(TEXT("PendingCoinFlipGlassIdx")), ResDID, true);
                F.ArrSet(F.Var(TEXT("BoardDrinkAlcohols")), F.Var(TEXT("PendingCoinFlipGlassIdx")), Alc, true);
                F.Set(TEXT("BattlePhase"), F.Int(3));
                F.Set(TEXT("PendingCoinFlipGlassIdx"), F.Int(-1));
                F.Set(TEXT("bAccepted"), F.Bool(true));
                F.Set(TEXT("ResultDrinkID"), ResDID);
                F.SelfCall(TEXT("BumpTableStateRevision"));
                NotifyAV(F, C.GMClass, TEXT("CoinFlipResult"), SelI(F, ResDID == F.Int(40), F.Int(1), F.Int(0)), F.Int(0));
            });
        });
        F.End();
    }

    // 14. ProceedToSelectGlass()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ProceedToSelectGlass"), Diag);
        F.If(F.Var(TEXT("BattlePhase")) == F.Int(3), [&] {
            FK2Val C0; F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(C0, TEXT("Cards")) });
            F.If(F.ArrLen(C0) <= F.Var(TEXT("PlayerHandLimit")), [&] {
                NotifyCounterAction(F, C.GMClass);
                F.Set(TEXT("BattlePhase"), F.Int(5));
                F.SelfCall(TEXT("BumpTableStateRevision"));
            });
        });
        F.End();
    }
}

} // namespace BattleCoreDetail
} // namespace DGRK2
