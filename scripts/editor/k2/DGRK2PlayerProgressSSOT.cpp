#include "DGRK2PlayerProgressSSOT.h"

#include "K2Builder.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

namespace {

FK2Val I2S(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
}
FK2Val S2I(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { V });
}
FK2Val SelS(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelI(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val MapGetInt(FK2Builder& F, FName MapVar, const FK2Val& Key) {
    FK2Val Val;
    F.MapTryGet(F.Var(MapVar), Key, Val);
    return Val;
}
FK2Val MapGetBool(FK2Builder& F, FName MapVar, const FK2Val& Key) {
    FK2Val Val;
    F.MapTryGet(F.Var(MapVar), Key, Val);
    return Val;
}
FK2Val MapGetStr(FK2Builder& F, FName MapVar, const FK2Val& Key) {
    FK2Val Val;
    F.MapTryGet(F.Var(MapVar), Key, Val);
    return Val;
}

} // namespace

void AddSSOTVariables(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    FK2VarSpec Plain;
    FK2Emitter::AddVariable(GMBP, TEXT("PendingXPCommitKeys"),        FK2Emitter::PinArray(StrT), Plain, Diag);
    Plain.DefaultValue = TEXT("0");
    FK2Emitter::AddVariable(GMBP, TEXT("PendingXPCommitIndex"),       IntT, Plain, Diag);
    Plain.DefaultValue = TEXT("");
    FK2Emitter::AddVariable(GMBP, TEXT("PendingLiverXPByKey"),        FK2Emitter::PinMap(StrT, IntT), Plain, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PlayerHandCardsByKey"),       FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PlayerHandSealedByKey"),      FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PlayerHandRemainByKey"),      FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PlayerHandInitializedByKey"), FK2Emitter::PinMap(StrT, BoolT), Plain, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingStartRequesterPS"),    FK2Emitter::PinObject(APlayerState::StaticClass()), Plain, Diag);
    Plain.DefaultValue = TEXT("false");
    FK2Emitter::AddVariable(GMBP, TEXT("bPendingStartHardMode"),      BoolT, Plain, Diag);
}

