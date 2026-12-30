#pragma once

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "PlayerCharacter.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

struct FGMClasses {
    UClass* Bridge    = nullptr;
    UClass* Femme     = nullptr;
    UClass* Counter   = nullptr;
    UClass* Jukebox   = nullptr;
    UClass* Seat      = nullptr;
    UClass* Math      = nullptr;
    UClass* Deck      = nullptr;
    UClass* VFX       = nullptr;
    UClass* Coin      = nullptr;
    UClass* Core      = nullptr;
    UClass* Intox     = nullptr;
    UClass* PassedOut = nullptr;
    UClass* Loc       = nullptr;
    UClass* SoulMgr   = nullptr;
};

inline FK2Val GMKeyNonEmpty(FK2Builder& F, const FK2Val& KeyVal) {
    return K2Ops::StringLength(F, KeyVal) > 0;
}

inline void GMUpdateJukeboxAlcoholPhase(FK2Builder& F, UClass* JBClass, UClass* MathClass, const FK2Val& Level, const FK2Val& CurAlc, const FK2Val& MaxAlc) {
    FK2Val JB = F.Var(TEXT("JukeboxController"));
    F.If(JB.IsValidObj(), [&] {
        FK2Val Ph;
        F.Call(MathClass, TEXT("ComputeBgmAlcoholPhase"), {
            FK2Arg::Named(TEXT("Level"),         Level),
            FK2Arg::Named(TEXT("FamAlcohol"),    CurAlc),
            FK2Arg::Named(TEXT("FamAlcoholMax"), MaxAlc),
            FK2Arg::Out(Ph, TEXT("BgmPhase")),
        });
        F.CallOn(JB, JBClass, TEXT("UpdateAlcoholPhase"), { FK2Arg::Named(TEXT("NewPhase"), Ph) });
    });
}

inline void GMRestartRoundBGM(FK2Builder& F, UClass* JBClass, UClass* CoreClass, UClass* MathClass) {
    FK2Val JB = F.Var(TEXT("JukeboxController"));
    F.If(JB.IsValidObj(), [&] {
        FK2Val BC = F.Var(TEXT("BattleCore"));
        FK2Val CurA = F.Select(BC.IsValidObj(), FK2Emitter::PinInt(),
                               [&] { return F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol")); }, [&] { return F.Int(0); });
        FK2Val MaxA = F.Select(BC.IsValidObj(), FK2Emitter::PinInt(),
                               [&] { return F.ExtGet(BC, CoreClass, TEXT("FamAlcoholMax")); }, [&] { return F.Int(6); });
        FK2Val Ph;
        F.Call(MathClass, TEXT("ComputeBgmAlcoholPhase"), {
            FK2Arg::Named(TEXT("Level"),         F.Var(TEXT("CurrentLevel"))),
            FK2Arg::Named(TEXT("FamAlcohol"),    CurA),
            FK2Arg::Named(TEXT("FamAlcoholMax"), MaxA),
            FK2Arg::Out(Ph, TEXT("BgmPhase")),
        });
        F.CallOn(JB, JBClass, TEXT("StartRoundBGM"), {
            FK2Arg::Named(TEXT("Level"),        F.Var(TEXT("CurrentLevel"))),
            FK2Arg::Named(TEXT("AlcoholPhase"), Ph),
        });
    });
}

// Resolves APlayerCharacter* from an APlayerState* via PawnPrivate first, falling back to GetOwner()->GetPawn().
inline void GMResolveCharFromPS(FK2Builder& F, const FK2Val& PS, TFunctionRef<void(const FK2Val& Char)> Body) {
    const FName OutCharName = F.Em.NextTempName(TEXT("GM_Char"));
    F.DeclareLocal(OutCharName, FK2Emitter::PinObject(APlayerCharacter::StaticClass()));
    F.Set(OutCharName, F.NullObj(APlayerCharacter::StaticClass()));
    F.If(PS.IsValidObj(), [&] {
        F.TryCast(F.ExtGet(PS, APlayerState::StaticClass(), TEXT("PawnPrivate")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
            F.Set(OutCharName, Ch);
        });
        F.If(!F.Var(OutCharName).IsValidObj(), [&] {
            F.TryCast(F.CallOn(PS, AActor::StaticClass(), TEXT("GetOwner")), AController::StaticClass(), [&](const FK2Val& Ctrl) {
                F.TryCast(F.CallOn(Ctrl, AController::StaticClass(), TEXT("K2_GetPawn")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                    F.Set(OutCharName, Ch);
                });
            });
        });
        F.If(F.Var(OutCharName).IsValidObj(), [&] {
            Body(F.Var(OutCharName));
        });
    });
}

void AddGMIntoxAndPassedOutFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);
void AddGMRoundAndBarFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);
void AddGMCoreAndEventGraph(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);

} // namespace DGRK2
