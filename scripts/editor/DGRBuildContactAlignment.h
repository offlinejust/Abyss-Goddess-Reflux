#pragma once
#include "DGRBlueprintBuilder.h"
#include "Kismet/KismetMathLibrary.h"

namespace DGRContactAlignment {

// Per-clip RelativeLocation Z calibrated from the user-approved 16-clip counter preview
// (base height = 134.0 cm; offsets are delta from 134.0 cm).
inline UEdGraphPin* Location(UEdGraph* G, UEdGraphPin* Row) {
    struct FHeightEntry { const TCHAR* RowName; const TCHAR* ZVal; };
    static const FHeightEntry Entries[] = {
        { TEXT("DA_FamAnim_Result_A_01"),       TEXT("125.5") }, // -8.5
        { TEXT("DA_FamAnim_Result_B_01"),       TEXT("125.5") }, // -8.5
        { TEXT("DA_FamAnim_Result_C_01"),       TEXT("125.5") }, // -8.5
        { TEXT("DA_FamAnim_Idle_C_01"),         TEXT("143.5") }, // +9.5
        { TEXT("DA_FamAnim_Idle_C_02"),         TEXT("127.7") }, // -6.3
        { TEXT("DA_FamAnim_Puke_00"),           TEXT("131.5") }, // -2.5
        { TEXT("DA_FamAnim_Puke_01"),           TEXT("131.5") }, // -2.5
        { TEXT("DA_FamAnim_Drink_Strong_C_00"), TEXT("138.5") }, // +4.5
        { TEXT("DA_FamAnim_Drink_Final_C_00"),  TEXT("138.5") }, // +4.5
        { TEXT("DA_FamAnim_Drink_Weak_C_00"),   TEXT("138.5") }, // +4.5
    };

    UEdGraphPin* CurZ = nullptr;
    int32 Y = 420;
    for (const FHeightEntry& E : Entries) {
        auto* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), -820, Y);
        DGRBP::Connect(Row, Eq->FindPin(TEXT("A")));
        Eq->FindPin(TEXT("B"))->DefaultValue = E.RowName;

        auto* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), -520, Y);
        DGRBP::Connect(Eq->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
        Sel->FindPin(TEXT("A"))->DefaultValue = E.ZVal;
        if (CurZ) {
            DGRBP::Connect(CurZ, Sel->FindPin(TEXT("B")));
        } else {
            Sel->FindPin(TEXT("B"))->DefaultValue = TEXT("134.0");
        }
        CurZ = Sel->GetReturnValuePin();
        Y += 90;
    }

    auto* V = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), -200, 440);
    DGRBP::Connect(CurZ, V->FindPin(TEXT("Z")));
    return V->GetReturnValuePin();
}

} // namespace DGRContactAlignment
