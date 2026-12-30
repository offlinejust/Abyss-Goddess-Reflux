#include "DGRK2SeatControllerV13.h"
#include "K2CommonOps.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMathLibrary.h"
#include "ECharacterState.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

void EmitSeatMovementLock(FK2Builder& B, const FK2Val& CharVal, bool bLock) {
    B.If(CharVal.IsValidObj(), [&] {
        // Decouple body/legs yaw from camera controller yaw while seated; restore symmetrically on unseat
        B.ExtSet(CharVal, APawn::StaticClass(), TEXT("bUseControllerRotationYaw"), B.Bool(!bLock));
        FK2Val MoveComp = B.ExtGet(CharVal, ACharacter::StaticClass(), TEXT("CharacterMovement"));
        B.If(MoveComp.IsValidObj(), [&] {
            if (bLock) {
                B.CallOn(MoveComp, UMovementComponent::StaticClass(), TEXT("StopMovementImmediately"));
                B.CallOn(MoveComp, UCharacterMovementComponent::StaticClass(), TEXT("SetMovementMode"), {
                    FK2Arg::Named(TEXT("NewMovementMode"), B.Enum(StaticEnum<EMovementMode>(), static_cast<int64>(MOVE_None))),
                    FK2Arg::Named(TEXT("NewCustomMode"), B.Byte(0)),
                });
            } else {
                FK2Val CurSt = B.CallOn(CharVal, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"));
                B.If(CurSt != B.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::PassedOut)), [&] {
                    B.CallOn(MoveComp, UCharacterMovementComponent::StaticClass(), TEXT("SetMovementMode"), {
                        FK2Arg::Named(TEXT("NewMovementMode"), B.Enum(StaticEnum<EMovementMode>(), static_cast<int64>(MOVE_Walking))),
                        FK2Arg::Named(TEXT("NewCustomMode"), B.Byte(0)),
                    });
                });
            }
        });
    });
}

void EmitSeatTickCorrection(FK2Builder& E) {
    FK2Val Ch = E.Var(TEXT("SeatedCharacter"));
    E.If(Ch.IsValidObj(), [&] {
        E.Local(TEXT("L_KissAct"), E.Bool(false));
        FK2Val TPM = E.ExtGet(Ch, ACharacter::StaticClass(), TEXT("Mesh"));
        E.If(TPM.IsValidObj(), [&] {
            FK2Val Anim = E.CallOn(TPM, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
            FK2Val PkM  = E.LoadAsset(E.Str(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChainBreak_CountertopKiss_Montage.3P_DGR_ChainBreak_CountertopKiss_Montage")), UAnimMontage::StaticClass());
            E.IfAnd({ [&] { return Anim.IsValidObj(); }, [&] { return PkM.IsValidObj(); } }, [&] {
                E.Set(TEXT("L_KissAct"), E.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_IsActive"), { PkM }));
            });
        });
        E.If(!E.Var(TEXT("L_KissAct")), [&] {
            E.ExtSet(Ch, APawn::StaticClass(), TEXT("bUseControllerRotationYaw"), E.Bool(false));
            FK2Val CurLoc  = E.CallOn(Ch, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
            FK2Val Dist    = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), {
                FK2Arg::Named(TEXT("v1"), CurLoc),
                FK2Arg::Named(TEXT("v2"), E.Var(TEXT("SeatLocation"))),
            });
            FK2Val CurRot  = E.CallOn(Ch, AActor::StaticClass(), TEXT("K2_GetActorRotation"));
            FK2Val DeltaR  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("NormalizedDeltaRotator"), {
                FK2Arg::Named(TEXT("A"), CurRot),
                FK2Arg::Named(TEXT("B"), E.Var(TEXT("SeatRotation"))),
            });
            FK2Val YawDiff = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { DeltaR.Field(TEXT("Yaw")) });
            E.If(E.BoolOr(Dist > 1.5f, YawDiff > 1.0f), [&] {
                E.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), E.Var(TEXT("SeatLocation"))),
                    FK2Arg::Named(TEXT("NewRotation"), E.Var(TEXT("SeatRotation"))),
                    FK2Arg::Named(TEXT("bSweep"),      E.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   E.Bool(true)),
                });
            });
        });
    });
}

void EmitStopCharMontages(FK2Builder& B, const FK2Val& CharVal, float BlendOut, bool bPreserveSeatPose) {
    FK2Val FPMesh = B.CallOn(CharVal, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
    B.If(FPMesh.IsValidObj(), [&] {
        FK2Val Anim = B.CallOn(FPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
        B.If(Anim.IsValidObj(), [&] {
            B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { B.Float(BlendOut) });
        });
    });
    FK2Val TPMesh = B.ExtGet(CharVal, ACharacter::StaticClass(), TEXT("Mesh"));
    B.If(TPMesh.IsValidObj(), [&] {
        FK2Val Anim = B.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
        B.If(Anim.IsValidObj(), [&] {
            if (bPreserveSeatPose) {
                B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_StopGroupByName"), {
                    FK2Arg::Named(TEXT("InBlendOutTime"), B.Float(BlendOut)),
                    FK2Arg::Named(TEXT("GroupName"),      B.Name(TEXT("UpperBodyGroup"))),
                });
            } else {
                B.CallOn(Anim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { B.Float(BlendOut) });
            }
        });
    });
}

} // namespace DGRK2
