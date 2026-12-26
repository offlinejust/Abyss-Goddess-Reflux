#include "DGRK2SeatAndHands.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildSession5Stubs.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CommunicationComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

namespace {

FK2Val SCVec(FK2Builder& B, float X, float Y, float Z) {
    return B.MakeStruct(TBaseStructure<FVector>::Get(), {
        { TEXT("X"), B.Float(X) }, { TEXT("Y"), B.Float(Y) }, { TEXT("Z"), B.Float(Z) },
    });
}

FK2Val SCRot(FK2Builder& B, float P, float Y, float R) {
    return B.MakeStruct(TBaseStructure<FRotator>::Get(), {
        { TEXT("Pitch"), B.Float(P) }, { TEXT("Yaw"), B.Float(Y) }, { TEXT("Roll"), B.Float(R) },
    });
}

void StopCharMontages(FK2Builder& B, const FK2Val& CharVal, float BlendOut) {
    FK2Val FPMesh = B.CallOn(CharVal, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
    B.If(FPMesh.IsValidObj(), [&] {
        FK2Val FPAnim = B.CallOn(FPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
        B.If(FPAnim.IsValidObj(), [&] {
            B.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { B.Float(BlendOut) });
        });
    });
    FK2Val TPMesh = B.ExtGet(CharVal, ACharacter::StaticClass(), TEXT("Mesh"));
    B.If(TPMesh.IsValidObj(), [&] {
        FK2Val TPAnim = B.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
        B.If(TPAnim.IsValidObj(), [&] {
            B.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { B.Float(BlendOut) });
        });
    });
}

void PlayPairedMontagesOnChar(FK2Builder& B, const FK2Val& CharVal, const FK2Val& GestVal,
                              const FK2Val& PlayRate, bool bRecordLengths) {
    FK2Val FPPath;
    FK2Val HasFP = B.MapTryGet(B.Var(TEXT("FPGesturePaths")), GestVal, FPPath);
    B.If(HasFP, [&] {
        FK2Val FPM    = B.LoadAsset(FPPath, UAnimMontage::StaticClass());
        FK2Val FPMesh = B.CallOn(CharVal, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
        B.IfAnd({ [&] { return FPM.IsValidObj(); }, [&] { return FPMesh.IsValidObj(); } }, [&] {
            FK2Val FPAnim = B.CallOn(FPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
            B.If(FPAnim.IsValidObj(), [&] {
                FK2Val IsPlaying = B.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), { FPM });
                B.If(!IsPlaying, [&] {
                    FK2Val Len = B.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), {
                        FK2Arg::Named(TEXT("MontageToPlay"), FPM),
                        FK2Arg::Named(TEXT("InPlayRate"),    PlayRate),
                    });
                    if (bRecordLengths) B.Set(TEXT("LastFPMontageLength"), Len);
                });
            });
        });
    });

    FK2Val TPPath;
    FK2Val HasTP = B.MapTryGet(B.Var(TEXT("TPGesturePaths")), GestVal, TPPath);
    B.If(HasTP, [&] {
        FK2Val TPM    = B.LoadAsset(TPPath, UAnimMontage::StaticClass());
        FK2Val TPMesh = B.ExtGet(CharVal, ACharacter::StaticClass(), TEXT("Mesh"));
        B.IfAnd({ [&] { return TPM.IsValidObj(); }, [&] { return TPMesh.IsValidObj(); } }, [&] {
            FK2Val TPAnim = B.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
            B.If(TPAnim.IsValidObj(), [&] {
                FK2Val IsPlaying = B.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), { TPM });
                B.If(!IsPlaying, [&] {
                    FK2Val Len = B.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), {
                        FK2Arg::Named(TEXT("MontageToPlay"), TPM),
                        FK2Arg::Named(TEXT("InPlayRate"),    PlayRate),
                    });
                    if (bRecordLengths) B.Set(TEXT("LastTPMontageLength"), Len);
                });
            });
        });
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
    AddV(TEXT("SeatedCharacter"),            CharT,   TEXT(""),                     true, true);
    AddV(TEXT("SeatedPlayerState"),          PST,     TEXT(""),                     true, false);
    AddV(TEXT("ShotGlassItem"),              ShotT,   TEXT(""),                     true, false);
    AddV(TEXT("bIsSeated"),                  BoolT,   TEXT("false"),                true, false);
    AddV(TEXT("bShotGlassHeld"),             BoolT,   TEXT("false"),                true, false);
    AddV(TEXT("bLocalInputLocked"),          BoolT,   TEXT("false"));
    AddV(TEXT("LastPlayedGestureName"),      StrT,    TEXT(""),                     true, false);
    AddV(TEXT("SeatLocation"),               VecT,    TEXT("2312.6,-565.0,-625.0"));
    AddV(TEXT("BystanderDisplaceLocation"),  VecT,    TEXT("2312.6,-475.0,-625.0"));
    AddV(TEXT("SeatRotation"),               RotT,    TEXT("0.0,-90.0,0.0"));
    AddV(TEXT("BaseControlRotation"),        RotT,    TEXT("-8.0,-90.0,0.0"));
    AddV(TEXT("CameraReturnInterpSpeed"),    FloatT,  TEXT("4.0"));
    AddV(TEXT("SeatCount"),                  IntT,    TEXT("0"));
    AddV(TEXT("DisplacedBystanderCount"),    IntT,    TEXT("0"));
    AddV(TEXT("ClearedDrinkEffectCount"),    IntT,    TEXT("0"));
    AddV(TEXT("ClearedMugCount"),            IntT,    TEXT("0"));
    AddV(TEXT("GesturePlayCount"),           IntT,    TEXT("0"));
    AddV(TEXT("LastFPMontageLength"),        FloatT,  TEXT("0.0"));
    AddV(TEXT("LastTPMontageLength"),        FloatT,  TEXT("0.0"));
    AddV(TEXT("DrinkingPlayRate"),           FloatT,  TEXT("1.0"));
    AddV(TEXT("CheersPlayRate"),             FloatT,  TEXT("1.0"));
    AddV(TEXT("bLastCheerWasBoth"),          BoolT,   TEXT("false"));
    AddV(TEXT("FPGesturePaths"),             PathMap);
    AddV(TEXT("TPGesturePaths"),             PathMap);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // 1. OnRep_SeatedCharacter
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("SeatedCharacter"), Diag);
        FK2Val PC = R.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { R.Int(0) });
        R.If(PC.IsValidObj(), [&] {
            FK2Val Ch = R.Var(TEXT("SeatedCharacter"));
            FK2Val IsLocal = R.BoolAnd(Ch.IsValidObj(), R.CallOn(PC, AController::StaticClass(), TEXT("K2_GetPawn")) == Ch);
            R.IfElse(IsLocal, [&] {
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
                R.Set(TEXT("bLocalInputLocked"), R.Bool(true));
            }, [&] {
                R.If(R.Var(TEXT("bLocalInputLocked")), [&] {
                    R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreLookInput"));
                    R.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"));
                    R.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), R.Bool(false));
                    R.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), {
                        FK2Arg::Named(TEXT("PlayerController"), PC),
                    });
                    R.Set(TEXT("bLocalInputLocked"), R.Bool(false));
                });
            });
        });
        R.End();
    }

    // 2. PlayGestureMontagesLocal(GestureId)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayGestureMontagesLocal"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), NameT),
        });
        FK2Val Ch = F.Var(TEXT("SeatedCharacter"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val Gest  = F.Param(TEXT("GestureId"));
            FK2Val IsDrk = F.BoolOr(Gest == F.Name(TEXT("Drinking")), Gest == F.Name(TEXT("Drinking_Both")));
            FK2Val Rate  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), F.Var(TEXT("DrinkingPlayRate"))),
                FK2Arg::Named(TEXT("B"), F.Float(1.0f)),
                FK2Arg::Named(TEXT("bPickA"), IsDrk),
            });
            F.IfAnd({ [&] { return IsDrk; }, [&] { return F.Var(TEXT("ShotGlassItem")).IsValidObj(); } }, [&] {
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("PlayDrinkLiquidAnim"), {
                    FK2Arg::Named(TEXT("PlayRate"), F.Float(1.35f)),
                });
            });
            PlayPairedMontagesOnChar(F, Ch, Gest, Rate, true);
        });
        F.End();
    }

    // 3. RestorePhase3HandAfterTrick()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RestorePhase3HandAfterTrick"), Diag);
        F.IfAnd({
            [&] { return F.Var(TEXT("SeatedCharacter")).IsValidObj(); },
            [&] { return F.Var(TEXT("ShotGlassItem")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, [&](const FK2Val& SG) {
                FK2Val Ph  = F.ExtGet(SG, ShotGlassClass, TEXT("FanBattlePhase"));
                FK2Val Cnt = F.ExtGet(SG, ShotGlassClass, TEXT("FanHandCount"));
                F.If(Ph == F.Int(3), [&] {
                    F.IfElse(Cnt > F.Int(0), [&] {
                        F.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("LeftHand_Cards"))) });
                    }, [&] {
                        F.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("ChoiceIdle_RightOnly"))) });
                    });
                });
            });
        });
        F.End();
    }

    // 4. PlayDwarfGestureLocal(TargetChar, GestureId)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayDwarfGestureLocal"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("GestureId"),  NameT),
        });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.IfElse(F.Param(TEXT("GestureId")) == F.Name(NAME_None), [&] {
                StopCharMontages(F, Ch, 0.20f);
            }, [&] {
                PlayPairedMontagesOnChar(F, Ch, F.Param(TEXT("GestureId")), F.Float(1.0f), false);
            });
        });
        F.End();
    }

    // 5. ClearConflictingDrinkEffectsAndMug(TargetChar)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearConflictingDrinkEffectsAndMug"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
        });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        FK2Val DEs = F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), {
            FK2Arg::Named(TEXT("ComponentClass"), F.Cls(UDrinkEffectComponent::StaticClass())),
        });
        F.ForEach(DEs, [&](const FK2Val&, const FK2Val& Comp) {
            F.TryCast(Comp, UDrinkEffectComponent::StaticClass(), [&](const FK2Val& DE) {
                F.CallOn(DE, UDrinkEffectComponent::StaticClass(), TEXT("StopEffect"));
                F.CallOn(DE, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), { FK2Arg::Named(TEXT("Object"), Ch) });
                F.Set(TEXT("ClearedDrinkEffectCount"), F.Var(TEXT("ClearedDrinkEffectCount")) + F.Int(1));
            });
        });
        F.CallOn(Ch, AActor::StaticClass(), TEXT("SetActorScale3D"), {
            FK2Arg::Named(TEXT("NewScale3D"), SCVec(F, 1.0f, 1.0f, 1.0f)),
        });
        F.TryCast(F.CallOn(Ch, APawn::StaticClass(), TEXT("GetController")), PCSpaceRigClass, [&](const FK2Val& PC) {
            F.CallOn(PC, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"));
        });
        FK2Val Inv = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("InventoryComponent"));
        F.If(Inv.IsValidObj(), [&] {
            F.TryCast(F.CallOn(Inv, UInventoryComponent::StaticClass(), TEXT("GetEquippedItem")), ADrinkableItem::StaticClass(), [&](const FK2Val& Mug) {
                F.CallOn(Inv, UInventoryBase::StaticClass(), TEXT("EquipNull"));
                F.CallOn(Mug, AActor::StaticClass(), TEXT("K2_DestroyActor"));
                F.Set(TEXT("ClearedMugCount"), F.Var(TEXT("ClearedMugCount")) + F.Int(1));
            });
        });
        F.End();
    }

    // 6. DisplaceBystandersFromSeat(SeatedChar)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DisplaceBystandersFromSeat"), Diag, {
            FK2ParamSpec::In(TEXT("SeatedChar"), CharT),
        });
        FK2Val AllP;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(APlayerCharacter::StaticClass())),
            FK2Arg::Out(AllP, TEXT("OutActors")),
        });
        F.ForEach(AllP, [&](const FK2Val&, const FK2Val& Other) {
            F.If(Other != F.Param(TEXT("SeatedChar")), [&] {
                FK2Val Diff = F.CallOn(Other, AActor::StaticClass(), TEXT("K2_GetActorLocation")) - F.Var(TEXT("SeatLocation"));
                FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VSize"), { Diff });
                F.If(Dist < F.Float(70.0f), [&] {
                    F.CallOn(Other, AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                        FK2Arg::Named(TEXT("NewLocation"), F.Var(TEXT("BystanderDisplaceLocation"))),
                        FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                        FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                    });
                    F.Set(TEXT("DisplacedBystanderCount"), F.Var(TEXT("DisplacedBystanderCount")) + F.Int(1));
                });
            });
        });
        F.End();
    }

    // 7. SeatPlayerAtCounter(TargetChar) -> bSuccess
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
        F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), {
            FK2Arg::Named(TEXT("NewLocation"), F.Var(TEXT("SeatLocation"))),
            FK2Arg::Named(TEXT("NewRotation"), F.Var(TEXT("SeatRotation"))),
            FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
            FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
        });
        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
            FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::NoMovement))),
        });
        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("SetCameraMode"), {
            FK2Arg::Named(TEXT("NewCameraMode"), F.Enum(StaticEnum<ECharacterCameraMode>(), static_cast<int64>(ECharacterCameraMode::FirstPerson))),
        });
        F.Set(TEXT("SeatedCharacter"),   Ch);
        F.Set(TEXT("SeatedPlayerState"), F.ExtGet(Ch, APawn::StaticClass(), TEXT("PlayerState")));
        F.Set(TEXT("bIsSeated"),         F.Bool(true));
        F.Set(TEXT("SeatCount"),         F.Var(TEXT("SeatCount")) + F.Int(1));

        F.If(F.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("AttachToCharacter"), {
                FK2Arg::Named(TEXT("TargetChar"), Ch),
                FK2Arg::Named(TEXT("bVisible"),   F.Bool(false)),
            });
        });
        F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), IntoxClass, [&](const FK2Val& IC) {
            F.CallOn(IC, IntoxClass, TEXT("SetDGRCounterMode"), { FK2Arg::Named(TEXT("bInAtCounter"), F.Bool(true)) });
        });
        FK2Val GM = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { FK2Arg::Named(TEXT("ActorClass"), F.Cls(GMClass)) });
        F.TryCast(GM, GMClass, [&](const FK2Val& GMC) {
            F.CallOn(GMC, GMClass, TEXT("OnPlayerSeatedAtCounter"), { FK2Arg::Named(TEXT("SeatedChar"), Ch) });
        });
        F.Return(F.Bool(true));
        F.End();
    }

    // 8. UnseatCurrentPlayer()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UnseatCurrentPlayer"), Diag);
        F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
            FK2Arg::Named(TEXT("Object"), F.Self()), FK2Arg::Named(TEXT("FunctionName"), F.Str(TEXT("TriggerLocalFastDrinkStep"))),
        });
        F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
            FK2Arg::Named(TEXT("Object"), F.Self()), FK2Arg::Named(TEXT("FunctionName"), F.Str(TEXT("HideShotGlassAfterDrink"))),
        });
        FK2Val Ch = F.Var(TEXT("SeatedCharacter"));
        F.If(Ch.IsValidObj(), [&] {
            F.If(F.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("AttachToCharacter"), {
                    FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())),
                    FK2Arg::Named(TEXT("bVisible"),   F.Bool(false)),
                });
            });
            StopCharMontages(F, Ch, 0.15f);
            F.CallOn(Ch, AActor::StaticClass(), TEXT("SetActorScale3D"), {
                FK2Arg::Named(TEXT("NewScale3D"), SCVec(F, 1.0f, 1.0f, 1.0f)),
            });
            F.TryCast(F.CallOn(Ch, APawn::StaticClass(), TEXT("GetController")), PCSpaceRigClass, [&](const FK2Val& PC) {
                F.CallOn(PC, PCSpaceRigClass, TEXT("Reset Player Scale On Clients"));
            });
            F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::Walking))),
            });
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), IntoxClass, [&](const FK2Val& IC) {
                F.CallOn(IC, IntoxClass, TEXT("SetDGRCounterMode"), { FK2Arg::Named(TEXT("bInAtCounter"), F.Bool(false)) });
            });
            F.Set(TEXT("SeatedCharacter"),   F.NullObj(APlayerCharacter::StaticClass()));
            F.Set(TEXT("SeatedPlayerState"), F.NullObj(APlayerState::StaticClass()));
            F.Set(TEXT("bIsSeated"),         F.Bool(false));
            F.Set(TEXT("bShotGlassHeld"),    F.Bool(false));
        });
        F.End();
    }

    // 9. EventGraph: BeginPlay, Tick, Multicast_PlayDwarfGesture, Multicast_PlayDGRGesture, Timers, Multicast_SetChoiceHandState
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.IfElse(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val Xf = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), {
                FK2Arg::Named(TEXT("Location"), SCVec(E, 2312.6f, -565.0f, -625.0f)),
                FK2Arg::Named(TEXT("Rotation"), SCRot(E, 0.0f, 0.0f, 0.0f)),
                FK2Arg::Named(TEXT("Scale"),    SCVec(E, 1.0f, 1.0f, 1.0f)),
            });
            E.Set(TEXT("ShotGlassItem"), E.SpawnActor(ShotGlassClass, Xf));
        }, [&] {
            E.SelfCall(TEXT("OnRep_SeatedCharacter"));
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        E.IfAnd({ [&] { return E.Var(TEXT("bIsSeated")); }, [&] { return E.Var(TEXT("SeatedCharacter")).IsValidObj(); } }, [&] {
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
        E.If(Ch.IsValidObj(), [&] {
            FK2Val Gest    = E.Param(TEXT("GestureId"));
            FK2Val ShowG   = E.Param(TEXT("bShowShotGlass"));
            FK2Val IsHL    = (Gest == E.Name(TEXT("HoldShot_L")));
            FK2Val IsHB    = (Gest == E.Name(TEXT("HoldShot_Both")));
            FK2Val IsCB    = (Gest == E.Name(TEXT("Cheers_Both")));
            FK2Val IsDB    = (Gest == E.Name(TEXT("Drinking_Both")));
            FK2Val AnyBoth = E.BoolOr(E.BoolOr(IsHB, IsCB), IsDB);
            FK2Val ShowL   = E.BoolOr(IsHL, AnyBoth);
            FK2Val ShowR   = E.BoolOr(E.BoolAnd(ShowG, !IsHL), AnyBoth);

            E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), {
                    FK2Arg::Named(TEXT("bRightVisible"), ShowR),
                    FK2Arg::Named(TEXT("bLeftVisible"),  ShowL),
                });
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), {
                    FK2Arg::Named(TEXT("PropId"), Gest),
                });
            });
            E.Set(TEXT("bShotGlassHeld"),        E.BoolOr(ShowR, ShowL));
            E.Set(TEXT("LastPlayedGestureName"), E.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), { Gest }));
            E.Set(TEXT("GesturePlayCount"),      E.Var(TEXT("GesturePlayCount")) + E.Int(1));
            E.SelfCall(TEXT("PlayGestureMontagesLocal"), { FK2Arg::Named(TEXT("GestureId"), Gest) });

            FK2Val PropT = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), E.Float(0.75f)), FK2Arg::Named(TEXT("B"), E.Float(1.95f)),
                FK2Arg::Named(TEXT("bPickA"), Gest == E.Name(TEXT("CoinFlip"))),
            });
            E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"),       E.Self()),
                FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("HideTrickPropAfterAnim"))),
                FK2Arg::Named(TEXT("Time"),         PropT),
                FK2Arg::Named(TEXT("bLooping"),     E.Bool(false)),
            });

            FK2Val ChainDrk = E.BoolAnd(E.BoolOr(Gest == E.Name(TEXT("Cheers")), IsCB), ShowG);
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
                E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                    FK2Arg::Named(TEXT("Object"),       E.Self()),
                    FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("TriggerLocalFastDrinkStep"))),
                    FK2Arg::Named(TEXT("Time"),         E.Float(1.00f)),
                    FK2Arg::Named(TEXT("bLooping"),     E.Bool(false)),
                });
            });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("TriggerLocalFastDrinkStep"), Diag);
        E.If(E.Var(TEXT("bIsSeated")), [&] {
            FK2Val DrkStr = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), E.Str(TEXT("Drinking_Both"))),
                FK2Arg::Named(TEXT("B"), E.Str(TEXT("Drinking"))),
                FK2Arg::Named(TEXT("bPickA"), E.Var(TEXT("bLastCheerWasBoth"))),
            });
            E.Set(TEXT("LastPlayedGestureName"), DrkStr);
            E.SelfCall(TEXT("PlayGestureMontagesLocal"), {
                FK2Arg::Named(TEXT("GestureId"), E.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { DrkStr })),
            });
            E.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"),       E.Self()),
                FK2Arg::Named(TEXT("FunctionName"), E.Str(TEXT("HideShotGlassAfterDrink"))),
                FK2Arg::Named(TEXT("Time"),         E.Float(1.47f)),
                FK2Arg::Named(TEXT("bLooping"),     E.Bool(false)),
            });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HideShotGlassAfterDrink"), Diag);
        E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), {
                FK2Arg::Named(TEXT("bRightVisible"), E.Bool(false)),
                FK2Arg::Named(TEXT("bLeftVisible"),  E.Bool(false)),
            });
        });
        E.Set(TEXT("bShotGlassHeld"), E.Bool(false));
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HideTrickPropAfterAnim"), Diag);
        E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
            E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), {
                FK2Arg::Named(TEXT("PropId"), E.Name(NAME_None)),
            });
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
        E.If(Ch.IsValidObj(), [&] {
            E.If(E.Var(TEXT("ShotGlassItem")).IsValidObj(), [&] {
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("SetShotHandsVisible"), {
                    FK2Arg::Named(TEXT("bRightVisible"), E.Bool(false)),
                    FK2Arg::Named(TEXT("bLeftVisible"),  E.Bool(false)),
                });
                E.CallOn(E.Var(TEXT("ShotGlassItem")), ShotGlassClass, TEXT("ShowTrickProp"), {
                    FK2Arg::Named(TEXT("PropId"), E.Name(NAME_None)),
                });
            });
            E.IfElse(E.Param(TEXT("ChoiceGestureId")) == E.Name(NAME_None), [&] {
                StopCharMontages(E, Ch, 0.20f);
            }, [&] {
                E.SelfCall(TEXT("PlayGestureMontagesLocal"), {
                    FK2Arg::Named(TEXT("GestureId"), E.Param(TEXT("ChoiceGestureId"))),
                });
            });
        });
        E.End();
    }

    if (Diag.HasErrors() || !DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        if (OutErr.IsEmpty()) OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // CDO replication, tick, and 29 paired 1P/3P gesture montage paths
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;

        struct FGestureEntry { const TCHAR* Key; const TCHAR* Path; };
        auto FillPathMap = [&](const TCHAR* PropName, std::initializer_list<FGestureEntry> Entries) {
            if (FMapProperty* MapProp = FindFProperty<FMapProperty>(BP->GeneratedClass, PropName)) {
                void* MapPtr = MapProp->ContainerPtrToValuePtr<void>(CDO);
                FScriptMapHelper Helper(MapProp, MapPtr);
                Helper.EmptyValues();
                for (const FGestureEntry& Entry : Entries) {
                    const int32 Idx = Helper.AddDefaultValue_Invalid_NeedsRehash();
                    *reinterpret_cast<FName*>(Helper.GetKeyPtr(Idx))    = FName(Entry.Key);
                    *reinterpret_cast<FString*>(Helper.GetValuePtr(Idx)) = FString(Entry.Path);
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
            { TEXT("LeftHand_Cards"),        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_LeftHand_Cards_Montage.1P_DGR_LeftHand_Cards_Montage") },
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
            { TEXT("LeftHand_Cards"),        TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChoiceIdle_Both_Montage.3P_DGR_ChoiceIdle_Both_Montage") },
        });
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
