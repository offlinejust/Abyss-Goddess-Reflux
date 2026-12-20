#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrinkableActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "K2Node_MakeArray.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Materials/MaterialInterface.h"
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
    USoundBase* PourSFX = DGRBP::RequireAsset<USoundBase>(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"), OutErr);
    USoundClass* SfxSoundClass = Cast<USoundClass>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SFX"), USoundClass::StaticClass()));

    if (!ManifoldSM || !MugNozzlesSM || !ShotNozzlesSM || !CylinderSM || !VioletMat || !PourSFX) {
        OutErr = TEXT("Missing required BeerTaps StaticMesh / Material / PourSFX assets");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BeerTaps"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_BeerTaps");
        return nullptr;
    }

    // SCS Hierarchy: Root -> ManifoldMesh -> {MugNozzlesMesh, ShotNozzlesMesh -> VioletStream0..2, PourAudio}
    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* ManifoldNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ManifoldMesh"), RootNode);
    USCS_Node* MugNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugNozzlesMesh"), ManifoldNode);
    USCS_Node* ShotNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotNozzlesMesh"), ManifoldNode);
    USCS_Node* StreamRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("VioletStreamsRoot"), ShotNode);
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
        MugC->SetStaticMesh(MugNozzlesSM);
        MugC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // X=-4.2 compensates BP_DrinksBox1..4 asymmetry (77.0/27.3/-22.8/-73.1) when Taps are Yaw=180 relative to BarCounter
        MugC->SetRelativeLocation(FVector(-4.2f, -32.0f, 0.0f));
        MugC->SetVisibility(false, false);
    }
    if (UStaticMeshComponent* ShotC = Cast<UStaticMeshComponent>(ShotNode->ComponentTemplate)) {
        ShotC->SetStaticMesh(ShotNozzlesSM);
        ShotC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ShotC->SetRelativeLocation(FVector(0.0f, -32.0f, 0.0f));
        ShotC->SetVisibility(false, true);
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
            SC->SetRelativeLocation(FVector(StreamXs[i], 34.0f, 11.0f));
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
    DGRBP::AddVariable(BP, TEXT("CurrentLiftAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("CurrentNozzleAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("BoundDrinksBoxCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("ShotPourCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("bVioletStreamActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    UClass* DrinksBoxClass = DrinksBoxStub->GeneratedClass;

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
            UK2Node_CallFunction* IsModeA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 400, 100);
            DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeA->FindPin(TEXT("A")));
            IsModeA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

            UK2Node_CallFunction* IsModeB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 400, 220);
            DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeB->FindPin(TEXT("A")));
            IsModeB->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

            UK2Node_VariableGet* GetMug = DGRBP::AddVarGet(G, TEXT("MugNozzlesMesh"), 600, 100);
            UK2Node_CallFunction* VisMug = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 820, 0);
            DGRBP::Connect(GetMug->FindPin(TEXT("MugNozzlesMesh")), VisMug->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(IsModeA->GetReturnValuePin(), VisMug->FindPin(TEXT("bNewVisibility")));
            VisMug->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Entry, VisMug);

            UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(G, TEXT("ShotNozzlesMesh"), 980, 140);
            UK2Node_CallFunction* VisShot = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 1180, 0);
            DGRBP::Connect(GetShot->FindPin(TEXT("ShotNozzlesMesh")), VisShot->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(IsModeB->GetReturnValuePin(), VisShot->FindPin(TEXT("bNewVisibility")));
            VisShot->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
            DGRBP::Exec(VisMug, VisShot);

            // Play PourAudio on Mode B (TapMode == 2), Stop otherwise
            UK2Node_IfThenElse* BrAudio = DGRBP::AddBranch(G, 1440, 0);
            DGRBP::Exec(VisShot, BrAudio);
            DGRBP::Connect(IsModeB->GetReturnValuePin(), BrAudio->GetConditionPin());

            UK2Node_VariableGet* GetAud = DGRBP::AddVarGet(G, TEXT("PourAudio"), 1600, 140);
            UK2Node_CallFunction* PlayAud = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Play"), 1720, -60);
            DGRBP::Connect(GetAud->FindPin(TEXT("PourAudio")), PlayAud->FindPin(UEdGraphSchema_K2::PN_Self));
            PlayAud->FindPin(TEXT("StartTime"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrAudio, PlayAud, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* StopAud = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Stop"), 1720, 120);
            DGRBP::Connect(GetAud->FindPin(TEXT("PourAudio")), StopAud->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrAudio, StopAud, UEdGraphSchema_K2::PN_Else);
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
    UK2Node_CustomEvent* EvTriggerShot = DGRBP::AddCustomEvent(EG, TEXT("TriggerShotPourSequence"), 0, 0, 1000);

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

    // TriggerShotPourSequence -> ShotPourCount++ -> SetTapMode(2) -> K2_SetTimer("FinishShotPour", 0.90, false)
    {
        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(EG, TEXT("ShotPourCount"), 240, 1110);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 400, 1110);
        DGRBP::Connect(GetCnt->FindPin(TEXT("ShotPourCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(EG, TEXT("ShotPourCount"), 420, 1000);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("ShotPourCount")));
        DGRBP::Exec(EvTriggerShot, SetCnt);

        UK2Node_CallFunction* CallModeB = DGRBP::AddSelfCall(EG, TEXT("SetTapMode"), 700, 1000);
        CallModeB->FindPin(TEXT("NewMode"))->DefaultValue = TEXT("2");
        DGRBP::Exec(SetCnt, CallModeB);

        UK2Node_CallFunction* TimerFin = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 980, 1000);
        TimerFin->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishShotPour");
        TimerFin->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.90");
        TimerFin->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallModeB, TimerFin);
    }

    // HandleDrinksBoxStateChanged(State): if State == 1 -> SetTapMode(1) else -> RetractModeAIfIdle()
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

        UK2Node_CallFunction* CallRetIf = DGRBP::AddSelfCall(EG, TEXT("RetractModeAIfIdle"), 780, 1390);
        DGRBP::Exec(Br1, CallRetIf, UEdGraphSchema_K2::PN_Else);
    }

    // HandleDrinksBoxReady -> RetractModeAIfIdle()
    {
        UK2Node_CallFunction* CallRet = DGRBP::AddSelfCall(EG, TEXT("RetractModeAIfIdle"), 340, 1600);
        DGRBP::Exec(EvDrinkReady, CallRet);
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

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3680, 140);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3880, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BindAvail, IncI);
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

        // CurrentLiftAlpha = FInterpTo_Constant(CurrentLiftAlpha, TargetLift, Delta, 6.0)
        UK2Node_CallFunction* InterpLift = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), 1100, 480);
        DGRBP::Connect(GetLift->FindPin(TEXT("CurrentLiftAlpha")), InterpLift->FindPin(TEXT("Current")));
        DGRBP::Connect(TargetLift->GetReturnValuePin(), InterpLift->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, InterpLift->FindPin(TEXT("DeltaTime")));
        InterpLift->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("6.0");

        UK2Node_VariableSet* SetLift = DGRBP::AddVarSet(EG, TEXT("CurrentLiftAlpha"), 1360, 320);
        DGRBP::Connect(InterpLift->GetReturnValuePin(), SetLift->FindPin(TEXT("CurrentLiftAlpha")));
        DGRBP::Exec(TickEv, SetLift);

        // CurrentNozzleAlpha = FInterpTo_Constant(CurrentNozzleAlpha, TargetNoz, Delta, 6.0)
        UK2Node_CallFunction* InterpNoz = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), 1600, 480);
        DGRBP::Connect(GetNoz->FindPin(TEXT("CurrentNozzleAlpha")), InterpNoz->FindPin(TEXT("Current")));
        DGRBP::Connect(TargetNoz->GetReturnValuePin(), InterpNoz->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, InterpNoz->FindPin(TEXT("DeltaTime")));
        InterpNoz->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("6.0");

        UK2Node_VariableSet* SetNoz = DGRBP::AddVarSet(EG, TEXT("CurrentNozzleAlpha"), 1860, 320);
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), SetNoz->FindPin(TEXT("CurrentNozzleAlpha")));
        DGRBP::Exec(SetLift, SetNoz);

        // ManifoldMesh RelativeLocation = (0, 0, CurrentLiftAlpha * 35.0)
        UK2Node_CallFunction* LiftZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2100, 480);
        DGRBP::Connect(InterpLift->GetReturnValuePin(), LiftZ->FindPin(TEXT("A")));
        LiftZ->FindPin(TEXT("B"))->DefaultValue = TEXT("35.0");

        UK2Node_CallFunction* MakeManLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 2300, 480);
        MakeManLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("0.0");
        MakeManLoc->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(LiftZ->GetReturnValuePin(), MakeManLoc->FindPin(TEXT("Z")));

        UK2Node_VariableGet* GetMan = DGRBP::AddVarGet(EG, TEXT("ManifoldMesh"), 2300, 240);
        UK2Node_CallFunction* SetManLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), 2540, 320);
        DGRBP::Connect(GetMan->FindPin(TEXT("ManifoldMesh")), SetManLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeManLoc->GetReturnValuePin(), SetManLoc->FindPin(TEXT("NewLocation")));
        DGRBP::Exec(SetNoz, SetManLoc);

        // Nozzle Y = Lerp(-32.0, 0.0, CurrentNozzleAlpha)
        UK2Node_CallFunction* LerpY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2800, 480);
        LerpY->FindPin(TEXT("A"))->DefaultValue = TEXT("-32.0");
        LerpY->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), LerpY->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeMugLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 3000, 440);
        MakeMugLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("-4.2");
        DGRBP::Connect(LerpY->GetReturnValuePin(), MakeMugLoc->FindPin(TEXT("Y")));
        MakeMugLoc->FindPin(TEXT("Z"))->DefaultValue = TEXT("0.0");

        UK2Node_CallFunction* MakeShotLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 3000, 560);
        MakeShotLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(LerpY->GetReturnValuePin(), MakeShotLoc->FindPin(TEXT("Y")));
        MakeShotLoc->FindPin(TEXT("Z"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableGet* GetMug = DGRBP::AddVarGet(EG, TEXT("MugNozzlesMesh"), 3000, 240);
        UK2Node_CallFunction* SetMugLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), 3260, 320);
        DGRBP::Connect(GetMug->FindPin(TEXT("MugNozzlesMesh")), SetMugLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeMugLoc->GetReturnValuePin(), SetMugLoc->FindPin(TEXT("NewLocation")));
        DGRBP::Exec(SetManLoc, SetMugLoc);

        UK2Node_VariableGet* GetShot = DGRBP::AddVarGet(EG, TEXT("ShotNozzlesMesh"), 3480, 240);
        UK2Node_CallFunction* SetShotLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), 3680, 320);
        DGRBP::Connect(GetShot->FindPin(TEXT("ShotNozzlesMesh")), SetShotLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeShotLoc->GetReturnValuePin(), SetShotLoc->FindPin(TEXT("NewLocation")));
        DGRBP::Exec(SetMugLoc, SetShotLoc);

        // VioletStreamsRoot visible strictly when TapMode == 2 && CurrentNozzleAlpha >= 0.85
        UK2Node_CallFunction* IsModeB = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 3920, 460);
        DGRBP::Connect(GetMode->FindPin(TEXT("TapMode")), IsModeB->FindPin(TEXT("A")));
        IsModeB->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

        UK2Node_CallFunction* NozReady = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 3920, 560);
        DGRBP::Connect(InterpNoz->GetReturnValuePin(), NozReady->FindPin(TEXT("A")));
        NozReady->FindPin(TEXT("B"))->DefaultValue = TEXT("0.85");

        UK2Node_CallFunction* ShowStr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4120, 500);
        DGRBP::Connect(IsModeB->GetReturnValuePin(), ShowStr->FindPin(TEXT("A")));
        DGRBP::Connect(NozReady->GetReturnValuePin(), ShowStr->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetStrFlag = DGRBP::AddVarSet(EG, TEXT("bVioletStreamActive"), 4280, 320);
        DGRBP::Connect(ShowStr->GetReturnValuePin(), SetStrFlag->FindPin(TEXT("bVioletStreamActive")));
        DGRBP::Exec(SetShotLoc, SetStrFlag);

        UK2Node_VariableGet* GetStrRoot = DGRBP::AddVarGet(EG, TEXT("VioletStreamsRoot"), 4480, 240);
        UK2Node_CallFunction* SetStrVis = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 4560, 320);
        DGRBP::Connect(GetStrRoot->FindPin(TEXT("VioletStreamsRoot")), SetStrVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ShowStr->GetReturnValuePin(), SetStrVis->FindPin(TEXT("bNewVisibility")));
        SetStrVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetStrFlag, SetStrVis);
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
inline UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub, FString& OutErr) {
    UStaticMesh* BaseSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Base.SM_DGR_BarCounter_Base"), OutErr);
    UStaticMesh* LidSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Lid.SM_DGR_BarCounter_Lid"), OutErr);
    UStaticMesh* TraySM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Tray.SM_DGR_Tray"), OutErr);
    UStaticMesh* ShotSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ShotGlass.SM_DGR_ShotGlass"), OutErr);
    UStaticMesh* ScreenSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ScreenFrame.SM_DGR_ScreenFrame"), OutErr);

    if (!BaseSM || !LidSM || !TraySM || !ShotSM || !ScreenSM) {
        OutErr = TEXT("Missing required BarCounter StaticMesh assets in /Game/DGR_Mod/Art/Meshes/");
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

    // LeftScreenPivot is on player's left (+X_local = World -X), RightScreenPivot on player's right (-X_local = World +X)
    USCS_Node* LeftScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("LeftScreenPivot"), RootNode);
    USCS_Node* LeftScreenNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LeftScreenMesh"), LeftScreenPivotNode);
    USCS_Node* RightScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("RightScreenPivot"), RootNode);
    USCS_Node* RightScreenNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightScreenMesh"), RightScreenPivotNode);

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
    const float ShotXs[3] = { -24.0f, 0.0f, 24.0f };
    USCS_Node* ShotNodes[3] = { Shot0Node, Shot1Node, Shot2Node };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Cast<UStaticMeshComponent>(ShotNodes[i]->ComponentTemplate)) {
            SC->SetStaticMesh(ShotSM);
            SC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 1.2f));
            SC->SetSimulatePhysics(false);
            SC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
    if (UBoxComponent* BoxC = Cast<UBoxComponent>(UsableBoxNode->ComponentTemplate)) {
        BoxC->SetBoxExtent(FVector(95.0f, 50.0f, 50.0f));
        BoxC->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
        BoxC->SetCollisionProfileName(TEXT("Useable"));
        BoxC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsableNode->ComponentTemplate)) {
        UC->SetCanUse(false);
        UC->SetUseText(FText::FromString(TEXT("Сесть за стойку / Продолжить игру")));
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
            TEXT("InitSpacerig")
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
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1700, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1700, 80);
        UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1900, 120);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2100, 0);
        DGRBP::Exec(ResetI, BrLoop);
        DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

        {
            UK2Node_VariableGet* GetCanEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_CanFlip"), 2340, 260);
            UK2Node_IfThenElse* BrStillOk = DGRBP::AddBranch(G, 2520, 260);
            DGRBP::Exec(BrLoop, BrStillOk, UEdGraphSchema_K2::PN_Else);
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

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2340, 60);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Boxes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastBox = DGRBP::AddCast(G, DrinksBoxClass, 2580, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBox->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastBox, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSt = DGRBP::AddVarGet(G, TEXT("State"), 2840, 100, DrinksBoxClass);
        DGRBP::Connect(CastBox->GetCastResultPin(), GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPour = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 3040, 100);
        DGRBP::Connect(GetSt->FindPin(TEXT("State")), EqPour->FindPin(TEXT("A")));
        EqPour->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_IfThenElse* BrPour = DGRBP::AddBranch(G, 3260, 0);
        DGRBP::Exec(CastBox, BrPour);
        DGRBP::Connect(EqPour->GetReturnValuePin(), BrPour->GetConditionPin());

        UK2Node_VariableSet* SetFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_CanFlip"), 3500, -100);
        SetFalse->FindPin(TEXT("L_CanFlip"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrPour, SetFalse, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetReas = DGRBP::AddVarSet(G, TEXT("LastFlipBlockedReason"), 3740, -100);
        SetReas->FindPin(TEXT("LastFlipBlockedReason"))->DefaultValue = TEXT("Дождитесь окончания разлива");
        DGRBP::Exec(SetFalse, SetReas);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3960, 100);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4160, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetReas, IncI);
        DGRBP::Exec(BrPour, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastBox, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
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

            // Toggle CounterUsableCollider collision (QueryOnly in Side B, NoCollision in Side A so BarUsable raycast is never blocked)
            UK2Node_VariableGet* GetCCol = DGRBP::AddVarGet(G, TEXT("CounterUsableCollider"), 1660, 160);
            UK2Node_IfThenElse* BrCCol = DGRBP::AddBranch(G, 1720, 0);
            DGRBP::Exec(SetCU, BrCCol);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), BrCCol->GetConditionPin());

            UK2Node_CallFunction* ColOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 1980, -80);
            DGRBP::Connect(GetCCol->FindPin(TEXT("CounterUsableCollider")), ColOn->FindPin(UEdGraphSchema_K2::PN_Self));
            ColOn->FindPin(TEXT("NewType"))->DefaultValue = TEXT("QueryOnly");
            DGRBP::Exec(BrCCol, ColOn, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* ColOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 1980, 100);
            DGRBP::Connect(GetCCol->FindPin(TEXT("CounterUsableCollider")), ColOff->FindPin(UEdGraphSchema_K2::PN_Self));
            ColOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
            DGRBP::Exec(BrCCol, ColOff, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* FindBar = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 2320, 0);
            FindBar->FindPin(TEXT("ActorClass"))->DefaultObject = ASpaceRigBar::StaticClass();
            DGRBP::Exec(ColOn, FindBar);
            DGRBP::Exec(ColOff, FindBar);

            UK2Node_DynamicCast* CastBar = DGRBP::AddCast(G, ASpaceRigBar::StaticClass(), 1980, 0);
            DGRBP::Connect(FindBar->GetReturnValuePin(), CastBar->GetCastSourcePin());
            DGRBP::Exec(FindBar, CastBar);

            UK2Node_VariableGet* GetBU = DGRBP::AddVarGet(G, TEXT("BarUsable"), 2220, 140, ASpaceRigBar::StaticClass());
            DGRBP::Connect(CastBar->GetCastResultPin(), GetBU->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* NotSide = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2220, 220);
            DGRBP::Connect(GetSide->FindPin(TEXT("bIsSideB")), NotSide->FindPin(TEXT("A")));

            UK2Node_CallFunction* ValBU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, 140);
            DGRBP::Connect(GetBU->FindPin(TEXT("BarUsable")), ValBU->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrBU = DGRBP::AddBranch(G, 2620, 0);
            DGRBP::Exec(CastBar, BrBU);
            DGRBP::Connect(ValBU->GetReturnValuePin(), BrBU->GetConditionPin());

            UK2Node_CallFunction* SetBU = DGRBP::AddCall(G, UInstantUsable::StaticClass(), TEXT("SetCanUse"), 2860, 0);
            DGRBP::Connect(GetBU->FindPin(TEXT("BarUsable")), SetBU->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(NotSide->GetReturnValuePin(), SetBU->FindPin(TEXT("CanUse")));
            DGRBP::Exec(BrBU, SetBU, UEdGraphSchema_K2::PN_Then);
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

    // --- Function: FlipToSideA() (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("FlipToSideA"), Entry);

        UK2Node_VariableSet* SetSide = DGRBP::AddVarSet(G, TEXT("bIsSideB"), 260, 0);
        SetSide->FindPin(TEXT("bIsSideB"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetSide);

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
        UK2Node_VariableGet* GetCU0 = DGRBP::AddVarGet(EG, TEXT("CounterUsable"), 40, 120);
        UK2Node_CallFunction* StrToTxt = DGRBP::AddCall(EG, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 40, 200);
        StrToTxt->FindPin(TEXT("InString"))->DefaultValue = TEXT("Сесть за стойку / Продолжить игру");
        UK2Node_CallFunction* SetTextCU = DGRBP::AddCall(EG, UUsableComponent::StaticClass(), TEXT("SetUseText"), 260, 0);
        DGRBP::Connect(GetCU0->FindPin(TEXT("CounterUsable")), SetTextCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(StrToTxt->GetReturnValuePin(), SetTextCU->FindPin(TEXT("NewText")));
        DGRBP::Exec(BeginPlay, SetTextCU);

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

        // Rear edge of counter (Local +Y = World -Y toward Femme, Yaw=180 so nozzles extend toward World +Y over slots)
        UK2Node_CallFunction* SetTapsLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_SetActorRelativeLocation"), 1840, 0);
        DGRBP::Connect(SpawnTaps->GetResultPin(), SetTapsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTapsLoc->FindPin(TEXT("NewRelativeLocation"))->DefaultValue = TEXT("0.0,35.0,51.7");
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

        // Screen Z = Lerp(34.0, 86.7, FlipAlpha)
        UK2Node_CallFunction* ScrZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2000, 520);
        ScrZ->FindPin(TEXT("A"))->DefaultValue = TEXT("34.0");
        ScrZ->FindPin(TEXT("B"))->DefaultValue = TEXT("86.7");
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), ScrZ->FindPin(TEXT("Alpha")));

        // Left screen (player's left = +112 X_local): Yaw = Lerp(90, 158, FlipAlpha) -> faces player (+Y_world) angled 22 deg inward
        UK2Node_CallFunction* MakeLLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 2220, 480);
        MakeLLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("112.0");
        MakeLLoc->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(ScrZ->GetReturnValuePin(), MakeLLoc->FindPin(TEXT("Z")));

        UK2Node_CallFunction* LYaw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2220, 620);
        LYaw->FindPin(TEXT("A"))->DefaultValue = TEXT("90.0");
        LYaw->FindPin(TEXT("B"))->DefaultValue = TEXT("158.0");
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), LYaw->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeLRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 2440, 620);
        MakeLRot->FindPin(TEXT("Roll"))->DefaultValue = TEXT("0.0");
        MakeLRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(LYaw->GetReturnValuePin(), MakeLRot->FindPin(TEXT("Yaw")));

        UK2Node_VariableGet* GetLP = DGRBP::AddVarGet(EG, TEXT("LeftScreenPivot"), 2440, 260);
        UK2Node_CallFunction* SetL = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 2680, 360);
        DGRBP::Connect(GetLP->FindPin(TEXT("LeftScreenPivot")), SetL->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeLLoc->GetReturnValuePin(), SetL->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(MakeLRot->GetReturnValuePin(), SetL->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetLidRot, SetL);

        // Right screen (player's right = -112 X_local): Yaw = Lerp(-90, -158, FlipAlpha) -> faces player (+Y_world) angled 22 deg inward
        UK2Node_CallFunction* MakeRLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 2960, 480);
        MakeRLoc->FindPin(TEXT("X"))->DefaultValue = TEXT("-112.0");
        MakeRLoc->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(ScrZ->GetReturnValuePin(), MakeRLoc->FindPin(TEXT("Z")));

        UK2Node_CallFunction* RYaw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Lerp"), 2960, 620);
        RYaw->FindPin(TEXT("A"))->DefaultValue = TEXT("-90.0");
        RYaw->FindPin(TEXT("B"))->DefaultValue = TEXT("-158.0");
        DGRBP::Connect(InterpFlip->GetReturnValuePin(), RYaw->FindPin(TEXT("Alpha")));

        UK2Node_CallFunction* MakeRRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 3180, 620);
        MakeRRot->FindPin(TEXT("Roll"))->DefaultValue = TEXT("0.0");
        MakeRRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        DGRBP::Connect(RYaw->GetReturnValuePin(), MakeRRot->FindPin(TEXT("Yaw")));

        UK2Node_VariableGet* GetRP = DGRBP::AddVarGet(EG, TEXT("RightScreenPivot"), 3180, 260);
        UK2Node_CallFunction* SetR = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), 3420, 360);
        DGRBP::Connect(GetRP->FindPin(TEXT("RightScreenPivot")), SetR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeRLoc->GetReturnValuePin(), SetR->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(MakeRRot->GetReturnValuePin(), SetR->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetL, SetR);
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
