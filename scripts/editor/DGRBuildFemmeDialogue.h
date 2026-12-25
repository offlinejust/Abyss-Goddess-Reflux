#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRFemmeDialogue {

namespace Detail {

inline UEdGraphPin* MakeFormatRow(UEdGraph* G, UEdGraphPin* PrefixStr, UEdGraphPin* IndexInt, int32 BaseVal, int32 Step, int32 X, int32 Y) {
    auto* Mul = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_IntInt"), X, Y);
    DGRBP::Connect(IndexInt, Mul->FindPin(TEXT("A")));
    Mul->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Step);

    UEdGraphPin* NumPin = Mul->GetReturnValuePin();
    if (BaseVal != 0) {
        auto* Add = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), X + 140, Y);
        DGRBP::Connect(NumPin, Add->FindPin(TEXT("A")));
        Add->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(BaseVal);
        NumPin = Add->GetReturnValuePin();
    }

    auto* Str = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X + 280, Y);
    DGRBP::Connect(NumPin, Str->FindPin(TEXT("InInt")));
    auto* Pad = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("LeftPad"), X + 420, Y);
    DGRBP::Connect(Str->GetReturnValuePin(), Pad->FindPin(TEXT("SourceString")));
    Pad->FindPin(TEXT("ChCount"))->DefaultValue = TEXT("3");
    auto* Zero = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"), X + 580, Y);
    DGRBP::Connect(Pad->GetReturnValuePin(), Zero->FindPin(TEXT("SourceString")));
    Zero->FindPin(TEXT("From"))->DefaultValue = TEXT(" ");
    Zero->FindPin(TEXT("To"))->DefaultValue = TEXT("0");

    auto* Cat = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + 760, Y);
    DGRBP::Connect(PrefixStr, Cat->FindPin(TEXT("A")));
    DGRBP::Connect(Zero->GetReturnValuePin(), Cat->FindPin(TEXT("B")));
    return Cat->GetReturnValuePin();
}

inline UEdGraphPin* PickFromList(UEdGraph* G, const TArray<FString>& Items, int32 X, int32 Y) {
    auto* Rand = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), X, Y);
    Rand->FindPin(TEXT("Max"))->DefaultValue = FString::FromInt(Items.Num());
    UEdGraphPin* Out = nullptr;
    for (int32 i = Items.Num() - 1; i >= 0; --i) {
        if (!Out) {
            auto* Lit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 220, Y + i * 60);
            Lit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
            Lit->FindPin(TEXT("A"))->DefaultValue = Items[i];
            Out = Lit->GetReturnValuePin();
        } else {
            auto* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), X + 180, Y + i * 60);
            DGRBP::Connect(Rand->GetReturnValuePin(), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            auto* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 360, Y + i * 60);
            DGRBP::Connect(Eq->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
            Sel->FindPin(TEXT("A"))->DefaultValue = Items[i];
            DGRBP::Connect(Out, Sel->FindPin(TEXT("B")));
            Out = Sel->GetReturnValuePin();
        }
    }
    return Out;
}

inline UEdGraphPin* IntCmp(UEdGraph* G, const TCHAR* Fn, UEdGraphPin* A, int32 BVal, int32 X, int32 Y) {
    auto* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Fn, X, Y);
    DGRBP::Connect(A, N->FindPin(TEXT("A")));
    N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(BVal);
    return N->GetReturnValuePin();
}

inline UEdGraphPin* SelStr(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* DefA, const TCHAR* DefB, int32 X, int32 Y) {
    auto* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else if (DefA) N->FindPin(TEXT("A"))->DefaultValue = DefA;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else if (DefB) N->FindPin(TEXT("B"))->DefaultValue = DefB;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* SelInt(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, UEdGraphPin* B, int32 DefA, int32 DefB, int32 X, int32 Y) {
    auto* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(DefA);
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(DefB);
    return N->GetReturnValuePin();
}

inline UEdGraphPin* ToName(UEdGraph* G, UEdGraphPin* StrPin, int32 X, int32 Y) {
    auto* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X, Y);
    DGRBP::Connect(StrPin, N->FindPin(TEXT("InString")));
    return N->GetReturnValuePin();
}

} // namespace Detail

// Build pure/callable helper functions directly on BP_DGR_GameManager matching original DGR CS_Battle_*.json pools.
inline bool AddDialogueHelperFunctions(UBlueprint* GMBP, FString& OutErr) {
    (void)OutErr;
    const FEdGraphPinType IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
    const FEdGraphPinType BoolT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean);
    const FEdGraphPinType NameT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name);

    // 1. ComputeFemmePhase(Level, Round, FamAlcohol) -> Phase (0..4) strictly per CT_MovieSource_Fam_V3.json
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ComputeFemmePhase"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* Lvl = Entry->CreateUserDefinedPin(TEXT("Level"), IntT, EGPD_Output);
        UEdGraphPin* Rnd = Entry->CreateUserDefinedPin(TEXT("Round"), IntT, EGPD_Output);
        UEdGraphPin* Alc = Entry->CreateUserDefinedPin(TEXT("FamAlcohol"), IntT, EGPD_Output);

        UEdGraphPin* IsL1 = Detail::IntCmp(G, TEXT("LessEqual_IntInt"), Lvl, 1, 200, 0);
        UEdGraphPin* IsL2 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Lvl, 2, 200, 70);
        UEdGraphPin* IsL3 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Lvl, 3, 200, 140);
        UEdGraphPin* IsL4 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Lvl, 4, 200, 210);
        UEdGraphPin* GeL5 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Lvl, 5, 200, 280);

        auto* Mod10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 200, 350);
        DGRBP::Connect(Rnd, Mod10->FindPin(TEXT("A"))); Mod10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        auto* RndPos = Detail::IntCmp(G, TEXT("Greater_IntInt"), Rnd, 0, 200, 420);
        auto* Mod0 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Mod10->GetReturnValuePin(), 0, 380, 350);
        auto* AndM1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 380);
        DGRBP::Connect(RndPos, AndM1->FindPin(TEXT("A"))); DGRBP::Connect(Mod0, AndM1->FindPin(TEXT("B")));
        auto* IsM10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 700, 340);
        DGRBP::Connect(GeL5, IsM10->FindPin(TEXT("A"))); DGRBP::Connect(AndM1->GetReturnValuePin(), IsM10->FindPin(TEXT("B")));
        auto* IsP4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 860, 260);
        DGRBP::Connect(IsL4, IsP4->FindPin(TEXT("A"))); DGRBP::Connect(IsM10->GetReturnValuePin(), IsP4->FindPin(TEXT("B")));

        UEdGraphPin* Ge9  = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 9,  400, 0);
        UEdGraphPin* Ge14 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 14, 400, 60);
        UEdGraphPin* Ge19 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 19, 400, 120);
        UEdGraphPin* Ge27 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 27, 400, 180);
        UEdGraphPin* Ge36 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 36, 400, 240);
        UEdGraphPin* Ge41 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 41, 400, 300);
        UEdGraphPin* Ge55 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Alc, 55, 400, 360);

        UEdGraphPin* P_L1 = Detail::SelInt(G, Ge9, nullptr, nullptr, 1, 0, 960, 0);
        UEdGraphPin* P_L2 = Detail::SelInt(G, Ge27, nullptr, P_L1, 2, 0, 1120, 60);
        UEdGraphPin* P_L3a = Detail::SelInt(G, Ge14, nullptr, nullptr, 1, 0, 960, 120);
        UEdGraphPin* P_L3b = Detail::SelInt(G, Ge27, nullptr, P_L3a, 2, 0, 1120, 120);
        UEdGraphPin* P_L3 = Detail::SelInt(G, Ge41, nullptr, P_L3b, 3, 0, 1280, 120);
        UEdGraphPin* P_L5a = Detail::SelInt(G, Ge19, nullptr, nullptr, 1, 0, 960, 200);
        UEdGraphPin* P_L5b = Detail::SelInt(G, Ge36, nullptr, P_L5a, 2, 0, 1120, 200);
        UEdGraphPin* P_L5 = Detail::SelInt(G, Ge55, nullptr, P_L5b, 3, 0, 1280, 200);

        UEdGraphPin* Out = Detail::SelInt(G, IsP4->GetReturnValuePin(), nullptr, P_L5, 4, 0, 1480, 200);
        Out = Detail::SelInt(G, IsL3, P_L3, Out, 0, 0, 1640, 140);
        Out = Detail::SelInt(G, IsL2, P_L2, Out, 0, 0, 1800, 80);
        Out = Detail::SelInt(G, IsL1, P_L1, Out, 0, 0, 1960, 20);

        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2180, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(Out, Res->CreateUserDefinedPin(TEXT("Phase"), IntT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 2. PickBattlePhaseLine(CategoryPrefix, Phase, CountP01, CountP23, CountP4) -> LocRowName
    //    Covers CS_Battle_Bottle_Confirm (4/4/6), CS_Battle_Bottle_Cancel (4/4/6), CS_Battle_Cheers (5/6/6),
    //    CS_Battle_Drink_High (5/5/6), CS_Battle_Drink_Low (4/4/4)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickBattlePhaseLine"), Entry);
        UEdGraphPin* CatPref = Entry->CreateUserDefinedPin(TEXT("CategoryPrefix"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* Phase = Entry->CreateUserDefinedPin(TEXT("Phase"), IntT, EGPD_Output);
        UEdGraphPin* C01 = Entry->CreateUserDefinedPin(TEXT("CountP01"), IntT, EGPD_Output);
        UEdGraphPin* C23 = Entry->CreateUserDefinedPin(TEXT("CountP23"), IntT, EGPD_Output);
        UEdGraphPin* C4  = Entry->CreateUserDefinedPin(TEXT("CountP4"), IntT, EGPD_Output);
        UEdGraphPin* HasP23 = Entry->CreateUserDefinedPin(TEXT("bUsePhase020"), BoolT, EGPD_Output);

        UEdGraphPin* IsP4 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Phase, 4, 240, 80);
        UEdGraphPin* Le1 = Detail::IntCmp(G, TEXT("LessEqual_IntInt"), Phase, 1, 240, 160);

        auto* UseP23 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 440, 160);
        auto* NotLe1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 420, 220);
        DGRBP::Connect(Le1, NotLe1->FindPin(TEXT("A")));
        DGRBP::Connect(HasP23, UseP23->FindPin(TEXT("A")));
        DGRBP::Connect(NotLe1->GetReturnValuePin(), UseP23->FindPin(TEXT("B")));

        UEdGraphPin* PhTag = Detail::SelStr(G, UseP23->GetReturnValuePin(), nullptr, nullptr, TEXT("_PHASE020_"), TEXT("_PHASE000_"), 640, 140);
        PhTag = Detail::SelStr(G, IsP4, nullptr, PhTag, TEXT("_PHASE040_"), nullptr, 820, 100);

        UEdGraphPin* Cnt = Detail::SelInt(G, UseP23->GetReturnValuePin(), C23, C01, 4, 4, 640, 280);
        Cnt = Detail::SelInt(G, IsP4, C4, Cnt, 4, 4, 820, 240);

        auto* PrefFull = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1020, 100);
        DGRBP::Connect(CatPref, PrefFull->FindPin(TEXT("A")));
        DGRBP::Connect(PhTag, PrefFull->FindPin(TEXT("B")));

        auto* Rand = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), 1020, 240);
        DGRBP::Connect(Cnt, Rand->FindPin(TEXT("Max")));

        UEdGraphPin* RowStr = Detail::MakeFormatRow(G, PrefFull->GetReturnValuePin(), Rand->GetReturnValuePin(), 0, 10, 1220, 160);
        UEdGraphPin* RowNm = Detail::ToName(G, RowStr, 2060, 160);

        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2280, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 3. PickBottleWaitLine(Level, Phase, FamAlcohol, FamAlcoholMax) -> LocRowName
    //    Strictly per CS_Battle_Bottle_Wait_Select.json (all 46 non-story battle lines!)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickBottleWaitLine"), Entry);
        UEdGraphPin* Lvl = Entry->CreateUserDefinedPin(TEXT("Level"), IntT, EGPD_Output);
        UEdGraphPin* Ph = Entry->CreateUserDefinedPin(TEXT("Phase"), IntT, EGPD_Output);
        UEdGraphPin* Alc = Entry->CreateUserDefinedPin(TEXT("FamAlcohol"), IntT, EGPD_Output);
        UEdGraphPin* MaxA = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), IntT, EGPD_Output);

        UEdGraphPin* IsP0 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Ph, 0, 200, 0);
        UEdGraphPin* IsP1 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Ph, 1, 200, 70);
        UEdGraphPin* IsP2 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Ph, 2, 200, 140);
        UEdGraphPin* IsP3 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Ph, 3, 200, 210);

        UEdGraphPin* IsL1 = Detail::IntCmp(G, TEXT("LessEqual_IntInt"), Lvl, 1, 200, 320);
        UEdGraphPin* IsL2 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Lvl, 2, 200, 390);
        UEdGraphPin* IsL3 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Lvl, 3, 200, 460);

        // Phase 4 half check: Alc * 2 >= MaxA -> 100..140, else 000..040
        auto* Alc2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_IntInt"), 200, 560);
        DGRBP::Connect(Alc, Alc2->FindPin(TEXT("A"))); Alc2->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
        auto* P4High = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 360, 560);
        DGRBP::Connect(Alc2->GetReturnValuePin(), P4High->FindPin(TEXT("A")));
        DGRBP::Connect(MaxA, P4High->FindPin(TEXT("B")));

        // Prefix selection
        UEdGraphPin* Pref = Detail::SelStr(G, IsP3, nullptr, nullptr, TEXT("BATTLE_BOTTLE_PHASE030_"), TEXT("BATTLE_BOTTLE_PHASE040_"), 560, 120);
        Pref = Detail::SelStr(G, IsP2, nullptr, Pref, TEXT("BATTLE_BOTTLE_PHASE020_"), nullptr, 740, 100);
        Pref = Detail::SelStr(G, IsP1, nullptr, Pref, TEXT("BATTLE_BOTTLE_PHASE010_"), nullptr, 920, 80);
        Pref = Detail::SelStr(G, IsP0, nullptr, Pref, TEXT("BATTLE_BOTTLE_PHASE000_"), nullptr, 1100, 60);

        // Count selection: P0 -> (L5+:10, L1-3:5), P1 -> 3, P2 -> 4, P3 -> 4, P4 -> 5
        UEdGraphPin* P0Cnt = Detail::SelInt(G, IsL3, nullptr, nullptr, 5, 10, 560, 340);
        P0Cnt = Detail::SelInt(G, IsL2, nullptr, P0Cnt, 5, 0, 720, 340);
        P0Cnt = Detail::SelInt(G, IsL1, nullptr, P0Cnt, 5, 0, 880, 340);

        UEdGraphPin* Cnt = Detail::SelInt(G, IsP3, nullptr, nullptr, 4, 5, 560, 240);
        Cnt = Detail::SelInt(G, IsP2, nullptr, Cnt, 4, 0, 720, 240);
        Cnt = Detail::SelInt(G, IsP1, nullptr, Cnt, 3, 0, 880, 240);
        Cnt = Detail::SelInt(G, IsP0, P0Cnt, Cnt, 5, 0, 1040, 240);

        // Base offset: P0 -> L1=0, L2=100, L3=200, L5+=400; P4 -> P4High?100:0; P1/2/3 -> 0
        UEdGraphPin* P0Base = Detail::SelInt(G, IsL3, nullptr, nullptr, 200, 400, 560, 460);
        P0Base = Detail::SelInt(G, IsL2, nullptr, P0Base, 100, 0, 720, 460);
        P0Base = Detail::SelInt(G, IsL1, nullptr, P0Base, 0, 0, 880, 460);
        UEdGraphPin* P4Base = Detail::SelInt(G, P4High->GetReturnValuePin(), nullptr, nullptr, 100, 0, 560, 560);

        UEdGraphPin* Base = Detail::SelInt(G, IsP3, nullptr, P4Base, 0, 0, 740, 540);
        Base = Detail::SelInt(G, IsP2, nullptr, Base, 0, 0, 900, 540);
        Base = Detail::SelInt(G, IsP1, nullptr, Base, 0, 0, 1060, 540);
        Base = Detail::SelInt(G, IsP0, P0Base, Base, 0, 0, 1220, 540);

        auto* Rand = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), 1240, 240);
        DGRBP::Connect(Cnt, Rand->FindPin(TEXT("Max")));
        auto* Mul10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_IntInt"), 1420, 240);
        DGRBP::Connect(Rand->GetReturnValuePin(), Mul10->FindPin(TEXT("A"))); Mul10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        auto* AddBase = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1580, 240);
        DGRBP::Connect(Mul10->GetReturnValuePin(), AddBase->FindPin(TEXT("A")));
        DGRBP::Connect(Base, AddBase->FindPin(TEXT("B")));

        auto* Str = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 1740, 240);
        DGRBP::Connect(AddBase->GetReturnValuePin(), Str->FindPin(TEXT("InInt")));
        auto* Pad = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("LeftPad"), 1880, 240);
        DGRBP::Connect(Str->GetReturnValuePin(), Pad->FindPin(TEXT("SourceString"))); Pad->FindPin(TEXT("ChCount"))->DefaultValue = TEXT("3");
        auto* Zero = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"), 2040, 240);
        DGRBP::Connect(Pad->GetReturnValuePin(), Zero->FindPin(TEXT("SourceString"))); Zero->FindPin(TEXT("From"))->DefaultValue = TEXT(" "); Zero->FindPin(TEXT("To"))->DefaultValue = TEXT("0");
        auto* Cat = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2220, 140);
        DGRBP::Connect(Pref, Cat->FindPin(TEXT("A"))); DGRBP::Connect(Zero->GetReturnValuePin(), Cat->FindPin(TEXT("B")));
        UEdGraphPin* RowNm = Detail::ToName(G, Cat->GetReturnValuePin(), 2420, 140);

        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2640, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 4. PickSuggestTrickLine(TrickA, TrickB) -> LocRowName (CS_Battle_FamRule_Suggest.json: all 18 tricks + 10 combos)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickSuggestTrickLine"), Entry);
        UEdGraphPin* TrA = Entry->CreateUserDefinedPin(TEXT("TrickA"), IntT, EGPD_Output);
        UEdGraphPin* TrB = Entry->CreateUserDefinedPin(TEXT("TrickB"), IntT, EGPD_Output);

        UEdGraphPin* IsCombo = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), TrB, 1, 200, 0);

        // Single trick prefix by FamSkillID (1..19, 10 has no line -> fallback FIRST_000)
        struct FTrickPref { int32 Id; const TCHAR* Pref; };
        static const FTrickPref Map[] = {
            { 1,  TEXT("BATTLE_F-TRICK_DOUBLE_") },
            { 2,  TEXT("BATTLE_F-TRICK_TRIPLE_") },
            { 3,  TEXT("BATTLE_F-TRICK_CHASER_") },
            { 4,  TEXT("BATTLE_F-TRICK_SPIRYTUS_") },
            { 5,  TEXT("BATTLE_F-TRICK_SEVEN_") },
            { 6,  TEXT("BATTLE_F-TRICK_ASTARQUIL_") },
            { 7,  TEXT("BATTLE_F-TRICK_CHAOS_") },
            { 8,  TEXT("BATTLE_F-TRICK_SUDDENDEATH_") },
            { 9,  TEXT("BATTLE_F-TRICK_FOG_") },
            { 11, TEXT("BATTLE_F-TRICK_ARMAGEDDON_") },
            { 12, TEXT("BATTLE_F-TRICK_LIMIT_") },
            { 13, TEXT("BATTLE_F-TRICK_DECREE_") },
            { 14, TEXT("BATTLE_F-TRICK_LAST_") },
            { 15, TEXT("BATTLE_F-TRICK_HANGOVER_") },
            { 16, TEXT("BATTLE_F-TRICK_BLIND_") },
            { 17, TEXT("BATTLE_F-TRICK_BLESS_") },
            { 18, TEXT("BATTLE_F-TRICK_NG_") },
            { 19, TEXT("BATTLE_F-TRICK_TAX_") },
        };
        UEdGraphPin* SinglePref = nullptr;
        int32 Y = 120;
        for (const FTrickPref& M : Map) {
            UEdGraphPin* Eq = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), TrA, M.Id, 200, Y);
            SinglePref = Detail::SelStr(G, Eq, nullptr, SinglePref, M.Pref, TEXT("BATTLE_F-TRICK_DOUBLE_"), 420, Y);
            Y += 65;
        }

        auto* Rand2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), 700, 200);
        Rand2->FindPin(TEXT("Max"))->DefaultValue = TEXT("2");
        UEdGraphPin* SingleRow = Detail::MakeFormatRow(G, SinglePref, Rand2->GetReturnValuePin(), 0, 10, 880, 200);

        auto* Rand10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), 700, 0);
        Rand10->FindPin(TEXT("Max"))->DefaultValue = TEXT("10");
        auto* ComboPref = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 700, -80);
        ComboPref->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        ComboPref->FindPin(TEXT("A"))->DefaultValue = TEXT("BATTLE_F-TRICK_COMBO_");
        UEdGraphPin* ComboRow = Detail::MakeFormatRow(G, ComboPref->GetReturnValuePin(), Rand10->GetReturnValuePin(), 0, 10, 880, 0);

        UEdGraphPin* Picked = Detail::SelStr(G, IsCombo, ComboRow, SingleRow, nullptr, nullptr, 1740, 80);
        UEdGraphPin* RowNm = Detail::ToName(G, Picked, 1960, 80);

        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2180, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 5. PickPlayerCardLine(CardPrefix) -> LocRowName (4 variants 000/010/020/030 per card)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickPlayerCardLine"), Entry);
        UEdGraphPin* Pref = Entry->CreateUserDefinedPin(TEXT("CardPrefix"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        auto* Rand = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomInteger"), 220, 80);
        Rand->FindPin(TEXT("Max"))->DefaultValue = TEXT("4");
        UEdGraphPin* RowStr = Detail::MakeFormatRow(G, Pref, Rand->GetReturnValuePin(), 0, 10, 420, 80);
        UEdGraphPin* RowNm = Detail::ToName(G, RowStr, 1260, 80);
        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1480, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 6. PickWinPukeLine(Level, Phase, bIsOverkill) -> LocRowName (strictly per CS_Battle_Win.json)
    //    - Overkill L1-L3: BATTLE_WIN_PHASE010_010 / _030 (3.35s leading silence synced to Puke_03!)
    //    - Overkill L4+: None (uses SW_DGR_LEVEL4_OVERKILL_PUKE_SE instead)
    //    - Normal L4+/Phase4: BATTLE_WIN_PHASE040_000 / _010
    //    - Normal Phase0: BATTLE_WIN_PHASE000_000 / _010 / _020
    //    - Normal Phase1..3: BATTLE_WIN_PHASE010_000 / _020 / _040 (NEVER 010_010 or 010_030!)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickWinPukeLine"), Entry);
        UEdGraphPin* Lvl = Entry->CreateUserDefinedPin(TEXT("Level"), IntT, EGPD_Output);
        UEdGraphPin* Ph = Entry->CreateUserDefinedPin(TEXT("Phase"), IntT, EGPD_Output);
        UEdGraphPin* IsOK = Entry->CreateUserDefinedPin(TEXT("bIsOverkill"), BoolT, EGPD_Output);

        UEdGraphPin* Ge4 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Lvl, 4, 200, 0);
        UEdGraphPin* IsP0 = Detail::IntCmp(G, TEXT("EqualEqual_IntInt"), Ph, 0, 200, 70);
        UEdGraphPin* IsP4 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Ph, 4, 200, 140);
        auto* NormP4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 400, 100);
        DGRBP::Connect(Ge4, NormP4->FindPin(TEXT("A"))); DGRBP::Connect(IsP4, NormP4->FindPin(TEXT("B")));

        UEdGraphPin* OkL13 = Detail::PickFromList(G, { TEXT("BATTLE_WIN_PHASE010_010"), TEXT("BATTLE_WIN_PHASE010_030") }, 400, -240);
        UEdGraphPin* OkOut = Detail::SelStr(G, Ge4, nullptr, OkL13, TEXT("None"), nullptr, 920, -200);

        UEdGraphPin* NP0 = Detail::PickFromList(G, { TEXT("BATTLE_WIN_PHASE000_000"), TEXT("BATTLE_WIN_PHASE000_010"), TEXT("BATTLE_WIN_PHASE000_020") }, 400, 260);
        UEdGraphPin* NP13 = Detail::PickFromList(G, { TEXT("BATTLE_WIN_PHASE010_000"), TEXT("BATTLE_WIN_PHASE010_020"), TEXT("BATTLE_WIN_PHASE010_040") }, 400, 500);
        UEdGraphPin* NP4 = Detail::PickFromList(G, { TEXT("BATTLE_WIN_PHASE040_000"), TEXT("BATTLE_WIN_PHASE040_010") }, 400, 740);

        UEdGraphPin* NormOut = Detail::SelStr(G, IsP0, NP0, NP13, nullptr, nullptr, 960, 420);
        NormOut = Detail::SelStr(G, NormP4->GetReturnValuePin(), NP4, NormOut, nullptr, nullptr, 1140, 420);

        UEdGraphPin* FinalStr = Detail::SelStr(G, IsOK, OkOut, NormOut, nullptr, nullptr, 1340, 160);
        UEdGraphPin* RowNm = Detail::ToName(G, FinalStr, 1560, 160);

        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1780, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 7. PickPostWinGreetingLine(Level) -> LocRowName (CS_Battle_Win.json:213-243 BAR_F_START000_PHASE000_*)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickPostWinGreetingLine"), Entry);
        UEdGraphPin* Lvl = Entry->CreateUserDefinedPin(TEXT("Level"), IntT, EGPD_Output);
        UEdGraphPin* Ge4 = Detail::IntCmp(G, TEXT("GreaterEqual_IntInt"), Lvl, 4, 200, 0);
        UEdGraphPin* Hi = Detail::PickFromList(G, {
            TEXT("BAR_F_START000_PHASE000_040"), TEXT("BAR_F_START000_PHASE000_070"), TEXT("BAR_F_START000_PHASE000_080")
        }, 380, -140);
        UEdGraphPin* Lo = Detail::PickFromList(G, {
            TEXT("BAR_F_START000_PHASE000_000"), TEXT("BAR_F_START000_PHASE000_010"), TEXT("BAR_F_START000_PHASE000_020"),
            TEXT("BAR_F_START000_PHASE000_030"), TEXT("BAR_F_START000_PHASE000_050"), TEXT("BAR_F_START000_PHASE000_060"),
            TEXT("BAR_F_START000_PHASE000_090"), TEXT("BAR_F_START000_PHASE000_100")
        }, 380, 140);
        UEdGraphPin* Out = Detail::SelStr(G, Ge4, Hi, Lo, nullptr, nullptr, 1000, 100);
        UEdGraphPin* RowNm = Detail::ToName(G, Out, 1220, 100);
        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1440, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    // 8. PickDrawLine() -> LocRowName (CS_Battle_Draw.json: BATTLE_DRAW_000..040)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PickDrawLine"), Entry);
        UEdGraphPin* Out = Detail::PickFromList(G, {
            TEXT("BATTLE_DRAW_000"), TEXT("BATTLE_DRAW_010"), TEXT("BATTLE_DRAW_020"),
            TEXT("BATTLE_DRAW_030"), TEXT("BATTLE_DRAW_040")
        }, 240, 80);
        UEdGraphPin* RowNm = Detail::ToName(G, Out, 840, 80);
        auto* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1060, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        DGRBP::Connect(RowNm, Res->CreateUserDefinedPin(TEXT("LocRowName"), NameT, EGPD_Input));
        DGRBP::Exec(Entry, Res);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRFemmeDialogue
