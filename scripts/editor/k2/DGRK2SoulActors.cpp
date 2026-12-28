#include "DGRK2SoulActors.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRAssetInfra.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EInputKeys.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"
#include "UsableComponent.h"

namespace DGRK2 {

namespace {

FRotator MakeBillboardPlaneRotation() {
    const FMatrix OrientMat(
        FVector(0.0f, -1.0f, 0.0f),
        FVector(0.0f, 0.0f, -1.0f),
        FVector(1.0f, 0.0f, 0.0f),
        FVector::ZeroVector);
    return OrientMat.Rotator();
}

void EmitFaceLocalCameraYaw(FK2Builder& F, FName PivotVarName) {
    FK2Val CamMgr = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"), { F.Int(0) });
    F.If(CamMgr.IsValidObj(), [&] {
        FK2Val CamLoc = F.CallOn(CamMgr, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"));
        FK2Val MyLoc = F.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
        FK2Val LookRot = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), { MyLoc, CamLoc });
        FK2Val YawOnly = K2Ops::MakeRotator(F, F.Float(0.0f), LookRot.Field(TEXT("Yaw")), F.Float(0.0f));
        F.CallOn(F.Var(PivotVarName), USceneComponent::StaticClass(), TEXT("SetWorldRotation"),
                 { FK2Arg::Named(TEXT("NewRotation"), YawOnly) });
    });
}

void EmitEnableUseableColliderAtRuntime(FK2Builder& F, FName ColliderVarName) {
    // Re-bind live DRG native "Useable" collision profile (ECC_GameTraceChannel2) at runtime —
    // FSD-Template's editor DefaultEngine.ini does not bake DRG's custom trace channel into component templates.
    F.CallOn(F.Var(ColliderVarName), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), {
        FK2Arg::Named(TEXT("InCollisionProfileName"), F.Name(TEXT("Useable"))),
        FK2Arg::Named(TEXT("bUpdateOverlaps"), F.Bool(true)),
    });
    F.CallOn(F.Var(ColliderVarName), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
        FK2Arg::Named(TEXT("NewType"), F.Enum(StaticEnum<ECollisionEnabled::Type>(), (int64)ECollisionEnabled::QueryOnly)),
    });
}

} // namespace

