#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"

namespace DGRK2 {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr) {
    if (!DrinksBoxStub || !DrinksBoxStub->GeneratedClass) {
        OutErr = TEXT("Null DrinksBoxStub passed to BuildBeerTaps");
        return nullptr;
    }

    UStaticMesh* ManifoldSM       = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps.SM_DGR_BeerTaps"), OutErr);
    UStaticMesh* MugNozzlesSM     = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_MugNozzles.SM_DGR_BeerTaps_MugNozzles"), OutErr);
    UStaticMesh* ShotNozzlesSM    = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps_ShotNozzles.SM_DGR_BeerTaps_ShotNozzles"), OutErr);
    UStaticMesh* CylinderSM       = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), OutErr);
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

    Infra::ConfigureStaticMesh(ManifoldNode, ManifoldSM);
    if (UStaticMeshComponent* MugC = Infra::ConfigureStaticMesh(MugNode, MugNozzlesSM, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.0f, 0.05f, 1.0f))) {
        MugC->SetVisibility(false, false);
    }
    const float MugStreamXs[4] = { -77.0f, -27.3f, 22.8f, 73.1f };
    for (int32 i = 0; i < 4; ++i) {
        if (UStaticMeshComponent* MSC = Infra::ConfigureStaticMesh(MugStreamN[i], CylinderSM, FVector(MugStreamXs[i], 37.9f, 21.25f), FRotator::ZeroRotator, FVector(0.022f, 0.022f, 0.16f), true, BrassMat)) {
            MSC->SetVisibility(false, false);
        }
    }
    if (UStaticMeshComponent* ShotC = Infra::ConfigureStaticMesh(ShotNode, ShotNozzlesSM, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.0f, 0.05f, 1.0f))) {
        ShotC->SetVisibility(false, false);
    }
    if (USceneComponent* SR = Cast<USceneComponent>(StreamRootNode->ComponentTemplate)) {
        SR->SetVisibility(false, true);
    }
    const float StreamXs[3] = { -24.0f, 0.0f, 24.0f };
    for (int32 i = 0; i < 3; ++i) {
        Infra::ConfigureStaticMesh(StreamN[i], CylinderSM, FVector(StreamXs[i], 37.9f, 11.0f), FRotator::ZeroRotator, FVector(0.018f, 0.018f, 0.16f), true, VioletMat);
    }
    if (UAudioComponent* AC = Infra::ConfigureAudio(AudioNode, SfxSoundClass, nullptr, false)) {
        AC->SetSound(PourSFX);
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
        F.Local(TEXT("L_Pouring"), F.Bool(false));
        F.Local(TEXT("L_Boxes"),   K2Ops::GetAllActorsOfClass(F, DrinksBoxClass));
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                F.If(F.ExtGet(Box, DrinksBoxClass, TEXT("State")) == F.Byte(1), [&] {
                    F.Set(TEXT("L_Pouring"), true);
                });
            });
        });
        F.Return(F.Var(TEXT("L_Pouring")));
        F.End();
    }

    // 2. OnRep_TapMode, SetTapMode, RetractModeAIfIdle
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("TapMode"), Diag);
        F.IfElse(F.Var(TEXT("TapMode")) > 0, [&] {
            F.Set(TEXT("ActiveVisualMode"), F.Var(TEXT("TapMode")));
            F.CallOn(F.Var(TEXT("PourAudio")), UAudioComponent::StaticClass(), TEXT("Play"), { F.Float(0.0f) });
        }, [&] {
            F.CallOn(F.Var(TEXT("PourAudio")), UAudioComponent::StaticClass(), TEXT("Stop"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetTapMode"), Diag, { FK2ParamSpec::In(TEXT("NewMode"), IntT) });
        F.Set(TEXT("TapMode"), F.Param(TEXT("NewMode")));
        F.SelfCall(TEXT("OnRep_TapMode"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RetractModeAIfIdle"), Diag);
        F.If(F.Var(TEXT("TapMode")) == 1, [&] {
            F.If(!F.SelfCall(TEXT("AnyDrinksBoxPouring")), [&] {
                F.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
            });
        });
        F.End();
    }

    // 3. Custom Events (FinishShotPour, FinishMugPour, TriggerShotPourSequence, HandleDrinksBox*)
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("FinishShotPour"), Diag);
        E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(0)) });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("FinishMugPour"), Diag);
        E.If(E.Var(TEXT("TapMode")) == 1, [&] {
            E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(0)) });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("TriggerShotPourSequence"), Diag);
        E.Set(TEXT("ShotPourCount"), E.Var(TEXT("ShotPourCount")) + 1);
        E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(2)) });
        K2Ops::SetSelfTimer(E, TEXT("FinishShotPour"), E.Float(0.90f));
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDrinksBoxStateChanged"), Diag, {
            FK2ParamSpec::In(TEXT("State"), FK2Emitter::PinByte()),
        });
        E.IfElse(E.Param(TEXT("State")) == E.Byte(1), [&] {
            E.SelfCall(TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), E.Int(1)) });
            K2Ops::SetSelfTimer(E, TEXT("FinishMugPour"), E.Float(4.50f));
        }, [&] {
            E.SelfCall(TEXT("RetractModeAIfIdle"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDrinksBoxReady"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkBox"), BoxT),
        });
        E.If(E.Var(TEXT("TapMode")) == 1, [&] {
            K2Ops::SetSelfTimer(E, TEXT("FinishMugPour"), E.Float(2.60f));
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

    // 4. BindDrinksBoxes()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("BindDrinksBoxes"), Diag);
        F.Local(TEXT("L_Boxes"), K2Ops::GetAllActorsOfClass(F, DrinksBoxClass));
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnStateChanged"),         TEXT("HandleDrinksBoxStateChanged"));
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnDrinkReady"),           TEXT("HandleDrinksBoxReady"));
                F.BindDelegate(Box, DrinksBoxClass, TEXT("OnAvailableForNewDrink"), TEXT("HandleDrinksBoxAvailable"));

                FK2Val BoxX = F.CallOn(Box, AActor::StaticClass(), TEXT("K2_GetActorLocation")).Field(TEXT("X"));
                F.IfElse(BoxX < 2262.0f, [&] {
                    F.Set(TEXT("DrinksBox0"), Box);
                }, [&] {
                    F.IfElse(BoxX < 2312.0f, [&] {
                        F.Set(TEXT("DrinksBox1"), Box);
                    }, [&] {
                        F.IfElse(BoxX < 2362.0f, [&] {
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

    // 5. ReceiveBeginPlay & ReceiveTick
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.If(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            E.SelfCall(TEXT("BindDrinksBoxes"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt       = E.Param(TEXT("DeltaSeconds"));
        FK2Val IsExt    = E.Var(TEXT("TapMode")) > 0;
        FK2Val WantLift = E.BoolOr(IsExt, E.Var(TEXT("CurrentNozzleAlpha")) > 0.02f);
        FK2Val WantNoz  = E.BoolAnd(IsExt, E.Var(TEXT("CurrentLiftAlpha")) >= 0.98f);

        E.Set(TEXT("CurrentLiftAlpha"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(TEXT("CurrentLiftAlpha"))),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, WantLift, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), E.Float(4.0f)),
        }));
        E.Set(TEXT("CurrentNozzleAlpha"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(TEXT("CurrentNozzleAlpha"))),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, WantNoz, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), E.Float(4.0f)),
        }));

        K2Ops::SetComponentRelLoc(E, E.Var(TEXT("ManifoldMesh")),
            K2Ops::MakeVector(E, E.Float(0.0f), E.Float(0.0f), E.Var(TEXT("CurrentLiftAlpha")) * 43.5f));

        FK2Val ScaleY = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
            FK2Arg::Named(TEXT("A"),     E.Float(0.05f)),
            FK2Arg::Named(TEXT("B"),     E.Float(1.0f)),
            FK2Arg::Named(TEXT("Alpha"), E.Var(TEXT("CurrentNozzleAlpha"))),
        });
        FK2Val NozScl = K2Ops::MakeVector(E, E.Float(1.0f), ScaleY, E.Float(1.0f));
        K2Ops::SetComponentRelScale(E, E.Var(TEXT("MugNozzlesMesh")),  NozScl);
        K2Ops::SetComponentRelScale(E, E.Var(TEXT("ShotNozzlesMesh")), NozScl);

        FK2Val NozVis = E.Var(TEXT("CurrentNozzleAlpha")) > 0.02f;
        K2Ops::SetComponentVisibility(E, E.Var(TEXT("MugNozzlesMesh")),  E.BoolAnd(E.Var(TEXT("ActiveVisualMode")) == 1, NozVis), false);
        K2Ops::SetComponentVisibility(E, E.Var(TEXT("ShotNozzlesMesh")), E.BoolAnd(E.Var(TEXT("ActiveVisualMode")) == 2, NozVis), false);

        FK2Val NozReady = E.Var(TEXT("CurrentNozzleAlpha")) >= 0.90f;
        E.Set(TEXT("bVioletStreamActive"), E.BoolAnd(E.Var(TEXT("TapMode")) == 2, NozReady));
        K2Ops::SetComponentVisibility(E, E.Var(TEXT("VioletStreamsRoot")), E.Var(TEXT("bVioletStreamActive")), true);

        E.Set(TEXT("bMugStreamActive"), E.BoolAnd(E.Var(TEXT("TapMode")) == 1, NozReady));
        for (int32 s = 0; s < 4; ++s) {
            const FName BoxN(*FString::Printf(TEXT("DrinksBox%d"), s));
            const FName StrN(*FString::Printf(TEXT("MugStream%d"), s));
            FK2Val SlotVis = E.Select(
                E.Var(TEXT("bMugStreamActive")), BoolT,
                [&] {
                    return E.Select(
                        E.Var(BoxN).IsValidObj(), BoolT,
                        [&] { return E.ExtGet(E.Var(BoxN), DrinksBoxClass, TEXT("State")) == E.Byte(1); },
                        [&] { return E.Bool(false); });
                },
                [&] { return E.Bool(false); });
            K2Ops::SetComponentVisibility(E, E.Var(StrN), SlotVis, false);
        }
        E.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = true;
    Opts.bStartWithTickEnabled = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
