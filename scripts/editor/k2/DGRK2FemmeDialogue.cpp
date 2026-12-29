#include "DGRK2CombatAV.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {
namespace {

FK2Val Pad3(FK2Builder& F, const FK2Val& Num) {
    FK2Val P = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftPad"), {
        FK2Arg::Named(TEXT("SourceString"), K2Ops::IntToString(F, Num)),
        FK2Arg::Named(TEXT("ChCount"), F.Int(3)),
    });
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
        FK2Arg::Named(TEXT("SourceString"), P), FK2Arg::Named(TEXT("From"), F.Str(TEXT(" "))), FK2Arg::Named(TEXT("To"), F.Str(TEXT("0"))),
    });
}

FK2Val PickList(FK2Builder& F, const TArray<const TCHAR*>& Items) {
    FK2Val R = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(Items.Num()) });
    FK2Val Cur = F.Str(Items.Last());
    for (int32 i = Items.Num() - 2; i >= 0; --i) {
        Cur = K2Ops::SelectString(F, R == i, F.Str(Items[i]), Cur);
    }
    return Cur;
}

} // namespace

bool AddDialogueHelperFunctions(UBlueprint* GMBP, UClass* MathClass, FString& OutErr) {
    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType NameT = FK2Emitter::PinName();

    // 1. ComputeFemmePhase(Level, Round, FamAlcohol) -> Phase (pure delegate to BattleMath SSOT)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ComputeFemmePhase"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("Round"), IntT), FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::Out(TEXT("Phase"), IntT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val Ph;
        F.Call(MathClass, TEXT("ComputeFemmePhase"), {
            FK2Arg::Named(TEXT("Level"),      F.Param(TEXT("Level"))),
            FK2Arg::Named(TEXT("Round"),      F.Param(TEXT("Round"))),
            FK2Arg::Named(TEXT("FamAlcohol"), F.Param(TEXT("FamAlcohol"))),
            FK2Arg::Out(Ph, TEXT("Phase")),
        });
        F.Set(TEXT("Phase"), Ph);
        F.End();
    }

    // 2. PickBattlePhaseLine
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickBattlePhaseLine"), Diag, {
            FK2ParamSpec::In(TEXT("CategoryPrefix"), StrT), FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::In(TEXT("CountP01"), IntT),       FK2ParamSpec::In(TEXT("CountP23"), IntT),
            FK2ParamSpec::In(TEXT("CountP4"), IntT),        FK2ParamSpec::In(TEXT("bUsePhase020"), BoolT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Ph     = F.Param(TEXT("Phase"));
        FK2Val IsP4   = Ph >= 4;
        FK2Val UseP23 = F.BoolAnd(F.Param(TEXT("bUsePhase020")), !(Ph <= 1));
        FK2Val Tag    = K2Ops::SelectString(F, IsP4, F.Str(TEXT("_PHASE040_")),
                        K2Ops::SelectString(F, UseP23, F.Str(TEXT("_PHASE020_")), F.Str(TEXT("_PHASE000_"))));
        FK2Val Cnt    = K2Ops::SelectInt(F, IsP4, F.Param(TEXT("CountP4")),
                        K2Ops::SelectInt(F, UseP23, F.Param(TEXT("CountP23")), F.Param(TEXT("CountP01"))));
        FK2Val Rnd    = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { Cnt });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, F.Param(TEXT("CategoryPrefix")) + Tag + Pad3(F, Rnd * 10)));
        F.End();
    }

    // 3. PickBottleWaitLine
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickBottleWaitLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),      FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"), IntT), FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val L = F.Param(TEXT("Level")), Ph = F.Param(TEXT("Phase"));
        FK2Val Pref = K2Ops::SelectString(F, Ph == 0, F.Str(TEXT("BATTLE_BOTTLE_PHASE000_")),
                      K2Ops::SelectString(F, Ph == 1, F.Str(TEXT("BATTLE_BOTTLE_PHASE010_")),
                      K2Ops::SelectString(F, Ph == 2, F.Str(TEXT("BATTLE_BOTTLE_PHASE020_")),
                      K2Ops::SelectString(F, Ph == 3, F.Str(TEXT("BATTLE_BOTTLE_PHASE030_")), F.Str(TEXT("BATTLE_BOTTLE_PHASE040_"))))));
        FK2Val P0Cnt  = K2Ops::SelectInt(F, F.BoolOr(L <= 1, F.BoolOr(L == 2, L == 3)), F.Int(5), F.Int(10));
        FK2Val Cnt    = K2Ops::SelectInt(F, Ph == 0, P0Cnt,
                        K2Ops::SelectInt(F, Ph == 1, F.Int(3),
                        K2Ops::SelectInt(F, F.BoolOr(Ph == 2, Ph == 3), F.Int(4), F.Int(5))));
        FK2Val P0Base = K2Ops::SelectInt(F, L <= 1, F.Int(0),
                        K2Ops::SelectInt(F, L == 2, F.Int(100),
                        K2Ops::SelectInt(F, L == 3, F.Int(200), F.Int(400))));
        FK2Val P4Base = K2Ops::SelectInt(F, (F.Param(TEXT("FamAlcohol")) * 2) >= F.Param(TEXT("FamAlcoholMax")), F.Int(100), F.Int(0));
        FK2Val Base   = K2Ops::SelectInt(F, Ph == 0, P0Base,
                        K2Ops::SelectInt(F, F.BoolOr(Ph == 1, F.BoolOr(Ph == 2, Ph == 3)), F.Int(0), P4Base));
        FK2Val Rnd    = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { Cnt });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, Pref + Pad3(F, (Rnd * 10) + Base)));
        F.End();
    }

    // 4. PickSuggestTrickLine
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
        for (const FTP& M : Map) {
            SingleP = K2Ops::SelectString(F, F.Param(TEXT("TrickA")) == M.Id, F.Str(M.Pref), SingleP);
        }
        FK2Val SingleRow = SingleP + Pad3(F, F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(2) }) * 10);
        FK2Val ComboRow  = F.Str(TEXT("BATTLE_F-TRICK_COMBO_")) + Pad3(F, F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(10) }) * 10);
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, K2Ops::SelectString(F, F.Param(TEXT("TrickB")) >= 1, ComboRow, SingleRow)));
        F.End();
    }

    // 5. PickPlayerCardLine
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickPlayerCardLine"), Diag, {
            FK2ParamSpec::In(TEXT("CardPrefix"), StrT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(4) });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, F.Param(TEXT("CardPrefix")) + Pad3(F, Rnd * 10)));
        F.End();
    }

    // 6. PickWinPukeLine
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickWinPukeLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("Phase"), IntT), FK2ParamSpec::In(TEXT("bIsOverkill"), BoolT),
            FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Ge4   = F.Param(TEXT("Level")) >= 4;
        FK2Val OkOut = K2Ops::SelectString(F, Ge4, F.Str(TEXT("None")), PickList(F, { TEXT("BATTLE_WIN_PHASE010_010"), TEXT("BATTLE_WIN_PHASE010_030") }));
        FK2Val NP0   = PickList(F, { TEXT("BATTLE_WIN_PHASE000_000"), TEXT("BATTLE_WIN_PHASE000_010"), TEXT("BATTLE_WIN_PHASE000_020") });
        FK2Val NP13  = PickList(F, { TEXT("BATTLE_WIN_PHASE010_000"), TEXT("BATTLE_WIN_PHASE010_020"), TEXT("BATTLE_WIN_PHASE010_040") });
        FK2Val NP4   = PickList(F, { TEXT("BATTLE_WIN_PHASE000_010"), TEXT("BATTLE_WIN_PHASE000_020") });
        FK2Val NormOut = K2Ops::SelectString(F, F.BoolOr(Ge4, F.Param(TEXT("Phase")) >= 4), NP4,
                         K2Ops::SelectString(F, F.Param(TEXT("Phase")) == 0, NP0, NP13));
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, K2Ops::SelectString(F, F.Param(TEXT("bIsOverkill")), OkOut, NormOut)));
        F.End();
    }

    // 7. PickPostWinGreetingLine & 8. PickDrawLine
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
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, K2Ops::SelectString(F, F.Param(TEXT("Level")) >= 4, Hi, Lo)));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickDrawLine"), Diag, { FK2ParamSpec::Out(TEXT("LocRowName"), NameT) });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, PickList(F, {
            TEXT("BATTLE_DRAW_000"), TEXT("BATTLE_DRAW_010"), TEXT("BATTLE_DRAW_020"), TEXT("BATTLE_DRAW_030"), TEXT("BATTLE_DRAW_040"),
        })));
        F.End();
    }

    // 9. PickChoiceShotLine(bIsFirstTurn) — Turn 1: _000; Turn 2+: _010..050 (matches original DGR CS_Battle_Glass_Wait_Select)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickChoiceShotLine"), Diag, {
            FK2ParamSpec::In(TEXT("bIsFirstTurn"), BoolT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Rest = PickList(F, {
            TEXT("BATTLE_B-CHOICE_PHASE000_010"), TEXT("BATTLE_B-CHOICE_PHASE000_020"),
            TEXT("BATTLE_B-CHOICE_PHASE000_030"), TEXT("BATTLE_B-CHOICE_PHASE000_040"), TEXT("BATTLE_B-CHOICE_PHASE000_050"),
        });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, K2Ops::SelectString(F, F.Param(TEXT("bIsFirstTurn")), F.Str(TEXT("BATTLE_B-CHOICE_PHASE000_000")), Rest)));
        F.End();
    }

    // 10. PickPlayerTrickWaitLine(Phase) (12 lines: BATTLE_D-TRICK_PHASE000/020/040_000..030)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickPlayerTrickWaitLine"), Diag, {
            FK2ParamSpec::In(TEXT("Phase"), IntT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Ph = F.Param(TEXT("Phase"));
        FK2Val Tag = K2Ops::SelectString(F, Ph >= 4, F.Str(TEXT("BATTLE_D-TRICK_PHASE040_")),
                     K2Ops::SelectString(F, Ph >= 2, F.Str(TEXT("BATTLE_D-TRICK_PHASE020_")), F.Str(TEXT("BATTLE_D-TRICK_PHASE000_"))));
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), { F.Int(4) });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, Tag + Pad3(F, Rnd * 10)));
        F.End();
    }

    // 11. PickReturnAfterDefeatLine(Level) — L4 ONLY: _030/_040/_050; L1-L3: _000/_010/_020/_040/_060 (original DGR CS_Battle_Win)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickReturnAfterDefeatLine"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::Out(TEXT("LocRowName"), NameT),
        });
        FK2Val Hi = PickList(F, { TEXT("BAR_F_START010_PHASE000_030"), TEXT("BAR_F_START010_PHASE000_040"), TEXT("BAR_F_START010_PHASE000_050") });
        FK2Val Lo = PickList(F, {
            TEXT("BAR_F_START010_PHASE000_000"), TEXT("BAR_F_START010_PHASE000_010"), TEXT("BAR_F_START010_PHASE000_020"),
            TEXT("BAR_F_START010_PHASE000_040"), TEXT("BAR_F_START010_PHASE000_060"),
        });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, K2Ops::SelectString(F, F.Param(TEXT("Level")) >= 4, Hi, Lo)));
        F.End();
    }

    // 12. PickPukeyKissCardLine (4 lines: BATTLE_TRICK_PUKEYKISS_001/011/021/031 on card play)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickPukeyKissCardLine"), Diag, { FK2ParamSpec::Out(TEXT("LocRowName"), NameT) });
        F.Set(TEXT("LocRowName"), K2Ops::StringToName(F, PickList(F, {
            TEXT("BATTLE_TRICK_PUKEYKISS_001"), TEXT("BATTLE_TRICK_PUKEYKISS_011"),
            TEXT("BATTLE_TRICK_PUKEYKISS_021"), TEXT("BATTLE_TRICK_PUKEYKISS_031"),
        })));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRK2