// =============================================================================
// BP_DGR_SoulActor: Soul hidden INSIDE a real Abyss Bar StaticMeshActor!
// =============================================================================
UBlueprint* BuildSoulActorBlueprint(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass || !BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP or BattleMathBP in BuildSoulActorBlueprint");
        return nullptr;
    }

    USoundBase* AuraSfx = LoadObject<USoundBase>(
        nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_SoulAura_Loop.SW_DGR_SoulAura_Loop"));

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_SoulActor"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* ColNode  = DGRBP::AddSCSComponent(BP, UBoxComponent::StaticClass(), TEXT("UseCollider"), RootNode);
    USCS_Node* UsaNode  = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("SoulUsable"));
    USCS_Node* AudNode  = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("AuraAudio"), RootNode);

    if (UBoxComponent* BC = Cast<UBoxComponent>(ColNode->ComponentTemplate)) {
        BC->SetBoxExtent(FVector(55.0f, 55.0f, 55.0f));
        BC->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
        BC->SetCollisionProfileName(TEXT("Useable"));
        BC->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        BC->SetSimulatePhysics(false);
    }
    Infra::ConfigureInstantUsable(Cast<UInstantUsable>(UsaNode->ComponentTemplate), TEXT("Inspect Soul"), 12);
    if (UAudioComponent* AC = Infra::ConfigureAudio(AudNode, nullptr, nullptr, true, false)) {
        AC->VolumeMultiplier = 0.35f;
        AC->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
        if (AuraSfx) AC->SetSound(AuraSfx);
    }

    FK2VarSpec RepNotify; RepNotify.bReplicated = true; RepNotify.bRepNotify = true;
    FK2VarSpec RepSpot = RepNotify; RepSpot.DefaultValue = TEXT("-1");
    FK2VarSpec Trans;     Trans.bTransient = true;
    FK2VarSpec TransIdx;  TransIdx.bTransient = true; TransIdx.DefaultValue = TEXT("-1");

    FK2Emitter::AddVariable(BP, TEXT("SoulRowName"),     FK2Emitter::PinName(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SoulPrice"),       FK2Emitter::PinInt(),  RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpotIndex"),       FK2Emitter::PinInt(),  RepSpot,   Diag);
    FK2Emitter::AddVariable(BP, TEXT("bIsCursedSoul"),   FK2Emitter::PinBool(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bIsSilverOrGold"), FK2Emitter::PinBool(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("HostMeshActor"),   FK2Emitter::PinObject(AStaticMeshActor::StaticClass()), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("HostMeshComp"),    FK2Emitter::PinObject(UStaticMeshComponent::StaticClass()), Trans, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BoundSpotIndex"),  FK2Emitter::PinInt(),  TransIdx,  Diag);

    FK2Emitter::AddDispatcher(BP, TEXT("OnSoulUsed"), {
        FK2ParamSpec::In(TEXT("SoulActor"), FK2Emitter::PinObject(AActor::StaticClass())),
        FK2ParamSpec::In(TEXT("UserChar"),  FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
    }, Diag);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;

    // 1. ClearHostHighlight()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearHostHighlight"), Diag);
        F.If(F.Var(TEXT("HostMeshComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("HostMeshComp")), UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), { F.Bool(false) });
            F.CallOn(F.Var(TEXT("HostMeshComp")), UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"), { F.Int(0) });
            F.Set(TEXT("HostMeshComp"), F.NullObj(UStaticMeshComponent::StaticClass()));
        });
        F.Set(TEXT("BoundSpotIndex"), -1);
        F.End();
    }

    // 2. RefreshSoulVisuals()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshSoulVisuals"), Diag);
        F.If(F.Var(TEXT("SpotIndex")) >= 0, [&] {
            F.IfOr({
                [&] { return !F.Var(TEXT("HostMeshComp")).IsValidObj(); },
                [&] { return F.Var(TEXT("BoundSpotIndex")) != F.Var(TEXT("SpotIndex")); },
            }, [&] {
                F.SelfCall(TEXT("ClearHostHighlight"));
                auto BindHostSMA = [&](const FK2Val& SMA) {
                    FK2Val SMC = F.ExtGet(SMA, AStaticMeshActor::StaticClass(), TEXT("StaticMeshComponent"));
                    F.If(SMC.IsValidObj(), [&] {
                        F.Set(TEXT("HostMeshComp"), SMC);
                        F.Set(TEXT("BoundSpotIndex"), F.Var(TEXT("SpotIndex")));
                        FK2Val Origin, Extent;
                        F.CallOn(SMA, AActor::StaticClass(), TEXT("GetActorBounds"), {
                            FK2Arg::Named(TEXT("bOnlyCollidingComponents"), F.Bool(false)),
                            FK2Arg::Out(Origin, TEXT("Origin")),
                            FK2Arg::Out(Extent, TEXT("BoxExtent")),
                            FK2Arg::Named(TEXT("bIncludeFromChildActors"), F.Bool(false)),
                        });
                        FK2Val PadExt = K2Ops::MakeVector(F,
                            K2Ops::FMax(F, Extent.Field(TEXT("X")) + 18.0f, F.Float(45.0f)),
                            K2Ops::FMax(F, Extent.Field(TEXT("Y")) + 18.0f, F.Float(45.0f)),
                            K2Ops::FMax(F, Extent.Field(TEXT("Z")) + 18.0f, F.Float(45.0f)));
                        F.CallOn(F.Var(TEXT("UseCollider")), USceneComponent::StaticClass(), TEXT("SetWorldLocation"),
                                 { FK2Arg::Named(TEXT("NewLocation"), Origin) });
                        F.CallOn(F.Var(TEXT("UseCollider")), UBoxComponent::StaticClass(), TEXT("SetBoxExtent"), {
                            FK2Arg::Named(TEXT("InBoxExtent"), PadExt),
                            FK2Arg::Named(TEXT("bUpdateOverlaps"), F.Bool(true)),
                        });
                        F.CallOn(F.Var(TEXT("AuraAudio")), USceneComponent::StaticClass(), TEXT("SetWorldLocation"),
                                 { FK2Arg::Named(TEXT("NewLocation"), Origin) });
                    });
                };
                F.IfElse(F.Var(TEXT("HostMeshActor")).IsValidObj(), [&] {
                    BindHostSMA(F.Var(TEXT("HostMeshActor")));
                }, [&] {
                    FK2Val TargetName = F.Call(CatalogClass, TEXT("GetSoulSpotActorName"),
                                               { FK2Arg::Named(TEXT("SpotIndex"), F.Var(TEXT("SpotIndex"))) });
                    FK2Val AllSMAs = K2Ops::GetAllActorsOfClass(F, AStaticMeshActor::StaticClass());
                    F.ForEach(AllSMAs, [&](const FK2Val&, const FK2Val& A) {
                        F.TryCast(A, AStaticMeshActor::StaticClass(), [&](const FK2Val& SMA) {
                            FK2Val ObjName = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { SMA });
                            F.If(ObjName == TargetName, [&] {
                                BindHostSMA(SMA);
                                F.Break();
                            });
                        });
                    });
                });
            });
        });

        FK2Val Stencil = K2Ops::SelectInt(F, F.Var(TEXT("bIsCursedSoul")), F.Int(253),
                         K2Ops::SelectInt(F, F.Var(TEXT("bIsSilverOrGold")), F.Int(254), F.Int(252)));
        F.If(F.Var(TEXT("HostMeshComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("HostMeshComp")), UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), { F.Bool(true) });
            F.CallOn(F.Var(TEXT("HostMeshComp")), UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"), { Stencil });
        });

        FK2Val NormPrompt, CursedPrompt;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(NormPrompt,   TEXT("InspectSoulPrompt")),
            FK2Arg::Out(CursedPrompt, TEXT("InspectCursedPrompt")),
        });
        FK2Val PromptTxt = K2Ops::StringToText(F, K2Ops::SelectString(F, F.Var(TEXT("bIsCursedSoul")), CursedPrompt, NormPrompt));
        F.CallOn(F.Var(TEXT("SoulUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), { PromptTxt });
        F.ExtSet(F.Var(TEXT("SoulUsable")), UUsableComponent::StaticClass(), TEXT("UseText"), PromptTxt);
        F.End();
    }

    // 3. InitSoulActor
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("InitSoulActor"), Diag, {
            FK2ParamSpec::In(TEXT("InRowName"),       FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("InPrice"),         FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("InSpotIndex"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bInCursed"),       FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("bInSilverOrGold"), FK2Emitter::PinBool()),
        });
        F.Set(TEXT("SoulRowName"),     F.Param(TEXT("InRowName")));
        F.Set(TEXT("SoulPrice"),       F.Param(TEXT("InPrice")));
        F.Set(TEXT("SpotIndex"),       F.Param(TEXT("InSpotIndex")));
        F.Set(TEXT("bIsCursedSoul"),   F.Param(TEXT("bInCursed")));
        F.Set(TEXT("bIsSilverOrGold"), F.Param(TEXT("bInSilverOrGold")));
        F.SelfCall(TEXT("RefreshSoulVisuals"));
        F.End();
    }

    // 4. OnRep handlers
    for (const TCHAR* RepVar : { TEXT("SpotIndex"), TEXT("SoulRowName"), TEXT("SoulPrice"), TEXT("bIsCursedSoul"), TEXT("bIsSilverOrGold"), TEXT("HostMeshActor") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, RepVar, Diag);
        R.SelfCall(TEXT("RefreshSoulVisuals"));
        R.End();
    }

    // 5. EventGraph: HandleUsableUsed, ReceiveBeginPlay, ReceiveEndPlay, ReceiveDestroyed
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleUsableUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            Ev.EmitDelegate(TEXT("OnSoulUsed"), { Ev.Self(), Ev.Param(TEXT("User")) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("SoulUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleUsableUsed"));
        EmitEnableUseableColliderAtRuntime(Ev, TEXT("UseCollider"));
        Ev.CallOn(Ev.Var(TEXT("SoulUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), { Ev.Bool(true) });
        Ev.SelfCall(TEXT("RefreshSoulVisuals"));
        Ev.End();
    }
    for (const TCHAR* EndEvName : { TEXT("ReceiveEndPlay"), TEXT("ReceiveDestroyed") }) {
        FK2Builder EndEv = FK2Builder::BeginEvent(BP, AActor::StaticClass(), EndEvName, Diag);
        EndEv.SelfCall(TEXT("ClearHostHighlight"));
        EndEv.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = false;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

// =============================================================================
// BP_DGR_RabbitActor: 2D Billboard Rabbit (INTENT.md §8) with runtime Useable [E]
// =============================================================================
UBlueprint* BuildRabbitActorBlueprint(UBlueprint* SoulCatalogBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP in BuildRabbitActorBlueprint");
        return nullptr;
    }
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UStaticMesh* PlaneMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    UMaterialInterface* SubUVMat = DGRBP::RequireAsset<UMaterialInterface>(
        TEXT("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV.M_DGR_FemmeBillboard_SubUV"), OutErr);
    UTexture2D* RabbitTex = DGRBP::RequireAsset<UTexture2D>(
        TEXT("/Game/DGR_Mod/Media/Sprites/Rabbit/T_DGR_GUI_Item_340pxSQ_StuffedAnimal.T_DGR_GUI_Item_340pxSQ_StuffedAnimal"), OutErr);
    UTexture2D* SmokeTex = DGRBP::RequireAsset<UTexture2D>(
        TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_RabbitSmoke_Temp.T_DGR_SubUV_PF_RabbitSmoke_Temp"), OutErr);
    USoundBase* CoinSfx = LoadObject<USoundBase>(
        nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_GainCoins.SW_DGR_GainCoins"));
    if (!PlaneMesh || !SubUVMat || !RabbitTex || !SmokeTex) {
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_RabbitActor"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    USCS_Node* RootNode  = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* PivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("BillboardPivot"), RootNode);
    USCS_Node* MeshNode  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BillboardMesh"), PivotNode);
    USCS_Node* ColNode   = DGRBP::AddSCSComponent(BP, USphereComponent::StaticClass(), TEXT("UseCollider"), RootNode);
    USCS_Node* UsaNode   = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("RabbitUsable"));

    if (UStaticMeshComponent* M = Infra::ConfigureStaticMesh(
            MeshNode, PlaneMesh, FVector(0.0f, 0.0f, 26.0f), MakeBillboardPlaneRotation(),
            FVector(0.48f, 0.48f, 1.0f), true, SubUVMat)) {
        M->SetCastShadow(false);
    }
    if (USphereComponent* SC = Cast<USphereComponent>(ColNode->ComponentTemplate)) {
        SC->SetSphereRadius(52.0f);
        SC->SetRelativeLocation(FVector(0.0f, 0.0f, 26.0f));
        SC->SetCollisionProfileName(TEXT("Useable"));
        SC->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        SC->SetSimulatePhysics(false);
    }
    Infra::ConfigureInstantUsable(Cast<UInstantUsable>(UsaNode->ComponentTemplate), TEXT("Rabbit (+50)"), 12);

    FK2VarSpec RepNotify; RepNotify.bReplicated = true; RepNotify.bRepNotify = true;
    FK2VarSpec Trans; Trans.bTransient = true;

    FK2Emitter::AddVariable(BP, TEXT("bCollected"),    FK2Emitter::PinBool(),  RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BillboardMID"),  FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Trans, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SmokeTime"),     FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(BP, TEXT("bPlayingSmoke"), FK2Emitter::PinBool(),  { TEXT("false") }, Diag);

    FK2Emitter::AddDispatcher(BP, TEXT("OnRabbitUsed"), {
        FK2ParamSpec::In(TEXT("RabbitActor"), FK2Emitter::PinObject(AActor::StaticClass())),
        FK2ParamSpec::In(TEXT("UserChar"),    FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
    }, Diag);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // 1. RefreshLocalizedPrompt(CultureOverride)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshLocalizedPrompt"), Diag, {
            FK2ParamSpec::In(TEXT("CultureOverride"), FK2Emitter::PinString()),
        });
        FK2Val RabPrompt;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(RabPrompt, TEXT("RabbitUsePrompt")),
        });
        FK2Val Txt = K2Ops::StringToText(F, RabPrompt);
        F.CallOn(F.Var(TEXT("RabbitUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), { Txt });
        F.ExtSet(F.Var(TEXT("RabbitUsable")), UUsableComponent::StaticClass(), TEXT("UseText"), Txt);
        F.End();
    }

    // 2. ApplyRabbitMaterial()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyRabbitMaterial"), Diag);
        F.If(F.Var(TEXT("bCollected")), [&] {
            F.CallOn(F.Var(TEXT("RabbitUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), { F.Bool(false) });
            F.CallOn(F.Var(TEXT("UseCollider")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                FK2Arg::Named(TEXT("NewType"), F.Enum(StaticEnum<ECollisionEnabled::Type>(), (int64)ECollisionEnabled::NoCollision)),
            });
        });
        F.If(!F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            F.Set(TEXT("BillboardMID"), K2Ops::CreateDynamicMaterial(F, F.Var(TEXT("BillboardMesh")), SubUVMat));
        });
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = F.Var(TEXT("BillboardMID"));
            K2Ops::SetMIDScalar(F, MID, TEXT("MouthEnable"), F.Float(0.0f));
            K2Ops::SetMIDScalar(F, MID, TEXT("Brightness"),  F.Float(0.92f));
            F.IfElse(F.Var(TEXT("bCollected")), [&] {
                K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),   F.Obj(SmokeTex, UTexture2D::StaticClass()));
                K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),       F.Float(3.0f));
                K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),       F.Float(2.0f));
                K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"), F.Float(0.0f));
                F.Set(TEXT("SmokeTime"), 0.0f);
                F.Set(TEXT("bPlayingSmoke"), true);
            }, [&] {
                K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),   F.Obj(RabbitTex, UTexture2D::StaticClass()));
                K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),       F.Float(1.0f));
                K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),       F.Float(1.0f));
                K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"), F.Float(0.0f));
            });
        });
        F.End();
    }

    // 3. TriggerCollectVisuals() & 4. OnRep_bCollected
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerCollectVisuals"), Diag);
        F.Set(TEXT("bCollected"), true);
        F.SelfCall(TEXT("ApplyRabbitMaterial"));
        if (CoinSfx) {
            FK2Val Loc = F.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
            F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), {
                FK2Arg::Named(TEXT("Sound"), F.Obj(CoinSfx, USoundBase::StaticClass())),
                FK2Arg::Named(TEXT("Location"), Loc),
            });
        }
        F.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("bCollected"), Diag);
        R.SelfCall(TEXT("ApplyRabbitMaterial"));
        if (CoinSfx) {
            R.If(R.Var(TEXT("bCollected")), [&] {
                FK2Val Loc = R.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
                R.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), {
                    FK2Arg::Named(TEXT("Sound"), R.Obj(CoinSfx, USoundBase::StaticClass())),
                    FK2Arg::Named(TEXT("Location"), Loc),
                });
            });
        }
        R.End();
    }

    // 5. EventGraph: HandleUsableUsed, ReceiveBeginPlay, ReceiveTick
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleUsableUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        Ev.IfAnd({
            [&] { return Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")); },
            [&] { return !Ev.Var(TEXT("bCollected")); },
        }, [&] {
            Ev.EmitDelegate(TEXT("OnRabbitUsed"), { Ev.Self(), Ev.Param(TEXT("User")) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("RabbitUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleUsableUsed"));
        EmitEnableUseableColliderAtRuntime(Ev, TEXT("UseCollider"));
        Ev.If(!Ev.Var(TEXT("bCollected")), [&] {
            Ev.CallOn(Ev.Var(TEXT("RabbitUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), { Ev.Bool(true) });
        });
        Ev.SelfCall(TEXT("RefreshLocalizedPrompt"), { FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))) });
        Ev.SelfCall(TEXT("ApplyRabbitMaterial"));
        Ev.End();
    }
    {
        FK2Builder Tk = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        EmitFaceLocalCameraYaw(Tk, TEXT("BillboardPivot"));
        Tk.IfAnd({
            [&] { return Tk.Var(TEXT("bPlayingSmoke")); },
            [&] { return Tk.Var(TEXT("BillboardMID")).IsValidObj(); },
        }, [&] {
            Tk.Set(TEXT("SmokeTime"), Tk.Var(TEXT("SmokeTime")) + Tk.Param(TEXT("DeltaSeconds")));
            FK2Val Fr = K2Ops::ClampInt(Tk, K2Ops::FloorFloat(Tk, Tk.Var(TEXT("SmokeTime")) * 12.0f), Tk.Int(0), Tk.Int(5));
            K2Ops::SetMIDScalar(Tk, Tk.Var(TEXT("BillboardMID")), TEXT("FrameIndex"), K2Ops::IntToFloat(Tk, Fr));
            Tk.If(Tk.Var(TEXT("SmokeTime")) >= 0.55f, [&] {
                Tk.Set(TEXT("bPlayingSmoke"), false);
                Tk.If(Tk.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    Tk.Call(AActor::StaticClass(), TEXT("DestroyActor"));
                });
            });
        });
        Tk.End();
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
