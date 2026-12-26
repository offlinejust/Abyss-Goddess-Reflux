#pragma once

#include "K2Builder.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

// Adds Server_HandleReplaceSoulSlot(RequesterPS, SpotIndex, ReplaceSlotIndex, ExpectedSoulRow) onto BP_DGR_GameManager.
inline bool AddGameManagerSoulReplaceHandler(UBlueprint* GMBP, UClass* SoulMgrClass, FString& OutErr) {
    if (!GMBP || !SoulMgrClass) {
        OutErr = TEXT("Null GMBP or SoulMgrClass in AddGameManagerSoulReplaceHandler");
        return false;
    }

    FK2Diag Diag;
    FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleReplaceSoulSlot"), Diag, {
        FK2ParamSpec::In(TEXT("RequesterPS"),      FK2Emitter::PinObject(APlayerState::StaticClass())),
        FK2ParamSpec::In(TEXT("SpotIndex"),        FK2Emitter::PinInt()),
        FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), FK2Emitter::PinInt()),
        FK2ParamSpec::In(TEXT("ExpectedSoulRow"),  FK2Emitter::PinName()),
    });

    F.IfAnd({
        [&] { return F.Param(TEXT("RequesterPS")).IsValidObj(); },
        [&] { return F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(); },
    }, [&] {
        FK2Val PKey;
        F.SelfCall(TEXT("ResolvePlayerKeyForPS"), {
            FK2Arg::Named(TEXT("TargetPS"), F.Param(TEXT("RequesterPS"))),
            FK2Arg::Out(PKey, TEXT("PlayerKey")),
        });
        F.DeclareLocal(TEXT("ReqChar"), FK2Emitter::PinObject(APlayerCharacter::StaticClass()));
        FK2Val Own = F.CallOn(F.Param(TEXT("RequesterPS")), AActor::StaticClass(), TEXT("GetOwner"));
        F.TryCast(Own, AController::StaticClass(), [&](const FK2Val& Ctrl) {
            FK2Val Pwn = F.CallOn(Ctrl, AController::StaticClass(), TEXT("GetPawn"));
            F.TryCast(Pwn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                F.Set(TEXT("ReqChar"), Ch);
            });
        });
        F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), SoulMgrClass, TEXT("TryPurchaseSoul"), {
            FK2Arg::Named(TEXT("PlayerKey"),        PKey),
            FK2Arg::Named(TEXT("RequesterPS"),      F.Param(TEXT("RequesterPS"))),
            FK2Arg::Named(TEXT("RequesterChar"),    F.Var(TEXT("ReqChar"))),
            FK2Arg::Named(TEXT("SpotIndex"),        F.Param(TEXT("SpotIndex"))),
            FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("ReplaceSlotIndex"))),
            FK2Arg::Named(TEXT("ExpectedSoulRow"),  F.Param(TEXT("ExpectedSoulRow"))),
        });
    });
    F.End();

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

// Adds Server_HandleSoulInspectHandState(RequesterPS, GestureId) onto BP_DGR_GameManager:
// plays 1P/3P dwarf choice hands (ChoiceIdle_Both, ChoiceHover_L/R, ChoiceNo_L) & Codex PraySoul absorb anim on ANY dwarf.
inline bool AddGameManagerSoulInspectGestureHandler(UBlueprint* GMBP, UClass* SeatCtrlClass, FString& OutErr) {
    if (!GMBP || !SeatCtrlClass) {
        OutErr = TEXT("Null GMBP or SeatCtrlClass in AddGameManagerSoulInspectGestureHandler");
        return false;
    }

    FK2Diag Diag;
    FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSoulInspectHandState"), Diag, {
        FK2ParamSpec::In(TEXT("RequesterPS"), FK2Emitter::PinObject(APlayerState::StaticClass())),
        FK2ParamSpec::In(TEXT("GestureId"),   FK2Emitter::PinName()),
    });

    F.IfAnd({
        [&] { return F.Param(TEXT("RequesterPS")).IsValidObj(); },
        [&] { return F.Var(TEXT("SeatController")).IsValidObj(); },
    }, [&] {
        FK2Val Own = F.CallOn(F.Param(TEXT("RequesterPS")), AActor::StaticClass(), TEXT("GetOwner"));
        F.TryCast(Own, AController::StaticClass(), [&](const FK2Val& Ctrl) {
            FK2Val Pwn = F.CallOn(Ctrl, AController::StaticClass(), TEXT("GetPawn"));
            F.TryCast(Pwn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                F.CallOn(F.Var(TEXT("SeatController")), SeatCtrlClass, TEXT("Multicast_PlayDwarfGesture"), {
                    FK2Arg::Named(TEXT("TargetChar"), Ch),
                    FK2Arg::Named(TEXT("GestureId"),  F.Param(TEXT("GestureId"))),
                });
            });
        });
    });
    F.End();

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
