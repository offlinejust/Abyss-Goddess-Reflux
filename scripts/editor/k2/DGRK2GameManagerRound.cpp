#include "DGRK2GameManagerInternal.h"

#include "CharacterIntoxicationComponent.h"
#include "ECharacterState.h"
#include "FSDGameState.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

void AddGMRoundAndBarFunctions(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType PST   = FK2Emitter::PinObject(APlayerState::StaticClass());

    // 1. TickFemmeIdleSobering(DeltaSeconds)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("TickFemmeIdleSobering"), Diag, { FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT) });
        FK2Val BC = F.Var(TEXT("BattleCore"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bInDGRGame")); },
            [&] { return BC.IsValidObj(); },
            [&] { return F.ExtGet(BC, C.Core, TEXT("FamCurrentAlcohol")) > 0; },
        }, [&] {
            FK2Val DelaySec, RatePct;
            F.Call(C.Math, TEXT("GetMainGameRuleConfig"), {
                FK2Arg::Out(DelaySec, TEXT("FamIdleSoberDelaySec")),
                FK2Arg::Out(RatePct,  TEXT("FamIdleSoberRatePctPerSec")),
            });
            FK2Val SC = F.Var(TEXT("SeatController"));
            FK2Val HasSeat = F.Select(SC.IsValidObj(), BoolT,
                                      [&] { return F.ExtGet(SC, C.Seat, TEXT("bIsSeated")); },
                                      [&] { return F.Bool(false); });
            F.IfElse(HasSeat, [&] {
                F.Set(TEXT("IdleElapsedSeconds"),  0.0f);
                F.Set(TEXT("FamSoberAccumulator"), 0.0f);
                F.Set(TEXT("bFamSoberingActive"),  false);
            }, [&] {
                F.Set(TEXT("IdleElapsedSeconds"), F.Var(TEXT("IdleElapsedSeconds")) + F.Param(TEXT("DeltaSeconds")));
                FK2Val EffDt = K2Ops::FMin(F, F.Param(TEXT("DeltaSeconds")), F.Var(TEXT("IdleElapsedSeconds")) - DelaySec);
                F.IfElse(EffDt > 0.0f, [&] {
                    F.Set(TEXT("bFamSoberingActive"), true);
                    FK2Val FMax = F.ExtGet(BC, C.Core, TEXT("FamAlcoholMax"));
                    F.Set(TEXT("FamSoberAccumulator"), F.Var(TEXT("FamSoberAccumulator")) + (K2Ops::IntToFloat(F, FMax) * (RatePct / 100.0f) * EffDt));
                    F.If(F.Var(TEXT("FamSoberAccumulator")) >= 1.0f, [&] {
                        F.Local(TEXT("Drop"), K2Ops::FloorFloat(F, F.Var(TEXT("FamSoberAccumulator"))));
                        F.Set(TEXT("FamSoberAccumulator"), F.Var(TEXT("FamSoberAccumulator")) - K2Ops::IntToFloat(F, F.Var(TEXT("Drop"))));
                        F.Local(TEXT("ClampedAlc"), K2Ops::MaxInt(F, F.ExtGet(BC, C.Core, TEXT("FamCurrentAlcohol")) - F.Var(TEXT("Drop")), F.Int(0)));
                        F.ExtSet(BC, C.Core, TEXT("FamCurrentAlcohol"), F.Var(TEXT("ClampedAlc")));
                        F.CallOn(BC, C.Core, TEXT("BumpTableStateRevision"));
                        F.SelfCall(TEXT("SyncDiegeticScreenState"));
                        GMUpdateJukeboxAlcoholPhase(F, C.Jukebox, F.Var(TEXT("ClampedAlc")), FMax);
                    });
                }, [&] { F.Set(TEXT("bFamSoberingActive"), false); });
            });
        }, [&] { F.Set(TEXT("bFamSoberingActive"), false); });
        F.End();
    }

    // 2. TrySpawnOrQueueCursedSoul() -> AssignedSpot (delegates directly to SoulAndRabbitManager)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("TrySpawnOrQueueCursedSoul"), Diag, {
            FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT),
        });
        F.Set(TEXT("AssignedSpot"), -1);
        FK2Val SM = F.Var(TEXT("SoulAndRabbitManager"));
        F.If(SM.IsValidObj(), [&] {
            FK2Val Sp;
            F.CallOn(SM, C.SoulMgr, TEXT("SpawnOrQueueCursedSoul"), { FK2Arg::Out(Sp, TEXT("AssignedSpot")) });
            F.Set(TEXT("AssignedSpot"), Sp);
        });
        F.End();
    }

    // 3. ResetRunProgressPreserveMeta()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ResetRunProgressPreserveMeta"), Diag);
        F.Set(TEXT("CurrentLevel"),      1);
        F.Set(TEXT("CurrentRound"),      1);
        F.Set(TEXT("LevelWinCount"),     0);
        F.Set(TEXT("bHardMode"),         false);
        F.Set(TEXT("bLustSoulUnlocked"), false);
        F.Set(TEXT("bRabbitSpawned"),    false);
        F.SelfCall(TEXT("NotifyCounterAction"));

        F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("ResetForNewRun")); });
        F.If(F.Var(TEXT("DeckAndRules")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("DeckAndRules")), C.Deck, TEXT("ResetToInitialDeck")); });
        FK2Val BC = F.Var(TEXT("BattleCore"));
        F.If(BC.IsValidObj(), [&] {
            F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickA"),      F.Int(0));
            F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickB"),      F.Int(0));
            F.ExtSet(BC, C.Core, TEXT("FamRuleGauge"),         F.Int(0));
            F.ExtSet(BC, C.Core, TEXT("FamRuleGaugeOverflow"), F.Int(0));
            F.ExtSet(BC, C.Core, TEXT("bAstarquilaUnlocked"),  F.Bool(false));
            F.CallOn(BC, C.Core, TEXT("CleanupRoundVisuals"));
            F.CallOn(BC, C.Core, TEXT("BumpTableStateRevision"));
        });

        for (const TCHAR* M : { TEXT("PlayerRoundAlcPenaltyByKey"), TEXT("PlayerRunAlcPenaltyByKey"),
                                TEXT("PlayerIcepickCountByKey"), TEXT("PlayerIronWillBlockedByKey") }) {
            F.MapClear(F.Var(M));
        }
        F.SelfCall(TEXT("ClearAllRoundParticipationFlags"));
        for (const TCHAR* M : { TEXT("PlayerActiveSoulsCountByKey"), TEXT("PlayerPendingSoulsCountByKey"),
                                TEXT("PlayerCardRankByKey"), TEXT("PlayerHandCardsByKey"),
                                TEXT("PlayerHandSealedByKey"), TEXT("PlayerHandRemainByKey") }) {
            F.MapClear(F.Var(M));
        }

        F.ForEach(F.MapKeys(F.Var(TEXT("PlayerLiverXPByKey"))), [&](const FK2Val&, const FK2Val& K) {
            FK2Val XP, Lv, AlcMax, LP;
            F.MapTryGet(F.Var(TEXT("PlayerLiverXPByKey")), K, XP);
            F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Bool(false)),
                FK2Arg::Out(Lv, TEXT("Level")), FK2Arg::Out(AlcMax, TEXT("AlcoholMax")), FK2Arg::Out(LP, TEXT("LP")),
            });
            F.MapAdd(F.Var(TEXT("PlayerCurrentLPByKey")),  K, LP);
            F.MapAdd(F.Var(TEXT("PlayerAlcoholMaxByKey")), K, AlcMax);
            F.MapAdd(F.Var(TEXT("PlayerLiverLevelByKey")), K, Lv);
            F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& SID) {
                F.SelfCall(TEXT("SetPlayerSkillRank"), {
                    FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Named(TEXT("SkillID"), SID), FK2Arg::Named(TEXT("Rank"), F.Int(0)),
                });
            });
            F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        });

        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            FK2Val DefBaseMax;
            F.Call(C.Math, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(DefBaseMax, TEXT("BaseLevel1AlcoholMax")) });
            F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                    FK2Val StoredM; FK2Val HasM = F.MapTryGet(F.Var(TEXT("PlayerAlcoholMaxByKey")), Key, StoredM);
                    FK2Val NewMax = K2Ops::SelectInt(F, HasM, StoredM, DefBaseMax);
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        FK2Val OldMax = F.ExtGet(IC, C.Intox, TEXT("DGRPlayerAlcoholMax"));
                        FK2Val CurA; F.SelfCall(TEXT("PullCurrentAlcoholFromDRG"), {
                            FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("AlcoholMax"), OldMax), FK2Arg::Out(CurA, TEXT("CurrentAlcohol")),
                        });
                        F.SelfCall(TEXT("ApplyNonCombatAlcoholMaxReduction"), {
                            FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Named(TEXT("CurrentAlcohol"), CurA), FK2Arg::Named(TEXT("NewAlcoholMax"), NewMax),
                        });
                    });
                });
            });
        });
        F.End();
    }

    auto GuardSeatedRequester = [&](FK2Builder& F, const FK2Val& ReqPS, TFunctionRef<void()> Body) {
        FK2Val SC = F.Var(TEXT("SeatController"));
        F.IfAnd({ [&] { return F.Var(TEXT("bInDGRGame")); }, [&] { return SC.IsValidObj(); } }, [&] {
            FK2Val Ch = F.ExtGet(SC, C.Seat, TEXT("SeatedCharacter"));
            F.IfAnd({ [&] { return Ch.IsValidObj(); }, [&] { return F.ExtGet(Ch, APawn::StaticClass(), TEXT("PlayerState")) == ReqPS; } }, Body);
        });
    };

    // 4. Server_HandleStopGame
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleStopGame"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST), FK2ParamSpec::Out(TEXT("bStopped"), BoolT),
        });
        F.Set(TEXT("bStopped"), false);
        GuardSeatedRequester(F, F.Param(TEXT("RequesterPS")), [&] {
            F.SelfCall(TEXT("CancelWipeCountdown"));
            F.Set(TEXT("CurrentRound"),          1);
            F.Set(TEXT("LevelWinCount"),         0);
            F.Set(TEXT("bInDGRGame"),            false);
            F.Set(TEXT("CounterHolderPlayerId"), F.Str(TEXT("")));
            F.SelfCall(TEXT("NotifyCounterAction"));
            F.SelfCall(TEXT("ClearAllPlayersRoundPenalties"));
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.If(BC.IsValidObj(), [&] {
                F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickA"),      F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickB"),      F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("FamRuleGauge"),         F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("FamRuleGaugeOverflow"), F.Int(0));
                F.CallOn(BC, C.Core, TEXT("CleanupRoundVisuals"));
            });
            F.SelfCall(TEXT("WakeAllDownedInPlaceAt99"));
            F.SelfCall(TEXT("RollbackAllParticipantsToRoundStart"));
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), C.Femme, TEXT("Multicast_CancelDefeatSequence"));
            });
            F.SelfCall(TEXT("EndRoundToSideA"));
            F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("OnRoundEndedCleanup")); });
            F.SelfCall(TEXT("Multicast_ClearSubtitles"));
            F.Set(TEXT("StopGameTriggerCount"), F.Var(TEXT("StopGameTriggerCount")) + 1);
            F.Set(TEXT("bStopped"), true);
        });
        F.End();
    }

    // 5. Server_HandleDrawRestartRound & Server_HandleDrawContinueLater
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDrawRestartRound"), Diag, { FK2ParamSpec::In(TEXT("RequesterPS"), PST) });
        GuardSeatedRequester(F, F.Param(TEXT("RequesterPS")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, C.Core, TEXT("BattlePhase")) == 13; } }, [&] {
                F.ExtSet(BC, C.Core, TEXT("LastRoundOutcome"), F.Int(0));
                F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("FemmeBillboard")), C.Femme, TEXT("Multicast_CancelDefeatSequence")); });
                GMRestartRoundBGM(F, C.Jukebox, C.Core);
                F.CallOn(BC, C.Core, TEXT("EnterPlayDrinkToBoard"));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDrawContinueLater"), Diag, { FK2ParamSpec::In(TEXT("RequesterPS"), PST) });
        GuardSeatedRequester(F, F.Param(TEXT("RequesterPS")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, C.Core, TEXT("BattlePhase")) == 13; } }, [&] {
                F.SelfCall(TEXT("CancelWipeCountdown"));
                F.Set(TEXT("bInDGRGame"),            false);
                F.Set(TEXT("CounterHolderPlayerId"), F.Str(TEXT("")));
                F.SelfCall(TEXT("NotifyCounterAction"));
                F.SelfCall(TEXT("ClearAllPlayersRoundPenalties"));
                F.ExtSet(BC, C.Core, TEXT("BattlePhase"),          F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickA"),      F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("ActiveFamTrickB"),      F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("FamRuleGauge"),         F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("FamRuleGaugeOverflow"), F.Int(0));
                F.ExtSet(BC, C.Core, TEXT("LastRoundOutcome"),     F.Int(0));
                F.CallOn(BC, C.Core, TEXT("CleanupRoundVisuals"));
                F.SelfCall(TEXT("WakeAllDownedInPlaceAt99"));
                F.SelfCall(TEXT("EndRoundToSideA"));
                F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("FemmeBillboard")), C.Femme, TEXT("Multicast_ReleaseDefeatHold"), {
                        FK2Arg::Named(TEXT("HoldSeconds"), F.Float(4.5f)),
                    });
                });
                F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("OnRoundEndedCleanup")); });
                F.SelfCall(TEXT("Multicast_ClearSubtitles"));
                K2Ops::SetSelfTimer(F, TEXT("PlayPostDefeatReturnSpeech"), F.Float(0.65f));
            });
        });
        F.End();
    }

    // 6. PullCurrentAlcoholFromDRG(TargetChar, AlcoholMax) -> CurrentAlcohol
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PullCurrentAlcoholFromDRG"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("AlcoholMax"), IntT),
            FK2ParamSpec::Out(TEXT("CurrentAlcohol"), IntT),
        });
        F.Set(TEXT("CurrentAlcohol"), 0);
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                FK2Val Alc;
                F.CallOn(IC, C.Intox, TEXT("CalcSyncedCurrentAlcohol"), {
                    FK2Arg::Named(TEXT("AlcoholMax"), F.Param(TEXT("AlcoholMax"))), FK2Arg::Out(Alc, TEXT("CurrentAlcohol")),
                });
                F.Set(TEXT("CurrentAlcohol"), Alc);
            });
        });
        F.End();
    }

    // 7. Server_HandleStartOrContinueRequest(RequesterPS, bRequestedHardMode)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleStartOrContinueRequest"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST), FK2ParamSpec::In(TEXT("bRequestedHardMode"), BoolT),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS")), ReqHard = F.Param(TEXT("bRequestedHardMode"));
        F.If(!F.Var(TEXT("bRoundActive")), [&] {
            FK2Val RegKey;
            F.IfElse(F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegKey), [&] {
                F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), RegKey) });
                FK2Val PaidV; FK2Val HasPaid = F.MapTryGet(F.Var(TEXT("PlayerHasPaidEntryByKey")), RegKey, PaidV);
                F.IfElse(F.BoolAnd(HasPaid, PaidV), [&] {
                    FK2Val Cnt = F.Var(TEXT("BarCounter"));
                    F.If(Cnt.IsValidObj(), [&] {
                        FK2Val FlipOk; F.CallOn(Cnt, C.Counter, TEXT("FlipToSideB"), { FK2Arg::Out(FlipOk, TEXT("bSuccess")) });
                        F.IfElse(FlipOk, [&] {
                            F.If(!F.Var(TEXT("bRunInProgress")), [&] {
                                F.Set(TEXT("bHardMode"), ReqHard);
                                F.Set(TEXT("bRunInProgress"), true);
                                F.ForEach(F.MapKeys(F.Var(TEXT("PlayerLiverXPByKey"))), [&](const FK2Val&, const FK2Val& K) {
                                    FK2Val XP, InitLv, InitAlc, InitLP;
                                    F.MapTryGet(F.Var(TEXT("PlayerLiverXPByKey")), K, XP);
                                    F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                                        FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), ReqHard),
                                        FK2Arg::Out(InitLv, TEXT("Level")), FK2Arg::Out(InitAlc, TEXT("AlcoholMax")),
                                        FK2Arg::Out(InitLP, TEXT("LP")),
                                    });
                                    F.MapAdd(F.Var(TEXT("PlayerLiverLevelByKey")), K, InitLv);
                                    F.MapAdd(F.Var(TEXT("PlayerAlcoholMaxByKey")), K, InitAlc);
                                    F.MapAdd(F.Var(TEXT("PlayerCurrentLPByKey")),  K, InitLP);
                                    F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
                                });
                            });
                            F.Set(TEXT("bRoundActive"),      true);
                            F.Set(TEXT("bInIntermission"),   false);
                            F.SelfCall(TEXT("ClearAllRoundParticipationFlags"));
                            F.Set(TEXT("StartRequestCount"), F.Var(TEXT("StartRequestCount")) + 1);
                            F.SelfCall(TEXT("Multicast_CloseBarMenus"));
                            F.CallOn(Cnt, C.Counter, TEXT("OnRep_bIsSideB"));
                            F.If(F.Var(TEXT("JukeboxController")).IsValidObj(), [&] {
                                F.CallOn(F.Var(TEXT("JukeboxController")), C.Jukebox, TEXT("StartRoundBGM"), {
                                    FK2Arg::Named(TEXT("Level"), F.Var(TEXT("CurrentLevel"))), FK2Arg::Named(TEXT("AlcoholPhase"), F.Int(0)),
                                });
                            });
                            F.SelfCall(TEXT("SnapshotAllPlayersPreRoundProgress"));
                            F.SelfCall(TEXT("PrepareAllDwarfsForNewRound"));

                            F.DeclareLocal(TEXT("ReqChar"), CharT);
                            GMResolveCharFromPS(F, PS, [&](const FK2Val& Ch) {
                                F.Set(TEXT("ReqChar"), Ch);
                                F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                                    FK2Val CurSeat = F.ExtGet(F.Var(TEXT("SeatController")), C.Seat, TEXT("SeatedCharacter"));
                                    F.If(F.BoolAnd(F.Var(TEXT("BarCounter")).IsValidObj(), F.BoolOr(!CurSeat.IsValidObj(), CurSeat == Ch)), [&] {
                                        F.CallOn(F.Var(TEXT("BarCounter")), C.Counter, TEXT("SetStoolIgnoredActor"), {
                                            FK2Arg::Named(TEXT("InActor"), Ch),
                                        });
                                    });
                                    F.CallOn(F.Var(TEXT("SeatController")), C.Seat, TEXT("SeatPlayerAtCounter"), { FK2Arg::Named(TEXT("TargetChar"), Ch) });
                                });
                            });
                            F.Print(F.Str(TEXT("[DGR_MOD] Round started via BarMenuPanel")), false);

                            FK2Val BC = F.Var(TEXT("BattleCore"));
                            F.If(BC.IsValidObj(), [&] {
                                FK2Val StartK; F.SelfCall(TEXT("ResolvePlayerKeyForPS"), { FK2Arg::Named(TEXT("TargetPS"), PS), FK2Arg::Out(StartK, TEXT("PlayerKey")) });
                                F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), StartK) });
                                F.SelfCall(TEXT("SnapshotSinglePlayerPreRound"),    { FK2Arg::Named(TEXT("PlayerKey"), StartK) });
                                FK2Val FB = F.Var(TEXT("FemmeBillboard"));
                                F.If(FB.IsValidObj(), [&] {
                                    F.CallOn(FB, C.Femme, TEXT("Multicast_CancelDefeatSequence"));
                                    FK2Val InitIdle = F.CallOn(FB, C.Femme, TEXT("ResolveDGRAnimClip"), {
                                        FK2Arg::Named(TEXT("Category"),   F.Name(TEXT("Idle"))),
                                        FK2Arg::Named(TEXT("Level"),      F.Var(TEXT("CurrentLevel"))),
                                        FK2Arg::Named(TEXT("FamAlcohol"), F.Int(0)),
                                        FK2Arg::Named(TEXT("Round"),      F.Var(TEXT("CurrentRound"))),
                                    });
                                    F.CallOn(FB, C.Femme, TEXT("SetIdleClipSoft"), { FK2Arg::Named(TEXT("NewIdleClip"), InitIdle) });
                                    F.IfElse(F.ExtGet(FB, C.Femme, TEXT("BackroomState")) == 0, [&] {
                                        F.CallOn(FB, C.Femme, TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
                                    }, [&] {
                                        F.CallOn(FB, C.Femme, TEXT("ReturnFromBackroom"), { FK2Arg::Named(TEXT("bEnterCombatOnArrival"), F.Bool(true)) });
                                    });
                                });
                                F.ExtSet(BC, C.Core, TEXT("ActivePlayerKey"), StartK);
                                FK2Val XP, Coins, AlcMax, TrkCnt, HLim;
                                F.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), StartK), FK2Arg::Out(XP, TEXT("TotalXP")) });
                                F.SelfCall(TEXT("GetPlayerCoins"),   { FK2Arg::Named(TEXT("PlayerKey"), StartK), FK2Arg::Out(Coins, TEXT("Coins")) });
                                F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                                    FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                                    FK2Arg::Out(AlcMax, TEXT("AlcoholMax")), FK2Arg::Out(TrkCnt, TEXT("TrickCount")), FK2Arg::Out(HLim, TEXT("HandLimit")),
                                });
                                FK2Val SM = F.Var(TEXT("SoulAndRabbitManager"));
                                F.Local(TEXT("EffAlcMax"),  AlcMax);
                                F.Local(TEXT("EffHandLim"), HLim);
                                F.If(SM.IsValidObj(), [&] {
                                    F.CallOn(SM, C.SoulMgr, TEXT("OnNewRoundStarting"));
                                    F.CallOn(SM, C.SoulMgr, TEXT("ApplyActivePlayerBonusesToBattleCore"), { FK2Arg::Named(TEXT("PlayerKey"), StartK) });
                                    F.Set(TEXT("EffAlcMax"),  F.ExtGet(BC, C.Core, TEXT("PlayerAlcoholMax")));
                                    F.Set(TEXT("EffHandLim"), F.ExtGet(BC, C.Core, TEXT("PlayerHandLimit")));
                                });
                                F.CallOn(BC, C.Core, TEXT("StartBattleRound"), {
                                    FK2Arg::Named(TEXT("Level"),              F.Var(TEXT("CurrentLevel"))),
                                    FK2Arg::Named(TEXT("Round"),              F.Var(TEXT("CurrentRound"))),
                                    FK2Arg::Named(TEXT("bInHardMode"),        F.Var(TEXT("bHardMode"))),
                                    FK2Arg::Named(TEXT("InPlayerAlcMax"),     F.Var(TEXT("EffAlcMax"))),
                                    FK2Arg::Named(TEXT("InPlayerTrickCount"), TrkCnt),
                                    FK2Arg::Named(TEXT("InPlayerHandLimit"),  F.Var(TEXT("EffHandLim"))),
                                    FK2Arg::Named(TEXT("InPlayerCoins"),      Coins),
                                    FK2Arg::Named(TEXT("InPlayerTotalXP"),    XP),
                                });
                                F.If(SM.IsValidObj(), [&] {
                                    F.MapAdd(F.Var(TEXT("PlayerHandInitializedByKey")), StartK, F.Bool(false));
                                });
                                F.SelfCall(TEXT("InitAllPaidPlayersHands"));
                                FK2Val RCh = F.Var(TEXT("ReqChar"));
                                F.If(RCh.IsValidObj(), [&] {
                                    F.TryCast(F.ExtGet(RCh, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                                        F.CallOn(IC, C.Intox, TEXT("SetDGRBaseAlcoholMax"), {
                                            FK2Arg::Named(TEXT("BaseAlcoholMax"), F.ExtGet(BC, C.Core, TEXT("PlayerAlcoholMax"))),
                                        });
                                    });
                                    FK2Val EffM, CurA;
                                    F.CallOn(BC, C.Core, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                                    F.SelfCall(TEXT("PullCurrentAlcoholFromDRG"), {
                                        FK2Arg::Named(TEXT("TargetChar"), RCh), FK2Arg::Named(TEXT("AlcoholMax"), EffM), FK2Arg::Out(CurA, TEXT("CurrentAlcohol")),
                                    });
                                    F.ExtSet(BC, C.Core, TEXT("PlayerCurrentAlcohol"), CurA);
                                });
                                F.Set(TEXT("bInDGRGame"), true);
                                F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                                F.If(RCh.IsValidObj(), [&] { F.ExtSet(BC, C.Core, TEXT("ActiveDrinkerChar"), RCh); });
                            });
                        }, [&] {
                            FK2Val Br;
                            F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                                F.CallOn(Br, C.Bridge, TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), F.Str(TEXT("Дождитесь окончания разлива"))) });
                            });
                        });
                    });
                }, [&] {
                    FK2Val Br;
                    F.IfElse(F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br), [&] {
                        F.Set(TEXT("PendingStartRequesterPS"), PS);
                        F.Set(TEXT("bPendingStartHardMode"),   ReqHard);
                        FK2Val Cost; F.Call(C.Math, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(Cost, TEXT("EntryCostCredits")) });
                        F.CallOn(Br, C.Bridge, TEXT("Client_RequestEntryPayment"), { FK2Arg::Named(TEXT("EntryCost"), Cost) });
                    }, [&] { F.Print(F.Str(TEXT("[DGR WARNING] StartOrContinue blocked: unpaid player has no PlayerBridge")), false); });
                });
            }, [&] {
                F.Print(F.Str(TEXT("[DGR WARNING] Server_HandleStartOrContinueRequest blocked: PlayerKey not yet registered")), false);
                FK2Val Br;
                F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                    F.CallOn(Br, C.Bridge, TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), F.Str(TEXT("Инициализация профиля, повторите попытку"))) });
                });
            });
        });
        F.End();
    }

    // 8. EndRoundToSideA()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("EndRoundToSideA"), Diag);
        for (const TCHAR* TN : { TEXT("TriggerDelayedPukeyKiss"), TEXT("PlayDelayedDrawSpeech"), TEXT("TriggerDelayedTrickCutIn"),
                                 TEXT("TriggerEngineerScannerReveal"), TEXT("TriggerEngineerRevealCommit"), TEXT("TriggerScoutTakeAndFly"), TEXT("TriggerBreakthroughShatter"),
                                 TEXT("TriggerBellSecondGlassTake"), TEXT("PlayDrinkReactionSpeech") }) {
            K2Ops::ClearSelfTimer(F, TN);
        }
        F.Set(TEXT("bInDGRGame"), false);
        F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("SeatController")), C.Seat, TEXT("UnseatCurrentPlayer")); });
        F.Set(TEXT("bRoundActive"), false);
        F.SelfCall(TEXT("DiscardPendingLiverXP"));
        F.Set(TEXT("bInIntermission"), true);
        F.If(F.Var(TEXT("BarCounter")).IsValidObj(),        [&] { F.CallOn(F.Var(TEXT("BarCounter")), C.Counter, TEXT("FlipToSideA")); });
        F.If(F.Var(TEXT("JukeboxController")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("JukeboxController")), C.Jukebox, TEXT("StopRoundBGM")); });
        F.If(F.Var(TEXT("BattleCore")).IsValidObj(),        [&] { F.CallOn(F.Var(TEXT("BattleCore")), C.Core, TEXT("CleanupRoundVisuals")); });
        FK2Val FB = F.Var(TEXT("FemmeBillboard"));
        F.If(FB.IsValidObj(), [&] {
            FK2Val CanStand = F.BoolAnd(F.BoolAnd(F.ExtGet(FB, C.Femme, TEXT("BackroomState")) == 0,
                                                  !F.ExtGet(FB, C.Femme, TEXT("bExitCombatOnClipEnd"))),
                                        !F.ExtGet(FB, C.Femme, TEXT("bDefeatSequenceActive")));
            FK2Val NextLvl = F.Var(TEXT("CurrentLevel"));
            FK2Val NextRnd = F.Var(TEXT("CurrentRound"));
            FK2Val DarkStand = F.BoolOr(NextLvl == 4, F.BoolAnd(NextLvl >= 5, (NextRnd % 10) == 0));
            F.CallOn(FB, C.Femme, TEXT("SetDarkStandPose"), { FK2Arg::Named(TEXT("bDark"), DarkStand) });
            F.If(CanStand, [&] { F.CallOn(FB, C.Femme, TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) }); });
        });
        F.SelfCall(TEXT("ClearAllDwarfsRoundActiveFlag"));
        F.SelfCall(TEXT("SyncActivePlayerHUDState"));
        F.End();
    }

    // 9. SnapshotSinglePlayerPreRound, SnapshotAllPlayersPreRoundProgress, RollbackAllParticipantsToRoundStart
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SnapshotSinglePlayerPreRound"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        FK2Val K = F.Param(TEXT("PlayerKey"));
        F.If(!F.MapContains(F.Var(TEXT("RoundStartCoinsByKey")), K), [&] {
            FK2Val Coins, XP, Pen;
            F.SelfCall(TEXT("GetPlayerCoins"),   { FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Out(Coins, TEXT("Coins")) });
            F.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), K), FK2Arg::Out(XP, TEXT("TotalXP")) });
            FK2Val HasPen = F.MapTryGet(F.Var(TEXT("PlayerRunAlcPenaltyByKey")), K, Pen);
            F.MapAdd(F.Var(TEXT("RoundStartCoinsByKey")),      K, Coins);
            F.MapAdd(F.Var(TEXT("RoundStartLiverXPByKey")),    K, XP);
            F.MapAdd(F.Var(TEXT("RoundStartAlcPenaltyByKey")), K, K2Ops::SelectInt(F, HasPen, Pen, F.Int(0)));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SnapshotAllPlayersPreRoundProgress"), Diag);
        for (const TCHAR* M : { TEXT("RoundStartCoinsByKey"), TEXT("RoundStartLiverXPByKey"), TEXT("RoundStartAlcPenaltyByKey") }) {
            F.MapClear(F.Var(M));
        }
        F.ForEach(F.MapKeys(F.Var(TEXT("PlayerHellCoinsByKey"))), [&](const FK2Val&, const FK2Val& K) {
            F.SelfCall(TEXT("SnapshotSinglePlayerPreRound"), { FK2Arg::Named(TEXT("PlayerKey"), K) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("RollbackAllParticipantsToRoundStart"), Diag);
        F.ForEach(F.MapKeys(F.Var(TEXT("RoundStartCoinsByKey"))), [&](const FK2Val&, const FK2Val& K) {
            FK2Val Coins, XP, Pen, Lv, AlcMax;
            F.MapTryGet(F.Var(TEXT("RoundStartCoinsByKey")),      K, Coins);
            F.MapTryGet(F.Var(TEXT("RoundStartLiverXPByKey")),    K, XP);
            F.MapTryGet(F.Var(TEXT("RoundStartAlcPenaltyByKey")), K, Pen);
            F.MapAdd(F.Var(TEXT("PlayerHellCoinsByKey")), K, Coins);
            F.MapAdd(F.Var(TEXT("PlayerLiverXPByKey")),   K, XP);
            F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                FK2Arg::Out(Lv, TEXT("Level")), FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),
            });
            F.MapAdd(F.Var(TEXT("PlayerLiverLevelByKey")),    K, Lv);
            F.MapAdd(F.Var(TEXT("PlayerAlcoholMaxByKey")),    K, AlcMax);
            F.MapAdd(F.Var(TEXT("PlayerRunAlcPenaltyByKey")), K, Pen);
        });
        for (const TCHAR* M : { TEXT("RoundStartCoinsByKey"), TEXT("RoundStartLiverXPByKey"),
                                TEXT("RoundStartAlcPenaltyByKey"), TEXT("PlayerRoundAlcPenaltyByKey") }) {
            F.MapClear(F.Var(M));
        }
        F.SelfCall(TEXT("SyncAllBridgeSession7HUDStates"));
        F.End();
    }

    // 10. PrepareAllDwarfsForNewRound, ClearAllDwarfsRoundActiveFlag, TrackAllPlayersIntoxication, RestorePlayerIntoxAfterPossess
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PrepareAllDwarfsForNewRound"), Diag);
        F.MapClear(F.Var(TEXT("LastTrackedIntoxPctByKey")));
        F.MapClear(F.Var(TEXT("LastTrackedIntoxTimeByKey")));
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                        F.CallOn(F.Var(TEXT("SeatController")), C.Seat, TEXT("ClearConflictingDrinkEffectsAndMug"), { FK2Arg::Named(TEXT("TargetChar"), Ch) });
                    });
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        FK2Val Key, XP, AlcMax, TotPen;
                        F.SelfCall(TEXT("ResolvePlayerKeyForChar"),  { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                        F.SelfCall(TEXT("GetPlayerLiverXP"),         { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(XP, TEXT("TotalXP")) });
                        F.SelfCall(TEXT("GetPlayerTotalAlcPenalty"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(TotPen, TEXT("TotalPenalty")) });
                        F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                            FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                            FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),
                        });
                        FK2Val EffMax = K2Ops::MaxInt(F, AlcMax - TotPen, F.Int(1));
                        F.CallOn(IC, C.Intox, TEXT("SyncDGRAlcohol"), {
                            FK2Arg::Named(TEXT("CurrentAlcohol"), F.Int(0)), FK2Arg::Named(TEXT("AlcoholMax"), EffMax),
                            FK2Arg::Named(TEXT("bIsBust"), F.Bool(false)),
                        });
                        F.CallOn(IC, C.Intox, TEXT("SetDGRRoundActive"), { FK2Arg::Named(TEXT("bInActive"), F.Bool(true)) });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearAllDwarfsRoundActiveFlag"), Diag);
        F.MapClear(F.Var(TEXT("LastTrackedIntoxPctByKey")));
        F.MapClear(F.Var(TEXT("LastTrackedIntoxTimeByKey")));
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        F.CallOn(IC, C.Intox, TEXT("SetDGRRoundActive"), { FK2Arg::Named(TEXT("bInActive"), F.Bool(false)) });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("TrackAllPlayersIntoxication"), Diag);
        F.If(F.Var(TEXT("bRoundActive")), [&] {
            FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
            F.If(GS.IsValidObj(), [&] {
                F.ForEach(F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters")), [&](const FK2Val&, const FK2Val& Ch) {
                    F.If(Ch.IsValidObj(), [&] {
                        F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                            FK2Val Key; F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                            F.If(GMKeyNonEmpty(F, Key), [&] {
                                FK2Val Pct; F.CallOn(IC, C.Intox, TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(Pct, TEXT("Percent")) });
                                F.MapAdd(F.Var(TEXT("LastTrackedIntoxPctByKey")),  Key, Pct);
                                F.MapAdd(F.Var(TEXT("LastTrackedIntoxTimeByKey")), Key, K2Ops::GetGameTimeSeconds(F));
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("RestorePlayerIntoxAfterPossess"), Diag, {
            FK2ParamSpec::In(TEXT("InPawn"), FK2Emitter::PinObject(APawn::StaticClass())),
        });
        F.IfAnd({ [&] { return F.Var(TEXT("bRoundActive")); }, [&] { return F.Param(TEXT("InPawn")).IsValidObj(); } }, [&] {
            F.TryCast(F.Param(TEXT("InPawn")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                FK2Val Key, LastPct;
                F.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                F.If(F.MapTryGet(F.Var(TEXT("LastTrackedIntoxPctByKey")), Key, LastPct), [&] {
                    F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                        F.CallOn(F.Var(TEXT("SeatController")), C.Seat, TEXT("ClearConflictingDrinkEffectsAndMug"), { FK2Arg::Named(TEXT("TargetChar"), Ch) });
                    });
                    F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                        FK2Val LastT; F.MapTryGet(F.Var(TEXT("LastTrackedIntoxTimeByKey")), Key, LastT);
                        FK2Val El      = K2Ops::FMax(F, K2Ops::GetGameTimeSeconds(F) - LastT, F.Float(0.0f));
                        FK2Val Drop    = K2Ops::FloorFloat(F, El / 24.0f);
                        FK2Val RestPct = K2Ops::ClampInt(F, LastPct - Drop, F.Int(0), F.Int(99));
                        FK2Val XP, AlcMax;
                        F.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(XP, TEXT("TotalXP")) });
                        F.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                            FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                            FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),
                        });
                        F.ExtSet(IC, C.Intox, TEXT("DGRPlayerAlcoholMax"), AlcMax);
                        F.CallOn(IC, C.Intox, TEXT("SetDGRRoundActive"), { FK2Arg::Named(TEXT("bInActive"), F.Bool(true)) });
                        F.If(RestPct > 0, [&] {
                            F.ExtSet(IC, C.Intox, TEXT("DGRLastKnownPct"),        RestPct);
                            F.ExtSet(IC, C.Intox, TEXT("bIsDGRSyncInProgress"),   F.Bool(true));
                            F.ExtSet(IC, C.Intox, TEXT("bUseDGRSyncOverride"),    F.Bool(true));
                            F.ExtSet(IC, C.Intox, TEXT("OverrideNextAlcoholPct"), RestPct);
                            F.CallOn(IC, UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), {
                                FK2Arg::Named(TEXT("Drinkable"), F.ExtGet(IC, C.Intox, TEXT("DGRSyncDrinkAsset"))),
                            });
                            F.ExtSet(IC, C.Intox, TEXT("bUseDGRSyncOverride"),    F.Bool(false));
                            F.ExtSet(IC, C.Intox, TEXT("bIsDGRSyncInProgress"),   F.Bool(false));
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 11. Server_HandleCashOutRequest (uses BattleMath::GetCashOutExchangeRate SSOT) & Server_HandleStopCoinFlip
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleCashOutRequest"), Diag, { FK2ParamSpec::In(TEXT("RequesterPS"), PST) });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.If(F.Var(TEXT("bInIntermission")), [&] {
            FK2Val Br;
            F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                FK2Val RegK;
                F.IfElse(F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK), [&] {
                    FK2Val Key, Coins, WonV;
                    F.SelfCall(TEXT("ResolvePlayerKeyForPS"), { FK2Arg::Named(TEXT("TargetPS"), PS), FK2Arg::Out(Key, TEXT("PlayerKey")) });
                    F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), Key) });
                    F.SelfCall(TEXT("GetPlayerCoins"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Coins, TEXT("Coins")) });
                    FK2Val HasWon = F.MapTryGet(F.Var(TEXT("PlayerParticipatedWonByKey")), Key, WonV);
                    F.If(F.BoolAnd(F.BoolAnd(HasWon, WonV), Coins > 0), [&] {
                        FK2Val Rate;
                        F.Call(C.Math, TEXT("GetCashOutExchangeRate"), {
                            FK2Arg::Named(TEXT("WonLevel"),  F.Var(TEXT("LastWonLevel"))),
                            FK2Arg::Named(TEXT("bHardMode"), F.Var(TEXT("bHardMode"))),
                            FK2Arg::Out(Rate, TEXT("Rate")),
                        });
                        // Cache payout in local BEFORE zeroing PlayerHellCoinsByKey (pure-node mutation safety)
                        F.Local(TEXT("Payout"), K2Ops::FloorFloat(F, K2Ops::IntToFloat(F, Coins) * Rate));
                        F.ExtSet(Br, C.Bridge, TEXT("LastCashOutPayout"), F.Var(TEXT("Payout")));
                        F.MapAdd(F.Var(TEXT("PlayerHellCoinsByKey")),       Key, F.Int(0));
                        F.MapAdd(F.Var(TEXT("PlayerHasPaidEntryByKey")),    Key, F.Bool(false));
                        F.MapAdd(F.Var(TEXT("PlayerParticipatedWonByKey")), Key, F.Bool(false));
                        F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), Key) });
                        F.Set(TEXT("CashOutRequestCount"), F.Var(TEXT("CashOutRequestCount")) + 1);
                        F.CallOn(Br, C.Bridge, TEXT("Client_GrantCreditsPayout"), { FK2Arg::Named(TEXT("CreditsPayout"), F.Var(TEXT("Payout"))) });
                        F.CallOn(Br, C.Bridge, TEXT("Client_RefreshBarMenuPanel"));
                        F.Print(F.Str(TEXT("[DGR_MOD] CashOut request processed")), false);
                    });
                }, [&] {
                    F.Print(F.Str(TEXT("[DGR WARNING] Server_HandleCashOutRequest blocked: PlayerKey not yet registered")), false);
                    F.CallOn(Br, C.Bridge, TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), F.Str(TEXT("Профиль ещё не зарегистрирован"))) });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleStopCoinFlip"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST), FK2ParamSpec::In(TEXT("ClientStopPhase"), IntT),
        });
        FK2Val BC = F.Var(TEXT("BattleCore")), PS = F.Param(TEXT("RequesterPS"));
        F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return PS.IsValidObj(); } }, [&] {
            FK2Val Dr = F.ExtGet(BC, C.Core, TEXT("ActiveDrinkerChar"));
            F.IfAnd({ [&] { return Dr.IsValidObj(); }, [&] { return F.ExtGet(Dr, APawn::StaticClass(), TEXT("PlayerState")) == PS; } }, [&] {
                F.CallOn(BC, C.Core, TEXT("CompleteCoinFlip"), { FK2Arg::Named(TEXT("ClientStopPhase"), F.Param(TEXT("ClientStopPhase"))) });
            });
        });
        F.End();
    }

    // 12. Soul interaction server handlers (Server_HandleReplaceSoulSlot, Server_HandleSoulInspectHandState)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleReplaceSoulSlot"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"),      PST),
            FK2ParamSpec::In(TEXT("SpotIndex"),        IntT),
            FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), IntT),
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
            F.DeclareLocal(TEXT("ReqChar"), CharT);
            GMResolveCharFromPS(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& Ch) {
                F.Set(TEXT("ReqChar"), Ch);
            });
            F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("TryPurchaseSoul"), {
                FK2Arg::Named(TEXT("PlayerKey"),        PKey),
                FK2Arg::Named(TEXT("RequesterPS"),      F.Param(TEXT("RequesterPS"))),
                FK2Arg::Named(TEXT("RequesterChar"),    F.Var(TEXT("ReqChar"))),
                FK2Arg::Named(TEXT("SpotIndex"),        F.Param(TEXT("SpotIndex"))),
                FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("ReplaceSlotIndex"))),
                FK2Arg::Named(TEXT("ExpectedSoulRow"),  F.Param(TEXT("ExpectedSoulRow"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSoulInspectHandState"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("GestureId"),   FK2Emitter::PinName()),
        });
        F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
            GMResolveCharFromPS(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& Ch) {
                F.CallOn(F.Var(TEXT("SeatController")), C.Seat, TEXT("Multicast_PlayDwarfGesture"), {
                    FK2Arg::Named(TEXT("TargetChar"), Ch),
                    FK2Arg::Named(TEXT("GestureId"),  F.Param(TEXT("GestureId"))),
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleSoulInteractLock"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("bLocked"),     BoolT),
        });
        GMResolveCharFromPS(F, F.Param(TEXT("RequesterPS")), [&](const FK2Val& Ch) {
            FK2Val SC = F.Var(TEXT("SeatController"));
            FK2Val bSeated = F.Select(SC.IsValidObj(), BoolT,
                                      [&] { return F.ExtGet(SC, C.Seat, TEXT("SeatedCharacter")) == Ch; },
                                      [&] { return F.Bool(false); });
            F.Local(TEXT("bWasLocked"), F.Bool(false));
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                F.Set(TEXT("bWasLocked"), F.ExtGet(IC, C.Intox, TEXT("bSoulInteractLocked")));
                F.CallOn(IC, C.Intox, TEXT("SetDGRSoulInteractLock"), {
                    FK2Arg::Named(TEXT("bLocked"), F.Param(TEXT("bLocked"))),
                });
            });
            F.If(!bSeated, [&] {
                F.IfElse(F.Param(TEXT("bLocked")), [&] {
                    FK2Val IsWalk = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("IsInState"), {
                        FK2Arg::Named(TEXT("aState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::Walking))),
                    });
                    F.If(IsWalk, [&] {
                        F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                            FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::NoMovement))),
                        });
                    });
                }, [&] {
                    F.If(F.Var(TEXT("bWasLocked")), [&] {
                        FK2Val IsNoMove = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("IsInState"), {
                            FK2Arg::Named(TEXT("aState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::NoMovement))),
                        });
                        F.If(IsNoMove, [&] {
                            F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                                FK2Arg::Named(TEXT("NewState"), F.Enum(StaticEnum<ECharacterState>(), static_cast<int64>(ECharacterState::Walking))),
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }
}

} // namespace DGRK2
