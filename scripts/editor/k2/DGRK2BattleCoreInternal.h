#pragma once

#include "K2Builder.h"
#include "K2CommonOps.h"
#include "Engine/DataTable.h"

namespace DGRK2 {
namespace BattleCoreDetail {

struct FBattleCoreCtx {
    UBlueprint* BP = nullptr;
    UDataTable* SkillCardsDT = nullptr;
    UClass* MathClass = nullptr;
    UClass* DeckClass = nullptr;
    UClass* VFXClass = nullptr;
    UClass* CoinClass = nullptr;
    UClass* GMClass = nullptr;
    FK2Diag* Diag = nullptr;
};

inline void NotifyCounterAction(FK2Builder& F, UClass* GMClass) {
    F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("NotifyCounterAction"));
    });
}

inline void NotifyAV(FK2Builder& F, UClass* GMClass, const TCHAR* EventCode,
                     const FK2Val& ParamA, const FK2Val& ParamB) {
    F.If(F.Var(TEXT("OwnerGameManager")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("OwnerGameManager")), GMClass, TEXT("NotifyBattlePhaseAV"), {
            FK2Arg::Named(TEXT("EventCode"), F.Name(EventCode)),
            FK2Arg::Named(TEXT("ParamA"), ParamA),
            FK2Arg::Named(TEXT("ParamB"), ParamB),
        });
    });
}

inline FK2Val HasTrick(FK2Builder& F, int32 TrickID) {
    FK2Val Active;
    F.SelfCall(TEXT("HasActiveFamTrick"), {
        FK2Arg::Named(TEXT("TrickID"), F.Int(TrickID)),
        FK2Arg::Out(Active, TEXT("bActive")),
    });
    return Active;
}

inline FK2Val GetCoinMult(FK2Builder& F) {
    FK2Val Mult;
    F.SelfCall(TEXT("GetActiveCoinAndCostMult"), { FK2Arg::Out(Mult, TEXT("Mult")) });
    return Mult;
}

// Loads SSOT hand arrays into local variables (Cards, Sealed, Remain), invokes Body, and writes back if bCommitAfter.
inline void EmitLoadHandLocals(FK2Builder& F) {
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(FK2Emitter::PinInt());
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(FK2Emitter::PinBool());
    F.DeclareLocal(TEXT("Cards"),  IntArrT);
    F.DeclareLocal(TEXT("Sealed"), BoolArrT);
    F.DeclareLocal(TEXT("Remain"), IntArrT);
    FK2Val C0, S0, R0;
    F.SelfCall(TEXT("SSOT_GetHand"), {
        FK2Arg::Out(C0, TEXT("Cards")),
        FK2Arg::Out(S0, TEXT("Sealed")),
        FK2Arg::Out(R0, TEXT("Remain")),
    });
    F.Set(TEXT("Cards"),  C0);
    F.Set(TEXT("Sealed"), S0);
    F.Set(TEXT("Remain"), R0);
}

inline void EmitCommitHandLocals(FK2Builder& F) {
    F.SelfCall(TEXT("SSOT_SetHand"), {
        FK2Arg::Named(TEXT("Cards"),  F.Var(TEXT("Cards"))),
        FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("Sealed"))),
        FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("Remain"))),
    });
}

void BuildBattleCoreTricksAndBoard(const FBattleCoreCtx& C);
void BuildBattleCoreTurnsAndCheer(const FBattleCoreCtx& C);

} // namespace BattleCoreDetail
} // namespace DGRK2
