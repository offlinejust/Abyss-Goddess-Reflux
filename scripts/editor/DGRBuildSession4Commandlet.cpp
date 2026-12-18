#include "DGRBuildSession4Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildSubtitlesWidget.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/ActorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "EInputKeys.h"
#include "Engine/EngineTypes.h"
#include "FindInBlueprintManager.h"
#include "FSDPlayerController.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SaveGame.h"
#include "InstantUsable.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetGuidLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "SpaceRigBar.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession4, Log, All);

namespace {

// Helper: wire Bool OR chain across multiple bool pins
UEdGraphPin* WireOrChain(UEdGraph* Graph, const TArray<UEdGraphPin*>& BoolPins, int32 BaseX, int32 BaseY) {
    if (BoolPins.Num() == 0) return nullptr;
    UEdGraphPin* Acc = BoolPins[0];
    for (int32 i = 1; i < BoolPins.Num(); ++i) {
        UK2Node_CallFunction* OrNode = DGRBP::AddCall(
            Graph, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), BaseX + i * 160, BaseY);
        DGRBP::Connect(Acc, OrNode->FindPin(TEXT("A")));
        DGRBP::Connect(BoolPins[i], OrNode->FindPin(TEXT("B")));
        Acc = OrNode->GetReturnValuePin();
    }
    return Acc;
}

