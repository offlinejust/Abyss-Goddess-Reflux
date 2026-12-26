#pragma once

#include "K2Builder.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

struct FGMClasses {
    UClass* Bridge = nullptr;
    UClass* Femme = nullptr;
    UClass* Counter = nullptr;
    UClass* Jukebox = nullptr;
    UClass* Seat = nullptr;
    UClass* Math = nullptr;
    UClass* Deck = nullptr;
    UClass* VFX = nullptr;
    UClass* Coin = nullptr;
    UClass* Core = nullptr;
    UClass* Intox = nullptr;
    UClass* PassedOut = nullptr;
    UClass* Loc = nullptr;
    UClass* SoulMgr = nullptr;
};

inline FK2Val GMSelInt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val GMSelFlt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val GMSelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val GMSelVec(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
inline FK2Val GMKeyNonEmpty(FK2Builder& F, const FK2Val& KeyVal) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { KeyVal }) > F.Int(0);
}
inline void GMUpdateJukeboxAlcoholPhase(FK2Builder& F, UClass* JBClass, const FK2Val& CurAlc, const FK2Val& MaxAlc) {
    FK2Val JB = F.Var(TEXT("JukeboxController"));
    F.If(JB.IsValidObj(), [&] {
        FK2Val SafeM = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { MaxAlc, F.Int(1) });
        FK2Val Pct = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { CurAlc }) /
                     F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { SafeM });
        FK2Val Ph = GMSelInt(F, Pct >= F.Float(0.67f), F.Int(2), GMSelInt(F, Pct >= F.Float(0.34f), F.Int(1), F.Int(0)));
        F.CallOn(JB, JBClass, TEXT("UpdateAlcoholPhase"), { FK2Arg::Named(TEXT("NewPhase"), Ph) });
    });
}

void AddGMIntoxAndPassedOutFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);
void AddGMRoundAndBarFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);
void AddGMCoreAndEventGraph(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag);

} // namespace DGRK2
