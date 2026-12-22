#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildSession5Stubs.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrinkEffectComponent.h"
#include "DrinkableItem.h"
#include "ECharacterCameraMode.h"
#include "ECharacterState.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InventoryBase.h"
#include "InventoryComponent.h"
#include "K2Node_MacroInstance.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "UObject/SoftObjectPath.h"

namespace DGRSeatHands {

// ---------------------------------------------------------------------------
// 1. ITM_DGR_ShotGlass_Item
//    Replicated kinematic 3D shot glass attached to Dwarf_HandR_AttachSocket
//    on both FPMesh (OnlyOwnerSee) and 3P Mesh (OwnerNoSee) without DrinkableItem
//    input conflicts (LMB/V/G).
// ---------------------------------------------------------------------------
inline UBlueprint* BuildShotGlassItemBlueprint(FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Items"),
        TEXT("ITM_DGR_ShotGlass_Item"),
        AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create ITM_DGR_ShotGlass_Item");
        return nullptr;
    }

    USkeletalMesh* ShotMesh = DGRBP::RequireAsset<USkeletalMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SK_DGR_ShotGlass.SK_DGR_ShotGlass"), OutErr);
    if (!ShotMesh) {
        OutErr = TEXT("Failed to load SK_DGR_ShotGlass");
        return nullptr;
    }

    USCS_Node* RootNode = BP->SimpleConstructionScript->CreateNode(USceneComponent::StaticClass(), TEXT("Root"));
    BP->SimpleConstructionScript->AddNode(RootNode);

    USCS_Node* FPNode = BP->SimpleConstructionScript->CreateNode(USkeletalMeshComponent::StaticClass(), TEXT("FPShotMesh"));
    if (USkeletalMeshComponent* FPComp = Cast<USkeletalMeshComponent>(FPNode->ComponentTemplate)) {
        FPComp->SetSkeletalMesh(ShotMesh);
        FPComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FPComp->SetGenerateOverlapEvents(false);
        FPComp->SetSimulatePhysics(false);
        FPComp->SetOnlyOwnerSee(true);
        FPComp->SetOwnerNoSee(false);
        FPComp->SetVisibility(false, true);
    }
    RootNode->AddChildNode(FPNode);

    USCS_Node* TPNode = BP->SimpleConstructionScript->CreateNode(USkeletalMeshComponent::StaticClass(), TEXT("TPShotMesh"));
    if (USkeletalMeshComponent* TPComp = Cast<USkeletalMeshComponent>(TPNode->ComponentTemplate)) {
        TPComp->SetSkeletalMesh(ShotMesh);
        TPComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TPComp->SetGenerateOverlapEvents(false);
        TPComp->SetSimulatePhysics(false);
        TPComp->SetOnlyOwnerSee(false);
        TPComp->SetOwnerNoSee(true);
        TPComp->SetVisibility(false, true);
    }
    RootNode->AddChildNode(TPNode);

