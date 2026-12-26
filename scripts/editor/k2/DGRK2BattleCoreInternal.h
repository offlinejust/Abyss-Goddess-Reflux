#pragma once

#include "K2Builder.h"
#include "Engine/DataTable.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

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

inline FK2Val SelI(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val SelF(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val SelS(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val BAnd(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), { A, B });
}
inline FK2Val BOr(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { A, B });
}
inline FK2Val ClampI(FK2Builder& F, const FK2Val& V, int32 Lo, int32 Hi) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { V, F.Int(Lo), F.Int(Hi) });
}
inline FK2Val MaxI(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { A, B });
}
inline FK2Val RandI(FK2Builder& F, const FK2Val& Lo, const FK2Val& Hi) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { Lo, Hi });
}
inline FK2Val Make4DigitRow(FK2Builder& F, const TCHAR* Prefix, const FK2Val& IdVal) {
    FK2Val Pad = SelS(F, IdVal < F.Int(10), F.Str(TEXT("000")),
                      SelS(F, IdVal < F.Int(100), F.Str(TEXT("00")),
                           SelS(F, IdVal < F.Int(1000), F.Str(TEXT("0")), F.Str(TEXT("")))));
    FK2Val S = F.Str(Prefix) + Pad + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { IdVal });
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { S });
}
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
inline void ClearSelfTimer(FK2Builder& F, const TCHAR* FnName) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
        FK2Arg::Named(TEXT("Object"), F.Self()),
        FK2Arg::Named(TEXT("FunctionName"), F.Str(FnName)),
    });
}
inline void SetSelfTimer(FK2Builder& F, const TCHAR* FnName, const FK2Val& Seconds) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
        FK2Arg::Named(TEXT("Object"), F.Self()),
        FK2Arg::Named(TEXT("FunctionName"), F.Str(FnName)),
        FK2Arg::Named(TEXT("Time"), Seconds),
        FK2Arg::Named(TEXT("bLooping"), F.Bool(false)),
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

void BuildBattleCoreTricksAndBoard(const FBattleCoreCtx& C);
void BuildBattleCoreTurnsAndCheer(const FBattleCoreCtx& C);

} // namespace BattleCoreDetail
} // namespace DGRK2