// 1. BP_DGR_ClientIdSave (USaveGame)
UBlueprint* BuildClientIdSave(FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_ClientIdSave"), USaveGame::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_ClientIdSave");
        return nullptr;
    }
    DGRBP::AddVariable(BP, TEXT("ClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// 2a. BP_DGR_PlayerBridge skeleton (for mutual reference with BP_DGR_GameManager)
UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_PlayerBridge"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_PlayerBridge");
        return nullptr;
    }
    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    DGRBP::AddVariable(BP, TEXT("OwnerPlayerState"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("RegisteredPlayerKey"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    DGRBP::AddVariable(BP, TEXT("bLocalClientInitialized"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bOnlyRelevantToOwner = true;
        CDO->bAlwaysRelevant = false;
        CDO->NetUpdateFrequency = 10.0f;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// 3. BP_DGR_GameManager (AActor, bReplicates=true, bAlwaysRelevant=true)
UBlueprint* BuildGameManager(UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP, FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_GameManager"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_GameManager");
        return nullptr;
    }

    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* FemmeClass = FemmeBP->GeneratedClass;
    UClass* SubtitlesClass = SubtitlesWBP->GeneratedClass;

    // Member variables
    DGRBP::AddVariable(BP, TEXT("bHideLloydVisuals"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"), true, true);
    DGRBP::AddVariable(BP, TEXT("FemmeBillboard"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, FemmeClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("SubtitlesWidget"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SubtitlesClass));
    DGRBP::AddVariable(BP, TEXT("TipJarUsable"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UInstantUsable::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("GreetBox"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UBoxComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("LastGreetTime"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("-100.0"));
    DGRBP::AddVariable(BP, TEXT("TipReactionCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("GreetReactionCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("bBarInteractionsBound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("BartenderActor"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, ASpaceRigBar::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("LloydHiddenCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("PlayerBridges"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                             UEdGraphSchema_K2::PC_Object, BridgeClass));
    DGRBP::AddVariable(BP, TEXT("PlayerKeysByState"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                             UEdGraphSchema_K2::PC_String, nullptr));
    DGRBP::AddVariable(BP, TEXT("DisconnectTimestamps"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Float, nullptr));
    DGRBP::AddVariable(BP, TEXT("BoundControllers"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AFSDPlayerController::StaticClass(),
                                          EPinContainerType::Array));

    // --- Function: IsLloydVisualComponent(CompName: FString) -> bool ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsLloydVisualComponent"), Entry);
        UEdGraphPin* InName = Entry->CreateUserDefinedPin(
            TEXT("CompName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_FunctionResult* Result = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1400, 0);
        if (!Result->FindPin(UEdGraphSchema_K2::PN_Execute)) {
            Result->AllocateDefaultPins();
        }
        UEdGraphPin* OutMatch = Result->CreateUserDefinedPin(
            TEXT("bIsLloydVisual"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);

        const TArray<FString> Prefixes = {
            TEXT("BartenderMesh"),
            TEXT("Hat_"),
            TEXT("SM_XmasCapStandalone"),
            TEXT("SK_Moustache"),
            TEXT("SupporterParticleSystem"),
            TEXT("Cable1"),
            TEXT("Cable2"),
            TEXT("Cable3")
        };

        TArray<UEdGraphPin*> Checks;
        for (int32 i = 0; i < Prefixes.Num(); ++i) {
            UK2Node_CallFunction* SW = DGRBP::AddCall(
                G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), 300, i * 110);
            DGRBP::Connect(InName, SW->FindPin(TEXT("SourceString")));
            SW->FindPin(TEXT("InPrefix"))->DefaultValue = Prefixes[i];
            SW->FindPin(TEXT("SearchCase"))->DefaultValue = TEXT("IgnoreCase");
            Checks.Add(SW->GetReturnValuePin());
        }

        UEdGraphPin* AnyMatch = WireOrChain(G, Checks, 600, 200);
        DGRBP::Connect(AnyMatch, OutMatch);
        DGRBP::Exec(Entry, Result);
    }

    // --- Function: HideLloydVisuals() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("HideLloydVisuals"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Comps"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UActorComponent::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Count"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // If !bHideLloydVisuals -> return
        UK2Node_VariableGet* GetHideFlag = DGRBP::AddVarGet(G, TEXT("bHideLloydVisuals"), 150, 120);
        UK2Node_IfThenElse* BrFlag = DGRBP::AddBranch(G, 320, 0);
        DGRBP::Exec(Entry, BrFlag);
        DGRBP::Connect(GetHideFlag->FindPin(TEXT("bHideLloydVisuals")), BrFlag->GetConditionPin());

        // Check if BartenderActor is valid; if not, GetActorOfClass(ASpaceRigBar)
        UK2Node_VariableGet* GetBar1 = DGRBP::AddVarGet(G, TEXT("BartenderActor"), 480, 140);
        UK2Node_CallFunction* IsValidBar1 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 620, 140);
        DGRBP::Connect(GetBar1->FindPin(TEXT("BartenderActor")), IsValidBar1->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasBar = DGRBP::AddBranch(G, 780, 0);
        DGRBP::Exec(BrFlag, BrHasBar, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsValidBar1->GetReturnValuePin(), BrHasBar->GetConditionPin());

        // False branch: find ASpaceRigBar and cache
        UK2Node_CallFunction* FindBar = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 960, 180);
        FindBar->FindPin(TEXT("ActorClass"))->DefaultObject = ASpaceRigBar::StaticClass();
        UK2Node_DynamicCast* CastBar = DGRBP::AddCast(G, ASpaceRigBar::StaticClass(), 1200, 180);
        DGRBP::Connect(FindBar->GetReturnValuePin(), CastBar->GetCastSourcePin());
        UK2Node_VariableSet* SetBar = DGRBP::AddVarSet(G, TEXT("BartenderActor"), 1440, 180);
        DGRBP::Connect(CastBar->GetCastResultPin(), SetBar->FindPin(TEXT("BartenderActor")));
        DGRBP::Exec(BrHasBar, FindBar, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(FindBar, CastBar);
        DGRBP::Exec(CastBar, SetBar);

        // Merge point: re-check BartenderActor valid
        UK2Node_VariableGet* GetBar2 = DGRBP::AddVarGet(G, TEXT("BartenderActor"), 1650, 140);
        UK2Node_CallFunction* IsValidBar2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1800, 140);
        DGRBP::Connect(GetBar2->FindPin(TEXT("BartenderActor")), IsValidBar2->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValidBar2 = DGRBP::AddBranch(G, 1980, 0);
        DGRBP::Exec(BrHasBar, BrValidBar2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBar, BrValidBar2);
        DGRBP::Connect(IsValidBar2->GetReturnValuePin(), BrValidBar2->GetConditionPin());

        // GetComponentsByClass(USceneComponent) -> L_Comps
        UK2Node_CallFunction* GetComps = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), 2200, 0);
        DGRBP::Connect(GetBar2->FindPin(TEXT("BartenderActor")), GetComps->FindPin(UEdGraphSchema_K2::PN_Self));
        GetComps->FindPin(TEXT("ComponentClass"))->DefaultObject = USceneComponent::StaticClass();

        UK2Node_VariableSet* SetComps = DGRBP::AddLocalVarSet(G, G, TEXT("L_Comps"), 2480, 0);
        DGRBP::Connect(GetComps->GetReturnValuePin(), SetComps->FindPin(TEXT("L_Comps")));
        DGRBP::Exec(BrValidBar2, SetComps, UEdGraphSchema_K2::PN_Then);

        // L_Idx = 0; L_Count = 0
        UK2Node_VariableSet* ResetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2720, 0);
        ResetIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ResetCnt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Count"), 2920, 0);
        ResetCnt->FindPin(TEXT("L_Count"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetComps, ResetIdx);
        DGRBP::Exec(ResetIdx, ResetCnt);

        // Loop condition: L_Idx < L_Comps.Length()
        UK2Node_VariableGet* GetCompsLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Comps"), 3100, 220);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3280, 220);
        DGRBP::Connect(GetCompsLoop->FindPin(TEXT("L_Comps")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdxLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 3280, 120);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3480, 150);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 3680, 0);
        DGRBP::Exec(ResetCnt, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop end (False): LloydHiddenCount = L_Count
        UK2Node_VariableGet* GetCntEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_Count"), 3850, 320);
        UK2Node_VariableSet* SetHiddenCnt = DGRBP::AddVarSet(G, TEXT("LloydHiddenCount"), 4020, 320);
        DGRBP::Connect(GetCntEnd->FindPin(TEXT("L_Count")), SetHiddenCnt->FindPin(TEXT("LloydHiddenCount")));
        DGRBP::Exec(BrLoop, SetHiddenCnt, UEdGraphSchema_K2::PN_Else);

        // Loop body (True): Comp = L_Comps[L_Idx]
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3900, 120);
        DGRBP::Connect(GetCompsLoop->FindPin(TEXT("L_Comps")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetObjName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 4120, 120);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetObjName->FindPin(TEXT("Object")));

        UK2Node_CallFunction* IsLloyd = DGRBP::AddSelfCall(G, TEXT("IsLloydVisualComponent"), 4360, 120);
        DGRBP::Connect(GetObjName->GetReturnValuePin(), IsLloyd->FindPin(TEXT("CompName")));

        UK2Node_IfThenElse* BrMatch = DGRBP::AddBranch(G, 4620, 0);
        DGRBP::Exec(BrLoop, IsLloyd, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(IsLloyd, BrMatch);
        DGRBP::Connect(IsLloyd->FindPin(TEXT("bIsLloydVisual")), BrMatch->GetConditionPin());

        // Match -> Cast<USceneComponent> -> SetVisibility(false, true), SetHiddenInGame(true, true), L_Count++
        UK2Node_DynamicCast* CastSC = DGRBP::AddCast(G, USceneComponent::StaticClass(), 4820, -80);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastSC->GetCastSourcePin());

        UK2Node_CallFunction* SetVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 5060, -80);
        DGRBP::Connect(CastSC->GetCastResultPin(), SetVis->FindPin(UEdGraphSchema_K2::PN_Self));
        SetVis->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        SetVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* SetHid = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetHiddenInGame"), 5320, -80);
        DGRBP::Connect(CastSC->GetCastResultPin(), SetHid->FindPin(UEdGraphSchema_K2::PN_Self));
        SetHid->FindPin(TEXT("NewHidden"))->DefaultValue = TEXT("true");
        SetHid->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");

        UK2Node_VariableGet* GetCntBody = DGRBP::AddLocalVarGet(G, G, TEXT("L_Count"), 5540, 40);
        UK2Node_CallFunction* AddCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5680, 40);
        DGRBP::Connect(GetCntBody->FindPin(TEXT("L_Count")), AddCnt->FindPin(TEXT("A")));
        AddCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncCnt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Count"), 5860, -80);
        DGRBP::Connect(AddCnt->GetReturnValuePin(), IncCnt->FindPin(TEXT("L_Count")));

        DGRBP::Exec(BrMatch, CastSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastSC, SetVis);
        DGRBP::Exec(SetVis, SetHid);
        DGRBP::Exec(SetHid, IncCnt);

        // Next iteration: L_Idx = L_Idx + 1 -> BrLoop
        UK2Node_CallFunction* AddIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6020, 160);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), AddIdx->FindPin(TEXT("A")));
        AddIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 6200, 0);
        DGRBP::Connect(AddIdx->GetReturnValuePin(), IncIdx->FindPin(TEXT("L_Idx")));

        DGRBP::Exec(IncCnt, IncIdx);
        DGRBP::Exec(CastSC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrMatch, IncIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncIdx, BrLoop);
    }

    // --- OnRep_bHideLloydVisuals ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(BP, TEXT("OnRep_bHideLloydVisuals"), Entry);
        if (G && Entry) {
            UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(G, TEXT("HideLloydVisuals"), 280, 0);
            DGRBP::Exec(Entry, CallHide);
        }
    }

    // --- Function: RegisterPlayerClientId(InPlayerState: APlayerState*, InClientGuid: FString) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RegisterPlayerClientId"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("InPlayerState"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InGuid = Entry->CreateUserDefinedPin(
            TEXT("InClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* IsValidPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 220, 120);
        DGRBP::Connect(InPS, IsValidPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValid = DGRBP::AddBranch(G, 400, 0);
        DGRBP::Exec(Entry, BrValid);
        DGRBP::Connect(IsValidPS->GetReturnValuePin(), BrValid->GetConditionPin());

        // PlayerKey = PlayerName + "_" + ClientGuid
        UK2Node_CallFunction* GetName = DGRBP::AddCall(G, APlayerState::StaticClass(), TEXT("GetPlayerName"), 560, 160);
        DGRBP::Connect(InPS, GetName->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Concat1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 780, 160);
        DGRBP::Connect(GetName->GetReturnValuePin(), Concat1->FindPin(TEXT("A")));
        Concat1->FindPin(TEXT("B"))->DefaultValue = TEXT("_");

        UK2Node_CallFunction* Concat2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 980, 160);
        DGRBP::Connect(Concat1->GetReturnValuePin(), Concat2->FindPin(TEXT("A")));
        DGRBP::Connect(InGuid, Concat2->FindPin(TEXT("B")));

        // PlayerKeysByState.Add(InPS, PlayerKey)
        UK2Node_VariableGet* GetKeysMap = DGRBP::AddVarGet(G, TEXT("PlayerKeysByState"), 1020, -120);
        UK2Node_CallFunction* MapAdd = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1220, 0);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapAdd->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InPS, MapAdd->FindPin(TEXT("Key")));
        DGRBP::Connect(Concat2->GetReturnValuePin(), MapAdd->FindPin(TEXT("Value")));
        DGRBP::Exec(BrValid, MapAdd, UEdGraphSchema_K2::PN_Then);

        // PrintString("[DGR_MOD] Registered PlayerKey=" + PlayerKey)
        UK2Node_CallFunction* ConcatLog = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1420, 160);
        ConcatLog->FindPin(TEXT("A"))->DefaultValue = TEXT("[DGR_MOD] Registered PlayerKey=");
        DGRBP::Connect(Concat2->GetReturnValuePin(), ConcatLog->FindPin(TEXT("B")));

        UK2Node_CallFunction* Print = DGRBP::AddPrint(G, TEXT(""), 1640, 0, false);
        DGRBP::Connect(ConcatLog->GetReturnValuePin(), Print->FindPin(TEXT("InString")));
        DGRBP::Exec(MapAdd, Print);
    }

    // --- EventGraph: BeginPlay, EnforceLloydHidden, PollPlayerArray, HandlePlayerStateDestroyed, HandlePlayerCharacterPossesed ---
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP);

    // Custom events
    UK2Node_CustomEvent* EvEnforce = DGRBP::AddCustomEvent(EG, TEXT("EnforceLloydHidden"), 0, 0, 420);
    {
        UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(EG, TEXT("HideLloydVisuals"), 280, 420);
        DGRBP::Exec(EvEnforce, CallHide);
    }

    UK2Node_CustomEvent* EvPossessed = DGRBP::AddCustomEvent(EG, TEXT("HandlePlayerCharacterPossesed"), 0, 0, 640);
    DGRBP::AddCustomEventParam(
        EvPossessed, TEXT("Pawn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APawn::StaticClass()));
    {
        UK2Node_CallFunction* Print = DGRBP::AddPrint(EG, TEXT("[DGR_MOD] OnPlayerCharacterPossesed triggered"), 340, 640, false);
        DGRBP::Exec(EvPossessed, Print);
    }

    UK2Node_CustomEvent* EvPSDestroyed = DGRBP::AddCustomEvent(EG, TEXT("HandlePlayerStateDestroyed"), 0, 0, 900);
    UEdGraphPin* DestroyedActorPin = DGRBP::AddCustomEventParam(
        EvPSDestroyed, TEXT("DestroyedActor"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    {
        UK2Node_DynamicCast* CastPS = DGRBP::AddCast(EG, APlayerState::StaticClass(), 300, 900);
        DGRBP::Exec(EvPSDestroyed, CastPS);
        DGRBP::Connect(DestroyedActorPin, CastPS->GetCastSourcePin());

        // Find PlayerKey in PlayerKeysByState -> save DisconnectTimestamp
        UK2Node_VariableGet* GetKeysMap = DGRBP::AddVarGet(EG, TEXT("PlayerKeysByState"), 560, 1080);
        UK2Node_CallFunction* MapFindKey = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 760, 1040);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapFindKey->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapFindKey->FindPin(TEXT("Key")));

        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(EG, 3, 600, 900);
        DGRBP::Exec(CastPS, Seq);

        // Seq 0: record DisconnectTimestamp if key found, then remove PlayerState from PlayerKeysByState
        UK2Node_IfThenElse* BrKeyFound = DGRBP::AddBranch(EG, 980, 900);
        DGRBP::Exec(Seq, BrKeyFound, TEXT("then_0"));
        DGRBP::Connect(MapFindKey->GetReturnValuePin(), BrKeyFound->GetConditionPin());

        UK2Node_CallFunction* GetTime = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 1180, 1060);
        UK2Node_VariableGet* GetDiscMap = DGRBP::AddVarGet(EG, TEXT("DisconnectTimestamps"), 1180, 980);
        UK2Node_CallFunction* MapAddDisc = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1420, 900);
        DGRBP::Connect(GetDiscMap->FindPin(TEXT("DisconnectTimestamps")), MapAddDisc->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(MapFindKey->FindPin(TEXT("Value")), MapAddDisc->FindPin(TEXT("Key")));
        DGRBP::Connect(GetTime->GetReturnValuePin(), MapAddDisc->FindPin(TEXT("Value")));
        DGRBP::Exec(BrKeyFound, MapAddDisc, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* MapRemKey = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 1720, 900);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapRemKey->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapRemKey->FindPin(TEXT("Key")));
        DGRBP::Exec(MapAddDisc, MapRemKey);

        // Seq 1: destroy and remove PlayerBridge
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(EG, TEXT("PlayerBridges"), 820, 1280);
        UK2Node_CallFunction* MapFindBr = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1020, 1260);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFindBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapFindBr->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrHasBr = DGRBP::AddBranch(EG, 1240, 1200);
        DGRBP::Exec(Seq, BrHasBr, TEXT("then_1"));
        DGRBP::Connect(MapFindBr->GetReturnValuePin(), BrHasBr->GetConditionPin());

        UK2Node_CallFunction* DestroyBr = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_DestroyActor"), 1480, 1200);
        DGRBP::Connect(MapFindBr->FindPin(TEXT("Value")), DestroyBr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrHasBr, DestroyBr, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* MapRemBr = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 1720, 1200);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapRemBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapRemBr->FindPin(TEXT("Key")));
        DGRBP::Exec(DestroyBr, MapRemBr);

        // Seq 2: remove owning AFSDPlayerController from BoundControllers to prevent stale UObject retention
        UK2Node_CallFunction* GetPSOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 820, 1460);
        DGRBP::Connect(CastPS->GetCastResultPin(), GetPSOwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastFsdPCDel = DGRBP::AddCast(EG, AFSDPlayerController::StaticClass(), 1060, 1440);
        DGRBP::Connect(GetPSOwn->GetReturnValuePin(), CastFsdPCDel->GetCastSourcePin());
        DGRBP::Exec(Seq, CastFsdPCDel, TEXT("then_2"));

        UK2Node_VariableGet* GetBoundDel = DGRBP::AddVarGet(EG, TEXT("BoundControllers"), 1320, 1520);
        UK2Node_CallArrayFunction* ArrRemPC = DGRBP::AddArrayCall(EG, TEXT("Array_RemoveItem"), 1540, 1440);
        DGRBP::Connect(GetBoundDel->FindPin(TEXT("BoundControllers")), ArrRemPC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPCDel->GetCastResultPin(), ArrRemPC->FindPin(TEXT("Item")));
        DGRBP::Exec(CastFsdPCDel, ArrRemPC);
    }

    // --- Function: PollPlayerArray() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PollPlayerArray"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Players"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PS"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetGameState"), 200, 120);
        UK2Node_CallFunction* IsValidGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 120);
        DGRBP::Connect(GetGS->GetReturnValuePin(), IsValidGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(IsValidGS->GetReturnValuePin(), BrGS->GetConditionPin());

        // Read AGameStateBase::PlayerArray
        UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerArray"), 760, 140, AGameStateBase::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetPA->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableSet* SetPlayers = DGRBP::AddLocalVarSet(G, G, TEXT("L_Players"), 980, 0);
        DGRBP::Connect(GetPA->FindPin(TEXT("PlayerArray")), SetPlayers->FindPin(TEXT("L_Players")));
        DGRBP::Exec(BrGS, SetPlayers, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ResetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1220, 0);
        ResetIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetPlayers, ResetIdx);

        // Loop condition: L_Idx < L_Players.Length()
        UK2Node_VariableGet* GetPLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Players"), 1420, 220);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1600, 220);
        DGRBP::Connect(GetPLoop->FindPin(TEXT("L_Players")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdxLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1600, 120);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1800, 150);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Exec(ResetIdx, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop body: L_PS = L_Players[L_Idx]
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2220, 140);
        DGRBP::Connect(GetPLoop->FindPin(TEXT("L_Players")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetPS = DGRBP::AddLocalVarSet(G, G, TEXT("L_PS"), 2460, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), SetPS->FindPin(TEXT("L_PS")));
        DGRBP::Exec(BrLoop, SetPS, UEdGraphSchema_K2::PN_Then);

        // Next iteration helper node
        UK2Node_CallFunction* AddIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4400, 260);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), AddIdx->FindPin(TEXT("A")));
        AddIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4600, 200);
        DGRBP::Connect(AddIdx->GetReturnValuePin(), IncIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(IncIdx, BrLoop);

        // Check if PlayerBridges already contains L_PS
        UK2Node_VariableGet* GetPS = DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 2640, 180);
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 2640, 100);
        UK2Node_CallFunction* MapContains = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Contains"), 2860, 120);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapContains->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), MapContains->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrExists = DGRBP::AddBranch(G, 3080, 0);
        DGRBP::Exec(SetPS, BrExists);
        DGRBP::Connect(MapContains->GetReturnValuePin(), BrExists->GetConditionPin());
        // Already tracked -> next
        DGRBP::Exec(BrExists, IncIdx, UEdGraphSchema_K2::PN_Then);

        // Not tracked -> GetOwner() -> Cast<APlayerController>
        UK2Node_CallFunction* GetOwner = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 3280, 140);
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), GetOwner->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, APlayerController::StaticClass(), 3500, 0);
        DGRBP::Exec(BrExists, CastPC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetOwner->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(CastPC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);

        // Spawn BP_DGR_PlayerBridge with Owner = PC
        UK2Node_SpawnActorFromClass* SpawnBr = DGRBP::AddSpawnActor(G, BridgeClass, 3760, 0);
        DGRBP::Exec(CastPC, SpawnBr);
        DGRBP::Connect(CastPC->GetCastResultPin(), SpawnBr->FindPin(TEXT("Owner")));

        // Set Bridge->OwnerPlayerState = L_PS
        UK2Node_VariableSet* SetBrPS = DGRBP::AddVarSet(G, TEXT("OwnerPlayerState"), 4060, 0, BridgeClass);
        DGRBP::Connect(SpawnBr->GetResultPin(), SetBrPS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), SetBrPS->FindPin(TEXT("OwnerPlayerState")));
        DGRBP::Exec(SpawnBr, SetBrPS);

        // PlayerBridges.Add(L_PS, Bridge)
        UK2Node_CallFunction* MapAddBr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 4320, 0);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapAddBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), MapAddBr->FindPin(TEXT("Key")));
        DGRBP::Connect(SpawnBr->GetResultPin(), MapAddBr->FindPin(TEXT("Value")));
        DGRBP::Exec(SetBrPS, MapAddBr);

        // Bind PS->OnDestroyed -> HandlePlayerStateDestroyed
        UK2Node_CreateDelegate* DelDest = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 4560, -140);
        DelDest->SelectedFunctionName = TEXT("HandlePlayerStateDestroyed");
        DelDest->AllocateDefaultPins();
        UK2Node_AddDelegate* BindDest = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 4760, 0);
        BindDest->SetFromProperty(AActor::StaticClass()->FindPropertyByName(TEXT("OnDestroyed")), false, AActor::StaticClass());
        BindDest->AllocateDefaultPins();
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), BindDest->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelDest->GetDelegateOutPin(), BindDest->GetDelegatePin());
        DGRBP::Exec(MapAddBr, BindDest);

        // Bind AFSDPlayerController::OnPlayerCharacterPossesed once per controller
        UK2Node_DynamicCast* CastFsdPC = DGRBP::AddCast(G, AFSDPlayerController::StaticClass(), 5000, 0);
        DGRBP::Exec(BindDest, CastFsdPC);
        DGRBP::Connect(CastPC->GetCastResultPin(), CastFsdPC->GetCastSourcePin());
        DGRBP::Exec(CastFsdPC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_VariableGet* GetBoundArr = DGRBP::AddVarGet(G, TEXT("BoundControllers"), 5240, 120);
        UK2Node_CallArrayFunction* ArrContains = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 5440, 120);
        DGRBP::Connect(GetBoundArr->FindPin(TEXT("BoundControllers")), ArrContains->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), ArrContains->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrBound = DGRBP::AddBranch(G, 5660, 0);
        DGRBP::Exec(CastFsdPC, BrBound);
        DGRBP::Connect(ArrContains->GetReturnValuePin(), BrBound->GetConditionPin());
        DGRBP::Exec(BrBound, IncIdx, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* ArrAdd = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 5900, 0);
        DGRBP::Connect(GetBoundArr->FindPin(TEXT("BoundControllers")), ArrAdd->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), ArrAdd->FindPin(TEXT("NewItem")));
        DGRBP::Exec(BrBound, ArrAdd, UEdGraphSchema_K2::PN_Else);

        UK2Node_CreateDelegate* DelPos = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 6100, -140);
        DelPos->SelectedFunctionName = TEXT("HandlePlayerCharacterPossesed");
        DelPos->AllocateDefaultPins();
        UK2Node_AddDelegate* BindPos = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 6280, 0);
        BindPos->SetFromProperty(AFSDPlayerController::StaticClass()->FindPropertyByName(TEXT("OnPlayerCharacterPossesed")),
                                 false, AFSDPlayerController::StaticClass());
        BindPos->AllocateDefaultPins();
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), BindPos->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelPos->GetDelegateOutPin(), BindPos->GetDelegatePin());
        DGRBP::Exec(ArrAdd, BindPos);
        DGRBP::Exec(BindPos, IncIdx);
    }

    // --- EventGraph: Multicast_FemmeSpeak, HandleTipJarUsed, HandleGreetBeginOverlap, EnsureSubtitlesWidget ---
    UK2Node_CustomEvent* EvMcSpeak = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_FemmeSpeak"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 1600);
    UEdGraphPin* McLocRowPin = DGRBP::AddCustomEventParam(
        EvMcSpeak, TEXT("LocRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    UEdGraphPin* McClipRowPin = DGRBP::AddCustomEventParam(
        EvMcSpeak, TEXT("ClipRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    UEdGraphPin* McDurPin = DGRBP::AddCustomEventParam(
        EvMcSpeak, TEXT("Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));

    UK2Node_CustomEvent* EvTipUsed = DGRBP::AddCustomEvent(EG, TEXT("HandleTipJarUsed"), 0, 0, 2200);
    DGRBP::AddCustomEventParam(
        EvTipUsed, TEXT("User"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));
    DGRBP::AddCustomEventParam(
        EvTipUsed, TEXT("Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte, StaticEnum<EInputKeys>()));

    UK2Node_CustomEvent* EvGreetOverlap = DGRBP::AddCustomEvent(EG, TEXT("HandleGreetBeginOverlap"), 0, 0, 2700);
    DGRBP::AddCustomEventParam(
        EvGreetOverlap, TEXT("OverlappedComponent"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UPrimitiveComponent::StaticClass()));
    UEdGraphPin* GreetOtherActorPin = DGRBP::AddCustomEventParam(
        EvGreetOverlap, TEXT("OtherActor"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddCustomEventParam(
        EvGreetOverlap, TEXT("OtherComp"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UPrimitiveComponent::StaticClass()));
    DGRBP::AddCustomEventParam(
        EvGreetOverlap, TEXT("OtherBodyIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRBP::AddCustomEventParam(
        EvGreetOverlap, TEXT("bFromSweep"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
    FEdGraphPinType HitPinType = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, FHitResult::StaticStruct());
    HitPinType.bIsReference = true;
    HitPinType.bIsConst = true;
    DGRBP::AddCustomEventParam(EvGreetOverlap, TEXT("SweepResult"), HitPinType);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // Body: Multicast_FemmeSpeak
    {
        UK2Node_VariableGet* GetFB = DGRBP::AddVarGet(EG, TEXT("FemmeBillboard"), 240, 1740);
        UK2Node_CallFunction* ValidFB = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 1740);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), ValidFB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFB = DGRBP::AddBranch(EG, 600, 1600);
        DGRBP::Exec(EvMcSpeak, BrFB);
        DGRBP::Connect(ValidFB->GetReturnValuePin(), BrFB->GetConditionPin());

        // Build AudioPath = "/Game/DGR_Mod/Audio/Voice/SW_DGR_" + LocRow + ".SW_DGR_" + LocRow
        UK2Node_CallFunction* NameToStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), 820, 1760);
        DGRBP::Connect(McLocRowPin, NameToStr->FindPin(TEXT("InName")));
        UK2Node_CallFunction* P1 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1020, 1760);
        P1->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/Voice/SW_DGR_");
        DGRBP::Connect(NameToStr->GetReturnValuePin(), P1->FindPin(TEXT("B")));
        UK2Node_CallFunction* P2 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1220, 1760);
        DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("A")));
        P2->FindPin(TEXT("B"))->DefaultValue = TEXT(".SW_DGR_");
        UK2Node_CallFunction* P3 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1420, 1760);
        DGRBP::Connect(P2->GetReturnValuePin(), P3->FindPin(TEXT("A")));
        DGRBP::Connect(NameToStr->GetReturnValuePin(), P3->FindPin(TEXT("B")));

        UK2Node_CallFunction* CallPlayVoice = DGRBP::AddCall(EG, FemmeClass, TEXT("PlayVoiceByPath"), 1660, 1600);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), CallPlayVoice->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(P3->GetReturnValuePin(), CallPlayVoice->FindPin(TEXT("InAssetPath")));
        DGRBP::Connect(McClipRowPin, CallPlayVoice->FindPin(TEXT("OptionalClipRow")));
        DGRBP::Exec(BrFB, CallPlayVoice, UEdGraphSchema_K2::PN_Then);

        // Local subtitles within bar hearing radius (<= 1850 uu)
        UK2Node_CallFunction* GetPC0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 1920, 1760);
        GetPC0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValidPC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2160, 1760);
        DGRBP::Connect(GetPC0->GetReturnValuePin(), ValidPC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPC = DGRBP::AddBranch(EG, 2360, 1600);
        DGRBP::Exec(CallPlayVoice, BrPC);
        DGRBP::Connect(ValidPC->GetReturnValuePin(), BrPC->GetConditionPin());

        // Lazy create SubtitlesWidget if not valid
        UK2Node_VariableGet* GetSub1 = DGRBP::AddVarGet(EG, TEXT("SubtitlesWidget"), 2560, 1760);
        UK2Node_CallFunction* ValidSub = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2740, 1760);
        DGRBP::Connect(GetSub1->FindPin(TEXT("SubtitlesWidget")), ValidSub->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasSub = DGRBP::AddBranch(EG, 2940, 1600);
        DGRBP::Exec(BrPC, BrHasSub, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValidSub->GetReturnValuePin(), BrHasSub->GetConditionPin());

        UK2Node_CallFunction* CreateSub = DGRBP::AddCall(EG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 3180, 1780);
        CreateSub->FindPin(TEXT("WidgetType"))->DefaultObject = SubtitlesClass;
        DGRBP::Connect(GetPC0->GetReturnValuePin(), CreateSub->FindPin(TEXT("OwningPlayer")));
        DGRBP::Exec(BrHasSub, CreateSub, UEdGraphSchema_K2::PN_Else);

        UK2Node_DynamicCast* CastSub = DGRBP::AddCast(EG, SubtitlesClass, 3480, 1780);
        DGRBP::Connect(CreateSub->GetReturnValuePin(), CastSub->GetCastSourcePin());
        DGRBP::Exec(CreateSub, CastSub);

        UK2Node_VariableSet* SetSub = DGRBP::AddVarSet(EG, TEXT("SubtitlesWidget"), 3760, 1780);
        DGRBP::Connect(CastSub->GetCastResultPin(), SetSub->FindPin(TEXT("SubtitlesWidget")));
        DGRBP::Exec(CastSub, SetSub);

        UK2Node_CallFunction* AddVP = DGRBP::AddCall(EG, UUserWidget::StaticClass(), TEXT("AddToViewport"), 4020, 1780);
        DGRBP::Connect(CastSub->GetCastResultPin(), AddVP->FindPin(UEdGraphSchema_K2::PN_Self));
        AddVP->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("50");
        DGRBP::Exec(SetSub, AddVP);

        UK2Node_CallFunction* PrintSubFail = DGRBP::AddPrint(EG, TEXT("[DGR_MOD] ERROR: SubtitlesWidget Create/Cast failed"), 3760, 1980, false);
        DGRBP::Exec(CastSub, PrintSubFail, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_ExecutionSequence* AfterSub = DGRBP::AddSequence(EG, 1, 4300, 1600);
        DGRBP::Exec(BrHasSub, AfterSub, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddVP, AfterSub);

        // Distance check: local PlayerPawn location vs FemmeBillboard location <= 1850.0 uu (with IsValid guard)
        UK2Node_CallFunction* GetPawn0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 4480, 1780);
        GetPawn0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValidPawn0 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4660, 1720);
        DGRBP::Connect(GetPawn0->GetReturnValuePin(), ValidPawn0->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValidPawn = DGRBP::AddBranch(EG, 4860, 1600);
        DGRBP::Exec(AfterSub, BrValidPawn);
        DGRBP::Connect(ValidPawn0->GetReturnValuePin(), BrValidPawn->GetConditionPin());

        UK2Node_CallFunction* PawnLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 4980, 1780);
        DGRBP::Connect(GetPawn0->GetReturnValuePin(), PawnLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FbLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 4980, 1880);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), FbLoc->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Dist = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), 5240, 1820);
        DGRBP::Connect(PawnLoc->GetReturnValuePin(), Dist->FindPin(TEXT("v1")));
        DGRBP::Connect(FbLoc->GetReturnValuePin(), Dist->FindPin(TEXT("v2")));

        UK2Node_CallFunction* InRange = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 5460, 1820);
        DGRBP::Connect(Dist->GetReturnValuePin(), InRange->FindPin(TEXT("A")));
        InRange->FindPin(TEXT("B"))->DefaultValue = TEXT("1850.0");

        UK2Node_IfThenElse* BrRange = DGRBP::AddBranch(EG, 5660, 1600);
        DGRBP::Exec(BrValidPawn, BrRange, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InRange->GetReturnValuePin(), BrRange->GetConditionPin());

        // GetLocalizedBarFemmeText -> AddSubtitleLine("Femme", Text, Duration)
        UK2Node_VariableGet* GetSub2 = DGRBP::AddVarGet(EG, TEXT("SubtitlesWidget"), 5880, 1760);
        UK2Node_CallFunction* GetLocTxt = DGRBP::AddCall(EG, SubtitlesClass, TEXT("GetLocalizedBarFemmeText"), 5940, 1600);
        DGRBP::Connect(GetSub2->FindPin(TEXT("SubtitlesWidget")), GetLocTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(McLocRowPin, GetLocTxt->FindPin(TEXT("RowName")));
        GetLocTxt->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(BrRange, GetLocTxt, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* AddLine = DGRBP::AddCall(EG, SubtitlesClass, TEXT("AddSubtitleLine"), 6320, 1600);
        DGRBP::Connect(GetSub2->FindPin(TEXT("SubtitlesWidget")), AddLine->FindPin(UEdGraphSchema_K2::PN_Self));
        AddLine->FindPin(TEXT("InSpeaker"))->DefaultValue = TEXT("Femme");
        DGRBP::Connect(GetLocTxt->FindPin(TEXT("LocalizedText")), AddLine->FindPin(TEXT("InText")));
        DGRBP::Connect(McDurPin, AddLine->FindPin(TEXT("InDuration")));
        DGRBP::Exec(GetLocTxt, AddLine);
    }

    // Body: HandleTipJarUsed -> TipReactionCount++ -> Multicast_FemmeSpeak(BAR_F_NEXTBATTLE_PHASE000_040, DA_FamAnim_Idle_A_03, 4.5)
    {
        UK2Node_VariableGet* GetTC = DGRBP::AddVarGet(EG, TEXT("TipReactionCount"), 260, 2320);
        UK2Node_CallFunction* IncTC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 420, 2320);
        DGRBP::Connect(GetTC->FindPin(TEXT("TipReactionCount")), IncTC->FindPin(TEXT("A")));
        IncTC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetTC = DGRBP::AddVarSet(EG, TEXT("TipReactionCount"), 460, 2200);
        DGRBP::Connect(IncTC->GetReturnValuePin(), SetTC->FindPin(TEXT("TipReactionCount")));
        DGRBP::Exec(EvTipUsed, SetTC);

        UK2Node_CallFunction* CallMc = DGRBP::AddSelfCall(EG, TEXT("Multicast_FemmeSpeak"), 780, 2200);
        CallMc->FindPin(TEXT("LocRowName"))->DefaultValue = TEXT("BAR_F_NEXTBATTLE_PHASE000_040");
        CallMc->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_03");
        CallMc->FindPin(TEXT("Duration"))->DefaultValue = TEXT("4.5");
        DGRBP::Exec(SetTC, CallMc);

        UK2Node_CallFunction* PrintTip = DGRBP::AddPrint(EG, TEXT("[DGR_MOD] Tip-C Femme reaction triggered"), 1120, 2200, false);
        DGRBP::Exec(CallMc, PrintTip);
    }

    // Body: HandleGreetBeginOverlap -> Cast<APlayerCharacter> -> Cooldown >= 10s -> Multicast_FemmeSpeak
    {
        UK2Node_DynamicCast* CastPl = DGRBP::AddCast(EG, APlayerCharacter::StaticClass(), 300, 2700);
        DGRBP::Connect(GreetOtherActorPin, CastPl->GetCastSourcePin());
        DGRBP::Exec(EvGreetOverlap, CastPl);

        UK2Node_CallFunction* GetNow = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 560, 2860);
        UK2Node_VariableGet* GetLastG = DGRBP::AddVarGet(EG, TEXT("LastGreetTime"), 560, 2940);
        UK2Node_CallFunction* DiffG = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 760, 2880);
        DGRBP::Connect(GetNow->GetReturnValuePin(), DiffG->FindPin(TEXT("A")));
        DGRBP::Connect(GetLastG->FindPin(TEXT("LastGreetTime")), DiffG->FindPin(TEXT("B")));
        UK2Node_CallFunction* CdOk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 960, 2880);
        DGRBP::Connect(DiffG->GetReturnValuePin(), CdOk->FindPin(TEXT("A")));
        CdOk->FindPin(TEXT("B"))->DefaultValue = TEXT("10.0");

        UK2Node_IfThenElse* BrCd = DGRBP::AddBranch(EG, 1140, 2700);
        DGRBP::Exec(CastPl, BrCd);
        DGRBP::Connect(CdOk->GetReturnValuePin(), BrCd->GetConditionPin());

        UK2Node_VariableSet* SetLastG = DGRBP::AddVarSet(EG, TEXT("LastGreetTime"), 1380, 2700);
        DGRBP::Connect(GetNow->GetReturnValuePin(), SetLastG->FindPin(TEXT("LastGreetTime")));
        DGRBP::Exec(BrCd, SetLastG, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetGC = DGRBP::AddVarGet(EG, TEXT("GreetReactionCount"), 1600, 2840);
        UK2Node_CallFunction* IncGC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1760, 2840);
        DGRBP::Connect(GetGC->FindPin(TEXT("GreetReactionCount")), IncGC->FindPin(TEXT("A")));
        IncGC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetGC = DGRBP::AddVarSet(EG, TEXT("GreetReactionCount"), 1780, 2700);
        DGRBP::Connect(IncGC->GetReturnValuePin(), SetGC->FindPin(TEXT("GreetReactionCount")));
        DGRBP::Exec(SetLastG, SetGC);

        UK2Node_CallFunction* CallMc = DGRBP::AddSelfCall(EG, TEXT("Multicast_FemmeSpeak"), 2080, 2700);
        CallMc->FindPin(TEXT("LocRowName"))->DefaultValue = TEXT("BAR_F_START010_PHASE000_000");
        CallMc->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_01");
        CallMc->FindPin(TEXT("Duration"))->DefaultValue = TEXT("4.5");
        DGRBP::Exec(SetGC, CallMc);

        UK2Node_CallFunction* PrintGreet = DGRBP::AddPrint(EG, TEXT("[DGR_MOD] GreetColliderBox Femme greeting triggered"), 2420, 2700, false);
        DGRBP::Exec(CallMc, PrintGreet);
    }

    // --- Function: BindBarInteractions() (Authority: binds BP_TipJarUsable::OnUsedBy & GreetColliderBox::OnComponentBeginOverlap) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("BindBarInteractions"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Actors"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BarComps"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UActorComponent::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Guard: if bBarInteractionsBound -> return
        UK2Node_VariableGet* GetBound = DGRBP::AddVarGet(G, TEXT("bBarInteractionsBound"), 180, 120);
        UK2Node_IfThenElse* BrBound = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrBound);
        DGRBP::Connect(GetBound->FindPin(TEXT("bBarInteractionsBound")), BrBound->GetConditionPin());

        UK2Node_VariableSet* SetBound = DGRBP::AddVarSet(G, TEXT("bBarInteractionsBound"), 580, 0);
        SetBound->FindPin(TEXT("bBarInteractionsBound"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrBound, SetBound, UEdGraphSchema_K2::PN_Else);

        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(G, 2, 860, 0);
        DGRBP::Exec(SetBound, Seq);

        // Seq 0: Find TipJar actor -> UInstantUsable -> Bind OnUsedBy -> HandleTipJarUsed
        {
            UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 1100, -300);
            GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = AActor::StaticClass();
            DGRBP::Exec(Seq, GetAll, TEXT("then_0"));

            UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Actors"), 1380, -300);
            DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Actors")));
            DGRBP::Exec(GetAll, SetArr);

            UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1620, -300);
            ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(SetArr, ResetI);

            UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Actors"), 1820, -140);
            UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2000, -140);
            DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrLen->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2000, -220);
            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2200, -180);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
            DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2400, -300);
            DGRBP::Exec(ResetI, BrLoop);
            DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

            UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2620, -180);
            DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrGet->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

            UK2Node_CallFunction* GetName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 2840, -180);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetName->FindPin(TEXT("Object")));
            UK2Node_CallFunction* HasTip = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 3080, -180);
            DGRBP::Connect(GetName->GetReturnValuePin(), HasTip->FindPin(TEXT("SearchIn")));
            HasTip->FindPin(TEXT("Substring"))->DefaultValue = TEXT("TipJar");
            HasTip->FindPin(TEXT("bUseCase"))->DefaultValue = TEXT("false");

            UK2Node_IfThenElse* BrTip = DGRBP::AddBranch(G, 3340, -300);
            DGRBP::Exec(BrLoop, BrTip, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(HasTip->GetReturnValuePin(), BrTip->GetConditionPin());

            UK2Node_CallFunction* GetComp = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetComponentByClass"), 3580, -180);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetComp->FindPin(UEdGraphSchema_K2::PN_Self));
            GetComp->FindPin(TEXT("ComponentClass"))->DefaultObject = UInstantUsable::StaticClass();

            UK2Node_DynamicCast* CastUsable = DGRBP::AddCast(G, UInstantUsable::StaticClass(), 3860, -360);
            DGRBP::Connect(GetComp->GetReturnValuePin(), CastUsable->GetCastSourcePin());
            DGRBP::Exec(BrTip, CastUsable, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetTipU = DGRBP::AddVarSet(G, TEXT("TipJarUsable"), 4140, -360);
            DGRBP::Connect(CastUsable->GetCastResultPin(), SetTipU->FindPin(TEXT("TipJarUsable")));
            DGRBP::Exec(CastUsable, SetTipU);

            UK2Node_CreateDelegate* DelTip = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 4380, -480);
            DelTip->SelectedFunctionName = TEXT("HandleTipJarUsed");
            DelTip->AllocateDefaultPins();
            UK2Node_AddDelegate* BindTip = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 4580, -360);
            BindTip->SetFromProperty(UInstantUsable::StaticClass()->FindPropertyByName(TEXT("OnUsedBy")),
                                     false, UInstantUsable::StaticClass());
            BindTip->AllocateDefaultPins();
            DGRBP::Connect(CastUsable->GetCastResultPin(), BindTip->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DelTip->GetDelegateOutPin(), BindTip->GetDelegatePin());
            DGRBP::Exec(SetTipU, BindTip);

            // Next iteration
            UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4600, -140);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
            AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4800, -200);
            DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrTip, IncI, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CastUsable, IncI, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(IncI, BrLoop);
        }

        // Seq 1: Find GreetColliderBox on BartenderActor -> Bind OnComponentBeginOverlap -> HandleGreetBeginOverlap
        {
            UK2Node_VariableGet* GetBar = DGRBP::AddVarGet(G, TEXT("BartenderActor"), 1100, 420);
            UK2Node_CallFunction* ValidBar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1280, 420);
            DGRBP::Connect(GetBar->FindPin(TEXT("BartenderActor")), ValidBar->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBar = DGRBP::AddBranch(G, 1460, 300);
            DGRBP::Exec(Seq, BrBar, TEXT("then_1"));
            DGRBP::Connect(ValidBar->GetReturnValuePin(), BrBar->GetConditionPin());

            UK2Node_CallFunction* GetBoxes = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), 1700, 300);
            DGRBP::Connect(GetBar->FindPin(TEXT("BartenderActor")), GetBoxes->FindPin(UEdGraphSchema_K2::PN_Self));
            GetBoxes->FindPin(TEXT("ComponentClass"))->DefaultObject = UBoxComponent::StaticClass();
            UK2Node_VariableSet* SetBoxes = DGRBP::AddLocalVarSet(G, G, TEXT("L_BarComps"), 2000, 300);
            DGRBP::Connect(GetBoxes->GetReturnValuePin(), SetBoxes->FindPin(TEXT("L_BarComps")));
            DGRBP::Exec(BrBar, SetBoxes, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* ResetBI = DGRBP::AddLocalVarSet(G, G, TEXT("L_BIdx"), 2240, 300);
            ResetBI->FindPin(TEXT("L_BIdx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(SetBoxes, ResetBI);

            UK2Node_VariableGet* GetBArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_BarComps"), 2440, 460);
            UK2Node_CallArrayFunction* BArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2620, 460);
            DGRBP::Connect(GetBArr->FindPin(TEXT("L_BarComps")), BArrLen->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GetBI = DGRBP::AddLocalVarGet(G, G, TEXT("L_BIdx"), 2620, 380);
            UK2Node_CallFunction* BLess = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2820, 420);
            DGRBP::Connect(GetBI->FindPin(TEXT("L_BIdx")), BLess->FindPin(TEXT("A")));
            DGRBP::Connect(BArrLen->GetReturnValuePin(), BLess->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrBLoop = DGRBP::AddBranch(G, 3020, 300);
            DGRBP::Exec(ResetBI, BrBLoop);
            DGRBP::Connect(BLess->GetReturnValuePin(), BrBLoop->GetConditionPin());

            UK2Node_CallArrayFunction* BArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3240, 420);
            DGRBP::Connect(GetBArr->FindPin(TEXT("L_BarComps")), BArrGet->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GetBI->FindPin(TEXT("L_BIdx")), BArrGet->FindPin(TEXT("Index")));

            UK2Node_CallFunction* GetBName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 3460, 420);
            DGRBP::Connect(BArrGet->FindPin(TEXT("Item")), GetBName->FindPin(TEXT("Object")));
            UK2Node_CallFunction* IsGreet = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), 3700, 420);
            DGRBP::Connect(GetBName->GetReturnValuePin(), IsGreet->FindPin(TEXT("SourceString")));
            IsGreet->FindPin(TEXT("InPrefix"))->DefaultValue = TEXT("GreetColliderBox");
            IsGreet->FindPin(TEXT("SearchCase"))->DefaultValue = TEXT("IgnoreCase");

            UK2Node_IfThenElse* BrGreet = DGRBP::AddBranch(G, 3960, 300);
            DGRBP::Exec(BrBLoop, BrGreet, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(IsGreet->GetReturnValuePin(), BrGreet->GetConditionPin());

            UK2Node_DynamicCast* CastBox = DGRBP::AddCast(G, UBoxComponent::StaticClass(), 4220, 260);
            DGRBP::Connect(BArrGet->FindPin(TEXT("Item")), CastBox->GetCastSourcePin());
            DGRBP::Exec(BrGreet, CastBox, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetGB = DGRBP::AddVarSet(G, TEXT("GreetBox"), 4500, 260);
            DGRBP::Connect(CastBox->GetCastResultPin(), SetGB->FindPin(TEXT("GreetBox")));
            DGRBP::Exec(CastBox, SetGB);

            UK2Node_CreateDelegate* DelGreet = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 4740, 140);
            DelGreet->SelectedFunctionName = TEXT("HandleGreetBeginOverlap");
            DelGreet->AllocateDefaultPins();
            UK2Node_AddDelegate* BindGreet = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 4940, 260);
            BindGreet->SetFromProperty(UPrimitiveComponent::StaticClass()->FindPropertyByName(TEXT("OnComponentBeginOverlap")),
                                       false, UPrimitiveComponent::StaticClass());
            BindGreet->AllocateDefaultPins();
            DGRBP::Connect(CastBox->GetCastResultPin(), BindGreet->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DelGreet->GetDelegateOutPin(), BindGreet->GetDelegatePin());
            DGRBP::Exec(SetGB, BindGreet);

            // Next iteration
            UK2Node_CallFunction* AddBI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4960, 480);
            DGRBP::Connect(GetBI->FindPin(TEXT("L_BIdx")), AddBI->FindPin(TEXT("A")));
            AddBI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* IncBI = DGRBP::AddLocalVarSet(G, G, TEXT("L_BIdx"), 5160, 420);
            DGRBP::Connect(AddBI->GetReturnValuePin(), IncBI->FindPin(TEXT("L_BIdx")));
            DGRBP::Exec(BrGreet, IncBI, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CastBox, IncBI, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(IncBI, BrBLoop);
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- EventGraph: ReceiveBeginPlay ---
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(EG, TEXT("HideLloydVisuals"), 260, 0);
        DGRBP::Exec(BeginPlay, CallHide);

        // Looping timer 1.0s -> EnforceLloydHidden (handles UpdateHolidayDecoration / seasonal streaming)
        UK2Node_CallFunction* TimerHide = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 520, 0);
        TimerHide->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("EnforceLloydHidden");
        TimerHide->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.0");
        TimerHide->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallHide, TimerHide);

        // Authority check -> Spawn BP_DGR_FemmeBillboard at (2323.0, -775.4, -693.0) + BindBarInteractions + PollPlayerArray + 0.25s timer
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 780, 120);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 960, 0);
        DGRBP::Exec(TimerHide, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_SpawnActorFromClass* SpawnFemme = DGRBP::AddSpawnActor(
            EG, FemmeClass, 1220, 0, FVector(2323.0f, -775.4f, -693.0f));
        DGRBP::Exec(BrAuth, SpawnFemme, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetFemme = DGRBP::AddVarSet(EG, TEXT("FemmeBillboard"), 1540, 0);
        DGRBP::Connect(SpawnFemme->GetResultPin(), SetFemme->FindPin(TEXT("FemmeBillboard")));
        DGRBP::Exec(SpawnFemme, SetFemme);

        UK2Node_CallFunction* CallBindBar = DGRBP::AddSelfCall(EG, TEXT("BindBarInteractions"), 1780, 0);
        DGRBP::Exec(SetFemme, CallBindBar);

        UK2Node_CallFunction* CallPoll = DGRBP::AddSelfCall(EG, TEXT("PollPlayerArray"), 2040, 0);
        DGRBP::Exec(CallBindBar, CallPoll);

        UK2Node_CallFunction* TimerPoll = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2300, 0);
        TimerPoll->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PollPlayerArray");
        TimerPoll->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        TimerPoll->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallPoll, TimerPoll);

        UK2Node_CallFunction* PrintReady = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] BP_DGR_GameManager Authority initialized"), 2600, 0, false);
        DGRBP::Exec(TimerPoll, PrintReady);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->NetUpdateFrequency = 10.0f;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// 2b. Complete BP_DGR_PlayerBridge (now that BP_DGR_GameManager exists)
bool FinalizePlayerBridge(UBlueprint* BridgeBP, UBlueprint* GameManagerBP, UBlueprint* SaveBP, FString& OutErr) {
    UClass* GMClass = GameManagerBP->GeneratedClass;
    UClass* SaveClass = SaveBP->GeneratedClass;

    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BridgeBP);

    // Server_RegisterClientId(InClientGuid: FString)
    UK2Node_CustomEvent* EvServerReg = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RegisterClientId"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 500);
    UEdGraphPin* InGuidPin = DGRBP::AddCustomEventParam(
        EvServerReg, TEXT("InClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    UK2Node_CustomEvent* EvTryInit = DGRBP::AddCustomEvent(EG, TEXT("TryInitLocalClient"), 0, 0, 0);
    // Refresh skeleton class so AddSelfCall sees CustomEvent signatures and Exec pins
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);
    {
        UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 320, 500);
        FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(EvServerReg, FindGM);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, 500);
        DGRBP::Exec(FindGM, CastGM);
        DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

        UK2Node_CallFunction* GetOwnSrv = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 820, 660);
        UK2Node_DynamicCast* CastPCSrv = DGRBP::AddCast(EG, APlayerController::StaticClass(), 1020, 500);
        DGRBP::Exec(CastGM, CastPCSrv);
        DGRBP::Connect(GetOwnSrv->GetReturnValuePin(), CastPCSrv->GetCastSourcePin());

        UK2Node_VariableGet* GetPCPS = DGRBP::AddVarGet(EG, TEXT("PlayerState"), 1260, 640, AController::StaticClass());
        DGRBP::Connect(CastPCSrv->GetCastResultPin(), GetPCPS->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallReg = DGRBP::AddCall(EG, GMClass, TEXT("RegisterPlayerClientId"), 1480, 500);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallReg->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPCPS->FindPin(TEXT("PlayerState")), CallReg->FindPin(TEXT("InPlayerState")));
        DGRBP::Connect(InGuidPin, CallReg->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(CastPCSrv, CallReg);
    }

    // TryInitLocalClient() — runs on owning client (or listen-host)
    {
        // Guard: if bLocalClientInitialized -> return
        UK2Node_VariableGet* GetInit = DGRBP::AddVarGet(EG, TEXT("bLocalClientInitialized"), 220, 120);
        UK2Node_IfThenElse* BrInit = DGRBP::AddBranch(EG, 400, 0);
        DGRBP::Exec(EvTryInit, BrInit);
        DGRBP::Connect(GetInit->FindPin(TEXT("bLocalClientInitialized")), BrInit->GetConditionPin());

        // Check GetOwner() == GetPlayerController(0)
        UK2Node_CallFunction* GetOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 600, 120);
        UK2Node_CallFunction* GetPC0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 600, 220);
        GetPC0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* EqOwn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 840, 160);
        DGRBP::Connect(GetOwn->GetReturnValuePin(), EqOwn->FindPin(TEXT("A")));
        DGRBP::Connect(GetPC0->GetReturnValuePin(), EqOwn->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrIsLocal = DGRBP::AddBranch(EG, 1060, 0);
        DGRBP::Exec(BrInit, BrIsLocal, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(EqOwn->GetReturnValuePin(), BrIsLocal->GetConditionPin());

        // Set bLocalClientInitialized = true -> K2_ClearTimer("TryInitLocalClient")
        UK2Node_VariableSet* SetInit = DGRBP::AddVarSet(EG, TEXT("bLocalClientInitialized"), 1280, 0);
        SetInit->FindPin(TEXT("bLocalClientInitialized"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrIsLocal, SetInit, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* ClearTryTimer = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 1540, 0);
        ClearTryTimer->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInitLocalClient");
        DGRBP::Exec(SetInit, ClearTryTimer);

        // DoesSaveGameExist("DGR_ClientId", 0)
        UK2Node_CallFunction* DoesExist = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"), 1820, 0);
        DoesExist->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        DoesExist->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrExist = DGRBP::AddBranch(EG, 2080, 0);
        DGRBP::Exec(ClearTryTimer, DoesExist);
        DGRBP::Exec(DoesExist, BrExist);
        DGRBP::Connect(DoesExist->GetReturnValuePin(), BrExist->GetConditionPin());

        // True: LoadGameFromSlot -> Cast<BP_DGR_ClientIdSave> -> Server_RegisterClientId(ClientGuid)
        UK2Node_CallFunction* LoadSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"), 2020, -100);
        LoadSG->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        LoadSG->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrExist, LoadSG, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastLoaded = DGRBP::AddCast(EG, SaveClass, 2280, -100);
        DGRBP::Exec(LoadSG, CastLoaded);
        DGRBP::Connect(LoadSG->GetReturnValuePin(), CastLoaded->GetCastSourcePin());

        UK2Node_VariableGet* GetLoadedGuid = DGRBP::AddVarGet(EG, TEXT("ClientGuid"), 2540, -20, SaveClass);
        DGRBP::Connect(CastLoaded->GetCastResultPin(), GetLoadedGuid->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallReg1 = DGRBP::AddSelfCall(EG, TEXT("Server_RegisterClientId"), 2760, -100);
        DGRBP::Connect(GetLoadedGuid->FindPin(TEXT("ClientGuid")), CallReg1->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(CastLoaded, CallReg1);

        // False (or CastFailed): CreateSaveGameObject(SaveClass) -> NewGuid -> SaveGameToSlot -> Server_RegisterClientId
        UK2Node_CallFunction* CreateSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), 2020, 200);
        CreateSG->FindPin(TEXT("SaveGameClass"))->DefaultObject = SaveClass;
        DGRBP::Exec(BrExist, CreateSG, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastLoaded, CreateSG, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_DynamicCast* CastCreated = DGRBP::AddCast(EG, SaveClass, 2300, 200);
        DGRBP::Exec(CreateSG, CastCreated);
        DGRBP::Connect(CreateSG->GetReturnValuePin(), CastCreated->GetCastSourcePin());

        UK2Node_CallFunction* NewGuid = DGRBP::AddCall(EG, UKismetGuidLibrary::StaticClass(), TEXT("NewGuid"), 2300, 360);
        UK2Node_CallFunction* GuidStr = DGRBP::AddCall(EG, UKismetGuidLibrary::StaticClass(), TEXT("Conv_GuidToString"), 2520, 360);
        DGRBP::Connect(NewGuid->GetReturnValuePin(), GuidStr->FindPin(TEXT("InGuid")));

        UK2Node_VariableSet* SetGuid = DGRBP::AddVarSet(EG, TEXT("ClientGuid"), 2740, 200, SaveClass);
        DGRBP::Connect(CastCreated->GetCastResultPin(), SetGuid->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GuidStr->GetReturnValuePin(), SetGuid->FindPin(TEXT("ClientGuid")));
        DGRBP::Exec(CastCreated, SetGuid);

        UK2Node_CallFunction* SaveSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), 3020, 200);
        DGRBP::Connect(CastCreated->GetCastResultPin(), SaveSG->FindPin(TEXT("SaveGameObject")));
        SaveSG->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        SaveSG->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetGuid, SaveSG);

        UK2Node_CallFunction* CallReg2 = DGRBP::AddSelfCall(EG, TEXT("Server_RegisterClientId"), 3320, 200);
        DGRBP::Connect(GuidStr->GetReturnValuePin(), CallReg2->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(SaveSG, CallReg2);
    }

    // ReceiveBeginPlay -> TryInitLocalClient; on remote clients (!HasAuthority && !bLocalClientInitialized), start 0.25s retry timer (cleared on init)
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, -240);
        UK2Node_CallFunction* CallTry = DGRBP::AddSelfCall(EG, TEXT("TryInitLocalClient"), 260, -240);
        DGRBP::Exec(BeginPlay, CallTry);

        UK2Node_CallFunction* HasAuthBP = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 480, -340);
        UK2Node_IfThenElse* BrIsAuthBP = DGRBP::AddBranch(EG, 680, -240);
        DGRBP::Exec(CallTry, BrIsAuthBP);
        DGRBP::Connect(HasAuthBP->GetReturnValuePin(), BrIsAuthBP->GetConditionPin());

        UK2Node_VariableGet* GetInitAfter = DGRBP::AddVarGet(EG, TEXT("bLocalClientInitialized"), 860, -140);
        UK2Node_IfThenElse* BrNeedTimer = DGRBP::AddBranch(EG, 1060, -240);
        DGRBP::Exec(BrIsAuthBP, BrNeedTimer, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetInitAfter->FindPin(TEXT("bLocalClientInitialized")), BrNeedTimer->GetConditionPin());

        UK2Node_CallFunction* TimerTry = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1300, -240);
        TimerTry->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInitLocalClient");
        TimerTry->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        TimerTry->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrNeedTimer, TimerTry, UEdGraphSchema_K2::PN_Else);
    }

    return DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr);
}