    DGRBP::AddVariable(BP, TEXT("AttachedCharacter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()),
                       TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("bShotGlassVisible"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("SocketName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name),
                       TEXT("Dwarf_HandR_AttachSocket"));

    // Function: SyncAttachmentAndVisibility() — attaches FPShotMesh to FPMesh and TPShotMesh to 3P Mesh
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncAttachmentAndVisibility"), Entry);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("AttachedCharacter"), 160, 140);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), ValChar->FindPin(TEXT("Object")));

        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        // True branch: attach FPShotMesh -> Char->GetFPMesh(), TPShotMesh -> Char->Mesh at SocketName, set visibility = bShotGlassVisible
        UK2Node_VariableGet* GetFP = DGRBP::AddVarGet(G, TEXT("FPShotMesh"), 780, -140);
        UK2Node_VariableGet* GetTP = DGRBP::AddVarGet(G, TEXT("TPShotMesh"), 780, 140);
        UK2Node_VariableGet* GetSock = DGRBP::AddVarGet(G, TEXT("SocketName"), 780, 260);
        UK2Node_VariableGet* GetVis = DGRBP::AddVarGet(G, TEXT("bShotGlassVisible"), 780, 340);

        UK2Node_CallFunction* GetFPMesh = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 820, -40);
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), GetFPMesh->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableGet* GetTPMesh = DGRBP::AddVarGet(G, TEXT("Mesh"), 820, 40, ACharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), GetTPMesh->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* AttFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), 1140, -60);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), AttFP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetFPMesh->GetReturnValuePin(), AttFP->FindPin(TEXT("Parent")));
        DGRBP::Connect(GetSock->FindPin(TEXT("SocketName")), AttFP->FindPin(TEXT("SocketName")));
        AttFP->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttFP->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttFP->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("KeepWorld");
        AttFP->FindPin(TEXT("bWeldSimulatedBodies"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrChar, AttFP, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* AttTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), 1480, -60);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), AttTP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetTPMesh->FindPin(TEXT("Mesh")), AttTP->FindPin(TEXT("Parent")));
        DGRBP::Connect(GetSock->FindPin(TEXT("SocketName")), AttTP->FindPin(TEXT("SocketName")));
        AttTP->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttTP->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttTP->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("KeepWorld");
        AttTP->FindPin(TEXT("bWeldSimulatedBodies"))->DefaultValue = TEXT("false");
        DGRBP::Exec(AttFP, AttTP);

        // Dwarf_HandR_AttachSocket has +Z pointing down: flip Roll=180 deg so open rim faces UP,
        // offset Z=+6 uu toward base of fist, and scale 0.75 so fingers don't clip through glass.
        UK2Node_CallFunction* SetFPXform = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 1820, -60);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), SetFPXform->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFPXform->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,6.0");
        SetFPXform->FindPin(TEXT("NewRotation"))->DefaultValue = TEXT("0.0,0.0,180.0");
        SetFPXform->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetFPXform->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(AttTP, SetFPXform);

        UK2Node_CallFunction* SetFPScale = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 2160, -60);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), SetFPScale->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFPScale->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("0.75,0.75,0.75");
        DGRBP::Exec(SetFPXform, SetFPScale);

        UK2Node_CallFunction* SetTPXform = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 2460, -60);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), SetTPXform->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTPXform->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,6.0");
        SetTPXform->FindPin(TEXT("NewRotation"))->DefaultValue = TEXT("0.0,0.0,180.0");
        SetTPXform->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetTPXform->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetFPScale, SetTPXform);

        UK2Node_CallFunction* SetTPScale = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 2800, -60);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), SetTPScale->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTPScale->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("0.75,0.75,0.75");
        DGRBP::Exec(SetTPXform, SetTPScale);

        UK2Node_CallFunction* SetFPVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 3100, -60);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), SetFPVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVis->FindPin(TEXT("bShotGlassVisible")), SetFPVis->FindPin(TEXT("bNewVisibility")));
        SetFPVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetTPScale, SetFPVis);

        UK2Node_CallFunction* SetTPVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 3400, -60);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), SetTPVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetVis->FindPin(TEXT("bShotGlassVisible")), SetTPVis->FindPin(TEXT("bNewVisibility")));
        SetTPVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetFPVis, SetTPVis);

        // False branch: detach back to Root and hide both meshes
        UK2Node_VariableGet* GetRoot = DGRBP::AddVarGet(G, TEXT("Root"), 820, 460);
        UK2Node_CallFunction* DetFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), 1140, 420);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), DetFP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetRoot->FindPin(TEXT("Root")), DetFP->FindPin(TEXT("Parent")));
        DetFP->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        DetFP->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        DetFP->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("KeepWorld");
        DGRBP::Exec(BrChar, DetFP, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* DetTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), 1480, 420);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), DetTP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetRoot->FindPin(TEXT("Root")), DetTP->FindPin(TEXT("Parent")));
        DetTP->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        DetTP->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        DetTP->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("KeepWorld");
        DGRBP::Exec(DetFP, DetTP);

        UK2Node_CallFunction* HideFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 1820, 420);
        DGRBP::Connect(GetFP->FindPin(TEXT("FPShotMesh")), HideFP->FindPin(UEdGraphSchema_K2::PN_Self));
        HideFP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        DGRBP::Exec(DetTP, HideFP);

        UK2Node_CallFunction* HideTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2120, 420);
        DGRBP::Connect(GetTP->FindPin(TEXT("TPShotMesh")), HideTP->FindPin(UEdGraphSchema_K2::PN_Self));
        HideTP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        DGRBP::Exec(HideFP, HideTP);
    }

    // Wire OnRep_AttachedCharacter & OnRep_bShotGlassVisible -> SyncAttachmentAndVisibility
    for (const TCHAR* RepFn : { TEXT("OnRep_AttachedCharacter"), TEXT("OnRep_bShotGlassVisible") }) {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, RepFn, RepEntry, OutErr);
        if (!RepG) return nullptr;
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(RepG, TEXT("SyncAttachmentAndVisibility"), 280, 0);
        DGRBP::Exec(RepEntry, CallSync);
    }

    // Function: AttachToCharacter(TargetChar: APlayerCharacter*, bVisible: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AttachToCharacter"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InVis = Entry->CreateUserDefinedPin(
            TEXT("bVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_CallFunction* SetOwn = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetOwner"), 260, 0);
        DGRBP::Connect(InChar, SetOwn->FindPin(TEXT("NewOwner")));
        DGRBP::Exec(Entry, SetOwn);

        UK2Node_VariableSet* SetChar = DGRBP::AddVarSet(G, TEXT("AttachedCharacter"), 520, 0);
        DGRBP::Connect(InChar, SetChar->FindPin(TEXT("AttachedCharacter")));
        DGRBP::Exec(SetOwn, SetChar);

        UK2Node_VariableSet* SetVis = DGRBP::AddVarSet(G, TEXT("bShotGlassVisible"), 780, 0);
        DGRBP::Connect(InVis, SetVis->FindPin(TEXT("bShotGlassVisible")));
        DGRBP::Exec(SetChar, SetVis);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncAttachmentAndVisibility"), 1040, 0);
        DGRBP::Exec(SetVis, CallSync);
    }

    // Function: SetShotVisible(bVisible: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetShotVisible"), Entry);
        UEdGraphPin* InVis = Entry->CreateUserDefinedPin(
            TEXT("bVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableSet* SetVis = DGRBP::AddVarSet(G, TEXT("bShotGlassVisible"), 280, 0);
        DGRBP::Connect(InVis, SetVis->FindPin(TEXT("bShotGlassVisible")));
        DGRBP::Exec(Entry, SetVis);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncAttachmentAndVisibility"), 560, 0);
        DGRBP::Exec(SetVis, CallSync);
    }

    // EventGraph: ReceiveBeginPlay -> SyncAttachmentAndVisibility (Late Join safety)
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncAttachmentAndVisibility"), 280, 0);
        DGRBP::Exec(BeginPlay, CallSync);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->SetReplicatingMovement(false);
        CDO->PrimaryActorTick.bCanEverTick = false;
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// ---------------------------------------------------------------------------
// 2. BP_DGR_SeatController
//    Manages seating at (2323.0, -565.0, -625.0) Yaw=-90, bystander displacement
//    (+90 Y), DrinkEffectComponent + scale + mug cleanup, BP_NoMovementState,
//    RInterpTo camera return, ITM_DGR_ShotGlass_Item attachment, and replicated
//    1P/3P Gear_Drink + 6 custom AM_DGR_* montages.
// ---------------------------------------------------------------------------
inline UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP,
                                                UBlueprint* GameManagerBP, FString& OutErr) {
    if (!ShotGlassBP || !ShotGlassBP->GeneratedClass ||
        !IntoxBP || !IntoxBP->GeneratedClass ||
        !GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("ShotGlassBP, IntoxBP, or GameManagerBP is null");
        return nullptr;
    }

    UBlueprint* PCStubBP = DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(OutErr);
    if (!PCStubBP || !PCStubBP->GeneratedClass) return nullptr;

    UClass* ShotGlassClass = ShotGlassBP->GeneratedClass;
    UClass* IntoxClass = IntoxBP->GeneratedClass;
    UClass* GMClass = GameManagerBP->GeneratedClass;
    UClass* PCSpaceRigClass = PCStubBP->GeneratedClass;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"),
        TEXT("BP_DGR_SeatController"),
        AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_SeatController");
        return nullptr;
    }

    USCS_Node* RootNode = BP->SimpleConstructionScript->CreateNode(USceneComponent::StaticClass(), TEXT("Root"));
    BP->SimpleConstructionScript->AddNode(RootNode);

    // Replicated state (SeatedCharacter uses RepNotify so owning remote clients switch to FirstPersonCamera locally)
    DGRBP::AddVariable(BP, TEXT("SeatedCharacter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()),
                       TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("SeatedPlayerState"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()),
                       TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("ShotGlassItem"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, ShotGlassClass),
                       TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("bIsSeated"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bShotGlassHeld"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bLocalInputLocked"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LastPlayedGestureName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String),
                       TEXT(""), true, false);

    // Config & diagnostics (aligned to exact BarCounter & Tray center X=2312.6)
    DGRBP::AddVariable(BP, TEXT("SeatLocation"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()),
                       TEXT("2312.6,-565.0,-625.0"));
    DGRBP::AddVariable(BP, TEXT("BystanderDisplaceLocation"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()),
                       TEXT("2312.6,-475.0,-625.0"));
    DGRBP::AddVariable(BP, TEXT("SeatRotation"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FRotator>::Get()),
                       TEXT("0.0,-90.0,0.0"));
    DGRBP::AddVariable(BP, TEXT("BaseControlRotation"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FRotator>::Get()),
                       TEXT("-8.0,-90.0,0.0"));
    DGRBP::AddVariable(BP, TEXT("CameraReturnInterpSpeed"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),
                       TEXT("4.0"));
    DGRBP::AddVariable(BP, TEXT("SeatCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DisplacedBystanderCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("ClearedDrinkEffectCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("ClearedMugCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("GesturePlayCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("LastFPMontageLength"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("LastTPMontageLength"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

    // Gesture montage path maps (TMap<FName, FString>) — populated on CDO
    FEdGraphPinType MapPin = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name);
    MapPin.ContainerType = EPinContainerType::Map;
    MapPin.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_String;
    DGRBP::AddVariable(BP, TEXT("FPGesturePaths"), MapPin);
    DGRBP::AddVariable(BP, TEXT("TPGesturePaths"), MapPin);

    // Helper: GetForeachMacro
    UBlueprint* StdMacros = DGRBP::RequireAsset<UBlueprint>(TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"), OutErr);
    UEdGraph* ForEachMacro = nullptr;
    if (StdMacros) {
        for (UEdGraph* M : StdMacros->MacroGraphs) {
            if (M && M->GetFName() == TEXT("ForEachLoop")) {
                ForEachMacro = M;
                break;
            }
        }
    }
    if (!ForEachMacro) {
        OutErr = TEXT("Could not locate StandardMacros::ForEachLoop");
        return nullptr;
    }

    // EventGraph: BeginPlay (Authority spawns ShotGlassItem), Tick (local client RInterpTo camera), Multicast_PlayDGRGesture
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    UK2Node_CustomEvent* EvMulticastGesture = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_PlayDGRGesture"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 800);
    UEdGraphPin* GestNamePin = EvMulticastGesture->CreateUserDefinedPin(
        TEXT("GestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
    UEdGraphPin* GestShowPin = EvMulticastGesture->CreateUserDefinedPin(
        TEXT("bShowShotGlass"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // BeginPlay: HasAuthority -> Spawn ITM_DGR_ShotGlass_Item; Remote -> OnRep_SeatedCharacter (Late Join / client camera sync)
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 240, 120);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 440, 0);
        DGRBP::Exec(BeginPlay, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_SpawnActorFromClass* SpawnShot = DGRBP::AddSpawnActor(
            EG, ShotGlassClass, 700, 0, FVector(2312.6f, -565.0f, -625.0f), FRotator::ZeroRotator);
        DGRBP::Exec(BrAuth, SpawnShot, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetShot = DGRBP::AddVarSet(EG, TEXT("ShotGlassItem"), 1060, 0);
        DGRBP::Connect(SpawnShot->GetResultPin(), SetShot->FindPin(TEXT("ShotGlassItem")));
        DGRBP::Exec(SpawnShot, SetShot);

        UK2Node_CallFunction* CallRepCam = DGRBP::AddSelfCall(EG, TEXT("OnRep_SeatedCharacter"), 700, 180);
        DGRBP::Exec(BrAuth, CallRepCam, UEdGraphSchema_K2::PN_Else);
    }

    // Wire OnRep_SeatedCharacter:
    //   - Seated locally: FirstPerson camera + snap ControlRotation to BaseControlRotation + lock look/move input + show mouse cursor (GameAndUIEx)
    //   - Unseated locally (when bLocalInputLocked): restore look/move input + hide cursor + GameOnly
    {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_SeatedCharacter"), RepEntry, OutErr);
        if (!RepG) return nullptr;
        {
            UK2Node_CallFunction* GetPC = DGRBP::AddCall(RepG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 200, 180);
            GetPC->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* ValPC = DGRBP::AddCall(RepG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 180);
            DGRBP::Connect(GetPC->GetReturnValuePin(), ValPC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrPC = DGRBP::AddBranch(RepG, 640, 0);
            DGRBP::Exec(RepEntry, BrPC);
            DGRBP::Connect(ValPC->GetReturnValuePin(), BrPC->GetConditionPin());

            UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(RepG, TEXT("SeatedCharacter"), 840, 160);
            UK2Node_CallFunction* ValChar = DGRBP::AddCall(RepG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1040, 160);
            DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
            UK2Node_CallFunction* GetPawn = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("K2_GetPawn"), 1040, 260);
            DGRBP::Connect(GetPC->GetReturnValuePin(), GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* EqPawn = DGRBP::AddCall(RepG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1260, 240);
            DGRBP::Connect(GetPawn->GetReturnValuePin(), EqPawn->FindPin(TEXT("A")));
            DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), EqPawn->FindPin(TEXT("B")));
            UK2Node_CallFunction* AndLocal = DGRBP::AddCall(RepG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1480, 180);
            DGRBP::Connect(ValChar->GetReturnValuePin(), AndLocal->FindPin(TEXT("A")));
            DGRBP::Connect(EqPawn->GetReturnValuePin(), AndLocal->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrLocal = DGRBP::AddBranch(RepG, 1680, 0);
            DGRBP::Exec(BrPC, BrLocal, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(AndLocal->GetReturnValuePin(), BrLocal->GetConditionPin());

            // TRUE branch: lock camera & enable UI cursor mode for minigame
            UK2Node_CallFunction* SetCamLocal = DGRBP::AddCall(RepG, APlayerCharacter::StaticClass(), TEXT("SetCameraMode"), 1940, -120);
            DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), SetCamLocal->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCamLocal->FindPin(TEXT("NewCameraMode"))->DefaultValue = TEXT("FirstPerson");
            DGRBP::Exec(BrLocal, SetCamLocal, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetBaseCR = DGRBP::AddVarGet(RepG, TEXT("BaseControlRotation"), 2080, -20);
            UK2Node_CallFunction* SetCR = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("SetControlRotation"), 2260, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), SetCR->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetBaseCR->FindPin(TEXT("BaseControlRotation")), SetCR->FindPin(TEXT("NewRotation")));
            DGRBP::Exec(SetCamLocal, SetCR);

            UK2Node_CallFunction* RstLook1 = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("ResetIgnoreLookInput"), 2540, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), RstLook1->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(SetCR, RstLook1);

            UK2Node_CallFunction* IgnLook = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("SetIgnoreLookInput"), 2800, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), IgnLook->FindPin(UEdGraphSchema_K2::PN_Self));
            IgnLook->FindPin(TEXT("bNewLookInput"))->DefaultValue = TEXT("true");
            DGRBP::Exec(RstLook1, IgnLook);

            UK2Node_CallFunction* RstMove1 = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"), 3080, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), RstMove1->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(IgnLook, RstMove1);

            UK2Node_CallFunction* IgnMove = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("SetIgnoreMoveInput"), 3340, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), IgnMove->FindPin(UEdGraphSchema_K2::PN_Self));
            IgnMove->FindPin(TEXT("bNewMoveInput"))->DefaultValue = TEXT("true");
            DGRBP::Exec(RstMove1, IgnMove);

            UK2Node_VariableSet* SetCurT = DGRBP::AddVarSet(RepG, TEXT("bShowMouseCursor"), 3620, -120, APlayerController::StaticClass());
            DGRBP::Connect(GetPC->GetReturnValuePin(), SetCurT->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCurT->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("true");
            DGRBP::Exec(IgnMove, SetCurT);

            UK2Node_CallFunction* SetModeUI = DGRBP::AddCall(RepG, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), 3900, -120);
            DGRBP::Connect(GetPC->GetReturnValuePin(), SetModeUI->FindPin(TEXT("PlayerController")));
            SetModeUI->FindPin(TEXT("bHideCursorDuringCapture"))->DefaultValue = TEXT("false");
            DGRBP::Exec(SetCurT, SetModeUI);

            UK2Node_VariableSet* SetLockT = DGRBP::AddVarSet(RepG, TEXT("bLocalInputLocked"), 4220, -120);
            SetLockT->FindPin(TEXT("bLocalInputLocked"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetModeUI, SetLockT);

            // FALSE branch: if bLocalInputLocked -> restore camera, movement, and GameOnly input
            UK2Node_VariableGet* GetLock = DGRBP::AddVarGet(RepG, TEXT("bLocalInputLocked"), 1860, 260);
            UK2Node_IfThenElse* BrUnlock = DGRBP::AddBranch(RepG, 2060, 180);
            DGRBP::Exec(BrLocal, BrUnlock, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(GetLock->FindPin(TEXT("bLocalInputLocked")), BrUnlock->GetConditionPin());

            UK2Node_CallFunction* RstLook2 = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("ResetIgnoreLookInput"), 2340, 180);
            DGRBP::Connect(GetPC->GetReturnValuePin(), RstLook2->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrUnlock, RstLook2, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* RstMove2 = DGRBP::AddCall(RepG, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"), 2620, 180);
            DGRBP::Connect(GetPC->GetReturnValuePin(), RstMove2->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(RstLook2, RstMove2);

            UK2Node_VariableSet* SetCurF = DGRBP::AddVarSet(RepG, TEXT("bShowMouseCursor"), 2900, 180, APlayerController::StaticClass());
            DGRBP::Connect(GetPC->GetReturnValuePin(), SetCurF->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCurF->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("false");
            DGRBP::Exec(RstMove2, SetCurF);

            UK2Node_CallFunction* SetModeG = DGRBP::AddCall(RepG, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), 3180, 180);
            DGRBP::Connect(GetPC->GetReturnValuePin(), SetModeG->FindPin(TEXT("PlayerController")));
            DGRBP::Exec(SetCurF, SetModeG);

            UK2Node_VariableSet* SetLockF = DGRBP::AddVarSet(RepG, TEXT("bLocalInputLocked"), 3480, 180);
            SetLockF->FindPin(TEXT("bLocalInputLocked"))->DefaultValue = TEXT("false");
            DGRBP::Exec(SetModeG, SetLockF);
        }
    }

    // ReceiveTick(DeltaSeconds): while seated locally, hold ControlRotation rigidly at BaseControlRotation and ensure cursor + look-lock stay active after UI_Bar_OrderMenu closes
    {
        UK2Node_Event* TickEv = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, 360);

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(EG, TEXT("bIsSeated"), 220, 480);
        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("SeatedCharacter"), 220, 560);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 560);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));

        UK2Node_CallFunction* And1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 620, 480);
        DGRBP::Connect(GetSeated->FindPin(TEXT("bIsSeated")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(ValChar->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrSeated = DGRBP::AddBranch(EG, 820, 360);
        DGRBP::Exec(TickEv, BrSeated);
        DGRBP::Connect(And1->GetReturnValuePin(), BrSeated->GetConditionPin());

        UK2Node_CallFunction* GetPC = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 1040, 500);
        GetPC->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValPC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1260, 500);
        DGRBP::Connect(GetPC->GetReturnValuePin(), ValPC->FindPin(TEXT("Object")));

        UK2Node_CallFunction* GetPawn = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("K2_GetPawn"), 1260, 600);
        DGRBP::Connect(GetPC->GetReturnValuePin(), GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPawn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1480, 580);
        DGRBP::Connect(GetPawn->GetReturnValuePin(), EqPawn->FindPin(TEXT("A")));
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), EqPawn->FindPin(TEXT("B")));

        UK2Node_CallFunction* And2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1700, 520);
        DGRBP::Connect(ValPC->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(EqPawn->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLocal = DGRBP::AddBranch(EG, 1900, 360);
        DGRBP::Exec(BrSeated, BrLocal, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(And2->GetReturnValuePin(), BrLocal->GetConditionPin());

        UK2Node_VariableGet* GetBaseCR = DGRBP::AddVarGet(EG, TEXT("BaseControlRotation"), 2120, 500);
        UK2Node_CallFunction* SetCR = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("SetControlRotation"), 2380, 360);
        DGRBP::Connect(GetPC->GetReturnValuePin(), SetCR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetBaseCR->FindPin(TEXT("BaseControlRotation")), SetCR->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(BrLocal, SetCR, UEdGraphSchema_K2::PN_Then);

        // If vanilla UI_Bar_OrderMenu close reset mouse cursor to false, immediately restore cursor + GameAndUIEx + look lock
        UK2Node_VariableGet* GetCurNow = DGRBP::AddVarGet(EG, TEXT("bShowMouseCursor"), 2560, 500, APlayerController::StaticClass());
        DGRBP::Connect(GetPC->GetReturnValuePin(), GetCurNow->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrCurOk = DGRBP::AddBranch(EG, 2780, 360);
        DGRBP::Exec(SetCR, BrCurOk);
        DGRBP::Connect(GetCurNow->FindPin(TEXT("bShowMouseCursor")), BrCurOk->GetConditionPin());

        UK2Node_VariableSet* SetCurTick = DGRBP::AddVarSet(EG, TEXT("bShowMouseCursor"), 3040, 420, APlayerController::StaticClass());
        DGRBP::Connect(GetPC->GetReturnValuePin(), SetCurTick->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCurTick->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrCurOk, SetCurTick, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* SetModeTick = DGRBP::AddCall(EG, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), 3320, 420);
        DGRBP::Connect(GetPC->GetReturnValuePin(), SetModeTick->FindPin(TEXT("PlayerController")));
        SetModeTick->FindPin(TEXT("bHideCursorDuringCapture"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetCurTick, SetModeTick);

        UK2Node_CallFunction* RstLookT = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("ResetIgnoreLookInput"), 3620, 420);
        DGRBP::Connect(GetPC->GetReturnValuePin(), RstLookT->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetModeTick, RstLookT);

        UK2Node_CallFunction* IgnLookT = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("SetIgnoreLookInput"), 3880, 420);
        DGRBP::Connect(GetPC->GetReturnValuePin(), IgnLookT->FindPin(UEdGraphSchema_K2::PN_Self));
        IgnLookT->FindPin(TEXT("bNewLookInput"))->DefaultValue = TEXT("true");
        DGRBP::Exec(RstLookT, IgnLookT);
    }

    // Body of Multicast_PlayDGRGesture(GestureId, bShowShotGlass)
    {
        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("SeatedCharacter"), 240, 940);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 940);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(EG, 640, 800);
        DGRBP::Exec(EvMulticastGesture, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        // Toggle shot glass visibility if valid
        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(EG, TEXT("ShotGlassItem"), 860, 960);
        UK2Node_CallFunction* ValShot = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1060, 960);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), ValShot->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrShot = DGRBP::AddBranch(EG, 1260, 800);
        DGRBP::Exec(BrChar, BrShot, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValShot->GetReturnValuePin(), BrShot->GetConditionPin());

        UK2Node_CallFunction* CallShotVis = DGRBP::AddCall(EG, ShotGlassClass, TEXT("SetShotVisible"), 1500, 760);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), CallShotVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GestShowPin, CallShotVis->FindPin(TEXT("bVisible")));
        DGRBP::Exec(BrShot, CallShotVis, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetHeld = DGRBP::AddVarSet(EG, TEXT("bShotGlassHeld"), 1780, 800);
        DGRBP::Connect(GestShowPin, SetHeld->FindPin(TEXT("bShotGlassHeld")));
        DGRBP::Exec(CallShotVis, SetHeld);
        DGRBP::Exec(BrShot, SetHeld, UEdGraphSchema_K2::PN_Else);

        // Save LastPlayedGestureName & increment GesturePlayCount
        UK2Node_CallFunction* NameToStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), 1980, 960);
        DGRBP::Connect(GestNamePin, NameToStr->FindPin(TEXT("InName")));
        UK2Node_VariableSet* SetLastG = DGRBP::AddVarSet(EG, TEXT("LastPlayedGestureName"), 2160, 800);
        DGRBP::Connect(NameToStr->GetReturnValuePin(), SetLastG->FindPin(TEXT("LastPlayedGestureName")));
        DGRBP::Exec(SetHeld, SetLastG);

        UK2Node_VariableGet* GetGC = DGRBP::AddVarGet(EG, TEXT("GesturePlayCount"), 2380, 940);
        UK2Node_CallFunction* IncGC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2560, 940);
        DGRBP::Connect(GetGC->FindPin(TEXT("GesturePlayCount")), IncGC->FindPin(TEXT("A")));
        IncGC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetGC = DGRBP::AddVarSet(EG, TEXT("GesturePlayCount"), 2480, 800);
        DGRBP::Connect(IncGC->GetReturnValuePin(), SetGC->FindPin(TEXT("GesturePlayCount")));
        DGRBP::Exec(SetLastG, SetGC);

        // 1P montage lookup & play on SeatedCharacter->GetFPMesh()->GetAnimInstance()
        UK2Node_VariableGet* GetFPMap = DGRBP::AddVarGet(EG, TEXT("FPGesturePaths"), 2720, 960);
        UK2Node_CallFunction* FindFP = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 2940, 960);
        DGRBP::Connect(GetFPMap->FindPin(TEXT("FPGesturePaths")), FindFP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GestNamePin, FindFP->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrFPFound = DGRBP::AddBranch(EG, 3180, 800);
        DGRBP::Exec(SetGC, BrFPFound);
        DGRBP::Connect(FindFP->GetReturnValuePin(), BrFPFound->GetConditionPin());

        UK2Node_CallFunction* MakeFPSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 3380, 940);
        DGRBP::Connect(FindFP->FindPin(TEXT("Value")), MakeFPSoft->FindPin(TEXT("PathString")));
        UK2Node_CallFunction* ConvFPSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 3620, 940);
        DGRBP::Connect(MakeFPSoft->GetReturnValuePin(), ConvFPSoft->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 3880, 740);
        DGRBP::Connect(ConvFPSoft->GetReturnValuePin(), LoadFP->FindPin(TEXT("Asset")));
        DGRBP::Exec(BrFPFound, LoadFP, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastFPM = DGRBP::AddCast(EG, UAnimMontage::StaticClass(), 4160, 740);
        DGRBP::Connect(LoadFP->GetReturnValuePin(), CastFPM->GetCastSourcePin());
        DGRBP::Exec(LoadFP, CastFPM);

        UK2Node_CallFunction* GetFPMesh = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 4360, 940);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetFPMesh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPMesh = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4500, 940);
        DGRBP::Connect(GetFPMesh->GetReturnValuePin(), ValFPMesh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPMesh = DGRBP::AddBranch(EG, 4580, 740);
        DGRBP::Exec(CastFPM, BrFPMesh);
        DGRBP::Connect(ValFPMesh->GetReturnValuePin(), BrFPMesh->GetConditionPin());

        UK2Node_CallFunction* GetFPAnim = DGRBP::AddCall(EG, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 4720, 940);
        DGRBP::Connect(GetFPMesh->GetReturnValuePin(), GetFPAnim->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPAnim = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4880, 940);
        DGRBP::Connect(GetFPAnim->GetReturnValuePin(), ValFPAnim->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPAnim = DGRBP::AddBranch(EG, 5020, 740);
        DGRBP::Exec(BrFPMesh, BrFPAnim, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValFPAnim->GetReturnValuePin(), BrFPAnim->GetConditionPin());

        UK2Node_CallFunction* PlayFP = DGRBP::AddCall(EG, UAnimInstance::StaticClass(), TEXT("Montage_Play"), 5240, 700);
        DGRBP::Connect(GetFPAnim->GetReturnValuePin(), PlayFP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastFPM->GetCastResultPin(), PlayFP->FindPin(TEXT("MontageToPlay")));
        PlayFP->FindPin(TEXT("InPlayRate"))->DefaultValue = TEXT("1.0");
        DGRBP::Exec(BrFPAnim, PlayFP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetFPLen = DGRBP::AddVarSet(EG, TEXT("LastFPMontageLength"), 5540, 700);
        DGRBP::Connect(PlayFP->GetReturnValuePin(), SetFPLen->FindPin(TEXT("LastFPMontageLength")));
        DGRBP::Exec(PlayFP, SetFPLen);

        // 3P montage lookup & play on SeatedCharacter->Mesh->GetAnimInstance()
        UK2Node_VariableGet* GetTPMap = DGRBP::AddVarGet(EG, TEXT("TPGesturePaths"), 5780, 960);
        UK2Node_CallFunction* FindTP = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 6000, 960);
        DGRBP::Connect(GetTPMap->FindPin(TEXT("TPGesturePaths")), FindTP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GestNamePin, FindTP->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrTPFound = DGRBP::AddBranch(EG, 6240, 800);
        DGRBP::Exec(BrFPFound, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastFPM, BrTPFound, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrFPMesh, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFPAnim, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetFPLen, BrTPFound);
        DGRBP::Connect(FindTP->GetReturnValuePin(), BrTPFound->GetConditionPin());

        UK2Node_CallFunction* MakeTPSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 6460, 940);
        DGRBP::Connect(FindTP->FindPin(TEXT("Value")), MakeTPSoft->FindPin(TEXT("PathString")));
        UK2Node_CallFunction* ConvTPSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 6700, 940);
        DGRBP::Connect(MakeTPSoft->GetReturnValuePin(), ConvTPSoft->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadTP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 6960, 740);
        DGRBP::Connect(ConvTPSoft->GetReturnValuePin(), LoadTP->FindPin(TEXT("Asset")));
        DGRBP::Exec(BrTPFound, LoadTP, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastTPM = DGRBP::AddCast(EG, UAnimMontage::StaticClass(), 7240, 740);
        DGRBP::Connect(LoadTP->GetReturnValuePin(), CastTPM->GetCastSourcePin());
        DGRBP::Exec(LoadTP, CastTPM);

        UK2Node_VariableGet* GetTPMesh = DGRBP::AddVarGet(EG, TEXT("Mesh"), 7440, 940, ACharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetTPMesh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPMesh = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7580, 940);
        DGRBP::Connect(GetTPMesh->FindPin(TEXT("Mesh")), ValTPMesh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPMesh = DGRBP::AddBranch(EG, 7660, 740);
        DGRBP::Exec(CastTPM, BrTPMesh);
        DGRBP::Connect(ValTPMesh->GetReturnValuePin(), BrTPMesh->GetConditionPin());

        UK2Node_CallFunction* GetTPAnim = DGRBP::AddCall(EG, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 7800, 940);
        DGRBP::Connect(GetTPMesh->FindPin(TEXT("Mesh")), GetTPAnim->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPAnim = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7960, 940);
        DGRBP::Connect(GetTPAnim->GetReturnValuePin(), ValTPAnim->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPAnim = DGRBP::AddBranch(EG, 8100, 740);
        DGRBP::Exec(BrTPMesh, BrTPAnim, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValTPAnim->GetReturnValuePin(), BrTPAnim->GetConditionPin());

        UK2Node_CallFunction* PlayTP = DGRBP::AddCall(EG, UAnimInstance::StaticClass(), TEXT("Montage_Play"), 8320, 700);
        DGRBP::Connect(GetTPAnim->GetReturnValuePin(), PlayTP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastTPM->GetCastResultPin(), PlayTP->FindPin(TEXT("MontageToPlay")));
        PlayTP->FindPin(TEXT("InPlayRate"))->DefaultValue = TEXT("1.0");
        DGRBP::Exec(BrTPAnim, PlayTP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetTPLen = DGRBP::AddVarSet(EG, TEXT("LastTPMontageLength"), 8620, 700);
        DGRBP::Connect(PlayTP->GetReturnValuePin(), SetTPLen->FindPin(TEXT("LastTPMontageLength")));
        DGRBP::Exec(PlayTP, SetTPLen);
    }

    // --- Function: ClearConflictingDrinkEffectsAndMug(TargetChar: APlayerCharacter*) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ClearConflictingDrinkEffectsAndMug"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        // 1. K2_GetComponentsByClass(UDrinkEffectComponent) [Pure] -> ForEach -> StopEffect + K2_DestroyComponent
        UK2Node_CallFunction* GetDEs = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), 260, 140);
        DGRBP::Connect(InChar, GetDEs->FindPin(UEdGraphSchema_K2::PN_Self));
        GetDEs->FindPin(TEXT("ComponentClass"))->DefaultObject = UDrinkEffectComponent::StaticClass();

        UK2Node_MacroInstance* LoopDE = DGRBP::SpawnNode<UK2Node_MacroInstance>(G, 580, 0);
        LoopDE->SetMacroGraph(ForEachMacro);
        LoopDE->AllocateDefaultPins();
        DGRBP::Connect(Entry->FindPin(UEdGraphSchema_K2::PN_Then), LoopDE->FindPin(TEXT("Exec")));
        DGRBP::Connect(GetDEs->GetReturnValuePin(), LoopDE->FindPin(TEXT("Array")));

        UK2Node_DynamicCast* CastDE = DGRBP::AddCast(G, UDrinkEffectComponent::StaticClass(), 880, -80);
        DGRBP::Connect(LoopDE->FindPin(TEXT("Array Element")), CastDE->GetCastSourcePin());
        DGRBP::Exec(LoopDE, CastDE, TEXT("LoopBody"));

        UK2Node_CallFunction* StopDE = DGRBP::AddCall(G, UDrinkEffectComponent::StaticClass(), TEXT("StopEffect"), 1180, -80);
        DGRBP::Connect(CastDE->GetCastResultPin(), StopDE->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastDE, StopDE);

        UK2Node_CallFunction* DestDE = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), 1440, -80);
        DGRBP::Connect(CastDE->GetCastResultPin(), DestDE->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InChar, DestDE->FindPin(TEXT("Object")));
        DGRBP::Exec(StopDE, DestDE);

        UK2Node_VariableGet* GetDEC = DGRBP::AddVarGet(G, TEXT("ClearedDrinkEffectCount"), 1680, 60);
        UK2Node_CallFunction* IncDEC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1860, 60);
        DGRBP::Connect(GetDEC->FindPin(TEXT("ClearedDrinkEffectCount")), IncDEC->FindPin(TEXT("A")));
        IncDEC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetDEC = DGRBP::AddVarSet(G, TEXT("ClearedDrinkEffectCount"), 1780, -80);
        DGRBP::Connect(IncDEC->GetReturnValuePin(), SetDEC->FindPin(TEXT("ClearedDrinkEffectCount")));
        DGRBP::Exec(DestDE, SetDEC);

        // 2. Completed: Reset scale to (1,1,1) + BP_PlayerController_SpaceRig::Reset Player Scale On Clients
        UK2Node_CallFunction* SetScale = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorScale3D"), 900, 260);
        DGRBP::Connect(InChar, SetScale->FindPin(UEdGraphSchema_K2::PN_Self));
        SetScale->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("1.0,1.0,1.0");
        DGRBP::Exec(LoopDE, SetScale, TEXT("Completed"));

        UK2Node_CallFunction* GetCtrl = DGRBP::AddCall(G, APawn::StaticClass(), TEXT("GetController"), 1140, 380);
        DGRBP::Connect(InChar, GetCtrl->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, PCSpaceRigClass, 1340, 260);
        DGRBP::Connect(GetCtrl->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(SetScale, CastPC);

        UK2Node_CallFunction* CallResetScale = DGRBP::AddCall(G, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"), 1640, 220);
        DGRBP::Connect(CastPC->GetCastResultPin(), CallResetScale->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastPC, CallResetScale);

        // 3. Check InventoryComponent->GetEquippedItem() -> Cast<ADrinkableItem> -> EquipNull() + K2_DestroyActor
        UK2Node_VariableGet* GetInv = DGRBP::AddVarGet(G, TEXT("InventoryComponent"), 1920, 380, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetInv->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValInv = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2140, 380);
        DGRBP::Connect(GetInv->FindPin(TEXT("InventoryComponent")), ValInv->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrInv = DGRBP::AddBranch(G, 2340, 260);
        DGRBP::Exec(CallResetScale, BrInv);
        DGRBP::Exec(CastPC, BrInv, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Connect(ValInv->GetReturnValuePin(), BrInv->GetConditionPin());

        UK2Node_CallFunction* GetEq = DGRBP::AddCall(G, UInventoryComponent::StaticClass(), TEXT("GetEquippedItem"), 2560, 380);
        DGRBP::Connect(GetInv->FindPin(TEXT("InventoryComponent")), GetEq->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastMug = DGRBP::AddCast(G, ADrinkableItem::StaticClass(), 2820, 260);
        DGRBP::Connect(GetEq->GetReturnValuePin(), CastMug->GetCastSourcePin());
        DGRBP::Exec(BrInv, CastMug, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* EquipNull = DGRBP::AddCall(G, UInventoryBase::StaticClass(), TEXT("EquipNull"), 3120, 260);
        DGRBP::Connect(GetInv->FindPin(TEXT("InventoryComponent")), EquipNull->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastMug, EquipNull);

        UK2Node_CallFunction* DestMug = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_DestroyActor"), 3380, 260);
        DGRBP::Connect(CastMug->GetCastResultPin(), DestMug->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(EquipNull, DestMug);

        UK2Node_VariableGet* GetMC = DGRBP::AddVarGet(G, TEXT("ClearedMugCount"), 3600, 380);
        UK2Node_CallFunction* IncMC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3780, 380);
        DGRBP::Connect(GetMC->FindPin(TEXT("ClearedMugCount")), IncMC->FindPin(TEXT("A")));
        IncMC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetMC = DGRBP::AddVarSet(G, TEXT("ClearedMugCount"), 3700, 260);
        DGRBP::Connect(IncMC->GetReturnValuePin(), SetMC->FindPin(TEXT("ClearedMugCount")));
        DGRBP::Exec(DestMug, SetMC);
    }

    // --- Function: DisplaceBystandersFromSeat(SeatedChar: APlayerCharacter*) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DisplaceBystandersFromSeat"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("SeatedChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = APlayerCharacter::StaticClass();
        DGRBP::Exec(Entry, GetAll);

        UK2Node_MacroInstance* LoopP = DGRBP::SpawnNode<UK2Node_MacroInstance>(G, 560, 0);
        LoopP->SetMacroGraph(ForEachMacro);
        LoopP->AllocateDefaultPins();
        DGRBP::Connect(GetAll->FindPin(UEdGraphSchema_K2::PN_Then), LoopP->FindPin(TEXT("Exec")));
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), LoopP->FindPin(TEXT("Array")));

        UK2Node_CallFunction* NeqSelf = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ObjectObject"), 820, 140);
        DGRBP::Connect(LoopP->FindPin(TEXT("Array Element")), NeqSelf->FindPin(TEXT("A")));
        DGRBP::Connect(InChar, NeqSelf->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrOther = DGRBP::AddBranch(G, 1060, 0);
        DGRBP::Exec(LoopP, BrOther, TEXT("LoopBody"));
        DGRBP::Connect(NeqSelf->GetReturnValuePin(), BrOther->GetConditionPin());

        UK2Node_CallFunction* GetLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 1280, 140);
        DGRBP::Connect(LoopP->FindPin(TEXT("Array Element")), GetLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetSeatLoc = DGRBP::AddVarGet(G, TEXT("SeatLocation"), 1280, 220);

        UK2Node_CallFunction* SubV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_VectorVector"), 1500, 160);
        DGRBP::Connect(GetLoc->GetReturnValuePin(), SubV->FindPin(TEXT("A")));
        DGRBP::Connect(GetSeatLoc->FindPin(TEXT("SeatLocation")), SubV->FindPin(TEXT("B")));

        UK2Node_CallFunction* Dist = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("VSize"), 1720, 160);
        DGRBP::Connect(SubV->GetReturnValuePin(), Dist->FindPin(TEXT("A")));

        UK2Node_CallFunction* Lt70 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 1920, 160);
        DGRBP::Connect(Dist->GetReturnValuePin(), Lt70->FindPin(TEXT("A")));
        Lt70->FindPin(TEXT("B"))->DefaultValue = TEXT("70.0");

        UK2Node_IfThenElse* BrClose = DGRBP::AddBranch(G, 2120, 0);
        DGRBP::Exec(BrOther, BrClose, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Lt70->GetReturnValuePin(), BrClose->GetConditionPin());

        UK2Node_VariableGet* GetDispLoc = DGRBP::AddVarGet(G, TEXT("BystanderDisplaceLocation"), 2340, 160);
        UK2Node_CallFunction* MoveOther = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocation"), 2400, 0);
        DGRBP::Connect(LoopP->FindPin(TEXT("Array Element")), MoveOther->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetDispLoc->FindPin(TEXT("BystanderDisplaceLocation")), MoveOther->FindPin(TEXT("NewLocation")));
        MoveOther->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        MoveOther->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrClose, MoveOther, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetDC = DGRBP::AddVarGet(G, TEXT("DisplacedBystanderCount"), 2700, 140);
        UK2Node_CallFunction* IncDC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2880, 140);
        DGRBP::Connect(GetDC->FindPin(TEXT("DisplacedBystanderCount")), IncDC->FindPin(TEXT("A")));
        IncDC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetDC = DGRBP::AddVarSet(G, TEXT("DisplacedBystanderCount"), 2800, 0);
        DGRBP::Connect(IncDC->GetReturnValuePin(), SetDC->FindPin(TEXT("DisplacedBystanderCount")));
        DGRBP::Exec(MoveOther, SetDC);
    }

    // --- Function: SeatPlayerAtCounter(TargetChar: APlayerCharacter*) -> bool bSuccess ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SeatPlayerAtCounter"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Success"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3600, 260);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(
            TEXT("bSuccess"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLRes = DGRBP::AddLocalVarGet(G, G, TEXT("L_Success"), 3360, 320);
        DGRBP::Connect(GetLRes->FindPin(TEXT("L_Success")), OutOk);

        // Validate TargetChar
        UK2Node_CallFunction* ValIn = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 220, 140);
        DGRBP::Connect(InChar, ValIn->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValid = DGRBP::AddBranch(G, 420, 0);
        DGRBP::Exec(Entry, BrValid);
        DGRBP::Connect(ValIn->GetReturnValuePin(), BrValid->GetConditionPin());
        DGRBP::Exec(BrValid, Res, UEdGraphSchema_K2::PN_Else);

        // Guard: if bIsSeated && IsValid(SeatedCharacter) && SeatedCharacter != TargetChar -> reject
        UK2Node_VariableGet* GetCurSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 620, 160);
        UK2Node_CallFunction* ValCur = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 820, 160);
        DGRBP::Connect(GetCurSeated->FindPin(TEXT("SeatedCharacter")), ValCur->FindPin(TEXT("Object")));
        UK2Node_CallFunction* NeqCur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ObjectObject"), 820, 240);
        DGRBP::Connect(GetCurSeated->FindPin(TEXT("SeatedCharacter")), NeqCur->FindPin(TEXT("A")));
        DGRBP::Connect(InChar, NeqCur->FindPin(TEXT("B")));
        UK2Node_CallFunction* BusyAnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1040, 200);
        DGRBP::Connect(ValCur->GetReturnValuePin(), BusyAnd->FindPin(TEXT("A")));
        DGRBP::Connect(NeqCur->GetReturnValuePin(), BusyAnd->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrBusy = DGRBP::AddBranch(G, 1240, 0);
        DGRBP::Exec(BrValid, BrBusy, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(BusyAnd->GetReturnValuePin(), BrBusy->GetConditionPin());
        DGRBP::Exec(BrBusy, Res, UEdGraphSchema_K2::PN_Then);

        // 1. Clear conflicting DrinkEffectComponent + scale + mug
        UK2Node_CallFunction* CallClear = DGRBP::AddSelfCall(G, TEXT("ClearConflictingDrinkEffectsAndMug"), 1500, 0);
        DGRBP::Connect(InChar, CallClear->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(BrBusy, CallClear, UEdGraphSchema_K2::PN_Else);

        // 2. Displace any bystander at (2323, -565, -625) by +90 Y
        UK2Node_CallFunction* CallDisp = DGRBP::AddSelfCall(G, TEXT("DisplaceBystandersFromSeat"), 1820, 0);
        DGRBP::Connect(InChar, CallDisp->FindPin(TEXT("SeatedChar")));
        DGRBP::Exec(CallClear, CallDisp);

        // 3. Teleport TargetChar to (2323.0, -565.0, -625.0), Yaw = -90.0
        UK2Node_VariableGet* GetSL = DGRBP::AddVarGet(G, TEXT("SeatLocation"), 2040, 140);
        UK2Node_VariableGet* GetSR = DGRBP::AddVarGet(G, TEXT("SeatRotation"), 2040, 220);
        UK2Node_CallFunction* SetLocRot = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), 2140, 0);
        DGRBP::Connect(InChar, SetLocRot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetSL->FindPin(TEXT("SeatLocation")), SetLocRot->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(GetSR->FindPin(TEXT("SeatRotation")), SetLocRot->FindPin(TEXT("NewRotation")));
        SetLocRot->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetLocRot->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallDisp, SetLocRot);

        // 4. ChangeState(ECharacterState::NoMovement) & ensure FirstPersonCamera
        UK2Node_CallFunction* SetState = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 2460, 0);
        DGRBP::Connect(InChar, SetState->FindPin(UEdGraphSchema_K2::PN_Self));
        SetState->FindPin(TEXT("NewState"))->DefaultValue = TEXT("NoMovement");
        DGRBP::Exec(SetLocRot, SetState);

        UK2Node_CallFunction* SetCam = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("SetCameraMode"), 2720, 0);
        DGRBP::Connect(InChar, SetCam->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCam->FindPin(TEXT("NewCameraMode"))->DefaultValue = TEXT("FirstPerson");
        DGRBP::Exec(SetState, SetCam);

        // 5. Update SeatedCharacter, SeatedPlayerState, bIsSeated, SeatCount
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("SeatedCharacter"), 2960, 0);
        DGRBP::Connect(InChar, SetSC->FindPin(TEXT("SeatedCharacter")));
        DGRBP::Exec(SetCam, SetSC);

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 3120, 140, APawn::StaticClass());
        DGRBP::Connect(InChar, GetPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetSPS = DGRBP::AddVarSet(G, TEXT("SeatedPlayerState"), 3200, 0);
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), SetSPS->FindPin(TEXT("SeatedPlayerState")));
        DGRBP::Exec(SetSC, SetSPS);

        UK2Node_VariableSet* SetIsS = DGRBP::AddVarSet(G, TEXT("bIsSeated"), 3440, 0);
        SetIsS->FindPin(TEXT("bIsSeated"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetSPS, SetIsS);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("SeatCount"), 3640, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3820, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("SeatCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("SeatCount"), 3700, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("SeatCount")));
        DGRBP::Exec(SetIsS, SetCnt);

        // 6. Attach ITM_DGR_ShotGlass_Item (initially hidden until toast/drink/select phase)
        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(G, TEXT("ShotGlassItem"), 3960, 140);
        UK2Node_CallFunction* ValShot = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4160, 140);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), ValShot->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrShot = DGRBP::AddBranch(G, 4340, 0);
        DGRBP::Exec(SetCnt, BrShot);
        DGRBP::Connect(ValShot->GetReturnValuePin(), BrShot->GetConditionPin());

        UK2Node_CallFunction* AttShot = DGRBP::AddCall(G, ShotGlassClass, TEXT("AttachToCharacter"), 4580, -40);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), AttShot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InChar, AttShot->FindPin(TEXT("TargetChar")));
        AttShot->FindPin(TEXT("bVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrShot, AttShot, UEdGraphSchema_K2::PN_Then);

        // 7. Freeze DRG sobering at counter (IntoxicationComponent->SetDGRCounterMode(true))
        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 4760, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 4880, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(AttShot, CastIntox);
        DGRBP::Exec(BrShot, CastIntox, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* SetMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 5160, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), SetMode->FindPin(UEdGraphSchema_K2::PN_Self));
        SetMode->FindPin(TEXT("bInAtCounter"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CastIntox, SetMode);

        // 8. Notify BP_DGR_GameManager::OnPlayerSeatedAtCounter(TargetChar)
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 5460, 0);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(SetMode, GetGM);
        DGRBP::Exec(CastIntox, GetGM, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 5760, 0);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(GetGM, CastGM);

        UK2Node_CallFunction* CallSeated = DGRBP::AddCall(G, GMClass, TEXT("OnPlayerSeatedAtCounter"), 6060, -40);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InChar, CallSeated->FindPin(TEXT("SeatedChar")));
        DGRBP::Exec(CastGM, CallSeated);

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Success"), 6380, 0);
        SetOk->FindPin(TEXT("L_Success"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallSeated, SetOk);
        DGRBP::Exec(CastGM, SetOk, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(SetOk, Res);
    }

    // --- Function: UnseatCurrentPlayer() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UnseatCurrentPlayer"), Entry);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 220, 140);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(Entry, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        // Detach/hide shot glass
        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(G, TEXT("ShotGlassItem"), 820, 160);
        UK2Node_CallFunction* ValShot = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1020, 160);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), ValShot->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrShot = DGRBP::AddBranch(G, 1220, 0);
        DGRBP::Exec(BrChar, BrShot, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValShot->GetReturnValuePin(), BrShot->GetConditionPin());

        UK2Node_CallFunction* DetShot = DGRBP::AddCall(G, ShotGlassClass, TEXT("AttachToCharacter"), 1480, -40);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), DetShot->FindPin(UEdGraphSchema_K2::PN_Self));
        DetShot->FindPin(TEXT("bVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrShot, DetShot, UEdGraphSchema_K2::PN_Then);

        // Stop any active FP/TP drink or gesture montages while SeatedCharacter is still valid
        UK2Node_CallFunction* GetFPMeshU = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 1580, 160);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetFPMeshU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPMeshU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1720, 160);
        DGRBP::Connect(GetFPMeshU->GetReturnValuePin(), ValFPMeshU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPMeshU = DGRBP::AddBranch(G, 1740, 0);
        DGRBP::Exec(DetShot, BrFPMeshU);
        DGRBP::Exec(BrShot, BrFPMeshU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValFPMeshU->GetReturnValuePin(), BrFPMeshU->GetConditionPin());

        UK2Node_CallFunction* GetFPAnimU = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 1880, 160);
        DGRBP::Connect(GetFPMeshU->GetReturnValuePin(), GetFPAnimU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPAnimU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2020, 160);
        DGRBP::Connect(GetFPAnimU->GetReturnValuePin(), ValFPAnimU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPAnimU = DGRBP::AddBranch(G, 2000, -40);
        DGRBP::Exec(BrFPMeshU, BrFPAnimU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValFPAnimU->GetReturnValuePin(), BrFPAnimU->GetConditionPin());

        UK2Node_CallFunction* StopFPU = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), 2220, -40);
        DGRBP::Connect(GetFPAnimU->GetReturnValuePin(), StopFPU->FindPin(UEdGraphSchema_K2::PN_Self));
        StopFPU->FindPin(TEXT("InBlendOutTime"))->DefaultValue = TEXT("0.15");
        DGRBP::Exec(BrFPAnimU, StopFPU, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetTPMeshU = DGRBP::AddVarGet(G, TEXT("Mesh"), 2380, 160, ACharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetTPMeshU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPMeshU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2520, 160);
        DGRBP::Connect(GetTPMeshU->FindPin(TEXT("Mesh")), ValTPMeshU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPMeshU = DGRBP::AddBranch(G, 2500, 0);
        DGRBP::Exec(StopFPU, BrTPMeshU);
        DGRBP::Exec(BrFPAnimU, BrTPMeshU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFPMeshU, BrTPMeshU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValTPMeshU->GetReturnValuePin(), BrTPMeshU->GetConditionPin());

        UK2Node_CallFunction* GetTPAnimU = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 2680, 160);
        DGRBP::Connect(GetTPMeshU->FindPin(TEXT("Mesh")), GetTPAnimU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPAnimU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2820, 160);
        DGRBP::Connect(GetTPAnimU->GetReturnValuePin(), ValTPAnimU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPAnimU = DGRBP::AddBranch(G, 2800, -40);
        DGRBP::Exec(BrTPMeshU, BrTPAnimU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValTPAnimU->GetReturnValuePin(), BrTPAnimU->GetConditionPin());

        UK2Node_CallFunction* StopTPU = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), 3020, -40);
        DGRBP::Connect(GetTPAnimU->GetReturnValuePin(), StopTPU->FindPin(UEdGraphSchema_K2::PN_Self));
        StopTPU->FindPin(TEXT("InBlendOutTime"))->DefaultValue = TEXT("0.15");
        DGRBP::Exec(BrTPAnimU, StopTPU, UEdGraphSchema_K2::PN_Then);

        // Reset scale + Reset Player Scale On Clients + ChangeState(Walking)
        UK2Node_CallFunction* SetScale = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorScale3D"), 3280, 0);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), SetScale->FindPin(UEdGraphSchema_K2::PN_Self));
        SetScale->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("1.0,1.0,1.0");
        DGRBP::Exec(StopTPU, SetScale);
        DGRBP::Exec(BrTPAnimU, SetScale, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrTPMeshU, SetScale, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* GetCtrl = DGRBP::AddCall(G, APawn::StaticClass(), TEXT("GetController"), 1980, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetCtrl->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, PCSpaceRigClass, 2060, 0);
        DGRBP::Connect(GetCtrl->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(SetScale, CastPC);

        UK2Node_CallFunction* CallResetScale = DGRBP::AddCall(G, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"), 2340, -40);
        DGRBP::Connect(CastPC->GetCastResultPin(), CallResetScale->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastPC, CallResetScale);

        UK2Node_CallFunction* SetWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 2640, 0);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), SetWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        SetWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");
        DGRBP::Exec(CallResetScale, SetWalk);
        DGRBP::Exec(CastPC, SetWalk, UEdGraphSchema_K2::PN_CastFailed);

        // Resume DRG sobering off counter (IntoxicationComponent->SetDGRCounterMode(false))
        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2800, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 2900, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(SetWalk, CastIntox);

        UK2Node_CallFunction* SetMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 3180, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), SetMode->FindPin(UEdGraphSchema_K2::PN_Self));
        SetMode->FindPin(TEXT("bInAtCounter"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CastIntox, SetMode);

        UK2Node_VariableSet* ClearChar = DGRBP::AddVarSet(G, TEXT("SeatedCharacter"), 3480, 0);
        DGRBP::Exec(SetMode, ClearChar);
        DGRBP::Exec(CastIntox, ClearChar, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_VariableSet* ClearPS = DGRBP::AddVarSet(G, TEXT("SeatedPlayerState"), 3180, 0);
        DGRBP::Exec(ClearChar, ClearPS);

        UK2Node_VariableSet* SetSeatedF = DGRBP::AddVarSet(G, TEXT("bIsSeated"), 3440, 0);
        SetSeatedF->FindPin(TEXT("bIsSeated"))->DefaultValue = TEXT("false");
        DGRBP::Exec(ClearPS, SetSeatedF);

        UK2Node_VariableSet* SetHeldF = DGRBP::AddVarSet(G, TEXT("bShotGlassHeld"), 3700, 0);
        SetHeldF->FindPin(TEXT("bShotGlassHeld"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetSeatedF, SetHeldF);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    // Populate CDO replication, tick, and 10 paired 1P/3P gesture montage paths (4 Gear_Drink + 6 custom AM_DGR_*)
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;

        struct FGestureEntry {
            const TCHAR* Key;
            const TCHAR* Path;
        };
        auto FillPathMap = [&](const TCHAR* PropName, std::initializer_list<FGestureEntry> Entries) {
            if (FMapProperty* MapProp = FindFProperty<FMapProperty>(BP->GeneratedClass, PropName)) {
                void* MapPtr = MapProp->ContainerPtrToValuePtr<void>(CDO);
                FScriptMapHelper Helper(MapProp, MapPtr);
                Helper.EmptyValues();
                for (const FGestureEntry& E : Entries) {
                    int32 Idx = Helper.AddDefaultValue_Invalid_NeedsRehash();
                    *reinterpret_cast<FName*>(Helper.GetKeyPtr(Idx)) = FName(E.Key);
                    *reinterpret_cast<FString*>(Helper.GetValuePtr(Idx)) = FString(E.Path);
                }
                Helper.Rehash();
            }
        };

        FillPathMap(TEXT("FPGesturePaths"), {
            { TEXT("GrabMug"),   TEXT("/Game/CharacterStructure/Gear_Drink/FP/1P_Drink_GrabMug_A_Montage.1P_Drink_GrabMug_A_Montage") },
            { TEXT("Cheers"),    TEXT("/Game/CharacterStructure/Gear_Drink/FP/1P_Drink_Cheers_A_Montage.1P_Drink_Cheers_A_Montage") },
            { TEXT("Drinking"),  TEXT("/Game/CharacterStructure/Gear_Drink/FP/1P_Drink_Drinking_A_Montage.1P_Drink_Drinking_A_Montage") },
            { TEXT("ThrowMug"),  TEXT("/Game/CharacterStructure/Gear_Drink/FP/1P_Drink_ThrowMug_A_Montage.1P_Drink_ThrowMug_A_Montage") },
            { TEXT("Check"),     TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_Check_Montage.1P_AM_DGR_Check_Montage") },
            { TEXT("CoolOff"),   TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_CoolOff_Montage.1P_AM_DGR_CoolOff_Montage") },
            { TEXT("Blessing"),  TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_Blessing_Montage.1P_AM_DGR_Blessing_Montage") },
            { TEXT("Bell"),      TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_Bell_Montage.1P_AM_DGR_Bell_Montage") },
            { TEXT("CoinFlip"),  TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_CoinFlip_Montage.1P_AM_DGR_CoinFlip_Montage") },
            { TEXT("PukeyKiss"), TEXT("/Game/DGR_Mod/Animations/FP/1P_AM_DGR_PukeyKiss_Montage.1P_AM_DGR_PukeyKiss_Montage") }
        });

        FillPathMap(TEXT("TPGesturePaths"), {
            { TEXT("GrabMug"),   TEXT("/Game/CharacterStructure/Gear_Drink/TP/3P_Drink_GrabMug_A_Montage.3P_Drink_GrabMug_A_Montage") },
            { TEXT("Cheers"),    TEXT("/Game/CharacterStructure/Gear_Drink/TP/3P_Drink_Cheers_A_Montage.3P_Drink_Cheers_A_Montage") },
            { TEXT("Drinking"),  TEXT("/Game/CharacterStructure/Gear_Drink/TP/3P_Drink_Drinking_A_Montage.3P_Drink_Drinking_A_Montage") },
            { TEXT("ThrowMug"),  TEXT("/Game/CharacterStructure/Gear_Drink/TP/3P_Drink_ThrowMug_A_Montage.3P_Drink_ThrowMug_A_Montage") },
            { TEXT("Check"),     TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_Check_Montage.3P_AM_DGR_Check_Montage") },
            { TEXT("CoolOff"),   TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_CoolOff_Montage.3P_AM_DGR_CoolOff_Montage") },
            { TEXT("Blessing"),  TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_Blessing_Montage.3P_AM_DGR_Blessing_Montage") },
            { TEXT("Bell"),      TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_Bell_Montage.3P_AM_DGR_Bell_Montage") },
            { TEXT("CoinFlip"),  TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_CoinFlip_Montage.3P_AM_DGR_CoinFlip_Montage") },
            { TEXT("PukeyKiss"), TEXT("/Game/DGR_Mod/Animations/TP/3P_AM_DGR_PukeyKiss_Montage.3P_AM_DGR_PukeyKiss_Montage") }
        });
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRSeatHands
