#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "WidgetBlueprint.h"
#include "DrinkableActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "SingleUsableComponent.h"
#include "K2Node_MakeArray.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDistance.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionSmoothStep.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionIf.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialInterface.h"
#include "Components/PrimitiveComponent.h"
#include "Misc/PackageName.h"
#include "PlayerCharacter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "SpaceRigBar.h"

namespace DGRBarCounter {

// Helper: wire Bool OR chain
inline UEdGraphPin* WireOrChain(UEdGraph* Graph, const TArray<UEdGraphPin*>& BoolPins, int32 BaseX, int32 BaseY) {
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

// ============================================================================
// 1. BP_DGR_BeerTaps (2-mode retractable hydraulic taps: Mode A mugs / Mode B shots)
//    - Strict 2-stage trajectory: Lift +35 uu along Z FIRST, then extend nozzles along +Y;
//      retract nozzles FIRST, then lower along Z.
//    - Mode B includes 3 violet liquid pour stream VFX meshes + SFX PourAudio (SoundClass=SFX).
//    - Mode A checks all 4 BP_DrinksBox slots before retracting.
// ============================================================================
inline UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr) {
    UStaticMesh* ManifoldSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps.SM_DGR_BeerTaps"), OutErr);
    UStaticMesh* MugNozzlesSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_MugNozzles.SM_DGR_BeerTaps_MugNozzles"), OutErr);
    UStaticMesh* ShotNozzlesSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_ShotNozzles.SM_DGR_BeerTaps_ShotNozzles"), OutErr);
    UStaticMesh* CylinderSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), OutErr);
    UMaterialInterface* VioletMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_BeerTaps_VioletTube.M_DGR_BeerTaps_VioletTube"), OutErr);
    UMaterialInterface* BrassMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_BeerTaps_Brass.M_DGR_BeerTaps_Brass"), OutErr);
    USoundBase* PourSFX = DGRBP::RequireAsset<USoundBase>(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"), OutErr);
    USoundClass* SfxSoundClass = Cast<USoundClass>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SFX"), USoundClass::StaticClass()));

    if (!ManifoldSM || !MugNozzlesSM || !ShotNozzlesSM || !CylinderSM || !VioletMat || !BrassMat || !PourSFX) {
        OutErr = TEXT("Missing required BeerTaps StaticMesh / Material / PourSFX assets");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BeerTaps"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_BeerTaps");
        return nullptr;
    }

    // SCS Hierarchy: Root -> ManifoldMesh -> {MugNozzlesMesh, MugStream0..3, ShotNozzlesMesh, VioletStreamsRoot -> VioletStream0..2, PourAudio}
    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* ManifoldNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ManifoldMesh"), RootNode);
    USCS_Node* MugNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugNozzlesMesh"), ManifoldNode);
    USCS_Node* MugStreamNodes[4] = {
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugStream0"), ManifoldNode),
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugStream1"), ManifoldNode),
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugStream2"), ManifoldNode),
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugStream3"), ManifoldNode),
    };
    USCS_Node* ShotNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotNozzlesMesh"), ManifoldNode);
    USCS_Node* StreamRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("VioletStreamsRoot"), ManifoldNode);
    USCS_Node* Stream0Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("VioletStream0"), StreamRootNode);
    USCS_Node* Stream1Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("VioletStream1"), StreamRootNode);
    USCS_Node* Stream2Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("VioletStream2"), StreamRootNode);
    USCS_Node* AudioNode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("PourAudio"), ManifoldNode);

    if (UStaticMeshComponent* MC = Cast<UStaticMeshComponent>(ManifoldNode->ComponentTemplate)) {
        MC->SetStaticMesh(ManifoldSM);
        MC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MC->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
    }
    if (UStaticMeshComponent* MugC = Cast<UStaticMeshComponent>(MugNode->ComponentTemplate)) {
        // Real SM_DGR_BeerTaps_MugNozzles sits at Z=37uu (inside upper manifold rail); scales along +Y from 0.05->1.0 so nothing protrudes behind the manifold
        MugC->SetStaticMesh(MugNozzlesSM);
        MugC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MugC->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
        MugC->SetRelativeScale3D(FVector(1.0f, 0.05f, 1.0f));
        MugC->SetVisibility(false, false);
    }
    // Exact X coordinates of SM_DGR_BeerTaps_MugNozzles spouts matching DrinksBox0..3 (World 2235.6..2385.7 - 2312.6)
    const float MugStreamXs[4] = { -77.0f, -27.3f, 22.8f, 73.1f };
    for (int32 i = 0; i < 4; ++i) {
        if (UStaticMeshComponent* MSC = Cast<UStaticMeshComponent>(MugStreamNodes[i]->ComponentTemplate)) {
            MSC->SetStaticMesh(CylinderSM);
            MSC->SetMaterial(0, BrassMat);
            MSC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            // Spout tip is at Y=37.9, Z=29.25; stream runs vertically from Z=29.25 down into mug at Z=13.25
            MSC->SetRelativeLocation(FVector(MugStreamXs[i], 37.9f, 21.25f));
            MSC->SetRelativeScale3D(FVector(0.022f, 0.022f, 0.16f));
            MSC->SetVisibility(false, false);
        }
    }
    if (UStaticMeshComponent* ShotC = Cast<UStaticMeshComponent>(ShotNode->ComponentTemplate)) {
        // Real SM_DGR_BeerTaps_ShotNozzles sits at Z=25uu (inside lower manifold rail); scales along +Y from 0.05->1.0
        ShotC->SetStaticMesh(ShotNozzlesSM);
        ShotC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ShotC->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
        ShotC->SetRelativeScale3D(FVector(1.0f, 0.05f, 1.0f));
        ShotC->SetVisibility(false, false);
    }
    if (USceneComponent* SR = Cast<USceneComponent>(StreamRootNode->ComponentTemplate)) {
        SR->SetVisibility(false, true);
    }
    const float StreamXs[3] = { -24.0f, 0.0f, 24.0f };
    USCS_Node* StreamNodes[3] = { Stream0Node, Stream1Node, Stream2Node };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Cast<UStaticMeshComponent>(StreamNodes[i]->ComponentTemplate)) {
            SC->SetStaticMesh(CylinderSM);
            SC->SetMaterial(0, VioletMat);
            SC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            SC->SetRelativeLocation(FVector(StreamXs[i], 37.9f, 11.0f));
            SC->SetRelativeScale3D(FVector(0.018f, 0.018f, 0.16f));
        }
    }
    if (UAudioComponent* AC = Cast<UAudioComponent>(AudioNode->ComponentTemplate)) {
        AC->bAutoActivate = false;
        AC->SetSound(PourSFX);
        if (SfxSoundClass) AC->SoundClassOverride = SfxSoundClass;
    }

    // Member variables
    DGRBP::AddVariable(BP, TEXT("TapMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("ActiveVisualMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("CurrentLiftAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("CurrentNozzleAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("BoundDrinksBoxCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("ShotPourCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("bVioletStreamActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("bMugStreamActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    UClass* DrinksBoxClass = DrinksBoxStub->GeneratedClass;
    DGRBP::AddVariable(BP, TEXT("DrinksBox0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("DrinksBox1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("DrinksBox2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("DrinksBox3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass), TEXT(""), true, false);

    // --- Function: AnyDrinksBoxPouring() -> bool ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AnyDrinksBoxPouring"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Boxes"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Pouring"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2200, 260);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutP = Res->CreateUserDefinedPin(
            TEXT("bAnyPouring"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetPEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_Pouring"), 2000, 340);
        DGRBP::Connect(GetPEnd->FindPin(TEXT("L_Pouring")), OutP);

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = DrinksBoxClass;
        DGRBP::Exec(Entry, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Boxes"), 560, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Boxes")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 820, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ResetP = DGRBP::AddLocalVarSet(G, G, TEXT("L_Pouring"), 1020, 0);
        ResetP->FindPin(TEXT("L_Pouring"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetArr, ResetI);
        DGRBP::Exec(ResetI, ResetP);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Boxes"), 1220, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1400, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1400, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1600, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1800, 0);
        DGRBP::Exec(ResetP, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2040, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastBox = DGRBP::AddCast(G, DrinksBoxClass, 2280, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBox->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastBox, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSt = DGRBP::AddVarGet(G, TEXT("State"), 2540, 100, DrinksBoxClass);
        DGRBP::Connect(CastBox->GetCastResultPin(), GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Eq1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 2740, 100);
        DGRBP::Connect(GetSt->FindPin(TEXT("State")), Eq1->FindPin(TEXT("A")));
        Eq1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 2960, 0);
        DGRBP::Exec(CastBox, Br1);
        DGRBP::Connect(Eq1->GetReturnValuePin(), Br1->GetConditionPin());

        UK2Node_VariableSet* SetTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_Pouring"), 3200, -80);
        SetTrue->FindPin(TEXT("L_Pouring"))->DefaultValue = TEXT("true");
        DGRBP::Exec(Br1, SetTrue, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3440, 100);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3640, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetTrue, IncI);
        DGRBP::Exec(Br1, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastBox, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- OnRep_TapMode ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_TapMode"), Entry, OutErr);
        if (!G) return nullptr;
        {
            UK2Node_VariableGet* GetMode = DGRBP::AddVarGet(G, TEXT("TapMode"), 200, 140);
            UK2Node_CallFunction* IsPouringMode = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 420, 140);
            DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsPouringMode->FindPin(TEXT("A")));
            IsPouringMode->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

            // Latch ActiveVisualMode when TapMode > 0 so retraction smoothly finishes from 48uu (Mode A) or 35uu (Mode B)
            UK2Node_IfThenElse* BrLatch = DGRBP::AddBranch(G, 640, 0);
            DGRBP::Exec(Entry, BrLatch);
            DGRBP::Connect(IsPouringMode->GetReturnValuePin(), BrLatch->GetConditionPin());

            UK2Node_VariableSet* SetVisMode = DGRBP::AddVarSet(G, TEXT("ActiveVisualMode"), 880, -80);
            DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), SetVisMode->FindPin(TEXT("ActiveVisualMode")));
            DGRBP::Exec(BrLatch, SetVisMode, UEdGraphSchema_K2::PN_Then);

            // Play PourAudio on Mode A or Mode B (TapMode > 0), Stop when retracted (TapMode == 0)
            UK2Node_VariableGet* GetAud = DGRBP::AddVarGet(G, TEXT("PourAudio"), 1020, 160);
            UK2Node_CallFunction* PlayAud = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Play"), 1180, -80);
            DGRBP::Connect(GetAud->FindPin(TEXT("PourAudio")), PlayAud->FindPin(UEdGraphSchema_K2::PN_Self));
            PlayAud->FindPin(TEXT("StartTime"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(SetVisMode, PlayAud);

            UK2Node_CallFunction* StopAud = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Stop"), 1180, 120);
            DGRBP::Connect(GetAud->FindPin(TEXT("PourAudio")), StopAud->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrLatch, StopAud, UEdGraphSchema_K2::PN_Else);
        }
    }

    // --- Function: SetTapMode(NewMode: int32) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetTapMode"), Entry);
        UEdGraphPin* InMode = Entry->CreateUserDefinedPin(
            TEXT("NewMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableSet* SetM = DGRBP::AddVarSet(G, TEXT("TapMode"), 300, 0);
        DGRBP::Connect(InMode, SetM->FindPin(TEXT("TapMode")));
        DGRBP::Exec(Entry, SetM);

        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_TapMode"), 580, 0);
        DGRBP::Exec(SetM, CallRep);
    }

    // --- Function: RetractModeAIfIdle() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RetractModeAIfIdle"), Entry);

        UK2Node_VariableGet* GetMode = DGRBP::AddVarGet(G, TEXT("TapMode"), 200, 120);
        UK2Node_CallFunction* IsModeA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 380, 120);
        DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeA->FindPin(TEXT("A")));
        IsModeA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_IfThenElse* BrModeA = DGRBP::AddBranch(G, 580, 0);
        DGRBP::Exec(Entry, BrModeA);
        DGRBP::Connect(IsModeA->GetReturnValuePin(), BrModeA->GetConditionPin());

        UK2Node_CallFunction* CallAny = DGRBP::AddSelfCall(G, TEXT("AnyDrinksBoxPouring"), 820, 0);
        DGRBP::Exec(BrModeA, CallAny, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrPouring = DGRBP::AddBranch(G, 1100, 0);
        DGRBP::Exec(CallAny, BrPouring);
        DGRBP::Connect(CallAny->FindPin(TEXT("bAnyPouring")), BrPouring->GetConditionPin());

        UK2Node_CallFunction* CallRet = DGRBP::AddSelfCall(G, TEXT("SetTapMode"), 1360, 100);
        CallRet->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrPouring, CallRet, UEdGraphSchema_K2::PN_Else);
    }

    // --- EventGraph ---
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    UK2Node_CustomEvent* EvFinishShot = DGRBP::AddCustomEvent(EG, TEXT("FinishShotPour"), 0, 0, 750);
    UK2Node_CustomEvent* EvFinishMug = DGRBP::AddCustomEvent(EG, TEXT("FinishMugPour"), 0, 0, 900);
    UK2Node_CustomEvent* EvTriggerShot = DGRBP::AddCustomEvent(EG, TEXT("TriggerShotPourSequence"), 0, 0, 1050);

    UK2Node_CustomEvent* EvStateChanged = DGRBP::AddCustomEvent(EG, TEXT("HandleDrinksBoxStateChanged"), 0, 0, 1300);
    UEdGraphPin* StatePin = DGRBP::AddCustomEventParam(
        EvStateChanged, TEXT("State"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte));

    UK2Node_CustomEvent* EvDrinkReady = DGRBP::AddCustomEvent(EG, TEXT("HandleDrinksBoxReady"), 0, 0, 1600);
    DGRBP::AddCustomEventParam(
        EvDrinkReady, TEXT("DrinkBox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass));

    UK2Node_CustomEvent* EvDrinkAvail = DGRBP::AddCustomEvent(EG, TEXT("HandleDrinksBoxAvailable"), 0, 0, 1850);
    DGRBP::AddCustomEventParam(
        EvDrinkAvail, TEXT("DrinkBox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DrinksBoxClass));

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // FinishShotPour -> SetTapMode(0)
    {
        UK2Node_CallFunction* CallRetract = DGRBP::AddSelfCall(EG, TEXT("SetTapMode"), 280, 750);
        CallRetract->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(EvFinishShot, CallRetract);
    }

    // FinishMugPour -> if TapMode == 1 -> SetTapMode(0)
    {
        UK2Node_VariableGet* GetM = DGRBP::AddVarGet(EG, TEXT("TapMode"), 220, 960);
        UK2Node_CallFunction* IsM1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 380, 960);
        DGRBP::Connect(GetM->FindPin(TEXT("TapMode")), IsM1->FindPin(TEXT("A")));
        IsM1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_IfThenElse* BrM1 = DGRBP::AddBranch(EG, 560, 900);
        DGRBP::Exec(EvFinishMug, BrM1);
        DGRBP::Connect(IsM1->GetReturnValuePin(), BrM1->GetConditionPin());
        UK2Node_CallFunction* CallRetMug = DGRBP::AddSelfCall(EG, TEXT("SetTapMode"), 800, 900);
        CallRetMug->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrM1, CallRetMug, UEdGraphSchema_K2::PN_Then);
    }

    // TriggerShotPourSequence -> ShotPourCount++ -> SetTapMode(2) -> K2_SetTimer("FinishShotPour", 0.90, false)
    {
        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(EG, TEXT("ShotPourCount"), 240, 1140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 400, 1140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("ShotPourCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(EG, TEXT("ShotPourCount"), 420, 1050);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("ShotPourCount")));
        DGRBP::Exec(EvTriggerShot, SetCnt);

        UK2Node_CallFunction* CallModeB = DGRBP::AddSelfCall(EG, TEXT("SetTapMode"), 700, 1050);
        CallModeB->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("2");
        DGRBP::Exec(SetCnt, CallModeB);

        UK2Node_CallFunction* TimerFin = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 980, 1050);
        TimerFin->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishShotPour");
        TimerFin->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.90");
        TimerFin->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallModeB, TimerFin);
    }

    // HandleDrinksBoxStateChanged(State): if State == 1 -> SetTapMode(1) + K2_SetTimer("FinishMugPour", 4.50, false)
    {
        UK2Node_CallFunction* Eq1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 300, 1390);
        DGRBP::Connect(StatePin, Eq1->FindPin(TEXT("A")));
        Eq1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(EG, 520, 1300);
        DGRBP::Exec(EvStateChanged, Br1);
        DGRBP::Connect(Eq1->GetReturnValuePin(), Br1->GetConditionPin());

        UK2Node_CallFunction* CallModeA = DGRBP::AddSelfCall(EG, TEXT("SetTapMode"), 780, 1250);
        CallModeA->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("1");
        DGRBP::Exec(Br1, CallModeA, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* TimerMug = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1060, 1250);
        TimerMug->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishMugPour");
        TimerMug->FindPin(TEXT("Time"))->DefaultValue = TEXT("4.50");
        TimerMug->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallModeA, TimerMug);

        UK2Node_CallFunction* CallRetIf = DGRBP::AddSelfCall(EG, TEXT("RetractModeAIfIdle"), 780, 1390);
        DGRBP::Exec(Br1, CallRetIf, UEdGraphSchema_K2::PN_Else);
    }

    // HandleDrinksBoxReady -> mug platform finished rising & Pour starts: keep taps extended for 2.60s to cover Fill DrinkableActor
    {
        UK2Node_VariableGet* GetMR = DGRBP::AddVarGet(EG, TEXT("TapMode"), 200, 1680);
        UK2Node_CallFunction* IsM1R = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 360, 1680);
        DGRBP::Connect(GetMR->FindPin(TEXT("TapMode")), IsM1R->FindPin(TEXT("A")));
        IsM1R->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_IfThenElse* BrM1R = DGRBP::AddBranch(EG, 540, 1600);
        DGRBP::Exec(EvDrinkReady, BrM1R);
        DGRBP::Connect(IsM1R->GetReturnValuePin(), BrM1R->GetConditionPin());

        UK2Node_CallFunction* TimerReady = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 780, 1600);
        TimerReady->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishMugPour");
        TimerReady->FindPin(TEXT("Time"))->DefaultValue = TEXT("2.60");
        TimerReady->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrM1R, TimerReady, UEdGraphSchema_K2::PN_Then);
    }

    // HandleDrinksBoxAvailable -> RetractModeAIfIdle()
    {
        UK2Node_CallFunction* CallRet = DGRBP::AddSelfCall(EG, TEXT("RetractModeAIfIdle"), 340, 1850);
        DGRBP::Exec(EvDrinkAvail, CallRet);
    }

    // --- Function: BindDrinksBoxes() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("BindDrinksBoxes"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Boxes"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = DrinksBoxClass;
        DGRBP::Exec(Entry, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Boxes"), 560, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Boxes")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 820, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetArr, ResetI);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Boxes"), 1020, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1200, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1200, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1400, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1600, 0);
        DGRBP::Exec(ResetI, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("BoundDrinksBoxCount"), 1840, 220);
        DGRBP::Connect(ArrLen->GetReturnValuePin(), SetCnt->FindPin(TEXT("BoundDrinksBoxCount")));
        DGRBP::Exec(BrLoop, SetCnt, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1840, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastBox = DGRBP::AddCast(G, DrinksBoxClass, 2080, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBox->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastBox, UEdGraphSchema_K2::PN_Then);

        UK2Node_CreateDelegate* DelState = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 2360, -160);
        DelState->SelectedFunctionName = TEXT("HandleDrinksBoxStateChanged");
        DelState->AllocateDefaultPins();
        UK2Node_AddDelegate* BindState = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 2560, 0);
        BindState->SetFromProperty(DrinksBoxClass->FindPropertyByName(TEXT("OnStateChanged")), false, DrinksBoxClass);
        BindState->AllocateDefaultPins();
        DGRBP::Connect(CastBox->GetCastResultPin(), BindState->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelState->GetDelegateOutPin(), BindState->GetDelegatePin());
        DGRBP::Exec(CastBox, BindState);

        UK2Node_CreateDelegate* DelReady = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 2820, -160);
        DelReady->SelectedFunctionName = TEXT("HandleDrinksBoxReady");
        DelReady->AllocateDefaultPins();
        UK2Node_AddDelegate* BindReady = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 3020, 0);
        BindReady->SetFromProperty(DrinksBoxClass->FindPropertyByName(TEXT("OnDrinkReady")), false, DrinksBoxClass);
        BindReady->AllocateDefaultPins();
        DGRBP::Connect(CastBox->GetCastResultPin(), BindReady->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelReady->GetDelegateOutPin(), BindReady->GetDelegatePin());
        DGRBP::Exec(BindState, BindReady);

        UK2Node_CreateDelegate* DelAvail = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 3280, -160);
        DelAvail->SelectedFunctionName = TEXT("HandleDrinksBoxAvailable");
        DelAvail->AllocateDefaultPins();
        UK2Node_AddDelegate* BindAvail = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 3480, 0);
        BindAvail->SetFromProperty(DrinksBoxClass->FindPropertyByName(TEXT("OnAvailableForNewDrink")), false, DrinksBoxClass);
        BindAvail->AllocateDefaultPins();
        DGRBP::Connect(CastBox->GetCastResultPin(), BindAvail->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelAvail->GetDelegateOutPin(), BindAvail->GetDelegatePin());
        DGRBP::Exec(BindReady, BindAvail);

        // Cache DrinksBox0..3 by World X (< 2262 -> 0, < 2312 -> 1, < 2362 -> 2, else -> 3) for per-slot beer streams
        UK2Node_CallFunction* BoxLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 3560, -140);
        DGRBP::Connect(CastBox->GetCastResultPin(), BoxLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* BrkLoc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BreakVector"), 3740, -140);
        DGRBP::Connect(BoxLoc->GetReturnValuePin(), BrkLoc->FindPin(TEXT("InVec")));
        UEdGraphPin* BoxXPin = BrkLoc->FindPin(TEXT("X"));

        UK2Node_CallFunction* Lt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 3920, -240);
        DGRBP::Connect(BoxXPin, Lt0->FindPin(TEXT("A"))); Lt0->FindPin(TEXT("B"))->DefaultValue = TEXT("2262.0");
        UK2Node_IfThenElse* BrS0 = DGRBP::AddBranch(G, 4080, -240);
        DGRBP::Exec(BindAvail, BrS0);
        DGRBP::Connect(Lt0->GetReturnValuePin(), BrS0->GetConditionPin());
        UK2Node_VariableSet* SetB0 = DGRBP::AddVarSet(G, TEXT("DrinksBox0"), 4300, -320);
        DGRBP::Connect(CastBox->GetCastResultPin(), SetB0->FindPin(TEXT("DrinksBox0")));
        DGRBP::Exec(BrS0, SetB0, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Lt1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 3920, -100);
        DGRBP::Connect(BoxXPin, Lt1->FindPin(TEXT("A"))); Lt1->FindPin(TEXT("B"))->DefaultValue = TEXT("2312.0");
        UK2Node_IfThenElse* BrS1 = DGRBP::AddBranch(G, 4080, -100);
        DGRBP::Exec(BrS0, BrS1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(Lt1->GetReturnValuePin(), BrS1->GetConditionPin());
        UK2Node_VariableSet* SetB1 = DGRBP::AddVarSet(G, TEXT("DrinksBox1"), 4300, -160);
        DGRBP::Connect(CastBox->GetCastResultPin(), SetB1->FindPin(TEXT("DrinksBox1")));
        DGRBP::Exec(BrS1, SetB1, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Lt2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 3920, 40);
        DGRBP::Connect(BoxXPin, Lt2->FindPin(TEXT("A"))); Lt2->FindPin(TEXT("B"))->DefaultValue = TEXT("2362.0");
        UK2Node_IfThenElse* BrS2 = DGRBP::AddBranch(G, 4080, 40);
        DGRBP::Exec(BrS1, BrS2, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(Lt2->GetReturnValuePin(), BrS2->GetConditionPin());
        UK2Node_VariableSet* SetB2 = DGRBP::AddVarSet(G, TEXT("DrinksBox2"), 4300, 0);
        DGRBP::Connect(CastBox->GetCastResultPin(), SetB2->FindPin(TEXT("DrinksBox2")));
        DGRBP::Exec(BrS2, SetB2, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetB3 = DGRBP::AddVarSet(G, TEXT("DrinksBox3"), 4300, 120);
        DGRBP::Connect(CastBox->GetCastResultPin(), SetB3->FindPin(TEXT("DrinksBox3")));
        DGRBP::Exec(BrS2, SetB3, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4560, 140);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4760, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetB0, IncI);
        DGRBP::Exec(SetB1, IncI);
        DGRBP::Exec(SetB2, IncI);
        DGRBP::Exec(SetB3, IncI);
        DGRBP::Exec(CastBox, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- EventGraph: ReceiveBeginPlay (Authority -> BindDrinksBoxes) ---
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 240, 100);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 420, 0);
        DGRBP::Exec(BeginPlay, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_CallFunction* CallBind = DGRBP::AddSelfCall(EG, TEXT("BindDrinksBoxes"), 680, 0);
        DGRBP::Exec(BrAuth, CallBind, UEdGraphSchema_K2::PN_Then);
    }

    // --- EventGraph: ReceiveTick (Strict 2-stage trajectory: Lift Z FIRST -> Extend Y; Retract Y FIRST -> Lower Z + Violet stream VFX) ---
    {
        UK2Node_Event* TickEv = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, 320);
        UEdGraphPin* DeltaPin = TickEv->FindPin(TEXT("DeltaSeconds"));

        UK2Node_VariableGet* GetMode = DGRBP::AddVarGet(EG, TEXT("TapMode"), 160, 480);
        UK2Node_CallFunction* IsExtended = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 320, 480);
        DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsExtended->FindPin(TEXT("A")));
        IsExtended->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetLift = DGRBP::AddVarGet(EG, TEXT("CurrentLiftAlpha"), 320, 380);
        UK2Node_VariableGet* GetNoz = DGRBP::AddVarGet(EG, TEXT("CurrentNozzleAlpha"), 320, 580);

        // LiftTarget = (IsExtended || CurrentNozzleAlpha > 0.02) ? 1.0 : 0.0
        UK2Node_CallFunction* NozOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 520, 580);
        DGRBP::Connect(GetNoz->FindPin(TEXT("CurrentNozzleAlpha")), NozOut->FindPin(TEXT("A")));
        NozOut->FindPin(TEXT("B"))->DefaultValue = TEXT("0.02");

        UK2Node_CallFunction* WantLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 700, 480);
        DGRBP::Connect(IsExtended->GetReturnValuePin(), WantLift->FindPin(TEXT("A")));
        DGRBP::Connect(NozOut->GetReturnValuePin(), WantLift->FindPin(TEXT("B")));

        UK2Node_CallFunction* TargetLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 880, 480);
        TargetLift->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        TargetLift->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(WantLift->GetReturnValuePin(), TargetLift->FindPin(TEXT("bPickA")));

        // NozzleTarget = (IsExtended && CurrentLiftAlpha >= 0.98) ? 1.0 : 0.0
        UK2Node_CallFunction* LiftFull = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 520, 380);
        DGRBP::Connect(GetLift->FindPin(TEXT("CurrentLiftAlpha")), LiftFull->FindPin(TEXT("A")));
        LiftFull->FindPin(TEXT("B"))->DefaultValue = TEXT("0.98");

        UK2Node_CallFunction* WantNoz = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 700, 380);
        DGRBP::Connect(IsExtended->GetReturnValuePin(), WantNoz->FindPin(TEXT("A")));
        DGRBP::Connect(LiftFull->GetReturnValuePin(), WantNoz->FindPin(TEXT("B")));

        UK2Node_CallFunction* TargetNoz = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 880, 380);
        TargetNoz->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        TargetNoz->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(WantNoz->GetReturnValuePin(), TargetNoz->FindPin(TEXT("bPickA")));

        // CurrentLiftAlpha = FInterpTo_Constant(CurrentLiftAlpha, TargetLift, Delta, 4.0)
        UK2Node_CallFunction* InterpLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), 1100, 480);
        DGRBP::Connect(GetLift->FindPin(TEXT("CurrentLiftAlpha")), InterpLift->FindPin(TEXT("Current")));
        DGRBP::Connect(TargetLift->GetReturnValuePin(), InterpLift->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, InterpLift->FindPin(TEXT("DeltaTime")));
        InterpLift->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("4.0");

        UK2Node_VariableSet* SetLift = DGRBP::AddVarSet(EG, TEXT("CurrentLiftAlpha"), 1360, 320);
        DGRBP::Connect(InterpLift->GetReturnValuePin(), SetLift->FindPin(TEXT("CurrentLiftAlpha")));
        DGRBP::Exec(TickEv, SetLift);

        // CurrentNozzleAlpha = FInterpTo_Constant(CurrentNozzleAlpha, TargetNoz, Delta, 4.0)
        UK2Node_CallFunction* InterpNoz = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), 1600, 480);
        DGRBP::Connect(GetNoz->FindPin(TEXT("CurrentNozzleAlpha")), InterpNoz->FindPin(TEXT("Current")));
        DGRBP::Connect(TargetNoz->GetReturnValuePin(), InterpNoz->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, InterpNoz->FindPin(TEXT("DeltaTime")));
        InterpNoz->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("4.0");

        UK2Node_VariableSet* SetNoz = DGRBP::AddVarSet(EG, TEXT("CurrentNozzleAlpha"), 1860, 320);
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), SetNoz->FindPin(TEXT("CurrentNozzleAlpha")));
        DGRBP::Exec(SetLift, SetNoz);

        // ManifoldMesh RelativeLocation = (0, 0, CurrentLiftAlpha * 43.5) — retracts 100% flush into rear pocket (Z=43.2+42.4=85.6 < 86.7) and lifts legs flush onto countertop (Z=43.2+43.5=86.7)
        UK2Node_CallFunction* LiftZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2140, 480);
        DGRBP::Connect(InterpLift->GetReturnValuePin(), LiftZ->FindPin(TEXT("A")));
        LiftZ->FindPin(TEXT("B"))->DefaultValue = TEXT("43.5");

        UK2Node_CallFunction* MakeManLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 2300, 480);
        MakeManLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("0.0");
        MakeManLoc->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(LiftZ->GetReturnValuePin(), MakeManLoc->FindPin(TEXT("Z")));

        UK2Node_VariableGet* GetMan = DGRBP::AddVarGet(EG, TEXT("ManifoldMesh"), 2300, 240);
        UK2Node_CallFunction* SetManLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), 2540, 320);
        DGRBP::Connect(GetMan->FindPin(TEXT("ManifoldMesh")), SetManLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeManLoc->GetReturnValuePin(), SetManLoc->FindPin(TEXT("NewLocation")));
        DGRBP::Exec(SetNoz, SetManLoc);

        // Telescopic +Y extension strictly out of the front face of the manifold rails: ScaleY = Lerp(0.05, 1.0, CurrentNozzleAlpha)
        UK2Node_CallFunction* LerpScaleY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2800, 480);
        LerpScaleY->FindPin(TEXT("A"))->DefaultValue = TEXT("0.05");
        LerpScaleY->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), LerpScaleY->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeNozScale = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 3000, 480);
        MakeNozScale->FindPin(TEXT("X"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(LerpScaleY->GetReturnValuePin(), MakeNozScale->FindPin(TEXT("Y")));
        MakeNozScale->FindPin(TEXT("Z"))->DefaultValue = TEXT("1.0");

        UK2Node_VariableGet* GetMug = DGRBP::AddVarGet(EG, TEXT("MugNozzlesMesh"), 3000, 240);
        UK2Node_CallFunction* SetMugScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 3260, 320);
        DGRBP::Connect(GetMug->FindPin(TEXT("MugNozzlesMesh")), SetMugScl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeNozScale->GetReturnValuePin(), SetMugScl->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(SetManLoc, SetMugScl);

        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(EG, TEXT("ShotNozzlesMesh"), 3480, 240);
        UK2Node_CallFunction* SetShotScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 3680, 320);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotNozzlesMesh")), SetShotScl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeNozScale->GetReturnValuePin(), SetShotScl->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(SetMugScl, SetShotScl);

        // Nozzles strictly hidden while folded inside manifold rail (CurrentNozzleAlpha <= 0.02), visible only while extended out
        UK2Node_VariableGet* GetVisM = DGRBP::AddVarGet(EG, TEXT("ActiveVisualMode"), 3540, 620);
        UK2Node_CallFunction* IsVisA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 3720, 560);
        DGRBP::Connect(GetVisM->FindPin(TEXT("ActiveVisualMode")), IsVisA->FindPin(TEXT("A")));
        IsVisA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* IsVisB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 3720, 660);
        DGRBP::Connect(GetVisM->FindPin(TEXT("ActiveVisualMode")), IsVisB->FindPin(TEXT("A")));
        IsVisB->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

        UK2Node_CallFunction* NozVisNow = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 3600, 480);
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), NozVisNow->FindPin(TEXT("A")));
        NozVisNow->FindPin(TEXT("B"))->DefaultValue = TEXT("0.02");

        UK2Node_CallFunction* ShowMugHw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3880, 520);
        DGRBP::Connect(IsVisA->GetReturnValuePin(), ShowMugHw->FindPin(TEXT("A")));
        DGRBP::Connect(NozVisNow->GetReturnValuePin(), ShowMugHw->FindPin(TEXT("B")));

        UK2Node_CallFunction* ShowShotHw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3880, 640);
        DGRBP::Connect(IsVisB->GetReturnValuePin(), ShowShotHw->FindPin(TEXT("A")));
        DGRBP::Connect(NozVisNow->GetReturnValuePin(), ShowShotHw->FindPin(TEXT("B")));

        UK2Node_CallFunction* TickVisMug = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 3880, 320);
        DGRBP::Connect(GetMug->FindPin(TEXT("MugNozzlesMesh")), TickVisMug->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ShowMugHw->GetReturnValuePin(), TickVisMug->FindPin(TEXT("bNewVisibility")));
        TickVisMug->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetShotScl, TickVisMug);

        UK2Node_CallFunction* TickVisShot = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 4100, 320);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotNozzlesMesh")), TickVisShot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ShowShotHw->GetReturnValuePin(), TickVisShot->FindPin(TEXT("bNewVisibility")));
        TickVisShot->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
        DGRBP::Exec(TickVisMug, TickVisShot);

        // VioletStreamsRoot visible strictly when TapMode == 2 && CurrentNozzleAlpha >= 0.90
        UK2Node_CallFunction* IsModeB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 3920, 460);
        DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeB->FindPin(TEXT("A")));
        IsModeB->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

        UK2Node_CallFunction* NozReady = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 3920, 560);
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), NozReady->FindPin(TEXT("A")));
        NozReady->FindPin(TEXT("B"))->DefaultValue = TEXT("0.90");

        UK2Node_CallFunction* ShowStr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4120, 500);
        DGRBP::Connect(IsModeB->GetReturnValuePin(), ShowStr->FindPin(TEXT("A")));
        DGRBP::Connect(NozReady->GetReturnValuePin(), ShowStr->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetStrFlag = DGRBP::AddVarSet(EG, TEXT("bVioletStreamActive"), 4280, 320);
        DGRBP::Connect(ShowStr->GetReturnValuePin(), SetStrFlag->FindPin(TEXT("bVioletStreamActive")));
        DGRBP::Exec(TickVisShot, SetStrFlag);

        UK2Node_VariableGet* GetStrRoot = DGRBP::AddVarGet(EG, TEXT("VioletStreamsRoot"), 4480, 240);
        UK2Node_CallFunction* SetStrVis = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 4560, 320);
        DGRBP::Connect(GetStrRoot->FindPin(TEXT("VioletStreamsRoot")), SetStrVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ShowStr->GetReturnValuePin(), SetStrVis->FindPin(TEXT("bNewVisibility")));
        SetStrVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetStrFlag, SetStrVis);

        // Per-slot MugStream0..3 visible strictly when TapMode == 1 && CurrentNozzleAlpha >= 0.85 && DrinksBox[i].State == 1
        UK2Node_CallFunction* IsModeA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4760, 460);
        DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeA->FindPin(TEXT("A")));
        IsModeA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* ShowMugBase = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4960, 500);
        DGRBP::Connect(IsModeA->GetReturnValuePin(), ShowMugBase->FindPin(TEXT("A")));
        DGRBP::Connect(NozReady->GetReturnValuePin(), ShowMugBase->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetMugFlag = DGRBP::AddVarSet(EG, TEXT("bMugStreamActive"), 5120, 320);
        DGRBP::Connect(ShowMugBase->GetReturnValuePin(), SetMugFlag->FindPin(TEXT("bMugStreamActive")));
        DGRBP::Exec(SetStrVis, SetMugFlag);

        UEdGraphNode* PrevMugExec = SetMugFlag;
        const TCHAR* BoxVarNames[4] = { TEXT("DrinksBox0"), TEXT("DrinksBox1"), TEXT("DrinksBox2"), TEXT("DrinksBox3") };
        const TCHAR* StrCompNames[4] = { TEXT("MugStream0"), TEXT("MugStream1"), TEXT("MugStream2"), TEXT("MugStream3") };
        for (int32 s = 0; s < 4; ++s) {
            const int32 SX = 5360 + s * 620;
            UK2Node_VariableGet* GetBoxS = DGRBP::AddVarGet(EG, BoxVarNames[s], SX, 520);
            UK2Node_CallFunction* ValBoxS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), SX + 140, 520);
            DGRBP::Connect(GetBoxS->FindPin(BoxVarNames[s]), ValBoxS->FindPin(TEXT("Object")));
            UK2Node_VariableGet* GetStS = DGRBP::AddVarGet(EG, TEXT("State"), SX + 140, 620, DrinksBoxClass);
            DGRBP::Connect(GetBoxS->FindPin(BoxVarNames[s]), GetStS->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* EqSt1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), SX + 300, 620);
            DGRBP::Connect(GetStS->FindPin(TEXT("State")), EqSt1->FindPin(TEXT("A")));
            EqSt1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* SlotOcc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), SX + 440, 560);
            DGRBP::Connect(ValBoxS->GetReturnValuePin(), SlotOcc->FindPin(TEXT("A")));
            DGRBP::Connect(EqSt1->GetReturnValuePin(), SlotOcc->FindPin(TEXT("B")));
            UK2Node_CallFunction* ShowSlot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), SX + 520, 480);
            DGRBP::Connect(ShowMugBase->GetReturnValuePin(), ShowSlot->FindPin(TEXT("A")));
            DGRBP::Connect(SlotOcc->GetReturnValuePin(), ShowSlot->FindPin(TEXT("B")));

            UK2Node_VariableGet* GetStrC = DGRBP::AddVarGet(EG, StrCompNames[s], SX + 280, 240);
            UK2Node_CallFunction* SetStrS = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), SX + 420, 320);
            DGRBP::Connect(GetStrC->FindPin(StrCompNames[s]), SetStrS->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ShowSlot->GetReturnValuePin(), SetStrS->FindPin(TEXT("bNewVisibility")));
            SetStrS->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
            DGRBP::Exec(PrevMugExec, SetStrS);
            PrevMugExec = SetStrS;
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// ============================================================================
// 2. BP_DGR_BarCounter (Flipping tabletop Side A <-> Side B, seasonal decor hiding, BeerTaps)
//    Note on coordinate orientation:
//    SM_Bar_2 & BP_DGR_BarCounter sit at (2312.6, -693.6, -687.6) with Yaw = -180.0 deg:
//      - Local +Y points to World -Y (rear edge toward Femme at Y=-775.4)
//      - Local -Y points to World +Y (front edge toward player at Y=-565.0)
//      - Local +X points to World -X (left side from player's viewpoint)
//      - Local -X points to World +X (right side from player's viewpoint)
//    Therefore:
//      - BeerTaps attaches at Local (0, +35.0, 51.7), Yaw = +180.0 deg (rear edge, nozzles extend toward World +Y!)
//      - ScreenFrames (+Y_local front face) deploy to Yaw = 158 deg (Left, X=+112) and Yaw = -158 deg (Right, X=-112),
//        facing World +Y (the player) and angled 22 deg inward!
// ============================================================================
inline UMaterialInterface* BuildShotRingMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ShotRing");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_ShotRing"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("M_DGR_ShotRing"))) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_ShotRing"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_ShotRing"); return nullptr; }
    Mat->BlendMode = BLEND_Additive;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;

    auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
    Mat->Expressions.Add(UV);
    auto* Center = NewObject<UMaterialExpressionConstant2Vector>(Mat);
    Center->R = 0.5f; Center->G = 0.5f;
    Mat->Expressions.Add(Center);
    auto* Dist = NewObject<UMaterialExpressionDistance>(Mat);
    Dist->A.Expression = UV; Dist->B.Expression = Center;
    Mat->Expressions.Add(Dist);
    auto* Radius = NewObject<UMaterialExpressionConstant>(Mat);
    Radius->R = 0.39f;
    Mat->Expressions.Add(Radius);
    auto* Diff = NewObject<UMaterialExpressionSubtract>(Mat);
    Diff->A.Expression = Dist; Diff->B.Expression = Radius;
    Mat->Expressions.Add(Diff);
    auto* AbsD = NewObject<UMaterialExpressionAbs>(Mat);
    AbsD->Input.Expression = Diff;
    Mat->Expressions.Add(AbsD);
    // SmoothStep(min=0.075, max=0.025, val=abs(dist-0.39)) -> 1 inside ring, 0 outside
    auto* EdgeMin = NewObject<UMaterialExpressionConstant>(Mat);
    EdgeMin->R = 0.085f;
    Mat->Expressions.Add(EdgeMin);
    auto* EdgeMax = NewObject<UMaterialExpressionConstant>(Mat);
    EdgeMax->R = 0.025f;
    Mat->Expressions.Add(EdgeMax);
    auto* RingMask = NewObject<UMaterialExpressionSmoothStep>(Mat);
    RingMask->Min.Expression = EdgeMin;
    RingMask->Max.Expression = EdgeMax;
    RingMask->Value.Expression = AbsD;
    Mat->Expressions.Add(RingMask);

    auto* GlowCol = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    GlowCol->Constant = FLinearColor(0.22f, 0.92f, 1.0f, 1.0f);
    Mat->Expressions.Add(GlowCol);
    auto* Boost = NewObject<UMaterialExpressionConstant>(Mat);
    Boost->R = 6.0f;
    Mat->Expressions.Add(Boost);
    auto* Emissive1 = NewObject<UMaterialExpressionMultiply>(Mat);
    Emissive1->A.Expression = GlowCol; Emissive1->B.Expression = Boost;
    Mat->Expressions.Add(Emissive1);
    auto* EmissiveFinal = NewObject<UMaterialExpressionMultiply>(Mat);
    EmissiveFinal->A.Expression = Emissive1; EmissiveFinal->B.Expression = RingMask;
    Mat->Expressions.Add(EmissiveFinal);

    Mat->EmissiveColor.Expression = EmissiveFinal;
    Mat->Opacity.Expression = RingMask;
    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_ShotRing");
        return nullptr;
    }
    return Mat;
}

inline UMaterialInterface* BuildShotGlassEmptyMaterial(FString& OutErr) {
    const TCHAR* AssetName = TEXT("M_DGR_ShotGlass_Empty");
    const FString FullPkg = FString::Printf(TEXT("/Game/DGR_Mod/Art/Materials/%s"), AssetName);
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_ShotGlass_Empty"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, AssetName)) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, AssetName, RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create M_DGR_ShotGlass_Empty"); return nullptr; }
    Mat->BlendMode = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    auto* Zero = NewObject<UMaterialExpressionConstant>(Mat);
    Zero->R = 0.0f;
    Mat->Expressions.Add(Zero);
    Mat->OpacityMask.Expression = Zero;
    Mat->OpacityMaskClipValue = 0.5f;
    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_ShotGlass_Empty");
        return nullptr;
    }
    return Mat;
}

inline UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
                                    UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
                                    UWidgetBlueprint* GlassBadgeWBP, UWidgetBlueprint* Card3DWBP, UBlueprint* LocBP,
                                    FString& OutErr) {
    if (!ScreenLeftWBP || !ScreenRightWBP || !GlassBadgeWBP || !Card3DWBP || !LocBP) {
        OutErr = TEXT("Null ScreenLeftWBP/ScreenRightWBP/GlassBadgeWBP/Card3DWBP/LocBP passed to BuildBarCounter");
        return nullptr;
    }
    UStaticMesh* BaseSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Base.SM_DGR_BarCounter_Base"), OutErr);
    UStaticMesh* LidSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Lid.SM_DGR_BarCounter_Lid"), OutErr);
    UStaticMesh* TraySM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Tray.SM_DGR_Tray"), OutErr);
    UStaticMesh* ShotSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ShotGlass.SM_DGR_ShotGlass"), OutErr);
    UStaticMesh* ScreenSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ScreenFrame.SM_DGR_ScreenFrame"), OutErr);
    UStaticMesh* PlaneSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    UStaticMesh* CylinderSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), OutErr);
    UStaticMesh* EyeBallSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_Ball.SM_DGR_Eye_Ball"), OutErr);
    UStaticMesh* EyeLidUpperSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_LidUpper.SM_DGR_Eye_LidUpper"), OutErr);
    UStaticMesh* EyeLidLowerSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_LidLower.SM_DGR_Eye_LidLower"), OutErr);
    UStaticMesh* CandelabraSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Candelabra.SM_DGR_Candelabra"), OutErr);
    UMaterialInterface* ShotLiquidMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ShotGlass_Liquid.M_DGR_ShotGlass_Liquid"), OutErr);

    if (!BaseSM || !LidSM || !TraySM || !ShotSM || !ScreenSM || !PlaneSM || !CylinderSM || !ShotLiquidMat ||
        !EyeBallSM || !EyeLidUpperSM || !EyeLidLowerSM || !CandelabraSM) {
        OutErr = TEXT("Missing required BarCounter StaticMesh/Material assets");
        return nullptr;
    }

    UMaterialInterface* RingMat = BuildShotRingMaterial(OutErr);
    UMaterialInterface* EmptyGlassMat = BuildShotGlassEmptyMaterial(OutErr);
    if (!RingMat || !EmptyGlassMat) {
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BarCounter"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_BarCounter");
        return nullptr;
    }

    // SCS Hierarchy
    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* BaseNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BaseMesh"), RootNode);
    USCS_Node* LidPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("LidPivot"), RootNode);
    USCS_Node* LidNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LidMesh"), LidPivotNode);
    USCS_Node* TrayNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("TrayMesh"), LidPivotNode);
    USCS_Node* Shot0Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotGlass0"), TrayNode);
    USCS_Node* Shot1Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotGlass1"), TrayNode);
    USCS_Node* Shot2Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotGlass2"), TrayNode);
    USCS_Node* Liq0Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotLiquid0"), Shot0Node);
    USCS_Node* Liq1Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotLiquid1"), Shot1Node);
    USCS_Node* Liq2Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotLiquid2"), Shot2Node);
    USCS_Node* Ring0Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotRing0"), TrayNode);
    USCS_Node* Ring1Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotRing1"), TrayNode);
    USCS_Node* Ring2Node = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotRing2"), TrayNode);
    USCS_Node* Badge0Node = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("GlassBadge0"), TrayNode);
    USCS_Node* Badge1Node = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("GlassBadge1"), TrayNode);
    USCS_Node* Badge2Node = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("GlassBadge2"), TrayNode);
    // Femme trick gauge: small 3-arm candelabra on the lid (player's left of the tray) holding 3 realistic eyeballs
    USCS_Node* CandelabraNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("Candelabra"), TrayNode);
    USCS_Node* EyeSockNodes[3];
    USCS_Node* EyeBallNodes[3];
    USCS_Node* EyeUpperNodes[3];
    USCS_Node* EyeLowerNodes[3];
    for (int32 i = 0; i < 3; ++i) {
        EyeSockNodes[i]  = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(),      *FString::Printf(TEXT("EyeSocket%d"), i), CandelabraNode);
        EyeBallNodes[i]  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeBall%d"), i), EyeSockNodes[i]);
        EyeUpperNodes[i] = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeUpperLid%d"), i), EyeSockNodes[i]);
        EyeLowerNodes[i] = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeLowerLid%d"), i), EyeSockNodes[i]);
    }
    USCS_Node* CardFanRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("CardFanRoot"), RootNode);
    USCS_Node* CardFanNodes[10];
    for (int32 i = 0; i < 10; ++i) {
        CardFanNodes[i] = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), *FString::Printf(TEXT("CardFan%d"), i), CardFanRootNode);
    }

    // LeftScreenPivot is on player's left (+X_local = World -X), RightScreenPivot on player's right (-X_local = World +X)
    USCS_Node* LeftScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("LeftScreenPivot"), RootNode);
    USCS_Node* LeftScreenNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LeftScreenMesh"), LeftScreenPivotNode);
    USCS_Node* LeftWidgetNode = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("LeftScreenWidget"), LeftScreenNode);
    USCS_Node* RightScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("RightScreenPivot"), RootNode);
    USCS_Node* RightScreenNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightScreenMesh"), RightScreenPivotNode);
    USCS_Node* RightWidgetNode = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("RightScreenWidget"), RightScreenNode);

    USCS_Node* UsableBoxNode = DGRBP::AddSCSComponent(BP, UBoxComponent::StaticClass(), TEXT("CounterUsableCollider"), RootNode);
    USCS_Node* UsableNode = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("CounterUsable"));

    if (UStaticMeshComponent* BC = Cast<UStaticMeshComponent>(BaseNode->ComponentTemplate)) {
        BC->SetStaticMesh(BaseSM);
        BC->SetCollisionProfileName(TEXT("BlockAll"));
    }
    if (USceneComponent* LP = Cast<USceneComponent>(LidPivotNode->ComponentTemplate)) {
        LP->SetRelativeLocation(FVector(0.0f, 0.0f, 83.7f));
    }
    if (UStaticMeshComponent* LC = Cast<UStaticMeshComponent>(LidNode->ComponentTemplate)) {
        LC->SetStaticMesh(LidSM);
        LC->SetCollisionProfileName(TEXT("BlockAll"));
    }
    if (UStaticMeshComponent* TC = Cast<UStaticMeshComponent>(TrayNode->ComponentTemplate)) {
        TC->SetStaticMesh(TraySM);
        TC->SetRelativeLocation(FVector(0.0f, 0.0f, -3.0f));
        TC->SetRelativeRotation(FRotator(0.0f, 0.0f, 180.0f));
        TC->SetSimulatePhysics(false);
        TC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TC->SetVisibility(false, true);
    }
    // ShotGlass0..2 ordered LEFT -> CENTER -> RIGHT from seated player's view (+X_local = World -X = player's left!)
    const float ShotXs[3] = { 24.0f, 0.0f, -24.0f };
    USCS_Node* ShotNodes[3] = { Shot0Node, Shot1Node, Shot2Node };
    USCS_Node* LiqNodes[3] = { Liq0Node, Liq1Node, Liq2Node };
    USCS_Node* RingNodes[3] = { Ring0Node, Ring1Node, Ring2Node };
    USCS_Node* BadgeNodes[3] = { Badge0Node, Badge1Node, Badge2Node };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Cast<UStaticMeshComponent>(ShotNodes[i]->ComponentTemplate)) {
            SC->SetStaticMesh(ShotSM);
            SC->SetMaterial(1, EmptyGlassMat); // Hide baked static liquid; ShotLiquid{i} animates empty->full!
            SC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 1.2f));
            SC->SetSimulatePhysics(false);
            SC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        if (UStaticMeshComponent* LC = Cast<UStaticMeshComponent>(LiqNodes[i]->ComponentTemplate)) {
            LC->SetStaticMesh(CylinderSM);
            LC->SetMaterial(0, ShotLiquidMat);
            LC->SetRelativeLocation(FVector(0.0f, 0.0f, 4.25f));
            LC->SetRelativeScale3D(FVector(0.044f, 0.044f, 0.052f));
            LC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            LC->SetCastShadow(false);
        }
        if (UStaticMeshComponent* RC = Cast<UStaticMeshComponent>(RingNodes[i]->ComponentTemplate)) {
            RC->SetStaticMesh(PlaneSM);
            RC->SetMaterial(0, RingMat);
            RC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 1.45f));
            RC->SetRelativeScale3D(FVector(0.18f, 0.18f, 1.0f));
            RC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            RC->SetCastShadow(false);
            RC->SetVisibility(false);
        }
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(BadgeNodes[i]->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetWidgetClass(TSubclassOf<UUserWidget>(GlassBadgeWBP->GeneratedClass.Get()));
            WC->SetDrawSize(FVector2D(256.0f, 256.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true);
            WC->SetTwoSided(false);
            WC->SetBlendMode(EWidgetBlendMode::Transparent);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false);
            WC->SetVisibility(false);
            WC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 19.5f));
            WC->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(1.0f, 0.0625f, 0.0625f));
        }
    }
    // Candelabra sits on the Side-B lid face closer to the dwarf (Y=-23, X=+54), well forward of LeftScreen (Y=-6)
    // and clear of the tray (X<=38, Y>=-16). Yawed so all 3 eyes watch the seated dwarf.
    // Eye sockets match assets_src/data/dgr_eye_candelabra_spec.json (eye_sockets_ue_cm); eye i opens at FamRuleGauge >= i+1.
    if (UStaticMeshComponent* CC = Cast<UStaticMeshComponent>(CandelabraNode->ComponentTemplate)) {
        CC->SetStaticMesh(CandelabraSM);
        CC->SetRelativeLocation(FVector(54.0f, -23.0f, 0.0f));
        CC->SetRelativeRotation(FRotator(0.0f, -32.0f, 0.0f));
        CC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    const FVector EyeSocketLocs[3] = { FVector(10.0f, 0.0f, 14.0f), FVector(0.0f, 0.0f, 18.5f), FVector(-10.0f, 0.0f, 14.0f) };
    for (int32 i = 0; i < 3; ++i) {
        if (USceneComponent* ES = Cast<USceneComponent>(EyeSockNodes[i]->ComponentTemplate)) {
            ES->SetRelativeLocation(EyeSocketLocs[i]);
        }
        auto SetupEyePart = [](USCS_Node* N, UStaticMesh* SM) {
            if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(N->ComponentTemplate)) {
                C->SetStaticMesh(SM);   // materials come from the mesh asset (M_DGR_Eye_Ball / M_DGR_Eye_Lid)
                C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
        };
        SetupEyePart(EyeBallNodes[i], EyeBallSM);
        SetupEyePart(EyeUpperNodes[i], EyeLidUpperSM);
        SetupEyePart(EyeLowerNodes[i], EyeLidLowerSM);
    }
    // In-world 3D curved card fan positioned by the seated dwarf's right hand (negative X = right, clear of 1P hand)
    if (USceneComponent* CFR = Cast<USceneComponent>(CardFanRootNode->ComponentTemplate)) {
        CFR->SetRelativeLocation(FVector(-22.0f, -74.0f, 104.0f));
        CFR->SetRelativeRotation(FRotator(0.0f, -12.0f, 0.0f));
    }
    for (int32 i = 0; i < 10; ++i) {
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(CardFanNodes[i]->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetWidgetClass(TSubclassOf<UUserWidget>(Card3DWBP->GeneratedClass.Get()));
            WC->SetDrawSize(FVector2D(225.0f, 400.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true);
            WC->SetTwoSided(true);
            WC->SetBlendMode(EWidgetBlendMode::Transparent);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false);
            WC->SetVisibility(false);
            WC->SetRelativeRotation(FRotator(20.0f, -90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(0.036f));
        }
    }
    if (USceneComponent* LSP = Cast<USceneComponent>(LeftScreenPivotNode->ComponentTemplate)) {
        LSP->SetRelativeLocation(FVector(112.0f, 0.0f, 34.0f));
        LSP->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
    }
    if (UStaticMeshComponent* LSM = Cast<UStaticMeshComponent>(LeftScreenNode->ComponentTemplate)) {
        LSM->SetStaticMesh(ScreenSM);
        LSM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (USceneComponent* RSP = Cast<USceneComponent>(RightScreenPivotNode->ComponentTemplate)) {
        RSP->SetRelativeLocation(FVector(-112.0f, 0.0f, 34.0f));
        RSP->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
    }
    if (UStaticMeshComponent* RSM = Cast<UStaticMeshComponent>(RightScreenNode->ComponentTemplate)) {
        RSM->SetStaticMesh(ScreenSM);
        RSM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    auto ConfigureScreenWidget = [](USCS_Node* Node, UClass* WidgetCls) {
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(Node->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetWidgetClass(WidgetCls);
            WC->SetDrawSize(FVector2D(512.0f, 512.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true);
            WC->SetTwoSided(false);
            WC->SetBlendMode(EWidgetBlendMode::Opaque);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false);
            WC->SetVisibility(false);
            WC->SetRelativeLocation(FVector(0.0f, 1.05f, 29.0f));
            WC->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(1.0f, 0.053125f, 0.053125f));
        }
    };
    ConfigureScreenWidget(LeftWidgetNode, ScreenLeftWBP->GeneratedClass);
    ConfigureScreenWidget(RightWidgetNode, ScreenRightWBP->GeneratedClass);
    if (UBoxComponent* BoxC = Cast<UBoxComponent>(UsableBoxNode->ComponentTemplate)) {
        BoxC->SetBoxExtent(FVector(105.0f, 65.0f, 65.0f));
        BoxC->SetRelativeLocation(FVector(0.0f, -45.0f, 95.0f));
        BoxC->SetCollisionProfileName(TEXT("Useable"));
        BoxC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsableNode->ComponentTemplate)) {
        UC->SetCanUse(false);
        if (FTextProperty* PText = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) {
            PText->SetPropertyValue_InContainer(UC, FText::FromString(TEXT("Сесть за стойку")));
        }
        if (FIntProperty* PPrio = FindFProperty<FIntProperty>(UUsableComponentBase::StaticClass(), TEXT("Priority"))) {
            PPrio->SetPropertyValue_InContainer(UC, 10);
        }
    }

    UClass* TapsClass = BeerTapsBP->GeneratedClass;
    UClass* DrinksBoxClass = DrinksBoxStub->GeneratedClass;
    UClass* BartenderClass = BartenderStub->GeneratedClass;

    // Member variables
    DGRBP::AddVariable(BP, TEXT("bIsSideB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("BeerTaps"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, TapsClass), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("FlipAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("bVanillaBarHidden"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("HiddenSeasonalActors"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("LastFlipBlockedReason"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("ClearedGlassCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DiegeticScreenRefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("RepHoveredGlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepSelectedGlass0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassBroken0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassBroken1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassBroken2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("HoverLiftAlpha0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("HoverLiftAlpha1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("HoverLiftAlpha2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    // Eyeball trick gauge (0..3)
    DGRBP::AddVariable(BP, TEXT("RepFamRuleGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("EyeOpenAlpha0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("EyeOpenAlpha1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("EyeOpenAlpha2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    // Glass lifecycle: taken/disappear, empty appear + fill, chaotic untrackable shuffle
    DGRBP::AddVariable(BP, TEXT("GlassTaken0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassTaken1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassTaken2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("GlassScaleAlpha0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("GlassScaleAlpha1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("GlassScaleAlpha2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("GlassFillAlpha0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("GlassFillAlpha1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("GlassFillAlpha2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
    DGRBP::AddVariable(BP, TEXT("RefillSeqCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RefillElapsed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("99.0"));
    DGRBP::AddVariable(BP, TEXT("ShuffleSeqCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("ShuffleTimer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("bWantBadgeVis0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("bWantBadgeVis1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("bWantBadgeVis2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    // 3D curved card fan state
    DGRBP::AddVariable(BP, TEXT("FanHandCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("FanBattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("FanHasSeated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LocalHoveredCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("LocalSelectedCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("DiscardMarkedMask"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("CardFanRevealAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("FanCardCoinCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("FanCanAffordCardCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(BP, TEXT("CardLaunchIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("CardLaunchTimer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    for (int32 i = 0; i < 10; ++i) {
        DGRBP::AddVariable(BP, *FString::Printf(TEXT("CardPopAlpha%d"), i), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    }
    DGRBP::AddVariable(BP, TEXT("FanCardCanUse"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("FanCardSealed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""));

    // --- Function: HideVanillaBarMesh() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("HideVanillaBarMesh"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Actors"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = AStaticMeshActor::StaticClass();
        DGRBP::Exec(Entry, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Actors"), 560, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Actors")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 820, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetArr, ResetI);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Actors"), 1020, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1200, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1200, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1400, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1600, 0);
        DGRBP::Exec(ResetI, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1840, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 2060, 80);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetName->FindPin(TEXT("Object")));

        UK2Node_CallFunction* IsBar = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 2300, 80);
        DGRBP::Connect(GetName->GetReturnValuePin(), IsBar->FindPin(TEXT("A")));
        IsBar->FindPin(TEXT("B"))->DefaultValue = TEXT("SM_Bar_2");

        UK2Node_IfThenElse* BrMatch = DGRBP::AddBranch(G, 2540, 0);
        DGRBP::Exec(BrLoop, BrMatch, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsBar->GetReturnValuePin(), BrMatch->GetConditionPin());

        UK2Node_CallFunction* HideA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), 2800, -100);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), HideA->FindPin(UEdGraphSchema_K2::PN_Self));
        HideA->FindPin(TEXT("bNewHidden"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrMatch, HideA, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* NoCol = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorEnableCollision"), 3080, -100);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), NoCol->FindPin(UEdGraphSchema_K2::PN_Self));
        NoCol->FindPin(TEXT("bNewActorEnableCollision"))->DefaultValue = TEXT("false");
        DGRBP::Exec(HideA, NoCol);

        UK2Node_VariableSet* SetHid = DGRBP::AddVarSet(G, TEXT("bVanillaBarHidden"), 3380, -100);
        SetHid->FindPin(TEXT("bVanillaBarHidden"))->DefaultValue = TEXT("true");
        DGRBP::Exec(NoCol, SetHid);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3400, 140);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3620, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetHid, IncI);
        DGRBP::Exec(BrMatch, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- Function: IsSeasonalDecorExempt(Candidate: AActor*) -> bool ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsSeasonalDecorExempt"), Entry);
        UEdGraphPin* InActor = Entry->CreateUserDefinedPin(
            TEXT("Candidate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1500, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutEx = Res->CreateUserDefinedPin(
            TEXT("bExempt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);

        UK2Node_CallFunction* GetCls = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetObjectClass"), 220, -120);
        DGRBP::Connect(InActor, GetCls->FindPin(TEXT("Object")));
        UK2Node_CallFunction* IsChar = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("ClassIsChildOf"), 460, -120);
        DGRBP::Connect(GetCls->GetReturnValuePin(), IsChar->FindPin(TEXT("TestClass")));
        IsChar->FindPin(TEXT("ParentClass"))->DefaultObject = APlayerCharacter::StaticClass();

        UK2Node_CallFunction* GetName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 220, 100);
        DGRBP::Connect(InActor, GetName->FindPin(TEXT("Object")));

        const TArray<FString> Prefixes = {
            TEXT("BP_DGR_"),
            TEXT("BP_SpaceRig_Bar"),
            TEXT("BP_DrinksBox"),
            TEXT("BP_TipJar"),
            TEXT("SM_Bar_2"),
            TEXT("SM_SpaceRigBase"),
            TEXT("InitSpacerig"),
            TEXT("Jukebox"),
            TEXT("BP_Jukebox")
        };

        TArray<UEdGraphPin*> Checks;
        Checks.Add(IsChar->GetReturnValuePin());
        for (int32 i = 0; i < Prefixes.Num(); ++i) {
            UK2Node_CallFunction* SW = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), 480, 60 + i * 100);
            DGRBP::Connect(GetName->GetReturnValuePin(), SW->FindPin(TEXT("SourceString")));
            SW->FindPin(TEXT("InPrefix"))->DefaultValue = Prefixes[i];
            SW->FindPin(TEXT("SearchCase"))->DefaultValue = TEXT("IgnoreCase");
            Checks.Add(SW->GetReturnValuePin());
        }
        const TCHAR* ExemptSubstrings[2] = { TEXT("Light"), TEXT("PostProcess") };
        for (int32 i = 0; i < 2; ++i) {
            UK2Node_CallFunction* Ct = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 480, 60 + (Prefixes.Num() + i) * 100);
            DGRBP::Connect(GetName->GetReturnValuePin(), Ct->FindPin(TEXT("SearchIn")));
            Ct->FindPin(TEXT("Substring"))->DefaultValue = ExemptSubstrings[i];
            Ct->FindPin(TEXT("bUseCase"))->DefaultValue = TEXT("false");
            Checks.Add(Ct->GetReturnValuePin());
        }

        UEdGraphPin* Any = WireOrChain(G, Checks, 760, 200);
        DGRBP::Connect(Any, OutEx);
        DGRBP::Exec(Entry, Res);
    }

    // --- Function: SetSeasonalDecorHidden(bHide: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetSeasonalDecorHidden"), Entry);
        UEdGraphPin* InHide = Entry->CreateUserDefinedPin(
            TEXT("bHide"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Overlap"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_IfThenElse* BrHide = DGRBP::AddBranch(G, 260, 0);
        DGRBP::Exec(Entry, BrHide);
        DGRBP::Connect(InHide, BrHide->GetConditionPin());

        // TRUE branch: BoxOverlapActors in Tabletop zone & Backroom zone
        {
            UK2Node_MakeArray* ObjTypes = DGRBP::SpawnNode<UK2Node_MakeArray>(G, 320, -440);
            ObjTypes->NumInputs = 3;
            ObjTypes->AllocateDefaultPins();
            ObjTypes->Pins[1]->DefaultValue = TEXT("ObjectTypeQuery1"); // WorldStatic
            ObjTypes->Pins[2]->DefaultValue = TEXT("ObjectTypeQuery2"); // WorldDynamic
            ObjTypes->Pins[3]->DefaultValue = TEXT("ObjectTypeQuery4"); // PhysicsBody

            UK2Node_CallFunction* Ov1 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("BoxOverlapActors"), 560, -240);
            Ov1->FindPin(TEXT("BoxPos"))->DefaultValue = TEXT("2330.0,-715.0,-607.5");
            Ov1->FindPin(TEXT("BoxExtent"))->DefaultValue = TEXT("160.0,85.0,87.5");
            DGRBP::Connect(ObjTypes->GetOutputPin(), Ov1->FindPin(TEXT("ObjectTypes")));
            Ov1->FindPin(TEXT("ActorClassFilter"))->DefaultObject = AActor::StaticClass();
            DGRBP::Exec(BrHide, Ov1, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetOv = DGRBP::AddLocalVarSet(G, G, TEXT("L_Overlap"), 880, -240);
            DGRBP::Connect(Ov1->FindPin(TEXT("OutActors")), SetOv->FindPin(TEXT("L_Overlap")));
            DGRBP::Exec(Ov1, SetOv);

            UK2Node_CallFunction* Ov2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("BoxOverlapActors"), 1140, -240);
            Ov2->FindPin(TEXT("BoxPos"))->DefaultValue = TEXT("2050.0,-840.0,-610.0");
            Ov2->FindPin(TEXT("BoxExtent"))->DefaultValue = TEXT("100.0,80.0,120.0");
            DGRBP::Connect(ObjTypes->GetOutputPin(), Ov2->FindPin(TEXT("ObjectTypes")));
            Ov2->FindPin(TEXT("ActorClassFilter"))->DefaultObject = AActor::StaticClass();
            DGRBP::Exec(SetOv, Ov2);

            UK2Node_VariableGet* GetOv = DGRBP::AddLocalVarGet(G, G, TEXT("L_Overlap"), 1380, -100);
            UK2Node_CallArrayFunction* AppendOv = DGRBP::AddArrayCall(G, TEXT("Array_Append"), 1480, -240);
            DGRBP::Connect(GetOv->FindPin(TEXT("L_Overlap")), AppendOv->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(Ov2->FindPin(TEXT("OutActors")), AppendOv->FindPin(TEXT("SourceArray")));
            DGRBP::Exec(Ov2, AppendOv);

            UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1740, -240);
            ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(AppendOv, ResetI);

            UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1960, -100);
            DGRBP::Connect(GetOv->FindPin(TEXT("L_Overlap")), ArrLen->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1960, -180);
            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2160, -140);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
            DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2360, -240);
            DGRBP::Exec(ResetI, BrLoop);
            DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

            UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2600, -140);
            DGRBP::Connect(GetOv->FindPin(TEXT("L_Overlap")), ArrGet->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

            UK2Node_CallFunction* IsEx = DGRBP::AddSelfCall(G, TEXT("IsSeasonalDecorExempt"), 2860, -240);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), IsEx->FindPin(TEXT("Candidate")));
            DGRBP::Exec(BrLoop, IsEx, UEdGraphSchema_K2::PN_Then);

            UK2Node_IfThenElse* BrEx = DGRBP::AddBranch(G, 3140, -240);
            DGRBP::Exec(IsEx, BrEx);
            DGRBP::Connect(IsEx->FindPin(TEXT("bExempt")), BrEx->GetConditionPin());

            UK2Node_VariableGet* GetHidArr = DGRBP::AddVarGet(G, TEXT("HiddenSeasonalActors"), 3340, -100);
            UK2Node_CallArrayFunction* AddUniq = DGRBP::AddArrayCall(G, TEXT("Array_AddUnique"), 3420, -240);
            DGRBP::Connect(GetHidArr->FindPin(TEXT("HiddenSeasonalActors")), AddUniq->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), AddUniq->FindPin(TEXT("NewItem")));
            DGRBP::Exec(BrEx, AddUniq, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* HideA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), 3680, -240);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), HideA->FindPin(UEdGraphSchema_K2::PN_Self));
            HideA->FindPin(TEXT("bNewHidden"))->DefaultValue = TEXT("true");
            DGRBP::Exec(AddUniq, HideA);

            UK2Node_CallFunction* NoCol = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorEnableCollision"), 3960, -240);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), NoCol->FindPin(UEdGraphSchema_K2::PN_Self));
            NoCol->FindPin(TEXT("bNewActorEnableCollision"))->DefaultValue = TEXT("false");
            DGRBP::Exec(HideA, NoCol);

            UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4160, -80);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
            AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4360, -240);
            DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(NoCol, IncI);
            DGRBP::Exec(BrEx, IncI, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(IncI, BrLoop);
        }

        // FALSE branch: Restore all HiddenSeasonalActors & clear array
        {
            UK2Node_VariableSet* ResetI2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 560, 260);
            ResetI2->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(BrHide, ResetI2, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetHidArr2 = DGRBP::AddVarGet(G, TEXT("HiddenSeasonalActors"), 780, 420);
            UK2Node_CallArrayFunction* ArrLen2 = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 980, 420);
            DGRBP::Connect(GetHidArr2->FindPin(TEXT("HiddenSeasonalActors")), ArrLen2->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GetI2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 980, 340);
            UK2Node_CallFunction* Less2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1180, 380);
            DGRBP::Connect(GetI2->FindPin(TEXT("L_Idx")), Less2->FindPin(TEXT("A")));
            DGRBP::Connect(ArrLen2->GetReturnValuePin(), Less2->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrLoop2 = DGRBP::AddBranch(G, 1380, 260);
            DGRBP::Exec(ResetI2, BrLoop2);
            DGRBP::Connect(Less2->GetReturnValuePin(), BrLoop2->GetConditionPin());

            UK2Node_CallArrayFunction* ArrClr = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1640, 460);
            DGRBP::Connect(GetHidArr2->FindPin(TEXT("HiddenSeasonalActors")), ArrClr->FindPin(TEXT("TargetArray")));
            DGRBP::Exec(BrLoop2, ArrClr, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallArrayFunction* ArrGet2 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1640, 320);
            DGRBP::Connect(GetHidArr2->FindPin(TEXT("HiddenSeasonalActors")), ArrGet2->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GetI2->FindPin(TEXT("L_Idx")), ArrGet2->FindPin(TEXT("Index")));

            UK2Node_CallFunction* ValidA = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1880, 340);
            DGRBP::Connect(ArrGet2->FindPin(TEXT("Item")), ValidA->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrVal = DGRBP::AddBranch(G, 2080, 260);
            DGRBP::Exec(BrLoop2, BrVal, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValidA->GetReturnValuePin(), BrVal->GetConditionPin());

            UK2Node_CallFunction* ShowA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), 2340, 200);
            DGRBP::Connect(ArrGet2->FindPin(TEXT("Item")), ShowA->FindPin(UEdGraphSchema_K2::PN_Self));
            ShowA->FindPin(TEXT("bNewHidden"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrVal, ShowA, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* EnCol = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorEnableCollision"), 2620, 200);
            DGRBP::Connect(ArrGet2->FindPin(TEXT("Item")), EnCol->FindPin(UEdGraphSchema_K2::PN_Self));
            EnCol->FindPin(TEXT("bNewActorEnableCollision"))->DefaultValue = TEXT("true");
            DGRBP::Exec(ShowA, EnCol);

            UK2Node_CallFunction* AddI2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2860, 380);
            DGRBP::Connect(GetI2->FindPin(TEXT("L_Idx")), AddI2->FindPin(TEXT("A")));
            AddI2->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* IncI2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3060, 260);
            DGRBP::Connect(AddI2->GetReturnValuePin(), IncI2->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(EnCol, IncI2);
            DGRBP::Exec(BrVal, IncI2, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(IncI2, BrLoop2);
        }
    }

    // --- Function: SetDrinksBoxesHidden(bHide: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetDrinksBoxesHidden"), Entry);
        UEdGraphPin* InHide = Entry->CreateUserDefinedPin(
            TEXT("bHide"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Boxes"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = DrinksBoxClass;
        DGRBP::Exec(Entry, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Boxes"), 560, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Boxes")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 820, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetArr, ResetI);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Boxes"), 1020, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1200, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1200, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1400, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1600, 0);
        DGRBP::Exec(ResetI, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1840, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* HideA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), 2100, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), HideA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InHide, HideA->FindPin(TEXT("bNewHidden")));
        DGRBP::Exec(BrLoop, HideA, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* NotHide = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2300, 140);
        DGRBP::Connect(InHide, NotHide->FindPin(TEXT("A")));

        UK2Node_CallFunction* ColA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorEnableCollision"), 2440, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), ColA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NotHide->GetReturnValuePin(), ColA->FindPin(TEXT("bNewActorEnableCollision")));
        DGRBP::Exec(HideA, ColA);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2680, 140);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2880, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(ColA, IncI);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- Function: ClearStandingGlasses() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ClearStandingGlasses"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Boxes"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 260, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = DrinksBoxClass;
        DGRBP::Exec(Entry, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Boxes"), 560, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Boxes")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 820, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ResetC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cnt"), 1020, 0);
        ResetC->FindPin(TEXT("L_Cnt"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetArr, ResetI);
        DGRBP::Exec(ResetI, ResetC);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Boxes"), 1220, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1400, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1400, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1600, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1800, 0);
        DGRBP::Exec(ResetC, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableGet* GetCEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), 2020, 240);
        UK2Node_VariableSet* SetClr = DGRBP::AddVarSet(G, TEXT("ClearedGlassCount"), 2200, 240);
        DGRBP::Connect(GetCEnd->FindPin(TEXT("L_Cnt")), SetClr->FindPin(TEXT("ClearedGlassCount")));
        DGRBP::Exec(BrLoop, SetClr, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2040, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastBox = DGRBP::AddCast(G, DrinksBoxClass, 2280, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBox->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastBox, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetDrink = DGRBP::AddVarGet(G, TEXT("DrinkableActor"), 2540, 100, DrinksBoxClass);
        DGRBP::Connect(CastBox->GetCastResultPin(), GetDrink->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValDrink = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2760, 100);
        DGRBP::Connect(GetDrink->FindPin(TEXT("DrinkableActor")), ValDrink->FindPin(TEXT("Object")));

        UK2Node_IfThenElse* BrDrink = DGRBP::AddBranch(G, 2960, 0);
        DGRBP::Exec(CastBox, BrDrink);
        DGRBP::Connect(ValDrink->GetReturnValuePin(), BrDrink->GetConditionPin());

        UK2Node_CallFunction* Destr = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_DestroyActor"), 3200, -80);
        DGRBP::Connect(GetDrink->FindPin(TEXT("DrinkableActor")), Destr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrDrink, Destr, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetCB = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), 3400, 40);
        UK2Node_CallFunction* AddC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3540, 40);
        DGRBP::Connect(GetCB->FindPin(TEXT("L_Cnt")), AddC->FindPin(TEXT("A")));
        AddC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cnt"), 3720, -80);
        DGRBP::Connect(AddC->GetReturnValuePin(), IncC->FindPin(TEXT("L_Cnt")));
        DGRBP::Exec(Destr, IncC);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3900, 140);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4100, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(IncC, IncI);
        DGRBP::Exec(BrDrink, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastBox, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- Function: CanFlipToSideB() -> bool ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CanFlipToSideB"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Boxes"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CanFlip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3900, 260);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(
            TEXT("bCanFlip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);

        UK2Node_VariableSet* ClrReason = DGRBP::AddVarSet(G, TEXT("LastFlipBlockedReason"), 240, 0);
        ClrReason->FindPin(TEXT("LastFlipBlockedReason"))->DefaultValue = TEXT("");
        DGRBP::Exec(Entry, ClrReason);

        UK2Node_VariableSet* InitCan = DGRBP::AddLocalVarSet(G, G, TEXT("L_CanFlip"), 520, 0);
        InitCan->FindPin(TEXT("L_CanFlip"))->DefaultValue = TEXT("true");
        DGRBP::Exec(ClrReason, InitCan);

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 780, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = DrinksBoxClass;
        DGRBP::Exec(InitCan, GetAll);

        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Boxes"), 1080, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Boxes")));
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1320, 0);
        ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetArr, ResetI);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Boxes"), 1520, 160);
        // Active mug pour check via BeerTaps->TapMode == 1 (standing finished mugs have State==1 and are cleared by ClearStandingGlasses)
        UK2Node_VariableGet* GetTapsC = DGRBP::AddVarGet(G, TEXT("BeerTaps"), 1200, -100);
        UK2Node_CallFunction* ValTapsC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1380, -100);
        DGRBP::Connect(GetTapsC->FindPin(TEXT("BeerTaps")), ValTapsC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTapsC = DGRBP::AddBranch(G, 1560, 0);
        DGRBP::Exec(ResetI, BrTapsC);
        DGRBP::Connect(ValTapsC->GetReturnValuePin(), BrTapsC->GetConditionPin());

        UK2Node_VariableGet* GetTapM = DGRBP::AddVarGet(G, TEXT("TapMode"), 1760, -140, TapsClass);
        DGRBP::Connect(GetTapsC->FindPin(TEXT("BeerTaps")), GetTapM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsTapPour = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1960, -140);
        DGRBP::Connect(GetTapM->FindPin(TEXT("TapMode")), IsTapPour->FindPin(TEXT("A")));
        IsTapPour->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_IfThenElse* BrTapPour = DGRBP::AddBranch(G, 2140, -80);
        DGRBP::Exec(BrTapsC, BrTapPour, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsTapPour->GetReturnValuePin(), BrTapPour->GetConditionPin());

        UK2Node_VariableSet* SetFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_CanFlip"), 2380, -140);
        SetFalse->FindPin(TEXT("L_CanFlip"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrTapPour, SetFalse, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetReas = DGRBP::AddVarSet(G, TEXT("LastFlipBlockedReason"), 2620, -140);
        SetReas->FindPin(TEXT("LastFlipBlockedReason"))->DefaultValue = TEXT("Дождитесь окончания разлива");
        DGRBP::Exec(SetFalse, SetReas);

        {
            UK2Node_VariableGet* GetCanEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_CanFlip"), 2340, 260);
            UK2Node_IfThenElse* BrStillOk = DGRBP::AddBranch(G, 2520, 260);
            DGRBP::Exec(BrTapsC, BrStillOk, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrTapPour, BrStillOk, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetReas, BrStillOk);
            DGRBP::Connect(GetCanEnd->FindPin(TEXT("L_CanFlip")), BrStillOk->GetConditionPin());

            UK2Node_CallFunction* FindBar = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 2760, 260);
            FindBar->FindPin(TEXT("ActorClass"))->DefaultObject = ASpaceRigBar::StaticClass();
            DGRBP::Exec(BrStillOk, FindBar, UEdGraphSchema_K2::PN_Then);

            UK2Node_DynamicCast* CastBar = DGRBP::AddCast(G, ASpaceRigBar::StaticClass(), 3020, 260);
            DGRBP::Connect(FindBar->GetReturnValuePin(), CastBar->GetCastSourcePin());
            DGRBP::Exec(FindBar, CastBar);

            // Active pouring check (independent of open UI_Bar_OrderMenu customer state):
            // Pouring is in progress iff slots are occupied (< 4 available) while no finished drinks are standing yet.
            UK2Node_CallFunction* CallAvail = DGRBP::AddCall(G, ASpaceRigBar::StaticClass(), TEXT("GetAvailableDrinkableSlots"), 3240, 380);
            DGRBP::Connect(CastBar->GetCastResultPin(), CallAvail->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* CallHasUnc = DGRBP::AddCall(G, ASpaceRigBar::StaticClass(), TEXT("HasUnclaimedDrinkables"), 3240, 480);
            DGRBP::Connect(CastBar->GetCastResultPin(), CallHasUnc->FindPin(UEdGraphSchema_K2::PN_Self));

            UK2Node_CallFunction* AllFree = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 3460, 380);
            DGRBP::Connect(CallAvail->GetReturnValuePin(), AllFree->FindPin(TEXT("A")));
            AllFree->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

            UK2Node_CallFunction* OrOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 3580, 430);
            DGRBP::Connect(AllFree->GetReturnValuePin(), OrOk->FindPin(TEXT("A")));
            DGRBP::Connect(CallHasUnc->GetReturnValuePin(), OrOk->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrBarOk = DGRBP::AddBranch(G, 3680, 260);
            DGRBP::Exec(CastBar, BrBarOk);
            DGRBP::Connect(OrOk->GetReturnValuePin(), BrBarOk->GetConditionPin());

            UK2Node_VariableSet* SetFalse2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_CanFlip"), 3680, 480);
            SetFalse2->FindPin(TEXT("L_CanFlip"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrBarOk, SetFalse2, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableSet* SetReas2 = DGRBP::AddVarSet(G, TEXT("LastFlipBlockedReason"), 3680, 600);
            SetReas2->FindPin(TEXT("LastFlipBlockedReason"))->DefaultValue = TEXT("Дождитесь окончания разлива");
            DGRBP::Exec(SetFalse2, SetReas2);

            UK2Node_VariableGet* GetCanRet = DGRBP::AddLocalVarGet(G, G, TEXT("L_CanFlip"), 3720, 140);
            DGRBP::Connect(GetCanRet->FindPin(TEXT("L_CanFlip")), OutCan);
            DGRBP::Exec(BrStillOk, Res, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CastBar, Res, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(BrBarOk, Res, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetReas2, Res);
        }
    }

    // --- OnRep_bIsSideB ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_bIsSideB"), Entry, OutErr);
        if (!G) return nullptr;
        {
            UK2Node_VariableGet* GetSide = DGRBP::AddVarGet(G, TEXT("bIsSideB"), 220, 140);

            UK2Node_CallFunction* CallDec = DGRBP::AddSelfCall(G, TEXT("SetSeasonalDecorHidden"), 440, 0);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), CallDec->FindPin(TEXT("bHide")));
            DGRBP::Exec(Entry, CallDec);

            UK2Node_CallFunction* CallBoxes = DGRBP::AddSelfCall(G, TEXT("SetDrinksBoxesHidden"), 740, 0);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), CallBoxes->FindPin(TEXT("bHide")));
            DGRBP::Exec(CallDec, CallBoxes);

            UK2Node_VariableGet* GetTray = DGRBP::AddVarGet(G, TEXT("TrayMesh"), 960, 140);
            UK2Node_CallFunction* VisTray = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 1080, 0);
            DGRBP::Connect(GetTray->FindPin(TEXT("TrayMesh")), VisTray->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), VisTray->FindPin(TEXT("bNewVisibility")));
            VisTray->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
            DGRBP::Exec(CallBoxes, VisTray);

            UK2Node_VariableGet* GetCU = DGRBP::AddVarGet(G, TEXT("CounterUsable"), 1320, 140);
            UK2Node_CallFunction* SetCU = DGRBP::AddCall(G, UInstantUsable::StaticClass(), TEXT("SetCanUse"), 1440, 0);
            DGRBP::Connect(GetCU->FindPin(TEXT("CounterUsable")), SetCU->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), SetCU->FindPin(TEXT("CanUse")));
            DGRBP::Exec(VisTray, SetCU);

            // Toggle CounterUsableCollider collision (re-bind native "Useable" profile at runtime in Side B, NoCollision in Side A)
            UK2Node_VariableGet* GetCCol = DGRBP::AddVarGet(G, TEXT("CounterUsableCollider"), 1660, 160);
            UK2Node_IfThenElse* BrCCol = DGRBP::AddBranch(G, 1720, 0);
            DGRBP::Exec(SetCU, BrCCol);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), BrCCol->GetConditionPin());

            UK2Node_CallFunction* SetProf = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), 1920, -80);
            DGRBP::Connect(GetCCol->FindPin(TEXT("CounterUsableCollider")), SetProf->FindPin(UEdGraphSchema_K2::PN_Self));
            SetProf->FindPin(TEXT("InCollisionProfileName"))->DefaultValue = TEXT("Useable");
            SetProf->FindPin(TEXT("bUpdateOverlaps"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrCCol, SetProf, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* ColOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 2160, -80);
            DGRBP::Connect(GetCCol->FindPin(TEXT("CounterUsableCollider")), ColOn->FindPin(UEdGraphSchema_K2::PN_Self));
            ColOn->FindPin(TEXT("NewType"))->DefaultValue = TEXT("QueryOnly");
            DGRBP::Exec(SetProf, ColOn);

            UK2Node_CallFunction* ColOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 1980, 100);
            DGRBP::Connect(GetCCol->FindPin(TEXT("CounterUsableCollider")), ColOff->FindPin(UEdGraphSchema_K2::PN_Self));
            ColOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
            DGRBP::Exec(BrCCol, ColOff, UEdGraphSchema_K2::PN_Else);

            // Toggle diegetic 3D WidgetComponents visibility and trigger event-driven render update on Side B
            // (placed before FindBar so screen visibility/redraw is never skipped when ASpaceRigBar is absent)
            UK2Node_VariableGet* GetLW = DGRBP::AddVarGet(G, TEXT("LeftScreenWidget"), 2160, 140);
            UK2Node_CallFunction* SetLWVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2280, 0);
            DGRBP::Connect(GetLW->FindPin(TEXT("LeftScreenWidget")), SetLWVis->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), SetLWVis->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(ColOn, SetLWVis);
            DGRBP::Exec(ColOff, SetLWVis);

            UK2Node_VariableGet* GetRW = DGRBP::AddVarGet(G, TEXT("RightScreenWidget"), 2440, 140);
            UK2Node_CallFunction* SetRWVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2560, 0);
            DGRBP::Connect(GetRW->FindPin(TEXT("RightScreenWidget")), SetRWVis->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), SetRWVis->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetLWVis, SetRWVis);

            UK2Node_IfThenElse* BrRedraw = DGRBP::AddBranch(G, 2780, 0);
            DGRBP::Exec(SetRWVis, BrRedraw);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), BrRedraw->GetConditionPin());

            UK2Node_CallFunction* UpdL = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 2980, -60);
            DGRBP::Connect(GetLW->FindPin(TEXT("LeftScreenWidget")), UpdL->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* UpdR = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 3240, -60);
            DGRBP::Connect(GetRW->FindPin(TEXT("RightScreenWidget")), UpdR->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrRedraw, UpdL, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(UpdL, UpdR);

            // When returning to Side A, hide ShotRing0..2, GlassBadge0..2 & CardFan0..9 immediately and clear desired badge flags
            UEdGraphNode* HideTail = BrRedraw;
            FName HidePin = UEdGraphSchema_K2::PN_Else;
            for (int32 i = 0; i < 3; ++i) {
                const FString RN = FString::Printf(TEXT("ShotRing%d"), i);
                const FString BN = FString::Printf(TEXT("GlassBadge%d"), i);
                const FString WN = FString::Printf(TEXT("bWantBadgeVis%d"), i);
                UK2Node_VariableSet* ClrW = DGRBP::AddVarSet(G, *WN, 2860 + i * 240, 120);
                ClrW->FindPin(*WN)->DefaultValue = TEXT("false");
                DGRBP::Exec(HideTail, ClrW, HidePin);
                UK2Node_CallFunction* HR = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2980 + i * 240, 120);
                DGRBP::Connect(DGRBP::AddVarGet(G, *RN, 2900 + i * 240, 220)->FindPin(*RN), HR->FindPin(UEdGraphSchema_K2::PN_Self));
                HR->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
                DGRBP::Exec(ClrW, HR);
                UK2Node_CallFunction* HB = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 3100 + i * 240, 120);
                DGRBP::Connect(DGRBP::AddVarGet(G, *BN, 3020 + i * 240, 220)->FindPin(*BN), HB->FindPin(UEdGraphSchema_K2::PN_Self));
                HB->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
                DGRBP::Exec(HR, HB);
                HideTail = HB;
                HidePin = UEdGraphSchema_K2::PN_Then;
            }
            for (int32 i = 0; i < 10; ++i) {
                const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
                UK2Node_CallFunction* HCF = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 3700 + i * 160, 120);
                DGRBP::Connect(DGRBP::AddVarGet(G, *CFN, 3620 + i * 160, 220)->FindPin(*CFN), HCF->FindPin(UEdGraphSchema_K2::PN_Self));
                HCF->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
                DGRBP::Exec(HideTail, HCF, HidePin);
                HideTail = HCF;
                HidePin = UEdGraphSchema_K2::PN_Then;
            }

            UK2Node_CallFunction* FindBar = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 4800, 0);
            FindBar->FindPin(TEXT("ActorClass"))->DefaultObject = ASpaceRigBar::StaticClass();
            DGRBP::Exec(UpdR, FindBar);
            DGRBP::Exec(HideTail, FindBar, HidePin);

            UK2Node_DynamicCast* CastBar = DGRBP::AddCast(G, ASpaceRigBar::StaticClass(), 5020, 0);
            DGRBP::Connect(FindBar->GetReturnValuePin(), CastBar->GetCastSourcePin());
            DGRBP::Exec(FindBar, CastBar);

            UK2Node_VariableGet* GetBU = DGRBP::AddVarGet(G, TEXT("BarUsable"), 5240, 140, ASpaceRigBar::StaticClass());
            DGRBP::Connect(CastBar->GetCastResultPin(), GetBU->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValBU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5400, 140);
            DGRBP::Connect(GetBU->FindPin(TEXT("BarUsable")), ValBU->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBU = DGRBP::AddBranch(G, 5480, 0);
            DGRBP::Exec(CastBar, BrBU);
            DGRBP::Connect(ValBU->GetReturnValuePin(), BrBU->GetConditionPin());

            UK2Node_CallFunction* NotSide = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 5480, 220);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), NotSide->FindPin(TEXT("A")));

            UK2Node_CallFunction* SetBU = DGRBP::AddCall(G, UInstantUsable::StaticClass(), TEXT("SetCanUse"), 5780, 0);
            DGRBP::Connect(GetBU->FindPin(TEXT("BarUsable")), SetBU->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(NotSide->GetReturnValuePin(), SetBU->FindPin(TEXT("CanUse")));
            DGRBP::Exec(BrBU, SetBU, UEdGraphSchema_K2::PN_Then);

            // Also disable/restore vanilla ASpaceRigBar::BarUsableCollider directly (re-binding native "Useable" profile on Side A!)
            UK2Node_VariableGet* GetBBox = DGRBP::AddVarGet(G, TEXT("BarUsableCollider"), 5960, 140, ASpaceRigBar::StaticClass());
            DGRBP::Connect(CastBar->GetCastResultPin(), GetBBox->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValBBox = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6120, 140);
            DGRBP::Connect(GetBBox->FindPin(TEXT("BarUsableCollider")), ValBBox->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrValBBox = DGRBP::AddBranch(G, 6200, 0);
            DGRBP::Exec(SetBU, BrValBBox);
            DGRBP::Exec(BrBU, BrValBBox, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(ValBBox->GetReturnValuePin(), BrValBBox->GetConditionPin());

            UK2Node_IfThenElse* BrBBox = DGRBP::AddBranch(G, 6440, 0);
            DGRBP::Exec(BrValBBox, BrBBox, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), BrBBox->GetConditionPin());
            UK2Node_CallFunction* BBoxOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 6680, -80);
            DGRBP::Connect(GetBBox->FindPin(TEXT("BarUsableCollider")), BBoxOff->FindPin(UEdGraphSchema_K2::PN_Self));
            BBoxOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
            DGRBP::Exec(BrBBox, BBoxOff, UEdGraphSchema_K2::PN_Then);
            UK2Node_CallFunction* BBoxProf = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), 6680, 100);
            DGRBP::Connect(GetBBox->FindPin(TEXT("BarUsableCollider")), BBoxProf->FindPin(UEdGraphSchema_K2::PN_Self));
            BBoxProf->FindPin(TEXT("InCollisionProfileName"))->DefaultValue = TEXT("Useable");
            BBoxProf->FindPin(TEXT("bUpdateOverlaps"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrBBox, BBoxProf, UEdGraphSchema_K2::PN_Else);
            UK2Node_CallFunction* BBoxOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 6960, 100);
            DGRBP::Connect(GetBBox->FindPin(TEXT("BarUsableCollider")), BBoxOn->FindPin(UEdGraphSchema_K2::PN_Self));
            BBoxOn->FindPin(TEXT("NewType"))->DefaultValue = TEXT("QueryOnly");
            DGRBP::Exec(BBoxProf, BBoxOn);
        }
    }

    // --- Function: SetHoveredGlass(HoveredIdx: int32, Selected0Idx: int32) (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetHoveredGlass"), Entry);
        UEdGraphPin* InH = Entry->CreateUserDefinedPin(TEXT("HoveredIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InS = Entry->CreateUserDefinedPin(TEXT("Selected0Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableSet* SetH = DGRBP::AddVarSet(G, TEXT("RepHoveredGlassIdx"), 280, 0);
        DGRBP::Connect(InH, SetH->FindPin(TEXT("RepHoveredGlassIdx")));
        UK2Node_VariableSet* SetS = DGRBP::AddVarSet(G, TEXT("RepSelectedGlass0"), 540, 0);
        DGRBP::Connect(InS, SetS->FindPin(TEXT("RepSelectedGlass0")));
        DGRBP::Exec(Entry, SetH);
        DGRBP::Exec(SetH, SetS);
    }

    // --- Functions: OnRep_RefillSeqCount / TriggerGlassRefill / OnRep_ShuffleSeqCount / TriggerChaosShuffle / SetGlassesTaken ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_RefillSeqCount"), Entry, OutErr);
        if (!G) return nullptr;
        UK2Node_VariableSet* SetEl = DGRBP::AddVarSet(G, TEXT("RefillElapsed"), 200, 0);
        SetEl->FindPin(TEXT("RefillElapsed"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(Entry, SetEl);
        UEdGraphNode* Prev = SetEl;
        for (int32 i = 0; i < 3; ++i) {
            const FString SN = FString::Printf(TEXT("GlassScaleAlpha%d"), i);
            const FString FN = FString::Printf(TEXT("GlassFillAlpha%d"), i);
            UK2Node_VariableSet* SetS = DGRBP::AddVarSet(G, *SN, 420 + i * 360, 0);
            SetS->FindPin(*SN)->DefaultValue = TEXT("0.0");
            UK2Node_VariableSet* SetF = DGRBP::AddVarSet(G, *FN, 600 + i * 360, 0);
            SetF->FindPin(*FN)->DefaultValue = TEXT("0.0");
            DGRBP::Exec(Prev, SetS);
            DGRBP::Exec(SetS, SetF);
            Prev = SetF;
        }
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TriggerGlassRefill"), Entry);
        UEdGraphNode* Prev = Entry;
        for (int32 i = 0; i < 3; ++i) {
            const FString TN = FString::Printf(TEXT("GlassTaken%d"), i);
            UK2Node_VariableSet* ClrT = DGRBP::AddVarSet(G, *TN, 180 + i * 180, 0);
            ClrT->FindPin(*TN)->DefaultValue = TEXT("false");
            DGRBP::Exec(Prev, ClrT);
            Prev = ClrT;
        }
        UK2Node_VariableGet* GetSeq = DGRBP::AddVarGet(G, TEXT("RefillSeqCount"), 740, 120);
        UK2Node_CallFunction* IncSeq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 880, 120);
        DGRBP::Connect(GetSeq->FindPin(TEXT("RefillSeqCount")), IncSeq->FindPin(TEXT("A")));
        IncSeq->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSeq = DGRBP::AddVarSet(G, TEXT("RefillSeqCount"), 880, 0);
        DGRBP::Connect(IncSeq->GetReturnValuePin(), SetSeq->FindPin(TEXT("RefillSeqCount")));
        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_RefillSeqCount"), 1140, 0);
        DGRBP::Exec(Prev, SetSeq);
        DGRBP::Exec(SetSeq, CallRep);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_ShuffleSeqCount"), Entry, OutErr);
        if (!G) return nullptr;
        UK2Node_VariableSet* SetTm = DGRBP::AddVarSet(G, TEXT("ShuffleTimer"), 200, 0);
        SetTm->FindPin(TEXT("ShuffleTimer"))->DefaultValue = TEXT("1.05");
        DGRBP::Exec(Entry, SetTm);
        UEdGraphNode* Prev = SetTm;
        for (int32 i = 0; i < 3; ++i) {
            const FString BN = FString::Printf(TEXT("GlassBadge%d"), i);
            UK2Node_CallFunction* HideB = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 420 + i * 240, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, *BN, 360 + i * 240, 120)->FindPin(*BN), HideB->FindPin(UEdGraphSchema_K2::PN_Self));
            HideB->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Prev, HideB);
            Prev = HideB;
        }
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TriggerChaosShuffle"), Entry);
        UK2Node_VariableGet* GetSeq = DGRBP::AddVarGet(G, TEXT("ShuffleSeqCount"), 140, 120);
        UK2Node_CallFunction* IncSeq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 280, 120);
        DGRBP::Connect(GetSeq->FindPin(TEXT("ShuffleSeqCount")), IncSeq->FindPin(TEXT("A")));
        IncSeq->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSeq = DGRBP::AddVarSet(G, TEXT("ShuffleSeqCount"), 320, 0);
        DGRBP::Connect(IncSeq->GetReturnValuePin(), SetSeq->FindPin(TEXT("ShuffleSeqCount")));
        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_ShuffleSeqCount"), 580, 0);
        DGRBP::Exec(Entry, SetSeq);
        DGRBP::Exec(SetSeq, CallRep);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetGlassesTaken"), Entry);
        UEdGraphPin* PT[3] = {
            Entry->CreateUserDefinedPin(TEXT("bTaken0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
            Entry->CreateUserDefinedPin(TEXT("bTaken1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
            Entry->CreateUserDefinedPin(TEXT("bTaken2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
        };
        UEdGraphNode* Prev = Entry;
        for (int32 i = 0; i < 3; ++i) {
            const FString TN = FString::Printf(TEXT("GlassTaken%d"), i);
            UK2Node_VariableSet* SetT = DGRBP::AddVarSet(G, *TN, 220 + i * 220, 0);
            DGRBP::Connect(PT[i], SetT->FindPin(*TN));
            DGRBP::Exec(Prev, SetT);
            Prev = SetT;
        }
    }

    // --- Functions: SetCardDiscardMask(Mask), TriggerCardLaunch(CardIdx), UpdateCardFanVisuals(HoveredIdx, SelectedIdx) & RefreshCardFanData(...) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetCardDiscardMask"), Entry);
        UEdGraphPin* PMask = Entry->CreateUserDefinedPin(TEXT("Mask"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_VariableSet* SetM = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 220, 0);
        DGRBP::Connect(PMask, SetM->FindPin(TEXT("DiscardMarkedMask")));
        DGRBP::Exec(Entry, SetM);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TriggerCardLaunch"), Entry);
        UEdGraphPin* PIdx = Entry->CreateUserDefinedPin(TEXT("CardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_VariableSet* SetLI = DGRBP::AddVarSet(G, TEXT("CardLaunchIdx"), 220, 0);
        DGRBP::Connect(PIdx, SetLI->FindPin(TEXT("CardLaunchIdx")));
        UK2Node_VariableSet* SetLT = DGRBP::AddVarSet(G, TEXT("CardLaunchTimer"), 440, 0);
        SetLT->FindPin(TEXT("CardLaunchTimer"))->DefaultValue = TEXT("0.30");
        DGRBP::Exec(Entry, SetLI);
        DGRBP::Exec(SetLI, SetLT);
    }
    {
        UClass* CardWCls = Card3DWBP->GeneratedClass;
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UpdateCardFanVisuals"), Entry);
        UEdGraphPin* PHov = Entry->CreateUserDefinedPin(TEXT("HoveredIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSel = Entry->CreateUserDefinedPin(TEXT("SelectedIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableSet* SetH = DGRBP::AddVarSet(G, TEXT("LocalHoveredCardIdx"), 200, 0);
        DGRBP::Connect(PHov, SetH->FindPin(TEXT("LocalHoveredCardIdx")));
        UK2Node_VariableSet* SetS = DGRBP::AddVarSet(G, TEXT("LocalSelectedCardIdx"), 420, 0);
        DGRBP::Connect(PSel, SetS->FindPin(TEXT("LocalSelectedCardIdx")));
        DGRBP::Exec(Entry, SetH);
        DGRBP::Exec(SetH, SetS);

        UEdGraphNode* Prev = SetS;
        FName PPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CX = 640 + i * 740;
            const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX - 80, 140);
            Less->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanHandCount"), CX - 220, 140)->FindPin(TEXT("FanHandCount")), Less->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(G, CX, 0);
            DGRBP::Exec(Prev, BrVis, PPin);
            DGRBP::Connect(Less->GetReturnValuePin(), BrVis->GetConditionPin());

            UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(G, *CFN, CX + 120, 120);
            UK2Node_CallFunction* GetUO = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"), CX + 220, 120);
            DGRBP::Connect(GetCF->FindPin(*CFN), GetUO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastC = DGRBP::AddCast(G, CardWCls, CX + 240, -60);
            DGRBP::Connect(GetUO->GetReturnValuePin(), CastC->GetCastSourcePin());
            DGRBP::Exec(BrVis, CastC, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* GetCU = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CX + 160, 220);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanCardCanUse"), CX + 40, 220)->FindPin(TEXT("FanCardCanUse")), GetCU->FindPin(TEXT("TargetArray")));
            GetCU->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GetSd = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CX + 160, 280);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanCardSealed"), CX + 40, 280)->FindPin(TEXT("FanCardSealed")), GetSd->FindPin(TEXT("TargetArray")));
            GetSd->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* NotSd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), CX + 300, 280);
            DGRBP::Connect(GetSd->FindPin(TEXT("Item")), NotSd->FindPin(TEXT("A")));
            UK2Node_CallFunction* CanEn = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 420, 240);
            DGRBP::Connect(GetCU->FindPin(TEXT("Item")), CanEn->FindPin(TEXT("A")));
            DGRBP::Connect(NotSd->GetReturnValuePin(), CanEn->FindPin(TEXT("B")));

            UK2Node_CallFunction* IsH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX + 320, 360);
            DGRBP::Connect(PHov, IsH->FindPin(TEXT("A"))); IsH->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* IsS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX + 320, 420);
            DGRBP::Connect(PSel, IsS->FindPin(TEXT("A"))); IsS->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* MaskBit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), CX + 320, 480);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), CX + 160, 480)->FindPin(TEXT("DiscardMarkedMask")), MaskBit->FindPin(TEXT("A")));
            MaskBit->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(1 << i);
            UK2Node_CallFunction* IsM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), CX + 460, 480);
            DGRBP::Connect(MaskBit->GetReturnValuePin(), IsM->FindPin(TEXT("A")));
            IsM->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

            UK2Node_CallFunction* SetMk = DGRBP::AddCall(G, CardWCls, TEXT("SetCardDiscardMarked"), CX + 380, -60);
            DGRBP::Connect(CastC->GetCastResultPin(), SetMk->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(IsM->GetReturnValuePin(), SetMk->FindPin(TEXT("bMarked")));
            DGRBP::Exec(CastC, SetMk);

            UK2Node_CallFunction* SetCC = DGRBP::AddCall(G, CardWCls, TEXT("SetCardCoinCost"), CX + 440, -60);
            DGRBP::Connect(CastC->GetCastResultPin(), SetCC->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanCardCoinCost"), CX + 340, -180)->FindPin(TEXT("FanCardCoinCost")), SetCC->FindPin(TEXT("InCost")));
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanCanAffordCardCost"), CX + 340, -130)->FindPin(TEXT("FanCanAffordCardCost")), SetCC->FindPin(TEXT("bInCanAfford")));
            DGRBP::Exec(SetMk, SetCC);

            UK2Node_CallFunction* SetHl = DGRBP::AddCall(G, CardWCls, TEXT("SetCardHighlight"), CX + 520, -60);
            DGRBP::Connect(CastC->GetCastResultPin(), SetHl->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CanEn->GetReturnValuePin(), SetHl->FindPin(TEXT("bEnabled")));
            DGRBP::Connect(IsH->GetReturnValuePin(), SetHl->FindPin(TEXT("bHovered")));
            DGRBP::Connect(IsS->GetReturnValuePin(), SetHl->FindPin(TEXT("bSelected")));
            DGRBP::Exec(SetCC, SetHl);

            UK2Node_CallFunction* Redr = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), CX + 640, -60);
            DGRBP::Connect(GetCF->FindPin(*CFN), Redr->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(SetHl, Redr);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, CX + 700, 0);
            DGRBP::Exec(Redr, Merge);
            DGRBP::Exec(CastC, Merge, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(BrVis, Merge, UEdGraphSchema_K2::PN_Else);
            Prev = Merge;
            PPin = TEXT("then_0");
        }
    }
    {
        UClass* CardWCls = Card3DWBP->GeneratedClass;
        UClass* LocCls = LocBP->GeneratedClass;
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RefreshCardFanData"), Entry);
        UEdGraphPin* PCards = Entry->CreateUserDefinedPin(TEXT("Cards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PRanks = Entry->CreateUserDefinedPin(TEXT("Ranks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PCanU = Entry->CreateUserDefinedPin(TEXT("CanUse"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PSeal = Entry->CreateUserDefinedPin(TEXT("Sealed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PPhase = Entry->CreateUserDefinedPin(TEXT("BattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSeat = Entry->CreateUserDefinedPin(TEXT("bHasSeated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PCoinCost = Entry->CreateUserDefinedPin(TEXT("InCardCoinCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCanAff = Entry->CreateUserDefinedPin(TEXT("bInCanAffordCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        auto ArrLenP = [&](UEdGraphPin* Arr, int32 OX, int32 OY) {
            UK2Node_CallArrayFunction* L = DGRBP::AddArrayCall(G, TEXT("Array_Length"), OX, OY);
            DGRBP::Connect(Arr, L->FindPin(TEXT("TargetArray")));
            return L->GetReturnValuePin();
        };
        auto MinI = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
            UK2Node_CallFunction* M = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), OX, OY);
            DGRBP::Connect(A, M->FindPin(TEXT("A"))); DGRBP::Connect(B, M->FindPin(TEXT("B")));
            return M->GetReturnValuePin();
        };
        UEdGraphPin* CntPin = MinI(
            ArrLenP(PCards, 160, 180),
            MinI(ArrLenP(PRanks, 160, 230), MinI(ArrLenP(PCanU, 160, 280), ArrLenP(PSeal, 160, 330), 290, 300), 410, 250),
            530, 200);
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("FanHandCount"), 240, 0);
        DGRBP::Connect(CntPin, SetCnt->FindPin(TEXT("FanHandCount")));
        UK2Node_VariableSet* SetPh = DGRBP::AddVarSet(G, TEXT("FanBattlePhase"), 440, 0);
        DGRBP::Connect(PPhase, SetPh->FindPin(TEXT("FanBattlePhase")));
        UK2Node_VariableSet* SetSt = DGRBP::AddVarSet(G, TEXT("FanHasSeated"), 640, 0);
        DGRBP::Connect(PSeat, SetSt->FindPin(TEXT("FanHasSeated")));
        UK2Node_VariableSet* SetCU = DGRBP::AddVarSet(G, TEXT("FanCardCanUse"), 840, 0);
        DGRBP::Connect(PCanU, SetCU->FindPin(TEXT("FanCardCanUse")));
        UK2Node_VariableSet* SetSd = DGRBP::AddVarSet(G, TEXT("FanCardSealed"), 1040, 0);
        DGRBP::Connect(PSeal, SetSd->FindPin(TEXT("FanCardSealed")));
        UK2Node_VariableSet* SetFCC = DGRBP::AddVarSet(G, TEXT("FanCardCoinCost"), 1240, 0);
        DGRBP::Connect(PCoinCost, SetFCC->FindPin(TEXT("FanCardCoinCost")));
        UK2Node_VariableSet* SetFCA = DGRBP::AddVarSet(G, TEXT("FanCanAffordCardCost"), 1440, 0);
        DGRBP::Connect(PCanAff, SetFCA->FindPin(TEXT("FanCanAffordCardCost")));
        DGRBP::Exec(Entry, SetCnt); DGRBP::Exec(SetCnt, SetPh); DGRBP::Exec(SetPh, SetSt);
        DGRBP::Exec(SetSt, SetCU); DGRBP::Exec(SetCU, SetSd);
        DGRBP::Exec(SetSd, SetFCC); DGRBP::Exec(SetFCC, SetFCA);

        UEdGraphNode* Prev = SetFCA;
        FName PPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CY = 460 + i * 360;
            const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 200, CY + 120);
            Less->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(CntPin, Less->FindPin(TEXT("B")));
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 360, CY);
            DGRBP::Exec(Prev, Br, PPin);
            DGRBP::Connect(Less->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(G, *CFN, 480, CY + 180);
            UK2Node_CallFunction* HideC = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 600, CY + 120);
            DGRBP::Connect(GetCF->FindPin(*CFN), HideC->FindPin(UEdGraphSchema_K2::PN_Self));
            HideC->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Br, HideC, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallArrayFunction* GC = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 620, CY - 120);
            DGRBP::Connect(PCards, GC->FindPin(TEXT("TargetArray"))); GC->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GR = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 620, CY - 60);
            DGRBP::Connect(PRanks, GR->FindPin(TEXT("TargetArray"))); GR->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GU = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 620, CY);
            DGRBP::Connect(PCanU, GU->FindPin(TEXT("TargetArray"))); GU->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GS = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 620, CY + 60);
            DGRBP::Connect(PSeal, GS->FindPin(TEXT("TargetArray"))); GS->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* NotS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 760, CY + 60);
            DGRBP::Connect(GS->FindPin(TEXT("Item")), NotS->FindPin(TEXT("A")));
            UK2Node_CallFunction* EnC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 890, CY + 30);
            DGRBP::Connect(GU->FindPin(TEXT("Item")), EnC->FindPin(TEXT("A")));
            DGRBP::Connect(NotS->GetReturnValuePin(), EnC->FindPin(TEXT("B")));

            UK2Node_CallFunction* Info = DGRBP::AddCall(G, LocCls, TEXT("GetSkillCardDisplayInfo"), 900, CY - 100);
            DGRBP::Connect(GC->FindPin(TEXT("Item")), Info->FindPin(TEXT("SkillID")));
            DGRBP::Connect(GR->FindPin(TEXT("Item")), Info->FindPin(TEXT("Rank")));
            Info->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(Br, Info, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* GetUO = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"), 1180, CY + 120);
            DGRBP::Connect(GetCF->FindPin(*CFN), GetUO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastC = DGRBP::AddCast(G, CardWCls, 1200, CY - 80);
            DGRBP::Connect(GetUO->GetReturnValuePin(), CastC->GetCastSourcePin());
            DGRBP::Exec(Info, CastC);

            UK2Node_CallFunction* IsH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1360, CY + 120);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 1220, CY + 120)->FindPin(TEXT("LocalHoveredCardIdx")), IsH->FindPin(TEXT("A")));
            IsH->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* IsS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1360, CY + 180);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalSelectedCardIdx"), 1220, CY + 180)->FindPin(TEXT("LocalSelectedCardIdx")), IsS->FindPin(TEXT("A")));
            IsS->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* SetDat = DGRBP::AddCall(G, CardWCls, TEXT("SetCardVisualData"), 1480, CY - 80);
            DGRBP::Connect(CastC->GetCastResultPin(), SetDat->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Info->FindPin(TEXT("Name")), SetDat->FindPin(TEXT("InName")));
            DGRBP::Connect(GR->FindPin(TEXT("Item")), SetDat->FindPin(TEXT("InRank")));
            DGRBP::Connect(Info->FindPin(TEXT("IconPath")), SetDat->FindPin(TEXT("InIconPath")));
            DGRBP::Connect(EnC->GetReturnValuePin(), SetDat->FindPin(TEXT("bInEnabled")));
            DGRBP::Connect(IsH->GetReturnValuePin(), SetDat->FindPin(TEXT("bInHovered")));
            DGRBP::Connect(IsS->GetReturnValuePin(), SetDat->FindPin(TEXT("bInSelected")));
            DGRBP::Connect(PCoinCost, SetDat->FindPin(TEXT("InCoinCost")));
            DGRBP::Connect(PCanAff, SetDat->FindPin(TEXT("bInCanAfford")));
            DGRBP::Exec(CastC, SetDat);

            UK2Node_CallFunction* Redr = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 1760, CY - 80);
            DGRBP::Connect(GetCF->FindPin(*CFN), Redr->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(SetDat, Redr);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, 2000, CY);
            DGRBP::Exec(Redr, Merge);
            DGRBP::Exec(CastC, Merge, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(HideC, Merge);
            Prev = Merge;
            PPin = TEXT("then_0");
        }
    }

    // --- Function: RefreshDiegeticScreens(...) (event-driven render update for 3D screens, badges & candelabra eyes) ---
    {
        UClass* LeftWCls = ScreenLeftWBP->GeneratedClass;
        UClass* RightWCls = ScreenRightWBP->GeneratedClass;
        UClass* BadgeWCls = GlassBadgeWBP->GeneratedClass;
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RefreshDiegeticScreens"), Entry);
        UEdGraphPin* PLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PRnd = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PFA = Entry->CreateUserDefinedPin(TEXT("FamAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PFM = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PGauge = Entry->CreateUserDefinedPin(TEXT("FamRuleGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PTA = Entry->CreateUserDefinedPin(TEXT("TrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PTB = Entry->CreateUserDefinedPin(TEXT("TrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PPhase = Entry->CreateUserDefinedPin(TEXT("BattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoinP = Entry->CreateUserDefinedPin(TEXT("CoinPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoinAct = Entry->CreateUserDefinedPin(TEXT("bCoinActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PName = Entry->CreateUserDefinedPin(TEXT("PlayerName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* PHas = Entry->CreateUserDefinedPin(TEXT("bHasSeatedPlayer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PPA = Entry->CreateUserDefinedPin(TEXT("PlayerAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PPM = Entry->CreateUserDefinedPin(TEXT("PlayerAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoins = Entry->CreateUserDefinedPin(TEXT("HellCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PLP = Entry->CreateUserDefinedPin(TEXT("CurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSouls = Entry->CreateUserDefinedPin(TEXT("ActiveSoulsCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCards = Entry->CreateUserDefinedPin(TEXT("HandCards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PRanks = Entry->CreateUserDefinedPin(TEXT("HandRanks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PBoardIDs = Entry->CreateUserDefinedPin(TEXT("BoardDrinkIDs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PBoardOp = Entry->CreateUserDefinedPin(TEXT("BoardGlassOpened"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PBoardBr = Entry->CreateUserDefinedPin(TEXT("BoardGlassBroken"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("DiegeticScreenRefreshCount"), 160, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 320, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("DiegeticScreenRefreshCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("DiegeticScreenRefreshCount"), 480, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("DiegeticScreenRefreshCount")));
        DGRBP::Exec(Entry, SetCnt);

        // Store replicated FamRuleGauge (3 demonic eyeballs animate open/close in ReceiveTick!)
        UK2Node_VariableSet* SetGaugeRep = DGRBP::AddVarSet(G, TEXT("RepFamRuleGauge"), 720, 0);
        DGRBP::Connect(PGauge, SetGaugeRep->FindPin(TEXT("RepFamRuleGauge")));
        DGRBP::Exec(SetCnt, SetGaugeRep);

        // Keep card fan visibility state strictly synced with seated player & battle phase (Item 8: no leftover floating card!)
        UK2Node_VariableSet* SetFanSeat = DGRBP::AddVarSet(G, TEXT("FanHasSeated"), 940, 0);
        DGRBP::Connect(PHas, SetFanSeat->FindPin(TEXT("FanHasSeated")));
        UK2Node_VariableSet* SetFanPh = DGRBP::AddVarSet(G, TEXT("FanBattlePhase"), 1160, 0);
        DGRBP::Connect(PPhase, SetFanPh->FindPin(TEXT("FanBattlePhase")));
        DGRBP::Exec(SetGaugeRep, SetFanSeat);
        DGRBP::Exec(SetFanSeat, SetFanPh);

        UK2Node_CallFunction* IsP3Fan = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1340, 160);
        DGRBP::Connect(PPhase, IsP3Fan->FindPin(TEXT("A")));
        IsP3Fan->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* FanKeep = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1480, 140);
        DGRBP::Connect(PHas, FanKeep->FindPin(TEXT("A")));
        DGRBP::Connect(IsP3Fan->GetReturnValuePin(), FanKeep->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrFanClr = DGRBP::AddBranch(G, 1380, 0);
        DGRBP::Exec(SetFanPh, BrFanClr);
        DGRBP::Connect(FanKeep->GetReturnValuePin(), BrFanClr->GetConditionPin());
        UK2Node_VariableSet* ClrHovCard = DGRBP::AddVarSet(G, TEXT("LocalHoveredCardIdx"), 1540, 100);
        ClrHovCard->FindPin(TEXT("LocalHoveredCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* ClrSelCard = DGRBP::AddVarSet(G, TEXT("LocalSelectedCardIdx"), 1660, 100);
        ClrSelCard->FindPin(TEXT("LocalSelectedCardIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrFanClr, ClrHovCard, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrHovCard, ClrSelCard);
        UK2Node_ExecutionSequence* MergeFan = DGRBP::AddSequence(G, 1, 1740, 0);
        DGRBP::Exec(BrFanClr, MergeFan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrSelCard, MergeFan);
        UEdGraphNode* Tail = MergeFan;
        FName TailPin = TEXT("then_0");

        // Left screen
        UK2Node_VariableGet* GetLW = DGRBP::AddVarGet(G, TEXT("LeftScreenWidget"), 1760, 140);
        UK2Node_CallFunction* GetLUO = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"), 1940, 140);
        DGRBP::Connect(GetLW->FindPin(TEXT("LeftScreenWidget")), GetLUO->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastL = DGRBP::AddCast(G, LeftWCls, 2000, 0);
        DGRBP::Connect(GetLUO->GetReturnValuePin(), CastL->GetCastSourcePin());
        DGRBP::Exec(Tail, CastL, TailPin);

        UK2Node_CallFunction* RefL = DGRBP::AddCall(G, LeftWCls, TEXT("RefreshLeftScreen"), 2280, -40);
        DGRBP::Connect(CastL->GetCastResultPin(), RefL->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PLvl, RefL->FindPin(TEXT("Level")));
        DGRBP::Connect(PRnd, RefL->FindPin(TEXT("Round")));
        DGRBP::Connect(PHard, RefL->FindPin(TEXT("bHardMode")));
        DGRBP::Connect(PFA, RefL->FindPin(TEXT("FamAlcohol")));
        DGRBP::Connect(PFM, RefL->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Connect(PGauge, RefL->FindPin(TEXT("FamRuleGauge")));
        DGRBP::Connect(PTA, RefL->FindPin(TEXT("TrickA")));
        DGRBP::Connect(PTB, RefL->FindPin(TEXT("TrickB")));
        DGRBP::Connect(PPhase, RefL->FindPin(TEXT("BattlePhase")));
        DGRBP::Connect(PCoinP, RefL->FindPin(TEXT("CoinPhase")));
        DGRBP::Connect(PCoinAct, RefL->FindPin(TEXT("bCoinActive")));
        UK2Node_CallFunction* UpdL = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 2600, -40);
        DGRBP::Connect(GetLW->FindPin(TEXT("LeftScreenWidget")), UpdL->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastL, RefL);
        DGRBP::Exec(RefL, UpdL);

        // Right screen
        UK2Node_VariableGet* GetRW = DGRBP::AddVarGet(G, TEXT("RightScreenWidget"), 2820, 140);
        UK2Node_CallFunction* GetRUO = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"), 3000, 140);
        DGRBP::Connect(GetRW->FindPin(TEXT("RightScreenWidget")), GetRUO->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastR = DGRBP::AddCast(G, RightWCls, 3040, 0);
        DGRBP::Connect(GetRUO->GetReturnValuePin(), CastR->GetCastSourcePin());
        DGRBP::Exec(UpdL, CastR);
        DGRBP::Exec(CastL, CastR, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* RefR = DGRBP::AddCall(G, RightWCls, TEXT("RefreshRightScreen"), 3320, -40);
        DGRBP::Connect(CastR->GetCastResultPin(), RefR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PName, RefR->FindPin(TEXT("PlayerName")));
        DGRBP::Connect(PHas, RefR->FindPin(TEXT("bHasSeatedPlayer")));
        DGRBP::Connect(PPA, RefR->FindPin(TEXT("PlayerAlcohol")));
        DGRBP::Connect(PPM, RefR->FindPin(TEXT("PlayerAlcoholMax")));
        DGRBP::Connect(PCoins, RefR->FindPin(TEXT("HellCoins")));
        DGRBP::Connect(PLP, RefR->FindPin(TEXT("CurrentLP")));
        DGRBP::Connect(PSouls, RefR->FindPin(TEXT("ActiveSoulsCount")));
        DGRBP::Connect(PCards, RefR->FindPin(TEXT("HandCards")));
        DGRBP::Connect(PRanks, RefR->FindPin(TEXT("HandRanks")));
        UK2Node_CallFunction* UpdR = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 3640, -40);
        DGRBP::Connect(GetRW->FindPin(TEXT("RightScreenWidget")), UpdR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastR, RefR);
        DGRBP::Exec(RefR, UpdR);

        // Update 3D GlassBadge0..2 (visible when Side B && !Broken && (Phase == 1 || Opened))
        UK2Node_CallArrayFunction* LenID = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3820, 260);
        DGRBP::Connect(PBoardIDs, LenID->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* LenOp = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3820, 320);
        DGRBP::Connect(PBoardOp, LenOp->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* LenBr = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3820, 380);
        DGRBP::Connect(PBoardBr, LenBr->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* Min1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 3980, 320);
        DGRBP::Connect(LenOp->GetReturnValuePin(), Min1->FindPin(TEXT("A")));
        DGRBP::Connect(LenBr->GetReturnValuePin(), Min1->FindPin(TEXT("B")));
        UK2Node_CallFunction* MinAll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 4120, 280);
        DGRBP::Connect(LenID->GetReturnValuePin(), MinAll->FindPin(TEXT("A")));
        DGRBP::Connect(Min1->GetReturnValuePin(), MinAll->FindPin(TEXT("B")));
        UK2Node_CallFunction* Has3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 4260, 280);
        DGRBP::Connect(MinAll->GetReturnValuePin(), Has3->FindPin(TEXT("A")));
        Has3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");

        UK2Node_IfThenElse* BrB3 = DGRBP::AddBranch(G, 3960, 0);
        DGRBP::Exec(UpdR, BrB3);
        DGRBP::Exec(CastR, BrB3, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Connect(Has3->GetReturnValuePin(), BrB3->GetConditionPin());

        UK2Node_CallFunction* IsP1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4180, 140);
        DGRBP::Connect(PPhase, IsP1->FindPin(TEXT("A")));
        IsP1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableGet* GetSideB = DGRBP::AddVarGet(G, TEXT("bIsSideB"), 4180, 200);

        UEdGraphNode* BCur = BrB3;
        FName BPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 3; ++i) {
            const int32 BY = 540 + i * 320;
            const FString BName = FString::Printf(TEXT("GlassBadge%d"), i);

            UK2Node_CallArrayFunction* GID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 200, BY);
            DGRBP::Connect(PBoardIDs, GID->FindPin(TEXT("TargetArray"))); GID->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GOp = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 360, BY);
            DGRBP::Connect(PBoardOp, GOp->FindPin(TEXT("TargetArray"))); GOp->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GBr = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 520, BY);
            DGRBP::Connect(PBoardBr, GBr->FindPin(TEXT("TargetArray"))); GBr->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* NotBr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 700, BY + 80);
            DGRBP::Connect(GBr->FindPin(TEXT("Item")), NotBr->FindPin(TEXT("A")));
            UK2Node_CallFunction* ShowFace = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 700, BY);
            DGRBP::Connect(GOp->FindPin(TEXT("Item")), ShowFace->FindPin(TEXT("A")));
            DGRBP::Connect(IsP1->GetReturnValuePin(), ShowFace->FindPin(TEXT("B")));
            UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 860, BY);
            DGRBP::Connect(ShowFace->GetReturnValuePin(), And1->FindPin(TEXT("A")));
            DGRBP::Connect(NotBr->GetReturnValuePin(), And1->FindPin(TEXT("B")));
            // Desired logical visibility (independent of transient pour/shuffle timers so badge content is ALWAYS cached!)
            UK2Node_CallFunction* WantBadge = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1000, BY);
            DGRBP::Connect(GetSideB->FindPin(TEXT("bIsSideB")), WantBadge->FindPin(TEXT("A")));
            DGRBP::Connect(And1->GetReturnValuePin(), WantBadge->FindPin(TEXT("B")));

            const FString WName = FString::Printf(TEXT("bWantBadgeVis%d"), i);
            UK2Node_VariableSet* SetWantB = DGRBP::AddVarSet(G, *WName, 1120, BY);
            DGRBP::Connect(WantBadge->GetReturnValuePin(), SetWantB->FindPin(*WName));
            DGRBP::Exec(BCur, SetWantB, BPin);

            // Initial component visibility respects current pour/shuffle state; ReceiveTick re-syncs every frame when animation ends!
            UK2Node_CallFunction* NotShuf = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 860, BY + 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ShuffleTimer"), 700, BY + 140)->FindPin(TEXT("ShuffleTimer")), NotShuf->FindPin(TEXT("A")));
            NotShuf->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* AndRef = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 860, BY + 200);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RefillElapsed"), 700, BY + 200)->FindPin(TEXT("RefillElapsed")), AndRef->FindPin(TEXT("A")));
            AndRef->FindPin(TEXT("B"))->DefaultValue = TEXT("0.32");
            UK2Node_CallFunction* AnimOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1020, BY + 160);
            DGRBP::Connect(NotShuf->GetReturnValuePin(), AnimOk->FindPin(TEXT("A")));
            DGRBP::Connect(AndRef->GetReturnValuePin(), AnimOk->FindPin(TEXT("B")));
            UK2Node_CallFunction* VisNow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1160, BY + 60);
            DGRBP::Connect(WantBadge->GetReturnValuePin(), VisNow->FindPin(TEXT("A")));
            DGRBP::Connect(AnimOk->GetReturnValuePin(), VisNow->FindPin(TEXT("B")));

            UK2Node_VariableGet* GetBW = DGRBP::AddVarGet(G, *BName, 1180, BY + 140);
            UK2Node_CallFunction* SetBV = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 1300, BY);
            DGRBP::Connect(GetBW->FindPin(*BName), SetBV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(VisNow->GetReturnValuePin(), SetBV->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetWantB, SetBV);

            UK2Node_CallFunction* GetBUO = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"), 1480, BY + 120);
            DGRBP::Connect(GetBW->FindPin(*BName), GetBUO->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastB = DGRBP::AddCast(G, BadgeWCls, 1580, BY);
            DGRBP::Connect(GetBUO->GetReturnValuePin(), CastB->GetCastSourcePin());
            DGRBP::Exec(SetBV, CastB);

            // ALWAYS refresh badge texture/text using logical WantBadge (NOT transient VisNow!) so icons are ready immediately after pour!
            UK2Node_CallFunction* RefB = DGRBP::AddCall(G, BadgeWCls, TEXT("RefreshGlassBadge"), 1860, BY - 40);
            auto MatchRule = [&](int32 Rule,int32 X){
                auto* A=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_IntInt"),X,BY+400); DGRBP::Connect(PTA,A->FindPin(TEXT("A"))); A->FindPin(TEXT("B"))->DefaultValue=FString::FromInt(Rule);
                auto* B=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_IntInt"),X,BY+460); DGRBP::Connect(PTB,B->FindPin(TEXT("A"))); B->FindPin(TEXT("B"))->DefaultValue=FString::FromInt(Rule);
                auto* Either=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("BooleanOR"),X+160,BY+400); DGRBP::Connect(A->GetReturnValuePin(),Either->FindPin(TEXT("A"))); DGRBP::Connect(B->GetReturnValuePin(),Either->FindPin(TEXT("B"))); return Either->GetReturnValuePin();
            };
            auto* Twice=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("SelectInt"),1400,BY+500);DGRBP::Connect(MatchRule(1,900),Twice->FindPin(TEXT("bPickA")));Twice->FindPin(TEXT("A"))->DefaultValue=TEXT("2");Twice->FindPin(TEXT("B"))->DefaultValue=TEXT("1");
            auto* Thrice=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("SelectInt"),1600,BY+500);DGRBP::Connect(MatchRule(2,1100),Thrice->FindPin(TEXT("bPickA")));Thrice->FindPin(TEXT("A"))->DefaultValue=TEXT("3");DGRBP::Connect(Twice->GetReturnValuePin(),Thrice->FindPin(TEXT("B")));
            DGRBP::Connect(Thrice->GetReturnValuePin(),RefB->FindPin(TEXT("RuleAlcoholMult")));
            DGRBP::Connect(CastB->GetCastResultPin(), RefB->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(WantBadge->GetReturnValuePin(), RefB->FindPin(TEXT("bVisible")));
            DGRBP::Connect(GID->FindPin(TEXT("Item")), RefB->FindPin(TEXT("DrinkID")));
            UK2Node_CallFunction* UpdB = DGRBP::AddCall(G, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), 2160, BY - 40);
            DGRBP::Connect(GetBW->FindPin(*BName), UpdB->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(CastB, RefB);
            DGRBP::Exec(RefB, UpdB);

            UK2Node_ExecutionSequence* MB = DGRBP::AddSequence(G, 1, 2420, BY);
            DGRBP::Exec(UpdB, MB);
            DGRBP::Exec(CastB, MB, UEdGraphSchema_K2::PN_CastFailed);
            BCur = MB;
            BPin = TEXT("then_0");
        }
    }

    // --- Function: FlipToSideB() -> bool (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("FlipToSideB"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2640, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(
            TEXT("bSuccess"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetOk = DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 2440, 120);
        DGRBP::Connect(GetOk->FindPin(TEXT("L_Ok")), OutOk);

        UK2Node_CallFunction* CallCan = DGRBP::AddSelfCall(G, TEXT("CanFlipToSideB"), 280, 0);
        DGRBP::Exec(Entry, CallCan);

        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(CallCan, BrCan);
        DGRBP::Connect(CallCan->FindPin(TEXT("bCanFlip")), BrCan->GetConditionPin());

        // False -> L_Ok = false -> PrintString -> return
        UK2Node_VariableSet* SetFail = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 840, 240);
        SetFail->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrCan, SetFail, UEdGraphSchema_K2::PN_Else);
        UK2Node_CallFunction* PrintBlk = DGRBP::AddPrint(G, TEXT("[DGR_MOD] FlipToSideB blocked: Дождитесь окончания разлива"), 1140, 240, false);
        DGRBP::Exec(SetFail, PrintBlk);
        DGRBP::Exec(PrintBlk, Res);

        // True -> Retract BeerTaps (SetTapMode(0)) -> ClearStandingGlasses -> bIsSideB = true -> OnRep_bIsSideB -> L_Ok = true
        UK2Node_VariableGet* GetTaps = DGRBP::AddVarGet(G, TEXT("BeerTaps"), 760, -140);
        UK2Node_CallFunction* ValTaps = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 940, -140);
        DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), ValTaps->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTaps = DGRBP::AddBranch(G, 1120, 0);
        DGRBP::Exec(BrCan, BrTaps, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValTaps->GetReturnValuePin(), BrTaps->GetConditionPin());

        UK2Node_CallFunction* RetTaps = DGRBP::AddCall(G, TapsClass, TEXT("SetTapMode"), 1360, -80);
        DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), RetTaps->FindPin(UEdGraphSchema_K2::PN_Self));
        RetTaps->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrTaps, RetTaps, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallClr = DGRBP::AddSelfCall(G, TEXT("ClearStandingGlasses"), 1640, 0);
        DGRBP::Exec(RetTaps, CallClr);
        DGRBP::Exec(BrTaps, CallClr, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetSide = DGRBP::AddVarSet(G, TEXT("bIsSideB"), 1920, 0);
        SetSide->FindPin(TEXT("bIsSideB"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallClr, SetSide);

        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_bIsSideB"), 2180, 0);
        DGRBP::Exec(SetSide, CallRep);

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 2400, 0);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallRep, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // --- Function: SyncTrayGlasses(bBroken0, bBroken1, bBroken2) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncTrayGlasses"), Entry);
        UEdGraphPin* PBrk[3] = {
            Entry->CreateUserDefinedPin(TEXT("bBroken0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
            Entry->CreateUserDefinedPin(TEXT("bBroken1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
            Entry->CreateUserDefinedPin(TEXT("bBroken2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output),
        };
        const TCHAR* GlassNames[3] = { TEXT("ShotGlass0"), TEXT("ShotGlass1"), TEXT("ShotGlass2") };
        const TCHAR* BrkNames[3] = { TEXT("GlassBroken0"), TEXT("GlassBroken1"), TEXT("GlassBroken2") };
        UK2Node_VariableGet* GetSide = DGRBP::AddVarGet(G, TEXT("bIsSideB"), 160, 140);
        UEdGraphNode* Prev = Entry;
        for (int32 i = 0; i < 3; ++i) {
            const int32 X = 360 + i * 560;
            UK2Node_VariableSet* SetBrk = DGRBP::AddVarSet(G, BrkNames[i], X - 40, 0);
            DGRBP::Connect(PBrk[i], SetBrk->FindPin(BrkNames[i]));
            DGRBP::Exec(Prev, SetBrk);
            UK2Node_CallFunction* NotBrk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), X + 80, 160);
            DGRBP::Connect(PBrk[i], NotBrk->FindPin(TEXT("A")));
            UK2Node_CallFunction* VisCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), X + 220, 140);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), VisCond->FindPin(TEXT("A")));
            DGRBP::Connect(NotBrk->GetReturnValuePin(), VisCond->FindPin(TEXT("B")));
            UK2Node_VariableGet* GetG = DGRBP::AddVarGet(G, GlassNames[i], X + 260, 240);
            UK2Node_CallFunction* SetV = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), X + 340, 0);
            DGRBP::Connect(GetG->FindPin(GlassNames[i]), SetV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(VisCond->GetReturnValuePin(), SetV->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetBrk, SetV);
            Prev = SetV;
        }
    }

    // --- Function: FlipToSideA() (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("FlipToSideA"), Entry);

        UK2Node_VariableSet* ClrHov = DGRBP::AddVarSet(G, TEXT("RepHoveredGlassIdx"), 120, 0);
        ClrHov->FindPin(TEXT("RepHoveredGlassIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* ClrSel = DGRBP::AddVarSet(G, TEXT("RepSelectedGlass0"), 260, 0);
        ClrSel->FindPin(TEXT("RepSelectedGlass0"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* ClrShuf = DGRBP::AddVarSet(G, TEXT("ShuffleTimer"), 260, 120);
        ClrShuf->FindPin(TEXT("ShuffleTimer"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ClrTk0 = DGRBP::AddVarSet(G, TEXT("GlassTaken0"), 260, 200);
        ClrTk0->FindPin(TEXT("GlassTaken0"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrTk1 = DGRBP::AddVarSet(G, TEXT("GlassTaken1"), 260, 260);
        ClrTk1->FindPin(TEXT("GlassTaken1"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrTk2 = DGRBP::AddVarSet(G, TEXT("GlassTaken2"), 260, 320);
        ClrTk2->FindPin(TEXT("GlassTaken2"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrFan = DGRBP::AddVarSet(G, TEXT("FanHandCount"), 260, 380);
        ClrFan->FindPin(TEXT("FanHandCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ClrMask = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 260, 440);
        ClrMask->FindPin(TEXT("DiscardMarkedMask"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSide = DGRBP::AddVarSet(G, TEXT("bIsSideB"), 400, 0);
        SetSide->FindPin(TEXT("bIsSideB"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, ClrHov);
        DGRBP::Exec(ClrHov, ClrSel);
        DGRBP::Exec(ClrSel, ClrShuf);
        DGRBP::Exec(ClrShuf, ClrTk0);
        DGRBP::Exec(ClrTk0, ClrTk1);
        DGRBP::Exec(ClrTk1, ClrTk2);
        DGRBP::Exec(ClrTk2, ClrFan);
        DGRBP::Exec(ClrFan, ClrMask);
        DGRBP::Exec(ClrMask, SetSide);

        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_bIsSideB"), 540, 0);
        DGRBP::Exec(SetSide, CallRep);

        UK2Node_VariableGet* GetTaps = DGRBP::AddVarGet(G, TEXT("BeerTaps"), 760, 140);
        UK2Node_CallFunction* ValTaps = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 940, 140);
        DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), ValTaps->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTaps = DGRBP::AddBranch(G, 1120, 0);
        DGRBP::Exec(CallRep, BrTaps);
        DGRBP::Connect(ValTaps->GetReturnValuePin(), BrTaps->GetConditionPin());

        UK2Node_CallFunction* RetractTaps = DGRBP::AddCall(G, TapsClass, TEXT("SetTapMode"), 1380, 0);
        DGRBP::Connect(GetTaps->FindPin(TEXT("BeerTaps")), RetractTaps->FindPin(UEdGraphSchema_K2::PN_Self));
        RetractTaps->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrTaps, RetractTaps, UEdGraphSchema_K2::PN_Then);
    }

    // --- EventGraph: ReceiveBeginPlay & ReceiveTick ---
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    // ReceiveBeginPlay: Set CounterUsable text + HideVanillaBarMesh; Authority -> Spawn BP_DGR_BeerTaps at rear edge (0, +35.0, 51.7), RelYaw=180
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* LocPrompt = DGRBP::AddCall(EG, LocBP->GeneratedClass, TEXT("GetBarMenuStrings"), 40, 200);
        LocPrompt->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(BeginPlay, LocPrompt);
        UK2Node_VariableGet* GetCU0 = DGRBP::AddVarGet(EG, TEXT("CounterUsable"), 180, 120);
        UK2Node_CallFunction* StrToTxt = DGRBP::AddCall(EG, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 220, 200);
        DGRBP::Connect(LocPrompt->FindPin(TEXT("CounterUsePrompt")), StrToTxt->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SetTextCU = DGRBP::AddCall(EG, UUsableComponent::StaticClass(), TEXT("SetUseText"), 360, 0);
        DGRBP::Connect(GetCU0->FindPin(TEXT("CounterUsable")), SetTextCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(StrToTxt->GetReturnValuePin(), SetTextCU->FindPin(TEXT("NewText")));
        DGRBP::Exec(LocPrompt, SetTextCU);

        UK2Node_CallFunction* CallHideBar = DGRBP::AddSelfCall(EG, TEXT("HideVanillaBarMesh"), 480, 0);
        DGRBP::Exec(SetTextCU, CallHideBar);

        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 700, 120);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 880, 0);
        DGRBP::Exec(CallHideBar, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_SpawnActorFromClass* SpawnTaps = DGRBP::AddSpawnActor(
            EG, TapsClass, 1140, 0, FVector(2312.6f, -728.6f, -635.9f), FRotator(0.0f, 0.0f, 0.0f));
        DGRBP::Exec(BrAuth, SpawnTaps, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetRoot = DGRBP::AddVarGet(EG, TEXT("Root"), 1420, 140);
        UK2Node_CallFunction* AttachTaps = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_AttachToComponent"), 1520, 0);
        DGRBP::Connect(SpawnTaps->GetResultPin(), AttachTaps->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetRoot->FindPin(TEXT("Root")), AttachTaps->FindPin(TEXT("Parent")));
        AttachTaps->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttachTaps->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        AttachTaps->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("KeepWorld");
        DGRBP::Exec(SpawnTaps, AttachTaps);

        // Rear pocket of counter (Local +Y=37.9 = pocket center Y in [+34.5..+41.3], Z=43.2 -> retracted top 85.6 < 86.7, lifted base 86.7)
        UK2Node_CallFunction* SetTapsLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_SetActorRelativeLocation"), 1840, 0);
        DGRBP::Connect(SpawnTaps->GetResultPin(), SetTapsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTapsLoc->FindPin(TEXT("NewRelativeLocation"))->DefaultValue = TEXT("0.0,37.9,43.2");
        DGRBP::Exec(AttachTaps, SetTapsLoc);

        UK2Node_CallFunction* SetTapsRot = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_SetActorRelativeRotation"), 2120, 0);
        DGRBP::Connect(SpawnTaps->GetResultPin(), SetTapsRot->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTapsRot->FindPin(TEXT("NewRelativeRotation"))->DefaultValue = TEXT("0.0,180.0,0.0");
        DGRBP::Exec(SetTapsLoc, SetTapsRot);

        UK2Node_VariableSet* SetTapsVar = DGRBP::AddVarSet(EG, TEXT("BeerTaps"), 2400, 0);
        DGRBP::Connect(SpawnTaps->GetResultPin(), SetTapsVar->FindPin(TEXT("BeerTaps")));
        DGRBP::Exec(SetTapsRot, SetTapsVar);
    }

    // ReceiveTick: Smoothly interpolate FlipAlpha (0 <-> 1) and drive LidPivot Roll (0..180) + Left/Right ScreenPivots facing player
    {
        UK2Node_Event* TickEv = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, 360);
        UEdGraphPin* DeltaPin = TickEv->FindPin(TEXT("DeltaSeconds"));

        UK2Node_VariableGet* GetSide = DGRBP::AddVarGet(EG, TEXT("bIsSideB"), 200, 500);
        UK2Node_CallFunction* TargetA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 380, 500);
        TargetA->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        TargetA->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), TargetA->FindPin(TEXT("bPickA")));

        UK2Node_VariableGet* GetFlip = DGRBP::AddVarGet(EG, TEXT("FlipAlpha"), 580, 440);
        UK2Node_CallFunction* InterpFlip = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), 780, 440);
        DGRBP::Connect(GetFlip->FindPin(TEXT("FlipAlpha")), InterpFlip->FindPin(TEXT("Current")));
        DGRBP::Connect(TargetA->GetReturnValuePin(), InterpFlip->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, InterpFlip->FindPin(TEXT("DeltaTime")));
        InterpFlip->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("1.8");

        UK2Node_VariableSet* SetFlip = DGRBP::AddVarSet(EG, TEXT("FlipAlpha"), 1060, 360);
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), SetFlip->FindPin(TEXT("FlipAlpha")));
        DGRBP::Exec(TickEv, SetFlip);

        UK2Node_CallFunction* RollDeg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1280, 500);
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), RollDeg->FindPin(TEXT("A")));
        RollDeg->FindPin(TEXT("B"))->DefaultValue = TEXT("180.0");

        UK2Node_CallFunction* MakeLidRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 1480, 500);
        DGRBP::Connect(RollDeg->GetReturnValuePin(), MakeLidRot->FindPin(TEXT("Roll")));
        MakeLidRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        MakeLidRot->FindPin(TEXT("Yaw"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableGet* GetLidP = DGRBP::AddVarGet(EG, TEXT("LidPivot"), 1480, 260);
        UK2Node_CallFunction* SetLidRot = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), 1740, 360);
        DGRBP::Connect(GetLidP->FindPin(TEXT("LidPivot")), SetLidRot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeLidRot->GetReturnValuePin(), SetLidRot->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetFlip, SetLidRot);

        // 2-stage screen deployment (zero slot clipping):
        //   Phase 1 (FlipAlpha 0.0 -> 0.5): vertical lift out of side slots (Z: 34.0 -> 86.7 at X=+-112, Y=0, Yaw=+-90)
        //   Phase 2 (FlipAlpha 0.5 -> 1.0): slide inward beside tray (X: +-112 -> +-72, Y: 0 -> -6) and angle 28 deg toward player (Yaw: +-90 -> +-152)
        UK2Node_CallFunction* LiftMul = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1720, 520);
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), LiftMul->FindPin(TEXT("A")));
        LiftMul->FindPin(TEXT("B"))->DefaultValue = TEXT("2.0");
        UK2Node_CallFunction* LiftA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1860, 520);
        DGRBP::Connect(LiftMul->GetReturnValuePin(), LiftA->FindPin(TEXT("Value")));
        LiftA->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        LiftA->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UK2Node_CallFunction* SlideSub = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 1720, 660);
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), SlideSub->FindPin(TEXT("A")));
        SlideSub->FindPin(TEXT("B"))->DefaultValue = TEXT("0.5");
        UK2Node_CallFunction* SlideMul = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1860, 660);
        DGRBP::Connect(SlideSub->GetReturnValuePin(), SlideMul->FindPin(TEXT("A")));
        SlideMul->FindPin(TEXT("B"))->DefaultValue = TEXT("2.0");
        UK2Node_CallFunction* SlideA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 2000, 660);
        DGRBP::Connect(SlideMul->GetReturnValuePin(), SlideA->FindPin(TEXT("Value")));
        SlideA->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        SlideA->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UK2Node_CallFunction* ScrZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2040, 520);
        ScrZ->FindPin(TEXT("A"))->DefaultValue = TEXT("34.0");
        ScrZ->FindPin(TEXT("B"))->DefaultValue = TEXT("86.7");
        DGRBP::Connect(LiftA->GetReturnValuePin(), ScrZ->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* ScrY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2160, 660);
        ScrY->FindPin(TEXT("A"))->DefaultValue = TEXT("0.0");
        ScrY->FindPin(TEXT("B"))->DefaultValue = TEXT("-6.0");
        DGRBP::Connect(SlideA->GetReturnValuePin(), ScrY->FindPin(TEXT("Alpha")));

        // Left screen (player's left): X: 112 -> 72, Yaw: 90 -> 152
        UK2Node_CallFunction* LX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2160, 440);
        LX->FindPin(TEXT("A"))->DefaultValue = TEXT("112.0");
        LX->FindPin(TEXT("B"))->DefaultValue = TEXT("72.0");
        DGRBP::Connect(SlideA->GetReturnValuePin(), LX->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeLLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 2340, 480);
        DGRBP::Connect(LX->GetReturnValuePin(), MakeLLoc->FindPin(TEXT("X")));
        DGRBP::Connect(ScrY->GetReturnValuePin(), MakeLLoc->FindPin(TEXT("Y")));
        DGRBP::Connect(ScrZ->GetReturnValuePin(), MakeLLoc->FindPin(TEXT("Z")));

        UK2Node_CallFunction* LYaw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2340, 620);
        LYaw->FindPin(TEXT("A"))->DefaultValue = TEXT("90.0");
        LYaw->FindPin(TEXT("B"))->DefaultValue = TEXT("152.0");
        DGRBP::Connect(SlideA->GetReturnValuePin(), LYaw->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeLRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 2520, 620);
        MakeLRot->FindPin(TEXT("Roll"))->DefaultValue = TEXT("0.0");
        MakeLRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(LYaw->GetReturnValuePin(), MakeLRot->FindPin(TEXT("Yaw")));

        UK2Node_VariableGet* GetLP = DGRBP::AddVarGet(EG, TEXT("LeftScreenPivot"), 2520, 260);
        UK2Node_CallFunction* SetL = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 2720, 360);
        DGRBP::Connect(GetLP->FindPin(TEXT("LeftScreenPivot")), SetL->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeLLoc->GetReturnValuePin(), SetL->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(MakeLRot->GetReturnValuePin(), SetL->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetLidRot, SetL);

        // Right screen (player's right): X: -112 -> -72, Yaw: -90 -> -152
        UK2Node_CallFunction* RX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2860, 440);
        RX->FindPin(TEXT("A"))->DefaultValue = TEXT("-112.0");
        RX->FindPin(TEXT("B"))->DefaultValue = TEXT("-72.0");
        DGRBP::Connect(SlideA->GetReturnValuePin(), RX->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeRLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 3040, 480);
        DGRBP::Connect(RX->GetReturnValuePin(), MakeRLoc->FindPin(TEXT("X")));
        DGRBP::Connect(ScrY->GetReturnValuePin(), MakeRLoc->FindPin(TEXT("Y")));
        DGRBP::Connect(ScrZ->GetReturnValuePin(), MakeRLoc->FindPin(TEXT("Z")));

        UK2Node_CallFunction* RYaw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 3040, 620);
        RYaw->FindPin(TEXT("A"))->DefaultValue = TEXT("-90.0");
        RYaw->FindPin(TEXT("B"))->DefaultValue = TEXT("-152.0");
        DGRBP::Connect(SlideA->GetReturnValuePin(), RYaw->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeRRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 3220, 620);
        MakeRRot->FindPin(TEXT("Roll"))->DefaultValue = TEXT("0.0");
        MakeRRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(RYaw->GetReturnValuePin(), MakeRRot->FindPin(TEXT("Yaw")));

        UK2Node_VariableGet* GetRP = DGRBP::AddVarGet(EG, TEXT("RightScreenPivot"), 3220, 260);
        UK2Node_CallFunction* SetR = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 3460, 360);
        DGRBP::Connect(GetRP->FindPin(TEXT("RightScreenPivot")), SetR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeRLoc->GetReturnValuePin(), SetR->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(MakeRRot->GetReturnValuePin(), SetR->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetL, SetR);

        // Scale up both 3D screens smoothly in Phase 2 (1.0 -> 1.22) for effortless readability at 720p/1080p
        UK2Node_CallFunction* ScrScaleF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 3540, 520);
        ScrScaleF->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        ScrScaleF->FindPin(TEXT("B"))->DefaultValue = TEXT("1.22");
        DGRBP::Connect(SlideA->GetReturnValuePin(), ScrScaleF->FindPin(TEXT("Alpha")));
        UK2Node_CallFunction* MakeScrScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 3700, 520);
        DGRBP::Connect(ScrScaleF->GetReturnValuePin(), MakeScrScl->FindPin(TEXT("X")));
        DGRBP::Connect(ScrScaleF->GetReturnValuePin(), MakeScrScl->FindPin(TEXT("Y")));
        DGRBP::Connect(ScrScaleF->GetReturnValuePin(), MakeScrScl->FindPin(TEXT("Z")));
        UK2Node_CallFunction* SetLScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 3740, 360);
        DGRBP::Connect(GetLP->FindPin(TEXT("LeftScreenPivot")), SetLScl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeScrScl->GetReturnValuePin(), SetLScl->FindPin(TEXT("NewScale3D")));
        UK2Node_CallFunction* SetRScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 3980, 360);
        DGRBP::Connect(GetRP->FindPin(TEXT("RightScreenPivot")), SetRScl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeScrScl->GetReturnValuePin(), SetRScl->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(SetR, SetLScl);
        DGRBP::Exec(SetLScl, SetRScl);

        // Advance RefillElapsed (0..2.0) and decrement ShuffleTimer (1.05..0.0)
        UK2Node_CallFunction* AddRef = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4240, 260);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("RefillElapsed"), 4100, 260)->FindPin(TEXT("RefillElapsed")), AddRef->FindPin(TEXT("A")));
        DGRBP::Connect(DeltaPin, AddRef->FindPin(TEXT("B")));
        UK2Node_CallFunction* ClampRef = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMin"), 4380, 260);
        DGRBP::Connect(AddRef->GetReturnValuePin(), ClampRef->FindPin(TEXT("A")));
        ClampRef->FindPin(TEXT("B"))->DefaultValue = TEXT("2.0");
        UK2Node_VariableSet* SetRefEl = DGRBP::AddVarSet(EG, TEXT("RefillElapsed"), 4320, 360);
        DGRBP::Connect(ClampRef->GetReturnValuePin(), SetRefEl->FindPin(TEXT("RefillElapsed")));
        DGRBP::Exec(SetRScl, SetRefEl);

        UK2Node_CallFunction* SubSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 4560, 260);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("ShuffleTimer"), 4420, 260)->FindPin(TEXT("ShuffleTimer")), SubSh->FindPin(TEXT("A")));
        DGRBP::Connect(DeltaPin, SubSh->FindPin(TEXT("B")));
        UK2Node_CallFunction* ClampSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 4700, 260);
        DGRBP::Connect(SubSh->GetReturnValuePin(), ClampSh->FindPin(TEXT("A")));
        ClampSh->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* SetShTm = DGRBP::AddVarSet(EG, TEXT("ShuffleTimer"), 4640, 360);
        DGRBP::Connect(ClampSh->GetReturnValuePin(), SetShTm->FindPin(TEXT("ShuffleTimer")));
        DGRBP::Exec(SetRefEl, SetShTm);

        // Compute appear scale (0->1 over 0.28s) and liquid fill (0->1 over 0.22s..0.90s matching BeerTaps pour!)
        UK2Node_CallFunction* AppDiv = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 4840, 260);
        DGRBP::Connect(ClampRef->GetReturnValuePin(), AppDiv->FindPin(TEXT("A")));
        AppDiv->FindPin(TEXT("B"))->DefaultValue = TEXT("0.28");
        UK2Node_CallFunction* AppearScale = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 4980, 260);
        DGRBP::Connect(AppDiv->GetReturnValuePin(), AppearScale->FindPin(TEXT("Value")));
        AppearScale->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        AppearScale->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UK2Node_CallFunction* FillSub = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 4840, 180);
        DGRBP::Connect(ClampRef->GetReturnValuePin(), FillSub->FindPin(TEXT("A")));
        FillSub->FindPin(TEXT("B"))->DefaultValue = TEXT("0.22");
        UK2Node_CallFunction* FillDiv = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 4980, 180);
        DGRBP::Connect(FillSub->GetReturnValuePin(), FillDiv->FindPin(TEXT("A")));
        FillDiv->FindPin(TEXT("B"))->DefaultValue = TEXT("0.68");
        UK2Node_CallFunction* FillTarget = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 5120, 180);
        DGRBP::Connect(FillDiv->GetReturnValuePin(), FillTarget->FindPin(TEXT("Value")));
        FillTarget->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        FillTarget->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        // IsShuffling = (ShuffleTimer > 0.0)
        UK2Node_CallFunction* IsShuf = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 5140, 260);
        DGRBP::Connect(ClampSh->GetReturnValuePin(), IsShuf->FindPin(TEXT("A")));
        IsShuf->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        // Shuffle progress t = 1 - (ShuffleTimer / 1.05), envelope env = Sin(t * pi), seed s = ShuffleSeqCount * 1.73
        UK2Node_CallFunction* ShufDiv = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 5300, 260);
        DGRBP::Connect(ClampSh->GetReturnValuePin(), ShufDiv->FindPin(TEXT("A")));
        ShufDiv->FindPin(TEXT("B"))->DefaultValue = TEXT("1.05");
        UK2Node_CallFunction* ShufT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 5440, 260);
        ShufT->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(ShufDiv->GetReturnValuePin(), ShufT->FindPin(TEXT("B")));
        UK2Node_CallFunction* ShufTPi = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 5580, 260);
        DGRBP::Connect(ShufT->GetReturnValuePin(), ShufTPi->FindPin(TEXT("A")));
        ShufTPi->FindPin(TEXT("B"))->DefaultValue = TEXT("3.14159265");
        UK2Node_CallFunction* ShufEnv = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Sin"), 5720, 260);
        DGRBP::Connect(ShufTPi->GetReturnValuePin(), ShufEnv->FindPin(TEXT("A")));
        UK2Node_CallFunction* SeqF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 5580, 180);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("ShuffleSeqCount"), 5440, 180)->FindPin(TEXT("ShuffleSeqCount")), SeqF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* ShufSeed = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 5720, 180);
        DGRBP::Connect(SeqF->GetReturnValuePin(), ShufSeed->FindPin(TEXT("A")));
        ShufSeed->FindPin(TEXT("B"))->DefaultValue = TEXT("1.73");

        // --- Animate the 3 candelabra eyes (black closed lids; lids part smoothly when FamRuleGauge >= i+1) ---
        UEdGraphNode* CurAnim = SetShTm;
        for (int32 i = 0; i < 3; ++i) {
            const int32 EX = 4920 + i * 560;
            const FString EAN = FString::Printf(TEXT("EyeOpenAlpha%d"), i);
            const FString UPN = FString::Printf(TEXT("EyeUpperLid%d"), i);
            const FString LWN = FString::Printf(TEXT("EyeLowerLid%d"), i);
            UK2Node_CallFunction* GeG = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), EX, 760);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("RepFamRuleGauge"), EX - 140, 760)->FindPin(TEXT("RepFamRuleGauge")), GeG->FindPin(TEXT("A")));
            GeG->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i + 1);
            UK2Node_CallFunction* EyeWant = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), EX + 140, 760);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), EyeWant->FindPin(TEXT("A")));
            DGRBP::Connect(GeG->GetReturnValuePin(), EyeWant->FindPin(TEXT("B")));
            UK2Node_CallFunction* EyeTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), EX + 260, 760);
            DGRBP::Connect(EyeWant->GetReturnValuePin(), EyeTgt->FindPin(TEXT("bPickA")));
            EyeTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            EyeTgt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* EyeInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), EX + 140, 680);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *EAN, EX, 680)->FindPin(*EAN), EyeInt->FindPin(TEXT("Current")));
            DGRBP::Connect(EyeTgt->GetReturnValuePin(), EyeInt->FindPin(TEXT("Target")));
            DGRBP::Connect(DeltaPin, EyeInt->FindPin(TEXT("DeltaTime")));
            EyeInt->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("6.0");
            UK2Node_VariableSet* SetEA = DGRBP::AddVarSet(EG, *EAN, EX + 140, 360);
            DGRBP::Connect(EyeInt->GetReturnValuePin(), SetEA->FindPin(*EAN));
            DGRBP::Exec(CurAnim, SetEA);

            // Hinge = local X. UE +Roll moves the front (-Y) edge up: upper lid opens with +72 deg, lower lid with -46 deg
            UK2Node_CallFunction* UpRoll = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), EX + 260, 600);
            DGRBP::Connect(EyeInt->GetReturnValuePin(), UpRoll->FindPin(TEXT("A")));
            UpRoll->FindPin(TEXT("B"))->DefaultValue = TEXT("72.0");
            UK2Node_CallFunction* MkUpR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), EX + 380, 600);
            DGRBP::Connect(UpRoll->GetReturnValuePin(), MkUpR->FindPin(TEXT("Roll")));
            UK2Node_CallFunction* SetUpR = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), EX + 300, 360);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *UPN, EX + 240, 480)->FindPin(*UPN), SetUpR->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkUpR->GetReturnValuePin(), SetUpR->FindPin(TEXT("NewRotation")));
            DGRBP::Exec(SetEA, SetUpR);

            UK2Node_CallFunction* LwRoll = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), EX + 260, 540);
            DGRBP::Connect(EyeInt->GetReturnValuePin(), LwRoll->FindPin(TEXT("A")));
            LwRoll->FindPin(TEXT("B"))->DefaultValue = TEXT("-46.0");
            UK2Node_CallFunction* MkLwR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), EX + 380, 540);
            DGRBP::Connect(LwRoll->GetReturnValuePin(), MkLwR->FindPin(TEXT("Roll")));
            UK2Node_CallFunction* SetLwR = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), EX + 460, 360);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *LWN, EX + 400, 480)->FindPin(*LWN), SetLwR->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkLwR->GetReturnValuePin(), SetLwR->FindPin(TEXT("NewRotation")));
            DGRBP::Exec(SetUpR, SetLwR);
            CurAnim = SetLwR;
        }

        // --- Animate 3 Shot Glasses: chaos shuffle + disappear/appear + rising liquid + hover/select lift & ring ---
        const float TickShotXs[3] = { 24.0f, 0.0f, -24.0f };
        for (int32 i = 0; i < 3; ++i) {
            const int32 LXBase = 6700 + i * 1100;
            const FString GName = FString::Printf(TEXT("ShotGlass%d"), i);
            const FString LName = FString::Printf(TEXT("ShotLiquid%d"), i);
            const FString RName = FString::Printf(TEXT("ShotRing%d"), i);
            const FString BName = FString::Printf(TEXT("GlassBroken%d"), i);
            const FString TName = FString::Printf(TEXT("GlassTaken%d"), i);
            const FString AName = FString::Printf(TEXT("HoverLiftAlpha%d"), i);
            const FString SclName = FString::Printf(TEXT("GlassScaleAlpha%d"), i);
            const FString FlName = FString::Printf(TEXT("GlassFillAlpha%d"), i);

            auto FltBin = [&](const TCHAR* Fn, UEdGraphPin* A, const TCHAR* DefA, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
                UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), Fn, OX, OY);
                if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = DefA;
                if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
                return N->GetReturnValuePin();
            };

            // Alive = bIsSideB && !Broken && !Taken
            UK2Node_CallFunction* NotB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), LXBase, 680);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *BName, LXBase - 120, 680)->FindPin(*BName), NotB->FindPin(TEXT("A")));
            UK2Node_CallFunction* NotTk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), LXBase, 740);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *TName, LXBase - 120, 740)->FindPin(*TName), NotTk->FindPin(TEXT("A")));
            UK2Node_CallFunction* Alive0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 120, 700);
            DGRBP::Connect(NotB->GetReturnValuePin(), Alive0->FindPin(TEXT("A")));
            DGRBP::Connect(NotTk->GetReturnValuePin(), Alive0->FindPin(TEXT("B")));
            UK2Node_CallFunction* Alive = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 240, 700);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), Alive->FindPin(TEXT("A")));
            DGRBP::Connect(Alive0->GetReturnValuePin(), Alive->FindPin(TEXT("B")));

            // Hover/select lift + ring (suppressed while shuffling or freshly vanishing)
            UK2Node_CallFunction* EqH = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), LXBase, 520);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("RepHoveredGlassIdx"), LXBase - 140, 520)->FindPin(TEXT("RepHoveredGlassIdx")), EqH->FindPin(TEXT("A")));
            EqH->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* EqS = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), LXBase, 580);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("RepSelectedGlass0"), LXBase - 140, 580)->FindPin(TEXT("RepSelectedGlass0")), EqS->FindPin(TEXT("A")));
            EqS->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* OrHS = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), LXBase + 140, 540);
            DGRBP::Connect(EqH->GetReturnValuePin(), OrHS->FindPin(TEXT("A")));
            DGRBP::Connect(EqS->GetReturnValuePin(), OrHS->FindPin(TEXT("B")));
            UK2Node_CallFunction* NotSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), LXBase + 140, 620);
            DGRBP::Connect(IsShuf->GetReturnValuePin(), NotSh->FindPin(TEXT("A")));
            UK2Node_CallFunction* W1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 260, 560);
            DGRBP::Connect(OrHS->GetReturnValuePin(), W1->FindPin(TEXT("A")));
            DGRBP::Connect(NotSh->GetReturnValuePin(), W1->FindPin(TEXT("B")));
            UK2Node_CallFunction* WantLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 380, 560);
            DGRBP::Connect(Alive->GetReturnValuePin(), WantLift->FindPin(TEXT("A")));
            DGRBP::Connect(W1->GetReturnValuePin(), WantLift->FindPin(TEXT("B")));

            UK2Node_CallFunction* TgtA = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), LXBase + 500, 560);
            DGRBP::Connect(WantLift->GetReturnValuePin(), TgtA->FindPin(TEXT("bPickA")));
            TgtA->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0"); TgtA->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* InterpL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), LXBase + 280, 440);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *AName, LXBase + 140, 440)->FindPin(*AName), InterpL->FindPin(TEXT("Current")));
            DGRBP::Connect(TgtA->GetReturnValuePin(), InterpL->FindPin(TEXT("Target")));
            DGRBP::Connect(DeltaPin, InterpL->FindPin(TEXT("DeltaTime")));
            InterpL->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("12.0");
            UK2Node_VariableSet* SetA = DGRBP::AddVarSet(EG, *AName, LXBase + 140, 360);
            DGRBP::Connect(InterpL->GetReturnValuePin(), SetA->FindPin(*AName));
            DGRBP::Exec(CurAnim, SetA);

            // Smooth appear/disappear scale
            UK2Node_CallFunction* TgtScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), LXBase + 380, 700);
            DGRBP::Connect(Alive->GetReturnValuePin(), TgtScl->FindPin(TEXT("bPickA")));
            DGRBP::Connect(AppearScale->GetReturnValuePin(), TgtScl->FindPin(TEXT("A")));
            TgtScl->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* InterpScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), LXBase + 520, 700);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *SclName, LXBase + 400, 780)->FindPin(*SclName), InterpScl->FindPin(TEXT("Current")));
            DGRBP::Connect(TgtScl->GetReturnValuePin(), InterpScl->FindPin(TEXT("Target")));
            DGRBP::Connect(DeltaPin, InterpScl->FindPin(TEXT("DeltaTime")));
            InterpScl->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("11.0");
            UK2Node_VariableSet* SetSclA = DGRBP::AddVarSet(EG, *SclName, LXBase + 300, 360);
            DGRBP::Connect(InterpScl->GetReturnValuePin(), SetSclA->FindPin(*SclName));
            DGRBP::Exec(SetA, SetSclA);

            UK2Node_VariableSet* SetFlA = DGRBP::AddVarSet(EG, *FlName, LXBase + 440, 360);
            DGRBP::Connect(FillTarget->GetReturnValuePin(), SetFlA->FindPin(*FlName));
            DGRBP::Exec(SetSclA, SetFlA);

            // Chaos shuffle offsets (high-frequency overlapping figure-8s with per-shuffle phase seed)
            const FString OffStr = FString::SanitizeFloat(float(i) * 2.0944f);
            UEdGraphPin* PhX = FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), ShufT->GetReturnValuePin(), nullptr, nullptr, TEXT("29.0"), LXBase, 860), nullptr, nullptr, *OffStr, LXBase + 130, 860), nullptr, ShufSeed->GetReturnValuePin(), nullptr, LXBase + 260, 860);
            UEdGraphPin* PhY = FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), ShufT->GetReturnValuePin(), nullptr, nullptr, TEXT("23.0"), LXBase, 920), nullptr, nullptr, *OffStr, LXBase + 130, 920), nullptr, FltBin(TEXT("Multiply_FloatFloat"), ShufSeed->GetReturnValuePin(), nullptr, nullptr, TEXT("1.41"), LXBase + 130, 970), nullptr, LXBase + 260, 920);
            UEdGraphPin* PhM = FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), ShufT->GetReturnValuePin(), nullptr, nullptr, TEXT("11.7"), LXBase, 1020), nullptr, FltBin(TEXT("Add_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i) * 1.3f), FltBin(TEXT("Multiply_FloatFloat"), ShufSeed->GetReturnValuePin(), nullptr, nullptr, TEXT("0.7"), LXBase + 130, 1060), nullptr, LXBase + 260, 1020), nullptr, LXBase + 380, 1020);
            UEdGraphPin* PhZ = FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), ShufT->GetReturnValuePin(), nullptr, nullptr, TEXT("19.0"), LXBase, 1100), nullptr, nullptr, *FString::SanitizeFloat(float(i) * 1.57f), LXBase + 130, 1100);

            UK2Node_CallFunction* SinX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Sin"), LXBase + 400, 860); DGRBP::Connect(PhX, SinX->FindPin(TEXT("A")));
            UK2Node_CallFunction* CosY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Cos"), LXBase + 400, 920); DGRBP::Connect(PhY, CosY->FindPin(TEXT("A")));
            UK2Node_CallFunction* CosM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Cos"), LXBase + 520, 1020); DGRBP::Connect(PhM, CosM->FindPin(TEXT("A")));
            UK2Node_CallFunction* SinZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Sin"), LXBase + 280, 1100); DGRBP::Connect(PhZ, SinZ->FindPin(TEXT("A")));
            UK2Node_CallFunction* AbsZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Abs"), LXBase + 400, 1100); DGRBP::Connect(SinZ->GetReturnValuePin(), AbsZ->FindPin(TEXT("A")));

            UEdGraphPin* ShufXRaw = FltBin(TEXT("Multiply_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), nullptr, TEXT("26.0"), SinX->GetReturnValuePin(), nullptr, LXBase + 540, 860), nullptr, FltBin(TEXT("Add_FloatFloat"), nullptr, TEXT("0.45"), FltBin(TEXT("Multiply_FloatFloat"), nullptr, TEXT("0.55"), CosM->GetReturnValuePin(), nullptr, LXBase + 660, 1020), nullptr, LXBase + 780, 1020), nullptr, LXBase + 720, 860);
            UK2Node_CallFunction* ShufXLerp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), LXBase + 860, 860);
            ShufXLerp->FindPin(TEXT("A"))->DefaultValue = FString::SanitizeFloat(TickShotXs[i]);
            DGRBP::Connect(ShufXRaw, ShufXLerp->FindPin(TEXT("B")));
            DGRBP::Connect(ShufEnv->GetReturnValuePin(), ShufXLerp->FindPin(TEXT("Alpha")));
            UEdGraphPin* ShufY = FltBin(TEXT("Multiply_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), nullptr, TEXT("9.5"), CosY->GetReturnValuePin(), nullptr, LXBase + 540, 920), nullptr, ShufEnv->GetReturnValuePin(), nullptr, LXBase + 720, 920);
            UEdGraphPin* ShufZ = FltBin(TEXT("Add_FloatFloat"), nullptr, TEXT("1.2"), FltBin(TEXT("Multiply_FloatFloat"), FltBin(TEXT("Multiply_FloatFloat"), nullptr, TEXT("2.8"), AbsZ->GetReturnValuePin(), nullptr, LXBase + 540, 1100), nullptr, ShufEnv->GetReturnValuePin(), nullptr, LXBase + 720, 1100), nullptr, LXBase + 860, 1100);

            // Normal Z = 1.2 + HoverLift*7.5 + (1 - GlassScaleAlpha)*4.0 (smooth vanish lifts slightly off tray!)
            UEdGraphPin* NormZ = FltBin(TEXT("Add_FloatFloat"), FltBin(TEXT("Add_FloatFloat"), nullptr, TEXT("1.2"), FltBin(TEXT("Multiply_FloatFloat"), InterpL->GetReturnValuePin(), nullptr, nullptr, TEXT("7.5"), LXBase + 520, 460), nullptr, LXBase + 660, 460), nullptr, FltBin(TEXT("Multiply_FloatFloat"), FltBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), InterpScl->GetReturnValuePin(), nullptr, LXBase + 660, 560), nullptr, nullptr, TEXT("4.0"), LXBase + 780, 560), nullptr, LXBase + 800, 460);

            UK2Node_CallFunction* FinalX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), LXBase + 920, 420);
            DGRBP::Connect(IsShuf->GetReturnValuePin(), FinalX->FindPin(TEXT("bPickA")));
            DGRBP::Connect(ShufXLerp->GetReturnValuePin(), FinalX->FindPin(TEXT("A")));
            FinalX->FindPin(TEXT("B"))->DefaultValue = FString::SanitizeFloat(TickShotXs[i]);
            UK2Node_CallFunction* FinalY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), LXBase + 920, 480);
            DGRBP::Connect(IsShuf->GetReturnValuePin(), FinalY->FindPin(TEXT("bPickA")));
            DGRBP::Connect(ShufY, FinalY->FindPin(TEXT("A")));
            FinalY->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* FinalZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), LXBase + 920, 540);
            DGRBP::Connect(IsShuf->GetReturnValuePin(), FinalZ->FindPin(TEXT("bPickA")));
            DGRBP::Connect(ShufZ, FinalZ->FindPin(TEXT("A")));
            DGRBP::Connect(NormZ, FinalZ->FindPin(TEXT("B")));

            UK2Node_CallFunction* MakeGLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), LXBase + 1040, 460);
            DGRBP::Connect(FinalX->GetReturnValuePin(), MakeGLoc->FindPin(TEXT("X")));
            DGRBP::Connect(FinalY->GetReturnValuePin(), MakeGLoc->FindPin(TEXT("Y")));
            DGRBP::Connect(FinalZ->GetReturnValuePin(), MakeGLoc->FindPin(TEXT("Z")));

            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, *GName, LXBase + 540, 260);
            UK2Node_CallFunction* SetGL = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), LXBase + 580, 360);
            DGRBP::Connect(GetSG->FindPin(*GName), SetGL->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MakeGLoc->GetReturnValuePin(), SetGL->FindPin(TEXT("NewLocation")));
            DGRBP::Exec(SetFlA, SetGL);

            UK2Node_CallFunction* MkGScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), LXBase + 700, 260);
            DGRBP::Connect(InterpScl->GetReturnValuePin(), MkGScl->FindPin(TEXT("X")));
            DGRBP::Connect(InterpScl->GetReturnValuePin(), MkGScl->FindPin(TEXT("Y")));
            DGRBP::Connect(InterpScl->GetReturnValuePin(), MkGScl->FindPin(TEXT("Z")));
            UK2Node_CallFunction* SetGScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), LXBase + 720, 360);
            DGRBP::Connect(GetSG->FindPin(*GName), SetGScl->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkGScl->GetReturnValuePin(), SetGScl->FindPin(TEXT("NewScale3D")));
            DGRBP::Exec(SetGL, SetGScl);

            UK2Node_CallFunction* GVisOk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), LXBase + 820, 260);
            DGRBP::Connect(InterpScl->GetReturnValuePin(), GVisOk->FindPin(TEXT("A")));
            GVisOk->FindPin(TEXT("B"))->DefaultValue = TEXT("0.03");
            UK2Node_CallFunction* SetGV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), LXBase + 840, 360);
            DGRBP::Connect(GetSG->FindPin(*GName), SetGV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GVisOk->GetReturnValuePin(), SetGV->FindPin(TEXT("bNewVisibility")));
            SetGV->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
            DGRBP::Exec(SetGScl, SetGV);

            // Live rising liquid cylinder inside shot glass (0.0 empty -> 1.0 full!)
            UK2Node_VariableGet* GetLQ = DGRBP::AddVarGet(EG, *LName, LXBase + 920, 220);
            UK2Node_CallFunction* LqVis = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 960, 260);
            DGRBP::Connect(GVisOk->GetReturnValuePin(), LqVis->FindPin(TEXT("A")));
            UK2Node_CallFunction* FillGt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), LXBase + 900, 140);
            DGRBP::Connect(FillTarget->GetReturnValuePin(), FillGt->FindPin(TEXT("A")));
            FillGt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.02");
            DGRBP::Connect(FillGt->GetReturnValuePin(), LqVis->FindPin(TEXT("B")));
            UK2Node_CallFunction* SetLQVis = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), LXBase + 960, 360);
            DGRBP::Connect(GetLQ->FindPin(*LName), SetLQVis->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(LqVis->GetReturnValuePin(), SetLQVis->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetGV, SetLQVis);

            UEdGraphPin* LqZ = FltBin(TEXT("Add_FloatFloat"), nullptr, TEXT("1.65"), FltBin(TEXT("Multiply_FloatFloat"), FillTarget->GetReturnValuePin(), nullptr, nullptr, TEXT("2.60"), LXBase + 980, 140), nullptr, LXBase + 1060, 140);
            UK2Node_CallFunction* MkLqLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), LXBase + 1060, 220);
            DGRBP::Connect(LqZ, MkLqLoc->FindPin(TEXT("Z")));
            UK2Node_CallFunction* SetLQLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), LXBase + 1060, 360);
            DGRBP::Connect(GetLQ->FindPin(*LName), SetLQLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkLqLoc->GetReturnValuePin(), SetLQLoc->FindPin(TEXT("NewLocation")));
            DGRBP::Exec(SetLQVis, SetLQLoc);

            UEdGraphPin* LqXY = FltBin(TEXT("Add_FloatFloat"), nullptr, TEXT("0.040"), FltBin(TEXT("Multiply_FloatFloat"), FillTarget->GetReturnValuePin(), nullptr, nullptr, TEXT("0.005"), LXBase + 1080, 80), nullptr, LXBase + 1160, 80);
            UEdGraphPin* LqSZ = FltBin(TEXT("Multiply_FloatFloat"), FillTarget->GetReturnValuePin(), nullptr, nullptr, TEXT("0.052"), LXBase + 1160, 140);
            UK2Node_CallFunction* MkLqScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), LXBase + 1160, 220);
            DGRBP::Connect(LqXY, MkLqScl->FindPin(TEXT("X")));
            DGRBP::Connect(LqXY, MkLqScl->FindPin(TEXT("Y")));
            DGRBP::Connect(LqSZ, MkLqScl->FindPin(TEXT("Z")));
            UK2Node_CallFunction* SetLQScl = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), LXBase + 1180, 360);
            DGRBP::Connect(GetLQ->FindPin(*LName), SetLQScl->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkLqScl->GetReturnValuePin(), SetLQScl->FindPin(TEXT("NewScale3D")));
            DGRBP::Exec(SetLQLoc, SetLQScl);

            UK2Node_CallFunction* SetRV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), LXBase + 1300, 360);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *RName, LXBase + 1220, 260)->FindPin(*RName), SetRV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(WantLift->GetReturnValuePin(), SetRV->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetLQScl, SetRV);

            // Re-sync 3D beer badge visibility every tick once RefillElapsed >= 0.32 & ShuffleTimer <= 0.0 (fixes missing/chaotic badges!)
            const FString BNameT = FString::Printf(TEXT("GlassBadge%d"), i);
            const FString WNameT = FString::Printf(TEXT("bWantBadgeVis%d"), i);
            UK2Node_CallFunction* RefReady = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), LXBase + 1220, 480);
            DGRBP::Connect(ClampRef->GetReturnValuePin(), RefReady->FindPin(TEXT("A")));
            RefReady->FindPin(TEXT("B"))->DefaultValue = TEXT("0.32");
            UK2Node_CallFunction* AnimReady = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 1340, 480);
            DGRBP::Connect(NotSh->GetReturnValuePin(), AnimReady->FindPin(TEXT("A")));
            DGRBP::Connect(RefReady->GetReturnValuePin(), AnimReady->FindPin(TEXT("B")));
            UK2Node_CallFunction* ShowBdg0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 1440, 480);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *WNameT, LXBase + 1340, 560)->FindPin(*WNameT), ShowBdg0->FindPin(TEXT("A")));
            DGRBP::Connect(AnimReady->GetReturnValuePin(), ShowBdg0->FindPin(TEXT("B")));
            UK2Node_CallFunction* ShowBdg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), LXBase + 1540, 480);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), ShowBdg->FindPin(TEXT("A")));
            DGRBP::Connect(ShowBdg0->GetReturnValuePin(), ShowBdg->FindPin(TEXT("B")));
            UK2Node_CallFunction* SetBdgV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), LXBase + 1460, 360);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *BNameT, LXBase + 1420, 260)->FindPin(*BNameT), SetBdgV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ShowBdg->GetReturnValuePin(), SetBdgV->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(SetRV, SetBdgV);
            CurAnim = SetBdgV;
        }

        // --- Animate 3D Curved Card Fan in front of seated dwarf (Phase 3 only!) ---
        {
            const int32 FXB = 10200;
            UK2Node_CallFunction* IsP3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), FXB, 560);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanBattlePhase"), FXB - 140, 560)->FindPin(TEXT("FanBattlePhase")), IsP3->FindPin(TEXT("A")));
            IsP3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
            UK2Node_CallFunction* HasCards = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB, 620);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB - 140, 620)->FindPin(TEXT("FanHandCount")), HasCards->FindPin(TEXT("A")));
            HasCards->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* ShufDone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), FXB, 680);
            DGRBP::Connect(ClampSh->GetReturnValuePin(), ShufDone->FindPin(TEXT("A")));
            ShufDone->FindPin(TEXT("B"))->DefaultValue = TEXT("0.22");
            UK2Node_CallFunction* F1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 140, 580);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), F1->FindPin(TEXT("A")));
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHasSeated"), FXB, 500)->FindPin(TEXT("FanHasSeated")), F1->FindPin(TEXT("B")));
            UK2Node_CallFunction* F2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 140, 640);
            DGRBP::Connect(IsP3->GetReturnValuePin(), F2->FindPin(TEXT("A")));
            DGRBP::Connect(HasCards->GetReturnValuePin(), F2->FindPin(TEXT("B")));
            UK2Node_CallFunction* F3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 260, 610);
            DGRBP::Connect(F1->GetReturnValuePin(), F3->FindPin(TEXT("A")));
            DGRBP::Connect(F2->GetReturnValuePin(), F3->FindPin(TEXT("B")));
            UK2Node_CallFunction* ShowFan = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 380, 640);
            DGRBP::Connect(F3->GetReturnValuePin(), ShowFan->FindPin(TEXT("A")));
            DGRBP::Connect(ShufDone->GetReturnValuePin(), ShowFan->FindPin(TEXT("B")));

            UK2Node_CallFunction* FanTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), FXB + 500, 640);
            DGRBP::Connect(ShowFan->GetReturnValuePin(), FanTgt->FindPin(TEXT("bPickA")));
            FanTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0"); FanTgt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* FanInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), FXB + 480, 480);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardFanRevealAlpha"), FXB + 340, 480)->FindPin(TEXT("CardFanRevealAlpha")), FanInt->FindPin(TEXT("Current")));
            DGRBP::Connect(FanTgt->GetReturnValuePin(), FanInt->FindPin(TEXT("Target")));
            DGRBP::Connect(DeltaPin, FanInt->FindPin(TEXT("DeltaTime")));
            FanInt->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("9.0");
            UK2Node_VariableSet* SetFanA = DGRBP::AddVarSet(EG, TEXT("CardFanRevealAlpha"), FXB + 480, 360);
            DGRBP::Connect(FanInt->GetReturnValuePin(), SetFanA->FindPin(TEXT("CardFanRevealAlpha")));
            DGRBP::Exec(CurAnim, SetFanA);

            // Tick CardLaunchTimer (short upward pull-out pulse on instant-use card click)
            UK2Node_CallFunction* DecLT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), FXB + 520, 260);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardLaunchTimer"), FXB + 380, 260)->FindPin(TEXT("CardLaunchTimer")), DecLT->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, DecLT->FindPin(TEXT("B")));
            UK2Node_CallFunction* ClampLT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), FXB + 640, 260);
            DGRBP::Connect(DecLT->GetReturnValuePin(), ClampLT->FindPin(TEXT("A")));
            ClampLT->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_VariableSet* SetLT = DGRBP::AddVarSet(EG, TEXT("CardLaunchTimer"), FXB + 620, 360);
            DGRBP::Connect(ClampLT->GetReturnValuePin(), SetLT->FindPin(TEXT("CardLaunchTimer")));
            DGRBP::Exec(SetFanA, SetLT);
            CurAnim = SetLT;

            // Two-stage deck enter/exit animation:
            // Stage 1 (0.00 -> 0.42): rise rapidly from below/off-screen near dwarf's right wrist as a collapsed stack
            // Stage 2 (0.38 -> 1.00): unfold smoothly into a fan; reverse order on exit (fold -> drop off-screen)
            auto FBinStage = [&](const TCHAR* Fn, UEdGraphPin* A, const TCHAR* DefA, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
                UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), Fn, OX, OY);
                if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = DefA;
                if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
                return N->GetReturnValuePin();
            };
            UK2Node_CallFunction* LiftClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), FXB + 620, 560);
            DGRBP::Connect(FBinStage(TEXT("Divide_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.42"), FXB + 500, 560), LiftClp->FindPin(TEXT("Value")));
            LiftClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
            LiftClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
            // EaseOutQuad: t * (2 - t)
            UEdGraphPin* LiftEase = FBinStage(TEXT("Multiply_FloatFloat"), LiftClp->GetReturnValuePin(), nullptr,
                FBinStage(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), LiftClp->GetReturnValuePin(), nullptr, FXB + 740, 580), nullptr, FXB + 860, 560);

            UK2Node_CallFunction* SprClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), FXB + 620, 640);
            DGRBP::Connect(FBinStage(TEXT("Divide_FloatFloat"),
                FBinStage(TEXT("Subtract_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.38"), FXB + 460, 640), nullptr,
                nullptr, TEXT("0.62"), FXB + 540, 640), SprClp->FindPin(TEXT("Value")));
            SprClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
            SprClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
            UEdGraphPin* SpreadEase = FBinStage(TEXT("Multiply_FloatFloat"), SprClp->GetReturnValuePin(), nullptr,
                FBinStage(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), SprClp->GetReturnValuePin(), nullptr, FXB + 740, 660), nullptr, FXB + 860, 640);

            UK2Node_CallFunction* LaunchAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), FXB + 760, 260);
            DGRBP::Connect(ClampLT->GetReturnValuePin(), LaunchAct->FindPin(TEXT("A")));
            LaunchAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

            UK2Node_CallFunction* NMinus1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), FXB + 640, 740);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB + 500, 740)->FindPin(TEXT("FanHandCount")), NMinus1->FindPin(TEXT("A")));
            NMinus1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* NMinus1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), FXB + 760, 740);
            DGRBP::Connect(NMinus1->GetReturnValuePin(), NMinus1F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* HalfCnt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), FXB + 880, 740);
            DGRBP::Connect(NMinus1F->GetReturnValuePin(), HalfCnt->FindPin(TEXT("A")));
            HalfCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.5");

            UK2Node_CallFunction* TightFan = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB + 640, 820);
            DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB + 500, 820)->FindPin(TEXT("FanHandCount")), TightFan->FindPin(TEXT("A")));
            TightFan->FindPin(TEXT("B"))->DefaultValue = TEXT("6");
            UK2Node_CallFunction* StepXNode = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), FXB + 780, 820);
            DGRBP::Connect(TightFan->GetReturnValuePin(), StepXNode->FindPin(TEXT("bPickA")));
            StepXNode->FindPin(TEXT("A"))->DefaultValue = TEXT("-5.0");
            StepXNode->FindPin(TEXT("B"))->DefaultValue = TEXT("-7.2");

            for (int32 i = 0; i < 10; ++i) {
                const int32 CX = FXB + 960 + i * 860;
                const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
                const FString PopN = FString::Printf(TEXT("CardPopAlpha%d"), i);

                UK2Node_CallFunction* InHand = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, 560);
                InHand->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
                DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), CX - 140, 560)->FindPin(TEXT("FanHandCount")), InHand->FindPin(TEXT("B")));
                UK2Node_CallFunction* RevVis = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), CX, 620);
                DGRBP::Connect(FanInt->GetReturnValuePin(), RevVis->FindPin(TEXT("A")));
                RevVis->FindPin(TEXT("B"))->DefaultValue = TEXT("0.04");
                UK2Node_CallFunction* CVis = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 130, 590);
                DGRBP::Connect(InHand->GetReturnValuePin(), CVis->FindPin(TEXT("A")));
                DGRBP::Connect(RevVis->GetReturnValuePin(), CVis->FindPin(TEXT("B")));

                UK2Node_CallFunction* IsSel = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 680);
                DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalSelectedCardIdx"), CX - 140, 680)->FindPin(TEXT("LocalSelectedCardIdx")), IsSel->FindPin(TEXT("A")));
                IsSel->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
                UK2Node_CallFunction* IsHov = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 740);
                DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredCardIdx"), CX - 140, 740)->FindPin(TEXT("LocalHoveredCardIdx")), IsHov->FindPin(TEXT("A")));
                IsHov->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
                UK2Node_CallFunction* EqLaunch = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 860);
                DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardLaunchIdx"), CX - 140, 860)->FindPin(TEXT("CardLaunchIdx")), EqLaunch->FindPin(TEXT("A")));
                EqLaunch->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
                UK2Node_CallFunction* IsLaunched = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 140, 860);
                DGRBP::Connect(LaunchAct->GetReturnValuePin(), IsLaunched->FindPin(TEXT("A")));
                DGRBP::Connect(EqLaunch->GetReturnValuePin(), IsLaunched->FindPin(TEXT("B")));

                UK2Node_CallFunction* TickMaskAnd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), CX, 800);
                DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("DiscardMarkedMask"), CX - 140, 800)->FindPin(TEXT("DiscardMarkedMask")), TickMaskAnd->FindPin(TEXT("A")));
                TickMaskAnd->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(1 << i);
                UK2Node_CallFunction* IsMarked = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), CX + 140, 800);
                DGRBP::Connect(TickMaskAnd->GetReturnValuePin(), IsMarked->FindPin(TEXT("A")));
                IsMarked->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
                UK2Node_CallFunction* IsSelOrMarked = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), CX + 140, 680);
                DGRBP::Connect(IsSel->GetReturnValuePin(), IsSelOrMarked->FindPin(TEXT("A")));
                DGRBP::Connect(IsMarked->GetReturnValuePin(), IsSelOrMarked->FindPin(TEXT("B")));

                UK2Node_CallFunction* PopH = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 140, 740);
                DGRBP::Connect(IsHov->GetReturnValuePin(), PopH->FindPin(TEXT("bPickA")));
                PopH->FindPin(TEXT("A"))->DefaultValue = TEXT("0.55"); PopH->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
                UK2Node_CallFunction* PopSM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, 700);
                DGRBP::Connect(IsSelOrMarked->GetReturnValuePin(), PopSM->FindPin(TEXT("bPickA")));
                PopSM->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
                DGRBP::Connect(PopH->GetReturnValuePin(), PopSM->FindPin(TEXT("B")));
                UK2Node_CallFunction* PopTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, 760);
                DGRBP::Connect(IsLaunched->GetReturnValuePin(), PopTgt->FindPin(TEXT("bPickA")));
                PopTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.40");
                DGRBP::Connect(PopSM->GetReturnValuePin(), PopTgt->FindPin(TEXT("B")));

                UK2Node_CallFunction* PopInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), CX + 160, 480);
                DGRBP::Connect(DGRBP::AddVarGet(EG, *PopN, CX + 20, 480)->FindPin(*PopN), PopInt->FindPin(TEXT("Current")));
                DGRBP::Connect(PopTgt->GetReturnValuePin(), PopInt->FindPin(TEXT("Target")));
                DGRBP::Connect(DeltaPin, PopInt->FindPin(TEXT("DeltaTime")));
                PopInt->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("15.0");
                UK2Node_VariableSet* SetPop = DGRBP::AddVarSet(EG, *PopN, CX + 120, 360);
                DGRBP::Connect(PopInt->GetReturnValuePin(), SetPop->FindPin(*PopN));
                DGRBP::Exec(CurAnim, SetPop);

                // Offset = i - (FanHandCount - 1) * 0.5
                auto FBinC = [&](const TCHAR* Fn, UEdGraphPin* A, const TCHAR* DefA, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
                    UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), Fn, OX, OY);
                    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = DefA;
                    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
                    return N->GetReturnValuePin();
                };
                UEdGraphPin* Off = FBinC(TEXT("Subtract_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i)), HalfCnt->GetReturnValuePin(), nullptr, CX + 340, 820);
                UEdGraphPin* InvLift = FBinC(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), LiftEase, nullptr, CX + 340, 1020);
                // X = Offset * StepX * SpreadEase + (1 - LiftEase) * -8.0 (rises from right wrist, then spreads into fan)
                UEdGraphPin* CXSpread = FBinC(TEXT("Multiply_FloatFloat"),
                    FBinC(TEXT("Multiply_FloatFloat"), Off, nullptr, StepXNode->GetReturnValuePin(), nullptr, CX + 480, 820), nullptr,
                    SpreadEase, nullptr, CX + 580, 820);
                UEdGraphPin* CXLoc = FBinC(TEXT("Add_FloatFloat"), CXSpread, nullptr,
                    FBinC(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("-8.0"), CX + 480, 855), nullptr, CX + 680, 820);
                // Y = Abs(Offset)*0.6*SpreadEase - Pop*5.0 (convex fan + slide cleanly forward on hover/select)
                UK2Node_CallFunction* AbsOff = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Abs"), CX + 340, 880);
                DGRBP::Connect(Off, AbsOff->FindPin(TEXT("A")));
                UEdGraphPin* CYFan = FBinC(TEXT("Multiply_FloatFloat"),
                    FBinC(TEXT("Multiply_FloatFloat"), AbsOff->GetReturnValuePin(), nullptr, nullptr, TEXT("0.6"), CX + 460, 880), nullptr,
                    SpreadEase, nullptr, CX + 540, 880);
                UEdGraphPin* CYLoc = FBinC(TEXT("Subtract_FloatFloat"), CYFan, nullptr,
                    FBinC(TEXT("Multiply_FloatFloat"), PopInt->GetReturnValuePin(), nullptr, nullptr, TEXT("5.0"), CX + 460, 930), nullptr, CX + 640, 880);
                // Z = -Offset*Offset*0.55*SpreadEase + Pop*8.5 + (bMarked ? 6.5 : 0.0) - (1-LiftEase)*28.0
                UK2Node_CallFunction* MarkLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 460, 1020);
                DGRBP::Connect(IsMarked->GetReturnValuePin(), MarkLift->FindPin(TEXT("bPickA")));
                MarkLift->FindPin(TEXT("A"))->DefaultValue = TEXT("6.5");
                MarkLift->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
                UEdGraphPin* ZArc = FBinC(TEXT("Multiply_FloatFloat"),
                    FBinC(TEXT("Multiply_FloatFloat"), FBinC(TEXT("Multiply_FloatFloat"), Off, nullptr, Off, nullptr, CX + 340, 960), nullptr, nullptr, TEXT("-0.55"), CX + 460, 960), nullptr,
                    SpreadEase, nullptr, CX + 540, 960);
                UEdGraphPin* ZHide = FBinC(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("-28.0"), CX + 460, 1060);
                UEdGraphPin* ZBase = FBinC(TEXT("Add_FloatFloat"),
                    FBinC(TEXT("Add_FloatFloat"), ZArc, nullptr, FBinC(TEXT("Multiply_FloatFloat"), PopInt->GetReturnValuePin(), nullptr, nullptr, TEXT("8.5"), CX + 580, 960), nullptr, CX + 660, 960), nullptr,
                    ZHide, nullptr, CX + 740, 990);
                UEdGraphPin* CZLoc = FBinC(TEXT("Add_FloatFloat"), ZBase, nullptr, MarkLift->GetReturnValuePin(), nullptr, CX + 820, 990);
                // Roll = Offset * 8.0 * SpreadEase * (1 - Min(Pop,1) * 0.85)
                UK2Node_CallFunction* PopClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), CX + 380, 1130);
                DGRBP::Connect(PopInt->GetReturnValuePin(), PopClp->FindPin(TEXT("Value")));
                PopClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
                PopClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
                UEdGraphPin* CRoll = FBinC(TEXT("Multiply_FloatFloat"),
                    FBinC(TEXT("Multiply_FloatFloat"), FBinC(TEXT("Multiply_FloatFloat"), Off, nullptr, nullptr, TEXT("8.0"), CX + 460, 1080), nullptr, SpreadEase, nullptr, CX + 540, 1080), nullptr,
                    FBinC(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), FBinC(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.85"), CX + 520, 1130), nullptr, CX + 620, 1130), nullptr, CX + 720, 1080);
                // Scale = 0.036 * (1 + Pop * 0.22)
                UEdGraphPin* CScl = FBinC(TEXT("Multiply_FloatFloat"), nullptr, TEXT("0.036"), FBinC(TEXT("Add_FloatFloat"), nullptr, TEXT("1.0"), FBinC(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.22"), CX + 580, 1190), nullptr, CX + 680, 1190), nullptr, CX + 760, 1190);

                UK2Node_CallFunction* MkCLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 620, 480);
                DGRBP::Connect(CXLoc, MkCLoc->FindPin(TEXT("X")));
                DGRBP::Connect(CYLoc, MkCLoc->FindPin(TEXT("Y")));
                DGRBP::Connect(CZLoc, MkCLoc->FindPin(TEXT("Z")));
                UK2Node_CallFunction* MkCRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), CX + 620, 560);
                DGRBP::Connect(CRoll, MkCRot->FindPin(TEXT("Roll")));
                MkCRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("20.0");
                MkCRot->FindPin(TEXT("Yaw"))->DefaultValue = TEXT("-90.0");
                UK2Node_CallFunction* MkCScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 620, 640);
                DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("X")));
                DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("Y")));
                DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("Z")));

                UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(EG, *CFN, CX + 280, 260);
                UK2Node_CallFunction* SetCV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), CX + 300, 360);
                DGRBP::Connect(GetCF->FindPin(*CFN), SetCV->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(CVis->GetReturnValuePin(), SetCV->FindPin(TEXT("bNewVisibility")));
                DGRBP::Exec(SetPop, SetCV);

                UK2Node_CallFunction* SetCX = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), CX + 480, 360);
                DGRBP::Connect(GetCF->FindPin(*CFN), SetCX->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(MkCLoc->GetReturnValuePin(), SetCX->FindPin(TEXT("NewLocation")));
                DGRBP::Connect(MkCRot->GetReturnValuePin(), SetCX->FindPin(TEXT("NewRotation")));
                DGRBP::Exec(SetCV, SetCX);

                UK2Node_CallFunction* SetCS = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), CX + 680, 360);
                DGRBP::Connect(GetCF->FindPin(*CFN), SetCS->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(MkCScl->GetReturnValuePin(), SetCS->FindPin(TEXT("NewScale3D")));
                DGRBP::Exec(SetCX, SetCS);
                CurAnim = SetCS;
            }
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRBarCounter
