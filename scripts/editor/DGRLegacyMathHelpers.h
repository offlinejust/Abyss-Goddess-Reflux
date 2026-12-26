#pragma once

// Temporary tiny pin helpers used only by legacy DGRBuildBattleCore.h & DGRBuildVFXAndCoin.h
// until Waves 2-3 migrate those two modules onto DGRK2 and delete this header.
#include "DGRBlueprintBuilder.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRBattleMath {

inline UK2Node_FunctionResult* AddFuncResult(UEdGraph* G, int32 X, int32 Y) {
    for (UEdGraphNode* N : G->Nodes) {
        if (UK2Node_FunctionResult* Existing = Cast<UK2Node_FunctionResult>(N)) {
            Existing->NodePosX = X; Existing->NodePosY = Y;
            return Existing;
        }
    }
    UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, X, Y);
    if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
    return Res;
}

inline UEdGraphPin* MakeIntBinOp(UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B,
                                 const TCHAR* BDefault, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, X, Y);
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDefault) N->FindPin(TEXT("B"))->DefaultValue = BDefault;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeFloatBinOp(UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B,
                                   const TCHAR* BDefault, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, X, Y);
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDefault) N->FindPin(TEXT("B"))->DefaultValue = BDefault;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* IntToFloat(UEdGraph* G, UEdGraphPin* InInt, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X, Y);
    DGRBP::Connect(InInt, N->FindPin(TEXT("InInt")));
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeClampInt(UEdGraph* G, UEdGraphPin* Val, UEdGraphPin* MinPin, const TCHAR* MinDef,
                                 UEdGraphPin* MaxPin, const TCHAR* MaxDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), X, Y);
    DGRBP::Connect(Val, N->FindPin(TEXT("Value")));
    if (MinPin) DGRBP::Connect(MinPin, N->FindPin(TEXT("Min")));
    else if (MinDef) N->FindPin(TEXT("Min"))->DefaultValue = MinDef;
    if (MaxPin) DGRBP::Connect(MaxPin, N->FindPin(TEXT("Max")));
    else if (MaxDef) N->FindPin(TEXT("Max"))->DefaultValue = MaxDef;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeSelectInt(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, const TCHAR* ADef,
                                  UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (ADef) N->FindPin(TEXT("A"))->DefaultValue = ADef;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDef) N->FindPin(TEXT("B"))->DefaultValue = BDef;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeSelectFloat(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, const TCHAR* ADef,
                                    UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (ADef) N->FindPin(TEXT("A"))->DefaultValue = ADef;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDef) N->FindPin(TEXT("B"))->DefaultValue = BDef;
    return N->GetReturnValuePin();
}

} // namespace DGRBattleMath

namespace DGRDeckRules {

inline UEdGraphPin* MakeFourDigitRowName(UEdGraph* G, const TCHAR* Prefix, UEdGraphPin* IdPin, int32 X, int32 Y) {
    UEdGraphPin* Lt10 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("10"), X, Y);
    UEdGraphPin* Lt100 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("100"), X, Y + 50);
    UEdGraphPin* Lt1000 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("1000"), X, Y + 100);
    UK2Node_CallFunction* Sel0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 160, Y + 100);
    Sel0->FindPin(TEXT("A"))->DefaultValue = TEXT("0"); Sel0->FindPin(TEXT("B"))->DefaultValue = TEXT("");
    DGRBP::Connect(Lt1000, Sel0->FindPin(TEXT("bPickA")));
    UK2Node_CallFunction* Sel00 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 340, Y + 60);
    Sel00->FindPin(TEXT("A"))->DefaultValue = TEXT("00");
    DGRBP::Connect(Sel0->GetReturnValuePin(), Sel00->FindPin(TEXT("B"))); DGRBP::Connect(Lt100, Sel00->FindPin(TEXT("bPickA")));
    UK2Node_CallFunction* Sel000 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 520, Y + 20);
    Sel000->FindPin(TEXT("A"))->DefaultValue = TEXT("000");
    DGRBP::Connect(Sel00->GetReturnValuePin(), Sel000->FindPin(TEXT("B"))); DGRBP::Connect(Lt10, Sel000->FindPin(TEXT("bPickA")));
    UK2Node_CallFunction* IdStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X + 520, Y + 120);
    DGRBP::Connect(IdPin, IdStr->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* PadStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + 700, Y + 60);
    DGRBP::Connect(Sel000->GetReturnValuePin(), PadStr->FindPin(TEXT("A"))); DGRBP::Connect(IdStr->GetReturnValuePin(), PadStr->FindPin(TEXT("B")));
    UK2Node_CallFunction* FullStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + 860, Y + 60);
    FullStr->FindPin(TEXT("A"))->DefaultValue = Prefix; DGRBP::Connect(PadStr->GetReturnValuePin(), FullStr->FindPin(TEXT("B")));
    UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X + 1020, Y + 60);
    DGRBP::Connect(FullStr->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));
    return RowNm->GetReturnValuePin();
}

} // namespace DGRDeckRules
