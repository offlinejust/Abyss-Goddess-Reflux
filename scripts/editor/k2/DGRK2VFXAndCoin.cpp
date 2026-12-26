#include "DGRK2VFXAndCoin.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EPostProcessingType.h"
#include "Engine/SCS_Node.h"
#include "Engine/StaticMesh.h"
#include "FSDPostProcessingActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"

namespace DGRK2 {
namespace {

FK2Val SelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelFlt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelInt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

} // namespace

// ============================================================================
// 1. BP_DGR_DrinkVFXController
// ============================================================================
UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr) {
    if (!PCStubBP || !PCStubBP->GeneratedClass) {
        OutErr = TEXT("PCStubBP required for Reset Player Scale On Clients");
        return nullptr;
    }
    UClass* PCStubClass = PCStubBP->GeneratedClass;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DrinkVFXController"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_DrinkVFXController"); return nullptr; }
    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    FK2Diag Diag;
    FK2VarSpec Plain;
    FK2VarSpec RepN; RepN.bReplicated = true; RepN.bRepNotify = true;
    const FEdGraphPinType CharT  = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();

    FK2Emitter::AddVariable(BP, TEXT("ScaledCharacter"),      CharT,  RepN, Diag);
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("1.0"); FK2Emitter::AddVariable(BP, TEXT("ReplicatedScaleValue"), FloatT, S, Diag); }
    FK2Emitter::AddVariable(BP, TEXT("PrevScaledCharacter"),  CharT,  Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveParticleComp"),   FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveNiagaraComp"),    FK2Emitter::PinObject(UNiagaraComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveAudioComp"),      FK2Emitter::PinObject(UAudioComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveBlackLockMID"),   FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bBlackLockPPActive"),   BoolT,  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastAppliedDrinkID"),   IntT,   { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastVFXAssetLoaded"),   BoolT,  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastSFXAssetLoaded"),   BoolT,  { TEXT("false") }, Diag);

    // SyncReplicatedScale()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncReplicatedScale"), Diag);
        FK2Val Prev = F.Var(TEXT("PrevScaledCharacter"));
        FK2Val Cur  = F.Var(TEXT("ScaledCharacter"));
        F.IfAnd({ [&] { return Prev.IsValidObj(); }, [&] { return Prev != Cur; } }, [&] {
            FK2Val One = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(1.0f), F.Float(1.0f), F.Float(1.0f) });
            F.CallOn(Prev, AActor::StaticClass(), TEXT("SetActorScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), One) });
        });
        F.Set(TEXT("PrevScaledCharacter"), Cur);
        F.If(Cur.IsValidObj(), [&] {
            FK2Val S = F.Var(TEXT("ReplicatedScaleValue"));
            FK2Val V = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { S, S, S });
            F.CallOn(Cur, AActor::StaticClass(), TEXT("SetActorScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), V) });
        });
        F.End();
    }
    for (const TCHAR* RepVar : { TEXT("ScaledCharacter"), TEXT("ReplicatedScaleValue") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, RepVar, Diag);
        R.SelfCall(TEXT("SyncReplicatedScale"));
        R.End();
    }

    // ClearLocalShotVFX()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearLocalShotVFX"), Diag);
        F.If(F.Var(TEXT("ActiveParticleComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActiveParticleComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"));
            F.Set(TEXT("ActiveParticleComp"), F.NullObj(UParticleSystemComponent::StaticClass()));
        });
        F.If(F.Var(TEXT("ActiveNiagaraComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActiveNiagaraComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"));
            F.Set(TEXT("ActiveNiagaraComp"), F.NullObj(UNiagaraComponent::StaticClass()));
        });
        F.If(F.Var(TEXT("bBlackLockPPActive")), [&] {
            F.Call(AFSDPostProcessingActor::StaticClass(), TEXT("UnapplyPostProcessingBlendablesByID"), {
                FK2Arg::Named(TEXT("InID"), F.Name(TEXT("DGR_BlackLock"))),
            });
            F.Set(TEXT("bBlackLockPPActive"), F.Bool(false));
            F.Set(TEXT("ActiveBlackLockMID"), F.NullObj(UMaterialInstanceDynamic::StaticClass()));
        });
        F.If(F.Var(TEXT("ActiveAudioComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActiveAudioComp")), UAudioComponent::StaticClass(), TEXT("Stop"));
            F.CallOn(F.Var(TEXT("ActiveAudioComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"));
            F.Set(TEXT("ActiveAudioComp"), F.NullObj(UAudioComponent::StaticClass()));
        });
        F.End();
    }

    // OnShotVFXExpired, Multicast_ClearShotVFX, Multicast_PlayShrinkSFX, ResetMaltRockbearerScale
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("OnShotVFXExpired"), Diag);
        Ev.SelfCall(TEXT("ClearLocalShotVFX"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_ClearShotVFX"), Diag, {}, FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
            FK2Arg::Named(TEXT("Object"), Ev.Self()), FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("OnShotVFXExpired"))),
        });
        Ev.SelfCall(TEXT("ClearLocalShotVFX"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_PlayShrinkSFX"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        FK2Val T = Ev.Param(TEXT("TargetChar"));
        Ev.If(T.IsValidObj(), [&] {
            FK2Val S = Ev.LoadAsset(Ev.Str(TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectShrink_Cue.BeerEffectShrink_Cue")), USoundBase::StaticClass());
            Ev.If(S.IsValidObj(), [&] {
                FK2Val Loc = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
                Ev.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), {
                    FK2Arg::Named(TEXT("Sound"), S), FK2Arg::Named(TEXT("Location"), Loc),
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("ResetMaltRockbearerScale"), Diag);
        Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
            FK2Arg::Named(TEXT("Object"), Ev.Self()), FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("ResetMaltRockbearerScale"))),
        });
        FK2Val C = Ev.Var(TEXT("ScaledCharacter"));
        Ev.If(C.IsValidObj(), [&] {
            Ev.Set(TEXT("ReplicatedScaleValue"), Ev.Float(1.0f));
            Ev.SelfCall(TEXT("SyncReplicatedScale"));
            FK2Val Ctrl = Ev.CallOn(C, APawn::StaticClass(), TEXT("GetController"));
            Ev.TryCast(Ctrl, PCStubClass, [&](const FK2Val& PC) {
                Ev.CallOn(PC, PCStubClass, TEXT("Reset Player Scale On Clients"));
            });
            Ev.SelfCall(TEXT("Multicast_PlayShrinkSFX"), { FK2Arg::Named(TEXT("TargetChar"), C) });
            Ev.Set(TEXT("ScaledCharacter"), Ev.NullObj(APlayerCharacter::StaticClass()));
        });
        Ev.End();
    }

    // Multicast_PlayDrinkVFX(TargetChar, DrinkID)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_PlayDrinkVFX"), Diag, {
                FK2ParamSpec::In(TEXT("TargetChar"), CharT),
                FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            }, FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        FK2Val T = Ev.Param(TEXT("TargetChar"));
        FK2Val D = Ev.Param(TEXT("DrinkID"));
        Ev.If(T.IsValidObj(), [&] {
            Ev.Set(TEXT("LastAppliedDrinkID"), D);
            Ev.Set(TEXT("LastVFXAssetLoaded"), Ev.Bool(false));
            Ev.Set(TEXT("LastSFXAssetLoaded"), Ev.Bool(false));
            Ev.SelfCall(TEXT("ClearLocalShotVFX"));

            struct FIdPath { int32 Id; const TCHAR* Path; };
            auto PickStr = [&](const TArray<FIdPath>& Map) -> FK2Val {
                FK2Val Cur = Ev.Str(TEXT(""));
                for (int32 i = Map.Num() - 1; i >= 0; --i)
                    Cur = SelStr(Ev, D == Ev.Int(Map[i].Id), Ev.Str(Map[i].Path), Cur);
                return Cur;
            };
            FK2Val CascPath = PickStr({
                { 40, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BlackoutAroundDwarf.P_BlackoutAroundDwarf") },
                { 50, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_WormHoleTeleport.P_BeerEffect_WormHoleTeleport") },
                { 60, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_DiscoLightOn.P_BeerEffect_DiscoLightOn") },
                { 70, TEXT("/Game/GameElements/Bar/DrinkEffects/P_MacteraDrunkInsectSwarm.P_MacteraDrunkInsectSwarm") },
                { 80, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_Flintlocks_Trail.P_BeerEffect_Flintlocks_Trail") },
                { 90, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_BurningLove_AfterburnTrail.P_BeerEffect_BurningLove_AfterburnTrail") },
            });
            FK2Val SfxPath = PickStr({
                {  40, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Blackout_heartbeat_Cue.BeerEffect_Blackout_heartbeat_Cue") },
                {  50, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_Generic_Cue.BeerEffectPuff_Generic_Cue") },
                {  60, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_DiscoEffect_ON_Cue.BeerEffectPuff_DiscoEffect_ON_Cue") },
                {  70, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Stomach_BuildUp_Cue.BeerEffect_Stomach_BuildUp_Cue") },
                {  80, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Flintlockes_Fuse_Cue.BeerEffect_Flintlockes_Fuse_Cue") },
                {  90, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_BurningLove_Ignite_Cue.BeerEffect_BurningLove_Ignite_Cue") },
                { 100, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_Generic_Cue.BeerEffectPuff_Generic_Cue") },
                { 110, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectGrow_Cue.BeerEffectGrow_Cue") },
                { 120, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_BlackLockLager_Ambience_Cue.BeerEffect_BlackLockLager_Ambience_Cue") },
            });

            // Cascade VFX
            Ev.If(Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { CascPath }) > Ev.Int(0), [&] {
                FK2Val PS = Ev.LoadAsset(CascPath, UParticleSystem::StaticClass());
                Ev.If(PS.IsValidObj(), [&] {
                    FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                    FK2Val Comp = Ev.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), {
                        FK2Arg::Named(TEXT("EmitterTemplate"), PS),
                        FK2Arg::Named(TEXT("AttachToComponent"), Root),
                        FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                    });
                    Ev.Set(TEXT("ActiveParticleComp"), Comp);
                    Ev.Set(TEXT("LastVFXAssetLoaded"), Ev.Bool(true));
                });
            });
            // Niagara VFX (DrinkID == 100)
            Ev.If(D == Ev.Int(100), [&] {
                FK2Val NS = Ev.LoadAsset(Ev.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/NS_RandoWeisser_Smoke_Burst.NS_RandoWeisser_Smoke_Burst")), UNiagaraSystem::StaticClass());
                Ev.If(NS.IsValidObj(), [&] {
                    FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                    FK2Val Comp = Ev.Call(UNiagaraFunctionLibrary::StaticClass(), TEXT("SpawnSystemAttached"), {
                        FK2Arg::Named(TEXT("SystemTemplate"), NS),
                        FK2Arg::Named(TEXT("AttachToComponent"), Root),
                        FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                    });
                    Ev.Set(TEXT("ActiveNiagaraComp"), Comp);
                    Ev.Set(TEXT("LastVFXAssetLoaded"), Ev.Bool(true));
                });
            });
            // BlackLock Lager PP (DrinkID == 120, local owning client only)
            Ev.IfAnd({ [&] { return D == Ev.Int(120); }, [&] { return Ev.CallOn(T, APawn::StaticClass(), TEXT("IsLocallyControlled")); } }, [&] {
                FK2Val Mat = Ev.LoadAsset(Ev.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/PP_BlackLockVisualEffect.PP_BlackLockVisualEffect")), UMaterialInterface::StaticClass());
                Ev.If(Mat.IsValidObj(), [&] {
                    FK2Val MID = Ev.Call(AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), {
                        FK2Arg::Named(TEXT("Type"),     Ev.Enum(StaticEnum<EPostProcessingType>(), (int64)EPostProcessingType::GameWorld)),
                        FK2Arg::Named(TEXT("Material"), Mat),
                        FK2Arg::Named(TEXT("InWeight"), Ev.Float(1.0f)),
                        FK2Arg::Named(TEXT("InID"),     Ev.Name(TEXT("DGR_BlackLock"))),
                    });
                    Ev.Set(TEXT("ActiveBlackLockMID"), MID);
                    Ev.If(MID.IsValidObj(), [&] {
                        Ev.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                            FK2Arg::Named(TEXT("ParameterName"), Ev.Name(TEXT("Power"))),
                            FK2Arg::Named(TEXT("Value"),         Ev.Float(1.0f)),
                        });
                    });
                    Ev.Set(TEXT("bBlackLockPPActive"), Ev.Bool(true));
                    Ev.Set(TEXT("LastVFXAssetLoaded"), Ev.Bool(true));
                });
            });
            // SFX
            Ev.If(Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { SfxPath }) > Ev.Int(0), [&] {
                FK2Val Snd = Ev.LoadAsset(SfxPath, USoundBase::StaticClass());
                Ev.If(Snd.IsValidObj(), [&] {
                    FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                    FK2Val AC = Ev.Call(UGameplayStatics::StaticClass(), TEXT("SpawnSoundAttached"), {
                        FK2Arg::Named(TEXT("Sound"), Snd),
                        FK2Arg::Named(TEXT("AttachToComponent"), Root),
                        FK2Arg::Named(TEXT("bStopWhenAttachedToDestroyed"), Ev.Bool(true)),
                        FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                    });
                    Ev.Set(TEXT("ActiveAudioComp"), AC);
                    Ev.Set(TEXT("LastSFXAssetLoaded"), Ev.Bool(true));
                });
            });
            // Auto-cleanup timer (10s for Burning Love 90, 8s otherwise)
            FK2Val Dur = SelFlt(Ev, D == Ev.Int(90), Ev.Float(10.0f), Ev.Float(8.0f));
            Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"),       Ev.Self()),
                FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("OnShotVFXExpired"))),
                FK2Arg::Named(TEXT("Time"),         Dur),
                FK2Arg::Named(TEXT("bLooping"),     Ev.Bool(false)),
            });
        });
        Ev.End();
    }

    // TriggerDrinkVFX(TargetChar, DrinkID) (Authority)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerDrinkVFX"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
        });
        FK2Val C = F.Param(TEXT("TargetChar"));
        FK2Val D = F.Param(TEXT("DrinkID"));
        F.If(C.IsValidObj(), [&] {
            F.If(D == F.Int(110), [&] {
                F.Set(TEXT("ScaledCharacter"), C);
                F.Set(TEXT("ReplicatedScaleValue"), F.Float(1.25f));
                F.SelfCall(TEXT("SyncReplicatedScale"));
                F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                    FK2Arg::Named(TEXT("Object"),       F.Self()),
                    FK2Arg::Named(TEXT("FunctionName"), F.Str(TEXT("ResetMaltRockbearerScale"))),
                    FK2Arg::Named(TEXT("Time"),         F.Float(10.0f)),
                    FK2Arg::Named(TEXT("bLooping"),     F.Bool(false)),
                });
            });
            F.SelfCall(TEXT("Multicast_PlayDrinkVFX"), {
                FK2Arg::Named(TEXT("TargetChar"), C), FK2Arg::Named(TEXT("DrinkID"), D),
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true); CDO->bAlwaysRelevant = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// ============================================================================
// 2. BP_DGR_CoinFlipActor
// ============================================================================
UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr) {
    UStaticMesh* CoinMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"), OutErr);
    if (!CoinMesh) { OutErr = TEXT("Failed to load SM_DGR_Coin"); return nullptr; }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_CoinFlipActor"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_CoinFlipActor"); return nullptr; }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* MeshNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("CoinMesh"), RootNode);
    if (UStaticMeshComponent* MC = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        MC->SetStaticMesh(CoinMesh);
        MC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MC->SetGenerateOverlapEvents(false);
        MC->SetSimulatePhysics(false);
        MC->SetVisibility(false, true);
    }

    FK2Diag Diag;
    FK2VarSpec RepN; RepN.bReplicated = true; RepN.bRepNotify = true;
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();

    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(BP, TEXT("bCoinActive"), BoolT, S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("0.0");   FK2Emitter::AddVariable(BP, TEXT("CoinStartTime"), FloatT, S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("100.0"); FK2Emitter::AddVariable(BP, TEXT("RotateSpeedPercent"), FloatT, S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("-1");    FK2Emitter::AddVariable(BP, TEXT("FinalStopPhase"), IntT, S, Diag); }

    // ResolveCoinPhase(Phase) -> (bIsHeaven, ResultDrinkID)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveCoinPhase"), Diag, {
            FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::Out(TEXT("bIsHeaven"), BoolT),
            FK2ParamSpec::Out(TEXT("ResultDrinkID"), IntT),
        });
        FK2Val Cl = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Phase")), F.Int(0), F.Int(17) });
        FK2Val Heav = F.BoolOr(Cl <= F.Int(5), Cl >= F.Int(15));
        F.Set(TEXT("bIsHeaven"), Heav);
        F.Set(TEXT("ResultDrinkID"), SelInt(F, Heav, F.Int(30), F.Int(40)));
        F.End();
    }

    // GetRotateSpeedForRank(SkillRank) -> (SpeedPercent, FramesPerSec)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetRotateSpeedForRank"), Diag, {
            FK2ParamSpec::In(TEXT("SkillRank"), IntT),
            FK2ParamSpec::Out(TEXT("SpeedPercent"), FloatT),
            FK2ParamSpec::Out(TEXT("FramesPerSec"), FloatT),
        });
        FK2Val R = F.Param(TEXT("SkillRank"));
        FK2Val Sp  = SelFlt(F, R >= F.Int(4), F.Float(10.0f), SelFlt(F, R == F.Int(3), F.Float(25.0f), SelFlt(F, R == F.Int(2), F.Float(50.0f), F.Float(100.0f))));
        FK2Val Fps = SelFlt(F, R >= F.Int(4), F.Float(12.0f), SelFlt(F, R == F.Int(3), F.Float(24.0f), SelFlt(F, R == F.Int(2), F.Float(40.0f), F.Float(60.0f))));
        F.Set(TEXT("SpeedPercent"), Sp);
        F.Set(TEXT("FramesPerSec"), Fps);
        F.End();
    }

    // GetSyncedServerTime() -> ServerTime
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSyncedServerTime"), Diag, { FK2ParamSpec::Out(TEXT("ServerTime"), FloatT) });
        FK2Val GS = F.Call(UGameplayStatics::StaticClass(), TEXT("GetGameState"));
        F.IfElse(GS.IsValidObj(), [&] {
            F.Set(TEXT("ServerTime"), F.CallOn(GS, AGameStateBase::StaticClass(), TEXT("GetServerWorldTimeSeconds")));
        }, [&] {
            F.Set(TEXT("ServerTime"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")));
        });
        F.End();
    }

    // GetCurrentPhase() -> Phase (0..17)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetCurrentPhase"), Diag, { FK2ParamSpec::Out(TEXT("Phase"), IntT) });
        FK2Val Now; F.SelfCall(TEXT("GetSyncedServerTime"), { FK2Arg::Out(Now, TEXT("ServerTime")) });
        FK2Val El  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { Now - F.Var(TEXT("CoinStartTime")), F.Float(0.0f) });
        FK2Val Spd = F.Var(TEXT("RotateSpeedPercent"));
        FK2Val Fps = SelFlt(F, Spd <= F.Float(10.0f), F.Float(12.0f),
                            SelFlt(F, Spd <= F.Float(25.0f), F.Float(24.0f),
                                   SelFlt(F, Spd <= F.Float(50.0f), F.Float(40.0f), F.Float(60.0f))));
        FK2Val Dyn = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { El * Fps }) % F.Int(18);
        F.Set(TEXT("Phase"), SelInt(F, F.Var(TEXT("FinalStopPhase")) >= F.Int(0), F.Var(TEXT("FinalStopPhase")), Dyn));
        F.End();
    }

    // SyncCoinVisual() + OnRep hooks
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncCoinVisual"), Diag);
        F.CallOn(F.Var(TEXT("CoinMesh")), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), F.Var(TEXT("bCoinActive"))),
        });
        F.If(F.Var(TEXT("FinalStopPhase")) >= F.Int(0), [&] {
            FK2Val Heav;
            F.SelfCall(TEXT("ResolveCoinPhase"), {
                FK2Arg::Named(TEXT("Phase"), F.Var(TEXT("FinalStopPhase"))),
                FK2Arg::Out(Heav, TEXT("bIsHeaven")),
            });
            FK2Val Rot = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), {
                FK2Arg::Named(TEXT("Pitch"), SelFlt(F, Heav, F.Float(0.0f), F.Float(180.0f))),
            });
            F.CallOn(F.Var(TEXT("CoinMesh")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), Rot),
            });
        });
        F.End();
    }
    for (const TCHAR* RepVar : { TEXT("bCoinActive"), TEXT("CoinStartTime"), TEXT("RotateSpeedPercent"), TEXT("FinalStopPhase") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, RepVar, Diag);
        R.SelfCall(TEXT("SyncCoinVisual"));
        R.End();
    }

    // StartCoinFlip(SkillRank), StopCoinFlipAtPhase(ClientStopPhase), HideCoin()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartCoinFlip"), Diag, { FK2ParamSpec::In(TEXT("SkillRank"), IntT) });
        FK2Val Spd; F.SelfCall(TEXT("GetRotateSpeedForRank"), { FK2Arg::Named(TEXT("SkillRank"), F.Param(TEXT("SkillRank"))), FK2Arg::Out(Spd, TEXT("SpeedPercent")) });
        F.Set(TEXT("RotateSpeedPercent"), Spd);
        FK2Val Now; F.SelfCall(TEXT("GetSyncedServerTime"), { FK2Arg::Out(Now, TEXT("ServerTime")) });
        F.Set(TEXT("CoinStartTime"), Now);
        F.Set(TEXT("FinalStopPhase"), F.Int(-1));
        F.Set(TEXT("bCoinActive"), F.Bool(true));
        F.SelfCall(TEXT("SyncCoinVisual"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopCoinFlipAtPhase"), Diag, {
            FK2ParamSpec::In(TEXT("ClientStopPhase"), IntT),
            FK2ParamSpec::Out(TEXT("bAccepted"), BoolT),
            FK2ParamSpec::Out(TEXT("bIsHeaven"), BoolT),
            FK2ParamSpec::Out(TEXT("ResultDrinkID"), IntT),
        });
        F.Set(TEXT("bAccepted"), F.Bool(false));
        F.Set(TEXT("bIsHeaven"), F.Bool(false));
        F.Set(TEXT("ResultDrinkID"), F.Int(0));
        FK2Val P = F.Param(TEXT("ClientStopPhase"));
        F.If(F.BoolAnd(F.BoolAnd(F.Var(TEXT("bCoinActive")), F.Var(TEXT("FinalStopPhase")) == F.Int(-1)),
                       F.BoolAnd(P >= F.Int(0), P <= F.Int(17))), [&] {
            F.Set(TEXT("FinalStopPhase"), P);
            F.SelfCall(TEXT("SyncCoinVisual"));
            FK2Val Heav, DID;
            F.SelfCall(TEXT("ResolveCoinPhase"), {
                FK2Arg::Named(TEXT("Phase"), P), FK2Arg::Out(Heav, TEXT("bIsHeaven")), FK2Arg::Out(DID, TEXT("ResultDrinkID")),
            });
            F.Set(TEXT("bAccepted"), F.Bool(true));
            F.Set(TEXT("bIsHeaven"), Heav);
            F.Set(TEXT("ResultDrinkID"), DID);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HideCoin"), Diag);
        F.Set(TEXT("bCoinActive"), F.Bool(false));
        F.Set(TEXT("FinalStopPhase"), F.Int(-1));
        F.SelfCall(TEXT("SyncCoinVisual"));
        F.End();
    }

    // ReceiveTick: spin CoinMesh while bCoinActive && FinalStopPhase == -1
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        Ev.If(Ev.BoolAnd(Ev.Var(TEXT("bCoinActive")), Ev.Var(TEXT("FinalStopPhase")) == Ev.Int(-1)), [&] {
            FK2Val P; Ev.SelfCall(TEXT("GetCurrentPhase"), { FK2Arg::Out(P, TEXT("Phase")) });
            FK2Val PF = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { P });
            FK2Val Rot = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), { FK2Arg::Named(TEXT("Pitch"), PF * Ev.Float(20.0f)) });
            Ev.CallOn(Ev.Var(TEXT("CoinMesh")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), Rot),
            });
        });
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true); CDO->bAlwaysRelevant = true; CDO->PrimaryActorTick.bCanEverTick = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
