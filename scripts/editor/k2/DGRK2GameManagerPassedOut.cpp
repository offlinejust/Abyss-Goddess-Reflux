#include "DGRK2GameManagerInternal.h"

#include "CharacterIntoxicationComponent.h"
#include "FSDGameState.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"

namespace DGRK2 {

void AddGMIntoxAndPassedOutFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType VecT  = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType PST   = FK2Emitter::PinObject(APlayerState::StaticClass());
    UEnum* StEnum = StaticEnum<ECharacterState>();

    // 1. SetPlayerCounterIntoxicationMode(TargetChar, bAtCounter)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SetPlayerCounterIntoxicationMode"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("bAtCounter"), BoolT),
        });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                F.CallOn(IC, C.Intox, TEXT("SetDGRCounterMode"), { FK2Arg::Named(TEXT("bInAtCounter"), F.Param(TEXT("bAtCounter"))) });
            });
        });
        F.End();
    }

    // 2. ApplyNonCombatAlcoholMaxReduction(TargetChar, CurrentAlcohol, NewAlcoholMax) -> ClampedAlcohol
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ApplyNonCombatAlcoholMaxReduction"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("NewAlcoholMax"), IntT), FK2ParamSpec::Out(TEXT("ClampedAlcohol"), IntT),
        });
        F.Set(TEXT("ClampedAlcohol"), F.Int(0));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                FK2Val Clmp;
                F.CallOn(IC, C.Intox, TEXT("ClampNonCombatAlcoholReduction"), {
                    FK2Arg::Named(TEXT("CurrentAlcohol"), F.Param(TEXT("CurrentAlcohol"))),
                    FK2Arg::Named(TEXT("NewAlcoholMax"),  F.Param(TEXT("NewAlcoholMax"))),
                    FK2Arg::Out(Clmp, TEXT("ClampedAlcohol")),
                });
                F.Set(TEXT("ClampedAlcohol"), Clmp);
                F.CallOn(IC, C.Intox, TEXT("SyncDGRAlcohol"), {
                    FK2Arg::Named(TEXT("CurrentAlcohol"), F.Var(TEXT("ClampedAlcohol"))),
                    FK2Arg::Named(TEXT("AlcoholMax"),     F.Param(TEXT("NewAlcoholMax"))),
                    FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
                });
            });
        });
        F.End();
    }

    // 3. GetSafeFallLocation(SlotIndex) -> FVector (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetSafeFallLocation"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIndex"), IntT),
        }, &VecT, NAME_None, FUNC_BlueprintPure);
        auto MkV = [&](float X, float Y, float Z) {
            return F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(X), F.Float(Y), F.Float(Z) });
        };
        FK2Val S = F.Param(TEXT("SlotIndex"));
        FK2Val V = GMSelVec(F, S == F.Int(3), MkV(2560.f, -470.f, -625.f),
                            GMSelVec(F, S == F.Int(2), MkV(2480.f, -540.f, -625.f),
                                     GMSelVec(F, S == F.Int(1), MkV(2120.f, -450.f, -625.f), MkV(2170.f, -540.f, -625.f))));
        F.Return(V);
        F.End();
    }

    // 4. IsPlayerDownedInGame(PlayerKey) -> bIsDowned (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("IsPlayerDownedInGame"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::Out(TEXT("bIsDowned"), BoolT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        F.Set(TEXT("bIsDowned"), F.ArrContains(F.Var(TEXT("DownedInGamePlayers")), F.Param(TEXT("PlayerKey"))));
        F.End();
    }

    // 5. HasAnyDownedPlayerAvailableLP() -> bHasLP (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("HasAnyDownedPlayerAvailableLP"), Diag, {
            FK2ParamSpec::Out(TEXT("bHasLP"), BoolT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        F.Set(TEXT("bHasLP"), F.Bool(false));
        F.ForEach(F.Var(TEXT("DownedInGamePlayers")), [&](const FK2Val&, const FK2Val& Key) {
            FK2Val LP, Blk;
            FK2Val HasLP  = F.MapTryGet(F.Var(TEXT("PlayerCurrentLPByKey")), Key, LP);
            FK2Val HasBlk = F.MapTryGet(F.Var(TEXT("PlayerIronWillBlockedByKey")), Key, Blk);
            FK2Val CanIW  = F.BoolAnd(F.BoolAnd(HasLP, LP > F.Int(0)), !F.BoolAnd(HasBlk, Blk));
            F.If(CanIW, [&] { F.Set(TEXT("bHasLP"), F.Bool(true)); F.Break(); });
        });
        F.End();
    }

    // 6. IsAllPlayersPassedOut() -> bAllPassedOut (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("IsAllPlayersPassedOut"), Diag, {
            FK2ParamSpec::Out(TEXT("bAllPassedOut"), BoolT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        F.Set(TEXT("bAllPassedOut"), F.Bool(false));
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            FK2Val Chars = F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters"));
            F.If(F.ArrLen(Chars) > F.Int(0), [&] {
                F.Set(TEXT("bAllPassedOut"), F.Bool(true));
                F.ForEach(Chars, [&](const FK2Val&, const FK2Val& Ch) {
                    F.If(Ch.IsValidObj(), [&] {
                        FK2Val St = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"));
                        F.If(St != F.Enum(StEnum, (int64)ECharacterState::PassedOut), [&] {
                            F.Set(TEXT("bAllPassedOut"), F.Bool(false));
                            F.Break();
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 7. CancelWipeCountdown()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("CancelWipeCountdown"), Diag);
        F.Set(TEXT("bWipeCountdownActive"),   F.Bool(false));
        F.Set(TEXT("WipeCountdownRemaining"), F.Float(0.0f));
        F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearAndInvalidateTimerHandle"), {
            FK2Arg::Named(TEXT("Handle"), F.Var(TEXT("WipeCountdownHandle"))),
        });
        F.End();
    }

    // 8. AllocateSafeFallSlot(PlayerKey) -> AssignedSlot
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AllocateSafeFallSlot"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::Out(TEXT("AssignedSlot"), IntT),
        });
        F.Set(TEXT("AssignedSlot"), F.Int(0));
        FK2Val Ex;
        F.IfElse(F.MapTryGet(F.Var(TEXT("DownedFallSlotByKey")), F.Param(TEXT("PlayerKey")), Ex), [&] {
            F.Set(TEXT("AssignedSlot"), Ex);
        }, [&] {
            FK2Val Used = F.MapValues(F.Var(TEXT("DownedFallSlotByKey")));
            F.ForRange(F.Int(0), F.Int(4), [&](const FK2Val& Cand) {
                F.If(!F.ArrContains(Used, Cand), [&] { F.Set(TEXT("AssignedSlot"), Cand); F.Break(); });
            });
            F.MapAdd(F.Var(TEXT("DownedFallSlotByKey")), F.Param(TEXT("PlayerKey")), F.Var(TEXT("AssignedSlot")));
        });
        F.End();
    }

    // 9. BustPlayerInGame(TargetChar, PlayerKey) -> AssignedSlot
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("BustPlayerInGame"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("AssignedSlot"), IntT),
        });
        F.Set(TEXT("AssignedSlot"), F.Int(-1));
        FK2Val Ch = F.Param(TEXT("TargetChar")), Key = F.Param(TEXT("PlayerKey"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val SC = F.Var(TEXT("SeatController"));
            F.IfAnd({ [&] { return SC.IsValidObj(); }, [&] { return F.ExtGet(SC, C.Seat, TEXT("SeatedCharacter")) == Ch; } }, [&] {
                F.CallOn(SC, C.Seat, TEXT("UnseatCurrentPlayer"));
            });
            F.SelfCall(TEXT("SetPlayerCounterIntoxicationMode"), {
                FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("bAtCounter"), F.Bool(false)),
            });
            F.Set(TEXT("CounterHolderPlayerId"), Key);
            F.Set(TEXT("CounterHolderFallTime"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")));
            F.ArrAddUnique(F.Var(TEXT("DownedInGamePlayers")), Key);
            FK2Val Slot;
            F.SelfCall(TEXT("AllocateSafeFallSlot"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Slot, TEXT("AssignedSlot")) });
            F.Set(TEXT("AssignedSlot"), Slot);
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                FK2Val MaxA = F.ExtGet(IC, C.Intox, TEXT("DGRPlayerAlcoholMax"));
                F.CallOn(IC, C.Intox, TEXT("SyncDGRAlcohol"), {
                    FK2Arg::Named(TEXT("CurrentAlcohol"), MaxA), FK2Arg::Named(TEXT("AlcoholMax"), MaxA),
                    FK2Arg::Named(TEXT("bIsBust"), F.Bool(true)),
                });
            });
            FK2Val FallLoc = F.SelfCall(TEXT("GetSafeFallLocation"), { FK2Arg::Named(TEXT("SlotIndex"), F.Var(TEXT("AssignedSlot"))) });
            F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                FK2Arg::Named(TEXT("NewLocation"), FallLoc), FK2Arg::Named(TEXT("bSweep"), F.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
            });
            F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                FK2Arg::Named(TEXT("NewState"), F.Enum(StEnum, (int64)ECharacterState::PassedOut)),
            });
            FK2Val Us = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
            F.If(Us.IsValidObj(), [&] {
                F.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), F.Bool(false)) });
            });
            F.SelfCall(TEXT("SyncActivePlayerHUDState"));
        });
        F.End();
    }

    // 10. TriggerRunDefeat(bUseMedBay)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("TriggerRunDefeat"), Diag, { FK2ParamSpec::In(TEXT("bUseMedBay"), BoolT) });
        F.SelfCall(TEXT("CancelWipeCountdown"));
        F.SelfCall(TEXT("ResetRunProgressPreserveMeta"));
        F.Set(TEXT("bInDGRGame"), F.Bool(false));
        F.Set(TEXT("LastDefeatUsedMedBay"), F.Param(TEXT("bUseMedBay")));
        F.Set(TEXT("DefeatTriggerCount"), F.Var(TEXT("DefeatTriggerCount")) + F.Int(1));
        F.MapClear(F.Var(TEXT("LastTrackedIntoxPctByKey")));
        F.MapClear(F.Var(TEXT("LastTrackedIntoxTimeByKey")));

        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        F.CallOn(IC, C.Intox, TEXT("SetDGRRoundActive"), { FK2Arg::Named(TEXT("bInActive"), F.Bool(false)) });
                    });
                    F.IfElse(F.Param(TEXT("bUseMedBay")), [&] {
                        F.If(F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCurrentState")) == F.Enum(StEnum, (int64)ECharacterState::PassedOut), [&] {
                            FK2Val Us = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
                            F.If(Us.IsValidObj(), [&] { F.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), F.Bool(true)) }); });
                            FK2Val IC = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent"));
                            F.If(IC.IsValidObj(), [&] { F.CallOn(IC, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication")); });
                            FK2Val POComp = F.CallOn(Ch, AActor::StaticClass(), TEXT("GetComponentByClass"), { F.Cls(C.PassedOut) });
                            F.TryCast(POComp, C.PassedOut, [&](const FK2Val& PO) { F.CallOn(PO, C.PassedOut, TEXT("ExecuteMedBaySequence")); });
                        });
                    }, [&] {
                        FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                        FK2Val Down; F.SelfCall(TEXT("IsPlayerDownedInGame"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Down, TEXT("bIsDowned")) });
                        F.If(Down, [&] {
                            FK2Val Us = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
                            F.If(Us.IsValidObj(), [&] { F.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), F.Bool(true)) }); });
                            F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), { FK2Arg::Named(TEXT("NewState"), F.Enum(StEnum, (int64)ECharacterState::Walking)) });
                            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                                FK2Val MaxA = F.ExtGet(IC, C.Intox, TEXT("DGRPlayerAlcoholMax"));
                                F.CallOn(IC, C.Intox, TEXT("SyncDGRAlcohol"), {
                                    FK2Arg::Named(TEXT("CurrentAlcohol"), MaxA), FK2Arg::Named(TEXT("AlcoholMax"), MaxA),
                                    FK2Arg::Named(TEXT("bIsBust"), F.Bool(false)),
                                });
                            });
                        });
                    });
                });
            });
        });

        F.ArrClear(F.Var(TEXT("DownedInGamePlayers")));
        F.MapClear(F.Var(TEXT("DownedFallSlotByKey")));
        F.Set(TEXT("CounterHolderPlayerId"), F.Str(TEXT("")));
        F.SelfCall(TEXT("EndRoundToSideA"));
        F.Set(TEXT("bRunInProgress"),  F.Bool(false));
        F.Set(TEXT("bInIntermission"), F.Bool(false));
        FK2Val FB = F.Var(TEXT("FemmeBillboard"));
        F.If(FB.IsValidObj(), [&] {
            F.CallOn(FB, C.Femme, TEXT("ReturnFromBackroom"), { FK2Arg::Named(TEXT("bEnterCombatOnArrival"), F.Bool(false)) });
        });
        F.End();
    }

    // 11. HandlePlayerDisconnectedDuringWipe(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("HandlePlayerDisconnectedDuringWipe"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        F.ArrRemoveItem(F.Var(TEXT("DownedInGamePlayers")), F.Param(TEXT("PlayerKey")));
        F.MapRemove(F.Var(TEXT("DownedFallSlotByKey")), F.Param(TEXT("PlayerKey")));
        FK2Val AllPO, HasLP;
        F.SelfCall(TEXT("IsAllPlayersPassedOut"), { FK2Arg::Out(AllPO, TEXT("bAllPassedOut")) });
        F.SelfCall(TEXT("HasAnyDownedPlayerAvailableLP"), { FK2Arg::Out(HasLP, TEXT("bHasLP")) });
        F.If(F.BoolAnd(F.Var(TEXT("bWipeCountdownActive")), F.BoolAnd(AllPO, !HasLP)), [&] {
            F.SelfCall(TEXT("TriggerRunDefeat"), { FK2Arg::Named(TEXT("bUseMedBay"), F.Bool(true)) });
        });
        F.End();
    }

    // 12. OnPlayerSeatedAtCounter(SeatedChar)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("OnPlayerSeatedAtCounter"), Diag, { FK2ParamSpec::In(TEXT("SeatedChar"), CharT) });
        FK2Val Ch = F.Param(TEXT("SeatedChar"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
            F.IfElse(GMKeyNonEmpty(F, Key), [&] {
                F.Set(TEXT("CounterHolderPlayerId"), Key);
                F.Set(TEXT("CounterHolderFallTime"), F.Float(-1.0f));
                FK2Val BC = F.Var(TEXT("BattleCore"));
                F.If(BC.IsValidObj(), [&] {
                    F.ExtSet(BC, C.Core, TEXT("ActivePlayerKey"), Key);
                    FK2Val XP; F.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(XP, TEXT("TotalXP")) });
                    FK2Val AlcMax;
                    F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                        FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                        FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),
                    });
                    F.ExtSet(BC, C.Core, TEXT("PlayerAlcoholMax"), AlcMax);
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        F.CallOn(IC, C.Intox, TEXT("SetDGRBaseAlcoholMax"), { FK2Arg::Named(TEXT("BaseAlcoholMax"), AlcMax) });
                    });
                    FK2Val EffM; F.CallOn(BC, C.Core, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                    FK2Val CurA; F.SelfCall(TEXT("PullCurrentAlcoholFromDRG"), {
                        FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("AlcoholMax"), EffM), FK2Arg::Out(CurA, TEXT("CurrentAlcohol")),
                    });
                    F.ExtSet(BC, C.Core, TEXT("PlayerCurrentAlcohol"), CurA);
                    F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                });
            }, [&] { F.Print(F.Str(TEXT("[DGR WARNING] OnPlayerSeatedAtCounter: unregistered PlayerKey")), false); });
        });
        F.End();
    }

    // 13. CanPlayerActivateIronWill(PlayerKey) -> bCanActivate
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("CanPlayerActivateIronWill"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::Out(TEXT("bCanActivate"), BoolT),
        });
        FK2Val Key = F.Param(TEXT("PlayerKey"));
        FK2Val Down; F.SelfCall(TEXT("IsPlayerDownedInGame"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Down, TEXT("bIsDowned")) });
        FK2Val LP, Blk;
        FK2Val HasLP  = F.MapTryGet(F.Var(TEXT("PlayerCurrentLPByKey")), Key, LP);
        FK2Val HasBlk = F.MapTryGet(F.Var(TEXT("PlayerIronWillBlockedByKey")), Key, Blk);
        F.Set(TEXT("bCanActivate"), F.BoolAnd(Down, F.BoolAnd(F.BoolAnd(HasLP, LP > F.Int(0)), !F.BoolAnd(HasBlk, Blk))));
        F.End();
    }

    // 14. CanPlayerSurrender(PlayerKey) -> bCanSurrender
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("CanPlayerSurrender"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::Out(TEXT("bCanSurrender"), BoolT),
        });
        F.Set(TEXT("bCanSurrender"), F.Bool(false));
        FK2Val Key = F.Param(TEXT("PlayerKey"));
        FK2Val Down; F.SelfCall(TEXT("IsPlayerDownedInGame"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Down, TEXT("bIsDowned")) });
        F.If(F.BoolAnd(F.BoolAnd(F.Var(TEXT("bInDGRGame")), Key == F.Var(TEXT("CounterHolderPlayerId"))),
                       F.BoolAnd(GMKeyNonEmpty(F, Key), Down)), [&] {
            FK2Val AllPO; F.SelfCall(TEXT("IsAllPlayersPassedOut"), { FK2Arg::Out(AllPO, TEXT("bAllPassedOut")) });
            F.If(!AllPO, [&] {
                FK2Val SC = F.Var(TEXT("SeatController"));
                FK2Val HasSeated = F.Select(SC.IsValidObj(), BoolT,
                                            [&] { return F.ExtGet(SC, C.Seat, TEXT("SeatedCharacter")).IsValidObj(); },
                                            [&] { return F.Bool(false); });
                F.If(!HasSeated, [&] {
                    FK2Val SurDelay;
                    F.Call(C.Math, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(SurDelay, TEXT("SurrenderDelaySec")) });
                    FK2Val FallT = F.Var(TEXT("CounterHolderFallTime"));
                    FK2Val Elap  = F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")) - FallT;
                    F.Set(TEXT("bCanSurrender"), F.BoolAnd(FallT >= F.Float(0.0f), Elap >= SurDelay));
                });
            });
        });
        F.End();
    }

    // 15. WakeAllDownedInPlaceAt99() & GetPlayerCurrentLP(PlayerKey)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("WakeAllDownedInPlaceAt99"), Diag);
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                    FK2Val Down; F.SelfCall(TEXT("IsPlayerDownedInGame"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Down, TEXT("bIsDowned")) });
                    F.If(Down, [&] {
                        FK2Val Us = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
                        F.If(Us.IsValidObj(), [&] { F.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), F.Bool(true)) }); });
                        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), { FK2Arg::Named(TEXT("NewState"), F.Enum(StEnum, (int64)ECharacterState::Walking)) });
                        F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                            FK2Val MaxA = F.ExtGet(IC, C.Intox, TEXT("DGRPlayerAlcoholMax"));
                            F.CallOn(IC, C.Intox, TEXT("SyncDGRAlcohol"), {
                                FK2Arg::Named(TEXT("CurrentAlcohol"), MaxA), FK2Arg::Named(TEXT("AlcoholMax"), MaxA),
                                FK2Arg::Named(TEXT("bIsBust"), F.Bool(false)),
                            });
                        });
                    });
                });
            });
        });
        F.ArrClear(F.Var(TEXT("DownedInGamePlayers")));
        F.MapClear(F.Var(TEXT("DownedFallSlotByKey")));
        F.MapClear(F.Var(TEXT("PlayerIronWillBlockedByKey")));
        F.MapClear(F.Var(TEXT("PlayerIcepickCountByKey")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetPlayerCurrentLP"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT), FK2ParamSpec::Out(TEXT("CurrentLP"), IntT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val V; FK2Val Has = F.MapTryGet(F.Var(TEXT("PlayerCurrentLPByKey")), F.Param(TEXT("PlayerKey")), V);
        F.Set(TEXT("CurrentLP"), GMSelInt(F, Has, V, F.Int(0)));
        F.End();
    }

    // 16. Server_HandleActivateIronWill(RequesterPS) -> bActivated
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleActivateIronWill"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST), FK2ParamSpec::Out(TEXT("bActivated"), BoolT),
        });
        F.Set(TEXT("bActivated"), F.Bool(false));
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.If(PS.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(PS, APlayerState::StaticClass(), TEXT("PawnPrivate")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                FK2Val RawKey; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(RawKey, TEXT("PlayerKey")) });
                F.If(GMKeyNonEmpty(F, RawKey), [&] {
                    F.DeclareLocal(TEXT("Key"), StrT, &RawKey);
                    FK2Val Key = F.Var(TEXT("Key"));
                    FK2Val Can; F.SelfCall(TEXT("CanPlayerActivateIronWill"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Can, TEXT("bCanActivate")) });
                    F.If(Can, [&] {
                        F.SelfCall(TEXT("CancelWipeCountdown"));
                        F.ArrRemoveItem(F.Var(TEXT("DownedInGamePlayers")), Key);
                        F.MapRemove(F.Var(TEXT("DownedFallSlotByKey")), Key);
                        F.If(Key == F.Var(TEXT("CounterHolderPlayerId")), [&] { F.Set(TEXT("CounterHolderFallTime"), F.Float(-1.0f)); });
                        FK2Val LP; F.MapTryGet(F.Var(TEXT("PlayerCurrentLPByKey")), Key, LP);
                        FK2Val NewLP = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { LP - F.Int(1), F.Int(0) });
                        F.MapAdd(F.Var(TEXT("PlayerCurrentLPByKey")), Key, NewLP);
                        FK2Val IC = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent"));
                        F.If(IC.IsValidObj(), [&] { F.CallOn(IC, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication")); });
                        FK2Val Us = F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
                        F.If(Us.IsValidObj(), [&] { F.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), F.Bool(true)) }); });
                        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), { FK2Arg::Named(TEXT("NewState"), F.Enum(StEnum, (int64)ECharacterState::Walking)) });
                        F.SelfCall(TEXT("TrySpawnOrQueueCursedSoul"));
                        FK2Val BC = F.Var(TEXT("BattleCore"));
                        F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, C.Core, TEXT("ActivePlayerKey")) == Key; } }, [&] {
                            F.ExtSet(BC, C.Core, TEXT("PlayerCurrentAlcohol"), F.Int(0));
                        });
                        F.Set(TEXT("IronWillActivationCount"), F.Var(TEXT("IronWillActivationCount")) + F.Int(1));
                        F.Set(TEXT("bActivated"), F.Bool(true));
                    });
                });
            });
        });
        F.End();
    }

    // 17. Server_HandleSurrender(RequesterPS) -> bSurrendered
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSurrender"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST), FK2ParamSpec::Out(TEXT("bSurrendered"), BoolT),
        });
        F.Set(TEXT("bSurrendered"), F.Bool(false));
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.If(PS.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(PS, APlayerState::StaticClass(), TEXT("PawnPrivate")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                F.If(GMKeyNonEmpty(F, Key), [&] {
                    FK2Val Can; F.SelfCall(TEXT("CanPlayerSurrender"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Can, TEXT("bCanSurrender")) });
                    F.If(Can, [&] {
                        F.Set(TEXT("SurrenderTriggerCount"), F.Var(TEXT("SurrenderTriggerCount")) + F.Int(1));
                        F.SelfCall(TEXT("TriggerRunDefeat"), { FK2Arg::Named(TEXT("bUseMedBay"), F.Bool(false)) });
                        F.Set(TEXT("bSurrendered"), F.Bool(true));
                    });
                });
            });
        });
        F.End();
    }

    // 18. HandleThirdCoolOffSelfDestruct(TargetChar) & HandleBustBothDraw()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("HandleThirdCoolOffSelfDestruct"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) });
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
            F.IfElse(GMKeyNonEmpty(F, Key), [&] {
                F.MapAdd(F.Var(TEXT("PlayerIronWillBlockedByKey")), Key, F.Bool(true));
                F.MapAdd(F.Var(TEXT("PlayerIcepickCountByKey")), Key, F.Int(3));
                F.SelfCall(TEXT("BustPlayerInGame"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("PlayerKey"), Key) });
                F.Set(TEXT("ThirdCoolOffVoiceCount"), F.Var(TEXT("ThirdCoolOffVoiceCount")) + F.Int(1));
                F.SelfCall(TEXT("Multicast_FemmeSpeak"), {
                    FK2Arg::Named(TEXT("LocRowName"),  F.Name(TEXT("BATTLE_TRICK_COOLDOWN_030"))),
                    FK2Arg::Named(TEXT("ClipRowName"), F.Name(TEXT("DA_FamAnim_Idle_A_03"))),
                    FK2Arg::Named(TEXT("Duration"),    F.Float(3.5f)),
                });
            }, [&] { F.Print(F.Str(TEXT("[DGR WARNING] HandleThirdCoolOffSelfDestruct: unregistered PlayerKey")), false); });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("HandleBustBothDraw"), Diag);
        F.SelfCall(TEXT("ClearAllPlayersRoundPenalties"));
        F.SelfCall(TEXT("WakeAllDownedInPlaceAt99"));
        F.End();
    }
}

} // namespace DGRK2
