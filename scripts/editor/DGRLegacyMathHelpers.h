#pragma once

// Temporary tiny pin helpers used only by legacy DGRBuildBattleCore.h & DGRBuildVFXAndCoin.h
// until Waves 2-3 migrate those two modules onto DGRK2 and delete this header.
#include "DGRBlueprintBuilder.h"
#include "Kismet/BlueprintMapLibrary.h"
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

namespace DGRPlayerProgressSSOT {

inline UK2Node_CallFunction* WireMapAdd(UEdGraph* G, const TCHAR* MapName, UEdGraphPin* KeyPin,
                                        UEdGraphPin* ValPin, const TCHAR* DefVal, int32 X, int32 Y) {
    UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, MapName, X - 160, Y + 120);
    UK2Node_CallFunction* AddN = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), X, Y);
    DGRBP::Connect(GetM->FindPin(MapName), AddN->FindPin(TEXT("TargetMap")));
    DGRBP::Connect(KeyPin, AddN->FindPin(TEXT("Key")));
    if (ValPin) DGRBP::Connect(ValPin, AddN->FindPin(TEXT("Value")));
    else if (DefVal) AddN->FindPin(TEXT("Value"))->DefaultValue = DefVal;
    return AddN;
}

inline UK2Node_CallFunction* WireMapFind(UEdGraph* G, const TCHAR* MapName, UEdGraphPin* KeyPin, int32 X, int32 Y) {
    UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, MapName, X - 180, Y + 40);
    UK2Node_CallFunction* FindN = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), X, Y);
    DGRBP::Connect(GetM->FindPin(MapName), FindN->FindPin(TEXT("TargetMap")));
    DGRBP::Connect(KeyPin, FindN->FindPin(TEXT("Key")));
    return FindN;
}

inline UEdGraphNode* WireUpdateJukeboxAlcoholPhase(UEdGraph* G, UClass* JBClass, UEdGraphPin* CurAlcPin, UEdGraphPin* MaxAlcPin,
                                                   int32 X, int32 Y, UEdGraphNode* Prev,
                                                   FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetJB = DGRBP::AddVarGet(G, TEXT("JukeboxController"), X, Y + 120);
    UK2Node_CallFunction* ValJB = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetJB->FindPin(TEXT("JukeboxController")), ValJB->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrJB = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, BrJB, PrevPin);
    DGRBP::Connect(ValJB->GetReturnValuePin(), BrJB->GetConditionPin());
    UK2Node_CallFunction* CurF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 160, Y + 220);
    DGRBP::Connect(CurAlcPin, CurF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* MaxSafe = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), X + 160, Y + 280);
    DGRBP::Connect(MaxAlcPin, MaxSafe->FindPin(TEXT("A"))); MaxSafe->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 320, Y + 280);
    DGRBP::Connect(MaxSafe->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* Pct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), X + 480, Y + 240);
    DGRBP::Connect(CurF->GetReturnValuePin(), Pct->FindPin(TEXT("A"))); DGRBP::Connect(MaxF->GetReturnValuePin(), Pct->FindPin(TEXT("B")));
    UK2Node_CallFunction* Ge67 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), X + 640, Y + 200);
    DGRBP::Connect(Pct->GetReturnValuePin(), Ge67->FindPin(TEXT("A"))); Ge67->FindPin(TEXT("B"))->DefaultValue = TEXT("0.67");
    UK2Node_CallFunction* Ge34 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), X + 640, Y + 280);
    DGRBP::Connect(Pct->GetReturnValuePin(), Ge34->FindPin(TEXT("A"))); Ge34->FindPin(TEXT("B"))->DefaultValue = TEXT("0.34");
    UK2Node_CallFunction* P1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 820, Y + 280);
    DGRBP::Connect(Ge34->GetReturnValuePin(), P1->FindPin(TEXT("bPickA"))); P1->FindPin(TEXT("A"))->DefaultValue = TEXT("1"); P1->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* P2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 980, Y + 240);
    DGRBP::Connect(Ge67->GetReturnValuePin(), P2->FindPin(TEXT("bPickA"))); P2->FindPin(TEXT("A"))->DefaultValue = TEXT("2"); DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("B")));
    UK2Node_CallFunction* UpdJB = DGRBP::AddCall(G, JBClass, TEXT("UpdateAlcoholPhase"), X + 560, Y - 40);
    DGRBP::Connect(GetJB->FindPin(TEXT("JukeboxController")), UpdJB->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(P2->GetReturnValuePin(), UpdJB->FindPin(TEXT("NewPhase")));
    DGRBP::Exec(BrJB, UpdJB, UEdGraphSchema_K2::PN_Then);
    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 880, Y);
    DGRBP::Exec(UpdJB, Merge); DGRBP::Exec(BrJB, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

} // namespace DGRPlayerProgressSSOT
