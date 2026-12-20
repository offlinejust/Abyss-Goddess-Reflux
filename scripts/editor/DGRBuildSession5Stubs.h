#pragma once

#include "DGRBlueprintBuilder.h"

#include "BarMenuWidget.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "DrinkableActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "InstantUsable.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "SpaceRigBar.h"
#include "WidgetBlueprint.h"

namespace DGRStubs {

inline void AddMulticastDelegateStub(UBlueprint* BP, FName DelegateName,
                                     const TArray<TPair<FName, FEdGraphPinType>>& Params) {
    FBlueprintEditorUtils::AddMemberVariable(BP, DelegateName, DGRBP::MakePinType(UEdGraphSchema_K2::PC_MCDelegate));
    UEdGraph* SigGraph = FBlueprintEditorUtils::CreateNewGraph(
        BP, DelegateName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    SigGraph->bEditable = false;
    const UEdGraphSchema_K2* K2Schema = GetDefault<UEdGraphSchema_K2>();
    K2Schema->CreateDefaultNodesForGraph(*SigGraph);
    K2Schema->CreateFunctionGraphTerminators(*SigGraph, static_cast<UClass*>(nullptr));
    K2Schema->AddExtraFunctionFlags(SigGraph, FUNC_BlueprintCallable | FUNC_BlueprintEvent | FUNC_Public);
    K2Schema->MarkFunctionEntryAsEditable(SigGraph, true);

    UK2Node_FunctionEntry* Entry = nullptr;
    for (UEdGraphNode* N : SigGraph->Nodes) {
        if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) {
            Entry = E;
            break;
        }
    }
    if (Entry) {
        for (const auto& P : Params) {
            Entry->CreateUserDefinedPin(P.Key, P.Value, EGPD_Output);
        }
    }
    BP->DelegateSignatureGraphs.Add(SigGraph);
}

// Vanilla stub for /Game/LevelElements/Spacerig/Bar/DrinksDispenser/Assets/BP_DrinksBox
// NOT packaged into mod .pak; resolves to vanilla FSD BP_DrinksBox_C at runtime.
inline UBlueprint* GetOrCreateDrinksBoxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/LevelElements/Spacerig/Bar/DrinksDispenser/Assets/BP_DrinksBox.BP_DrinksBox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindPropertyByName(TEXT("OnStateChanged"))) {
            return Existing;
        }
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/LevelElements/Spacerig/Bar/DrinksDispenser/Assets"),
        TEXT("BP_DrinksBox"),
        AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DrinksBox stub");
        return nullptr;
    }

    DGRBP::AddVariable(BP, TEXT("State"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DrinkableActor"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, ADrinkableActor::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("BarSlotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // First compile so GeneratedClass exists for delegate parameter type
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    UClass* SelfClass = BP->GeneratedClass;
    AddMulticastDelegateStub(BP, TEXT("OnStateChanged"), {
        TPair<FName, FEdGraphPinType>(TEXT("State"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte))
    });
    AddMulticastDelegateStub(BP, TEXT("OnDrinkReady"), {
        TPair<FName, FEdGraphPinType>(TEXT("DrinkBox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SelfClass))
    });
    AddMulticastDelegateStub(BP, TEXT("OnAvailableForNewDrink"), {
        TPair<FName, FEdGraphPinType>(TEXT("DrinkBox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SelfClass))
    });

    // Pure function IsAvailable() -> bool IsAvailable
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsAvailable"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 360, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAvail = Res->CreateUserDefinedPin(
            TEXT("IsAvailable"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        OutAvail->DefaultValue = TEXT("true");
        DGRBP::Exec(Entry, Res);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// Vanilla stub for /Game/GameElements/Bar/BP_SpaceRig_Bartender (inherits ASpaceRigBar)
// NOT packaged into mod .pak; resolves to vanilla FSD BP_SpaceRig_Bartender_C at runtime.
inline UBlueprint* GetOrCreateBartenderStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/BP_SpaceRig_Bartender.BP_SpaceRig_Bartender");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("CanOrderNewRound"))) {
            return Existing;
        }
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"),
        TEXT("BP_SpaceRig_Bartender"),
        ASpaceRigBar::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_SpaceRig_Bartender stub");
        return nullptr;
    }

    // CanOrderNewRound() -> bool CanOrder
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CanOrderNewRound"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 360, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(
            TEXT("CanOrder"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        OutCan->DefaultValue = TEXT("true");
        DGRBP::Exec(Entry, Res);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// Vanilla stub for /Game/GameElements/Bar/UI/UI_Bar_OrderMenu (inherits UBarMenuWidget)
// NOT packaged into mod .pak; resolves to vanilla FSD UI_Bar_OrderMenu_C at runtime.
inline UWidgetBlueprint* GetOrCreateBarOrderMenuStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/UI/UI_Bar_OrderMenu.UI_Bar_OrderMenu");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindPropertyByName(TEXT("MENU_SpaceRigTemplate"))) {
            return Existing;
        }
    }

    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar/UI"),
        TEXT("UI_Bar_OrderMenu"),
        UBarMenuWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP) {
        OutErr = TEXT("Failed to create UI_Bar_OrderMenu stub");
        return nullptr;
    }

    DGRBP::AddVariable(WBP, TEXT("MENU_SpaceRigTemplate"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass()));

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// Vanilla stub for /Game/Art/Environments/ShipTesting/BP_JukeBox
// NOT packaged into mod .pak; resolves to vanilla FSD BP_JukeBox_C at runtime.
inline UBlueprint* GetOrCreateJukeboxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Art/Environments/ShipTesting/BP_JukeBox.BP_JukeBox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("StopJukebox"))) {
            return Existing;
        }
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/Art/Environments/ShipTesting"),
        TEXT("BP_JukeBox"),
        AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_JukeBox stub");
        return nullptr;
    }

    DGRBP::AddVariable(BP, TEXT("InstantUsable"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UInstantUsable::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("DanceSphere"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, USphereComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("JukeBox_Random_Cue"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UAudioComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("MusicIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));

    // Function StopJukebox()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StopJukebox"), Entry);
        UK2Node_VariableSet* SetIdx = DGRBP::AddVarSet(G, TEXT("MusicIndex"), 280, 0);
        SetIdx->FindPin(TEXT("MusicIndex"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(Entry, SetIdx);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// Vanilla stub for /Game/Game/SpaceRig/BP_PlayerController_SpaceRig
// NOT packaged into mod .pak; resolves to vanilla FSD BP_PlayerController_SpaceRig_C at runtime.
inline UBlueprint* GetOrCreatePlayerControllerSpaceRigStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Game/SpaceRig/BP_PlayerController_SpaceRig.BP_PlayerController_SpaceRig");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("Reset Player Scale On Clients"))) {
            return Existing;
        }
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/Game/SpaceRig"),
        TEXT("BP_PlayerController_SpaceRig"),
        APlayerController::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_PlayerController_SpaceRig stub");
        return nullptr;
    }

    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;
    DGRBP::AddCustomEvent(EG, TEXT("Reset Player Scale On Clients"), FUNC_Net | FUNC_NetClient, 0, 200);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRStubs
