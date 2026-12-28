#include "DGRK2VFXAndCoin.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRAssetInfra.h"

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

// ============================================================================
// 1. BP_DGR_DrinkVFXController
// ============================================================================
UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr) {
    if (!PCStubBP || !PCStubBP->GeneratedClass) {
        OutErr = TEXT("PCStubBP required for Reset Player Scale On Clients");
        return nullptr;
    }
    UClass* PCStubClass = PCStubBP->GeneratedClass;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DrinkVFXController"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create BP_DGR_DrinkVFXController");
        return nullptr;
    }
    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    FK2VarSpec Plain;
    FK2VarSpec RepN; RepN.bReplicated = true; RepN.bRepNotify = true;
    const FEdGraphPinType CharT  = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();

    FK2Emitter::AddVariable(BP, TEXT("ScaledCharacter"),     CharT,  RepN, Diag);
    { FK2VarSpec S = RepN;  S.DefaultValue = TEXT("1.0"); FK2Emitter::AddVariable(BP, TEXT("ReplicatedScaleValue"), FloatT, S, Diag); }
    { FK2VarSpec S = Plain; S.DefaultValue = TEXT("1.0"); FK2Emitter::AddVariable(BP, TEXT("CurrentScaleValue"),    FloatT, S, Diag); }
    FK2Emitter::AddVariable(BP, TEXT("PrevScaledCharacter"), CharT,  Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveParticleComp"),  FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveNiagaraComp"),   FK2Emitter::PinObject(UNiagaraComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveAudioComp"),     FK2Emitter::PinObject(UAudioComponent::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveBlackLockMID"),  FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bBlackLockPPActive"),  BoolT,  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastAppliedDrinkID"),  IntT,   { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastVFXAssetLoaded"),  BoolT,  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastSFXAssetLoaded"),  BoolT,  { TEXT("false") }, Diag);

    // SyncReplicatedScale() — tracks active character & resets prior target; ReceiveTick smoothly interpolates scale
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncReplicatedScale"), Diag);
        FK2Val Prev = F.Var(TEXT("PrevScaledCharacter"));
        FK2Val Cur  = F.Var(TEXT("ScaledCharacter"));
        F.IfAnd({ [&] { return Prev.IsValidObj(); }, [&] { return Prev != Cur; } }, [&] {
            F.If(Cur.IsValidObj(), [&] {
                F.CallOn(Prev, AActor::StaticClass(), TEXT("SetActorScale3D"), {
                    FK2Arg::Named(TEXT("NewScale3D"), K2Ops::MakeVector(F, 1.0f, 1.0f, 1.0f)),
                });
                F.If(F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    FK2Val PrevCtrl = F.CallOn(Prev, APawn::StaticClass(), TEXT("GetController"));
                    F.TryCast(PrevCtrl, PCStubClass, [&](const FK2Val& PC) {
                        F.CallOn(PC, PCStubClass, TEXT("Reset Player Scale On Clients"));
                    });
                });
                F.Set(TEXT("CurrentScaleValue"), 1.0f);
                F.Set(TEXT("PrevScaledCharacter"), Cur);
            });
        });
        F.If(F.BoolAnd(Cur.IsValidObj(), !Prev.IsValidObj()), [&] {
            F.Set(TEXT("PrevScaledCharacter"), Cur);
            F.Set(TEXT("CurrentScaleValue"), 1.0f);
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Prev = Ev.Var(TEXT("PrevScaledCharacter"));
        Ev.If(Prev.IsValidObj(), [&] {
            FK2Val TargetS = Ev.Var(TEXT("ReplicatedScaleValue"));
            FK2Val CurS    = Ev.Var(TEXT("CurrentScaleValue"));
            FK2Val Diff    = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { TargetS - CurS });
            Ev.IfElse(Diff > 0.002f, [&] {
                FK2Val NextS = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
                    FK2Arg::Named(TEXT("Current"),     CurS),
                    FK2Arg::Named(TEXT("Target"),      TargetS),
                    FK2Arg::Named(TEXT("DeltaTime"),   Ev.Param(TEXT("DeltaSeconds"))),
                    FK2Arg::Named(TEXT("InterpSpeed"), Ev.Float(0.14f)),
                });
                Ev.Set(TEXT("CurrentScaleValue"), NextS);
                Ev.CallOn(Prev, AActor::StaticClass(), TEXT("SetActorScale3D"), {
                    FK2Arg::Named(TEXT("NewScale3D"), K2Ops::MakeVector(Ev, NextS, NextS, NextS)),
                });
            }, [&] {
                Ev.If(CurS != TargetS, [&] {
                    Ev.Set(TEXT("CurrentScaleValue"), TargetS);
                    Ev.CallOn(Prev, AActor::StaticClass(), TEXT("SetActorScale3D"), {
                        FK2Arg::Named(TEXT("NewScale3D"), K2Ops::MakeVector(Ev, TargetS, TargetS, TargetS)),
                    });
                });
                Ev.If(Ev.BoolAnd(TargetS <= 1.001f, !Ev.Var(TEXT("ScaledCharacter")).IsValidObj()), [&] {
                    Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                        FK2Val Ctrl = Ev.CallOn(Prev, APawn::StaticClass(), TEXT("GetController"));
                        Ev.TryCast(Ctrl, PCStubClass, [&](const FK2Val& PC) {
                            Ev.CallOn(PC, PCStubClass, TEXT("Reset Player Scale On Clients"));
                        });
                    });
                    Ev.Set(TEXT("PrevScaledCharacter"), Ev.NullObj(APlayerCharacter::StaticClass()));
                });
            });
        });
        Ev.End();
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
            F.Set(TEXT("bBlackLockPPActive"), false);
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
        K2Ops::ClearSelfTimer(Ev, TEXT("OnShotVFXExpired"));
        Ev.SelfCall(TEXT("ClearLocalShotVFX"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_PlayShrinkSFX"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        FK2Val T = Ev.Param(TEXT("TargetChar"));
        Ev.If(T.IsValidObj(), [&] {
            FK2Val PS = Ev.LoadAsset(Ev.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffectPuff_Generic.P_BeerEffectPuff_Generic")), UParticleSystem::StaticClass());
            Ev.If(PS.IsValidObj(), [&] {
                FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                Ev.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), {
                    FK2Arg::Named(TEXT("EmitterTemplate"),   PS),
                    FK2Arg::Named(TEXT("AttachToComponent"), Root),
                    FK2Arg::Named(TEXT("bAutoDestroy"),      Ev.Bool(true)),
                });
            });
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
        K2Ops::ClearSelfTimer(Ev, TEXT("ResetMaltRockbearerScale"));
        FK2Val C = Ev.Var(TEXT("ScaledCharacter"));
        Ev.If(C.IsValidObj(), [&] {
            Ev.Set(TEXT("ReplicatedScaleValue"), 1.0f);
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
            Ev.Set(TEXT("LastVFXAssetLoaded"), false);
            Ev.Set(TEXT("LastSFXAssetLoaded"), false);
            Ev.SelfCall(TEXT("ClearLocalShotVFX"));

            struct FIdPath { int32 Id; const TCHAR* Path; };
            auto PickStr = [&](const TArray<FIdPath>& Map) -> FK2Val {
                FK2Val Cur = Ev.Str(TEXT(""));
                for (int32 i = Map.Num() - 1; i >= 0; --i) {
                    Cur = K2Ops::SelectString(Ev, D == Map[i].Id, Ev.Str(Map[i].Path), Cur);
                }
                return Cur;
            };
            FK2Val CascPath = PickStr({
                { 40, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BlackoutAroundDwarf.P_BlackoutAroundDwarf") },
                { 50, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_WormHoleTeleport.P_BeerEffect_WormHoleTeleport") },
                { 60, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_DiscoLightOn.P_BeerEffect_DiscoLightOn") },
                { 70, TEXT("/Game/GameElements/Bar/DrinkEffects/P_MacteraDrunkInsectSwarm.P_MacteraDrunkInsectSwarm") },
                { 80, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_Flintlocks_Trail.P_BeerEffect_Flintlocks_Trail") },
                { 90, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_BurningLove_AfterburnTrail.P_BeerEffect_BurningLove_AfterburnTrail") },
                { 110, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffectPuff_Generic.P_BeerEffectPuff_Generic") },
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
            Ev.If(K2Ops::StringLength(Ev, CascPath) > 0, [&] {
                FK2Val PS = Ev.LoadAsset(CascPath, UParticleSystem::StaticClass());
                Ev.If(PS.IsValidObj(), [&] {
                    FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                    FK2Val Comp = Ev.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), {
                        FK2Arg::Named(TEXT("EmitterTemplate"), PS),
                        FK2Arg::Named(TEXT("AttachToComponent"), Root),
                        FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                    });
                    Ev.Set(TEXT("ActiveParticleComp"), Comp);
                    Ev.Set(TEXT("LastVFXAssetLoaded"), true);
                });
            });
            // Niagara VFX (DrinkID == 100)
            Ev.If(D == 100, [&] {
                FK2Val NS = Ev.LoadAsset(Ev.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/NS_RandoWeisser_Smoke_Burst.NS_RandoWeisser_Smoke_Burst")), UNiagaraSystem::StaticClass());
                Ev.If(NS.IsValidObj(), [&] {
                    FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                    FK2Val Comp = Ev.Call(UNiagaraFunctionLibrary::StaticClass(), TEXT("SpawnSystemAttached"), {
                        FK2Arg::Named(TEXT("SystemTemplate"), NS),
                        FK2Arg::Named(TEXT("AttachToComponent"), Root),
                        FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                    });
                    Ev.Set(TEXT("ActiveNiagaraComp"), Comp);
                    Ev.Set(TEXT("LastVFXAssetLoaded"), true);
                });
            });
            // BlackLock Lager PP (DrinkID == 120, local owning client only)
            Ev.IfAnd({ [&] { return D == 120; }, [&] { return Ev.CallOn(T, APawn::StaticClass(), TEXT("IsLocallyControlled")); } }, [&] {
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
                        K2Ops::SetMIDScalar(Ev, MID, TEXT("Power"), Ev.Float(1.0f));
                    });
                    Ev.Set(TEXT("bBlackLockPPActive"), true);
                    Ev.Set(TEXT("LastVFXAssetLoaded"), true);
                });
            });
            // SFX (for Malt Rockbearer 110, play non-attenuated 2D/location grow cue so seated camera always hears the full rising sound)
            Ev.If(K2Ops::StringLength(Ev, SfxPath) > 0, [&] {
                FK2Val Snd = Ev.LoadAsset(SfxPath, USoundBase::StaticClass());
                Ev.If(Snd.IsValidObj(), [&] {
                    Ev.IfElse(D == 110, [&] {
                        Ev.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), {
                            FK2Arg::Named(TEXT("Sound"),    Snd),
                            FK2Arg::Named(TEXT("Location"), Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetActorLocation"))),
                        });
                    }, [&] {
                        FK2Val Root = Ev.CallOn(T, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
                        FK2Val AC = Ev.Call(UGameplayStatics::StaticClass(), TEXT("SpawnSoundAttached"), {
                            FK2Arg::Named(TEXT("Sound"), Snd),
                            FK2Arg::Named(TEXT("AttachToComponent"), Root),
                            FK2Arg::Named(TEXT("bStopWhenAttachedToDestroyed"), Ev.Bool(true)),
                            FK2Arg::Named(TEXT("bAutoDestroy"), Ev.Bool(true)),
                        });
                        Ev.Set(TEXT("ActiveAudioComp"), AC);
                    });
                    Ev.Set(TEXT("LastSFXAssetLoaded"), true);
                });
            });
            // Auto-cleanup timer (10s for Burning Love 90, 8s otherwise)
            FK2Val Dur = K2Ops::SelectFloat(Ev, D == 90, Ev.Float(10.0f), Ev.Float(8.0f));
            K2Ops::SetSelfTimer(Ev, TEXT("OnShotVFXExpired"), Dur, false);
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
            F.If(D == 110, [&] {
                F.Set(TEXT("ScaledCharacter"), C);
                F.Set(TEXT("ReplicatedScaleValue"), 1.15f);
                F.SelfCall(TEXT("SyncReplicatedScale"));
                K2Ops::SetSelfTimer(F, TEXT("ResetMaltRockbearerScale"), F.Float(4.2f), false);
            });
            F.SelfCall(TEXT("Multicast_PlayDrinkVFX"), {
                FK2Arg::Named(TEXT("TargetChar"), C), FK2Arg::Named(TEXT("DrinkID"), D),
            });
        });
        F.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = true;
    Opts.bStartWithTickEnabled = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

// ============================================================================
// 2. BP_DGR_CoinFlipActor
// ============================================================================
UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr) {
    UStaticMesh* CoinMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"), OutErr);
    if (!CoinMesh) { OutErr = TEXT("Failed to load SM_DGR_Coin"); return nullptr; }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_CoinFlipActor"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create BP_DGR_CoinFlipActor");
        return nullptr;
    }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* MeshNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("CoinMesh"), RootNode);
    if (UStaticMeshComponent* MC = Infra::ConfigureStaticMesh(MeshNode, CoinMesh)) {
        MC->SetRelativeScale3D(FVector(1.8f, 1.8f, 1.8f));
        MC->SetGenerateOverlapEvents(false);
        MC->SetSimulatePhysics(false);
        MC->SetVisibility(false, true);
    }

    FK2VarSpec RepN; RepN.bReplicated = true; RepN.bRepNotify = true;
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();

    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(BP, TEXT("bCoinActive"),        BoolT,  S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("0.0");   FK2Emitter::AddVariable(BP, TEXT("CoinStartTime"),      FloatT, S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("100.0"); FK2Emitter::AddVariable(BP, TEXT("RotateSpeedPercent"), FloatT, S, Diag); }
    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("-1");    FK2Emitter::AddVariable(BP, TEXT("FinalStopPhase"),     IntT,   S, Diag); }

    // ResolveCoinPhase(Phase) -> (bIsHeaven, ResultDrinkID)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveCoinPhase"), Diag, {
            FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::Out(TEXT("bIsHeaven"), BoolT),
            FK2ParamSpec::Out(TEXT("ResultDrinkID"), IntT),
        });
        FK2Val Cl   = K2Ops::ClampInt(F, F.Param(TEXT("Phase")), F.Int(0), F.Int(17));
        FK2Val Heav = F.BoolOr(Cl <= 5, Cl >= 15);
        F.Set(TEXT("bIsHeaven"), Heav);
        F.Set(TEXT("ResultDrinkID"), K2Ops::SelectInt(F, Heav, F.Int(30), F.Int(40)));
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
        FK2Val Sp  = K2Ops::SelectFloat(F, R >= 4, F.Float(10.0f), K2Ops::SelectFloat(F, R == 3, F.Float(25.0f), K2Ops::SelectFloat(F, R == 2, F.Float(50.0f), F.Float(100.0f))));
        FK2Val Fps = K2Ops::SelectFloat(F, R >= 4, F.Float(12.0f), K2Ops::SelectFloat(F, R == 3, F.Float(24.0f), K2Ops::SelectFloat(F, R == 2, F.Float(40.0f), F.Float(60.0f))));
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
            F.Set(TEXT("ServerTime"), K2Ops::GetGameTimeSeconds(F));
        });
        F.End();
    }

    // GetCurrentPhase() -> Phase (0..17)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetCurrentPhase"), Diag, { FK2ParamSpec::Out(TEXT("Phase"), IntT) });
        FK2Val Now; F.SelfCall(TEXT("GetSyncedServerTime"), { FK2Arg::Out(Now, TEXT("ServerTime")) });
        FK2Val El  = K2Ops::FMax(F, Now - F.Var(TEXT("CoinStartTime")), F.Float(0.0f));
        FK2Val Spd = F.Var(TEXT("RotateSpeedPercent"));
        FK2Val Fps = K2Ops::SelectFloat(F, Spd <= 10.0f, F.Float(12.0f),
                            K2Ops::SelectFloat(F, Spd <= 25.0f, F.Float(24.0f),
                                   K2Ops::SelectFloat(F, Spd <= 50.0f, F.Float(40.0f), F.Float(60.0f))));
        FK2Val Dyn = K2Ops::FloorFloat(F, El * Fps) % 18;
        F.Set(TEXT("Phase"), K2Ops::SelectInt(F, F.Var(TEXT("FinalStopPhase")) >= 0, F.Var(TEXT("FinalStopPhase")), Dyn));
        F.End();
    }

    // SyncCoinVisual() + OnRep hooks
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncCoinVisual"), Diag);
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("CoinMesh")), F.Var(TEXT("bCoinActive")));
        F.If(F.Var(TEXT("FinalStopPhase")) >= 0, [&] {
            FK2Val Heav;
            F.SelfCall(TEXT("ResolveCoinPhase"), {
                FK2Arg::Named(TEXT("Phase"), F.Var(TEXT("FinalStopPhase"))),
                FK2Arg::Out(Heav, TEXT("bIsHeaven")),
            });
            K2Ops::SetComponentRelRot(F, F.Var(TEXT("CoinMesh")),
                K2Ops::MakeRotator(F, K2Ops::SelectFloat(F, Heav, F.Float(-90.0f), F.Float(90.0f)), F.Float(0.0f), F.Float(0.0f)));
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
        K2Ops::ClearSelfTimer(F, TEXT("HideCoin"));
        FK2Val Spd; F.SelfCall(TEXT("GetRotateSpeedForRank"), { FK2Arg::Named(TEXT("SkillRank"), F.Param(TEXT("SkillRank"))), FK2Arg::Out(Spd, TEXT("SpeedPercent")) });
        F.Set(TEXT("RotateSpeedPercent"), Spd);
        FK2Val Now; F.SelfCall(TEXT("GetSyncedServerTime"), { FK2Arg::Out(Now, TEXT("ServerTime")) });
        F.Set(TEXT("CoinStartTime"), Now);
        F.Set(TEXT("FinalStopPhase"), -1);
        F.Set(TEXT("bCoinActive"), true);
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
        F.Set(TEXT("bAccepted"), false);
        F.Set(TEXT("bIsHeaven"), false);
        F.Set(TEXT("ResultDrinkID"), 0);
        FK2Val P = F.Param(TEXT("ClientStopPhase"));
        F.If(F.BoolAnd(F.BoolAnd(F.Var(TEXT("bCoinActive")), F.Var(TEXT("FinalStopPhase")) == -1),
                       F.BoolAnd(P >= 0, P <= 17)), [&] {
            F.Set(TEXT("FinalStopPhase"), P);
            F.SelfCall(TEXT("SyncCoinVisual"));
            FK2Val Heav, DID;
            F.SelfCall(TEXT("ResolveCoinPhase"), {
                FK2Arg::Named(TEXT("Phase"), P), FK2Arg::Out(Heav, TEXT("bIsHeaven")), FK2Arg::Out(DID, TEXT("ResultDrinkID")),
            });
            F.Set(TEXT("bAccepted"), true);
            F.Set(TEXT("bIsHeaven"), Heav);
            F.Set(TEXT("ResultDrinkID"), DID);
            F.If(F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                K2Ops::SetSelfTimer(F, TEXT("HideCoin"), F.Float(1.40f), false);
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HideCoin"), Diag);
        K2Ops::ClearSelfTimer(F, TEXT("HideCoin"));
        F.Set(TEXT("bCoinActive"), false);
        F.Set(TEXT("FinalStopPhase"), -1);
        F.SelfCall(TEXT("SyncCoinVisual"));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveEndPlay"), Diag);
        K2Ops::ClearSelfTimer(Ev, TEXT("HideCoin"));
        Ev.End();
    }

    // ReceiveTick: spin CoinMesh upright facing seated dwarf (+Y via Actor Yaw=90, Pitch = P*20 - 90 matches ResolveCoinPhase)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        Ev.If(Ev.BoolAnd(Ev.Var(TEXT("bCoinActive")), Ev.Var(TEXT("FinalStopPhase")) == -1), [&] {
            FK2Val P; Ev.SelfCall(TEXT("GetCurrentPhase"), { FK2Arg::Out(P, TEXT("Phase")) });
            FK2Val Rot = K2Ops::MakeRotator(Ev, (K2Ops::IntToFloat(Ev, P) * 20.0f) - 90.0f, Ev.Float(0.0f), Ev.Float(0.0f));
            K2Ops::SetComponentRelRot(Ev, Ev.Var(TEXT("CoinMesh")), Rot);
        });
        Ev.End();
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
