#include "DGRK2BattleMath.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {

namespace {

FK2Val I2F(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { V });
}
FK2Val ClampI(FK2Builder& F, const FK2Val& V, const FK2Val& Lo, const FK2Val& Hi) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { V, Lo, Hi });
}
FK2Val ClampF(FK2Builder& F, const FK2Val& V, float Lo, float Hi) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { V, F.Float(Lo), F.Float(Hi) });
}
FK2Val MaxI(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { A, B });
}
FK2Val MinI(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { A, B });
}
FK2Val SelI(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelF(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelS(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val NormPosMult(FK2Builder& F, const FK2Val& M) {
    return SelF(F, M > F.Float(0.0f), M, F.Float(1.0f));
}
FK2Val FloorF(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { V });
}
FK2Val TruncF(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FTrunc"), { V });
}
FK2Val RoundF(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { V });
}
FK2Val BoolAnd(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), { A, B });
}
FK2Val BoolOr(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { A, B });
}

} // namespace

UBlueprint* BuildBattleMathLibrary(FString& OutErr) {
    UDataTable* PlayerLevelDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_PlayerLevelStatus.DT_DGR_PlayerLevelStatus"), OutErr);
    UDataTable* GameLevelsDT  = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_GameLevels.DT_DGR_GameLevels"), OutErr);
    UDataTable* MainRuleDT    = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_MainGameRule.DT_DGR_MainGameRule"), OutErr);
    UDataTable* FlipbooksDT   = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Flipbooks.DT_DGR_Flipbooks"), OutErr);
    if (!PlayerLevelDT || !GameLevelsDT || !MainRuleDT || !FlipbooksDT) return nullptr;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BPFL_DGR_BattleMath"),
        UBlueprintFunctionLibrary::StaticClass(), Diag, BPTYPE_FunctionLibrary);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT   = FK2Emitter::PinString();
    const FEdGraphPinType NameT  = FK2Emitter::PinName();

    // 0. GetMainGameRuleConfig() -> 11 scalars from DT_DGR_MainGameRule ("Default")
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetMainGameRuleConfig"), Diag, {
            FK2ParamSpec::Out(TEXT("HardFamAlcoholMaxMultiplier"), FloatT),
            FK2ParamSpec::Out(TEXT("BaseLevel1AlcoholMax"),        IntT),
            FK2ParamSpec::Out(TEXT("EntryCostCredits"),            IntT),
            FK2ParamSpec::Out(TEXT("EntryGrantHellCoins"),         IntT),
            FK2ParamSpec::Out(TEXT("MaxHellCoins"),                IntT),
            FK2ParamSpec::Out(TEXT("FamIdleSoberDelaySec"),        FloatT),
            FK2ParamSpec::Out(TEXT("FamIdleSoberRatePctPerSec"),   FloatT),
            FK2ParamSpec::Out(TEXT("WipeCountdownSec"),            FloatT),
            FK2ParamSpec::Out(TEXT("SurrenderDelaySec"),           FloatT),
            FK2ParamSpec::Out(TEXT("RabbitSpawnChance"),           FloatT),
            FK2ParamSpec::Out(TEXT("RabbitRewardCoins"),           IntT),
        });
        F.Set(TEXT("HardFamAlcoholMaxMultiplier"), F.Float(1.5f));
        F.Set(TEXT("BaseLevel1AlcoholMax"),        F.Int(15));
        F.Set(TEXT("EntryCostCredits"),            F.Int(500));
        F.Set(TEXT("EntryGrantHellCoins"),         F.Int(100));
        F.Set(TEXT("MaxHellCoins"),                F.Int(999));
        F.Set(TEXT("FamIdleSoberDelaySec"),        F.Float(15.0f));
        F.Set(TEXT("FamIdleSoberRatePctPerSec"),   F.Float(2.0f));
        F.Set(TEXT("WipeCountdownSec"),            F.Float(10.0f));
        F.Set(TEXT("SurrenderDelaySec"),           F.Float(10.0f));
        F.Set(TEXT("RabbitSpawnChance"),           F.Float(0.3f));
        F.Set(TEXT("RabbitRewardCoins"),           F.Int(50));
        F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
            for (const TCHAR* FN : {
                TEXT("HardFamAlcoholMaxMultiplier"), TEXT("BaseLevel1AlcoholMax"), TEXT("EntryCostCredits"),
                TEXT("EntryGrantHellCoins"), TEXT("MaxHellCoins"), TEXT("FamIdleSoberDelaySec"),
                TEXT("FamIdleSoberRatePctPerSec"), TEXT("WipeCountdownSec"), TEXT("SurrenderDelaySec"),
                TEXT("RabbitSpawnChance"), TEXT("RabbitRewardCoins")
            }) {
                F.Set(FN, Row.Field(FN));
            }
        });
        F.End();
    }

    // 1. GetFamAlcoholMax(Level, Round, bHardMode) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFamAlcoholMax"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("Round"), IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),
        }, &IntT);
        F.DeclareLocal(TEXT("BaseMax"),  IntT);   F.Set(TEXT("BaseMax"),  F.Int(6));
        F.DeclareLocal(TEXT("HardMult"), FloatT); F.Set(TEXT("HardMult"), F.Float(1.5f));

        FK2Val CLvl = MaxI(F, F.Param(TEXT("Level")), F.Int(1));
        FK2Val CRnd = ClampI(F, F.Param(TEXT("Round")), F.Int(1), F.Int(3));
        F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
            F.Set(TEXT("HardMult"), Row.Field(TEXT("HardFamAlcoholMaxMultiplier")));
        });
        F.IfElse(CLvl >= F.Int(5), [&] {
            F.Set(TEXT("BaseMax"), F.Int(186) + (CLvl - F.Int(5)) * F.Int(30) + (CRnd - F.Int(1)) * F.Int(6));
        }, [&] {
            FK2Val LStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { CLvl });
            FK2Val RNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { F.Str(TEXT("DA_GameLevel_0")) + LStr });
            F.TryRow(GameLevelsDT, RNm, [&](const FK2Val& Row) {
                FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                      { Row.Field(TEXT("RoundsJSON")), F.Str(TEXT("\"FamAlcoholMax\": ")), F.Bool(false) });
                F.If(CRnd < F.ArrLen(Parts), [&] {
                    FK2Val LeftS, RightS;
                    F.Call(UKismetStringLibrary::StaticClass(), TEXT("Split"), {
                        FK2Arg::Named(TEXT("SourceString"), F.ArrGet(Parts, CRnd)),
                        FK2Arg::Named(TEXT("InStr"), F.Str(TEXT(","))),
                        FK2Arg::Out(LeftS, TEXT("LeftS")), FK2Arg::Out(RightS, TEXT("RightS")),
                    });
                    F.Set(TEXT("BaseMax"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { LeftS }));
                });
            });
        });
        FK2Val HardVal = RoundF(F, I2F(F, F.Var(TEXT("BaseMax"))) * F.Var(TEXT("HardMult")));
        F.Return(SelI(F, F.Param(TEXT("bHardMode")), HardVal, F.Var(TEXT("BaseMax"))));
        F.End();
    }

    // 2. GetRerollCostBase(Level, Round=1) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRerollCostBase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("Round"), IntT, TEXT("1")),
        }, &IntT);
        F.DeclareLocal(TEXT("Cost"), IntT); F.Set(TEXT("Cost"), F.Int(10));
        FK2Val CLvl = ClampI(F, F.Param(TEXT("Level")), F.Int(1), F.Int(5));
        FK2Val RNm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"),
                            { F.Str(TEXT("DA_GameLevel_0")) + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { CLvl }) });
        F.TryRow(GameLevelsDT, RNm, [&](const FK2Val& Row) {
            F.Set(TEXT("Cost"), Row.Field(TEXT("RerollCostBase")));
            FK2Val IsL6 = BoolOr(F, F.Param(TEXT("Level")) >= F.Int(6),
                                 BoolAnd(F, F.Param(TEXT("Level")) == F.Int(5), F.Param(TEXT("Round")) >= F.Int(11)));
            F.If(IsL6, [&] {
                FK2Val OvParts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                        { Row.Field(TEXT("RoundsJSON")), F.Str(TEXT("\"RerollCostBaseOverride\": ")), F.Bool(false) });
                F.If(F.ArrLen(OvParts) > F.Int(11), [&] {
                    FK2Val LeftS, RightS;
                    F.Call(UKismetStringLibrary::StaticClass(), TEXT("Split"), {
                        FK2Arg::Named(TEXT("SourceString"), F.ArrGet(OvParts, F.Int(11))),
                        FK2Arg::Named(TEXT("InStr"), F.Str(TEXT("}"))),
                        FK2Arg::Out(LeftS, TEXT("LeftS")), FK2Arg::Out(RightS, TEXT("RightS")),
                    });
                    FK2Val OvInt = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { LeftS });
                    F.If(OvInt > F.Int(0), [&] { F.Set(TEXT("Cost"), OvInt); });
                });
            });
        });
        F.Return(F.Var(TEXT("Cost")));
        F.End();
    }

    // 3. GetRerollCost(TurnRerolls, FreeChangeCountPerTurn, RerollCostBase, CostCoinMultiplier) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRerollCost"), Diag, {
            FK2ParamSpec::In(TEXT("TurnRerolls"), IntT),
            FK2ParamSpec::In(TEXT("FreeChangeCountPerTurn"), IntT),
            FK2ParamSpec::In(TEXT("RerollCostBase"), IntT),
            FK2ParamSpec::In(TEXT("CostCoinMultiplier"), FloatT),
        }, &IntT);
        FK2Val Paid = MaxI(F, F.Param(TEXT("TurnRerolls")) - MaxI(F, F.Param(TEXT("FreeChangeCountPerTurn")), F.Int(0)), F.Int(0));
        FK2Val Raw  = Paid * MaxI(F, F.Param(TEXT("RerollCostBase")), F.Int(0));
        F.Return(MaxI(F, FloorF(F, I2F(F, Raw) * NormPosMult(F, F.Param(TEXT("CostCoinMultiplier")))), F.Int(0)));
        F.End();
    }

    // 4. ApplyCoinGainedMultiplier(BaseCoins, Mult1, Mult2) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyCoinGainedMultiplier"), Diag, {
            FK2ParamSpec::In(TEXT("BaseCoins"), IntT),
            FK2ParamSpec::In(TEXT("Mult1"), FloatT),
            FK2ParamSpec::In(TEXT("Mult2"), FloatT),
        }, &IntT);
        FK2Val Prod = I2F(F, F.Param(TEXT("BaseCoins"))) * NormPosMult(F, F.Param(TEXT("Mult1"))) * NormPosMult(F, F.Param(TEXT("Mult2")));
        F.Return(SelI(F, F.Param(TEXT("BaseCoins")) > F.Int(0), MaxI(F, FloorF(F, Prod), F.Int(0)), F.Int(0)));
        F.End();
    }

    // 5. CalcDrinkDeckBonus(Alc0, Alc1, Alc2, SpecialCount, CoinMult1, CoinMult2) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcDrinkDeckBonus"), Diag, {
            FK2ParamSpec::In(TEXT("Alc0"), IntT), FK2ParamSpec::In(TEXT("Alc1"), IntT), FK2ParamSpec::In(TEXT("Alc2"), IntT),
            FK2ParamSpec::In(TEXT("SpecialCount"), IntT),
            FK2ParamSpec::In(TEXT("CoinMult1"), FloatT), FK2ParamSpec::In(TEXT("CoinMult2"), FloatT),
        }, &IntT);
        FK2Val A0 = F.Param(TEXT("Alc0")), A1 = F.Param(TEXT("Alc1")), A2 = F.Param(TEXT("Alc2"));
        FK2Val Base = A0 + A1 + A2 + MaxI(F, F.Param(TEXT("SpecialCount")), F.Int(0)) * F.Int(5);
        FK2Val Eq01 = (A0 == A1), Eq12 = (A1 == A2), Eq02 = (A0 == A2);
        FK2Val Same3 = BoolAnd(F, Eq01, Eq12);
        FK2Val Same2 = BoolOr(F, BoolOr(F, Eq01, Eq12), Eq02);
        FK2Val After2 = SelI(F, Same2, TruncF(F, I2F(F, Base) * F.Float(1.5f)), Base);
        FK2Val After3 = MaxI(F, SelI(F, Same3, Base * F.Int(2), After2), F.Int(0));
        FK2Val FinalF = I2F(F, After3) * NormPosMult(F, F.Param(TEXT("CoinMult1"))) * NormPosMult(F, F.Param(TEXT("CoinMult2")));
        F.Return(MaxI(F, FloorF(F, FinalF), F.Int(0)));
        F.End();
    }

    // 6. CalcVictoryCoinReward -> (Reward, OverkillExcess, bIsFamOverkill)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcVictoryCoinReward"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerCurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"),    IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"),        IntT),
            FK2ParamSpec::In(TEXT("bPlayerIsBust"),        BoolT),
            FK2ParamSpec::In(TEXT("CoinMult1"),            FloatT),
            FK2ParamSpec::In(TEXT("CoinMult2"),            FloatT),
            FK2ParamSpec::Out(TEXT("Reward"),              IntT),
            FK2ParamSpec::Out(TEXT("OverkillExcess"),      IntT),
            FK2ParamSpec::Out(TEXT("bIsFamOverkill"),      BoolT),
        });
        FK2Val Excess = MaxI(F, F.Param(TEXT("FamCurrentAlcohol")) - F.Param(TEXT("FamAlcoholMax")), F.Int(0));
        FK2Val IsOK   = BoolAnd(F, Excess >= F.Int(10), !F.Param(TEXT("bPlayerIsBust")));
        FK2Val Base   = MaxI(F, (F.Param(TEXT("PlayerCurrentAlcohol")) + F.Param(TEXT("FamCurrentAlcohol"))) * F.Int(2) +
                             SelI(F, IsOK, Excess * F.Int(5), F.Int(0)), F.Int(0));
        FK2Val Prod   = I2F(F, Base) * NormPosMult(F, F.Param(TEXT("CoinMult1"))) * NormPosMult(F, F.Param(TEXT("CoinMult2")));
        F.Set(TEXT("Reward"),         MaxI(F, FloorF(F, Prod), F.Int(0)));
        F.Set(TEXT("OverkillExcess"), Excess);
        F.Set(TEXT("bIsFamOverkill"), IsOK);
        F.End();
    }

    // 7. GetFamRuleChangeCost(BaseChangeCost, CostCoinMultiplier) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFamRuleChangeCost"), Diag, {
            FK2ParamSpec::In(TEXT("BaseChangeCost"), IntT),
            FK2ParamSpec::In(TEXT("CostCoinMultiplier"), FloatT),
        }, &IntT);
        FK2Val Prod = I2F(F, MaxI(F, F.Param(TEXT("BaseChangeCost")), F.Int(0))) * NormPosMult(F, F.Param(TEXT("CostCoinMultiplier")));
        F.Return(MaxI(F, FloorF(F, Prod), F.Int(0)));
        F.End();
    }

    // 8. GetRandomPairBaseChangeCost(CostA, CostB) -> int (70% of sum)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRandomPairBaseChangeCost"), Diag, {
            FK2ParamSpec::In(TEXT("CostA"), IntT),
            FK2ParamSpec::In(TEXT("CostB"), IntT),
        }, &IntT);
        FK2Val Sum = MaxI(F, F.Param(TEXT("CostA")), F.Int(0)) + MaxI(F, F.Param(TEXT("CostB")), F.Int(0));
        F.Return(MaxI(F, FloorF(F, I2F(F, Sum) * F.Float(0.7f)), F.Int(0)));
        F.End();
    }

    // 9. GetTrickUseCoinCost(bTaxActive, CostCoinMultiplier) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetTrickUseCoinCost"), Diag, {
            FK2ParamSpec::In(TEXT("bTaxActive"), BoolT),
            FK2ParamSpec::In(TEXT("CostCoinMultiplier"), FloatT),
        }, &IntT);
        FK2Val Safe = MaxI(F, FloorF(F, NormPosMult(F, F.Param(TEXT("CostCoinMultiplier"))) * F.Float(100.0f)), F.Int(0));
        F.Return(SelI(F, F.Param(TEXT("bTaxActive")), Safe, F.Int(0)));
        F.End();
    }

    // 10. CalcBaseDrinkRate(UnlockedSpecialCount, bIgnoreBaseDrinkMinRate) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcBaseDrinkRate"), Diag, {
            FK2ParamSpec::In(TEXT("UnlockedSpecialCount"), IntT),
            FK2ParamSpec::In(TEXT("bIgnoreBaseDrinkMinRate"), BoolT),
        }, &IntT);
        FK2Val Raw = F.Int(100) - MaxI(F, F.Param(TEXT("UnlockedSpecialCount")), F.Int(0)) * F.Int(10);
        FK2Val MinR = SelI(F, F.Param(TEXT("bIgnoreBaseDrinkMinRate")), F.Int(0), F.Int(60));
        F.Return(ClampI(F, Raw, MinR, F.Int(100)));
        F.End();
    }

    // 11. CalcHandCountDrawWeight(BaseWeight, HandCountDrawDecay, CopiesInHand) -> float
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcHandCountDrawWeight"), Diag, {
            FK2ParamSpec::In(TEXT("BaseWeight"), FloatT),
            FK2ParamSpec::In(TEXT("HandCountDrawDecay"), FloatT),
            FK2ParamSpec::In(TEXT("CopiesInHand"), IntT),
        }, &FloatT);
        FK2Val Pow = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), {
            FK2Arg::Named(TEXT("Base"), ClampF(F, F.Param(TEXT("HandCountDrawDecay")), 0.01f, 1.0f)),
            FK2Arg::Named(TEXT("Exp"),  I2F(F, MaxI(F, F.Param(TEXT("CopiesInHand")), F.Int(0)))),
        });
        F.Return(F.Param(TEXT("BaseWeight")) * Pow);
        F.End();
    }

    // 12. CalcEffectiveRequiredAlcohol -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcEffectiveRequiredAlcohol"), Diag, {
            FK2ParamSpec::In(TEXT("BaseReq"), IntT),
            FK2ParamSpec::In(TEXT("Mult"), FloatT),
            FK2ParamSpec::In(TEXT("bOffsetFromAlcoholMax"), BoolT),
            FK2ParamSpec::In(TEXT("PlayerAlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("bBrainFogActive"), BoolT),
            FK2ParamSpec::In(TEXT("SoulOffset"), IntT),
        }, &IntT);
        FK2Val RawBase = SelI(F, F.Param(TEXT("bOffsetFromAlcoholMax")),
                              F.Param(TEXT("PlayerAlcoholMax")) + F.Param(TEXT("BaseReq")), F.Param(TEXT("BaseReq")));
        FK2Val Scaled  = RoundF(F, I2F(F, MaxI(F, RawBase, F.Int(0))) * F.Param(TEXT("Mult")));
        FK2Val FogAdd  = SelI(F, F.Param(TEXT("bBrainFogActive")), F.Int(20), F.Int(0));
        F.Return(MaxI(F, Scaled + FogAdd + F.Param(TEXT("SoulOffset")), F.Int(0)));
        F.End();
    }

    // 13. CalcGlassAlcoholDelta -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcGlassAlcoholDelta"), Diag, {
            FK2ParamSpec::In(TEXT("BaseAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("GlassMult"), FloatT),
            FK2ParamSpec::In(TEXT("bIgnorePerGlassEffects"), BoolT),
            FK2ParamSpec::In(TEXT("DemonLiverOffset"), IntT),
            FK2ParamSpec::In(TEXT("HeavyIntoxOffset"), IntT),
        }, &IntT);
        FK2Val S1 = ClampI(F, TruncF(F, I2F(F, F.Param(TEXT("BaseAlcohol"))) * F.Param(TEXT("GlassMult"))), F.Int(-99), F.Int(99));
        FK2Val DL = MinI(F, F.Param(TEXT("DemonLiverOffset")), F.Int(0));
        FK2Val HI = MaxI(F, F.Param(TEXT("HeavyIntoxOffset")), F.Int(0));
        FK2Val Norm = MaxI(F, ClampI(F, ClampI(F, S1 + DL, F.Int(-99), F.Int(99)) + HI, F.Int(-99), F.Int(99)), F.Int(0));
        FK2Val Water = ClampI(F, S1 + HI, F.Int(-99), F.Int(99));
        F.Return(SelI(F, F.Param(TEXT("bIgnorePerGlassEffects")), Water, Norm));
        F.End();
    }

    // 14. CalcTurnAlcoholDeltas -> (OutPlayerDelta, OutFamDelta)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcTurnAlcoholDeltas"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerRawTotal"),     IntT),
            FK2ParamSpec::In(TEXT("FamRawTotal"),        IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"),  IntT),
            FK2ParamSpec::In(TEXT("bTwoHandsHalfProc"),  BoolT),
            FK2ParamSpec::In(TEXT("bPukeyKissActive"),   BoolT),
            FK2ParamSpec::In(TEXT("bDemonDecreeActive"), BoolT),
            FK2ParamSpec::Out(TEXT("OutPlayerDelta"),    IntT),
            FK2ParamSpec::Out(TEXT("OutFamDelta"),       IntT),
        });
        FK2Val PAfter2H = SelI(F, F.Param(TEXT("bTwoHandsHalfProc")),
                               TruncF(F, I2F(F, F.Param(TEXT("PlayerRawTotal"))) * F.Float(0.5f)), F.Param(TEXT("PlayerRawTotal")));
        FK2Val KissTr = SelI(F, F.Param(TEXT("bPukeyKissActive")), MaxI(F, PAfter2H, F.Int(0)), F.Int(0));
        FK2Val OutP   = SelI(F, F.Param(TEXT("bPukeyKissActive")), F.Int(0), PAfter2H);

        FK2Val FRaw = F.Param(TEXT("FamRawTotal"));
        FK2Val NegMinFC = MinI(F, FRaw, MaxI(F, F.Param(TEXT("FamCurrentAlcohol")), F.Int(0))) * F.Int(-1);
        FK2Val NegClmp  = ClampI(F, FRaw * F.Int(-1), F.Int(-99), F.Int(99));
        FK2Val FInv     = SelI(F, FRaw > F.Int(0), NegMinFC, NegClmp);
        FK2Val FamOwn   = SelI(F, F.Param(TEXT("bDemonDecreeActive")), FInv, FRaw);
        F.Set(TEXT("OutPlayerDelta"), OutP);
        F.Set(TEXT("OutFamDelta"),    FamOwn + KissTr);
        F.End();
    }

    // 15. ApplyAlcoholDelta(CurrentAlcohol, Delta) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyAlcoholDelta"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("Delta"), IntT),
        }, &IntT);
        F.Return(MaxI(F, F.Param(TEXT("CurrentAlcohol")) + F.Param(TEXT("Delta")), F.Int(0)));
        F.End();
    }

    // 16. AddFamRuleGauge(CurrentGauge, CurrentOverflow, Amount) -> (NewGauge, NewOverflow, bTriggered)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AddFamRuleGauge"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentGauge"), IntT),
            FK2ParamSpec::In(TEXT("CurrentOverflow"), IntT),
            FK2ParamSpec::In(TEXT("Amount"), IntT),
            FK2ParamSpec::Out(TEXT("NewGauge"), IntT),
            FK2ParamSpec::Out(TEXT("NewOverflow"), IntT),
            FK2ParamSpec::Out(TEXT("bTriggered"), BoolT),
        });
        FK2Val Tot = MaxI(F, F.Param(TEXT("CurrentGauge")), F.Int(0)) +
                     MaxI(F, F.Param(TEXT("CurrentOverflow")), F.Int(0)) +
                     MaxI(F, F.Param(TEXT("Amount")), F.Int(0));
        FK2Val NG = MinI(F, Tot, F.Int(3));
        F.Set(TEXT("NewGauge"),    NG);
        F.Set(TEXT("NewOverflow"), MaxI(F, Tot - F.Int(3), F.Int(0)));
        F.Set(TEXT("bTriggered"),  NG >= F.Int(3));
        F.End();
    }

    // 17. ConsumeFamRuleGaugeTrigger(CurrentOverflow) -> (NewGauge, NewOverflow)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ConsumeFamRuleGaugeTrigger"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentOverflow"), IntT),
            FK2ParamSpec::Out(TEXT("NewGauge"), IntT),
            FK2ParamSpec::Out(TEXT("NewOverflow"), IntT),
        });
        FK2Val SO = MaxI(F, F.Param(TEXT("CurrentOverflow")), F.Int(0));
        F.Set(TEXT("NewGauge"),    MinI(F, SO, F.Int(3)));
        F.Set(TEXT("NewOverflow"), MaxI(F, SO - F.Int(3), F.Int(0)));
        F.End();
    }

    // 18. CalcLiverLevelFromXP(TotalXP, bHardMode) -> (Level, AlcoholMax, TrickCount, HandLimit, LP, SoulCapacity, XPToNextLevel)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcLiverLevelFromXP"), Diag, {
            FK2ParamSpec::In(TEXT("TotalXP"),        IntT),
            FK2ParamSpec::In(TEXT("bHardMode"),      BoolT),
            FK2ParamSpec::Out(TEXT("Level"),         IntT),
            FK2ParamSpec::Out(TEXT("AlcoholMax"),    IntT),
            FK2ParamSpec::Out(TEXT("TrickCount"),    IntT),
            FK2ParamSpec::Out(TEXT("HandLimit"),     IntT),
            FK2ParamSpec::Out(TEXT("LP"),            IntT),
            FK2ParamSpec::Out(TEXT("SoulCapacity"),  IntT),
            FK2ParamSpec::Out(TEXT("XPToNextLevel"), IntT),
        });
        F.Set(TEXT("Level"), F.Int(1)); F.Set(TEXT("AlcoholMax"), F.Int(15));
        F.Set(TEXT("TrickCount"), F.Int(0)); F.Set(TEXT("HandLimit"), F.Int(2));
        F.Set(TEXT("LP"), F.Int(0)); F.Set(TEXT("SoulCapacity"), F.Int(3));
        F.Set(TEXT("XPToNextLevel"), F.Int(0));
        F.DeclareLocal(TEXT("SafeXP"), IntT); F.Set(TEXT("SafeXP"), MaxI(F, F.Param(TEXT("TotalXP")), F.Int(0)));
        F.DeclareLocal(TEXT("CumXP"),  IntT); F.Set(TEXT("CumXP"),  F.Int(0));

        F.ForRange(F.Int(1), F.Int(21), [&](const FK2Val& Idx) {
            FK2Val Pref = SelS(F, Idx < F.Int(10), F.Str(TEXT("Level_0")), F.Str(TEXT("Level_")));
            FK2Val RNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"),
                                 { Pref + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Idx }) });
            F.TryRow(PlayerLevelDT, RNm, [&](const FK2Val& Row) {
                FK2Val Req = SelI(F, F.Param(TEXT("bHardMode")), Row.Field(TEXT("XPToThisLevelHard")), Row.Field(TEXT("XPToThisLevel")));
                F.Set(TEXT("CumXP"), F.Var(TEXT("CumXP")) + Req);
                F.IfElse(F.Var(TEXT("SafeXP")) >= F.Var(TEXT("CumXP")), [&] {
                    F.Set(TEXT("Level"),        Idx);
                    F.Set(TEXT("AlcoholMax"),   Row.Field(TEXT("AlcoholMax")));
                    F.Set(TEXT("TrickCount"),   Row.Field(TEXT("TrickCount")));
                    F.Set(TEXT("HandLimit"),    Row.Field(TEXT("HandLimit")));
                    F.Set(TEXT("LP"),           Row.Field(TEXT("LP")));
                    F.Set(TEXT("SoulCapacity"), Row.Field(TEXT("SoulCapacity")));
                }, [&] {
                    F.Set(TEXT("XPToNextLevel"), F.Var(TEXT("CumXP")) - F.Var(TEXT("SafeXP")));
                    F.Break();
                });
            });
        });
        F.End();
    }

    // 18b. CalcLiverXPProgress(TotalXP, bHardMode) -> (Level, CurInLevelXP, ReqForNextXP, Progress01, AlcoholMax, TrickCount, HandLimit, MaxLP, SoulCapacity)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcLiverXPProgress"), Diag, {
            FK2ParamSpec::In(TEXT("TotalXP"),       IntT),
            FK2ParamSpec::In(TEXT("bHardMode"),     BoolT),
            FK2ParamSpec::Out(TEXT("Level"),        IntT),
            FK2ParamSpec::Out(TEXT("CurInLevelXP"), IntT),
            FK2ParamSpec::Out(TEXT("ReqForNextXP"), IntT),
            FK2ParamSpec::Out(TEXT("Progress01"),   FloatT),
            FK2ParamSpec::Out(TEXT("AlcoholMax"),   IntT),
            FK2ParamSpec::Out(TEXT("TrickCount"),   IntT),
            FK2ParamSpec::Out(TEXT("HandLimit"),    IntT),
            FK2ParamSpec::Out(TEXT("MaxLP"),        IntT),
            FK2ParamSpec::Out(TEXT("SoulCapacity"), IntT),
        });
        F.Set(TEXT("Level"), F.Int(1)); F.Set(TEXT("CurInLevelXP"), F.Int(0)); F.Set(TEXT("ReqForNextXP"), F.Int(0));
        F.Set(TEXT("AlcoholMax"), F.Int(15)); F.Set(TEXT("TrickCount"), F.Int(0)); F.Set(TEXT("HandLimit"), F.Int(2));
        F.Set(TEXT("MaxLP"), F.Int(0)); F.Set(TEXT("SoulCapacity"), F.Int(3));
        F.DeclareLocal(TEXT("SafeXP"),  IntT); F.Set(TEXT("SafeXP"),  MaxI(F, F.Param(TEXT("TotalXP")), F.Int(0)));
        F.DeclareLocal(TEXT("PrevCum"), IntT); F.Set(TEXT("PrevCum"), F.Int(0));
        F.DeclareLocal(TEXT("CumXP"),   IntT); F.Set(TEXT("CumXP"),   F.Int(0));

        F.ForRange(F.Int(1), F.Int(21), [&](const FK2Val& Idx) {
            FK2Val Pref = SelS(F, Idx < F.Int(10), F.Str(TEXT("Level_0")), F.Str(TEXT("Level_")));
            FK2Val RNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"),
                                 { Pref + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Idx }) });
            F.TryRow(PlayerLevelDT, RNm, [&](const FK2Val& Row) {
                FK2Val Req = SelI(F, F.Param(TEXT("bHardMode")), Row.Field(TEXT("XPToThisLevelHard")), Row.Field(TEXT("XPToThisLevel")));
                F.Set(TEXT("PrevCum"), F.Var(TEXT("CumXP")));
                F.Set(TEXT("CumXP"),   F.Var(TEXT("CumXP")) + Req);
                F.IfElse(F.Var(TEXT("SafeXP")) >= F.Var(TEXT("CumXP")), [&] {
                    F.Set(TEXT("Level"),        Idx);
                    F.Set(TEXT("AlcoholMax"),   Row.Field(TEXT("AlcoholMax")));
                    F.Set(TEXT("TrickCount"),   Row.Field(TEXT("TrickCount")));
                    F.Set(TEXT("HandLimit"),    Row.Field(TEXT("HandLimit")));
                    F.Set(TEXT("MaxLP"),        Row.Field(TEXT("LP")));
                    F.Set(TEXT("SoulCapacity"), Row.Field(TEXT("SoulCapacity")));
                }, [&] {
                    F.Set(TEXT("CurInLevelXP"), MaxI(F, F.Var(TEXT("SafeXP")) - F.Var(TEXT("PrevCum")), F.Int(0)));
                    F.Set(TEXT("ReqForNextXP"), Req);
                    F.Break();
                });
            });
        });
        FK2Val SafeReq = MaxI(F, F.Var(TEXT("ReqForNextXP")), F.Int(1));
        FK2Val Pct = ClampF(F, I2F(F, F.Var(TEXT("CurInLevelXP"))) / I2F(F, SafeReq), 0.0f, 1.0f);
        F.Set(TEXT("Progress01"), SelF(F, F.Var(TEXT("ReqForNextXP")) <= F.Int(0), F.Float(1.0f), Pct));
        F.End();
    }

    // 19. SelectGlassBartenderAI -> SelectedIndex: int (1-to-1 DA_Fam_SelectGrassAlgorithm)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SelectGlassBartenderAI"), Diag, {
            FK2ParamSpec::In(TEXT("Alc0"), IntT), FK2ParamSpec::In(TEXT("Alc1"), IntT), FK2ParamSpec::In(TEXT("Alc2"), IntT),
            FK2ParamSpec::In(TEXT("bOpen0"), BoolT), FK2ParamSpec::In(TEXT("bOpen1"), BoolT), FK2ParamSpec::In(TEXT("bOpen2"), BoolT),
            FK2ParamSpec::In(TEXT("PlayerPickedIdx0"),     IntT),
            FK2ParamSpec::In(TEXT("PlayerPickedIdx1"),     IntT),
            FK2ParamSpec::In(TEXT("BartenderPlacedIdx"),   IntT),
            FK2ParamSpec::In(TEXT("PlayerCurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"),    IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"),        IntT),
            FK2ParamSpec::In(TEXT("Roll50"),               FloatT),
            FK2ParamSpec::In(TEXT("RollFallback"),         FloatT),
        }, &IntT, TEXT("SelectedIndex"));

        auto IsAv = [&](int32 Idx) {
            return BoolAnd(F, F.Param(TEXT("PlayerPickedIdx0")) != F.Int(Idx), F.Param(TEXT("PlayerPickedIdx1")) != F.Int(Idx));
        };
        FK2Val Av0 = IsAv(0), Av1 = IsAv(1), Av2 = IsAv(2);
        auto PickUniform = [&](const FK2Val& U0, const FK2Val& U1, const FK2Val& U2) {
            FK2Val C0 = SelI(F, U0, F.Int(1), F.Int(0));
            FK2Val C1 = SelI(F, U1, F.Int(1), F.Int(0));
            FK2Val C2 = SelI(F, U2, F.Int(1), F.Int(0));
            FK2Val Cnt = C0 + C1 + C2;
            FK2Val Rank = FloorF(F, ClampF(F, F.Param(TEXT("RollFallback")), 0.0f, 0.9999f) * I2F(F, Cnt));
            FK2Val Fb = SelI(F, U2, F.Int(2), SelI(F, U1, F.Int(1), SelI(F, U0, F.Int(0), F.Int(-1))));
            FK2Val R1 = SelI(F, BoolAnd(F, U1, Rank == C0), F.Int(1), Fb);
            return SelI(F, BoolAnd(F, U0, Rank == F.Int(0)), F.Int(0), R1);
        };
        FK2Val UniAll = PickUniform(Av0, Av1, Av2);
        FK2Val UniNoC = SelI(F, BoolOr(F, Av0, Av2), PickUniform(Av0, F.Bool(false), Av2), UniAll);
        FK2Val AnyOpen = BoolOr(F, BoolOr(F, F.Param(TEXT("bOpen0")), F.Param(TEXT("bOpen1"))), F.Param(TEXT("bOpen2")));
        FK2Val BIdx = F.Param(TEXT("BartenderPlacedIdx"));
        FK2Val BDeg = SelI(F, BIdx == F.Int(0), F.Param(TEXT("Alc0")),
                           SelI(F, BIdx == F.Int(1), F.Param(TEXT("Alc1")),
                                SelI(F, BIdx == F.Int(2), F.Param(TEXT("Alc2")), F.Int(-1))));

        FK2Val FCur = F.Param(TEXT("FamCurrentAlcohol")), FMax = F.Param(TEXT("FamAlcoholMax"));
        FK2Val NearLim = BoolOr(F, (FMax - FCur) < F.Int(5),
                                BoolAnd(F, FMax > F.Int(0), (I2F(F, FCur) / I2F(F, MaxI(F, FMax, F.Int(1)))) > F.Float(0.8f)));

        FK2Val A1 = F.Param(TEXT("Alc1"));
        FK2Val CondB1 = BoolAnd(F, BoolAnd(F, Av1, A1 <= F.Int(1)),
                                BoolOr(F, BoolOr(F, F.Param(TEXT("Roll50")) < F.Float(0.5f), F.Param(TEXT("PlayerCurrentAlcohol")) <= F.Int(3)), NearLim));
        FK2Val CondB2 = BoolAnd(F, BoolAnd(F, Av1, BDeg >= F.Int(0)),
                                BoolAnd(F, A1 < BDeg, (FCur + A1) <= FMax));
        FK2Val CondB3 = BoolAnd(F, Av1, (FCur + A1) > FMax);

        FK2Val Res = SelI(F, AnyOpen,
                          SelI(F, CondB1, F.Int(1), SelI(F, CondB2, F.Int(1), SelI(F, CondB3, UniNoC, UniAll))),
                          UniAll);
        F.Return(Res);
        F.End();
    }

    // 20. GetFlipbookMetadata(FlipbookRowName) -> (bFound, AtlasTexture, Cols, Rows, FrameCount, FPS)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFlipbookMetadata"), Diag, {
            FK2ParamSpec::In(TEXT("FlipbookRowName"), NameT),
            FK2ParamSpec::Out(TEXT("bFound"),       BoolT),
            FK2ParamSpec::Out(TEXT("AtlasTexture"), StrT),
            FK2ParamSpec::Out(TEXT("Cols"),         IntT),
            FK2ParamSpec::Out(TEXT("Rows"),         IntT),
            FK2ParamSpec::Out(TEXT("FrameCount"),   IntT),
            FK2ParamSpec::Out(TEXT("FPS"),          FloatT),
        });
        F.Set(TEXT("bFound"), F.Bool(false)); F.Set(TEXT("AtlasTexture"), F.Str(TEXT("")));
        F.Set(TEXT("Cols"), F.Int(1)); F.Set(TEXT("Rows"), F.Int(1));
        F.Set(TEXT("FrameCount"), F.Int(1)); F.Set(TEXT("FPS"), F.Float(15.0f));
        F.TryRow(FlipbooksDT, F.Param(TEXT("FlipbookRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"),       F.Bool(true));
            F.Set(TEXT("AtlasTexture"), Row.Field(TEXT("AtlasTexture")));
            F.Set(TEXT("Cols"),         Row.Field(TEXT("Cols")));
            F.Set(TEXT("Rows"),         Row.Field(TEXT("Rows")));
            F.Set(TEXT("FrameCount"),   Row.Field(TEXT("FrameCount")));
            F.Set(TEXT("FPS"),          Row.Field(TEXT("FPS")));
        });
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
