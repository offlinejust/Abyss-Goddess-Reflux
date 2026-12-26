#pragma once

#include "K2Builder.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

// Adds RestorePhase3HandAfterTrick() and Multicast_PlayDwarfGesture(TargetChar, GestureId) onto BP_DGR_SeatController.
inline bool AddSeatDwarfGestureAndRestoreHooks(UBlueprint* SeatBP, UClass* ShotGlassClass, FString& OutErr) {
    if (!SeatBP || !ShotGlassClass) {
        OutErr = TEXT("Null SeatBP or ShotGlassClass in AddSeatDwarfGestureAndRestoreHooks");
        return false;
    }

    FK2Diag Diag;
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType NameT = FK2Emitter::PinName();

    // 1. RestorePhase3HandAfterTrick(): after a trick animation (e.g. Lighter/Check) finishes in Phase 3,
    //    restore LeftHand_Cards (if hand has cards) or ChoiceIdle_RightOnly so the card fan returns cleanly!
    {
        FK2Builder F = FK2Builder::BeginFunction(SeatBP, TEXT("RestorePhase3HandAfterTrick"), Diag);
        F.IfAnd({
            [&] { return F.Var(TEXT("SeatedCharacter")).IsValidObj(); },
            [&] { return F.Var(TEXT("ShotGlassItem")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("ShotGlassItem")), ShotGlassClass, [&](const FK2Val& SG) {
                FK2Val Ph = F.ExtGet(SG, ShotGlassClass, TEXT("FanBattlePhase"));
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

    // 2. PlayDwarfGestureLocal(TargetChar, GestureId): plays 1P/3P montage (Choice*, PraySoul, or None=stop) on ANY dwarf
    {
        FK2Builder F = FK2Builder::BeginFunction(SeatBP, TEXT("PlayDwarfGestureLocal"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("GestureId"),  NameT),
        });
        F.If(F.Param(TEXT("TargetChar")).IsValidObj(), [&] {
            FK2Val FPMesh = F.CallOn(F.Param(TEXT("TargetChar")), APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
            FK2Val TPMesh = F.ExtGet(F.Param(TEXT("TargetChar")), ACharacter::StaticClass(), TEXT("Mesh"));

            F.IfElse(F.Param(TEXT("GestureId")) == F.Name(NAME_None), [&] {
                F.If(FPMesh.IsValidObj(), [&] {
                    FK2Val FPAnim = F.CallOn(FPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
                    F.If(FPAnim.IsValidObj(), [&] {
                        F.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { F.Float(0.20f) });
                    });
                });
                F.If(TPMesh.IsValidObj(), [&] {
                    FK2Val TPAnim = F.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
                    F.If(TPAnim.IsValidObj(), [&] {
                        F.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Stop"), { F.Float(0.20f) });
                    });
                });
            }, [&] {
                // 1P montage
                FK2Val FPPath;
                FK2Val HasFP = F.MapTryGet(F.Var(TEXT("FPGesturePaths")), F.Param(TEXT("GestureId")), FPPath);
                F.IfAnd({ [&] { return HasFP; }, [&] { return FPMesh.IsValidObj(); } }, [&] {
                    FK2Val FPM = F.LoadAsset(FPPath, UAnimMontage::StaticClass());
                    FK2Val FPAnim = F.CallOn(FPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
                    F.IfAnd({ [&] { return FPM.IsValidObj(); }, [&] { return FPAnim.IsValidObj(); } }, [&] {
                        FK2Val IsPlaying = F.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), { FPM });
                        F.If(!IsPlaying, [&] {
                            F.CallOn(FPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), { FPM, F.Float(1.0f) });
                        });
                    });
                });
                // 3P montage
                FK2Val TPPath;
                FK2Val HasTP = F.MapTryGet(F.Var(TEXT("TPGesturePaths")), F.Param(TEXT("GestureId")), TPPath);
                F.IfAnd({ [&] { return HasTP; }, [&] { return TPMesh.IsValidObj(); } }, [&] {
                    FK2Val TPM = F.LoadAsset(TPPath, UAnimMontage::StaticClass());
                    FK2Val TPAnim = F.CallOn(TPMesh, USkeletalMeshComponent::StaticClass(), TEXT("GetAnimInstance"));
                    F.IfAnd({ [&] { return TPM.IsValidObj(); }, [&] { return TPAnim.IsValidObj(); } }, [&] {
                        FK2Val IsPlaying = F.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_IsPlaying"), { TPM });
                        F.If(!IsPlaying, [&] {
                            F.CallOn(TPAnim, UAnimInstance::StaticClass(), TEXT("Montage_Play"), { TPM, F.Float(1.0f) });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 3. Multicast_PlayDwarfGesture(TargetChar, GestureId) -> calls PlayDwarfGestureLocal on server & all clients
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            SeatBP, TEXT("Multicast_PlayDwarfGesture"), Diag,
            { FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("GestureId"), NameT) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        Ev.SelfCall(TEXT("PlayDwarfGestureLocal"), {
            FK2Arg::Named(TEXT("TargetChar"), Ev.Param(TEXT("TargetChar"))),
            FK2Arg::Named(TEXT("GestureId"),  Ev.Param(TEXT("GestureId"))),
        });
        Ev.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
