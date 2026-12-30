#include "DGRK2GameManagerInternal.h"

#include "BarMenuWidget.h"
#include "Components/SceneComponent.h"
#include "FSDPlayerController.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"
#include "SpaceRigBar.h"
#include "WindowManager.h"

namespace DGRK2 {

void AddGMCoreAndEventGraph(UBlueprint* GMBP, const FGMClasses& C, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType PST   = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    constexpr uint32 kNetMcRel  = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;

    // 1. IsLloydVisualComponent(CompName) -> bIsLloydVisual
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("IsLloydVisualComponent"), Diag, {
            FK2ParamSpec::In(TEXT("CompName"), StrT), FK2ParamSpec::Out(TEXT("bIsLloydVisual"), BoolT),
        });
        static const TCHAR* Prefs[] = {
            TEXT("BartenderMesh"), TEXT("Hat_"), TEXT("SM_XmasCapStandalone"), TEXT("SK_Moustache"),
            TEXT("SupporterParticleSystem"), TEXT("Cable1"), TEXT("Cable2"), TEXT("Cable3"),
        };
        FK2Val Acc;
        for (const TCHAR* P : Prefs) {
            FK2Val M = F.Call(UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), {
                FK2Arg::Named(TEXT("SourceString"), F.Param(TEXT("CompName"))),
                FK2Arg::Named(TEXT("InPrefix"),     F.Str(P)),
                FK2Arg::Named(TEXT("SearchCase"),   F.Enum(StaticEnum<ESearchCase::Type>(), (int64)ESearchCase::IgnoreCase)),
            });
            Acc = Acc.IsValid() ? F.BoolOr(Acc, M) : M;
        }
        F.Set(TEXT("bIsLloydVisual"), Acc);
        F.End();
    }

    // 2. HideLloydVisuals() & OnRep_bHideLloydVisuals
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("HideLloydVisuals"), Diag);
        F.If(F.Var(TEXT("bHideLloydVisuals")), [&] {
            F.If(!F.Var(TEXT("BartenderActor")).IsValidObj(), [&] {
                F.TryCast(K2Ops::GetActorOfClass(F, ASpaceRigBar::StaticClass()), ASpaceRigBar::StaticClass(), [&](const FK2Val& Bar) {
                    F.Set(TEXT("BartenderActor"), Bar);
                });
            });
            FK2Val Bar = F.Var(TEXT("BartenderActor"));
            F.If(Bar.IsValidObj(), [&] {
                F.Local(TEXT("Cnt"), F.Int(0));
                FK2Val Comps = F.CallOn(Bar, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), { F.Cls(USceneComponent::StaticClass()) });
                F.ForEach(Comps, [&](const FK2Val&, const FK2Val& Comp) {
                    FK2Val Nm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { Comp });
                    FK2Val Match;
                    F.SelfCall(TEXT("IsLloydVisualComponent"), { FK2Arg::Named(TEXT("CompName"), Nm), FK2Arg::Out(Match, TEXT("bIsLloydVisual")) });
                    F.If(Match, [&] {
                        F.TryCast(Comp, USceneComponent::StaticClass(), [&](const FK2Val& SC) {
                            K2Ops::SetComponentVisibility(F, SC, F.Bool(false), true);
                            F.CallOn(SC, USceneComponent::StaticClass(), TEXT("SetHiddenInGame"), {
                                FK2Arg::Named(TEXT("NewHidden"), F.Bool(true)), FK2Arg::Named(TEXT("bPropagateToChildren"), F.Bool(true)),
                            });
                            F.Set(TEXT("Cnt"), F.Var(TEXT("Cnt")) + 1);
                        });
                    });
                });
                F.Set(TEXT("LloydHiddenCount"), F.Var(TEXT("Cnt")));
            });
        });
        F.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(GMBP, TEXT("bHideLloydVisuals"), Diag);
        R.SelfCall(TEXT("HideLloydVisuals"));
        R.End();
    }

    // 3. RegisterPlayerClientId(InPlayerState, InClientGuid)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("RegisterPlayerClientId"), Diag, {
            FK2ParamSpec::In(TEXT("InPlayerState"), PST), FK2ParamSpec::In(TEXT("InClientGuid"), StrT),
        });
        FK2Val PS = F.Param(TEXT("InPlayerState"));
        F.If(PS.IsValidObj(), [&] {
            FK2Val Key = F.CallOn(PS, APlayerState::StaticClass(), TEXT("GetPlayerName")) + TEXT("_") + F.Param(TEXT("InClientGuid"));
            F.MapAdd(F.Var(TEXT("PlayerKeysByState")), PS, Key);
            FK2Val Br;
            F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                F.ExtSet(Br, C.Bridge, TEXT("RegisteredPlayerKey"), Key);
            });
            F.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), Key) });
            F.SelfCall(TEXT("SyncBridgeEconomyFromKey"),        { FK2Arg::Named(TEXT("PlayerKey"), Key) });
            F.If(F.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("SyncPlayerBridgeSoulCSVs"), {
                    FK2Arg::Named(TEXT("PlayerKey"), Key),
                });
            });
            F.Print(F.Str(TEXT("[DGR_MOD] Registered PlayerKey=")) + Key, false);
        });
        F.End();
    }

    // 4. EventGraph pre-handlers
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("EnforceLloydHidden"), Diag);
        Ev.SelfCall(TEXT("HideLloydVisuals"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandlePlayerCharacterPossesed"), Diag, {
            FK2ParamSpec::In(TEXT("Pawn"), FK2Emitter::PinObject(APawn::StaticClass())),
        });
        Ev.SelfCall(TEXT("RestorePlayerIntoxAfterPossess"), { FK2Arg::Named(TEXT("InPawn"), Ev.Param(TEXT("Pawn"))) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandlePlayerStateDestroyed"), Diag, {
            FK2ParamSpec::In(TEXT("DestroyedActor"), FK2Emitter::PinObject(AActor::StaticClass())),
        });
        Ev.TryCast(Ev.Param(TEXT("DestroyedActor")), APlayerState::StaticClass(), [&](const FK2Val& PS) {
            FK2Val SC = Ev.Var(TEXT("SeatController"));
            Ev.If(SC.IsValidObj(), [&] {
                Ev.If(Ev.ExtGet(SC, C.Seat, TEXT("SeatedPlayerState")) == PS, [&] {
                    Ev.CallOn(SC, C.Seat, TEXT("UnseatCurrentPlayer"));
                    Ev.SelfCall(TEXT("SyncActivePlayerHUDState"));
                    Ev.SelfCall(TEXT("SyncDiegeticScreenState"));
                });
            });
            FK2Val Key;
            Ev.If(Ev.MapTryGet(Ev.Var(TEXT("PlayerKeysByState")), PS, Key), [&] {
                Ev.MapAdd(Ev.Var(TEXT("DisconnectTimestamps")), Key, K2Ops::GetGameTimeSeconds(Ev));
                Ev.SelfCall(TEXT("HandlePlayerDisconnectedDuringWipe"), { FK2Arg::Named(TEXT("PlayerKey"), Key) });
                Ev.MapRemove(Ev.Var(TEXT("PlayerKeysByState")), PS);
            });
            FK2Val Br;
            Ev.If(Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), PS, Br), [&] {
                Ev.If(Br.IsValidObj(), [&] { Ev.CallOn(Br, AActor::StaticClass(), TEXT("K2_DestroyActor")); });
                Ev.MapRemove(Ev.Var(TEXT("PlayerBridges")), PS);
            });
            Ev.TryCast(Ev.CallOn(PS, AActor::StaticClass(), TEXT("GetOwner")), AFSDPlayerController::StaticClass(), [&](const FK2Val& FPC) {
                Ev.ArrRemoveItem(Ev.Var(TEXT("BoundControllers")), FPC);
            });
        });
        Ev.End();
    }

    // 5. PollPlayerArray()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PollPlayerArray"), Diag);
        FK2Val GS = F.Call(UGameplayStatics::StaticClass(), TEXT("GetGameState"));
        F.If(GS.IsValidObj(), [&] {
            F.ForEach(F.ExtGet(GS, AGameStateBase::StaticClass(), TEXT("PlayerArray")), [&](const FK2Val&, const FK2Val& PS) {
                F.IfAnd({ [&] { return PS.IsValidObj(); }, [&] { return !F.MapContains(F.Var(TEXT("PlayerBridges")), PS); } }, [&] {
                    F.TryCast(F.CallOn(PS, AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
                        FK2Val Br = F.SpawnActor(C.Bridge, K2Ops::MakeTransform(F, FVector::ZeroVector), { FK2Arg::Named(TEXT("Owner"), PC) });
                        F.ExtSet(Br, C.Bridge, TEXT("OwnerPlayerState"), PS);
                        F.ExtSet(Br, C.Bridge, TEXT("bRepDevModeEnabled"), F.Var(TEXT("bDevModeEnabled")));
                        FK2Val RegK;
                        F.If(F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK), [&] {
                            F.ExtSet(Br, C.Bridge, TEXT("RegisteredPlayerKey"), RegK);
                        });
                        F.MapAdd(F.Var(TEXT("PlayerBridges")), PS, Br);
                        F.BindDelegate(PS, AActor::StaticClass(), TEXT("OnDestroyed"), TEXT("HandlePlayerStateDestroyed"));
                        F.TryCast(PC, AFSDPlayerController::StaticClass(), [&](const FK2Val& FPC) {
                            F.If(!F.ArrContains(F.Var(TEXT("BoundControllers")), FPC), [&] {
                                F.ArrAdd(F.Var(TEXT("BoundControllers")), FPC);
                                F.BindDelegate(FPC, AFSDPlayerController::StaticClass(), TEXT("OnPlayerCharacterPossesed"), TEXT("HandlePlayerCharacterPossesed"));
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 6. Multicast_FemmeSpeak, HandleTipJarUsed, BindBarInteractions
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_FemmeSpeak"), Diag, {}, kNetMcRel);
        FK2Val LocRow = Ev.Param(TEXT("LocRowName"));
        Ev.Set(TEXT("LastSpokenLocRow"), LocRow);
        FK2Val FB = Ev.Var(TEXT("FemmeBillboard"));
        Ev.If(FB.IsValidObj(), [&] {
            FK2Val San = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                FK2Arg::Named(TEXT("SourceString"), K2Ops::NameToString(Ev, LocRow)),
                FK2Arg::Named(TEXT("From"), Ev.Str(TEXT("-"))), FK2Arg::Named(TEXT("To"), Ev.Str(TEXT("_"))),
            });
            FK2Val Path = Ev.Str(TEXT("/Game/DGR_Mod/Audio/Voice/SW_DGR_")) + San + TEXT(".SW_DGR_") + San;
            Ev.CallOn(FB, C.Femme, TEXT("PlayVoiceByPath"), {
                FK2Arg::Named(TEXT("InAssetPath"), Path), FK2Arg::Named(TEXT("OptionalClipRow"), Ev.Param(TEXT("ClipRowName"))),
            });
            FK2Val Pwn = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), { Ev.Int(0) });
            Ev.If(Pwn.IsValidObj(), [&] {
                FK2Val Dist = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), {
                    FK2Arg::Named(TEXT("v1"), Ev.CallOn(Pwn, AActor::StaticClass(), TEXT("K2_GetActorLocation"))),
                    FK2Arg::Named(TEXT("v2"), Ev.CallOn(FB,  AActor::StaticClass(), TEXT("K2_GetActorLocation"))),
                });
                Ev.If(Dist <= 1850.0f, [&] {
                    FK2Val Txt, Spk;
                    Ev.Call(C.Loc, TEXT("GetBattleOrBarText"), {
                        FK2Arg::Named(TEXT("RowName"), LocRow), FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                        FK2Arg::Out(Txt, TEXT("LocalizedText")),
                    });
                    Ev.Call(C.Loc, TEXT("GetBarMenuStrings"), {
                        FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))), FK2Arg::Out(Spk, TEXT("FemmeSpeakerName")),
                    });
                    FK2Val VDur = Ev.ExtGet(FB, C.Femme, TEXT("LastVoiceDuration"));
                    FK2Val FbD  = K2Ops::FMax(Ev, Ev.Param(TEXT("Duration")), Ev.Float(2.5f));
                    FK2Val EffD = K2Ops::SelectFloat(Ev, VDur > 0.2f, VDur + 0.35f, FbD);
                    Ev.SelfCall(TEXT("DispatchNativeFemmeSubtitle"), {
                        FK2Arg::Named(TEXT("InSpeaker"), Spk), FK2Arg::Named(TEXT("InText"), Txt), FK2Arg::Named(TEXT("InDuration"), EffD),
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("PickNextTipVoiceRow"), Diag, {
            FK2ParamSpec::Out(TEXT("VoiceRow"), FK2Emitter::PinName()),
        });
        FK2Val Pool = F.MakeArray(FK2Emitter::PinName(), {
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_040")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_030")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_020")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_050")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_060")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_000")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_010")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_070")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_080")),
            F.Name(TEXT("BAR_F_NEXTBATTLE_PHASE000_090")),
            F.Name(TEXT("BATTLE_B-CONFIRM_PHASE000_010")),
            F.Name(TEXT("BATTLE_B-CONFIRM_PHASE000_020")),
            F.Name(TEXT("BATTLE_B-CONFIRM_PHASE020_020")),
            F.Name(TEXT("BATTLE_B-CONFIRM_PHASE020_030")),
            F.Name(TEXT("BATTLE_CHEERS_PHASE000_020")),
        });
        F.Local(TEXT("PickIdx"), F.Int(0));
        FK2Val LastIdx = F.Var(TEXT("LastTipVoiceIdx"));
        F.IfElse(F.BoolAnd(LastIdx >= 0, LastIdx < 15), [&] {
            F.Set(TEXT("PickIdx"), (LastIdx + K2Ops::RandomIntInRange(F, F.Int(1), F.Int(14))) % 15);
        }, [&] {
            F.Set(TEXT("PickIdx"), K2Ops::RandomIntInRange(F, F.Int(0), F.Int(14)));
        });
        F.Set(TEXT("LastTipVoiceIdx"), F.Var(TEXT("PickIdx")));
        F.Set(TEXT("VoiceRow"), F.ArrGet(Pool, F.Var(TEXT("PickIdx"))));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleTipJarUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), CharT),
            FK2ParamSpec::In(TEXT("Key"), FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        Ev.Set(TEXT("TipReactionCount"), Ev.Var(TEXT("TipReactionCount")) + 1);
        FK2Val ChosenRow;
        Ev.SelfCall(TEXT("PickNextTipVoiceRow"), { FK2Arg::Out(ChosenRow, TEXT("VoiceRow")) });
        Ev.SelfCall(TEXT("Multicast_FemmeSpeak"), {
            FK2Arg::Named(TEXT("LocRowName"),  ChosenRow),
            FK2Arg::Named(TEXT("ClipRowName"), Ev.Name(TEXT("None"))),
            FK2Arg::Named(TEXT("Duration"),    Ev.Float(4.5f)),
        });
        Ev.Print(Ev.Str(TEXT("[DGR_MOD] Tip-C Femme reaction triggered")), false);
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("BindBarInteractions"), Diag);
        F.If(!F.Var(TEXT("bBarInteractionsBound")), [&] {
            F.Set(TEXT("bBarInteractionsBound"), true);
            F.ForEach(K2Ops::GetAllActorsOfClass(F, AActor::StaticClass()), [&](const FK2Val&, const FK2Val& A) {
                FK2Val ObjName = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { A });
                F.If(K2Ops::StringContains(F, ObjName, F.Str(TEXT("TipJar"))), [&] {
                    FK2Val Comp = F.CallOn(A, AActor::StaticClass(), TEXT("GetComponentByClass"), { F.Cls(UInstantUsable::StaticClass()) });
                    F.TryCast(Comp, UInstantUsable::StaticClass(), [&](const FK2Val& IU) {
                        F.Set(TEXT("TipJarUsable"), IU);
                        F.BindDelegate(IU, UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleTipJarUsed"));
                    });
                });
            });
        });
        F.End();
    }

    // 7. ReceiveBeginPlay, HandleCounterUsableUsed, InitSession5/6, Multicast_CloseBarMenus, Multicast_ClearSubtitles
    {
        FK2Builder Ev = FK2Builder::BeginEvent(GMBP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.SelfCall(TEXT("HideLloydVisuals"));
        K2Ops::SetSelfTimer(Ev, TEXT("EnforceLloydHidden"), Ev.Float(1.0f), true);
        Ev.IfElse(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val FB = Ev.SpawnActor(C.Femme, K2Ops::MakeTransform(Ev, FVector(2312.6f, -775.4f, -693.0f)));
            Ev.Set(TEXT("FemmeBillboard"), FB);
            Ev.If(FB.IsValidObj(), [&] {
                Ev.BindDelegate(Ev.ExtGet(FB, C.Femme, TEXT("BackroomUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleBackroomEasterEggUsed"));
            });
            Ev.SelfCall(TEXT("BindBarInteractions"));
            Ev.SelfCall(TEXT("PollPlayerArray"));
            K2Ops::SetSelfTimer(Ev, TEXT("PollPlayerArray"), Ev.Float(0.25f), true);
            Ev.Print(Ev.Str(TEXT("[DGR_MOD] BP_DGR_GameManager Authority initialized")), false);
            Ev.SelfCall(TEXT("InitSession5Systems"));
        }, [&] {
            // Late-joining mid-round clients: refresh 3D diegetic monitors once BarCounter has replicated
            K2Ops::SetSelfTimer(Ev, TEXT("OnRep_RepDiegeticScreenRevision"), Ev.Float(1.0f), false);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleCounterUsableUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), CharT),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        FK2Val User = Ev.Param(TEXT("User"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return Ev.Var(TEXT("SeatController")).IsValidObj(); }, [&] { return User.IsValidObj(); } }, [&] {
            FK2Val PS = Ev.ExtGet(User, APawn::StaticClass(), TEXT("PlayerState"));
            Ev.If(PS.IsValidObj(), [&] {
                FK2Val RegK;
                Ev.IfElse(Ev.MapTryGet(Ev.Var(TEXT("PlayerKeysByState")), PS, RegK), [&] {
                    Ev.SelfCall(TEXT("EnsurePlayerProgressInitialized"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                    FK2Val PaidV; FK2Val HasP = Ev.MapTryGet(Ev.Var(TEXT("PlayerHasPaidEntryByKey")), RegK, PaidV);
                    Ev.IfElse(Ev.BoolAnd(HasP, PaidV), [&] {
                        FK2Val CurSeat = Ev.ExtGet(Ev.Var(TEXT("SeatController")), C.Seat, TEXT("SeatedCharacter"));
                        Ev.If(Ev.BoolAnd(Ev.Var(TEXT("BarCounter")).IsValidObj(), Ev.BoolOr(!CurSeat.IsValidObj(), CurSeat == User)), [&] {
                            Ev.CallOn(Ev.Var(TEXT("BarCounter")), C.Counter, TEXT("SetStoolIgnoredActor"), {
                                FK2Arg::Named(TEXT("InActor"), User),
                            });
                        });
                        FK2Val SeatOk;
                        Ev.CallOn(Ev.Var(TEXT("SeatController")), C.Seat, TEXT("SeatPlayerAtCounter"), {
                            FK2Arg::Named(TEXT("TargetChar"), User),
                            FK2Arg::Out(SeatOk, TEXT("bSuccess")),
                        });
                        FK2Val BC = Ev.Var(TEXT("BattleCore"));
                        Ev.If(Ev.BoolAnd(SeatOk, BC.IsValidObj()), [&] {
                            Ev.ExtSet(BC, C.Core, TEXT("ActiveDrinkerChar"), User);
                            Ev.SelfCall(TEXT("InitPlayerHandIfEmpty"),        { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                            Ev.SelfCall(TEXT("SnapshotSinglePlayerPreRound"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                            Ev.ExtSet(BC, C.Core, TEXT("ActivePlayerKey"), RegK);
                            FK2Val XP, AlcMax, HLim, TrkCnt, Lv;
                            Ev.SelfCall(TEXT("GetPlayerLiverXP"), { FK2Arg::Named(TEXT("PlayerKey"), RegK), FK2Arg::Out(XP, TEXT("TotalXP")) });
                            Ev.Call(C.Math, TEXT("CalcLiverLevelFromXP"), {
                                FK2Arg::Named(TEXT("TotalXP"), XP), FK2Arg::Named(TEXT("bHardMode"), Ev.Var(TEXT("bHardMode"))),
                                FK2Arg::Out(Lv, TEXT("Level")), FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),
                                FK2Arg::Out(TrkCnt, TEXT("TrickCount")), FK2Arg::Out(HLim, TEXT("HandLimit")),
                            });
                            Ev.ExtSet(BC, C.Core, TEXT("PlayerHandLimit"),  HLim);
                            Ev.ExtSet(BC, C.Core, TEXT("PlayerTrickCount"), TrkCnt);
                            Ev.ExtSet(BC, C.Core, TEXT("PlayerLiverLevel"), Lv);
                            Ev.ExtSet(BC, C.Core, TEXT("PlayerAlcoholMax"), AlcMax);
                            Ev.If(Ev.Var(TEXT("SoulAndRabbitManager")).IsValidObj(), [&] {
                                Ev.CallOn(Ev.Var(TEXT("SoulAndRabbitManager")), C.SoulMgr, TEXT("ApplyActivePlayerBonusesToBattleCore"), { FK2Arg::Named(TEXT("PlayerKey"), RegK) });
                            });
                            Ev.TryCast(Ev.ExtGet(User, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                                Ev.CallOn(IC, C.Intox, TEXT("SetDGRBaseAlcoholMax"), {
                                    FK2Arg::Named(TEXT("BaseAlcoholMax"), Ev.ExtGet(BC, C.Core, TEXT("PlayerAlcoholMax"))),
                                });
                            });
                            FK2Val EffM, CurA;
                            Ev.CallOn(BC, C.Core, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                            Ev.SelfCall(TEXT("PullCurrentAlcoholFromDRG"), {
                                FK2Arg::Named(TEXT("TargetChar"), User), FK2Arg::Named(TEXT("AlcoholMax"), EffM), FK2Arg::Out(CurA, TEXT("CurrentAlcohol")),
                            });
                            Ev.ExtSet(BC, C.Core, TEXT("PlayerCurrentAlcohol"), CurA);
                            Ev.If(Ev.ExtGet(BC, C.Core, TEXT("BattlePhase")) == 12, [&] {
                                Ev.If(Ev.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                                    Ev.CallOn(Ev.Var(TEXT("FemmeBillboard")), C.Femme, TEXT("Multicast_CancelDefeatSequence"));
                                });
                                GMRestartRoundBGM(Ev, C.Jukebox, C.Core, C.Math);
                                Ev.CallOn(BC, C.Core, TEXT("EnterPlayDrinkToBoard"));
                            });
                            Ev.SelfCall(TEXT("SyncActivePlayerHUDState"));
                            Ev.SelfCall(TEXT("SyncDiegeticScreenState"));
                        });
                    }, [&] {
                        FK2Val Br;
                        Ev.IfAnd({ [&] { return Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                            FK2Val Cost; Ev.Call(C.Math, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(Cost, TEXT("EntryCostCredits")) });
                            Ev.CallOn(Br, C.Bridge, TEXT("Client_RequestEntryPayment"), { FK2Arg::Named(TEXT("EntryCost"), Cost) });
                        }, [&] { Ev.Print(Ev.Str(TEXT("[DGR WARNING] Counter seat blocked: unpaid player has no PlayerBridge")), false); });
                    });
                }, [&] {
                    Ev.Print(Ev.Str(TEXT("[DGR WARNING] Counter seat blocked: PlayerKey not yet registered")), false);
                    FK2Val Br;
                    Ev.IfAnd({ [&] { return Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                        Ev.CallOn(Br, C.Bridge, TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), Ev.Str(TEXT("Инициализация профиля, повторите попытку"))) });
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("InitSession5Systems"), Diag);
        FK2Val Cnt = Ev.SpawnActor(C.Counter, K2Ops::MakeTransform(Ev, FVector(2312.6f, -693.6f, -687.6f), FRotator(0.f, -180.f, 0.f)));
        Ev.Set(TEXT("BarCounter"), Cnt);
        Ev.Set(TEXT("JukeboxController"), Ev.SpawnActor(C.Jukebox, K2Ops::MakeTransform(Ev, FVector(2329.8f, 427.7f, -699.5f), FRotator(0.f, -180.f, 0.f))));
        Ev.Set(TEXT("SeatController"),    Ev.SpawnActor(C.Seat,    K2Ops::MakeTransform(Ev, FVector(2312.6f, -565.0f, -625.0f), FRotator(0.f, -90.f, 0.f))));
        Ev.BindDelegate(Ev.ExtGet(Cnt, C.Counter, TEXT("CounterUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleCounterUsableUsed"));
        Ev.Print(Ev.Str(TEXT("[DGR_MOD] Session 5 BarCounter, JukeboxController and SeatController spawned")), false);
        Ev.SelfCall(TEXT("InitSession6Systems"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_CloseBarMenus"), Diag, {}, kNetMcRel);
        FK2Val WM = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        Ev.If(WM.IsValidObj(), [&] {
            Ev.TryCast(Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("GetCurrentWindow")), UBarMenuWidget::StaticClass(), [&](const FK2Val& Win) {
                Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("CloseWindow"), { FK2Arg::Named(TEXT("Window"), Win) });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_ClearSubtitles"), Diag, {}, kNetMcRel);
        Ev.SelfCall(TEXT("ClearNativeFemmeSubtitle"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("InitSession6Systems"), Diag);
        const FVector BaseLoc(2323.0f, -610.0f, -687.0f);
        FK2Val Deck = Ev.SpawnActor(C.Deck,    K2Ops::MakeTransform(Ev, BaseLoc));
        FK2Val VFX  = Ev.SpawnActor(C.VFX,     K2Ops::MakeTransform(Ev, BaseLoc));
        FK2Val Coin = Ev.SpawnActor(C.Coin,    K2Ops::MakeTransform(Ev, FVector(2312.6f, -648.0f, -562.0f), FRotator(0.0f, 90.0f, 0.0f)));
        FK2Val Core = Ev.SpawnActor(C.Core,    K2Ops::MakeTransform(Ev, BaseLoc));
        FK2Val SM   = Ev.SpawnActor(C.SoulMgr, K2Ops::MakeTransform(Ev, BaseLoc));
        Ev.Set(TEXT("DeckAndRules"),         Deck);
        Ev.Set(TEXT("DrinkVFXController"),   VFX);
        Ev.Set(TEXT("CoinFlipActor"),        Coin);
        Ev.Set(TEXT("BattleCore"),           Core);
        Ev.Set(TEXT("SoulAndRabbitManager"), SM);
        Ev.ExtSet(Core, C.Core, TEXT("OwnerGameManager"),   Ev.Self());
        Ev.ExtSet(Core, C.Core, TEXT("DeckAndRules"),       Deck);
        Ev.ExtSet(Core, C.Core, TEXT("DrinkVFXController"), VFX);
        Ev.ExtSet(Core, C.Core, TEXT("CoinFlipActor"),      Coin);
        Ev.CallOn(SM, C.SoulMgr, TEXT("InitManager"), {
            FK2Arg::Named(TEXT("InGM"), Ev.Self()), FK2Arg::Named(TEXT("InDeck"), Deck), FK2Arg::Named(TEXT("InCore"), Core),
        });
        Ev.Print(Ev.Str(TEXT("[DGR_MOD] Session 6 BattleCore, DeckAndRules, DrinkVFXController, CoinFlipActor and SoulAndRabbitManager spawned")), false);
        Ev.SelfCall(TEXT("BindChatCommandsOnServer"));
        K2Ops::SetSelfTimer(Ev, TEXT("TickFemmeIdleSoberingTimer"), Ev.Float(0.25f), true);
        Ev.End();
    }

    // 8. HandleBattleRoundEnded(Outcome, WonLevel)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleBattleRoundEnded"), Diag);
        Ev.Set(TEXT("bRoundActive"), false);
        Ev.SelfCall(TEXT("CommitPendingLiverXP"));

        Ev.If(Ev.Param(TEXT("Outcome")) == 2, [&] {
            FK2Val WonL = Ev.Param(TEXT("WonLevel"));
            Ev.Set(TEXT("LastWonLevel"),  WonL);
            Ev.Set(TEXT("LevelWinCount"), Ev.Var(TEXT("LevelWinCount")) + 1);
            Ev.Set(TEXT("SavedWonRound"), Ev.Var(TEXT("CurrentRound")));
            Ev.IfElse(Ev.Var(TEXT("LevelWinCount")) < 3, [&] {
                Ev.Set(TEXT("CurrentRound"), Ev.Var(TEXT("CurrentRound")) + 1);
            }, [&] {
                Ev.Set(TEXT("LevelWinCount"), 0);
                Ev.Set(TEXT("CurrentRound"),  1);
                Ev.Set(TEXT("CurrentLevel"),  Ev.Var(TEXT("CurrentLevel")) + 1);
            });
            Ev.SelfCall(TEXT("ClearAllPlayersRoundPenalties"));
            Ev.SelfCall(TEXT("WakeAllDownedInPlaceAt99"));
            FK2Val BC = Ev.Var(TEXT("BattleCore"));
            FK2Val BaseR = Ev.ExtGet(BC, C.Core, TEXT("LastBaseVictoryReward"));
            FK2Val Rew   = K2Ops::SelectInt(Ev, BaseR > 0, BaseR, Ev.ExtGet(BC, C.Core, TEXT("LastVictoryReward")));
            Ev.SelfCall(TEXT("AwardVictoryToParticipants"), { FK2Arg::Named(TEXT("RewardCoins"), Rew), FK2Arg::Named(TEXT("WonLevel"), WonL) });
            // Grant permanent Boris headwear mask to all participating dwarves upon winning round 4-3 (reaching Level 5)
            Ev.If(Ev.BoolAnd(WonL == 4, Ev.Var(TEXT("CurrentLevel")) >= 5), [&] {
                FK2Val Keys = Ev.MapKeys(Ev.Var(TEXT("PlayerBridges")));
                Ev.ForEach(Keys, [&](const FK2Val&, const FK2Val& PSObj) {
                    FK2Val BrRaw;
                    Ev.If(Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), PSObj, BrRaw), [&] {
                        Ev.TryCast(BrRaw, C.Bridge, [&](const FK2Val& Br) {
                            Ev.If(Ev.ExtGet(Br, C.Bridge, TEXT("bParticipatedInWonRound")), [&] {
                                Ev.CallOn(Br, C.Bridge, TEXT("Client_GrantBorisMaskReward"));
                            });
                        });
                    });
                });
            });
            FK2Val FB = Ev.Var(TEXT("FemmeBillboard"));
            FK2Val IsOK = Ev.ExtGet(BC, C.Core, TEXT("bLastIsOverkill"));
            FK2Val IsL4Final = Ev.BoolAnd(WonL == 4, Ev.Var(TEXT("SavedWonRound")) >= 3);
            Ev.If(IsOK, [&] { Ev.Set(TEXT("bLustSoulUnlocked"), true); });
            Ev.IfElse(Ev.BoolOr(IsOK, IsL4Final), [&] {
                Ev.If(FB.IsValidObj(), [&] { Ev.CallOn(FB, C.Femme, TEXT("StartOverkillPukeAndDepart"), { FK2Arg::Named(TEXT("WonLevel"), WonL) }); });
            }, [&] {
                Ev.If(FB.IsValidObj(), [&] {
                    Ev.CallOn(FB, C.Femme, TEXT("StartNormalDefeatPuke"), {
                        FK2Arg::Named(TEXT("WonLevel"), WonL), FK2Arg::Named(TEXT("WonRound"), Ev.Var(TEXT("SavedWonRound"))),
                    });
                });
            });
            Ev.SelfCall(TEXT("EndRoundToSideA"));
            FK2Val SM = Ev.Var(TEXT("SoulAndRabbitManager"));
            Ev.If(SM.IsValidObj(), [&] {
                Ev.CallOn(SM, C.SoulMgr, TEXT("OnRoundEndedCleanup"));
                Ev.CallOn(SM, C.SoulMgr, TEXT("OnIntermissionStarted"));
            });
        });
        Ev.End();
    }

    // 9. EnforcePassedOutReviveBlock, HandleDGRTeamPassedOut, TickWipeCountdown
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("EnforcePassedOutReviveBlock"), Diag);
        FK2Val Ch = Ev.Param(TEXT("TargetChar"));
        Ev.If(Ch.IsValidObj(), [&] {
            // Release soul interact lock & close modal if player passes out mid-inspection
            Ev.TryCast(Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), C.Intox, [&](const FK2Val& IC) {
                Ev.CallOn(IC, C.Intox, TEXT("SetDGRSoulInteractLock"), { FK2Arg::Named(TEXT("bLocked"), Ev.Bool(false)) });
            });
            FK2Val ChPS = Ev.ExtGet(Ch, APawn::StaticClass(), TEXT("PlayerState"));
            Ev.If(ChPS.IsValidObj(), [&] {
                FK2Val BrRaw;
                Ev.If(Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), ChPS, BrRaw), [&] {
                    Ev.TryCast(BrRaw, C.Bridge, [&](const FK2Val& Br) {
                        Ev.CallOn(Br, C.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                    });
                });
            });
            FK2Val Key, Down;
            Ev.SelfCall(TEXT("ResolvePlayerKeyForChar"), { FK2Arg::Named(TEXT("TargetChar"), Ch), FK2Arg::Out(Key, TEXT("PlayerKey")) });
            Ev.SelfCall(TEXT("IsPlayerDownedInGame"),    { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Down, TEXT("bIsDowned")) });
            Ev.If(Down, [&] {
                FK2Val Us = Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("UsableComponent"));
                Ev.If(Us.IsValidObj(), [&] { Ev.CallOn(Us, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), Ev.Bool(false)) }); });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleDGRTeamPassedOut"), Diag);
        FK2Val SC = Ev.Var(TEXT("SeatController"));
        FK2Val HasSeated = Ev.Select(SC.IsValidObj(), BoolT,
                                     [&] { return Ev.ExtGet(SC, C.Seat, TEXT("SeatedCharacter")).IsValidObj(); },
                                     [&] { return Ev.Bool(false); });
        Ev.If(Ev.BoolAnd(Ev.BoolAnd(Ev.Var(TEXT("bInDGRGame")), !Ev.Var(TEXT("bWipeCountdownActive"))), !HasSeated), [&] {
            FK2Val HasLP; Ev.SelfCall(TEXT("HasAnyDownedPlayerAvailableLP"), { FK2Arg::Out(HasLP, TEXT("bHasLP")) });
            Ev.IfElse(HasLP, [&] {
                FK2Val WipeSec; Ev.Call(C.Math, TEXT("GetMainGameRuleConfig"), { FK2Arg::Out(WipeSec, TEXT("WipeCountdownSec")) });
                Ev.Set(TEXT("bWipeCountdownActive"),   true);
                Ev.Set(TEXT("WipeCountdownRemaining"), WipeSec);
                FK2Val H = Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                    FK2Arg::Named(TEXT("Object"), Ev.Self()), FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("TickWipeCountdown"))),
                    FK2Arg::Named(TEXT("Time"), Ev.Float(0.25f)), FK2Arg::Named(TEXT("bLooping"), Ev.Bool(true)),
                });
                Ev.Set(TEXT("WipeCountdownHandle"), H);
            }, [&] { Ev.SelfCall(TEXT("TriggerRunDefeat"), { FK2Arg::Named(TEXT("bUseMedBay"), Ev.Bool(true)) }); });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TickWipeCountdown"), Diag);
        FK2Val SC = Ev.Var(TEXT("SeatController"));
        FK2Val HasSeated = Ev.Select(SC.IsValidObj(), BoolT,
                                     [&] { return Ev.ExtGet(SC, C.Seat, TEXT("SeatedCharacter")).IsValidObj(); },
                                     [&] { return Ev.Bool(false); });
        Ev.IfElse(Ev.BoolAnd(Ev.Var(TEXT("bWipeCountdownActive")), !HasSeated), [&] {
            FK2Val AllPO; Ev.SelfCall(TEXT("IsAllPlayersPassedOut"), { FK2Arg::Out(AllPO, TEXT("bAllPassedOut")) });
            Ev.IfElse(AllPO, [&] {
                FK2Val HasLP; Ev.SelfCall(TEXT("HasAnyDownedPlayerAvailableLP"), { FK2Arg::Out(HasLP, TEXT("bHasLP")) });
                Ev.IfElse(HasLP, [&] {
                    Ev.Set(TEXT("WipeCountdownRemaining"), Ev.Var(TEXT("WipeCountdownRemaining")) - 0.25f);
                    Ev.If(Ev.Var(TEXT("WipeCountdownRemaining")) <= 0.0f, [&] {
                        Ev.SelfCall(TEXT("TriggerRunDefeat"), { FK2Arg::Named(TEXT("bUseMedBay"), Ev.Bool(true)) });
                    });
                }, [&] { Ev.SelfCall(TEXT("TriggerRunDefeat"), { FK2Arg::Named(TEXT("bUseMedBay"), Ev.Bool(true)) }); });
            }, [&] { Ev.SelfCall(TEXT("CancelWipeCountdown")); });
        }, [&] { Ev.SelfCall(TEXT("CancelWipeCountdown")); });
        Ev.End();
    }

    // 10. SyncAllBridgeSession7HUDStates, RefreshAllLocalSession7HUDs, TickFemmeIdleSoberingTimer, OnReps
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncAllBridgeSession7HUDStates"), Diag);
        F.ForEach(K2Ops::GetAllActorsOfClass(F, C.Bridge), [&](const FK2Val&, const FK2Val& A) {
            F.TryCast(A, C.Bridge, [&](const FK2Val& Br) {
                FK2Val PS = F.ExtGet(Br, C.Bridge, TEXT("OwnerPlayerState"));
                GMResolveCharFromPS(F, PS, [&](const FK2Val& Ch) {
                    FK2Val Key, CanIW, CanSur, LP;
                    F.SelfCall(TEXT("ResolvePlayerKeyForChar"),   { FK2Arg::Named(TEXT("TargetChar"), Ch),  FK2Arg::Out(Key, TEXT("PlayerKey")) });
                    F.SelfCall(TEXT("CanPlayerActivateIronWill"), { FK2Arg::Named(TEXT("PlayerKey"), Key),  FK2Arg::Out(CanIW, TEXT("bCanActivate")) });
                    F.SelfCall(TEXT("CanPlayerSurrender"),        { FK2Arg::Named(TEXT("PlayerKey"), Key),  FK2Arg::Out(CanSur, TEXT("bCanSurrender")) });
                    F.SelfCall(TEXT("GetPlayerCurrentLP"),        { FK2Arg::Named(TEXT("PlayerKey"), Key),  FK2Arg::Out(LP, TEXT("CurrentLP")) });
                    F.ExtSet(Br, C.Bridge, TEXT("bRepCanActivateIronWill"), CanIW);
                    F.ExtSet(Br, C.Bridge, TEXT("RepCurrentLP"),            LP);
                    F.ExtSet(Br, C.Bridge, TEXT("bRepCanSurrender"),        CanSur);
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("RefreshAllLocalSession7HUDs"), Diag);
        F.ForEach(K2Ops::GetAllActorsOfClass(F, C.Bridge), [&](const FK2Val&, const FK2Val& A) {
            F.TryCast(A, C.Bridge, [&](const FK2Val& Br) { F.CallOn(Br, C.Bridge, TEXT("RefreshLocalSession7HUDs")); });
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_ShowBackroomEasterEggSub"), Diag, {}, kNetMcRel);
        FK2Val Cult = Ev.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture"));
        FK2Val IsRu = K2Ops::StringContains(Ev, Cult, Ev.Str(TEXT("ru")));
        Ev.SelfCall(TEXT("DispatchNativeFemmeSubtitle"), {
            FK2Arg::Named(TEXT("InSpeaker"),  K2Ops::SelectString(Ev, IsRu, Ev.Str(UTF8_TO_TCHAR(u8"ЦЕНТР УПРАВЛЕНИЯ")), Ev.Str(TEXT("MISSION CONTROL")))),
            FK2Arg::Named(TEXT("InText"),     K2Ops::SelectString(Ev, IsRu,
                Ev.Str(UTF8_TO_TCHAR(u8"Отставить, шахтёры! Руководство запрещает флирт и любые контакты с персоналом бара, особенно когда он без сознания в подсобке. Вернитесь к работе!")),
                Ev.Str(TEXT("Stand down, miners! Management strictly prohibits fraternizing with bar staff, especially while they are passed out in the backroom. Get back to work!")))),
            FK2Arg::Named(TEXT("InDuration"), Ev.Float(7.5f)),
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleBackroomEasterEggUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), CharT),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        FK2Val FB = Ev.Var(TEXT("FemmeBillboard"));
        Ev.IfAnd({
            [&] { return Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")); },
            [&] { return FB.IsValidObj(); },
            [&] { return Ev.ExtGet(FB, C.Femme, TEXT("BackroomState")) == 3; },
            [&] { return !Ev.ExtGet(FB, C.Femme, TEXT("bBackroomEasterEggUsed")); },
        }, [&] {
            Ev.ExtSet(FB, C.Femme, TEXT("bBackroomEasterEggUsed"), Ev.Bool(true));
            Ev.CallOn(Ev.ExtGet(FB, C.Femme, TEXT("BackroomUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), {
                FK2Arg::Named(TEXT("CanUse"), Ev.Bool(false)),
            });
            Ev.SelfCall(TEXT("Multicast_PlayCombatAudio"), {
                FK2Arg::Named(TEXT("SoundAssetPath"), Ev.Str(TEXT("/Game/DGR_Mod/Audio/VO/VO_MC_BackroomFlirt.VO_MC_BackroomFlirt"))),
                FK2Arg::Named(TEXT("bIs2D"),          Ev.Bool(true)),
                FK2Arg::Named(TEXT("StartTime"),      Ev.Float(0.0f)),
            });
            Ev.SelfCall(TEXT("Multicast_ShowBackroomEasterEggSub"));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TickFemmeIdleSoberingTimer"), Diag);
        Ev.SelfCall(TEXT("TickFemmeIdleSobering"), { FK2Arg::Named(TEXT("DeltaSeconds"), Ev.Float(0.25f)) });
        Ev.SelfCall(TEXT("TrackAllPlayersIntoxication"));
        Ev.SelfCall(TEXT("SyncAllBridgeSession7HUDStates"));
        Ev.If(Ev.BoolAnd(Ev.Var(TEXT("bInDGRGame")), !Ev.Var(TEXT("bWipeCountdownActive"))), [&] {
            FK2Val AllPO;
            Ev.SelfCall(TEXT("IsAllPlayersPassedOut"), { FK2Arg::Out(AllPO, TEXT("bAllPassedOut")) });
            Ev.If(AllPO, [&] { Ev.SelfCall(TEXT("HandleDGRTeamPassedOut")); });
        });
        Ev.End();
    }
    for (const TCHAR* RepVar : { TEXT("DownedInGamePlayers"), TEXT("bWipeCountdownActive") }) {
        FK2Builder R = FK2Builder::BeginOnRep(GMBP, RepVar, Diag);
        R.SelfCall(TEXT("RefreshAllLocalSession7HUDs"));
        R.End();
    }
}

} // namespace DGRK2
