#pragma once

#include "K2Builder.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

// Adds Server_HandleReplaceSoulSlot(RequesterPS, SpotIndex, ReplaceSlotIndex) onto BP_DGR_GameManager via FK2Builder.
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

} // namespace DGRK2
