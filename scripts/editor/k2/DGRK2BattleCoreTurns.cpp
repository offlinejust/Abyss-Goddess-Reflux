#include "DGRK2BattleCoreInternal.h"

#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {
namespace BattleCoreDetail {

void BuildBattleCoreTurnsAndCheer(const FBattleCoreCtx& C) {
    UBlueprint* BP = C.BP;
    FK2Diag& Diag  = *C.Diag;
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT   = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);

    // 15. RunReduceAlcoholAndNextTurn() + timer helpers
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RunReduceAlcoholAndNextTurn"), Diag);
        F.Set(TEXT("BattlePhase"), 11);
        EmitLoadHandLocals(F);
        F.Local(TEXT("Idx"), F.ArrLen(F.Var(TEXT("Cards"))) - 1);
        F.DeclareLocal(TEXT("NR"), IntT);
        F.While([&] { return F.Var(TEXT("Idx")) >= 0; }, [&] {
            FK2Val I = F.Var(TEXT("Idx"));
            F.If(F.ArrGet(F.Var(TEXT("Cards")), I) >= 101, [&] {
                F.Set(TEXT("NR"), F.ArrGet(F.Var(TEXT("Remain")), I) - 1);
                F.ArrSet(F.Var(TEXT("Remain")), I, F.Var(TEXT("NR")), true);
                F.If(F.Var(TEXT("NR")) <= 0, [&] {
                    F.ArrRemoveAt(F.Var(TEXT("Cards")),  I);
                    F.ArrRemoveAt(F.Var(TEXT("Sealed")), I);
                    F.ArrRemoveAt(F.Var(TEXT("Remain")), I);
                });
            });
            F.Set(TEXT("Idx"), I - 1);
        });
        EmitCommitHandLocals(F);
        F.SelfCall(TEXT("EnterPlayDrinkToBoard"));
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("AutoUnseatIfMultipleDwarvesInBar"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DelayedEnterPlayDrinkToBoard"), Diag);
        F.SelfCall(TEXT("EnterPlayDrinkToBoard"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CompleteAcceptSuggestedRule"), Diag);
        F.SelfCall(TEXT("RunReduceAlcoholAndNextTurn"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerIntoxGainAnimation"), Diag);
        F.Set(TEXT("bHoldPreDrinkScreenValues"), false);
        NotifyAV(F, C.GMClass, TEXT("IntoxGain"), F.Var(TEXT("FamCurrentAlcohol")), F.Var(TEXT("PlayerCurrentAlcohol")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerDeferredPlayerDrinkVFX"), Diag);
        F.IfAnd({ [&] { return F.Var(TEXT("DrinkVFXController")).IsValidObj(); }, [&] { return F.Var(TEXT("ActiveDrinkerChar")).IsValidObj(); } }, [&] {
            for (const TCHAR* DrinkVar : { TEXT("LastPlayerDrinkID0"), TEXT("LastPlayerDrinkID1") }) {
                FK2Val DID = F.Var(DrinkVar);
                F.If(DID > 0, [&] {
                    F.CallOn(F.Var(TEXT("DrinkVFXController")), C.VFXClass, TEXT("TriggerDrinkVFX"), {
                        FK2Arg::Named(TEXT("TargetChar"), F.Var(TEXT("ActiveDrinkerChar"))),
                        FK2Arg::Named(TEXT("DrinkID"),    DID),
                    });
                });
            }
        });
        F.End();
    }

    // 16. RerollSuggestedRule() -> (bSuccess, CostPaid) & AcceptSuggestedRule() -> bSuccess
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RerollSuggestedRule"), Diag, {
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT),
            FK2ParamSpec::Out(TEXT("CostPaid"), IntT),
        });
        F.Set(TEXT("bSuccess"), false);
        F.Set(TEXT("CostPaid"), 0);
        F.If(F.Var(TEXT("BattlePhase")) == 10, [&] {
            FK2Val Cost = F.Call(C.MathClass, TEXT("GetFamRuleChangeCost"), {
                FK2Arg::Named(TEXT("BaseChangeCost"),     F.Var(TEXT("SuggestedBaseChangeCost"))),
                FK2Arg::Named(TEXT("CostCoinMultiplier"), GetCoinMult(F)),
            });
            F.Set(TEXT("CostPaid"), Cost);
            FK2Val CurC;
            F.SelfCall(TEXT("SSOT_GetCoins"), { FK2Arg::Out(CurC, TEXT("Coins")) });
            F.If(CurC >= Cost, [&] {
                F.SelfCall(TEXT("SSOT_SetCoins"), { FK2Arg::Named(TEXT("NewCoins"), CurC - Cost) });
                FK2Val TA, TB, BC;
                F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("SuggestFemmeRule"), {
                    FK2Arg::Named(TEXT("Level"),             F.Var(TEXT("CurrentLevel"))),
                    FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Named(TEXT("FamAlcoholMax"),     F.Var(TEXT("FamAlcoholMax"))),
                    FK2Arg::Named(TEXT("ExcludeA"),          F.Var(TEXT("SuggestedFamTrickA"))),
                    FK2Arg::Named(TEXT("ExcludeB"),          F.Var(TEXT("SuggestedFamTrickB"))),
                    FK2Arg::Out(TA, TEXT("OutTrickA")),
                    FK2Arg::Out(TB, TEXT("OutTrickB")),
                    FK2Arg::Out(BC, TEXT("OutBaseChangeCost")),
                });
                F.Set(TEXT("SuggestedFamTrickA"),      TA);
                F.Set(TEXT("SuggestedFamTrickB"),      TB);
                F.Set(TEXT("SuggestedBaseChangeCost"), BC);
                F.Set(TEXT("bSuccess"),                true);
                NotifyCounterAction(F, C.GMClass);
                F.SelfCall(TEXT("BumpTableStateRevision"));
                NotifyAV(F, C.GMClass, TEXT("SuggestRule"), F.Var(TEXT("SuggestedFamTrickA")), F.Var(TEXT("SuggestedFamTrickB")));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AcceptSuggestedRule"), Diag, {
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT),
        });
        F.Set(TEXT("bSuccess"), false);
        F.If(F.Var(TEXT("BattlePhase")) == 10, [&] {
            NotifyCounterAction(F, C.GMClass);
            F.Set(TEXT("ActiveFamTrickA"),         F.Var(TEXT("SuggestedFamTrickA")));
            F.Set(TEXT("ActiveFamTrickB"),         F.Var(TEXT("SuggestedFamTrickB")));
            F.Set(TEXT("SuggestedFamTrickA"),      0);
            F.Set(TEXT("SuggestedFamTrickB"),      0);
            F.Set(TEXT("SuggestedBaseChangeCost"), 0);

            F.If(HasTrick(F, 6), [&] { F.Set(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol")) / 2); });
            F.If(HasTrick(F, 7), [&] { F.SelfCall(TEXT("ReplaceActiveCardsInHand")); });

            FK2Val HasHangover = HasTrick(F, 15);
            EmitLoadHandLocals(F);
            F.If(HasHangover, [&] {
                F.If(F.ArrLen(F.Var(TEXT("Cards"))) > 0, [&] {
                    F.Local(TEXT("PickH"), K2Ops::RandomIntInRange(F, F.Int(0), F.ArrLen(F.Var(TEXT("Cards"))) - 1));
                    F.ArrSet(F.Var(TEXT("Cards")),  F.Var(TEXT("PickH")), F.Int(201),    true);
                    F.ArrSet(F.Var(TEXT("Sealed")), F.Var(TEXT("PickH")), F.Bool(false), true);
                    F.ArrSet(F.Var(TEXT("Remain")), F.Var(TEXT("PickH")), F.Int(3),      true);
                    EmitCommitHandLocals(F);
                });
                F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("ApplyHeavyIntoxCardToOtherParticipants"), {
                        FK2Arg::Named(TEXT("ExcludePlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                    });
                });
            });
            F.Set(TEXT("bSuccess"), true);
            NotifyAV(F, C.GMClass, TEXT("AcceptRule"), F.Var(TEXT("ActiveFamTrickA")), F.Var(TEXT("ActiveFamTrickB")));
            F.IfElse(F.Var(TEXT("CheerHoldSeconds")) > 0.0f, [&] {
                K2Ops::SetSelfTimer(F, TEXT("CompleteAcceptSuggestedRule"), F.Float(2.20f));
            }, [&] {
                F.SelfCall(TEXT("RunReduceAlcoholAndNextTurn"));
            });
        });
        F.End();
    }

    // 17a. Decomposed Post-Cheer Phase helpers: CompletePendingBustPlayer, ResolvePlayerBustOutcome, ResolveRoundOutcome, RunDrawCardPhase, AdvanceToRuleOrNextTurn
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CompletePendingBustPlayer"), Diag);
        F.SelfCall(TEXT("SSOT_BustPlayer"));
        F.SelfCall(TEXT("CleanupRoundVisuals"));
        F.SelfCall(TEXT("BumpTableStateRevision"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolvePlayerBustOutcome"), Diag);
        F.Set(TEXT("LastRoundOutcome"), 3);
        F.Set(TEXT("BattlePhase"), 12);
        NotifyAV(F, C.GMClass, TEXT("RoundBustPlayer"), F.Int(0), F.Int(0));
        F.IfElse(F.Var(TEXT("CheerHoldSeconds")) > 0.0f, [&] {
            K2Ops::SetSelfTimer(F, TEXT("CompletePendingBustPlayer"), F.Float(1.85f));
        }, [&] {
            F.SelfCall(TEXT("CompletePendingBustPlayer"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveRoundOutcome"), Diag, {
            FK2ParamSpec::In(TEXT("Mult"),   FloatT),
            FK2ParamSpec::In(TEXT("MaxAlc"), IntT),
            FK2ParamSpec::In(TEXT("bPBust"), BoolT),
            FK2ParamSpec::In(TEXT("bFBust"), BoolT),
        }, &BoolT, TEXT("bRoundEnded"));

        F.Local(TEXT("FBust"), F.Param(TEXT("bFBust")));

        // STEP 1 (STRICTLY BEFORE BustBoth): 0014 Final Verdict rollback
        F.If(F.BoolAnd(
            F.BoolAnd(F.Var(TEXT("FBust")), HasTrick(F, 14)),
            F.Var(TEXT("FamCurrentAlcohol")) < (F.Var(TEXT("FamAlcoholMax")) + 10)), [&] {
            F.Set(TEXT("FamCurrentAlcohol"), K2Ops::MaxInt(F, F.Var(TEXT("FamAlcoholMax")) - 6, F.Int(0)));
            F.Set(TEXT("bFinalVerdictRollbackTriggered"), true);
            F.Set(TEXT("FBust"), false);
        });

        // STEP 2: BustBoth -> if another standing dwarf can continue, bust seated player and award Victory (STEP 3); otherwise DrawOffer (Phase 13)
        F.If(F.BoolAnd(F.Param(TEXT("bPBust")), F.Var(TEXT("FBust"))), [&] {
            F.Local(TEXT("L_HasOtherStanding"), F.Bool(false));
            F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                FK2Val OtherUp;
                F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("HasOtherStandingParticipant"), {
                    FK2Arg::Named(TEXT("ExcludePlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                    FK2Arg::Out(OtherUp, TEXT("bHasOtherStanding")),
                });
                F.Set(TEXT("L_HasOtherStanding"), OtherUp);
            });
            F.If(!F.Var(TEXT("L_HasOtherStanding")), [&] {
                F.Set(TEXT("PlayerCurrentAlcohol"), 0);
                F.Set(TEXT("FamCurrentAlcohol"),    0);
                F.SelfCall(TEXT("SSOT_ClearRoundAlcPenalty"));
                F.SelfCall(TEXT("SSOT_SetPenalties"), {
                    FK2Arg::Named(TEXT("Penalty"),          F.Int(0)),
                    FK2Arg::Named(TEXT("IcepickCount"),     F.Int(0)),
                    FK2Arg::Named(TEXT("bIronWillBlocked"), F.Bool(false)),
                });
                F.SelfCall(TEXT("SSOT_SyncIntox"), {
                    FK2Arg::Named(TEXT("CurrentAlcohol"), F.Int(0)),
                    FK2Arg::Named(TEXT("AlcoholMax"),     F.Param(TEXT("MaxAlc"))),
                    FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
                });
                F.Set(TEXT("ActiveFamTrickA"),      0);
                F.Set(TEXT("ActiveFamTrickB"),      0);
                F.Set(TEXT("FamRuleGauge"),         0);
                F.Set(TEXT("FamRuleGaugeOverflow"), 0);
                F.Set(TEXT("LastRoundOutcome"),     1);
                F.SelfCall(TEXT("CleanupRoundVisuals"));
                F.Set(TEXT("BattlePhase"), 13);
                F.SelfCall(TEXT("BumpTableStateRevision"));
                F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("HandleBustBothDraw"));
                    NotifyAV(F, C.GMClass, TEXT("RoundDraw"), F.Int(0), F.Int(0));
                    F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("SyncActivePlayerHUDState"));
                });
                F.Return(F.Bool(true));
            });
        });

        // STEP 3: BustBartender -> Victory!
        F.If(F.Var(TEXT("FBust")), [&] {
            FK2Val Rew, IsOK, BaseRew;
            F.Call(C.MathClass, TEXT("CalcVictoryCoinReward"), {
                FK2Arg::Named(TEXT("PlayerCurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamCurrentAlcohol"),    F.Var(TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"),        F.Var(TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("bPlayerIsBust"),        F.Bool(false)),
                FK2Arg::Named(TEXT("CoinMult1"),            F.Param(TEXT("Mult"))),
                FK2Arg::Named(TEXT("CoinMult2"),            F.Var(TEXT("PlayerCoinMultSoul"))),
                FK2Arg::Out(Rew,  TEXT("Reward")),
                FK2Arg::Out(IsOK, TEXT("bIsFamOverkill")),
            });
            F.Call(C.MathClass, TEXT("CalcVictoryCoinReward"), {
                FK2Arg::Named(TEXT("PlayerCurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamCurrentAlcohol"),    F.Var(TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"),        F.Var(TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("bPlayerIsBust"),        F.Bool(false)),
                FK2Arg::Named(TEXT("CoinMult1"),            F.Param(TEXT("Mult"))),
                FK2Arg::Named(TEXT("CoinMult2"),            F.Float(1.0f)),
                FK2Arg::Out(BaseRew, TEXT("Reward")),
            });
            F.Set(TEXT("LastVictoryReward"),     Rew);
            F.Set(TEXT("LastBaseVictoryReward"), BaseRew);
            F.Set(TEXT("bLastIsOverkill"),       IsOK);
            F.SelfCall(TEXT("SSOT_ClearRoundAlcPenalty"));
            F.SelfCall(TEXT("SSOT_SetPenalties"), {
                FK2Arg::Named(TEXT("Penalty"),          F.Int(0)),
                FK2Arg::Named(TEXT("IcepickCount"),     F.Int(0)),
                FK2Arg::Named(TEXT("bIronWillBlocked"), F.Bool(false)),
            });
            F.SelfCall(TEXT("SSOT_SyncIntox"), {
                FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
                FK2Arg::Named(TEXT("AlcoholMax"),     F.Param(TEXT("MaxAlc"))),
                FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
            });
            F.Set(TEXT("LastRoundOutcome"), 2);
            F.Set(TEXT("BattlePhase"),      12);
            F.If(F.Var(TEXT("bPukeyKissActive")), [&] {
                F.Set(TEXT("bAstarquilaUnlocked"), true);
                F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("UnlockDrink"), { FK2Arg::Named(TEXT("DrinkID"), F.Int(120)) });
            });
            F.SelfCall(TEXT("CleanupRoundVisuals"));
            F.SelfCall(TEXT("BumpTableStateRevision"));
            F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("HandleBattleRoundEnded"), {
                    FK2Arg::Named(TEXT("Outcome"),  F.Int(2)),
                    FK2Arg::Named(TEXT("WonLevel"), F.Var(TEXT("CurrentLevel"))),
                });
                NotifyAV(F, C.GMClass, TEXT("RoundWin"), F.Var(TEXT("CurrentLevel")),
                    K2Ops::SelectInt(F, F.Var(TEXT("bLastIsOverkill")), F.Int(1), F.Int(0)));
            });
            F.Return(F.Bool(true));
        });

        // STEP 4: BustPlayer
        F.If(F.Param(TEXT("bPBust")), [&] {
            F.SelfCall(TEXT("ResolvePlayerBustOutcome"));
            F.Return(F.Bool(true));
        });

        F.Return(F.Bool(false));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RunDrawCardPhase"), Diag);
        F.Set(TEXT("BattlePhase"), 9);
        F.IfElse(F.Var(TEXT("PendingPukeyKissReplaceChecks")) >= 0, [&] {
            F.DeclareLocal(TEXT("EmptyC"), IntArrT);
            F.DeclareLocal(TEXT("EmptyS"), BoolArrT);
            F.DeclareLocal(TEXT("EmptyR"), IntArrT);
            F.SelfCall(TEXT("SSOT_SetHand"), {
                FK2Arg::Named(TEXT("Cards"),  F.Var(TEXT("EmptyC"))),
                FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("EmptyS"))),
                FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("EmptyR"))),
            });
            F.ForRange(F.Int(0), F.Var(TEXT("PendingPukeyKissReplaceChecks")), [&](const FK2Val&) {
                F.SelfCall(TEXT("AddCardToHandOrCoins"), {
                    FK2Arg::Named(TEXT("SkillID"),     F.Int(1)),
                    FK2Arg::Named(TEXT("RemainTurns"), F.Int(0)),
                });
            });
        }, [&] {
            for (const TCHAR* GVar : { TEXT("PlayerPickedGlass0"), TEXT("PlayerPickedGlass1") }) {
                FK2Val GI = F.Var(GVar);
                F.If(GI >= 0, [&] {
                    FK2Val DID = F.ArrGet(F.Var(TEXT("BoardDrinkIDs")), GI);
                    FK2Val C1, C2, C3, HCards, Drawn, bAdded;
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(1)), FK2Arg::Out(C1, TEXT("Copies")) });
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(2)), FK2Arg::Out(C2, TEXT("Copies")) });
                    F.SelfCall(TEXT("CountActiveSkillCopies"), { FK2Arg::Named(TEXT("TargetID"), F.Int(3)), FK2Arg::Out(C3, TEXT("Copies")) });
                    F.SelfCall(TEXT("SSOT_GetHand"), { FK2Arg::Out(HCards, TEXT("Cards")) });
                    F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("DrawCardForDrink"), {
                        FK2Arg::Named(TEXT("DrinkID"),          DID),
                        FK2Arg::Named(TEXT("CurrentHandCount"), F.ArrLen(HCards)),
                        FK2Arg::Named(TEXT("HandLimit"),        F.Var(TEXT("PlayerHandLimit"))),
                        FK2Arg::Named(TEXT("Copies1"),          C1),
                        FK2Arg::Named(TEXT("Copies2"),          C2),
                        FK2Arg::Named(TEXT("Copies3"),          C3),
                        FK2Arg::Named(TEXT("Roll01"),           F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"))),
                        FK2Arg::Out(Drawn, TEXT("DrawnSkillID")),
                    });
                    F.SelfCall(TEXT("AddCardToHandOrCoins"), {
                        FK2Arg::Named(TEXT("SkillID"),     Drawn),
                        FK2Arg::Named(TEXT("RemainTurns"), F.Int(0)),
                        FK2Arg::Out(bAdded, TEXT("bAdded")),
                    });
                    F.If(F.BoolAnd(bAdded, Drawn > 0), [&] {
                        NotifyAV(F, C.GMClass, TEXT("CardGain"), DID, Drawn);
                    });
                });
            }
            F.ForRange(F.Int(0), F.Var(TEXT("PendingBreakthroughChecks")), [&](const FK2Val&) {
                F.SelfCall(TEXT("AddCardToHandOrCoins"), {
                    FK2Arg::Named(TEXT("SkillID"),     F.Int(1)),
                    FK2Arg::Named(TEXT("RemainTurns"), F.Int(0)),
                });
            });
            F.ForEach(F.Var(TEXT("PendingDopingCardIDs")), [&](const FK2Val&, const FK2Val& DopID) {
                F.ForRange(F.Int(0), F.Var(TEXT("LastPlayerDrinkCount")), [&](const FK2Val&) {
                    F.SelfCall(TEXT("AddCardToHandOrCoins"), {
                        FK2Arg::Named(TEXT("SkillID"),     DopID),
                        FK2Arg::Named(TEXT("RemainTurns"), F.Int(3)),
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AdvanceToRuleOrNextTurn"), Diag);
        F.IfElse(F.Var(TEXT("FamRuleGauge")) >= 3, [&] {
            FK2Val NG, NO, TA, TB, BC;
            F.Call(C.MathClass, TEXT("ConsumeFamRuleGaugeTrigger"), {
                FK2Arg::Named(TEXT("CurrentOverflow"), F.Var(TEXT("FamRuleGaugeOverflow"))),
                FK2Arg::Out(NG, TEXT("NewGauge")),
                FK2Arg::Out(NO, TEXT("NewOverflow")),
            });
            F.Set(TEXT("FamRuleGauge"),         NG);
            F.Set(TEXT("FamRuleGaugeOverflow"), NO);
            F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("SuggestFemmeRule"), {
                FK2Arg::Named(TEXT("Level"),             F.Var(TEXT("CurrentLevel"))),
                FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"),     F.Var(TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("ExcludeA"),          F.Var(TEXT("ActiveFamTrickA"))),
                FK2Arg::Named(TEXT("ExcludeB"),          F.Var(TEXT("ActiveFamTrickB"))),
                FK2Arg::Out(TA, TEXT("OutTrickA")),
                FK2Arg::Out(TB, TEXT("OutTrickB")),
                FK2Arg::Out(BC, TEXT("OutBaseChangeCost")),
            });
            F.Set(TEXT("SuggestedFamTrickA"),      TA);
            F.Set(TEXT("SuggestedFamTrickB"),      TB);
            F.Set(TEXT("SuggestedBaseChangeCost"), BC);
            F.Set(TEXT("BattlePhase"),             10);
            F.SelfCall(TEXT("BumpTableStateRevision"));
            NotifyAV(F, C.GMClass, TEXT("SuggestRule"), F.Var(TEXT("SuggestedFamTrickA")), F.Var(TEXT("SuggestedFamTrickB")));
        }, [&] {
            F.SelfCall(TEXT("RunReduceAlcoholAndNextTurn"));
        });
        F.End();
    }

    // 17b. RunPostCheerPhases() : ClearTray -> BustCheck(8) -> DrawCard(9) -> SuggestChangeRules(10) / ReduceAlcohol(11)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RunPostCheerPhases"), Diag);
        F.Set(TEXT("BattlePhase"), 8);
        F.ForRange(F.Int(0), K2Ops::MinInt(F, F.ArrLen(F.Var(TEXT("BoardGlassOpened"))), F.Int(3)), [&](const FK2Val& Idx) {
            F.ArrSet(F.Var(TEXT("BoardGlassOpened")), Idx, F.Bool(false), true);
        });
        F.ForRange(F.Int(0), K2Ops::MinInt(F, F.ArrLen(F.Var(TEXT("PendingEngineerRevealGlasses"))), F.Int(3)), [&](const FK2Val& Idx) {
            F.ArrSet(F.Var(TEXT("PendingEngineerRevealGlasses")), Idx, F.Bool(false), true);
        });
        NotifyAV(F, C.GMClass, TEXT("ClearTray"), F.Int(0), F.Int(0));
        F.Local(TEXT("Mult"), GetCoinMult(F));
        FK2Val MaxAlc;
        F.SelfCall(TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(MaxAlc, TEXT("MaxAlc")) });
        FK2Val RoundEnded = F.SelfCall(TEXT("ResolveRoundOutcome"), {
            FK2Arg::Named(TEXT("Mult"),   F.Var(TEXT("Mult"))),
            FK2Arg::Named(TEXT("MaxAlc"), MaxAlc),
            FK2Arg::Named(TEXT("bPBust"), F.Var(TEXT("PlayerCurrentAlcohol")) >= MaxAlc),
            FK2Arg::Named(TEXT("bFBust"), F.Var(TEXT("FamCurrentAlcohol")) >= F.Var(TEXT("FamAlcoholMax"))),
        });
        F.If(!RoundEnded, [&] {
            F.SelfCall(TEXT("RunDrawCardPhase"));
            F.SelfCall(TEXT("AdvanceToRuleOrNextTurn"));
        });
        F.End();
    }

    // 18. RunBartenderSelectAndCheer() : SelectGlassBartender(6) -> Cheer(7) -> defer BustCheck(8)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RunBartenderSelectAndCheer"), Diag);
        F.Set(TEXT("BattlePhase"),                    6);
        F.Set(TEXT("bFinalVerdictRollbackTriggered"), false);

        FK2Val Brk = F.Var(TEXT("BoardGlassBroken"));
        FK2Val BrkIdx = K2Ops::SelectInt(F, F.ArrGet(Brk, 0), F.Int(0),
            K2Ops::SelectInt(F, F.ArrGet(Brk, 1), F.Int(1),
                K2Ops::SelectInt(F, F.ArrGet(Brk, 2), F.Int(2), F.Int(-1))));
        F.Local(TEXT("Ex0"), K2Ops::SelectInt(F, F.Var(TEXT("bBreakthroughActive")), BrkIdx, F.Var(TEXT("PlayerPickedGlass0"))));
        F.Local(TEXT("Ex1"), F.Var(TEXT("PlayerPickedGlass1")));

        FK2Val Alcs = F.Var(TEXT("BoardDrinkAlcohols"));
        FK2Val Ops  = F.Var(TEXT("BoardGlassOpened"));
        FK2Val PickF0;
        F.Call(C.MathClass, TEXT("SelectGlassBartenderAI"), {
            FK2Arg::Named(TEXT("Alc0"),   F.ArrGet(Alcs, 0)),
            FK2Arg::Named(TEXT("Alc1"),   F.ArrGet(Alcs, 1)),
            FK2Arg::Named(TEXT("Alc2"),   F.ArrGet(Alcs, 2)),
            FK2Arg::Named(TEXT("bOpen0"), F.ArrGet(Ops,  0)),
            FK2Arg::Named(TEXT("bOpen1"), F.ArrGet(Ops,  1)),
            FK2Arg::Named(TEXT("bOpen2"), F.ArrGet(Ops,  2)),
            FK2Arg::Named(TEXT("PlayerPickedIdx0"),     F.Var(TEXT("Ex0"))),
            FK2Arg::Named(TEXT("PlayerPickedIdx1"),     F.Var(TEXT("Ex1"))),
            FK2Arg::Named(TEXT("BartenderPlacedIdx"),   F.Var(TEXT("BartenderPlacedIdx"))),
            FK2Arg::Named(TEXT("PlayerCurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
            FK2Arg::Named(TEXT("FamCurrentAlcohol"),    F.Var(TEXT("FamCurrentAlcohol"))),
            FK2Arg::Named(TEXT("FamAlcoholMax"),        F.Var(TEXT("FamAlcoholMax"))),
            FK2Arg::Named(TEXT("Roll50"),               F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"))),
            FK2Arg::Named(TEXT("RollFallback"),         F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"))),
            FK2Arg::Out(PickF0, TEXT("SelectedIndex")),
        });
        F.Set(TEXT("FamPickedGlass0"), PickF0);
        F.Set(TEXT("FamPickedGlass1"), -1);
        F.If(F.Var(TEXT("bMadnessBellProc")), [&] {
            auto IsAvail = [&](int32 Idx) {
                return F.BoolAnd(F.BoolAnd(F.Var(TEXT("Ex0")) != Idx, F.Var(TEXT("Ex1")) != Idx), F.Var(TEXT("FamPickedGlass0")) != Idx);
            };
            F.Set(TEXT("FamPickedGlass1"), K2Ops::SelectInt(F, IsAvail(0), F.Int(0),
                K2Ops::SelectInt(F, IsAvail(1), F.Int(1), K2Ops::SelectInt(F, IsAvail(2), F.Int(2), F.Int(-1)))));
        });

        // Cheer(7): accumulate glass deltas + VFX
        F.Set(TEXT("BattlePhase"), 7);
        F.Local(TEXT("Mult"), GetCoinMult(F));
        FK2Val DLV, HIV;
        F.SelfCall(TEXT("SumPassiveOffsets"), { FK2Arg::Out(DLV, TEXT("DemonLiverOffset")), FK2Arg::Out(HIV, TEXT("HeavyIntoxOffset")) });
        F.Local(TEXT("DL"),   DLV);
        F.Local(TEXT("HI"),   HIV);
        F.Local(TEXT("PRaw"), F.Int(0));
        F.Local(TEXT("FRaw"), F.Int(0));
        F.Set(TEXT("LastPlayerDrinkCount"), 0);
        F.Set(TEXT("LastFamDrinkCount"),    0);

        auto Accum = [&](const TCHAR* PickVar, bool bIsPlayer) {
            FK2Val GI = F.Var(PickVar);
            F.If(GI >= 0, [&] {
                FK2Val DID = F.ArrGet(F.Var(TEXT("BoardDrinkIDs")), GI);
                FK2Val Alc = F.ArrGet(F.Var(TEXT("BoardDrinkAlcohols")), GI);
                FK2Val GM  = F.ArrGet(F.Var(TEXT("BoardGlassMultipliers")), GI) * F.Var(TEXT("Mult"));
                FK2Val Ign;
                F.CallOn(F.Var(TEXT("DeckAndRules")), C.DeckClass, TEXT("GetDrinkMetadata"), {
                    FK2Arg::Named(TEXT("DrinkID"),           DID),
                    FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Out(Ign, TEXT("bIgnorePerGlassEffects")),
                });
                FK2Val GD = F.Call(C.MathClass, TEXT("CalcGlassAlcoholDelta"), {
                    FK2Arg::Named(TEXT("BaseAlcohol"),            Alc),
                    FK2Arg::Named(TEXT("GlassMult"),              GM),
                    FK2Arg::Named(TEXT("bIgnorePerGlassEffects"), Ign),
                    FK2Arg::Named(TEXT("DemonLiverOffset"),       bIsPlayer ? F.Var(TEXT("DL")) : F.Int(0)),
                    FK2Arg::Named(TEXT("HeavyIntoxOffset"),       bIsPlayer ? F.Var(TEXT("HI")) : F.Int(0)),
                });
                const TCHAR* RawN = bIsPlayer ? TEXT("PRaw") : TEXT("FRaw");
                const TCHAR* CntN = bIsPlayer ? TEXT("LastPlayerDrinkCount") : TEXT("LastFamDrinkCount");
                F.Set(RawN, F.Var(RawN) + GD);
                F.Set(CntN, F.Var(CntN) + 1);
            });
        };
        Accum(TEXT("PlayerPickedGlass0"), true);
        Accum(TEXT("PlayerPickedGlass1"), true);
        Accum(TEXT("FamPickedGlass0"),    false);
        Accum(TEXT("FamPickedGlass1"),    false);

        F.Set(TEXT("bLastFamDrinkStrong"), F.Var(TEXT("FRaw")) >= 4);
        FK2Val OutPD, OutFD;
        F.Call(C.MathClass, TEXT("CalcTurnAlcoholDeltas"), {
            FK2Arg::Named(TEXT("PlayerRawTotal"),     F.Var(TEXT("PRaw"))),
            FK2Arg::Named(TEXT("FamRawTotal"),        F.Var(TEXT("FRaw"))),
            FK2Arg::Named(TEXT("FamCurrentAlcohol"),  F.Var(TEXT("FamCurrentAlcohol"))),
            FK2Arg::Named(TEXT("bTwoHandsHalfProc"),  F.Var(TEXT("bTwoHandsHalfProc"))),
            FK2Arg::Named(TEXT("bPukeyKissActive"),   F.Var(TEXT("bPukeyKissActive"))),
            FK2Arg::Named(TEXT("bDemonDecreeActive"), HasTrick(F, 13)),
            FK2Arg::Out(OutPD, TEXT("OutPlayerDelta")),
            FK2Arg::Out(OutFD, TEXT("OutFamDelta")),
        });
        F.Set(TEXT("LastPlayerDelta"), OutPD);
        F.Set(TEXT("LastFamDelta"),    OutFD);
        F.Set(TEXT("LastPlayerAlcBeforeDrink"), F.Var(TEXT("PlayerCurrentAlcohol")));
        F.Set(TEXT("LastFamAlcBeforeDrink"),    F.Var(TEXT("FamCurrentAlcohol")));
        auto StorePickDrink = [&](const TCHAR* PickVar, const TCHAR* OutDrinkVar) {
            FK2Val GI = F.Var(PickVar);
            F.IfElse(GI >= 0, [&] {
                F.Set(OutDrinkVar, F.ArrGet(F.Var(TEXT("BoardDrinkIDs")), GI));
            }, [&] {
                F.Set(OutDrinkVar, 0);
            });
        };
        StorePickDrink(TEXT("PlayerPickedGlass0"), TEXT("LastPlayerDrinkID0"));
        StorePickDrink(TEXT("PlayerPickedGlass1"), TEXT("LastPlayerDrinkID1"));
        StorePickDrink(TEXT("FamPickedGlass0"),    TEXT("LastFamDrinkID0"));
        StorePickDrink(TEXT("FamPickedGlass1"),    TEXT("LastFamDrinkID1"));
        F.Set(TEXT("bHoldPreDrinkScreenValues"), F.Var(TEXT("CheerHoldSeconds")) > 0.0f);

        F.Set(TEXT("PlayerCurrentAlcohol"), F.Call(C.MathClass, TEXT("ApplyAlcoholDelta"), {
            FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
            FK2Arg::Named(TEXT("Delta"),          F.Var(TEXT("LastPlayerDelta"))),
        }));
        F.Set(TEXT("FamCurrentAlcohol"), F.Call(C.MathClass, TEXT("ApplyAlcoholDelta"), {
            FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
            FK2Arg::Named(TEXT("Delta"),          F.Var(TEXT("LastFamDelta"))),
        }));
        NotifyAV(F, C.GMClass, TEXT("Cheer"), F.Var(TEXT("FamCurrentAlcohol")), F.Var(TEXT("FamAlcoholMax")));
        F.SelfCall(TEXT("SSOT_MarkParticipated"));

        // XP gain & liver level-up delta
        F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
            FK2Val OldXP, OldAM, OldHL, NewLv, NewAM, NewTC, NewHL;
            F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("GetPlayerLiverXP"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Out(OldXP, TEXT("TotalXP")),
            });
            F.Call(C.MathClass, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"),   OldXP),
                FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                FK2Arg::Out(OldAM, TEXT("AlcoholMax")),
                FK2Arg::Out(OldHL, TEXT("HandLimit")),
            });
            F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("AddPlayerLiverXP"), {
                FK2Arg::Named(TEXT("PlayerKey"),   F.Var(TEXT("ActivePlayerKey"))),
                FK2Arg::Named(TEXT("DeltaXP"),     K2Ops::MaxInt(F, F.Var(TEXT("LastPlayerDelta")), F.Int(0))),
                FK2Arg::Named(TEXT("bInHardMode"), F.Var(TEXT("bHardMode"))),
                FK2Arg::Out(NewLv, TEXT("NewLevel")),
                FK2Arg::Out(NewAM, TEXT("NewAlcoholMax")),
                FK2Arg::Out(NewTC, TEXT("NewTrickCount")),
                FK2Arg::Out(NewHL, TEXT("NewHandLimit")),
            });
            F.Set(TEXT("PlayerLiverLevel"), NewLv);
            F.Set(TEXT("PlayerAlcoholMax"), K2Ops::ClampInt(F, F.Var(TEXT("PlayerAlcoholMax")) + (NewAM - OldAM), F.Int(1), F.Int(99)));
            F.Set(TEXT("PlayerHandLimit"),  K2Ops::MaxInt(F, F.Var(TEXT("PlayerHandLimit")) + (NewHL - OldHL), F.Int(1)));
            F.Set(TEXT("PlayerTrickCount"), NewTC);
        });

        // 0017 Femme's Blessing
        F.If(F.BoolAnd(
            HasTrick(F, 17),
            F.BoolAnd(
                F.BoolAnd(F.Var(TEXT("LastPlayerDrinkCount")) > 0, F.Var(TEXT("LastFamDrinkCount")) > 0),
                F.Var(TEXT("LastPlayerDelta")) <= F.Var(TEXT("LastFamDelta")))), [&] {
            F.SelfCall(TEXT("SSOT_AddRoundAlcPenalty"), { FK2Arg::Named(TEXT("Delta"), F.Int(10)) });
        });

        // FamRuleGauge update
        F.If(F.Var(TEXT("LastFamDrinkCount")) > 0, [&] {
            FK2Val Cnt  = F.Var(TEXT("LastFamDrinkCount"));
            FK2Val GAmt = K2Ops::SelectInt(F, HasTrick(F, 2), Cnt * 3, K2Ops::SelectInt(F, HasTrick(F, 1), Cnt * 2, Cnt));
            FK2Val NG, NO;
            F.Call(C.MathClass, TEXT("AddFamRuleGauge"), {
                FK2Arg::Named(TEXT("CurrentGauge"),    F.Var(TEXT("FamRuleGauge"))),
                FK2Arg::Named(TEXT("CurrentOverflow"), F.Var(TEXT("FamRuleGaugeOverflow"))),
                FK2Arg::Named(TEXT("Amount"),          GAmt),
                FK2Arg::Out(NG, TEXT("NewGauge")),
                FK2Arg::Out(NO, TEXT("NewOverflow")),
            });
            F.Set(TEXT("FamRuleGauge"),         NG);
            F.Set(TEXT("FamRuleGaugeOverflow"), NO);
            F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("SyncDiegeticScreenState"));
            });
        });

        // Defer BustCheck(8) until full Cheer + Drink + Result animation finishes
        FK2Val EM;
        F.SelfCall(TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EM, TEXT("MaxAlc")) });
        F.SelfCall(TEXT("SSOT_SyncIntox"), {
            FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("PlayerCurrentAlcohol"))),
            FK2Arg::Named(TEXT("AlcoholMax"),     EM),
            FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
        });
        F.Set(TEXT("BattlePhase"), 7);
        F.SelfCall(TEXT("BumpTableStateRevision"));

        FK2Val DurBase, DrinkEndDur;
        F.SelfCall(TEXT("GetFullDrinkSequenceDuration"), {
            FK2Arg::Out(DurBase,     TEXT("Duration")),
            FK2Arg::Out(DrinkEndDur, TEXT("DrinkEndDuration")),
        });
        FK2Val DurFinalBase = K2Ops::SelectFloat(F, F.Var(TEXT("bPukeyKissActive")), F.Float(16.50f), DurBase);
        FK2Val IntoxDelBase = K2Ops::SelectFloat(F, F.Var(TEXT("bPukeyKissActive")), F.Float(14.75f), K2Ops::FMax(F, DrinkEndDur, F.Float(0.10f)));
        FK2Val VfxDelBase   = K2Ops::SelectFloat(F, F.Var(TEXT("bPukeyKissActive")), F.Float(14.75f), F.Float(2.45f));
        FK2Val HoldGt0      = F.Var(TEXT("CheerHoldSeconds")) > 0.0f;
        FK2Val BellDelay    = K2Ops::SelectFloat(F, F.BoolAnd(HoldGt0, F.Var(TEXT("LastFamDrinkCount")) == 2), F.Float(1.0f), F.Float(0.0f));
        FK2Val DurFinal     = DurFinalBase + BellDelay;
        FK2Val IntoxDel     = IntoxDelBase + BellDelay;
        FK2Val VfxDel       = VfxDelBase   + BellDelay;
        F.Set(TEXT("LastComputedCheerHoldSec"), K2Ops::SelectFloat(F, HoldGt0, DurFinal, F.Float(0.0f)));
        F.IfElse(HoldGt0, [&] {
            F.If(F.Var(TEXT("LastPlayerDrinkCount")) > 0, [&] {
                K2Ops::SetSelfTimer(F, TEXT("TriggerDeferredPlayerDrinkVFX"), VfxDel);
            });
            K2Ops::SetSelfTimer(F, TEXT("TriggerIntoxGainAnimation"), IntoxDel);
            K2Ops::SetSelfTimer(F, TEXT("RunPostCheerPhases"), DurFinal);
        }, [&] {
            F.If(F.Var(TEXT("LastPlayerDrinkCount")) > 0, [&] {
                F.SelfCall(TEXT("TriggerDeferredPlayerDrinkVFX"));
            });
            F.SelfCall(TEXT("TriggerIntoxGainAnimation"));
            F.SelfCall(TEXT("RunPostCheerPhases"));
        });
        F.End();
    }

    // 19. SubmitPlayerGlassChoice(GlassIdx0, GlassIdx1) -> bSuccess
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SubmitPlayerGlassChoice"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx0"), IntT),
            FK2ParamSpec::In(TEXT("GlassIdx1"), IntT),
            FK2ParamSpec::Out(TEXT("bSuccess"), BoolT),
        });
        F.Set(TEXT("bSuccess"), false);
        F.If(F.Var(TEXT("BattlePhase")) == 5, [&] {
            NotifyCounterAction(F, C.GMClass);
            F.Local(TEXT("G0"), K2Ops::ClampInt(F, F.Param(TEXT("GlassIdx0")), F.Int(0), F.Int(2)));
            F.IfElse(F.Var(TEXT("bBreakthroughActive")), [&] {
                F.ArrSet(F.Var(TEXT("BoardGlassBroken")), F.Var(TEXT("G0")), F.Bool(true), true);
                F.Set(TEXT("PlayerPickedGlass0"), -1);
                F.Set(TEXT("PlayerPickedGlass1"), -1);
                F.Set(TEXT("bSuccess"), true);
                NotifyAV(F, C.GMClass, TEXT("BreakthroughStrike"), F.Var(TEXT("G0")), F.Int(0));
                F.IfElse(F.Var(TEXT("CheerHoldSeconds")) > 0.0f, [&] {
                    F.Local(TEXT("L_StrikeDelay"), F.Float(1.15f));
                    F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
                        FK2Val SD;
                        F.CallOn(F.Var(TEXT("OwnerGameManager")), C.GMClass, TEXT("GetSeatedBreakthroughDelay"), {
                            FK2Arg::Out(SD, TEXT("DelaySeconds")),
                        });
                        F.Set(TEXT("L_StrikeDelay"), SD);
                    });
                    F.Set(TEXT("BattlePhase"), 6);
                    K2Ops::SetSelfTimer(F, TEXT("RunBartenderSelectAndCheer"), F.Var(TEXT("L_StrikeDelay")) + 0.35f);
                }, [&] {
                    F.SelfCall(TEXT("RunBartenderSelectAndCheer"));
                });
            }, [&] {
                F.Set(TEXT("PlayerPickedGlass0"), F.Var(TEXT("G0")));
                F.IfElse(F.Var(TEXT("bTwoHandsActive")), [&] {
                    FK2Val Cl1  = K2Ops::ClampInt(F, F.Param(TEXT("GlassIdx1")), F.Int(0), F.Int(2));
                    FK2Val Next = (F.Var(TEXT("G0")) + 1) % 3;
                    F.Set(TEXT("PlayerPickedGlass1"), K2Ops::SelectInt(F, Cl1 == F.Var(TEXT("G0")), Next, Cl1));
                }, [&] {
                    F.Set(TEXT("PlayerPickedGlass1"), -1);
                });
                F.Set(TEXT("bSuccess"), true);
                NotifyAV(F, C.GMClass, TEXT("SelectGlass"), F.Var(TEXT("PlayerPickedGlass0")), F.Var(TEXT("PlayerPickedGlass1")));
                F.SelfCall(TEXT("RunBartenderSelectAndCheer"));
            });
        });
        F.End();
    }
}

} // namespace BattleCoreDetail
} // namespace DGRK2
