#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildDeckAndRules.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "K2Node_Self.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

namespace DGRBattleCore {

namespace Detail {

inline UK2Node_FunctionResult* AddResult(UEdGraph* G, int32 X, int32 Y = 0) {
    UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, X, Y);
    if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) {
        Res->AllocateDefaultPins();
    }
    return Res;
}

inline UEdGraphPin* MathBin(UEdGraph* G, const TCHAR* Fn, UEdGraphPin* A, UEdGraphPin* B,
                            int32 X, int32 Y, const TCHAR* DefB = nullptr) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Fn, X, Y);
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (DefB) N->FindPin(TEXT("B"))->DefaultValue = DefB;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MathNot(UEdGraph* G, UEdGraphPin* A, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), X, Y);
    DGRBP::Connect(A, N->FindPin(TEXT("A")));
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MathSelectInt(UEdGraph* G, UEdGraphPin* PickA, UEdGraphPin* A, UEdGraphPin* B,
                                  int32 X, int32 Y, const TCHAR* DefA = nullptr, const TCHAR* DefB = nullptr) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X, Y);
    DGRBP::Connect(PickA, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (DefA) N->FindPin(TEXT("A"))->DefaultValue = DefA;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (DefB) N->FindPin(TEXT("B"))->DefaultValue = DefB;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MathSelectFloat(UEdGraph* G, UEdGraphPin* PickA, UEdGraphPin* A, UEdGraphPin* B,
                                    int32 X, int32 Y, const TCHAR* DefA = nullptr, const TCHAR* DefB = nullptr) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), X, Y);
    DGRBP::Connect(PickA, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (DefA) N->FindPin(TEXT("A"))->DefaultValue = DefA;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (DefB) N->FindPin(TEXT("B"))->DefaultValue = DefB;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MathClampInt(UEdGraph* G, UEdGraphPin* V, int32 MinV, int32 MaxV, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), X, Y);
    DGRBP::Connect(V, N->FindPin(TEXT("Value")));
    N->FindPin(TEXT("Min"))->DefaultValue = FString::FromInt(MinV);
    N->FindPin(TEXT("Max"))->DefaultValue = FString::FromInt(MaxV);
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MathMaxInt(UEdGraph* G, UEdGraphPin* A, int32 BVal, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), X, Y);
    DGRBP::Connect(A, N->FindPin(TEXT("A")));
    N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(BVal);
    return N->GetReturnValuePin();
}

inline UK2Node_CallArrayFunction* ArrClear(UEdGraph* G, UEdGraphPin* ArrPin, int32 X, int32 Y) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    return N;
}

inline UK2Node_CallArrayFunction* ArrAdd(UEdGraph* G, UEdGraphPin* ArrPin, UEdGraphPin* ValPin,
                                         int32 X, int32 Y, const TCHAR* DefVal = nullptr) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Add"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    if (ValPin) DGRBP::Connect(ValPin, N->FindPin(TEXT("NewItem")));
    else if (DefVal) N->FindPin(TEXT("NewItem"))->DefaultValue = DefVal;
    return N;
}

inline UK2Node_CallArrayFunction* ArrSet(UEdGraph* G, UEdGraphPin* ArrPin, UEdGraphPin* IdxPin,
                                         UEdGraphPin* ValPin, int32 X, int32 Y,
                                         const TCHAR* DefIdx = nullptr, const TCHAR* DefVal = nullptr) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Set"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    if (IdxPin) DGRBP::Connect(IdxPin, N->FindPin(TEXT("Index")));
    else if (DefIdx) N->FindPin(TEXT("Index"))->DefaultValue = DefIdx;
    if (ValPin) DGRBP::Connect(ValPin, N->FindPin(TEXT("Item")));
    else if (DefVal) N->FindPin(TEXT("Item"))->DefaultValue = DefVal;
    if (UEdGraphPin* SzPin = N->FindPin(TEXT("bSizeToFit"))) SzPin->DefaultValue = TEXT("true");
    return N;
}

inline UEdGraphPin* ArrGet(UEdGraph* G, UEdGraphPin* ArrPin, UEdGraphPin* IdxPin,
                           int32 X, int32 Y, const TCHAR* DefIdx = nullptr) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Get"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    if (IdxPin) DGRBP::Connect(IdxPin, N->FindPin(TEXT("Index")));
    else if (DefIdx) N->FindPin(TEXT("Index"))->DefaultValue = DefIdx;
    return N->FindPin(TEXT("Item"));
}

inline UEdGraphPin* ArrLen(UEdGraph* G, UEdGraphPin* ArrPin, int32 X, int32 Y) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Length"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    return N->GetReturnValuePin();
}

inline UK2Node_CallArrayFunction* ArrRemove(UEdGraph* G, UEdGraphPin* ArrPin, UEdGraphPin* IdxPin, int32 X, int32 Y) {
    UK2Node_CallArrayFunction* N = DGRBP::AddArrayCall(G, TEXT("Array_Remove"), X, Y);
    DGRBP::Connect(ArrPin, N->FindPin(TEXT("TargetArray")));
    DGRBP::Connect(IdxPin, N->FindPin(TEXT("IndexToRemove")));
    return N;
}

inline UEdGraphPin* GetVarPin(UEdGraph* G, const TCHAR* Name, int32 X, int32 Y) {
    return DGRBP::AddVarGet(G, Name, X, Y)->FindPin(Name);
}

inline UEdGraphPin* GetLocPin(UEdGraph* G, const TCHAR* Name, int32 X, int32 Y) {
    return DGRBP::AddLocalVarGet(G, G, Name, X, Y)->FindPin(Name);
}

inline UK2Node_VariableSet* SetVarVal(UEdGraph* G, const TCHAR* Name, UEdGraphPin* ValPin,
                                      int32 X, int32 Y, const TCHAR* DefVal = nullptr) {
    UK2Node_VariableSet* S = DGRBP::AddVarSet(G, Name, X, Y);
    if (ValPin) DGRBP::Connect(ValPin, S->FindPin(Name));
    else if (DefVal) S->FindPin(Name)->DefaultValue = DefVal;
    return S;
}

inline UK2Node_VariableSet* SetLocVal(UEdGraph* G, const TCHAR* Name, UEdGraphPin* ValPin,
                                      int32 X, int32 Y, const TCHAR* DefVal = nullptr) {
    UK2Node_VariableSet* S = DGRBP::AddLocalVarSet(G, G, Name, X, Y);
    if (ValPin) DGRBP::Connect(ValPin, S->FindPin(Name));
    else if (DefVal) S->FindPin(Name)->DefaultValue = DefVal;
    return S;
}

inline FName SeqPin0(UK2Node_ExecutionSequence* Seq) {
    return Seq->GetThenPinGivenIndex(0)->PinName;
}

} // namespace Detail

inline UEdGraphNode* WireNotifyCounterAction(UEdGraph* G, UClass* GMClass, UEdGraphNode* Entry, int32 X, int32 Y,
                                             FName EntryPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), X, Y + 80);
    UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 180, Y + 80);
    DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, X + 360, Y);
    DGRBP::Exec(Entry, BrGM, EntryPin);
    DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

    UK2Node_CallFunction* Notify = DGRBP::AddCall(G, GMClass, TEXT("NotifyCounterAction"), X + 600, Y - 40);
    DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), Notify->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Exec(BrGM, Notify, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 860, Y);
    DGRBP::Exec(Notify, Merge);
    DGRBP::Exec(BrGM, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireNotifyAV(UEdGraph* G, UClass* GMClass, UEdGraphNode* Entry, const TCHAR* EventCode,
                                  UEdGraphPin* ParamAPin, UEdGraphPin* ParamBPin, int32 X, int32 Y,
                                  FName EntryPin = UEdGraphSchema_K2::PN_Then,
                                  const TCHAR* DefA = TEXT("0"), const TCHAR* DefB = TEXT("0")) {
    UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), X, Y + 90);
    UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 180, Y + 90);
    DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, X + 360, Y);
    if (Entry) DGRBP::Exec(Entry, BrGM, EntryPin);
    DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

    UK2Node_CallFunction* Notify = DGRBP::AddCall(G, GMClass, TEXT("NotifyBattlePhaseAV"), X + 580, Y - 40);
    DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), Notify->FindPin(UEdGraphSchema_K2::PN_Self));
    Notify->FindPin(TEXT("EventCode"))->DefaultValue = EventCode;
    if (ParamAPin) DGRBP::Connect(ParamAPin, Notify->FindPin(TEXT("ParamA")));
    else Notify->FindPin(TEXT("ParamA"))->DefaultValue = DefA;
    if (ParamBPin) DGRBP::Connect(ParamBPin, Notify->FindPin(TEXT("ParamB")));
    else Notify->FindPin(TEXT("ParamB"))->DefaultValue = DefB;
    DGRBP::Exec(BrGM, Notify, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 900, Y);
    DGRBP::Exec(Notify, Merge);
    DGRBP::Exec(BrGM, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UBlueprint* BuildBattleCoreBlueprint(UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP,
                                            UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                                            UBlueprint* GameManagerBP, FString& OutErr) {
    if (!BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP || !GameManagerBP) {
        OutErr = TEXT("Null dependency Blueprint passed to BuildBattleCoreBlueprint");
        return nullptr;
    }

    UDataTable* SkillCardsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_SkillCards.DT_DGR_SkillCards"), OutErr);
    if (!SkillCardsDT || !SkillCardsDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_SkillCards");
        return nullptr;
    }

    UClass* MathClass = BattleMathBP->GeneratedClass;
    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* VFXClass = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass = CoinFlipBP->GeneratedClass;
    UClass* GMClass = GameManagerBP->GeneratedClass;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BattleCore"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("CreateFreshBlueprint failed for BP_DGR_BattleCore");
        return nullptr;
    }

    using namespace Detail;

    const FEdGraphPinType IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
    const FEdGraphPinType FloatT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float);
    const FEdGraphPinType BoolT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean);
    const FEdGraphPinType IntArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array);
    const FEdGraphPinType BoolArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array);
    const FEdGraphPinType FloatArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array);

    // Subsystem references
    DGRBP::AddVariable(BP, TEXT("OwnerGameManager"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, GMClass), TEXT(""), false, false);
    DGRBP::AddVariable(BP, TEXT("DeckAndRules"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DeckClass), TEXT(""), false, false);
    DGRBP::AddVariable(BP, TEXT("DrinkVFXController"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, VFXClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("CoinFlipActor"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CoinClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("ActiveDrinkerChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), TEXT(""), true, false);

    // Replicated table state (RepNotify for Late Join & 3D screens)
    DGRBP::AddVariable(BP, TEXT("BattlePhase"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("CurrentLevel"), IntT, TEXT("1"), true, true);
    DGRBP::AddVariable(BP, TEXT("CurrentRound"), IntT, TEXT("1"), true, true);
    DGRBP::AddVariable(BP, TEXT("bHardMode"), BoolT, TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("FamCurrentAlcohol"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("FamAlcoholMax"), IntT, TEXT("6"), true, true);
    DGRBP::AddVariable(BP, TEXT("FamRuleGauge"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("FamRuleGaugeOverflow"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("ActiveFamTrickA"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("ActiveFamTrickB"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("SuggestedFamTrickA"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("SuggestedFamTrickB"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("SuggestedBaseChangeCost"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("BoardDrinkIDs"), IntArrT, TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("BoardDrinkAlcohols"), IntArrT, TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("BoardGlassOpened"), BoolArrT, TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("BoardGlassMultipliers"), FloatArrT, TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("BoardGlassBroken"), BoolArrT, TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("CurrentTurnRerolls"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("LastDeckBonus"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("bAstarquilaUnlocked"), BoolT, TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("TableStateRevision"), IntT, TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("ClientRepSyncCount"), IntT, TEXT("0"), false, false);

    // Player battle state (per-player progress lives in BP_DGR_GameManager *ByKey SSOT keyed by ActivePlayerKey)
    const FEdGraphPinType StrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
    DGRBP::AddVariable(BP, TEXT("ActivePlayerKey"), StrT, TEXT("DefaultPlayer"), true, false);
    DGRBP::AddVariable(BP, TEXT("PlayerCurrentAlcohol"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("PlayerAlcoholMax"), IntT, TEXT("15"), true, false);
    DGRBP::AddVariable(BP, TEXT("PlayerLiverLevel"), IntT, TEXT("1"), true, false);
    DGRBP::AddVariable(BP, TEXT("PlayerTrickCount"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("PlayerHandLimit"), IntT, TEXT("2"), false, false);
    DGRBP::AddVariable(BP, TEXT("PlayerFreeChangeCount"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("PlayerCoinMultSoul"), FloatT, TEXT("1.0"), false, false);
    DGRBP::AddVariable(BP, TEXT("PlayerSoulAlcoholOffset"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("bFamRestrictionActive"), BoolT, TEXT("false"), false, false);

    // Per-turn & outcome state (replicated so clients match server on forcing cards like 0002 TwoHands)
    DGRBP::AddVariable(BP, TEXT("AllowedTrickID"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("bTwoHandsActive"), BoolT, TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bTwoHandsHalfProc"), BoolT, TEXT("false"), false, false);
    DGRBP::AddVariable(BP, TEXT("bMadnessBellProc"), BoolT, TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bBreakthroughActive"), BoolT, TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bPukeyKissActive"), BoolT, TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("PendingPukeyKissReplaceChecks"), IntT, TEXT("-1"), false, false);
    DGRBP::AddVariable(BP, TEXT("PendingBreakthroughChecks"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("PendingDopingCardIDs"), IntArrT, TEXT(""), false, false);
    DGRBP::AddVariable(BP, TEXT("PendingCoinFlipGlassIdx"), IntT, TEXT("-1"), false, false);
    DGRBP::AddVariable(BP, TEXT("PlayerPickedGlass0"), IntT, TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("PlayerPickedGlass1"), IntT, TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("FamPickedGlass0"), IntT, TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("FamPickedGlass1"), IntT, TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("BartenderPlacedIdx"), IntT, TEXT("-1"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastPlayerDelta"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("LastFamDelta"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("LastPlayerDrinkCount"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastFamDrinkCount"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastFamAlcBeforeDrink"), IntT, TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("bLastFamDrinkStrong"), BoolT, TEXT("false"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastRoundOutcome"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("bLastIsOverkill"), BoolT, TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("LastVictoryReward"), IntT, TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("bFinalVerdictRollbackTriggered"), BoolT, TEXT("false"), false, false);
    DGRBP::AddVariable(BP, TEXT("CheerHoldSeconds"), FloatT, TEXT("4.85"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastComputedCheerHoldSec"), FloatT, TEXT("0.0"), false, false);

    // -------------------------------------------------------------------------
    // 0. RepNotify sync helper: OnTableStateUpdated() + wire OnRep_TableStateRevision
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("OnTableStateUpdated"), Entry);
        UEdGraphPin* Cnt = GetVarPin(G, TEXT("ClientRepSyncCount"), 180, 120);
        UEdGraphPin* Inc = MathBin(G, TEXT("Add_IntInt"), Cnt, nullptr, 340, 120, TEXT("1"));
        UK2Node_VariableSet* SetCnt = SetVarVal(G, TEXT("ClientRepSyncCount"), Inc, 520, 0);
        DGRBP::Exec(Entry, SetCnt);
    }
    for (const TCHAR* RepFn : {
             TEXT("OnRep_TableStateRevision"), TEXT("OnRep_BattlePhase"), TEXT("OnRep_FamCurrentAlcohol"),
             TEXT("OnRep_FamAlcoholMax"), TEXT("OnRep_FamRuleGauge"), TEXT("OnRep_ActiveFamTrickA"),
             TEXT("OnRep_ActiveFamTrickB"), TEXT("OnRep_BoardDrinkIDs"), TEXT("OnRep_BoardGlassOpened") }) {
        UK2Node_FunctionEntry* RepE = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, RepFn, RepE, OutErr);
        if (!RepG) return nullptr;
        UK2Node_CallFunction* CallUpd = DGRBP::AddSelfCall(RepG, TEXT("OnTableStateUpdated"), 280, 0);
        DGRBP::Exec(RepE, CallUpd);
    }

    // Helper: BumpTableStateRevision()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("BumpTableStateRevision"), Entry);
        UEdGraphPin* Rev = GetVarPin(G, TEXT("TableStateRevision"), 180, 120);
        UEdGraphPin* Inc = MathBin(G, TEXT("Add_IntInt"), Rev, nullptr, 340, 120, TEXT("1"));
        UK2Node_VariableSet* SetRev = SetVarVal(G, TEXT("TableStateRevision"), Inc, 520, 0);
        DGRBP::Exec(Entry, SetRev);
        UK2Node_CallFunction* CallUpd = DGRBP::AddSelfCall(G, TEXT("OnTableStateUpdated"), 760, 0);
        DGRBP::Exec(SetRev, CallUpd);
        UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 980, 120);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1160, 120);
        DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(CallUpd, BrGM);
        DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());
        UK2Node_CallFunction* SyncHUD = DGRBP::AddCall(G, GMClass, TEXT("SyncActivePlayerHUDState"), 1580, -40);
        DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), SyncHUD->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrGM, SyncHUD, UEdGraphSchema_K2::PN_Then);
    }

    // Helper: CleanupRoundVisuals() — clears pending cheer timer, resets Malt Rockbearer scale & hides 3D coin
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CleanupRoundVisuals"), Entry);
        UK2Node_Self* SelfClr = DGRBP::SpawnNode<UK2Node_Self>(G, 40, 140);
        SelfClr->AllocateDefaultPins();
        UK2Node_CallFunction* ClrTmr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 140, 0);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmr->FindPin(TEXT("Object")));
        ClrTmr->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RunPostCheerPhases");
        UK2Node_CallFunction* ClrTmr2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 240, -100);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmr2->FindPin(TEXT("Object")));
        ClrTmr2->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("DelayedEnterPlayDrinkToBoard");
        UK2Node_CallFunction* ClrTmr3 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 360, -100);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmr3->FindPin(TEXT("Object")));
        ClrTmr3->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("CompleteAcceptSuggestedRule");
        DGRBP::Exec(Entry, ClrTmr);
        DGRBP::Exec(ClrTmr, ClrTmr2);
        DGRBP::Exec(ClrTmr2, ClrTmr3);

        UK2Node_CallFunction* ValV = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 340, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("DrinkVFXController"), 180, 120), ValV->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(ClrTmr3, BrV);
        DGRBP::Connect(ValV->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_CallFunction* CallRst = DGRBP::AddCall(G, VFXClass, TEXT("ResetMaltRockbearerScale"), 660, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("DrinkVFXController"), 480, 120), CallRst->FindPin(UEdGraphSchema_K2::PN_Self));
        // Bug #6: Also stop & destroy looping shot audio/VFX (BeerEffect_Blackout_heartbeat_Cue, Fuse, BlackLock) on all clients!
        UK2Node_CallFunction* CallClrVfx = DGRBP::AddCall(G, VFXClass, TEXT("Multicast_ClearShotVFX"), 860, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("DrinkVFXController"), 680, 120), CallClrVfx->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrV, CallRst, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallRst, CallClrVfx);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1080, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 920, 120), ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1260, 0);
        DGRBP::Exec(CallClrVfx, BrC);
        DGRBP::Exec(BrV, BrC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* CallHide = DGRBP::AddCall(G, CoinClass, TEXT("HideCoin"), 1400, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 1220, 120), CallHide->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrC, CallHide, UEdGraphSchema_K2::PN_Then);
    }

    // -------------------------------------------------------------------------
    // 1. HasActiveFamTrick(TrickID) -> bActive
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("HasActiveFamTrick"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), IntT, EGPD_Output);
        UEdGraphPin* EqA = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("ActiveFamTrickA"), 160, 100), InID, 340, 100);
        UEdGraphPin* EqB = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("ActiveFamTrickB"), 160, 180), InID, 340, 180);
        UEdGraphPin* Gt0 = MathBin(G, TEXT("Greater_IntInt"), InID, nullptr, 340, 260, TEXT("0"));
        UEdGraphPin* OrAB = MathBin(G, TEXT("BooleanOR"), EqA, EqB, 540, 140);
        UEdGraphPin* FinalB = MathBin(G, TEXT("BooleanAND"), OrAB, Gt0, 720, 180);
        UK2Node_FunctionResult* Res = AddResult(G, 920, 0);
        UEdGraphPin* OutB = Res->CreateUserDefinedPin(TEXT("bActive"), BoolT, EGPD_Input);
        DGRBP::Exec(Entry, Res);
        DGRBP::Connect(FinalB, OutB);
    }

    // -------------------------------------------------------------------------
    // 2. GetActiveCoinAndCostMult() -> Mult (3.0 Triple / 2.0 Double / 1.0)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetActiveCoinAndCostMult"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Mult"), FloatT, TEXT("1.0"));
        UK2Node_CallFunction* HasTrip = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 240, 0);
        HasTrip->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("2");
        DGRBP::Exec(Entry, HasTrip);
        UK2Node_IfThenElse* BrT = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(HasTrip, BrT);
        DGRBP::Connect(HasTrip->FindPin(TEXT("bActive")), BrT->GetConditionPin());

        UK2Node_VariableSet* Set3 = SetLocVal(G, TEXT("L_Mult"), nullptr, 760, -80, TEXT("3.0"));
        DGRBP::Exec(BrT, Set3, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* HasDbl = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 760, 100);
        HasDbl->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("1");
        DGRBP::Exec(BrT, HasDbl, UEdGraphSchema_K2::PN_Else);
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 1040, 100);
        DGRBP::Exec(HasDbl, BrD);
        DGRBP::Connect(HasDbl->FindPin(TEXT("bActive")), BrD->GetConditionPin());

        UK2Node_VariableSet* Set2 = SetLocVal(G, TEXT("L_Mult"), nullptr, 1280, 40, TEXT("2.0"));
        DGRBP::Exec(BrD, Set2, UEdGraphSchema_K2::PN_Then);

        UK2Node_FunctionResult* Res = AddResult(G, 1540, 0);
        UEdGraphPin* OutM = Res->CreateUserDefinedPin(TEXT("Mult"), FloatT, EGPD_Input);
        DGRBP::Exec(Set3, Res);
        DGRBP::Exec(Set2, Res);
        DGRBP::Exec(BrD, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Mult"), 1340, 220), OutM);
    }

    // -------------------------------------------------------------------------
    // 0b. SSOT bridge helpers (delegate all per-player state to OwnerGameManager by ActivePlayerKey)
    // -------------------------------------------------------------------------
    {
        // SSOT_GetCoins() -> Coins: int32
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_GetCoins"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_C"), IntT, TEXT("0"));
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallG = DGRBP::AddCall(G, GMClass, TEXT("GetPlayerCoins"), 620, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallG->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallG->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetL = SetLocVal(G, TEXT("L_C"), CallG->FindPin(TEXT("Coins")), 900, -40);
        DGRBP::Exec(Br, CallG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallG, SetL);
        UK2Node_FunctionResult* Res = AddResult(G, 1140, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_C"), 940, 140), Res->CreateUserDefinedPin(TEXT("Coins"), IntT, EGPD_Input));
        DGRBP::Exec(SetL, Res);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
    }
    {
        // SSOT_SetCoins(NewCoins: int32)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_SetCoins"), Entry);
        UEdGraphPin* InC = Entry->CreateUserDefinedPin(TEXT("NewCoins"), IntT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallS = DGRBP::AddCall(G, GMClass, TEXT("SetPlayerCoins"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallS->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InC, CallS->FindPin(TEXT("NewCoins")));
        DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);
    }
    {
        // SSOT_GetPenalties() -> (Penalty, IcepickCount, bIronWillBlocked)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_GetPenalties"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_P"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_I"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_B"), BoolT, TEXT("false"));
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallG = DGRBP::AddCall(G, GMClass, TEXT("GetPlayerRoundPenalties"), 620, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallG->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallG->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SP = SetLocVal(G, TEXT("L_P"), CallG->FindPin(TEXT("Penalty")), 920, -40);
        UK2Node_VariableSet* SI = SetLocVal(G, TEXT("L_I"), CallG->FindPin(TEXT("IcepickCount")), 1120, -40);
        UK2Node_VariableSet* SB = SetLocVal(G, TEXT("L_B"), CallG->FindPin(TEXT("bIronWillBlocked")), 1320, -40);
        DGRBP::Exec(Br, CallG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallG, SP); DGRBP::Exec(SP, SI); DGRBP::Exec(SI, SB);
        UK2Node_FunctionResult* Res = AddResult(G, 1580, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_P"), 1380, 140), Res->CreateUserDefinedPin(TEXT("Penalty"), IntT, EGPD_Input));
        DGRBP::Connect(GetLocPin(G, TEXT("L_I"), 1380, 200), Res->CreateUserDefinedPin(TEXT("IcepickCount"), IntT, EGPD_Input));
        DGRBP::Connect(GetLocPin(G, TEXT("L_B"), 1380, 260), Res->CreateUserDefinedPin(TEXT("bIronWillBlocked"), BoolT, EGPD_Input));
        DGRBP::Exec(SB, Res);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
    }
    {
        // SSOT_SetPenalties(Penalty, IcepickCount, bIronWillBlocked)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_SetPenalties"), Entry);
        UEdGraphPin* InP = Entry->CreateUserDefinedPin(TEXT("Penalty"), IntT, EGPD_Output);
        UEdGraphPin* InI = Entry->CreateUserDefinedPin(TEXT("IcepickCount"), IntT, EGPD_Output);
        UEdGraphPin* InB = Entry->CreateUserDefinedPin(TEXT("bIronWillBlocked"), BoolT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallS = DGRBP::AddCall(G, GMClass, TEXT("SetPlayerRoundPenalties"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallS->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InP, CallS->FindPin(TEXT("Penalty")));
        DGRBP::Connect(InI, CallS->FindPin(TEXT("IcepickCount")));
        DGRBP::Connect(InB, CallS->FindPin(TEXT("bIronWillBlocked")));
        DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);
    }
    // Bug #7: Split run-scoped Cool Off (0003) vs round-scoped Femme's Blessing (0017) penalty helpers
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_AddRunAlcPenalty"), Entry);
        UEdGraphPin* InD = Entry->CreateUserDefinedPin(TEXT("Delta"), IntT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br); DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallA = DGRBP::AddCall(G, GMClass, TEXT("AddPlayerRunAlcPenalty"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallA->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InD, CallA->FindPin(TEXT("Delta")));
        DGRBP::Exec(Br, CallA, UEdGraphSchema_K2::PN_Then);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_AddRoundAlcPenalty"), Entry);
        UEdGraphPin* InD = Entry->CreateUserDefinedPin(TEXT("Delta"), IntT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br); DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallA = DGRBP::AddCall(G, GMClass, TEXT("AddPlayerRoundAlcPenalty"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallA->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InD, CallA->FindPin(TEXT("Delta")));
        DGRBP::Exec(Br, CallA, UEdGraphSchema_K2::PN_Then);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_ClearRoundAlcPenalty"), Entry);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br); DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallC = DGRBP::AddCall(G, GMClass, TEXT("ClearPlayerRoundAlcPenalty"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallC->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Br, CallC, UEdGraphSchema_K2::PN_Then);
    }
    {
        // SSOT_GetHand() -> (Cards, Sealed, Remain)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_GetHand"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_C"), IntArrT);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_S"), BoolArrT);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_R"), IntArrT);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallG = DGRBP::AddCall(G, GMClass, TEXT("GetPlayerHandArrays"), 620, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallG->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallG->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SC = SetLocVal(G, TEXT("L_C"), CallG->FindPin(TEXT("Cards")), 920, -40);
        UK2Node_VariableSet* SS = SetLocVal(G, TEXT("L_S"), CallG->FindPin(TEXT("Sealed")), 1120, -40);
        UK2Node_VariableSet* SR = SetLocVal(G, TEXT("L_R"), CallG->FindPin(TEXT("Remain")), 1320, -40);
        DGRBP::Exec(Br, CallG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallG, SC); DGRBP::Exec(SC, SS); DGRBP::Exec(SS, SR);
        UK2Node_FunctionResult* Res = AddResult(G, 1580, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_C"), 1380, 140), Res->CreateUserDefinedPin(TEXT("Cards"), IntArrT, EGPD_Input));
        DGRBP::Connect(GetLocPin(G, TEXT("L_S"), 1380, 200), Res->CreateUserDefinedPin(TEXT("Sealed"), BoolArrT, EGPD_Input));
        DGRBP::Connect(GetLocPin(G, TEXT("L_R"), 1380, 260), Res->CreateUserDefinedPin(TEXT("Remain"), IntArrT, EGPD_Input));
        DGRBP::Exec(SR, Res);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
    }
    {
        // SSOT_SetHand(Cards, Sealed, Remain)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_SetHand"), Entry);
        UEdGraphPin* InC = Entry->CreateUserDefinedPin(TEXT("Cards"), IntArrT, EGPD_Output);
        UEdGraphPin* InS = Entry->CreateUserDefinedPin(TEXT("Sealed"), BoolArrT, EGPD_Output);
        UEdGraphPin* InR = Entry->CreateUserDefinedPin(TEXT("Remain"), IntArrT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 40, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallS = DGRBP::AddCall(G, GMClass, TEXT("SetPlayerHandArrays"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallS->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InC, CallS->FindPin(TEXT("Cards")));
        DGRBP::Connect(InS, CallS->FindPin(TEXT("Sealed")));
        DGRBP::Connect(InR, CallS->FindPin(TEXT("Remain")));
        DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);
    }
    {
        // SSOT_SyncIntox(CurrentAlcohol, AlcoholMax, bIsBust)
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_SyncIntox"), Entry);
        UEdGraphPin* InA = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), IntT, EGPD_Output);
        UEdGraphPin* InM = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), IntT, EGPD_Output);
        UEdGraphPin* InB = Entry->CreateUserDefinedPin(TEXT("bIsBust"), BoolT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 200);
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), 20, 200), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 440, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(MathBin(G, TEXT("BooleanAND"), ValGM->GetReturnValuePin(), ValCh->GetReturnValuePin(), 340, 160), Br->GetConditionPin());
        UK2Node_CallFunction* CallS = DGRBP::AddCall(G, GMClass, TEXT("SyncPlayerIntoxication"), 680, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 500, 140), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), 500, 200), CallS->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(InA, CallS->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InM, CallS->FindPin(TEXT("AlcoholMax")));
        DGRBP::Connect(InB, CallS->FindPin(TEXT("bIsBust")));
        DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);
    }
    {
        // SSOT_BustPlayer()
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_BustPlayer"), Entry);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 200);
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), 20, 200), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 440, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(MathBin(G, TEXT("BooleanAND"), ValGM->GetReturnValuePin(), ValCh->GetReturnValuePin(), 340, 160), Br->GetConditionPin());
        UK2Node_CallFunction* CallB = DGRBP::AddCall(G, GMClass, TEXT("BustPlayerInGame"), 680, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 500, 140), CallB->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), 500, 200), CallB->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 500, 260), CallB->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Br, CallB, UEdGraphSchema_K2::PN_Then);
    }
    {
        // SSOT_MarkParticipated()
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SSOT_MarkParticipated"), Entry);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallM = DGRBP::AddCall(G, GMClass, TEXT("MarkPlayerParticipatedInRound"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallM->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Br, CallM, UEdGraphSchema_K2::PN_Then);
    }

    // -------------------------------------------------------------------------
    // 3. GetEffectivePlayerAlcoholMax() -> MaxAlc = Max(1, PlayerAlcoholMax - SSOT_GetPenalties().Penalty)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetEffectivePlayerAlcoholMax"), Entry);
        UK2Node_CallFunction* GetPen = DGRBP::AddSelfCall(G, TEXT("SSOT_GetPenalties"), 200, 0);
        DGRBP::Exec(Entry, GetPen);
        UEdGraphPin* Sub = MathBin(G, TEXT("Subtract_IntInt"), GetVarPin(G, TEXT("PlayerAlcoholMax"), 360, 140),
                                   GetPen->FindPin(TEXT("Penalty")), 540, 140);
        UEdGraphPin* Max1 = MathMaxInt(G, Sub, 1, 720, 140);
        UK2Node_FunctionResult* Res = AddResult(G, 940, 0);
        UEdGraphPin* OutM = Res->CreateUserDefinedPin(TEXT("MaxAlc"), IntT, EGPD_Input);
        DGRBP::Exec(GetPen, Res);
        DGRBP::Connect(Max1, OutM);
    }

    // -------------------------------------------------------------------------
    // 4. EnsureCardRanksInit() & GetSkillRank(SkillID) & SetSkillRank(SkillID, Rank) -> GM *ByKey SSOT
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("EnsureCardRanksInit"), Entry);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* Ens = DGRBP::AddCall(G, GMClass, TEXT("EnsurePlayerProgressInitialized"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), Ens->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), Ens->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Br, Ens, UEdGraphSchema_K2::PN_Then);
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetSkillRank"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rank"), IntT, TEXT("0"));
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallR = DGRBP::AddCall(G, GMClass, TEXT("GetPlayerSkillRank"), 620, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallR->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InID, CallR->FindPin(TEXT("SkillID")));
        UK2Node_VariableSet* SetR = SetLocVal(G, TEXT("L_Rank"), CallR->FindPin(TEXT("Rank")), 920, -40);
        DGRBP::Exec(Br, CallR, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallR, SetR);
        UK2Node_FunctionResult* Res = AddResult(G, 1180, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Rank"), 980, 160), Res->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Input));
        DGRBP::Exec(SetR, Res);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetSkillRank"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        UEdGraphPin* InR = Entry->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Output);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 20, 120), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(ValGM->GetReturnValuePin(), Br->GetConditionPin());
        UK2Node_CallFunction* CallS = DGRBP::AddCall(G, GMClass, TEXT("SetPlayerSkillRank"), 620, 0);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 440, 140), CallS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 440, 220), CallS->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(InID, CallS->FindPin(TEXT("SkillID")));
        DGRBP::Connect(InR, CallS->FindPin(TEXT("Rank")));
        DGRBP::Exec(Br, CallS, UEdGraphSchema_K2::PN_Then);
    }

    // -------------------------------------------------------------------------
    // 5. GetSkillBaseReqAlcohol(SkillID, Rank) -> (BaseReq, bOffsetFromMax)
    //    Reads live RankReqR1..RankReqR4 & RankRequiredAlcoholMode from DT_DGR_SkillCards
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetSkillBaseReqAlcohol"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        UEdGraphPin* InR = Entry->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_BaseReq"), IntT, TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_IsOff"), BoolT, TEXT("false"));

        UEdGraphPin* ClR = MathClampInt(G, InR, 0, 3, 200, 120);
        UEdGraphPin* RNm = DGRDeckRules::MakeFourDigitRowName(G, TEXT("DA_SkillItemV2_"), InID, 180, 220);

        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, SkillCardsDT, 420, 0);
        DGRBP::Connect(RNm, GetR->GetRowNamePin());
        DGRBP::Exec(Entry, GetR);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, SkillCardsDT->RowStruct, 720, 200);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(SkillCardsDT->RowStruct->GetFName()));
        UEdGraphPin* PR1 = DGRBP::FindStructPin(Brk, TEXT("RankReqR1"));
        UEdGraphPin* PR2 = DGRBP::FindStructPin(Brk, TEXT("RankReqR2"));
        UEdGraphPin* PR3 = DGRBP::FindStructPin(Brk, TEXT("RankReqR3"));
        UEdGraphPin* PR4 = DGRBP::FindStructPin(Brk, TEXT("RankReqR4"));
        UEdGraphPin* PRaw = DGRBP::FindStructPin(Brk, TEXT("RawPropsJSON"));
        if (!PR1 || !PR2 || !PR3 || !PR4 || !PRaw) {
            OutErr = TEXT("Missing RankReqR1..R4/RawPropsJSON on ST_DGR_SkillCards");
            return nullptr;
        }

        UEdGraphPin* S23 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), ClR, nullptr, 1000, 300, TEXT("2")), PR3, PR4, 1180, 300);
        UEdGraphPin* S123 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), ClR, nullptr, 1000, 220, TEXT("1")), PR2, S23, 1360, 240);
        UEdGraphPin* FinalReq = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), ClR, nullptr, 1000, 140, TEXT("0")), PR1, S123, 1540, 180);

        UK2Node_CallFunction* HasOff = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 1020, 420);
        DGRBP::Connect(PRaw, HasOff->FindPin(TEXT("SearchIn")));
        HasOff->FindPin(TEXT("SubString"))->DefaultValue = TEXT("OffsetFromAlcoholMax");

        UK2Node_VariableSet* SetReq = SetLocVal(G, TEXT("L_BaseReq"), FinalReq, 1760, 0);
        UK2Node_VariableSet* SetOff = SetLocVal(G, TEXT("L_IsOff"), HasOff->GetReturnValuePin(), 1980, 0);
        DGRBP::Exec(GetR, SetReq, GetR->GetThenPin()->PinName);
        DGRBP::Exec(SetReq, SetOff);

        UK2Node_FunctionResult* Res = AddResult(G, 2280, 0);
        UEdGraphPin* OutReq = Res->CreateUserDefinedPin(TEXT("BaseReq"), IntT, EGPD_Input);
        UEdGraphPin* OutOff = Res->CreateUserDefinedPin(TEXT("bOffsetFromMax"), BoolT, EGPD_Input);
        DGRBP::Exec(SetOff, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, Res, 1000, 380);
        DGRBP::Connect(GetLocPin(G, TEXT("L_BaseReq"), 2060, 160), OutReq);
        DGRBP::Connect(GetLocPin(G, TEXT("L_IsOff"), 2060, 240), OutOff);
    }

    // -------------------------------------------------------------------------
    // 6. Helpers: CountActiveSkillCopies, SumPassiveOffsets, AddCardToHandOrCoins, ReplaceActiveCardsInHand
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CountActiveSkillCopies"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TargetID"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cnt"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 160, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 420, 0);
        DGRBP::Exec(Entry, GetH);
        DGRBP::Exec(GetH, CacheC);

        UEdGraphPin* Len = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 460, 140), 640, 140);
        UEdGraphPin* Cond = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Idx"), 460, 220), Len, 800, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(CacheC, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UEdGraphPin* Elem = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 1180, 140), GetLocPin(G, TEXT("L_Idx"), 1180, 220), 1360, 160);
        UEdGraphPin* Eq = MathBin(G, TEXT("EqualEqual_IntInt"), Elem, InID, 1540, 160);
        UK2Node_IfThenElse* BrEq = DGRBP::AddBranch(G, 1720, -40);
        DGRBP::Exec(BrLoop, BrEq, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Eq, BrEq->GetConditionPin());

        UEdGraphPin* IncC = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 1900, 100), nullptr, 2060, 100, TEXT("1"));
        UK2Node_VariableSet* SetC = SetLocVal(G, TEXT("L_Cnt"), IncC, 2220, -80);
        DGRBP::Exec(BrEq, SetC, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* IncI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Idx"), 2400, 140), nullptr, 2560, 140, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_Idx"), IncI, 2720, -40);
        DGRBP::Exec(SetC, SetI);
        DGRBP::Exec(BrEq, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);

        UK2Node_FunctionResult* Res = AddResult(G, 1240, 260);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Copies"), IntT, EGPD_Input);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cnt"), 1040, 320), OutC);
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SumPassiveOffsets"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DL"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_HI"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 160, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 420, 0);
        DGRBP::Exec(Entry, GetH);
        DGRBP::Exec(GetH, CacheC);

        UEdGraphPin* Len = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 460, 140), 640, 140);
        UEdGraphPin* Cond = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Idx"), 460, 220), Len, 800, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(CacheC, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UEdGraphPin* Elem = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 1180, 140), GetLocPin(G, TEXT("L_Idx"), 1180, 220), 1360, 160);
        UEdGraphPin* Ge101 = MathBin(G, TEXT("GreaterEqual_IntInt"), Elem, nullptr, 1540, 120, TEXT("101"));
        UEdGraphPin* Le104 = MathBin(G, TEXT("LessEqual_IntInt"), Elem, nullptr, 1540, 200, TEXT("104"));
        UEdGraphPin* IsDL = MathBin(G, TEXT("BooleanAND"), Ge101, Le104, 1720, 160);
        UK2Node_IfThenElse* BrDL = DGRBP::AddBranch(G, 1880, -60);
        DGRBP::Exec(BrLoop, BrDL, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsDL, BrDL->GetConditionPin());

        UEdGraphPin* DLVal = MathBin(G, TEXT("Subtract_IntInt"), Elem, nullptr, 2080, 80, TEXT("100"));
        UEdGraphPin* NewDL = MathBin(G, TEXT("Subtract_IntInt"), GetLocPin(G, TEXT("L_DL"), 2080, 160), DLVal, 2260, 100);
        UK2Node_VariableSet* SetDL = SetLocVal(G, TEXT("L_DL"), NewDL, 2440, -100);
        DGRBP::Exec(BrDL, SetDL, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* Ge201 = MathBin(G, TEXT("GreaterEqual_IntInt"), Elem, nullptr, 2080, 260, TEXT("201"));
        UEdGraphPin* Le204 = MathBin(G, TEXT("LessEqual_IntInt"), Elem, nullptr, 2080, 340, TEXT("204"));
        UEdGraphPin* IsHI = MathBin(G, TEXT("BooleanAND"), Ge201, Le204, 2260, 300);
        UK2Node_IfThenElse* BrHI = DGRBP::AddBranch(G, 2440, 80);
        DGRBP::Exec(BrDL, BrHI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsHI, BrHI->GetConditionPin());

        UEdGraphPin* HIVal = MathBin(G, TEXT("Subtract_IntInt"), Elem, nullptr, 2640, 220, TEXT("200"));
        UEdGraphPin* NewHI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_HI"), 2640, 300), HIVal, 2820, 240);
        UK2Node_VariableSet* SetHI = SetLocVal(G, TEXT("L_HI"), NewHI, 3000, 40);
        DGRBP::Exec(BrHI, SetHI, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* IncI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Idx"), 3200, 160), nullptr, 3360, 160, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_Idx"), IncI, 3520, -40);
        DGRBP::Exec(SetDL, SetI);
        DGRBP::Exec(SetHI, SetI);
        DGRBP::Exec(BrHI, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);

        UK2Node_FunctionResult* Res = AddResult(G, 1240, 360);
        UEdGraphPin* OutDL = Res->CreateUserDefinedPin(TEXT("DemonLiverOffset"), IntT, EGPD_Input);
        UEdGraphPin* OutHI = Res->CreateUserDefinedPin(TEXT("HeavyIntoxOffset"), IntT, EGPD_Input);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_DL"), 1040, 400), OutDL);
        DGRBP::Connect(GetLocPin(G, TEXT("L_HI"), 1040, 480), OutHI);
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AddCardToHandOrCoins"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        UEdGraphPin* InRem = Entry->CreateUserDefinedPin(TEXT("RemainTurns"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Added"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Coins"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 160, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 420, 0);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 640, 0);
        UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 860, 0);
        DGRBP::Exec(Entry, GetH);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS); DGRBP::Exec(CacheS, CacheR);

        // Allow drawn cards to exceed PlayerHandLimit (capped strictly at 10 3D CardFan slots).
        // Excess cards MUST be discarded in Phase 3 via DiscardCardsFromHand (snap12 Item 4).
        UEdGraphPin* Len = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 900, 140), 1080, 140);
        UEdGraphPin* HasSpace = MathBin(G, TEXT("Less_IntInt"), Len, nullptr, 1260, 160, TEXT("10"));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 1440, 0);
        DGRBP::Exec(CacheR, Br);
        DGRBP::Connect(HasSpace, Br->GetConditionPin());

        // True: add card (even over PlayerHandLimit) and write back to SSOT
        UK2Node_CallArrayFunction* A1 = ArrAdd(G, GetLocPin(G, TEXT("L_Cards"), 1640, -100), InID, 1680, -80);
        UK2Node_CallArrayFunction* A2 = ArrAdd(G, GetLocPin(G, TEXT("L_Sealed"), 1900, -100), nullptr, 1940, -80, TEXT("false"));
        UK2Node_CallArrayFunction* A3 = ArrAdd(G, GetLocPin(G, TEXT("L_Remain"), 2160, -100), InRem, 2200, -80);
        UK2Node_CallFunction* SetH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 2460, -80);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 2280, -200), SetH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 2280, -160), SetH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 2280, -120), SetH->FindPin(TEXT("Remain")));
        UK2Node_VariableSet* SetAd = SetLocVal(G, TEXT("L_Added"), nullptr, 2740, -80, TEXT("true"));
        DGRBP::Exec(Br, A1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(A1, A2); DGRBP::Exec(A2, A3); DGRBP::Exec(A3, SetH); DGRBP::Exec(SetH, SetAd);

        UK2Node_FunctionResult* Res = AddResult(G, 3000, 0);
        UEdGraphPin* OutA = Res->CreateUserDefinedPin(TEXT("bAdded"), BoolT, EGPD_Input);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("CoinsAdded"), IntT, EGPD_Input);
        DGRBP::Exec(SetAd, Res);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Added"), 2800, 260), OutA);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Coins"), 2800, 340), OutC);
    }

    // DiscardCardsFromHand(DiscardIndices: TArray<int32>) -> (bSuccess: bool, CoinsAwarded: int32)
    // Original DGR (0x144e09780): discards EXACTLY Overflow = Hand.Num() - HandLimit unique valid cards (active or passive),
    // grants ApplyCoinGainedMultiplier(Overflow * 20, CoinMult1, CoinMult2) capped at MaxHellCoins.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DiscardCardsFromHand"), Entry);
        UEdGraphPin* InIdxArr = Entry->CreateUserDefinedPin(TEXT("DiscardIndices"), IntArrT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Coins"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_NewCards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_NewSealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_NewRemain"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Overflow"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_I"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_J"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Valid"), BoolT, TEXT("true"));

        UK2Node_FunctionResult* Res = AddResult(G, 6200, 320);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 5980, 400), Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Coins"), 5980, 480), Res->CreateUserDefinedPin(TEXT("CoinsAwarded"), IntT, EGPD_Input));

        // 1. Must be BattlePhase == 3
        UEdGraphPin* IsPh3 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 160, 120), nullptr, 320, 120, TEXT("3"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 480, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh3, BrPh->GetConditionPin());
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);

        // 2. Fetch hand & compute Overflow = Cards.Num() - PlayerHandLimit
        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 700, 0);
        UK2Node_VariableSet* CC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 940, 0);
        UK2Node_VariableSet* CS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 1140, 0);
        UK2Node_VariableSet* CR = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 1340, 0);
        UEdGraphPin* HandLen = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 1360, 140), 1520, 140);
        UEdGraphPin* OvVal = MathBin(G, TEXT("Subtract_IntInt"), HandLen, GetVarPin(G, TEXT("PlayerHandLimit"), 1520, 220), 1680, 160);
        UK2Node_VariableSet* SetOv = SetLocVal(G, TEXT("L_Overflow"), OvVal, 1620, 0);
        UEdGraphPin* DiscLen = ArrLen(G, InIdxArr, 1680, 260);
        UEdGraphPin* OvOk = MathBin(G, TEXT("BooleanAND"),
            MathBin(G, TEXT("Greater_IntInt"), GetLocPin(G, TEXT("L_Overflow"), 1840, 120), nullptr, 1980, 120, TEXT("0")),
            MathBin(G, TEXT("EqualEqual_IntInt"), DiscLen, GetLocPin(G, TEXT("L_Overflow"), 1840, 200), 1980, 200),
            2140, 160);
        UK2Node_IfThenElse* BrOv = DGRBP::AddBranch(G, 1940, 0);
        DGRBP::Exec(BrPh, GetH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetH, CC); DGRBP::Exec(CC, CS); DGRBP::Exec(CS, CR); DGRBP::Exec(CR, SetOv); DGRBP::Exec(SetOv, BrOv);
        DGRBP::Connect(OvOk, BrOv->GetConditionPin());
        DGRBP::Exec(BrOv, Res, UEdGraphSchema_K2::PN_Else);

        // 3. Validate all indices are in [0..HandLen-1] and strictly unique
        UK2Node_VariableSet* InitV = SetLocVal(G, TEXT("L_Valid"), nullptr, 2200, 0, TEXT("true"));
        UK2Node_VariableSet* InitI = SetLocVal(G, TEXT("L_I"), nullptr, 2380, 0, TEXT("0"));
        DGRBP::Exec(BrOv, InitV, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(InitV, InitI);

        UEdGraphPin* CondI = MathBin(G, TEXT("BooleanAND"),
            GetLocPin(G, TEXT("L_Valid"), 2460, 120),
            MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_I"), 2460, 180), DiscLen, 2600, 180),
            2760, 150);
        UK2Node_IfThenElse* BrValOuter = DGRBP::AddBranch(G, 2640, 0);
        DGRBP::Exec(InitI, BrValOuter);
        DGRBP::Connect(CondI, BrValOuter->GetConditionPin());

        UEdGraphPin* IdxValI = ArrGet(G, InIdxArr, GetLocPin(G, TEXT("L_I"), 2760, 260), 2920, 260);
        UEdGraphPin* InBounds = MathBin(G, TEXT("BooleanAND"),
            MathBin(G, TEXT("GreaterEqual_IntInt"), IdxValI, nullptr, 3080, 240, TEXT("0")),
            MathBin(G, TEXT("Less_IntInt"), IdxValI, HandLen, 3080, 300),
            3240, 270);
        UK2Node_IfThenElse* BrBnd = DGRBP::AddBranch(G, 2920, -120);
        DGRBP::Exec(BrValOuter, BrBnd, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InBounds, BrBnd->GetConditionPin());

        UK2Node_VariableSet* BadBnd = SetLocVal(G, TEXT("L_Valid"), nullptr, 3180, -260, TEXT("false"));
        DGRBP::Exec(BrBnd, BadBnd, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* InitJ = SetLocVal(G, TEXT("L_J"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_I"), 3080, -20), nullptr, 3220, -20, TEXT("1")), 3220, -120);
        DGRBP::Exec(BrBnd, InitJ, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* CondJ = MathBin(G, TEXT("BooleanAND"),
            GetLocPin(G, TEXT("L_Valid"), 3360, -20),
            MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_J"), 3360, 40), DiscLen, 3500, 40),
            3660, 10);
        UK2Node_IfThenElse* BrValInner = DGRBP::AddBranch(G, 3480, -120);
        DGRBP::Exec(InitJ, BrValInner);
        DGRBP::Connect(CondJ, BrValInner->GetConditionPin());

        UEdGraphPin* IdxValJ = ArrGet(G, InIdxArr, GetLocPin(G, TEXT("L_J"), 3580, 120), 3740, 120);
        UK2Node_IfThenElse* BrDup = DGRBP::AddBranch(G, 3760, -160);
        DGRBP::Exec(BrValInner, BrDup, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(MathBin(G, TEXT("EqualEqual_IntInt"), IdxValI, IdxValJ, 3860, 120), BrDup->GetConditionPin());

        UK2Node_VariableSet* BadDup = SetLocVal(G, TEXT("L_Valid"), nullptr, 4020, -280, TEXT("false"));
        UK2Node_VariableSet* IncJ = SetLocVal(G, TEXT("L_J"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_J"), 3960, -20), nullptr, 4100, -20, TEXT("1")), 4060, -120);
        DGRBP::Exec(BrDup, BadDup, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrDup, IncJ, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncJ, BrValInner);

        UK2Node_VariableSet* IncI = SetLocVal(G, TEXT("L_I"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_I"), 3740, -340), nullptr, 3880, -340, TEXT("1")), 4340, -220);
        DGRBP::Exec(BadBnd, IncI);
        DGRBP::Exec(BadDup, IncI);
        DGRBP::Exec(BrValInner, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncI, BrValOuter);

        // 4. Reject if invalid; else rebuild hand keeping indices NOT in DiscardIndices
        UK2Node_IfThenElse* BrAllValid = DGRBP::AddBranch(G, 2940, 120);
        DGRBP::Exec(BrValOuter, BrAllValid, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Valid"), 2820, 220), BrAllValid->GetConditionPin());
        DGRBP::Exec(BrAllValid, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* ResetI2 = SetLocVal(G, TEXT("L_I"), nullptr, 3220, 120, TEXT("0"));
        DGRBP::Exec(BrAllValid, ResetI2, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrBuild = DGRBP::AddBranch(G, 3480, 120);
        DGRBP::Exec(ResetI2, BrBuild);
        DGRBP::Connect(MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_I"), 3320, 240), HandLen, 3460, 240), BrBuild->GetConditionPin());

        UK2Node_CallArrayFunction* ContainsI = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 3660, 280);
        DGRBP::Connect(InIdxArr, ContainsI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_I"), 3500, 320), ContainsI->FindPin(TEXT("ItemToFind")));
        UK2Node_IfThenElse* BrDrop = DGRBP::AddBranch(G, 3780, 120);
        DGRBP::Exec(BrBuild, BrDrop, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ContainsI->GetReturnValuePin(), BrDrop->GetConditionPin());

        UEdGraphPin* KeepC = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 3960, 220), GetLocPin(G, TEXT("L_I"), 3960, 280), 4100, 240);
        UEdGraphPin* KeepS = ArrGet(G, GetLocPin(G, TEXT("L_Sealed"), 3960, 320), GetLocPin(G, TEXT("L_I"), 3960, 380), 4100, 340);
        UEdGraphPin* KeepR = ArrGet(G, GetLocPin(G, TEXT("L_Remain"), 3960, 420), GetLocPin(G, TEXT("L_I"), 3960, 480), 4100, 440);
        UK2Node_CallArrayFunction* AddNC = ArrAdd(G, GetLocPin(G, TEXT("L_NewCards"), 4220, 20), KeepC, 4260, 120);
        UK2Node_CallArrayFunction* AddNS = ArrAdd(G, GetLocPin(G, TEXT("L_NewSealed"), 4440, 20), KeepS, 4480, 120);
        UK2Node_CallArrayFunction* AddNR = ArrAdd(G, GetLocPin(G, TEXT("L_NewRemain"), 4660, 20), KeepR, 4700, 120);
        DGRBP::Exec(BrDrop, AddNC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(AddNC, AddNS); DGRBP::Exec(AddNS, AddNR);

        UK2Node_VariableSet* IncI2 = SetLocVal(G, TEXT("L_I"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_I"), 4840, 220), nullptr, 4980, 220, TEXT("1")), 4940, 120);
        DGRBP::Exec(AddNR, IncI2);
        DGRBP::Exec(BrDrop, IncI2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(IncI2, BrBuild);

        // 5. Commit trimmed hand + award ApplyCoinGainedMultiplier(Overflow * 20, CoinMult1, CoinMult2) capped at MaxHellCoins
        UK2Node_CallFunction* PushH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 3800, 560);
        DGRBP::Connect(GetLocPin(G, TEXT("L_NewCards"), 3580, 660), PushH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_NewSealed"), 3580, 720), PushH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_NewRemain"), 3580, 780), PushH->FindPin(TEXT("Remain")));

        UK2Node_CallFunction* CallCM = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 4060, 560);
        UK2Node_CallFunction* CallCfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 4320, 560);
        UEdGraphPin* BaseCoins = MathBin(G, TEXT("Multiply_IntInt"), GetLocPin(G, TEXT("L_Overflow"), 4320, 700), nullptr, 4460, 700, TEXT("20"));
        UK2Node_CallFunction* CallApplyM = DGRBP::AddCall(G, MathClass, TEXT("ApplyCoinGainedMultiplier"), 4580, 560);
        DGRBP::Connect(BaseCoins, CallApplyM->FindPin(TEXT("BaseCoins")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallApplyM->FindPin(TEXT("Mult1")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCoinMultSoul"), 4460, 780), CallApplyM->FindPin(TEXT("Mult2")));
        UK2Node_VariableSet* SetLC = SetLocVal(G, TEXT("L_Coins"), CallApplyM->GetReturnValuePin(), 4840, 560);

        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 5040, 560);
        UEdGraphPin* SumC = MathBin(G, TEXT("Add_IntInt"), GetC->FindPin(TEXT("Coins")), GetLocPin(G, TEXT("L_Coins"), 5180, 700), 5320, 680);
        UK2Node_CallFunction* ClC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 5460, 680);
        DGRBP::Connect(SumC, ClC->FindPin(TEXT("Value")));
        ClC->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(CallCfg->FindPin(TEXT("MaxHellCoins")), ClC->FindPin(TEXT("Max")));
        UK2Node_CallFunction* SetPC = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 5300, 560);
        DGRBP::Connect(ClC->GetReturnValuePin(), SetPC->FindPin(TEXT("NewCoins")));
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 5540, 560, TEXT("true"));
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 5760, 560);

        DGRBP::Exec(BrBuild, PushH, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PushH, CallCM); DGRBP::Exec(CallCM, CallCfg); DGRBP::Exec(CallCfg, CallApplyM);
        DGRBP::Exec(CallApplyM, SetLC); DGRBP::Exec(SetLC, GetC); DGRBP::Exec(GetC, SetPC);
        DGRBP::Exec(SetPC, SetOkT); DGRBP::Exec(SetOkT, Bump);
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, Bump, TEXT("DiscardCards"),
                                           GetLocPin(G, TEXT("L_Overflow"), 5800, 700),
                                           GetLocPin(G, TEXT("L_Coins"), 5800, 760), 5920, 560);
        DGRBP::Exec(AftAV, Res, TEXT("then_0"));
    }

    {
        // ReplaceActiveCardsInHand(): replaces ONLY active cards (1..10), leaves passives (101..204) untouched!
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ReplaceActiveCardsInHand"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Roll"), FloatT, TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));

        UEdGraphPin* DeckPin = GetVarPin(G, TEXT("DeckAndRules"), 180, 120);
        UK2Node_CallFunction* ValD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 120);
        DGRBP::Connect(DeckPin, ValD->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrD);
        DGRBP::Connect(ValD->GetReturnValuePin(), BrD->GetConditionPin());

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 760, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 1020, 0);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 1240, 0);
        UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 1460, 0);
        DGRBP::Exec(BrD, GetH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS); DGRBP::Exec(CacheS, CacheR);

        UEdGraphPin* Len = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 1500, 140), 1680, 140);
        UEdGraphPin* Cond = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Idx"), 1500, 220), Len, 1860, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2040, 0);
        DGRBP::Exec(CacheR, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UEdGraphPin* CurID = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 2240, 140), GetLocPin(G, TEXT("L_Idx"), 2240, 220), 2420, 160);
        UEdGraphPin* Ge1 = MathBin(G, TEXT("GreaterEqual_IntInt"), CurID, nullptr, 2600, 120, TEXT("1"));
        UEdGraphPin* Le10 = MathBin(G, TEXT("LessEqual_IntInt"), CurID, nullptr, 2600, 200, TEXT("10"));
        UEdGraphPin* IsAct = MathBin(G, TEXT("BooleanAND"), Ge1, Le10, 2780, 160);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(G, 2940, -40);
        DGRBP::Exec(BrLoop, BrAct, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsAct, BrAct->GetConditionPin());

        UK2Node_CallFunction* C1n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), 3120, -80);
        C1n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* C2n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), 3340, -80);
        C2n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("2");
        UK2Node_CallFunction* C3n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), 3560, -80);
        C3n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* RndF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 3620, 120);
        UK2Node_VariableSet* CacheRf = SetLocVal(G, TEXT("L_Roll"), RndF->GetReturnValuePin(), 3780, -80);
        DGRBP::Exec(BrAct, C1n, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(C1n, C2n); DGRBP::Exec(C2n, C3n); DGRBP::Exec(C3n, CacheRf);

        UK2Node_CallFunction* DrawB = DGRBP::AddCall(G, DeckClass, TEXT("DrawRandomAvailableActiveCard"), 4020, -80);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 3840, 100), DrawB->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(C1n->FindPin(TEXT("Copies")), DrawB->FindPin(TEXT("Copies1")));
        DGRBP::Connect(C2n->FindPin(TEXT("Copies")), DrawB->FindPin(TEXT("Copies2")));
        DGRBP::Connect(C3n->FindPin(TEXT("Copies")), DrawB->FindPin(TEXT("Copies3")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Roll"), 3840, 180), DrawB->FindPin(TEXT("Roll01")));
        DGRBP::Exec(CacheRf, DrawB);

        UK2Node_CallArrayFunction* SetElem = ArrSet(G, GetLocPin(G, TEXT("L_Cards"), 4300, 100),
                                                    GetLocPin(G, TEXT("L_Idx"), 4300, 180),
                                                    DrawB->FindPin(TEXT("SkillID")), 4500, -80);
        UK2Node_CallFunction* SetH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 4760, -80);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 4580, -200), SetH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 4580, -160), SetH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 4580, -120), SetH->FindPin(TEXT("Remain")));
        DGRBP::Exec(DrawB, SetElem);
        DGRBP::Exec(SetElem, SetH);

        UEdGraphPin* IncI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Idx"), 5000, 140), nullptr, 5160, 140, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_Idx"), IncI, 5320, -40);
        DGRBP::Exec(SetH, SetI);
        DGRBP::Exec(BrAct, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);
    }

    // -------------------------------------------------------------------------
    // 7. CanUseTrick(HandIndex) -> (bCanUse, FailReason) — ALL 8 checks in strict order
    //    0=OK, 1=InvalidItem, 2=NotSelectable, 3=Sealed, 4=NoTargetGlass,
    //    5=RequiredAlcohol, 6=FamRestriction, 7=TrickTypeLocked, 8=CoinShortage
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CanUseTrick"), Entry);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(TEXT("HandIndex"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SkillID"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rank"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BaseReq"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_IsOff"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EffMax"), IntT, TEXT("15"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BrainFog"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CostMult"), FloatT, TEXT("1.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Reason"), IntT, TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));

        UK2Node_FunctionResult* Res = AddResult(G, 6400, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bCanUse"), BoolT, EGPD_Input);
        UEdGraphPin* OutReas = Res->CreateUserDefinedPin(TEXT("FailReason"), IntT, EGPD_Input);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 6200, 140), OutOk);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Reason"), 6200, 220), OutReas);

        auto FailReturn = [&](UEdGraphNode* From, FName PinName, int32 Code, int32 X, int32 Y) {
            UK2Node_VariableSet* SetR = SetLocVal(G, TEXT("L_Reason"), nullptr, X, Y, *FString::FromInt(Code));
            DGRBP::Exec(From, SetR, PinName);
            DGRBP::Exec(SetR, Res);
        };

        // Fetch hand from GM SSOT
        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 120, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 360, 0);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 580, 0);
        DGRBP::Exec(Entry, GetH);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS);

        // Check 1: Valid HandIndex & SkillID >= 1
        UEdGraphPin* Len = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 160, 140), 340, 140);
        UEdGraphPin* Ge0 = MathBin(G, TEXT("GreaterEqual_IntInt"), InIdx, nullptr, 340, 220, TEXT("0"));
        UEdGraphPin* LtL = MathBin(G, TEXT("Less_IntInt"), InIdx, Len, 520, 180);
        UEdGraphPin* IdxOk = MathBin(G, TEXT("BooleanAND"), Ge0, LtL, 700, 200);
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 880, 0);
        DGRBP::Exec(CacheS, Br1);
        DGRBP::Connect(IdxOk, Br1->GetConditionPin());
        FailReturn(Br1, UEdGraphSchema_K2::PN_Else, 1, 1080, 320);

        UEdGraphPin* GotID = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 1080, 140), InIdx, 1260, 140);
        UK2Node_VariableSet* SetID = SetLocVal(G, TEXT("L_SkillID"), GotID, 1440, 0);
        DGRBP::Exec(Br1, SetID, UEdGraphSchema_K2::PN_Then);

        // Invalid if SkillID < 1 or (SkillID > 10 && SkillID < 101)
        UEdGraphPin* Ge1 = MathBin(G, TEXT("GreaterEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 1640, 140), nullptr, 1820, 140, TEXT("1"));
        UEdGraphPin* Le10 = MathBin(G, TEXT("LessEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 1640, 220), nullptr, 1820, 220, TEXT("10"));
        UEdGraphPin* Ge101 = MathBin(G, TEXT("GreaterEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 1640, 300), nullptr, 1820, 300, TEXT("101"));
        UEdGraphPin* ValidRng = MathBin(G, TEXT("BooleanAND"), Ge1, MathBin(G, TEXT("BooleanOR"), Le10, Ge101, 2000, 260), 2180, 200);
        UK2Node_IfThenElse* Br1b = DGRBP::AddBranch(G, 2340, 0);
        DGRBP::Exec(SetID, Br1b);
        DGRBP::Connect(ValidRng, Br1b->GetConditionPin());
        FailReturn(Br1b, UEdGraphSchema_K2::PN_Else, 1, 2540, 320);

        // Check 2: bCanSelect (SkillID <= 10; passives 101..204 fail with reason 2)
        UEdGraphPin* IsSel = MathBin(G, TEXT("LessEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 2540, 140), nullptr, 2720, 140, TEXT("10"));
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 2900, 0);
        DGRBP::Exec(Br1b, Br2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsSel, Br2->GetConditionPin());
        FailReturn(Br2, UEdGraphSchema_K2::PN_Else, 2, 3100, 320);

        // Check 3: !bIsSealed (L_Sealed[HandIndex])
        UEdGraphPin* SealLen = ArrLen(G, GetLocPin(G, TEXT("L_Sealed"), 3100, 140), 3280, 140);
        UEdGraphPin* HasSealArr = MathBin(G, TEXT("Less_IntInt"), InIdx, SealLen, 3440, 140);
        UEdGraphPin* SealVal = ArrGet(G, GetLocPin(G, TEXT("L_Sealed"), 3100, 220), InIdx, 3280, 220);
        UEdGraphPin* IsSealed = MathBin(G, TEXT("BooleanAND"), HasSealArr, SealVal, 3600, 180);
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 3760, 0);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsSealed, Br3->GetConditionPin());
        FailReturn(Br3, UEdGraphSchema_K2::PN_Then, 3, 3960, 320);

        // Check 4: read bRequiresUnopenedGlass live from DT_DGR_SkillCards
        UEdGraphPin* SkRNm = DGRDeckRules::MakeFourDigitRowName(G, TEXT("DA_SkillItemV2_"), GetLocPin(G, TEXT("L_SkillID"), 3900, 160), 3960, 220);
        UK2Node_GetDataTableRow* GetSkR = DGRBP::AddGetDataTableRow(G, SkillCardsDT, 4120, 0);
        DGRBP::Connect(SkRNm, GetSkR->GetRowNamePin());
        DGRBP::Exec(Br3, GetSkR, UEdGraphSchema_K2::PN_Else);

        UK2Node_BreakStruct* BrkSk = DGRBP::AddBreakStruct(G, SkillCardsDT->RowStruct, 4360, 200);
        DGRBP::Connect(GetSkR->GetResultPin(), BrkSk->FindPin(SkillCardsDT->RowStruct->GetFName()));
        UEdGraphPin* PReqUnop = DGRBP::FindStructPin(BrkSk, TEXT("bRequiresUnopenedGlass"));
        if (!PReqUnop) { OutErr = TEXT("Missing bRequiresUnopenedGlass on ST_DGR_SkillCards"); return nullptr; }

        UEdGraphPin* O0 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 4360, 320), nullptr, 4520, 320, TEXT("0"));
        UEdGraphPin* O1 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 4360, 380), nullptr, 4520, 380, TEXT("1"));
        UEdGraphPin* O2 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 4360, 440), nullptr, 4520, 440, TEXT("2"));
        UEdGraphPin* AllOpen = MathBin(G, TEXT("BooleanAND"), MathBin(G, TEXT("BooleanAND"), O0, O1, 4680, 340), O2, 4820, 380);
        UEdGraphPin* Fail4 = MathBin(G, TEXT("BooleanAND"), PReqUnop, AllOpen, 4960, 240);
        UK2Node_IfThenElse* Br4 = DGRBP::AddBranch(G, 4800, 0);
        DGRBP::Exec(GetSkR, Br4, GetSkR->GetThenPin()->PinName);
        DGRBP::Connect(Fail4, Br4->GetConditionPin());
        FailReturn(Br4, UEdGraphSchema_K2::PN_Then, 4, 5000, 320);

        // Check 5: PlayerCurrentAlcohol >= CalcEffectiveRequiredAlcohol(...)
        UK2Node_CallFunction* CallRank = DGRBP::AddSelfCall(G, TEXT("GetSkillRank"), 5000, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_SkillID"), 4840, 100), CallRank->FindPin(TEXT("SkillID")));
        DGRBP::Exec(Br4, CallRank, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetSkR, CallRank, 4400, 360);

        UK2Node_CallFunction* CallBase = DGRBP::AddSelfCall(G, TEXT("GetSkillBaseReqAlcohol"), 5260, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_SkillID"), 5100, 100), CallBase->FindPin(TEXT("SkillID")));
        DGRBP::Connect(CallRank->FindPin(TEXT("Rank")), CallBase->FindPin(TEXT("Rank")));
        DGRBP::Exec(CallRank, CallBase);

        UK2Node_CallFunction* CallEffM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 5520, 0);
        DGRBP::Exec(CallBase, CallEffM);

        UK2Node_CallFunction* CallFog = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 5780, 0);
        CallFog->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("9");
        DGRBP::Exec(CallEffM, CallFog);

        UK2Node_CallFunction* CallEffReq = DGRBP::AddCall(G, MathClass, TEXT("CalcEffectiveRequiredAlcohol"), 5000, -340);
        DGRBP::Connect(CallBase->FindPin(TEXT("BaseReq")), CallEffReq->FindPin(TEXT("BaseReq")));
        CallEffReq->FindPin(TEXT("Mult"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(CallBase->FindPin(TEXT("bOffsetFromMax")), CallEffReq->FindPin(TEXT("bOffsetFromAlcoholMax")));
        DGRBP::Connect(CallEffM->FindPin(TEXT("MaxAlc")), CallEffReq->FindPin(TEXT("PlayerAlcoholMax")));
        DGRBP::Connect(CallFog->FindPin(TEXT("bActive")), CallEffReq->FindPin(TEXT("bBrainFogActive")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerSoulAlcoholOffset"), 4800, -240), CallEffReq->FindPin(TEXT("SoulOffset")));
        DGRBP::Exec(CallFog, CallEffReq);

        UEdGraphPin* AlcOk = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 5260, -220),
                                     CallEffReq->GetReturnValuePin(), 5440, -220);
        UK2Node_IfThenElse* Br5 = DGRBP::AddBranch(G, 5600, -340);
        DGRBP::Exec(CallEffReq, Br5);
        DGRBP::Connect(AlcOk, Br5->GetConditionPin());
        FailReturn(Br5, UEdGraphSchema_K2::PN_Else, 5, 5800, -180);

        // Check 6: FamRestriction (bFamRestrictionActive && PlayerCurrentAlcohol < FamCurrentAlcohol)
        UEdGraphPin* PBelowF = MathBin(G, TEXT("Less_IntInt"), GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 5000, -680),
                                       GetVarPin(G, TEXT("FamCurrentAlcohol"), 5000, -600), 5200, -640);
        UEdGraphPin* Fail6 = MathBin(G, TEXT("BooleanAND"), GetVarPin(G, TEXT("bFamRestrictionActive"), 5200, -720), PBelowF, 5380, -660);
        UK2Node_IfThenElse* Br6 = DGRBP::AddBranch(G, 5540, -680);
        DGRBP::Exec(Br5, Br6, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Fail6, Br6->GetConditionPin());
        FailReturn(Br6, UEdGraphSchema_K2::PN_Then, 6, 5740, -520);

        // Check 7: 0012 Limit (HasActiveFamTrick(12) && AllowedTrickID > 0 && SkillID != AllowedTrickID)
        UK2Node_CallFunction* CallLim = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 5000, -1000);
        CallLim->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("12");
        DGRBP::Exec(Br6, CallLim, UEdGraphSchema_K2::PN_Else);
        UEdGraphPin* AllGt0 = MathBin(G, TEXT("Greater_IntInt"), GetVarPin(G, TEXT("AllowedTrickID"), 5200, -880), nullptr, 5380, -880, TEXT("0"));
        UEdGraphPin* NeqAll = MathBin(G, TEXT("NotEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 5200, -800),
                                      GetVarPin(G, TEXT("AllowedTrickID"), 5200, -760), 5380, -800);
        UEdGraphPin* Fail7 = MathBin(G, TEXT("BooleanAND"), CallLim->FindPin(TEXT("bActive")),
                                     MathBin(G, TEXT("BooleanAND"), AllGt0, NeqAll, 5560, -840), 5720, -900);
        UK2Node_IfThenElse* Br7 = DGRBP::AddBranch(G, 5880, -1000);
        DGRBP::Exec(CallLim, Br7);
        DGRBP::Connect(Fail7, Br7->GetConditionPin());
        FailReturn(Br7, UEdGraphSchema_K2::PN_Then, 7, 6080, -840);

        // Check 8: 0019 Trick Tax (HasActiveFamTrick(19) && SSOT_GetCoins() < GetTrickUseCoinCost(true, ActiveCostMult))
        UK2Node_CallFunction* CallTax = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 5000, -1320);
        CallTax->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("19");
        DGRBP::Exec(Br7, CallTax, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* CallCM = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 5260, -1320);
        DGRBP::Exec(CallTax, CallCM);

        UK2Node_CallFunction* CallTaxCost = DGRBP::AddCall(G, MathClass, TEXT("GetTrickUseCoinCost"), 5520, -1320);
        DGRBP::Connect(CallTax->FindPin(TEXT("bActive")), CallTaxCost->FindPin(TEXT("bTaxActive")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallTaxCost->FindPin(TEXT("CostCoinMultiplier")));
        DGRBP::Exec(CallCM, CallTaxCost);

        UK2Node_CallFunction* GetC8 = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 5760, -1320);
        DGRBP::Exec(CallTaxCost, GetC8);

        UEdGraphPin* ShortCoins = MathBin(G, TEXT("Less_IntInt"), GetC8->FindPin(TEXT("Coins")),
                                          CallTaxCost->GetReturnValuePin(), 5980, -1180);
        UK2Node_IfThenElse* Br8 = DGRBP::AddBranch(G, 6160, -1320);
        DGRBP::Exec(GetC8, Br8);
        DGRBP::Connect(ShortCoins, Br8->GetConditionPin());
        FailReturn(Br8, UEdGraphSchema_K2::PN_Then, 8, 6360, -1160);

        // All 8 checks passed -> L_Ok = true, L_Reason = 0
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 6300, -1360, TEXT("true"));
        UK2Node_VariableSet* SetR0 = SetLocVal(G, TEXT("L_Reason"), nullptr, 6500, -1360, TEXT("0"));
        DGRBP::Exec(Br8, SetOkT, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetOkT, SetR0);
        DGRBP::Exec(SetR0, Res);
    }

    // -------------------------------------------------------------------------
    // 8. EnterPlayDrinkToBoard()
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("EnterPlayDrinkToBoard"), Entry);

        UK2Node_VariableSet* S1 = SetVarVal(G, TEXT("CurrentTurnRerolls"), nullptr, 200, 0, TEXT("0"));
        UK2Node_VariableSet* S2 = SetVarVal(G, TEXT("AllowedTrickID"), nullptr, 400, 0, TEXT("0"));
        UK2Node_VariableSet* S3 = SetVarVal(G, TEXT("bTwoHandsActive"), nullptr, 600, 0, TEXT("false"));
        UK2Node_VariableSet* S4 = SetVarVal(G, TEXT("bTwoHandsHalfProc"), nullptr, 800, 0, TEXT("false"));
        UK2Node_VariableSet* S5 = SetVarVal(G, TEXT("bMadnessBellProc"), nullptr, 1000, 0, TEXT("false"));
        UK2Node_VariableSet* S6 = SetVarVal(G, TEXT("bBreakthroughActive"), nullptr, 1200, 0, TEXT("false"));
        UK2Node_VariableSet* S7 = SetVarVal(G, TEXT("bPukeyKissActive"), nullptr, 1400, 0, TEXT("false"));
        UK2Node_VariableSet* S8 = SetVarVal(G, TEXT("PendingPukeyKissReplaceChecks"), nullptr, 1600, 0, TEXT("-1"));
        UK2Node_VariableSet* S9 = SetVarVal(G, TEXT("PendingBreakthroughChecks"), nullptr, 1800, 0, TEXT("0"));
        UK2Node_CallArrayFunction* S10 = ArrClear(G, GetVarPin(G, TEXT("PendingDopingCardIDs"), 1940, 120), 2000, 0);
        UK2Node_VariableSet* S11 = SetVarVal(G, TEXT("PendingCoinFlipGlassIdx"), nullptr, 2200, 0, TEXT("-1"));
        UK2Node_VariableSet* S12 = SetVarVal(G, TEXT("PlayerPickedGlass0"), nullptr, 2400, 0, TEXT("-1"));
        UK2Node_VariableSet* S13 = SetVarVal(G, TEXT("PlayerPickedGlass1"), nullptr, 2600, 0, TEXT("-1"));
        UK2Node_VariableSet* S14 = SetVarVal(G, TEXT("FamPickedGlass0"), nullptr, 2800, 0, TEXT("-1"));
        UK2Node_VariableSet* S15 = SetVarVal(G, TEXT("FamPickedGlass1"), nullptr, 3000, 0, TEXT("-1"));
        // Randomly pick which of the 3 dealt glasses (0..2) is placed by bartender (Femme) before shuffle
        UK2Node_CallFunction* RndBP0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 3060, 160);
        RndBP0->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        RndBP0->FindPin(TEXT("Max"))->DefaultValue = TEXT("2");
        UK2Node_VariableSet* S16 = SetVarVal(G, TEXT("BartenderPlacedIdx"), RndBP0->GetReturnValuePin(), 3220, 0);

        DGRBP::Exec(Entry, S1);
        DGRBP::Exec(S1, S2); DGRBP::Exec(S2, S3); DGRBP::Exec(S3, S4); DGRBP::Exec(S4, S5);
        DGRBP::Exec(S5, S6); DGRBP::Exec(S6, S7); DGRBP::Exec(S7, S8); DGRBP::Exec(S8, S9);
        DGRBP::Exec(S9, S10); DGRBP::Exec(S10, S11); DGRBP::Exec(S11, S12); DGRBP::Exec(S12, S13);
        DGRBP::Exec(S13, S14); DGRBP::Exec(S14, S15); DGRBP::Exec(S15, S16);

        // Generate 3 glasses via DeckAndRules
        UK2Node_CallFunction* CallMult = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 3460, 0);
        DGRBP::Exec(S16, CallMult);

        UK2Node_CallFunction* ValD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3680, 140);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 3500, 140), ValD->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 3860, 0);
        DGRBP::Exec(CallMult, BrD);
        DGRBP::Connect(ValD->GetReturnValuePin(), BrD->GetConditionPin());

        UK2Node_CallFunction* Gen = DGRBP::AddCall(G, DeckClass, TEXT("GenerateBoard3Glasses"), 4100, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 3900, 160), Gen->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 3900, 220), Gen->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickA"), 3900, 280), Gen->FindPin(TEXT("ActiveTrickA")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickB"), 3900, 340), Gen->FindPin(TEXT("ActiveTrickB")));
        DGRBP::Connect(CallMult->FindPin(TEXT("Mult")), Gen->FindPin(TEXT("CoinMult1")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCoinMultSoul"), 3900, 400), Gen->FindPin(TEXT("CoinMult2")));
        DGRBP::Exec(BrD, Gen, UEdGraphSchema_K2::PN_Then);

        // Populate board arrays (3 elements)
        UK2Node_CallArrayFunction* CIds = ArrClear(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 4400, 120), 4420, -40);
        UK2Node_CallArrayFunction* AId0 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 4600, 120), Gen->FindPin(TEXT("ID0")), 4640, -40);
        UK2Node_CallArrayFunction* AId1 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 4800, 120), Gen->FindPin(TEXT("ID1")), 4840, -40);
        UK2Node_CallArrayFunction* AId2 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 5000, 120), Gen->FindPin(TEXT("ID2")), 5040, -40);

        UK2Node_CallArrayFunction* CAlc = ArrClear(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 5200, 120), 5240, -40);
        UK2Node_CallArrayFunction* AA0 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 5400, 120), Gen->FindPin(TEXT("Alc0")), 5440, -40);
        UK2Node_CallArrayFunction* AA1 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 5600, 120), Gen->FindPin(TEXT("Alc1")), 5640, -40);
        UK2Node_CallArrayFunction* AA2 = ArrAdd(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 5800, 120), Gen->FindPin(TEXT("Alc2")), 5840, -40);

        UK2Node_CallArrayFunction* COp = ArrClear(G, GetVarPin(G, TEXT("BoardGlassOpened"), 6000, 120), 6040, -40);
        UK2Node_CallArrayFunction* AO0 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassOpened"), 6200, 120), nullptr, 6240, -40, TEXT("false"));
        UK2Node_CallArrayFunction* AO1 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassOpened"), 6400, 120), nullptr, 6440, -40, TEXT("false"));
        UK2Node_CallArrayFunction* AO2 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassOpened"), 6600, 120), nullptr, 6640, -40, TEXT("false"));

        UK2Node_CallArrayFunction* CMu = ArrClear(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 6800, 120), 6840, -40);
        UK2Node_CallArrayFunction* AM0 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 7000, 120), nullptr, 7040, -40, TEXT("1.0"));
        UK2Node_CallArrayFunction* AM1 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 7200, 120), nullptr, 7240, -40, TEXT("1.0"));
        UK2Node_CallArrayFunction* AM2 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 7400, 120), nullptr, 7440, -40, TEXT("1.0"));

        UK2Node_CallArrayFunction* CBr = ArrClear(G, GetVarPin(G, TEXT("BoardGlassBroken"), 7600, 120), 7640, -40);
        UK2Node_CallArrayFunction* AB0 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassBroken"), 7800, 120), nullptr, 7840, -40, TEXT("false"));
        UK2Node_CallArrayFunction* AB1 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassBroken"), 8000, 120), nullptr, 8040, -40, TEXT("false"));
        UK2Node_CallArrayFunction* AB2 = ArrAdd(G, GetVarPin(G, TEXT("BoardGlassBroken"), 8200, 120), nullptr, 8240, -40, TEXT("false"));

        UK2Node_VariableSet* SetBon = SetVarVal(G, TEXT("LastDeckBonus"), Gen->FindPin(TEXT("DeckBonus")), 8440, -40);
        UK2Node_VariableSet* SetPh = SetVarVal(G, TEXT("BattlePhase"), nullptr, 8680, 0, TEXT("1"));
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 8920, 0);

        DGRBP::Exec(Gen, CIds);
        DGRBP::Exec(CIds, AId0); DGRBP::Exec(AId0, AId1); DGRBP::Exec(AId1, AId2);
        DGRBP::Exec(AId2, CAlc); DGRBP::Exec(CAlc, AA0); DGRBP::Exec(AA0, AA1); DGRBP::Exec(AA1, AA2);
        DGRBP::Exec(AA2, COp); DGRBP::Exec(COp, AO0); DGRBP::Exec(AO0, AO1); DGRBP::Exec(AO1, AO2);
        DGRBP::Exec(AO2, CMu); DGRBP::Exec(CMu, AM0); DGRBP::Exec(AM0, AM1); DGRBP::Exec(AM1, AM2);
        DGRBP::Exec(AM2, CBr); DGRBP::Exec(CBr, AB0); DGRBP::Exec(AB0, AB1); DGRBP::Exec(AB1, AB2);
        DGRBP::Exec(AB2, SetBon);
        DGRBP::Exec(SetBon, SetPh);
        DGRBP::Exec(BrD, SetPh, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetPh, Bump);
        WireNotifyAV(G, GMClass, Bump, TEXT("PlayDrinkToBoard"), nullptr, nullptr, 9160, 0, UEdGraphSchema_K2::PN_Then, TEXT("0"), TEXT("0"));
    }

    // -------------------------------------------------------------------------
    // 9. StartBattleRound(...)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartBattleRound"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), IntT, EGPD_Output);
        UEdGraphPin* InRnd = Entry->CreateUserDefinedPin(TEXT("Round"), IntT, EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bInHardMode"), BoolT, EGPD_Output);
        UEdGraphPin* InPMax = Entry->CreateUserDefinedPin(TEXT("InPlayerAlcMax"), IntT, EGPD_Output);
        UEdGraphPin* InTrk = Entry->CreateUserDefinedPin(TEXT("InPlayerTrickCount"), IntT, EGPD_Output);
        UEdGraphPin* InHLim = Entry->CreateUserDefinedPin(TEXT("InPlayerHandLimit"), IntT, EGPD_Output);
        UEdGraphPin* InCoins = Entry->CreateUserDefinedPin(TEXT("InPlayerCoins"), IntT, EGPD_Output);
        UEdGraphPin* InXP = Entry->CreateUserDefinedPin(TEXT("InPlayerTotalXP"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_HIdx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_InitCards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_InitSealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_InitRemain"), IntArrT, TEXT(""));

        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, Entry, -200, -320);
        UK2Node_Self* SelfClrS = DGRBP::SpawnNode<UK2Node_Self>(G, -40, 140);
        SelfClrS->AllocateDefaultPins();
        UK2Node_CallFunction* ClrTmrS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 40, 0);
        DGRBP::Connect(SelfClrS->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmrS->FindPin(TEXT("Object")));
        ClrTmrS->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RunPostCheerPhases");
        UK2Node_CallFunction* ClrTmrS2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 120, -100);
        DGRBP::Connect(SelfClrS->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmrS2->FindPin(TEXT("Object")));
        ClrTmrS2->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("DelayedEnterPlayDrinkToBoard");
        UK2Node_CallFunction* ClrTmrS3 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 200, -100);
        DGRBP::Connect(SelfClrS->FindPin(UEdGraphSchema_K2::PN_Self), ClrTmrS3->FindPin(TEXT("Object")));
        ClrTmrS3->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("CompleteAcceptSuggestedRule");
        DGRBP::Exec(AfterNotify, ClrTmrS, TEXT("then_0"));
        DGRBP::Exec(ClrTmrS, ClrTmrS2);
        DGRBP::Exec(ClrTmrS2, ClrTmrS3);
        UK2Node_CallFunction* CallRanks = DGRBP::AddSelfCall(G, TEXT("EnsureCardRanksInit"), 260, 0);
        DGRBP::Exec(ClrTmrS3, CallRanks);

        UK2Node_VariableSet* S1 = SetVarVal(G, TEXT("CurrentLevel"), InLvl, 420, 0);
        UK2Node_VariableSet* S2 = SetVarVal(G, TEXT("CurrentRound"), InRnd, 620, 0);
        UK2Node_VariableSet* S3 = SetVarVal(G, TEXT("bHardMode"), InHard, 820, 0);

        UK2Node_CallFunction* CallFMax = DGRBP::AddCall(G, MathClass, TEXT("GetFamAlcoholMax"), 1040, 0);
        DGRBP::Connect(InLvl, CallFMax->FindPin(TEXT("Level")));
        DGRBP::Connect(InRnd, CallFMax->FindPin(TEXT("Round")));
        DGRBP::Connect(InHard, CallFMax->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* S4 = SetVarVal(G, TEXT("FamAlcoholMax"), CallFMax->GetReturnValuePin(), 1320, 0);

        UK2Node_VariableSet* S5 = SetVarVal(G, TEXT("FamCurrentAlcohol"), nullptr, 1540, 0, TEXT("0"));
        UK2Node_VariableSet* S6 = SetVarVal(G, TEXT("FamRuleGauge"), nullptr, 1740, 0, TEXT("0"));
        UK2Node_VariableSet* S7 = SetVarVal(G, TEXT("FamRuleGaugeOverflow"), nullptr, 1940, 0, TEXT("0"));
        UK2Node_VariableSet* S8 = SetVarVal(G, TEXT("ActiveFamTrickA"), nullptr, 2140, 0, TEXT("0"));
        UK2Node_VariableSet* S9 = SetVarVal(G, TEXT("ActiveFamTrickB"), nullptr, 2340, 0, TEXT("0"));
        UK2Node_VariableSet* S10 = SetVarVal(G, TEXT("SuggestedFamTrickA"), nullptr, 2540, 0, TEXT("0"));
        UK2Node_VariableSet* S11 = SetVarVal(G, TEXT("SuggestedFamTrickB"), nullptr, 2740, 0, TEXT("0"));
        // Clear ONLY round-scoped penalties (0017 Femme's Blessing, IcepickCount, bIronWillBlocked);
        // Cool Off (0003) lives in PlayerRunAlcPenaltyByKey and persists across rounds in the same run (Bug #7).
        UK2Node_CallFunction* ClrRndP = DGRBP::AddSelfCall(G, TEXT("SSOT_ClearRoundAlcPenalty"), 2820, 0);
        UK2Node_CallFunction* S12 = DGRBP::AddSelfCall(G, TEXT("SSOT_SetPenalties"), 3020, 0);
        S12->FindPin(TEXT("Penalty"))->DefaultValue = TEXT("0");
        S12->FindPin(TEXT("IcepickCount"))->DefaultValue = TEXT("0");
        S12->FindPin(TEXT("bIronWillBlocked"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S15 = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 3540, 0, TEXT("0"));
        UK2Node_VariableSet* S16 = SetVarVal(G, TEXT("bLastIsOverkill"), nullptr, 3740, 0, TEXT("false"));
        UK2Node_VariableSet* S17 = SetVarVal(G, TEXT("LastVictoryReward"), nullptr, 3940, 0, TEXT("0"));
        UK2Node_VariableSet* S17b = SetVarVal(G, TEXT("bFinalVerdictRollbackTriggered"), nullptr, 4050, 0, TEXT("false"));
        UK2Node_VariableSet* S18 = SetVarVal(G, TEXT("PlayerAlcoholMax"), MathMaxInt(G, InPMax, 1, 4040, 140), 4160, 0);
        UK2Node_VariableSet* S19 = SetVarVal(G, TEXT("PlayerTrickCount"), InTrk, 4380, 0);
        UK2Node_VariableSet* S20 = SetVarVal(G, TEXT("PlayerHandLimit"), MathMaxInt(G, InHLim, 1, 4480, 140), 4600, 0);
        UK2Node_CallFunction* CallCfgS = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 4740, 0);
        UK2Node_CallFunction* ClCoinsS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 4940, 140);
        DGRBP::Connect(InCoins, ClCoinsS->FindPin(TEXT("Value")));
        ClCoinsS->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(CallCfgS->FindPin(TEXT("MaxHellCoins")), ClCoinsS->FindPin(TEXT("Max")));
        UK2Node_CallFunction* S21 = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 5020, 0);
        DGRBP::Connect(ClCoinsS->GetReturnValuePin(), S21->FindPin(TEXT("NewCoins")));

        UK2Node_CallFunction* CallXP = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 5480, 0);
        DGRBP::Connect(MathMaxInt(G, InXP, 0, 5240, 140), CallXP->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(InHard, CallXP->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* S23 = SetVarVal(G, TEXT("PlayerLiverLevel"), CallXP->FindPin(TEXT("Level")), 5760, 0);

        DGRBP::Exec(CallRanks, S1);
        DGRBP::Exec(S1, S2); DGRBP::Exec(S2, S3); DGRBP::Exec(S3, CallFMax); DGRBP::Exec(CallFMax, S4);
        DGRBP::Exec(S4, S5); DGRBP::Exec(S5, S6); DGRBP::Exec(S6, S7); DGRBP::Exec(S7, S8);
        DGRBP::Exec(S8, S9); DGRBP::Exec(S9, S10); DGRBP::Exec(S10, S11); DGRBP::Exec(S11, ClrRndP); DGRBP::Exec(ClrRndP, S12);
        DGRBP::Exec(S12, S15); DGRBP::Exec(S15, S16);
        DGRBP::Exec(S16, S17); DGRBP::Exec(S17, S17b); DGRBP::Exec(S17b, S18); DGRBP::Exec(S18, S19); DGRBP::Exec(S19, S20);
        DGRBP::Exec(S20, CallCfgS); DGRBP::Exec(CallCfgS, S21); DGRBP::Exec(S21, CallXP); DGRBP::Exec(CallXP, S23);

        // Build initial hand into local arrays and push to GM SSOT
        UK2Node_CallFunction* ValD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6600, 140);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 6440, 140), ValD->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 6780, 0);
        DGRBP::Exec(S23, BrD);
        DGRBP::Connect(ValD->GetReturnValuePin(), BrD->GetConditionPin());

        UK2Node_CallFunction* BuildH = DGRBP::AddCall(G, DeckClass, TEXT("BuildInitialHand"), 7100, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 6920, 140), BuildH->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InTrk, BuildH->FindPin(TEXT("TrickCount")));
        BuildH->FindPin(TEXT("TrickCountBonus"))->DefaultValue = TEXT("0");
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerHandLimit"), 6920, 220), BuildH->FindPin(TEXT("HandLimit")));
        DGRBP::Exec(BrD, BuildH, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* CacheIC = SetLocVal(G, TEXT("L_InitCards"), BuildH->FindPin(TEXT("InitialCards")), 8100, -40);
        DGRBP::Exec(BuildH, CacheIC);

        // Fill parallel L_InitSealed / L_InitRemain for L_InitCards
        UEdGraphPin* ICLen = ArrLen(G, GetLocPin(G, TEXT("L_InitCards"), 7300, 140), 7480, 140);
        UEdGraphPin* Cond = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_HIdx"), 7300, 220), ICLen, 7660, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 7840, -40);
        DGRBP::Exec(CacheIC, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* AddS = ArrAdd(G, GetLocPin(G, TEXT("L_InitSealed"), 8400, 120), nullptr, 8440, -80, TEXT("false"));
        UK2Node_CallArrayFunction* AddR = ArrAdd(G, GetLocPin(G, TEXT("L_InitRemain"), 8640, 120), nullptr, 8680, -80, TEXT("0"));
        UEdGraphPin* IncI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_HIdx"), 8900, 140), nullptr, 9060, 140, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_HIdx"), IncI, 9220, -80);
        DGRBP::Exec(BrLoop, AddS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddS, AddR); DGRBP::Exec(AddR, SetI);
        DGRBP::Exec(SetI, BrLoop);

        UK2Node_CallFunction* PushH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 8100, 220);
        DGRBP::Connect(GetLocPin(G, TEXT("L_InitCards"), 7900, 320), PushH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_InitSealed"), 7900, 360), PushH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_InitRemain"), 7900, 400), PushH->FindPin(TEXT("Remain")));
        DGRBP::Exec(BrLoop, PushH, UEdGraphSchema_K2::PN_Else);
        UK2Node_CallFunction* LogNoDeck = DGRBP::AddPrint(
            G, TEXT("[DGR ERROR] StartBattleRound: DeckAndRules is invalid, skipping hand init"), 7900, 480, false);
        DGRBP::Exec(BrD, LogNoDeck, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* CallBoard = DGRBP::AddSelfCall(G, TEXT("EnterPlayDrinkToBoard"), 8400, 220);
        DGRBP::Exec(PushH, CallBoard);
        DGRBP::Exec(LogNoDeck, CallBoard);
    }

    // -------------------------------------------------------------------------
    // 10. RerollBoard() -> (bSuccess, CostPaid)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RerollBoard"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cost"), IntT, TEXT("0"));

        UEdGraphPin* IsPh1 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 140), nullptr, 360, 140, TEXT("1"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh1, BrPh->GetConditionPin());

        UK2Node_CallFunction* CallBase = DGRBP::AddCall(G, MathClass, TEXT("GetRerollCostBase"), 760, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("CurrentLevel"), 600, 140), CallBase->FindPin(TEXT("Level")));
        DGRBP::Connect(GetVarPin(G, TEXT("CurrentRound"), 600, 200), CallBase->FindPin(TEXT("Round")));
        DGRBP::Exec(BrPh, CallBase, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallCM = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 1020, -40);
        DGRBP::Exec(CallBase, CallCM);

        UEdGraphPin* NextRoll = MathBin(G, TEXT("Add_IntInt"), GetVarPin(G, TEXT("CurrentTurnRerolls"), 1200, 140), nullptr, 1360, 140, TEXT("1"));
        UK2Node_CallFunction* CallCost = DGRBP::AddCall(G, MathClass, TEXT("GetRerollCost"), 1540, -40);
        DGRBP::Connect(NextRoll, CallCost->FindPin(TEXT("TurnRerolls")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerFreeChangeCount"), 1360, 220), CallCost->FindPin(TEXT("FreeChangeCountPerTurn")));
        DGRBP::Connect(CallBase->GetReturnValuePin(), CallCost->FindPin(TEXT("RerollCostBase")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallCost->FindPin(TEXT("CostCoinMultiplier")));
        DGRBP::Exec(CallCM, CallCost);

        UK2Node_VariableSet* SetLC = SetLocVal(G, TEXT("L_Cost"), CallCost->GetReturnValuePin(), 1840, -40);
        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 2040, -40);
        DGRBP::Exec(CallCost, SetLC);
        DGRBP::Exec(SetLC, GetC);

        UEdGraphPin* CanAff = MathBin(G, TEXT("GreaterEqual_IntInt"), GetC->FindPin(TEXT("Coins")),
                                      GetLocPin(G, TEXT("L_Cost"), 2220, 220), 2360, 160);
        UK2Node_IfThenElse* BrAff = DGRBP::AddBranch(G, 2520, -40);
        DGRBP::Exec(GetC, BrAff);
        DGRBP::Connect(CanAff, BrAff->GetConditionPin());

        UEdGraphPin* RemC = MathBin(G, TEXT("Subtract_IntInt"), GetC->FindPin(TEXT("Coins")),
                                    GetLocPin(G, TEXT("L_Cost"), 2720, 220), 2860, 140);
        UK2Node_CallFunction* SetPC = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 2960, -80);
        DGRBP::Connect(RemC, SetPC->FindPin(TEXT("NewCoins")));
        UK2Node_VariableSet* SetRR = SetVarVal(G, TEXT("CurrentTurnRerolls"), NextRoll, 3180, -80);
        DGRBP::Exec(BrAff, SetPC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetPC, SetRR);

        UK2Node_CallFunction* Gen = DGRBP::AddCall(G, DeckClass, TEXT("GenerateBoard3Glasses"), 3440, -80);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 3240, 140), Gen->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 3240, 200), Gen->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickA"), 3240, 260), Gen->FindPin(TEXT("ActiveTrickA")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickB"), 3240, 320), Gen->FindPin(TEXT("ActiveTrickB")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), Gen->FindPin(TEXT("CoinMult1")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCoinMultSoul"), 3240, 380), Gen->FindPin(TEXT("CoinMult2")));
        DGRBP::Exec(SetRR, Gen);

        UK2Node_CallArrayFunction* SId0 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 3760, 100), nullptr, Gen->FindPin(TEXT("ID0")), 3800, -80, TEXT("0"));
        UK2Node_CallArrayFunction* SId1 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 3960, 100), nullptr, Gen->FindPin(TEXT("ID1")), 4000, -80, TEXT("1"));
        UK2Node_CallArrayFunction* SId2 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 4160, 100), nullptr, Gen->FindPin(TEXT("ID2")), 4200, -80, TEXT("2"));
        UK2Node_CallArrayFunction* SAl0 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 4360, 100), nullptr, Gen->FindPin(TEXT("Alc0")), 4400, -80, TEXT("0"));
        UK2Node_CallArrayFunction* SAl1 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 4560, 100), nullptr, Gen->FindPin(TEXT("Alc1")), 4600, -80, TEXT("1"));
        UK2Node_CallArrayFunction* SAl2 = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 4760, 100), nullptr, Gen->FindPin(TEXT("Alc2")), 4800, -80, TEXT("2"));
        UK2Node_VariableSet* SetBon = SetVarVal(G, TEXT("LastDeckBonus"), Gen->FindPin(TEXT("DeckBonus")), 5000, -80);
        UK2Node_CallFunction* RndBPR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 5020, 120);
        RndBPR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        RndBPR->FindPin(TEXT("Max"))->DefaultValue = TEXT("2");
        UK2Node_VariableSet* SetBPIdx = SetVarVal(G, TEXT("BartenderPlacedIdx"), RndBPR->GetReturnValuePin(), 5140, -80);
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 5300, -80, TEXT("true"));
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, SetOkT, 5360, -320);
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 5560, -80);

        DGRBP::Exec(Gen, SId0); DGRBP::Exec(SId0, SId1); DGRBP::Exec(SId1, SId2);
        DGRBP::Exec(SId2, SAl0); DGRBP::Exec(SAl0, SAl1); DGRBP::Exec(SAl1, SAl2);
        DGRBP::Exec(SAl2, SetBon); DGRBP::Exec(SetBon, SetBPIdx); DGRBP::Exec(SetBPIdx, SetOkT);
        DGRBP::Exec(AfterNotify, Bump, TEXT("then_0"));

        UK2Node_FunctionResult* Res = AddResult(G, 6700, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("CostPaid"), IntT, EGPD_Input);
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, Bump, TEXT("PlayDrinkToBoard"), nullptr, nullptr, 5780, -280, UEdGraphSchema_K2::PN_Then, TEXT("1"), TEXT("0"));
        DGRBP::Exec(AftAV, Res, TEXT("then_0"));
        DGRBP::Exec(BrAff, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 5520, 180), OutOk);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cost"), 5520, 260), OutC);
    }

    // -------------------------------------------------------------------------
    // 11. PlayBoard() -> (bSuccess, BonusAwarded)
    //     PlayDrinkToBoard(1) -> ShuffleDrinksOnBoard(2) -> SelectTrickCard(3)
    //     Applies turn-start 0012 (Limit) & 0018 (Prohibition)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PlayBoard"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Bon"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RollF"), FloatT, TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PickI"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ActiveIds"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SwapJ"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpID"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpAlc"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));

        UEdGraphPin* IsPh1 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 140), nullptr, 360, 140, TEXT("1"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh1, BrPh->GetConditionPin());

        // Award LastDeckBonus to SSOT Coins (capped at DT_DGR_MainGameRule.MaxHellCoins)
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrPh, 600, -320, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallCfgP = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 740, -40);
        UK2Node_CallFunction* GetCP = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 980, -40);
        UEdGraphPin* SumC = MathBin(G, TEXT("Add_IntInt"), GetCP->FindPin(TEXT("Coins")),
                                    GetVarPin(G, TEXT("LastDeckBonus"), 1040, 220), 1180, 160);
        UK2Node_CallFunction* ClPC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 1320, 160);
        DGRBP::Connect(SumC, ClPC->FindPin(TEXT("Value")));
        ClPC->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(CallCfgP->FindPin(TEXT("MaxHellCoins")), ClPC->FindPin(TEXT("Max")));
        UK2Node_CallFunction* SetPC = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 1460, -40);
        DGRBP::Connect(ClPC->GetReturnValuePin(), SetPC->FindPin(TEXT("NewCoins")));
        UK2Node_VariableSet* SetLB = SetLocVal(G, TEXT("L_Bon"), GetVarPin(G, TEXT("LastDeckBonus"), 1500, 140), 1660, -40);
        // Transition 1 -> 2 (ShuffleDrinksOnBoard): Fisher-Yates shuffle of 3 glasses (IDs, Alcohols & BartenderPlacedIdx in sync)
        UK2Node_VariableSet* SetPh2 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 1840, -40, TEXT("2"));
        DGRBP::Exec(AfterNotify, CallCfgP, TEXT("then_0"));
        DGRBP::Exec(CallCfgP, GetCP); DGRBP::Exec(GetCP, SetPC); DGRBP::Exec(SetPC, SetLB); DGRBP::Exec(SetLB, SetPh2);

        auto EmitSwapStep = [&](int32 SwapI, UEdGraphNode* Prev, int32 X, int32 Y) -> UEdGraphNode* {
            FString SI = FString::FromInt(SwapI);
            UK2Node_CallFunction* RndJ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), X, Y + 120);
            RndJ->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            RndJ->FindPin(TEXT("Max"))->DefaultValue = SI;
            UK2Node_VariableSet* CacheJ = SetLocVal(G, TEXT("L_SwapJ"), RndJ->GetReturnValuePin(), X + 200, Y);

            UEdGraphPin* IdI = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 380, Y + 120), nullptr, X + 520, Y + 120, *SI);
            UEdGraphPin* AlcI = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), X + 380, Y + 180), nullptr, X + 520, Y + 180, *SI);
            UK2Node_VariableSet* SaveID = SetLocVal(G, TEXT("L_TmpID"), IdI, X + 680, Y);
            UK2Node_VariableSet* SaveAlc = SetLocVal(G, TEXT("L_TmpAlc"), AlcI, X + 880, Y);

            UEdGraphPin* IdJ = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 1040, Y + 120), GetLocPin(G, TEXT("L_SwapJ"), X + 1040, Y + 180), X + 1200, Y + 140);
            UEdGraphPin* AlcJ = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), X + 1040, Y + 240), GetLocPin(G, TEXT("L_SwapJ"), X + 1040, Y + 300), X + 1200, Y + 260);
            UK2Node_CallArrayFunction* SetIdI = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 1360, Y + 100), nullptr, IdJ, X + 1400, Y, *SI);
            UK2Node_CallArrayFunction* SetAlcI = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), X + 1600, Y + 100), nullptr, AlcJ, X + 1640, Y, *SI);

            UK2Node_CallArrayFunction* SetIdJ = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 1840, Y + 100), GetLocPin(G, TEXT("L_SwapJ"), X + 1840, Y + 180), GetLocPin(G, TEXT("L_TmpID"), X + 1840, Y + 240), X + 1900, Y);
            UK2Node_CallArrayFunction* SetAlcJ = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), X + 2100, Y + 100), GetLocPin(G, TEXT("L_SwapJ"), X + 2100, Y + 180), GetLocPin(G, TEXT("L_TmpAlc"), X + 2100, Y + 240), X + 2160, Y);

            // Track BartenderPlacedIdx across swap SwapI <-> L_SwapJ
            UEdGraphPin* CurBP = GetVarPin(G, TEXT("BartenderPlacedIdx"), X + 2200, Y + 240);
            UEdGraphPin* SwapJPin = GetLocPin(G, TEXT("L_SwapJ"), X + 2200, Y + 300);
            UEdGraphPin* IsEqJ = MathBin(G, TEXT("EqualEqual_IntInt"), CurBP, SwapJPin, X + 2360, Y + 280);
            UEdGraphPin* IfJ = MathSelectInt(G, IsEqJ, nullptr, CurBP, X + 2500, Y + 280, *SI, nullptr);
            UEdGraphPin* IsEqI = MathBin(G, TEXT("EqualEqual_IntInt"), CurBP, nullptr, X + 2360, Y + 200, *SI);
            UEdGraphPin* NewBP = MathSelectInt(G, IsEqI, SwapJPin, IfJ, X + 2660, Y + 220);
            UK2Node_VariableSet* SetNewBP = SetVarVal(G, TEXT("BartenderPlacedIdx"), NewBP, X + 2420, Y);

            DGRBP::Exec(Prev, CacheJ);
            DGRBP::Exec(CacheJ, SaveID); DGRBP::Exec(SaveID, SaveAlc);
            DGRBP::Exec(SaveAlc, SetIdI); DGRBP::Exec(SetIdI, SetAlcI);
            DGRBP::Exec(SetAlcI, SetIdJ); DGRBP::Exec(SetIdJ, SetAlcJ);
            DGRBP::Exec(SetAlcJ, SetNewBP);
            return SetNewBP;
        };

        UEdGraphNode* Shuf1 = EmitSwapStep(2, SetPh2, 1720, -420);
        UEdGraphNode* Shuf2 = EmitSwapStep(1, Shuf1, 4120, -420);

        UK2Node_VariableSet* SetPh3 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 1940, -40, TEXT("3"));
        UK2Node_VariableSet* SetAll0 = SetVarVal(G, TEXT("AllowedTrickID"), nullptr, 2160, -40, TEXT("0"));
        DGRBP::Exec(Shuf2, SetPh3); DGRBP::Exec(SetPh3, SetAll0);

        // Apply 0018 Prohibition (or clear HandSealed) on SSOT hand
        UK2Node_CallFunction* HasProh = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 2400, -40);
        HasProh->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("18");
        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 2640, -40);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 2880, -40);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 3080, -40);
        UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 3280, -40);
        DGRBP::Exec(SetAll0, HasProh);
        DGRBP::Exec(HasProh, GetH);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS); DGRBP::Exec(CacheS, CacheR);

        // Loop over L_Cards to update L_Sealed & collect active IDs for 0012
        UEdGraphPin* HLen = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 2640, 140), 2820, 140);
        UEdGraphPin* Cond = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Idx"), 2640, 220), HLen, 3000, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 3520, -40);
        DGRBP::Exec(CacheR, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UEdGraphPin* CurID = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 3380, 140), GetLocPin(G, TEXT("L_Idx"), 3380, 220), 3560, 160);
        UEdGraphPin* IsAct = MathBin(G, TEXT("BooleanAND"),
                                     MathBin(G, TEXT("GreaterEqual_IntInt"), CurID, nullptr, 3740, 120, TEXT("1")),
                                     MathBin(G, TEXT("LessEqual_IntInt"), CurID, nullptr, 3740, 200, TEXT("10")), 3920, 160);
        UK2Node_CallFunction* RndF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 3920, 280);
        UK2Node_VariableSet* CacheRF = SetLocVal(G, TEXT("L_RollF"), RndF->GetReturnValuePin(), 4120, -80);
        DGRBP::Exec(BrLoop, CacheRF, UEdGraphSchema_K2::PN_Then);

        // Seal chance: 0.25 for Check(1), 0.33333334 for other active cards
        UEdGraphPin* IsChk = MathBin(G, TEXT("EqualEqual_IntInt"), CurID, nullptr, 4120, 160, TEXT("1"));
        UEdGraphPin* Thr = MathSelectFloat(G, IsChk, nullptr, nullptr, 4300, 160, TEXT("0.25"), TEXT("0.33333334"));
        UEdGraphPin* RollHit = MathBin(G, TEXT("Less_FloatFloat"), GetLocPin(G, TEXT("L_RollF"), 4300, 260), Thr, 4480, 200);
        UEdGraphPin* DoSeal = MathBin(G, TEXT("BooleanAND"), HasProh->FindPin(TEXT("bActive")),
                                      MathBin(G, TEXT("BooleanAND"), IsAct, RollHit, 4660, 180), 4820, 180);
        UK2Node_CallArrayFunction* SetS = ArrSet(G, GetLocPin(G, TEXT("L_Sealed"), 4840, 60),
                                                 GetLocPin(G, TEXT("L_Idx"), 4840, 140), DoSeal, 5020, -80);
        DGRBP::Exec(CacheRF, SetS);

        // If IsAct -> collect into L_ActiveIds
        UK2Node_IfThenElse* BrCol = DGRBP::AddBranch(G, 5260, -80);
        DGRBP::Exec(SetS, BrCol);
        DGRBP::Connect(IsAct, BrCol->GetConditionPin());
        UK2Node_CallArrayFunction* AddAct = ArrAdd(G, GetLocPin(G, TEXT("L_ActiveIds"), 5460, 60), CurID, 5500, -120);
        DGRBP::Exec(BrCol, AddAct, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* IncI = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Idx"), 5720, 140), nullptr, 5880, 140, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_Idx"), IncI, 6040, -80);
        DGRBP::Exec(AddAct, SetI);
        DGRBP::Exec(BrCol, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);

        // After loop: persist updated HandSealed back to GM SSOT, then apply 0012 Limit
        UK2Node_CallFunction* PushH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 3160, 420);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 2960, 520), PushH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 2960, 560), PushH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 2960, 600), PushH->FindPin(TEXT("Remain")));
        UK2Node_CallFunction* HasLim = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 3400, 420);
        HasLim->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("12");
        DGRBP::Exec(BrLoop, PushH, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PushH, HasLim);

        UEdGraphPin* ActLen = ArrLen(G, GetLocPin(G, TEXT("L_ActiveIds"), 3640, 560), 3820, 560);
        UEdGraphPin* DoLim = MathBin(G, TEXT("BooleanAND"), HasLim->FindPin(TEXT("bActive")),
                                     MathBin(G, TEXT("Greater_IntInt"), ActLen, nullptr, 4000, 560, TEXT("0")), 4180, 500);
        UK2Node_IfThenElse* BrLim = DGRBP::AddBranch(G, 4340, 420);
        DGRBP::Exec(HasLim, BrLim);
        DGRBP::Connect(DoLim, BrLim->GetConditionPin());

        // Pick random index in [0..ActLen-1]
        UEdGraphPin* LastIdx = MathBin(G, TEXT("Subtract_IntInt"), ActLen, nullptr, 4520, 560, TEXT("1"));
        UK2Node_CallFunction* RndI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 4700, 560);
        RndI->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(LastIdx, RndI->FindPin(TEXT("Max")));
        UK2Node_VariableSet* CachePI = SetLocVal(G, TEXT("L_PickI"), RndI->GetReturnValuePin(), 4920, 380);
        DGRBP::Exec(BrLim, CachePI, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* PickedID = ArrGet(G, GetLocPin(G, TEXT("L_ActiveIds"), 5120, 520), GetLocPin(G, TEXT("L_PickI"), 5120, 600), 5300, 540);
        UK2Node_VariableSet* SetAll = SetVarVal(G, TEXT("AllowedTrickID"), PickedID, 5480, 380);
        DGRBP::Exec(CachePI, SetAll);

        // If PickedID == 1 (Check) and RandomFloat() < 0.33333334 -> reroll once (CheckRerollChance = 1/3)
        UK2Node_CallFunction* RndRe = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 5680, 540);
        UK2Node_VariableSet* CacheRe = SetLocVal(G, TEXT("L_RollF"), RndRe->GetReturnValuePin(), 5860, 380);
        DGRBP::Exec(SetAll, CacheRe);
        UEdGraphPin* ShouldRe = MathBin(G, TEXT("BooleanAND"),
                                        MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("AllowedTrickID"), 6060, 500), nullptr, 6240, 500, TEXT("1")),
                                        MathBin(G, TEXT("Less_FloatFloat"), GetLocPin(G, TEXT("L_RollF"), 6060, 580), nullptr, 6240, 580, TEXT("0.33333334")), 6420, 540);
        UK2Node_IfThenElse* BrRe = DGRBP::AddBranch(G, 6580, 380);
        DGRBP::Exec(CacheRe, BrRe);
        DGRBP::Connect(ShouldRe, BrRe->GetConditionPin());

        UK2Node_CallFunction* RndI2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 6780, 520);
        RndI2->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(LastIdx, RndI2->FindPin(TEXT("Max")));
        UK2Node_VariableSet* CachePI2 = SetLocVal(G, TEXT("L_PickI"), RndI2->GetReturnValuePin(), 6980, 340);
        UEdGraphPin* Picked2 = ArrGet(G, GetLocPin(G, TEXT("L_ActiveIds"), 7180, 480), GetLocPin(G, TEXT("L_PickI"), 7180, 560), 7360, 500);
        UK2Node_VariableSet* SetAll2 = SetVarVal(G, TEXT("AllowedTrickID"), Picked2, 7540, 340);
        DGRBP::Exec(BrRe, CachePI2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CachePI2, SetAll2);

        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 7820, 420, TEXT("true"));
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 8040, 420);
        DGRBP::Exec(SetAll2, SetOkT);
        DGRBP::Exec(BrRe, SetOkT, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrLim, SetOkT, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetOkT, Bump);

        UK2Node_FunctionResult* Res = AddResult(G, 9340, 420);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        UEdGraphPin* OutB = Res->CreateUserDefinedPin(TEXT("BonusAwarded"), IntT, EGPD_Input);
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, Bump, TEXT("Shuffle"), nullptr, nullptr, 8280, 420);
        DGRBP::Exec(AftAV, Res, TEXT("then_0"));
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 8120, 600), OutOk);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Bon"), 8120, 680), OutB);
    }

    // -------------------------------------------------------------------------
    // 12. UseTrickCard(HandIndex, TargetGlassIdx) -> (bSuccess, FailReason)
    //     Implements ALL 10 active cards (0001..0010) with R1-R4 scaling
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UseTrickCard"), Entry);
        UEdGraphPin* InHIdx = Entry->CreateUserDefinedPin(TEXT("HandIndex"), IntT, EGPD_Output);
        UEdGraphPin* InGIdx = Entry->CreateUserDefinedPin(TEXT("TargetGlassIdx"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Fail"), IntT, TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SkillID"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rank"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Roll"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_GIdx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Unopen"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Pick2"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Pen"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ice"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Blk"), BoolT, TEXT("false"));

        UK2Node_FunctionResult* Res = AddResult(G, 6400, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        UEdGraphPin* OutF = Res->CreateUserDefinedPin(TEXT("FailReason"), IntT, EGPD_Input);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 6200, 140), OutOk);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Fail"), 6200, 220), OutF);

        // Must be BattlePhase == 3 (SelectTrickCard) AND hand NOT overflowing (snap12 Item 4)
        UK2Node_CallFunction* GetHOvU = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 360, -140);
        UK2Node_IfThenElse* BrNoOvU = DGRBP::AddBranch(G, 620, -140);
        DGRBP::Connect(MathBin(G, TEXT("LessEqual_IntInt"), ArrLen(G, GetHOvU->FindPin(TEXT("Cards")), 480, -240), GetVarPin(G, TEXT("PlayerHandLimit"), 480, -180), 600, -220), BrNoOvU->GetConditionPin());

        UEdGraphPin* IsPh3 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 140), nullptr, 360, 140, TEXT("3"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh3, BrPh->GetConditionPin());
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);

        DGRBP::Exec(BrPh, GetHOvU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetHOvU, BrNoOvU);
        DGRBP::Exec(BrNoOvU, Res, UEdGraphSchema_K2::PN_Else);

        // Call CanUseTrick(HandIndex)
        UK2Node_CallFunction* CallCan = DGRBP::AddSelfCall(G, TEXT("CanUseTrick"), 760, 0);
        DGRBP::Connect(InHIdx, CallCan->FindPin(TEXT("HandIndex")));
        DGRBP::Exec(BrNoOvU, CallCan, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetFail = SetLocVal(G, TEXT("L_Fail"), CallCan->FindPin(TEXT("FailReason")), 1020, 0);
        DGRBP::Exec(CallCan, SetFail);
        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1240, 0);
        DGRBP::Exec(SetFail, BrCan);
        DGRBP::Connect(CallCan->FindPin(TEXT("bCanUse")), BrCan->GetConditionPin());
        DGRBP::Exec(BrCan, Res, UEdGraphSchema_K2::PN_Else);

        // Fetch hand from GM SSOT & pre-cache SkillID + clamped TargetGlassIdx before spending coins/card
        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 1360, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 1520, 0);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 1680, 0);
        UK2Node_VariableSet* CacheRem = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 1840, 0);
        UEdGraphPin* GotID = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 1420, 140), InHIdx, 1600, 140);
        UK2Node_VariableSet* SetSID = SetLocVal(G, TEXT("L_SkillID"), GotID, 2020, 0);
        UK2Node_VariableSet* SetGI = SetLocVal(G, TEXT("L_GIdx"), MathClampInt(G, InGIdx, 0, 2, 1840, 140), 2200, 0);
        DGRBP::Exec(BrCan, GetH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS); DGRBP::Exec(CacheS, CacheRem);
        DGRBP::Exec(CacheRem, SetSID); DGRBP::Exec(SetSID, SetGI);

        // Validate target glass for 0001 (Check): reject already-opened glass with FailReason=4 (NoTargetGlass) without consuming card/coins
        UEdGraphPin* IsChkCard = MathBin(G, TEXT("EqualEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 2220, 120), nullptr, 2400, 120, TEXT("1"));
        UEdGraphPin* TgtOpened = ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 2220, 200), GetLocPin(G, TEXT("L_GIdx"), 2220, 260), 2400, 200);
        UEdGraphPin* BadChkTgt = MathBin(G, TEXT("BooleanAND"), IsChkCard, TgtOpened, 2580, 160);
        UK2Node_IfThenElse* BrBadTgt = DGRBP::AddBranch(G, 2740, 0);
        DGRBP::Exec(SetGI, BrBadTgt);
        DGRBP::Connect(BadChkTgt, BrBadTgt->GetConditionPin());
        UK2Node_VariableSet* SetFail4 = SetLocVal(G, TEXT("L_Fail"), nullptr, 2960, 160, TEXT("4"));
        DGRBP::Exec(BrBadTgt, SetFail4, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFail4, Res);

        // Deduct TrickTax (0019) if active via SSOT coins
        UK2Node_CallFunction* HasTax = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 3020, 0);
        HasTax->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("19");
        UK2Node_CallFunction* CallCM = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 3280, 0);
        UK2Node_CallFunction* CallTC = DGRBP::AddCall(G, MathClass, TEXT("GetTrickUseCoinCost"), 3540, 0);
        DGRBP::Connect(HasTax->FindPin(TEXT("bActive")), CallTC->FindPin(TEXT("bTaxActive")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallTC->FindPin(TEXT("CostCoinMultiplier")));
        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 3780, 0);
        UEdGraphPin* NewC = MathMaxInt(G, MathBin(G, TEXT("Subtract_IntInt"), GetC->FindPin(TEXT("Coins")),
                                                  CallTC->GetReturnValuePin(), 3960, 140), 0, 4120, 140);
        UK2Node_CallFunction* SetPC = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 4280, 0);
        DGRBP::Connect(NewC, SetPC->FindPin(TEXT("NewCoins")));
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrBadTgt, 2860, -320, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(AfterNotify, HasTax, TEXT("then_0"));
        DGRBP::Exec(HasTax, CallCM); DGRBP::Exec(CallCM, CallTC); DGRBP::Exec(CallTC, GetC); DGRBP::Exec(GetC, SetPC);

        // Cache Rank, remove card from SSOT hand
        UK2Node_CallFunction* CallRk = DGRBP::AddSelfCall(G, TEXT("GetSkillRank"), 4540, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_SkillID"), 4380, 140), CallRk->FindPin(TEXT("SkillID")));
        UK2Node_VariableSet* SetRk = SetLocVal(G, TEXT("L_Rank"), CallRk->FindPin(TEXT("Rank")), 4800, 0);
        UK2Node_CallArrayFunction* Rm1 = ArrRemove(G, GetLocPin(G, TEXT("L_Cards"), 5000, 120), InHIdx, 5040, 0);
        UK2Node_CallArrayFunction* Rm2 = ArrRemove(G, GetLocPin(G, TEXT("L_Sealed"), 5240, 120), InHIdx, 5280, 0);
        UK2Node_CallArrayFunction* Rm3 = ArrRemove(G, GetLocPin(G, TEXT("L_Remain"), 5480, 120), InHIdx, 5520, 0);
        UK2Node_CallFunction* PushH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 5680, 0);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 5500, -140), PushH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 5500, -100), PushH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 5500, -60), PushH->FindPin(TEXT("Remain")));
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 5880, 0, TEXT("true"));
        UK2Node_VariableSet* SetF0 = SetLocVal(G, TEXT("L_Fail"), nullptr, 6040, 0, TEXT("0"));
        DGRBP::Exec(SetPC, CallRk); DGRBP::Exec(CallRk, SetRk);
        DGRBP::Exec(SetRk, Rm1); DGRBP::Exec(Rm1, Rm2); DGRBP::Exec(Rm2, Rm3);
        DGRBP::Exec(Rm3, PushH); DGRBP::Exec(PushH, SetOkT); DGRBP::Exec(SetOkT, SetF0);

        // Common epilogue node: BumpTableStateRevision -> NotifyBattlePhaseAV("UseTrickCard", L_SkillID) -> Res
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 6120, 0);
        UEdGraphNode* AftUseAV = WireNotifyAV(G, GMClass, Bump, TEXT("UseTrickCard"), GetLocPin(G, TEXT("L_SkillID"), 6260, 140), nullptr, 6420, 0);
        DGRBP::Exec(AftUseAV, Res, TEXT("then_0"));

        // Dispatch chain for SkillID 1..10
        UEdGraphNode* PrevChain = SetF0;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        auto MakeDispatchBranch = [&](int32 ID, int32 Y) -> UK2Node_IfThenElse* {
            UEdGraphPin* Eq = MathBin(G, TEXT("EqualEqual_IntInt"), GetLocPin(G, TEXT("L_SkillID"), 100, Y + 100),
                                      nullptr, 280, Y + 100, *FString::FromInt(ID));
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 460, Y);
            DGRBP::Exec(PrevChain, Br, PrevPin);
            DGRBP::Connect(Eq, Br->GetConditionPin());
            PrevChain = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
            return Br;
        };

        // --- Card 0001: Check (open target + 0/30/60/90% chance open 2nd unopened) ---
        {
            const int32 Y = 600;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(1, Y);
            UK2Node_CallArrayFunction* Open1 = ArrSet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 680, Y + 100),
                                                      GetLocPin(G, TEXT("L_GIdx"), 680, Y + 160), nullptr, 720, Y, nullptr, TEXT("true"));
            DGRBP::Exec(Br, Open1, UEdGraphSchema_K2::PN_Then);

            // Roll 0..99 vs Rank * 30 (0, 30, 60, 90)
            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 960, Y + 120);
            Rnd->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            Rnd->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), 1160, Y);
            DGRBP::Exec(Open1, CacheR);

            UEdGraphPin* Thr = MathBin(G, TEXT("Multiply_IntInt"), GetLocPin(G, TEXT("L_Rank"), 1340, Y + 120), nullptr, 1500, Y + 120, TEXT("30"));
            UEdGraphPin* Proc = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Roll"), 1340, Y + 200), Thr, 1660, Y + 140);
            UK2Node_IfThenElse* BrP = DGRBP::AddBranch(G, 1840, Y);
            DGRBP::Exec(CacheR, BrP);
            DGRBP::Connect(Proc, BrP->GetConditionPin());

            // Collect unopened glasses (0,1,2) into L_Unopen
            UK2Node_CallArrayFunction* ClU = ArrClear(G, GetLocPin(G, TEXT("L_Unopen"), 2040, Y + 100), 2080, Y);
            DGRBP::Exec(BrP, ClU, UEdGraphSchema_K2::PN_Then);
            UEdGraphNode* UPrev = ClU;
            FName UPrevPin = UEdGraphSchema_K2::PN_Then;
            for (int32 gi = 0; gi < 3; ++gi) {
                int32 gx = 2320 + gi * 440;
                UEdGraphPin* IsOp = ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), gx, Y + 120), nullptr, gx + 160, Y + 120, *FString::FromInt(gi));
                UK2Node_IfThenElse* BrU = DGRBP::AddBranch(G, gx + 160, Y);
                DGRBP::Exec(UPrev, BrU, UPrevPin);
                DGRBP::Connect(IsOp, BrU->GetConditionPin());
                UK2Node_CallArrayFunction* AddU = ArrAdd(G, GetLocPin(G, TEXT("L_Unopen"), gx + 320, Y + 120), nullptr, gx + 320, Y - 60, *FString::FromInt(gi));
                DGRBP::Exec(BrU, AddU, UEdGraphSchema_K2::PN_Else);
                UK2Node_ExecutionSequence* M = DGRBP::AddSequence(G, 1, gx + 390, Y);
                DGRBP::Exec(AddU, M);
                DGRBP::Exec(BrU, M, UEdGraphSchema_K2::PN_Then);
                UPrev = M;
                UPrevPin = SeqPin0(M);
            }
            UEdGraphPin* ULen = ArrLen(G, GetLocPin(G, TEXT("L_Unopen"), 3680, Y + 120), 3840, Y + 120);
            UK2Node_IfThenElse* BrHasU = DGRBP::AddBranch(G, 4020, Y);
            DGRBP::Exec(UPrev, BrHasU, UPrevPin);
            DGRBP::Connect(MathBin(G, TEXT("Greater_IntInt"), ULen, nullptr, 3920, Y + 180, TEXT("0")), BrHasU->GetConditionPin());

            UK2Node_CallFunction* RndU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 4220, Y + 120);
            RndU->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            DGRBP::Connect(MathBin(G, TEXT("Subtract_IntInt"), ULen, nullptr, 4060, Y + 220, TEXT("1")), RndU->FindPin(TEXT("Max")));
            UK2Node_VariableSet* CacheU = SetLocVal(G, TEXT("L_Pick2"), RndU->GetReturnValuePin(), 4440, Y);
            UEdGraphPin* G2 = ArrGet(G, GetLocPin(G, TEXT("L_Unopen"), 4640, Y + 120), GetLocPin(G, TEXT("L_Pick2"), 4640, Y + 200), 4820, Y + 140);
            UK2Node_CallArrayFunction* Open2 = ArrSet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 5000, Y + 120), G2, nullptr, 5040, Y, nullptr, TEXT("true"));
            DGRBP::Exec(BrHasU, CacheU, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CacheU, Open2);
            DGRBP::Exec(Open2, Bump);
            DGRBP::Exec(BrHasU, Bump, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrP, Bump, UEdGraphSchema_K2::PN_Else);
        }

        // --- Card 0002: Two Hands (bForceMoveToSelectGlass, 0/10/25/50% half proc) ---
        {
            const int32 Y = 1020;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(2, Y);
            UK2Node_VariableSet* Set2H = SetVarVal(G, TEXT("bTwoHandsActive"), nullptr, 700, Y, TEXT("true"));
            DGRBP::Exec(Br, Set2H, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 940, Y + 120);
            Rnd->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            Rnd->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), 1140, Y);
            DGRBP::Exec(Set2H, CacheR);

            // Chance: R0=0, R1=10, R2=25, R3=50
            UEdGraphPin* Rk = GetLocPin(G, TEXT("L_Rank"), 1320, Y + 120);
            UEdGraphPin* C1 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1480, Y + 80, TEXT("1")), nullptr, nullptr, 1660, Y + 80, TEXT("10"), TEXT("0"));
            UEdGraphPin* C2 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1480, Y + 160, TEXT("2")), nullptr, C1, 1840, Y + 120, TEXT("25"), nullptr);
            UEdGraphPin* C3 = MathSelectInt(G, MathBin(G, TEXT("GreaterEqual_IntInt"), Rk, nullptr, 1480, Y + 240, TEXT("3")), nullptr, C2, 2020, Y + 160, TEXT("50"), nullptr);
            UEdGraphPin* Hit = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Roll"), 2020, Y + 260), C3, 2200, Y + 160);
            UK2Node_VariableSet* SetHalf = SetVarVal(G, TEXT("bTwoHandsHalfProc"), Hit, 2380, Y);
            UK2Node_VariableSet* ForcePh = SetVarVal(G, TEXT("BattlePhase"), nullptr, 2620, Y, TEXT("5"));
            DGRBP::Exec(CacheR, SetHalf); DGRBP::Exec(SetHalf, ForcePh); DGRBP::Exec(ForcePh, Bump);
        }

        // --- Card 0003: Cool Off (-8/-3, -8/-2, -8/-1, -10/-1; 3rd use -> BustPlayer + bIronWillBlockedByIcepick) ---
        {
            const int32 Y = 1440;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(3, Y);
            UK2Node_CallFunction* GetPen = DGRBP::AddSelfCall(G, TEXT("SSOT_GetPenalties"), 680, Y);
            UK2Node_VariableSet* CacheP = SetLocVal(G, TEXT("L_Pen"), GetPen->FindPin(TEXT("Penalty")), 920, Y);
            UK2Node_VariableSet* CacheI = SetLocVal(G, TEXT("L_Ice"), MathBin(G, TEXT("Add_IntInt"), GetPen->FindPin(TEXT("IcepickCount")), nullptr, 960, Y + 120, TEXT("1")), 1120, Y);
            UK2Node_VariableSet* CacheB = SetLocVal(G, TEXT("L_Blk"), GetPen->FindPin(TEXT("bIronWillBlocked")), 1320, Y);
            DGRBP::Exec(Br, GetPen, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(GetPen, CacheP); DGRBP::Exec(CacheP, CacheI); DGRBP::Exec(CacheI, CacheB);

            UEdGraphPin* Is3rd = MathBin(G, TEXT("GreaterEqual_IntInt"), GetLocPin(G, TEXT("L_Ice"), 1440, Y + 120), nullptr, 1580, Y + 120, TEXT("3"));
            UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1720, Y);
            DGRBP::Exec(CacheB, Br3);
            DGRBP::Connect(Is3rd, Br3->GetConditionPin());

            // 3rd use: self-destruct -> SSOT bIronWillBlocked=true, GM->HandleThirdCoolOffSelfDestruct, PlayerCurrentAlcohol=EffMax+1, SSOT_SyncIntox(bust=true), LastRoundOutcome=3, BattlePhase=12
            UK2Node_CallFunction* SetBlk = DGRBP::AddSelfCall(G, TEXT("SSOT_SetPenalties"), 1920, Y - 80);
            DGRBP::Connect(GetLocPin(G, TEXT("L_Pen"), 1760, Y - 200), SetBlk->FindPin(TEXT("Penalty")));
            DGRBP::Connect(GetLocPin(G, TEXT("L_Ice"), 1760, Y - 160), SetBlk->FindPin(TEXT("IcepickCount")));
            SetBlk->FindPin(TEXT("bIronWillBlocked"))->DefaultValue = TEXT("true");
            UK2Node_VariableGet* GetGM3 = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 2140, Y - 240);
            UK2Node_CallFunction* ValGM3 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2320, Y - 240);
            DGRBP::Connect(GetGM3->FindPin(TEXT("OwnerGameManager")), ValGM3->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGM3 = DGRBP::AddBranch(G, 2500, Y - 280);
            DGRBP::Connect(ValGM3->GetReturnValuePin(), BrGM3->GetConditionPin());
            UK2Node_VariableGet* GetCh3 = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 2680, Y - 180);
            UK2Node_CallFunction* Call3rd = DGRBP::AddCall(G, GMClass, TEXT("HandleThirdCoolOffSelfDestruct"), 2780, Y - 300);
            DGRBP::Connect(GetGM3->FindPin(TEXT("OwnerGameManager")), Call3rd->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetCh3->FindPin(TEXT("ActiveDrinkerChar")), Call3rd->FindPin(TEXT("TargetChar")));
            DGRBP::Exec(BrGM3, Call3rd, UEdGraphSchema_K2::PN_Then);

            // Dedicated bust epilogue for card 0003: BumpTableStateRevision -> RoundBustPlayer -> Res (never clobbered by UseTrickCard)
            UK2Node_CallFunction* BumpBust = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 5280, Y - 80);
            UEdGraphNode* AftIceBustAV = WireNotifyAV(G, GMClass, BumpBust, TEXT("RoundBustPlayer"), nullptr, nullptr, 5540, Y - 80);
            DGRBP::Exec(AftIceBustAV, Res, TEXT("then_0"));

            // 3rd use: HandleThirdCoolOffSelfDestruct already calls BustPlayerInGame (100% bust preserving base DGRPlayerAlcoholMax)
            UK2Node_CallFunction* CallEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 3060, Y - 80);
            UEdGraphPin* OverMax = MathBin(G, TEXT("Add_IntInt"), CallEM->FindPin(TEXT("MaxAlc")), nullptr, 3260, Y - 20, TEXT("1"));
            UK2Node_VariableSet* SetPA = SetVarVal(G, TEXT("PlayerCurrentAlcohol"), OverMax, 3440, Y - 80);
            UK2Node_VariableSet* SetOut = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 3900, Y - 80, TEXT("3"));
            UK2Node_VariableSet* SetPhE = SetVarVal(G, TEXT("BattlePhase"), nullptr, 4100, Y - 80, TEXT("12"));
            UK2Node_CallFunction* CleanIce = DGRBP::AddSelfCall(G, TEXT("CleanupRoundVisuals"), 4320, Y - 80);
            DGRBP::Exec(Br3, SetBlk, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetBlk, BrGM3);
            DGRBP::Exec(Call3rd, CallEM);
            DGRBP::Exec(BrGM3, CallEM, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CallEM, SetPA); DGRBP::Exec(SetPA, SetOut); DGRBP::Exec(SetOut, SetPhE);
            DGRBP::Exec(SetPhE, CleanIce);
            DGRBP::Exec(CleanIce, BumpBust);

            // 1st/2nd use: Alc -= (R3 ? 10 : 8), RunAlcoholMaxPenalty += (R0?3 : R1?2 : 1) (Bug #7 split), check immediate bust (>=)
            UEdGraphPin* Rk = GetLocPin(G, TEXT("L_Rank"), 1840, Y + 220);
            UEdGraphPin* RedAmt = MathSelectInt(G, MathBin(G, TEXT("GreaterEqual_IntInt"), Rk, nullptr, 2020, Y + 180, TEXT("3")),
                                                nullptr, nullptr, 2200, Y + 180, TEXT("10"), TEXT("8"));
            UEdGraphPin* Pen1 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 2020, Y + 260, TEXT("1")),
                                              nullptr, nullptr, 2200, Y + 260, TEXT("2"), TEXT("1"));
            UEdGraphPin* PenAmt = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 2020, Y + 340, TEXT("0")),
                                                nullptr, Pen1, 2380, Y + 300, TEXT("3"), nullptr);
            UEdGraphPin* NewPAlc = MathMaxInt(G, MathBin(G, TEXT("Subtract_IntInt"), GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 2380, Y + 140), RedAmt, 2560, Y + 140), 0, 2740, Y + 140);
            UK2Node_VariableSet* SetPA2 = SetVarVal(G, TEXT("PlayerCurrentAlcohol"), NewPAlc, 2960, Y + 100);
            UK2Node_CallFunction* AddRunP = DGRBP::AddSelfCall(G, TEXT("SSOT_AddRunAlcPenalty"), 3200, Y + 100);
            DGRBP::Connect(PenAmt, AddRunP->FindPin(TEXT("Delta")));
            UK2Node_CallFunction* CallEM2 = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 3480, Y + 100);
            UEdGraphPin* BustNow = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 3680, Y + 220),
                                           CallEM2->FindPin(TEXT("MaxAlc")), 3860, Y + 220);
            UK2Node_IfThenElse* BrBust = DGRBP::AddBranch(G, 4040, Y + 100);
            DGRBP::Exec(Br3, SetPA2, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetPA2, AddRunP); DGRBP::Exec(AddRunP, CallEM2); DGRBP::Exec(CallEM2, BrBust);
            DGRBP::Connect(BustNow, BrBust->GetConditionPin());

            UK2Node_VariableSet* SetOutB = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 4280, Y + 60, TEXT("3"));
            UK2Node_CallFunction* BustCallB = DGRBP::AddSelfCall(G, TEXT("SSOT_BustPlayer"), 4540, Y + 60);
            UK2Node_VariableSet* SetPhB = SetVarVal(G, TEXT("BattlePhase"), nullptr, 4800, Y + 60, TEXT("12"));
            UK2Node_CallFunction* CleanB = DGRBP::AddSelfCall(G, TEXT("CleanupRoundVisuals"), 5020, Y + 60);
            DGRBP::Exec(BrBust, SetOutB, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetOutB, BustCallB);
            DGRBP::Exec(BustCallB, SetPhB);
            DGRBP::Exec(SetPhB, CleanB);
            DGRBP::Exec(CleanB, BumpBust);

            // Non-bust CoolOff -> SSOT_SyncIntox with BASE PlayerAlcoholMax (preserves DGRPlayerAlcoholMax for Variant A beer scaling)
            UK2Node_CallFunction* SyncS = DGRBP::AddSelfCall(G, TEXT("SSOT_SyncIntox"), 4280, Y + 320);
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 4100, Y + 420), SyncS->FindPin(TEXT("CurrentAlcohol")));
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerAlcoholMax"), 4100, Y + 480), SyncS->FindPin(TEXT("AlcoholMax")));
            SyncS->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrBust, SyncS, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SyncS, Bump);
        }

        // --- Card 0004: Demon's Blessing (BoardGlassMultipliers[target] *= (2 + Rank)) ---
        {
            const int32 Y = 1920;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(4, Y);
            UEdGraphPin* CurM = ArrGet(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 680, Y + 100), GetLocPin(G, TEXT("L_GIdx"), 680, Y + 180), 860, Y + 120);
            UEdGraphPin* Add2 = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Rank"), 680, Y + 260), nullptr, 860, Y + 260, TEXT("2"));
            UK2Node_CallFunction* ToF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1040, Y + 260);
            DGRBP::Connect(Add2, ToF->FindPin(TEXT("InInt")));
            UEdGraphPin* NewM = MathBin(G, TEXT("Multiply_FloatFloat"), CurM, ToF->GetReturnValuePin(), 1240, Y + 160);
            UK2Node_CallArrayFunction* SetM = ArrSet(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), 1420, Y + 100),
                                                     GetLocPin(G, TEXT("L_GIdx"), 1420, Y + 180), NewM, 1460, Y);
            DGRBP::Exec(Br, SetM, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetM, Bump);
        }

        // --- Card 0005: Madness Bell (50/70/90/100% Fam drinks 2, force SelectGlassPlayer) ---
        {
            const int32 Y = 2260;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(5, Y);
            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 680, Y + 120);
            Rnd->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            Rnd->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), 880, Y);
            DGRBP::Exec(Br, CacheR, UEdGraphSchema_K2::PN_Then);

            // Chance: 50 + Rank*20, clamped to 100 -> 50, 70, 90, 100
            UEdGraphPin* Thr = MathClampInt(G, MathBin(G, TEXT("Add_IntInt"),
                                                       MathBin(G, TEXT("Multiply_IntInt"), GetLocPin(G, TEXT("L_Rank"), 1080, Y + 120), nullptr, 1240, Y + 120, TEXT("20")),
                                                       nullptr, 1400, Y + 120, TEXT("50")), 50, 100, 1580, Y + 120);
            UEdGraphPin* Hit = MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Roll"), 1580, Y + 200), Thr, 1760, Y + 140);
            UK2Node_VariableSet* SetBell = SetVarVal(G, TEXT("bMadnessBellProc"), Hit, 1960, Y);
            UK2Node_VariableSet* ForcePh = SetVarVal(G, TEXT("BattlePhase"), nullptr, 2200, Y, TEXT("5"));
            DGRBP::Exec(CacheR, SetBell); DGRBP::Exec(SetBell, ForcePh); DGRBP::Exec(ForcePh, Bump);
        }

        // --- Card 0006: Breakthrough (break 1 glass, skip drinking, R1:0 / R2:50%x1 / R3:100%x1 / R4:100%x2 Checks) ---
        {
            const int32 Y = 2600;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(6, Y);
            UK2Node_VariableSet* SetBt = SetVarVal(G, TEXT("bBreakthroughActive"), nullptr, 700, Y, TEXT("true"));
            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 940, Y + 120);
            Rnd->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            Rnd->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), 1140, Y);
            DGRBP::Exec(Br, SetBt, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetBt, CacheR);

            UEdGraphPin* Rk = GetLocPin(G, TEXT("L_Rank"), 1320, Y + 140);
            UEdGraphPin* R2Chk = MathSelectInt(G, MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Roll"), 1320, Y + 220), nullptr, 1500, Y + 220, TEXT("50")),
                                               nullptr, nullptr, 1680, Y + 220, TEXT("1"), TEXT("0"));
            UEdGraphPin* C1 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1500, Y + 100, TEXT("1")), R2Chk, nullptr, 1860, Y + 140, nullptr, TEXT("0"));
            UEdGraphPin* C2 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1500, Y + 300, TEXT("2")), nullptr, C1, 2040, Y + 180, TEXT("1"), nullptr);
            UEdGraphPin* C3 = MathSelectInt(G, MathBin(G, TEXT("GreaterEqual_IntInt"), Rk, nullptr, 1500, Y + 380, TEXT("3")), nullptr, C2, 2220, Y + 220, TEXT("2"), nullptr);
            UK2Node_VariableSet* SetChk = SetVarVal(G, TEXT("PendingBreakthroughChecks"), C3, 2420, Y);
            UK2Node_VariableSet* ForcePh = SetVarVal(G, TEXT("BattlePhase"), nullptr, 2660, Y, TEXT("5"));
            DGRBP::Exec(CacheR, SetChk); DGRBP::Exec(SetChk, ForcePh); DGRBP::Exec(ForcePh, Bump);
        }

        // --- Card 0007: Doping (stacking: append 101 + Rank to PendingDopingCardIDs) ---
        {
            const int32 Y = 3040;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(7, Y);
            UEdGraphPin* DopCardID = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Rank"), 680, Y + 120), nullptr, 860, Y + 120, TEXT("101"));
            UK2Node_CallArrayFunction* AddDop = ArrAdd(G, GetVarPin(G, TEXT("PendingDopingCardIDs"), 860, Y + 200), DopCardID, 1060, Y);
            DGRBP::Exec(Br, AddDop, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(AddDop, Bump);
        }

        // --- Card 0008: Heaven & Hell (enter CoinFlip=4, call CoinFlipActor->StartCoinFlip(Rank)) ---
        {
            const int32 Y = 3340;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(8, Y);
            UK2Node_VariableSet* SetTG = SetVarVal(G, TEXT("PendingCoinFlipGlassIdx"), GetLocPin(G, TEXT("L_GIdx"), 680, Y + 120), 860, Y);
            UK2Node_VariableSet* SetPh4 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 1100, Y, TEXT("4"));
            DGRBP::Exec(Br, SetTG, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetTG, SetPh4);

            UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1340, Y + 120);
            DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 1160, Y + 120), ValC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1520, Y);
            DGRBP::Exec(SetPh4, BrC);
            DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

            // StartCoinFlip expects 1-based SkillRank (1..4 -> 100/50/25/10%); L_Rank is 0-based (0..3)
            UEdGraphPin* Rank1Based = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_Rank"), 1420, Y + 200), nullptr, 1580, Y + 200, TEXT("1"));
            UK2Node_CallFunction* CallCF = DGRBP::AddCall(G, CoinClass, TEXT("StartCoinFlip"), 1760, Y - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 1580, Y + 120), CallCF->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Rank1Based, CallCF->FindPin(TEXT("SkillRank")));
            DGRBP::Exec(BrC, CallCF, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CallCF, Bump);
            DGRBP::Exec(BrC, Bump, UEdGraphSchema_K2::PN_Else);
        }

        // --- Card 0009: Pukey Kiss (bPukeyKissActive=true, PendingPukeyKissReplaceChecks=Rank, force SelectGlassPlayer) ---
        {
            const int32 Y = 3680;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(9, Y);
            UK2Node_VariableSet* SetPK = SetVarVal(G, TEXT("bPukeyKissActive"), nullptr, 700, Y, TEXT("true"));
            UK2Node_VariableSet* SetRep = SetVarVal(G, TEXT("PendingPukeyKissReplaceChecks"), GetLocPin(G, TEXT("L_Rank"), 740, Y + 120), 940, Y);
            UK2Node_VariableSet* ForcePh = SetVarVal(G, TEXT("BattlePhase"), nullptr, 1180, Y, TEXT("5"));
            DGRBP::Exec(Br, SetPK, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetPK, SetRep); DGRBP::Exec(SetRep, ForcePh); DGRBP::Exec(ForcePh, Bump);
        }

        // --- Card 0010: Reset-Shot (replace ONLY active cards, 0/25/50/100% bonus Check) ---
        {
            const int32 Y = 3980;
            UK2Node_IfThenElse* Br = MakeDispatchBranch(10, Y);
            UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("ReplaceActiveCardsInHand"), 700, Y);
            DGRBP::Exec(Br, CallRep, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 960, Y + 120);
            Rnd->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
            Rnd->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), 1160, Y);
            DGRBP::Exec(CallRep, CacheR);

            UEdGraphPin* Rk = GetLocPin(G, TEXT("L_Rank"), 1340, Y + 120);
            UEdGraphPin* C1 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1500, Y + 80, TEXT("1")), nullptr, nullptr, 1680, Y + 80, TEXT("25"), TEXT("0"));
            UEdGraphPin* C2 = MathSelectInt(G, MathBin(G, TEXT("EqualEqual_IntInt"), Rk, nullptr, 1500, Y + 160, TEXT("2")), nullptr, C1, 1860, Y + 120, TEXT("50"), nullptr);
            UEdGraphPin* C3 = MathSelectInt(G, MathBin(G, TEXT("GreaterEqual_IntInt"), Rk, nullptr, 1500, Y + 240, TEXT("3")), nullptr, C2, 2040, Y + 160, TEXT("100"), nullptr);
            UK2Node_IfThenElse* BrBonus = DGRBP::AddBranch(G, 2240, Y);
            DGRBP::Exec(CacheR, BrBonus);
            DGRBP::Connect(MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_Roll"), 2040, Y + 260), C3, 2140, Y + 160), BrBonus->GetConditionPin());

            UK2Node_CallFunction* CallAdd = DGRBP::AddSelfCall(G, TEXT("AddCardToHandOrCoins"), 2480, Y - 40);
            CallAdd->FindPin(TEXT("SkillID"))->DefaultValue = TEXT("1");
            CallAdd->FindPin(TEXT("RemainTurns"))->DefaultValue = TEXT("0");
            DGRBP::Exec(BrBonus, CallAdd, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CallAdd, Bump);
            DGRBP::Exec(BrBonus, Bump, UEdGraphSchema_K2::PN_Else);
            // Fallthrough else from last dispatch branch
            DGRBP::Exec(PrevChain, Bump, PrevPin);
        }
    }

    // -------------------------------------------------------------------------
    // 13. CompleteCoinFlip(ClientStopPhase) -> (bAccepted, ResultDrinkID)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CompleteCoinFlip"), Entry);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(TEXT("ClientStopPhase"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Acc"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DID"), IntT, TEXT("0"));

        UEdGraphPin* IsPh4 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 120), nullptr, 360, 120, TEXT("4"));
        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 200);
        DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 180, 200), ValC->FindPin(TEXT("Object")));
        UEdGraphPin* CanStop = MathBin(G, TEXT("BooleanAND"), IsPh4, ValC->GetReturnValuePin(), 540, 160);
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(CanStop, Br->GetConditionPin());

        UK2Node_CallFunction* CallStop = DGRBP::AddCall(G, CoinClass, TEXT("StopCoinFlipAtPhase"), 960, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("CoinFlipActor"), 780, 140), CallStop->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InPhase, CallStop->FindPin(TEXT("ClientStopPhase")));
        DGRBP::Exec(Br, CallStop, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrAcc = DGRBP::AddBranch(G, 1260, -40);
        DGRBP::Exec(CallStop, BrAcc);
        DGRBP::Connect(CallStop->FindPin(TEXT("bAccepted")), BrAcc->GetConditionPin());

        // Read ResultDrinkID alcohol live from DT_DGR_Drinks via DeckAndRules::GetDrinkMetadata
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrAcc, 1340, -340, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallMeta = DGRBP::AddCall(G, DeckClass, TEXT("GetDrinkMetadata"), 1500, -80);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 1320, 120), CallMeta->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CallStop->FindPin(TEXT("ResultDrinkID")), CallMeta->FindPin(TEXT("DrinkID")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 1320, 180), CallMeta->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Exec(AfterNotify, CallMeta, TEXT("then_0"));

        UK2Node_CallArrayFunction* SetID = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), 1720, 220),
                                                  GetVarPin(G, TEXT("PendingCoinFlipGlassIdx"), 1720, 280),
                                                  CallStop->FindPin(TEXT("ResultDrinkID")), 1820, -80);
        UK2Node_CallArrayFunction* SetAl = ArrSet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 2040, 220),
                                                  GetVarPin(G, TEXT("PendingCoinFlipGlassIdx"), 2040, 280),
                                                  CallMeta->FindPin(TEXT("Alcohol")), 2140, -80);
        UK2Node_VariableSet* SetPh3 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 2360, -80, TEXT("3"));
        UK2Node_VariableSet* SetTG = SetVarVal(G, TEXT("PendingCoinFlipGlassIdx"), nullptr, 2580, -80, TEXT("-1"));
        UK2Node_VariableSet* SetLA = SetLocVal(G, TEXT("L_Acc"), nullptr, 2800, -80, TEXT("true"));
        UK2Node_VariableSet* SetLD = SetLocVal(G, TEXT("L_DID"), CallStop->FindPin(TEXT("ResultDrinkID")), 3020, -80);
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 3240, -80);

        DGRBP::Exec(CallMeta, SetID);
        DGRBP::Exec(SetID, SetAl); DGRBP::Exec(SetAl, SetPh3); DGRBP::Exec(SetPh3, SetTG);
        DGRBP::Exec(SetTG, SetLA); DGRBP::Exec(SetLA, SetLD); DGRBP::Exec(SetLD, Bump);

        UK2Node_FunctionResult* Res = AddResult(G, 4440, 0);
        UEdGraphPin* OutA = Res->CreateUserDefinedPin(TEXT("bAccepted"), BoolT, EGPD_Input);
        UEdGraphPin* OutD = Res->CreateUserDefinedPin(TEXT("ResultDrinkID"), IntT, EGPD_Input);
        UEdGraphPin* IsHell = MathBin(G, TEXT("EqualEqual_IntInt"), GetLocPin(G, TEXT("L_DID"), 3240, 120), nullptr, 3360, 120, TEXT("40"));
        UEdGraphPin* HellInt = MathSelectInt(G, IsHell, nullptr, nullptr, 3480, 120, TEXT("1"), TEXT("0"));
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, Bump, TEXT("CoinFlipResult"), HellInt, nullptr, 3480, -80);
        DGRBP::Exec(AftAV, Res, TEXT("then_0"));
        DGRBP::Exec(BrAcc, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(Br, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Acc"), 3240, 160), OutA);
        DGRBP::Connect(GetLocPin(G, TEXT("L_DID"), 3240, 240), OutD);
    }

    // -------------------------------------------------------------------------
    // 14. ProceedToSelectGlass() : SelectTrickCard(3) -> SelectGlassPlayer(5)
    //     Blocked while hand exceeds PlayerHandLimit (mandatory discard, snap12 Item 4)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ProceedToSelectGlass"), Entry);
        UEdGraphPin* IsPh3 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 120), nullptr, 360, 120, TEXT("3"));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(IsPh3, Br->GetConditionPin());
        UK2Node_CallFunction* GetHOvP = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 620, -140);
        UK2Node_IfThenElse* BrNoOvP = DGRBP::AddBranch(G, 820, -140);
        DGRBP::Connect(MathBin(G, TEXT("LessEqual_IntInt"), ArrLen(G, GetHOvP->FindPin(TEXT("Cards")), 660, -240), GetVarPin(G, TEXT("PlayerHandLimit"), 660, -180), 780, -220), BrNoOvP->GetConditionPin());
        DGRBP::Exec(Br, GetHOvP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetHOvP, BrNoOvP);
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrNoOvP, 960, -320, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* Set5 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 1120, -40, TEXT("5"));
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 1360, -40);
        DGRBP::Exec(AfterNotify, Set5, TEXT("then_0"));
        DGRBP::Exec(Set5, Bump);
    }

    // -------------------------------------------------------------------------
    // 15. RunReduceAlcoholAndNextTurn() : ReduceAlcohol(11) -> EnterPlayDrinkToBoard(1)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RunReduceAlcoholAndNextTurn"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_NewRem"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));

        UK2Node_VariableSet* SetPh11 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 200, 0, TEXT("11"));
        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 420, 0);
        UK2Node_VariableSet* CacheC = SetLocVal(G, TEXT("L_Cards"), GetH->FindPin(TEXT("Cards")), 660, 0);
        UK2Node_VariableSet* CacheS = SetLocVal(G, TEXT("L_Sealed"), GetH->FindPin(TEXT("Sealed")), 860, 0);
        UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Remain"), GetH->FindPin(TEXT("Remain")), 1060, 0);
        UEdGraphPin* LastI = MathBin(G, TEXT("Subtract_IntInt"), ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 840, 140), 1000, 140), nullptr, 1160, 140, TEXT("1"));
        UK2Node_VariableSet* InitI = SetLocVal(G, TEXT("L_Idx"), LastI, 1280, 0);
        DGRBP::Exec(Entry, SetPh11); DGRBP::Exec(SetPh11, GetH);
        DGRBP::Exec(GetH, CacheC); DGRBP::Exec(CacheC, CacheS); DGRBP::Exec(CacheS, CacheR);
        DGRBP::Exec(CacheR, InitI);

        // Reverse loop: while L_Idx >= 0
        UEdGraphPin* Cond = MathBin(G, TEXT("GreaterEqual_IntInt"), GetLocPin(G, TEXT("L_Idx"), 1480, 140), nullptr, 1660, 140, TEXT("0"));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1840, 0);
        DGRBP::Exec(InitI, BrLoop);
        DGRBP::Connect(Cond, BrLoop->GetConditionPin());

        UEdGraphPin* CurID = ArrGet(G, GetLocPin(G, TEXT("L_Cards"), 2040, 140), GetLocPin(G, TEXT("L_Idx"), 2040, 220), 2220, 160);
        UEdGraphPin* IsPass = MathBin(G, TEXT("GreaterEqual_IntInt"), CurID, nullptr, 2400, 160, TEXT("101"));
        UK2Node_IfThenElse* BrPass = DGRBP::AddBranch(G, 2580, -40);
        DGRBP::Exec(BrLoop, BrPass, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsPass, BrPass->GetConditionPin());

        UEdGraphPin* CurRem = ArrGet(G, GetLocPin(G, TEXT("L_Remain"), 2780, 140), GetLocPin(G, TEXT("L_Idx"), 2780, 220), 2960, 160);
        UEdGraphPin* NewRem = MathBin(G, TEXT("Subtract_IntInt"), CurRem, nullptr, 3140, 160, TEXT("1"));
        UK2Node_VariableSet* CacheRem = SetLocVal(G, TEXT("L_NewRem"), NewRem, 3300, -80);
        UK2Node_CallArrayFunction* SetRem = ArrSet(G, GetLocPin(G, TEXT("L_Remain"), 3480, 140),
                                                   GetLocPin(G, TEXT("L_Idx"), 3480, 220),
                                                   GetLocPin(G, TEXT("L_NewRem"), 3480, 300), 3540, -80);
        DGRBP::Exec(BrPass, CacheRem, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheRem, SetRem);

        UK2Node_IfThenElse* BrExp = DGRBP::AddBranch(G, 3800, -80);
        DGRBP::Exec(SetRem, BrExp);
        DGRBP::Connect(MathBin(G, TEXT("LessEqual_IntInt"), GetLocPin(G, TEXT("L_NewRem"), 3620, 360), nullptr, 3740, 360, TEXT("0")), BrExp->GetConditionPin());

        UK2Node_CallArrayFunction* Rm1 = ArrRemove(G, GetLocPin(G, TEXT("L_Cards"), 3840, 100), GetLocPin(G, TEXT("L_Idx"), 3840, 180), 3880, -120);
        UK2Node_CallArrayFunction* Rm2 = ArrRemove(G, GetLocPin(G, TEXT("L_Sealed"), 4080, 100), GetLocPin(G, TEXT("L_Idx"), 4080, 180), 4120, -120);
        UK2Node_CallArrayFunction* Rm3 = ArrRemove(G, GetLocPin(G, TEXT("L_Remain"), 4320, 100), GetLocPin(G, TEXT("L_Idx"), 4320, 180), 4360, -120);
        DGRBP::Exec(BrExp, Rm1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Rm1, Rm2); DGRBP::Exec(Rm2, Rm3);

        UEdGraphPin* DecI = MathBin(G, TEXT("Subtract_IntInt"), GetLocPin(G, TEXT("L_Idx"), 4600, 140), nullptr, 4760, 140, TEXT("1"));
        UK2Node_VariableSet* SetI = SetLocVal(G, TEXT("L_Idx"), DecI, 4920, -40);
        DGRBP::Exec(Rm3, SetI);
        DGRBP::Exec(BrExp, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrPass, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);

        UK2Node_CallFunction* PushH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 2080, 260);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 1860, 340), PushH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 1860, 380), PushH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 1860, 420), PushH->FindPin(TEXT("Remain")));
        UK2Node_CallFunction* CallNext = DGRBP::AddSelfCall(G, TEXT("EnterPlayDrinkToBoard"), 2360, 260);
        DGRBP::Exec(BrLoop, PushH, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PushH, CallNext);
    }

    // Timer helpers for non-overlapping combat animations (snap12 Item 1)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DelayedEnterPlayDrinkToBoard"), Entry);
        UK2Node_CallFunction* CallBoard = DGRBP::AddSelfCall(G, TEXT("EnterPlayDrinkToBoard"), 260, 0);
        DGRBP::Exec(Entry, CallBoard);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CompleteAcceptSuggestedRule"), Entry);
        UK2Node_CallFunction* CallRed = DGRBP::AddSelfCall(G, TEXT("RunReduceAlcoholAndNextTurn"), 260, 0);
        DGRBP::Exec(Entry, CallRed);
    }

    // -------------------------------------------------------------------------
    // 16. RerollSuggestedRule() -> (bSuccess, CostPaid) & AcceptSuggestedRule() -> bSuccess
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RerollSuggestedRule"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cost"), IntT, TEXT("0"));

        UEdGraphPin* IsPh10 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 120), nullptr, 360, 120, TEXT("10"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh10, BrPh->GetConditionPin());

        UK2Node_CallFunction* CallCM = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 760, -40);
        DGRBP::Exec(BrPh, CallCM, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallCost = DGRBP::AddCall(G, MathClass, TEXT("GetFamRuleChangeCost"), 1020, -40);
        DGRBP::Connect(GetVarPin(G, TEXT("SuggestedBaseChangeCost"), 840, 140), CallCost->FindPin(TEXT("BaseChangeCost")));
        DGRBP::Connect(CallCM->FindPin(TEXT("Mult")), CallCost->FindPin(TEXT("CostCoinMultiplier")));
        DGRBP::Exec(CallCM, CallCost);

        UK2Node_VariableSet* SetLC = SetLocVal(G, TEXT("L_Cost"), CallCost->GetReturnValuePin(), 1320, -40);
        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("SSOT_GetCoins"), 1520, -40);
        DGRBP::Exec(CallCost, SetLC);
        DGRBP::Exec(SetLC, GetC);

        UEdGraphPin* CanAff = MathBin(G, TEXT("GreaterEqual_IntInt"), GetC->FindPin(TEXT("Coins")),
                                      GetLocPin(G, TEXT("L_Cost"), 1720, 220), 1880, 160);
        UK2Node_IfThenElse* BrAff = DGRBP::AddBranch(G, 2040, -40);
        DGRBP::Exec(GetC, BrAff);
        DGRBP::Connect(CanAff, BrAff->GetConditionPin());

        UEdGraphPin* RemC = MathBin(G, TEXT("Subtract_IntInt"), GetC->FindPin(TEXT("Coins")),
                                    GetLocPin(G, TEXT("L_Cost"), 2240, 220), 2380, 140);
        UK2Node_CallFunction* SetPC = DGRBP::AddSelfCall(G, TEXT("SSOT_SetCoins"), 2480, -80);
        DGRBP::Connect(RemC, SetPC->FindPin(TEXT("NewCoins")));
        DGRBP::Exec(BrAff, SetPC, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallSug = DGRBP::AddCall(G, DeckClass, TEXT("SuggestFemmeRule"), 2700, -80);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 2520, 140), CallSug->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("CurrentLevel"), 2520, 200), CallSug->FindPin(TEXT("Level")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 2520, 260), CallSug->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamAlcoholMax"), 2520, 320), CallSug->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Connect(GetVarPin(G, TEXT("SuggestedFamTrickA"), 2520, 380), CallSug->FindPin(TEXT("ExcludeA")));
        DGRBP::Connect(GetVarPin(G, TEXT("SuggestedFamTrickB"), 2520, 440), CallSug->FindPin(TEXT("ExcludeB")));
        DGRBP::Exec(SetPC, CallSug);

        UK2Node_VariableSet* SetSA = SetVarVal(G, TEXT("SuggestedFamTrickA"), CallSug->FindPin(TEXT("OutTrickA")), 3000, -80);
        UK2Node_VariableSet* SetSB = SetVarVal(G, TEXT("SuggestedFamTrickB"), CallSug->FindPin(TEXT("OutTrickB")), 3220, -80);
        UK2Node_VariableSet* SetSC = SetVarVal(G, TEXT("SuggestedBaseChangeCost"), CallSug->FindPin(TEXT("OutBaseChangeCost")), 3440, -80);
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 3660, -80, TEXT("true"));
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, SetOkT, 3720, -340);
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 3960, -80);
        DGRBP::Exec(CallSug, SetSA); DGRBP::Exec(SetSA, SetSB); DGRBP::Exec(SetSB, SetSC);
        DGRBP::Exec(SetSC, SetOkT); DGRBP::Exec(AfterNotify, Bump, TEXT("then_0"));

        UK2Node_FunctionResult* Res = AddResult(G, 5180, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("CostPaid"), IntT, EGPD_Input);
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, Bump, TEXT("SuggestRule"),
                                           GetVarPin(G, TEXT("SuggestedFamTrickA"), 4020, 100),
                                           GetVarPin(G, TEXT("SuggestedFamTrickB"), 4020, 160), 4200, -80);
        DGRBP::Exec(AftAV, Res, TEXT("then_0"));
        DGRBP::Exec(BrAff, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 3960, 180), OutOk);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cost"), 3960, 260), OutC);
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AcceptSuggestedRule"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PickH"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cards"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Sealed"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Remain"), IntArrT, TEXT(""));

        UEdGraphPin* IsPh10 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 120), nullptr, 360, 120, TEXT("10"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh10, BrPh->GetConditionPin());

        // Replace ActiveFamTrickA/B with SuggestedFamTrickA/B
        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrPh, 620, -320, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* SetAA = SetVarVal(G, TEXT("ActiveFamTrickA"), GetVarPin(G, TEXT("SuggestedFamTrickA"), 640, 120), 760, -40);
        UK2Node_VariableSet* SetAB = SetVarVal(G, TEXT("ActiveFamTrickB"), GetVarPin(G, TEXT("SuggestedFamTrickB"), 860, 120), 980, -40);
        UK2Node_VariableSet* ClrSA = SetVarVal(G, TEXT("SuggestedFamTrickA"), nullptr, 1200, -40, TEXT("0"));
        UK2Node_VariableSet* ClrSB = SetVarVal(G, TEXT("SuggestedFamTrickB"), nullptr, 1420, -40, TEXT("0"));
        UK2Node_VariableSet* ClrSC = SetVarVal(G, TEXT("SuggestedBaseChangeCost"), nullptr, 1640, -40, TEXT("0"));
        DGRBP::Exec(AfterNotify, SetAA, TEXT("then_0"));
        DGRBP::Exec(SetAA, SetAB); DGRBP::Exec(SetAB, ClrSA); DGRBP::Exec(ClrSA, ClrSB); DGRBP::Exec(ClrSB, ClrSC);

        // Immediate effect 0006 (Astarquila): FamCurrentAlcohol /= 2
        UK2Node_CallFunction* Has6 = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 1900, -40);
        Has6->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("6");
        DGRBP::Exec(ClrSC, Has6);
        UK2Node_IfThenElse* Br6 = DGRBP::AddBranch(G, 2160, -40);
        DGRBP::Exec(Has6, Br6);
        DGRBP::Connect(Has6->FindPin(TEXT("bActive")), Br6->GetConditionPin());
        UEdGraphPin* HalfF = MathBin(G, TEXT("Divide_IntInt"), GetVarPin(G, TEXT("FamCurrentAlcohol"), 2340, 120), nullptr, 2500, 120, TEXT("2"));
        UK2Node_VariableSet* SetHF = SetVarVal(G, TEXT("FamCurrentAlcohol"), HalfF, 2680, -80);
        DGRBP::Exec(Br6, SetHF, UEdGraphSchema_K2::PN_Then);

        // Immediate effect 0007 (Chaos Trick): replace active cards in hand (passives untouched)
        UK2Node_CallFunction* Has7 = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 2940, -40);
        Has7->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("7");
        DGRBP::Exec(SetHF, Has7);
        DGRBP::Exec(Br6, Has7, UEdGraphSchema_K2::PN_Else);
        UK2Node_IfThenElse* Br7 = DGRBP::AddBranch(G, 3200, -40);
        DGRBP::Exec(Has7, Br7);
        DGRBP::Connect(Has7->FindPin(TEXT("bActive")), Br7->GetConditionPin());
        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("ReplaceActiveCardsInHand"), 3440, -80);
        DGRBP::Exec(Br7, CallRep, UEdGraphSchema_K2::PN_Then);

        // Immediate effect 0015 (Hangover): turn 1 random card in SSOT hand into 201 (RemainTurns=3 -> decrements to 2)
        UK2Node_CallFunction* Has15 = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 3720, -40);
        Has15->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("15");
        UK2Node_CallFunction* GetH15 = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), 3960, -40);
        UK2Node_VariableSet* CacheC15 = SetLocVal(G, TEXT("L_Cards"), GetH15->FindPin(TEXT("Cards")), 4180, -40);
        UK2Node_VariableSet* CacheS15 = SetLocVal(G, TEXT("L_Sealed"), GetH15->FindPin(TEXT("Sealed")), 4360, -40);
        UK2Node_VariableSet* CacheR15 = SetLocVal(G, TEXT("L_Remain"), GetH15->FindPin(TEXT("Remain")), 4540, -40);
        DGRBP::Exec(CallRep, Has15);
        DGRBP::Exec(Br7, Has15, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(Has15, GetH15);
        DGRBP::Exec(GetH15, CacheC15); DGRBP::Exec(CacheC15, CacheS15); DGRBP::Exec(CacheS15, CacheR15);

        UEdGraphPin* HLen = ArrLen(G, GetLocPin(G, TEXT("L_Cards"), 4160, 140), 4340, 140);
        UEdGraphPin* Do15 = MathBin(G, TEXT("BooleanAND"), Has15->FindPin(TEXT("bActive")),
                                    MathBin(G, TEXT("Greater_IntInt"), HLen, nullptr, 4520, 140, TEXT("0")), 4680, 100);
        UK2Node_IfThenElse* Br15 = DGRBP::AddBranch(G, 4800, -40);
        DGRBP::Exec(CacheR15, Br15);
        DGRBP::Connect(Do15, Br15->GetConditionPin());

        UK2Node_CallFunction* RndH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 5000, 120);
        RndH->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(MathBin(G, TEXT("Subtract_IntInt"), HLen, nullptr, 4820, 220, TEXT("1")), RndH->FindPin(TEXT("Max")));
        UK2Node_VariableSet* CacheH = SetLocVal(G, TEXT("L_PickH"), RndH->GetReturnValuePin(), 5160, -80);
        UK2Node_CallArrayFunction* Set201 = ArrSet(G, GetLocPin(G, TEXT("L_Cards"), 5340, 100),
                                                   GetLocPin(G, TEXT("L_PickH"), 5340, 180), nullptr, 5380, -80, nullptr, TEXT("201"));
        UK2Node_CallArrayFunction* SetS0 = ArrSet(G, GetLocPin(G, TEXT("L_Sealed"), 5580, 100),
                                                  GetLocPin(G, TEXT("L_PickH"), 5580, 180), nullptr, 5620, -80, nullptr, TEXT("false"));
        // RemainTurns=3 before end-of-turn ReduceAlcohol decrements it to 2 for full 2-turn duration
        UK2Node_CallArrayFunction* SetT2 = ArrSet(G, GetLocPin(G, TEXT("L_Remain"), 5820, 100),
                                                  GetLocPin(G, TEXT("L_PickH"), 5820, 180), nullptr, 5860, -80, nullptr, TEXT("3"));
        UK2Node_CallFunction* PushH15 = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 6060, -80);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Cards"), 5880, -200), PushH15->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Sealed"), 5880, -160), PushH15->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_Remain"), 5880, -120), PushH15->FindPin(TEXT("Remain")));
        DGRBP::Exec(Br15, CacheH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheH, Set201); DGRBP::Exec(Set201, SetS0); DGRBP::Exec(SetS0, SetT2); DGRBP::Exec(SetT2, PushH15);

        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 6320, -40, TEXT("true"));
        DGRBP::Exec(PushH15, SetOkT);
        DGRBP::Exec(Br15, SetOkT, UEdGraphSchema_K2::PN_Else);

        // Fire AcceptRule (Suggest_Yes + PF_FAM_TRICK_TYPE_* banner VFX) BEFORE pouring new shots!
        UEdGraphNode* AftAV = WireNotifyAV(G, GMClass, SetOkT, TEXT("AcceptRule"),
                                           GetVarPin(G, TEXT("ActiveFamTrickA"), 6420, 140),
                                           GetVarPin(G, TEXT("ActiveFamTrickB"), 6420, 200), 6480, -40);

        UK2Node_CallFunction* HoldGt0A = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 6920, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("CheerHoldSeconds"), 6740, 120), HoldGt0A->FindPin(TEXT("A")));
        HoldGt0A->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_IfThenElse* BrHoldA = DGRBP::AddBranch(G, 7080, -40);
        DGRBP::Exec(AftAV, BrHoldA, TEXT("then_0"));
        DGRBP::Connect(HoldGt0A->GetReturnValuePin(), BrHoldA->GetConditionPin());

        UK2Node_Self* SelfAcc = DGRBP::SpawnNode<UK2Node_Self>(G, 7200, -220);
        SelfAcc->AllocateDefaultPins();
        UK2Node_CallFunction* TmrAcc = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 7300, -140);
        DGRBP::Connect(SelfAcc->FindPin(UEdGraphSchema_K2::PN_Self), TmrAcc->FindPin(TEXT("Object")));
        TmrAcc->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("CompleteAcceptSuggestedRule");
        TmrAcc->FindPin(TEXT("Time"))->DefaultValue = TEXT("2.20");
        TmrAcc->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrHoldA, TmrAcc, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallRed = DGRBP::AddSelfCall(G, TEXT("RunReduceAlcoholAndNextTurn"), 7300, 80);
        DGRBP::Exec(BrHoldA, CallRed, UEdGraphSchema_K2::PN_Else);

        UK2Node_FunctionResult* Res = AddResult(G, 7740, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        DGRBP::Exec(TmrAcc, Res);
        DGRBP::Exec(CallRed, Res);
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 7560, 160), OutOk);
    }

    // -------------------------------------------------------------------------
    // 17. RunPostCheerPhases() : BustCheck(8) -> DrawCard(9) -> SuggestChangeRules(10) -> ReduceAlcohol(11)
    //     Deferred until Cheer + Drink animation completes in live play (snap12 Item 1)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RunPostCheerPhases"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cnt"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Roll"), FloatT, TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DopIdx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DopCardID"), IntT, TEXT("101"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EmptyC"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EmptyS"), BoolArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EmptyR"), IntArrT, TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PBust"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_FBust"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Mult"), FloatT, TEXT("1.0"));

        // --- BustCheck(8) (Strict SPEC.md §5.2 order: 0014 Final Verdict -> BustBoth -> BustBartender -> BustPlayer -> Both Alive) ---
        const int32 YB = -1400;
        UK2Node_VariableSet* SetPh8 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 200, YB, TEXT("8"));
        UK2Node_CallFunction* CallMultP = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 360, YB);
        UK2Node_VariableSet* CacheMP = SetLocVal(G, TEXT("L_Mult"), CallMultP->FindPin(TEXT("Mult")), 560, YB);
        UK2Node_CallFunction* CallEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 760, YB);
        DGRBP::Exec(Entry, SetPh8);
        DGRBP::Exec(SetPh8, CallMultP);
        DGRBP::Exec(CallMultP, CacheMP);
        DGRBP::Exec(CacheMP, CallEM);

        // Reaching or exceeding max alcohol busts immediately for both Player and Femme (Item 7)
        UEdGraphPin* PB = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 840, YB + 160),
                                  CallEM->FindPin(TEXT("MaxAlc")), 1020, YB + 160);
        UEdGraphPin* FB = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("FamCurrentAlcohol"), 840, YB + 280),
                                  GetVarPin(G, TEXT("FamAlcoholMax"), 840, YB + 340), 1020, YB + 300);
        UK2Node_VariableSet* SetPB = SetLocVal(G, TEXT("L_PBust"), PB, 1280, YB);
        UK2Node_VariableSet* SetFB = SetLocVal(G, TEXT("L_FBust"), FB, 1480, YB);
        DGRBP::Exec(CallEM, SetPB); DGRBP::Exec(SetPB, SetFB);

        // STEP 1 (STRICTLY BEFORE BustBoth!): 0014 Final Verdict (OverkillOnlyFinish) rollback
        UK2Node_CallFunction* Has14 = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 1720, YB);
        Has14->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("14");
        DGRBP::Exec(SetFB, Has14);

        UEdGraphPin* OKNeed = MathBin(G, TEXT("Add_IntInt"), GetVarPin(G, TEXT("FamAlcoholMax"), 1920, YB + 160), nullptr, 2080, YB + 160, TEXT("10"));
        UEdGraphPin* NotOK = MathBin(G, TEXT("Less_IntInt"), GetVarPin(G, TEXT("FamCurrentAlcohol"), 1920, YB + 240), OKNeed, 2240, YB + 200);
        UEdGraphPin* Do14 = MathBin(G, TEXT("BooleanAND"),
            MathBin(G, TEXT("BooleanAND"), GetLocPin(G, TEXT("L_FBust"), 2080, YB + 100), Has14->FindPin(TEXT("bActive")), 2240, YB + 100),
            NotOK, 2400, YB + 140);
        UK2Node_IfThenElse* Br14 = DGRBP::AddBranch(G, 2560, YB);
        DGRBP::Exec(Has14, Br14);
        DGRBP::Connect(Do14, Br14->GetConditionPin());

        // 0014 Rollback: FamCurrentAlcohol = Max(0, FamAlcoholMax - 6), bFinalVerdictRollbackTriggered = true, L_FBust = false
        UEdGraphPin* RollAlc = MathMaxInt(G, MathBin(G, TEXT("Subtract_IntInt"), GetVarPin(G, TEXT("FamAlcoholMax"), 2760, YB + 120), nullptr, 2920, YB + 120, TEXT("6")), 0, 3080, YB + 120);
        UK2Node_VariableSet* SetRoll = SetVarVal(G, TEXT("FamCurrentAlcohol"), RollAlc, 3260, YB - 80);
        UK2Node_VariableSet* SetFVFlag = SetVarVal(G, TEXT("bFinalVerdictRollbackTriggered"), nullptr, 3500, YB - 80, TEXT("true"));
        UK2Node_VariableSet* ClrFB = SetLocVal(G, TEXT("L_FBust"), nullptr, 3740, YB - 80, TEXT("false"));
        DGRBP::Exec(Br14, SetRoll, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRoll, SetFVFlag); DGRBP::Exec(SetFVFlag, ClrFB);

        // STEP 2: BustBoth (L_PBust && L_FBust) -> draw, reset both to 0, preserve Cool Off penalty (snap12 Item 3), clear tricks, delayed board refill
        UK2Node_IfThenElse* BrBoth = DGRBP::AddBranch(G, 4040, YB);
        DGRBP::Exec(ClrFB, BrBoth);
        DGRBP::Exec(Br14, BrBoth, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(MathBin(G, TEXT("BooleanAND"), GetLocPin(G, TEXT("L_PBust"), 3820, YB + 140),
                               GetLocPin(G, TEXT("L_FBust"), 3820, YB + 200), 3980, YB + 160), BrBoth->GetConditionPin());

        {
            const int32 YD = YB - 340;
            UK2Node_VariableSet* D1 = SetVarVal(G, TEXT("PlayerCurrentAlcohol"), nullptr, 4280, YD, TEXT("0"));
            UK2Node_VariableSet* D2 = SetVarVal(G, TEXT("FamCurrentAlcohol"), nullptr, 4480, YD, TEXT("0"));
            UK2Node_CallFunction* DClrP = DGRBP::AddSelfCall(G, TEXT("SSOT_ClearRoundAlcPenalty"), 4580, YD);
            UK2Node_CallFunction* D3 = DGRBP::AddSelfCall(G, TEXT("SSOT_SetPenalties"), 4760, YD);
            D3->FindPin(TEXT("Penalty"))->DefaultValue = TEXT("0");
            D3->FindPin(TEXT("IcepickCount"))->DefaultValue = TEXT("0");
            D3->FindPin(TEXT("bIronWillBlocked"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* DSync = DGRBP::AddSelfCall(G, TEXT("SSOT_SyncIntox"), 4980, YD);
            DSync->FindPin(TEXT("CurrentAlcohol"))->DefaultValue = TEXT("0");
            DGRBP::Connect(CallEM->FindPin(TEXT("MaxAlc")), DSync->FindPin(TEXT("AlcoholMax")));
            DSync->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* D6 = SetVarVal(G, TEXT("ActiveFamTrickA"), nullptr, 5280, YD, TEXT("0"));
            UK2Node_VariableSet* D7 = SetVarVal(G, TEXT("ActiveFamTrickB"), nullptr, 5480, YD, TEXT("0"));
            UK2Node_VariableSet* D8 = SetVarVal(G, TEXT("FamRuleGauge"), nullptr, 5680, YD, TEXT("0"));
            UK2Node_VariableSet* D9 = SetVarVal(G, TEXT("FamRuleGaugeOverflow"), nullptr, 5880, YD, TEXT("0"));
            UK2Node_VariableSet* D10 = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 6080, YD, TEXT("1"));
            UK2Node_CallFunction* CleanD = DGRBP::AddSelfCall(G, TEXT("CleanupRoundVisuals"), 6320, YD);
            UK2Node_CallFunction* ValGMD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6520, YD + 120);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 6360, YD + 120), ValGMD->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGMD = DGRBP::AddBranch(G, 6700, YD);
            DGRBP::Connect(ValGMD->GetReturnValuePin(), BrGMD->GetConditionPin());
            UK2Node_CallFunction* CallDrawGM = DGRBP::AddCall(G, GMClass, TEXT("HandleBustBothDraw"), 6940, YD - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 6780, YD + 100), CallDrawGM->FindPin(UEdGraphSchema_K2::PN_Self));
            UEdGraphNode* AftDrawAV = WireNotifyAV(G, GMClass, CallDrawGM, TEXT("RoundDraw"), nullptr, nullptr, 7120, YD - 220);

            // Bug #5: Enter BattlePhase = 13 (DrawOffer) so Femme stays in drunk Idle_A_03 and presents
            // "Продолжить позже" / "Начать заново" choice hands instead of auto-restarting after 2.0s!
            UK2Node_VariableSet* SetPh13 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 7420, YD, TEXT("13"));
            UK2Node_CallFunction* Bump13 = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 7660, YD);
            UK2Node_CallFunction* ValGMS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7660, YD + 120);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 7520, YD + 120), ValGMS->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGMS = DGRBP::AddBranch(G, 7880, YD);
            DGRBP::Connect(ValGMS->GetReturnValuePin(), BrGMS->GetConditionPin());
            UK2Node_CallFunction* SyncDrawHUD = DGRBP::AddCall(G, GMClass, TEXT("SyncActivePlayerHUDState"), 8100, YD - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 7940, YD + 100), SyncDrawHUD->FindPin(UEdGraphSchema_K2::PN_Self));

            DGRBP::Exec(BrBoth, D1, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(D1, D2); DGRBP::Exec(D2, DClrP); DGRBP::Exec(DClrP, D3); DGRBP::Exec(D3, DSync); DGRBP::Exec(DSync, D6);
            DGRBP::Exec(D6, D7); DGRBP::Exec(D7, D8); DGRBP::Exec(D8, D9);
            DGRBP::Exec(D9, D10); DGRBP::Exec(D10, CleanD); DGRBP::Exec(CleanD, SetPh13);
            DGRBP::Exec(SetPh13, Bump13); DGRBP::Exec(Bump13, BrGMD);
            DGRBP::Exec(BrGMD, CallDrawGM, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(AftDrawAV, BrGMS, TEXT("then_0"));
            DGRBP::Exec(BrGMD, BrGMS, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrGMS, SyncDrawHUD, UEdGraphSchema_K2::PN_Then);
        }

        // STEP 3: BustBartender (L_FBust, already survived 0014 check) -> Victory!
        UK2Node_IfThenElse* BrFamB = DGRBP::AddBranch(G, 4340, YB + 120);
        DGRBP::Exec(BrBoth, BrFamB, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_FBust"), 4140, YB + 240), BrFamB->GetConditionPin());

        {
            const int32 YV = YB + 360;
            UK2Node_CallFunction* CallRew = DGRBP::AddCall(G, MathClass, TEXT("CalcVictoryCoinReward"), 4600, YV);
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 4380, YV + 100), CallRew->FindPin(TEXT("PlayerCurrentAlcohol")));
            DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 4380, YV + 160), CallRew->FindPin(TEXT("FamCurrentAlcohol")));
            DGRBP::Connect(GetVarPin(G, TEXT("FamAlcoholMax"), 4380, YV + 220), CallRew->FindPin(TEXT("FamAlcoholMax")));
            CallRew->FindPin(TEXT("bPlayerIsBust"))->DefaultValue = TEXT("false");
            DGRBP::Connect(GetLocPin(G, TEXT("L_Mult"), 4380, YV + 280), CallRew->FindPin(TEXT("CoinMult1")));
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerCoinMultSoul"), 4380, YV + 340), CallRew->FindPin(TEXT("CoinMult2")));
            DGRBP::Exec(BrFamB, CallRew, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* V2 = SetVarVal(G, TEXT("LastVictoryReward"), CallRew->FindPin(TEXT("Reward")), 5200, YV);
            UK2Node_VariableSet* V3 = SetVarVal(G, TEXT("bLastIsOverkill"), CallRew->FindPin(TEXT("bIsFamOverkill")), 5460, YV);
            // Clear ONLY round-scoped penalty (0017 Femme's Blessing); preserve Cool Off run penalty (Bug #7)
            UK2Node_CallFunction* VClrP = DGRBP::AddSelfCall(G, TEXT("SSOT_ClearRoundAlcPenalty"), 5620, YV);
            UK2Node_CallFunction* V4 = DGRBP::AddSelfCall(G, TEXT("SSOT_SetPenalties"), 5800, YV);
            V4->FindPin(TEXT("Penalty"))->DefaultValue = TEXT("0");
            V4->FindPin(TEXT("IcepickCount"))->DefaultValue = TEXT("0");
            V4->FindPin(TEXT("bIronWillBlocked"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* VSync = DGRBP::AddSelfCall(G, TEXT("SSOT_SyncIntox"), 6040, YV);
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 5880, YV + 120), VSync->FindPin(TEXT("CurrentAlcohol")));
            DGRBP::Connect(CallEM->FindPin(TEXT("MaxAlc")), VSync->FindPin(TEXT("AlcoholMax")));
            VSync->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* V7 = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 6360, YV, TEXT("2"));
            UK2Node_VariableSet* V8 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 6600, YV, TEXT("12"));
            DGRBP::Exec(CallRew, V2); DGRBP::Exec(V2, V3); DGRBP::Exec(V3, VClrP); DGRBP::Exec(VClrP, V4);
            DGRBP::Exec(V4, VSync); DGRBP::Exec(VSync, V7); DGRBP::Exec(V7, V8);

            // Unlock Astarquila (120) if won with Pukey Kiss (0009)
            UK2Node_IfThenElse* BrAst = DGRBP::AddBranch(G, 7420, YV);
            DGRBP::Exec(V8, BrAst);
            DGRBP::Connect(GetVarPin(G, TEXT("bPukeyKissActive"), 7220, YV + 140), BrAst->GetConditionPin());

            UK2Node_VariableSet* SetAstF = SetVarVal(G, TEXT("bAstarquilaUnlocked"), nullptr, 7660, YV - 40, TEXT("true"));
            UK2Node_CallFunction* CallUnl = DGRBP::AddCall(G, DeckClass, TEXT("UnlockDrink"), 7900, YV - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 7720, YV + 100), CallUnl->FindPin(UEdGraphSchema_K2::PN_Self));
            CallUnl->FindPin(TEXT("DrinkID"))->DefaultValue = TEXT("120");
            DGRBP::Exec(BrAst, SetAstF, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetAstF, CallUnl);

            UK2Node_CallFunction* CleanV = DGRBP::AddSelfCall(G, TEXT("CleanupRoundVisuals"), 8200, YV);
            UK2Node_CallFunction* BumpV = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 8440, YV);
            DGRBP::Exec(CallUnl, CleanV);
            DGRBP::Exec(BrAst, CleanV, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CleanV, BumpV);

            UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 8680, YV + 140);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 8500, YV + 140), ValGM->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, 8860, YV);
            DGRBP::Exec(BumpV, BrGM);
            DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

            UK2Node_CallFunction* CallGMWin = DGRBP::AddCall(G, GMClass, TEXT("HandleBattleRoundEnded"), 9120, YV - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 8940, YV + 120), CallGMWin->FindPin(UEdGraphSchema_K2::PN_Self));
            CallGMWin->FindPin(TEXT("Outcome"))->DefaultValue = TEXT("2");
            DGRBP::Connect(GetVarPin(G, TEXT("CurrentLevel"), 8940, YV + 200), CallGMWin->FindPin(TEXT("WonLevel")));
            DGRBP::Exec(BrGM, CallGMWin, UEdGraphSchema_K2::PN_Then);
            UEdGraphPin* OKInt = MathSelectInt(G, GetVarPin(G, TEXT("bLastIsOverkill"), 9220, YV + 160), nullptr, nullptr, 9360, YV + 160, TEXT("1"), TEXT("0"));
            WireNotifyAV(G, GMClass, CallGMWin, TEXT("RoundWin"), GetVarPin(G, TEXT("CurrentLevel"), 9220, YV + 100), OKInt, 9460, YV - 40);
        }

        // STEP 4: BustPlayer (L_PBust) vs Both Alive (DrawCard 9 -> Suggest 10 / Reduce 11)
        UK2Node_IfThenElse* BrPB = DGRBP::AddBranch(G, 4600, YB + 820);
        DGRBP::Exec(BrFamB, BrPB, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_PBust"), 4400, YB + 940), BrPB->GetConditionPin());

        UK2Node_VariableSet* SetOutL = SetVarVal(G, TEXT("LastRoundOutcome"), nullptr, 4840, YB + 780, TEXT("3"));
        UK2Node_CallFunction* BustL = DGRBP::AddSelfCall(G, TEXT("SSOT_BustPlayer"), 5120, YB + 780);
        UK2Node_VariableSet* SetPhL = SetVarVal(G, TEXT("BattlePhase"), nullptr, 5400, YB + 780, TEXT("12"));
        UK2Node_CallFunction* CleanL = DGRBP::AddSelfCall(G, TEXT("CleanupRoundVisuals"), 5640, YB + 780);
        UK2Node_CallFunction* BumpL = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 5900, YB + 780);
        DGRBP::Exec(BrPB, SetOutL, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetOutL, BustL); DGRBP::Exec(BustL, SetPhL);
        DGRBP::Exec(SetPhL, CleanL); DGRBP::Exec(CleanL, BumpL);
        WireNotifyAV(G, GMClass, BumpL, TEXT("RoundBustPlayer"), nullptr, nullptr, 6160, YB + 780);

        UK2Node_VariableSet* SetPh9 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 200, 0, TEXT("9"));
        DGRBP::Exec(BrPB, SetPh9, UEdGraphSchema_K2::PN_Else);

        // Branch: PendingPukeyKissReplaceChecks >= 0 ? Wipe ENTIRE hand (including passives!) + give N Checks
        UEdGraphPin* IsPK = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("PendingPukeyKissReplaceChecks"), 400, 140), nullptr, 580, 140, TEXT("0"));
        UK2Node_IfThenElse* BrPK = DGRBP::AddBranch(G, 760, 0);
        DGRBP::Exec(SetPh9, BrPK);
        DGRBP::Connect(IsPK, BrPK->GetConditionPin());

        // True (Pukey Kiss): Wipe SSOT hand via empty arrays, add PendingPukeyKissReplaceChecks copies of Check(1)
        UK2Node_CallFunction* WipeH = DGRBP::AddSelfCall(G, TEXT("SSOT_SetHand"), 1020, -200);
        DGRBP::Connect(GetLocPin(G, TEXT("L_EmptyC"), 860, -320), WipeH->FindPin(TEXT("Cards")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_EmptyS"), 860, -280), WipeH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_EmptyR"), 860, -240), WipeH->FindPin(TEXT("Remain")));
        UK2Node_VariableSet* SetLC = SetLocVal(G, TEXT("L_Cnt"), GetVarPin(G, TEXT("PendingPukeyKissReplaceChecks"), 1580, -100), 1660, -200);
        DGRBP::Exec(BrPK, WipeH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(WipeH, SetLC);

        UK2Node_IfThenElse* BrPKL = DGRBP::AddBranch(G, 1920, -200);
        DGRBP::Exec(SetLC, BrPKL);
        DGRBP::Connect(MathBin(G, TEXT("Greater_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 1740, -40), nullptr, 1860, -40, TEXT("0")), BrPKL->GetConditionPin());

        UK2Node_CallFunction* AddPK = DGRBP::AddSelfCall(G, TEXT("AddCardToHandOrCoins"), 2160, -240);
        AddPK->FindPin(TEXT("SkillID"))->DefaultValue = TEXT("1");
        AddPK->FindPin(TEXT("RemainTurns"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* DecPK = SetLocVal(G, TEXT("L_Cnt"), MathBin(G, TEXT("Subtract_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 2380, -100), nullptr, 2520, -100, TEXT("1")), 2660, -240);
        DGRBP::Exec(BrPKL, AddPK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddPK, DecPK);
        DGRBP::Exec(DecPK, BrPKL);

        // False (Normal draw): draw from PlayerPickedGlass0, PlayerPickedGlass1, PendingBreakthroughChecks, DopingRankLevel
        auto DrawFromGlass = [&](const TCHAR* GlassVar, UEdGraphNode* Prev, FName PPin, int32 X, int32 Y) -> UEdGraphNode* {
            UEdGraphPin* GIdx = GetVarPin(G, GlassVar, X, Y + 140);
            UK2Node_IfThenElse* BrG = DGRBP::AddBranch(G, X + 200, Y);
            DGRBP::Exec(Prev, BrG, PPin);
            DGRBP::Connect(MathBin(G, TEXT("GreaterEqual_IntInt"), GIdx, nullptr, X + 80, Y + 180, TEXT("0")), BrG->GetConditionPin());

            UK2Node_CallFunction* C1n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), X + 420, Y - 40);
            C1n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* C2n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), X + 660, Y - 40);
            C2n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("2");
            UK2Node_CallFunction* C3n = DGRBP::AddSelfCall(G, TEXT("CountActiveSkillCopies"), X + 900, Y - 40);
            C3n->FindPin(TEXT("TargetID"))->DefaultValue = TEXT("3");
            UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), X + 960, Y + 120);
            UK2Node_VariableSet* CacheR = SetLocVal(G, TEXT("L_Roll"), Rnd->GetReturnValuePin(), X + 1140, Y - 40);
            UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("SSOT_GetHand"), X + 1300, Y - 40);

            UEdGraphPin* DID = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 1140, Y + 120), GIdx, X + 1300, Y + 120);
            UK2Node_CallFunction* DrawD = DGRBP::AddCall(G, DeckClass, TEXT("DrawCardForDrink"), X + 1540, Y - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), X + 1340, Y + 220), DrawD->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DID, DrawD->FindPin(TEXT("DrinkID")));
            DGRBP::Connect(ArrLen(G, GetH->FindPin(TEXT("Cards")), X + 1440, Y + 280), DrawD->FindPin(TEXT("CurrentHandCount")));
            DGRBP::Connect(GetVarPin(G, TEXT("PlayerHandLimit"), X + 1340, Y + 340), DrawD->FindPin(TEXT("HandLimit")));
            DGRBP::Connect(C1n->FindPin(TEXT("Copies")), DrawD->FindPin(TEXT("Copies1")));
            DGRBP::Connect(C2n->FindPin(TEXT("Copies")), DrawD->FindPin(TEXT("Copies2")));
            DGRBP::Connect(C3n->FindPin(TEXT("Copies")), DrawD->FindPin(TEXT("Copies3")));
            DGRBP::Connect(GetLocPin(G, TEXT("L_Roll"), X + 1340, Y + 400), DrawD->FindPin(TEXT("Roll01")));

            UK2Node_CallFunction* AddOrC = DGRBP::AddSelfCall(G, TEXT("AddCardToHandOrCoins"), X + 1880, Y - 40);
            DGRBP::Connect(DrawD->FindPin(TEXT("DrawnSkillID")), AddOrC->FindPin(TEXT("SkillID")));
            AddOrC->FindPin(TEXT("RemainTurns"))->DefaultValue = TEXT("0");

            DGRBP::Exec(BrG, C1n, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(C1n, C2n); DGRBP::Exec(C2n, C3n); DGRBP::Exec(C3n, CacheR);
            DGRBP::Exec(CacheR, GetH); DGRBP::Exec(GetH, DrawD); DGRBP::Exec(DrawD, AddOrC);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 2100, Y);
            DGRBP::Exec(AddOrC, Merge);
            DGRBP::Exec(BrG, Merge, UEdGraphSchema_K2::PN_Else);
            return Merge;
        };

        UK2Node_ExecutionSequence* AfterG0 = Cast<UK2Node_ExecutionSequence>(DrawFromGlass(TEXT("PlayerPickedGlass0"), BrPK, UEdGraphSchema_K2::PN_Else, 1000, 200));
        UK2Node_ExecutionSequence* AfterG1 = Cast<UK2Node_ExecutionSequence>(DrawFromGlass(TEXT("PlayerPickedGlass1"), AfterG0, SeqPin0(AfterG0), 3200, 200));

        // Breakthrough bonus Checks
        UK2Node_VariableSet* SetBC = SetLocVal(G, TEXT("L_Cnt"), GetVarPin(G, TEXT("PendingBreakthroughChecks"), 5400, 320), 5440, 200);
        DGRBP::Exec(AfterG1, SetBC, SeqPin0(AfterG1));
        UK2Node_IfThenElse* BrBL = DGRBP::AddBranch(G, 5700, 200);
        DGRBP::Exec(SetBC, BrBL);
        DGRBP::Connect(MathBin(G, TEXT("Greater_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 5520, 380), nullptr, 5640, 380, TEXT("0")), BrBL->GetConditionPin());
        UK2Node_CallFunction* AddB = DGRBP::AddSelfCall(G, TEXT("AddCardToHandOrCoins"), 5940, 160);
        AddB->FindPin(TEXT("SkillID"))->DefaultValue = TEXT("1");
        AddB->FindPin(TEXT("RemainTurns"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* DecB = SetLocVal(G, TEXT("L_Cnt"), MathBin(G, TEXT("Subtract_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 6160, 280), nullptr, 6300, 280, TEXT("1")), 6440, 160);
        DGRBP::Exec(BrBL, AddB, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddB, DecB); DGRBP::Exec(DecB, BrBL);

        // Stacked Doping passive cards (iterate every entry in PendingDopingCardIDs, grant LastPlayerDrinkCount cards each)
        UK2Node_VariableSet* InitDopI = SetLocVal(G, TEXT("L_DopIdx"), nullptr, 5700, 620, TEXT("0"));
        DGRBP::Exec(BrBL, InitDopI, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* DopLen = ArrLen(G, GetVarPin(G, TEXT("PendingDopingCardIDs"), 5860, 740), 6020, 740);
        UK2Node_IfThenElse* BrDopOuter = DGRBP::AddBranch(G, 6220, 620);
        DGRBP::Exec(InitDopI, BrDopOuter);
        DGRBP::Connect(MathBin(G, TEXT("Less_IntInt"), GetLocPin(G, TEXT("L_DopIdx"), 6020, 820), DopLen, 6160, 780), BrDopOuter->GetConditionPin());

        UEdGraphPin* CurDopID = ArrGet(G, GetVarPin(G, TEXT("PendingDopingCardIDs"), 6380, 760), GetLocPin(G, TEXT("L_DopIdx"), 6380, 820), 6540, 760);
        UK2Node_VariableSet* CacheDopID = SetLocVal(G, TEXT("L_DopCardID"), CurDopID, 6460, 580);
        UK2Node_VariableSet* SetDC = SetLocVal(G, TEXT("L_Cnt"), GetVarPin(G, TEXT("LastPlayerDrinkCount"), 6680, 740), 6700, 580);
        DGRBP::Exec(BrDopOuter, CacheDopID, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheDopID, SetDC);

        UK2Node_IfThenElse* BrDL = DGRBP::AddBranch(G, 6940, 580);
        DGRBP::Exec(SetDC, BrDL);
        DGRBP::Connect(MathBin(G, TEXT("Greater_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 6780, 820), nullptr, 6900, 820, TEXT("0")), BrDL->GetConditionPin());
        // RemainTurns=3 before end-of-turn ReduceAlcohol decrements it to 2 for full 2-turn duration
        UK2Node_CallFunction* AddD = DGRBP::AddSelfCall(G, TEXT("AddCardToHandOrCoins"), 7180, 520);
        DGRBP::Connect(GetLocPin(G, TEXT("L_DopCardID"), 7020, 720), AddD->FindPin(TEXT("SkillID")));
        AddD->FindPin(TEXT("RemainTurns"))->DefaultValue = TEXT("3");
        UK2Node_VariableSet* DecD = SetLocVal(G, TEXT("L_Cnt"), MathBin(G, TEXT("Subtract_IntInt"), GetLocPin(G, TEXT("L_Cnt"), 7400, 680), nullptr, 7540, 680, TEXT("1")), 7640, 520);
        DGRBP::Exec(BrDL, AddD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddD, DecD); DGRBP::Exec(DecD, BrDL);

        UK2Node_VariableSet* IncDopI = SetLocVal(G, TEXT("L_DopIdx"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_DopIdx"), 7020, 900), nullptr, 7180, 900, TEXT("1")), 7200, 740);
        DGRBP::Exec(BrDL, IncDopI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncDopI, BrDopOuter);

        // Merge into SuggestChangeRules(10) check: FamRuleGauge >= 3 ?
        UK2Node_IfThenElse* BrGauge = DGRBP::AddBranch(G, 7900, 200);
        DGRBP::Exec(BrPKL, BrGauge, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrDopOuter, BrGauge, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("FamRuleGauge"), 7260, 320), nullptr, 7420, 320, TEXT("3")), BrGauge->GetConditionPin());

        // True: ConsumeFamRuleGaugeTrigger + SuggestFemmeRule + pause in BattlePhase=10
        UK2Node_CallFunction* CallCon = DGRBP::AddCall(G, MathClass, TEXT("ConsumeFamRuleGaugeTrigger"), 7740, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("FamRuleGaugeOverflow"), 7540, 260), CallCon->FindPin(TEXT("CurrentOverflow")));
        UK2Node_VariableSet* SetNG = SetVarVal(G, TEXT("FamRuleGauge"), CallCon->FindPin(TEXT("NewGauge")), 8040, 120);
        UK2Node_VariableSet* SetNO = SetVarVal(G, TEXT("FamRuleGaugeOverflow"), CallCon->FindPin(TEXT("NewOverflow")), 8260, 120);
        UK2Node_CallFunction* CallSug = DGRBP::AddCall(G, DeckClass, TEXT("SuggestFemmeRule"), 8520, 120);
        DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), 8340, 280), CallSug->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("CurrentLevel"), 8340, 340), CallSug->FindPin(TEXT("Level")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 8340, 400), CallSug->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamAlcoholMax"), 8340, 460), CallSug->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickA"), 8340, 520), CallSug->FindPin(TEXT("ExcludeA")));
        DGRBP::Connect(GetVarPin(G, TEXT("ActiveFamTrickB"), 8340, 580), CallSug->FindPin(TEXT("ExcludeB")));

        UK2Node_VariableSet* SetSA = SetVarVal(G, TEXT("SuggestedFamTrickA"), CallSug->FindPin(TEXT("OutTrickA")), 8840, 120);
        UK2Node_VariableSet* SetSB = SetVarVal(G, TEXT("SuggestedFamTrickB"), CallSug->FindPin(TEXT("OutTrickB")), 9060, 120);
        UK2Node_VariableSet* SetSC = SetVarVal(G, TEXT("SuggestedBaseChangeCost"), CallSug->FindPin(TEXT("OutBaseChangeCost")), 9280, 120);
        UK2Node_VariableSet* SetPh10 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 9500, 120, TEXT("10"));
        UK2Node_CallFunction* Bump = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 9740, 120);

        DGRBP::Exec(BrGauge, CallCon, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallCon, SetNG); DGRBP::Exec(SetNG, SetNO); DGRBP::Exec(SetNO, CallSug);
        DGRBP::Exec(CallSug, SetSA); DGRBP::Exec(SetSA, SetSB); DGRBP::Exec(SetSB, SetSC);
        DGRBP::Exec(SetSC, SetPh10); DGRBP::Exec(SetPh10, Bump);
        WireNotifyAV(G, GMClass, Bump, TEXT("SuggestRule"),
                     GetVarPin(G, TEXT("SuggestedFamTrickA"), 9840, 260),
                     GetVarPin(G, TEXT("SuggestedFamTrickB"), 9840, 320), 10020, 120);

        // False: skip directly to RunReduceAlcoholAndNextTurn
        UK2Node_CallFunction* CallRed = DGRBP::AddSelfCall(G, TEXT("RunReduceAlcoholAndNextTurn"), 7760, 440);
        DGRBP::Exec(BrGauge, CallRed, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 18. RunBartenderSelectAndCheer() : SelectGlassBartender(6) -> Cheer(7) -> BustCheck(8)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RunBartenderSelectAndCheer"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_R50"), FloatT, TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RFall"), FloatT, TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_P0Ex"), IntT, TEXT("-1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_P1Ex"), IntT, TEXT("-1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PRaw"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_FRaw"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Mult"), FloatT, TEXT("1.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DL"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_HI"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PBust"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_FBust"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Triggered17"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BrokenIdx"), IntT, TEXT("-1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_OldBaseAlc"), IntT, TEXT("15"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_OldBaseHLim"), IntT, TEXT("2"));

        UK2Node_VariableSet* SetPh6 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 200, 0, TEXT("6"));
        UK2Node_VariableSet* ClrFV = SetVarVal(G, TEXT("bFinalVerdictRollbackTriggered"), nullptr, 380, 0, TEXT("false"));
        DGRBP::Exec(Entry, SetPh6);
        DGRBP::Exec(SetPh6, ClrFV);

        // Find broken glass index (if any from 0006 Breakthrough) so Bartender AI excludes it
        UEdGraphPin* Br0 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassBroken"), 380, 140), nullptr, 540, 140, TEXT("0"));
        UEdGraphPin* Br1 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassBroken"), 380, 200), nullptr, 540, 200, TEXT("1"));
        UEdGraphPin* Br2 = ArrGet(G, GetVarPin(G, TEXT("BoardGlassBroken"), 380, 260), nullptr, 540, 260, TEXT("2"));
        UEdGraphPin* BIdx2 = MathSelectInt(G, Br2, nullptr, nullptr, 720, 260, TEXT("2"), TEXT("-1"));
        UEdGraphPin* BIdx1 = MathSelectInt(G, Br1, nullptr, BIdx2, 900, 200, TEXT("1"), nullptr);
        UEdGraphPin* BIdx0 = MathSelectInt(G, Br0, nullptr, BIdx1, 1080, 140, TEXT("0"), nullptr);
        UK2Node_VariableSet* SetBrk = SetLocVal(G, TEXT("L_BrokenIdx"), BIdx0, 1260, 0);

        // Excluded indices for AI: if Breakthrough, exclude L_BrokenIdx; else exclude PlayerPickedGlass0/1
        UEdGraphPin* Ex0 = MathSelectInt(G, GetVarPin(G, TEXT("bBreakthroughActive"), 1440, 120),
                                         GetLocPin(G, TEXT("L_BrokenIdx"), 1440, 180),
                                         GetVarPin(G, TEXT("PlayerPickedGlass0"), 1440, 240), 1640, 160);
        UK2Node_VariableSet* SetEx0 = SetLocVal(G, TEXT("L_P0Ex"), Ex0, 1840, 0);
        UK2Node_VariableSet* SetEx1 = SetLocVal(G, TEXT("L_P1Ex"), GetVarPin(G, TEXT("PlayerPickedGlass1"), 1840, 140), 2040, 0);

        UK2Node_CallFunction* Rnd1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 2220, 120);
        UK2Node_VariableSet* SetR50 = SetLocVal(G, TEXT("L_R50"), Rnd1->GetReturnValuePin(), 2400, 0);
        UK2Node_CallFunction* Rnd2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 2580, 120);
        UK2Node_VariableSet* SetRF = SetLocVal(G, TEXT("L_RFall"), Rnd2->GetReturnValuePin(), 2760, 0);

        DGRBP::Exec(ClrFV, SetBrk); DGRBP::Exec(SetBrk, SetEx0); DGRBP::Exec(SetEx0, SetEx1);
        DGRBP::Exec(SetEx1, SetR50); DGRBP::Exec(SetR50, SetRF);

        // Call SelectGlassBartenderAI
        UK2Node_CallFunction* CallAI = DGRBP::AddCall(G, MathClass, TEXT("SelectGlassBartenderAI"), 3040, 0);
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 2760, 260), nullptr, 2900, 260, TEXT("0")), CallAI->FindPin(TEXT("Alc0")));
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 2760, 320), nullptr, 2900, 320, TEXT("1")), CallAI->FindPin(TEXT("Alc1")));
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), 2760, 380), nullptr, 2900, 380, TEXT("2")), CallAI->FindPin(TEXT("Alc2")));
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 2760, 440), nullptr, 2900, 440, TEXT("0")), CallAI->FindPin(TEXT("bOpen0")));
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 2760, 500), nullptr, 2900, 500, TEXT("1")), CallAI->FindPin(TEXT("bOpen1")));
        DGRBP::Connect(ArrGet(G, GetVarPin(G, TEXT("BoardGlassOpened"), 2760, 560), nullptr, 2900, 560, TEXT("2")), CallAI->FindPin(TEXT("bOpen2")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_P0Ex"), 2860, 620), CallAI->FindPin(TEXT("PlayerPickedIdx0")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_P1Ex"), 2860, 680), CallAI->FindPin(TEXT("PlayerPickedIdx1")));
        DGRBP::Connect(GetVarPin(G, TEXT("BartenderPlacedIdx"), 2860, 740), CallAI->FindPin(TEXT("BartenderPlacedIdx")));
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 2860, 800), CallAI->FindPin(TEXT("PlayerCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 2860, 860), CallAI->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamAlcoholMax"), 2860, 920), CallAI->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_R50"), 2860, 980), CallAI->FindPin(TEXT("Roll50")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_RFall"), 2860, 1040), CallAI->FindPin(TEXT("RollFallback")));
        DGRBP::Exec(SetRF, CallAI);

        UK2Node_VariableSet* SetF0 = SetVarVal(G, TEXT("FamPickedGlass0"), CallAI->FindPin(TEXT("SelectedIndex")), 3380, 0);
        UK2Node_VariableSet* SetF1 = SetVarVal(G, TEXT("FamPickedGlass1"), nullptr, 3600, 0, TEXT("-1"));
        DGRBP::Exec(CallAI, SetF0); DGRBP::Exec(SetF0, SetF1);

        // If bMadnessBellProc: pick 2nd glass for Fam (remaining index != L_P0Ex && != L_P1Ex && != FamPickedGlass0)
        UK2Node_IfThenElse* BrBell = DGRBP::AddBranch(G, 3840, 0);
        DGRBP::Exec(SetF1, BrBell);
        DGRBP::Connect(GetVarPin(G, TEXT("bMadnessBellProc"), 3660, 140), BrBell->GetConditionPin());

        auto IsAvail = [&](int32 Idx, int32 X, int32 Y) {
            FString S = FString::FromInt(Idx);
            UEdGraphPin* N0 = MathBin(G, TEXT("NotEqual_IntInt"), GetLocPin(G, TEXT("L_P0Ex"), X, Y), nullptr, X + 160, Y, *S);
            UEdGraphPin* N1 = MathBin(G, TEXT("NotEqual_IntInt"), GetLocPin(G, TEXT("L_P1Ex"), X, Y + 60), nullptr, X + 160, Y + 60, *S);
            UEdGraphPin* NF = MathBin(G, TEXT("NotEqual_IntInt"), GetVarPin(G, TEXT("FamPickedGlass0"), X, Y + 120), nullptr, X + 160, Y + 120, *S);
            return MathBin(G, TEXT("BooleanAND"), MathBin(G, TEXT("BooleanAND"), N0, N1, X + 340, Y + 30), NF, X + 500, Y + 60);
        };
        UEdGraphPin* Av2 = MathSelectInt(G, IsAvail(2, 4040, 380), nullptr, nullptr, 4660, 440, TEXT("2"), TEXT("-1"));
        UEdGraphPin* Av1 = MathSelectInt(G, IsAvail(1, 4040, 200), nullptr, Av2, 4840, 280, TEXT("1"), nullptr);
        UEdGraphPin* Av0 = MathSelectInt(G, IsAvail(0, 4040, 20), nullptr, Av1, 5020, 120, TEXT("0"), nullptr);
        UK2Node_VariableSet* SetF1Bell = SetVarVal(G, TEXT("FamPickedGlass1"), Av0, 5220, -40);
        DGRBP::Exec(BrBell, SetF1Bell, UEdGraphSchema_K2::PN_Then);

        // --- Cheer(7): compute per-glass deltas + trigger safe VFX ---
        UK2Node_VariableSet* SetPh7 = SetVarVal(G, TEXT("BattlePhase"), nullptr, 5480, 0, TEXT("7"));
        DGRBP::Exec(SetF1Bell, SetPh7);
        DGRBP::Exec(BrBell, SetPh7, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* CallMult = DGRBP::AddSelfCall(G, TEXT("GetActiveCoinAndCostMult"), 5720, 0);
        DGRBP::Exec(SetPh7, CallMult);

        UK2Node_VariableSet* CacheM = SetLocVal(G, TEXT("L_Mult"), CallMult->FindPin(TEXT("Mult")), 5980, 0);
        UK2Node_CallFunction* CallPass = DGRBP::AddSelfCall(G, TEXT("SumPassiveOffsets"), 6200, 0);
        UK2Node_VariableSet* CacheDL = SetLocVal(G, TEXT("L_DL"), CallPass->FindPin(TEXT("DemonLiverOffset")), 6460, 0);
        UK2Node_VariableSet* CacheHI = SetLocVal(G, TEXT("L_HI"), CallPass->FindPin(TEXT("HeavyIntoxOffset")), 6680, 0);
        UK2Node_VariableSet* RstPCnt = SetVarVal(G, TEXT("LastPlayerDrinkCount"), nullptr, 6900, 0, TEXT("0"));
        UK2Node_VariableSet* RstFCnt = SetVarVal(G, TEXT("LastFamDrinkCount"), nullptr, 7120, 0, TEXT("0"));
        DGRBP::Exec(CallMult, CacheM); DGRBP::Exec(CacheM, CallPass);
        DGRBP::Exec(CallPass, CacheDL); DGRBP::Exec(CacheDL, CacheHI); DGRBP::Exec(CacheHI, RstPCnt); DGRBP::Exec(RstPCnt, RstFCnt);

        // Helper to accumulate a drunk glass for Player or Fam
        auto AccumGlass = [&](const TCHAR* PickVar, bool bIsPlayer, UEdGraphNode* Prev, FName PPin, int32 X, int32 Y) -> UEdGraphNode* {
            UEdGraphPin* GIdx = GetVarPin(G, PickVar, X, Y + 140);
            UK2Node_IfThenElse* BrG = DGRBP::AddBranch(G, X + 200, Y);
            DGRBP::Exec(Prev, BrG, PPin);
            DGRBP::Connect(MathBin(G, TEXT("GreaterEqual_IntInt"), GIdx, nullptr, X + 80, Y + 180, TEXT("0")), BrG->GetConditionPin());

            UEdGraphPin* DID = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkIDs"), X + 400, Y + 120), GIdx, X + 560, Y + 120);
            UEdGraphPin* Alc = ArrGet(G, GetVarPin(G, TEXT("BoardDrinkAlcohols"), X + 400, Y + 180), GIdx, X + 560, Y + 180);
            UEdGraphPin* GM = ArrGet(G, GetVarPin(G, TEXT("BoardGlassMultipliers"), X + 400, Y + 240), GIdx, X + 560, Y + 240);
            UEdGraphPin* TotM = MathBin(G, TEXT("Multiply_FloatFloat"), GM, GetLocPin(G, TEXT("L_Mult"), X + 560, Y + 300), X + 740, Y + 260);

            UK2Node_CallFunction* CallMeta = DGRBP::AddCall(G, DeckClass, TEXT("GetDrinkMetadata"), X + 700, Y - 40);
            DGRBP::Connect(GetVarPin(G, TEXT("DeckAndRules"), X + 560, Y + 60), CallMeta->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DID, CallMeta->FindPin(TEXT("DrinkID")));
            DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), X + 560, Y + 120), CallMeta->FindPin(TEXT("FamCurrentAlcohol")));
            DGRBP::Exec(BrG, CallMeta, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* CallGD = DGRBP::AddCall(G, MathClass, TEXT("CalcGlassAlcoholDelta"), X + 980, Y - 40);
            DGRBP::Connect(Alc, CallGD->FindPin(TEXT("BaseAlcohol")));
            DGRBP::Connect(TotM, CallGD->FindPin(TEXT("GlassMult")));
            DGRBP::Connect(CallMeta->FindPin(TEXT("bIgnorePerGlassEffects")), CallGD->FindPin(TEXT("bIgnorePerGlassEffects")));
            if (bIsPlayer) {
                DGRBP::Connect(GetLocPin(G, TEXT("L_DL"), X + 740, Y + 360), CallGD->FindPin(TEXT("DemonLiverOffset")));
                DGRBP::Connect(GetLocPin(G, TEXT("L_HI"), X + 740, Y + 420), CallGD->FindPin(TEXT("HeavyIntoxOffset")));
            } else {
                CallGD->FindPin(TEXT("DemonLiverOffset"))->DefaultValue = TEXT("0");
                CallGD->FindPin(TEXT("HeavyIntoxOffset"))->DefaultValue = TEXT("0");
            }
            DGRBP::Exec(CallMeta, CallGD);

            const TCHAR* RawLoc = bIsPlayer ? TEXT("L_PRaw") : TEXT("L_FRaw");
            const TCHAR* CntVar = bIsPlayer ? TEXT("LastPlayerDrinkCount") : TEXT("LastFamDrinkCount");
            UEdGraphPin* NewRaw = MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, RawLoc, X + 1220, Y + 120), CallGD->GetReturnValuePin(), X + 1380, Y + 120);
            UK2Node_VariableSet* SetRaw = SetLocVal(G, RawLoc, NewRaw, X + 1560, Y - 40);
            UEdGraphPin* NewCnt = MathBin(G, TEXT("Add_IntInt"), GetVarPin(G, CntVar, X + 1620, Y + 120), nullptr, X + 1780, Y + 120, TEXT("1"));
            UK2Node_VariableSet* SetCnt = SetVarVal(G, CntVar, NewCnt, X + 1940, Y - 40);
            DGRBP::Exec(CallGD, SetRaw); DGRBP::Exec(SetRaw, SetCnt);

            UEdGraphNode* Tail = SetCnt;
            if (bIsPlayer) {
                // Trigger safe shot VFX if DrinkVFXController && ActiveDrinkerChar are valid
                UK2Node_CallFunction* ValV = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 2160, Y + 120);
                DGRBP::Connect(GetVarPin(G, TEXT("DrinkVFXController"), X + 2000, Y + 120), ValV->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 2160, Y + 200);
                DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), X + 2000, Y + 200), ValCh->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, X + 2360, Y - 40);
                DGRBP::Exec(SetCnt, BrV);
                DGRBP::Connect(MathBin(G, TEXT("BooleanAND"), ValV->GetReturnValuePin(), ValCh->GetReturnValuePin(), X + 2280, Y + 160), BrV->GetConditionPin());

                UK2Node_CallFunction* CallVFX = DGRBP::AddCall(G, VFXClass, TEXT("TriggerDrinkVFX"), X + 2600, Y - 80);
                DGRBP::Connect(GetVarPin(G, TEXT("DrinkVFXController"), X + 2420, Y + 120), CallVFX->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetVarPin(G, TEXT("ActiveDrinkerChar"), X + 2420, Y + 200), CallVFX->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(DID, CallVFX->FindPin(TEXT("DrinkID")));
                DGRBP::Exec(BrV, CallVFX, UEdGraphSchema_K2::PN_Then);

                UK2Node_ExecutionSequence* MV = DGRBP::AddSequence(G, 1, X + 2900, Y - 40);
                DGRBP::Exec(CallVFX, MV);
                DGRBP::Exec(BrV, MV, UEdGraphSchema_K2::PN_Else);
                Tail = MV;
            }

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + (bIsPlayer ? 3100 : 2200), Y);
            DGRBP::Exec(Tail, Merge, bIsPlayer ? SeqPin0(Cast<UK2Node_ExecutionSequence>(Tail)) : UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(BrG, Merge, UEdGraphSchema_K2::PN_Else);
            return Merge;
        };

        UK2Node_ExecutionSequence* AP0 = Cast<UK2Node_ExecutionSequence>(AccumGlass(TEXT("PlayerPickedGlass0"), true, RstFCnt, UEdGraphSchema_K2::PN_Then, 200, 1400));
        UK2Node_ExecutionSequence* AP1 = Cast<UK2Node_ExecutionSequence>(AccumGlass(TEXT("PlayerPickedGlass1"), true, AP0, SeqPin0(AP0), 3400, 1400));
        UK2Node_ExecutionSequence* AF0 = Cast<UK2Node_ExecutionSequence>(AccumGlass(TEXT("FamPickedGlass0"), false, AP1, SeqPin0(AP1), 200, 2100));
        UK2Node_ExecutionSequence* AF1 = Cast<UK2Node_ExecutionSequence>(AccumGlass(TEXT("FamPickedGlass1"), false, AF0, SeqPin0(AF0), 2600, 2100));

        // Stage 3 & 4: CalcTurnAlcoholDeltas + ApplyAlcoholDelta
        const int32 YC = 2800;
        UEdGraphPin* IsFStrong = MathBin(G, TEXT("GreaterEqual_IntInt"), GetLocPin(G, TEXT("L_FRaw"), 60, YC - 120), nullptr, 160, YC - 120, TEXT("4"));
        UK2Node_VariableSet* SetFStrong = SetVarVal(G, TEXT("bLastFamDrinkStrong"), IsFStrong, 200, YC - 180);
        UK2Node_CallFunction* HasDec = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 200, YC);
        HasDec->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("13");
        DGRBP::Exec(AF1, SetFStrong, SeqPin0(AF1));
        DGRBP::Exec(SetFStrong, HasDec);

        UK2Node_CallFunction* CallTurn = DGRBP::AddCall(G, MathClass, TEXT("CalcTurnAlcoholDeltas"), 480, YC);
        DGRBP::Connect(GetLocPin(G, TEXT("L_PRaw"), 260, YC + 140), CallTurn->FindPin(TEXT("PlayerRawTotal")));
        DGRBP::Connect(GetLocPin(G, TEXT("L_FRaw"), 260, YC + 200), CallTurn->FindPin(TEXT("FamRawTotal")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 260, YC + 260), CallTurn->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("bTwoHandsHalfProc"), 260, YC + 320), CallTurn->FindPin(TEXT("bTwoHandsHalfProc")));
        DGRBP::Connect(GetVarPin(G, TEXT("bPukeyKissActive"), 260, YC + 380), CallTurn->FindPin(TEXT("bPukeyKissActive")));
        DGRBP::Connect(HasDec->FindPin(TEXT("bActive")), CallTurn->FindPin(TEXT("bDemonDecreeActive")));
        DGRBP::Exec(HasDec, CallTurn);

        UK2Node_VariableSet* SetLPD = SetVarVal(G, TEXT("LastPlayerDelta"), CallTurn->FindPin(TEXT("OutPlayerDelta")), 820, YC);
        UK2Node_VariableSet* SetLFD = SetVarVal(G, TEXT("LastFamDelta"), CallTurn->FindPin(TEXT("OutFamDelta")), 1040, YC);
        DGRBP::Exec(CallTurn, SetLPD); DGRBP::Exec(SetLPD, SetLFD);

        UK2Node_CallFunction* AppP = DGRBP::AddCall(G, MathClass, TEXT("ApplyAlcoholDelta"), 1280, YC);
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 1100, YC + 140), AppP->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("LastPlayerDelta"), 1100, YC + 200), AppP->FindPin(TEXT("Delta")));
        UK2Node_VariableSet* SetPA = SetVarVal(G, TEXT("PlayerCurrentAlcohol"), AppP->GetReturnValuePin(), 1560, YC);

        UK2Node_VariableSet* SaveFamBefore = SetVarVal(G, TEXT("LastFamAlcBeforeDrink"), GetVarPin(G, TEXT("FamCurrentAlcohol"), 1620, YC + 80), 1680, YC);
        UK2Node_CallFunction* AppF = DGRBP::AddCall(G, MathClass, TEXT("ApplyAlcoholDelta"), 1800, YC);
        DGRBP::Connect(GetVarPin(G, TEXT("FamCurrentAlcohol"), 1620, YC + 140), AppF->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetVarPin(G, TEXT("LastFamDelta"), 1620, YC + 200), AppF->FindPin(TEXT("Delta")));
        UK2Node_VariableSet* SetFA = SetVarVal(G, TEXT("FamCurrentAlcohol"), AppF->GetReturnValuePin(), 2080, YC);
        DGRBP::Exec(SetLFD, AppP); DGRBP::Exec(AppP, SetPA); DGRBP::Exec(SetPA, SaveFamBefore); DGRBP::Exec(SaveFamBefore, AppF); DGRBP::Exec(AppF, SetFA);

        // Notify Cheer AV AFTER FamCurrentAlcohol is updated so Jukebox BGM crossfades on the same turn
        UK2Node_CallFunction* MarkPart = DGRBP::AddSelfCall(G, TEXT("SSOT_MarkParticipated"), 2260, YC);
        UEdGraphNode* AftCheerAV = WireNotifyAV(G, GMClass, SetFA, TEXT("Cheer"),
                                                GetVarPin(G, TEXT("FamCurrentAlcohol"), 2120, YC + 140),
                                                GetVarPin(G, TEXT("FamAlcoholMax"), 2120, YC + 200), 2200, YC - 200);
        DGRBP::Exec(AftCheerAV, MarkPart, TEXT("then_0"));

        UK2Node_CallFunction* ValGMX = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2380, YC + 140);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 2220, YC + 140), ValGMX->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGMX = DGRBP::AddBranch(G, 2520, YC);
        DGRBP::Exec(MarkPart, BrGMX);
        DGRBP::Connect(ValGMX->GetReturnValuePin(), BrGMX->GetConditionPin());

        UK2Node_CallFunction* GetOldXP = DGRBP::AddCall(G, GMClass, TEXT("GetPlayerLiverXP"), 2700, YC - 40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 2540, YC + 100), GetOldXP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 2540, YC + 160), GetOldXP->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* CallOldLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 2980, YC - 40);
        DGRBP::Connect(GetOldXP->FindPin(TEXT("TotalXP")), CallOldLv->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(GetVarPin(G, TEXT("bHardMode"), 2820, YC + 200), CallOldLv->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* CacheOldAlc = SetLocVal(G, TEXT("L_OldBaseAlc"), CallOldLv->FindPin(TEXT("AlcoholMax")), 3240, YC - 40);
        UK2Node_VariableSet* CacheOldHL = SetLocVal(G, TEXT("L_OldBaseHLim"), CallOldLv->FindPin(TEXT("HandLimit")), 3420, YC - 40);

        UEdGraphPin* PosXP = MathMaxInt(G, GetVarPin(G, TEXT("LastPlayerDelta"), 3460, YC + 140), 0, 3600, YC + 140);
        UK2Node_CallFunction* AddXP = DGRBP::AddCall(G, GMClass, TEXT("AddPlayerLiverXP"), 3660, YC - 40);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 3500, YC + 220), AddXP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVarPin(G, TEXT("ActivePlayerKey"), 3500, YC + 280), AddXP->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(PosXP, AddXP->FindPin(TEXT("DeltaXP")));
        DGRBP::Connect(GetVarPin(G, TEXT("bHardMode"), 3500, YC + 340), AddXP->FindPin(TEXT("bInHardMode")));

        UK2Node_VariableSet* SetLv = SetVarVal(G, TEXT("PlayerLiverLevel"), AddXP->FindPin(TEXT("NewLevel")), 3940, YC - 40);
        UEdGraphPin* DeltaAlc = MathBin(G, TEXT("Subtract_IntInt"), AddXP->FindPin(TEXT("NewAlcoholMax")), GetLocPin(G, TEXT("L_OldBaseAlc"), 3760, YC + 260), 3940, YC + 240);
        UEdGraphPin* UpdAlcMax = MathClampInt(G, MathBin(G, TEXT("Add_IntInt"), GetVarPin(G, TEXT("PlayerAlcoholMax"), 3940, YC + 320), DeltaAlc, 4120, YC + 280), 1, 99, 4280, YC + 280);
        UK2Node_VariableSet* SetAlcMax = SetVarVal(G, TEXT("PlayerAlcoholMax"), UpdAlcMax, 4180, YC - 40);

        UEdGraphPin* DeltaHL = MathBin(G, TEXT("Subtract_IntInt"), AddXP->FindPin(TEXT("NewHandLimit")), GetLocPin(G, TEXT("L_OldBaseHLim"), 4120, YC + 380), 4300, YC + 360);
        UEdGraphPin* UpdHLim = MathMaxInt(G, MathBin(G, TEXT("Add_IntInt"), GetVarPin(G, TEXT("PlayerHandLimit"), 4300, YC + 440), DeltaHL, 4480, YC + 400), 1, 4640, YC + 400);
        UK2Node_VariableSet* SetHLim = SetVarVal(G, TEXT("PlayerHandLimit"), UpdHLim, 4420, YC - 40);

        UK2Node_VariableSet* SetTrkCnt = SetVarVal(G, TEXT("PlayerTrickCount"), AddXP->FindPin(TEXT("NewTrickCount")), 4660, YC - 40);
        DGRBP::Exec(BrGMX, GetOldXP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetOldXP, CallOldLv);
        DGRBP::Exec(CallOldLv, CacheOldAlc); DGRBP::Exec(CacheOldAlc, CacheOldHL);
        DGRBP::Exec(CacheOldHL, AddXP);
        DGRBP::Exec(AddXP, SetLv); DGRBP::Exec(SetLv, SetAlcMax);
        DGRBP::Exec(SetAlcMax, SetHLim); DGRBP::Exec(SetHLim, SetTrkCnt);

        // 0017 Femme's Blessing: if HasActiveFamTrick(17) && LastPlayerDrinkCount>0 && LastFamDrinkCount>0 && LastPlayerDelta <= LastFamDelta -> SSOT Penalty += 10
        UK2Node_CallFunction* Has17 = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 4880, YC);
        Has17->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("17");
        DGRBP::Exec(SetTrkCnt, Has17);
        DGRBP::Exec(BrGMX, Has17, UEdGraphSchema_K2::PN_Else);
        UEdGraphPin* BothD = MathBin(G, TEXT("BooleanAND"),
                                     MathBin(G, TEXT("Greater_IntInt"), GetVarPin(G, TEXT("LastPlayerDrinkCount"), 3820, YC + 120), nullptr, 4000, YC + 120, TEXT("0")),
                                     MathBin(G, TEXT("Greater_IntInt"), GetVarPin(G, TEXT("LastFamDrinkCount"), 3820, YC + 180), nullptr, 4000, YC + 180, TEXT("0")), 4180, YC + 140);
        UEdGraphPin* NotStr = MathBin(G, TEXT("LessEqual_IntInt"), GetVarPin(G, TEXT("LastPlayerDelta"), 3820, YC + 240),
                                      GetVarPin(G, TEXT("LastFamDelta"), 3820, YC + 300), 4180, YC + 260);
        UEdGraphPin* Do17 = MathBin(G, TEXT("BooleanAND"), Has17->FindPin(TEXT("bActive")), MathBin(G, TEXT("BooleanAND"), BothD, NotStr, 4360, YC + 200), 4520, YC + 160);
        UK2Node_IfThenElse* Br17 = DGRBP::AddBranch(G, 4680, YC);
        DGRBP::Exec(Has17, Br17);
        DGRBP::Connect(Do17, Br17->GetConditionPin());

        // Bug #7: Femme's Blessing (0017) adds +10 to ROUND-scoped penalty ONLY (cleared at round end/start!)
        UK2Node_CallFunction* AddP17 = DGRBP::AddSelfCall(G, TEXT("SSOT_AddRoundAlcPenalty"), 4900, YC - 40);
        AddP17->FindPin(TEXT("Delta"))->DefaultValue = TEXT("10");
        UK2Node_VariableSet* SetT17 = SetLocVal(G, TEXT("L_Triggered17"), nullptr, 5200, YC - 40, TEXT("true"));
        DGRBP::Exec(Br17, AddP17, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddP17, SetT17);

        // FamRuleGauge update (if LastFamDrinkCount > 0)
        UK2Node_IfThenElse* BrFG = DGRBP::AddBranch(G, 5580, YC);
        DGRBP::Exec(SetT17, BrFG);
        DGRBP::Exec(Br17, BrFG, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(MathBin(G, TEXT("Greater_IntInt"), GetVarPin(G, TEXT("LastFamDrinkCount"), 5260, YC + 140), nullptr, 5400, YC + 140, TEXT("0")), BrFG->GetConditionPin());

        UK2Node_CallFunction* HasTrip = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 5720, YC - 40);
        HasTrip->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("2");
        UK2Node_CallFunction* HasDbl = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 5980, YC - 40);
        HasDbl->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("1");
        DGRBP::Exec(BrFG, HasTrip, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(HasTrip, HasDbl);

        UEdGraphPin* DblAmt = MathBin(G, TEXT("Multiply_IntInt"), GetVarPin(G, TEXT("LastFamDrinkCount"), 6180, YC + 120), nullptr, 6340, YC + 120, TEXT("2"));
        UEdGraphPin* TripAmt = MathBin(G, TEXT("Multiply_IntInt"), GetVarPin(G, TEXT("LastFamDrinkCount"), 6180, YC + 200), nullptr, 6340, YC + 200, TEXT("3"));
        UEdGraphPin* G1 = MathSelectInt(G, HasDbl->FindPin(TEXT("bActive")), DblAmt, GetVarPin(G, TEXT("LastFamDrinkCount"), 6340, YC + 280), 6520, YC + 140);
        UEdGraphPin* GAmt = MathSelectInt(G, HasTrip->FindPin(TEXT("bActive")), TripAmt, G1, 6700, YC + 120);

        UK2Node_CallFunction* CallAddG = DGRBP::AddCall(G, MathClass, TEXT("AddFamRuleGauge"), 6900, YC - 40);
        DGRBP::Connect(GetVarPin(G, TEXT("FamRuleGauge"), 6720, YC + 220), CallAddG->FindPin(TEXT("CurrentGauge")));
        DGRBP::Connect(GetVarPin(G, TEXT("FamRuleGaugeOverflow"), 6720, YC + 280), CallAddG->FindPin(TEXT("CurrentOverflow")));
        DGRBP::Connect(GAmt, CallAddG->FindPin(TEXT("Amount")));
        UK2Node_VariableSet* SetNG = SetVarVal(G, TEXT("FamRuleGauge"), CallAddG->FindPin(TEXT("NewGauge")), 7200, YC - 40);
        UK2Node_VariableSet* SetNO = SetVarVal(G, TEXT("FamRuleGaugeOverflow"), CallAddG->FindPin(TEXT("NewOverflow")), 7420, YC - 40);
        DGRBP::Exec(HasDbl, CallAddG); DGRBP::Exec(CallAddG, SetNG); DGRBP::Exec(SetNG, SetNO);

        // Immediately sync diegetic screens/eyeballs so the eye opens on the exact Cheer turn
        UK2Node_CallFunction* ValGMG = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7580, YC + 120);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 7440, YC + 120), ValGMG->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGMG = DGRBP::AddBranch(G, 7660, YC - 40);
        DGRBP::Exec(SetNO, BrGMG);
        DGRBP::Connect(ValGMG->GetReturnValuePin(), BrGMG->GetConditionPin());
        UK2Node_CallFunction* SyncEye = DGRBP::AddCall(G, GMClass, TEXT("SyncDiegeticScreenState"), 7880, YC - 80);
        DGRBP::Connect(GetVarPin(G, TEXT("OwnerGameManager"), 7720, YC + 80), SyncEye->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrGMG, SyncEye, UEdGraphSchema_K2::PN_Then);

        // --- Defer BustCheck(8) until full Cheer + Drink animation finishes (snap12 Item 1) ---
        // Sync intoxication visually (bIsBust = false) so player doesn't collapse mid-sip.
        // If CheerHoldSeconds <= 0.0 (headless instant mode), invoke RunPostCheerPhases synchronously.
        const int32 YB = 3600;
        UK2Node_CallFunction* CallEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 240, YB);
        UK2Node_CallFunction* SyncHold = DGRBP::AddSelfCall(G, TEXT("SSOT_SyncIntox"), 520, YB);
        DGRBP::Connect(GetVarPin(G, TEXT("PlayerCurrentAlcohol"), 360, YB + 120), SyncHold->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(CallEM->FindPin(TEXT("MaxAlc")), SyncHold->FindPin(TEXT("AlcoholMax")));
        SyncHold->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetPh7Hold = SetVarVal(G, TEXT("BattlePhase"), nullptr, 820, YB, TEXT("7"));
        UK2Node_CallFunction* Bump7 = DGRBP::AddSelfCall(G, TEXT("BumpTableStateRevision"), 1060, YB);

        DGRBP::Exec(SyncEye, CallEM);
        DGRBP::Exec(BrGMG, CallEM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFG, CallEM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CallEM, SyncHold);
        DGRBP::Exec(SyncHold, SetPh7Hold);
        DGRBP::Exec(SetPh7Hold, Bump7);

        // Compute exact Cheer + Drink + 0.25s tail hold time matching DT_DGR_FamAnims & CT_MovieSource_Fam_V3
        UEdGraphPin* CurLvlP = GetVarPin(G, TEXT("CurrentLevel"), 1260, YB + 120);
        UEdGraphPin* CurRndP = GetVarPin(G, TEXT("CurrentRound"), 1260, YB + 180);
        UEdGraphPin* FBeforeP = GetVarPin(G, TEXT("LastFamAlcBeforeDrink"), 1260, YB + 240);
        UEdGraphPin* IsStrongP = MathBin(G, TEXT("GreaterEqual_IntInt"), GetVarPin(G, TEXT("LastFamDelta"), 1260, YB + 300), nullptr, 1440, YB + 300, TEXT("4"));

        UEdGraphPin* IsL2 = MathBin(G, TEXT("EqualEqual_IntInt"), CurLvlP, nullptr, 1440, YB + 120, TEXT("2"));
        UEdGraphPin* IsL3 = MathBin(G, TEXT("EqualEqual_IntInt"), CurLvlP, nullptr, 1440, YB + 160, TEXT("3"));
        UEdGraphPin* IsL4 = MathBin(G, TEXT("EqualEqual_IntInt"), CurLvlP, nullptr, 1440, YB + 200, TEXT("4"));
        UEdGraphPin* IsL5 = MathBin(G, TEXT("EqualEqual_IntInt"), CurLvlP, nullptr, 1440, YB + 240, TEXT("5"));
        UEdGraphPin* RndMod10 = MathBin(G, TEXT("Percent_IntInt"), CurRndP, nullptr, 1440, YB + 360, TEXT("10"));
        UEdGraphPin* IsMult10 = MathBin(G, TEXT("EqualEqual_IntInt"), RndMod10, nullptr, 1600, YB + 360, TEXT("0"));

        UEdGraphPin* IsTierC = MathBin(G, TEXT("BooleanOR"), IsL4, MathBin(G, TEXT("BooleanAND"), IsL5, IsMult10, 1740, YB + 260), 1880, YB + 220);
        UEdGraphPin* TierB_23 = MathBin(G, TEXT("BooleanAND"), MathBin(G, TEXT("BooleanOR"), IsL2, IsL3, 1600, YB + 140),
                                        MathBin(G, TEXT("GreaterEqual_IntInt"), FBeforeP, nullptr, 1600, YB + 220, TEXT("27")), 1760, YB + 160);
        UEdGraphPin* TierB_5 = MathBin(G, TEXT("BooleanAND"), IsL5,
                                       MathBin(G, TEXT("GreaterEqual_IntInt"), FBeforeP, nullptr, 1600, YB + 280, TEXT("36")), 1760, YB + 220);
        UEdGraphPin* IsTierB = MathBin(G, TEXT("BooleanOR"), TierB_23, TierB_5, 1920, YB + 160);

        UEdGraphPin* DurA = MathSelectFloat(G, IsStrongP, nullptr, nullptr, 2080, YB + 100, TEXT("4.85"), TEXT("4.55"));
        UEdGraphPin* DurB = MathSelectFloat(G, IsStrongP, nullptr, nullptr, 2080, YB + 180, TEXT("4.45"), TEXT("4.15"));
        UEdGraphPin* DurC = MathSelectFloat(G, IsStrongP, nullptr, nullptr, 2080, YB + 260, TEXT("5.85"), TEXT("5.05"));
        UEdGraphPin* DurAB = MathSelectFloat(G, IsTierB, DurB, DurA, 2240, YB + 140);
        UEdGraphPin* DurBase = MathSelectFloat(G, IsTierC, DurC, DurAB, 2400, YB + 180);
        // v0.24: Add +2.0s hold when PukeyKiss is active so post-drink PukeyKiss gesture finishes before BustCheck
        UEdGraphPin* DurPKAdd = MathSelectFloat(G, GetVarPin(G, TEXT("bPukeyKissActive"), 2380, YB + 260), nullptr, nullptr, 2480, YB + 260, TEXT("2.0"), TEXT("0.0"));
        UK2Node_CallFunction* AddPKDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 2560, YB + 210);
        DGRBP::Connect(DurBase, AddPKDur->FindPin(TEXT("A")));
        DGRBP::Connect(DurPKAdd, AddPKDur->FindPin(TEXT("B")));
        UEdGraphPin* DurFinal = AddPKDur->GetReturnValuePin();

        UK2Node_VariableGet* GetHold = DGRBP::AddVarGet(G, TEXT("CheerHoldSeconds"), 2400, YB + 300);
        UK2Node_CallFunction* HoldGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2560, YB + 300);
        DGRBP::Connect(GetHold->FindPin(TEXT("CheerHoldSeconds")), HoldGt0->FindPin(TEXT("A")));
        HoldGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableSet* SetComp = SetVarVal(G, TEXT("LastComputedCheerHoldSec"), MathSelectFloat(G, HoldGt0->GetReturnValuePin(), DurFinal, nullptr, 2560, YB + 180, nullptr, TEXT("0.0")), 2660, YB);
        UK2Node_IfThenElse* BrHold = DGRBP::AddBranch(G, 2900, YB);
        DGRBP::Connect(HoldGt0->GetReturnValuePin(), BrHold->GetConditionPin());

        UK2Node_Self* SelfHold = DGRBP::SpawnNode<UK2Node_Self>(G, 3040, YB - 160);
        SelfHold->AllocateDefaultPins();
        UK2Node_CallFunction* TmrPost = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 3180, YB - 80);
        DGRBP::Connect(SelfHold->FindPin(UEdGraphSchema_K2::PN_Self), TmrPost->FindPin(TEXT("Object")));
        TmrPost->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RunPostCheerPhases");
        DGRBP::Connect(DurFinal, TmrPost->FindPin(TEXT("Time")));
        TmrPost->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");

        UK2Node_CallFunction* CallPost = DGRBP::AddSelfCall(G, TEXT("RunPostCheerPhases"), 3180, YB + 120);
        DGRBP::Exec(Bump7, SetComp);
        DGRBP::Exec(SetComp, BrHold);
        DGRBP::Exec(BrHold, TmrPost, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrHold, CallPost, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 19. SubmitPlayerGlassChoice(GlassIdx0, GlassIdx1) -> bSuccess
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SubmitPlayerGlassChoice"), Entry);
        UEdGraphPin* InG0 = Entry->CreateUserDefinedPin(TEXT("GlassIdx0"), IntT, EGPD_Output);
        UEdGraphPin* InG1 = Entry->CreateUserDefinedPin(TEXT("GlassIdx1"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), BoolT, TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_G0"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_G1"), IntT, TEXT("-1"));

        UEdGraphPin* IsPh5 = MathBin(G, TEXT("EqualEqual_IntInt"), GetVarPin(G, TEXT("BattlePhase"), 180, 120), nullptr, 360, 120, TEXT("5"));
        UK2Node_IfThenElse* BrPh = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrPh);
        DGRBP::Connect(IsPh5, BrPh->GetConditionPin());

        UEdGraphNode* AfterNotify = WireNotifyCounterAction(G, GMClass, BrPh, 640, -320, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* SetG0 = SetLocVal(G, TEXT("L_G0"), MathClampInt(G, InG0, 0, 2, 700, 140), 860, -40);
        DGRBP::Exec(AfterNotify, SetG0, TEXT("then_0"));

        // Branch: bBreakthroughActive ? break L_G0, player skips drinking
        UK2Node_IfThenElse* BrBt = DGRBP::AddBranch(G, 1120, -40);
        DGRBP::Exec(SetG0, BrBt);
        DGRBP::Connect(GetVarPin(G, TEXT("bBreakthroughActive"), 940, 120), BrBt->GetConditionPin());

        UK2Node_CallArrayFunction* SetBrk = ArrSet(G, GetVarPin(G, TEXT("BoardGlassBroken"), 1340, -200),
                                                   GetLocPin(G, TEXT("L_G0"), 1340, -140), nullptr, 1380, -160, nullptr, TEXT("true"));
        UK2Node_VariableSet* SetP0N = SetVarVal(G, TEXT("PlayerPickedGlass0"), nullptr, 1620, -160, TEXT("-1"));
        UK2Node_VariableSet* SetP1N = SetVarVal(G, TEXT("PlayerPickedGlass1"), nullptr, 1840, -160, TEXT("-1"));
        DGRBP::Exec(BrBt, SetBrk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBrk, SetP0N); DGRBP::Exec(SetP0N, SetP1N);

        // Else: normal drink (1 glass or 2 glasses if bTwoHandsActive)
        UK2Node_VariableSet* SetP0 = SetVarVal(G, TEXT("PlayerPickedGlass0"), GetLocPin(G, TEXT("L_G0"), 1320, 140), 1380, 80);
        DGRBP::Exec(BrBt, SetP0, UEdGraphSchema_K2::PN_Else);

        UK2Node_IfThenElse* Br2H = DGRBP::AddBranch(G, 1640, 80);
        DGRBP::Exec(SetP0, Br2H);
        DGRBP::Connect(GetVarPin(G, TEXT("bTwoHandsActive"), 1460, 220), Br2H->GetConditionPin());

        // Ensure GlassIdx1 != L_G0: if Clamp(InG1,0,2) == L_G0 -> (L_G0 + 1) % 3
        UEdGraphPin* Cl1 = MathClampInt(G, InG1, 0, 2, 1840, 180);
        UEdGraphPin* Same01 = MathBin(G, TEXT("EqualEqual_IntInt"), Cl1, GetLocPin(G, TEXT("L_G0"), 1840, 260), 2020, 200);
        UEdGraphPin* NextIdx = MathBin(G, TEXT("Percent_IntInt"), MathBin(G, TEXT("Add_IntInt"), GetLocPin(G, TEXT("L_G0"), 1840, 340), nullptr, 2000, 340, TEXT("1")), nullptr, 2180, 340, TEXT("3"));
        UEdGraphPin* SafeG1 = MathSelectInt(G, Same01, NextIdx, Cl1, 2360, 220);
        UK2Node_VariableSet* SetP1Y = SetVarVal(G, TEXT("PlayerPickedGlass1"), SafeG1, 2560, 40);
        UK2Node_VariableSet* SetP1No = SetVarVal(G, TEXT("PlayerPickedGlass1"), nullptr, 2560, 200, TEXT("-1"));
        DGRBP::Exec(Br2H, SetP1Y, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Br2H, SetP1No, UEdGraphSchema_K2::PN_Else);

        // Merge -> L_Ok=true -> RunBartenderSelectAndCheer() -> Res
        UK2Node_VariableSet* SetOkT = SetLocVal(G, TEXT("L_Ok"), nullptr, 2860, 0, TEXT("true"));
        UK2Node_CallFunction* CallRun = DGRBP::AddSelfCall(G, TEXT("RunBartenderSelectAndCheer"), 3080, 0);
        DGRBP::Exec(SetP1N, SetOkT);
        DGRBP::Exec(SetP1Y, SetOkT);
        DGRBP::Exec(SetP1No, SetOkT);
        DGRBP::Exec(SetOkT, CallRun);

        UK2Node_FunctionResult* Res = AddResult(G, 4420, 0);
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSuccess"), BoolT, EGPD_Input);
        UEdGraphNode* AftSelAV = WireNotifyAV(G, GMClass, SetOkT, TEXT("SelectGlass"),
                                              GetVarPin(G, TEXT("PlayerPickedGlass0"), 2880, 120),
                                              GetVarPin(G, TEXT("PlayerPickedGlass1"), 2880, 180), 3000, -180);
        DGRBP::Exec(AftSelAV, CallRun, TEXT("then_0"));
        DGRBP::Exec(CallRun, Res);
        DGRBP::Exec(BrPh, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetLocPin(G, TEXT("L_Ok"), 3220, 160), OutOk);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRBattleCore
