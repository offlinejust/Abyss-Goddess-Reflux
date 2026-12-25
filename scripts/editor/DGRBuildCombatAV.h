#pragma once
#include "DGRBuildFemmeDialogue.h"
#include "DGRBuildFemmeState.h"

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildPlayerProgressSSOT.h"
#include "Engine/Blueprint.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DGRCombatAV {

namespace Detail {

inline UEdGraphNode* WireCallPlayAudio(UEdGraph* G, const TCHAR* PathStr, bool bIs2D, int32 X, int32 Y,
                                       UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* Call = DGRBP::AddSelfCall(G, TEXT("Multicast_PlayCombatAudio"), X, Y);
    Call->FindPin(TEXT("SoundAssetPath"))->DefaultValue = PathStr;
    Call->FindPin(TEXT("bIs2D"))->DefaultValue = bIs2D ? TEXT("true") : TEXT("false");
    if (Prev) DGRBP::Exec(Prev, Call, PrevPin);
    return Call;
}

inline UEdGraphNode* WireCallFemmeSpeak(UEdGraph* G, const TCHAR* LocRow, float Duration, int32 X, int32 Y,
                                        UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then,
                                        UEdGraphPin* LocRowPin = nullptr) {
    UK2Node_CallFunction* Call = DGRBP::AddSelfCall(G, TEXT("Multicast_FemmeSpeak"), X, Y);
    if (LocRowPin) DGRBP::Connect(LocRowPin, Call->FindPin(TEXT("LocRowName")));
    else Call->FindPin(TEXT("LocRowName"))->DefaultValue = LocRow;
    Call->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("None");
    Call->FindPin(TEXT("Duration"))->DefaultValue = FString::Printf(TEXT("%.1f"), Duration);
    if (Prev) DGRBP::Exec(Prev, Call, PrevPin);
    return Call;
}

inline UEdGraphNode* WireFemmeChooserClip(UEdGraph* G, UClass* FemmeClass, const TCHAR* ChooserRow,
                                          int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallC = DGRBP::AddCall(G, FemmeClass, TEXT("ApplyChooserClip"), X + 520, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
    CallC->FindPin(TEXT("InChooserRowName"))->DefaultValue = ChooserRow;
    DGRBP::Exec(Br, CallC, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 800, Y);
    DGRBP::Exec(CallC, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeLevelChooserClip(UEdGraph* G, UClass* CoreClass, UClass* FemmeClass,
                                               const TCHAR* RowL1, const TCHAR* RowL2,
                                               const TCHAR* RowL3, const TCHAR* RowL4Plus,
                                               int32 X, int32 Y, UEdGraphNode* Prev,
                                               FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), X, Y + 120);
    UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
    UK2Node_VariableGet* GetLvl = DGRBP::AddVarGet(G, TEXT("CurrentLevel"), X + 160, Y + 220, CoreClass);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetLvl->FindPin(UEdGraphSchema_K2::PN_Self));

    UK2Node_CallFunction* SafeLvl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 340, Y + 200);
    DGRBP::Connect(ValBC->GetReturnValuePin(), SafeLvl->FindPin(TEXT("bPickA")));
    DGRBP::Connect(GetLvl->FindPin(TEXT("CurrentLevel")), SafeLvl->FindPin(TEXT("A")));
    SafeLvl->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

    UK2Node_CallFunction* Eq2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), X + 500, Y + 140);
    DGRBP::Connect(SafeLvl->GetReturnValuePin(), Eq2->FindPin(TEXT("A"))); Eq2->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
    UK2Node_CallFunction* Eq3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), X + 500, Y + 220);
    DGRBP::Connect(SafeLvl->GetReturnValuePin(), Eq3->FindPin(TEXT("A"))); Eq3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
    UK2Node_CallFunction* Ge4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), X + 500, Y + 300);
    DGRBP::Connect(SafeLvl->GetReturnValuePin(), Ge4->FindPin(TEXT("A"))); Ge4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

    UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 680, Y + 140);
    DGRBP::Connect(Eq2->GetReturnValuePin(), S2->FindPin(TEXT("bPickA")));
    S2->FindPin(TEXT("A"))->DefaultValue = RowL2; S2->FindPin(TEXT("B"))->DefaultValue = RowL1;
    UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 840, Y + 220);
    DGRBP::Connect(Eq3->GetReturnValuePin(), S3->FindPin(TEXT("bPickA")));
    S3->FindPin(TEXT("A"))->DefaultValue = RowL3; DGRBP::Connect(S2->GetReturnValuePin(), S3->FindPin(TEXT("B")));
    UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 1000, Y + 300);
    DGRBP::Connect(Ge4->GetReturnValuePin(), S4->FindPin(TEXT("bPickA")));
    S4->FindPin(TEXT("A"))->DefaultValue = RowL4Plus; DGRBP::Connect(S3->GetReturnValuePin(), S4->FindPin(TEXT("B")));

    UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X + 1160, Y + 260);
    DGRBP::Connect(S4->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));

    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X + 160, Y + 40);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 320, Y + 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 480, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallC = DGRBP::AddCall(G, FemmeClass, TEXT("ApplyChooserClip"), X + 700, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(RowNm->GetReturnValuePin(), CallC->FindPin(TEXT("InChooserRowName")));
    DGRBP::Exec(Br, CallC, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 960, Y);
    DGRBP::Exec(CallC, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeSeq(UEdGraph* G, UClass* FemmeClass, UEdGraphPin* FirstPin, const TCHAR* FirstLit,
                                   UEdGraphPin* QueuePin, const TCHAR* QueueLit,
                                   UEdGraphPin* IdlePin, const TCHAR* IdleLit,
                                   bool bExitAfter, int32 X, int32 Y, UEdGraphNode* Prev,
                                   FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallS = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_PlayCombatClipSeq"), X + 520, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
    if (FirstPin) DGRBP::Connect(FirstPin, CallS->FindPin(TEXT("FirstClip")));
    else CallS->FindPin(TEXT("FirstClip"))->DefaultValue = FirstLit ? FirstLit : TEXT("None");
    if (QueuePin) DGRBP::Connect(QueuePin, CallS->FindPin(TEXT("QueuedClip")));
    else CallS->FindPin(TEXT("QueuedClip"))->DefaultValue = QueueLit ? QueueLit : TEXT("None");
    if (IdlePin) DGRBP::Connect(IdlePin, CallS->FindPin(TEXT("IdleFallback")));
    else CallS->FindPin(TEXT("IdleFallback"))->DefaultValue = IdleLit ? IdleLit : TEXT("None");
    CallS->FindPin(TEXT("bExitAfterEnd"))->DefaultValue = bExitAfter ? TEXT("true") : TEXT("false");
    DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 840, Y);
    DGRBP::Exec(CallS, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeSeqEx(UEdGraph* G, UClass* FemmeClass,
                                     UEdGraphPin* FirstPin, const TCHAR* FirstLit,
                                     UEdGraphPin* Q1Pin, const TCHAR* Q1Lit,
                                     UEdGraphPin* Q2Pin, const TCHAR* Q2Lit,
                                     UEdGraphPin* IdlePin, const TCHAR* IdleLit,
                                     bool bHoldFinal, int32 X, int32 Y, UEdGraphNode* Prev,
                                     FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallS = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_PlayCombatClipSeqEx"), X + 520, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
    if (FirstPin) DGRBP::Connect(FirstPin, CallS->FindPin(TEXT("FirstClip")));
    else CallS->FindPin(TEXT("FirstClip"))->DefaultValue = FirstLit ? FirstLit : TEXT("None");
    if (Q1Pin) DGRBP::Connect(Q1Pin, CallS->FindPin(TEXT("QueuedClip")));
    else CallS->FindPin(TEXT("QueuedClip"))->DefaultValue = Q1Lit ? Q1Lit : TEXT("None");
    if (Q2Pin) DGRBP::Connect(Q2Pin, CallS->FindPin(TEXT("QueuedClip2")));
    else CallS->FindPin(TEXT("QueuedClip2"))->DefaultValue = Q2Lit ? Q2Lit : TEXT("None");
    if (IdlePin) DGRBP::Connect(IdlePin, CallS->FindPin(TEXT("IdleFallback")));
    else CallS->FindPin(TEXT("IdleFallback"))->DefaultValue = IdleLit ? IdleLit : TEXT("None");
    CallS->FindPin(TEXT("bHoldFinal"))->DefaultValue = bHoldFinal ? TEXT("true") : TEXT("false");
    DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 860, Y);
    DGRBP::Exec(CallS, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeStartDefeatSeq(UEdGraph* G, UClass* FemmeClass,
                                             const TCHAR* PukeLit, const TCHAR* HoldLit,
                                             float HoldSeconds, bool bGoBackroom,
                                             int32 X, int32 Y, UEdGraphNode* Prev,
                                             FName PrevPin = UEdGraphSchema_K2::PN_Then,
                                             float PukeHoldSec = 0.0f, float SparkDelaySec = -1.0f,
                                             UEdGraphPin* PukeRowPin = nullptr) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallS = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_StartDefeatSequence"), X + 520, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
    if (PukeRowPin) DGRBP::Connect(PukeRowPin, CallS->FindPin(TEXT("PukeRow")));
    else CallS->FindPin(TEXT("PukeRow"))->DefaultValue = PukeLit ? PukeLit : TEXT("None");
    CallS->FindPin(TEXT("DrunkHoldRow"))->DefaultValue = HoldLit ? HoldLit : TEXT("None");
    CallS->FindPin(TEXT("HoldSeconds"))->DefaultValue = FString::Printf(TEXT("%.2f"), HoldSeconds);
    CallS->FindPin(TEXT("bGoBackroomAfter"))->DefaultValue = bGoBackroom ? TEXT("true") : TEXT("false");
    CallS->FindPin(TEXT("PukeHoldSec"))->DefaultValue = FString::Printf(TEXT("%.2f"), PukeHoldSec);
    CallS->FindPin(TEXT("SparkDelaySec"))->DefaultValue = FString::Printf(TEXT("%.2f"), SparkDelaySec);
    DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 860, Y);
    DGRBP::Exec(CallS, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphPin* MakeCorePhasePin(UEdGraph* G, UClass* CoreClass, int32 X, int32 Y,
                                     UEdGraphPin* AlcOverridePin = nullptr,
                                     UEdGraphPin** OutLevelPin = nullptr,
                                     UEdGraphPin** OutAlcPin = nullptr,
                                     UEdGraphPin** OutMaxPin = nullptr) {
    UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), X, Y);
    UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 140, Y);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
    auto SafeCoreInt = [&](const TCHAR* Name, const TCHAR* Fallback, int32 DY) {
        UK2Node_VariableGet* V = DGRBP::AddVarGet(G, Name, X + 140, Y + DY, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), V->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* S = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 320, Y + DY);
        DGRBP::Connect(ValBC->GetReturnValuePin(), S->FindPin(TEXT("bPickA")));
        DGRBP::Connect(V->FindPin(Name), S->FindPin(TEXT("A")));
        S->FindPin(TEXT("B"))->DefaultValue = Fallback;
        return S->GetReturnValuePin();
    };
    UEdGraphPin* LvlPin = SafeCoreInt(TEXT("CurrentLevel"), TEXT("1"), 60);
    UEdGraphPin* RndPin = SafeCoreInt(TEXT("CurrentRound"), TEXT("1"), 120);
    UEdGraphPin* AlcPin = AlcOverridePin ? AlcOverridePin : SafeCoreInt(TEXT("FamCurrentAlcohol"), TEXT("0"), 180);
    UEdGraphPin* MaxPin = SafeCoreInt(TEXT("FamAlcoholMax"), TEXT("6"), 240);
    if (OutLevelPin) *OutLevelPin = LvlPin;
    if (OutAlcPin) *OutAlcPin = AlcPin;
    if (OutMaxPin) *OutMaxPin = MaxPin;
    UK2Node_CallFunction* Ph = DGRBP::AddSelfCall(G, TEXT("ComputeFemmePhase"), X + 520, Y + 80);
    DGRBP::Connect(LvlPin, Ph->FindPin(TEXT("Level")));
    DGRBP::Connect(RndPin, Ph->FindPin(TEXT("Round")));
    DGRBP::Connect(AlcPin, Ph->FindPin(TEXT("FamAlcohol")));
    return Ph->FindPin(TEXT("Phase"));
}

inline UEdGraphPin* MakeFemmeResolvePin(UEdGraph* G, UClass* CoreClass, UClass* FemmeClass,
                                        UEdGraphPin* CatPin, const TCHAR* CatLit,
                                        UEdGraphPin* AlcOverridePin, int32 X, int32 Y) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y);
    UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), X, Y + 60);
    UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 140, Y + 60);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
    UK2Node_VariableGet* GetLvl = DGRBP::AddVarGet(G, TEXT("CurrentLevel"), X + 140, Y + 120, CoreClass);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetLvl->FindPin(UEdGraphSchema_K2::PN_Self));
    UK2Node_VariableGet* GetRnd = DGRBP::AddVarGet(G, TEXT("CurrentRound"), X + 140, Y + 180, CoreClass);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetRnd->FindPin(UEdGraphSchema_K2::PN_Self));
    UK2Node_CallFunction* SafeLvl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 320, Y + 120);
    DGRBP::Connect(ValBC->GetReturnValuePin(), SafeLvl->FindPin(TEXT("bPickA")));
    DGRBP::Connect(GetLvl->FindPin(TEXT("CurrentLevel")), SafeLvl->FindPin(TEXT("A")));
    SafeLvl->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* SafeRnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 320, Y + 180);
    DGRBP::Connect(ValBC->GetReturnValuePin(), SafeRnd->FindPin(TEXT("bPickA")));
    DGRBP::Connect(GetRnd->FindPin(TEXT("CurrentRound")), SafeRnd->FindPin(TEXT("A")));
    SafeRnd->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

    UEdGraphPin* AlcPin = AlcOverridePin;
    if (!AlcPin) {
        UK2Node_VariableGet* GetAlc = DGRBP::AddVarGet(G, TEXT("FamCurrentAlcohol"), X + 140, Y + 240, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SafeAlc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 320, Y + 240);
        DGRBP::Connect(ValBC->GetReturnValuePin(), SafeAlc->FindPin(TEXT("bPickA")));
        DGRBP::Connect(GetAlc->FindPin(TEXT("FamCurrentAlcohol")), SafeAlc->FindPin(TEXT("A")));
        SafeAlc->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        AlcPin = SafeAlc->GetReturnValuePin();
    }

    UK2Node_CallFunction* Res = DGRBP::AddCall(G, FemmeClass, TEXT("ResolveDGRAnimClip"), X + 520, Y + 80);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), Res->FindPin(UEdGraphSchema_K2::PN_Self));
    if (CatPin) DGRBP::Connect(CatPin, Res->FindPin(TEXT("Category")));
    else Res->FindPin(TEXT("Category"))->DefaultValue = CatLit;
    DGRBP::Connect(SafeLvl->GetReturnValuePin(), Res->FindPin(TEXT("Level")));
    DGRBP::Connect(AlcPin, Res->FindPin(TEXT("FamAlcohol")));
    DGRBP::Connect(SafeRnd->GetReturnValuePin(), Res->FindPin(TEXT("Round")));
    return Res->FindPin(TEXT("ClipRowName"));
}

inline UEdGraphNode* WireFemmeSoftIdle(UEdGraph* G, UClass* CoreClass, UClass* FemmeClass,
                                       int32 X, int32 Y, UEdGraphNode* Prev,
                                       FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UEdGraphPin* IdleRow = MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, X, Y + 140);
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 100);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 100);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallS = DGRBP::AddCall(G, FemmeClass, TEXT("SetIdleClipSoft"), X + 540, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(IdleRow, CallS->FindPin(TEXT("NewIdleClip")));
    DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 840, Y);
    DGRBP::Exec(CallS, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeReleaseHoldIdle(UEdGraph* G, UClass* CoreClass, UClass* FemmeClass,
                                              int32 X, int32 Y, UEdGraphNode* Prev,
                                              FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UEdGraphPin* IdleRow = MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, X, Y + 140);
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 100);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 100);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallS = DGRBP::AddCall(G, FemmeClass, TEXT("ReleaseHoldAndSetIdle"), X + 540, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(IdleRow, CallS->FindPin(TEXT("NewIdleClip")));
    DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 840, Y);
    DGRBP::Exec(CallS, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeDirectClip(UEdGraph* G, UClass* FemmeClass, const TCHAR* ClipRow,
                                         int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallC = DGRBP::AddCall(G, FemmeClass, TEXT("ApplyClipByRowName"), X + 520, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
    CallC->FindPin(TEXT("InRowName"))->DefaultValue = ClipRow;
    DGRBP::Exec(Br, CallC, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 800, Y);
    DGRBP::Exec(CallC, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireFemmeVfx(UEdGraph* G, UClass* FemmeClass, UEdGraphPin* VfxRowPin,
                                  const TCHAR* VfxRowLiteral, int32 X, int32 Y,
                                  UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("LastPlayedVfxBanner"), X, Y);
    if (VfxRowPin) DGRBP::Connect(VfxRowPin, SetLast->FindPin(TEXT("LastPlayedVfxBanner")));
    else SetLast->FindPin(TEXT("LastPlayedVfxBanner"))->DefaultValue = VfxRowLiteral;
    if (Prev) DGRBP::Exec(Prev, SetLast, PrevPin);

    UK2Node_VariableGet* GetF = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), X + 220, Y + 120);
    UK2Node_CallFunction* ValF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 380, Y + 120);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), ValF->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 540, Y);
    DGRBP::Exec(SetLast, Br);
    DGRBP::Connect(ValF->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallV = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_PlayVfxFlipbook"), X + 740, Y - 40);
    DGRBP::Connect(GetF->FindPin(TEXT("FemmeBillboard")), CallV->FindPin(UEdGraphSchema_K2::PN_Self));
    if (VfxRowPin) DGRBP::Connect(VfxRowPin, CallV->FindPin(TEXT("FlipbookRowName")));
    else CallV->FindPin(TEXT("FlipbookRowName"))->DefaultValue = VfxRowLiteral;
    DGRBP::Exec(Br, CallV, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 1040, Y);
    DGRBP::Exec(CallV, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireSeatGesture(UEdGraph* G, UClass* SeatCtrlClass, const TCHAR* GestureId,
                                     bool bShowShot, int32 X, int32 Y,
                                     UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetS = DGRBP::AddVarGet(G, TEXT("SeatController"), X, Y + 120);
    UK2Node_CallFunction* ValS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetS->FindPin(TEXT("SeatController")), ValS->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(ValS->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* CallG = DGRBP::AddCall(G, SeatCtrlClass, TEXT("Multicast_PlayDGRGesture"), X + 520, Y - 40);
    DGRBP::Connect(GetS->FindPin(TEXT("SeatController")), CallG->FindPin(UEdGraphSchema_K2::PN_Self));
    CallG->FindPin(TEXT("GestureId"))->DefaultValue = GestureId;
    CallG->FindPin(TEXT("bShowShotGlass"))->DefaultValue = bShowShot ? TEXT("true") : TEXT("false");
    DGRBP::Exec(Br, CallG, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 840, Y);
    DGRBP::Exec(CallG, Merge);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireSyncTrayFromCore(UEdGraph* G, UClass* CoreClass, bool bForceAllVisible,
                                          int32 X, int32 Y, UEdGraphNode* Prev,
                                          FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    if (bForceAllVisible) {
        UK2Node_CallFunction* Mc = DGRBP::AddSelfCall(G, TEXT("Multicast_SyncTrayGlasses"), X, Y);
        Mc->FindPin(TEXT("bBroken0"))->DefaultValue = TEXT("false");
        Mc->FindPin(TEXT("bBroken1"))->DefaultValue = TEXT("false");
        Mc->FindPin(TEXT("bBroken2"))->DefaultValue = TEXT("false");
        if (Prev) DGRBP::Exec(Prev, Mc, PrevPin);
        return Mc;
    }

    UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), X, Y + 120);
    UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 160, Y + 120);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, X + 320, Y);
    if (Prev) DGRBP::Exec(Prev, BrBC, PrevPin);
    DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

    UK2Node_VariableGet* GetBrkArr = DGRBP::AddVarGet(G, TEXT("BoardGlassBroken"), X + 480, Y + 160, CoreClass);
    DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetBrkArr->FindPin(UEdGraphSchema_K2::PN_Self));
    UK2Node_CallArrayFunction* LenB = DGRBP::AddArrayCall(G, TEXT("Array_Length"), X + 660, Y + 160);
    DGRBP::Connect(GetBrkArr->FindPin(TEXT("BoardGlassBroken")), LenB->FindPin(TEXT("TargetArray")));
    UK2Node_CallFunction* Ge3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), X + 820, Y + 160);
    DGRBP::Connect(LenB->GetReturnValuePin(), Ge3->FindPin(TEXT("A")));
    Ge3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
    UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, X + 980, Y);
    DGRBP::Exec(BrBC, Br3, UEdGraphSchema_K2::PN_Then);
    DGRBP::Connect(Ge3->GetReturnValuePin(), Br3->GetConditionPin());

    UK2Node_CallArrayFunction* G0 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), X + 1140, Y + 100);
    DGRBP::Connect(GetBrkArr->FindPin(TEXT("BoardGlassBroken")), G0->FindPin(TEXT("TargetArray")));
    G0->FindPin(TEXT("Index"))->DefaultValue = TEXT("0");
    UK2Node_CallArrayFunction* G1 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), X + 1140, Y + 160);
    DGRBP::Connect(GetBrkArr->FindPin(TEXT("BoardGlassBroken")), G1->FindPin(TEXT("TargetArray")));
    G1->FindPin(TEXT("Index"))->DefaultValue = TEXT("1");
    UK2Node_CallArrayFunction* G2 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), X + 1140, Y + 220);
    DGRBP::Connect(GetBrkArr->FindPin(TEXT("BoardGlassBroken")), G2->FindPin(TEXT("TargetArray")));
    G2->FindPin(TEXT("Index"))->DefaultValue = TEXT("2");

    UK2Node_CallFunction* Mc = DGRBP::AddSelfCall(G, TEXT("Multicast_SyncTrayGlasses"), X + 1360, Y - 40);
    DGRBP::Connect(G0->FindPin(TEXT("Item")), Mc->FindPin(TEXT("bBroken0")));
    DGRBP::Connect(G1->FindPin(TEXT("Item")), Mc->FindPin(TEXT("bBroken1")));
    DGRBP::Connect(G2->FindPin(TEXT("Item")), Mc->FindPin(TEXT("bBroken2")));
    DGRBP::Exec(Br3, Mc, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 1660, Y);
    DGRBP::Exec(Mc, Merge);
    DGRBP::Exec(Br3, Merge, UEdGraphSchema_K2::PN_Else);
    DGRBP::Exec(BrBC, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphPin* NormalizeCutInCategory(UEdGraph* G, UEdGraphPin* RawCatPin, int32 X, int32 Y) {
    UK2Node_CallFunction* IsBot = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), X, Y);
    DGRBP::Connect(RawCatPin, IsBot->FindPin(TEXT("SearchIn")));
    IsBot->FindPin(TEXT("Substring"))->DefaultValue = TEXT("Bottle");

    UK2Node_CallFunction* IsCrd = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), X, Y + 80);
    DGRBP::Connect(RawCatPin, IsCrd->FindPin(TEXT("SearchIn")));
    IsCrd->FindPin(TEXT("Substring"))->DefaultValue = TEXT("Card");

    UK2Node_CallFunction* SC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 180, Y + 60);
    DGRBP::Connect(IsCrd->GetReturnValuePin(), SC->FindPin(TEXT("bPickA")));
    SC->FindPin(TEXT("A"))->DefaultValue = TEXT("CARD");
    SC->FindPin(TEXT("B"))->DefaultValue = TEXT("RULE");

    UK2Node_CallFunction* SB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 360, Y);
    DGRBP::Connect(IsBot->GetReturnValuePin(), SB->FindPin(TEXT("bPickA")));
    SB->FindPin(TEXT("A"))->DefaultValue = TEXT("BOTTLE");
    DGRBP::Connect(SC->GetReturnValuePin(), SB->FindPin(TEXT("B")));
    return SB->GetReturnValuePin();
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

    // Phase: 0 (<34%), 1 (34%..66%), 2 (>=67%)
    UK2Node_CallFunction* CurF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 160, Y + 220);
    DGRBP::Connect(CurAlcPin, CurF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* MaxSafe = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), X + 160, Y + 280);
    DGRBP::Connect(MaxAlcPin, MaxSafe->FindPin(TEXT("A")));
    MaxSafe->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 320, Y + 280);
    DGRBP::Connect(MaxSafe->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* Pct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), X + 480, Y + 240);
    DGRBP::Connect(CurF->GetReturnValuePin(), Pct->FindPin(TEXT("A")));
    DGRBP::Connect(MaxF->GetReturnValuePin(), Pct->FindPin(TEXT("B")));

    UK2Node_CallFunction* Ge67 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), X + 640, Y + 200);
    DGRBP::Connect(Pct->GetReturnValuePin(), Ge67->FindPin(TEXT("A")));
    Ge67->FindPin(TEXT("B"))->DefaultValue = TEXT("0.67");
    UK2Node_CallFunction* Ge34 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), X + 640, Y + 280);
    DGRBP::Connect(Pct->GetReturnValuePin(), Ge34->FindPin(TEXT("A")));
    Ge34->FindPin(TEXT("B"))->DefaultValue = TEXT("0.34");
    UK2Node_CallFunction* P1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 820, Y + 280);
    DGRBP::Connect(Ge34->GetReturnValuePin(), P1->FindPin(TEXT("bPickA")));
    P1->FindPin(TEXT("A"))->DefaultValue = TEXT("1");
    P1->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* P2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 980, Y + 240);
    DGRBP::Connect(Ge67->GetReturnValuePin(), P2->FindPin(TEXT("bPickA")));
    P2->FindPin(TEXT("A"))->DefaultValue = TEXT("2");
    DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("B")));

    UK2Node_CallFunction* UpdJB = DGRBP::AddCall(G, JBClass, TEXT("UpdateAlcoholPhase"), X + 560, Y - 40);
    DGRBP::Connect(GetJB->FindPin(TEXT("JukeboxController")), UpdJB->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(P2->GetReturnValuePin(), UpdJB->FindPin(TEXT("NewPhase")));
    DGRBP::Exec(BrJB, UpdJB, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 880, Y);
    DGRBP::Exec(UpdJB, Merge);
    DGRBP::Exec(BrJB, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

} // namespace Detail

inline void AddCombatAVSkeletonOnGameManager(UBlueprint* GMBP, UEdGraph* EG) {
    DGRBP::AddVariable(GMBP, TEXT("LastAVEventName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(GMBP, TEXT("AVEventCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("LastPlayedCombatSoundPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("LastPlayedVfxBanner"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(GMBP, TEXT("LastSpokenLocRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(GMBP, TEXT("PendingTrickVfxRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(GMBP, TEXT("PendingTrickSEPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

    UK2Node_CustomEvent* EvAudio = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_PlayCombatAudio"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 7600);
    DGRBP::AddCustomEventParam(EvAudio, TEXT("SoundAssetPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    DGRBP::AddCustomEventParam(EvAudio, TEXT("bIs2D"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

    UK2Node_CustomEvent* EvTray = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_SyncTrayGlasses"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 8000);
    DGRBP::AddCustomEventParam(EvTray, TEXT("bBroken0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
    DGRBP::AddCustomEventParam(EvTray, TEXT("bBroken1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
    DGRBP::AddCustomEventParam(EvTray, TEXT("bBroken2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

    // v0.24: Pukey Kiss plays AFTER Cheer+Drink (t=2.45s), matching DGR AfterCheerScript
    DGRBP::AddCustomEvent(EG, TEXT("TriggerDelayedPukeyKiss"), 0, 0, 8350);
    // Bug #4: Trick cut-in banner & SE fire 0.33s after SuggestYes pointing animation begins
    DGRBP::AddCustomEvent(EG, TEXT("TriggerDelayedTrickCutIn"), 0, 0, 8550);

    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* GAV = DGRBP::AddFunctionGraph(GMBP, TEXT("NotifyBattlePhaseAV"), Entry);
    Entry->CreateUserDefinedPin(TEXT("EventCode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
    Entry->CreateUserDefinedPin(TEXT("ParamA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
    Entry->CreateUserDefinedPin(TEXT("ParamB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
    (void)GAV;

    UK2Node_FunctionEntry* HUDEntry = nullptr;
    DGRBP::AddFunctionGraph(GMBP, TEXT("SyncActivePlayerHUDState"), HUDEntry);
}

inline bool FinalizeCombatAVOnGameManager(UBlueprint* GMBP, UBlueprint* LocBP, UBlueprint* FemmeBP,
                                          UBlueprint* CounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxBP,
                                          UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleCoreBP,
                                          UBlueprint* BridgeBP, UBlueprint* MathBP, FString& OutErr) {
    UClass* LocClass = LocBP->GeneratedClass;
    UClass* FemmeClass = FemmeBP->GeneratedClass;
    UClass* CounterClass = CounterBP->GeneratedClass;
    UClass* TapsClass = BeerTapsBP->GeneratedClass;
    UClass* JBClass = JukeboxBP->GeneratedClass;
    UClass* SeatClass = SeatCtrlBP->GeneratedClass;
    UClass* ShotClass = ShotGlassBP->GeneratedClass;
    UClass* CoreClass = BattleCoreBP->GeneratedClass;
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* MathClass = MathBP->GeneratedClass;

    UEdGraph* EG = DGRBP::RequireEventGraph(GMBP, OutErr);
    if (!EG) return false;

    DGRBP::AddVariable(GMBP, TEXT("bFemmeSuggestedOnce"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(GMBP, TEXT("PendingPostWinLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
    if (!DGRFemmeDialogue::AddDialogueHelperFunctions(GMBP, OutErr)) return false;

    {
        auto* React = DGRBP::AddCustomEvent(EG, TEXT("PlayDrinkReactionSpeech"), 0, 0, 16800);
        auto* Active = DGRBP::AddBranch(EG, 260, 16800);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bRoundActive"), 80, 16920)->FindPin(TEXT("bRoundActive")), Active->GetConditionPin());
        DGRBP::Exec(React, Active);

        auto* BC = DGRBP::AddVarGet(EG, TEXT("BattleCore"), 460, 17000);
        auto* Strong = DGRBP::AddVarGet(EG, TEXT("bLastFamDrinkStrong"), 620, 17000, CoreClass);
        DGRBP::Connect(BC->FindPin(TEXT("BattleCore")), Strong->FindPin(UEdGraphSchema_K2::PN_Self));
        UEdGraphPin* PhasePin = Detail::MakeCorePhasePin(EG, CoreClass, 460, 17120);

        auto* CatStr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1120, 17000);
        DGRBP::Connect(Strong->FindPin(TEXT("bLastFamDrinkStrong")), CatStr->FindPin(TEXT("bPickA")));
        CatStr->FindPin(TEXT("A"))->DefaultValue = TEXT("BATTLE_D-HIGH");
        CatStr->FindPin(TEXT("B"))->DefaultValue = TEXT("BATTLE_D-LOW");

        auto* C01 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1120, 17100);
        DGRBP::Connect(Strong->FindPin(TEXT("bLastFamDrinkStrong")), C01->FindPin(TEXT("bPickA")));
        C01->FindPin(TEXT("A"))->DefaultValue = TEXT("5"); C01->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
        auto* C4 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1120, 17200);
        DGRBP::Connect(Strong->FindPin(TEXT("bLastFamDrinkStrong")), C4->FindPin(TEXT("bPickA")));
        C4->FindPin(TEXT("A"))->DefaultValue = TEXT("6"); C4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

        auto* Pick = DGRBP::AddSelfCall(EG, TEXT("PickBattlePhaseLine"), 1420, 16800);
        DGRBP::Connect(CatStr->GetReturnValuePin(), Pick->FindPin(TEXT("CategoryPrefix")));
        DGRBP::Connect(PhasePin, Pick->FindPin(TEXT("Phase")));
        DGRBP::Connect(C01->GetReturnValuePin(), Pick->FindPin(TEXT("CountP01")));
        DGRBP::Connect(C01->GetReturnValuePin(), Pick->FindPin(TEXT("CountP23")));
        DGRBP::Connect(C4->GetReturnValuePin(), Pick->FindPin(TEXT("CountP4")));
        Pick->FindPin(TEXT("bUsePhase020"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Active, Pick, UEdGraphSchema_K2::PN_Then);

        Detail::WireCallFemmeSpeak(EG, nullptr, 3.0f, 1860, 16800, Pick, UEdGraphSchema_K2::PN_Then, Pick->FindPin(TEXT("LocRowName")));
    }

    // Delayed post-win greeting when Femme rises into exhausted Idle_A_03 after normal puke (CS_Battle_Win.json:213-243)
    {
        auto* PostWinEv = DGRBP::AddCustomEvent(EG, TEXT("PlayPostWinGreetingSpeech"), 0, 0, 17560);
        auto* NotActive = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 220, 17680);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bRoundActive"), 80, 17680)->FindPin(TEXT("bRoundActive")), NotActive->FindPin(TEXT("A")));
        auto* BrStillPost = DGRBP::AddBranch(EG, 420, 17560);
        DGRBP::Exec(PostWinEv, BrStillPost);
        DGRBP::Connect(NotActive->GetReturnValuePin(), BrStillPost->GetConditionPin());

        auto* PickGr = DGRBP::AddSelfCall(EG, TEXT("PickPostWinGreetingLine"), 680, 17560);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("PendingPostWinLevel"), 480, 17700)->FindPin(TEXT("PendingPostWinLevel")), PickGr->FindPin(TEXT("Level")));
        DGRBP::Exec(BrStillPost, PickGr, UEdGraphSchema_K2::PN_Then);
        Detail::WireCallFemmeSpeak(EG, nullptr, 4.0f, 1020, 17560, PickGr, UEdGraphSchema_K2::PN_Then, PickGr->FindPin(TEXT("LocRowName")));
    }

    // Delayed draw announcement when Femme rises into exhausted Idle_A_03 after draw puke (CS_Battle_Draw.json)
    {
        auto* DrawEv = DGRBP::AddCustomEvent(EG, TEXT("PlayDelayedDrawSpeech"), 0, 0, 17980);
        auto* PickDr = DGRBP::AddSelfCall(EG, TEXT("PickDrawLine"), 340, 17980);
        DGRBP::Exec(DrawEv, PickDr);
        Detail::WireCallFemmeSpeak(EG, nullptr, 4.0f, 680, 17980, PickDr, UEdGraphSchema_K2::PN_Then, PickDr->FindPin(TEXT("LocRowName")));
    }
    // 1. Wire Multicast_PlayCombatAudio, Multicast_SyncTrayGlasses, TriggerDelayedPukeyKiss & TriggerDelayedTrickCutIn
    UK2Node_CustomEvent* EvAudio = nullptr;
    UK2Node_CustomEvent* EvTray = nullptr;
    UK2Node_CustomEvent* EvPukey = nullptr;
    UK2Node_CustomEvent* EvTrickCut = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
            if (CE->CustomFunctionName == TEXT("Multicast_PlayCombatAudio")) EvAudio = CE;
            else if (CE->CustomFunctionName == TEXT("Multicast_SyncTrayGlasses")) EvTray = CE;
            else if (CE->CustomFunctionName == TEXT("TriggerDelayedPukeyKiss")) EvPukey = CE;
            else if (CE->CustomFunctionName == TEXT("TriggerDelayedTrickCutIn")) EvTrickCut = CE;
        }
    }
    if (!EvAudio || !EvTray || !EvPukey || !EvTrickCut) {
        OutErr = TEXT("Pre-declared Multicast_PlayCombatAudio / Multicast_SyncTrayGlasses / TriggerDelayedPukeyKiss / TriggerDelayedTrickCutIn missing on GM");
        return false;
    }

    // TriggerDelayedPukeyKiss body: play PukeyKiss hand reach gesture + SE right after Cheer+Drink (2.45s)
    {
        UEdGraphNode* N1 = Detail::WireSeatGesture(EG, SeatClass, TEXT("PukeyKiss"), false, 280, 8350, EvPukey, UEdGraphSchema_K2::PN_Then);
        Detail::WireCallPlayAudio(EG, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_T_PLAYER_PUKEYKISS_A_SE.SW_DGR_T_PLAYER_PUKEYKISS_A_SE"), false, 1180, 8350, N1, TEXT("then_0"));
    }

    // TriggerDelayedTrickCutIn body: plays PendingTrickVfxRow + PendingTrickSEPath after SuggestYes pointing wind-up (0.33s)
    {
        UK2Node_VariableGet* GetVfxR = DGRBP::AddVarGet(EG, TEXT("PendingTrickVfxRow"), 220, 8680);
        UK2Node_CallFunction* HasVfx = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 400, 8680);
        DGRBP::Connect(GetVfxR->FindPin(TEXT("PendingTrickVfxRow")), HasVfx->FindPin(TEXT("A")));
        HasVfx->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(EG, 560, 8550);
        DGRBP::Exec(EvTrickCut, BrV);
        DGRBP::Connect(HasVfx->GetReturnValuePin(), BrV->GetConditionPin());
        UEdGraphNode* AftV = Detail::WireFemmeVfx(EG, FemmeClass, GetVfxR->FindPin(TEXT("PendingTrickVfxRow")), nullptr, 780, 8520, BrV, UEdGraphSchema_K2::PN_Then);
        UK2Node_ExecutionSequence* AftVMerge = DGRBP::AddSequence(EG, 1, 1860, 8550);
        DGRBP::Exec(AftV, AftVMerge, TEXT("then_0"));
        DGRBP::Exec(BrV, AftVMerge, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSEP = DGRBP::AddVarGet(EG, TEXT("PendingTrickSEPath"), 1860, 8680);
        UK2Node_CallFunction* SELen = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Len"), 2040, 8680);
        DGRBP::Connect(GetSEP->FindPin(TEXT("PendingTrickSEPath")), SELen->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasSE = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2180, 8680);
        DGRBP::Connect(SELen->GetReturnValuePin(), HasSE->FindPin(TEXT("A")));
        HasSE->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrSE = DGRBP::AddBranch(EG, 2320, 8550);
        DGRBP::Exec(AftVMerge, BrSE, TEXT("then_0"));
        DGRBP::Connect(HasSE->GetReturnValuePin(), BrSE->GetConditionPin());
        UK2Node_CallFunction* PlaySE = DGRBP::AddSelfCall(EG, TEXT("Multicast_PlayCombatAudio"), 2560, 8520);
        DGRBP::Connect(GetSEP->FindPin(TEXT("PendingTrickSEPath")), PlaySE->FindPin(TEXT("SoundAssetPath")));
        PlaySE->FindPin(TEXT("bIs2D"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrSE, PlaySE, UEdGraphSchema_K2::PN_Then);
    }

    {
        UEdGraphPin* PathPin = DGRBP::RequirePin(EvAudio, TEXT("SoundAssetPath"), OutErr);
        UEdGraphPin* Is2DPin = DGRBP::RequirePin(EvAudio, TEXT("bIs2D"), OutErr);
        if (!PathPin || !Is2DPin) return false;

        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(EG, TEXT("LastPlayedCombatSoundPath"), 260, 7600);
        DGRBP::Connect(PathPin, SetLast->FindPin(TEXT("LastPlayedCombatSoundPath")));
        DGRBP::Exec(EvAudio, SetLast);

        UK2Node_IfThenElse* Br2D = DGRBP::AddBranch(EG, 540, 7600);
        DGRBP::Exec(SetLast, Br2D);
        DGRBP::Connect(Is2DPin, Br2D->GetConditionPin());

        DGRBP::AddPlaySound2DByPath(EG, PathPin, 780, 7460, Br2D, UEdGraphSchema_K2::PN_Then);
        // 3D bar combat SFX: play on alternating CombatSfxAudioA/B (SoundClassOverride=SFX, GenericSoundAttenuation) at bar counter
        {
            UK2Node_CallFunction* Len3 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Len"), 780, 7880);
            DGRBP::Connect(PathPin, Len3->FindPin(TEXT("S")));
            UK2Node_CallFunction* Gt3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 940, 7880);
            DGRBP::Connect(Len3->GetReturnValuePin(), Gt3->FindPin(TEXT("A")));
            Gt3->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(EG, 1100, 7740);
            DGRBP::Exec(Br2D, Br3, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(Gt3->GetReturnValuePin(), Br3->GetConditionPin());

            UK2Node_DynamicCast* CastSW3 = DGRBP::AddSoftLoadObject(EG, PathPin, USoundWave::StaticClass(), 1300, 7740, Br3, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetUseB = DGRBP::AddVarGet(EG, TEXT("bUseCombatSfxB"), 2160, 7880);
            UK2Node_CallFunction* FlipB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2340, 7880);
            DGRBP::Connect(GetUseB->FindPin(TEXT("bUseCombatSfxB")), FlipB->FindPin(TEXT("A")));
            UK2Node_VariableSet* SetUseB = DGRBP::AddVarSet(EG, TEXT("bUseCombatSfxB"), 2340, 7740);
            DGRBP::Connect(FlipB->GetReturnValuePin(), SetUseB->FindPin(TEXT("bUseCombatSfxB")));
            DGRBP::Exec(CastSW3, SetUseB);

            UK2Node_IfThenElse* BrSfxB = DGRBP::AddBranch(EG, 2600, 7740);
            DGRBP::Exec(SetUseB, BrSfxB);
            DGRBP::Connect(FlipB->GetReturnValuePin(), BrSfxB->GetConditionPin());

            auto WireSfxSlot = [&](const TCHAR* CompName, int32 Y, FName BranchPin) {
                UK2Node_VariableGet* GetAC = DGRBP::AddVarGet(EG, CompName, 2820, Y + 100);
                UK2Node_CallFunction* SetLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), 2860, Y);
                DGRBP::Connect(GetAC->FindPin(CompName), SetLoc->FindPin(UEdGraphSchema_K2::PN_Self));
                SetLoc->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("2312.6,-693.6,-600.0");
                SetLoc->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
                SetLoc->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
                DGRBP::Exec(BrSfxB, SetLoc, BranchPin);

                UK2Node_CallFunction* SetSnd = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("SetSound"), 3160, Y);
                DGRBP::Connect(GetAC->FindPin(CompName), SetSnd->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(CastSW3->GetCastResultPin(), SetSnd->FindPin(TEXT("NewSound")));
                DGRBP::Exec(SetLoc, SetSnd);

                UK2Node_CallFunction* PlayAC = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("Play"), 3440, Y);
                DGRBP::Connect(GetAC->FindPin(CompName), PlayAC->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Exec(SetSnd, PlayAC);
            };
            WireSfxSlot(TEXT("CombatSfxAudioB"), 7640, UEdGraphSchema_K2::PN_Then);
            WireSfxSlot(TEXT("CombatSfxAudioA"), 7840, UEdGraphSchema_K2::PN_Else);
        }
    }

    {
        UEdGraphPin* B0 = DGRBP::RequirePin(EvTray, TEXT("bBroken0"), OutErr);
        UEdGraphPin* B1 = DGRBP::RequirePin(EvTray, TEXT("bBroken1"), OutErr);
        UEdGraphPin* B2 = DGRBP::RequirePin(EvTray, TEXT("bBroken2"), OutErr);
        if (!B0 || !B1 || !B2) return false;

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(EG, TEXT("BarCounter"), 240, 8120);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 8120);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(EG, 600, 8000);
        DGRBP::Exec(EvTray, BrBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* CallSync = DGRBP::AddCall(EG, CounterClass, TEXT("SyncTrayGlasses"), 840, 7960);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), CallSync->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(B0, CallSync->FindPin(TEXT("bBroken0")));
        DGRBP::Connect(B1, CallSync->FindPin(TEXT("bBroken1")));
        DGRBP::Connect(B2, CallSync->FindPin(TEXT("bBroken2")));
        DGRBP::Exec(BrBC, CallSync, UEdGraphSchema_K2::PN_Then);
    }

    // 2. Implement NotifyBattlePhaseAV(EventCode, ParamA, ParamB)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("NotifyBattlePhaseAV"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* EvPin = DGRBP::RequirePin(Entry, TEXT("EventCode"), OutErr);
        UEdGraphPin* PAPin = DGRBP::RequirePin(Entry, TEXT("ParamA"), OutErr);
        UEdGraphPin* PBPin = DGRBP::RequirePin(Entry, TEXT("ParamB"), OutErr);
        if (!EvPin || !PAPin || !PBPin) return false;

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("AVEventCount"), 160, 120);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 320, 120);
        DGRBP::Connect(GetCnt->FindPin(TEXT("AVEventCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("AVEventCount"), 380, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("AVEventCount")));
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("LastAVEventName"), 600, 0);
        DGRBP::Connect(EvPin, SetLast->FindPin(TEXT("LastAVEventName")));
        DGRBP::Exec(Entry, SetCnt);
        DGRBP::Exec(SetCnt, SetLast);

        // Common epilogue: SyncActivePlayerHUDState()
        UK2Node_CallFunction* Epilogue = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 6200, 0);

        UEdGraphNode* Prev = SetLast;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        auto MatchEv = [&](const TCHAR* Code, int32 Y) -> UK2Node_IfThenElse* {
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 800, Y + 120);
            DGRBP::Connect(EvPin, Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = Code;
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 980, Y);
            DGRBP::Exec(Prev, Br, PrevPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());
            Prev = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
            return Br;
        };

        // --- PlayDrinkToBoard (ParamA = bIsReroll) ---
        {
            const int32 Y = 0;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("PlayDrinkToBoard"), Y);
            // Trigger BeerTaps->TriggerShotPourSequence()
            UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 1180, Y + 120);
            UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1340, Y + 120);
            DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 1500, Y);
            DGRBP::Exec(Br, BrBC, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

            UK2Node_VariableGet* GetTaps = DGRBP::AddVarGet(G, TEXT("BeerTaps"), 1660, Y + 120, CounterClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), GetTaps->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1820, Y + 120);
            DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), ValT->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrT = DGRBP::AddBranch(G, 1980, Y - 40);
            DGRBP::Exec(BrBC, BrT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValT->GetReturnValuePin(), BrT->GetConditionPin());

            UK2Node_CallFunction* Pour = DGRBP::AddCall(G, TapsClass, TEXT("TriggerShotPourSequence"), 2180, Y - 80);
            DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), Pour->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrT, Pour, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* RefillG = DGRBP::AddCall(G, CounterClass, TEXT("TriggerGlassRefill"), 2340, Y - 80);
            DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), RefillG->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(Pour, RefillG);

            UK2Node_CallFunction* RefillG2 = DGRBP::AddCall(G, CounterClass, TEXT("TriggerGlassRefill"), 2340, Y + 40);
            DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), RefillG2->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrT, RefillG2, UEdGraphSchema_K2::PN_Else);

            UK2Node_ExecutionSequence* AfterPour = DGRBP::AddSequence(G, 1, 2560, Y);
            DGRBP::Exec(RefillG, AfterPour);
            DGRBP::Exec(RefillG2, AfterPour);
            DGRBP::Exec(BrBC, AfterPour, UEdGraphSchema_K2::PN_Else);

            UEdGraphNode* AfterTray = Detail::WireSyncTrayFromCore(G, CoreClass, true, 2660, Y, AfterPour, TEXT("then_0"));
            // Keep dwarf hands empty at PlayDrinkToBoard (AMENDMENT 3)
            UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 2960, Y + 120);
            UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3120, Y + 120);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 3280, Y);
            DGRBP::Exec(AfterTray, BrSC);
            DGRBP::Connect(ValSC->GetReturnValuePin(), BrSC->GetConditionPin());
            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(G, TEXT("ShotGlassItem"), 3440, Y + 120, SeatClass);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), GetSG->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValSG = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3600, Y + 120);
            DGRBP::Connect(GetSG->FindPin(TEXT("ShotGlassItem")), ValSG->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(G, 3760, Y - 40);
            DGRBP::Exec(BrSC, BrSG, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValSG->GetReturnValuePin(), BrSG->GetConditionPin());
            UK2Node_CallFunction* HideSG = DGRBP::AddCall(G, ShotClass, TEXT("SetShotVisible"), 3960, Y - 80);
            DGRBP::Connect(GetSG->FindPin(TEXT("ShotGlassItem")), HideSG->FindPin(UEdGraphSchema_K2::PN_Self));
            HideSG->FindPin(TEXT("bVisible"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrSG, HideSG, UEdGraphSchema_K2::PN_Then);
            UK2Node_VariableSet* ClrHeldSG = DGRBP::AddVarSet(G, TEXT("bShotGlassHeld"), 4120, Y - 80, SeatClass);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ClrHeldSG->FindPin(UEdGraphSchema_K2::PN_Self));
            ClrHeldSG->FindPin(TEXT("bShotGlassHeld"))->DefaultValue = TEXT("false");
            DGRBP::Exec(HideSG, ClrHeldSG);
            UK2Node_ExecutionSequence* AfterSG = DGRBP::AddSequence(G, 1, 4340, Y);
            DGRBP::Exec(ClrHeldSG, AfterSG); DGRBP::Exec(BrSG, AfterSG, UEdGraphSchema_K2::PN_Else); DGRBP::Exec(BrSC, AfterSG, UEdGraphSchema_K2::PN_Else);

            // Round opening bow (R1, 0/0 alcohol, not reroll) -> DA_FamAnim_Bow_A_01 -> Idle; else soft idle
            UK2Node_VariableGet* GetBCO = DGRBP::AddVarGet(G, TEXT("BattleCore"), 4320, Y + 120);
            UK2Node_CallFunction* ValBCO = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4460, Y + 120);
            DGRBP::Connect(GetBCO->FindPin(TEXT("BattleCore")), ValBCO->FindPin(TEXT("Object")));
            UK2Node_VariableGet* GetCRO = DGRBP::AddVarGet(G, TEXT("CurrentRound"), 4460, Y + 180, CoreClass);
            DGRBP::Connect(GetBCO->FindPin(TEXT("BattleCore")), GetCRO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableGet* GetFAO = DGRBP::AddVarGet(G, TEXT("FamCurrentAlcohol"), 4460, Y + 240, CoreClass);
            DGRBP::Connect(GetBCO->FindPin(TEXT("BattleCore")), GetFAO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableGet* GetPAO = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), 4460, Y + 300, CoreClass);
            DGRBP::Connect(GetBCO->FindPin(TEXT("BattleCore")), GetPAO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* EqR1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4640, Y + 180);
            DGRBP::Connect(GetCRO->FindPin(TEXT("CurrentRound")), EqR1->FindPin(TEXT("A"))); EqR1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* EqFA0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4640, Y + 240);
            DGRBP::Connect(GetFAO->FindPin(TEXT("FamCurrentAlcohol")), EqFA0->FindPin(TEXT("A"))); EqFA0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* EqPA0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4640, Y + 300);
            DGRBP::Connect(GetPAO->FindPin(TEXT("PlayerCurrentAlcohol")), EqPA0->FindPin(TEXT("A"))); EqPA0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* NotRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4640, Y + 360);
            DGRBP::Connect(PAPin, NotRR->FindPin(TEXT("A"))); NotRR->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* AndO1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4800, Y + 160);
            DGRBP::Connect(ValBCO->GetReturnValuePin(), AndO1->FindPin(TEXT("A"))); DGRBP::Connect(EqR1->GetReturnValuePin(), AndO1->FindPin(TEXT("B")));
            UK2Node_CallFunction* AndO2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4800, Y + 260);
            DGRBP::Connect(EqFA0->GetReturnValuePin(), AndO2->FindPin(TEXT("A"))); DGRBP::Connect(EqPA0->GetReturnValuePin(), AndO2->FindPin(TEXT("B")));
            UK2Node_CallFunction* AndO3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4940, Y + 210);
            DGRBP::Connect(AndO1->GetReturnValuePin(), AndO3->FindPin(TEXT("A"))); DGRBP::Connect(AndO2->GetReturnValuePin(), AndO3->FindPin(TEXT("B")));
            UK2Node_CallFunction* IsOpening = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5080, Y + 260);
            DGRBP::Connect(AndO3->GetReturnValuePin(), IsOpening->FindPin(TEXT("A"))); DGRBP::Connect(NotRR->GetReturnValuePin(), IsOpening->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrOpen = DGRBP::AddBranch(G, 4440, Y);
            DGRBP::Exec(AfterSG, BrOpen, TEXT("then_0"));
            DGRBP::Connect(IsOpening->GetReturnValuePin(), BrOpen->GetConditionPin());
            UEdGraphPin* OpenIdle = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 4560, Y - 240);
            UEdGraphNode* BowClip = Detail::WireFemmeSeqEx(G, FemmeClass, nullptr, TEXT("DA_FamAnim_Bow_A_01"), nullptr, TEXT("None"), nullptr, TEXT("None"), OpenIdle, nullptr, false, 4620, Y - 140, BrOpen, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* SoftClip = Detail::WireFemmeReleaseHoldIdle(G, CoreClass, FemmeClass, 4620, Y + 60, BrOpen, UEdGraphSchema_K2::PN_Else);
            UK2Node_ExecutionSequence* AfterClip = DGRBP::AddSequence(G, 1, 5500, Y);
            DGRBP::Exec(BowClip, AfterClip, TEXT("then_0"));
            DGRBP::Exec(SoftClip, AfterClip, TEXT("then_0"));

            UK2Node_CallFunction* IsReroll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 5200, Y + 120);
            DGRBP::Connect(PAPin, IsReroll->FindPin(TEXT("A")));
            IsReroll->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrRR = DGRBP::AddBranch(G, 5360, Y);
            DGRBP::Exec(AfterClip, BrRR, TEXT("then_0"));
            DGRBP::Connect(IsReroll->GetReturnValuePin(), BrRR->GetConditionPin());

            UEdGraphPin* BwLvl = nullptr; UEdGraphPin* BwAlc = nullptr; UEdGraphPin* BwMax = nullptr;
            UEdGraphPin* BwPhase = Detail::MakeCorePhasePin(G, CoreClass, 5500, Y + 220, nullptr, &BwLvl, &BwAlc, &BwMax);

            // Reroll -> BottleChange SE + CS_Battle_Bottle_Cancel (14 phase-based lines)
            UEdGraphNode* SfxR = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_BottleChange.SW_DGR_BottleChange"), false, 5600, Y - 100, BrRR, UEdGraphSchema_K2::PN_Then);
            UK2Node_CallFunction* PickRR = DGRBP::AddSelfCall(G, TEXT("PickBattlePhaseLine"), 5900, Y - 100);
            PickRR->FindPin(TEXT("CategoryPrefix"))->DefaultValue = TEXT("BATTLE_B-CANCEL");
            DGRBP::Connect(BwPhase, PickRR->FindPin(TEXT("Phase")));
            PickRR->FindPin(TEXT("CountP01"))->DefaultValue = TEXT("4");
            PickRR->FindPin(TEXT("CountP23"))->DefaultValue = TEXT("4");
            PickRR->FindPin(TEXT("CountP4"))->DefaultValue = TEXT("6");
            PickRR->FindPin(TEXT("bUsePhase020"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SfxR, PickRR);
            UEdGraphNode* SpkR = Detail::WireCallFemmeSpeak(G, nullptr, 3.0f, 6260, Y - 100, PickRR, UEdGraphSchema_K2::PN_Then, PickRR->FindPin(TEXT("LocRowName")));

            // Normal deal -> PutGlass SE + CS_Battle_Bottle_Wait_Select (all 46 lines by Level/Phase/Alcohol)
            UEdGraphNode* SfxP = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_PutGlass.SW_DGR_PutGlass"), false, 5600, Y + 80, BrRR, UEdGraphSchema_K2::PN_Else);
            UK2Node_CallFunction* PickBW = DGRBP::AddSelfCall(G, TEXT("PickBottleWaitLine"), 5900, Y + 80);
            DGRBP::Connect(BwLvl, PickBW->FindPin(TEXT("Level")));
            DGRBP::Connect(BwPhase, PickBW->FindPin(TEXT("Phase")));
            DGRBP::Connect(BwAlc, PickBW->FindPin(TEXT("FamAlcohol")));
            DGRBP::Connect(BwMax, PickBW->FindPin(TEXT("FamAlcoholMax")));
            DGRBP::Exec(SfxP, PickBW);
            UEdGraphNode* SpkP = Detail::WireCallFemmeSpeak(G, nullptr, 3.5f, 6260, Y + 80, PickBW, UEdGraphSchema_K2::PN_Then, PickBW->FindPin(TEXT("LocRowName")));
            DGRBP::Exec(SpkR, Epilogue);
            DGRBP::Exec(SpkP, Epilogue);
        }

        // --- Shuffle ---
        {
            const int32 Y = 520;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("Shuffle"), Y);
            UK2Node_VariableGet* GetBCSh = DGRBP::AddVarGet(G, TEXT("BarCounter"), 1160, Y + 140);
            UK2Node_CallFunction* ValBCSh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1300, Y + 140);
            DGRBP::Connect(GetBCSh->FindPin(TEXT("BarCounter")), ValBCSh->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBCSh = DGRBP::AddBranch(G, 1440, Y);
            DGRBP::Exec(Br, BrBCSh, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValBCSh->GetReturnValuePin(), BrBCSh->GetConditionPin());
            UK2Node_CallFunction* TrigSh = DGRBP::AddCall(G, CounterClass, TEXT("TriggerChaosShuffle"), 1660, Y - 60);
            DGRBP::Connect(GetBCSh->FindPin(TEXT("BarCounter")), TrigSh->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrBCSh, TrigSh, UEdGraphSchema_K2::PN_Then);
            UK2Node_ExecutionSequence* AftSh = DGRBP::AddSequence(G, 1, 1920, Y);
            DGRBP::Exec(TrigSh, AftSh);
            DGRBP::Exec(BrBCSh, AftSh, UEdGraphSchema_K2::PN_Else);
            UEdGraphPin* ShIdle = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1920, Y + 160);
            UEdGraphNode* ShClip = Detail::WireFemmeSeq(G, FemmeClass, nullptr, TEXT("DA_FamAnim_Shuffle_A_00"), nullptr, TEXT("None"), ShIdle, nullptr, false, 2060, Y, AftSh, TEXT("then_0"));
            UEdGraphNode* Sfx = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TrickCardServe.SW_DGR_TrickCardServe"), false, 2940, Y, ShClip, TEXT("then_0"));
            UEdGraphPin* ShPhase = Detail::MakeCorePhasePin(G, CoreClass, 2940, Y + 160);
            UK2Node_CallFunction* PickConf = DGRBP::AddSelfCall(G, TEXT("PickBattlePhaseLine"), 3260, Y);
            PickConf->FindPin(TEXT("CategoryPrefix"))->DefaultValue = TEXT("BATTLE_B-CONFIRM");
            DGRBP::Connect(ShPhase, PickConf->FindPin(TEXT("Phase")));
            PickConf->FindPin(TEXT("CountP01"))->DefaultValue = TEXT("4");
            PickConf->FindPin(TEXT("CountP23"))->DefaultValue = TEXT("4");
            PickConf->FindPin(TEXT("CountP4"))->DefaultValue = TEXT("6");
            PickConf->FindPin(TEXT("bUsePhase020"))->DefaultValue = TEXT("true");
            DGRBP::Exec(Sfx, PickConf);
            UEdGraphNode* Spk = Detail::WireCallFemmeSpeak(G, nullptr, 3.0f, 3620, Y, PickConf, UEdGraphSchema_K2::PN_Then, PickConf->FindPin(TEXT("LocRowName")));
            DGRBP::Exec(Spk, Epilogue);
        }

        // --- UseTrickCard (ParamA = SkillID 1..10) ---
        {
            const int32 Y = 920;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("UseTrickCard"), Y);
            struct FCardAV { int32 ID; const TCHAR* Gesture; const TCHAR* SE; const TCHAR* Vfx; const TCHAR* Voice; const TCHAR* FamReact; };
            const TArray<FCardAV> Cards = {
                { 1,  TEXT("Check"),        TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Lighter.SW_DGR_Trick_Lighter"),                         TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_CHECK_"),         TEXT("None") },
                { 2,  TEXT("TwoHand"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_TwoHand.SW_DGR_Trick_TwoHand"),                         TEXT("PF_TRICKEFFECT_HAMMER_A"),  TEXT("BATTLE_TRICK_TWOHAND_"),       TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 3,  TEXT("CoolOff"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_IcePick.SW_DGR_Trick_IcePick"),                         TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_COOLDOWN_"),      TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 4,  TEXT("Blessing"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_DemonBlessing.SW_DGR_Trick_DemonBlessing"),             TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_DEMONBLESSING_"), TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 5,  TEXT("Bell"),         TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Bell.SW_DGR_Trick_Bell"),                               TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_MADNESSBELL_"),   TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 6,  TEXT("Breakthrough"), TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Hammer.SW_DGR_Trick_Hammer"),                           TEXT("PF_TRICKEFFECT_HAMMER_A"),  TEXT("BATTLE_TRICK_BREAKTHROUGH_"),  TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 7,  TEXT("Doping"),       TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Doping.SW_DGR_Trick_Doping"),                           TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_DOPING_"),        TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 8,  TEXT("CoinFlip"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss.SW_DGR_Cointoss"),                                   TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_HEAVENHELL_"),    TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                // Card 9 (PukeyKiss): gesture & SE play AFTER Cheer+Drink (DGR AfterCheerScript), NOT on card select!
                { 9,  TEXT("None"),         TEXT(""),                                                                                          TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_PUKEYKISS_"),     TEXT("None") },
                { 10, TEXT("ResetShot"),    TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_ResetShot.SW_DGR_Trick_ResetShot"),                     TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_RESETSHOT_"),     TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
            };
            UEdGraphNode* CPrev = Br;
            FName CPin = UEdGraphSchema_K2::PN_Then;
            for (int32 i = 0; i < Cards.Num(); ++i) {
                const int32 CY = Y + i * 280;
                UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1180, CY + 120);
                DGRBP::Connect(PAPin, Eq->FindPin(TEXT("A")));
                Eq->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Cards[i].ID);
                UK2Node_IfThenElse* CBr = DGRBP::AddBranch(G, 1340, CY);
                DGRBP::Exec(CPrev, CBr, CPin);
                DGRBP::Connect(Eq->GetReturnValuePin(), CBr->GetConditionPin());

                UEdGraphNode* N1 = CBr;
                FName N1Pin = UEdGraphSchema_K2::PN_Then;
                if (FString(Cards[i].Gesture) != TEXT("None")) {
                    N1 = Detail::WireSeatGesture(G, SeatClass, Cards[i].Gesture, false, 1560, CY, CBr, UEdGraphSchema_K2::PN_Then);
                    N1Pin = TEXT("then_0");
                }
                UEdGraphNode* N1b = N1;
                FName N1bPin = N1Pin;
                if (FString(Cards[i].FamReact) != TEXT("None")) {
                    UEdGraphPin* ReactIdle = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1560, CY + 140);
                    N1b = Detail::WireFemmeSeqEx(G, FemmeClass, nullptr, Cards[i].FamReact, nullptr, TEXT("None"), nullptr, TEXT("None"), ReactIdle, nullptr, false, 2400, CY - 120, N1, N1Pin);
                    N1bPin = TEXT("then_0");
                }
                UEdGraphNode* N2 = Detail::WireFemmeVfx(G, FemmeClass, nullptr, Cards[i].Vfx, 3300, CY, N1b, N1bPin);
                UEdGraphNode* N3 = N2;
                if (FString(Cards[i].SE).Len() > 0) {
                    N3 = Detail::WireCallPlayAudio(G, Cards[i].SE, false, 4400, CY, N2, TEXT("then_0"));
                }
                UK2Node_CallFunction* PickCardV = DGRBP::AddSelfCall(G, TEXT("PickPlayerCardLine"), 4660, CY);
                PickCardV->FindPin(TEXT("CardPrefix"))->DefaultValue = Cards[i].Voice;
                DGRBP::Exec(N3, PickCardV);
                UEdGraphNode* N4 = Detail::WireCallFemmeSpeak(G, nullptr, 3.0f, 4980, CY, PickCardV, UEdGraphSchema_K2::PN_Then, PickCardV->FindPin(TEXT("LocRowName")));
                DGRBP::Exec(N4, Epilogue);

                CPrev = CBr;
                CPin = UEdGraphSchema_K2::PN_Else;
            }
            DGRBP::Exec(CPrev, Epilogue, CPin);
        }

        // --- CoinFlipResult (ParamA = bIsHell) ---
        {
            const int32 Y = 3820;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("CoinFlipResult"), Y);
            UEdGraphPin* CfIdle = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1180, Y + 180);
            UEdGraphNode* CfReact = Detail::WireFemmeSeqEx(G, FemmeClass, nullptr, TEXT("DA_FamAnim_STANDBY_A_TYPEA_08"), nullptr, TEXT("None"), nullptr, TEXT("None"), CfIdle, nullptr, false, 1180, Y, Br, UEdGraphSchema_K2::PN_Then);
            UK2Node_CallFunction* IsH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2080, Y + 120);
            DGRBP::Connect(PAPin, IsH->FindPin(TEXT("A")));
            IsH->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrH = DGRBP::AddBranch(G, 2240, Y);
            DGRBP::Exec(CfReact, BrH, TEXT("then_0"));
            DGRBP::Connect(IsH->GetReturnValuePin(), BrH->GetConditionPin());
            UEdGraphNode* SH = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Spirytus.SW_DGR_Trick_HeavenHell_Spirytus"), false, 2480, Y - 60, BrH, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* SW = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"), false, 2480, Y + 80, BrH, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SH, Epilogue); DGRBP::Exec(SW, Epilogue);
        }

        // --- SelectGlass ---
        {
            const int32 Y = 4160;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("SelectGlass"), Y);
            UEdGraphPin* SgIdle = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1180, Y + 180);
            UEdGraphNode* N0 = Detail::WireFemmeSeqEx(G, FemmeClass, nullptr, TEXT("DA_FamAnim_Idle_A_01"), nullptr, TEXT("None"), nullptr, TEXT("None"), SgIdle, nullptr, false, 1180, Y, Br, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* N1 = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_SelectGlass.SW_DGR_SelectGlass"), false, 2080, Y, N0, TEXT("then_0"));
            UEdGraphNode* N2 = Detail::WireSyncTrayFromCore(G, CoreClass, false, 2400, Y, N1);
            DGRBP::Exec(N2, Epilogue, TEXT("then_0"));
        }

        // --- Cheer (ParamA = FamNewAlcohol, ParamB = FamAlcoholMax) ---
        {
            const int32 Y = 4520;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("Cheer"), Y);
            // Hide picked shot glasses (player & Femme) on the tray with smooth disappear animation
            UK2Node_VariableGet* GetBCC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 1160, Y + 140);
            UK2Node_VariableGet* GetCrC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1160, Y + 200);
            UK2Node_CallFunction* ValBCC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1300, Y + 140);
            DGRBP::Connect(GetBCC->FindPin(TEXT("BarCounter")), ValBCC->FindPin(TEXT("Object")));
            UK2Node_CallFunction* ValCrC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1300, Y + 200);
            DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")), ValCrC->FindPin(TEXT("Object")));
            UK2Node_CallFunction* BothC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1440, Y + 170);
            DGRBP::Connect(ValBCC->GetReturnValuePin(), BothC->FindPin(TEXT("A")));
            DGRBP::Connect(ValCrC->GetReturnValuePin(), BothC->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrTk = DGRBP::AddBranch(G, 1580, Y);
            DGRBP::Exec(Br, BrTk, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(BothC->GetReturnValuePin(), BrTk->GetConditionPin());

            auto GetPick = [&](const TCHAR* Name, int32 OX, int32 OY) {
                UK2Node_VariableGet* V = DGRBP::AddVarGet(G, Name, OX, OY, CoreClass);
                DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")), V->FindPin(UEdGraphSchema_K2::PN_Self));
                return V->FindPin(Name);
            };
            UEdGraphPin* PP0 = GetPick(TEXT("PlayerPickedGlass0"), 1580, Y + 260);
            UEdGraphPin* PP1 = GetPick(TEXT("PlayerPickedGlass1"), 1580, Y + 320);
            UEdGraphPin* FP0 = GetPick(TEXT("FamPickedGlass0"), 1580, Y + 380);
            UEdGraphPin* FP1 = GetPick(TEXT("FamPickedGlass1"), 1580, Y + 440);
            auto IsTaken = [&](int32 Idx, int32 OX) -> UEdGraphPin* {
                auto EqI = [&](UEdGraphPin* P, int32 EY) {
                    UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, EY);
                    DGRBP::Connect(P, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Idx);
                    return E->GetReturnValuePin();
                };
                auto OrB = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OY2) {
                    UK2Node_CallFunction* O = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), OX + 120, OY2);
                    DGRBP::Connect(A, O->FindPin(TEXT("A"))); DGRBP::Connect(B, O->FindPin(TEXT("B")));
                    return O->GetReturnValuePin();
                };
                return OrB(OrB(EqI(PP0, Y + 240), EqI(PP1, Y + 300), Y + 270), OrB(EqI(FP0, Y + 360), EqI(FP1, Y + 420), Y + 390), Y + 330);
            };
            UK2Node_CallFunction* SetTk = DGRBP::AddCall(G, CounterClass, TEXT("SetGlassesTaken"), 1840, Y - 60);
            DGRBP::Connect(GetBCC->FindPin(TEXT("BarCounter")), SetTk->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(IsTaken(0, 1740), SetTk->FindPin(TEXT("bTaken0")));
            DGRBP::Connect(IsTaken(1, 2000), SetTk->FindPin(TEXT("bTaken1")));
            DGRBP::Connect(IsTaken(2, 2260), SetTk->FindPin(TEXT("bTaken2")));
            DGRBP::Exec(BrTk, SetTk, UEdGraphSchema_K2::PN_Then);

            UK2Node_ExecutionSequence* AftTk = DGRBP::AddSequence(G, 1, 2120, Y);
            DGRBP::Exec(SetTk, AftTk);
            DGRBP::Exec(BrTk, AftTk, UEdGraphSchema_K2::PN_Else);

            // v0.24: Play Cheers_Both when Two Hands is active, else Cheers (auto-chains Drink/Drink_Both after 1.00s)
            UK2Node_VariableGet* Get2HC = DGRBP::AddVarGet(G, TEXT("bTwoHandsActive"), 2080, Y + 160, CoreClass);
            DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")), Get2HC->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_IfThenElse* Br2HC = DGRBP::AddBranch(G, 2180, Y);
            DGRBP::Exec(AftTk, Br2HC, TEXT("then_0"));
            DGRBP::Connect(Get2HC->FindPin(TEXT("bTwoHandsActive")), Br2HC->GetConditionPin());
            UEdGraphNode* N1B = Detail::WireSeatGesture(G, SeatClass, TEXT("Cheers_Both"), true, 2320, Y - 140, Br2HC, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* N1S = Detail::WireSeatGesture(G, SeatClass, TEXT("Cheers"), true, 2320, Y + 80, Br2HC, UEdGraphSchema_K2::PN_Else);
            UK2Node_ExecutionSequence* AfterChrG = DGRBP::AddSequence(G, 1, 2980, Y);
            DGRBP::Exec(N1B, AfterChrG, TEXT("then_0"));
            DGRBP::Exec(N1S, AfterChrG, TEXT("then_0"));

            // If PukeyKiss is active, trigger PukeyKiss hand reach gesture after Cheer(1.00s)+Drink(1.45s)=2.45s
            UK2Node_VariableGet* GetPKC = DGRBP::AddVarGet(G, TEXT("bPukeyKissActive"), 2980, Y + 140, CoreClass);
            DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")), GetPKC->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_IfThenElse* BrPKC = DGRBP::AddBranch(G, 3080, Y - 200);
            DGRBP::Exec(AfterChrG, BrPKC, TEXT("then_0"));
            DGRBP::Connect(GetPKC->FindPin(TEXT("bPukeyKissActive")), BrPKC->GetConditionPin());
            UK2Node_Self* SelfPK = DGRBP::SpawnNode<UK2Node_Self>(G, 3160, Y - 320); SelfPK->AllocateDefaultPins();
            UK2Node_CallFunction* TmrPK = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 3260, Y - 240);
            DGRBP::Connect(SelfPK->FindPin(UEdGraphSchema_K2::PN_Self), TmrPK->FindPin(TEXT("Object")));
            TmrPK->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TriggerDelayedPukeyKiss");
            TmrPK->FindPin(TEXT("Time"))->DefaultValue = TEXT("2.45");
            TmrPK->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrPKC, TmrPK, UEdGraphSchema_K2::PN_Then);
            UK2Node_ExecutionSequence* N1 = DGRBP::AddSequence(G, 1, 3520, Y);
            DGRBP::Exec(TmrPK, N1);
            DGRBP::Exec(BrPKC, N1, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetStrC = DGRBP::AddVarGet(G, TEXT("bLastFamDrinkStrong"), 2520, Y + 160, CoreClass);
            DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")), GetStrC->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* DrinkCatSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2680, Y + 160);
            DGRBP::Connect(GetStrC->FindPin(TEXT("bLastFamDrinkStrong")), DrinkCatSel->FindPin(TEXT("bPickA")));
            DrinkCatSel->FindPin(TEXT("A"))->DefaultValue = TEXT("DrinkStrong");
            DrinkCatSel->FindPin(TEXT("B"))->DefaultValue = TEXT("DrinkWeak");
            UK2Node_CallFunction* DrinkCatNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2860, Y + 160);
            DGRBP::Connect(DrinkCatSel->GetReturnValuePin(), DrinkCatNm->FindPin(TEXT("InString")));
            UK2Node_CallFunction* ResCatSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2680, Y + 260);
            DGRBP::Connect(GetStrC->FindPin(TEXT("bLastFamDrinkStrong")), ResCatSel->FindPin(TEXT("bPickA")));
            ResCatSel->FindPin(TEXT("A"))->DefaultValue = TEXT("ResultStrong");
            ResCatSel->FindPin(TEXT("B"))->DefaultValue = TEXT("ResultWeak");
            UK2Node_CallFunction* ResCatNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2860, Y + 260);
            DGRBP::Connect(ResCatSel->GetReturnValuePin(), ResCatNm->FindPin(TEXT("InString")));
            UEdGraphPin* CheerRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Cheers"), PAPin, 2400, Y + 260);
            UEdGraphPin* DrinkRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, DrinkCatNm->GetReturnValuePin(), nullptr, PAPin, 3000, Y + 260);
            UEdGraphPin* ResRow   = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, ResCatNm->GetReturnValuePin(), nullptr, PAPin, 3300, Y + 360);
            UEdGraphPin* IdleRow  = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), PAPin, 3600, Y + 260);
            UEdGraphNode* N2 = Detail::WireFemmeSeqEx(G, FemmeClass, CheerRow, nullptr, DrinkRow, nullptr, ResRow, nullptr, IdleRow, nullptr, false, 3180, Y, N1, TEXT("then_0"));
            UEdGraphNode* N3 = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_CheersReaction.SW_DGR_CheersReaction"), false, 4040, Y, N2, TEXT("then_0"));
            UEdGraphPin* ChPhase = Detail::MakeCorePhasePin(G, CoreClass, 3960, Y + 180, PAPin);
            UK2Node_CallFunction* PickChr = DGRBP::AddSelfCall(G, TEXT("PickBattlePhaseLine"), 4240, Y);
            PickChr->FindPin(TEXT("CategoryPrefix"))->DefaultValue = TEXT("BATTLE_CHEERS");
            DGRBP::Connect(ChPhase, PickChr->FindPin(TEXT("Phase")));
            PickChr->FindPin(TEXT("CountP01"))->DefaultValue = TEXT("5");
            PickChr->FindPin(TEXT("CountP23"))->DefaultValue = TEXT("6");
            PickChr->FindPin(TEXT("CountP4"))->DefaultValue = TEXT("6");
            PickChr->FindPin(TEXT("bUsePhase020"))->DefaultValue = TEXT("true");
            DGRBP::Exec(N3, PickChr);
            UEdGraphNode* N4 = Detail::WireCallFemmeSpeak(G, nullptr, 3.0f, 4560, Y, PickChr, UEdGraphSchema_K2::PN_Then, PickChr->FindPin(TEXT("LocRowName")));
            // Update Jukebox BGM alcohol phase (0-33 / 34-66 / 67%+)
            auto* EndDur=DGRBP::AddCall(G,CoreClass,TEXT("GetFullDrinkSequenceDuration"),4540,Y-200);
            DGRBP::Connect(GetCrC->FindPin(TEXT("BattleCore")),EndDur->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Exec(N4,EndDur);
            auto* ReactTimer=DGRBP::AddCall(G,UKismetSystemLibrary::StaticClass(),TEXT("K2_SetTimer"),4740,Y-200);ReactTimer->FindPin(TEXT("FunctionName"))->DefaultValue=TEXT("PlayDrinkReactionSpeech");DGRBP::Connect(EndDur->FindPin(TEXT("DrinkEndDuration")),ReactTimer->FindPin(TEXT("Time")));DGRBP::Exec(EndDur,ReactTimer);
            UEdGraphNode* AftJB = Detail::WireUpdateJukeboxAlcoholPhase(G, JBClass, PAPin, PBPin, 4640, Y, ReactTimer);
            DGRBP::Exec(AftJB, Epilogue, TEXT("then_0"));
        }

        // --- SuggestRule (ParamA = TrickA, ParamB = TrickB) -> Suggest clip held at final frame + CS_Battle_FamRule_Suggest lines ---
        {
            const int32 Y = 4960;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("SuggestRule"), Y);
            UEdGraphPin* SugRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Suggest"), nullptr, 1180, Y + 160);
            UEdGraphPin* IdleRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1780, Y + 160);
            UEdGraphNode* N1 = Detail::WireFemmeSeqEx(G, FemmeClass, SugRow, nullptr, nullptr, TEXT("None"), nullptr, TEXT("None"), IdleRow, nullptr, true, 1200, Y, Br, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetFirstS = DGRBP::AddVarGet(G, TEXT("bFemmeSuggestedOnce"), 2060, Y + 140);
            UK2Node_IfThenElse* BrFirstS = DGRBP::AddBranch(G, 2240, Y);
            DGRBP::Exec(N1, BrFirstS, TEXT("then_0"));
            DGRBP::Connect(GetFirstS->FindPin(TEXT("bFemmeSuggestedOnce")), BrFirstS->GetConditionPin());

            // Subsequent suggestions (and rerolls): per-trick / combo voice pool from CS_Battle_FamRule_Suggest.json
            UK2Node_CallFunction* PickTr = DGRBP::AddSelfCall(G, TEXT("PickSuggestTrickLine"), 2480, Y - 80);
            DGRBP::Connect(PAPin, PickTr->FindPin(TEXT("TrickA")));
            DGRBP::Connect(PBPin, PickTr->FindPin(TEXT("TrickB")));
            DGRBP::Exec(BrFirstS, PickTr, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* N2Tr = Detail::WireCallFemmeSpeak(G, nullptr, 3.5f, 2820, Y - 80, PickTr, UEdGraphSchema_K2::PN_Then, PickTr->FindPin(TEXT("LocRowName")));

            // First suggestion only: BATTLE_F-TRICK_FIRST_000 + mark bFemmeSuggestedOnce = true
            UK2Node_VariableSet* SetFirstS = DGRBP::AddVarSet(G, TEXT("bFemmeSuggestedOnce"), 2480, Y + 100);
            SetFirstS->FindPin(TEXT("bFemmeSuggestedOnce"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrFirstS, SetFirstS, UEdGraphSchema_K2::PN_Else);
            UEdGraphNode* N2First = Detail::WireCallFemmeSpeak(G, TEXT("BATTLE_F-TRICK_FIRST_000"), 3.5f, 2820, Y + 100, SetFirstS);

            DGRBP::Exec(N2Tr, Epilogue);
            DGRBP::Exec(N2First, Epilogue);
        }

        // --- AcceptRule (ParamA = TrickA, ParamB = TrickB) -> Suggest.Yes (hold pose) + delayed 0.33s cut-in banner & SE (Bug #4) ---
        {
            const int32 Y = 5320;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("AcceptRule"), Y);
            UEdGraphPin* SugYRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("SuggestYes"), nullptr, 1180, Y + 160);
            UEdGraphPin* IdleRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Idle"), nullptr, 1780, Y + 160);

            UK2Node_VariableGet* GetBCA = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1180, Y + 320);
            UK2Node_CallFunction* ValBCA = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1320, Y + 320);
            DGRBP::Connect(GetBCA->FindPin(TEXT("BattleCore")), ValBCA->FindPin(TEXT("Object")));
            UK2Node_VariableGet* GetLvA = DGRBP::AddVarGet(G, TEXT("CurrentLevel"), 1320, Y + 380, CoreClass);
            DGRBP::Connect(GetBCA->FindPin(TEXT("BattleCore")), GetLvA->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SafeLvA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1480, Y + 350);
            DGRBP::Connect(ValBCA->GetReturnValuePin(), SafeLvA->FindPin(TEXT("bPickA")));
            DGRBP::Connect(GetLvA->FindPin(TEXT("CurrentLevel")), SafeLvA->FindPin(TEXT("A"))); SafeLvA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* Ge4A = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1640, Y + 350);
            DGRBP::Connect(SafeLvA->GetReturnValuePin(), Ge4A->FindPin(TEXT("A"))); Ge4A->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
            UK2Node_CallFunction* Q1SelA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1800, Y + 350);
            DGRBP::Connect(Ge4A->GetReturnValuePin(), Q1SelA->FindPin(TEXT("bPickA")));
            Q1SelA->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_FamAnim_Idle_C_06_Loop");
            Q1SelA->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
            UK2Node_CallFunction* Q1NmA = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 1960, Y + 350);
            DGRBP::Connect(Q1SelA->GetReturnValuePin(), Q1NmA->FindPin(TEXT("InString")));

            UEdGraphNode* N1 = Detail::WireFemmeSeqEx(G, FemmeClass, SugYRow, nullptr, Q1NmA->GetReturnValuePin(), nullptr, nullptr, TEXT("None"), IdleRow, nullptr, true, 1200, Y, Br, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* InfoA = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 2120, Y);
            DGRBP::Connect(PAPin, InfoA->FindPin(TEXT("TrickID")));
            InfoA->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("en");
            DGRBP::Exec(N1, InfoA, TEXT("then_0"));

            UEdGraphPin* CatA = Detail::NormalizeCutInCategory(G, InfoA->FindPin(TEXT("CutInCategory")), 2340, Y + 140);

            UK2Node_CallFunction* HasB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2340, Y + 280);
            DGRBP::Connect(PBPin, HasB->FindPin(TEXT("A")));
            HasB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrB = DGRBP::AddBranch(G, 2860, Y);
            DGRBP::Exec(InfoA, BrB);
            DGRBP::Connect(HasB->GetReturnValuePin(), BrB->GetConditionPin());

            // Single banner: store PF_FAM_TRICK_TYPE_<CatA> + matching SE into PendingTrick*, fire after 0.33s timer
            UK2Node_CallFunction* SngS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3080, Y + 160);
            SngS->FindPin(TEXT("A"))->DefaultValue = TEXT("PF_FAM_TRICK_TYPE_");
            DGRBP::Connect(CatA, SngS->FindPin(TEXT("B")));
            UK2Node_CallFunction* SngN = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 3280, Y + 160);
            DGRBP::Connect(SngS->GetReturnValuePin(), SngN->FindPin(TEXT("InString")));
            UK2Node_VariableSet* SetPVS = DGRBP::AddVarSet(G, TEXT("PendingTrickVfxRow"), 3500, Y + 120);
            DGRBP::Connect(SngN->GetReturnValuePin(), SetPVS->FindPin(TEXT("PendingTrickVfxRow")));
            DGRBP::Exec(BrB, SetPVS, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* IsBot = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 3540, Y + 240);
            DGRBP::Connect(CatA, IsBot->FindPin(TEXT("A"))); IsBot->FindPin(TEXT("B"))->DefaultValue = TEXT("BOTTLE");
            UK2Node_CallFunction* IsCrd = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 3540, Y + 320);
            DGRBP::Connect(CatA, IsCrd->FindPin(TEXT("A"))); IsCrd->FindPin(TEXT("B"))->DefaultValue = TEXT("CARD");
            UK2Node_CallFunction* SelCrdRul = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3740, Y + 320);
            DGRBP::Connect(IsCrd->GetReturnValuePin(), SelCrdRul->FindPin(TEXT("bPickA")));
            SelCrdRul->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Card.SW_DGR_FemmeTrick_Card");
            SelCrdRul->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Rule.SW_DGR_FemmeTrick_Rule");
            UK2Node_CallFunction* SelSngSE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3940, Y + 260);
            DGRBP::Connect(IsBot->GetReturnValuePin(), SelSngSE->FindPin(TEXT("bPickA")));
            SelSngSE->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Bottle.SW_DGR_FemmeTrick_Bottle");
            DGRBP::Connect(SelCrdRul->GetReturnValuePin(), SelSngSE->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetPSES = DGRBP::AddVarSet(G, TEXT("PendingTrickSEPath"), 3800, Y + 120);
            DGRBP::Connect(SelSngSE->GetReturnValuePin(), SetPSES->FindPin(TEXT("PendingTrickSEPath")));
            DGRBP::Exec(SetPVS, SetPSES);

            // Combo banner: canonical pair ordering + Combo2 on Level >= 4 else Combo1
            UK2Node_CallFunction* InfoB = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 3080, Y - 140);
            DGRBP::Connect(PBPin, InfoB->FindPin(TEXT("TrickID")));
            InfoB->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("en");
            DGRBP::Exec(BrB, InfoB, UEdGraphSchema_K2::PN_Then);
            UEdGraphPin* CatB = Detail::NormalizeCutInCategory(G, InfoB->FindPin(TEXT("CutInCategory")), 3340, Y - 240);

            UK2Node_CallFunction* P1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3820, Y - 200);
            DGRBP::Connect(CatA, P1->FindPin(TEXT("A"))); P1->FindPin(TEXT("B"))->DefaultValue = TEXT("_");
            UK2Node_CallFunction* P2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3980, Y - 200);
            DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("A"))); DGRBP::Connect(CatB, P2->FindPin(TEXT("B")));

            auto CanonPair = [&](UEdGraphPin* Cur, const TCHAR* Bad, const TCHAR* Good, int32 OX) -> UEdGraphPin* {
                UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), OX, Y - 280);
                DGRBP::Connect(Cur, Eq->FindPin(TEXT("A"))); Eq->FindPin(TEXT("B"))->DefaultValue = Bad;
                UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), OX + 120, Y - 200);
                DGRBP::Connect(Eq->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
                Sel->FindPin(TEXT("A"))->DefaultValue = Good; DGRBP::Connect(Cur, Sel->FindPin(TEXT("B")));
                return Sel->GetReturnValuePin();
            };
            UEdGraphPin* PairStr = CanonPair(P2->GetReturnValuePin(), TEXT("CARD_BOTTLE"), TEXT("BOTTLE_CARD"), 4140);
            PairStr = CanonPair(PairStr, TEXT("RULE_BOTTLE"), TEXT("BOTTLE_RULE"), 4360);
            PairStr = CanonPair(PairStr, TEXT("CARD_RULE"), TEXT("RULE_CARD"), 4580);

            UK2Node_CallFunction* CmbS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 4800, Y - 200);
            CmbS->FindPin(TEXT("A"))->DefaultValue = TEXT("PF_FAM_TRICK_TYPE_");
            DGRBP::Connect(PairStr, CmbS->FindPin(TEXT("B")));
            UK2Node_CallFunction* CmbN = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 4980, Y - 200);
            DGRBP::Connect(CmbS->GetReturnValuePin(), CmbN->FindPin(TEXT("InString")));

            UK2Node_VariableSet* SetPVC = DGRBP::AddVarSet(G, TEXT("PendingTrickVfxRow"), 3500, Y - 120);
            DGRBP::Connect(CmbN->GetReturnValuePin(), SetPVC->FindPin(TEXT("PendingTrickVfxRow")));
            DGRBP::Exec(InfoB, SetPVC);
            UK2Node_CallFunction* SelCmbSE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3700, Y - 200);
            DGRBP::Connect(Ge4A->GetReturnValuePin(), SelCmbSE->FindPin(TEXT("bPickA")));
            SelCmbSE->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo2.SW_DGR_FemmeTrick_Combo2");
            SelCmbSE->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo1.SW_DGR_FemmeTrick_Combo1");
            UK2Node_VariableSet* SetPSEC = DGRBP::AddVarSet(G, TEXT("PendingTrickSEPath"), 3800, Y - 120);
            DGRBP::Connect(SelCmbSE->GetReturnValuePin(), SetPSEC->FindPin(TEXT("PendingTrickSEPath")));
            DGRBP::Exec(SetPVC, SetPSEC);

            UK2Node_ExecutionSequence* MergeTmr = DGRBP::AddSequence(G, 1, 4180, Y);
            DGRBP::Exec(SetPSES, MergeTmr);
            DGRBP::Exec(SetPSEC, MergeTmr);
            UK2Node_Self* SelfTC = DGRBP::SpawnNode<UK2Node_Self>(G, 4340, Y + 140); SelfTC->AllocateDefaultPins();
            UK2Node_CallFunction* TmrTC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 4460, Y);
            DGRBP::Connect(SelfTC->FindPin(UEdGraphSchema_K2::PN_Self), TmrTC->FindPin(TEXT("Object")));
            TmrTC->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TriggerDelayedTrickCutIn");
            TmrTC->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.33");
            TmrTC->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(MergeTmr, TmrTC, TEXT("then_0"));
            DGRBP::Exec(TmrTC, Epilogue);
        }

        // --- RoundWin (ParamA = Level, ParamB = bIsOverkill) ---
        {
            const int32 Y = 5820;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("RoundWin"), Y);
            UK2Node_CallFunction* IsOK = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1180, Y + 120);
            DGRBP::Connect(PBPin, IsOK->FindPin(TEXT("A")));
            IsOK->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrOK = DGRBP::AddBranch(G, 1340, Y);
            DGRBP::Exec(Br, BrOK, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(IsOK->GetReturnValuePin(), BrOK->GetConditionPin());

            // Overkill puke clip by level (SPEC.md §4.1: L1=Puke_00, L2=Puke_01, L3=Puke_02, L4+=Puke_03)
            UK2Node_CallFunction* Eq2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1540, Y - 200);
            DGRBP::Connect(PAPin, Eq2->FindPin(TEXT("A"))); Eq2->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
            UK2Node_CallFunction* Eq3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1540, Y - 140);
            DGRBP::Connect(PAPin, Eq3->FindPin(TEXT("A"))); Eq3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
            UK2Node_CallFunction* Ge4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1540, Y - 80);
            DGRBP::Connect(PAPin, Ge4->FindPin(TEXT("A"))); Ge4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
            UK2Node_CallFunction* P2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1720, Y - 200);
            DGRBP::Connect(Eq2->GetReturnValuePin(), P2->FindPin(TEXT("bPickA")));
            P2->FindPin(TEXT("A"))->DefaultValue = TEXT("Puke_01"); P2->FindPin(TEXT("B"))->DefaultValue = TEXT("Puke_00");
            UK2Node_CallFunction* P3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1900, Y - 140);
            DGRBP::Connect(Eq3->GetReturnValuePin(), P3->FindPin(TEXT("bPickA")));
            P3->FindPin(TEXT("A"))->DefaultValue = TEXT("Puke_02"); DGRBP::Connect(P2->GetReturnValuePin(), P3->FindPin(TEXT("B")));
            UK2Node_CallFunction* P4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2080, Y - 80);
            DGRBP::Connect(Ge4->GetReturnValuePin(), P4->FindPin(TEXT("bPickA")));
            P4->FindPin(TEXT("A"))->DefaultValue = TEXT("Puke_03"); DGRBP::Connect(P3->GetReturnValuePin(), P4->FindPin(TEXT("B")));
            UK2Node_CallFunction* PName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2260, Y - 80);
            DGRBP::Connect(P4->GetReturnValuePin(), PName->FindPin(TEXT("InString")));

            // Defeat puke (both overkill and normal) is triggered ONCE by GameManager::HandleBattleRoundEnded -> StartOverkillPukeAndDepart / StartNormalDefeatPuke
            UEdGraphPin* WinPhase = Detail::MakeCorePhasePin(G, CoreClass, 2400, Y + 260);
            UK2Node_CallFunction* MeWin = Cast<UK2Node_CallFunction>(Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me002.SW_DGR_me002"), true, 2700, Y, BrOK, UEdGraphSchema_K2::PN_Then));
            UK2Node_CallFunction* MeWinElse = Cast<UK2Node_CallFunction>(Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me002.SW_DGR_me002"), true, 2700, Y + 220, BrOK, UEdGraphSchema_K2::PN_Else));

            // Overkill branch: L4+ plays SW_DGR_LEVEL4_OVERKILL_PUKE_SE (no speech); L1-L3 plays BATTLE_WIN_PHASE010_010 / _030 (3.35s leading silence synced to Puke_03)
            UK2Node_IfThenElse* BrOKL4 = DGRBP::AddBranch(G, 3040, Y);
            DGRBP::Exec(MeWin, BrOKL4);
            DGRBP::Connect(Ge4->GetReturnValuePin(), BrOKL4->GetConditionPin());
            UEdGraphNode* OkSeL4 = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LEVEL4_OVERKILL_PUKE_SE.SW_DGR_LEVEL4_OVERKILL_PUKE_SE"), false, 3360, Y - 100, BrOKL4, UEdGraphSchema_K2::PN_Then);
            UK2Node_CallFunction* PickOkV = DGRBP::AddSelfCall(G, TEXT("PickWinPukeLine"), 3360, Y + 40);
            DGRBP::Connect(PAPin, PickOkV->FindPin(TEXT("Level")));
            DGRBP::Connect(WinPhase, PickOkV->FindPin(TEXT("Phase")));
            PickOkV->FindPin(TEXT("bIsOverkill"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrOKL4, PickOkV, UEdGraphSchema_K2::PN_Else);
            UEdGraphNode* SpkOk = Detail::WireCallFemmeSpeak(G, nullptr, 5.0f, 3700, Y + 40, PickOkV, UEdGraphSchema_K2::PN_Then, PickOkV->FindPin(TEXT("LocRowName")));

            // Normal win branch: phase-matched puke vocal (never 010_010 / 010_030) + delayed post-win greeting when Femme rises into Idle_A_03
            UK2Node_VariableSet* SaveWL = DGRBP::AddVarSet(G, TEXT("PendingPostWinLevel"), 3040, Y + 220);
            DGRBP::Connect(PAPin, SaveWL->FindPin(TEXT("PendingPostWinLevel")));
            DGRBP::Exec(MeWinElse, SaveWL);
            UK2Node_CallFunction* PickNormV = DGRBP::AddSelfCall(G, TEXT("PickWinPukeLine"), 3340, Y + 220);
            DGRBP::Connect(PAPin, PickNormV->FindPin(TEXT("Level")));
            DGRBP::Connect(WinPhase, PickNormV->FindPin(TEXT("Phase")));
            PickNormV->FindPin(TEXT("bIsOverkill"))->DefaultValue = TEXT("false");
            DGRBP::Exec(SaveWL, PickNormV);
            UEdGraphNode* SpkNorm = Detail::WireCallFemmeSpeak(G, nullptr, 3.0f, 3680, Y + 220, PickNormV, UEdGraphSchema_K2::PN_Then, PickNormV->FindPin(TEXT("LocRowName")));
            UK2Node_Self* SelfPW = DGRBP::SpawnNode<UK2Node_Self>(G, 3960, Y + 340); SelfPW->AllocateDefaultPins();
            UK2Node_CallFunction* TmrPW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 4060, Y + 220);
            DGRBP::Connect(SelfPW->FindPin(UEdGraphSchema_K2::PN_Self), TmrPW->FindPin(TEXT("Object")));
            TmrPW->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PlayPostWinGreetingSpeech");
            TmrPW->FindPin(TEXT("Time"))->DefaultValue = TEXT("3.8");
            TmrPW->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(SpkNorm, TmrPW);

            DGRBP::Exec(OkSeL4, Epilogue);
            DGRBP::Exec(SpkOk, Epilogue);
            DGRBP::Exec(TmrPW, Epilogue);
        }

        // --- RoundDraw: full Puke + 2.5s down hold with 0.96s sparks -> Idle_A_03 + delayed BATTLE_DRAW_000..040 ---
        {
            const int32 Y = 6260;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("RoundDraw"), Y);
            UEdGraphPin* PukeRow = Detail::MakeFemmeResolvePin(G, CoreClass, FemmeClass, nullptr, TEXT("Puke"), nullptr, 1180, Y + 160);
            UEdGraphNode* N1 = Detail::WireFemmeStartDefeatSeq(G, FemmeClass, nullptr, TEXT("DA_FamAnim_Idle_A_03"), 4.5f, false, 1200, Y, Br, UEdGraphSchema_K2::PN_Then, 2.5f, 0.96f, PukeRow);
            UEdGraphNode* N2 = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004"), true, 2120, Y, N1, TEXT("then_0"));
            UK2Node_Self* SelfDr = DGRBP::SpawnNode<UK2Node_Self>(G, 2360, Y + 140); SelfDr->AllocateDefaultPins();
            UK2Node_CallFunction* TmrDr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2460, Y);
            DGRBP::Connect(SelfDr->FindPin(UEdGraphSchema_K2::PN_Self), TmrDr->FindPin(TEXT("Object")));
            TmrDr->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PlayDelayedDrawSpeech");
            TmrDr->FindPin(TEXT("Time"))->DefaultValue = TEXT("3.8");
            TmrDr->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(N2, TmrDr);
            DGRBP::Exec(TmrDr, Epilogue);
        }

        // --- RoundBustPlayer (Bug #1: play full Win_00 -> loop Win_01 for 4.0s uninterrupted by EndRoundToSideA) ---
        {
            const int32 Y = 6600;
            UK2Node_IfThenElse* Br = MatchEv(TEXT("RoundBustPlayer"), Y);
            UEdGraphNode* N1 = Detail::WireFemmeStartDefeatSeq(G, FemmeClass, TEXT("DA_FamAnim_Win_00"), TEXT("DA_FamAnim_Win_01"), 4.0f, false, 1200, Y, Br, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* N2 = Detail::WireCallPlayAudio(G, TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004"), true, 2080, Y, N1, TEXT("then_0"));
            DGRBP::Exec(N2, Epilogue);
        }

        DGRBP::Exec(Prev, Epilogue, PrevPin);
    }

    // 3. Implement SyncActivePlayerHUDState()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("SyncActivePlayerHUDState"), Entry, OutErr);
        if (!G) return false;

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PSArr"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Bridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, BridgeClass));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Seated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Cards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Sealed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Remain"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ranks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CanUse"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array));

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 180, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 340, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 500, 0);
        DGRBP::Exec(DGRFemmeState::Refresh(G, CoreClass, FemmeClass, Entry), BrBC, TEXT("then_0"));
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* GetMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 660, 140);
        UK2Node_CallFunction* MapKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 840, 0);
        DGRBP::Connect(GetMap->FindPin(TEXT("PlayerBridges")), MapKeys->FindPin(TEXT("TargetMap")));
        DGRBP::Exec(BrBC, MapKeys, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_PSArr"), 1080, 0);
        DGRBP::Connect(MapKeys->FindPin(TEXT("Keys")), SetArr->FindPin(TEXT("L_PSArr")));
        UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1280, 0);
        InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(MapKeys, SetArr); DGRBP::Exec(SetArr, InitI);

        // Outer loop over PlayerBridges keys
        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_PSArr"), 1480, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1640, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_PSArr")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1480, 240);
        UK2Node_CallFunction* HasMore = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1800, 180);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), HasMore->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), HasMore->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1980, 0);
        DGRBP::Exec(InitI, BrLoop);
        DGRBP::Connect(HasMore->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop finished -> sync diegetic 3D screens on BarCounter for all observers & Late Join
        UK2Node_CallFunction* SyncDiegetic = DGRBP::AddSelfCall(G, TEXT("SyncDiegeticScreenState"), 2160, -260);
        DGRBP::Exec(BrLoop, SyncDiegetic, UEdGraphSchema_K2::PN_Else);

        // Increment step (loop tail)
        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5800, 420);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 5980, 320);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetIncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetIncI, BrLoop);

        // Fetch L_PS and L_Bridge
        UK2Node_CallArrayFunction* GetPSItem = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2160, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_PSArr")), GetPSItem->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), GetPSItem->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetPS = DGRBP::AddLocalVarSet(G, G, TEXT("L_PS"), 2340, 0);
        DGRBP::Connect(GetPSItem->FindPin(TEXT("Item")), SetPS->FindPin(TEXT("L_PS")));
        DGRBP::Exec(BrLoop, SetPS, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* FindBr = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerBridges"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 2520, 160)->FindPin(TEXT("L_PS")), 2560, 160);
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2760, 160);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), ValBr->FindPin(TEXT("Object")));
        UK2Node_CallFunction* OkBr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2920, 160);
        DGRBP::Connect(FindBr->GetReturnValuePin(), OkBr->FindPin(TEXT("A")));
        DGRBP::Connect(ValBr->GetReturnValuePin(), OkBr->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrValid = DGRBP::AddBranch(G, 3080, 0);
        DGRBP::Exec(SetPS, BrValid);
        DGRBP::Connect(OkBr->GetReturnValuePin(), BrValid->GetConditionPin());
        DGRBP::Exec(BrValid, SetIncI, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetBr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Bridge"), 3260, 0);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBr->FindPin(TEXT("L_Bridge")));
        DGRBP::Exec(BrValid, SetBr, UEdGraphSchema_K2::PN_Then);

        // Sync meta-stats (RepLiverXP, RepCurrentLP & RepAlcPenalty) onto EVERY bridge (seated or not) for Bar Menu display!
        UK2Node_CallFunction* FindKAll = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerKeysByState"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 3360, 260)->FindPin(TEXT("L_PS")), 3440, 260);
        UK2Node_IfThenElse* BrHasKAll = DGRBP::AddBranch(G, 3600, 0);
        DGRBP::Exec(SetBr, BrHasKAll);
        DGRBP::Connect(FindKAll->GetReturnValuePin(), BrHasKAll->GetConditionPin());
        UK2Node_CallFunction* FindXPAll = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerLiverXPByKey"), FindKAll->FindPin(TEXT("Value")), 3780, 260);
        UK2Node_CallFunction* FindLPAll = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerCurrentLPByKey"), FindKAll->FindPin(TEXT("Value")), 3780, 340);
        UK2Node_CallFunction* FindAlcPenAll = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerRoundAlcPenaltyByKey"), FindKAll->FindPin(TEXT("Value")), 3780, 420);
        UK2Node_VariableSet* PushXPAll = DGRBP::AddVarSet(G, TEXT("RepLiverXP"), 3960, -80, BridgeClass);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridge"), 3820, -20)->FindPin(TEXT("L_Bridge")), PushXPAll->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindXPAll->FindPin(TEXT("Value")), PushXPAll->FindPin(TEXT("RepLiverXP")));
        UK2Node_VariableSet* PushLPAll = DGRBP::AddVarSet(G, TEXT("RepCurrentLP"), 4220, -80, BridgeClass);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridge"), 4080, -20)->FindPin(TEXT("L_Bridge")), PushLPAll->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindLPAll->FindPin(TEXT("Value")), PushLPAll->FindPin(TEXT("RepCurrentLP")));
        UK2Node_CallFunction* SelAlcPen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 4160, 420);
        DGRBP::Connect(FindAlcPenAll->GetReturnValuePin(), SelAlcPen->FindPin(TEXT("bPickA")));
        DGRBP::Connect(FindAlcPenAll->FindPin(TEXT("Value")), SelAlcPen->FindPin(TEXT("A")));
        SelAlcPen->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* PushAlcPenAll = DGRBP::AddVarSet(G, TEXT("RepAlcPenalty"), 4460, -80, BridgeClass);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridge"), 4320, -20)->FindPin(TEXT("L_Bridge")), PushAlcPenAll->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelAlcPen->GetReturnValuePin(), PushAlcPenAll->FindPin(TEXT("RepAlcPenalty")));
        DGRBP::Exec(BrHasKAll, PushXPAll, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(PushXPAll, PushLPAll);
        DGRBP::Exec(PushLPAll, PushAlcPenAll);

        // Compute L_Seated = bRoundActive && IsValid(SeatController) && SeatController->SeatedPlayerState == L_PS
        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 3440, 120);
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 3440, 180);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3600, 180);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* CanChkSeat = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3760, 140);
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), CanChkSeat->FindPin(TEXT("A")));
        DGRBP::Connect(ValSC->GetReturnValuePin(), CanChkSeat->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetSFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_Seated"), 3560, 0);
        SetSFalse->FindPin(TEXT("L_Seated"))->DefaultValue = TEXT("false");
        auto* FindSoulsAll = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerActiveSoulsCountByKey"), FindKAll->FindPin(TEXT("Value")), 4500, 420);
        auto* PushSoulsAll = DGRBP::AddVarSet(G, TEXT("RepSoulsCount"), 4600, -500, BridgeClass);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridge"), 4400, -500)->FindPin(TEXT("L_Bridge")), PushSoulsAll->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindSoulsAll->FindPin(TEXT("Value")), PushSoulsAll->FindPin(TEXT("RepSoulsCount")));
        DGRBP::Exec(PushAlcPenAll, PushSoulsAll); DGRBP::Exec(PushSoulsAll, SetSFalse);
        DGRBP::Exec(BrHasKAll, SetSFalse, UEdGraphSchema_K2::PN_Else);
        UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 3920, 0);
        DGRBP::Exec(SetSFalse, BrSC);
        DGRBP::Connect(CanChkSeat->GetReturnValuePin(), BrSC->GetConditionPin());

        UK2Node_VariableGet* GetSPS = DGRBP::AddVarGet(G, TEXT("SeatedPlayerState"), 4080, -140, SeatClass);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), GetSPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 4240, -140);
        DGRBP::Connect(GetSPS->FindPin(TEXT("SeatedPlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 4080, -60)->FindPin(TEXT("L_PS")), EqPS->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetSTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_Seated"), 4400, -100);
        DGRBP::Connect(EqPS->GetReturnValuePin(), SetSTrue->FindPin(TEXT("L_Seated")));
        DGRBP::Exec(BrSC, SetSTrue, UEdGraphSchema_K2::PN_Then);

        // Push RepIsSeatedAtCounter (plain replicated; single RepCombatHudRevision RepNotify fires at end of branch)
        UK2Node_VariableGet* GetLB = DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridge"), 4600, 140);
        UK2Node_VariableSet* PushSeat = DGRBP::AddVarSet(G, TEXT("RepIsSeatedAtCounter"), 4740, 0, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Seated"), 4560, 200)->FindPin(TEXT("L_Seated")), PushSeat->FindPin(TEXT("RepIsSeatedAtCounter")));
        DGRBP::Exec(SetSTrue, PushSeat);
        DGRBP::Exec(BrSC, PushSeat, UEdGraphSchema_K2::PN_Else);

        // If L_Seated -> push hand, ranks, CanUse, alcohol, RerollCost, SuggestedChangeCost, RepCanStandUp
        UK2Node_IfThenElse* BrDoSync = DGRBP::AddBranch(G, 4960, 0);
        DGRBP::Exec(PushSeat, BrDoSync);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Seated"), 4760, 120)->FindPin(TEXT("L_Seated")), BrDoSync->GetConditionPin());

        // Not seated -> bump RepCombatHudRevision once (triggers OnRep on both listen-host and remote clients)
        UK2Node_VariableGet* GetRevOff = DGRBP::AddVarGet(G, TEXT("RepCombatHudRevision"), 5040, 260, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), GetRevOff->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IncRevOff = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5200, 260);
        DGRBP::Connect(GetRevOff->FindPin(TEXT("RepCombatHudRevision")), IncRevOff->FindPin(TEXT("A")));
        IncRevOff->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetRevOff = DGRBP::AddVarSet(G, TEXT("RepCombatHudRevision"), 5340, 180, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), SetRevOff->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(IncRevOff->GetReturnValuePin(), SetRevOff->FindPin(TEXT("RepCombatHudRevision")));
        DGRBP::Exec(BrDoSync, SetRevOff, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetRevOff, SetIncI);

        // Seated branch: fetch key from PlayerKeysByState
        UK2Node_CallFunction* FindK = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerKeysByState"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 5040, -180)->FindPin(TEXT("L_PS")), 5100, -180);
        UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 5260, -240);
        DGRBP::Connect(FindK->FindPin(TEXT("Value")), SetK->FindPin(TEXT("L_Key")));
        DGRBP::Exec(BrDoSync, SetK, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("GetPlayerHandArrays"), 5480, -240);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 5320, -120)->FindPin(TEXT("L_Key")), GetH->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cards"), 5720, -240);
        DGRBP::Connect(GetH->FindPin(TEXT("Cards")), SetC->FindPin(TEXT("L_Cards")));
        UK2Node_VariableSet* SetS = DGRBP::AddLocalVarSet(G, G, TEXT("L_Sealed"), 5920, -240);
        DGRBP::Connect(GetH->FindPin(TEXT("Sealed")), SetS->FindPin(TEXT("L_Sealed")));
        UK2Node_VariableSet* SetR = DGRBP::AddLocalVarSet(G, G, TEXT("L_Remain"), 6120, -240);
        DGRBP::Connect(GetH->FindPin(TEXT("Remain")), SetR->FindPin(TEXT("L_Remain")));
        UK2Node_CallArrayFunction* ClrRk = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 6320, -240);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 6180, -120)->FindPin(TEXT("L_Ranks")), ClrRk->FindPin(TEXT("TargetArray")));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_RequiredAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        auto* ClearRequired = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 6500, -600);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_RequiredAlcohol"), 6300, -600)->FindPin(TEXT("L_RequiredAlcohol")), ClearRequired->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* ClrCU = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 6520, -240);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CanUse"), 6380, -120)->FindPin(TEXT("L_CanUse")), ClrCU->FindPin(TEXT("TargetArray")));
        UK2Node_VariableSet* InitCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_CardIdx"), 6720, -240);
        InitCI->FindPin(TEXT("L_CardIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetK, GetH); DGRBP::Exec(GetH, SetC); DGRBP::Exec(SetC, SetS); DGRBP::Exec(SetS, SetR);
        DGRBP::Exec(SetR, ClrRk); DGRBP::Exec(ClrRk, ClrCU); DGRBP::Exec(ClrCU, ClearRequired); DGRBP::Exec(ClearRequired, InitCI);

        // Inner loop over cards: populate L_Ranks (1..4) and L_CanUse (via BattleCore->CanUseTrick)
        UEdGraphPin* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 6880, -80)->GetReturnValuePin();
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 6720, -80)->FindPin(TEXT("L_Cards")), CLen->GetOwningNode()->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetCI = DGRBP::AddLocalVarGet(G, G, TEXT("L_CardIdx"), 6720, -20);
        UK2Node_CallFunction* MoreC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 7040, -60);
        DGRBP::Connect(GetCI->FindPin(TEXT("L_CardIdx")), MoreC->FindPin(TEXT("A")));
        DGRBP::Connect(CLen, MoreC->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCard = DGRBP::AddBranch(G, 7200, -240);
        DGRBP::Exec(InitCI, BrCard);
        DGRBP::Connect(MoreC->GetReturnValuePin(), BrCard->GetConditionPin());

        UK2Node_CallArrayFunction* GetCID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 7360, -340);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 7200, -340)->FindPin(TEXT("L_Cards")), GetCID->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetCI->FindPin(TEXT("L_CardIdx")), GetCID->FindPin(TEXT("Index")));
        UK2Node_CallFunction* GetRk = DGRBP::AddCall(G, CoreClass, TEXT("GetSkillRank"), 7560, -400);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetRk->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCID->FindPin(TEXT("Item")), GetRk->FindPin(TEXT("SkillID")));
        UK2Node_CallFunction* Rk1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 7780, -320);
        DGRBP::Connect(GetRk->FindPin(TEXT("Rank")), Rk1->FindPin(TEXT("A")));
        Rk1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallArrayFunction* AddRk = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 7960, -400);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 7820, -240)->FindPin(TEXT("L_Ranks")), AddRk->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(Rk1->GetReturnValuePin(), AddRk->FindPin(TEXT("NewItem")));

        UK2Node_CallFunction* CanUse = DGRBP::AddCall(G, CoreClass, TEXT("CanUseTrick"), 8180, -400);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CanUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCI->FindPin(TEXT("L_CardIdx")), CanUse->FindPin(TEXT("HandIndex")));
        UK2Node_CallArrayFunction* AddCU = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 8440, -400);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CanUse"), 8300, -240)->FindPin(TEXT("L_CanUse")), AddCU->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CanUse->FindPin(TEXT("bCanUse")), AddCU->FindPin(TEXT("NewItem")));

        UK2Node_CallFunction* IncCI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 8640, -320);
        DGRBP::Connect(GetCI->FindPin(TEXT("L_CardIdx")), IncCI->FindPin(TEXT("A")));
        IncCI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_CardIdx"), 8800, -400);
        DGRBP::Connect(IncCI->GetReturnValuePin(), SetCI->FindPin(TEXT("L_CardIdx")));

        DGRBP::Exec(BrCard, GetRk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetRk, AddRk); DGRBP::Exec(AddRk, CanUse); DGRBP::Exec(CanUse, AddCU);
        auto* Required = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectiveCardRequirement"), 8600, -700);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), Required->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCID->FindPin(TEXT("Item")), Required->FindPin(TEXT("SkillID")));
        DGRBP::Connect(GetRk->FindPin(TEXT("Rank")), Required->FindPin(TEXT("Rank")));
        auto* AddRequired = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 8800, -700);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_RequiredAlcohol"), 8600, -820)->FindPin(TEXT("L_RequiredAlcohol")), AddRequired->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(Required->FindPin(TEXT("RequiredAlcohol")), AddRequired->FindPin(TEXT("NewItem")));
        DGRBP::Exec(AddCU, Required); DGRBP::Exec(Required, AddRequired);
        DGRBP::Exec(AddRequired, SetCI); DGRBP::Exec(SetCI, BrCard);

        // Inner loop done -> write all replicated combat HUD fields onto L_Bridge
        UK2Node_VariableSet* PHandC = DGRBP::AddVarSet(G, TEXT("RepHandCards"), 7440, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PHandC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 7300, 20)->FindPin(TEXT("L_Cards")), PHandC->FindPin(TEXT("RepHandCards")));
        UK2Node_VariableSet* PHandS = DGRBP::AddVarSet(G, TEXT("RepHandSealed"), 7680, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PHandS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Sealed"), 7540, 20)->FindPin(TEXT("L_Sealed")), PHandS->FindPin(TEXT("RepHandSealed")));
        UK2Node_VariableSet* PHandT = DGRBP::AddVarSet(G, TEXT("RepHandRemainTurns"), 7920, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PHandT->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Remain"), 7780, 20)->FindPin(TEXT("L_Remain")), PHandT->FindPin(TEXT("RepHandRemainTurns")));
        UK2Node_VariableSet* PHandRk = DGRBP::AddVarSet(G, TEXT("RepHandCardRanks"), 8160, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PHandRk->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 8020, 20)->FindPin(TEXT("L_Ranks")), PHandRk->FindPin(TEXT("RepHandCardRanks")));
        UK2Node_VariableSet* PHandCU = DGRBP::AddVarSet(G, TEXT("RepHandCanUse"), 8400, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PHandCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CanUse"), 8260, 20)->FindPin(TEXT("L_CanUse")), PHandCU->FindPin(TEXT("RepHandCanUse")));

        DGRBP::Exec(BrCard, PHandC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PHandC, PHandS); DGRBP::Exec(PHandS, PHandT); DGRBP::Exec(PHandT, PHandRk); DGRBP::Exec(PHandRk, PHandCU);

        // Player alcohol & EffectiveMax
        UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), 8640, 40, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetPA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* PushPA = DGRBP::AddVarSet(G, TEXT("RepPlayerCurrentAlcohol"), 8680, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushPA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPA->FindPin(TEXT("PlayerCurrentAlcohol")), PushPA->FindPin(TEXT("RepPlayerCurrentAlcohol")));

        UK2Node_CallFunction* GetEffM = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 8920, -100);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetEffM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* PushPM = DGRBP::AddVarSet(G, TEXT("RepPlayerAlcoholMax"), 9180, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushPM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetEffM->FindPin(TEXT("MaxAlc")), PushPM->FindPin(TEXT("RepPlayerAlcoholMax")));

        // Compute RepCanStandUp: player may stand up ONLY before pressing "Play" (BattlePhase == 1) (Item 8)
        auto GetCBool = [&](const TCHAR* Name, int32 OX, int32 OY) {
            UK2Node_VariableGet* V = DGRBP::AddVarGet(G, Name, OX, OY, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), V->FindPin(UEdGraphSchema_K2::PN_Self));
            return V->FindPin(Name);
        };
        UEdGraphPin* Ph = GetCBool(TEXT("BattlePhase"), 9320, 60);
        UK2Node_CallFunction* IsP1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 9480, 40);
        DGRBP::Connect(Ph, IsP1->FindPin(TEXT("A"))); IsP1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* PushSU = DGRBP::AddVarSet(G, TEXT("RepCanStandUp"), 9440, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushSU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(IsP1->GetReturnValuePin(), PushSU->FindPin(TEXT("RepCanStandUp")));

        // Compute RerollCost (cost of NEXT reroll = CurrentTurnRerolls + 1) & SuggestedChangeCost via live BPFL_DGR_BattleMath
        UK2Node_CallFunction* CallCM = DGRBP::AddCall(G, CoreClass, TEXT("GetActiveCoinAndCostMult"), 9720, -100);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallCM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CallBase = DGRBP::AddCall(G, MathClass, TEXT("GetRerollCostBase"), 9900, -100);
        if (!DGRBP::Connect(GetCBool(TEXT("CurrentLevel"), 9740, 20), CallBase->FindPin(TEXT("Level"))) ||
            !DGRBP::Connect(GetCBool(TEXT("CurrentRound"), 9740, -40), CallBase->FindPin(TEXT("Round")))) {
            OutErr = TEXT("SyncActivePlayerHUDState: failed to wire GetRerollCostBase::Level/Round");
            return false;
        }
        UK2Node_CallFunction* NextRoll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 9960, 80);
        DGRBP::Connect(GetCBool(TEXT("CurrentTurnRerolls"), 9800, 80), NextRoll->FindPin(TEXT("A")));
        NextRoll->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* CallRC = DGRBP::AddCall(G, MathClass, TEXT("GetRerollCost"), 10120, -100);
        if (!DGRBP::Connect(NextRoll->GetReturnValuePin(), CallRC->FindPin(TEXT("TurnRerolls"))) ||
            !DGRBP::Connect(GetCBool(TEXT("PlayerFreeChangeCount"), 9940, 160), CallRC->FindPin(TEXT("FreeChangeCountPerTurn"))) ||
            !DGRBP::Connect(CallBase->GetReturnValuePin(), CallRC->FindPin(TEXT("RerollCostBase"))) ||
            !DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallRC->FindPin(TEXT("CostCoinMultiplier")))) {
            OutErr = TEXT("SyncActivePlayerHUDState: failed to wire GetRerollCost input pins");
            return false;
        }
        UK2Node_VariableSet* PushRC = DGRBP::AddVarSet(G, TEXT("RepRerollCost"), 10380, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushRC->FindPin(UEdGraphSchema_K2::PN_Self));
        if (!DGRBP::Connect(CallRC->GetReturnValuePin(), PushRC->FindPin(TEXT("RepRerollCost")))) {
            OutErr = TEXT("SyncActivePlayerHUDState: failed to wire GetRerollCost::ReturnValue -> RepRerollCost");
            return false;
        }

        UK2Node_CallFunction* CallSugCost = DGRBP::AddCall(G, MathClass, TEXT("GetFamRuleChangeCost"), 10460, 40);
        DGRBP::Connect(GetCBool(TEXT("SuggestedBaseChangeCost"), 10280, 60), CallSugCost->FindPin(TEXT("BaseChangeCost")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallSugCost->FindPin(TEXT("CostCoinMultiplier")));
        UK2Node_VariableSet* PushSC = DGRBP::AddVarSet(G, TEXT("RepSuggestedChangeCost"), 10520, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushSC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CallSugCost->GetReturnValuePin(), PushSC->FindPin(TEXT("RepSuggestedChangeCost")));

        // Compute active TrickTax card coin cost (0 when TrickTax 19 inactive, else 10 * CostCoinMultiplier)
        UK2Node_CallFunction* CallHasTax = DGRBP::AddCall(G, CoreClass, TEXT("HasActiveFamTrick"), 10460, 180);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallHasTax->FindPin(UEdGraphSchema_K2::PN_Self));
        CallHasTax->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("19");
        UK2Node_CallFunction* CallTrickCost = DGRBP::AddCall(G, MathClass, TEXT("GetTrickUseCoinCost"), 10580, 180);
        DGRBP::Connect(CallHasTax->FindPin(TEXT("bActive")), CallTrickCost->FindPin(TEXT("bTrickTaxActive")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallTrickCost->FindPin(TEXT("CostCoinMultiplier")));
        UK2Node_VariableSet* PushTC = DGRBP::AddVarSet(G, TEXT("RepTrickUseCoinCost"), 10600, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushTC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CallTrickCost->GetReturnValuePin(), PushTC->FindPin(TEXT("RepTrickUseCoinCost")));

        UK2Node_VariableSet* PushHL = DGRBP::AddVarSet(G, TEXT("RepPlayerHandLimit"), 10740, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushHL->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCBool(TEXT("PlayerHandLimit"), 10660, 20), PushHL->FindPin(TEXT("RepPlayerHandLimit")));

        // Bump RepCombatHudRevision once (triggers single OnRep refresh on both listen-host and remote clients)
        UK2Node_VariableGet* GetRevOn = DGRBP::AddVarGet(G, TEXT("RepCombatHudRevision"), 10840, 40, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), GetRevOn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IncRevOn = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 10980, 40);
        DGRBP::Connect(GetRevOn->FindPin(TEXT("RepCombatHudRevision")), IncRevOn->FindPin(TEXT("A")));
        IncRevOn->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetRevOn = DGRBP::AddVarSet(G, TEXT("RepCombatHudRevision"), 11120, -100, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), SetRevOn->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(IncRevOn->GetReturnValuePin(), SetRevOn->FindPin(TEXT("RepCombatHudRevision")));

        auto* PushRequired = DGRBP::AddVarSet(G, TEXT("RepHandRequiredAlcohol"), 8600, -1000, BridgeClass);
        DGRBP::Connect(GetLB->FindPin(TEXT("L_Bridge")), PushRequired->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_RequiredAlcohol"), 8400, -1000)->FindPin(TEXT("L_RequiredAlcohol")), PushRequired->FindPin(TEXT("RepHandRequiredAlcohol")));
        DGRBP::Exec(PHandCU, PushRequired); DGRBP::Exec(PushRequired, PushPA); DGRBP::Exec(PushPA, GetEffM); DGRBP::Exec(GetEffM, PushPM);
        DGRBP::Exec(PushPM, PushSU); DGRBP::Exec(PushSU, CallCM);
        if (!DGRBP::Exec(CallCM, CallBase) || !DGRBP::Exec(CallBase, CallRC) || !DGRBP::Exec(CallRC, PushRC)) {
            OutErr = TEXT("SyncActivePlayerHUDState: failed to exec-chain GetRerollCostBase/GetRerollCost");
            return false;
        }
        DGRBP::Exec(PushRC, CallSugCost); DGRBP::Exec(CallSugCost, PushSC);
        DGRBP::Exec(PushSC, CallHasTax); DGRBP::Exec(CallHasTax, CallTrickCost); DGRBP::Exec(CallTrickCost, PushTC);
        DGRBP::Exec(PushTC, PushHL); DGRBP::Exec(PushHL, SetRevOn); DGRBP::Exec(SetRevOn, SetIncI);
    }

    return true;
}

} // namespace DGRCombatAV
