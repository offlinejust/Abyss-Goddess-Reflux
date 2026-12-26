#include "DGRK2DeckAndRules.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {

namespace {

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
FK2Val BAnd(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), { A, B });
}
FK2Val BOr(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { A, B });
}
FK2Val Make4DigitRow(FK2Builder& F, const TCHAR* Prefix, const FK2Val& IdVal) {
    FK2Val Pad = SelS(F, IdVal < F.Int(10), F.Str(TEXT("000")),
                      SelS(F, IdVal < F.Int(100), F.Str(TEXT("00")),
                           SelS(F, IdVal < F.Int(1000), F.Str(TEXT("0")), F.Str(TEXT("")))));
    FK2Val S = F.Str(Prefix) + Pad + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { IdVal });
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { S });
}
FK2Val Split2(FK2Builder& F, const FK2Val& Src, const TCHAR* Delim, FK2Val& OutL, FK2Val& OutR) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Split"), {
        FK2Arg::Named(TEXT("SourceString"), Src), FK2Arg::Named(TEXT("InStr"), F.Str(Delim)),
        FK2Arg::Out(OutL, TEXT("LeftS")), FK2Arg::Out(OutR, TEXT("RightS")),
    });
}
FK2Val ExtractIdAfter(FK2Builder& F, const FK2Val& StrVal, const TCHAR* Marker) {
    FK2Val L, R; Split2(F, StrVal, Marker, L, R);
    FK2Val Sub = F.Call(UKismetStringLibrary::StaticClass(), TEXT("GetSubstring"), { R, F.Int(0), F.Int(4) });
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { Sub });
}
FK2Val ExtractJsonInt(FK2Builder& F, const FK2Val& StrVal, const TCHAR* KeyPrefix, const TCHAR* EndDelim, int32 DefaultVal) {
    FK2Val L1, R1, L2, R2;
    FK2Val Found = Split2(F, StrVal, KeyPrefix, L1, R1);
    Split2(F, R1, EndDelim, L2, R2);
    return SelI(F, Found, F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { L2 }), F.Int(DefaultVal));
}
FK2Val ExtractJsonFloat(FK2Builder& F, const FK2Val& StrVal, const TCHAR* KeyPrefix, const TCHAR* EndDelim, float DefaultVal) {
    FK2Val L1, R1, L2, R2;
    FK2Val Found = Split2(F, StrVal, KeyPrefix, L1, R1);
    Split2(F, R1, EndDelim, L2, R2);
    return SelF(F, Found, F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToFloat"), { L2 }), F.Float(DefaultVal));
}
FK2Val RandI(FK2Builder& F, const FK2Val& Lo, const FK2Val& Hi) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { Lo, Hi });
}
FK2Val ClampF01(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { V, F.Float(0.0f), F.Float(0.9999f) });
}

} // namespace

