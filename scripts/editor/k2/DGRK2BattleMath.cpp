#include "DGRK2BattleMath.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {
namespace {

FK2Val NormalizePositiveMult(FK2Builder& F, const FK2Val& Mult) {
    return K2Ops::SelectFloat(F, Mult > 0.0f, Mult, F.Float(1.0f));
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
        F.Set(TEXT("HardFamAlcoholMaxMultiplier"), 1.5f);
        F.Set(TEXT("BaseLevel1AlcoholMax"),        15);
        F.Set(TEXT("EntryCostCredits"),            500);
        F.Set(TEXT("EntryGrantHellCoins"),         100);
        F.Set(TEXT("MaxHellCoins"),                999);
        F.Set(TEXT("FamIdleSoberDelaySec"),        15.0f);
        F.Set(TEXT("FamIdleSoberRatePctPerSec"),   2.0f);
        F.Set(TEXT("WipeCountdownSec"),            10.0f);
        F.Set(TEXT("SurrenderDelaySec"),           10.0f);
        F.Set(TEXT("RabbitSpawnChance"),           0.3f);
        F.Set(TEXT("RabbitRewardCoins"),           50);
        F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
            for (const TCHAR* FieldName : {
                TEXT("HardFamAlcoholMaxMultiplier"), TEXT("BaseLevel1AlcoholMax"), TEXT("EntryCostCredits"),
                TEXT("EntryGrantHellCoins"), TEXT("MaxHellCoins"), TEXT("FamIdleSoberDelaySec"),
                TEXT("FamIdleSoberRatePctPerSec"), TEXT("WipeCountdownSec"), TEXT("SurrenderDelaySec"),
                TEXT("RabbitSpawnChance"), TEXT("RabbitRewardCoins")
            }) {
                F.Set(FieldName, Row.Field(FieldName));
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
        F.Local(TEXT("BaseMax"),  F.Int(6));
        F.Local(TEXT("HardMult"), F.Float(1.5f));

        FK2Val ClampedLevel = K2Ops::MaxInt(F, F.Param(TEXT("Level")), F.Int(1));
        FK2Val ClampedRound = K2Ops::ClampInt(F, F.Param(TEXT("Round")), F.Int(1), F.Int(3));
        F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
            F.Set(TEXT("HardMult"), Row.Field(TEXT("HardFamAlcoholMaxMultiplier")));
        });
        F.IfElse(ClampedLevel >= 5, [&] {
            F.Set(TEXT("BaseMax"), ((ClampedLevel - 5) * 30) + ((ClampedRound - 1) * 6) + 186);
        }, [&] {
            FK2Val RowName = K2Ops::StringToName(F, F.Str(TEXT("DA_GameLevel_0")) + K2Ops::IntToString(F, ClampedLevel));
            F.TryRow(GameLevelsDT, RowName, [&](const FK2Val& Row) {
                FK2Val Parts = K2Ops::ParseIntoArray(F, Row.Field(TEXT("RoundsJSON")), TEXT("\"FamAlcoholMax\": "), false);
                F.If(ClampedRound < F.ArrLen(Parts), [&] {
                    FK2Val LeftS, RightS;
                    K2Ops::StringSplit(F, F.ArrGet(Parts, ClampedRound), TEXT(","), LeftS, RightS);
                    F.Set(TEXT("BaseMax"), K2Ops::StringToInt(F, LeftS));
                });
            });
        });
        FK2Val HardVal = K2Ops::RoundFloat(F, K2Ops::IntToFloat(F, F.Var(TEXT("BaseMax"))) * F.Var(TEXT("HardMult")));
        F.Return(K2Ops::SelectInt(F, F.Param(TEXT("bHardMode")), HardVal, F.Var(TEXT("BaseMax"))));
        F.End();
    }

    // 2. GetRerollCostBase(Level, Round=1) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRerollCostBase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("Round"), IntT, TEXT("1")),
        }, &IntT);
        F.Local(TEXT("Cost"), F.Int(10));
        FK2Val ClampedLevel = K2Ops::ClampInt(F, F.Param(TEXT("Level")), F.Int(1), F.Int(5));
        FK2Val RowName = K2Ops::StringToName(F, F.Str(TEXT("DA_GameLevel_0")) + K2Ops::IntToString(F, ClampedLevel));
        F.TryRow(GameLevelsDT, RowName, [&](const FK2Val& Row) {
            F.Set(TEXT("Cost"), Row.Field(TEXT("RerollCostBase")));
            FK2Val IsLateStage = F.BoolOr(
                F.Param(TEXT("Level")) >= 6,
                F.BoolAnd(F.Param(TEXT("Level")) == 5, F.Param(TEXT("Round")) >= 11));
            F.If(IsLateStage, [&] {
                FK2Val OvParts = K2Ops::ParseIntoArray(F, Row.Field(TEXT("RoundsJSON")), TEXT("\"RerollCostBaseOverride\": "), false);
                F.If(F.ArrLen(OvParts) > 11, [&] {
                    FK2Val LeftS, RightS;
                    K2Ops::StringSplit(F, F.ArrGet(OvParts, 11), TEXT("}"), LeftS, RightS);
                    FK2Val OverrideCost = K2Ops::StringToInt(F, LeftS);
                    F.If(OverrideCost > 0, [&] { F.Set(TEXT("Cost"), OverrideCost); });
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
        FK2Val Paid = K2Ops::MaxInt(F, F.Param(TEXT("TurnRerolls")) - K2Ops::MaxInt(F, F.Param(TEXT("FreeChangeCountPerTurn")), F.Int(0)), F.Int(0));
        FK2Val Raw  = Paid * K2Ops::MaxInt(F, F.Param(TEXT("RerollCostBase")), F.Int(0));
        FK2Val Scaled = K2Ops::FloorFloat(F, K2Ops::IntToFloat(F, Raw) * NormalizePositiveMult(F, F.Param(TEXT("CostCoinMultiplier"))));
        F.Return(K2Ops::MaxInt(F, Scaled, F.Int(0)));
        F.End();
    }

    // 4. ApplyCoinGainedMultiplier(BaseCoins, Mult1, Mult2) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyCoinGainedMultiplier"), Diag, {
            FK2ParamSpec::In(TEXT("BaseCoins"), IntT),
            FK2ParamSpec::In(TEXT("Mult1"), FloatT),
            FK2ParamSpec::In(TEXT("Mult2"), FloatT),
        }, &IntT);
        FK2Val Prod = K2Ops::IntToFloat(F, F.Param(TEXT("BaseCoins")))
                    * NormalizePositiveMult(F, F.Param(TEXT("Mult1")))
                    * NormalizePositiveMult(F, F.Param(TEXT("Mult2")));
        F.Return(K2Ops::SelectInt(F, F.Param(TEXT("BaseCoins")) > 0,
            K2Ops::MaxInt(F, K2Ops::FloorFloat(F, Prod), F.Int(0)), F.Int(0)));
        F.End();
    }

    // 5. CalcDrinkDeckBonus(Alc0, Alc1, Alc2, SpecialCount, CoinMult1, CoinMult2) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcDrinkDeckBonus"), Diag, {
            FK2ParamSpec::In(TEXT("Alc0"), IntT),
            FK2ParamSpec::In(TEXT("Alc1"), IntT),
            FK2ParamSpec::In(TEXT("Alc2"), IntT),
            FK2ParamSpec::In(TEXT("SpecialCount"), IntT),
            FK2ParamSpec::In(TEXT("CoinMult1"), FloatT),
            FK2ParamSpec::In(TEXT("CoinMult2"), FloatT),
        }, &IntT);
        FK2Val A0 = F.Param(TEXT("Alc0"));
        FK2Val A1 = F.Param(TEXT("Alc1"));
        FK2Val A2 = F.Param(TEXT("Alc2"));
        FK2Val Base = A0 + A1 + A2 + (K2Ops::MaxInt(F, F.Param(TEXT("SpecialCount")), F.Int(0)) * 5);
        FK2Val Eq01 = (A0 == A1);
        FK2Val Eq12 = (A1 == A2);
        FK2Val Eq02 = (A0 == A2);
        FK2Val Same3 = F.BoolAnd(Eq01, Eq12);
        FK2Val Same2 = F.BoolOr(F.BoolOr(Eq01, Eq12), Eq02);
        FK2Val After2 = K2Ops::SelectInt(F, Same2, K2Ops::TruncFloat(F, K2Ops::IntToFloat(F, Base) * 1.5f), Base);
        FK2Val After3 = K2Ops::MaxInt(F, K2Ops::SelectInt(F, Same3, Base * 2, After2), F.Int(0));
        FK2Val FinalF = K2Ops::IntToFloat(F, After3)
                      * NormalizePositiveMult(F, F.Param(TEXT("CoinMult1")))
                      * NormalizePositiveMult(F, F.Param(TEXT("CoinMult2")));
        F.Return(K2Ops::MaxInt(F, K2Ops::FloorFloat(F, FinalF), F.Int(0)));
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
        FK2Val Excess = K2Ops::MaxInt(F, F.Param(TEXT("FamCurrentAlcohol")) - F.Param(TEXT("FamAlcoholMax")), F.Int(0));
        FK2Val IsOK   = F.BoolAnd(Excess >= 10, !F.Param(TEXT("bPlayerIsBust")));
        FK2Val RawBase = ((F.Param(TEXT("PlayerCurrentAlcohol")) + F.Param(TEXT("FamCurrentAlcohol"))) * 2)
                       + K2Ops::SelectInt(F, IsOK, Excess * 5, F.Int(0));
        FK2Val Base = K2Ops::MaxInt(F, RawBase, F.Int(0));
        FK2Val Prod = K2Ops::IntToFloat(F, Base)
                    * NormalizePositiveMult(F, F.Param(TEXT("CoinMult1")))
                    * NormalizePositiveMult(F, F.Param(TEXT("CoinMult2")));
        F.Set(TEXT("Reward"),         K2Ops::MaxInt(F, K2Ops::FloorFloat(F, Prod), F.Int(0)));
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
        FK2Val Prod = K2Ops::IntToFloat(F, K2Ops::MaxInt(F, F.Param(TEXT("BaseChangeCost")), F.Int(0)))
                    * NormalizePositiveMult(F, F.Param(TEXT("CostCoinMultiplier")));
        F.Return(K2Ops::MaxInt(F, K2Ops::FloorFloat(F, Prod), F.Int(0)));
        F.End();
    }

    // 8. GetRandomPairBaseChangeCost(CostA, CostB) -> int (70% of sum)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRandomPairBaseChangeCost"), Diag, {
            FK2ParamSpec::In(TEXT("CostA"), IntT),
            FK2ParamSpec::In(TEXT("CostB"), IntT),
        }, &IntT);
        FK2Val Sum = K2Ops::MaxInt(F, F.Param(TEXT("CostA")), F.Int(0))
                   + K2Ops::MaxInt(F, F.Param(TEXT("CostB")), F.Int(0));
        F.Return(K2Ops::MaxInt(F, K2Ops::FloorFloat(F, K2Ops::IntToFloat(F, Sum) * 0.7f), F.Int(0)));
        F.End();
    }

    // 9. GetTrickUseCoinCost(bTaxActive, CostCoinMultiplier) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetTrickUseCoinCost"), Diag, {
            FK2ParamSpec::In(TEXT("bTaxActive"), BoolT),
            FK2ParamSpec::In(TEXT("CostCoinMultiplier"), FloatT),
        }, &IntT);
        FK2Val Safe = K2Ops::MaxInt(F, K2Ops::FloorFloat(F, NormalizePositiveMult(F, F.Param(TEXT("CostCoinMultiplier"))) * 100.0f), F.Int(0));
        F.Return(K2Ops::SelectInt(F, F.Param(TEXT("bTaxActive")), Safe, F.Int(0)));
        F.End();
    }

    // 10. CalcBaseDrinkRate(UnlockedSpecialCount, bIgnoreBaseDrinkMinRate) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcBaseDrinkRate"), Diag, {
            FK2ParamSpec::In(TEXT("UnlockedSpecialCount"), IntT),
            FK2ParamSpec::In(TEXT("bIgnoreBaseDrinkMinRate"), BoolT),
        }, &IntT);
        FK2Val Raw  = F.Int(100) - (K2Ops::MaxInt(F, F.Param(TEXT("UnlockedSpecialCount")), F.Int(0)) * 10);
        FK2Val MinR = K2Ops::SelectInt(F, F.Param(TEXT("bIgnoreBaseDrinkMinRate")), F.Int(0), F.Int(60));
        F.Return(K2Ops::ClampInt(F, Raw, MinR, F.Int(100)));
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
            FK2Arg::Named(TEXT("Base"), K2Ops::ClampFloat(F, F.Param(TEXT("HandCountDrawDecay")), F.Float(0.01f), F.Float(1.0f))),
            FK2Arg::Named(TEXT("Exp"),  K2Ops::IntToFloat(F, K2Ops::MaxInt(F, F.Param(TEXT("CopiesInHand")), F.Int(0)))),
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
        FK2Val RawBase = K2Ops::SelectInt(F, F.Param(TEXT("bOffsetFromAlcoholMax")),
            F.Param(TEXT("PlayerAlcoholMax")) + F.Param(TEXT("BaseReq")), F.Param(TEXT("BaseReq")));
        FK2Val Scaled  = K2Ops::RoundFloat(F, K2Ops::IntToFloat(F, K2Ops::MaxInt(F, RawBase, F.Int(0))) * F.Param(TEXT("Mult")));
        FK2Val FogAdd  = K2Ops::SelectInt(F, F.Param(TEXT("bBrainFogActive")), F.Int(20), F.Int(0));
        F.Return(K2Ops::MaxInt(F, Scaled + FogAdd + F.Param(TEXT("SoulOffset")), F.Int(0)));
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
        FK2Val Scaled = K2Ops::ClampInt(F, K2Ops::TruncFloat(F, K2Ops::IntToFloat(F, F.Param(TEXT("BaseAlcohol"))) * F.Param(TEXT("GlassMult"))), F.Int(-99), F.Int(99));
        FK2Val DL = K2Ops::MinInt(F, F.Param(TEXT("DemonLiverOffset")), F.Int(0));
        FK2Val HI = K2Ops::MaxInt(F, F.Param(TEXT("HeavyIntoxOffset")), F.Int(0));
        FK2Val AfterDL = K2Ops::ClampInt(F, Scaled + DL, F.Int(-99), F.Int(99));
        FK2Val Norm  = K2Ops::MaxInt(F, K2Ops::ClampInt(F, AfterDL + HI, F.Int(-99), F.Int(99)), F.Int(0));
        FK2Val Water = K2Ops::ClampInt(F, Scaled + HI, F.Int(-99), F.Int(99));
        F.Return(K2Ops::SelectInt(F, F.Param(TEXT("bIgnorePerGlassEffects")), Water, Norm));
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
        FK2Val PAfter2H = K2Ops::SelectInt(F, F.Param(TEXT("bTwoHandsHalfProc")),
            K2Ops::TruncFloat(F, K2Ops::IntToFloat(F, F.Param(TEXT("PlayerRawTotal"))) * 0.5f),
            F.Param(TEXT("PlayerRawTotal")));
        FK2Val KissTransfer = K2Ops::SelectInt(F, F.Param(TEXT("bPukeyKissActive")), K2Ops::MaxInt(F, PAfter2H, F.Int(0)), F.Int(0));
        FK2Val OutP = K2Ops::SelectInt(F, F.Param(TEXT("bPukeyKissActive")), F.Int(0), PAfter2H);

        FK2Val FRaw = F.Param(TEXT("FamRawTotal"));
        FK2Val NegMinFC = K2Ops::MinInt(F, FRaw, K2Ops::MaxInt(F, F.Param(TEXT("FamCurrentAlcohol")), F.Int(0))) * -1;
        FK2Val NegClmp  = K2Ops::ClampInt(F, FRaw * -1, F.Int(-99), F.Int(99));
        FK2Val FInv     = K2Ops::SelectInt(F, FRaw > 0, NegMinFC, NegClmp);
        FK2Val FamOwn   = K2Ops::SelectInt(F, F.Param(TEXT("bDemonDecreeActive")), FInv, FRaw);
        F.Set(TEXT("OutPlayerDelta"), OutP);
        F.Set(TEXT("OutFamDelta"),    FamOwn + KissTransfer);
        F.End();
    }

    // 15. ApplyAlcoholDelta(CurrentAlcohol, Delta) -> int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyAlcoholDelta"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("Delta"), IntT),
        }, &IntT);
        F.Return(K2Ops::MaxInt(F, F.Param(TEXT("CurrentAlcohol")) + F.Param(TEXT("Delta")), F.Int(0)));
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
        FK2Val Total = K2Ops::MaxInt(F, F.Param(TEXT("CurrentGauge")), F.Int(0))
                     + K2Ops::MaxInt(F, F.Param(TEXT("CurrentOverflow")), F.Int(0))
                     + K2Ops::MaxInt(F, F.Param(TEXT("Amount")), F.Int(0));
        FK2Val NewGauge = K2Ops::MinInt(F, Total, F.Int(3));
        F.Set(TEXT("NewGauge"),    NewGauge);
        F.Set(TEXT("NewOverflow"), K2Ops::MaxInt(F, Total - 3, F.Int(0)));
        F.Set(TEXT("bTriggered"),  NewGauge >= 3);
        F.End();
    }

    // 17. ConsumeFamRuleGaugeTrigger(CurrentOverflow) -> (NewGauge, NewOverflow)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ConsumeFamRuleGaugeTrigger"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentOverflow"), IntT),
            FK2ParamSpec::Out(TEXT("NewGauge"), IntT),
            FK2ParamSpec::Out(TEXT("NewOverflow"), IntT),
        });
        FK2Val SafeOverflow = K2Ops::MaxInt(F, F.Param(TEXT("CurrentOverflow")), F.Int(0));
        F.Set(TEXT("NewGauge"),    K2Ops::MinInt(F, SafeOverflow, F.Int(3)));
        F.Set(TEXT("NewOverflow"), K2Ops::MaxInt(F, SafeOverflow - 3, F.Int(0)));
        F.End();
    }

    // 18. CalcLiverXPProgress (single source of truth for liver level table lookup)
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
        F.Set(TEXT("Level"), 1);
        F.Set(TEXT("CurInLevelXP"), 0);
        F.Set(TEXT("ReqForNextXP"), 0);
        F.Set(TEXT("AlcoholMax"), 15);
        F.Set(TEXT("TrickCount"), 0);
        F.Set(TEXT("HandLimit"), 2);
        F.Set(TEXT("MaxLP"), 0);
        F.Set(TEXT("SoulCapacity"), 3);
        F.Local(TEXT("SafeXP"),  K2Ops::MaxInt(F, F.Param(TEXT("TotalXP")), F.Int(0)));
        F.Local(TEXT("PrevCum"), F.Int(0));
        F.Local(TEXT("CumXP"),   F.Int(0));

        F.ForRange(F.Int(1), F.Int(21), [&](const FK2Val& Idx) {
            FK2Val Prefix = K2Ops::SelectString(F, Idx < 10, F.Str(TEXT("Level_0")), F.Str(TEXT("Level_")));
            FK2Val RowName = K2Ops::StringToName(F, Prefix + K2Ops::IntToString(F, Idx));
            F.TryRow(PlayerLevelDT, RowName, [&](const FK2Val& Row) {
                FK2Val Req = K2Ops::SelectInt(F, F.Param(TEXT("bHardMode")),
                    Row.Field(TEXT("XPToThisLevelHard")), Row.Field(TEXT("XPToThisLevel")));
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
                    F.Set(TEXT("CurInLevelXP"), K2Ops::MaxInt(F, F.Var(TEXT("SafeXP")) - F.Var(TEXT("PrevCum")), F.Int(0)));
                    F.Set(TEXT("ReqForNextXP"), Req);
                    F.Break();
                });
            });
        });
        FK2Val SafeReq = K2Ops::MaxInt(F, F.Var(TEXT("ReqForNextXP")), F.Int(1));
        FK2Val Pct = K2Ops::ClampFloat(F, K2Ops::IntToFloat(F, F.Var(TEXT("CurInLevelXP"))) / K2Ops::IntToFloat(F, SafeReq), F.Float(0.0f), F.Float(1.0f));
        F.Set(TEXT("Progress01"), K2Ops::SelectFloat(F, F.Var(TEXT("ReqForNextXP")) <= 0, F.Float(1.0f), Pct));
        F.End();
    }

    // 18b. CalcLiverLevelFromXP -> thin delegation to CalcLiverXPProgress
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
        FK2Val Lvl, CurXP, ReqXP, AlcMax, TrkCnt, HandLim, MaxLP, SoulCap;
        F.SelfCall(TEXT("CalcLiverXPProgress"), {
            FK2Arg::Named(TEXT("TotalXP"),   F.Param(TEXT("TotalXP"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Lvl,     TEXT("Level")),
            FK2Arg::Out(CurXP,   TEXT("CurInLevelXP")),
            FK2Arg::Out(ReqXP,   TEXT("ReqForNextXP")),
            FK2Arg::Out(AlcMax,  TEXT("AlcoholMax")),
            FK2Arg::Out(TrkCnt,  TEXT("TrickCount")),
            FK2Arg::Out(HandLim, TEXT("HandLimit")),
            FK2Arg::Out(MaxLP,   TEXT("MaxLP")),
            FK2Arg::Out(SoulCap, TEXT("SoulCapacity")),
        });
        F.Set(TEXT("Level"),        Lvl);
        F.Set(TEXT("AlcoholMax"),   AlcMax);
        F.Set(TEXT("TrickCount"),   TrkCnt);
        F.Set(TEXT("HandLimit"),    HandLim);
        F.Set(TEXT("LP"),           MaxLP);
        F.Set(TEXT("SoulCapacity"), SoulCap);
        F.Set(TEXT("XPToNextLevel"), K2Ops::SelectInt(F, ReqXP > 0, K2Ops::MaxInt(F, ReqXP - CurXP, F.Int(0)), F.Int(0)));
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

        auto IsAvail = [&](int32 Idx) {
            return F.BoolAnd(F.Param(TEXT("PlayerPickedIdx0")) != Idx, F.Param(TEXT("PlayerPickedIdx1")) != Idx);
        };
        FK2Val Av0 = IsAvail(0), Av1 = IsAvail(1), Av2 = IsAvail(2);
        auto PickUniform = [&](const FK2Val& U0, const FK2Val& U1, const FK2Val& U2) {
            FK2Val C0 = K2Ops::SelectInt(F, U0, F.Int(1), F.Int(0));
            FK2Val C1 = K2Ops::SelectInt(F, U1, F.Int(1), F.Int(0));
            FK2Val C2 = K2Ops::SelectInt(F, U2, F.Int(1), F.Int(0));
            FK2Val Count = C0 + C1 + C2;
            FK2Val Rank = K2Ops::FloorFloat(F, K2Ops::ClampFloat(F, F.Param(TEXT("RollFallback")), F.Float(0.0f), F.Float(0.9999f)) * K2Ops::IntToFloat(F, Count));
            FK2Val Fallback = K2Ops::SelectInt(F, U2, F.Int(2), K2Ops::SelectInt(F, U1, F.Int(1), K2Ops::SelectInt(F, U0, F.Int(0), F.Int(-1))));
            FK2Val Pick1 = K2Ops::SelectInt(F, F.BoolAnd(U1, Rank == C0), F.Int(1), Fallback);
            return K2Ops::SelectInt(F, F.BoolAnd(U0, Rank == 0), F.Int(0), Pick1);
        };
        FK2Val UniAll = PickUniform(Av0, Av1, Av2);
        FK2Val UniNoC = K2Ops::SelectInt(F, F.BoolOr(Av0, Av2), PickUniform(Av0, F.Bool(false), Av2), UniAll);
        FK2Val AnyOpen = F.BoolOr(F.BoolOr(F.Param(TEXT("bOpen0")), F.Param(TEXT("bOpen1"))), F.Param(TEXT("bOpen2")));
        FK2Val BIdx = F.Param(TEXT("BartenderPlacedIdx"));
        FK2Val BDeg = K2Ops::SelectInt(F, BIdx == 0, F.Param(TEXT("Alc0")),
            K2Ops::SelectInt(F, BIdx == 1, F.Param(TEXT("Alc1")),
                K2Ops::SelectInt(F, BIdx == 2, F.Param(TEXT("Alc2")), F.Int(-1))));

        FK2Val FCur = F.Param(TEXT("FamCurrentAlcohol")), FMax = F.Param(TEXT("FamAlcoholMax"));
        FK2Val NearLim = F.BoolOr(
            (FMax - FCur) < 5,
            F.BoolAnd(FMax > 0, (K2Ops::IntToFloat(F, FCur) / K2Ops::IntToFloat(F, K2Ops::MaxInt(F, FMax, F.Int(1)))) > 0.8f));

        FK2Val A1 = F.Param(TEXT("Alc1"));
        FK2Val CondB1 = F.BoolAnd(
            F.BoolAnd(Av1, A1 <= 1),
            F.BoolOr(F.BoolOr(F.Param(TEXT("Roll50")) < 0.5f, F.Param(TEXT("PlayerCurrentAlcohol")) <= 3), NearLim));
        FK2Val CondB2 = F.BoolAnd(F.BoolAnd(Av1, BDeg >= 0), F.BoolAnd(A1 < BDeg, (FCur + A1) <= FMax));
        FK2Val CondB3 = F.BoolAnd(Av1, (FCur + A1) > FMax);

        FK2Val Result = K2Ops::SelectInt(F, AnyOpen,
            K2Ops::SelectInt(F, CondB1, F.Int(1),
                K2Ops::SelectInt(F, CondB2, F.Int(1),
                    K2Ops::SelectInt(F, CondB3, UniNoC, UniAll))),
            UniAll);
        F.Return(Result);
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
        F.Set(TEXT("bFound"),       false);
        F.Set(TEXT("AtlasTexture"), TEXT(""));
        F.Set(TEXT("Cols"),         1);
        F.Set(TEXT("Rows"),         1);
        F.Set(TEXT("FrameCount"),   1);
        F.Set(TEXT("FPS"),          15.0f);
        F.TryRow(FlipbooksDT, F.Param(TEXT("FlipbookRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"),       true);
            F.Set(TEXT("AtlasTexture"), Row.Field(TEXT("AtlasTexture")));
            F.Set(TEXT("Cols"),         Row.Field(TEXT("Cols")));
            F.Set(TEXT("Rows"),         Row.Field(TEXT("Rows")));
            F.Set(TEXT("FrameCount"),   Row.Field(TEXT("FrameCount")));
            F.Set(TEXT("FPS"),          Row.Field(TEXT("FPS")));
        });
        F.End();
    }

    // 21. SSOT: GetCashOutExchangeRate(WonLevel, bHardMode) -> Rate: float [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetCashOutExchangeRate"), Diag, {
            FK2ParamSpec::In(TEXT("WonLevel"),  IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),
        }, &FloatT, TEXT("Rate"), FUNC_BlueprintPure);
        FK2Val WL = F.Param(TEXT("WonLevel"));
        FK2Val BaseRate = K2Ops::SelectFloat(F, WL >= 5, F.Float(25.0f),
            K2Ops::SelectFloat(F, WL == 4, F.Float(18.0f),
                K2Ops::SelectFloat(F, WL == 3, F.Float(12.0f),
                    K2Ops::SelectFloat(F, WL == 2, F.Float(8.0f), F.Float(5.5f)))));
        FK2Val HardMult = K2Ops::SelectFloat(F, F.Param(TEXT("bHardMode")), F.Float(1.25f), F.Float(1.0f));
        F.Return(BaseRate * HardMult);
        F.End();
    }

    // 22. SSOT: EffectiveThemeLevel(Level) -> 1..4 (5->1, 6->2, 7->3, 8->4, 9->1...) [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("EffectiveThemeLevel"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
        }, &IntT, TEXT("ThemeLevel"), FUNC_BlueprintPure);
        FK2Val SafeL = K2Ops::MaxInt(F, F.Param(TEXT("Level")), F.Int(1));
        F.Return(((SafeL - 1) % 4) + 1);
        F.End();
    }

    // 23. SSOT: EffectiveBgmLevel(Level) -> 1..5 (1..5 as-is, 6->1, 7->2, 8->3, 9->4, 10->5...) [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("EffectiveBgmLevel"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
        }, &IntT, TEXT("BgmLevel"), FUNC_BlueprintPure);
        FK2Val SafeL = K2Ops::MaxInt(F, F.Param(TEXT("Level")), F.Int(1));
        F.Return(((SafeL - 1) % 5) + 1);
        F.End();
    }

    // 24. SSOT: ComputeBgmAlcoholPhase(Level, FamAlcohol, FamAlcoholMax) -> Phase (0, 1, 2) [Pure]
    // Levels 1-4: original DGR absolute thresholds (7/14, 14/27, 21/41, 27/54); Level 5+: 0% / 33% / 66%
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ComputeBgmAlcoholPhase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"),         IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"),    IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT),
        }, &IntT, TEXT("BgmPhase"), FUNC_BlueprintPure);
        FK2Val L = F.Param(TEXT("Level"));
        FK2Val A = F.Param(TEXT("FamAlcohol"));
        FK2Val M = K2Ops::MaxInt(F, F.Param(TEXT("FamAlcoholMax")), F.Int(1));
        FK2Val P1 = K2Ops::SelectInt(F, A >= 14, F.Int(2), K2Ops::SelectInt(F, A >= 7,  F.Int(1), F.Int(0)));
        FK2Val P2 = K2Ops::SelectInt(F, A >= 27, F.Int(2), K2Ops::SelectInt(F, A >= 14, F.Int(1), F.Int(0)));
        FK2Val P3 = K2Ops::SelectInt(F, A >= 41, F.Int(2), K2Ops::SelectInt(F, A >= 21, F.Int(1), F.Int(0)));
        FK2Val P4 = K2Ops::SelectInt(F, A >= 54, F.Int(2), K2Ops::SelectInt(F, A >= 27, F.Int(1), F.Int(0)));
        FK2Val Pct = K2Ops::IntToFloat(F, A) / K2Ops::IntToFloat(F, M);
        FK2Val P5 = K2Ops::SelectInt(F, Pct >= 0.66f, F.Int(2), K2Ops::SelectInt(F, Pct >= 0.33f, F.Int(1), F.Int(0)));
        FK2Val Res = K2Ops::SelectInt(F, L <= 1, P1,
            K2Ops::SelectInt(F, L == 2, P2,
                K2Ops::SelectInt(F, L == 3, P3,
                    K2Ops::SelectInt(F, L == 4, P4, P5))));
        F.Return(Res);
        F.End();
    }

    // 25. SSOT: ComputeFemmePhase(Level, Round, FamAlcohol, FamAlcoholMax=0) -> Phase (0..4) [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ComputeFemmePhase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"),         IntT),
            FK2ParamSpec::In(TEXT("Round"),         IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"),    IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT, TEXT("0")),
        }, &IntT, TEXT("Phase"), FUNC_BlueprintPure);
        FK2Val L = F.Param(TEXT("Level"));
        FK2Val R = K2Ops::ClampInt(F, F.Param(TEXT("Round")), F.Int(1), F.Int(3));
        FK2Val A = F.Param(TEXT("FamAlcohol"));
        FK2Val Theme = ((K2Ops::MaxInt(F, L, F.Int(1)) - 1) % 4) + 1;
        FK2Val PL1 = K2Ops::SelectInt(F, A >= 9,  F.Int(1), F.Int(0));
        FK2Val PL2 = K2Ops::SelectInt(F, A >= 27, F.Int(2), PL1);
        FK2Val PL3 = K2Ops::SelectInt(F, A >= 41, F.Int(3),
            K2Ops::SelectInt(F, A >= 27, F.Int(2),
                K2Ops::SelectInt(F, A >= 14, F.Int(1), F.Int(0))));
        FK2Val EstMax  = ((K2Ops::MaxInt(F, L, F.Int(5)) - 5) * 30) + ((R - 1) * 6) + 186;
        FK2Val SafeMax = K2Ops::MaxInt(F, K2Ops::SelectInt(F, F.Param(TEXT("FamAlcoholMax")) > 0, F.Param(TEXT("FamAlcoholMax")), EstMax), F.Int(1));
        FK2Val Pct     = K2Ops::IntToFloat(F, A) / K2Ops::IntToFloat(F, SafeMax);
        FK2Val P5T1 = K2Ops::SelectInt(F, Pct >= 0.50f, F.Int(1), F.Int(0));
        FK2Val P5T2 = K2Ops::SelectInt(F, Pct >= 0.66f, F.Int(2), K2Ops::SelectInt(F, Pct >= 0.33f, F.Int(1), F.Int(0)));
        FK2Val P5T3 = K2Ops::SelectInt(F, Pct >= 0.66f, F.Int(3), K2Ops::SelectInt(F, Pct >= 0.33f, F.Int(2), K2Ops::SelectInt(F, Pct >= 0.16f, F.Int(1), F.Int(0))));
        FK2Val PL5  = K2Ops::SelectInt(F, Theme == 1, P5T1, K2Ops::SelectInt(F, Theme == 2, P5T2, P5T3));
        FK2Val Result = K2Ops::SelectInt(F, Theme == 4, F.Int(4),
            K2Ops::SelectInt(F, L <= 1, PL1,
                K2Ops::SelectInt(F, L == 2, PL2,
                    K2Ops::SelectInt(F, L == 3, PL3, PL5))));
        F.Return(Result);
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