bool AddSSOTLeafFunctions(UBlueprint* GMBP, UClass* MathClass, UClass* DeckClass,
                          UClass* BridgeClass, UClass* SoulMgrClass, FString& OutErr) {
    FK2Diag Diag;
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType StrT     = FK2Emitter::PinString();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);
    const FEdGraphPinType PST      = FK2Emitter::PinObject(APlayerState::StaticClass());

    // 1. ResolvePlayerKeyForPS(TargetPS) -> PlayerKey [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ResolvePlayerKeyForPS"), Diag, {
            FK2ParamSpec::In(TEXT("TargetPS"), PST),
        }, &StrT, TEXT("PlayerKey"), FUNC_BlueprintPure);
        F.DeclareLocal(TEXT("Key"), StrT); F.Set(TEXT("Key"), F.Str(TEXT("")));
        F.If(F.Param(TEXT("TargetPS")).IsValidObj(), [&] {
            FK2Val FoundV;
            FK2Val Has = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), F.Param(TEXT("TargetPS")), FoundV);
            F.Set(TEXT("Key"), SelS(F, Has, FoundV, F.Str(TEXT(""))));
        });
        F.Return(F.Var(TEXT("Key")));
        F.End();
    }

    // 2. SyncBridgeEconomyFromKey(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncBridgeEconomyFromKey"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        FK2Val PSKeys = F.MapKeys(F.Var(TEXT("PlayerBridges")));
        F.ForEach(PSKeys, [&](const FK2Val&, const FK2Val& PS) {
            FK2Val ResolvedK;
            F.SelfCall(TEXT("ResolvePlayerKeyForPS"), { FK2Arg::Named(TEXT("TargetPS"), PS), FK2Arg::Out(ResolvedK, TEXT("PlayerKey")) });
            F.If(ResolvedK == K, [&] {
                FK2Val Br;
                FK2Val HasBr = F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br);
                F.IfAnd({ [&] { return HasBr; }, [&] { return Br.IsValidObj(); } }, [&] {
                    FK2Val TotPen = MapGetInt(F, TEXT("PlayerRunAlcPenaltyByKey"), K) + MapGetInt(F, TEXT("PlayerRoundAlcPenaltyByKey"), K);
                    F.ExtSet(Br, BridgeClass, TEXT("HellCoins"),               MapGetInt(F,  TEXT("PlayerHellCoinsByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("bHasPaidEntry"),           MapGetBool(F, TEXT("PlayerHasPaidEntryByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("bParticipatedInWonRound"), MapGetBool(F, TEXT("PlayerParticipatedWonByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("RepLiverXP"),              MapGetInt(F,  TEXT("PlayerLiverXPByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("RepCurrentLP"),            MapGetInt(F,  TEXT("PlayerCurrentLPByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("RepAlcPenalty"),           TotPen);
                    F.ExtSet(Br, BridgeClass, TEXT("RepSoulsCount"),           MapGetInt(F,  TEXT("PlayerActiveSoulsCountByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("RepPendingSoulsCount"),    MapGetInt(F,  TEXT("PlayerPendingSoulsCountByKey"), K));
                    F.ExtSet(Br, BridgeClass, TEXT("RepAlcoholMax"),           MapGetInt(F,  TEXT("PlayerAlcoholMaxByKey"), K));
                });
            });
        });
        F.End();
    }

    // 3. EnsurePlayerProgressInitialized(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("EnsurePlayerProgressInitialized"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        FK2Val DummyXP;
        FK2Val HasXP = F.MapTryGet(F.Var(TEXT("PlayerLiverXPByKey")), K, DummyXP);
        F.If(!HasXP, [&] {
            FK2Val Lv1, AM1;
            F.Call(MathClass, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"), F.Int(0)),
                FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                FK2Arg::Out(Lv1, TEXT("Level")), FK2Arg::Out(AM1, TEXT("AlcoholMax")),
            });
            F.MapAdd(F.Var(TEXT("PlayerLiverXPByKey")),           K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerLiverLevelByKey")),        K, Lv1);
            F.MapAdd(F.Var(TEXT("PlayerHellCoinsByKey")),         K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerHasPaidEntryByKey")),      K, F.Bool(false));
            F.MapAdd(F.Var(TEXT("PlayerAlcoholMaxByKey")),        K, AM1);
            F.MapAdd(F.Var(TEXT("PlayerCurrentLPByKey")),         K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")),   K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerIcepickCountByKey")),      K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerIronWillBlockedByKey")),   K, F.Bool(false));
            F.MapAdd(F.Var(TEXT("PlayerParticipatedRoundByKey")), K, F.Bool(false));
            F.MapAdd(F.Var(TEXT("PlayerParticipatedWonByKey")),   K, F.Bool(false));
            F.MapAdd(F.Var(TEXT("PlayerActiveSoulsCountByKey")),  K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerPendingSoulsCountByKey")), K, F.Int(0));
            F.MapAdd(F.Var(TEXT("PlayerHandCardsByKey")),         K, F.Str(TEXT("")));
            F.MapAdd(F.Var(TEXT("PlayerHandSealedByKey")),        K, F.Str(TEXT("")));
            F.MapAdd(F.Var(TEXT("PlayerHandRemainByKey")),        K, F.Str(TEXT("")));
            F.MapAdd(F.Var(TEXT("PlayerHandInitializedByKey")),   K, F.Bool(false));
            F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& CardIdx) {
                F.MapAdd(F.Var(TEXT("PlayerCardRankByKey")), K + F.Str(TEXT(":")) + I2S(F, CardIdx), F.Int(0));
            });
        });
        F.End();
    }

    // 4. GetPlayerCoins / SetPlayerCoins
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerCoins"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("Coins"), IntT),
        });
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
        F.Set(TEXT("Coins"), MapGetInt(F, TEXT("PlayerHellCoinsByKey"), F.Param(TEXT("PlayerKey"))));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SetPlayerCoins"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::In(TEXT("NewCoins"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        FK2Val MaxHC;
        F.Call(MathClass, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(MaxHC, TEXT("MaxHellCoins")) });
        FK2Val Clmp = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("NewCoins")), F.Int(0), MaxHC });
        F.MapAdd(F.Var(TEXT("PlayerHellCoinsByKey")), K, Clmp);
        F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.End();
    }

    // 5. GetPlayerLiverXP / AddPlayerLiverXP
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerLiverXP"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("TotalXP"), IntT),
        });
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
        F.Set(TEXT("TotalXP"), MapGetInt(F, TEXT("PlayerLiverXPByKey"), F.Param(TEXT("PlayerKey"))));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AddPlayerLiverXP"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::In(TEXT("DeltaXP"), IntT),
            FK2ParamSpec::In(TEXT("bInHardMode"), BoolT),
            FK2ParamSpec::Out(TEXT("NewTotalXP"), IntT),
            FK2ParamSpec::Out(TEXT("NewLevel"), IntT),
            FK2ParamSpec::Out(TEXT("NewAlcoholMax"), IntT),
            FK2ParamSpec::Out(TEXT("NewTrickCount"), IntT),
            FK2ParamSpec::Out(TEXT("NewHandLimit"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        FK2Val Hard = F.Param(TEXT("bInHardMode"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.DeclareLocal(TEXT("OldXP"), IntT); F.Set(TEXT("OldXP"), MapGetInt(F, TEXT("PlayerLiverXPByKey"), K));

        FK2Val OldLv, OldAM, OldTC, OldHL, OldLP, OldSC;
        F.Call(MathClass, TEXT("CalcLiverLevelFromXP"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Var(TEXT("OldXP"))), FK2Arg::Named(TEXT("bHardMode"), Hard),
            FK2Arg::Out(OldLv, TEXT("Level")), FK2Arg::Out(OldAM, TEXT("AlcoholMax")),
            FK2Arg::Out(OldTC, TEXT("TrickCount")), FK2Arg::Out(OldHL, TEXT("HandLimit")),
            FK2Arg::Out(OldLP, TEXT("LP")), FK2Arg::Out(OldSC, TEXT("SoulCapacity")),
        });
        FK2Val SafeD = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("DeltaXP")), F.Int(0) });
        F.If(F.Var(TEXT("bRoundActive")), [&] {
            F.MapAdd(F.Var(TEXT("PendingLiverXPByKey")), K, MapGetInt(F, TEXT("PendingLiverXPByKey"), K) + SafeD);
        });
        FK2Val CommitD = SelI(F, F.Var(TEXT("bRoundActive")), F.Int(0), SafeD);
        F.DeclareLocal(TEXT("NewXP"), IntT); F.Set(TEXT("NewXP"), F.Var(TEXT("OldXP")) + CommitD);
        F.MapAdd(F.Var(TEXT("PlayerLiverXPByKey")), K, F.Var(TEXT("NewXP")));

        FK2Val NewLv, NewAM, NewTC, NewHL, NewLP, NewSC;
        F.Call(MathClass, TEXT("CalcLiverLevelFromXP"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Var(TEXT("NewXP"))), FK2Arg::Named(TEXT("bHardMode"), Hard),
            FK2Arg::Out(NewLv, TEXT("Level")), FK2Arg::Out(NewAM, TEXT("AlcoholMax")),
            FK2Arg::Out(NewTC, TEXT("TrickCount")), FK2Arg::Out(NewHL, TEXT("HandLimit")),
            FK2Arg::Out(NewLP, TEXT("LP")), FK2Arg::Out(NewSC, TEXT("SoulCapacity")),
        });
        F.MapAdd(F.Var(TEXT("PlayerLiverLevelByKey")), K, NewLv);

        // Preserve active soul AlcoholMaxBonus in PlayerAlcoholMaxByKey, while returning BASE NewAM to BattleCore!
        F.DeclareLocal(TEXT("EffAM"), IntT); F.Set(TEXT("EffAM"), NewAM);
        F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] {
            FK2Val SoulAM;
            F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), SoulMgrClass, TEXT("GetPlayerSoulStatBonuses"), {
                FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Out(SoulAM, TEXT("AlcoholMaxBonus")),
            });
            F.Set(TEXT("EffAM"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { NewAM + SoulAM, F.Int(1) }));
        });
        F.MapAdd(F.Var(TEXT("PlayerAlcoholMaxByKey")), K, F.Var(TEXT("EffAM")));

        FK2Val DeltaLP = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { NewLP - OldLP, F.Int(0) });
        F.MapAdd(F.Var(TEXT("PlayerCurrentLPByKey")), K, MapGetInt(F, TEXT("PlayerCurrentLPByKey"), K) + DeltaLP);
        F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), K) });

        // Notify owning PlayerBridge on actual level-up
        F.If(NewLv > OldLv, [&] {
            FK2Val PSKeys = F.MapKeys(F.Var(TEXT("PlayerBridges")));
            F.ForEach(PSKeys, [&](const FK2Val&, const FK2Val& PS) {
                FK2Val RK;
                F.SelfCall(TEXT("ResolvePlayerKeyForPS"), { FK2Arg::Named(TEXT("TargetPS"), PS), FK2Arg::Out(RK, TEXT("PlayerKey")) });
                F.If(RK == K, [&] {
                    FK2Val Br;
                    FK2Val HasBr = F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br);
                    F.IfAnd({ [&] { return HasBr; }, [&] { return Br.IsValidObj(); } }, [&] {
                        F.CallOn(Br, BridgeClass, TEXT("Client_NotifyLiverLevelUp"), {
                            FK2Arg::Named(TEXT("OldLevel"), OldLv),   FK2Arg::Named(TEXT("NewLevel"), NewLv),
                            FK2Arg::Named(TEXT("OldAlcMax"), OldAM),  FK2Arg::Named(TEXT("NewAlcMax"), NewAM),
                            FK2Arg::Named(TEXT("OldHandLim"), OldHL), FK2Arg::Named(TEXT("NewHandLim"), NewHL),
                            FK2Arg::Named(TEXT("OldTricks"), OldTC),  FK2Arg::Named(TEXT("NewTricks"), NewTC),
                            FK2Arg::Named(TEXT("OldLP"), OldLP),      FK2Arg::Named(TEXT("NewLP"), NewLP),
                            FK2Arg::Named(TEXT("OldSoulCap"), OldSC), FK2Arg::Named(TEXT("NewSoulCap"), NewSC),
                        });
                    });
                });
            });
        });

        F.Set(TEXT("NewTotalXP"),    F.Var(TEXT("NewXP")));
        F.Set(TEXT("NewLevel"),      NewLv);
        F.Set(TEXT("NewAlcoholMax"), NewAM);
        F.Set(TEXT("NewTrickCount"), NewTC);
        F.Set(TEXT("NewHandLimit"),  NewHL);
        F.End();
    }

    // 6. Penalties: GetPlayerRoundPenalties, AddPlayerRunAlcPenalty, AddPlayerRoundAlcPenalty, ClearPlayerRoundAlcPenalty, SetPlayerRoundPenalties
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerRoundPenalties"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("Penalty"), IntT),
            FK2ParamSpec::Out(TEXT("IcepickCount"), IntT),
            FK2ParamSpec::Out(TEXT("bIronWillBlocked"), BoolT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.Set(TEXT("Penalty"),          MapGetInt(F, TEXT("PlayerRunAlcPenaltyByKey"), K) + MapGetInt(F, TEXT("PlayerRoundAlcPenaltyByKey"), K));
        F.Set(TEXT("IcepickCount"),     MapGetInt(F, TEXT("PlayerIcepickCountByKey"), K));
        F.Set(TEXT("bIronWillBlocked"), MapGetBool(F, TEXT("PlayerIronWillBlockedByKey"), K));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AddPlayerRunAlcPenalty"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::In(TEXT("Delta"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.MapAdd(F.Var(TEXT("PlayerRunAlcPenaltyByKey")), K, MapGetInt(F, TEXT("PlayerRunAlcPenaltyByKey"), K) + F.Param(TEXT("Delta")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AddPlayerRoundAlcPenalty"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::In(TEXT("Delta"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.MapAdd(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")), K, MapGetInt(F, TEXT("PlayerRoundAlcPenaltyByKey"), K) + F.Param(TEXT("Delta")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearPlayerRoundAlcPenalty"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.MapAdd(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")), K, F.Int(0));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SetPlayerRoundPenalties"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::In(TEXT("Penalty"), IntT),
            FK2ParamSpec::In(TEXT("IcepickCount"), IntT),
            FK2ParamSpec::In(TEXT("bIronWillBlocked"), BoolT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.MapAdd(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")), K, F.Param(TEXT("Penalty")));
        F.MapAdd(F.Var(TEXT("PlayerIcepickCountByKey")),    K, F.Param(TEXT("IcepickCount")));
        F.MapAdd(F.Var(TEXT("PlayerIronWillBlockedByKey")), K, F.Param(TEXT("bIronWillBlocked")));
        F.End();
    }

    // 7. GetPlayerSkillRank / SetPlayerSkillRank
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerSkillRank"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::Out(TEXT("Rank"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        FK2Val CK = K + F.Str(TEXT(":")) + I2S(F, F.Param(TEXT("SkillID")));
        F.Set(TEXT("Rank"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { MapGetInt(F, TEXT("PlayerCardRankByKey"), CK), F.Int(0), F.Int(3) }));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SetPlayerSkillRank"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::In(TEXT("SkillID"), IntT), FK2ParamSpec::In(TEXT("Rank"), IntT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        FK2Val CK = K + F.Str(TEXT(":")) + I2S(F, F.Param(TEXT("SkillID")));
        F.MapAdd(F.Var(TEXT("PlayerCardRankByKey")), CK, F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Rank")), F.Int(0), F.Int(3) }));
        F.End();
    }

    // 8. GetPlayerHandArrays / SetPlayerHandArrays
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerHandArrays"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("Cards"),  IntArrT),
            FK2ParamSpec::Out(TEXT("Sealed"), BoolArrT),
            FK2ParamSpec::Out(TEXT("Remain"), IntArrT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        FK2Val CStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), { MapGetStr(F, TEXT("PlayerHandCardsByKey"), K),  F.Str(TEXT(",")), F.Bool(true) });
        FK2Val SStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), { MapGetStr(F, TEXT("PlayerHandSealedByKey"), K), F.Str(TEXT(",")), F.Bool(true) });
        FK2Val RStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), { MapGetStr(F, TEXT("PlayerHandRemainByKey"), K), F.Str(TEXT(",")), F.Bool(true) });
        F.ForEach(CStr, [&](const FK2Val& Idx, const FK2Val& Item) {
            F.ArrAdd(F.Var(TEXT("Cards")), S2I(F, Item));
            F.IfElse(Idx < F.ArrLen(SStr), [&] {
                F.ArrAdd(F.Var(TEXT("Sealed")), F.ArrGet(SStr, Idx) == F.Str(TEXT("1")));
            }, [&] {
                F.ArrAdd(F.Var(TEXT("Sealed")), F.Bool(false));
            });
            F.IfElse(Idx < F.ArrLen(RStr), [&] {
                F.ArrAdd(F.Var(TEXT("Remain")), S2I(F, F.ArrGet(RStr, Idx)));
            }, [&] {
                F.ArrAdd(F.Var(TEXT("Remain")), F.Int(0));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SetPlayerHandArrays"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::In(TEXT("Cards"),  IntArrT),
            FK2ParamSpec::In(TEXT("Sealed"), BoolArrT),
            FK2ParamSpec::In(TEXT("Remain"), IntArrT),
        });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.DeclareLocal(TEXT("CS"), FK2Emitter::PinArray(StrT));
        F.DeclareLocal(TEXT("SS"), FK2Emitter::PinArray(StrT));
        F.DeclareLocal(TEXT("RS"), FK2Emitter::PinArray(StrT));
        F.ForEach(F.Param(TEXT("Cards")), [&](const FK2Val& Idx, const FK2Val& CardID) {
            F.ArrAdd(F.Var(TEXT("CS")), I2S(F, CardID));
            F.IfElse(Idx < F.ArrLen(F.Param(TEXT("Sealed"))), [&] {
                F.ArrAdd(F.Var(TEXT("SS")), SelS(F, F.ArrGet(F.Param(TEXT("Sealed")), Idx), F.Str(TEXT("1")), F.Str(TEXT("0"))));
            }, [&] { F.ArrAdd(F.Var(TEXT("SS")), F.Str(TEXT("0"))); });
            F.IfElse(Idx < F.ArrLen(F.Param(TEXT("Remain"))), [&] {
                F.ArrAdd(F.Var(TEXT("RS")), I2S(F, F.ArrGet(F.Param(TEXT("Remain")), Idx)));
            }, [&] { F.ArrAdd(F.Var(TEXT("RS")), F.Str(TEXT("0"))); });
        });
        F.MapAdd(F.Var(TEXT("PlayerHandCardsByKey")),       K, F.Call(UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"), { F.Var(TEXT("CS")), F.Str(TEXT(",")) }));
        F.MapAdd(F.Var(TEXT("PlayerHandSealedByKey")),      K, F.Call(UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"), { F.Var(TEXT("SS")), F.Str(TEXT(",")) }));
        F.MapAdd(F.Var(TEXT("PlayerHandRemainByKey")),      K, F.Call(UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"), { F.Var(TEXT("RS")), F.Str(TEXT(",")) }));
        F.MapAdd(F.Var(TEXT("PlayerHandInitializedByKey")), K, F.Bool(true));
        F.End();
    }

    // 9. InitPlayerHandIfEmpty(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("InitPlayerHandIfEmpty"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        FK2Val InitV;
        FK2Val HasInit = F.MapTryGet(F.Var(TEXT("PlayerHandInitializedByKey")), K, InitV);
        FK2Val Already = F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), { HasInit, InitV });
        F.If(!Already, [&] {
            F.IfElse(F.Var(TEXT("DeckAndRules")).IsValidObj(), [&] {
                FK2Val XP; F.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Out(XP, TEXT("TotalXP")) });
                FK2Val Trk, HLim;
                F.Call(MathClass, TEXT("CalcLiverLevelFromXP"), {
                    FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                    FK2Arg::Out(Trk, TEXT("TrickCount")), FK2Arg::Out(HLim, TEXT("HandLimit")),
                });
                F.DeclareLocal(TEXT("SHLimB"), IntT); F.Set(TEXT("SHLimB"), F.Int(0));
                F.DeclareLocal(TEXT("SDrawB"), IntT); F.Set(TEXT("SDrawB"), F.Int(0));
                F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] {
                    FK2Val HB, DB;
                    F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), SoulMgrClass, TEXT("GetPlayerSoulStatBonuses"), {
                        FK2Arg::Named(TEXT("PlayerKey"), K),
                        FK2Arg::Out(HB, TEXT("HandLimitBonus")), FK2Arg::Out(DB, TEXT("BlessedDrawBonus")),
                    });
                    F.Set(TEXT("SHLimB"), HB); F.Set(TEXT("SDrawB"), DB);
                });
                FK2Val InitC;
                F.CallOn(F.Var(TEXT("DeckAndRules")), DeckClass, TEXT("BuildInitialHand"), {
                    FK2Arg::Named(TEXT("TrickCount"),      Trk),
                    FK2Arg::Named(TEXT("TrickCountBonus"), F.Var(TEXT("SDrawB"))),
                    FK2Arg::Named(TEXT("HandLimit"),       HLim + F.Var(TEXT("SHLimB"))),
                    FK2Arg::Out(InitC, TEXT("InitialCards")),
                });
                F.DeclareLocal(TEXT("InitS"), BoolArrT);
                F.DeclareLocal(TEXT("InitR"), IntArrT);
                F.ForRange(F.Int(0), F.ArrLen(InitC), [&](const FK2Val&) {
                    F.ArrAdd(F.Var(TEXT("InitS")), F.Bool(false));
                    F.ArrAdd(F.Var(TEXT("InitR")), F.Int(0));
                });
                F.SelfCall(TEXT("SetPlayerHandArrays"), {
                    FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Named(TEXT("Cards"), InitC),
                    FK2Arg::Named(TEXT("Sealed"), F.Var(TEXT("InitS"))), FK2Arg::Named(TEXT("Remain"), F.Var(TEXT("InitR"))),
                });
            }, [&] {
                F.Print(F.Str(TEXT("[DGR ERROR] InitPlayerHandIfEmpty: DeckAndRules is invalid, skipping hand init")), false);
            });
        });
        F.End();
    }

    // 10. MarkPlayerParticipatedInRound(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("MarkPlayerParticipatedInRound"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        F.MapAdd(F.Var(TEXT("PlayerParticipatedRoundByKey")), K, F.Bool(true));
        F.End();
    }

    // 11. AwardVictoryToParticipants(RewardCoins, WonLevel)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AwardVictoryToParticipants"), Diag, {
            FK2ParamSpec::In(TEXT("RewardCoins"), IntT),
            FK2ParamSpec::In(TEXT("WonLevel"), IntT),
        });
        FK2Val Keys = F.MapKeys(F.Var(TEXT("PlayerParticipatedRoundByKey")));
        F.ForEach(Keys, [&](const FK2Val&, const FK2Val& CK) {
            F.If(MapGetBool(F, TEXT("PlayerParticipatedRoundByKey"), CK), [&] {
                F.DeclareLocal(TEXT("PRew"), IntT); F.Set(TEXT("PRew"), F.Param(TEXT("RewardCoins")));
                F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] {
                    FK2Val Mult = F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), SoulMgrClass, TEXT("GetPlayerVictoryCoinMult"),
                                           { FK2Arg::Named(TEXT("PlayerKey"), CK) });
                    FK2Val RewF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Param(TEXT("RewardCoins")) });
                    F.Set(TEXT("PRew"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { RewF * Mult }));
                });
                FK2Val CurC;
                F.SelfCall(TEXT("GetPlayerCoins"), { FK2Arg::Named(TEXT("PlayerKey"), CK), FK2Arg::Out(CurC, TEXT("Coins")) });
                F.MapAdd(F.Var(TEXT("PlayerParticipatedWonByKey")), CK, F.Bool(true));
                F.SelfCall(TEXT("SetPlayerCoins"), {
                    FK2Arg::Named(TEXT("PlayerKey"), CK), FK2Arg::Named(TEXT("NewCoins"), CurC + F.Var(TEXT("PRew"))),
                });
            });
        });
        F.MapClear(F.Var(TEXT("PlayerParticipatedRoundByKey")));
        F.End();
    }

    // 12. ClearAllPlayersRoundPenalties / 13. ClearAllRoundParticipationFlags / 14. InitAllPaidPlayersHands
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearAllPlayersRoundPenalties"), Diag);
        F.MapClear(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")));
        F.MapClear(F.Var(TEXT("PlayerIcepickCountByKey")));
        F.MapClear(F.Var(TEXT("PlayerIronWillBlockedByKey")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearAllRoundParticipationFlags"), Diag);
        F.MapClear(F.Var(TEXT("PlayerParticipatedRoundByKey")));
        F.MapClear(F.Var(TEXT("PlayerParticipatedWonByKey")));
        F.MapClear(F.Var(TEXT("PlayerHandCardsByKey")));
        F.MapClear(F.Var(TEXT("PlayerHandSealedByKey")));
        F.MapClear(F.Var(TEXT("PlayerHandRemainByKey")));
        F.MapClear(F.Var(TEXT("PlayerHandInitializedByKey")));
        FK2Val Brs = F.MapValues(F.Var(TEXT("PlayerBridges")));
        F.ForEach(Brs, [&](const FK2Val&, const FK2Val& Br) {
            F.If(Br.IsValidObj(), [&] { F.ExtSet(Br, BridgeClass, TEXT("bParticipatedInWonRound"), F.Bool(false)); });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("InitAllPaidPlayersHands"), Diag);
        FK2Val Keys = F.MapKeys(F.Var(TEXT("PlayerHasPaidEntryByKey")));
        F.ForEach(Keys, [&](const FK2Val&, const FK2Val& CK) {
            FK2Val PaidV;
            FK2Val Has = F.MapTryGet(F.Var(TEXT("PlayerHasPaidEntryByKey")), CK, PaidV);
            F.IfAnd({ [&] { return Has; }, [&] { return PaidV; } }, [&] {
                F.SelfCall(TEXT("InitPlayerHandIfEmpty"), { FK2Arg::Named(TEXT("PlayerKey"), CK) });
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

bool AddCombatAndEconomyServerHandlers(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatCtrlClass,
                                       UClass* BridgeClass, UClass* MathClass, UClass* CounterClass,
                                       FString& OutErr) {
    FK2Diag Diag;
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType PST     = FK2Emitter::PinObject(APlayerState::StaticClass());

    // 1. Server_HandleConfirmEntryPaid(RequesterPS)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleConfirmEntryPaid"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.If(PS.IsValidObj(), [&] {
            FK2Val RegK;
            FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
            F.IfElse(HasK, [&] {
                F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                F.IfElse(MapGetBool(F, TEXT("PlayerHasPaidEntryByKey"), RegK), [&] {
                    F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                }, [&] {
                    FK2Val Grant;
                    F.Call(MathClass, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(Grant, TEXT("EntryGrantHellCoins")) });
                    F.MapAdd(F.Var(TEXT("PlayerHasPaidEntryByKey")), RegK, F.Bool(true));
                    FK2Val CurC;
                    F.SelfCall(TEXT("GetPlayerCoins"), { FK2Arg::Named(TEXT("PlayerKey"), RegK), FK2Arg::Out(CurC, TEXT("Coins")) });
                    F.SelfCall(TEXT("SetPlayerCoins"), { FK2Arg::Named(TEXT("PlayerKey"), RegK), FK2Arg::Named(TEXT("NewCoins"), CurC + Grant) });
                    F.SelfCall(TEXT("InitPlayerHandIfEmpty"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                });
                FK2Val Br;
                FK2Val HasBr = F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br);
                F.IfAnd({ [&] { return HasBr; }, [&] { return Br.IsValidObj(); } }, [&] {
                    F.CallOn(Br, BridgeClass, TEXT("Client_RefreshBarMenuPanel"));
                });
                F.IfAnd({ [&] { return !F.Var(TEXT("bRoundActive")); }, [&] { return F.Var(TEXT("PendingStartRequesterPS")) == PS; } }, [&] {
                    F.Set(TEXT("PendingStartRequesterPS"), F.NullObj(APlayerState::StaticClass()));
                    F.SelfCall(TEXT("Server_HandleStartOrContinueRequest"), {
                        FK2Arg::Named(TEXT("RequesterPS"), PS),
                        FK2Arg::Named(TEXT("bRequestedHardMode"), F.Var(TEXT("bPendingStartHardMode"))),
                    });
                });
            }, [&] {
                F.Print(F.Str(TEXT("[DGR ERROR] Server_HandleConfirmEntryPaid rejected: PlayerKey not registered for RequesterPS")), false);
                FK2Val Br;
                FK2Val HasBr = F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br);
                F.IfAnd({ [&] { return HasBr; }, [&] { return Br.IsValidObj(); } }, [&] {
                    F.CallOn(Br, BridgeClass, TEXT("Client_CancelEntryPayment"), {
                        FK2Arg::Named(TEXT("Reason"), F.Str(TEXT("Ошибка регистрации профиля — оплата входа возвращена"))),
                    });
                });
            });
        });
        F.End();
    }

    auto WithValidatedOwner = [&](FK2Builder& F, const FK2Val& PS, TFunctionRef<void(const FK2Val& BC)> Body) {
        F.IfAnd({ [&] { return PS.IsValidObj(); }, [&] { return F.Var(TEXT("SeatController")).IsValidObj(); } }, [&] {
            FK2Val Seated = F.ExtGet(F.Var(TEXT("SeatController")), SeatCtrlClass, TEXT("SeatedCharacter"));
            F.If(Seated.IsValidObj(), [&] {
                FK2Val SeatPS = F.ExtGet(Seated, APawn::StaticClass(), TEXT("PlayerState"));
                FK2Val RegK;
                FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
                F.IfAnd({
                    [&] { return SeatPS == PS; },
                    [&] { return F.Var(TEXT("BattleCore")).IsValidObj(); },
                    [&] { return HasK; },
                }, [&] {
                    FK2Val BC = F.Var(TEXT("BattleCore"));
                    F.ExtSet(BC, CoreClass, TEXT("ActivePlayerKey"), RegK);
                    Body(BC);
                });
            });
        });
    };

    auto ClearHoverIfCounterValid = [&](FK2Builder& F) {
        F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetHoveredGlass"), {
                FK2Arg::Named(TEXT("HoveredIdx"), F.Int(-1)),
                FK2Arg::Named(TEXT("Selected0Idx"), F.Int(-1)),
            });
        });
    };

    // 2..6. Simple combat handlers
    struct FSimpleH { const TCHAR* GMFn; const TCHAR* CoreFn; bool bClrHover; };
    for (const FSimpleH& H : {
        FSimpleH{ TEXT("Server_HandlePlayBoard"),            TEXT("PlayBoard"),            true },
        FSimpleH{ TEXT("Server_HandleProceedToSelectGlass"), TEXT("ProceedToSelectGlass"), false },
        FSimpleH{ TEXT("Server_HandleRerollBoard"),          TEXT("RerollBoard"),          false },
        FSimpleH{ TEXT("Server_HandleAcceptSuggestedRule"),  TEXT("AcceptSuggestedRule"),  false },
        FSimpleH{ TEXT("Server_HandleRerollSuggestedRule"),  TEXT("RerollSuggestedRule"),  false },
    }) {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, H.GMFn, Diag, { FK2ParamSpec::In(TEXT("RequesterPS"), PST) });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& BC) {
            F.CallOn(BC, CoreClass, H.CoreFn);
            if (H.bClrHover) ClearHoverIfCounterValid(F);
        });
        F.End();
    }

    // 7. Server_HandleUseTrickCard
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleUseTrickCard"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("HandIndex"), IntT),
            FK2ParamSpec::In(TEXT("TargetGlassIdx"), IntT),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& BC) {
            F.CallOn(BC, CoreClass, TEXT("UseTrickCard"), {
                FK2Arg::Named(TEXT("HandIndex"),      F.Param(TEXT("HandIndex"))),
                FK2Arg::Named(TEXT("TargetGlassIdx"), F.Param(TEXT("TargetGlassIdx"))),
            });
        });
        F.End();
    }

    // 7b. Server_HandleDiscardCards
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDiscardCards"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("DiscardIndices"), IntArrT),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& BC) {
            F.CallOn(BC, CoreClass, TEXT("DiscardCardsFromHand"), {
                FK2Arg::Named(TEXT("DiscardIndices"), F.Param(TEXT("DiscardIndices"))),
            });
        });
        F.End();
    }

    // 8. Server_HandleSelectGlass
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSelectGlass"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("GlassIdx0"), IntT),
            FK2ParamSpec::In(TEXT("GlassIdx1"), IntT),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& BC) {
            F.CallOn(BC, CoreClass, TEXT("SubmitPlayerGlassChoice"), {
                FK2Arg::Named(TEXT("GlassIdx0"), F.Param(TEXT("GlassIdx0"))),
                FK2Arg::Named(TEXT("GlassIdx1"), F.Param(TEXT("GlassIdx1"))),
            });
            ClearHoverIfCounterValid(F);
        });
        F.End();
    }

    // 8b. Server_HandleSetHoveredGlass
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSetHoveredGlass"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("HoveredIdx"), IntT),
            FK2ParamSpec::In(TEXT("Selected0Idx"), IntT),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val&) {
            F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetHoveredGlass"), {
                    FK2Arg::Named(TEXT("HoveredIdx"),   F.Param(TEXT("HoveredIdx"))),
                    FK2Arg::Named(TEXT("Selected0Idx"), F.Param(TEXT("Selected0Idx"))),
                });
                F.IfOr({ [&] { return F.Param(TEXT("HoveredIdx")) >= F.Int(0); },
                         [&] { return F.Param(TEXT("Selected0Idx")) >= F.Int(0); } }, [&] {
                    F.SelfCall(TEXT("NotifyCounterAction"));
                });
            });
        });
        F.End();
    }

    // 9. Server_HandleStandUp (safe window: BattlePhase == 1)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleStandUp"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& BC) {
            F.If(F.ExtGet(BC, CoreClass, TEXT("BattlePhase")) == F.Int(1), [&] {
                ClearHoverIfCounterValid(F);
                F.CallOn(F.Var(TEXT("SeatController")), SeatCtrlClass, TEXT("UnseatCurrentPlayer"));
                F.SelfCall(TEXT("SyncActivePlayerHUDState"));
            });
        });
        F.End();
    }

    // 10. Server_HandleSetChoiceHandState
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSetChoiceHandState"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("ChoiceGestureId"), NameT),
        });
        WithValidatedOwner(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val&) {
            F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("SeatController")), SeatCtrlClass, TEXT("Multicast_SetChoiceHandState"), {
                    FK2Arg::Named(TEXT("ChoiceGestureId"), F.Param(TEXT("ChoiceGestureId"))),
                });
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
