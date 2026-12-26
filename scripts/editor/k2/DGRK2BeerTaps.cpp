#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"

namespace DGRK2 {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr) {
    if (!DrinksBoxStub || !DrinksBoxStub->GeneratedClass) {
        OutErr = TEXT("Null DrinksBoxStub passed to BuildBeerTaps");
        return nullptr;
    }

    UStaticMesh* ManifoldSM    = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps.SM_DGR_BeerTaps"), OutErr);
    UStaticMesh* MugNozzlesSM  = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_MugNozzles.SM_DGR_BeerTaps_MugNozzles"), OutErr);
    UStaticMesh* ShotNozzlesSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_ShotNozzles.SM_DGR_BeerTaps_ShotNozzles"), OutErr);
    UStaticMesh* CylinderSM    = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), OutErr);
    UMaterialInterface* VioletMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_BeerTaps_VioletTube.M_DGR_BeerTaps_VioletTube"), OutErr);
    UMaterialInterface* BrassMat  = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_BeerTaps_Brass.M_DGR_BeerTaps_Brass"), OutErr);
    USoundBase* PourSFX           = DGRBP::RequireAsset<USoundBase>(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"), OutErr);
    USoundClass* SfxSoundClass    = Cast<USoundClass>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SFX"), USoundClass::StaticClass()));

    if (!ManifoldSM || !MugNozzlesSM || !ShotNozzlesSM || !CylinderSM || !VioletMat || !BrassMat || !PourSFX) {
        OutErr = TEXT("Missing required BeerTaps StaticMesh / Material / PourSFX assets");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BeerTaps"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_BeerTaps"); return nullptr; }

    // SCS Hierarchy: Root -> ManifoldMesh -> {MugNozzlesMesh, MugStream0..3, ShotNozzlesMesh, VioletStreamsRoot -> VioletStream0..2, PourAudio}
    USCS_Node* RootNode       = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* ManifoldNode   = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ManifoldMesh"), RootNode);
    USCS_Node* MugNode        = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("MugNozzlesMesh"), ManifoldNode);
    USCS_Node* MugStreamN[4];
    for (int32 i = 0; i < 4; ++i)
        MugStreamN[i] = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("MugStream%d"), i), ManifoldNode);
    USCS_Node* ShotNode       = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("ShotNozzlesMesh"), ManifoldNode);
    USCS_Node* StreamRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("VioletStreamsRoot"), ManifoldNode);
    USCS_Node* StreamN[3];
    for (int32 i = 0; i < 3; ++i)
        StreamN[i] = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("VioletStream%d"), i), StreamRootNode);
    USCS_Node* AudioNode      = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("PourAudio"), ManifoldNode);

    if (UStaticMeshComponent* MC = Cast<UStaticMeshComponent>(ManifoldNode->ComponentTemplate)) {
        MC->SetStaticMesh(ManifoldSM);
        MC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MC->SetRelativeLocation(FVector::ZeroVector);
    }
    if (UStaticMeshComponent* MugC = Cast<UStaticMeshComponent>(MugNode->ComponentTemplate)) {
        MugC->SetStaticMesh(MugNozzlesSM);
        MugC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MugC->SetRelativeLocation(FVector::ZeroVector);
        MugC->SetRelativeScale3D(FVector(1.0f, 0.05f, 1.0f));
        MugC->SetVisibility(false, false);
    }
    const float MugStreamXs[4] = { -77.0f, -27.3f, 22.8f, 73.1f };
    for (int32 i = 0; i < 4; ++i) {
        if (UStaticMeshComponent* MSC = Cast<UStaticMeshComponent>(MugStreamN[i]->ComponentTemplate)) {
            MSC->SetStaticMesh(CylinderSM);
            MSC->SetMaterial(0, BrassMat);
            MSC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            MSC->SetRelativeLocation(FVector(MugStreamXs[i], 37.9f, 21.25f));
            MSC->SetRelativeScale3D(FVector(0.022f, 0.022f, 0.16f));
            MSC->SetVisibility(false, false);
        }
    }
    if (UStaticMeshComponent* ShotC = Cast<UStaticMeshComponent>(ShotNode->ComponentTemplate)) {
        ShotC->SetStaticMesh(ShotNozzlesSM);
        ShotC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ShotC->SetRelativeLocation(FVector::ZeroVector);
        ShotC->SetRelativeScale3D(FVector(1.0f, 0.05f, 1.0f));
        ShotC->SetVisibility(false, false);
    }
    if (USceneComponent* SR = Cast<USceneComponent>(StreamRootNode->ComponentTemplate)) {
        SR->SetVisibility(false, true);
    }
    const float StreamXs[3] = { -24.0f, 0.0f, 24.0f };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Cast<UStaticMeshComponent>(StreamN[i]->ComponentTemplate)) {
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

    UClass* DrinksBoxClass = DrinksBoxStub->GeneratedClass;
    FK2Diag Diag;
    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec Sp; Sp.DefaultValue = Def; Sp.bReplicated = bRep; Sp.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType BoxT  = FK2Emitter::PinObject(DrinksBoxClass);

    AddV(TEXT("TapMode"),             IntT,  TEXT("0"), true, true);
    AddV(TEXT("ActiveVisualMode"),    IntT,  TEXT("0"));
    AddV(TEXT("CurrentLiftAlpha"),    FltT,  TEXT("0.0"));
    AddV(TEXT("CurrentNozzleAlpha"),  FltT,  TEXT("0.0"));
    AddV(TEXT("BoundDrinksBoxCount"), IntT,  TEXT("0"));
    AddV(TEXT("ShotPourCount"),       IntT,  TEXT("0"));
    AddV(TEXT("bVioletStreamActive"), BoolT, TEXT("false"));
    AddV(TEXT("bMugStreamActive"),    BoolT, TEXT("false"));
    for (int32 i = 0; i < 4; ++i)
        AddV(*FString::Printf(TEXT("DrinksBox%d"), i), BoxT, TEXT(""), true, false);

    // 1. AnyDrinksBoxPouring() -> bAnyPouring
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AnyDrinksBoxPouring"), Diag, {}, &BoolT, TEXT("bAnyPouring"));
        FK2Val FInit = F.Bool(false);
        F.DeclareLocal(TEXT("L_Pouring"), BoolT, &FInit);
        FK2Val Boxes;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(DrinksBoxClass)),
            FK2Arg::Out(Boxes, TEXT("OutActors")),
        });
        F.DeclareLocal(TEXT("L_Boxes"), FK2Emitter::PinArray(FK2Emitter::PinObject(AActor::StaticClass())), &Boxes);
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                F.If(F.ExtGet(Box, DrinksBoxClass, TEXT("State")) == F.Byte(1), [&] {
                    F.Set(TEXT("L_Pouring"), F.Bool(true));
                });
            });
        });
        F.Return(F.Var(TEXT("L_Pouring")));
        F.End();
    }

    // 2. OnRep_TapMode()
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("TapMode"), Diag);
        F.IfElse(F.Var(TEXT("TapMode")) > F.Int(0), [&] {
            F.Set(TEXT("ActiveVisualMode"), F.Var(TEXT("TapMode")));
            F.CallOn(F.Var(TEXT("PourAudio")), UAudioComponent::StaticClass(), TEXT("Play"), { F.Float(0.0f) });
        }, [&] {
            F.CallOn(F.Var(TEXT("PourAudio")), UAudioComponent::StaticClass(), TEXT("Stop"));
        });
        F.End();
    }

    // 3. SetTapMode(NewMode)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetTapMode"), Diag, { FK2ParamSpec::In(TEXT("NewMode"), IntT) });
        F.Set(TEXT("TapMode"), F.Param(TEXT("NewMode")));
        F.SelfCall(TEXT("OnRep_TapMode"));
        F.End();
    }

    // 4. RetractModeAIfIdle()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RetractModeAIfIdle"), Diag);
        F.If(F.Var(TEXT("TapMode")) == F.Int(1), [&] {
            FK2Val AnyP = F.SelfCall(TEXT("AnyDrinksBoxPouring"));
            F.If(!AnyP, [&] {
                F.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
            });
        });
        F.End();
    }

    // 5. Custom Events (FinishShotPour, FinishMugPour, TriggerShotPourSequence, HandleDrinksBox*)
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("FinishShotPour"), Diag);
        E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(0)) });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("FinishMugPour"), Diag);
        E.If(E.Var(TEXT("TapMode")) == E.Int(1), [&] {
            E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(0)) });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("TriggerShotPourSequence"), Diag);
        E.Set(TEXT("ShotPourCount"), E.Var(TEXT("ShotPourCount")) + E.Int(1));
        E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(2)) });
        E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
            FK2Arg::Named(TEXT("Object"), E.Self()),
            FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("FinishShotPour"))),
            FK2Arg::Named(TEXT("Time"), E.Float(0.90f)),
            FK2Arg::Named(TEXT("bLooping"), E.Bool(false)),
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDrinksBoxStateChanged"), Diag, {
            FK2ParamSpec::In(TEXT("State"), FK2Emitter::PinByte()),
        });
        E.IfElse(E.Param(TEXT("State")) == E.Byte(1), [&] {
            E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(1)) });
            E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"), E.Self()),
                FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("FinishMugPour"))),
                FK2Arg::Named(TEXT("Time"), E.Float(4.50f)),
                FK2Arg::Named(TEXT("bLooping"), E.Bool(false)),
            });
        }, [&] {
            E.SelfCall(TEXT("RetractModeAIfIdle"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDrinksBoxReady"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkBox"), BoxT),
        });
        E.If(E.Var(TEXT("TapMode")) == E.Int(1), [&] {
            E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"), E.Self()),
                FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("FinishMugPour"))),
                FK2Arg::Named(TEXT("Time"), E.Float(2.60f)),
                FK2Arg::Named(TEXT("bLooping"), E.Bool(false)),
            });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDrinksBoxAvailable"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkBox"), BoxT),
        });
        E.SelfCall(TEXT("RetractModeAIfIdle"));
        E.End();
    }

    // 6. BindDrinksBoxes()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("BindDrinksBoxes"), Diag);
        FK2Val Boxes;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(DrinksBoxClass)),
            FK2Arg::Out(Boxes, TEXT("OutActors")),
        });
        F.DeclareLocal(TEXT("L_Boxes"), FK2Emitter::PinArray(FK2Emitter::PinObject(AActor::StaticClass())), &Boxes);
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnStateChanged"),         TEXT("HandleDrinksBoxStateChanged"));
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnDrinkReady"),           TEXT("HandleDrinksBoxReady"));
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnAvailableForNewDrink"), TEXT("HandleDrinksBoxAvailable"));

                FK2Val Loc = F.CallOn(Box, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
                FK2Val BoxX = Loc.Field(TEXT("X"));
                F.IfElse(BoxX < F.Float(2262.0f), [&] {
                    F.Set(TEXT("DrinksBox0"), Box);
                }, [&] {
                    F.IfElse(BoxX < F.Float(2312.0f), [&] {
                        F.Set(TEXT("DrinksBox1"), Box);
                    }, [&] {
                        F.IfElse(BoxX < F.Float(2362.0f), [&] {
                            F.Set(TEXT("DrinksBox2"), Box);
                        }, [&] {
                            F.Set(TEXT("DrinksBox3"), Box);
                        });
                    });
                });
            });
        });
        F.Set(TEXT("BoundDrinksBoxCount"), F.ArrLen(F.Var(TEXT("L_Boxes"))));
        F.End();
    }

    // 7. ReceiveBeginPlay
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.If(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            E.SelfCall(TEXT("BindDrinksBoxes"));
        });
        E.End();
    }

    // 8. ReceiveTick (2-stage trajectory: Lift Z -> Extend Y; Retract Y -> Lower Z + streams)
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt = E.Param(TEXT("DeltaSeconds"));
        FK2Val IsExt    = E.Var(TEXT("TapMode")) > E.Int(0);
        FK2Val WantLift = E.BoolOr(IsExt, E.Var(TEXT("CurrentNozzleAlpha")) > E.Float(0.02f));
        FK2Val WantNoz  = E.BoolAnd(IsExt, E.Var(TEXT("CurrentLiftAlpha")) >= E.Float(0.98f));

        FK2Val TgtLift = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), E.Float(1.0f)), FK2Arg::Named(TEXT("B"), E.Float(0.0f)), FK2Arg::Named(TEXT("bPickA"), WantLift),
        });
        FK2Val TgtNoz = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), E.Float(1.0f)), FK2Arg::Named(TEXT("B"), E.Float(0.0f)), FK2Arg::Named(TEXT("bPickA"), WantNoz),
        });

        FK2Val NewLift = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"), E.Var(TEXT("CurrentLiftAlpha"))), FK2Arg::Named(TEXT("Target"), TgtLift),
            FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(4.0f)),
        });
        E.Set(TEXT("CurrentLiftAlpha"), NewLift);

        FK2Val NewNoz = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"), E.Var(TEXT("CurrentNozzleAlpha"))), FK2Arg::Named(TEXT("Target"), TgtNoz),
            FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(4.0f)),
        });
        E.Set(TEXT("CurrentNozzleAlpha"), NewNoz);

        FK2Val ManLoc = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), {
            E.Float(0.0f), E.Float(0.0f), E.Var(TEXT("CurrentLiftAlpha")) * E.Float(43.5f),
        });
        E.CallOn(E.Var(TEXT("ManifoldMesh")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), ManLoc),
        });

        FK2Val ScaleY = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
            FK2Arg::Named(TEXT("A"), E.Float(0.05f)), FK2Arg::Named(TEXT("B"), E.Float(1.0f)),
            FK2Arg::Named(TEXT("Alpha"), E.Var(TEXT("CurrentNozzleAlpha"))),
        });
        FK2Val NozScl = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { E.Float(1.0f), ScaleY, E.Float(1.0f) });
        E.CallOn(E.Var(TEXT("MugNozzlesMesh")),  USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), NozScl) });
        E.CallOn(E.Var(TEXT("ShotNozzlesMesh")), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), NozScl) });

        FK2Val NozVis = E.Var(TEXT("CurrentNozzleAlpha")) > E.Float(0.02f);
        E.CallOn(E.Var(TEXT("MugNozzlesMesh")), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), E.BoolAnd(E.Var(TEXT("ActiveVisualMode")) == E.Int(1), NozVis)),
            FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(false)),
        });
        E.CallOn(E.Var(TEXT("ShotNozzlesMesh")), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), E.BoolAnd(E.Var(TEXT("ActiveVisualMode")) == E.Int(2), NozVis)),
            FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(false)),
        });

        FK2Val NozReady = E.Var(TEXT("CurrentNozzleAlpha")) >= E.Float(0.90f);
        FK2Val ShowViolet = E.BoolAnd(E.Var(TEXT("TapMode")) == E.Int(2), NozReady);
        E.Set(TEXT("bVioletStreamActive"), ShowViolet);
        E.CallOn(E.Var(TEXT("VioletStreamsRoot")), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), E.Var(TEXT("bVioletStreamActive"))),
            FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(true)),
        });

        FK2Val ShowMugBase = E.BoolAnd(E.Var(TEXT("TapMode")) == E.Int(1), NozReady);
        E.Set(TEXT("bMugStreamActive"), ShowMugBase);
        for (int32 s = 0; s < 4; ++s) {
            const FName BoxN(*FString::Printf(TEXT("DrinksBox%d"), s));
            const FName StrN(*FString::Printf(TEXT("MugStream%d"), s));
            FK2Val SlotVis = E.Select(
                E.Var(TEXT("bMugStreamActive")),
                BoolT,
                [&]() {
                    return E.Select(
                        E.Var(BoxN).IsValidObj(),
                        BoolT,
                        [&]() { return E.ExtGet(E.Var(BoxN), DrinksBoxClass, TEXT("State")) == E.Byte(1); },
                        [&]() { return E.Bool(false); });
                },
                [&]() { return E.Bool(false); });
            E.CallOn(E.Var(StrN), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                FK2Arg::Named(TEXT("bNewVisibility"), SlotVis),
                FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(false)),
            });
        }
        E.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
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

} // namespace DGRK2
