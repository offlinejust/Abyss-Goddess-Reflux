#pragma once

#include "DGRBlueprintBuilder.h"

#include "CharacterIntoxicationComponent.h"
#include "ECharacterState.h"
#include "Engine/EngineTypes.h"
#include "FSDGameState.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"

namespace DGRPassedOutMgr {

// Step A: Pre-declare variables and stub custom events on BP_DGR_GameManager BEFORE building BP_PassedOut
// so BP_PassedOut can reference GM->bInDGRGame, GM->EnforcePassedOutReviveBlock, GM->HandleDGRTeamPassedOut
// without any circular dependency.
inline bool PreDeclarePassedOutHooksOnGameManager(UBlueprint* GMBP, FString& OutErr) {
    if (!GMBP) {
        OutErr = TEXT("Null GameManagerBP");
        return false;
    }

    DGRBP::AddVariable(GMBP, TEXT("bInDGRGame"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("DownedInGamePlayers"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array),
                       TEXT(""), true, true);
    DGRBP::AddVariable(GMBP, TEXT("DownedFallSlotByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Int, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("CounterHolderPlayerId"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CounterHolderFallTime"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("-1.0"));
    DGRBP::AddVariable(GMBP, TEXT("bWipeCountdownActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(GMBP, TEXT("WipeCountdownRemaining"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("WipeCountdownHandle"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FTimerHandle>::Get()));
    DGRBP::AddVariable(GMBP, TEXT("PlayerCurrentLPByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Int, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("PlayerIronWillBlockedByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Boolean, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("LastDefeatUsedMedBay"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(GMBP, TEXT("DefeatTriggerCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
    if (!EG) {
        OutErr = TEXT("GameManager EventGraph missing");
        return false;
    }

    UK2Node_CustomEvent* EvEnf = DGRBP::AddCustomEvent(EG, TEXT("EnforcePassedOutReviveBlock"), 0, 0, 5600);
    DGRBP::AddCustomEventParam(EvEnf, TEXT("TargetChar"),
                               DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));

    DGRBP::AddCustomEvent(EG, TEXT("HandleDGRTeamPassedOut"), 0, 0, 6000);
    DGRBP::AddCustomEvent(EG, TEXT("TickWipeCountdown"), 0, 0, 6400);

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    return true;
}

// Step B: Wire full implementation of PassedOut management, 4 safe fall spots, WipeCountdownTimer (10s),
// Late Join & Disconnect handling, and TriggerRunDefeat(bUseMedBay) on BP_DGR_GameManager.
inline bool ExtendGameManagerForPassedOut(UBlueprint* GMBP, UBlueprint* IntoxBP, UBlueprint* PassedOutBP, FString& OutErr) {
    if (!GMBP || !IntoxBP || !IntoxBP->GeneratedClass || !PassedOutBP || !PassedOutBP->GeneratedClass) {
        OutErr = TEXT("Null BP passed to ExtendGameManagerForPassedOut");
        return false;
    }
    UClass* IntoxClass = IntoxBP->GeneratedClass;
    UClass* PassedOutClass = PassedOutBP->GeneratedClass;

    // 1. Pure function: GetSafeFallLocation(SlotIndex: int32) -> FVector Location
    //    SPEC.md §2:
    //      0: (2170.0, -540.0, -625.0)
    //      1: (2120.0, -450.0, -625.0)
    //      2: (2480.0, -540.0, -625.0)
    //      3: (2560.0, -470.0, -625.0)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetSafeFallLocation"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InSlot = Entry->CreateUserDefinedPin(TEXT("SlotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* Eq1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 60);
        DGRBP::Connect(InSlot, Eq1->FindPin(TEXT("A")));
        Eq1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* Eq2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 140);
        DGRBP::Connect(InSlot, Eq2->FindPin(TEXT("A")));
        Eq2->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

        UK2Node_CallFunction* Eq3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 220);
        DGRBP::Connect(InSlot, Eq3->FindPin(TEXT("A")));
        Eq3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* Sel01 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 460, 40);
        Sel01->FindPin(TEXT("A"))->DefaultValue = TEXT("2120.0,-450.0,-625.0");
        Sel01->FindPin(TEXT("B"))->DefaultValue = TEXT("2170.0,-540.0,-625.0");
        DGRBP::Connect(Eq1->GetReturnValuePin(), Sel01->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* Sel012 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 720, 100);
        Sel012->FindPin(TEXT("A"))->DefaultValue = TEXT("2480.0,-540.0,-625.0");
        DGRBP::Connect(Sel01->GetReturnValuePin(), Sel012->FindPin(TEXT("B")));
        DGRBP::Connect(Eq2->GetReturnValuePin(), Sel012->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* SelAll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 980, 160);
        SelAll->FindPin(TEXT("A"))->DefaultValue = TEXT("2560.0,-470.0,-625.0");
        DGRBP::Connect(Sel012->GetReturnValuePin(), SelAll->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3->GetReturnValuePin(), SelAll->FindPin(TEXT("bPickA")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1260, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutLoc = Res->CreateUserDefinedPin(
            UEdGraphSchema_K2::PN_ReturnValue, DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()), EGPD_Input);
        DGRBP::Connect(SelAll->GetReturnValuePin(), OutLoc);
        DGRBP::Exec(Entry, Res);
    }

    // 2. Pure function: ResolvePlayerKeyForChar(TargetChar: APlayerCharacter*) -> FString PlayerKey
    //    Looks up PlayerKeysByState[TargetChar->PlayerState]; falls back to PlayerState->GetPlayerName()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ResolvePlayerKeyForChar"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1520, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutKey = Res->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UK2Node_VariableGet* GetLKey = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 1300, 120);
        DGRBP::Connect(GetLKey->FindPin(TEXT("L_Key")), OutKey);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 540, 140, APawn::StaticClass());
        DGRBP::Connect(InChar, GetPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 720, 140);
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 900, 0);
        DGRBP::Exec(BrC, BrPS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetMap = DGRBP::AddVarGet(G, TEXT("PlayerKeysByState"), 920, 260);
        UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1120, 220);
        DGRBP::Connect(GetMap->FindPin(TEXT("PlayerKeysByState")), MapFind->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), MapFind->FindPin(TEXT("Key")));

        UK2Node_CallFunction* GetName = DGRBP::AddCall(G, APlayerState::StaticClass(), TEXT("GetPlayerName"), 1120, 360);
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), GetName->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* SelStr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1340, 240);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), SelStr->FindPin(TEXT("A")));
        DGRBP::Connect(GetName->GetReturnValuePin(), SelStr->FindPin(TEXT("B")));
        DGRBP::Connect(MapFind->GetReturnValuePin(), SelStr->FindPin(TEXT("bPickA")));

        UK2Node_VariableSet* SetLKey = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1260, -20);
        DGRBP::Connect(SelStr->GetReturnValuePin(), SetLKey->FindPin(TEXT("L_Key")));
        DGRBP::Exec(BrPS, SetLKey, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLKey, Res);
    }

    // 3. Pure function: IsPlayerDownedInGame(PlayerKey: FString) -> bool bIsDowned
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("IsPlayerDownedInGame"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 100);
        UK2Node_CallArrayFunction* Contains = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 440, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), Contains->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, Contains->FindPin(TEXT("ItemToFind")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 720, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutDown = Res->CreateUserDefinedPin(TEXT("bIsDowned"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(Contains->GetReturnValuePin(), OutDown);
        DGRBP::Exec(Entry, Res);
    }

    // 4. Pure function: HasAnyDownedPlayerAvailableLP() -> bool bHasLP
    //    Strictly checks ONLY players in DownedInGamePlayers: LP > 0 && !bIronWillBlockedByIcepick
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HasAnyDownedPlayerAvailableLP"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_HasLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1980, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutHas = Res->CreateUserDefinedPin(TEXT("bHasLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLHas = DGRBP::AddLocalVarGet(G, G, TEXT("L_HasLP"), 1760, 120);
        DGRBP::Connect(GetLHas->FindPin(TEXT("L_HasLP")), OutHas);

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 180);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 420, 180);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 420, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 620, 120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(Entry, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1020, 180);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 1020, 280);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1240, 240);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), FindLP->FindPin(TEXT("Key")));

        UK2Node_CallFunction* LpGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1480, 240);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), LpGt0->FindPin(TEXT("A")));
        LpGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValidLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1660, 220);
        DGRBP::Connect(FindLP->GetReturnValuePin(), ValidLP->FindPin(TEXT("A")));
        DGRBP::Connect(LpGt0->GetReturnValuePin(), ValidLP->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 1020, 380);
        UK2Node_CallFunction* FindBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1240, 380);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), FindBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), FindBlk->FindPin(TEXT("Key")));

        UK2Node_CallFunction* IsBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1480, 380);
        DGRBP::Connect(FindBlk->GetReturnValuePin(), IsBlk->FindPin(TEXT("A")));
        DGRBP::Connect(FindBlk->FindPin(TEXT("Value")), IsBlk->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1660, 380);
        DGRBP::Connect(IsBlk->GetReturnValuePin(), NotBlk->FindPin(TEXT("A")));

        UK2Node_CallFunction* CanIW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1840, 280);
        DGRBP::Connect(ValidLP->GetReturnValuePin(), CanIW->FindPin(TEXT("A")));
        DGRBP::Connect(NotBlk->GetReturnValuePin(), CanIW->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1140, -100);
        DGRBP::Exec(BrLoop, BrCan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanIW->GetReturnValuePin(), BrCan->GetConditionPin());

        UK2Node_VariableSet* SetTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_HasLP"), 1400, -160);
        SetTrue->FindPin(TEXT("L_HasLP"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrCan, SetTrue, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetTrue, Res);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1400, -20);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1620, -40);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrCan, SetIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIdx, BrLoop);
    }

    // 5. Pure function: IsAllPlayersPassedOut() -> bool bAllPassedOut
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("IsAllPlayersPassedOut"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_All"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2000, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAll = Res->CreateUserDefinedPin(TEXT("bAllPassedOut"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLAll = DGRBP::AddLocalVarGet(G, G, TEXT("L_All"), 1780, 120);
        DGRBP::Connect(GetLAll->FindPin(TEXT("L_All")), OutAll);

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 160, 200);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 380, 200);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());
        DGRBP::Exec(BrGS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetChars = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 560, 260, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetChars->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 800, 260);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));

        // If ActivePlayerCharacters.Num() <= 0 -> false
        UK2Node_CallFunction* HasAny = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 980, 260);
        DGRBP::Connect(ArrLen->GetReturnValuePin(), HasAny->FindPin(TEXT("A")));
        HasAny->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAny = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(BrGS, BrAny, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasAny->GetReturnValuePin(), BrAny->GetConditionPin());
        DGRBP::Exec(BrAny, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* InitTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_All"), 1040, 0);
        InitTrue->FindPin(TEXT("L_All"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrAny, InitTrue, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1100, 160);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1260, 180);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1320, 0);
        DGRBP::Exec(InitTrue, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1500, 220);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetSt = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"), 1700, 220);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NeqPO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ByteByte"), 1900, 220);
        DGRBP::Connect(GetSt->GetReturnValuePin(), NeqPO->FindPin(TEXT("A")));
        NeqPO->FindPin(TEXT("B"))->DefaultValue = TEXT("11");

        UK2Node_IfThenElse* BrNotPO = DGRBP::AddBranch(G, 1560, -100);
        DGRBP::Exec(BrLoop, BrNotPO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NeqPO->GetReturnValuePin(), BrNotPO->GetConditionPin());

        UK2Node_VariableSet* SetFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_All"), 1800, -160);
        SetFalse->FindPin(TEXT("L_All"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrNotPO, SetFalse, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFalse, Res);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1800, -20);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2000, -40);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrNotPO, SetIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIdx, BrLoop);
    }

    // 6. Function: CancelWipeCountdown()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CancelWipeCountdown"), Entry);

        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bWipeCountdownActive"), 240, 0);
        SetAct->FindPin(TEXT("bWipeCountdownActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(G, TEXT("WipeCountdownRemaining"), 500, 0);
        SetRem->FindPin(TEXT("WipeCountdownRemaining"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableGet* GetH = DGRBP::AddVarGet(G, TEXT("WipeCountdownHandle"), 540, 140);
        UK2Node_CallFunction* ClearT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearAndInvalidateTimerHandle"), 800, 0);
        DGRBP::Connect(GetH->FindPin(TEXT("WipeCountdownHandle")), ClearT->FindPin(TEXT("Handle")));

        DGRBP::Exec(Entry, SetAct);
        DGRBP::Exec(SetAct, SetRem);
        DGRBP::Exec(SetRem, ClearT);
    }

    // 7. Function: AllocateSafeFallSlot(PlayerKey: FString) -> int32 AssignedSlot
    //    Finds first slot in 0..3 not used in DownedFallSlotByKey (or returns existing slot if already assigned)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AllocateSafeFallSlot"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Slot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Cand"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_UsedSlots"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2100, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSlot = Res->CreateUserDefinedPin(TEXT("AssignedSlot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLSlot = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 1880, 120);
        DGRBP::Connect(GetLSlot->FindPin(TEXT("L_Slot")), OutSlot);

        UK2Node_VariableGet* GetMap = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 200, 140);
        UK2Node_CallFunction* FindEx = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 440, 120);
        DGRBP::Connect(GetMap->FindPin(TEXT("DownedFallSlotByKey")), FindEx->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindEx->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrEx = DGRBP::AddBranch(G, 700, 0);
        DGRBP::Exec(Entry, BrEx);
        DGRBP::Connect(FindEx->GetReturnValuePin(), BrEx->GetConditionPin());

        // Already assigned -> return existing slot
        UK2Node_VariableSet* SetEx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 960, -120);
        DGRBP::Connect(FindEx->FindPin(TEXT("Value")), SetEx->FindPin(TEXT("L_Slot")));
        DGRBP::Exec(BrEx, SetEx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetEx, Res);

        // Extract Map_Values(DownedFallSlotByKey) -> L_UsedSlots
        UK2Node_CallFunction* GetVals = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Values"), 940, 120);
        DGRBP::Connect(GetMap->FindPin(TEXT("DownedFallSlotByKey")), GetVals->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* StoreVals = DGRBP::AddLocalVarSet(G, G, TEXT("L_UsedSlots"), 1200, 120);
        DGRBP::Connect(GetVals->FindPin(TEXT("Values")), StoreVals->FindPin(TEXT("L_UsedSlots")));
        DGRBP::Exec(BrEx, GetVals, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(GetVals, StoreVals);

        // Loop L_Cand = 0..3: if !L_UsedSlots.Contains(L_Cand) -> pick L_Cand
        UK2Node_VariableGet* GetCand = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cand"), 1220, 260);
        UK2Node_CallFunction* CandLt4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1400, 260);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), CandLt4->FindPin(TEXT("A")));
        CandLt4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1460, 120);
        DGRBP::Exec(StoreVals, BrLoop);
        DGRBP::Connect(CandLt4->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableGet* GetUsed = DGRBP::AddLocalVarGet(G, G, TEXT("L_UsedSlots"), 1460, 340);
        UK2Node_CallArrayFunction* UsedHas = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 1680, 300);
        DGRBP::Connect(GetUsed->FindPin(TEXT("L_UsedSlots")), UsedHas->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), UsedHas->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrUsed = DGRBP::AddBranch(G, 1720, 120);
        DGRBP::Exec(BrLoop, BrUsed, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(UsedHas->GetReturnValuePin(), BrUsed->GetConditionPin());

        // True (used) -> L_Cand++ -> loop
        UK2Node_CallFunction* IncC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1920, 240);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), IncC->FindPin(TEXT("A")));
        IncC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCand = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cand"), 1960, 140);
        DGRBP::Connect(IncC->GetReturnValuePin(), SetCand->FindPin(TEXT("L_Cand")));
        DGRBP::Exec(BrUsed, SetCand, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetCand, BrLoop);

        // False (free) -> L_Slot = L_Cand -> Map_Add -> Res
        UK2Node_VariableSet* SetPicked = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 1920, -20);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), SetPicked->FindPin(TEXT("L_Slot")));

        UK2Node_CallFunction* MapAdd = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2160, -20);
        DGRBP::Connect(GetMap->FindPin(TEXT("DownedFallSlotByKey")), MapAdd->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, MapAdd->FindPin(TEXT("Key")));
        UK2Node_VariableGet* GetLSlot2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 1960, -100);
        DGRBP::Connect(GetLSlot2->FindPin(TEXT("L_Slot")), MapAdd->FindPin(TEXT("Value")));

        DGRBP::Exec(BrUsed, SetPicked, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetPicked, MapAdd);
        DGRBP::Exec(BrLoop, MapAdd, UEdGraphSchema_K2::PN_Else); // fallback slot 0 if all 4 full
        DGRBP::Exec(MapAdd, Res);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // 8. Function: BustPlayerInGame(TargetChar: APlayerCharacter*, PlayerKey: FString) -> int32 AssignedSlot
    //    - Unseats if seated at counter
    //    - Preserves CounterHolderPlayerId = PlayerKey, CounterHolderFallTime = GetTimeSeconds()
    //    - Adds PlayerKey to DownedInGamePlayers & allocates free safe fall slot 0..3
    //    - Syncs intoxication to 100% (bIsBust = true)
    //    - Teleports to GetSafeFallLocation(AssignedSlot)
    //    - Calls TargetChar->ChangeState(PassedOut) & UsableComponent->SetCanUse(false)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("BustPlayerInGame"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Slot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSlot = Res->CreateUserDefinedPin(TEXT("AssignedSlot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLSlotOut = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 3360, 120);
        DGRBP::Connect(GetLSlotOut->FindPin(TEXT("L_Slot")), OutSlot);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        // Unseat player if SeatController is valid & SeatedCharacter == TargetChar, and clear counter intoxication mode
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 500, 140);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 700, 140);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeat = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(BrC, BrSeat, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSeat->GetReturnValuePin(), BrSeat->GetConditionPin());

        UClass* SeatClass = nullptr;
        for (const FBPVariableDescription& V : GMBP->NewVariables) {
            if (V.VarName == TEXT("SeatController")) {
                SeatClass = Cast<UClass>(V.VarType.PinSubCategoryObject.Get());
                break;
            }
        }
        UK2Node_CallFunction* ClearCMode = DGRBP::AddSelfCall(G, TEXT("SetPlayerCounterIntoxicationMode"), 1180, 0);
        DGRBP::Connect(InChar, ClearCMode->FindPin(TEXT("TargetChar")));
        ClearCMode->FindPin(TEXT("bAtCounter"))->DefaultValue = TEXT("false");

        if (SeatClass) {
            UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 840, 200, SeatClass);
            DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSC->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* EqSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1020, 200);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatedCharacter")), EqSC->FindPin(TEXT("A")));
            DGRBP::Connect(InChar, EqSC->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrIsSeated = DGRBP::AddBranch(G, 840, -60);
            DGRBP::Exec(BrSeat, BrIsSeated, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(EqSC->GetReturnValuePin(), BrIsSeated->GetConditionPin());

            UK2Node_CallFunction* CallUnseat = DGRBP::AddCall(G, SeatClass, TEXT("UnseatCurrentPlayer"), 1040, -120);
            DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), CallUnseat->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrIsSeated, CallUnseat, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CallUnseat, ClearCMode);
            DGRBP::Exec(BrIsSeated, ClearCMode, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Else);
        } else {
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Else);
        }

        // Preserve CounterHolderPlayerId & CounterHolderFallTime
        UK2Node_VariableSet* SetHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 960, 0);
        DGRBP::Connect(InKey, SetHolder->FindPin(TEXT("CounterHolderPlayerId")));

        UK2Node_CallFunction* GetTime = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 980, 140);
        UK2Node_VariableSet* SetFallT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 1240, 0);
        DGRBP::Connect(GetTime->GetReturnValuePin(), SetFallT->FindPin(TEXT("CounterHolderFallTime")));

        // AddUnique to DownedInGamePlayers
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1260, 220);
        UK2Node_CallArrayFunction* AddUniq = DGRBP::AddArrayCall(G, TEXT("Array_AddUnique"), 1520, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), AddUniq->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, AddUniq->FindPin(TEXT("NewItem")));

        // AllocateSafeFallSlot(InKey) -> L_Slot
        UK2Node_CallFunction* AllocSlot = DGRBP::AddSelfCall(G, TEXT("AllocateSafeFallSlot"), 1820, 0);
        DGRBP::Connect(InKey, AllocSlot->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetLSlot = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 2120, 0);
        DGRBP::Connect(AllocSlot->FindPin(TEXT("AssignedSlot")), SetLSlot->FindPin(TEXT("L_Slot")));

        // Preserve DGRPlayerAlcoholMax (SPEC.md §6.1 Variant A) while pushing intoxication to 100% bust
        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2260, 180, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 2380, 0);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

        UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 2560, 180, IntoxClass);
        DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SyncBust = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 2640, 0);
        DGRBP::Connect(CastInt->GetCastResultPin(), SyncBust->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), SyncBust->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), SyncBust->FindPin(TEXT("AlcoholMax")));
        SyncBust->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("true");

        // Teleport to GetSafeFallLocation(L_Slot)
        UK2Node_CallFunction* GetLoc = DGRBP::AddSelfCall(G, TEXT("GetSafeFallLocation"), 2760, 180);
        DGRBP::Connect(AllocSlot->FindPin(TEXT("AssignedSlot")), GetLoc->FindPin(TEXT("SlotIndex")));
        UK2Node_CallFunction* SetLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocation"), 3040, 0);
        DGRBP::Connect(InChar, SetLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetLoc->FindPin(UEdGraphSchema_K2::PN_ReturnValue), SetLoc->FindPin(TEXT("NewLocation")));
        SetLoc->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetLoc->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");

        // ChangeState(PassedOut)
        UK2Node_CallFunction* ChgPO = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3340, 0);
        DGRBP::Connect(InChar, ChgPO->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgPO->FindPin(TEXT("NewState"))->DefaultValue = TEXT("PassedOut");

        // UsableComponent->SetCanUse(false)
        UK2Node_VariableGet* GetUsable = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 3360, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetUsable->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 3620, 0);
        DGRBP::Connect(GetUsable->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("false");

        DGRBP::Exec(ClearCMode, SetHolder);
        DGRBP::Exec(SetHolder, SetFallT);
        DGRBP::Exec(SetFallT, AddUniq);
        DGRBP::Exec(AddUniq, AllocSlot);
        DGRBP::Exec(AllocSlot, SetLSlot);
        DGRBP::Exec(SetLSlot, CastInt);
        DGRBP::Exec(CastInt, SyncBust);
        DGRBP::Exec(SyncBust, SetLoc);
        DGRBP::Exec(CastInt, SetLoc, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(SetLoc, ChgPO);
        DGRBP::Exec(ChgPO, SetCan);
        DGRBP::Exec(SetCan, Res);
    }

    // 9. Function: TriggerRunDefeat(bUseMedBay: bool)
    //    - Cancels WipeCountdownTimer, increments DefeatTriggerCount, records LastDefeatUsedMedBay = bUseMedBay
    //    - Sets bInDGRGame = false
    //    - Loops ActivePlayerCharacters:
    //      * If bUseMedBay == true: for passed-out players -> UsableComponent->SetCanUse(true),
    //        IntoxicationComponent->ClearIntoxication(), BP_PassedOut->ExecuteMedBaySequence()
    //      * If bUseMedBay == false: for players in DownedInGamePlayers -> UsableComponent->SetCanUse(true),
    //        if GetExactIntoxicationPct() >= 100 -> SyncDGRAlcohol(99, 100, false) (100% -> 99%),
    //        ChangeState(Walking) with WakeInBed == false (wakes in place!)
    //    - Clears DownedInGamePlayers, DownedFallSlotByKey, CounterHolderPlayerId = ""
    //    - Calls EndRoundToSideA()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TriggerRunDefeat"), Entry);
        UEdGraphPin* InMedBay = Entry->CreateUserDefinedPin(TEXT("bUseMedBay"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Chars"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass(), EPinContainerType::Array));

        UK2Node_CallFunction* CallCancel = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 220, 0);
        UK2Node_VariableSet* SetInG = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 480, 0);
        SetInG->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetLastMed = DGRBP::AddVarSet(G, TEXT("LastDefeatUsedMedBay"), 740, 0);
        DGRBP::Connect(InMedBay, SetLastMed->FindPin(TEXT("LastDefeatUsedMedBay")));

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("DefeatTriggerCount"), 760, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 960, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("DefeatTriggerCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("DefeatTriggerCount"), 1020, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("DefeatTriggerCount")));

        DGRBP::Exec(Entry, CallCancel);
        DGRBP::Exec(CallCancel, SetInG);
        DGRBP::Exec(SetInG, SetLastMed);
        DGRBP::Exec(SetLastMed, SetCnt);

        // Snapshot ActivePlayerCharacters into L_Chars
        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 1060, 220);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1280, 220);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetCnt, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetChars = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 1360, 280, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetChars->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* StoreChars = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chars"), 1600, 0);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), StoreChars->FindPin(TEXT("L_Chars")));
        DGRBP::Exec(BrGS, StoreChars, UEdGraphSchema_K2::PN_Then);

        // Loop L_Idx < L_Chars.Length()
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1640, 180);
        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Chars"), 1640, 240);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1840, 240);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Chars")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2040, 200);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1920, 0);
        DGRBP::Exec(StoreChars, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop body
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2160, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Chars")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurCharPin = ArrGet->FindPin(TEXT("Item"));

        // Increment node (shared loop tail)
        UK2Node_CallFunction* IncIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4160, 200);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), IncIdx->FindPin(TEXT("A")));
        IncIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4380, 0);
        DGRBP::Connect(IncIdx->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetIdx, BrLoop);

        // Branch on bUseMedBay
        UK2Node_IfThenElse* BrMed = DGRBP::AddBranch(G, 2240, 0);
        DGRBP::Exec(BrLoop, BrMed, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InMedBay, BrMed->GetConditionPin());

        // --- Branch TRUE (bUseMedBay == true): if PassedOut -> SetCanUse(true), ClearIntoxication(), ExecuteMedBaySequence() ---
        {
            UK2Node_CallFunction* GetSt = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"), 2460, -240);
            DGRBP::Connect(CurCharPin, GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* IsPO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 2680, -240);
            DGRBP::Connect(GetSt->GetReturnValuePin(), IsPO->FindPin(TEXT("A")));
            IsPO->FindPin(TEXT("B"))->DefaultValue = TEXT("11");

            UK2Node_IfThenElse* BrPO = DGRBP::AddBranch(G, 2500, -140);
            DGRBP::Exec(BrMed, BrPO, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(IsPO->GetReturnValuePin(), BrPO->GetConditionPin());
            DGRBP::Exec(BrPO, SetIdx, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2740, -60, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2820, -180);
            DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3080, -60, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ClearInt = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication"), 3160, -180);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ClearInt->FindPin(UEdGraphSchema_K2::PN_Self));

            UK2Node_CallFunction* GetPOComp = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetComponentByClass"), 3460, -180);
            DGRBP::Connect(CurCharPin, GetPOComp->FindPin(UEdGraphSchema_K2::PN_Self));
            GetPOComp->FindPin(TEXT("ComponentClass"))->DefaultObject = PassedOutClass;
            UK2Node_DynamicCast* CastPO = DGRBP::AddCast(G, PassedOutClass, 3760, -180);
            DGRBP::Connect(GetPOComp->GetReturnValuePin(), CastPO->GetCastSourcePin());

            UK2Node_CallFunction* CallMed = DGRBP::AddCall(G, PassedOutClass, TEXT("ExecuteMedBaySequence"), 4040, -180);
            DGRBP::Connect(CastPO->GetCastResultPin(), CallMed->FindPin(UEdGraphSchema_K2::PN_Self));

            DGRBP::Exec(BrPO, SetCan, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCan, ClearInt);
            DGRBP::Exec(ClearInt, CastPO);
            DGRBP::Exec(CastPO, CallMed);
            DGRBP::Exec(CallMed, SetIdx);
            DGRBP::Exec(CastPO, SetIdx, UEdGraphSchema_K2::PN_CastFailed);
        }

        // --- Branch FALSE (bUseMedBay == false): if IsPlayerDownedInGame -> SetCanUse(true), 100%->99%, ChangeState(Walking) ---
        {
            UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2460, 260);
            DGRBP::Connect(CurCharPin, ResKey->FindPin(TEXT("TargetChar")));
            UK2Node_CallFunction* IsInD = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 2720, 260);
            DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsInD->FindPin(TEXT("PlayerKey")));

            UK2Node_IfThenElse* BrInD = DGRBP::AddBranch(G, 2500, 140);
            DGRBP::Exec(BrMed, BrInD, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(IsInD->FindPin(TEXT("bIsDowned")), BrInD->GetConditionPin());
            DGRBP::Exec(BrInD, SetIdx, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2740, 340, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2820, 140);
            DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

            // Ensure WakeInBed == false and ChangeState(Walking) in place FIRST,
            // then restore 99% intoxication (because C++ PassedOutState::ExitState clears IntoxicationPercent on exit!)
            UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3120, 140);
            DGRBP::Connect(CurCharPin, ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
            ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3380, 340, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 3460, 140);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

            UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 3740, 360, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* Sync99 = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 3820, 140);
            DGRBP::Connect(CastInt->GetCastResultPin(), Sync99->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("CurrentAlcohol")));
            DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("AlcoholMax")));
            Sync99->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

            DGRBP::Exec(BrInD, SetCan, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCan, ChgWalk);
            DGRBP::Exec(ChgWalk, CastInt);
            DGRBP::Exec(CastInt, Sync99);
            DGRBP::Exec(Sync99, SetIdx);
            DGRBP::Exec(CastInt, SetIdx, UEdGraphSchema_K2::PN_CastFailed);
        }

        // Loop finished (or no GS): clear DownedInGamePlayers, DownedFallSlotByKey, CounterHolderPlayerId, call EndRoundToSideA
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1920, 560);
        UK2Node_CallArrayFunction* ClrDown = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2160, 520);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), ClrDown->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 2180, 620);
        UK2Node_CallFunction* ClrSlots = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2440, 520);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), ClrSlots->FindPin(TEXT("TargetMap")));

        UK2Node_VariableSet* ClrHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 2700, 520);
        ClrHolder->FindPin(TEXT("CounterHolderPlayerId"))->DefaultValue = TEXT("");

        UK2Node_CallFunction* EndSideA = DGRBP::AddSelfCall(G, TEXT("EndRoundToSideA"), 3020, 520);

        // Defeat ends the run (not intermission) and unlocks Hard Mode toggle in W_DGR_BarMenuPanel (SPEC.md §3.3, §7)
        UK2Node_VariableSet* ClrRun = DGRBP::AddVarSet(G, TEXT("bRunInProgress"), 3300, 520);
        ClrRun->FindPin(TEXT("bRunInProgress"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrIntM = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 3540, 520);
        ClrIntM->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrLoop, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrGS, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrDown, ClrSlots);
        DGRBP::Exec(ClrSlots, ClrHolder);
        DGRBP::Exec(ClrHolder, EndSideA);
        DGRBP::Exec(EndSideA, ClrRun);
        DGRBP::Exec(ClrRun, ClrIntM);
    }

    // 10. Function: HandlePlayerDisconnectedDuringWipe(PlayerKey: FString)
    //     Removes PlayerKey from DownedInGamePlayers & DownedFallSlotByKey;
    //     if bWipeCountdownActive && IsAllPlayersPassedOut() && !HasAnyDownedPlayerAvailableLP() -> immediate TriggerRunDefeat(true)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HandlePlayerDisconnectedDuringWipe"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 120);
        UK2Node_CallArrayFunction* RemItem = DGRBP::AddArrayCall(G, TEXT("Array_RemoveItem"), 440, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), RemItem->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, RemItem->FindPin(TEXT("Item")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 480, 140);
        UK2Node_CallFunction* RemSlot = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 740, 0);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), RemSlot->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, RemSlot->FindPin(TEXT("Key")));

        UK2Node_VariableGet* GetWipe = DGRBP::AddVarGet(G, TEXT("bWipeCountdownActive"), 780, 160);
        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(G, TEXT("IsAllPlayersPassedOut"), 780, 240);
        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(G, TEXT("HasAnyDownedPlayerAvailableLP"), 780, 320);
        UK2Node_CallFunction* NoLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1040, 320);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), NoLP->FindPin(TEXT("A")));

        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1040, 180);
        DGRBP::Connect(GetWipe->FindPin(TEXT("bWipeCountdownActive")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), And1->FindPin(TEXT("B")));
        UK2Node_CallFunction* And2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1240, 220);
        DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(NoLP->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrEarly = DGRBP::AddBranch(G, 1080, 0);
        DGRBP::Connect(And2->GetReturnValuePin(), BrEarly->GetConditionPin());

        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(G, TEXT("TriggerRunDefeat"), 1360, 0);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");

        DGRBP::Exec(Entry, RemItem);
        DGRBP::Exec(RemItem, RemSlot);
        DGRBP::Exec(RemSlot, BrEarly);
        DGRBP::Exec(BrEarly, CallDef, UEdGraphSchema_K2::PN_Then);
    }

    // 10b. Function: OnPlayerSeatedAtCounter(SeatedChar: APlayerCharacter*)
    //      Transfers CounterHolderPlayerId to the newly seated player and resets CounterHolderFallTime = -1.0
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("OnPlayerSeatedAtCounter"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("SeatedChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 580, 140);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));

        UK2Node_VariableSet* SetHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 840, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetHolder->FindPin(TEXT("CounterHolderPlayerId")));

        UK2Node_VariableSet* ResetFallT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 1140, 0);
        ResetFallT->FindPin(TEXT("CounterHolderFallTime"))->DefaultValue = TEXT("-1.0");

        DGRBP::Exec(BrC, SetHolder, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetHolder, ResetFallT);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // 11. Wire pre-declared EventGraph custom events on BP_DGR_GameManager:
    //     - EnforcePassedOutReviveBlock(TargetChar)
    //     - HandleDGRTeamPassedOut()
    //     - TickWipeCountdown()
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
    UK2Node_CustomEvent* EvEnf = nullptr;
    UK2Node_CustomEvent* EvTeam = nullptr;
    UK2Node_CustomEvent* EvTick = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CustomEvent* Ev = Cast<UK2Node_CustomEvent>(N)) {
            if (Ev->CustomFunctionName == TEXT("EnforcePassedOutReviveBlock")) EvEnf = Ev;
            else if (Ev->CustomFunctionName == TEXT("HandleDGRTeamPassedOut")) EvTeam = Ev;
            else if (Ev->CustomFunctionName == TEXT("TickWipeCountdown")) EvTick = Ev;
        }
    }
    if (!EvEnf || !EvTeam || !EvTick) {
        OutErr = TEXT("Pre-declared PassedOut custom events not found on BP_DGR_GameManager");
        return false;
    }

    // 11a. EnforcePassedOutReviveBlock(TargetChar):
    //      If TargetChar is valid && IsPlayerDownedInGame(ResolvePlayerKeyForChar(TargetChar)) -> UsableComponent->SetCanUse(false)
    {
        UEdGraphPin* InChar = EvEnf->FindPin(TEXT("TargetChar"));
        UK2Node_CallFunction* ValC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 260, 5720);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(EG, 460, 5600);
        DGRBP::Exec(EvEnf, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(EG, TEXT("ResolvePlayerKeyForChar"), 660, 5720);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(EG, TEXT("IsPlayerDownedInGame"), 920, 5720);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_IfThenElse* BrDown = DGRBP::AddBranch(EG, 1180, 5600);
        DGRBP::Exec(BrC, BrDown, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), BrDown->GetConditionPin());

        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(EG, TEXT("UsableComponent"), 1400, 5720, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(EG, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 1640, 5600);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrDown, SetCan, UEdGraphSchema_K2::PN_Then);
    }

    // 11b. HandleDGRTeamPassedOut():
    //      If !bInDGRGame || bWipeCountdownActive -> return.
    //      If HasAnyDownedPlayerAvailableLP():
    //          bWipeCountdownActive = true; WipeCountdownRemaining = 10.0;
    //          WipeCountdownHandle = K2_SetTimer(this, "TickWipeCountdown", 0.25, bLooping=true)
    //      Else:
    //          TriggerRunDefeat(bUseMedBay = true)
    {
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(EG, TEXT("bInDGRGame"), 240, 6120);
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bWipeCountdownActive"), 240, 6180);
        UK2Node_CallFunction* NotAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 460, 6180);
        DGRBP::Connect(GetAct->FindPin(TEXT("bWipeCountdownActive")), NotAct->FindPin(TEXT("A")));
        UK2Node_CallFunction* Guard = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 660, 6140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), Guard->FindPin(TEXT("A")));
        DGRBP::Connect(NotAct->GetReturnValuePin(), Guard->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrGuard = DGRBP::AddBranch(EG, 860, 6000);
        DGRBP::Exec(EvTeam, BrGuard);
        DGRBP::Connect(Guard->GetReturnValuePin(), BrGuard->GetConditionPin());

        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(EG, TEXT("HasAnyDownedPlayerAvailableLP"), 1080, 6140);
        UK2Node_IfThenElse* BrLP = DGRBP::AddBranch(EG, 1340, 6000);
        DGRBP::Exec(BrGuard, BrLP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), BrLP->GetConditionPin());

        // True (LP > 0): start 10s WipeCountdownTimer
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(EG, TEXT("bWipeCountdownActive"), 1600, 5920);
        SetAct->FindPin(TEXT("bWipeCountdownActive"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(EG, TEXT("WipeCountdownRemaining"), 1860, 5920);
        SetRem->FindPin(TEXT("WipeCountdownRemaining"))->DefaultValue = TEXT("10.0");

        UK2Node_CallFunction* SetTimer = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2140, 5920);
        SetTimer->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TickWipeCountdown");
        SetTimer->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        SetTimer->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");

        UK2Node_VariableSet* SetH = DGRBP::AddVarSet(EG, TEXT("WipeCountdownHandle"), 2480, 5920);
        DGRBP::Connect(SetTimer->GetReturnValuePin(), SetH->FindPin(TEXT("WipeCountdownHandle")));

        DGRBP::Exec(BrLP, SetAct, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetAct, SetRem);
        DGRBP::Exec(SetRem, SetTimer);
        DGRBP::Exec(SetTimer, SetH);

        // False (LP == 0): immediate TriggerRunDefeat(bUseMedBay = true)
        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(EG, TEXT("TriggerRunDefeat"), 1600, 6140);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrLP, CallDef, UEdGraphSchema_K2::PN_Else);
    }

    // 11c. TickWipeCountdown():
    //      If !bWipeCountdownActive -> CancelWipeCountdown()
    //      Else if !IsAllPlayersPassedOut() -> CancelWipeCountdown() (Late Join / revive)
    //      Else if !HasAnyDownedPlayerAvailableLP() -> TriggerRunDefeat(true) (disconnect of last LP holder)
    //      Else: WipeCountdownRemaining -= 0.25; if <= 0.0 -> TriggerRunDefeat(true)
    {
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bWipeCountdownActive"), 240, 6520);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 440, 6400);
        DGRBP::Exec(EvTick, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bWipeCountdownActive")), BrAct->GetConditionPin());

        UK2Node_CallFunction* Cancel0 = DGRBP::AddSelfCall(EG, TEXT("CancelWipeCountdown"), 680, 6620);
        DGRBP::Exec(BrAct, Cancel0, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(EG, TEXT("IsAllPlayersPassedOut"), 680, 6500);
        UK2Node_IfThenElse* BrAll = DGRBP::AddBranch(EG, 940, 6400);
        DGRBP::Exec(BrAct, BrAll, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), BrAll->GetConditionPin());
        DGRBP::Exec(BrAll, Cancel0, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(EG, TEXT("HasAnyDownedPlayerAvailableLP"), 1180, 6500);
        UK2Node_IfThenElse* BrLP = DGRBP::AddBranch(EG, 1460, 6400);
        DGRBP::Exec(BrAll, BrLP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), BrLP->GetConditionPin());

        UK2Node_CallFunction* DefNow = DGRBP::AddSelfCall(EG, TEXT("TriggerRunDefeat"), 1740, 6600);
        DefNow->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrLP, DefNow, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetRem = DGRBP::AddVarGet(EG, TEXT("WipeCountdownRemaining"), 1700, 6480);
        UK2Node_CallFunction* Sub = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 1920, 6480);
        DGRBP::Connect(GetRem->FindPin(TEXT("WipeCountdownRemaining")), Sub->FindPin(TEXT("A")));
        Sub->FindPin(TEXT("B"))->DefaultValue = TEXT("0.25");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(EG, TEXT("WipeCountdownRemaining"), 2140, 6400);
        DGRBP::Connect(Sub->GetReturnValuePin(), SetRem->FindPin(TEXT("WipeCountdownRemaining")));

        UK2Node_CallFunction* Le0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 2380, 6500);
        DGRBP::Connect(Sub->GetReturnValuePin(), Le0->FindPin(TEXT("A")));
        Le0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_IfThenElse* BrExp = DGRBP::AddBranch(EG, 2580, 6400);
        DGRBP::Connect(Le0->GetReturnValuePin(), BrExp->GetConditionPin());

        DGRBP::Exec(BrLP, SetRem, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRem, BrExp);
        DGRBP::Exec(BrExp, DefNow, UEdGraphSchema_K2::PN_Then);
    }

    // 12. Hook Server_HandleStartOrContinueRequest (set bInDGRGame = true) and EndRoundToSideA (set bInDGRGame = false)
    {
        UK2Node_FunctionEntry* StartEntry = nullptr;
        UEdGraph* StartG = DGRBP::FindFunctionGraph(GMBP, TEXT("Server_HandleStartOrContinueRequest"), StartEntry);
        if (StartG) {
            for (UEdGraphNode* N : StartG->Nodes) {
                if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                    if (Call->FunctionReference.GetMemberName() == TEXT("StartBattleRound")) {
                        UEdGraphPin* ThenPin = Call->FindPin(UEdGraphSchema_K2::PN_Then);
                        TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                        ThenPin->BreakAllPinLinks();
                        UK2Node_VariableSet* SetInG = DGRBP::AddVarSet(StartG, TEXT("bInDGRGame"), Call->NodePosX + 260, Call->NodePosY);
                        SetInG->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("true");
                        DGRBP::Exec(Call, SetInG);
                        for (UEdGraphPin* P : NextPins) {
                            DGRBP::Connect(SetInG->FindPin(UEdGraphSchema_K2::PN_Then), P);
                        }
                        break;
                    }
                }
            }
        }
        UK2Node_FunctionEntry* EndEntry = nullptr;
        UEdGraph* EndG = DGRBP::FindFunctionGraph(GMBP, TEXT("EndRoundToSideA"), EndEntry);
        if (EndG && EndEntry) {
            UEdGraphPin* EntryThen = EndEntry->FindPin(UEdGraphSchema_K2::PN_Then);
            TArray<UEdGraphPin*> NextPins = EntryThen->LinkedTo;
            EntryThen->BreakAllPinLinks();
            UK2Node_VariableSet* SetInG0 = DGRBP::AddVarSet(EndG, TEXT("bInDGRGame"), 180, -80);
            SetInG0->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");
            DGRBP::Exec(EndEntry, SetInG0);
            for (UEdGraphPin* P : NextPins) {
                DGRBP::Connect(SetInG0->FindPin(UEdGraphSchema_K2::PN_Then), P);
            }
        }
    }

    // 13. Hook HandlePlayerStateDestroyed -> call HandlePlayerDisconnectedDuringWipe(PlayerKey)
    {
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("Map_Add")) {
                    if (UEdGraphPin* MapPin = Call->FindPin(TEXT("TargetMap"))) {
                        if (MapPin->LinkedTo.Num() > 0 && MapPin->LinkedTo[0]->PinName == TEXT("DisconnectTimestamps")) {
                            UEdGraphPin* KeyPin = Call->FindPin(TEXT("Key"));
                            UEdGraphPin* ThenPin = Call->FindPin(UEdGraphSchema_K2::PN_Then);
                            if (KeyPin && KeyPin->LinkedTo.Num() > 0 && ThenPin) {
                                UEdGraphPin* SrcKeyPin = KeyPin->LinkedTo[0];
                                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                                ThenPin->BreakAllPinLinks();
                                UK2Node_CallFunction* CallDisc = DGRBP::AddSelfCall(
                                    EG, TEXT("HandlePlayerDisconnectedDuringWipe"), Call->NodePosX + 260, Call->NodePosY);
                                DGRBP::Connect(SrcKeyPin, CallDisc->FindPin(TEXT("PlayerKey")));
                                DGRBP::Exec(Call, CallDisc);
                                for (UEdGraphPin* P : NextPins) {
                                    DGRBP::Connect(CallDisc->FindPin(UEdGraphSchema_K2::PN_Then), P);
                                }
                            }
                            break;
                        }
                    }
                }
            }
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    return true;
}

} // namespace DGRPassedOutMgr
