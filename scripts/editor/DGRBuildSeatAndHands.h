#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildCardFan.h"
#include "DGRBuildSession5Stubs.h"
#include "k2/DGRK2SeatHooks.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CommunicationComponent.h"
#include "DrinkEffectComponent.h"
#include "DrinkableItem.h"
#include "ECharacterCameraMode.h"
#include "ECharacterState.h"
#include "EShoutType.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "FirstPersonSkeletalMeshComponent.h"
#include "FirstPersonStaticMeshComponent.h"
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
inline UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr) {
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
    UAnimSequence* DrinkSeq = DGRBP::RequireAsset<UAnimSequence>(TEXT("/Game/DGR_Mod/Animations/ShotGlass/ANIM_DGR_ShotGlass_Drink.ANIM_DGR_ShotGlass_Drink"), OutErr);
    if (!DrinkSeq) {
        OutErr = TEXT("Failed to load ANIM_DGR_ShotGlass_Drink");
        return nullptr;
    }

    USCS_Node* RootNode = BP->SimpleConstructionScript->CreateNode(USceneComponent::StaticClass(), TEXT("Root"));
    BP->SimpleConstructionScript->AddNode(RootNode);

    USCS_Node* FPNode = BP->SimpleConstructionScript->CreateNode(UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("FPShotMesh"));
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

    // Second shot glass for Left Hand ("Two Hands" / Double-Fist)
    USCS_Node* FPLNode = BP->SimpleConstructionScript->CreateNode(UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("FPShotMeshL"));
    if (USkeletalMeshComponent* FPCompL = Cast<USkeletalMeshComponent>(FPLNode->ComponentTemplate)) {
        FPCompL->SetSkeletalMesh(ShotMesh);
        FPCompL->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FPCompL->SetGenerateOverlapEvents(false);
        FPCompL->SetSimulatePhysics(false);
        FPCompL->SetOnlyOwnerSee(true);
        FPCompL->SetOwnerNoSee(false);
        FPCompL->SetVisibility(false, true);
    }
    RootNode->AddChildNode(FPLNode);

    USCS_Node* TPLNode = BP->SimpleConstructionScript->CreateNode(USkeletalMeshComponent::StaticClass(), TEXT("TPShotMeshL"));
    if (USkeletalMeshComponent* TPCompL = Cast<USkeletalMeshComponent>(TPLNode->ComponentTemplate)) {
        TPCompL->SetSkeletalMesh(ShotMesh);
        TPCompL->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TPCompL->SetGenerateOverlapEvents(false);
        TPCompL->SetSimulatePhysics(false);
        TPCompL->SetOnlyOwnerSee(false);
        TPCompL->SetOwnerNoSee(true);
        TPCompL->SetVisibility(false, true);
    }
    RootNode->AddChildNode(TPLNode);

    // 3D Trick Props on Dwarf_HandR_AttachSocket (FP uses UFirstPersonStaticMeshComponent so it shares DRG FPFOV & SDPG_Foreground with FPMesh)
    USCS_Node* FPPropNode = BP->SimpleConstructionScript->CreateNode(UFirstPersonStaticMeshComponent::StaticClass(), TEXT("FPPropMesh"));
    if (UStaticMeshComponent* FPP = Cast<UStaticMeshComponent>(FPPropNode->ComponentTemplate)) {
        FPP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FPP->SetGenerateOverlapEvents(false);
        FPP->SetSimulatePhysics(false);
        FPP->SetCastShadow(false);
        FPP->bCastDynamicShadow = false;
        FPP->SetOnlyOwnerSee(true);
        FPP->SetOwnerNoSee(false);
        FPP->SetVisibility(false, true);
    }
    RootNode->AddChildNode(FPPropNode);

    USCS_Node* TPPropNode = BP->SimpleConstructionScript->CreateNode(UStaticMeshComponent::StaticClass(), TEXT("TPPropMesh"));
    if (UStaticMeshComponent* TPP = Cast<UStaticMeshComponent>(TPPropNode->ComponentTemplate)) {
        TPP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TPP->SetGenerateOverlapEvents(false);
        TPP->SetSimulatePhysics(false);
        TPP->SetOnlyOwnerSee(false);
        TPP->SetOwnerNoSee(true);
        TPP->SetVisibility(false, true);
    }
    RootNode->AddChildNode(TPPropNode);

    // 1P & 3P Left-Hand 3D Card Fan attached physically to Dwarf_ArmLHand (real depth test, visible to all dwarfs in 3P)
    if (!DGRCardFan::AddHandCardFanSCS(BP, RootNode, OutErr)) {
        return nullptr;
    }

    DGRBP::AddVariable(BP, TEXT("AttachedCharacter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()),
                       TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("bShotGlassVisible"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("bLeftShotVisible"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),
                       TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("SocketName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name),
                       TEXT("Dwarf_HandR_AttachSocket"));
    DGRBP::AddVariable(BP, TEXT("SocketNameL"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name),
                       TEXT("Dwarf_HandL_AttachSocket"));

    // Function: SyncAttachmentAndVisibility() — attaches R+L shot glasses & prop slots to FPMesh / 3P Mesh
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncAttachmentAndVisibility"), Entry);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("AttachedCharacter"), 160, 140);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), ValChar->FindPin(TEXT("Object")));

        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        // True branch: attach FPShotMesh/TPShotMesh/FPPropMesh/TPPropMesh -> R socket, FPShotMeshL/TPShotMeshL -> L socket
        UK2Node_VariableGet* GetFP = DGRBP::AddVarGet(G, TEXT("FPShotMesh"), 780, -200);
        UK2Node_VariableGet* GetTP = DGRBP::AddVarGet(G, TEXT("TPShotMesh"), 780, -140);
        UK2Node_VariableGet* GetFPL = DGRBP::AddVarGet(G, TEXT("FPShotMeshL"), 780, -80);
        UK2Node_VariableGet* GetTPL = DGRBP::AddVarGet(G, TEXT("TPShotMeshL"), 780, -20);
        UK2Node_VariableGet* GetFPP = DGRBP::AddVarGet(G, TEXT("FPPropMesh"), 780, 40);
        UK2Node_VariableGet* GetTPP = DGRBP::AddVarGet(G, TEXT("TPPropMesh"), 780, 100);
        UK2Node_VariableGet* GetSock = DGRBP::AddVarGet(G, TEXT("SocketName"), 780, 260);
        UK2Node_VariableGet* GetSockL = DGRBP::AddVarGet(G, TEXT("SocketNameL"), 780, 320);
        UK2Node_VariableGet* GetVis = DGRBP::AddVarGet(G, TEXT("bShotGlassVisible"), 780, 380);
        UK2Node_VariableGet* GetVisL = DGRBP::AddVarGet(G, TEXT("bLeftShotVisible"), 780, 440);

        UK2Node_CallFunction* GetFPMesh = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 820, 160);
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), GetFPMesh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetTPMesh = DGRBP::AddVarGet(G, TEXT("Mesh"), 820, 210, ACharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("AttachedCharacter")), GetTPMesh->FindPin(UEdGraphSchema_K2::PN_Self));

        auto WireAtt = [&](UEdGraphPin* CompPin, UEdGraphPin* ParentPin, UEdGraphPin* SockPin, int32 AX, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) -> UEdGraphNode* {
            UK2Node_CallFunction* Att = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), AX, -60);
            DGRBP::Connect(CompPin, Att->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ParentPin, Att->FindPin(TEXT("Parent")));
            if (SockPin) DGRBP::Connect(SockPin, Att->FindPin(TEXT("SocketName")));
            Att->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
            Att->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
            Att->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("SnapToTarget");
            Att->FindPin(TEXT("bWeldSimulatedBodies"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Prev, Att, PrevPin);
            return Att;
        };
        auto WireShotXform = [&](UEdGraphPin* CompPin, int32 AX, UEdGraphNode* Prev) -> UEdGraphNode* {
            UK2Node_CallFunction* XF = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), AX, -60);
            DGRBP::Connect(CompPin, XF->FindPin(UEdGraphSchema_K2::PN_Self));
            XF->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,-6.2");
            XF->FindPin(TEXT("NewRotation"))->DefaultValue = TEXT("0.0,0.0,180.0");
            XF->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
            XF->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
            DGRBP::Exec(Prev, XF);
            UK2Node_CallFunction* SC = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), AX + 300, -60);
            DGRBP::Connect(CompPin, SC->FindPin(UEdGraphSchema_K2::PN_Self));
            // v0.24: Scale 0.95 matches Blender HoldShot/Cheer/Drink/Both animations 1:1
            SC->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("0.95,0.95,0.95");
            DGRBP::Exec(XF, SC);
            return SC;
        };
        auto WireVisPin = [&](UEdGraphPin* CompPin, UEdGraphPin* VisPin, const TCHAR* VisLit, int32 AX, int32 AY, UEdGraphNode* Prev) -> UEdGraphNode* {
            UK2Node_CallFunction* SV = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), AX, AY);
            DGRBP::Connect(CompPin, SV->FindPin(UEdGraphSchema_K2::PN_Self));
            if (VisPin) DGRBP::Connect(VisPin, SV->FindPin(TEXT("bNewVisibility")));
            else SV->FindPin(TEXT("bNewVisibility"))->DefaultValue = VisLit;
            SV->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
            DGRBP::Exec(Prev, SV);
            return SV;
        };

        UEdGraphNode* Cur = BrChar;
        Cur = WireAtt(GetFP->FindPin(TEXT("FPShotMesh")), GetFPMesh->GetReturnValuePin(), GetSock->FindPin(TEXT("SocketName")), 1120, Cur, UEdGraphSchema_K2::PN_Then);
        Cur = WireAtt(GetTP->FindPin(TEXT("TPShotMesh")), GetTPMesh->FindPin(TEXT("Mesh")), GetSock->FindPin(TEXT("SocketName")), 1420, Cur);
        Cur = WireAtt(GetFPL->FindPin(TEXT("FPShotMeshL")), GetFPMesh->GetReturnValuePin(), GetSockL->FindPin(TEXT("SocketNameL")), 1720, Cur);
        Cur = WireAtt(GetTPL->FindPin(TEXT("TPShotMeshL")), GetTPMesh->FindPin(TEXT("Mesh")), GetSockL->FindPin(TEXT("SocketNameL")), 2020, Cur);
        Cur = WireAtt(GetFPP->FindPin(TEXT("FPPropMesh")), GetFPMesh->GetReturnValuePin(), GetSock->FindPin(TEXT("SocketName")), 2320, Cur);
        Cur = WireAtt(GetTPP->FindPin(TEXT("TPPropMesh")), GetTPMesh->FindPin(TEXT("Mesh")), GetSock->FindPin(TEXT("SocketName")), 2620, Cur);
        Cur = WireShotXform(GetFP->FindPin(TEXT("FPShotMesh")), 2920, Cur);
        Cur = WireShotXform(GetTP->FindPin(TEXT("TPShotMesh")), 3520, Cur);
        Cur = WireShotXform(GetFPL->FindPin(TEXT("FPShotMeshL")), 4120, Cur);
        Cur = WireShotXform(GetTPL->FindPin(TEXT("TPShotMeshL")), 4720, Cur);
        Cur = WireVisPin(GetFP->FindPin(TEXT("FPShotMesh")), GetVis->FindPin(TEXT("bShotGlassVisible")), nullptr, 5320, -60, Cur);
        Cur = WireVisPin(GetTP->FindPin(TEXT("TPShotMesh")), GetVis->FindPin(TEXT("bShotGlassVisible")), nullptr, 5600, -60, Cur);
        Cur = WireVisPin(GetFPL->FindPin(TEXT("FPShotMeshL")), GetVisL->FindPin(TEXT("bLeftShotVisible")), nullptr, 5880, -60, Cur);
        Cur = WireVisPin(GetTPL->FindPin(TEXT("TPShotMeshL")), GetVisL->FindPin(TEXT("bLeftShotVisible")), nullptr, 6160, -60, Cur);

        // False branch: detach all back to Root and hide
        UK2Node_VariableGet* GetRoot = DGRBP::AddVarGet(G, TEXT("Root"), 820, 520);
        UEdGraphNode* FCur = WireAtt(GetFP->FindPin(TEXT("FPShotMesh")), GetRoot->FindPin(TEXT("Root")), nullptr, 1120, BrChar, UEdGraphSchema_K2::PN_Else);
        FCur = WireAtt(GetTP->FindPin(TEXT("TPShotMesh")), GetRoot->FindPin(TEXT("Root")), nullptr, 1420, FCur);
        FCur = WireAtt(GetFPL->FindPin(TEXT("FPShotMeshL")), GetRoot->FindPin(TEXT("Root")), nullptr, 1720, FCur);
        FCur = WireAtt(GetTPL->FindPin(TEXT("TPShotMeshL")), GetRoot->FindPin(TEXT("Root")), nullptr, 2020, FCur);
        FCur = WireAtt(GetFPP->FindPin(TEXT("FPPropMesh")), GetRoot->FindPin(TEXT("Root")), nullptr, 2320, FCur);
        FCur = WireAtt(GetTPP->FindPin(TEXT("TPPropMesh")), GetRoot->FindPin(TEXT("Root")), nullptr, 2620, FCur);
        FCur = WireVisPin(GetFP->FindPin(TEXT("FPShotMesh")), nullptr, TEXT("false"), 2920, 420, FCur);
        FCur = WireVisPin(GetTP->FindPin(TEXT("TPShotMesh")), nullptr, TEXT("false"), 3200, 420, FCur);
        FCur = WireVisPin(GetFPL->FindPin(TEXT("FPShotMeshL")), nullptr, TEXT("false"), 3480, 420, FCur);
        FCur = WireVisPin(GetTPL->FindPin(TEXT("TPShotMeshL")), nullptr, TEXT("false"), 3760, 420, FCur);
        FCur = WireVisPin(GetFPP->FindPin(TEXT("FPPropMesh")), nullptr, TEXT("false"), 4040, 420, FCur);
        FCur = WireVisPin(GetTPP->FindPin(TEXT("TPPropMesh")), nullptr, TEXT("false"), 4320, 420, FCur);

        // Attach/detach 1P & 3P left-hand 3D card fan to Dwarf_ArmLHand
        DGRCardFan::WireHandCardFanAttach(
            G,
            GetFPMesh->GetReturnValuePin(),
            GetTPMesh->FindPin(TEXT("Mesh")),
            GetRoot->FindPin(TEXT("Root")),
            Cur, FCur, 6460);
    }

    // Wire OnRep_AttachedCharacter, OnRep_bShotGlassVisible & OnRep_bLeftShotVisible -> SyncAttachmentAndVisibility
    for (const TCHAR* RepFn : { TEXT("OnRep_AttachedCharacter"), TEXT("OnRep_bShotGlassVisible"), TEXT("OnRep_bLeftShotVisible") }) {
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

        UK2Node_VariableSet* SetVisL = DGRBP::AddVarSet(G, TEXT("bLeftShotVisible"), 1020, 0);
        SetVisL->FindPin(TEXT("bLeftShotVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetVis, SetVisL);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncAttachmentAndVisibility"), 1260, 0);
        DGRBP::Exec(SetVisL, CallSync);
    }

    // Function: ResetLiquidFull() — snaps shot glass liquid back to full (frame 0 of ANIM_DGR_ShotGlass_Drink)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResetLiquidFull"), Entry);
        UEdGraphNode* Prev = Entry;
        int32 RX = 200;
        for (const TCHAR* MeshVar : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
            UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, MeshVar, RX, 140);
            UK2Node_CallFunction* PlayA = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("PlayAnimation"), RX + 180, 0);
            DGRBP::Connect(GetM->FindPin(MeshVar), PlayA->FindPin(UEdGraphSchema_K2::PN_Self));
            PlayA->FindPin(TEXT("NewAnimToPlay"))->DefaultObject = DrinkSeq;
            PlayA->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* SetPos = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("SetPosition"), RX + 460, 0);
            DGRBP::Connect(GetM->FindPin(MeshVar), SetPos->FindPin(UEdGraphSchema_K2::PN_Self));
            SetPos->FindPin(TEXT("InPos"))->DefaultValue = TEXT("0.0");
            SetPos->FindPin(TEXT("bFireNotifies"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* StopA = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("Stop"), RX + 720, 0);
            DGRBP::Connect(GetM->FindPin(MeshVar), StopA->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(Prev, PlayA);
            DGRBP::Exec(PlayA, SetPos);
            DGRBP::Exec(SetPos, StopA);
            Prev = StopA;
            RX += 940;
        }
    }

    // Function: PlayDrinkLiquidAnim(PlayRate: float) — drains liquid smoothly while dwarf drinks (R & L)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PlayDrinkLiquidAnim"), Entry);
        UEdGraphPin* InRate = Entry->CreateUserDefinedPin(
            TEXT("PlayRate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphNode* Prev = Entry;
        int32 PX = 200;
        for (const TCHAR* MeshVar : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
            UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, MeshVar, PX, 140);
            UK2Node_CallFunction* PlayA = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("PlayAnimation"), PX + 180, 0);
            DGRBP::Connect(GetM->FindPin(MeshVar), PlayA->FindPin(UEdGraphSchema_K2::PN_Self));
            PlayA->FindPin(TEXT("NewAnimToPlay"))->DefaultObject = DrinkSeq;
            PlayA->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* SetRate = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("SetPlayRate"), PX + 460, 0);
            DGRBP::Connect(GetM->FindPin(MeshVar), SetRate->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(InRate, SetRate->FindPin(TEXT("Rate")));
            DGRBP::Exec(Prev, PlayA);
            DGRBP::Exec(PlayA, SetRate);
            Prev = SetRate;
            PX += 740;
        }
    }

    // Function: SetShotHandsVisible(bRightVisible: bool, bLeftVisible: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetShotHandsVisible"), Entry);
        UEdGraphPin* InR = Entry->CreateUserDefinedPin(
            TEXT("bRightVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InL = Entry->CreateUserDefinedPin(
            TEXT("bLeftVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableSet* SetR = DGRBP::AddVarSet(G, TEXT("bShotGlassVisible"), 260, 0);
        DGRBP::Connect(InR, SetR->FindPin(TEXT("bShotGlassVisible")));
        DGRBP::Exec(Entry, SetR);

        UK2Node_VariableSet* SetL = DGRBP::AddVarSet(G, TEXT("bLeftShotVisible"), 520, 0);
        DGRBP::Connect(InL, SetL->FindPin(TEXT("bLeftShotVisible")));
        DGRBP::Exec(SetR, SetL);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncAttachmentAndVisibility"), 780, 0);
        DGRBP::Exec(SetL, CallSync);

        UK2Node_CallFunction* AnyShow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 960, 140);
        DGRBP::Connect(InR, AnyShow->FindPin(TEXT("A")));
        DGRBP::Connect(InL, AnyShow->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 1080, 0);
        DGRBP::Exec(CallSync, BrShow);
        DGRBP::Connect(AnyShow->GetReturnValuePin(), BrShow->GetConditionPin());
        UK2Node_CallFunction* ResetLiq = DGRBP::AddSelfCall(G, TEXT("ResetLiquidFull"), 1320, -40);
        DGRBP::Exec(BrShow, ResetLiq, UEdGraphSchema_K2::PN_Then);
    }

    // Function: SetShotVisible(bVisible: bool) — wrapper for right-hand shot glass
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetShotVisible"), Entry);
        UEdGraphPin* InVis = Entry->CreateUserDefinedPin(
            TEXT("bVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UK2Node_CallFunction* CallSH = DGRBP::AddSelfCall(G, TEXT("SetShotHandsVisible"), 300, 0);
        DGRBP::Connect(InVis, CallSH->FindPin(TEXT("bRightVisible")));
        CallSH->FindPin(TEXT("bLeftVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, CallSH);
    }

    // Function: ShowTrickProp(PropId: FName) — displays v0.24 3D trick prop on Dwarf_HandR_AttachSocket (or hides both)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ShowTrickProp"), Entry);
        UEdGraphPin* InProp = Entry->CreateUserDefinedPin(
            TEXT("PropId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_VariableGet* GetFPP = DGRBP::AddVarGet(G, TEXT("FPPropMesh"), 120, 220);
        UK2Node_VariableGet* GetTPP = DGRBP::AddVarGet(G, TEXT("TPPropMesh"), 120, 280);

        struct FPropSpec { const TCHAR* Key; const TCHAR* MeshPath; const TCHAR* ScaleStr; };
        const TArray<FPropSpec> Props = {
            { TEXT("Check"),        TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Lighter.SM_DGR_Prop_Lighter"), TEXT("1.6,1.6,1.6") },
            { TEXT("CoolOff"),      TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Icepick.SM_DGR_Prop_Icepick"), TEXT("1.0,1.0,1.0") },
            { TEXT("Bell"),         TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Bell.SM_DGR_Prop_Bell"),       TEXT("1.0,1.0,1.0") },
            { TEXT("Breakthrough"), TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Hammer.SM_DGR_Prop_Hammer"),   TEXT("1.0,1.0,1.0") },
            { TEXT("Doping"),       TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Syringe.SM_DGR_Prop_Syringe"), TEXT("1.0,1.0,1.0") },
            { TEXT("CoinFlip"),     TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"),                       TEXT("0.55,0.55,0.55") },
            { TEXT("ResetShot"),    TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Pistol.SM_DGR_Prop_Pistol"),   TEXT("1.0,1.0,1.0") },
        };

        UEdGraphNode* Prev = Entry;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < Props.Num(); ++i) {
            const int32 PY = i * 260;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 240, PY + 100);
            DGRBP::Connect(InProp, Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = Props[i].Key;
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 420, PY);
            DGRBP::Exec(Prev, Br, PrevPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_CallFunction* MkS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 600, PY + 110);
            MkS->FindPin(TEXT("PathString"))->DefaultValue = Props[i].MeshPath;
            UK2Node_CallFunction* CvS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 820, PY + 110);
            DGRBP::Connect(MkS->GetReturnValuePin(), CvS->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* Ld = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 1060, PY);
            DGRBP::Connect(CvS->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
            DGRBP::Exec(Br, Ld, UEdGraphSchema_K2::PN_Then);
            UK2Node_DynamicCast* CastSM = DGRBP::AddCast(G, UStaticMesh::StaticClass(), 1320, PY);
            DGRBP::Connect(Ld->GetReturnValuePin(), CastSM->GetCastSourcePin());
            DGRBP::Exec(Ld, CastSM);

            UK2Node_CallFunction* SetFP = DGRBP::AddCall(G, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), 1580, PY);
            DGRBP::Connect(GetFPP->FindPin(TEXT("FPPropMesh")), SetFP->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSM->GetCastResultPin(), SetFP->FindPin(TEXT("NewMesh")));
            DGRBP::Exec(CastSM, SetFP);
            UK2Node_CallFunction* SetTP = DGRBP::AddCall(G, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), 1840, PY);
            DGRBP::Connect(GetTPP->FindPin(TEXT("TPPropMesh")), SetTP->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSM->GetCastResultPin(), SetTP->FindPin(TEXT("NewMesh")));
            DGRBP::Exec(SetFP, SetTP);
            UK2Node_CallFunction* XFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 1970, PY);
            DGRBP::Connect(GetFPP->FindPin(TEXT("FPPropMesh")), XFP->FindPin(UEdGraphSchema_K2::PN_Self));
            XFP->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,0.0");
            XFP->FindPin(TEXT("NewRotation"))->DefaultValue = TEXT("0.0,0.0,0.0");
            XFP->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
            XFP->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetTP, XFP);
            UK2Node_CallFunction* XTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 2040, PY);
            DGRBP::Connect(GetTPP->FindPin(TEXT("TPPropMesh")), XTP->FindPin(UEdGraphSchema_K2::PN_Self));
            XTP->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,0.0");
            XTP->FindPin(TEXT("NewRotation"))->DefaultValue = TEXT("0.0,0.0,0.0");
            XTP->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
            XTP->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
            DGRBP::Exec(XFP, XTP);
            UK2Node_CallFunction* ScFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 2160, PY);
            DGRBP::Connect(GetFPP->FindPin(TEXT("FPPropMesh")), ScFP->FindPin(UEdGraphSchema_K2::PN_Self));
            ScFP->FindPin(TEXT("NewScale3D"))->DefaultValue = Props[i].ScaleStr;
            DGRBP::Exec(XTP, ScFP);
            UK2Node_CallFunction* ScTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 2360, PY);
            DGRBP::Connect(GetTPP->FindPin(TEXT("TPPropMesh")), ScTP->FindPin(UEdGraphSchema_K2::PN_Self));
            ScTP->FindPin(TEXT("NewScale3D"))->DefaultValue = Props[i].ScaleStr;
            DGRBP::Exec(ScFP, ScTP);
            UK2Node_CallFunction* VFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2620, PY);
            DGRBP::Connect(GetFPP->FindPin(TEXT("FPPropMesh")), VFP->FindPin(UEdGraphSchema_K2::PN_Self));
            VFP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("true");
            DGRBP::Exec(ScTP, VFP);
            UK2Node_CallFunction* VTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2880, PY);
            DGRBP::Connect(GetTPP->FindPin(TEXT("TPPropMesh")), VTP->FindPin(UEdGraphSchema_K2::PN_Self));
            VTP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("true");
            DGRBP::Exec(VFP, VTP);

            Prev = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
        }
        // Else: hide both prop meshes
        const int32 HY = Props.Num() * 260;
        UK2Node_CallFunction* HFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 640, HY);
        DGRBP::Connect(GetFPP->FindPin(TEXT("FPPropMesh")), HFP->FindPin(UEdGraphSchema_K2::PN_Self));
        HFP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Prev, HFP, PrevPin);
        UK2Node_CallFunction* HTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 920, HY);
        DGRBP::Connect(GetTPP->FindPin(TEXT("TPPropMesh")), HTP->FindPin(UEdGraphSchema_K2::PN_Self));
        HTP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        DGRBP::Exec(HFP, HTP);
    }

    // Hand card fan functions (RefreshHandCards, UpdateCardFanHighlights, SetCardDiscardMask, TriggerCardLaunch, SetCardFanForceHidden)
    if (!DGRCardFan::AddHandCardFanFunctions(BP, LocBP, OutErr)) {
        return nullptr;
    }

    // EventGraph: ReceiveBeginPlay -> SyncAttachmentAndVisibility (Late Join safety) + ReceiveTick -> Hand Card Fan animation
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
        if (!EG) return nullptr;
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncAttachmentAndVisibility"), 280, 0);
        DGRBP::Exec(BeginPlay, CallSync);
        if (!DGRCardFan::WireHandCardFanTick(EG, 420, OutErr)) {
            return nullptr;
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->SetReplicatingMovement(false);
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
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
    DGRBP::AddVariable(BP, TEXT("DrinkingPlayRate"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("CheersPlayRate"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("bLastCheerWasBoth"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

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
    UK2Node_CustomEvent* EvFastDrink = DGRBP::AddCustomEvent(EG, TEXT("TriggerLocalFastDrinkStep"), 0, 0, 1400);
    UK2Node_CustomEvent* EvHideShot = DGRBP::AddCustomEvent(EG, TEXT("HideShotGlassAfterDrink"), 0, 0, 1680);
    UK2Node_CustomEvent* EvHideProp = DGRBP::AddCustomEvent(EG, TEXT("HideTrickPropAfterAnim"), 0, 0, 1960);
    UK2Node_CustomEvent* EvChoiceHand = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_SetChoiceHandState"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 2240);
    UEdGraphPin* ChoiceGestPin = EvChoiceHand->CreateUserDefinedPin(
        TEXT("ChoiceGestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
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

    // --- Function: PlayGestureMontagesLocal(GestureId: FName) ---
    // Plays paired 1P/3P montages with fast shot play-rates (Drinking=2.4x, Cheers=1.8x) and liquid drain
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PlayGestureMontagesLocal"), Entry);
        UEdGraphPin* InGest = Entry->CreateUserDefinedPin(
            TEXT("GestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 160, 160);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 340, 160);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(Entry, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        // Compute PlayRate (1.0 for all v0.24 animations, authored 1:1 with DGR 24fps timings)
        UK2Node_CallFunction* IsDrk1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 680, 240);
        DGRBP::Connect(InGest, IsDrk1->FindPin(TEXT("A")));
        IsDrk1->FindPin(TEXT("B"))->DefaultValue = TEXT("Drinking");
        UK2Node_CallFunction* IsDrkB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 680, 310);
        DGRBP::Connect(InGest, IsDrkB->FindPin(TEXT("A")));
        IsDrkB->FindPin(TEXT("B"))->DefaultValue = TEXT("Drinking_Both");
        UK2Node_CallFunction* IsDrk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 860, 270);
        DGRBP::Connect(IsDrk1->GetReturnValuePin(), IsDrk->FindPin(TEXT("A")));
        DGRBP::Connect(IsDrkB->GetReturnValuePin(), IsDrk->FindPin(TEXT("B")));

        UK2Node_CallFunction* RateFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1040, 270);
        DGRBP::Connect(IsDrk->GetReturnValuePin(), RateFinal->FindPin(TEXT("bPickA")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DrinkingPlayRate"), 880, 420)->FindPin(TEXT("DrinkingPlayRate")), RateFinal->FindPin(TEXT("A")));
        RateFinal->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");

        // If (Drinking || Drinking_Both) && IsValid(ShotGlassItem) -> PlayDrinkLiquidAnim(1.35)
        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(G, TEXT("ShotGlassItem"), 680, 140);
        UK2Node_CallFunction* ValShot = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 860, 140);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), ValShot->FindPin(TEXT("Object")));
        UK2Node_CallFunction* DoLiq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1020, 140);
        DGRBP::Connect(IsDrk->GetReturnValuePin(), DoLiq->FindPin(TEXT("A")));
        DGRBP::Connect(ValShot->GetReturnValuePin(), DoLiq->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLiq = DGRBP::AddBranch(G, 1180, 0);
        DGRBP::Exec(BrChar, BrLiq, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(DoLiq->GetReturnValuePin(), BrLiq->GetConditionPin());
        UK2Node_CallFunction* CallLiq = DGRBP::AddCall(G, ShotGlassClass, TEXT("PlayDrinkLiquidAnim"), 1420, -60);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), CallLiq->FindPin(UEdGraphSchema_K2::PN_Self));
        CallLiq->FindPin(TEXT("PlayRate"))->DefaultValue = TEXT("1.35");
        DGRBP::Exec(BrLiq, CallLiq, UEdGraphSchema_K2::PN_Then);

        // 1P montage lookup & play
        UK2Node_VariableGet* GetFPMap = DGRBP::AddVarGet(G, TEXT("FPGesturePaths"), 1680, 160);
        UK2Node_CallFunction* FindFP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1880, 160);
        DGRBP::Connect(GetFPMap->FindPin(TEXT("FPGesturePaths")), FindFP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InGest, FindFP->FindPin(TEXT("Key")));
        UK2Node_IfThenElse* BrFPFound = DGRBP::AddBranch(G, 2120, 0);
        DGRBP::Exec(CallLiq, BrFPFound);
        DGRBP::Exec(BrLiq, BrFPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(FindFP->GetReturnValuePin(), BrFPFound->GetConditionPin());

        UK2Node_CallFunction* MakeFPSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2320, 140);
        DGRBP::Connect(FindFP->FindPin(TEXT("Value")), MakeFPSoft->FindPin(TEXT("PathString")));
        UK2Node_CallFunction* ConvFPSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2560, 140);
        DGRBP::Connect(MakeFPSoft->GetReturnValuePin(), ConvFPSoft->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 2820, -60);
        DGRBP::Connect(ConvFPSoft->GetReturnValuePin(), LoadFP->FindPin(TEXT("Asset")));
        DGRBP::Exec(BrFPFound, LoadFP, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastFPM = DGRBP::AddCast(G, UAnimMontage::StaticClass(), 3100, -60);
        DGRBP::Connect(LoadFP->GetReturnValuePin(), CastFPM->GetCastSourcePin());
        DGRBP::Exec(LoadFP, CastFPM);

        UK2Node_CallFunction* GetFPMesh = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 3300, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetFPMesh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPMesh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3440, 140);
        DGRBP::Connect(GetFPMesh->GetReturnValuePin(), ValFPMesh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPMesh = DGRBP::AddBranch(G, 3520, -60);
        DGRBP::Exec(CastFPM, BrFPMesh);
        DGRBP::Connect(ValFPMesh->GetReturnValuePin(), BrFPMesh->GetConditionPin());

        UK2Node_CallFunction* GetFPAnim = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 3680, 140);
        DGRBP::Connect(GetFPMesh->GetReturnValuePin(), GetFPAnim->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPAnim = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3840, 140);
        DGRBP::Connect(GetFPAnim->GetReturnValuePin(), ValFPAnim->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPAnim = DGRBP::AddBranch(G, 3980, -60);
        DGRBP::Exec(BrFPMesh, BrFPAnim, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValFPAnim->GetReturnValuePin(), BrFPAnim->GetConditionPin());

        UK2Node_CallFunction* IsFPPlay = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), 3980, 140);
        DGRBP::Connect(GetFPAnim->GetReturnValuePin(), IsFPPlay->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastFPM->GetCastResultPin(), IsFPPlay->FindPin(TEXT("Montage")));
        UK2Node_CallFunction* NotFPPlay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4100, 140);
        DGRBP::Connect(IsFPPlay->GetReturnValuePin(), NotFPPlay->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrFPNotSame = DGRBP::AddBranch(G, 4120, -60);
        DGRBP::Exec(BrFPAnim, BrFPNotSame, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NotFPPlay->GetReturnValuePin(), BrFPNotSame->GetConditionPin());

        UK2Node_CallFunction* PlayFP = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_Play"), 4320, -100);
        DGRBP::Connect(GetFPAnim->GetReturnValuePin(), PlayFP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastFPM->GetCastResultPin(), PlayFP->FindPin(TEXT("MontageToPlay")));
        DGRBP::Connect(RateFinal->GetReturnValuePin(), PlayFP->FindPin(TEXT("InPlayRate")));
        DGRBP::Exec(BrFPNotSame, PlayFP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetFPLen = DGRBP::AddVarSet(G, TEXT("LastFPMontageLength"), 4560, -100);
        DGRBP::Connect(PlayFP->GetReturnValuePin(), SetFPLen->FindPin(TEXT("LastFPMontageLength")));
        DGRBP::Exec(PlayFP, SetFPLen);

        // 3P montage lookup & play
        UK2Node_VariableGet* GetTPMap = DGRBP::AddVarGet(G, TEXT("TPGesturePaths"), 4720, 160);
        UK2Node_CallFunction* FindTP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 4940, 160);
        DGRBP::Connect(GetTPMap->FindPin(TEXT("TPGesturePaths")), FindTP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InGest, FindTP->FindPin(TEXT("Key")));
        UK2Node_IfThenElse* BrTPFound = DGRBP::AddBranch(G, 5180, 0);
        DGRBP::Exec(BrFPFound, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastFPM, BrTPFound, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrFPMesh, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFPAnim, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFPNotSame, BrTPFound, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetFPLen, BrTPFound);
        DGRBP::Connect(FindTP->GetReturnValuePin(), BrTPFound->GetConditionPin());

        UK2Node_CallFunction* MakeTPSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 5400, 140);
        DGRBP::Connect(FindTP->FindPin(TEXT("Value")), MakeTPSoft->FindPin(TEXT("PathString")));
        UK2Node_CallFunction* ConvTPSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 5640, 140);
        DGRBP::Connect(MakeTPSoft->GetReturnValuePin(), ConvTPSoft->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadTP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 5900, -60);
        DGRBP::Connect(ConvTPSoft->GetReturnValuePin(), LoadTP->FindPin(TEXT("Asset")));
        DGRBP::Exec(BrTPFound, LoadTP, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastTPM = DGRBP::AddCast(G, UAnimMontage::StaticClass(), 6180, -60);
        DGRBP::Connect(LoadTP->GetReturnValuePin(), CastTPM->GetCastSourcePin());
        DGRBP::Exec(LoadTP, CastTPM);

        UK2Node_VariableGet* GetTPMesh = DGRBP::AddVarGet(G, TEXT("Mesh"), 6380, 140, ACharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetTPMesh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPMesh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6520, 140);
        DGRBP::Connect(GetTPMesh->FindPin(TEXT("Mesh")), ValTPMesh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPMesh = DGRBP::AddBranch(G, 6600, -60);
        DGRBP::Exec(CastTPM, BrTPMesh);
        DGRBP::Connect(ValTPMesh->GetReturnValuePin(), BrTPMesh->GetConditionPin());

        UK2Node_CallFunction* GetTPAnim = DGRBP::AddCall(G, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 6740, 140);
        DGRBP::Connect(GetTPMesh->FindPin(TEXT("Mesh")), GetTPAnim->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPAnim = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6900, 140);
        DGRBP::Connect(GetTPAnim->GetReturnValuePin(), ValTPAnim->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPAnim = DGRBP::AddBranch(G, 7040, -60);
        DGRBP::Exec(BrTPMesh, BrTPAnim, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValTPAnim->GetReturnValuePin(), BrTPAnim->GetConditionPin());

        UK2Node_CallFunction* IsTPPlay = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), 7040, 140);
        DGRBP::Connect(GetTPAnim->GetReturnValuePin(), IsTPPlay->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastTPM->GetCastResultPin(), IsTPPlay->FindPin(TEXT("Montage")));
        UK2Node_CallFunction* NotTPPlay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 7160, 140);
        DGRBP::Connect(IsTPPlay->GetReturnValuePin(), NotTPPlay->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrTPNotSame = DGRBP::AddBranch(G, 7180, -60);
        DGRBP::Exec(BrTPAnim, BrTPNotSame, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NotTPPlay->GetReturnValuePin(), BrTPNotSame->GetConditionPin());

        UK2Node_CallFunction* PlayTP = DGRBP::AddCall(G, UAnimInstance::StaticClass(), TEXT("Montage_Play"), 7380, -100);
        DGRBP::Connect(GetTPAnim->GetReturnValuePin(), PlayTP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastTPM->GetCastResultPin(), PlayTP->FindPin(TEXT("MontageToPlay")));
        DGRBP::Connect(RateFinal->GetReturnValuePin(), PlayTP->FindPin(TEXT("InPlayRate")));
        DGRBP::Exec(BrTPNotSame, PlayTP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetTPLen = DGRBP::AddVarSet(G, TEXT("LastTPMontageLength"), 7540, -100);
        DGRBP::Connect(PlayTP->GetReturnValuePin(), SetTPLen->FindPin(TEXT("LastTPMontageLength")));
        DGRBP::Exec(PlayTP, SetTPLen);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // Body of Multicast_PlayDGRGesture(GestureId, bShowShotGlass)
    {
        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("SeatedCharacter"), 240, 940);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 940);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(EG, 640, 800);
        DGRBP::Exec(EvMulticastGesture, BrChar);
        DGRBP::Connect(ValChar->GetReturnValuePin(), BrChar->GetConditionPin());

        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(EG, TEXT("ShotGlassItem"), 860, 940);
        UK2Node_CallFunction* ValShot = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1040, 940);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), ValShot->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrShot = DGRBP::AddBranch(EG, 1220, 800);
        DGRBP::Exec(BrChar, BrShot, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValShot->GetReturnValuePin(), BrShot->GetConditionPin());

        // Set R/L shot glass visibility by gesture (HoldShot_L -> L, *_Both -> R+L, single -> bShowShotGlass)
        UK2Node_CallFunction* IsHL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 1240, 980);
        DGRBP::Connect(GestNamePin, IsHL->FindPin(TEXT("A"))); IsHL->FindPin(TEXT("B"))->DefaultValue = TEXT("HoldShot_L");
        UK2Node_CallFunction* IsHB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 1240, 1050);
        DGRBP::Connect(GestNamePin, IsHB->FindPin(TEXT("A"))); IsHB->FindPin(TEXT("B"))->DefaultValue = TEXT("HoldShot_Both");
        UK2Node_CallFunction* IsCB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 1240, 1120);
        DGRBP::Connect(GestNamePin, IsCB->FindPin(TEXT("A"))); IsCB->FindPin(TEXT("B"))->DefaultValue = TEXT("Cheers_Both");
        UK2Node_CallFunction* IsDB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 1240, 1190);
        DGRBP::Connect(GestNamePin, IsDB->FindPin(TEXT("A"))); IsDB->FindPin(TEXT("B"))->DefaultValue = TEXT("Drinking_Both");
        UK2Node_CallFunction* AnyBoth1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1420, 1080);
        DGRBP::Connect(IsHB->GetReturnValuePin(), AnyBoth1->FindPin(TEXT("A")));
        DGRBP::Connect(IsCB->GetReturnValuePin(), AnyBoth1->FindPin(TEXT("B")));
        UK2Node_CallFunction* AnyBoth = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1560, 1120);
        DGRBP::Connect(AnyBoth1->GetReturnValuePin(), AnyBoth->FindPin(TEXT("A")));
        DGRBP::Connect(IsDB->GetReturnValuePin(), AnyBoth->FindPin(TEXT("B")));

        UK2Node_CallFunction* ShowLeft = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1720, 1050);
        DGRBP::Connect(IsHL->GetReturnValuePin(), ShowLeft->FindPin(TEXT("A")));
        DGRBP::Connect(AnyBoth->GetReturnValuePin(), ShowLeft->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotHL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1420, 980);
        DGRBP::Connect(IsHL->GetReturnValuePin(), NotHL->FindPin(TEXT("A")));
        UK2Node_CallFunction* RightIfSingle = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1560, 980);
        DGRBP::Connect(GestShowPin, RightIfSingle->FindPin(TEXT("A")));
        DGRBP::Connect(NotHL->GetReturnValuePin(), RightIfSingle->FindPin(TEXT("B")));
        UK2Node_CallFunction* ShowRight = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1720, 980);
        DGRBP::Connect(RightIfSingle->GetReturnValuePin(), ShowRight->FindPin(TEXT("A")));
        DGRBP::Connect(AnyBoth->GetReturnValuePin(), ShowRight->FindPin(TEXT("B")));

        UK2Node_CallFunction* CallShotVis = DGRBP::AddCall(EG, ShotGlassClass, TEXT("SetShotHandsVisible"), 1500, 760);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), CallShotVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ShowRight->GetReturnValuePin(), CallShotVis->FindPin(TEXT("bRightVisible")));
        DGRBP::Connect(ShowLeft->GetReturnValuePin(), CallShotVis->FindPin(TEXT("bLeftVisible")));
        DGRBP::Exec(BrShot, CallShotVis, UEdGraphSchema_K2::PN_Then);

        // Show 3D trick prop matching GestureId (hides for non-prop gestures)
        UK2Node_CallFunction* CallProp = DGRBP::AddCall(EG, ShotGlassClass, TEXT("ShowTrickProp"), 1780, 760);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotGlassItem")), CallProp->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GestNamePin, CallProp->FindPin(TEXT("PropId")));
        DGRBP::Exec(CallShotVis, CallProp);

        UK2Node_CallFunction* AnyShot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1880, 1020);
        DGRBP::Connect(ShowRight->GetReturnValuePin(), AnyShot->FindPin(TEXT("A")));
        DGRBP::Connect(ShowLeft->GetReturnValuePin(), AnyShot->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetHeld = DGRBP::AddVarSet(EG, TEXT("bShotGlassHeld"), 2040, 800);
        DGRBP::Connect(AnyShot->GetReturnValuePin(), SetHeld->FindPin(TEXT("bShotGlassHeld")));
        DGRBP::Exec(CallProp, SetHeld);
        DGRBP::Exec(BrShot, SetHeld, UEdGraphSchema_K2::PN_Else);

        // Save LastPlayedGestureName & increment GesturePlayCount
        UK2Node_CallFunction* NameToStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), 2240, 960);
        DGRBP::Connect(GestNamePin, NameToStr->FindPin(TEXT("InName")));
        UK2Node_VariableSet* SetLastG = DGRBP::AddVarSet(EG, TEXT("LastPlayedGestureName"), 2420, 800);
        DGRBP::Connect(NameToStr->GetReturnValuePin(), SetLastG->FindPin(TEXT("LastPlayedGestureName")));
        DGRBP::Exec(SetHeld, SetLastG);

        UK2Node_VariableGet* GetGC = DGRBP::AddVarGet(EG, TEXT("GesturePlayCount"), 2640, 940);
        UK2Node_CallFunction* IncGC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2820, 940);
        DGRBP::Connect(GetGC->FindPin(TEXT("GesturePlayCount")), IncGC->FindPin(TEXT("A")));
        IncGC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetGC = DGRBP::AddVarSet(EG, TEXT("GesturePlayCount"), 2740, 800);
        DGRBP::Connect(IncGC->GetReturnValuePin(), SetGC->FindPin(TEXT("GesturePlayCount")));
        DGRBP::Exec(SetLastG, SetGC);

        UK2Node_CallFunction* CallPlayM = DGRBP::AddSelfCall(EG, TEXT("PlayGestureMontagesLocal"), 3020, 800);
        DGRBP::Connect(GestNamePin, CallPlayM->FindPin(TEXT("GestureId")));
        DGRBP::Exec(SetGC, CallPlayM);

        // Auto-hide trick prop timer (CoinFlip hides at 0.75s launch; other props hide after 1.95s)
        UK2Node_CallFunction* IsCF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 3200, 1080);
        DGRBP::Connect(GestNamePin, IsCF->FindPin(TEXT("A"))); IsCF->FindPin(TEXT("B"))->DefaultValue = TEXT("CoinFlip");
        UK2Node_CallFunction* PropT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 3380, 1080);
        DGRBP::Connect(IsCF->GetReturnValuePin(), PropT->FindPin(TEXT("bPickA")));
        PropT->FindPin(TEXT("A"))->DefaultValue = TEXT("0.75");
        PropT->FindPin(TEXT("B"))->DefaultValue = TEXT("1.95");
        UK2Node_Self* SelfPH = DGRBP::SpawnNode<UK2Node_Self>(EG, 3260, 960); SelfPH->AllocateDefaultPins();
        UK2Node_CallFunction* TmrPH = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 3380, 800);
        DGRBP::Connect(SelfPH->FindPin(UEdGraphSchema_K2::PN_Self), TmrPH->FindPin(TEXT("Object")));
        TmrPH->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("HideTrickPropAfterAnim");
        DGRBP::Connect(PropT->GetReturnValuePin(), TmrPH->FindPin(TEXT("Time")));
        TmrPH->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallPlayM, TmrPH);

        // If (Cheers || Cheers_Both) && bShowShotGlass -> schedule Drink / Drink_Both after 1.00s
        UK2Node_CallFunction* IsChr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 3620, 940);
        DGRBP::Connect(GestNamePin, IsChr->FindPin(TEXT("A")));
        IsChr->FindPin(TEXT("B"))->DefaultValue = TEXT("Cheers");
        UK2Node_CallFunction* IsAnyChr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 3800, 980);
        DGRBP::Connect(IsChr->GetReturnValuePin(), IsAnyChr->FindPin(TEXT("A")));
        DGRBP::Connect(IsCB->GetReturnValuePin(), IsAnyChr->FindPin(TEXT("B")));
        UK2Node_CallFunction* ChainDrk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3960, 940);
        DGRBP::Connect(IsAnyChr->GetReturnValuePin(), ChainDrk->FindPin(TEXT("A")));
        DGRBP::Connect(GestShowPin, ChainDrk->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrChain = DGRBP::AddBranch(EG, 4120, 800);
        DGRBP::Exec(TmrPH, BrChain);
        DGRBP::Connect(ChainDrk->GetReturnValuePin(), BrChain->GetConditionPin());

        UK2Node_VariableSet* SetWasBoth = DGRBP::AddVarSet(EG, TEXT("bLastCheerWasBoth"), 4320, 760);
        DGRBP::Connect(IsCB->GetReturnValuePin(), SetWasBoth->FindPin(TEXT("bLastCheerWasBoth")));
        DGRBP::Exec(BrChain, SetWasBoth, UEdGraphSchema_K2::PN_Then);

        // Authentic DRG beer-salute voiceline (same Shout(EShoutType::Drink) as pressing V with a mug in hand!)
        UK2Node_CallFunction* IsLocChr = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("IsLocallyControlled"), 4340, 960);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), IsLocChr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrLocChr = DGRBP::AddBranch(EG, 4520, 760);
        DGRBP::Exec(SetWasBoth, BrLocChr);
        DGRBP::Connect(IsLocChr->GetReturnValuePin(), BrLocChr->GetConditionPin());

        UK2Node_CallFunction* GetComm = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"), 4680, 940);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetComm->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValComm = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4860, 940);
        DGRBP::Connect(GetComm->GetReturnValuePin(), ValComm->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrComm = DGRBP::AddBranch(EG, 4760, 680);
        DGRBP::Exec(BrLocChr, BrComm, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValComm->GetReturnValuePin(), BrComm->GetConditionPin());

        UK2Node_CallFunction* DoShout = DGRBP::AddCall(EG, UCommunicationComponent::StaticClass(), TEXT("Shout"), 4980, 640);
        DGRBP::Connect(GetComm->GetReturnValuePin(), DoShout->FindPin(UEdGraphSchema_K2::PN_Self));
        DoShout->FindPin(TEXT("NewShout"))->DefaultValue = TEXT("Drink");
        DGRBP::Exec(BrComm, DoShout, UEdGraphSchema_K2::PN_Then);

        UK2Node_Self* SelfDrk = DGRBP::SpawnNode<UK2Node_Self>(EG, 5140, 960);
        SelfDrk->AllocateDefaultPins();
        UK2Node_CallFunction* TmrDrk = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 5240, 760);
        DGRBP::Connect(SelfDrk->FindPin(UEdGraphSchema_K2::PN_Self), TmrDrk->FindPin(TEXT("Object")));
        TmrDrk->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TriggerLocalFastDrinkStep");
        TmrDrk->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.00");
        TmrDrk->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(DoShout, TmrDrk);
        DGRBP::Exec(BrComm, TmrDrk, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrLocChr, TmrDrk, UEdGraphSchema_K2::PN_Else);
    }

    // Body of TriggerLocalFastDrinkStep: Drink or Drink_Both (1.0x) + liquid drain -> hide glass after 1.47s
    {
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(EG, TEXT("bIsSeated"), 180, 1520);
        UK2Node_IfThenElse* BrS = DGRBP::AddBranch(EG, 340, 1400);
        DGRBP::Exec(EvFastDrink, BrS);
        DGRBP::Connect(GetSC->FindPin(TEXT("bIsSeated")), BrS->GetConditionPin());

        UK2Node_VariableGet* GetBoth = DGRBP::AddVarGet(EG, TEXT("bLastCheerWasBoth"), 340, 1560);
        UK2Node_CallFunction* SelDrkStr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 520, 1540);
        DGRBP::Connect(GetBoth->FindPin(TEXT("bLastCheerWasBoth")), SelDrkStr->FindPin(TEXT("bPickA")));
        SelDrkStr->FindPin(TEXT("A"))->DefaultValue = TEXT("Drinking_Both");
        SelDrkStr->FindPin(TEXT("B"))->DefaultValue = TEXT("Drinking");
        UK2Node_CallFunction* SelDrkNm = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 700, 1540);
        DGRBP::Connect(SelDrkStr->GetReturnValuePin(), SelDrkNm->FindPin(TEXT("InString")));

        UK2Node_VariableSet* SetLastD = DGRBP::AddVarSet(EG, TEXT("LastPlayedGestureName"), 540, 1400);
        DGRBP::Connect(SelDrkStr->GetReturnValuePin(), SetLastD->FindPin(TEXT("LastPlayedGestureName")));
        DGRBP::Exec(BrS, SetLastD, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallDrk = DGRBP::AddSelfCall(EG, TEXT("PlayGestureMontagesLocal"), 860, 1400);
        DGRBP::Connect(SelDrkNm->GetReturnValuePin(), CallDrk->FindPin(TEXT("GestureId")));
        DGRBP::Exec(SetLastD, CallDrk);

        UK2Node_Self* SelfH = DGRBP::SpawnNode<UK2Node_Self>(EG, 1080, 1540);
        SelfH->AllocateDefaultPins();
        UK2Node_CallFunction* TmrH = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1180, 1400);
        DGRBP::Connect(SelfH->FindPin(UEdGraphSchema_K2::PN_Self), TmrH->FindPin(TEXT("Object")));
        TmrH->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("HideShotGlassAfterDrink");
        TmrH->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.47");
        TmrH->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallDrk, TmrH);
    }

    // Body of HideShotGlassAfterDrink
    {
        UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, TEXT("ShotGlassItem"), 180, 1800);
        UK2Node_CallFunction* ValSG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 1800);
        DGRBP::Connect(GetSG->FindPin(TEXT("ShotGlassItem")), ValSG->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(EG, 540, 1680);
        DGRBP::Exec(EvHideShot, BrSG);
        DGRBP::Connect(ValSG->GetReturnValuePin(), BrSG->GetConditionPin());

        UK2Node_CallFunction* HideSG = DGRBP::AddCall(EG, ShotGlassClass, TEXT("SetShotHandsVisible"), 780, 1640);
        DGRBP::Connect(GetSG->FindPin(TEXT("ShotGlassItem")), HideSG->FindPin(UEdGraphSchema_K2::PN_Self));
        HideSG->FindPin(TEXT("bRightVisible"))->DefaultValue = TEXT("false");
        HideSG->FindPin(TEXT("bLeftVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrSG, HideSG, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ClrH = DGRBP::AddVarSet(EG, TEXT("bShotGlassHeld"), 1040, 1680);
        ClrH->FindPin(TEXT("bShotGlassHeld"))->DefaultValue = TEXT("false");
        DGRBP::Exec(HideSG, ClrH);
        DGRBP::Exec(BrSG, ClrH, UEdGraphSchema_K2::PN_Else);
    }

    // Add RestorePhase3HandAfterTrick & Multicast_PlayDwarfGesture before HideTrickPropAfterAnim calls it
    if (!DGRK2::AddSeatDwarfGestureAndRestoreHooks(BP, ShotGlassClass, OutErr)) return nullptr;

    // Body of HideTrickPropAfterAnim (also restores LeftHand_Cards / ChoiceIdle_RightOnly in Phase 3 — Bug #6)
    {
        UK2Node_VariableGet* GetSGP = DGRBP::AddVarGet(EG, TEXT("ShotGlassItem"), 180, 2060);
        UK2Node_CallFunction* ValSGP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 2060);
        DGRBP::Connect(GetSGP->FindPin(TEXT("ShotGlassItem")), ValSGP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSGP = DGRBP::AddBranch(EG, 540, 1960);
        DGRBP::Exec(EvHideProp, BrSGP);
        DGRBP::Connect(ValSGP->GetReturnValuePin(), BrSGP->GetConditionPin());
        UK2Node_CallFunction* HideP = DGRBP::AddCall(EG, ShotGlassClass, TEXT("ShowTrickProp"), 780, 1940);
        DGRBP::Connect(GetSGP->FindPin(TEXT("ShotGlassItem")), HideP->FindPin(UEdGraphSchema_K2::PN_Self));
        HideP->FindPin(TEXT("PropId"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* RestHand = DGRBP::AddSelfCall(EG, TEXT("RestorePhase3HandAfterTrick"), 1040, 1940);
        DGRBP::Exec(BrSGP, HideP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(HideP, RestHand);
    }

    // Body of Multicast_SetChoiceHandState(ChoiceGestureId: FName)
    {
        UK2Node_VariableGet* GetChC = DGRBP::AddVarGet(EG, TEXT("SeatedCharacter"), 180, 2360);
        UK2Node_CallFunction* ValChC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 2360);
        DGRBP::Connect(GetChC->FindPin(TEXT("SeatedCharacter")), ValChC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChC = DGRBP::AddBranch(EG, 540, 2240);
        DGRBP::Exec(EvChoiceHand, BrChC);
        DGRBP::Connect(ValChC->GetReturnValuePin(), BrChC->GetConditionPin());

        // Hide shot glasses & props before playing/stopping choice hands
        UK2Node_VariableGet* GetSGC = DGRBP::AddVarGet(EG, TEXT("ShotGlassItem"), 720, 2380);
        UK2Node_CallFunction* ValSGC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 900, 2380);
        DGRBP::Connect(GetSGC->FindPin(TEXT("ShotGlassItem")), ValSGC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSGC = DGRBP::AddBranch(EG, 1080, 2240);
        DGRBP::Exec(BrChC, BrSGC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSGC->GetReturnValuePin(), BrSGC->GetConditionPin());
        UK2Node_CallFunction* HideSHC = DGRBP::AddCall(EG, ShotGlassClass, TEXT("SetShotHandsVisible"), 1300, 2200);
        DGRBP::Connect(GetSGC->FindPin(TEXT("ShotGlassItem")), HideSHC->FindPin(UEdGraphSchema_K2::PN_Self));
        HideSHC->FindPin(TEXT("bRightVisible"))->DefaultValue = TEXT("false");
        HideSHC->FindPin(TEXT("bLeftVisible"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrSGC, HideSHC, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* HidePC = DGRBP::AddCall(EG, ShotGlassClass, TEXT("ShowTrickProp"), 1560, 2200);
        DGRBP::Connect(GetSGC->FindPin(TEXT("ShotGlassItem")), HidePC->FindPin(UEdGraphSchema_K2::PN_Self));
        HidePC->FindPin(TEXT("PropId"))->DefaultValue = TEXT("None");
        DGRBP::Exec(HideSHC, HidePC);

        // If ChoiceGestureId == "None" -> stop FP/TP montage; else play ChoiceGestureId
        UK2Node_CallFunction* IsNone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 1720, 2380);
        DGRBP::Connect(ChoiceGestPin, IsNone->FindPin(TEXT("A")));
        IsNone->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_IfThenElse* BrNone = DGRBP::AddBranch(EG, 1880, 2240);
        DGRBP::Exec(HidePC, BrNone);
        DGRBP::Exec(BrSGC, BrNone, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsNone->GetReturnValuePin(), BrNone->GetConditionPin());

        // True (None): stop FP & TP montages
        UK2Node_CallFunction* GetFPMc = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"), 2100, 2120);
        DGRBP::Connect(GetChC->FindPin(TEXT("SeatedCharacter")), GetFPMc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* GetFPAc = DGRBP::AddCall(EG, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 2320, 2120);
        DGRBP::Connect(GetFPMc->GetReturnValuePin(), GetFPAc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFPAc = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2520, 2120);
        DGRBP::Connect(GetFPAc->GetReturnValuePin(), ValFPAc->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFPAc = DGRBP::AddBranch(EG, 2660, 2060);
        DGRBP::Exec(BrNone, BrFPAc, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValFPAc->GetReturnValuePin(), BrFPAc->GetConditionPin());
        UK2Node_CallFunction* StopFPAc = DGRBP::AddCall(EG, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), 2880, 2060);
        DGRBP::Connect(GetFPAc->GetReturnValuePin(), StopFPAc->FindPin(UEdGraphSchema_K2::PN_Self));
        StopFPAc->FindPin(TEXT("InBlendOutTime"))->DefaultValue = TEXT("0.20");
        DGRBP::Exec(BrFPAc, StopFPAc, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetTPMc = DGRBP::AddVarGet(EG, TEXT("Mesh"), 2100, 2240, ACharacter::StaticClass());
        DGRBP::Connect(GetChC->FindPin(TEXT("SeatedCharacter")), GetTPMc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* GetTPAc = DGRBP::AddCall(EG, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"), 2320, 2240);
        DGRBP::Connect(GetTPMc->FindPin(TEXT("Mesh")), GetTPAc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTPAc = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2520, 2240);
        DGRBP::Connect(GetTPAc->GetReturnValuePin(), ValTPAc->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTPAc = DGRBP::AddBranch(EG, 3120, 2060);
        DGRBP::Exec(StopFPAc, BrTPAc);
        DGRBP::Exec(BrFPAc, BrTPAc, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValTPAc->GetReturnValuePin(), BrTPAc->GetConditionPin());
        UK2Node_CallFunction* StopTPAc = DGRBP::AddCall(EG, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), 3340, 2060);
        DGRBP::Connect(GetTPAc->GetReturnValuePin(), StopTPAc->FindPin(UEdGraphSchema_K2::PN_Self));
        StopTPAc->FindPin(TEXT("InBlendOutTime"))->DefaultValue = TEXT("0.20");
        DGRBP::Exec(BrTPAc, StopTPAc, UEdGraphSchema_K2::PN_Then);

        // False: play choice gesture montage
        UK2Node_CallFunction* PlayChM = DGRBP::AddSelfCall(EG, TEXT("PlayGestureMontagesLocal"), 2160, 2400);
        DGRBP::Connect(ChoiceGestPin, PlayChM->FindPin(TEXT("GestureId")));
        DGRBP::Exec(BrNone, PlayChM, UEdGraphSchema_K2::PN_Else);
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

        // Cancel any pending fast shot-drink / hide timers so unseat/defeat never leaks them
        UK2Node_Self* SelfClr = DGRBP::SpawnNode<UK2Node_Self>(G, 40, 140);
        SelfClr->AllocateDefaultPins();
        UK2Node_CallFunction* ClrDrkT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 100, -140);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrDrkT->FindPin(TEXT("Object")));
        ClrDrkT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TriggerLocalFastDrinkStep");
        UK2Node_CallFunction* ClrHideT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 280, -140);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrHideT->FindPin(TEXT("Object")));
        ClrHideT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("HideShotGlassAfterDrink");
        DGRBP::Exec(Entry, ClrDrkT);
        DGRBP::Exec(ClrDrkT, ClrHideT);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 220, 140);
        UK2Node_CallFunction* ValChar = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), ValChar->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrChar = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(ClrHideT, BrChar);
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
            { TEXT("HoldShot"),              TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_HoldShot_Montage.1P_DGR_HoldShot_Montage") },
            { TEXT("HoldShot_L"),            TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_HoldShot_L_Montage.1P_DGR_HoldShot_L_Montage") },
            { TEXT("HoldShot_Both"),         TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_HoldShot_Both_Montage.1P_DGR_HoldShot_Both_Montage") },
            { TEXT("Cheers"),                TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Cheer_Montage.1P_DGR_Cheer_Montage") },
            { TEXT("Cheers_Both"),           TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Cheer_Both_Montage.1P_DGR_Cheer_Both_Montage") },
            { TEXT("Drinking"),              TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Drink_Montage.1P_DGR_Drink_Montage") },
            { TEXT("Drinking_Both"),         TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Drink_Both_Montage.1P_DGR_Drink_Both_Montage") },
            { TEXT("Check"),                 TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_Check_Montage.1P_DGR_Trick_Check_Montage") },
            { TEXT("TwoHand"),               TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_TwoHand_Montage.1P_DGR_Trick_TwoHand_Montage") },
            { TEXT("CoolOff"),               TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_CoolOff_Montage.1P_DGR_Trick_CoolOff_Montage") },
            { TEXT("Blessing"),              TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_DemonBlessing_Montage.1P_DGR_Trick_DemonBlessing_Montage") },
            { TEXT("Bell"),                  TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_MadnessBell_Montage.1P_DGR_Trick_MadnessBell_Montage") },
            { TEXT("Breakthrough"),          TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_Breakthrough_Montage.1P_DGR_Trick_Breakthrough_Montage") },
            { TEXT("Doping"),                TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_Doping_Montage.1P_DGR_Trick_Doping_Montage") },
            { TEXT("CoinFlip"),              TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_HeavenHell_Montage.1P_DGR_Trick_HeavenHell_Montage") },
            { TEXT("PukeyKiss"),             TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_PukeyKiss_Montage.1P_DGR_Trick_PukeyKiss_Montage") },
            { TEXT("ResetShot"),             TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_ResetShot_Montage.1P_DGR_Trick_ResetShot_Montage") },
            { TEXT("PraySoul"),              TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_PraySoul_Montage.1P_DGR_PraySoul_Montage") },
            { TEXT("ChoiceEnter"),           TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceEnter_Montage.1P_DGR_ChoiceEnter_Montage") },
            { TEXT("ChoiceIdle_Both"),       TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceIdle_Both_Montage.1P_DGR_ChoiceIdle_Both_Montage") },
            { TEXT("ChoiceHover_L"),         TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceHover_L_Montage.1P_DGR_ChoiceHover_L_Montage") },
            { TEXT("ChoiceHover_R"),         TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceHover_R_Montage.1P_DGR_ChoiceHover_R_Montage") },
            { TEXT("ChoiceYes_R"),           TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceYes_R_Montage.1P_DGR_ChoiceYes_R_Montage") },
            { TEXT("ChoiceNo_L"),            TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceNo_L_Montage.1P_DGR_ChoiceNo_L_Montage") },
            { TEXT("ChoiceNo_Loop_L"),       TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceNo_Loop_L_Montage.1P_DGR_ChoiceNo_Loop_L_Montage") },
            { TEXT("ChoiceIdle_RightOnly"),  TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceIdle_RightOnly_Montage.1P_DGR_ChoiceIdle_RightOnly_Montage") },
            { TEXT("ChoiceHover_RightOnly"), TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceHover_RightOnly_Montage.1P_DGR_ChoiceHover_RightOnly_Montage") },
            { TEXT("ChoiceYes_RightOnly"),   TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_ChoiceYes_RightOnly_Montage.1P_DGR_ChoiceYes_RightOnly_Montage") },
            { TEXT("LeftHand_Cards"),        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_LeftHand_Cards_Montage.1P_DGR_LeftHand_Cards_Montage") }
        });

        FillPathMap(TEXT("TPGesturePaths"), {
            { TEXT("HoldShot"),              TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_HoldShot_Montage.3P_DGR_HoldShot_Montage") },
            { TEXT("HoldShot_L"),            TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_HoldShot_L_Montage.3P_DGR_HoldShot_L_Montage") },
            { TEXT("HoldShot_Both"),         TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_HoldShot_Both_Montage.3P_DGR_HoldShot_Both_Montage") },
            { TEXT("Cheers"),                TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Cheer_Montage.3P_DGR_Cheer_Montage") },
            { TEXT("Cheers_Both"),           TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Cheer_Both_Montage.3P_DGR_Cheer_Both_Montage") },
            { TEXT("Drinking"),              TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Drink_Montage.3P_DGR_Drink_Montage") },
            { TEXT("Drinking_Both"),         TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Drink_Both_Montage.3P_DGR_Drink_Both_Montage") },
            { TEXT("Check"),                 TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_Check_Montage.3P_DGR_Trick_Check_Montage") },
            { TEXT("TwoHand"),               TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_TwoHand_Montage.3P_DGR_Trick_TwoHand_Montage") },
            { TEXT("CoolOff"),               TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_CoolOff_Montage.3P_DGR_Trick_CoolOff_Montage") },
            { TEXT("Blessing"),              TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_DemonBlessing_Montage.3P_DGR_Trick_DemonBlessing_Montage") },
            { TEXT("Bell"),                  TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_MadnessBell_Montage.3P_DGR_Trick_MadnessBell_Montage") },
            { TEXT("Breakthrough"),          TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_Breakthrough_Montage.3P_DGR_Trick_Breakthrough_Montage") },
            { TEXT("Doping"),                TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_Doping_Montage.3P_DGR_Trick_Doping_Montage") },
            { TEXT("CoinFlip"),              TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_HeavenHell_Montage.3P_DGR_Trick_HeavenHell_Montage") },
            { TEXT("PukeyKiss"),             TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_PukeyKiss_Montage.3P_DGR_Trick_PukeyKiss_Montage") },
            { TEXT("ResetShot"),             TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Trick_ResetShot_Montage.3P_DGR_Trick_ResetShot_Montage") },
            { TEXT("PraySoul"),              TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_PraySoul_Montage.3P_DGR_PraySoul_Montage") },
            { TEXT("ChoiceEnter"),           TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceEnter_Montage.3P_DGR_ChoiceEnter_Montage") },
            { TEXT("ChoiceIdle_Both"),       TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceIdle_Both_Montage.3P_DGR_ChoiceIdle_Both_Montage") },
            { TEXT("ChoiceHover_L"),         TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceHover_L_Montage.3P_DGR_ChoiceHover_L_Montage") },
            { TEXT("ChoiceHover_R"),         TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceHover_R_Montage.3P_DGR_ChoiceHover_R_Montage") },
            { TEXT("ChoiceYes_R"),           TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceYes_R_Montage.3P_DGR_ChoiceYes_R_Montage") },
            { TEXT("ChoiceNo_L"),            TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceNo_L_Montage.3P_DGR_ChoiceNo_L_Montage") },
            { TEXT("ChoiceNo_Loop_L"),       TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceNo_Loop_L_Montage.3P_DGR_ChoiceNo_Loop_L_Montage") },
            { TEXT("ChoiceIdle_RightOnly"),  TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceIdle_RightOnly_Montage.3P_DGR_ChoiceIdle_RightOnly_Montage") },
            { TEXT("ChoiceHover_RightOnly"), TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceHover_RightOnly_Montage.3P_DGR_ChoiceHover_RightOnly_Montage") },
            { TEXT("ChoiceYes_RightOnly"),   TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceYes_RightOnly_Montage.3P_DGR_ChoiceYes_RightOnly_Montage") },
            { TEXT("LeftHand_Cards"),        TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceIdle_Both_Montage.3P_DGR_ChoiceIdle_Both_Montage") }
        });
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRSeatHands
