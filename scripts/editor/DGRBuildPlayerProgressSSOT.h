#pragma once

#include "DGRBlueprintBuilder.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

namespace DGRPlayerProgressSSOT {

inline void AddSSOTVariables(UBlueprint* GMBP) {
    auto MakeStrIntMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Int;
        return T;
    };
    auto MakeStrStrMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_String;
        return T;
    };
    auto MakeStrBoolMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Boolean;
        return T;
    };

    DGRBP::AddVariable(GMBP, TEXT("PendingXPCommitKeys"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_String,nullptr,EPinContainerType::Array));
    DGRBP::AddVariable(GMBP, TEXT("PendingXPCommitIndex"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int),TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("PendingLiverXPByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHandCardsByKey"), MakeStrStrMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHandSealedByKey"), MakeStrStrMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHandRemainByKey"), MakeStrStrMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHandInitializedByKey"), MakeStrBoolMap());
    DGRBP::AddVariable(GMBP, TEXT("PendingStartRequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));
    DGRBP::AddVariable(GMBP, TEXT("bPendingStartHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
}

inline UK2Node_FunctionResult* MakeResultNode(UEdGraph* G, int32 X, int32 Y) {
    UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, X, Y);
    if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
    return Res;
}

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

inline void AddSSOTLeafFunctions(UBlueprint* GMBP, UClass* MathClass, UClass* DeckClass, UClass* BridgeClass, UClass* SoulMgrClass) {
    const FEdGraphPinType IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
    const FEdGraphPinType BoolT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean);
    const FEdGraphPinType StrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
    const FEdGraphPinType IntArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array);
    const FEdGraphPinType BoolArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array);
    const FEdGraphPinType StrArrT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array);

    // -------------------------------------------------------------------------
    // 1. ResolvePlayerKeyForPS(TargetPS: APlayerState*) -> PlayerKey: FString
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ResolvePlayerKeyForPS"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("TargetPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), StrT, TEXT(""));

        UK2Node_FunctionResult* Res = MakeResultNode(G, 1280, 0);
        UEdGraphPin* OutKey = Res->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 1080, 120)->FindPin(TEXT("L_Key")), OutKey);

        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* FindK = WireMapFind(G, TEXT("PlayerKeysByState"), InPS, 640, 160);
        UK2Node_CallFunction* SelS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 880, 180);
        DGRBP::Connect(FindK->FindPin(TEXT("Value")), SelS->FindPin(TEXT("A")));
        SelS->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        DGRBP::Connect(FindK->GetReturnValuePin(), SelS->FindPin(TEXT("bPickA")));

        UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 960, -20);
        DGRBP::Connect(SelS->GetReturnValuePin(), SetK->FindPin(TEXT("L_Key")));
        DGRBP::Exec(BrPS, SetK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetK, Res);
    }

    // -------------------------------------------------------------------------
    // 2. SyncBridgeEconomyFromKey(PlayerKey: FString)
    //    Copies HellCoins, bHasPaidEntry, bParticipatedInWonRound from *ByKey to matching PlayerBridge
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SyncBridgeEconomyFromKey"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PSArr"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 160, 160);
        UK2Node_CallFunction* GetKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 340, 0);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), GetKeys->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_PSArr"), 600, 0);
        DGRBP::Connect(GetKeys->FindPin(TEXT("Keys")), SetArr->FindPin(TEXT("L_PSArr")));
        DGRBP::Exec(Entry, GetKeys);
        DGRBP::Exec(GetKeys, SetArr);

        UK2Node_VariableGet* GArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_PSArr"), 800, 180);
        UK2Node_CallArrayFunction* ALen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 980, 180);
        DGRBP::Connect(GArr->FindPin(TEXT("L_PSArr")), ALen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 980, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1160, 140);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ALen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetArr, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetPS = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 180);
        DGRBP::Connect(GArr->FindPin(TEXT("L_PSArr")), GetPS->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetPS->FindPin(TEXT("Index")));

        UK2Node_CallFunction* ResK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForPS"), 1760, 180);
        DGRBP::Connect(GetPS->FindPin(TEXT("Item")), ResK->FindPin(TEXT("TargetPS")));
        UK2Node_CallFunction* EqK = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 2000, 180);
        DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), EqK->FindPin(TEXT("A")));
        DGRBP::Connect(InKey, EqK->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrMatch = DGRBP::AddBranch(G, 2180, -40);
        DGRBP::Exec(BrLoop, BrMatch, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqK->GetReturnValuePin(), BrMatch->GetConditionPin());

        UK2Node_CallFunction* FindBr = WireMapFind(G, TEXT("PlayerBridges"), GetPS->FindPin(TEXT("Item")), 2420, 160);
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2600, 160);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), ValBr->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasValBr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2760, 120);
        DGRBP::Connect(FindBr->GetReturnValuePin(), HasValBr->FindPin(TEXT("A")));
        DGRBP::Connect(ValBr->GetReturnValuePin(), HasValBr->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrValidBr = DGRBP::AddBranch(G, 2460, -80);
        DGRBP::Connect(HasValBr->GetReturnValuePin(), BrValidBr->GetConditionPin());

        UK2Node_CallFunction* FindC = WireMapFind(G, TEXT("PlayerHellCoinsByKey"), InKey, 2420, 260);
        UK2Node_CallFunction* FindP = WireMapFind(G, TEXT("PlayerHasPaidEntryByKey"), InKey, 2420, 360);
        UK2Node_CallFunction* FindW = WireMapFind(G, TEXT("PlayerParticipatedWonByKey"), InKey, 2420, 460);
        UK2Node_CallFunction* FindXP = WireMapFind(G, TEXT("PlayerLiverXPByKey"), InKey, 2420, 560);
        UK2Node_CallFunction* FindLP = WireMapFind(G, TEXT("PlayerCurrentLPByKey"), InKey, 2420, 660);
        UK2Node_CallFunction* FindRunP = WireMapFind(G, TEXT("PlayerRunAlcPenaltyByKey"), InKey, 2420, 760);
        UK2Node_CallFunction* FindRndP = WireMapFind(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, 2420, 860);
        UK2Node_CallFunction* SumPen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2640, 810);
        DGRBP::Connect(FindRunP->FindPin(TEXT("Value")), SumPen->FindPin(TEXT("A")));
        DGRBP::Connect(FindRndP->FindPin(TEXT("Value")), SumPen->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetBrC = DGRBP::AddVarSet(G, TEXT("HellCoins"), 2680, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindC->FindPin(TEXT("Value")), SetBrC->FindPin(TEXT("HellCoins")));
        UK2Node_VariableSet* SetBrP = DGRBP::AddVarSet(G, TEXT("bHasPaidEntry"), 2940, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindP->FindPin(TEXT("Value")), SetBrP->FindPin(TEXT("bHasPaidEntry")));
        UK2Node_VariableSet* SetBrW = DGRBP::AddVarSet(G, TEXT("bParticipatedInWonRound"), 3200, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrW->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindW->FindPin(TEXT("Value")), SetBrW->FindPin(TEXT("bParticipatedInWonRound")));
        UK2Node_VariableSet* SetBrXP = DGRBP::AddVarSet(G, TEXT("RepLiverXP"), 3460, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrXP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindXP->FindPin(TEXT("Value")), SetBrXP->FindPin(TEXT("RepLiverXP")));
        UK2Node_VariableSet* SetBrLP = DGRBP::AddVarSet(G, TEXT("RepCurrentLP"), 3720, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrLP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), SetBrLP->FindPin(TEXT("RepCurrentLP")));
        // Bug #7: Always keep Bridge->RepAlcPenalty in sync on reset/rollback/economy sync!
        UK2Node_VariableSet* SetBrPen = DGRBP::AddVarSet(G, TEXT("RepAlcPenalty"), 3980, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetBrPen->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SumPen->GetReturnValuePin(), SetBrPen->FindPin(TEXT("RepAlcPenalty")));

        DGRBP::Exec(BrMatch, BrValidBr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrValidBr, SetBrC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBrC, SetBrP);
        DGRBP::Exec(SetBrP, SetBrW);
        DGRBP::Exec(SetBrW, SetBrXP);
        DGRBP::Exec(SetBrXP, SetBrLP);
        DGRBP::Exec(SetBrLP, SetBrPen);
        UK2Node_CallFunction* Souls = WireMapFind(G, TEXT("PlayerActiveSoulsCountByKey"), InKey, 3980, 300);
        UK2Node_VariableSet* SetSouls = DGRBP::AddVarSet(G, TEXT("RepSoulsCount"), 4200, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetSouls->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Souls->FindPin(TEXT("Value")), SetSouls->FindPin(TEXT("RepSoulsCount")));
        UK2Node_CallFunction* PendS = WireMapFind(G, TEXT("PlayerPendingSoulsCountByKey"), InKey, 4200, 300);
        UK2Node_VariableSet* SetPendS = DGRBP::AddVarSet(G, TEXT("RepPendingSoulsCount"), 4420, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetPendS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PendS->FindPin(TEXT("Value")), SetPendS->FindPin(TEXT("RepPendingSoulsCount")));
        UK2Node_CallFunction* AlcMaxF = WireMapFind(G, TEXT("PlayerAlcoholMaxByKey"), InKey, 4420, 300);
        UK2Node_VariableSet* SetAlcMax = DGRBP::AddVarSet(G, TEXT("RepAlcoholMax"), 4640, -80, BridgeClass);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), SetAlcMax->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(AlcMaxF->FindPin(TEXT("Value")), SetAlcMax->FindPin(TEXT("RepAlcoholMax")));
        DGRBP::Exec(SetBrPen, SetSouls);
        DGRBP::Exec(SetSouls, SetPendS);
        DGRBP::Exec(SetPendS, SetAlcMax);

        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3400, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3560, 0);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetAlcMax, SetI);
        DGRBP::Exec(BrValidBr, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrMatch, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrLoop);
    }

    // -------------------------------------------------------------------------
    // 3. EnsurePlayerProgressInitialized(PlayerKey: FString)
    //    Single initialization point writing all *ByKey TMaps via Map_Add
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("EnsurePlayerProgressInitialized"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CardIdx"), IntT, TEXT("1"));

        UK2Node_CallFunction* FindXP = WireMapFind(G, TEXT("PlayerLiverXPByKey"), InKey, 360, 140);
        UK2Node_IfThenElse* BrInit = DGRBP::AddBranch(G, 580, 0);
        DGRBP::Exec(Entry, BrInit);
        DGRBP::Connect(FindXP->GetReturnValuePin(), BrInit->GetConditionPin());

        // Not yet initialized (Else): read Lv1 stats live from DT_DGR_PlayerLevelStatus via CalcLiverLevelFromXP(0, bHardMode)
        UK2Node_VariableGet* GetHardI = DGRBP::AddVarGet(G, TEXT("bHardMode"), 660, 160);
        UK2Node_CallFunction* Lv1 = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 820, 0);
        Lv1->FindPin(TEXT("TotalXP"))->DefaultValue = TEXT("0");
        DGRBP::Connect(GetHardI->FindPin(TEXT("bHardMode")), Lv1->FindPin(TEXT("bHardMode")));
        DGRBP::Exec(BrInit, Lv1, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* A1 = WireMapAdd(G, TEXT("PlayerLiverXPByKey"), InKey, nullptr, TEXT("0"), 1100, 0);
        UK2Node_CallFunction* A2 = WireMapAdd(G, TEXT("PlayerLiverLevelByKey"), InKey, Lv1->FindPin(TEXT("Level")), nullptr, 1360, 0);
        UK2Node_CallFunction* A3 = WireMapAdd(G, TEXT("PlayerHellCoinsByKey"), InKey, nullptr, TEXT("0"), 1620, 0);
        UK2Node_CallFunction* A4 = WireMapAdd(G, TEXT("PlayerHasPaidEntryByKey"), InKey, nullptr, TEXT("false"), 1880, 0);
        UK2Node_CallFunction* A5 = WireMapAdd(G, TEXT("PlayerAlcoholMaxByKey"), InKey, Lv1->FindPin(TEXT("AlcoholMax")), nullptr, 2140, 0);
        UK2Node_CallFunction* A6 = WireMapAdd(G, TEXT("PlayerCurrentLPByKey"), InKey, nullptr, TEXT("0"), 2400, 0);
        UK2Node_CallFunction* A7 = WireMapAdd(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, nullptr, TEXT("0"), 2660, 0);
        UK2Node_CallFunction* A8 = WireMapAdd(G, TEXT("PlayerIcepickCountByKey"), InKey, nullptr, TEXT("0"), 2920, 0);
        UK2Node_CallFunction* A9 = WireMapAdd(G, TEXT("PlayerIronWillBlockedByKey"), InKey, nullptr, TEXT("false"), 3180, 0);
        UK2Node_CallFunction* A10 = WireMapAdd(G, TEXT("PlayerParticipatedRoundByKey"), InKey, nullptr, TEXT("false"), 3440, 0);
        UK2Node_CallFunction* A11 = WireMapAdd(G, TEXT("PlayerParticipatedWonByKey"), InKey, nullptr, TEXT("false"), 3700, 0);
        UK2Node_CallFunction* A12 = WireMapAdd(G, TEXT("PlayerActiveSoulsCountByKey"), InKey, nullptr, TEXT("0"), 3960, 0);
        UK2Node_CallFunction* A13 = WireMapAdd(G, TEXT("PlayerPendingSoulsCountByKey"), InKey, nullptr, TEXT("0"), 4220, 0);
        UK2Node_CallFunction* A16 = WireMapAdd(G, TEXT("PlayerHandCardsByKey"), InKey, nullptr, TEXT(""), 5000, 0);
        UK2Node_CallFunction* A17 = WireMapAdd(G, TEXT("PlayerHandSealedByKey"), InKey, nullptr, TEXT(""), 5260, 0);
        UK2Node_CallFunction* A18 = WireMapAdd(G, TEXT("PlayerHandRemainByKey"), InKey, nullptr, TEXT(""), 5520, 0);
        UK2Node_CallFunction* A19 = WireMapAdd(G, TEXT("PlayerHandInitializedByKey"), InKey, nullptr, TEXT("false"), 5780, 0);

        DGRBP::Exec(Lv1, A1); DGRBP::Exec(A1, A2); DGRBP::Exec(A2, A3); DGRBP::Exec(A3, A4);
        DGRBP::Exec(A4, A5); DGRBP::Exec(A5, A6); DGRBP::Exec(A6, A7); DGRBP::Exec(A7, A8);
        DGRBP::Exec(A8, A9); DGRBP::Exec(A9, A10); DGRBP::Exec(A10, A11); DGRBP::Exec(A11, A12);
        DGRBP::Exec(A12, A13); DGRBP::Exec(A13, A16);
        DGRBP::Exec(A16, A17); DGRBP::Exec(A17, A18); DGRBP::Exec(A18, A19);

        // Initialize individual card ranks PlayerKey + ":1..10" -> 0
        UK2Node_VariableGet* GCI = DGRBP::AddLocalVarGet(G, G, TEXT("L_CardIdx"), 5980, 140);
        UK2Node_CallFunction* Le10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_IntInt"), 6140, 140);
        DGRBP::Connect(GCI->FindPin(TEXT("L_CardIdx")), Le10->FindPin(TEXT("A")));
        Le10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        UK2Node_IfThenElse* BrCL = DGRBP::AddBranch(G, 6320, 0);
        DGRBP::Exec(A19, BrCL);
        DGRBP::Connect(Le10->GetReturnValuePin(), BrCL->GetConditionPin());

        UK2Node_CallFunction* Col = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 6260, 200);
        DGRBP::Connect(InKey, Col->FindPin(TEXT("A")));
        Col->FindPin(TEXT("B"))->DefaultValue = TEXT(":");
        UK2Node_CallFunction* CStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 6260, 300);
        DGRBP::Connect(GCI->FindPin(TEXT("L_CardIdx")), CStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* CKey = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 6460, 240);
        DGRBP::Connect(Col->GetReturnValuePin(), CKey->FindPin(TEXT("A")));
        DGRBP::Connect(CStr->GetReturnValuePin(), CKey->FindPin(TEXT("B")));

        UK2Node_CallFunction* AddRk = WireMapAdd(G, TEXT("PlayerCardRankByKey"), CKey->GetReturnValuePin(), nullptr, TEXT("0"), 6720, 0);
        UK2Node_CallFunction* IncCI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6920, 140);
        DGRBP::Connect(GCI->FindPin(TEXT("L_CardIdx")), IncCI->FindPin(TEXT("A")));
        IncCI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_CardIdx"), 7060, 0);
        DGRBP::Connect(IncCI->GetReturnValuePin(), SetCI->FindPin(TEXT("L_CardIdx")));
        DGRBP::Exec(BrCL, AddRk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddRk, SetCI);
        DGRBP::Exec(SetCI, BrCL);
    }

    // -------------------------------------------------------------------------
    // 4. GetPlayerCoins(PlayerKey) -> Coins: int32 & SetPlayerCoins(PlayerKey, NewCoins)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerCoins"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FindC = WireMapFind(G, TEXT("PlayerHellCoinsByKey"), InKey, 560, 140);
        UK2Node_FunctionResult* Res = MakeResultNode(G, 820, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Coins"), IntT, EGPD_Input);
        DGRBP::Connect(FindC->FindPin(TEXT("Value")), OutC);
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, Res);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerCoins"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InCoins = Entry->CreateUserDefinedPin(TEXT("NewCoins"), IntT, EGPD_Output);

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* Cfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 520, 0);
        UK2Node_CallFunction* ClampC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 780, 160);
        DGRBP::Connect(InCoins, ClampC->FindPin(TEXT("Value")));
        ClampC->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(Cfg->FindPin(TEXT("MaxHellCoins")), ClampC->FindPin(TEXT("Max")));

        UK2Node_CallFunction* AddC = WireMapAdd(G, TEXT("PlayerHellCoinsByKey"), InKey, ClampC->GetReturnValuePin(), nullptr, 1020, 0);
        UK2Node_CallFunction* SyncBr = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 1320, 0);
        DGRBP::Connect(InKey, SyncBr->FindPin(TEXT("PlayerKey")));

        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, Cfg);
        DGRBP::Exec(Cfg, AddC);
        DGRBP::Exec(AddC, SyncBr);
    }

    // -------------------------------------------------------------------------
    // 5. GetPlayerLiverXP(PlayerKey) -> TotalXP & AddPlayerLiverXP(PlayerKey, DeltaXP, bInHardMode)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerLiverXP"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FindX = WireMapFind(G, TEXT("PlayerLiverXPByKey"), InKey, 560, 140);
        UK2Node_FunctionResult* Res = MakeResultNode(G, 820, 0);
        UEdGraphPin* OutX = Res->CreateUserDefinedPin(TEXT("TotalXP"), IntT, EGPD_Input);
        DGRBP::Connect(FindX->FindPin(TEXT("Value")), OutX);
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, Res);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AddPlayerLiverXP"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InDelta = Entry->CreateUserDefinedPin(TEXT("DeltaXP"), IntT, EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bInHardMode"), BoolT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_OldXP"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_NewXP"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_OldMaxLP"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_EffAlcMax"), IntT, TEXT("15"));

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FindX = WireMapFind(G, TEXT("PlayerLiverXPByKey"), InKey, 520, 160);
        UK2Node_VariableSet* SetOX = DGRBP::AddLocalVarSet(G, G, TEXT("L_OldXP"), 520, 0);
        DGRBP::Connect(FindX->FindPin(TEXT("Value")), SetOX->FindPin(TEXT("L_OldXP")));

        UK2Node_CallFunction* CalcOld = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 760, 0);
        DGRBP::Connect(SetOX->FindPin(TEXT("Output_Get")), CalcOld->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(InHard, CalcOld->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* SetOLP = DGRBP::AddLocalVarSet(G, G, TEXT("L_OldMaxLP"), 1020, 0);
        DGRBP::Connect(CalcOld->FindPin(TEXT("LP")), SetOLP->FindPin(TEXT("L_OldMaxLP")));

        UK2Node_CallFunction* SafeD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 960, 220);
        DGRBP::Connect(InDelta, SafeD->FindPin(TEXT("A")));
        SafeD->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* SumX = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1140, 180);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OldXP"), 960, 140)->FindPin(TEXT("L_OldXP")), SumX->FindPin(TEXT("A")));
        auto* RoundActiveXP=DGRBP::AddVarGet(G,TEXT("bRoundActive"),900,440);
        auto* CommittedDelta=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("SelectInt"),1100,440);
        DGRBP::Connect(RoundActiveXP->FindPin(TEXT("bRoundActive")),CommittedDelta->FindPin(TEXT("bPickA")));
        CommittedDelta->FindPin(TEXT("A"))->DefaultValue=TEXT("0");DGRBP::Connect(SafeD->GetReturnValuePin(),CommittedDelta->FindPin(TEXT("B")));
        DGRBP::Connect(CommittedDelta->GetReturnValuePin(), SumX->FindPin(TEXT("B")));
        auto* Pending=WireMapFind(G,TEXT("PendingLiverXPByKey"),InKey,900,600);
        auto* PendingSum=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Add_IntInt"),1100,600);
        DGRBP::Connect(Pending->FindPin(TEXT("Value")),PendingSum->FindPin(TEXT("A")));DGRBP::Connect(SafeD->GetReturnValuePin(),PendingSum->FindPin(TEXT("B")));
        auto* StorePending=WireMapAdd(G,TEXT("PendingLiverXPByKey"),InKey,PendingSum->GetReturnValuePin(),nullptr,1300,600);
        auto* QueueXP=DGRBP::AddBranch(G,1100,800);DGRBP::Connect(RoundActiveXP->FindPin(TEXT("bRoundActive")),QueueXP->GetConditionPin());
        UK2Node_VariableSet* SetNX = DGRBP::AddLocalVarSet(G, G, TEXT("L_NewXP"), 1260, 0);
        DGRBP::Connect(SumX->GetReturnValuePin(), SetNX->FindPin(TEXT("L_NewXP")));

        UK2Node_CallFunction* AddX = WireMapAdd(G, TEXT("PlayerLiverXPByKey"), InKey, SetNX->FindPin(TEXT("Output_Get")), nullptr, 1500, 0);
        UK2Node_CallFunction* CalcL = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 1800, 0);
        DGRBP::Connect(SetNX->FindPin(TEXT("Output_Get")), CalcL->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(InHard, CalcL->FindPin(TEXT("bHardMode")));

        UK2Node_CallFunction* AddLv = WireMapAdd(G, TEXT("PlayerLiverLevelByKey"), InKey, CalcL->FindPin(TEXT("Level")), nullptr, 2140, 0);

        // Preserve active/round soul AlcoholMaxBonus when updating PlayerAlcoholMaxByKey on XP gain/level-up
        UK2Node_VariableSet* SetBaseAM = DGRBP::AddLocalVarSet(G, G, TEXT("L_EffAlcMax"), 2260, 0);
        DGRBP::Connect(CalcL->FindPin(TEXT("AlcoholMax")), SetBaseAM->FindPin(TEXT("L_EffAlcMax")));
        UK2Node_VariableGet* GetSMXP = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 2260, 220);
        UK2Node_CallFunction* ValSMXP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2400, 220);
        DGRBP::Connect(GetSMXP->FindPin(TEXT("SoulAndRabbitManager")), ValSMXP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMXP = DGRBP::AddBranch(G, 2400, 0);
        DGRBP::Connect(ValSMXP->GetReturnValuePin(), BrSMXP->GetConditionPin());
        UK2Node_CallFunction* GetSXP = DGRBP::AddCall(G, SoulMgrClass, TEXT("GetPlayerSoulStatBonuses"), 2560, -140);
        DGRBP::Connect(GetSMXP->FindPin(TEXT("SoulAndRabbitManager")), GetSXP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InKey, GetSXP->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* SumAM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2760, -140);
        DGRBP::Connect(CalcL->FindPin(TEXT("AlcoholMax")), SumAM->FindPin(TEXT("A")));
        DGRBP::Connect(GetSXP->FindPin(TEXT("AlcoholMaxBonus")), SumAM->FindPin(TEXT("B")));
        UK2Node_CallFunction* MaxAM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 2900, -140);
        DGRBP::Connect(SumAM->GetReturnValuePin(), MaxAM->FindPin(TEXT("A")));
        MaxAM->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetEffAM = DGRBP::AddLocalVarSet(G, G, TEXT("L_EffAlcMax"), 3020, -140);
        DGRBP::Connect(MaxAM->GetReturnValuePin(), SetEffAM->FindPin(TEXT("L_EffAlcMax")));

        UK2Node_VariableGet* GetEffAM = DGRBP::AddLocalVarGet(G, G, TEXT("L_EffAlcMax"), 2880, 120);
        UK2Node_CallFunction* AddAM = WireMapAdd(G, TEXT("PlayerAlcoholMaxByKey"), InKey, GetEffAM->FindPin(TEXT("L_EffAlcMax")), nullptr, 3040, 0);

        // Add ONLY positive level-up LP delta Max(0, NewMaxLP - OldMaxLP) so spent Iron Will LP never regenerates on XP gain
        UK2Node_CallFunction* FindLP = WireMapFind(G, TEXT("PlayerCurrentLPByKey"), InKey, 3160, 180);
        UK2Node_CallFunction* SubLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 3160, 280);
        DGRBP::Connect(CalcL->FindPin(TEXT("LP")), SubLP->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OldMaxLP"), 2980, 320)->FindPin(TEXT("L_OldMaxLP")), SubLP->FindPin(TEXT("B")));
        UK2Node_CallFunction* DeltaLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 3340, 280);
        DGRBP::Connect(SubLP->GetReturnValuePin(), DeltaLP->FindPin(TEXT("A")));
        DeltaLP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* NewLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3500, 220);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), NewLP->FindPin(TEXT("A")));
        DGRBP::Connect(DeltaLP->GetReturnValuePin(), NewLP->FindPin(TEXT("B")));
        UK2Node_CallFunction* AddLP = WireMapAdd(G, TEXT("PlayerCurrentLPByKey"), InKey, NewLP->GetReturnValuePin(), nullptr, 3660, 0);

        UK2Node_FunctionResult* Res = MakeResultNode(G, 4000, 0);
        UEdGraphPin* OXP = Res->CreateUserDefinedPin(TEXT("NewTotalXP"), IntT, EGPD_Input);
        UEdGraphPin* OLv = Res->CreateUserDefinedPin(TEXT("NewLevel"), IntT, EGPD_Input);
        UEdGraphPin* OAM = Res->CreateUserDefinedPin(TEXT("NewAlcoholMax"), IntT, EGPD_Input);
        UEdGraphPin* OTC = Res->CreateUserDefinedPin(TEXT("NewTrickCount"), IntT, EGPD_Input);
        UEdGraphPin* OHL = Res->CreateUserDefinedPin(TEXT("NewHandLimit"), IntT, EGPD_Input);
        // IMPORTANT: Return BASE CalcL.AlcoholMax on NewAlcoholMax so BattleCore's
        // DeltaAlc = NewAlcoholMax - OldBaseAlc is 0 when level didn't change (prevents +6/+6/+6 soul bonus inflation!)
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_NewXP"), 3800, 140)->FindPin(TEXT("L_NewXP")), OXP);
        DGRBP::Connect(CalcL->FindPin(TEXT("Level")), OLv);
        DGRBP::Connect(CalcL->FindPin(TEXT("AlcoholMax")), OAM);
        DGRBP::Connect(CalcL->FindPin(TEXT("TrickCount")), OTC);
        DGRBP::Connect(CalcL->FindPin(TEXT("HandLimit")), OHL);

        UK2Node_CallFunction* SyncXP = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 3820, 0);
        DGRBP::Connect(InKey, SyncXP->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, SetOX); DGRBP::Exec(SetOX, CalcOld);
        DGRBP::Exec(CalcOld, SetOLP); DGRBP::Exec(SetOLP, QueueXP); DGRBP::Exec(QueueXP,StorePending,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(StorePending,SetNX);DGRBP::Exec(QueueXP,SetNX,UEdGraphSchema_K2::PN_Else); DGRBP::Exec(SetNX, AddX);
        DGRBP::Exec(AddX, CalcL); DGRBP::Exec(CalcL, AddLv); DGRBP::Exec(AddLv, SetBaseAM);
        DGRBP::Exec(SetBaseAM, BrSMXP);
        DGRBP::Exec(BrSMXP, GetSXP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetSXP, SetEffAM);
        DGRBP::Exec(SetEffAM, AddAM);
        DGRBP::Exec(BrSMXP, AddAM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(AddAM, AddLP);
        DGRBP::Exec(AddLP, SyncXP);

        // Bug #2: If NewLevel > OldLevel, notify owner's BP_DGR_PlayerBridge -> Client_NotifyLiverLevelUp
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PSArr"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_CallFunction* LvUpCmp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3820, 260);
        DGRBP::Connect(CalcL->FindPin(TEXT("Level")), LvUpCmp->FindPin(TEXT("A")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("Level")), LvUpCmp->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLvUp = DGRBP::AddBranch(G, 3960, 0);
        DGRBP::Exec(SyncXP, BrLvUp);
        DGRBP::Connect(LvUpCmp->GetReturnValuePin(), BrLvUp->GetConditionPin());

        UK2Node_VariableGet* GetBrM = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 4120, -140);
        UK2Node_CallFunction* GetK = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 4220, -220);
        DGRBP::Connect(GetBrM->FindPin(TEXT("PlayerBridges")), GetK->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_PSArr"), 4420, -220);
        DGRBP::Connect(GetK->FindPin(TEXT("Keys")), SetArr->FindPin(TEXT("L_PSArr")));
        UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4600, -220);
        InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrLvUp, GetK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetK, SetArr); DGRBP::Exec(SetArr, InitI);

        UK2Node_VariableGet* GArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_PSArr"), 4760, -80);
        UK2Node_CallArrayFunction* ALen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 4900, -80);
        DGRBP::Connect(GArr->FindPin(TEXT("L_PSArr")), ALen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 4760, -140);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 5040, -100);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ALen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 5180, -220);
        DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetPS = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 5340, -80);
        DGRBP::Connect(GArr->FindPin(TEXT("L_PSArr")), GetPS->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetPS->FindPin(TEXT("Index")));
        UK2Node_CallFunction* ResK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForPS"), 5520, -80);
        DGRBP::Connect(GetPS->FindPin(TEXT("Item")), ResK->FindPin(TEXT("TargetPS")));
        UK2Node_CallFunction* EqK = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 5720, -80);
        DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), EqK->FindPin(TEXT("A")));
        DGRBP::Connect(InKey, EqK->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrM = DGRBP::AddBranch(G, 5880, -220);
        DGRBP::Exec(BrL, BrM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqK->GetReturnValuePin(), BrM->GetConditionPin());

        UK2Node_CallFunction* FindBr = WireMapFind(G, TEXT("PlayerBridges"), GetPS->FindPin(TEXT("Item")), 6060, -80);
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6220, -80);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), ValBr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 6360, -220);
        DGRBP::Exec(BrM, BrV, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBr->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_CallFunction* NotifyLv = DGRBP::AddCall(G, BridgeClass, TEXT("Client_NotifyLiverLevelUp"), 6580, -260);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), NotifyLv->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcOld->FindPin(TEXT("Level")),        NotifyLv->FindPin(TEXT("OldLevel")));
        DGRBP::Connect(CalcL->FindPin(TEXT("Level")),          NotifyLv->FindPin(TEXT("NewLevel")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("AlcoholMax")),   NotifyLv->FindPin(TEXT("OldAlcMax")));
        DGRBP::Connect(CalcL->FindPin(TEXT("AlcoholMax")),     NotifyLv->FindPin(TEXT("NewAlcMax")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("HandLimit")),    NotifyLv->FindPin(TEXT("OldHandLim")));
        DGRBP::Connect(CalcL->FindPin(TEXT("HandLimit")),      NotifyLv->FindPin(TEXT("NewHandLim")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("TrickCount")),   NotifyLv->FindPin(TEXT("OldTricks")));
        DGRBP::Connect(CalcL->FindPin(TEXT("TrickCount")),     NotifyLv->FindPin(TEXT("NewTricks")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("LP")),           NotifyLv->FindPin(TEXT("OldLP")));
        DGRBP::Connect(CalcL->FindPin(TEXT("LP")),             NotifyLv->FindPin(TEXT("NewLP")));
        DGRBP::Connect(CalcOld->FindPin(TEXT("SoulCapacity")), NotifyLv->FindPin(TEXT("OldSoulCap")));
        DGRBP::Connect(CalcL->FindPin(TEXT("SoulCapacity")),   NotifyLv->FindPin(TEXT("NewSoulCap")));
        DGRBP::Exec(BrV, NotifyLv, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6600, -80);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 6780, -140);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(NotifyLv, SetI);
        DGRBP::Exec(BrV, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrM, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrL);

        Res->NodePosX = 5400; Res->NodePosY = 120;
        DGRBP::Exec(BrLvUp, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrL, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 6. GetPlayerRoundPenalties / SetPlayerRoundPenalties
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerRoundPenalties"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FRun = WireMapFind(G, TEXT("PlayerRunAlcPenaltyByKey"), InKey, 560, 40);
        UK2Node_CallFunction* FP = WireMapFind(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, 560, 120);
        UK2Node_CallFunction* TotP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 740, 80);
        DGRBP::Connect(FRun->FindPin(TEXT("Value")), TotP->FindPin(TEXT("A")));
        DGRBP::Connect(FP->FindPin(TEXT("Value")), TotP->FindPin(TEXT("B")));
        UK2Node_CallFunction* FI = WireMapFind(G, TEXT("PlayerIcepickCountByKey"), InKey, 560, 220);
        UK2Node_CallFunction* FB = WireMapFind(G, TEXT("PlayerIronWillBlockedByKey"), InKey, 560, 320);
        UK2Node_FunctionResult* Res = MakeResultNode(G, 940, 0);
        DGRBP::Connect(TotP->GetReturnValuePin(), Res->CreateUserDefinedPin(TEXT("Penalty"), IntT, EGPD_Input));
        DGRBP::Connect(FI->FindPin(TEXT("Value")), Res->CreateUserDefinedPin(TEXT("IcepickCount"), IntT, EGPD_Input));
        DGRBP::Connect(FB->FindPin(TEXT("Value")), Res->CreateUserDefinedPin(TEXT("bIronWillBlocked"), BoolT, EGPD_Input));
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, Res);
    }
    // AddPlayerRunAlcPenalty(PlayerKey, Delta) — Cool Off (0003), persists across rounds in same run
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AddPlayerRunAlcPenalty"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InD = Entry->CreateUserDefinedPin(TEXT("Delta"), IntT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FRun = WireMapFind(G, TEXT("PlayerRunAlcPenaltyByKey"), InKey, 480, 120);
        UK2Node_CallFunction* Sum = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 660, 120);
        DGRBP::Connect(FRun->FindPin(TEXT("Value")), Sum->FindPin(TEXT("A")));
        DGRBP::Connect(InD, Sum->FindPin(TEXT("B")));
        UK2Node_CallFunction* AddR = WireMapAdd(G, TEXT("PlayerRunAlcPenaltyByKey"), InKey, Sum->GetReturnValuePin(), nullptr, 860, 0);
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, AddR);
    }
    // AddPlayerRoundAlcPenalty(PlayerKey, Delta) — Femme's Blessing (0017), cleared at end/start of every round
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AddPlayerRoundAlcPenalty"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InD = Entry->CreateUserDefinedPin(TEXT("Delta"), IntT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* FRnd = WireMapFind(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, 480, 120);
        UK2Node_CallFunction* Sum = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 660, 120);
        DGRBP::Connect(FRnd->FindPin(TEXT("Value")), Sum->FindPin(TEXT("A")));
        DGRBP::Connect(InD, Sum->FindPin(TEXT("B")));
        UK2Node_CallFunction* AddR = WireMapAdd(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, Sum->GetReturnValuePin(), nullptr, 860, 0);
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, AddR);
    }
    // ClearPlayerRoundAlcPenalty(PlayerKey) — clears ONLY round penalty (0017), preserves Cool Off run penalty (0003)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearPlayerRoundAlcPenalty"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* AddR = WireMapAdd(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, nullptr, TEXT("0"), 560, 0);
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, AddR);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerRoundPenalties"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InPen = Entry->CreateUserDefinedPin(TEXT("Penalty"), IntT, EGPD_Output);
        UEdGraphPin* InIce = Entry->CreateUserDefinedPin(TEXT("IcepickCount"), IntT, EGPD_Output);
        UEdGraphPin* InBlk = Entry->CreateUserDefinedPin(TEXT("bIronWillBlocked"), BoolT, EGPD_Output);

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* AP = WireMapAdd(G, TEXT("PlayerRoundAlcPenaltyByKey"), InKey, InPen, nullptr, 560, 0);
        UK2Node_CallFunction* AI = WireMapAdd(G, TEXT("PlayerIcepickCountByKey"), InKey, InIce, nullptr, 860, 0);
        UK2Node_CallFunction* AB = WireMapAdd(G, TEXT("PlayerIronWillBlockedByKey"), InKey, InBlk, nullptr, 1160, 0);
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, AP); DGRBP::Exec(AP, AI); DGRBP::Exec(AI, AB);
    }

    // -------------------------------------------------------------------------
    // 7. GetPlayerSkillRank(PlayerKey, SkillID) -> Rank (0..3) & SetPlayerSkillRank(PlayerKey, SkillID, Rank)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerSkillRank"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InSID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));

        UK2Node_CallFunction* Col = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 420, 140);
        DGRBP::Connect(InKey, Col->FindPin(TEXT("A")));
        Col->FindPin(TEXT("B"))->DefaultValue = TEXT(":");
        UK2Node_CallFunction* SStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 420, 220);
        DGRBP::Connect(InSID, SStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* CKey = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 620, 160);
        DGRBP::Connect(Col->GetReturnValuePin(), CKey->FindPin(TEXT("A")));
        DGRBP::Connect(SStr->GetReturnValuePin(), CKey->FindPin(TEXT("B")));

        UK2Node_CallFunction* FindR = WireMapFind(G, TEXT("PlayerCardRankByKey"), CKey->GetReturnValuePin(), 880, 160);
        UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 1100, 160);
        DGRBP::Connect(FindR->FindPin(TEXT("Value")), ClampR->FindPin(TEXT("Value")));
        ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("3");

        UK2Node_FunctionResult* Res = MakeResultNode(G, 1340, 0);
        DGRBP::Connect(ClampR->GetReturnValuePin(), Res->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Input));
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, Res);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerSkillRank"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InSID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
        UEdGraphPin* InRk = Entry->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 220, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));

        UK2Node_CallFunction* Col = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 420, 140);
        DGRBP::Connect(InKey, Col->FindPin(TEXT("A")));
        Col->FindPin(TEXT("B"))->DefaultValue = TEXT(":");
        UK2Node_CallFunction* SStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 420, 220);
        DGRBP::Connect(InSID, SStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* CKey = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 620, 160);
        DGRBP::Connect(Col->GetReturnValuePin(), CKey->FindPin(TEXT("A")));
        DGRBP::Connect(SStr->GetReturnValuePin(), CKey->FindPin(TEXT("B")));

        UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 620, 280);
        DGRBP::Connect(InRk, ClampR->FindPin(TEXT("Value")));
        ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* AddR = WireMapAdd(G, TEXT("PlayerCardRankByKey"), CKey->GetReturnValuePin(), ClampR->GetReturnValuePin(), nullptr, 920, 0);
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, AddR);
    }

    // -------------------------------------------------------------------------
    // 8. GetPlayerHandArrays(PlayerKey) -> (Cards: TArray<int32>, Sealed: TArray<bool>, Remain: TArray<int32>)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerHandArrays"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Cards"), IntArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Sealed"), BoolArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Remain"), IntArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CStr"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_SStr"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_RStr"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 200, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));

        auto ParseToLoc = [&](const TCHAR* MapName, const TCHAR* LocArr, int32 X) {
            UK2Node_CallFunction* Fnd = WireMapFind(G, MapName, InKey, X - 120, 180);
            UK2Node_CallFunction* Prs = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), X + 80, 180);
            DGRBP::Connect(Fnd->FindPin(TEXT("Value")), Prs->FindPin(TEXT("SourceString")));
            Prs->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT(",");
            Prs->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("true");
            UK2Node_VariableSet* SetL = DGRBP::AddLocalVarSet(G, G, LocArr, X + 280, 0);
            DGRBP::Connect(Prs->GetReturnValuePin(), SetL->FindPin(LocArr));
            return SetL;
        };
        UK2Node_VariableSet* PC = ParseToLoc(TEXT("PlayerHandCardsByKey"), TEXT("L_CStr"), 620);
        UK2Node_VariableSet* PS = ParseToLoc(TEXT("PlayerHandSealedByKey"), TEXT("L_SStr"), 1120);
        UK2Node_VariableSet* PR = ParseToLoc(TEXT("PlayerHandRemainByKey"), TEXT("L_RStr"), 1620);
        DGRBP::Exec(Entry, Ensure); DGRBP::Exec(Ensure, PC); DGRBP::Exec(PC, PS); DGRBP::Exec(PS, PR);

        UK2Node_VariableGet* GCStr = DGRBP::AddLocalVarGet(G, G, TEXT("L_CStr"), 2020, 180);
        UK2Node_CallArrayFunction* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2200, 180);
        DGRBP::Connect(GCStr->FindPin(TEXT("L_CStr")), CLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2200, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2380, 140);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(CLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2560, 0);
        DGRBP::Exec(PR, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Cards[i] = Conv_StringToInt(L_CStr[i])
        UK2Node_CallArrayFunction* GetCI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2760, 160);
        DGRBP::Connect(GCStr->FindPin(TEXT("L_CStr")), GetCI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetCI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* CInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 2960, 160);
        DGRBP::Connect(GetCI->FindPin(TEXT("Item")), CInt->FindPin(TEXT("InString")));
        UK2Node_CallArrayFunction* AddC = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3160, -40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 3000, -120)->FindPin(TEXT("L_Cards")), AddC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CInt->GetReturnValuePin(), AddC->FindPin(TEXT("NewItem")));

        // Sealed[i] = (i < L_SStr.Num()) ? (L_SStr[i] == "1") : false
        UK2Node_VariableGet* GSStr = DGRBP::AddLocalVarGet(G, G, TEXT("L_SStr"), 3160, 260);
        UK2Node_CallArrayFunction* SLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3340, 260);
        DGRBP::Connect(GSStr->FindPin(TEXT("L_SStr")), SLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3520, 260);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), HasS->FindPin(TEXT("A")));
        DGRBP::Connect(SLen->GetReturnValuePin(), HasS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrHasS = DGRBP::AddBranch(G, 3440, -40);
        DGRBP::Exec(BrLoop, AddC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddC, BrHasS);
        DGRBP::Connect(HasS->GetReturnValuePin(), BrHasS->GetConditionPin());

        UK2Node_CallArrayFunction* GetSI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3680, 180);
        DGRBP::Connect(GSStr->FindPin(TEXT("L_SStr")), GetSI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetSI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* IsS1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 3880, 180);
        DGRBP::Connect(GetSI->FindPin(TEXT("Item")), IsS1->FindPin(TEXT("A")));
        IsS1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallArrayFunction* AddST = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3760, -100);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Sealed"), 3600, -180)->FindPin(TEXT("L_Sealed")), AddST->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(IsS1->GetReturnValuePin(), AddST->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddSF = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3760, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Sealed"), 3600, 100)->FindPin(TEXT("L_Sealed")), AddSF->FindPin(TEXT("TargetArray")));
        AddSF->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrHasS, AddST, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrHasS, AddSF, UEdGraphSchema_K2::PN_Else);

        // Remain[i] = (i < L_RStr.Num()) ? Conv_StringToInt(L_RStr[i]) : 0
        UK2Node_VariableGet* GRStr = DGRBP::AddLocalVarGet(G, G, TEXT("L_RStr"), 4020, 280);
        UK2Node_CallArrayFunction* RLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 4200, 280);
        DGRBP::Connect(GRStr->FindPin(TEXT("L_RStr")), RLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 4380, 280);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), HasR->FindPin(TEXT("A")));
        DGRBP::Connect(RLen->GetReturnValuePin(), HasR->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrHasR = DGRBP::AddBranch(G, 4120, -40);
        DGRBP::Exec(AddST, BrHasR);
        DGRBP::Exec(AddSF, BrHasR);
        DGRBP::Connect(HasR->GetReturnValuePin(), BrHasR->GetConditionPin());

        UK2Node_CallArrayFunction* GetRI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 4400, 180);
        DGRBP::Connect(GRStr->FindPin(TEXT("L_RStr")), GetRI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetRI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* RInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 4600, 180);
        DGRBP::Connect(GetRI->FindPin(TEXT("Item")), RInt->FindPin(TEXT("InString")));
        UK2Node_CallArrayFunction* AddRT = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 4460, -100);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Remain"), 4300, -180)->FindPin(TEXT("L_Remain")), AddRT->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(RInt->GetReturnValuePin(), AddRT->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddRF = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 4460, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Remain"), 4300, 100)->FindPin(TEXT("L_Remain")), AddRF->FindPin(TEXT("TargetArray")));
        AddRF->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrHasR, AddRT, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrHasR, AddRF, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4800, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4960, -40);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(AddRT, SetI); DGRBP::Exec(AddRF, SetI);
        DGRBP::Exec(SetI, BrLoop);

        UK2Node_FunctionResult* Res = MakeResultNode(G, 2900, 400);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 2680, 440)->FindPin(TEXT("L_Cards")),
                       Res->CreateUserDefinedPin(TEXT("Cards"), IntArrT, EGPD_Input));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Sealed"), 2680, 500)->FindPin(TEXT("L_Sealed")),
                       Res->CreateUserDefinedPin(TEXT("Sealed"), BoolArrT, EGPD_Input));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Remain"), 2680, 560)->FindPin(TEXT("L_Remain")),
                       Res->CreateUserDefinedPin(TEXT("Remain"), IntArrT, EGPD_Input));
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 9. SetPlayerHandArrays(PlayerKey, Cards, Sealed, Remain)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerHandArrays"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UEdGraphPin* InCards = Entry->CreateUserDefinedPin(TEXT("Cards"), IntArrT, EGPD_Output);
        UEdGraphPin* InSealed = Entry->CreateUserDefinedPin(TEXT("Sealed"), BoolArrT, EGPD_Output);
        UEdGraphPin* InRemain = Entry->CreateUserDefinedPin(TEXT("Remain"), IntArrT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CS"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_SS"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_RS"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 200, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Entry, Ensure);

        UK2Node_CallArrayFunction* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 460, 180);
        DGRBP::Connect(InCards, CLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 460, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 640, 140);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(CLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(Ensure, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Push IntToString(Cards[i])
        UK2Node_CallArrayFunction* GetCI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1020, 160);
        DGRBP::Connect(InCards, GetCI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetCI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* C2S = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 1220, 160);
        DGRBP::Connect(GetCI->FindPin(TEXT("Item")), C2S->FindPin(TEXT("InInt")));
        UK2Node_CallArrayFunction* AddCS = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1420, -40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CS"), 1260, -120)->FindPin(TEXT("L_CS")), AddCS->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(C2S->GetReturnValuePin(), AddCS->FindPin(TEXT("NewItem")));

        // Push Sealed[i] ? "1" : "0" (guarded by Sealed.Num())
        UK2Node_CallArrayFunction* SLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1420, 260);
        DGRBP::Connect(InSealed, SLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1600, 260);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), HasS->FindPin(TEXT("A")));
        DGRBP::Connect(SLen->GetReturnValuePin(), HasS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrHasS = DGRBP::AddBranch(G, 1700, -40);
        DGRBP::Exec(BrLoop, AddCS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddCS, BrHasS);
        DGRBP::Connect(HasS->GetReturnValuePin(), BrHasS->GetConditionPin());

        UK2Node_CallArrayFunction* GetSI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1920, 180);
        DGRBP::Connect(InSealed, GetSI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetSI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* SelS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2120, 180);
        SelS->FindPin(TEXT("A"))->DefaultValue = TEXT("1");
        SelS->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        DGRBP::Connect(GetSI->FindPin(TEXT("Item")), SelS->FindPin(TEXT("bPickA")));
        UK2Node_CallArrayFunction* AddSST = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2040, -100);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_SS"), 1880, -180)->FindPin(TEXT("L_SS")), AddSST->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SelS->GetReturnValuePin(), AddSST->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddSSF = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2040, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_SS"), 1880, 100)->FindPin(TEXT("L_SS")), AddSSF->FindPin(TEXT("TargetArray")));
        AddSSF->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrHasS, AddSST, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrHasS, AddSSF, UEdGraphSchema_K2::PN_Else);

        // Push IntToString(Remain[i]) (guarded by Remain.Num())
        UK2Node_CallArrayFunction* RLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2340, 260);
        DGRBP::Connect(InRemain, RLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2520, 260);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), HasR->FindPin(TEXT("A")));
        DGRBP::Connect(RLen->GetReturnValuePin(), HasR->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrHasR = DGRBP::AddBranch(G, 2400, -40);
        DGRBP::Exec(AddSST, BrHasR); DGRBP::Exec(AddSSF, BrHasR);
        DGRBP::Connect(HasR->GetReturnValuePin(), BrHasR->GetConditionPin());

        UK2Node_CallArrayFunction* GetRI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2640, 180);
        DGRBP::Connect(InRemain, GetRI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetRI->FindPin(TEXT("Index")));
        UK2Node_CallFunction* R2S = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2840, 180);
        DGRBP::Connect(GetRI->FindPin(TEXT("Item")), R2S->FindPin(TEXT("InInt")));
        UK2Node_CallArrayFunction* AddRST = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2740, -100);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_RS"), 2580, -180)->FindPin(TEXT("L_RS")), AddRST->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(R2S->GetReturnValuePin(), AddRST->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddRSF = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2740, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_RS"), 2580, 100)->FindPin(TEXT("L_RS")), AddRSF->FindPin(TEXT("TargetArray")));
        AddRSF->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrHasR, AddRST, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrHasR, AddRSF, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3060, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3220, -40);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(AddRST, SetI); DGRBP::Exec(AddRSF, SetI);
        DGRBP::Exec(SetI, BrLoop);

        // After loop: JoinStringArray -> Map_Add into PlayerHand*ByKey
        auto JoinAndStore = [&](const TCHAR* LocArr, const TCHAR* MapName, int32 X) {
            UK2Node_CallFunction* Jn = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"), X - 140, 560);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, LocArr, X - 320, 560)->FindPin(LocArr), Jn->FindPin(TEXT("SourceArray")));
            Jn->FindPin(TEXT("Separator"))->DefaultValue = TEXT(",");
            return WireMapAdd(G, MapName, InKey, Jn->GetReturnValuePin(), nullptr, X + 80, 420);
        };
        UK2Node_CallFunction* StC = JoinAndStore(TEXT("L_CS"), TEXT("PlayerHandCardsByKey"), 1200);
        UK2Node_CallFunction* StS = JoinAndStore(TEXT("L_SS"), TEXT("PlayerHandSealedByKey"), 1720);
        UK2Node_CallFunction* StR = JoinAndStore(TEXT("L_RS"), TEXT("PlayerHandRemainByKey"), 2240);
        UK2Node_CallFunction* StInit = WireMapAdd(G, TEXT("PlayerHandInitializedByKey"), InKey, nullptr, TEXT("true"), 2640, 420);
        DGRBP::Exec(BrLoop, StC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(StC, StS);
        DGRBP::Exec(StS, StR);
        DGRBP::Exec(StR, StInit);
    }

    // -------------------------------------------------------------------------
    // 10. InitPlayerHandIfEmpty(PlayerKey: FString)
    //     Builds initial hand via DeckAndRules->BuildInitialHand ONCE per round (gated by PlayerHandInitializedByKey,
    //     preventing stand-up + re-seat infinite hand refill after legitimately playing out all cards).
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("InitPlayerHandIfEmpty"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_InitC"), IntArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_InitS"), BoolArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_InitR"), IntArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_SoulHLimB"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_SoulDrawB"), IntT, TEXT("0"));

        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 200, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(Entry, Ensure);

        UK2Node_CallFunction* FindInit = WireMapFind(G, TEXT("PlayerHandInitializedByKey"), InKey, 520, 160);
        UK2Node_CallFunction* AlreadyInit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 740, 160);
        DGRBP::Connect(FindInit->GetReturnValuePin(), AlreadyInit->FindPin(TEXT("A")));
        DGRBP::Connect(FindInit->FindPin(TEXT("Value")), AlreadyInit->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotInit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 920, 160);
        DGRBP::Connect(AlreadyInit->GetReturnValuePin(), NotInit->FindPin(TEXT("A")));

        UK2Node_VariableGet* GetDeck = DGRBP::AddVarGet(G, TEXT("DeckAndRules"), 760, 260);
        UK2Node_CallFunction* ValD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 960, 260);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), ValD->FindPin(TEXT("Object")));

        UK2Node_IfThenElse* BrNotInit = DGRBP::AddBranch(G, 1140, 0);
        DGRBP::Exec(Ensure, BrNotInit);
        DGRBP::Connect(NotInit->GetReturnValuePin(), BrNotInit->GetConditionPin());

        UK2Node_IfThenElse* BrDeckValid = DGRBP::AddBranch(G, 1320, 0);
        DGRBP::Exec(BrNotInit, BrDeckValid, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValD->GetReturnValuePin(), BrDeckValid->GetConditionPin());

        UK2Node_CallFunction* LogNoDeck = DGRBP::AddPrint(
            G, TEXT("[DGR ERROR] InitPlayerHandIfEmpty: DeckAndRules is invalid, skipping hand init"), 1480, 260, false);
        DGRBP::Exec(BrDeckValid, LogNoDeck, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* GetXP = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 1480, 0);
        DGRBP::Connect(InKey, GetXP->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableGet* GetHard = DGRBP::AddVarGet(G, TEXT("bHardMode"), 1540, 180);
        UK2Node_CallFunction* CalcLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 1720, 0);
        DGRBP::Connect(GetXP->FindPin(TEXT("TotalXP")), CalcLv->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(GetHard->FindPin(TEXT("bHardMode")), CalcLv->FindPin(TEXT("bHardMode")));

        // Apply Silver/Gold HandLimitBonus and Blessed01 BlessedDrawBonus if SoulAndRabbitManager is valid
        UK2Node_VariableGet* GetSMH = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 1920, 220);
        UK2Node_CallFunction* ValSMH = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2080, 220);
        DGRBP::Connect(GetSMH->FindPin(TEXT("SoulAndRabbitManager")), ValSMH->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMH = DGRBP::AddBranch(G, 1980, 0);
        DGRBP::Connect(ValSMH->GetReturnValuePin(), BrSMH->GetConditionPin());

        UK2Node_CallFunction* GetSoulB = DGRBP::AddCall(G, SoulMgrClass, TEXT("GetPlayerSoulStatBonuses"), 2160, -120);
        DGRBP::Connect(GetSMH->FindPin(TEXT("SoulAndRabbitManager")), GetSoulB->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InKey, GetSoulB->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetSHB = DGRBP::AddLocalVarSet(G, G, TEXT("L_SoulHLimB"), 2380, -160);
        DGRBP::Connect(GetSoulB->FindPin(TEXT("HandLimitBonus")), SetSHB->FindPin(TEXT("L_SoulHLimB")));
        UK2Node_VariableSet* SetSDB = DGRBP::AddLocalVarSet(G, G, TEXT("L_SoulDrawB"), 2380, -60);
        DGRBP::Connect(GetSoulB->FindPin(TEXT("BlessedDrawBonus")), SetSDB->FindPin(TEXT("L_SoulDrawB")));

        UK2Node_CallFunction* EffHLim = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2380, 140);
        DGRBP::Connect(CalcLv->FindPin(TEXT("HandLimit")), EffHLim->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_SoulHLimB"), 2200, 140)->FindPin(TEXT("L_SoulHLimB")), EffHLim->FindPin(TEXT("B")));

        UK2Node_CallFunction* BuildH = DGRBP::AddCall(G, DeckClass, TEXT("BuildInitialHand"), 2560, 0);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), BuildH->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLv->FindPin(TEXT("TrickCount")), BuildH->FindPin(TEXT("TrickCount")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_SoulDrawB"), 2380, 220)->FindPin(TEXT("L_SoulDrawB")), BuildH->FindPin(TEXT("TrickCountBonus")));
        DGRBP::Connect(EffHLim->GetReturnValuePin(), BuildH->FindPin(TEXT("HandLimit")));
        DGRBP::Exec(BrDeckValid, GetXP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetXP, CalcLv);
        DGRBP::Exec(CalcLv, BrSMH);
        DGRBP::Exec(BrSMH, GetSoulB, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetSoulB, SetSHB);
        DGRBP::Exec(SetSHB, SetSDB);
        DGRBP::Exec(SetSDB, BuildH);
        DGRBP::Exec(BrSMH, BuildH, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetIC = DGRBP::AddLocalVarSet(G, G, TEXT("L_InitC"), 2820, 0);
        DGRBP::Connect(BuildH->FindPin(TEXT("InitialCards")), SetIC->FindPin(TEXT("L_InitC")));
        DGRBP::Exec(BuildH, SetIC);

        // Fill L_InitS (false) and L_InitR (0) to match L_InitC.Num()
        UK2Node_VariableGet* GIC = DGRBP::AddLocalVarGet(G, G, TEXT("L_InitC"), 2340, 180);
        UK2Node_CallArrayFunction* ICLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2520, 180);
        DGRBP::Connect(GIC->FindPin(TEXT("L_InitC")), ICLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2520, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2700, 140);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ICLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 2880, 0);
        DGRBP::Exec(SetIC, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* AddS = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3120, -40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InitS"), 2960, -120)->FindPin(TEXT("L_InitS")), AddS->FindPin(TEXT("TargetArray")));
        AddS->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("false");
        UK2Node_CallArrayFunction* AddR = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3360, -40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InitR"), 3200, -120)->FindPin(TEXT("L_InitR")), AddR->FindPin(TEXT("TargetArray")));
        AddR->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3580, 100);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3740, -40);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrL, AddS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddS, AddR); DGRBP::Exec(AddR, SetI); DGRBP::Exec(SetI, BrL);

        UK2Node_CallFunction* SaveH = DGRBP::AddSelfCall(G, TEXT("SetPlayerHandArrays"), 3160, 260);
        DGRBP::Connect(InKey, SaveH->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(GIC->FindPin(TEXT("L_InitC")), SaveH->FindPin(TEXT("Cards")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InitS"), 2920, 320)->FindPin(TEXT("L_InitS")), SaveH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InitR"), 2920, 380)->FindPin(TEXT("L_InitR")), SaveH->FindPin(TEXT("Remain")));
        DGRBP::Exec(BrL, SaveH, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 11. MarkPlayerParticipatedInRound(PlayerKey: FString)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("MarkPlayerParticipatedInRound"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), StrT, EGPD_Output);
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 200, 0);
        DGRBP::Connect(InKey, Ensure->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* AddP = WireMapAdd(G, TEXT("PlayerParticipatedRoundByKey"), InKey, nullptr, TEXT("true"), 560, 0);
        DGRBP::Exec(Entry, Ensure);
        DGRBP::Exec(Ensure, AddP);
    }

    // -------------------------------------------------------------------------
    // 12. AwardVictoryToParticipants(RewardCoins: int32, WonLevel: int32)
    //     100% reward & cash-out eligibility to every participant in PlayerParticipatedRoundByKey, 0 to non-participants
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AwardVictoryToParticipants"), Entry);
        UEdGraphPin* InRew = Entry->CreateUserDefinedPin(TEXT("RewardCoins"), IntT, EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("WonLevel"), IntT, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CurK"), StrT, TEXT(""));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PlayerRew"), IntT, TEXT("0"));

        UK2Node_VariableGet* GetPMap = DGRBP::AddVarGet(G, TEXT("PlayerParticipatedRoundByKey"), 160, 160);
        UK2Node_CallFunction* MKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 360, 0);
        DGRBP::Connect(GetPMap->FindPin(TEXT("PlayerParticipatedRoundByKey")), MKeys->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetKs = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 620, 0);
        DGRBP::Connect(MKeys->FindPin(TEXT("Keys")), SetKs->FindPin(TEXT("L_Keys")));
        DGRBP::Exec(Entry, MKeys);
        DGRBP::Exec(MKeys, SetKs);

        UK2Node_VariableGet* GKs = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 820, 180);
        UK2Node_CallArrayFunction* KLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1000, 180);
        DGRBP::Connect(GKs->FindPin(TEXT("L_Keys")), KLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1000, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1180, 140);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(KLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1360, 0);
        DGRBP::Exec(SetKs, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetK = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1560, 180);
        DGRBP::Connect(GKs->FindPin(TEXT("L_Keys")), GetK->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetK->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetCK = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurK"), 1760, -40);
        DGRBP::Connect(GetK->FindPin(TEXT("Item")), SetCK->FindPin(TEXT("L_CurK")));
        DGRBP::Exec(BrL, SetCK, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* CKPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_CurK"), 1960, 160)->FindPin(TEXT("L_CurK"));
        UK2Node_CallFunction* FindP = WireMapFind(G, TEXT("PlayerParticipatedRoundByKey"), CKPin, 2140, 160);
        UK2Node_IfThenElse* BrPart = DGRBP::AddBranch(G, 2360, -40);
        DGRBP::Exec(SetCK, BrPart);
        DGRBP::Connect(FindP->FindPin(TEXT("Value")), BrPart->GetConditionPin());

        // Participant == true: HellCoins += floor(RewardCoins * PersonalMiserMult), PlayerParticipatedWonByKey = true, sync bridge
        UK2Node_VariableSet* InitPRew = DGRBP::AddLocalVarSet(G, G, TEXT("L_PlayerRew"), 2480, -80);
        DGRBP::Connect(InRew, InitPRew->FindPin(TEXT("L_PlayerRew")));

        UK2Node_VariableGet* GetSMV = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 2480, 220);
        UK2Node_CallFunction* ValSMV = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2640, 220);
        DGRBP::Connect(GetSMV->FindPin(TEXT("SoulAndRabbitManager")), ValSMV->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMV = DGRBP::AddBranch(G, 2580, -80);
        DGRBP::Connect(ValSMV->GetReturnValuePin(), BrSMV->GetConditionPin());

        UK2Node_CallFunction* GetMultV = DGRBP::AddCall(G, SoulMgrClass, TEXT("GetPlayerVictoryCoinMult"), 2720, -220);
        DGRBP::Connect(GetSMV->FindPin(TEXT("SoulAndRabbitManager")), GetMultV->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CKPin, GetMultV->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* RewF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 2860, -140);
        DGRBP::Connect(InRew, RewF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* MulF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3000, -160);
        DGRBP::Connect(RewF->GetReturnValuePin(), MulF->FindPin(TEXT("A")));
        DGRBP::Connect(GetMultV->GetReturnValuePin(), MulF->FindPin(TEXT("B")));
        UK2Node_CallFunction* FlrRew = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 3140, -160);
        DGRBP::Connect(MulF->GetReturnValuePin(), FlrRew->FindPin(TEXT("A")));
        UK2Node_VariableSet* SetPRewM = DGRBP::AddLocalVarSet(G, G, TEXT("L_PlayerRew"), 3040, -240);
        DGRBP::Connect(FlrRew->GetReturnValuePin(), SetPRewM->FindPin(TEXT("L_PlayerRew")));

        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 2800, -80);
        DGRBP::Connect(CKPin, GetC->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* AddRew = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2980, 80);
        DGRBP::Connect(GetC->FindPin(TEXT("Coins")), AddRew->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PlayerRew"), 2820, 120)->FindPin(TEXT("L_PlayerRew")), AddRew->FindPin(TEXT("B")));
        UK2Node_CallFunction* SetW = WireMapAdd(G, TEXT("PlayerParticipatedWonByKey"), CKPin, nullptr, TEXT("true"), 3040, -80);
        UK2Node_CallFunction* SetC = DGRBP::AddSelfCall(G, TEXT("SetPlayerCoins"), 3340, -80);
        DGRBP::Connect(CKPin, SetC->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(AddRew->GetReturnValuePin(), SetC->FindPin(TEXT("NewCoins")));

        DGRBP::Exec(BrPart, InitPRew, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(InitPRew, BrSMV);
        DGRBP::Exec(BrSMV, GetMultV, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetMultV, SetPRewM);
        DGRBP::Exec(SetPRewM, GetC);
        DGRBP::Exec(BrSMV, GetC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(GetC, SetW);
        DGRBP::Exec(SetW, SetC);

        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3500, 100);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3660, -40);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetC, SetI);
        DGRBP::Exec(BrPart, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrL);

        // Clear PlayerParticipatedRoundByKey for next round
        UK2Node_CallFunction* ClrP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1620, 320);
        DGRBP::Connect(GetPMap->FindPin(TEXT("PlayerParticipatedRoundByKey")), ClrP->FindPin(TEXT("TargetMap")));
        DGRBP::Exec(BrL, ClrP, UEdGraphSchema_K2::PN_Else);
    }

    // -------------------------------------------------------------------------
    // 10. ClearAllPlayersRoundPenalties()
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearAllPlayersRoundPenalties"), Entry);
        auto ClrM = [&](const TCHAR* MapName, int32 X) {
            UK2Node_VariableGet* GM = DGRBP::AddVarGet(G, MapName, X - 40, 120);
            UK2Node_CallFunction* C = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, 0);
            DGRBP::Connect(GM->FindPin(MapName), C->FindPin(TEXT("TargetMap")));
            return C;
        };
        // Bug #7: Clear per-round penalty (0017 Femme's Blessing), Icepick, and IronWillBlock;
        // preserve PlayerRunAlcPenaltyByKey (0003 Cool Off persists across rounds in the same run).
        UK2Node_CallFunction* C1 = ClrM(TEXT("PlayerRoundAlcPenaltyByKey"), 260);
        UK2Node_CallFunction* C2 = ClrM(TEXT("PlayerIcepickCountByKey"), 540);
        UK2Node_CallFunction* C3 = ClrM(TEXT("PlayerIronWillBlockedByKey"), 820);
        DGRBP::Exec(Entry, C1); DGRBP::Exec(C1, C2); DGRBP::Exec(C2, C3);
    }

    // -------------------------------------------------------------------------
    // 11. ClearAllRoundParticipationFlags()
    //     Clears PlayerParticipatedRoundByKey & PlayerParticipatedWonByKey and resets Bridge->bParticipatedInWonRound=false
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearAllRoundParticipationFlags"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_BrArr"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, BridgeClass, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_VariableGet* GM1 = DGRBP::AddVarGet(G, TEXT("PlayerParticipatedRoundByKey"), 220, 120);
        UK2Node_CallFunction* Clr1 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 260, 0);
        DGRBP::Connect(GM1->FindPin(TEXT("PlayerParticipatedRoundByKey")), Clr1->FindPin(TEXT("TargetMap")));
        UK2Node_VariableGet* GM2 = DGRBP::AddVarGet(G, TEXT("PlayerParticipatedWonByKey"), 500, 120);
        UK2Node_CallFunction* Clr2 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 540, 0);
        DGRBP::Connect(GM2->FindPin(TEXT("PlayerParticipatedWonByKey")), Clr2->FindPin(TEXT("TargetMap")));

        // Clear all players' hands so every paid player receives a fresh initial hand at the start of the new round (SPEC.md §8.2)
        UK2Node_VariableGet* GMH1 = DGRBP::AddVarGet(G, TEXT("PlayerHandCardsByKey"), 660, 120);
        UK2Node_CallFunction* ClrH1 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 700, 0);
        DGRBP::Connect(GMH1->FindPin(TEXT("PlayerHandCardsByKey")), ClrH1->FindPin(TEXT("TargetMap")));
        UK2Node_VariableGet* GMH2 = DGRBP::AddVarGet(G, TEXT("PlayerHandSealedByKey"), 860, 120);
        UK2Node_CallFunction* ClrH2 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 900, 0);
        DGRBP::Connect(GMH2->FindPin(TEXT("PlayerHandSealedByKey")), ClrH2->FindPin(TEXT("TargetMap")));
        UK2Node_VariableGet* GMH3 = DGRBP::AddVarGet(G, TEXT("PlayerHandRemainByKey"), 1060, 120);
        UK2Node_CallFunction* ClrH3 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1100, 0);
        DGRBP::Connect(GMH3->FindPin(TEXT("PlayerHandRemainByKey")), ClrH3->FindPin(TEXT("TargetMap")));
        UK2Node_VariableGet* GMH4 = DGRBP::AddVarGet(G, TEXT("PlayerHandInitializedByKey"), 1260, 120);
        UK2Node_CallFunction* ClrH4 = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1300, 0);
        DGRBP::Connect(GMH4->FindPin(TEXT("PlayerHandInitializedByKey")), ClrH4->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetBrM = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 1460, 140);
        UK2Node_CallFunction* GetVals = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Values"), 1560, 0);
        DGRBP::Connect(GetBrM->FindPin(TEXT("PlayerBridges")), GetVals->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_BrArr"), 1820, 0);
        DGRBP::Connect(GetVals->FindPin(TEXT("Values")), SetArr->FindPin(TEXT("L_BrArr")));
        DGRBP::Exec(Entry, Clr1); DGRBP::Exec(Clr1, Clr2); DGRBP::Exec(Clr2, ClrH1);
        DGRBP::Exec(ClrH1, ClrH2); DGRBP::Exec(ClrH2, ClrH3); DGRBP::Exec(ClrH3, ClrH4);
        DGRBP::Exec(ClrH4, GetVals); DGRBP::Exec(GetVals, SetArr);

        UK2Node_VariableGet* GArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_BrArr"), 1320, 160);
        UK2Node_CallArrayFunction* ALen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1500, 160);
        DGRBP::Connect(GArr->FindPin(TEXT("L_BrArr")), ALen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1500, 80);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1680, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ALen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1860, 0);
        DGRBP::Exec(SetArr, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetEl = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2060, 160);
        DGRBP::Connect(GArr->FindPin(TEXT("L_BrArr")), GetEl->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetEl->FindPin(TEXT("Index")));
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2260, 160);
        DGRBP::Connect(GetEl->FindPin(TEXT("Item")), ValBr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 2440, -20);
        DGRBP::Exec(BrL, BrV, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBr->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_VariableSet* SetW = DGRBP::AddVarSet(G, TEXT("bParticipatedInWonRound"), 2700, -60, BridgeClass);
        DGRBP::Connect(GetEl->FindPin(TEXT("Item")), SetW->FindPin(UEdGraphSchema_K2::PN_Self));
        SetW->FindPin(TEXT("bParticipatedInWonRound"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrV, SetW, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2920, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3080, 0);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetW, SetI);
        DGRBP::Exec(BrV, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrL);
    }

    // -------------------------------------------------------------------------
    // 11b. InitAllPaidPlayersHands()
    //      Initializes fresh round hands for every registered PlayerKey with HasPaidEntry == true (SPEC.md §8.2)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("InitAllPaidPlayersHands"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"), StrArrT);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), IntT, TEXT("0"));

        UK2Node_VariableGet* GetPaidM = DGRBP::AddVarGet(G, TEXT("PlayerHasPaidEntryByKey"), 160, 160);
        UK2Node_CallFunction* GetKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 340, 0);
        DGRBP::Connect(GetPaidM->FindPin(TEXT("PlayerHasPaidEntryByKey")), GetKeys->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetKs = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 600, 0);
        DGRBP::Connect(GetKeys->FindPin(TEXT("Keys")), SetKs->FindPin(TEXT("L_Keys")));
        DGRBP::Exec(Entry, GetKeys);
        DGRBP::Exec(GetKeys, SetKs);

        UK2Node_VariableGet* GKs = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 800, 160);
        UK2Node_CallArrayFunction* KLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 980, 160);
        DGRBP::Connect(GKs->FindPin(TEXT("L_Keys")), KLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 980, 80);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1160, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(KLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetKs, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetK = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 160);
        DGRBP::Connect(GKs->FindPin(TEXT("L_Keys")), GetK->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetK->FindPin(TEXT("Index")));

        UK2Node_CallFunction* FindP = WireMapFind(G, TEXT("PlayerHasPaidEntryByKey"), GetK->FindPin(TEXT("Item")), 1820, 160);
        UK2Node_CallFunction* IsPaid = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2020, 160);
        DGRBP::Connect(FindP->GetReturnValuePin(), IsPaid->FindPin(TEXT("A")));
        DGRBP::Connect(FindP->FindPin(TEXT("Value")), IsPaid->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrPaid = DGRBP::AddBranch(G, 2060, -20);
        DGRBP::Exec(BrL, BrPaid, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsPaid->GetReturnValuePin(), BrPaid->GetConditionPin());

        UK2Node_CallFunction* InitH = DGRBP::AddSelfCall(G, TEXT("InitPlayerHandIfEmpty"), 2320, -60);
        DGRBP::Connect(GetK->FindPin(TEXT("Item")), InitH->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(BrPaid, InitH, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2560, 120);
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2720, 0);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(InitH, SetI);
        DGRBP::Exec(BrPaid, SetI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetI, BrL);
    }
}

// Phase 2 (called from FinalizeGameManager): economy entry confirmation + 8 validated combat RPC handlers
inline void AddCombatAndEconomyServerHandlers(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatCtrlClass,
                                              UClass* BridgeClass, UClass* MathClass, UClass* CounterClass) {
    const FEdGraphPinType IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
    const FEdGraphPinType PSType = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass());

    // 1. Server_HandleConfirmEntryPaid(RequesterPS)
    //    Idempotent per-Space-Rig-load entry payment: sets HasPaidEntry=true, grants +100 HellCoins (clamped), initializes hand if empty
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleConfirmEntryPaid"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());

        UK2Node_CallFunction* FindRegK = WireMapFind(G, TEXT("PlayerKeysByState"), InPS, 560, 160);
        UK2Node_IfThenElse* BrRegK = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(BrPS, BrRegK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(FindRegK->GetReturnValuePin(), BrRegK->GetConditionPin());

        UK2Node_CallFunction* LogUnreg = DGRBP::AddPrint(
            G, TEXT("[DGR ERROR] Server_HandleConfirmEntryPaid rejected: PlayerKey not registered for RequesterPS"), 780, -180, false);
        UK2Node_CallFunction* FindBrU = WireMapFind(G, TEXT("PlayerBridges"), InPS, 1020, -320);
        UK2Node_CallFunction* ValBrU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1200, -320);
        DGRBP::Connect(FindBrU->FindPin(TEXT("Value")), ValBrU->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasBrU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1360, -320);
        DGRBP::Connect(FindBrU->GetReturnValuePin(), HasBrU->FindPin(TEXT("A")));
        DGRBP::Connect(ValBrU->GetReturnValuePin(), HasBrU->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBrU = DGRBP::AddBranch(G, 1080, -180);
        DGRBP::Connect(HasBrU->GetReturnValuePin(), BrBrU->GetConditionPin());
        UK2Node_CallFunction* CancelPay = DGRBP::AddCall(G, BridgeClass, TEXT("Client_CancelEntryPayment"), 1340, -180);
        DGRBP::Connect(FindBrU->FindPin(TEXT("Value")), CancelPay->FindPin(UEdGraphSchema_K2::PN_Self));
        CancelPay->FindPin(TEXT("Reason"))->DefaultValue = TEXT("Ошибка регистрации профиля — оплата входа возвращена");
        DGRBP::Exec(BrRegK, LogUnreg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(LogUnreg, BrBrU);
        DGRBP::Exec(BrBrU, CancelPay, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 760, 0);
        DGRBP::Connect(FindRegK->FindPin(TEXT("Value")), SetK->FindPin(TEXT("L_Key")));
        DGRBP::Exec(BrRegK, SetK, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* KPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 860, 160)->FindPin(TEXT("L_Key"));
        UK2Node_CallFunction* Ensure = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 920, 0);
        DGRBP::Connect(KPin, Ensure->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(SetK, Ensure);

        UK2Node_CallFunction* FindPaid = WireMapFind(G, TEXT("PlayerHasPaidEntryByKey"), KPin, 1240, 160);
        UK2Node_IfThenElse* BrAlready = DGRBP::AddBranch(G, 1460, 0);
        DGRBP::Exec(Ensure, BrAlready);
        DGRBP::Connect(FindPaid->FindPin(TEXT("Value")), BrAlready->GetConditionPin());

        // Not yet paid (Else): set HasPaidEntry=true, grant EntryGrantHellCoins(100), init hand if empty, refresh bridge UI
        UK2Node_CallFunction* Cfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 1720, 0);
        UK2Node_CallFunction* SetPaid = WireMapAdd(G, TEXT("PlayerHasPaidEntryByKey"), KPin, nullptr, TEXT("true"), 2020, 0);
        UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 2320, 0);
        DGRBP::Connect(KPin, GetC->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* SumC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2560, 140);
        DGRBP::Connect(GetC->FindPin(TEXT("Coins")), SumC->FindPin(TEXT("A")));
        DGRBP::Connect(Cfg->FindPin(TEXT("EntryGrantHellCoins")), SumC->FindPin(TEXT("B")));
        UK2Node_CallFunction* SetC = DGRBP::AddSelfCall(G, TEXT("SetPlayerCoins"), 2660, 0);
        DGRBP::Connect(KPin, SetC->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(SumC->GetReturnValuePin(), SetC->FindPin(TEXT("NewCoins")));
        UK2Node_CallFunction* InitH = DGRBP::AddSelfCall(G, TEXT("InitPlayerHandIfEmpty"), 2980, 0);
        DGRBP::Connect(KPin, InitH->FindPin(TEXT("PlayerKey")));

        DGRBP::Exec(BrAlready, Cfg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(Cfg, SetPaid); DGRBP::Exec(SetPaid, GetC);
        DGRBP::Exec(GetC, SetC); DGRBP::Exec(SetC, InitH);

        UK2Node_CallFunction* SyncBrAlready = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 2980, -180);
        DGRBP::Connect(KPin, SyncBrAlready->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(BrAlready, SyncBrAlready, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* FindBr = WireMapFind(G, TEXT("PlayerBridges"), InPS, 3260, 160);
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3440, 160);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), ValBr->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasBr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3580, 120);
        DGRBP::Connect(FindBr->GetReturnValuePin(), HasBr->FindPin(TEXT("A")));
        DGRBP::Connect(ValBr->GetReturnValuePin(), HasBr->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBr = DGRBP::AddBranch(G, 3480, 0);
        DGRBP::Exec(InitH, BrBr);
        DGRBP::Exec(SyncBrAlready, BrBr);
        DGRBP::Connect(HasBr->GetReturnValuePin(), BrBr->GetConditionPin());
        UK2Node_CallFunction* RefUI = DGRBP::AddCall(G, BridgeClass, TEXT("Client_RefreshBarMenuPanel"), 3740, 0);
        DGRBP::Connect(FindBr->FindPin(TEXT("Value")), RefUI->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBr, RefUI, UEdGraphSchema_K2::PN_Then);

        // Auto-continue start request if this player initiated "Start Game" before paying entry fee (1-click flow)
        UK2Node_ExecutionSequence* AftRef = DGRBP::AddSequence(G, 1, 4000, 0);
        DGRBP::Exec(RefUI, AftRef);
        DGRBP::Exec(BrBr, AftRef, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 4160, 120);
        UK2Node_CallFunction* NotRA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4320, 120);
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), NotRA->FindPin(TEXT("A")));
        UK2Node_VariableGet* GetPendPS = DGRBP::AddVarGet(G, TEXT("PendingStartRequesterPS"), 4160, 180);
        UK2Node_CallFunction* SamePendPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 4320, 180);
        DGRBP::Connect(GetPendPS->FindPin(TEXT("PendingStartRequesterPS")), SamePendPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, SamePendPS->FindPin(TEXT("B")));
        UK2Node_CallFunction* ShouldAutoStart = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4500, 140);
        DGRBP::Connect(NotRA->GetReturnValuePin(), ShouldAutoStart->FindPin(TEXT("A")));
        DGRBP::Connect(SamePendPS->GetReturnValuePin(), ShouldAutoStart->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrAutoStart = DGRBP::AddBranch(G, 4660, 0);
        DGRBP::Exec(AftRef, BrAutoStart, TEXT("then_0"));
        DGRBP::Connect(ShouldAutoStart->GetReturnValuePin(), BrAutoStart->GetConditionPin());

        UK2Node_VariableSet* ClrPendPS = DGRBP::AddVarSet(G, TEXT("PendingStartRequesterPS"), 4880, 0);
        UK2Node_VariableGet* GetPendHard = DGRBP::AddVarGet(G, TEXT("bPendingStartHardMode"), 4880, 140);
        UK2Node_CallFunction* CallStart = DGRBP::AddSelfCall(G, TEXT("Server_HandleStartOrContinueRequest"), 5160, 0);
        DGRBP::Connect(InPS, CallStart->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(GetPendHard->FindPin(TEXT("bPendingStartHardMode")), CallStart->FindPin(TEXT("bRequestedHardMode")));
        DGRBP::Exec(BrAutoStart, ClrPendPS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrPendPS, CallStart);
    }

    // Helper: validate via cascading Branches (zero Accessed-None warnings) that RequesterPS owns SeatController->SeatedCharacter
    // and BattleCore is valid, then sync BattleCore->ActivePlayerKey = ResolvePlayerKeyForPS(RequesterPS).
    auto WireOwnerValidation = [&](UEdGraph* G, UK2Node_FunctionEntry* Entry, UEdGraphPin* InPS,
                                   UK2Node_VariableGet*& OutGetBC) -> UK2Node_VariableSet* {
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 20, 140);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 180, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 180, 140);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(BrPS, BrSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSC->GetReturnValuePin(), BrSC->GetConditionPin());

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 680, 140, SeatCtrlClass);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 880, 140);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrCh = DGRBP::AddBranch(G, 1040, 0);
        DGRBP::Exec(BrSC, BrCh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), BrCh->GetConditionPin());

        UK2Node_VariableGet* GetSeatPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1180, 160, APawn::StaticClass());
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), GetSeatPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SamePS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1380, 160);
        DGRBP::Connect(GetSeatPS->FindPin(TEXT("PlayerState")), SamePS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, SamePS->FindPin(TEXT("B")));

        OutGetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1180, 260);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1380, 260);
        DGRBP::Connect(OutGetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));

        UK2Node_CallFunction* FindRegK = WireMapFind(G, TEXT("PlayerKeysByState"), InPS, 1380, 360);
        UK2Node_CallFunction* AndBase = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1540, 200);
        DGRBP::Connect(SamePS->GetReturnValuePin(), AndBase->FindPin(TEXT("A")));
        DGRBP::Connect(ValBC->GetReturnValuePin(), AndBase->FindPin(TEXT("B")));
        UK2Node_CallFunction* AndFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1680, 260);
        DGRBP::Connect(AndBase->GetReturnValuePin(), AndFinal->FindPin(TEXT("A")));
        DGRBP::Connect(FindRegK->GetReturnValuePin(), AndFinal->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrOk = DGRBP::AddBranch(G, 1780, 0);
        DGRBP::Exec(BrCh, BrOk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AndFinal->GetReturnValuePin(), BrOk->GetConditionPin());

        UK2Node_VariableSet* SetAK = DGRBP::AddVarSet(G, TEXT("ActivePlayerKey"), 2040, 0, CoreClass);
        DGRBP::Connect(OutGetBC->FindPin(TEXT("BattleCore")), SetAK->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindRegK->FindPin(TEXT("Value")), SetAK->FindPin(TEXT("ActivePlayerKey")));
        DGRBP::Exec(BrOk, SetAK, UEdGraphSchema_K2::PN_Then);
        return SetAK;
    };

    // 2..6. Simple no-arg combat handlers: PlayBoard, ProceedToSelectGlass, RerollBoard, AcceptSuggestedRule, RerollSuggestedRule
    auto AddSimpleCombatHandler = [&](const TCHAR* GMFunc, const TCHAR* CoreFunc) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, GMFunc, Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        UK2Node_CallFunction* CallC = DGRBP::AddCall(G, CoreClass, CoreFunc, 2080, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetAK, CallC);
        // Clear 3D glass hover/selection ring when locking in board
        if (FString(GMFunc) == TEXT("Server_HandlePlayBoard")) {
            UK2Node_VariableGet* GetBar = DGRBP::AddVarGet(G, TEXT("BarCounter"), 2320, 140);
            UK2Node_CallFunction* ValBar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2460, 140);
            DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), ValBar->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBar = DGRBP::AddBranch(G, 2600, 0);
            DGRBP::Exec(CallC, BrBar);
            DGRBP::Connect(ValBar->GetReturnValuePin(), BrBar->GetConditionPin());
            UK2Node_CallFunction* ClrHov = DGRBP::AddCall(G, CounterClass, TEXT("SetHoveredGlass"), 2840, 0);
            DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), ClrHov->FindPin(UEdGraphSchema_K2::PN_Self));
            ClrHov->FindPin(TEXT("HoveredIdx"))->DefaultValue = TEXT("-1");
            ClrHov->FindPin(TEXT("Selected0Idx"))->DefaultValue = TEXT("-1");
            DGRBP::Exec(BrBar, ClrHov, UEdGraphSchema_K2::PN_Then);
        }
    };
    AddSimpleCombatHandler(TEXT("Server_HandlePlayBoard"), TEXT("PlayBoard"));
    AddSimpleCombatHandler(TEXT("Server_HandleProceedToSelectGlass"), TEXT("ProceedToSelectGlass"));
    AddSimpleCombatHandler(TEXT("Server_HandleRerollBoard"), TEXT("RerollBoard"));
    AddSimpleCombatHandler(TEXT("Server_HandleAcceptSuggestedRule"), TEXT("AcceptSuggestedRule"));
    AddSimpleCombatHandler(TEXT("Server_HandleRerollSuggestedRule"), TEXT("RerollSuggestedRule"));

    // 7. Server_HandleUseTrickCard(RequesterPS, HandIndex, TargetGlassIdx)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleUseTrickCard"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UEdGraphPin* InH = Entry->CreateUserDefinedPin(TEXT("HandIndex"), IntT, EGPD_Output);
        UEdGraphPin* InG = Entry->CreateUserDefinedPin(TEXT("TargetGlassIdx"), IntT, EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        UK2Node_CallFunction* CallC = DGRBP::AddCall(G, CoreClass, TEXT("UseTrickCard"), 2080, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InH, CallC->FindPin(TEXT("HandIndex")));
        DGRBP::Connect(InG, CallC->FindPin(TEXT("TargetGlassIdx")));
        DGRBP::Exec(SetAK, CallC);
    }

    // 7b. Server_HandleDiscardCards(RequesterPS, DiscardIndices) (snap12 Item 4)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleDiscardCards"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(
            TEXT("DiscardIndices"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        UK2Node_CallFunction* CallD = DGRBP::AddCall(G, CoreClass, TEXT("DiscardCardsFromHand"), 2080, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallD->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, CallD->FindPin(TEXT("DiscardIndices")));
        DGRBP::Exec(SetAK, CallD);
    }

    // 8. Server_HandleSelectGlass(RequesterPS, GlassIdx0, GlassIdx1)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleSelectGlass"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UEdGraphPin* InG0 = Entry->CreateUserDefinedPin(TEXT("GlassIdx0"), IntT, EGPD_Output);
        UEdGraphPin* InG1 = Entry->CreateUserDefinedPin(TEXT("GlassIdx1"), IntT, EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        UK2Node_CallFunction* CallC = DGRBP::AddCall(G, CoreClass, TEXT("SubmitPlayerGlassChoice"), 2080, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InG0, CallC->FindPin(TEXT("GlassIdx0")));
        DGRBP::Connect(InG1, CallC->FindPin(TEXT("GlassIdx1")));
        DGRBP::Exec(SetAK, CallC);

        UK2Node_VariableGet* GetBar = DGRBP::AddVarGet(G, TEXT("BarCounter"), 2340, 140);
        UK2Node_CallFunction* ValBar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2480, 140);
        DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), ValBar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBar = DGRBP::AddBranch(G, 2620, 0);
        DGRBP::Exec(CallC, BrBar);
        DGRBP::Connect(ValBar->GetReturnValuePin(), BrBar->GetConditionPin());
        UK2Node_CallFunction* ClrHov = DGRBP::AddCall(G, CounterClass, TEXT("SetHoveredGlass"), 2860, 0);
        DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), ClrHov->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrHov->FindPin(TEXT("HoveredIdx"))->DefaultValue = TEXT("-1");
        ClrHov->FindPin(TEXT("Selected0Idx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrBar, ClrHov, UEdGraphSchema_K2::PN_Then);
        // NOTE: Do NOT call Multicast_PlayDGRGesture("HoldShot") after SubmitPlayerGlassChoice —
        // SubmitPlayerGlassChoice already chains RunBartenderSelectAndCheer -> CombatAV::Cheer -> Cheers / Cheers_Both!
    }

    // 8b. Server_HandleSetHoveredGlass(RequesterPS, HoveredIdx, Selected0Idx) — replicates hover ring & glass lift to ALL players
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleSetHoveredGlass"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UEdGraphPin* InH = Entry->CreateUserDefinedPin(TEXT("HoveredIdx"), IntT, EGPD_Output);
        UEdGraphPin* InS = Entry->CreateUserDefinedPin(TEXT("Selected0Idx"), IntT, EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        UK2Node_VariableGet* GetBar = DGRBP::AddVarGet(G, TEXT("BarCounter"), 2220, 140);
        UK2Node_CallFunction* ValBar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2360, 140);
        DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), ValBar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBar = DGRBP::AddBranch(G, 2500, 0);
        DGRBP::Exec(SetAK, BrBar);
        DGRBP::Connect(ValBar->GetReturnValuePin(), BrBar->GetConditionPin());
        UK2Node_CallFunction* SetHov = DGRBP::AddCall(G, CounterClass, TEXT("SetHoveredGlass"), 2740, 0);
        DGRBP::Connect(GetBar->FindPin(TEXT("BarCounter")), SetHov->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InH, SetHov->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(InS, SetHov->FindPin(TEXT("Selected0Idx")));
        DGRBP::Exec(BrBar, SetHov, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* HGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2880, 140);
        DGRBP::Connect(InH, HGe0->FindPin(TEXT("A"))); HGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* SGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2880, 200);
        DGRBP::Connect(InS, SGe0->FindPin(TEXT("A"))); SGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* AnyH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 3020, 160);
        DGRBP::Connect(HGe0->GetReturnValuePin(), AnyH->FindPin(TEXT("A")));
        DGRBP::Connect(SGe0->GetReturnValuePin(), AnyH->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrActH = DGRBP::AddBranch(G, 3040, 0);
        DGRBP::Exec(SetHov, BrActH);
        DGRBP::Connect(AnyH->GetReturnValuePin(), BrActH->GetConditionPin());
        UK2Node_CallFunction* ResetIdleH = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 3280, -40);
        DGRBP::Exec(BrActH, ResetIdleH, UEdGraphSchema_K2::PN_Then);
    }

    // 9. Server_HandleStandUp(RequesterPS) — SPEC.md §6.2 safe-window contract:
    //    Allowed in BattlePhase == 1, or in BattlePhase == 3 when no forcing card is active
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStandUp"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);

        auto GetCBool = [&](const TCHAR* Name, int32 OX, int32 OY) {
            UK2Node_VariableGet* V = DGRBP::AddVarGet(G, Name, OX, OY, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), V->FindPin(UEdGraphSchema_K2::PN_Self));
            return V->FindPin(Name);
        };
        auto OrB = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), OX, OY);
            DGRBP::Connect(A, N->FindPin(TEXT("A")));
            DGRBP::Connect(B, N->FindPin(TEXT("B")));
            return N->GetReturnValuePin();
        };

        UEdGraphPin* PhPin = GetCBool(TEXT("BattlePhase"), 2020, 160);
        UK2Node_CallFunction* IsP1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2220, 120);
        DGRBP::Connect(PhPin, IsP1->FindPin(TEXT("A")));
        IsP1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UEdGraphPin* SafeWin = IsP1->GetReturnValuePin();

        UK2Node_IfThenElse* BrSafe = DGRBP::AddBranch(G, 2800, 0);
        DGRBP::Exec(SetAK, BrSafe);
        DGRBP::Connect(SafeWin, BrSafe->GetConditionPin());

        UK2Node_VariableGet* GetBarS = DGRBP::AddVarGet(G, TEXT("BarCounter"), 2900, 260);
        UK2Node_CallFunction* ValBarS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3040, 260);
        DGRBP::Connect(GetBarS->FindPin(TEXT("BarCounter")), ValBarS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBarS = DGRBP::AddBranch(G, 3000, 0);
        DGRBP::Exec(BrSafe, BrBarS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBarS->GetReturnValuePin(), BrBarS->GetConditionPin());
        UK2Node_CallFunction* ClrHovS = DGRBP::AddCall(G, CounterClass, TEXT("SetHoveredGlass"), 3200, -100);
        DGRBP::Connect(GetBarS->FindPin(TEXT("BarCounter")), ClrHovS->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrHovS->FindPin(TEXT("HoveredIdx"))->DefaultValue = TEXT("-1");
        ClrHovS->FindPin(TEXT("Selected0Idx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrBarS, ClrHovS, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 3340, 140);
        UK2Node_CallFunction* Unseat = DGRBP::AddCall(G, SeatCtrlClass, TEXT("UnseatCurrentPlayer"), 3440, 0);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), Unseat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(ClrHovS, Unseat);
        DGRBP::Exec(BrBarS, Unseat, UEdGraphSchema_K2::PN_Else);
        UK2Node_CallFunction* SyncStand = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 3740, 0);
        DGRBP::Exec(Unseat, SyncStand);
    }

    // 10. Server_HandleSetChoiceHandState(RequesterPS, ChoiceGestureId) — replicates v0.24 hand choice hover/click/idle pose
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleSetChoiceHandState"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(TEXT("RequesterPS"), PSType, EGPD_Output);
        UEdGraphPin* InGest = Entry->CreateUserDefinedPin(TEXT("ChoiceGestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UK2Node_VariableGet* GetBC = nullptr;
        UK2Node_VariableSet* SetAK = WireOwnerValidation(G, Entry, InPS, GetBC);
        (void)GetBC;

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 2000, 160);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2160, 160);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 2320, 0);
        DGRBP::Exec(SetAK, BrSC);
        DGRBP::Connect(ValSC->GetReturnValuePin(), BrSC->GetConditionPin());

        UK2Node_CallFunction* CallChoice = DGRBP::AddCall(G, SeatCtrlClass, TEXT("Multicast_SetChoiceHandState"), 2560, 0);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), CallChoice->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InGest, CallChoice->FindPin(TEXT("ChoiceGestureId")));
        DGRBP::Exec(BrSC, CallChoice, UEdGraphSchema_K2::PN_Then);
    }
}

} // namespace DGRPlayerProgressSSOT
