#include "DGRK2SeatAndHands.h"
#include "DGRK2ScannerScreen.h"
#include "DGRK2SeatControllerV13.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"
#include "infra/DGRVanillaStubs.h"

#include "ActorFunctionLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CommunicationComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "DrinkEffectComponent.h"
#include "DrinkableItem.h"
#include "ECharacterCameraMode.h"
#include "ECharacterState.h"
#include "EShoutType.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InventoryBase.h"
#include "InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "PlayerCharacter.h"
#include "PlayerCharacterID.h"

namespace DGRK2 {
namespace {

void PlayMontageOnSkelMesh(FK2Builder& B, const FK2Val& MeshVal, FName PathMapVar,
                           const FK2Val& GestVal, const FK2Val& PlayRate, FName RecordLengthVar,
                           const FK2Val* StartTimeOpt = nullptr, bool bUpperBodyOnly = false) {
    FK2Val AssetPath;
    B.If(B.MapTryGet(B.Var(PathMapVar), GestVal, AssetPath), [&] {
        FK2Val Montage = B.LoadAsset(AssetPath, UAnimMontage::StaticClass());
        B.IfAnd({ [&] { return Montage.IsValidObj(); }, [&] { return MeshVal.IsValidObj(); } }, [&] {
            FK2Val Anim = B.CallOn(MeshVal, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
            B.If(Anim.IsValidObj(), [&] {
                FK2Val IsLoopIdle = B.BoolOr(GestVal == B.Name(TEXT("ChoiceIdle_Both")),
                    B.BoolOr(GestVal == B.Name(TEXT("ChoiceIdle_RightOnly")), GestVal == B.Name(TEXT("LeftHand_Cards"))));
                FK2Val IsPlaying = B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), { Montage });
                B.If(!B.BoolAnd(IsLoopIdle, IsPlaying), [&] {
                    if (bUpperBodyOnly) {
                        B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_StopGroupByName"), {
                            FK2Arg::Named(TEXT("InBlendOutTime"), B.Float(0.08f)),
                            FK2Arg::Named(TEXT("GroupName"),      B.Name(TEXT("UpperBodyGroup"))),
                        });
                    }
                    FK2Val Len = B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), {
                        FK2Arg::Named(TEXT("MontageToPlay"),          Montage),
                        FK2Arg::Named(TEXT("InPlayRate"),             PlayRate),
                        FK2Arg::Named(TEXT("InTimeToStartMontageAt"), StartTimeOpt ? *StartTimeOpt : B.Float(0.0f)),
                        FK2Arg::Named(TEXT("bStopAllMontages"),       B.Bool(!bUpperBodyOnly)),
                    });
                    if (RecordLengthVar != NAME_None) { B.Set(RecordLengthVar, Len); }
                });
            });
        });
    });
}

void PlayPairedMontagesOnChar(FK2Builder& B, const FK2Val& CharVal, const FK2Val& GestVal,
                              const FK2Val& PlayRate, bool bRecordLengths) {
    FK2Val FPMesh = B.CallOn(CharVal, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
    FK2Val TPMesh = B.ExtGet(CharVal, ACharacter::StaticClass(), TEXT("Mesh"));
    PlayMontageOnSkelMesh(B, FPMesh, TEXT("FPGesturePaths"), GestVal, PlayRate,
        bRecordLengths ? FName(TEXT("LastFPMontageLength")) : NAME_None);
    FK2Val IsPk = (GestVal == B.Name(TEXT("PukeyKiss")));
    B.IfElse(IsPk, [&] {
        // v1.3.0: 3P_DGR_ChainBreak_CountertopKiss_Sync starts at t=0.0s, synced 1-to-1 with 1P video + reversed jump back (12.25s)
        FK2Val TPStart = B.Float(0.0f);
        PlayMontageOnSkelMesh(B, TPMesh, TEXT("TPGesturePaths"), GestVal, B.Float(1.0f),
            bRecordLengths ? FName(TEXT("LastTPMontageLength")) : NAME_None, &TPStart, false);
    }, [&] {
        PlayMontageOnSkelMesh(B, TPMesh, TEXT("TPGesturePaths"), GestVal, PlayRate,
            bRecordLengths ? FName(TEXT("LastTPMontageLength")) : NAME_None, nullptr, true);
    });
}

} // namespace

UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP,
                                         UBlueprint* GameManagerBP, FString& OutErr) {
    if (!ShotGlassBP || !ShotGlassBP->GeneratedClass ||
        !IntoxBP || !IntoxBP->GeneratedClass ||
        !GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("ShotGlassBP, IntoxBP, or GameManagerBP is null");
        return nullptr;
    }

    UBlueprint* PCStubBP = DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(OutErr);
    if (!PCStubBP || !PCStubBP->GeneratedClass) return nullptr;

    UClass* ShotGlassClass  = ShotGlassBP->GeneratedClass;
    UClass* IntoxClass      = IntoxBP->GeneratedClass;
    UClass* GMClass         = GameManagerBP->GeneratedClass;
    UClass* PCSpaceRigClass = PCStubBP->GeneratedClass;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_SeatController"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType VecT    = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());
    const FEdGraphPinType RotT    = FK2Emitter::PinStruct(TBaseStructure<FRotator>::Get());
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType PST     = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType ShotT   = FK2Emitter::PinObject(ShotGlassClass);
    const FEdGraphPinType PathMap = FK2Emitter::PinMap(NameT, StrT);

    auto AddV = [&](FName N, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, T, S, Diag);
    };
    AddV(TEXT("SeatedCharacter"),           CharT,   TEXT(""),                     true, true);
    AddV(TEXT("LastSeatedCharacter"),       CharT,   TEXT(""),                     false, false);
    AddV(TEXT("SeatedPlayerState"),         PST,     TEXT(""),                     true, false);
    AddV(TEXT("ShotGlassItem"),             ShotT,   TEXT(""),                     true, false);
    AddV(TEXT("bIsSeated"),                 BoolT,   TEXT("false"),                true, false);
    AddV(TEXT("bShotGlassHeld"),            BoolT,   TEXT("false"),                true, false);
    AddV(TEXT("bLocalInputLocked"),         BoolT,   TEXT("false"));
    AddV(TEXT("LastPlayedGestureName"),     StrT,    TEXT(""),                     true, false);
    AddV(TEXT("SeatLocation"),              VecT,    TEXT("2312.6,-603.0,-612.6"));
    AddV(TEXT("BystanderDisplaceLocation"), VecT,    TEXT("2312.6,-485.0,-625.0"));
    AddV(TEXT("SeatRotation"),              RotT,    TEXT("0.0,-90.0,0.0"));
    AddV(TEXT("BaseControlRotation"),       RotT,    TEXT("-15.8,-90.0,0.0"));
    AddV(TEXT("CameraReturnInterpSpeed"),   FloatT,  TEXT("4.0"));
    AddV(TEXT("SeatCount"),                 IntT,    TEXT("0"));
    AddV(TEXT("DisplacedBystanderCount"),   IntT,    TEXT("0"));
    AddV(TEXT("ClearedDrinkEffectCount"),   IntT,    TEXT("0"));
    AddV(TEXT("ClearedMugCount"),           IntT,    TEXT("0"));
    AddV(TEXT("GesturePlayCount"),          IntT,    TEXT("0"));
    AddV(TEXT("LastFPMontageLength"),       FloatT,  TEXT("0.0"));
    AddV(TEXT("LastTPMontageLength"),       FloatT,  TEXT("0.0"));
    AddV(TEXT("SitMontagePath"),            StrT,    TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Sit_Montage.3P_DGR_Sit_Montage"));
    AddV(TEXT("CachedSitMontage"),          FK2Emitter::PinObject(UAnimMontage::StaticClass()));
    AddV(TEXT("CachedPukeyKissMontage"),    FK2Emitter::PinObject(UAnimMontage::StaticClass()));
    AddV(TEXT("SitPoseApplyCount"),         IntT,    TEXT("0"));
    AddV(TEXT("DrinkingPlayRate"),          FloatT,  TEXT("1.0"));
    AddV(TEXT("CheersPlayRate"),            FloatT,  TEXT("1.0"));
    AddV(TEXT("bLastCheerWasBoth"),         BoolT,   TEXT("false"));
    AddV(TEXT("PendingClassVFXProp"),       NameT,   TEXT("None"));
    AddV(TEXT("RepChoiceGestureId"),        NameT,   TEXT("None"), true, false);
    AddV(TEXT("bTrickAnimLocked"),          BoolT,   TEXT("false"));
    AddV(TEXT("LastUnseatLocation"),        FK2Emitter::PinStruct(TBaseStructure<FVector>::Get()), TEXT("(X=2312.6,Y=-492.0,Z=-625.0)"), true, false);
    AddV(TEXT("FPGesturePaths"),            PathMap);
    AddV(TEXT("TPGesturePaths"),            PathMap);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // 0. Play3PSitPoseLocal(TargetChar, bSitDown) — plays Codex 3P_DGR_Sit_Montage on Idle slot (zero per-tick LoadAsset_Blocking)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("Play3PSitPoseLocal"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("bSitDown"),   BoolT),
        });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val TPMesh = F.ExtGet(Ch, ACharacter::StaticClass(), TEXT("Mesh"));
            F.If(TPMesh.IsValidObj(), [&] {
                F.If(!F.Var(TEXT("CachedSitMontage")).IsValidObj(), [&] {
                    F.Set(TEXT("CachedSitMontage"), F.LoadAsset(F.Var(TEXT("SitMontagePath")), UAnimMontage::StaticClass()));
                });
                F.If(!F.Var(TEXT("CachedPukeyKissMontage")).IsValidObj(), [&] {
                    F.Set(TEXT("CachedPukeyKissMontage"), F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChainBreak_CountertopKiss_Montage.3P_DGR_ChainBreak_CountertopKiss_Montage")), UAnimMontage::StaticClass()));
                });
                FK2Val Anim  = F.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
                FK2Val SitM  = F.Var(TEXT("CachedSitMontage"));
                FK2Val Pk3PM = F.Var(TEXT("CachedPukeyKissMontage"));
                F.IfAnd({ [&] { return Anim.IsValidObj(); }, [&] { return SitM.IsValidObj(); } }, [&] {
                    F.IfElse(F.Param(TEXT("bSitDown")), [&] {
                        FK2Val SitActive = F.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_IsActive"), { SitM });
                        FK2Val PkPlaying = F.Select(Pk3PM.IsValidObj(), BoolT,
                            [&] { return F.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_IsActive"), { Pk3PM }); },
                            [&] { return F.Bool(false); });
                        F.If(!F.BoolOr(SitActive, PkPlaying), [&] {
                            F.ExtSet(TPMesh, USkinnedMeshComponent::StaticClass(), TEXT("VisibilityBasedAnimTickOption"),
                                F.Enum(StaticEnum<EVisibilityBasedAnimTickOption>(),
                                       static_cast<int64>(EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)));
                            F.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), {
                                FK2Arg::Named(TEXT("MontageToPlay"),    SitM),
                                FK2Arg::Named(TEXT("InPlayRate"),       F.Float(1.0f)),
                                FK2Arg::Named(TEXT("bStopAllMontages"), F.Bool(false)),
                            });
                            F.Set(TEXT("SitPoseApplyCount"), F.Var(TEXT("SitPoseApplyCount")) + 1);
                        });
                    }, [&] {
                        F.ExtSet(TPMesh, USkinnedMeshComponent::StaticClass(), TEXT("VisibilityBasedAnimTickOption"),
                            F.Enum(StaticEnum<EVisibilityBasedAnimTickOption>(),
                                   static_cast<int64>(EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered)));
                        F.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), {
                            FK2Arg::Named(TEXT("InBlendOutTime"), F.Float(0.22f)),
                            FK2Arg::Named(TEXT("Montage"),        SitM),
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 0b. ResolveClassGesture(BaseGesture, TargetChar) & GetBreakthroughStrikeDelay(TargetChar)
    EmitSeatControllerClassHelpers(BP, Diag);

    // Forward stub for PlayGestureMontagesLocal (called from OnRep_SeatedCharacter)
    FK2Builder::BeginFunction(BP, TEXT("PlayGestureMontagesLocal"), Diag, { FK2ParamSpec::In(TEXT("GestureId"), NameT) }).End();

    // 1. OnRep_SeatedCharacter
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("SeatedCharacter"), Diag);
        FK2Val Ch     = R.Var(TEXT("SeatedCharacter"));
        R.Local(TEXT("L_PrevCh"), R.Var(TEXT("LastSeatedCharacter")));
        FK2Val PrevCh = R.Var(TEXT("L_PrevCh"));
        R.If(R.BoolAnd(PrevCh.IsValidObj(), PrevCh != Ch), [&] {
            R.Set(TEXT("bTrickAnimLocked"), false);
            EmitSeatMovementLock(R, PrevCh, false);
            EmitStopCharMontages(R, PrevCh, 0.15f, false);
            R.SelfCall(TEXT("Play3PSitPoseLocal"), { FK2Arg::Named(TEXT("TargetChar"), PrevCh), FK2Arg::Named(TEXT("bSitDown"), R.Bool(false)) });
            for (const TCHAR* TN : { TEXT("TriggerLocalFastDrinkStep"), TEXT("HideShotGlassAfterDrink"), TEXT("HideTrickPropAfterAnim"),
                                     TEXT("TriggerClassTrickVFXStart"), TEXT("TriggerClassTrickVFXStop"), TEXT("TriggerScoutCatchGlass") }) { K2Ops::ClearSelfTimer(R, TN); }
        });
        R.Set(TEXT("LastSeatedCharacter"), Ch);
        R.If(Ch.IsValidObj(), [&] {
            EmitSeatMovementLock(R, Ch, true);
            R.SelfCall(TEXT("Play3PSitPoseLocal"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("bSitDown"), R.Bool(true)) });
            R.If(R.Var(TEXT("RepChoiceGestureId")) != R.Name(NAME_None), [&] {
                R.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), R.Var(TEXT("RepChoiceGestureId"))) });
            });
        });
        FK2Val PC = R.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { R.Int(0) });
        R.If(PC.IsValidObj(), [&] {
            FK2Val LocalPawn = R.CallOn(PC, AController::StaticClass(), TEXT("K2_GetPawn"));
            FK2Val IsLocal = R.BoolAnd(Ch.IsValidObj(), LocalPawn == Ch);
            R.IfElse(IsLocal, [&] {
                // Snap client AutonomousProxy pawn locally to exact seat transform (OnRep_ReplicatedMovement is skipped for AutonomousProxy!)
                R.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), R.Var(TEXT("SeatLocation"))),
                    FK2Arg::Named(TEXT("NewRotation"), R.Var(TEXT("SeatRotation"))),
                    FK2Arg::Named(TEXT("bSweep"),      R.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   R.Bool(true)),
                });
                R.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("SetCameraMode"), {
                    FK2Arg::Named(TEXT("NewCameraMode"), R.Enum(StaticEnum<ECharacterCameraMode>(), static_cast<int64>(ECharacterCameraMode::FirstPerson))),
                });
                R.CallOn(PC, AController::StaticClass(), TEXT("SetControlRotation"), {
                    FK2Arg::Named(TEXT("NewRotation"), R.Var(TEXT("BaseControlRotation"))),
                });
                R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreLookInput"));
                R.CallOn(PC, AController::StaticClass(), TEXT("SetIgnoreLookInput"), { FK2Arg::Named(TEXT("bNewLookInput"), R.Bool(true)) });
                R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"));
                R.CallOn(PC, AController::StaticClass(), TEXT("SetIgnoreMoveInput"), { FK2Arg::Named(TEXT("bNewMoveInput"), R.Bool(true)) });
                R.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), R.Bool(true));
                R.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), {
                    FK2Arg::Named(TEXT("PlayerController"),         PC),
                    FK2Arg::Named(TEXT("bHideCursorDuringCapture"), R.Bool(false)),
                });
                R.Set(TEXT("bLocalInputLocked"), true);
            }, [&] {
                R.If(R.Var(TEXT("bLocalInputLocked")), [&] {
                    R.If(R.BoolAnd(PrevCh.IsValidObj(), LocalPawn == PrevCh), [&] {
                        R.CallOn(PrevCh, AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                            FK2Arg::Named(TEXT("NewLocation"), R.Var(TEXT("LastUnseatLocation"))),
                            FK2Arg::Named(TEXT("bSweep"),      R.Bool(false)),
                            FK2Arg::Named(TEXT("bTeleport"),   R.Bool(true)),
                        });
                    });
                    R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreLookInput"));
                    R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"));
                    R.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), R.Bool(false));
                    R.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), {
                        FK2Arg::Named(TEXT("PlayerController"), PC),
                    });
                    R.Set(TEXT("bLocalInputLocked"), false);
                });
            });
        });
        R.End();
    }

    // 2. PlayGestureMontagesLocal, RestorePhase3HandAfterTrick, PlayDwarfGestureLocal
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayGestureMontagesLocal"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), NameT),
        });
        FK2Val Ch = F.Var(TEXT("SeatedCharacter"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val Gest  = F.Param(TEXT("GestureId"));
            FK2Val IsDrk = F.BoolOr(Gest == F.Name(TEXT("Drinking")), Gest == F.Name(TEXT("Drinking_Both")));
            FK2Val IsFastChoice = F.BoolOr(
                F.BoolOr(Gest == F.Name(TEXT("ChoiceYes_R")), Gest == F.Name(TEXT("ChoiceYes_RightOnly"))),
                F.BoolOr(Gest == F.Name(TEXT("ChoiceNo_L")),  Gest == F.Name(TEXT("ChoiceNo_Loop_L"))));
            FK2Val Rate  = K2Ops::SelectFloat(F, IsDrk, F.Var(TEXT("DrinkingPlayRate")),
                K2Ops::SelectFloat(F, IsFastChoice, F.Float(1.55f), F.Float(1.0f)));
            F.IfAnd({ [&] { return IsDrk; }, [&] { return F.Var(TEXT("ShotGlassItem")).IsValidObj(); } }, [&] {
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("PlayDrinkLiquidAnim"), {
                    FK2Arg::Named(TEXT("PlayRate"), F.Float(1.35f)),
                });
            });
            PlayPairedMontagesOnChar(F, Ch, Gest, Rate, true);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RestorePhase3HandAfterTrick"), Diag);
        F.IfAnd({
            [&] { return F.Var(TEXT("SeatedCharacter")).IsValidObj(); },
            [&] { return F.Var(TEXT("ShotGlassItem")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, [&](const FK2Val& SG) {
                F.If(F.ExtGet(SG, ShotGlassClass, TEXT("FanBattlePhase")) == 3, [&] {
                    F.IfElse(F.ExtGet(SG, ShotGlassClass, TEXT("FanHandCount")) > 0, [&] {
                        F.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("LeftHand_Cards"))) });
                    }, [&] {
                        F.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("ChoiceIdle_RightOnly"))) });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayDwarfGestureLocal"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("GestureId"),  NameT),
        });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.IfElse(F.Param(TEXT("GestureId")) == F.Name(NAME_None), [&] {
                F.IfElse(F.BoolAnd(F.Var(TEXT("bIsSeated")), Ch == F.Var(TEXT("SeatedCharacter"))), [&] {
                    EmitStopCharMontages(F, Ch, 0.20f, true);
                }, [&] {
                    EmitStopCharMontages(F, Ch, 0.20f, false);
                });
            }, [&] {
                FK2Val GId = F.Param(TEXT("GestureId"));
                FK2Val IsFast = F.BoolOr(GId == F.Name(TEXT("ChoiceNo_L")), GId == F.Name(TEXT("ChoiceYes_R")));
                PlayPairedMontagesOnChar(F, Ch, GId, K2Ops::SelectFloat(F, IsFast, F.Float(1.55f), F.Float(1.0f)), false);
            });
        });
        F.End();
    }

    // 3. ClearConflictingDrinkEffectsAndMug, DisplaceBystandersFromSeat, SeatPlayerAtCounter, UnseatCurrentPlayer
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearConflictingDrinkEffectsAndMug"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
        });
        FK2Val Ch  = F.Param(TEXT("TargetChar"));
        FK2Val DEs = F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), {
            FK2Arg::Named(TEXT("ComponentClass"), F.Cls(UDrinkEffectComponent::StaticClass())),
        });
        F.ForEach(DEs, [&](const FK2Val&, const FK2Val& Comp) {
            F.TryCast(Comp, UDrinkEffectComponent::StaticClass(), [&](const FK2Val& DE) {
                F.CallOn(DE, UDrinkEffectComponent::StaticClass(), TEXT("StopEffect"));
                F.CallOn(DE, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), { FK2Arg::Named(TEXT("Object"), Ch) });
                F.Set(TEXT("ClearedDrinkEffectCount"), F.Var(TEXT("ClearedDrinkEffectCount")) + 1);
            });
        });
        F.CallOn(Ch, AActor::StaticClass(), TEXT("SetActorScale3D"), {
            FK2Arg::Named(TEXT("NewScale3D"), K2Ops::MakeVector(F, 1.0f, 1.0f, 1.0f)),
        });
        F.TryCast(F.CallOn(Ch, APawn::StaticClass(), TEXT("GetController")), PCSpaceRigClass, [&](const FK2Val& PC) {
            F.CallOn(PC, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"));
        });
        FK2Val Inv = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("InventoryComponent"));
        F.If(Inv.IsValidObj(), [&] {
            F.TryCast(F.CallOn(Inv, UInventoryComponent::StaticClass(), TEXT("GetEquippedItem")), ADrinkableItem::StaticClass(), [&](const FK2Val& Mug) {
                F.CallOn(Inv, UInventoryBase::StaticClass(), TEXT("EquipNull"));
                F.CallOn(Mug, AActor::StaticClass(), TEXT("K2_DestroyActor"));
                F.Set(TEXT("ClearedMugCount"), F.Var(TEXT("ClearedMugCount")) + 1);
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DisplaceBystandersFromSeat"), Diag, {
            FK2ParamSpec::In(TEXT("SeatedChar"), CharT),
        });
        F.ForEach(K2Ops::GetAllActorsOfClass(F, APlayerCharacter::StaticClass()), [&](const FK2Val&, const FK2Val& Other) {
            F.If(Other != F.Param(TEXT("SeatedChar")), [&] {
                FK2Val Diff = F.CallOn(Other, AActor::StaticClass(), TEXT("K2_GetActorLocation")) - F.Var(TEXT("SeatLocation"));
                FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VSize"), { Diff });
                F.If(Dist < 70.0f, [&] {
                    F.CallOn(Other, AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                        FK2Arg::Named(TEXT("NewLocation"), F.Var(TEXT("BystanderDisplaceLocation"))),
                        FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                        FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                    });
                    F.Set(TEXT("DisplacedBystanderCount"), F.Var(TEXT("DisplacedBystanderCount")) + 1);
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SeatPlayerAtCounter"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
        }, &BoolT, TEXT("bSuccess"));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(!Ch.IsValidObj(), [&] { F.Return(F.Bool(false)); });
        FK2Val CurS = F.Var(TEXT("SeatedCharacter"));
        F.If(F.BoolAnd(CurS.IsValidObj(), CurS != Ch), [&] { F.Return(F.Bool(false)); });

        F.SelfCall(TEXT("ClearConflictingDrinkEffectsAndMug"), { FK2Arg::Named(TEXT("TargetChar"), Ch) });
        F.SelfCall(TEXT("DisplaceBystandersFromSeat"),         { FK2Arg::Named(TEXT("SeatedChar"), Ch) });
        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), { FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::NoMovement))) });
        EmitSeatMovementLock(F, Ch, true);
        F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), {
            FK2Arg::Named(TEXT("NewLocation"), F.Var(TEXT("SeatLocation"))), FK2Arg::Named(TEXT("NewRotation"), F.Var(TEXT("SeatRotation"))),
            FK2Arg::Named(TEXT("bSweep"), F.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
        });
        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("SetCameraMode"), { FK2Arg::Named(TEXT("NewCameraMode"), F.Enum(StaticEnum<ECharacterCameraMode>(), static_cast<int64>(ECharacterCameraMode::FirstPerson))) });
        F.Set(TEXT("SeatedCharacter"),   Ch);
        F.Set(TEXT("SeatedPlayerState"), F.ExtGet(Ch, APawn::StaticClass(), TEXT("PlayerState")));
        F.Set(TEXT("bIsSeated"),         true);
        F.Set(TEXT("SeatCount"),         F.Var(TEXT("SeatCount")) + 1);
        F.SelfCall(TEXT("Play3PSitPoseLocal"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("bSitDown"), F.Bool(true)) });

        F.If(F.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("AttachToCharacter"), {
                FK2Arg::Named(TEXT("TargetChar"), Ch),
                FK2Arg::Named(TEXT("bVisible"),   F.Bool(false)),
            });
        });
        F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), IntoxClass, [&](const FK2Val& IC) {
            F.CallOn(IC, IntoxClass, TEXT("SetDGRCounterMode"), { FK2Arg::Named(TEXT("bInAtCounter"), F.Bool(true)) });
        });
        F.TryCast(K2Ops::GetActorOfClass(F, GMClass), GMClass, [&](const FK2Val& GMC) {
            F.CallOn(GMC, GMClass, TEXT("OnPlayerSeatedAtCounter"), { FK2Arg::Named(TEXT("SeatedChar"), Ch) });
        });
        F.Return(F.Bool(true));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UnseatCurrentPlayer"), Diag);
        for (const TCHAR* TN : { TEXT("TriggerLocalFastDrinkStep"), TEXT("HideShotGlassAfterDrink"), TEXT("HideTrickPropAfterAnim"),
                                 TEXT("TriggerClassTrickVFXStart"), TEXT("TriggerClassTrickVFXStop"), TEXT("TriggerScoutCatchGlass") }) {
            K2Ops::ClearSelfTimer(F, TN);
        }
        FK2Val Ch = F.Var(TEXT("SeatedCharacter"));
        F.If(Ch.IsValidObj(), [&] {
            F.If(F.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("TriggerClassTrickVFX"), { FK2Arg::Named(TEXT("PropId"), F.Name(NAME_None)), FK2Arg::Named(TEXT("bActive"), F.Bool(false)) });
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("StopScoutGlassFlight"));
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("AttachToCharacter"), { FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())), FK2Arg::Named(TEXT("bVisible"), F.Bool(false)) });
            });
            EmitStopCharMontages(F, Ch, 0.15f);
            F.Set(TEXT("LastUnseatLocation"), K2Ops::MakeVector(F, 2312.6f, -492.0f, -625.0f));
            F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocation"), { FK2Arg::Named(TEXT("NewLocation"), F.Var(TEXT("LastUnseatLocation"))), FK2Arg::Named(TEXT("bSweep"), F.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)) });
            F.CallOn(Ch, AActor::StaticClass(), TEXT("SetActorScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), K2Ops::MakeVector(F, 1.0f, 1.0f, 1.0f)) });
            F.TryCast(F.CallOn(Ch, APawn::StaticClass(), TEXT("GetController")), PCSpaceRigClass, [&](const FK2Val& PC) {
                F.CallOn(PC, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"));
            });
            F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::Walking))),
            });
            EmitSeatMovementLock(F, Ch, false);
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), IntoxClass, [&](const FK2Val& IC) {
                F.CallOn(IC, IntoxClass, TEXT("SetDGRCounterMode"), { FK2Arg::Named(TEXT("bInAtCounter"), F.Bool(false)) });
            });
        });
        F.Set(TEXT("SeatedCharacter"),   F.NullObj(APlayerCharacter::StaticClass()));
        F.Set(TEXT("SeatedPlayerState"), F.NullObj(APlayerState::StaticClass()));
        F.Set(TEXT("RepChoiceGestureId"), F.Name(NAME_None));
        F.Set(TEXT("bIsSeated"),         false);
        F.Set(TEXT("bShotGlassHeld"),    false);
        F.Set(TEXT("bTrickAnimLocked"),  false);
        F.End();
    }

    // 4. EventGraph: BeginPlay, Tick, Multicasts, Timers
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.IfElse(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            E.Set(TEXT("ShotGlassItem"), E.SpawnActor(ShotGlassClass, K2Ops::MakeTransform(E, FVector(2312.6f, -603.0f, -625.0f))));
        }, [&] {
            E.SelfCall(TEXT("OnRep_SeatedCharacter"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        E.IfAnd({ [&] { return E.Var(TEXT("bIsSeated")); }, [&] { return E.Var(TEXT("SeatedCharacter")).IsValidObj(); } }, [&] {
            EmitSeatTickCorrection(E);
            // Keep 3P seated montage & AlwaysTickPose active in solo and multiplayer even if DRG resets tick option
            E.SelfCall(TEXT("Play3PSitPoseLocal"), {
                FK2Arg::Named(TEXT("TargetChar"), E.Var(TEXT("SeatedCharacter"))),
                FK2Arg::Named(TEXT("bSitDown"),   E.Bool(true)),
            });
            FK2Val PC = E.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { E.Int(0) });
            E.IfAnd({
                [&] { return PC.IsValidObj(); },
                [&] { return E.CallOn(PC, AController::StaticClass(), TEXT("K2_GetPawn")) == E.Var(TEXT("SeatedCharacter")); },
            }, [&] {
                E.CallOn(PC, AController::StaticClass(), TEXT("SetControlRotation"), {
                    FK2Arg::Named(TEXT("NewRotation"), E.Var(TEXT("BaseControlRotation"))),
                });
                E.If(!E.ExtGet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor")), [&] {
                    E.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), E.Bool(true));
                    E.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), {
                        FK2Arg::Named(TEXT("PlayerController"),         PC),
                        FK2Arg::Named(TEXT("bHideCursorDuringCapture"), E.Bool(false)),
                    });
                    E.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreLookInput"));
                    E.CallOn(PC, AController::StaticClass(), TEXT("SetIgnoreLookInput"), { FK2Arg::Named(TEXT("bNewLookInput"), E.Bool(true)) });
                });
            });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_PlayDwarfGesture"), Diag,
            { FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("GestureId"), NameT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        E.SelfCall(TEXT("PlayDwarfGestureLocal"), {
            FK2Arg::Named(TEXT("TargetChar"), E.Param(TEXT("TargetChar"))),
            FK2Arg::Named(TEXT("GestureId"),  E.Param(TEXT("GestureId"))),
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_PlayDGRGesture"), Diag,
            { FK2ParamSpec::In(TEXT("GestureId"), NameT), FK2ParamSpec::In(TEXT("bShowShotGlass"), BoolT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        FK2Val Ch = E.Var(TEXT("SeatedCharacter"));
        E.Set(TEXT("RepChoiceGestureId"), E.Name(NAME_None));
        K2Ops::ClearSelfTimer(E, TEXT("HideTrickPropAfterAnim"));
        E.If(Ch.IsValidObj(), [&] {
            FK2Val Gest    = E.Param(TEXT("GestureId"));
            FK2Val EffGest;
            E.SelfCall(TEXT("ResolveClassGesture"), {
                FK2Arg::Named(TEXT("BaseGesture"), Gest),
                FK2Arg::Named(TEXT("TargetChar"),  Ch),
                FK2Arg::Out(EffGest, TEXT("EffectiveGesture")),
            });
            FK2Val IsScout = E.BoolOr(E.BoolOr(EffGest == E.Name(TEXT("Class_Scout")),   EffGest == E.Name(TEXT("Class_Scout_L"))),
                                      E.BoolOr(EffGest == E.Name(TEXT("Class_Scout_C")), EffGest == E.Name(TEXT("Class_Scout_R"))));
            FK2Val ShowG   = E.Param(TEXT("bShowShotGlass"));
            FK2Val IsHL    = (Gest == E.Name(TEXT("HoldShot_L")));
            FK2Val IsHB    = (Gest == E.Name(TEXT("HoldShot_Both")));
            FK2Val IsCB    = (Gest == E.Name(TEXT("Cheers_Both")));
            FK2Val IsDB    = (Gest == E.Name(TEXT("Drinking_Both")));
            FK2Val AnyBoth = E.BoolOr(E.BoolOr(IsHB, IsCB), IsDB);
            FK2Val ShowL   = E.BoolAnd(!IsScout, E.BoolOr(IsHL, AnyBoth));
            FK2Val ShowR   = E.BoolAnd(!IsScout, E.BoolOr(E.BoolAnd(ShowG, !IsHL), AnyBoth));

            E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), {
                    FK2Arg::Named(TEXT("bRightVisible"), ShowR),
                    FK2Arg::Named(TEXT("bLeftVisible"),  ShowL),
                });
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), {
                    FK2Arg::Named(TEXT("PropId"), EffGest),
                });
            });
            E.Set(TEXT("bShotGlassHeld"),        E.BoolOr(ShowR, ShowL));
            E.Set(TEXT("LastPlayedGestureName"), K2Ops::NameToString(E, EffGest));
            E.Set(TEXT("GesturePlayCount"),      E.Var(TEXT("GesturePlayCount")) + 1);
            E.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), EffGest) });

            K2Ops::ClearSelfTimer(E, TEXT("TriggerClassTrickVFXStart"));
            K2Ops::ClearSelfTimer(E, TEXT("TriggerClassTrickVFXStop"));
            K2Ops::ClearSelfTimer(E, TEXT("TriggerScoutCatchGlass"));
            E.If(EffGest == E.Name(TEXT("Class_Driller")), [&] {
                E.Set(TEXT("PendingClassVFXProp"), EffGest);
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStart"), E.Float(0.85f));
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStop"),  E.Float(1.65f));
            });
            E.If(EffGest == E.Name(TEXT("Class_Gunner")), [&] {
                E.Set(TEXT("PendingClassVFXProp"), EffGest);
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStart"), E.Float(1.80f));
            });
            E.If(EffGest == E.Name(TEXT("ResetShot")), [&] {
                E.Set(TEXT("PendingClassVFXProp"), EffGest);
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStart"), E.Float(1.76f));
            });
            E.If(IsScout, [&] {
                E.Set(TEXT("PendingClassVFXProp"), EffGest);
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStart"), E.Float(0.33f));
                K2Ops::SetSelfTimer(E, TEXT("TriggerClassTrickVFXStop"),  E.Float(0.71f));
                K2Ops::SetSelfTimer(E, TEXT("TriggerScoutCatchGlass"),    E.Float(0.76f));
                K2Ops::SetSelfTimer(E, TEXT("HideShotGlassAfterDrink"),   E.Float(1.87f));
            });

            FK2Val IsEng = E.BoolOr(E.BoolOr(EffGest == E.Name(TEXT("Class_Engineer")), EffGest == E.Name(TEXT("Class_Engineer_L"))),
                                    E.BoolOr(EffGest == E.Name(TEXT("Class_Engineer_C")), EffGest == E.Name(TEXT("Class_Engineer_R"))));
            FK2Val PropT = K2Ops::SelectFloat(E, Gest == E.Name(TEXT("PukeyKiss")),       E.Float(12.30f),
                K2Ops::SelectFloat(E, EffGest == E.Name(TEXT("Class_Gunner")),            E.Float(2.40f),
                K2Ops::SelectFloat(E, IsEng,                                              E.Float(2.80f),
                K2Ops::SelectFloat(E, IsScout,                                            E.Float(1.87f),
                K2Ops::SelectFloat(E, EffGest == E.Name(TEXT("Class_Driller")),           E.Float(2.20f),
                K2Ops::SelectFloat(E, Gest == E.Name(TEXT("CoinFlip")),                   E.Float(0.75f),
                K2Ops::SelectFloat(E, Gest == E.Name(TEXT("ResetShot")),                  E.Float(2.10f), E.Float(1.95f))))))));
            E.Set(TEXT("bTrickAnimLocked"), true);
            K2Ops::SetSelfTimer(E, TEXT("HideTrickPropAfterAnim"), PropT);

            FK2Val IsAnyCheers = E.BoolOr(E.BoolOr(Gest == E.Name(TEXT("Cheers")), Gest == E.Name(TEXT("Cheers_0"))),
                                          E.BoolOr(Gest == E.Name(TEXT("Cheers_1")), Gest == E.Name(TEXT("Cheers_2"))));
            FK2Val ChainDrk = E.BoolAnd(!IsScout, E.BoolAnd(E.BoolOr(IsAnyCheers, IsCB), ShowG));
            E.If(ChainDrk, [&] {
                E.Set(TEXT("bLastCheerWasBoth"), IsCB);
                E.If(E.CallOn(Ch, APawn::StaticClass(), TEXT("IsLocallyControlled")), [&] {
                    FK2Val Comm = E.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"));
                    E.If(Comm.IsValidObj(), [&] {
                        E.CallOn(Comm, UCommunicationComponent::StaticClass(), TEXT("Shout"), {
                            FK2Arg::Named(TEXT("NewShout"), E.Enum(StaticEnum<EShoutType>(), static_cast<int64>(EShoutType::Drink))),
                        });
                    });
                });
                K2Ops::SetSelfTimer(E, TEXT("TriggerLocalFastDrinkStep"), E.Float(1.00f));
            });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("TriggerLocalFastDrinkStep"), Diag);
        E.If(E.Var(TEXT("bIsSeated")), [&] {
            FK2Val DrkNm = K2Ops::StringToName(E, K2Ops::SelectString(E, E.Var(TEXT("bLastCheerWasBoth")), E.Str(TEXT("Drinking_Both")), E.Str(TEXT("Drinking"))));
            E.Set(TEXT("LastPlayedGestureName"), K2Ops::NameToString(E, DrkNm));
            E.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), DrkNm) });
            K2Ops::SetSelfTimer(E, TEXT("HideShotGlassAfterDrink"), E.Float(1.47f));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("TriggerScoutCatchGlass"), Diag);
        E.IfAnd({ [&] { return E.Var(TEXT("bIsSeated")); }, [&] { return E.Var(TEXT("ShotGlassItem")).IsValidObj(); } }, [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("StopScoutGlassFlight"));
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), {
                FK2Arg::Named(TEXT("bRightVisible"), E.Bool(false)),
                FK2Arg::Named(TEXT("bLeftVisible"),  E.Bool(true)),
            });
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("PlayDrinkLiquidAnim"), {
                FK2Arg::Named(TEXT("PlayRate"), E.Float(1.35f)),
            });
            E.Set(TEXT("bShotGlassHeld"), true);
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HideShotGlassAfterDrink"), Diag);
        E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), { FK2Arg::Named(TEXT("bRightVisible"), E.Bool(false)), FK2Arg::Named(TEXT("bLeftVisible"), E.Bool(false)) });
        });
        E.Set(TEXT("bShotGlassHeld"), false);
        E.End();
    }
    for (int32 bOn = 1; bOn >= 0; --bOn) {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, bOn ? TEXT("TriggerClassTrickVFXStart") : TEXT("TriggerClassTrickVFXStop"), Diag);
        E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("TriggerClassTrickVFX"), { FK2Arg::Named(TEXT("PropId"), E.Var(TEXT("PendingClassVFXProp"))), FK2Arg::Named(TEXT("bActive"), E.Bool(bOn != 0)) });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HideTrickPropAfterAnim"), Diag);
        E.Set(TEXT("bTrickAnimLocked"), false);
        E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), { FK2Arg::Named(TEXT("PropId"), E.Name(NAME_None)) });
            E.SelfCall(TEXT("RestorePhase3HandAfterTrick"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_SetChoiceHandState"), Diag,
            { FK2ParamSpec::In(TEXT("ChoiceGestureId"), NameT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        FK2Val Ch = E.Var(TEXT("SeatedCharacter"));
        FK2Val CG = E.Param(TEXT("ChoiceGestureId"));
        E.Set(TEXT("RepChoiceGestureId"), CG);
        FK2Val IsAccept = E.BoolOr(CG == E.Name(TEXT("ChoiceYes_R")), CG == E.Name(TEXT("ChoiceYes_RightOnly")));
        E.If(E.BoolAnd(Ch.IsValidObj(), E.BoolOr(!E.Var(TEXT("bTrickAnimLocked")), IsAccept)), [&] {
            E.Set(TEXT("bTrickAnimLocked"), false);
            for (const TCHAR* TN : { TEXT("HideTrickPropAfterAnim"), TEXT("TriggerClassTrickVFXStart"), TEXT("TriggerClassTrickVFXStop"),
                                     TEXT("TriggerScoutCatchGlass"), TEXT("TriggerLocalFastDrinkStep"), TEXT("HideShotGlassAfterDrink") }) { K2Ops::ClearSelfTimer(E, TN); }
            E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("StopScoutGlassFlight"));
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("TriggerClassTrickVFX"), { FK2Arg::Named(TEXT("PropId"), E.Name(NAME_None)), FK2Arg::Named(TEXT("bActive"), E.Bool(false)) });
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), { FK2Arg::Named(TEXT("bRightVisible"), E.Bool(false)), FK2Arg::Named(TEXT("bLeftVisible"), E.Bool(false)) });
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), { FK2Arg::Named(TEXT("PropId"), E.Name(NAME_None)) });
            });
            E.IfElse(CG == E.Name(NAME_None), [&] {
                EmitStopCharMontages(E, Ch, 0.20f, true);
            }, [&] {
                E.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), CG) });
            });
        });
        E.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // Unified 29-row 1P/3P gesture montage table populated onto CDO
    struct FGestureSpec { const TCHAR* Key; const TCHAR* Stem; const TCHAR* TPOverrideStem; };
    static const FGestureSpec Gestures[] = {
        { TEXT("HoldShot"),              TEXT("HoldShot"),               nullptr },
        { TEXT("HoldShot_L"),            TEXT("HoldShot_L"),             nullptr },
        { TEXT("HoldShot_Both"),         TEXT("HoldShot_Both"),          nullptr },
        { TEXT("Cheers"),                TEXT("Cheer"),                  nullptr },
        { TEXT("Cheers_Both"),           TEXT("Cheer_Both"),             nullptr },
        { TEXT("Drinking"),              TEXT("Drink"),                  nullptr },
        { TEXT("Drinking_Both"),         TEXT("Drink_Both"),             nullptr },
        { TEXT("Check"),                 TEXT("Trick_Check"),            nullptr },
        { TEXT("TwoHand"),               TEXT("Trick_TwoHand"),          nullptr },
        { TEXT("CoolOff"),               TEXT("Trick_CoolOff"),          nullptr },
        { TEXT("Blessing"),              TEXT("Trick_DemonBlessing"),    nullptr },
        { TEXT("Bell"),                  TEXT("Trick_MadnessBell"),      nullptr },
        { TEXT("Breakthrough"),          TEXT("Trick_Breakthrough"),     nullptr },
        { TEXT("Doping"),                TEXT("Trick_Doping"),           nullptr },
        { TEXT("CoinFlip"),              TEXT("Trick_HeavenHell"),       nullptr },
        { TEXT("PukeyKiss"),             TEXT("Trick_PukeyKiss"),        TEXT("ChainBreak_CountertopKiss") },
        { TEXT("ResetShot"),             TEXT("Trick_ResetShot"),        nullptr },
        { TEXT("PraySoul"),              TEXT("PraySoul"),               nullptr },
        { TEXT("DismissiveWave"),        TEXT("DismissiveWave_R"),       nullptr },
        { TEXT("ChoiceEnter"),           TEXT("ChoiceEnter"),            nullptr },
        { TEXT("ChoiceIdle_Both"),       TEXT("ChoiceIdle_Both"),        nullptr },
        { TEXT("ChoiceHover_L"),         TEXT("ChoiceHover_L"),          nullptr },
        { TEXT("ChoiceHover_R"),         TEXT("ChoiceHover_R"),          nullptr },
        { TEXT("ChoiceYes_R"),           TEXT("ChoiceYes_R"),            nullptr },
        { TEXT("ChoiceNo_L"),            TEXT("ChoiceNo_L"),             nullptr },
        { TEXT("ChoiceNo_Loop_L"),       TEXT("ChoiceNo_Loop_L"),        nullptr },
        { TEXT("ChoiceIdle_RightOnly"),  TEXT("ChoiceIdle_RightOnly"),   nullptr },
        { TEXT("ChoiceHover_RightOnly"), TEXT("ChoiceHover_RightOnly"),  nullptr },
        { TEXT("ChoiceYes_RightOnly"),   TEXT("ChoiceYes_RightOnly"),    nullptr },
        { TEXT("LeftHand_Cards"),        TEXT("LeftHand_Cards"),         TEXT("ChoiceIdle_Both") },
        { TEXT("Class_Driller"),         TEXT("Class_Driller"),          nullptr },
        { TEXT("Class_Engineer"),        TEXT("Class_Engineer"),         nullptr },
        { TEXT("Class_Engineer_L"),      TEXT("Class_Engineer_L"),       nullptr },
        { TEXT("Class_Engineer_C"),      TEXT("Class_Engineer_C"),       nullptr },
        { TEXT("Class_Engineer_R"),      TEXT("Class_Engineer_R"),       nullptr },
        { TEXT("Class_Scout"),           TEXT("Class_Scout"),            nullptr },
        { TEXT("Class_Scout_L"),         TEXT("Class_Scout_L"),          TEXT("Class_Scout") },
        { TEXT("Class_Scout_C"),         TEXT("Class_Scout_C"),          TEXT("Class_Scout") },
        { TEXT("Class_Scout_R"),         TEXT("Class_Scout_R"),          TEXT("Class_Scout") },
        { TEXT("Class_Gunner"),          TEXT("Class_Gunner"),           nullptr },
    };

    TMap<FName, FString> FPEntries;
    TMap<FName, FString> TPEntries;
    for (const FGestureSpec& G : Gestures) {
        const TCHAR* TPStem = G.TPOverrideStem ? G.TPOverrideStem : G.Stem;
        FPEntries.Add(FName(G.Key), FString::Printf(TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_%s_Montage.1P_DGR_%s_Montage"), G.Stem, G.Stem));
        TPEntries.Add(FName(G.Key), FString::Printf(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_%s_Montage.3P_DGR_%s_Montage"), TPStem, TPStem));
    }
    if (!Infra::PopulateCDONameStringMap(BP, TEXT("FPGesturePaths"), FPEntries) ||
        !Infra::PopulateCDONameStringMap(BP, TEXT("TPGesturePaths"), TPEntries)) {
        OutErr = TEXT("Failed to populate SeatController gesture maps on CDO");
        return nullptr;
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