UBlueprint* BuildDeckAndRulesBlueprint(UBlueprint* BattleMathBP, FString& OutErr) {
    if (!BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("BattleMathBP missing in BuildDeckAndRulesBlueprint");
        return nullptr;
    }

    UDataTable* DrinksDT        = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"), OutErr);
    UDataTable* DeckTemplatesDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_DeckTemplates.DT_DGR_DeckTemplates"), OutErr);
    UDataTable* SkillCardsDT    = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_SkillCards.DT_DGR_SkillCards"), OutErr);
    UDataTable* FamTricksDT     = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamTricks.DT_DGR_FamTricks"), OutErr);
    UDataTable* GameLevelsDT    = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_GameLevels.DT_DGR_GameLevels"), OutErr);
    UDataTable* MainRuleDT      = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_MainGameRule.DT_DGR_MainGameRule"), OutErr);
    if (!DrinksDT || !DeckTemplatesDT || !SkillCardsDT || !FamTricksDT || !GameLevelsDT || !MainRuleDT) return nullptr;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DeckAndRules"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    UClass* MathClass = BattleMathBP->GeneratedClass;
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT   = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT     = FK2Emitter::PinString();
    const FEdGraphPinType IntArr   = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType FloatArr = FK2Emitter::PinArray(FloatT);
    const FEdGraphPinType StrArr   = FK2Emitter::PinArray(StrT);

    FK2VarSpec Plain;
    FK2Emitter::AddVariable(BP, TEXT("UnlockedDrinkIDs"),       IntArr, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BoostedSpecialDrinkIDs"), IntArr, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BoardDrinkIDs"),          IntArr, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BoardDrinkAlcohols"),     IntArr, Plain, Diag);
    Plain.DefaultValue = TEXT("0");
    FK2Emitter::AddVariable(BP, TEXT("BoardSpecialCount"),  IntT, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastBoardDeckBonus"), IntT, Plain, Diag);

    // 1. ResetToInitialDeck() + BeginPlay
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResetToInitialDeck"), Diag);
        F.ArrClear(F.Var(TEXT("UnlockedDrinkIDs")));
        F.ArrAdd(F.Var(TEXT("UnlockedDrinkIDs")), F.Int(10));
        F.ArrAdd(F.Var(TEXT("UnlockedDrinkIDs")), F.Int(20));
        F.ArrClear(F.Var(TEXT("BoostedSpecialDrinkIDs")));
        F.End();

        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.SelfCall(TEXT("ResetToInitialDeck"));
        Ev.End();
    }

    // 2. UnlockDrink(DrinkID) & 3. IsDrinkUnlocked(DrinkID) -> bUnlocked
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UnlockDrink"), Diag, { FK2ParamSpec::In(TEXT("DrinkID"), IntT) });
        F.ArrAddUnique(F.Var(TEXT("UnlockedDrinkIDs")), F.Param(TEXT("DrinkID")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("IsDrinkUnlocked"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::Out(TEXT("bUnlocked"), BoolT),
        });
        F.Set(TEXT("bUnlocked"), F.ArrContains(F.Var(TEXT("UnlockedDrinkIDs")), F.Param(TEXT("DrinkID"))));
        F.End();
    }

    // 4. GetUnlockedSpecialCount(bIncludeAstarquila) -> Count
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetUnlockedSpecialCount"), Diag, {
            FK2ParamSpec::In(TEXT("bIncludeAstarquila"), BoolT),
            FK2ParamSpec::Out(TEXT("Count"), IntT),
        });
        F.Set(TEXT("Count"), F.Int(0));
        F.ForEach(F.Var(TEXT("UnlockedDrinkIDs")), [&](const FK2Val&, const FK2Val& DID) {
            F.TryRow(DrinksDT, Make4DigitRow(F, TEXT("DA_Drink_"), DID), [&](const FK2Val& Row) {
                FK2Val Ok = BAnd(F, Row.Field(TEXT("bIsSpecial")),
                                 BOr(F, !Row.Field(TEXT("bDrawOnlyByTransform")), F.Param(TEXT("bIncludeAstarquila"))));
                F.If(Ok, [&] { F.Set(TEXT("Count"), F.Var(TEXT("Count")) + F.Int(1)); });
            });
        });
        F.End();
    }

    // 5. GetDrinkMetadata(DrinkID, FamCurrentAlcohol) -> (Alcohol, bIsSpecial, bIgnorePerGlassEffects, SpecialSkillID)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetDrinkMetadata"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"),                 IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"),       IntT),
            FK2ParamSpec::Out(TEXT("Alcohol"),                IntT),
            FK2ParamSpec::Out(TEXT("bIsSpecial"),             BoolT),
            FK2ParamSpec::Out(TEXT("bIgnorePerGlassEffects"), BoolT),
            FK2ParamSpec::Out(TEXT("SpecialSkillID"),         IntT),
        });
        F.Set(TEXT("Alcohol"), F.Int(1)); F.Set(TEXT("bIsSpecial"), F.Bool(false));
        F.Set(TEXT("bIgnorePerGlassEffects"), F.Bool(false)); F.Set(TEXT("SpecialSkillID"), F.Int(0));
        F.TryRow(DrinksDT, Make4DigitRow(F, TEXT("DA_Drink_"), F.Param(TEXT("DrinkID"))), [&](const FK2Val& Row) {
            FK2Val ClmpFam = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("FamCurrentAlcohol")), F.Int(-99), F.Int(99) });
            F.Set(TEXT("Alcohol"), SelI(F, Row.Field(TEXT("bAlcoholFollowsBartender")), ClmpFam, Row.Field(TEXT("Alcohol"))));
            F.Set(TEXT("bIsSpecial"), Row.Field(TEXT("bIsSpecial")));
            F.Set(TEXT("bIgnorePerGlassEffects"), Row.Field(TEXT("bIgnorePerGlassAlcoholEffects")));
            FK2Val R4 = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Right"), { Row.Field(TEXT("AdditionalSpecialSkill")), F.Int(4) });
            F.Set(TEXT("SpecialSkillID"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { R4 }));
        });
        F.End();
    }

    // 6. SelectDeckTemplate(Roll0to99) -> (StrongCount, WeakCount)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SelectDeckTemplate"), Diag, {
            FK2ParamSpec::In(TEXT("Roll0to99"),    IntT),
            FK2ParamSpec::Out(TEXT("StrongCount"), IntT),
            FK2ParamSpec::Out(TEXT("WeakCount"),   IntT),
        });
        F.Set(TEXT("StrongCount"), F.Int(3)); F.Set(TEXT("WeakCount"), F.Int(3));
        F.DeclareLocal(TEXT("Acc"), IntT); F.Set(TEXT("Acc"), F.Int(0));
        F.DeclareLocal(TEXT("Picked"), BoolT); F.Set(TEXT("Picked"), F.Bool(false));
        FK2Val SafeR = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Roll0to99")), F.Int(0), F.Int(99) });
        for (const TCHAR* RN : { TEXT("DA_DeckTemplate00"), TEXT("DA_DeckTemplate01"), TEXT("DA_DeckTemplate02"), TEXT("DA_DeckTemplate03") }) {
            F.If(!F.Var(TEXT("Picked")), [&] {
                F.TryRow(DeckTemplatesDT, F.Name(RN), [&](const FK2Val& Row) {
                    FK2Val RateV = Row.Field(TEXT("Rate"));
                    FK2Val RateI = (RateV.Type.PinCategory == UEdGraphSchema_K2::PC_Float)
                        ? F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { RateV }) : RateV;
                    F.Set(TEXT("Acc"), F.Var(TEXT("Acc")) + RateI);
                    F.If(SafeR < F.Var(TEXT("Acc")), [&] {
                        F.Set(TEXT("StrongCount"), Row.Field(TEXT("StrongDrinkCount")));
                        F.Set(TEXT("WeakCount"),   Row.Field(TEXT("WeakDrinkCount")));
                        F.Set(TEXT("Picked"),      F.Bool(true));
                    });
                });
            });
        }
        F.End();
    }

    // 7. ApplyDrinkTransformRules -> ResultDrinkID: int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyDrinkTransformRules"), Diag, {
            FK2ParamSpec::In(TEXT("SourceDrinkID"), IntT),
            FK2ParamSpec::In(TEXT("ActiveTrickA"),  IntT),
            FK2ParamSpec::In(TEXT("ActiveTrickB"),  IntT),
            FK2ParamSpec::In(TEXT("RollTrickA"),    IntT),
            FK2ParamSpec::In(TEXT("RollTrickB"),    IntT),
            FK2ParamSpec::In(TEXT("RollMain1"),     IntT),
            FK2ParamSpec::In(TEXT("RollMain2"),     IntT),
        }, &IntT, TEXT("ResultDrinkID"));

        F.DeclareLocal(TEXT("IsStrong"), BoolT); F.Set(TEXT("IsStrong"), F.Bool(false));
        F.DeclareLocal(TEXT("Res"), IntT);       F.Set(TEXT("Res"), F.Param(TEXT("SourceDrinkID")));
        FK2Val Src = F.Param(TEXT("SourceDrinkID"));
        F.TryRow(DrinksDT, Make4DigitRow(F, TEXT("DA_Drink_"), Src), [&](const FK2Val& Row) {
            F.Set(TEXT("IsStrong"), Row.Field(TEXT("Alcohol")) >= F.Int(4));
        });

        FK2Val SD = BOr(F, F.Param(TEXT("ActiveTrickA")) == F.Int(8), F.Param(TEXT("ActiveTrickB")) == F.Int(8));
        FK2Val HasChaser = BOr(F, F.Param(TEXT("ActiveTrickA")) == F.Int(3), F.Param(TEXT("ActiveTrickB")) == F.Int(3));
        FK2Val Unl120 = F.ArrContains(F.Var(TEXT("UnlockedDrinkIDs")), F.Int(120));

        auto EvalTrick = [&](const FK2Val& T, const FK2Val& R) {
            FK2Val H3 = BAnd(F, BAnd(F, T == F.Int(3), Src != F.Int(30)), BAnd(F, !SD, R < F.Int(30)));
            FK2Val H4 = BAnd(F, T == F.Int(4), BOr(F, BAnd(F, BAnd(F, F.Var(TEXT("IsStrong")), Src != F.Int(40)), R < F.Int(20)), Src == F.Int(10)));
            FK2Val H6 = BAnd(F, BAnd(F, T == F.Int(6), Src == F.Int(20)), Unl120);
            FK2Val H11S = BAnd(F, T == F.Int(11), BAnd(F, F.Var(TEXT("IsStrong")), Src != F.Int(40)));
            FK2Val H11W = BAnd(F, T == F.Int(11), BAnd(F, BAnd(F, !F.Var(TEXT("IsStrong")), Src != F.Int(30)), !SD));
            return SelI(F, H3, F.Int(30), SelI(F, H4, F.Int(40), SelI(F, H6, F.Int(120),
                        SelI(F, H11S, F.Int(40), SelI(F, H11W, F.Int(30), F.Int(0))))));
        };
        FK2Val RA = EvalTrick(F.Param(TEXT("ActiveTrickA")), F.Param(TEXT("RollTrickA")));
        FK2Val RB = EvalTrick(F.Param(TEXT("ActiveTrickB")), F.Param(TEXT("RollTrickB")));
        FK2Val TRes = SelI(F, RA > F.Int(0), RA, RB);

        F.IfElse(TRes > F.Int(0), [&] {
            F.Set(TEXT("Res"), TRes);
        }, [&] {
            F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
                FK2Val L1, R1, L2, R2;
                Split2(F, Row.Field(TEXT("RawMainGameRuleJSON")), TEXT("\"DrinkTransformRules\": ["), L1, R1);
                Split2(F, R1, TEXT("]"), L2, R2);
                FK2Val Rules = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                      { L2, F.Str(TEXT("\"SourceType\":")), F.Bool(false) });
                F.ForRange(F.Int(1), F.ArrLen(Rules), [&](const FK2Val& Idx) {
                    FK2Val LS, RS; Split2(F, F.ArrGet(Rules, Idx), TEXT("\"TargetDrink\""), LS, RS);
                    FK2Val RSrc  = ExtractIdAfter(F, LS, TEXT("DA_Drink_"));
                    FK2Val RTgt  = ExtractIdAfter(F, RS, TEXT("DA_Drink_"));
                    FK2Val RRate = ExtractJsonInt(F, RS, TEXT("\"Rate\": "), TEXT(","), 0);
                    FK2Val ReqU  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { RS, F.Str(TEXT("\"bRequireTargetUnlocked\": true")) });
                    FK2Val AvTgt = BOr(F, BOr(F, !ReqU, F.ArrContains(F.Var(TEXT("UnlockedDrinkIDs")), RTgt)),
                                       BOr(F, BAnd(F, RTgt == F.Int(30), HasChaser), BAnd(F, RTgt == F.Int(40), SD)));
                    FK2Val UseR  = SelI(F, Idx == F.Int(1), F.Param(TEXT("RollMain1")), F.Param(TEXT("RollMain2")));
                    FK2Val Hit   = BAnd(F, BAnd(F, BAnd(F, Src == RSrc, RTgt != Src), !BAnd(F, SD, RTgt == F.Int(30))),
                                        BAnd(F, AvTgt, UseR < RRate));
                    F.If(Hit, [&] {
                        F.Set(TEXT("Res"), RTgt);
                        F.Break();
                    });
                });
            });
        });
        F.Return(F.Var(TEXT("Res")));
        F.End();
    }

    // 8. PickDrinkForCategory(bWantStrong, bIgnoreBaseMinRate, bSuddenDeath) -> DrinkID: int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PickDrinkForCategory"), Diag, {
            FK2ParamSpec::In(TEXT("bWantStrong"),        BoolT),
            FK2ParamSpec::In(TEXT("bIgnoreBaseMinRate"), BoolT),
            FK2ParamSpec::In(TEXT("bSuddenDeath"),       BoolT),
        }, &IntT, TEXT("DrinkID"));

        FK2Val Pick40 = BAnd(F, F.Param(TEXT("bSuddenDeath")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomBool")));
        F.DeclareLocal(TEXT("Res"), IntT);
        F.Set(TEXT("Res"), SelI(F, F.Param(TEXT("bWantStrong")), SelI(F, Pick40, F.Int(40), F.Int(20)), F.Int(10)));
        F.DeclareLocal(TEXT("CandIDs"), IntArr);
        F.DeclareLocal(TEXT("CandWs"),  IntArr);
        F.DeclareLocal(TEXT("TotW"),    IntT); F.Set(TEXT("TotW"), F.Int(0));

        F.ForEach(F.Var(TEXT("UnlockedDrinkIDs")), [&](const FK2Val&, const FK2Val& DID) {
            F.TryRow(DrinksDT, Make4DigitRow(F, TEXT("DA_Drink_"), DID), [&](const FK2Val& Row) {
                FK2Val Elig = BAnd(F, BAnd(F, Row.Field(TEXT("bIsSpecial")), !Row.Field(TEXT("bDrawOnlyByTransform"))),
                                   (Row.Field(TEXT("Alcohol")) >= F.Int(4)) == F.Param(TEXT("bWantStrong")));
                F.If(Elig, [&] {
                    FK2Val W = SelI(F, F.ArrContains(F.Var(TEXT("BoostedSpecialDrinkIDs")), DID), F.Int(2), F.Int(1));
                    F.ArrAdd(F.Var(TEXT("CandIDs")), DID);
                    F.ArrAdd(F.Var(TEXT("CandWs")),  W);
                    F.Set(TEXT("TotW"), F.Var(TEXT("TotW")) + W);
                });
            });
        });
        FK2Val BaseRate = F.Call(MathClass, TEXT("CalcBaseDrinkRate"), {
            FK2Arg::Named(TEXT("UnlockedSpecialCount"),    F.ArrLen(F.Var(TEXT("CandIDs")))),
            FK2Arg::Named(TEXT("bIgnoreBaseDrinkMinRate"), F.Param(TEXT("bIgnoreBaseMinRate"))),
        });
        FK2Val R100 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(0), F.Int(99) });
        F.If(BAnd(F, F.ArrLen(F.Var(TEXT("CandIDs"))) > F.Int(0), R100 >= BaseRate), [&] {
            FK2Val Roll = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(0), F.Var(TEXT("TotW")) - F.Int(1) });
            F.DeclareLocal(TEXT("Acc"), IntT); F.Set(TEXT("Acc"), F.Int(0));
            F.ForEach(F.Var(TEXT("CandWs")), [&](const FK2Val& Idx, const FK2Val& W) {
                F.Set(TEXT("Acc"), F.Var(TEXT("Acc")) + W);
                F.If(Roll < F.Var(TEXT("Acc")), [&] {
                    F.Set(TEXT("Res"), F.ArrGet(F.Var(TEXT("CandIDs")), Idx));
                    F.Break();
                });
            });
        });
        F.Return(F.Var(TEXT("Res")));
        F.End();
    }

    // 9. GenerateBoard3Glasses -> (ID0, ID1, ID2, Alc0, Alc1, Alc2, SpecialCount, DeckBonus)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GenerateBoard3Glasses"), Diag, {
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("ActiveTrickA"),      IntT),
            FK2ParamSpec::In(TEXT("ActiveTrickB"),      IntT),
            FK2ParamSpec::In(TEXT("CoinMult1"),         FloatT),
            FK2ParamSpec::In(TEXT("CoinMult2"),         FloatT),
            FK2ParamSpec::Out(TEXT("ID0"),              IntT),
            FK2ParamSpec::Out(TEXT("ID1"),              IntT),
            FK2ParamSpec::Out(TEXT("ID2"),              IntT),
            FK2ParamSpec::Out(TEXT("Alc0"),             IntT),
            FK2ParamSpec::Out(TEXT("Alc1"),             IntT),
            FK2ParamSpec::Out(TEXT("Alc2"),             IntT),
            FK2ParamSpec::Out(TEXT("SpecialCount"),     IntT),
            FK2ParamSpec::Out(TEXT("DeckBonus"),        IntT),
        });
        F.DeclareLocal(TEXT("StrongCnt"), IntT); F.Set(TEXT("StrongCnt"), F.Int(1));
        F.Set(TEXT("SpecialCount"), F.Int(0));
        FK2Val IsSD = BOr(F, F.Param(TEXT("ActiveTrickA")) == F.Int(8), F.Param(TEXT("ActiveTrickB")) == F.Int(8));

        F.IfElse(IsSD, [&] {
            F.Set(TEXT("StrongCnt"), F.Int(3));
        }, [&] {
            F.TryRow(MainRuleDT, F.Name(TEXT("Default")), [&](const FK2Val& Row) {
                FK2Val L1, R1, L2, R2;
                Split2(F, Row.Field(TEXT("RawMainGameRuleJSON")), TEXT("\"DrinkDeckPatterns\": ["), L1, R1);
                Split2(F, R1, TEXT("]"), L2, R2);
                FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                      { L2, F.Str(TEXT("\"StrongDrinkCount\": ")), F.Bool(false) });
                F.DeclareLocal(TEXT("PatSC"), IntArr); F.DeclareLocal(TEXT("PatW"), IntArr);
                F.DeclareLocal(TEXT("TotW"), IntT); F.Set(TEXT("TotW"), F.Int(0));
                F.ForRange(F.Int(1), F.ArrLen(Parts), [&](const FK2Val& Idx) {
                    FK2Val Item = F.ArrGet(Parts, Idx), LS, RS;
                    Split2(F, Item, TEXT(","), LS, RS);
                    FK2Val SC = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { LS });
                    FK2Val W  = ExtractJsonInt(F, Item, TEXT("\"Weight\": "), TEXT("}"), 0);
                    F.ArrAdd(F.Var(TEXT("PatSC")), SC); F.ArrAdd(F.Var(TEXT("PatW")), W);
                    F.Set(TEXT("TotW"), F.Var(TEXT("TotW")) + W);
                });
                F.If(F.Var(TEXT("TotW")) > F.Int(0), [&] {
                    FK2Val Roll = RandI(F, F.Int(0), F.Var(TEXT("TotW")) - F.Int(1));
                    F.DeclareLocal(TEXT("Acc"), IntT); F.Set(TEXT("Acc"), F.Int(0));
                    F.ForEach(F.Var(TEXT("PatW")), [&](const FK2Val& Idx, const FK2Val& W) {
                        F.Set(TEXT("Acc"), F.Var(TEXT("Acc")) + W);
                        F.If(Roll < F.Var(TEXT("Acc")), [&] {
                            F.Set(TEXT("StrongCnt"), F.ArrGet(F.Var(TEXT("PatSC")), Idx));
                            F.Break();
                        });
                    });
                });
            });
        });

        F.ArrClear(F.Var(TEXT("BoardDrinkIDs")));
        F.ArrClear(F.Var(TEXT("BoardDrinkAlcohols")));
        const TCHAR* IDOuts[3]  = { TEXT("ID0"),  TEXT("ID1"),  TEXT("ID2") };
        const TCHAR* AlcOuts[3] = { TEXT("Alc0"), TEXT("Alc1"), TEXT("Alc2") };
        for (int32 i = 0; i < 3; ++i) {
            FK2Val Picked;
            F.SelfCall(TEXT("PickDrinkForCategory"), {
                FK2Arg::Named(TEXT("bWantStrong"),        F.Var(TEXT("StrongCnt")) > F.Int(i)),
                FK2Arg::Named(TEXT("bIgnoreBaseMinRate"), F.Bool(false)),
                FK2Arg::Named(TEXT("bSuddenDeath"),       IsSD),
                FK2Arg::Out(Picked, TEXT("DrinkID")),
            });
            auto R100 = [&] { return F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(0), F.Int(99) }); };
            FK2Val FinalID;
            F.SelfCall(TEXT("ApplyDrinkTransformRules"), {
                FK2Arg::Named(TEXT("SourceDrinkID"), Picked),
                FK2Arg::Named(TEXT("ActiveTrickA"),  F.Param(TEXT("ActiveTrickA"))),
                FK2Arg::Named(TEXT("ActiveTrickB"),  F.Param(TEXT("ActiveTrickB"))),
                FK2Arg::Named(TEXT("RollTrickA"),    R100()),
                FK2Arg::Named(TEXT("RollTrickB"),    R100()),
                FK2Arg::Named(TEXT("RollMain1"),     R100()),
                FK2Arg::Named(TEXT("RollMain2"),     R100()),
                FK2Arg::Out(FinalID, TEXT("ResultDrinkID")),
            });
            FK2Val Alc, bSp;
            F.SelfCall(TEXT("GetDrinkMetadata"), {
                FK2Arg::Named(TEXT("DrinkID"),           FinalID),
                FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Param(TEXT("FamCurrentAlcohol"))),
                FK2Arg::Out(Alc, TEXT("Alcohol")),
                FK2Arg::Out(bSp, TEXT("bIsSpecial")),
            });
            F.Set(IDOuts[i],  FinalID);
            F.Set(AlcOuts[i], Alc);
            F.ArrAdd(F.Var(TEXT("BoardDrinkIDs")),      FinalID);
            F.ArrAdd(F.Var(TEXT("BoardDrinkAlcohols")), Alc);
            F.If(bSp, [&] { F.Set(TEXT("SpecialCount"), F.Var(TEXT("SpecialCount")) + F.Int(1)); });
        }
        F.Set(TEXT("BoardSpecialCount"), F.Var(TEXT("SpecialCount")));
        FK2Val Bonus = F.Call(MathClass, TEXT("CalcDrinkDeckBonus"), {
            FK2Arg::Named(TEXT("Alc0"), F.Var(TEXT("Alc0"))), FK2Arg::Named(TEXT("Alc1"), F.Var(TEXT("Alc1"))),
            FK2Arg::Named(TEXT("Alc2"), F.Var(TEXT("Alc2"))), FK2Arg::Named(TEXT("SpecialCount"), F.Var(TEXT("SpecialCount"))),
            FK2Arg::Named(TEXT("CoinMult1"), F.Param(TEXT("CoinMult1"))), FK2Arg::Named(TEXT("CoinMult2"), F.Param(TEXT("CoinMult2"))),
        });
        F.Set(TEXT("LastBoardDeckBonus"), Bonus);
        F.Set(TEXT("DeckBonus"), Bonus);
        F.End();
    }

    // 10. GetLevelComboChance(Level) -> Chance: float
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetLevelComboChance"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::Out(TEXT("Chance"), FloatT),
        });
        F.Set(TEXT("Chance"), F.Float(0.0f));
        FK2Val PL = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Level")), F.Int(1), F.Int(4) });
        FK2Val RN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"),
                           { F.Str(TEXT("DA_GameLevel_0")) + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { PL }) });
        F.TryRow(GameLevelsDT, RN, [&](const FK2Val& Row) { F.Set(TEXT("Chance"), Row.Field(TEXT("ComboChance"))); });
        F.End();
    }

    // 11. GetFamTrickBaseChangeCost(TrickID) -> BaseCost: int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFamTrickBaseChangeCost"), Diag, {
            FK2ParamSpec::In(TEXT("TrickID"), IntT),
            FK2ParamSpec::Out(TEXT("BaseCost"), IntT),
        });
        F.Set(TEXT("BaseCost"), F.Int(0));
        F.TryRow(FamTricksDT, Make4DigitRow(F, TEXT("DA_FamSkillItem_"), F.Param(TEXT("TrickID"))), [&](const FK2Val& Row) {
            F.Set(TEXT("BaseCost"), Row.Field(TEXT("ChangeCost")));
        });
        F.End();
    }

    // 12. IsFamTrickEligible(TrickID, FamCurrentAlcohol, FamAlcoholMax) -> bEligible: bool
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("IsFamTrickEligible"), Diag, {
            FK2ParamSpec::In(TEXT("TrickID"),           IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"),     IntT),
            FK2ParamSpec::Out(TEXT("bEligible"),        BoolT),
        });
        F.Set(TEXT("bEligible"), F.Bool(false));
        F.TryRow(FamTricksDT, Make4DigitRow(F, TEXT("DA_FamSkillItem_"), F.Param(TEXT("TrickID"))), [&](const FK2Val& Row) {
            FK2Val U120, SpCnt;
            F.SelfCall(TEXT("IsDrinkUnlocked"), { FK2Arg::Named(TEXT("DrinkID"), F.Int(120)), FK2Arg::Out(U120, TEXT("bUnlocked")) });
            F.SelfCall(TEXT("GetUnlockedSpecialCount"), { FK2Arg::Named(TEXT("bIncludeAstarquila"), F.Bool(true)), FK2Arg::Out(SpCnt, TEXT("Count")) });
            FK2Val Raw = Row.Field(TEXT("RawPropsJSON"));
            FK2Val Need120 = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { Raw, F.Str(TEXT("DA_Drink_0120")) });
            FK2Val Ok120 = BOr(F, !Need120, U120);
            FK2Val ReqPct = ExtractJsonInt(F, Raw, TEXT("\"RequiredFamAlcoholPercent\": "), TEXT(","), 0);
            FK2Val OkPct = BOr(F, ReqPct <= F.Int(0),
                               BAnd(F, F.Param(TEXT("FamAlcoholMax")) > F.Int(0),
                                    (F.Param(TEXT("FamCurrentAlcohol")) * F.Int(100)) >= (F.Param(TEXT("FamAlcoholMax")) * ReqPct)));
            FK2Val ReqSp = ExtractJsonInt(F, Raw, TEXT("\"RequiredUnlockedSpecialDrinkCount\": "), TEXT(","), 0);
            F.Set(TEXT("bEligible"), BAnd(F, BAnd(F, Row.Field(TEXT("bIsEnabled")), Ok120), BAnd(F, OkPct, SpCnt >= ReqSp)));
        });
        F.End();
    }

    // 13. SuggestFemmeRule(Level, FamCurrentAlcohol, FamAlcoholMax, ExcludeA, ExcludeB) -> (OutTrickA, OutTrickB, OutBaseChangeCost, bIsCombo)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SuggestFemmeRule"), Diag, {
            FK2ParamSpec::In(TEXT("Level"),               IntT),
            FK2ParamSpec::In(TEXT("FamCurrentAlcohol"),   IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"),       IntT),
            FK2ParamSpec::In(TEXT("ExcludeA"),            IntT),
            FK2ParamSpec::In(TEXT("ExcludeB"),            IntT),
            FK2ParamSpec::Out(TEXT("OutTrickA"),          IntT),
            FK2ParamSpec::Out(TEXT("OutTrickB"),          IntT),
            FK2ParamSpec::Out(TEXT("OutBaseChangeCost"),  IntT),
            FK2ParamSpec::Out(TEXT("bIsCombo"),           BoolT),
        });
        F.Set(TEXT("OutTrickA"), F.Int(1)); F.Set(TEXT("OutTrickB"), F.Int(0));
        F.Set(TEXT("OutBaseChangeCost"), F.Int(100)); F.Set(TEXT("bIsCombo"), F.Bool(false));

        FK2Val PL = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Level")), F.Int(1), F.Int(4) });
        FK2Val HalfM = SelF(F, BAnd(F, F.Param(TEXT("FamAlcoholMax")) > F.Int(0),
                                    (F.Param(TEXT("FamCurrentAlcohol")) * F.Int(2)) >= F.Param(TEXT("FamAlcoholMax"))),
                            F.Float(2.0f), F.Float(1.0f));
        FK2Val ExSingle = (F.Param(TEXT("ExcludeB")) == F.Int(0));
        FK2Val RN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"),
                           { F.Str(TEXT("DA_GameLevel_0")) + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { PL }) });

        F.TryRow(GameLevelsDT, RN, [&](const FK2Val& Row) {
            FK2Val SParts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                   { Row.Field(TEXT("FamSkillItemsJSON")), F.Str(TEXT("\"SkillItem\": ")), F.Bool(false) });
            FK2Val CParts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                   { Row.Field(TEXT("ComboPairsJSON")), F.Str(TEXT("\"bRandomPair\": ")), F.Bool(false) });
            F.DeclareLocal(TEXT("SIds"),   IntArr);
            F.DeclareLocal(TEXT("SWs"),    FloatArr);
            F.DeclareLocal(TEXT("SCosts"), IntArr);
            F.DeclareLocal(TEXT("STotW"),  FloatT); F.Set(TEXT("STotW"), F.Float(0.0f));

            F.ForRange(F.Int(1), F.ArrLen(SParts), [&](const FK2Val& Idx) {
                FK2Val It = F.ArrGet(SParts, Idx);
                FK2Val SID = ExtractIdAfter(F, It, TEXT("DA_FamSkillItem_"));
                FK2Val SW  = ExtractJsonFloat(F, It, TEXT("\"Weight\": "), TEXT(","), 1.0f) *
                             SelF(F, F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { It, F.Str(TEXT("FamAlcoholHalfDouble")) }), HalfM, F.Float(1.0f));
                FK2Val SC  = ExtractJsonInt(F, It, TEXT("\"ChangeCost\": "), TEXT("}"), 100);
                FK2Val Elig;
                F.SelfCall(TEXT("IsFamTrickEligible"), {
                    FK2Arg::Named(TEXT("TrickID"), SID), FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Param(TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Named(TEXT("FamAlcoholMax"), F.Param(TEXT("FamAlcoholMax"))), FK2Arg::Out(Elig, TEXT("bEligible")),
                });
                FK2Val Keep = BAnd(F, BAnd(F, SW > F.Float(0.0f), Elig), !BAnd(F, ExSingle, F.Param(TEXT("ExcludeA")) == SID));
                F.If(Keep, [&] {
                    F.ArrAdd(F.Var(TEXT("SIds")), SID); F.ArrAdd(F.Var(TEXT("SWs")), SW); F.ArrAdd(F.Var(TEXT("SCosts")), SC);
                    F.Set(TEXT("STotW"), F.Var(TEXT("STotW")) + SW);
                });
            });

            F.DeclareLocal(TEXT("PickedCombo"), BoolT); F.Set(TEXT("PickedCombo"), F.Bool(false));
            F.If(F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat")) < Row.Field(TEXT("ComboChance")), [&] {
                F.DeclareLocal(TEXT("CAs"), IntArr); F.DeclareLocal(TEXT("CBs"), IntArr);
                F.DeclareLocal(TEXT("CCs"), IntArr); F.DeclareLocal(TEXT("CWs"), FloatArr);
                F.DeclareLocal(TEXT("CTotW"), FloatT); F.Set(TEXT("CTotW"), F.Float(0.0f));
                F.ForRange(F.Int(1), F.ArrLen(CParts), [&](const FK2Val& Idx) {
                    FK2Val It = F.ArrGet(CParts, Idx);
                    FK2Val IsRP = F.Call(UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), { It, F.Str(TEXT("true")) });
                    FK2Val CW = ExtractJsonFloat(F, It, TEXT("\"Weight\": "), TEXT(","), 1.0f) *
                                SelF(F, F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { It, F.Str(TEXT("FamAlcoholHalfDouble")) }), HalfM, F.Float(1.0f));
                    FK2Val CC = ExtractJsonInt(F, It, TEXT("\"ChangeCost\": "), TEXT("}"), 0);
                    FK2Val LP, RP; Split2(F, It, TEXT("\"PartnerSkillItem\""), LP, RP);
                    FK2Val CA = SelI(F, IsRP, F.Int(0), ExtractIdAfter(F, LP, TEXT("DA_FamSkillItem_")));
                    FK2Val CB = SelI(F, IsRP, F.Int(0), ExtractIdAfter(F, RP, TEXT("DA_FamSkillItem_")));
                    F.DeclareLocal(TEXT("COk"), BoolT); F.Set(TEXT("COk"), F.Bool(false));
                    F.IfElse(CA == F.Int(0), [&] {
                        F.Set(TEXT("COk"), F.ArrLen(F.Var(TEXT("SIds"))) >= F.Int(2));
                    }, [&] {
                        FK2Val EA, EB;
                        F.SelfCall(TEXT("IsFamTrickEligible"), { FK2Arg::Named(TEXT("TrickID"), CA), FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Param(TEXT("FamCurrentAlcohol"))), FK2Arg::Named(TEXT("FamAlcoholMax"), F.Param(TEXT("FamAlcoholMax"))), FK2Arg::Out(EA, TEXT("bEligible")) });
                        F.SelfCall(TEXT("IsFamTrickEligible"), { FK2Arg::Named(TEXT("TrickID"), CB), FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Param(TEXT("FamCurrentAlcohol"))), FK2Arg::Named(TEXT("FamAlcoholMax"), F.Param(TEXT("FamAlcoholMax"))), FK2Arg::Out(EB, TEXT("bEligible")) });
                        FK2Val SameEx = BOr(F, BAnd(F, F.Param(TEXT("ExcludeA")) == CA, F.Param(TEXT("ExcludeB")) == CB),
                                            BAnd(F, F.Param(TEXT("ExcludeA")) == CB, F.Param(TEXT("ExcludeB")) == CA));
                        F.Set(TEXT("COk"), BAnd(F, BAnd(F, EA, EB), !SameEx));
                    });
                    F.If(F.Var(TEXT("COk")), [&] {
                        F.ArrAdd(F.Var(TEXT("CAs")), CA); F.ArrAdd(F.Var(TEXT("CBs")), CB);
                        F.ArrAdd(F.Var(TEXT("CCs")), CC); F.ArrAdd(F.Var(TEXT("CWs")), CW);
                        F.Set(TEXT("CTotW"), F.Var(TEXT("CTotW")) + CW);
                    });
                });
                F.If(F.ArrLen(F.Var(TEXT("CAs"))) > F.Int(0), [&] {
                    FK2Val RollF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"),
                                          { F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat")), F.Float(0.0f), F.Float(0.9999f) }) * F.Var(TEXT("CTotW"));
                    F.DeclareLocal(TEXT("AccC"), FloatT); F.Set(TEXT("AccC"), F.Float(0.0f));
                    F.ForEach(F.Var(TEXT("CWs")), [&](const FK2Val& Idx, const FK2Val& W) {
                        F.Set(TEXT("AccC"), F.Var(TEXT("AccC")) + W);
                        F.If(RollF < F.Var(TEXT("AccC")), [&] {
                            FK2Val PickA = F.ArrGet(F.Var(TEXT("CAs")), Idx);
                            F.IfElse(PickA == F.Int(0), [&] {
                                FK2Val SL = F.ArrLen(F.Var(TEXT("SIds")));
                                FK2Val I1 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(0), SL - F.Int(1) });
                                FK2Val I2 = (I1 + F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(1), SL - F.Int(1) })) % SL;
                                F.Set(TEXT("OutTrickA"), F.ArrGet(F.Var(TEXT("SIds")), I1));
                                F.Set(TEXT("OutTrickB"), F.ArrGet(F.Var(TEXT("SIds")), I2));
                                FK2Val MatchEx = BAnd(F, BOr(F, BAnd(F, F.Var(TEXT("OutTrickA")) == F.Param(TEXT("ExcludeA")), F.Var(TEXT("OutTrickB")) == F.Param(TEXT("ExcludeB"))),
                                                             BAnd(F, F.Var(TEXT("OutTrickA")) == F.Param(TEXT("ExcludeB")), F.Var(TEXT("OutTrickB")) == F.Param(TEXT("ExcludeA")))),
                                                      SL >= F.Int(3));
                                F.If(MatchEx, [&] {
                                    FK2Val N1 = (I2 + F.Int(1)) % SL, N2 = (I2 + F.Int(2)) % SL;
                                    F.Set(TEXT("OutTrickB"), F.ArrGet(F.Var(TEXT("SIds")), SelI(F, N1 == I1, N2, N1)));
                                });
                                FK2Val CostA, CostB;
                                F.SelfCall(TEXT("GetFamTrickBaseChangeCost"), { FK2Arg::Named(TEXT("TrickID"), F.Var(TEXT("OutTrickA"))), FK2Arg::Out(CostA, TEXT("BaseCost")) });
                                F.SelfCall(TEXT("GetFamTrickBaseChangeCost"), { FK2Arg::Named(TEXT("TrickID"), F.Var(TEXT("OutTrickB"))), FK2Arg::Out(CostB, TEXT("BaseCost")) });
                                F.Set(TEXT("OutBaseChangeCost"), F.Call(MathClass, TEXT("GetRandomPairBaseChangeCost"), { CostA, CostB }));
                            }, [&] {
                                F.Set(TEXT("OutTrickA"), PickA);
                                F.Set(TEXT("OutTrickB"), F.ArrGet(F.Var(TEXT("CBs")), Idx));
                                F.Set(TEXT("OutBaseChangeCost"), F.ArrGet(F.Var(TEXT("CCs")), Idx));
                            });
                            F.Set(TEXT("bIsCombo"), F.Bool(true));
                            F.Set(TEXT("PickedCombo"), F.Bool(true));
                            F.Break();
                        });
                    });
                });
            });

            // Single-trick fallback
            F.IfAnd({ [&] { return !F.Var(TEXT("PickedCombo")); }, [&] { return F.ArrLen(F.Var(TEXT("SIds"))) > F.Int(0); } }, [&] {
                FK2Val RollS = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"),
                                      { F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat")), F.Float(0.0f), F.Float(0.9999f) }) * F.Var(TEXT("STotW"));
                F.DeclareLocal(TEXT("AccS"), FloatT); F.Set(TEXT("AccS"), F.Float(0.0f));
                F.DeclareLocal(TEXT("HitS"), BoolT);  F.Set(TEXT("HitS"), F.Bool(false));
                F.ForEach(F.Var(TEXT("SWs")), [&](const FK2Val& Idx, const FK2Val& W) {
                    F.Set(TEXT("AccS"), F.Var(TEXT("AccS")) + W);
                    F.If(RollS < F.Var(TEXT("AccS")), [&] {
                        F.Set(TEXT("OutTrickA"),         F.ArrGet(F.Var(TEXT("SIds")), Idx));
                        F.Set(TEXT("OutTrickB"),         F.Int(0));
                        F.Set(TEXT("OutBaseChangeCost"), F.ArrGet(F.Var(TEXT("SCosts")), Idx));
                        F.Set(TEXT("bIsCombo"),          F.Bool(false));
                        F.Set(TEXT("HitS"),              F.Bool(true));
                        F.Break();
                    });
                });
                F.If(!F.Var(TEXT("HitS")), [&] {
                    FK2Val LastI = F.ArrLen(F.Var(TEXT("SIds"))) - F.Int(1);
                    F.Set(TEXT("OutTrickA"),         F.ArrGet(F.Var(TEXT("SIds")), LastI));
                    F.Set(TEXT("OutTrickB"),         F.Int(0));
                    F.Set(TEXT("OutBaseChangeCost"), F.ArrGet(F.Var(TEXT("SCosts")), LastI));
                    F.Set(TEXT("bIsCombo"),          F.Bool(false));
                });
            });
        });
        F.End();
    }

    // 14. DrawBaseCardWithDecay(Copies1, Copies2, Copies3, Roll01) -> SkillID: int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DrawBaseCardWithDecay"), Diag, {
            FK2ParamSpec::In(TEXT("Copies1"), IntT),
            FK2ParamSpec::In(TEXT("Copies2"), IntT),
            FK2ParamSpec::In(TEXT("Copies3"), IntT),
            FK2ParamSpec::In(TEXT("Roll01"),  FloatT),
        }, &IntT, TEXT("SkillID"));
        F.DeclareLocal(TEXT("W1"), FloatT); F.Set(TEXT("W1"), F.Float(70.0f));
        F.DeclareLocal(TEXT("W2"), FloatT); F.Set(TEXT("W2"), F.Float(20.0f));
        F.DeclareLocal(TEXT("W3"), FloatT); F.Set(TEXT("W3"), F.Float(10.0f));
        const TCHAR* Rows[3] = { TEXT("DA_SkillItemV2_0001"), TEXT("DA_SkillItemV2_0002"), TEXT("DA_SkillItemV2_0003") };
        const TCHAR* WLoc[3] = { TEXT("W1"), TEXT("W2"), TEXT("W3") };
        const TCHAR* CPar[3] = { TEXT("Copies1"), TEXT("Copies2"), TEXT("Copies3") };
        for (int32 i = 0; i < 3; ++i) {
            F.TryRow(SkillCardsDT, F.Name(Rows[i]), [&](const FK2Val& Row) {
                FK2Val Dec = ExtractJsonFloat(F, Row.Field(TEXT("RawPropsJSON")), TEXT("\"HandCountDrawDecay\": "), TEXT(","), 1.0f);
                F.Set(WLoc[i], F.Call(MathClass, TEXT("CalcHandCountDrawWeight"), { Row.Field(TEXT("RandomDrawRate")), Dec, F.Param(CPar[i]) }));
            });
        }
        FK2Val W12 = F.Var(TEXT("W1")) + F.Var(TEXT("W2"));
        FK2Val Tgt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { F.Param(TEXT("Roll01")), F.Float(0.0f), F.Float(0.9999f) }) * (W12 + F.Var(TEXT("W3")));
        F.Return(SelI(F, Tgt < F.Var(TEXT("W1")), F.Int(1), SelI(F, Tgt < W12, F.Int(2), F.Int(3))));
        F.End();
    }

    // 15. DrawCardForDrink -> (DrawnSkillID, bDiscardedForCoins, DiscardCoins)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DrawCardForDrink"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"),          IntT),
            FK2ParamSpec::In(TEXT("CurrentHandCount"), IntT),
            FK2ParamSpec::In(TEXT("HandLimit"),        IntT),
            FK2ParamSpec::In(TEXT("Copies1"),          IntT),
            FK2ParamSpec::In(TEXT("Copies2"),          IntT),
            FK2ParamSpec::In(TEXT("Copies3"),          IntT),
            FK2ParamSpec::In(TEXT("Roll01"),           FloatT),
            FK2ParamSpec::Out(TEXT("DrawnSkillID"),       IntT),
            FK2ParamSpec::Out(TEXT("bDiscardedForCoins"), BoolT),
            FK2ParamSpec::Out(TEXT("DiscardCoins"),       IntT),
        });
        FK2Val SpecSk, BaseSk;
        F.SelfCall(TEXT("GetDrinkMetadata"), {
            FK2Arg::Named(TEXT("DrinkID"), F.Param(TEXT("DrinkID"))), FK2Arg::Named(TEXT("FamCurrentAlcohol"), F.Int(0)),
            FK2Arg::Out(SpecSk, TEXT("SpecialSkillID")),
        });
        F.SelfCall(TEXT("DrawBaseCardWithDecay"), {
            FK2Arg::Named(TEXT("Copies1"), F.Param(TEXT("Copies1"))), FK2Arg::Named(TEXT("Copies2"), F.Param(TEXT("Copies2"))),
            FK2Arg::Named(TEXT("Copies3"), F.Param(TEXT("Copies3"))), FK2Arg::Named(TEXT("Roll01"),  F.Param(TEXT("Roll01"))),
            FK2Arg::Out(BaseSk, TEXT("SkillID")),
        });
        FK2Val Full = F.Param(TEXT("CurrentHandCount")) >= F.Param(TEXT("HandLimit"));
        F.Set(TEXT("DrawnSkillID"),       SelI(F, SpecSk > F.Int(0), SpecSk, BaseSk));
        F.Set(TEXT("bDiscardedForCoins"), Full);
        F.Set(TEXT("DiscardCoins"),       SelI(F, Full, F.Int(20), F.Int(0)));
        F.End();
    }

    // 16. BuildInitialHand(TrickCount, TrickCountBonus, HandLimit) -> InitialCards: TArray<int32>
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("BuildInitialHand"), Diag, {
            FK2ParamSpec::In(TEXT("TrickCount"),      IntT),
            FK2ParamSpec::In(TEXT("TrickCountBonus"), IntT),
            FK2ParamSpec::In(TEXT("HandLimit"),       IntT),
        }, &IntArr, TEXT("InitialCards"));
        F.DeclareLocal(TEXT("Hand"), IntArr);
        F.DeclareLocal(TEXT("C1"), IntT); F.Set(TEXT("C1"), F.Int(0));
        F.DeclareLocal(TEXT("C2"), IntT); F.Set(TEXT("C2"), F.Int(0));
        F.DeclareLocal(TEXT("C3"), IntT); F.Set(TEXT("C3"), F.Int(0));
        FK2Val RawT = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("TrickCount")) + F.Param(TEXT("TrickCountBonus")), F.Int(0), F.Int(5) });
        FK2Val Tgt  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { RawT, F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("HandLimit")), F.Int(0) }) });
        F.ForRange(F.Int(0), Tgt, [&](const FK2Val&) {
            FK2Val Drawn;
            F.SelfCall(TEXT("DrawBaseCardWithDecay"), {
                FK2Arg::Named(TEXT("Copies1"), F.Var(TEXT("C1"))), FK2Arg::Named(TEXT("Copies2"), F.Var(TEXT("C2"))),
                FK2Arg::Named(TEXT("Copies3"), F.Var(TEXT("C3"))), FK2Arg::Named(TEXT("Roll01"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"))),
                FK2Arg::Out(Drawn, TEXT("SkillID")),
            });
            F.ArrAdd(F.Var(TEXT("Hand")), Drawn);
            F.Set(TEXT("C1"), F.Var(TEXT("C1")) + SelI(F, Drawn == F.Int(1), F.Int(1), F.Int(0)));
            F.Set(TEXT("C2"), F.Var(TEXT("C2")) + SelI(F, Drawn == F.Int(2), F.Int(1), F.Int(0)));
            F.Set(TEXT("C3"), F.Var(TEXT("C3")) + SelI(F, Drawn == F.Int(3), F.Int(1), F.Int(0)));
        });
        F.Return(F.Var(TEXT("Hand")));
        F.End();
    }

    // 17. DrawRandomAvailableActiveCard(Copies1, Copies2, Copies3, Roll01) -> SkillID: int
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DrawRandomAvailableActiveCard"), Diag, {
            FK2ParamSpec::In(TEXT("Copies1"), IntT),
            FK2ParamSpec::In(TEXT("Copies2"), IntT),
            FK2ParamSpec::In(TEXT("Copies3"), IntT),
            FK2ParamSpec::In(TEXT("Roll01"),  FloatT),
        }, &IntT, TEXT("SkillID"));
        F.DeclareLocal(TEXT("CandIDs"), IntArr);
        F.DeclareLocal(TEXT("CandW"),   FloatArr);
        F.DeclareLocal(TEXT("TotW"),    FloatT); F.Set(TEXT("TotW"), F.Float(0.0f));
        F.DeclareLocal(TEXT("Res"),     IntT);   F.Set(TEXT("Res"),  F.Int(1));

        F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& Sk) {
            F.TryRow(SkillCardsDT, Make4DigitRow(F, TEXT("DA_SkillItemV2_"), Sk), [&](const FK2Val& Row) {
                FK2Val Rate = Row.Field(TEXT("RandomDrawRate"));
                F.If(Rate > F.Float(0.0f), [&] {
                    FK2Val Cop = SelI(F, Sk == F.Int(1), F.Param(TEXT("Copies1")),
                                      SelI(F, Sk == F.Int(2), F.Param(TEXT("Copies2")),
                                           SelI(F, Sk == F.Int(3), F.Param(TEXT("Copies3")), F.Int(0))));
                    FK2Val Dec = ExtractJsonFloat(F, Row.Field(TEXT("RawPropsJSON")), TEXT("\"HandCountDrawDecay\": "), TEXT(","), 1.0f);
                    FK2Val W = F.Call(MathClass, TEXT("CalcHandCountDrawWeight"), { Rate, Dec, Cop });
                    F.ArrAdd(F.Var(TEXT("CandIDs")), Sk); F.ArrAdd(F.Var(TEXT("CandW")), W);
                    F.Set(TEXT("TotW"), F.Var(TEXT("TotW")) + W);
                });
            });
        });
        FK2Val Tgt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { F.Param(TEXT("Roll01")), F.Float(0.0f), F.Float(0.9999f) }) * F.Var(TEXT("TotW"));
        F.DeclareLocal(TEXT("Acc"), FloatT); F.Set(TEXT("Acc"), F.Float(0.0f));
        F.ForEach(F.Var(TEXT("CandW")), [&](const FK2Val& Idx, const FK2Val& W) {
            F.Set(TEXT("Acc"), F.Var(TEXT("Acc")) + W);
            F.If(Tgt < F.Var(TEXT("Acc")), [&] {
                F.Set(TEXT("Res"), F.ArrGet(F.Var(TEXT("CandIDs")), Idx));
                F.Break();
            });
        });
        F.Return(F.Var(TEXT("Res")));
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(false);
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
