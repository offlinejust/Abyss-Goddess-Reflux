#include "DGRK2CombatAV.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {
namespace {

FK2Val SelStr(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val SelInt(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val Pad3(FK2Builder& F, const FK2Val& Num) {
    FK2Val S = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Num });
    FK2Val P = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftPad"), {
        FK2Arg::Named(TEXT("SourceString"), S), FK2Arg::Named(TEXT("ChCount"), F.Int(3)),
    });
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
        FK2Arg::Named(TEXT("SourceString"), P), FK2Arg::Named(TEXT("From"), F.Str(TEXT(" "))), FK2Arg::Named(TEXT("To"), F.Str(TEXT("0"))),
    });
}
FK2Val ToNm(FK2Builder& F, const FK2Val& S) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { S });
}
FK2Val PickList(FK2Builder& F, const TArray<const TCHAR*>& Items) {
    FK2Val R = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(Items.Num()) });
    FK2Val Cur = F.Str(Items.Last());
    for (int32 i = Items.Num() - 2; i >= 0; --i)
        Cur = SelStr(F, R == F.Int(i), F.Str(Items[i]), Cur);
    return Cur;
}

} // namespace

bool AddDialogueHelperFunctions(UBlueprint* GMBP, FString& OutErr) {
    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType NameT = FK2Emitter::PinName();

    // 1. ComputeFemmePhase(Level, Round, FamAlcohol) -> Phase (0..4, pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ComputeFemmePhase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("Round"), IntT), FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::Out(TEXT("Phase"), IntT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val L = F.Param(TEXT("Level")), R = F.Param(TEXT("Round")), A = F.Param(TEXT("FamAlcohol"));
        FK2Val IsP4 = F.BoolOr(L == F.Int(4), F.BoolAnd(L >= F.Int(5), F.BoolAnd(R > F.Int(0), (R % F.Int(10)) == F.Int(0))));
        FK2Val PL1 = SelInt(F, A >= F.Int(9), F.Int(1), F.Int(0));
        FK2Val PL2 = SelInt(F, A >= F.Int(27), F.Int(2), PL1);
        FK2Val PL3 = SelInt(F, A >= F.Int(41), F.Int(3), SelInt(F, A >= F.Int(27), F.Int(2), SelInt(F, A >= F.Int(14), F.Int(1), F.Int(0))));
        FK2Val PL5 = SelInt(F, A >= F.Int(55), F.Int(3), SelInt(F, A >= F.Int(36), F.Int(2), SelInt(F, A >= F.Int(19), F.Int(1), F.Int(0))));
        FK2Val Out = SelInt(F, L <= F.Int(1), PL1,
                            SelInt(F, L == F.Int(2), PL2,
                                   SelInt(F, L == F.Int(3), PL3,
                                          SelInt(F, IsP4, F.Int(4), PL5))));
        F.Set(TEXT("Phase"), Out);
        F.End();
    }

    // 2. PickBattlePhaseLine(CategoryPrefix, Phase, CountP01, CountP23, CountP4, bUsePhase020) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickBattlePhaseLine"), Diag, {
            FK2ParamSpec::In(TEXT("CategoryPrefix"), StrT), FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::In(TEXT("CountP01"), IntT),       FK2ParamSpec::In(TEXT("CountP23"), IntT),
            FK2ParamSpec::In(TEXT("CountP4"), IntT),        FK2ParamSpec::In(TEXT("bUsePhase020"), BoolT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Ph = F.Param(TEXT("Phase"));
        FK2Val IsP4 = Ph >= F.Int(4);
        FK2Val UseP23 = F.BoolAnd(F.Param(TEXT("bUsePhase020")), !(Ph <= F.Int(1)));
        FK2Val Tag = SelStr(F, IsP4, F.Str(TEXT("_PHASE040_")), SelStr(F, UseP23, F.Str(TEXT("_PHASE020_")), F.Str(TEXT("_PHASE000_"))));
        FK2Val Cnt = SelInt(F, IsP4, F.Param(TEXT("CountP4")), SelInt(F, UseP23, F.Param(TEXT("CountP23")), F.Param(TEXT("CountP01"))));
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { Cnt });
        F.Set(TEXT("LocRowName"), ToNm(F, F.Param(TEXT("CategoryPrefix")) + Tag + Pad3(F, Rnd * F.Int(10))));
        F.End();
    }

    // 3. PickBottleWaitLine(Level, Phase, FamAlcohol, FamAlcoholMax) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickBottleWaitLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),      FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"), IntT), FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val L = F.Param(TEXT("Level")), Ph = F.Param(TEXT("Phase"));
        FK2Val Pref = SelStr(F, Ph == F.Int(0), F.Str(TEXT("BATTLE_BOTTLE_PHASE000_")),
                             SelStr(F, Ph == F.Int(1), F.Str(TEXT("BATTLE_BOTTLE_PHASE010_")),
                                    SelStr(F, Ph == F.Int(2), F.Str(TEXT("BATTLE_BOTTLE_PHASE020_")),
                                           SelStr(F, Ph == F.Int(3), F.Str(TEXT("BATTLE_BOTTLE_PHASE030_")), F.Str(TEXT("BATTLE_BOTTLE_PHASE040_"))))));
        FK2Val P0Cnt = SelInt(F, F.BoolOr(L <= F.Int(1), F.BoolOr(L == F.Int(2), L == F.Int(3))), F.Int(5), F.Int(10));
        FK2Val Cnt = SelInt(F, Ph == F.Int(0), P0Cnt,
                            SelInt(F, Ph == F.Int(1), F.Int(3),
                                   SelInt(F, F.BoolOr(Ph == F.Int(2), Ph == F.Int(3)), F.Int(4), F.Int(5))));
        FK2Val P0Base = SelInt(F, L <= F.Int(1), F.Int(0),
                               SelInt(F, L == F.Int(2), F.Int(100),
                                      SelInt(F, L == F.Int(3), F.Int(200), F.Int(400))));
        FK2Val P4Base = SelInt(F, (F.Param(TEXT("FamAlcohol")) * F.Int(2)) >= F.Param(TEXT("FamAlcoholMax")), F.Int(100), F.Int(0));
        FK2Val Base = SelInt(F, Ph == F.Int(0), P0Base, SelInt(F, F.BoolOr(Ph == F.Int(1), F.BoolOr(Ph == F.Int(2), Ph == F.Int(3))), F.Int(0), P4Base));
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { Cnt });
        F.Set(TEXT("LocRowName"), ToNm(F, Pref + Pad3(F, Rnd * F.Int(10) + Base)));
        F.End();
    }

    // 4. PickSuggestTrickLine(TrickA, TrickB) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickSuggestTrickLine"), Diag, {
            FK2ParamSpec::In(TEXT("TrickA"), IntT), FK2ParamSpec::In(TEXT("TrickB"), IntT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        struct FTP { int32 Id; const TCHAR* Pref; };
        static const FTP Map[] = {
            { 1, TEXT("BATTLE_F-TRICK_DOUBLE_") },     { 2, TEXT("BATTLE_F-TRICK_TRIPLE_") },
            { 3, TEXT("BATTLE_F-TRICK_CHASER_") },     { 4, TEXT("BATTLE_F-TRICK_SPIRYTUS_") },
            { 5, TEXT("BATTLE_F-TRICK_SEVEN_") },      { 6, TEXT("BATTLE_F-TRICK_ASTARQUIL_") },
            { 7, TEXT("BATTLE_F-TRICK_CHAOS_") },      { 8, TEXT("BATTLE_F-TRICK_SUDDENDEATH_") },
            { 9, TEXT("BATTLE_F-TRICK_FOG_") },        { 11, TEXT("BATTLE_F-TRICK_ARMAGEDDON_") },
            { 12, TEXT("BATTLE_F-TRICK_LIMIT_") },     { 13, TEXT("BATTLE_F-TRICK_DECREE_") },
            { 14, TEXT("BATTLE_F-TRICK_LAST_") },      { 15, TEXT("BATTLE_F-TRICK_HANGOVER_") },
            { 16, TEXT("BATTLE_F-TRICK_BLIND_") },     { 17, TEXT("BATTLE_F-TRICK_BLESS_") },
            { 18, TEXT("BATTLE_F-TRICK_NG_") },        { 19, TEXT("BATTLE_F-TRICK_TAX_") },
        };
        FK2Val SingleP = F.Str(TEXT("BATTLE_F-TRICK_DOUBLE_"));
        for (const FTP& M : Map) SingleP = SelStr(F, F.Param(TEXT("TrickA")) == F.Int(M.Id), F.Str(M.Pref), SingleP);
        FK2Val SingleRow = SingleP + Pad3(F, F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(2) }) * F.Int(10));
        FK2Val ComboRow  = F.Str(TEXT("BATTLE_F-TRICK_COMBO_")) + Pad3(F, F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(10) }) * F.Int(10));
        F.Set(TEXT("LocRowName"), ToNm(F, SelStr(F, F.Param(TEXT("TrickB")) >= F.Int(1), ComboRow, SingleRow)));
        F.End();
    }

    // 5. PickPlayerCardLine(CardPrefix) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickPlayerCardLine"), Diag, {
            FK2ParamSpec::In(TEXT("CardPrefix"), StrT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(4) });
        F.Set(TEXT("LocRowName"), ToNm(F, F.Param(TEXT("CardPrefix")) + Pad3(F, Rnd * F.Int(10))));
        F.End();
    }

    // 6. PickWinPukeLine(Level, Phase, bIsOverkill) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickWinPukeLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("Phase"), IntT), FK2ParamSpec::In(TEXT("bIsOverkill"), BoolT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Ge4 = F.Param(TEXT("Level")) >= F.Int(4);
        FK2Val OkOut = SelStr(F, Ge4, F.Str(TEXT("None")), PickList(F, { TEXT("BATTLE_WIN_PHASE010_010"), TEXT("BATTLE_WIN_PHASE010_030") }));
        FK2Val NP0   = PickList(F, { TEXT("BATTLE_WIN_PHASE000_000"), TEXT("BATTLE_WIN_PHASE000_010"), TEXT("BATTLE_WIN_PHASE000_020") });
        FK2Val NP13  = PickList(F, { TEXT("BATTLE_WIN_PHASE010_000"), TEXT("BATTLE_WIN_PHASE010_020"), TEXT("BATTLE_WIN_PHASE010_040") });
        FK2Val NP4   = PickList(F, { TEXT("BATTLE_WIN_PHASE040_000"), TEXT("BATTLE_WIN_PHASE040_010") });
        FK2Val NormOut = SelStr(F, F.BoolOr(Ge4, F.Param(TEXT("Phase")) >= F.Int(4)), NP4,
                                SelStr(F, F.Param(TEXT("Phase")) == F.Int(0), NP0, NP13));
        F.Set(TEXT("LocRowName"), ToNm(F, SelStr(F, F.Param(TEXT("bIsOverkill")), OkOut, NormOut)));
        F.End();
    }

    // 7. PickPostWinGreetingLine(Level) -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickPostWinGreetingLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Hi = PickList(F, { TEXT("BAR_F_START000_PHASE000_040"), TEXT("BAR_F_START000_PHASE000_070"), TEXT("BAR_F_START000_PHASE000_080") });
        FK2Val Lo = PickList(F, {
            TEXT("BAR_F_START000_PHASE000_000"), TEXT("BAR_F_START000_PHASE000_010"), TEXT("BAR_F_START000_PHASE000_020"),
            TEXT("BAR_F_START000_PHASE000_030"), TEXT("BAR_F_START000_PHASE000_050"), TEXT("BAR_F_START000_PHASE000_060"),
            TEXT("BAR_F_START000_PHASE000_090"), TEXT("BAR_F_START000_PHASE000_100"),
        });
        F.Set(TEXT("LocRowName"), ToNm(F, SelStr(F, F.Param(TEXT("Level")) >= F.Int(4), Hi, Lo)));
        F.End();
    }

    // 8. PickDrawLine() -> LocRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickDrawLine"), Diag, { FK2ParamSpec::Out(TEXT("LocRowName"), NameT) });
        F.Set(TEXT("LocRowName"), ToNm(F, PickList(F, {
            TEXT("BATTLE_DRAW_000"), TEXT("BATTLE_DRAW_010"), TEXT("BATTLE_DRAW_020"), TEXT("BATTLE_DRAW_030"), TEXT("BATTLE_DRAW_040"),
        })));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRK2