// 4. InitSpacerig (SimpleUGC Entry Point)
UBlueprint* BuildInitSpacerig(UBlueprint* GameManagerBP, FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod"), TEXT("InitSpacerig"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create InitSpacerig");
        return nullptr;
    }

    UClass* GMClass = GameManagerBP->GeneratedClass;
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP);

    UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);

    UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 220, 120);
    UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 400, 0);
    DGRBP::Exec(BeginPlay, BrAuth);
    DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

    // Authority: singleton check GetActorOfClass(BP_DGR_GameManager)
    UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 620, 0);
    FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
    DGRBP::Exec(BrAuth, FindGM, UEdGraphSchema_K2::PN_Then);

    UK2Node_CallFunction* IsValidGM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 860, 120);
    DGRBP::Connect(FindGM->GetReturnValuePin(), IsValidGM->FindPin(TEXT("Object")));

    UK2Node_IfThenElse* BrExists = DGRBP::AddBranch(EG, 1060, 0);
    DGRBP::Exec(FindGM, BrExists);
    DGRBP::Connect(IsValidGM->GetReturnValuePin(), BrExists->GetConditionPin());

    // Spawn BP_DGR_GameManager if not exists
    UK2Node_SpawnActorFromClass* SpawnGM = DGRBP::AddSpawnActor(EG, GMClass, 1300, 0);
    DGRBP::Exec(BrExists, SpawnGM, UEdGraphSchema_K2::PN_Else);

    UK2Node_CallFunction* PrintAuth = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] InitSpacerig_C Authority spawned BP_DGR_GameManager"), 1600, 0, false);
    DGRBP::Exec(SpawnGM, PrintAuth);

    // Remote branch
    UK2Node_CallFunction* PrintRem = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] InitSpacerig_C Remote initialized"), 640, 260, false);
    DGRBP::Exec(BrAuth, PrintRem, UEdGraphSchema_K2::PN_Else);

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace

UDGRBuildSession4Commandlet::UDGRBuildSession4Commandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRBuildSession4Commandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRSession4, Display, TEXT("=== DGRBuildSession4Commandlet START ==="));

    FString Err;
    UBlueprint* SaveBP = BuildClientIdSave(Err);
    if (!SaveBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("BuildClientIdSave failed: %s"), *Err);
        return 1;
    }

    UBlueprint* BridgeBP = CreatePlayerBridgeSkeleton(Err);
    if (!BridgeBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("CreatePlayerBridgeSkeleton failed: %s"), *Err);
        return 1;
    }

    UBlueprint* FemmeBP = DGRFemme::BuildFemmeBillboard(Err);
    if (!FemmeBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("BuildFemmeBillboard failed: %s"), *Err);
        return 1;
    }

    UWidgetBlueprint* SubtitlesWBP = DGRSubtitles::BuildSubtitlesOverlay(Err);
    if (!SubtitlesWBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("BuildSubtitlesOverlay failed: %s"), *Err);
        return 1;
    }

    UBlueprint* GameManagerBP = BuildGameManager(BridgeBP, FemmeBP, SubtitlesWBP, Err);
    if (!GameManagerBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("BuildGameManager failed: %s"), *Err);
        return 1;
    }

    if (!FinalizePlayerBridge(BridgeBP, GameManagerBP, SaveBP, Err)) {
        UE_LOG(LogDGRSession4, Error, TEXT("FinalizePlayerBridge failed: %s"), *Err);
        return 1;
    }

    UBlueprint* InitBP = BuildInitSpacerig(GameManagerBP, Err);
    if (!InitBP) {
        UE_LOG(LogDGRSession4, Error, TEXT("BuildInitSpacerig failed: %s"), *Err);
        return 1;
    }

    UE_LOG(LogDGRSession4, Display,
           TEXT("DGR_BUILD_SESSION4_PASS: built BP_DGR_ClientIdSave, BP_DGR_PlayerBridge, BP_DGR_FemmeBillboard, W_DGR_SubtitlesOverlay, BP_DGR_GameManager, InitSpacerig"));
    return 0;
}
