#include "DGRK2CombatAV.h"
#include "DGRK2GameManager.h"
#include "DGRK2GameManagerInternal.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "ActorFunctionLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "PlayerCharacterID.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

constexpr uint32 kNetMulticastRel = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;

void PlayAudio(FK2Builder& F, const FK2Val& PathStr, bool bIs2D, float StartTime = 0.0f) {
    F.SelfCall(TEXT("Multicast_PlayCombatAudio"), {
        FK2Arg::Named(TEXT("SoundAssetPath"), PathStr),
        FK2Arg::Named(TEXT("bIs2D"),          F.Bool(bIs2D)),
        FK2Arg::Named(TEXT("StartTime"),      F.Float(StartTime)),
    });
}

void FemmeSpeak(FK2Builder& F, const FK2Val& LocRow, float Dur) {
    F.SelfCall(TEXT("Multicast_FemmeSpeak"), {
        FK2Arg::Named(TEXT("LocRowName"),  LocRow),
        FK2Arg::Named(TEXT("ClipRowName"), F.Name(TEXT("None"))),
        FK2Arg::Named(TEXT("Duration"),    F.Float(Dur)),
    });
}

void CoreSafeInts(FK2Builder& F, UClass* CoreClass, FK2Val& OutLvl, FK2Val& OutRnd, FK2Val& OutAlc, FK2Val& OutMax) {
    FK2Val BC = F.Var(TEXT("BattleCore"));
    FK2Val Ok = BC.IsValidObj();
    OutLvl = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentLevel")); },      [&] { return F.Int(1); });
    OutRnd = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentRound")); },      [&] { return F.Int(1); });
    OutAlc = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol")); }, [&] { return F.Int(0); });
    OutMax = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("FamAlcoholMax")); },     [&] { return F.Int(6); });
}

FK2Val ComputePhase(FK2Builder& F, UClass* MathClass, const FK2Val& Lvl, const FK2Val& Rnd, const FK2Val& Alc) {
    FK2Val Ph;
    F.Call(MathClass, TEXT("ComputeFemmePhase"), {
        FK2Arg::Named(TEXT("Level"), Lvl), FK2Arg::Named(TEXT("Round"), Rnd), FK2Arg::Named(TEXT("FamAlcohol"), Alc),
        FK2Arg::Out(Ph, TEXT("Phase")),
    });
    return Ph;
}

FK2Val ResolveFemmeClip(FK2Builder& F, UClass* FemmeClass, const FK2Val& Cat, const FK2Val& Lvl, const FK2Val& Alc, const FK2Val& Rnd) {
    FK2Val Row;
    F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("ResolveDGRAnimClip"), {
        FK2Arg::Named(TEXT("Category"), Cat), FK2Arg::Named(TEXT("Level"), Lvl),
        FK2Arg::Named(TEXT("FamAlcohol"), Alc), FK2Arg::Named(TEXT("Round"), Rnd),
        FK2Arg::Out(Row, TEXT("ClipRowName")),
    });
    return Row;
}

void PlayFemmeSeqEx(FK2Builder& F, UClass* FemmeClass, const FK2Val& First, const FK2Val& Q1, const FK2Val& Q2, const FK2Val& Idle, bool bHoldFinal) {
    F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayCombatClipSeqEx"), {
            FK2Arg::Named(TEXT("FirstClip"), First), FK2Arg::Named(TEXT("QueuedClip"), Q1),
            FK2Arg::Named(TEXT("QueuedClip2"), Q2),  FK2Arg::Named(TEXT("IdleFallback"), Idle),
            FK2Arg::Named(TEXT("bHoldFinal"), F.Bool(bHoldFinal)),
        });
    });
}

void PlayFemmeVfx(FK2Builder& F, UClass* FemmeClass, const FK2Val& VfxRow) {
    F.Set(TEXT("LastPlayedVfxBanner"), VfxRow);
    F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayVfxFlipbook"), {
            FK2Arg::Named(TEXT("FlipbookRowName"), VfxRow),
        });
    });
}

void PlaySeatGesture(FK2Builder& F, UClass* SeatClass, const TCHAR* GestureId, bool bShowShot) {
    F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("SeatController")), SeatClass, TEXT("Multicast_PlayDGRGesture"), {
            FK2Arg::Named(TEXT("GestureId"), F.Name(GestureId)), FK2Arg::Named(TEXT("bShowShotGlass"), F.Bool(bShowShot)),
        });
    });
}

FK2Val NormCutInCat(FK2Builder& F, const FK2Val& Raw) {
    FK2Val IsBot = K2Ops::StringContains(F, Raw, F.Str(TEXT("Bottle")));
    FK2Val IsCrd = K2Ops::StringContains(F, Raw, F.Str(TEXT("Card")));
    return K2Ops::SelectString(F, IsBot, F.Str(TEXT("BOTTLE")),
           K2Ops::SelectString(F, IsCrd, F.Str(TEXT("CARD")), F.Str(TEXT("RULE"))));
}

} // namespace

void AddCombatAVSkeletonOnGameManager(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType NameT = FK2Emitter::PinName(), IntT = FK2Emitter::PinInt(), StrT = FK2Emitter::PinString(),
                          BoolT = FK2Emitter::PinBool(), FltT = FK2Emitter::PinFloat();
    FK2Emitter::AddVariable(GMBP, TEXT("LastAVEventName"),                NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("AVEventCount"),                   IntT,  { TEXT("0") },    Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastPlayedCombatSoundPath"),      StrT,  { TEXT("") },     Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastPlayedCombatSoundStartTime"), FltT,  { TEXT("0.0") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastPlayedVfxBanner"),            NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastSpokenLocRow"),               NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingTrickVfxRow"),             NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingTrickSEPath"),             StrT,  { TEXT("") },     Diag);

    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_PlayCombatAudio"), Diag, {
        FK2ParamSpec::In(TEXT("SoundAssetPath"), StrT),
        FK2ParamSpec::In(TEXT("bIs2D"),          BoolT),
        FK2ParamSpec::In(TEXT("StartTime"),      FltT),
    }, kNetMulticastRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_SyncTrayGlasses"), Diag, {
        FK2ParamSpec::In(TEXT("bBroken0"), BoolT), FK2ParamSpec::In(TEXT("bBroken1"), BoolT), FK2ParamSpec::In(TEXT("bBroken2"), BoolT),
    }, kNetMulticastRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedPukeyKiss"),    Diag).End(); FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerPukeyKissFemmeFright"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedTrickCutIn"),   Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerBreakthroughShatter"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerBellSecondGlassTake"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerEngineerScannerReveal"), Diag).End(); FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerScoutTakeAndFly"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("GetSeatedBreakthroughDelay"), Diag, { FK2ParamSpec::Out(TEXT("DelaySeconds"), FltT) }).End(); FK2Builder::BeginFunction(GMBP, TEXT("AutoUnseatIfMultipleDwarvesInBar"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("ExecuteCheerAVBody"), Diag, {
        FK2ParamSpec::In(TEXT("FamAlc"), IntT),
        FK2ParamSpec::In(TEXT("FamMax"), IntT),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("NotifyBattlePhaseAV"), Diag, {
        FK2ParamSpec::In(TEXT("EventCode"), NameT), FK2ParamSpec::In(TEXT("ParamA"), IntT), FK2ParamSpec::In(TEXT("ParamB"), IntT),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("SyncActivePlayerHUDState"), Diag).End();
}

bool FinalizeCombatAVOnGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr) {
    UBlueprint* GMBP     = Ctx.GMBP;
    UClass* LocClass     = Ctx.LocBP->GeneratedClass;
    UClass* FemmeClass   = Ctx.FemmeBP->GeneratedClass;
    UClass* CounterClass = Ctx.BarCounterBP->GeneratedClass;
    UClass* TapsClass    = Ctx.BeerTapsBP->GeneratedClass;
    UClass* JBClass      = Ctx.JukeboxCtrlBP->GeneratedClass;
    UClass* SeatClass    = Ctx.SeatCtrlBP->GeneratedClass;
    UClass* ShotClass    = Ctx.ShotGlassBP->GeneratedClass;
    UClass* CoreClass    = Ctx.BattleCoreBP->GeneratedClass;
    UClass* BridgeClass  = Ctx.BridgeBP->GeneratedClass;
    UClass* MathClass    = Ctx.BattleMathBP->GeneratedClass;

    FK2Diag Diag;
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType NameT    = FK2Emitter::PinName();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);

    FK2Emitter::AddVariable(GMBP, TEXT("bFemmeSuggestedOnce"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingPostWinLevel"), IntT,  { TEXT("1") },     Diag);
    if (!AddDialogueHelperFunctions(GMBP, MathClass, OutErr)) return false;

    // 1. Speech & delayed AV custom events
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayDrinkReactionSpeech"), Diag);
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return Ev.Var(TEXT("BattleCore")).IsValidObj(); } }, [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(Ev, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Ph     = ComputePhase(Ev, MathClass, Lvl, Rnd, Alc);
            FK2Val Strong = Ev.ExtGet(Ev.Var(TEXT("BattleCore")), CoreClass, TEXT("bLastFamDrinkStrong"));
            FK2Val C01    = K2Ops::SelectInt(Ev, Strong, Ev.Int(5), Ev.Int(4));
            FK2Val C4     = K2Ops::SelectInt(Ev, Strong, Ev.Int(6), Ev.Int(4));
            FK2Val Row;
            Ev.SelfCall(TEXT("PickBattlePhaseLine"), {
                FK2Arg::Named(TEXT("CategoryPrefix"), K2Ops::SelectString(Ev, Strong, Ev.Str(TEXT("BATTLE_D-HIGH")), Ev.Str(TEXT("BATTLE_D-LOW")))),
                FK2Arg::Named(TEXT("Phase"), Ph), FK2Arg::Named(TEXT("CountP01"), C01), FK2Arg::Named(TEXT("CountP23"), C01),
                FK2Arg::Named(TEXT("CountP4"), C4), FK2Arg::Named(TEXT("bUsePhase020"), Ev.Bool(false)),
                FK2Arg::Out(Row, TEXT("LocRowName")),
            });
            FemmeSpeak(Ev, Row, 3.0f);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayPostWinGreetingSpeech"), Diag);
        Ev.If(!Ev.Var(TEXT("bRoundActive")), [&] {
            FK2Val Row;
            Ev.SelfCall(TEXT("PickPostWinGreetingLine"), { FK2Arg::Named(TEXT("Level"), Ev.Var(TEXT("PendingPostWinLevel"))), FK2Arg::Out(Row, TEXT("LocRowName")) });
            FemmeSpeak(Ev, Row, 4.0f);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayPostDefeatReturnSpeech"), Diag);
        Ev.If(!Ev.Var(TEXT("bRoundActive")), [&] {
            FK2Val Row;
            Ev.SelfCall(TEXT("PickReturnAfterDefeatLine"), { FK2Arg::Named(TEXT("Level"), Ev.Var(TEXT("CurrentLevel"))), FK2Arg::Out(Row, TEXT("LocRowName")) });
            FemmeSpeak(Ev, Row, 4.0f);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayDelayedDrawSpeech"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); }, [&] { return Ev.ExtGet(BC, CoreClass, TEXT("BattlePhase")) == 13; } }, [&] {
            FK2Val Row; Ev.SelfCall(TEXT("PickDrawLine"), { FK2Arg::Out(Row, TEXT("LocRowName")) });
            FemmeSpeak(Ev, Row, 4.0f);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedPukeyKiss"), Diag);
        Ev.If(Ev.Var(TEXT("bRoundActive")), [&] {
            PlaySeatGesture(Ev, SeatClass, TEXT("PukeyKiss"), false);
            Ev.If(Ev.Var(TEXT("BarCounter")).IsValidObj(), [&] { Ev.CallOn(Ev.Var(TEXT("BarCounter")), CounterClass, TEXT("Multicast_StartChainBreakSequence")); });
            PlayAudio(Ev, Ev.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_T_PLAYER_PUKEYKISS_A_SE.SW_DGR_T_PLAYER_PUKEYKISS_A_SE")), false);
            // Switch Femme to frightened round-eyes sprite at t=2.80s (stage 2: exact moment dwarf lands on counter!)
            K2Ops::SetSelfTimer(Ev, TEXT("TriggerPukeyKissFemmeFright"), Ev.Float(2.80f));
            // Play full 12.25s movie-synced voice line (000/010/020/030) and trigger fullscreen 1P video ONLY for the seated player
            FK2Val Row;
            Ev.SelfCall(TEXT("PickPlayerCardLine"), { FK2Arg::Named(TEXT("CardPrefix"), Ev.Str(TEXT("BATTLE_TRICK_PUKEYKISS_"))), FK2Arg::Out(Row, TEXT("LocRowName")) });
            FemmeSpeak(Ev, Row, 11.5f);
            FK2Val SC = Ev.Var(TEXT("SeatController"));
            Ev.If(SC.IsValidObj(), [&] {
                FK2Val SPS = Ev.ExtGet(SC, SeatClass, TEXT("SeatedPlayerState"));
                FK2Val Br;
                Ev.IfAnd({ [&] { return SPS.IsValidObj(); }, [&] { return Ev.MapTryGet(Ev.Var(TEXT("PlayerBridges")), SPS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                    Ev.CallOn(Br, BridgeClass, TEXT("Client_PlayPukeyKissVideo"));
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedTrickCutIn"), Diag);
        Ev.If(Ev.Var(TEXT("PendingTrickVfxRow")) != Ev.Name(TEXT("None")), [&] {
            PlayFemmeVfx(Ev, FemmeClass, Ev.Var(TEXT("PendingTrickVfxRow")));
        });
        Ev.If(K2Ops::StringLength(Ev, Ev.Var(TEXT("PendingTrickSEPath"))) > 0, [&] {
            PlayAudio(Ev, Ev.Var(TEXT("PendingTrickSEPath")), false);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_PlayCombatAudio"), Diag, {}, kNetMulticastRel);
        FK2Val Path  = Ev.Param(TEXT("SoundAssetPath"));
        FK2Val Start = Ev.Param(TEXT("StartTime"));
        Ev.Set(TEXT("LastPlayedCombatSoundPath"),      Path);
        Ev.Set(TEXT("LastPlayedCombatSoundStartTime"), Start);
        Ev.If(K2Ops::StringLength(Ev, Path) > 0, [&] {
            Ev.IfElse(Ev.Param(TEXT("bIs2D")), [&] {
                FK2Val S = Ev.LoadAsset(Path, USoundBase::StaticClass());
                Ev.If(S.IsValidObj(), [&] {
                    Ev.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                        FK2Arg::Named(TEXT("Sound"),     S),
                        FK2Arg::Named(TEXT("StartTime"), Start),
                    });
                });
            }, [&] {
                FK2Val SW = Ev.LoadAsset(Path, USoundWave::StaticClass());
                Ev.If(SW.IsValidObj(), [&] {
                    Ev.Set(TEXT("bUseCombatSfxB"), !Ev.Var(TEXT("bUseCombatSfxB")));
                    FK2Val BarLoc = K2Ops::MakeVector(Ev, 2312.6f, -693.6f, -600.0f);
                    auto PlaySlot = [&](const TCHAR* Comp) {
                        FK2Val AC = Ev.Var(Comp);
                        Ev.CallOn(AC, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), {
                            FK2Arg::Named(TEXT("NewLocation"), BarLoc), FK2Arg::Named(TEXT("bSweep"), Ev.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), Ev.Bool(true)),
                        });
                        Ev.CallOn(AC, UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), SW) });
                        Ev.CallOn(AC, UAudioComponent::StaticClass(), TEXT("Play"),     { FK2Arg::Named(TEXT("StartTime"), Start) });
                    };
                    Ev.IfElse(Ev.Var(TEXT("bUseCombatSfxB")), [&] { PlaySlot(TEXT("CombatSfxAudioB")); }, [&] { PlaySlot(TEXT("CombatSfxAudioA")); });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_SyncTrayGlasses"), Diag, {}, kNetMulticastRel);
        Ev.If(Ev.Var(TEXT("BarCounter")).IsValidObj(), [&] {
            Ev.CallOn(Ev.Var(TEXT("BarCounter")), CounterClass, TEXT("SyncTrayGlasses"), {
                FK2Arg::Named(TEXT("bBroken0"), Ev.Param(TEXT("bBroken0"))),
                FK2Arg::Named(TEXT("bBroken1"), Ev.Param(TEXT("bBroken1"))),
                FK2Arg::Named(TEXT("bBroken2"), Ev.Param(TEXT("bBroken2"))),
            });
        });
        Ev.End();
    }

    if (!AddCombatAVV12HelpersOnGameManager(Ctx, OutErr)) return false;

    // 2. NotifyBattlePhaseAV(EventCode, ParamA, ParamB)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("NotifyBattlePhaseAV"), Diag, {
            FK2ParamSpec::In(TEXT("EventCode"), NameT), FK2ParamSpec::In(TEXT("ParamA"), IntT), FK2ParamSpec::In(TEXT("ParamB"), IntT),
        });
        FK2Val EvC = F.Param(TEXT("EventCode")), PA = F.Param(TEXT("ParamA")), PB = F.Param(TEXT("ParamB"));
        F.Set(TEXT("AVEventCount"), F.Var(TEXT("AVEventCount")) + 1);
        F.Set(TEXT("LastAVEventName"), EvC);

        // ClearTray
        F.If(EvC == F.Name(TEXT("ClearTray")), [&] {
            F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("ClearTray"));
            });
        });

        // IntoxGain (staged post-drink 3D monitor count-up + drunk beer emblems)
        F.If(EvC == F.Name(TEXT("IntoxGain")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.IfAnd({ [&] { return F.Var(TEXT("BarCounter")).IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
                FK2Val EffPlMax;
                F.CallOn(BC, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffPlMax, TEXT("MaxAlc")) });
                FK2Val Dur = K2Ops::SelectFloat(F, F.ExtGet(BC, CoreClass, TEXT("CheerHoldSeconds")) > 0.0f, F.Float(1.65f), F.Float(0.0f));
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("Multicast_PlayIntoxGainAnim"), {
                    FK2Arg::Named(TEXT("FamDrink0"),    F.ExtGet(BC, CoreClass, TEXT("LastFamDrinkID0"))),
                    FK2Arg::Named(TEXT("FamDrink1"),    F.ExtGet(BC, CoreClass, TEXT("LastFamDrinkID1"))),
                    FK2Arg::Named(TEXT("PlayerDrink0"), F.ExtGet(BC, CoreClass, TEXT("LastPlayerDrinkID0"))),
                    FK2Arg::Named(TEXT("PlayerDrink1"), F.ExtGet(BC, CoreClass, TEXT("LastPlayerDrinkID1"))),
                    FK2Arg::Named(TEXT("FamFrom"),      F.ExtGet(BC, CoreClass, TEXT("LastFamAlcBeforeDrink"))),
                    FK2Arg::Named(TEXT("FamTo"),        F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol"))),
                    FK2Arg::Named(TEXT("FamMax"),       F.ExtGet(BC, CoreClass, TEXT("FamAlcoholMax"))),
                    FK2Arg::Named(TEXT("FamDelta"),     F.ExtGet(BC, CoreClass, TEXT("LastFamDelta"))),
                    FK2Arg::Named(TEXT("PlayerFrom"),   F.ExtGet(BC, CoreClass, TEXT("LastPlayerAlcBeforeDrink"))),
                    FK2Arg::Named(TEXT("PlayerTo"),     F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol"))),
                    FK2Arg::Named(TEXT("PlayerMax"),    EffPlMax),
                    FK2Arg::Named(TEXT("PlayerDelta"),  F.ExtGet(BC, CoreClass, TEXT("LastPlayerDelta"))),
                    FK2Arg::Named(TEXT("AnimDuration"), Dur),
                });
            });
        });

        // CardGain (world-space 3D flying card from right monitor beer emblem into seated dwarf, visible to all players)
        F.If(EvC == F.Name(TEXT("CardGain")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.IfAnd({ [&] { return F.Var(TEXT("BarCounter")).IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
                FK2Val Rk;
                F.CallOn(BC, CoreClass, TEXT("GetSkillRank"), {
                    FK2Arg::Named(TEXT("SkillID"), PB),
                    FK2Arg::Out(Rk, TEXT("Rank")),
                });
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("Multicast_PlayWorldCardGain"), {
                    FK2Arg::Named(TEXT("DrinkID"), PA),
                    FK2Arg::Named(TEXT("SkillID"), PB),
                    FK2Arg::Named(TEXT("Rank"),    Rk + 1),
                });
            });
        });

        // PlayDrinkToBoard
        F.If(EvC == F.Name(TEXT("PlayDrinkToBoard")), [&] {
            F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                FK2Val Taps = F.ExtGet(F.Var(TEXT("BarCounter")), CounterClass, TEXT("BeerTaps"));
                F.If(Taps.IsValidObj(), [&] { F.CallOn(Taps, TapsClass, TEXT("TriggerShotPourSequence")); });
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("TriggerGlassRefill"));
            });
            F.SelfCall(TEXT("Multicast_SyncTrayGlasses"), { F.Bool(false), F.Bool(false), F.Bool(false) });
            F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                FK2Val SG = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("ShotGlassItem"));
                F.If(SG.IsValidObj(), [&] {
                    F.CallOn(SG, ShotClass, TEXT("SetShotVisible"), { FK2Arg::Named(TEXT("bVisible"), F.Bool(false)) });
                    F.ExtSet(F.Var(TEXT("SeatController")), SeatClass, TEXT("bShotGlassHeld"), F.Bool(false));
                });
            });
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val PAlc = F.Select(F.Var(TEXT("BattleCore")).IsValidObj(), IntT,
                                   [&] { return F.ExtGet(F.Var(TEXT("BattleCore")), CoreClass, TEXT("PlayerCurrentAlcohol")); }, [&] { return F.Int(0); });
            FK2Val IdleR = ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd);
            FK2Val IsOpen = F.BoolAnd(F.Var(TEXT("BattleCore")).IsValidObj(),
                                      F.BoolAnd((((K2Ops::MaxInt(F, Lvl, F.Int(1)) - 1) % 4) + 1) != 4, F.BoolAnd(Rnd == 1, F.BoolAnd(Alc == 0, F.BoolAnd(PAlc == 0, PA == 0)))));
            F.IfElse(IsOpen, [&] {
                PlayFemmeSeqEx(F, FemmeClass, F.Name(TEXT("DA_FamAnim_Bow_A_01")), F.Name(TEXT("None")), F.Name(TEXT("None")), IdleR, false);
            }, [&] {
                F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("ReleaseHoldAndSetIdle"), { FK2Arg::Named(TEXT("NewIdleClip"), IdleR) });
                });
            });
            FK2Val Ph = ComputePhase(F, MathClass, Lvl, Rnd, Alc);
            F.IfElse(PA > 0, [&] {
                PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_BottleChange.SW_DGR_BottleChange")), false);
                FK2Val Row; F.SelfCall(TEXT("PickBattlePhaseLine"), {
                    FK2Arg::Named(TEXT("CategoryPrefix"), F.Str(TEXT("BATTLE_B-CANCEL"))), FK2Arg::Named(TEXT("Phase"), Ph),
                    FK2Arg::Named(TEXT("CountP01"), F.Int(4)), FK2Arg::Named(TEXT("CountP23"), F.Int(4)),
                    FK2Arg::Named(TEXT("CountP4"), F.Int(6)), FK2Arg::Named(TEXT("bUsePhase020"), F.Bool(true)),
                    FK2Arg::Out(Row, TEXT("LocRowName")),
                });
                FemmeSpeak(F, Row, 3.0f);
            }, [&] {
                PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_PutGlass.SW_DGR_PutGlass")), false);
                FK2Val Row; F.SelfCall(TEXT("PickBottleWaitLine"), {
                    FK2Arg::Named(TEXT("Level"), Lvl), FK2Arg::Named(TEXT("Phase"), Ph),
                    FK2Arg::Named(TEXT("FamAlcohol"), Alc), FK2Arg::Named(TEXT("FamAlcoholMax"), MaxA),
                    FK2Arg::Out(Row, TEXT("LocRowName")),
                });
                FemmeSpeak(F, Row, 3.5f);
            });
        });

        // Shuffle
        F.If(EvC == F.Name(TEXT("Shuffle")), [&] {
            F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] { F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("TriggerChaosShuffle")); });
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val IdleR = ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd);
            F.If(F.BoolAnd((((K2Ops::MaxInt(F, Lvl, F.Int(1)) - 1) % 4) + 1) != 4, F.Var(TEXT("FemmeBillboard")).IsValidObj()), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayCombatClipSeq"), {
                    FK2Arg::Named(TEXT("FirstClip"), F.Name(TEXT("DA_FamAnim_Shuffle_A_00"))), FK2Arg::Named(TEXT("QueuedClip"), F.Name(TEXT("None"))),
                    FK2Arg::Named(TEXT("IdleFallback"), IdleR), FK2Arg::Named(TEXT("bExitAfterEnd"), F.Bool(false)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TrickCardServe.SW_DGR_TrickCardServe")), false);
            FK2Val Ph = ComputePhase(F, MathClass, Lvl, Rnd, Alc);
            F.Local(TEXT("L_UseDTrick"), F.Bool(false));
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.If(BC.IsValidObj(), [&] {
                FK2Val HCards;
                F.CallOn(BC, CoreClass, TEXT("SSOT_GetHand"), { FK2Arg::Out(HCards, TEXT("Cards")) });
                FK2Val PAlc = F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol"));
                F.If(F.BoolAnd(F.BoolAnd(F.ArrLen(HCards) > 0, PAlc > 0),
                               F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat")) < 0.45f), [&] {
                    F.Set(TEXT("L_UseDTrick"), true);
                });
            });
            F.IfElse(F.Var(TEXT("L_UseDTrick")), [&] {
                FK2Val Row; F.SelfCall(TEXT("PickPlayerTrickWaitLine"), { FK2Arg::Named(TEXT("Phase"), Ph), FK2Arg::Out(Row, TEXT("LocRowName")) });
                FemmeSpeak(F, Row, 3.0f);
            }, [&] {
                FK2Val Row; F.SelfCall(TEXT("PickBattlePhaseLine"), {
                    FK2Arg::Named(TEXT("CategoryPrefix"), F.Str(TEXT("BATTLE_B-CONFIRM"))), FK2Arg::Named(TEXT("Phase"), Ph),
                    FK2Arg::Named(TEXT("CountP01"), F.Int(4)), FK2Arg::Named(TEXT("CountP23"), F.Int(4)),
                    FK2Arg::Named(TEXT("CountP4"), F.Int(6)), FK2Arg::Named(TEXT("bUsePhase020"), F.Bool(true)),
                    FK2Arg::Out(Row, TEXT("LocRowName")),
                });
                FemmeSpeak(F, Row, 3.0f);
            });
        });

        // EnterSelectGlass (entering Phase 5 shot selection -> BATTLE_B-CHOICE_PHASE000_000..050)
        F.If(EvC == F.Name(TEXT("EnterSelectGlass")), [&] {
            FK2Val Lvl, Rnd, FamA, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, FamA, MaxA);
            FK2Val BC = F.Var(TEXT("BattleCore"));
            FK2Val PlA = F.Select(BC.IsValidObj(), IntT, [&] { return F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol")); }, [&] { return F.Int(0); });
            FK2Val Row;
            F.SelfCall(TEXT("PickChoiceShotLine"), { FK2Arg::Named(TEXT("bIsFirstTurn"), F.BoolAnd(FamA == 0, PlA == 0)), FK2Arg::Out(Row, TEXT("LocRowName")) });
            FemmeSpeak(F, Row, 3.0f);
        });

        // UseTrickCard (SkillID 1..10)
        F.If(EvC == F.Name(TEXT("UseTrickCard")), [&] {
            struct FCardAV { int32 ID; const TCHAR* Gest; const TCHAR* SE; float StartSec; const TCHAR* Vfx; const TCHAR* Voice; };
            static const FCardAV Cards[] = {
                { 1,  TEXT("Check"),        TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Lighter.SW_DGR_Trick_Lighter"),             0.0f,  TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_CHECK_") },
                { 2,  TEXT("TwoHand"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_TwoHand.SW_DGR_Trick_TwoHand"),             0.0f,  TEXT("PF_TRICKEFFECT_HAMMER_A"),  TEXT("BATTLE_TRICK_TWOHAND_") },
                { 3,  TEXT("CoolOff"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_IcePick.SW_DGR_Trick_IcePick"),             0.0f,  TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_COOLDOWN_") },
                { 4,  TEXT("Blessing"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_DemonBlessing.SW_DGR_Trick_DemonBlessing"), 0.0f,  TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_DEMONBLESSING_") },
                { 5,  TEXT("Bell"),         TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Bell.SW_DGR_Trick_Bell"),                   0.0f,  TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_MADNESSBELL_") },
                { 6,  TEXT("None"),         TEXT(""),                                                                              0.0f,  TEXT("None"),                     TEXT("BATTLE_TRICK_BREAKTHROUGH_") },
                { 7,  TEXT("Doping"),       TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Doping.SW_DGR_Trick_Doping"),               0.0f,  TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_DOPING_") },
                { 8,  TEXT("CoinFlip"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss.SW_DGR_Cointoss"),                       0.0f,  TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_HEAVENHELL_") },
                { 9,  TEXT("None"),         TEXT(""),                                                                              0.0f,  TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_PUKEYKISS_") },
                { 10, TEXT("ResetShot"),    TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_ResetShot.SW_DGR_Trick_ResetShot"),         1.28f, TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_RESETSHOT_") },
            };
            for (const FCardAV& C : Cards) {
                F.If(PA == C.ID, [&] {
                    if (C.ID == 1) {
                        FK2Val ChkNm = K2Ops::StringToName(F, K2Ops::SelectString(F, PB == 0, F.Str(TEXT("Check_0")),
                                       K2Ops::SelectString(F, PB == 2, F.Str(TEXT("Check_2")), F.Str(TEXT("Check_1")))));
                        F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                            F.CallOn(F.Var(TEXT("SeatController")), SeatClass, TEXT("Multicast_PlayDGRGesture"), {
                                FK2Arg::Named(TEXT("GestureId"), ChkNm), FK2Arg::Named(TEXT("bShowShotGlass"), F.Bool(false)),
                            });
                            FK2Val SGI = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("ShotGlassItem"));
                            F.If(SGI.IsValidObj(), [&] {
                                F.CallOn(SGI, Ctx.ShotGlassBP->GeneratedClass, TEXT("SetScannerScreenState"), {
                                    FK2Arg::Named(TEXT("Count"), F.Int(0)), FK2Arg::Named(TEXT("Drink0"), F.Int(0)), FK2Arg::Named(TEXT("Alc0"), F.Int(0)),
                                    FK2Arg::Named(TEXT("Drink1"), F.Int(0)), FK2Arg::Named(TEXT("Alc1"), F.Int(0)), FK2Arg::Named(TEXT("Drink2"), F.Int(0)), FK2Arg::Named(TEXT("Alc2"), F.Int(0)),
                                });
                            });
                        });
                        K2Ops::ClearSelfTimer(F, TEXT("TriggerEngineerRevealCommit")); K2Ops::SetSelfTimer(F, TEXT("TriggerEngineerScannerReveal"), F.Float(0.73f));
                    } else if (FCString::Strcmp(C.Gest, TEXT("None")) != 0) {
                        PlaySeatGesture(F, SeatClass, C.Gest, false);
                    }
                    // Matches original DGR: Femme speaks trick reactions with mouth-sync WITHOUT interrupting her current Idle dance animation!
                    if (FCString::Strcmp(C.Vfx, TEXT("None")) != 0) PlayFemmeVfx(F, FemmeClass, F.Name(C.Vfx));
                    if (FCString::Strlen(C.SE) > 0) {
                        if (C.ID == 1) {
                            // Never play lighter click for Engineer (uses DRG scanner ping) or Driller (uses blowtorch flame SFX)
                            F.Local(TEXT("L_ChkSE"), F.Str(C.SE));
                            F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                                FK2Val SCh = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
                                F.If(SCh.IsValidObj(), [&] {
                                    FK2Val CID = F.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), { FK2Arg::Named(TEXT("Character"), SCh) });
                                    F.If(CID.IsValidObj(), [&] {
                                        FK2Val AID = F.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID"));
                                        F.If(K2Ops::StringContains(F, AID, F.Str(TEXT("Engineer"))), [&] { F.Set(TEXT("L_ChkSE"), F.Str(TEXT("/Game/Audio/SFX/DeepScan/DeepScan_Ping_Cue.DeepScan_Ping_Cue"))); });
                                        F.If(K2Ops::StringContains(F, AID, F.Str(TEXT("Driller"))),  [&] { F.Set(TEXT("L_ChkSE"), F.Str(TEXT(""))); });
                                    });
                                });
                            });
                            F.If(K2Ops::StringLength(F, F.Var(TEXT("L_ChkSE"))) > 0, [&] { PlayAudio(F, F.Var(TEXT("L_ChkSE")), false, C.StartSec); });
                        } else { PlayAudio(F, F.Str(C.SE), false, C.StartSec); }
                    }
                    if (C.ID == 9) {
                        FK2Val Row; F.SelfCall(TEXT("PickPukeyKissCardLine"), { FK2Arg::Out(Row, TEXT("LocRowName")) });
                        FemmeSpeak(F, Row, 3.5f);
                    } else {
                        FK2Val Row; F.SelfCall(TEXT("PickPlayerCardLine"), { FK2Arg::Named(TEXT("CardPrefix"), F.Str(C.Voice)), FK2Arg::Out(Row, TEXT("LocRowName")) });
                        FemmeSpeak(F, Row, 3.0f);
                    }
                });
            }
        });

        // CoinFlipResult (does NOT interrupt Femme's Idle dance, matching original DGR)
        F.If(EvC == F.Name(TEXT("CoinFlipResult")), [&] {
            PlayAudio(F, K2Ops::SelectString(F, PA > 0,
                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Spirytus.SW_DGR_Trick_HeavenHell_Spirytus")),
                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"))), false);
        });

        // BreakthroughStrike (hammer or Gunner revolver plays ONLY AFTER glass selection; shatter synced at impact)
        F.If(EvC == F.Name(TEXT("BreakthroughStrike")), [&] {
            PlaySeatGesture(F, SeatClass, TEXT("Breakthrough"), false);
            PlayFemmeVfx(F, FemmeClass, F.Name(TEXT("PF_TRICKEFFECT_HAMMER_A")));
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Hammer.SW_DGR_Trick_Hammer")), false);
            FK2Val SD;
            F.SelfCall(TEXT("GetSeatedBreakthroughDelay"), { FK2Arg::Out(SD, TEXT("DelaySeconds")) });
            K2Ops::SetSelfTimer(F, TEXT("TriggerBreakthroughShatter"), SD);
        });

        // SelectGlass (does NOT interrupt Femme's Idle dance, matching original DGR)
        F.If(EvC == F.Name(TEXT("SelectGlass")), [&] {
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_SelectGlass.SW_DGR_SelectGlass")), false);
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.If(BC.IsValidObj(), [&] {
                FK2Val Brk = F.ExtGet(BC, CoreClass, TEXT("BoardGlassBroken"));
                F.If(F.ArrLen(Brk) >= 3, [&] {
                    F.SelfCall(TEXT("Multicast_SyncTrayGlasses"), { F.ArrGet(Brk, 0), F.ArrGet(Brk, 1), F.ArrGet(Brk, 2) });
                });
            });
        });

        // Cheer (Bell staggers glass 0 -> 1.0s -> glass 1 before Cheer; Breakthrough skips dwarf Cheers/Drink)
        F.If(EvC == F.Name(TEXT("Cheer")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.Local(TEXT("L_IsBell2"), F.Bool(false));
            F.If(BC.IsValidObj(), [&] {
                F.Set(TEXT("L_IsBell2"),
                    F.BoolAnd(F.ExtGet(BC, CoreClass, TEXT("LastFamDrinkCount")) == 2,
                        F.BoolAnd(F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0")) >= 0,
                            F.BoolAnd(F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass1")) >= 0,
                                      F.ExtGet(BC, CoreClass, TEXT("CheerHoldSeconds")) > 0.0f))));
            });
            F.Local(TEXT("L_IsScout1"), F.Bool(false));
            F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return !F.ExtGet(BC, CoreClass, TEXT("bTwoHandsActive")); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("LastPlayerDrinkCount")) == 1; }, [&] { return F.Var(TEXT("SeatController")).IsValidObj(); } }, [&] {
                FK2Val SCh = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
                F.If(SCh.IsValidObj(), [&] {
                    FK2Val CID = F.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), { FK2Arg::Named(TEXT("Character"), SCh) });
                    F.If(CID.IsValidObj(), [&] {
                        F.If(K2Ops::StringContains(F, F.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID")), F.Str(TEXT("Scout"))), [&] { F.Set(TEXT("L_IsScout1"), true); });
                    });
                });
            });
            F.IfElse(F.Var(TEXT("L_IsBell2")), [&] {
                F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                    FK2Val PP0 = F.Select(F.Var(TEXT("L_IsScout1")), IntT, [&] { return F.Int(-1); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0")); });
                    FK2Val PP1 = F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
                    FK2Val FP0 = F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0"));
                    auto Taken1 = [&](int32 Idx) { return F.BoolOr(F.BoolOr(PP0 == Idx, PP1 == Idx), FP0 == Idx); };
                    F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetGlassesTaken"), {
                        FK2Arg::Named(TEXT("bTaken0"), Taken1(0)), FK2Arg::Named(TEXT("bTaken1"), Taken1(1)), FK2Arg::Named(TEXT("bTaken2"), Taken1(2)),
                    });
                });
                K2Ops::SetSelfTimer(F, TEXT("TriggerBellSecondGlassTake"), F.Float(1.0f));
            }, [&] {
                F.IfAnd({ [&] { return F.Var(TEXT("BarCounter")).IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
                    FK2Val PP0 = F.Select(F.Var(TEXT("L_IsScout1")), IntT, [&] { return F.Int(-1); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0")); });
                    FK2Val PP1 = F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
                    FK2Val FP0 = F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0")), FP1 = F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass1"));
                    auto Taken = [&](int32 Idx) { return F.BoolOr(F.BoolOr(PP0 == Idx, PP1 == Idx), F.BoolOr(FP0 == Idx, FP1 == Idx)); };
                    F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetGlassesTaken"), {
                        FK2Arg::Named(TEXT("bTaken0"), Taken(0)), FK2Arg::Named(TEXT("bTaken1"), Taken(1)), FK2Arg::Named(TEXT("bTaken2"), Taken(2)),
                    });
                });
                F.SelfCall(TEXT("ExecuteCheerAVBody"), { FK2Arg::Named(TEXT("FamAlc"), PA), FK2Arg::Named(TEXT("FamMax"), PB) });
            });
        });

        // SuggestRule
        F.If(EvC == F.Name(TEXT("SuggestRule")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            PlayFemmeSeqEx(F, FemmeClass, ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Suggest")), Lvl, Alc, Rnd),
                           F.Name(TEXT("None")), F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), true);
            F.IfElse(F.BoolOr(F.Var(TEXT("bFemmeSuggestedOnce")), Lvl >= 4), [&] {
                FK2Val Row; F.SelfCall(TEXT("PickSuggestTrickLine"), { FK2Arg::Named(TEXT("TrickA"), PA), FK2Arg::Named(TEXT("TrickB"), PB), FK2Arg::Out(Row, TEXT("LocRowName")) });
                FemmeSpeak(F, Row, 3.5f);
            }, [&] {
                F.Set(TEXT("bFemmeSuggestedOnce"), true);
                FemmeSpeak(F, F.Name(TEXT("BATTLE_F-TRICK_FIRST_000")), 3.5f);
            });
        });

        // AcceptRule
        F.If(EvC == F.Name(TEXT("AcceptRule")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Q1 = K2Ops::StringToName(F, K2Ops::SelectString(F, Lvl >= 4, F.Str(TEXT("DA_FamAnim_Idle_C_06_Loop")), F.Str(TEXT("None"))));
            PlayFemmeSeqEx(F, FemmeClass, ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("SuggestYes")), Lvl, Alc, Rnd),
                           Q1, F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), true);
            FK2Val RawA; F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), { FK2Arg::Named(TEXT("TrickID"), PA), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT("en"))), FK2Arg::Out(RawA, TEXT("CutInCategory")) });
            FK2Val CatA = NormCutInCat(F, RawA);
            F.IfElse(PB > 0, [&] {
                FK2Val RawB; F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), { FK2Arg::Named(TEXT("TrickID"), PB), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT("en"))), FK2Arg::Out(RawB, TEXT("CutInCategory")) });
                FK2Val Pair = CatA + TEXT("_") + NormCutInCat(F, RawB);
                Pair = K2Ops::SelectString(F, K2Ops::StringEqualsIgnoreCase(F, Pair, F.Str(TEXT("CARD_BOTTLE"))), F.Str(TEXT("BOTTLE_CARD")), Pair);
                Pair = K2Ops::SelectString(F, K2Ops::StringEqualsIgnoreCase(F, Pair, F.Str(TEXT("RULE_BOTTLE"))), F.Str(TEXT("BOTTLE_RULE")), Pair);
                Pair = K2Ops::SelectString(F, K2Ops::StringEqualsIgnoreCase(F, Pair, F.Str(TEXT("CARD_RULE"))),   F.Str(TEXT("RULE_CARD")),   Pair);
                F.Set(TEXT("PendingTrickVfxRow"), K2Ops::StringToName(F, F.Str(TEXT("PF_FAM_TRICK_TYPE_")) + Pair));
                F.Set(TEXT("PendingTrickSEPath"), K2Ops::SelectString(F, Lvl >= 4,
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo2.SW_DGR_FemmeTrick_Combo2")),
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo1.SW_DGR_FemmeTrick_Combo1"))));
            }, [&] {
                F.Set(TEXT("PendingTrickVfxRow"), K2Ops::StringToName(F, F.Str(TEXT("PF_FAM_TRICK_TYPE_")) + CatA));
                FK2Val IsBot = K2Ops::StringEqualsIgnoreCase(F, CatA, F.Str(TEXT("BOTTLE")));
                FK2Val IsCrd = K2Ops::StringEqualsIgnoreCase(F, CatA, F.Str(TEXT("CARD")));
                F.Set(TEXT("PendingTrickSEPath"), K2Ops::SelectString(F, IsBot,
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Bottle.SW_DGR_FemmeTrick_Bottle")),
                    K2Ops::SelectString(F, IsCrd, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Card.SW_DGR_FemmeTrick_Card")),
                                                  F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Rule.SW_DGR_FemmeTrick_Rule")))));
            });
            K2Ops::SetSelfTimer(F, TEXT("TriggerDelayedTrickCutIn"), F.Float(0.33f));
        });

        // RoundWin, RoundDraw, RoundBustPlayer
        F.If(EvC == F.Name(TEXT("RoundWin")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Ph = ComputePhase(F, MathClass, Lvl, Rnd, Alc);
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me002.SW_DGR_me002")), true);
            F.IfElse(PB > 0, [&] {
                F.IfElse(PA >= 4, [&] {
                    PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LEVEL4_OVERKILL_PUKE_SE.SW_DGR_LEVEL4_OVERKILL_PUKE_SE")), false);
                }, [&] {
                    FK2Val Row; F.SelfCall(TEXT("PickWinPukeLine"), {
                        FK2Arg::Named(TEXT("Level"), PA), FK2Arg::Named(TEXT("Phase"), Ph), FK2Arg::Named(TEXT("bIsOverkill"), F.Bool(true)),
                        FK2Arg::Out(Row, TEXT("LocRowName")),
                    });
                    FemmeSpeak(F, Row, 5.0f);
                });
            }, [&] {
                F.Set(TEXT("PendingPostWinLevel"), PA);
                FK2Val Row; F.SelfCall(TEXT("PickWinPukeLine"), {
                    FK2Arg::Named(TEXT("Level"), PA), FK2Arg::Named(TEXT("Phase"), Ph), FK2Arg::Named(TEXT("bIsOverkill"), F.Bool(false)),
                    FK2Arg::Out(Row, TEXT("LocRowName")),
                });
                FemmeSpeak(F, Row, 3.0f);
                K2Ops::SetSelfTimer(F, TEXT("PlayPostWinGreetingSpeech"), F.Float(3.8f));
            });
        });
        F.If(EvC == F.Name(TEXT("RoundDraw")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val PukeR = ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Puke")), Lvl, Alc, Rnd);
            F.If(F.Var(TEXT("JukeboxController")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("JukeboxController")), JBClass, TEXT("StopRoundBGM"));
            });
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_StartDefeatSequence"), {
                    FK2Arg::Named(TEXT("PukeRow"), PukeR), FK2Arg::Named(TEXT("DrunkHoldRow"), F.Name(TEXT("DA_FamAnim_Idle_A_03"))),
                    FK2Arg::Named(TEXT("HoldSeconds"), F.Float(-1.0f)), FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
                    FK2Arg::Named(TEXT("PukeHoldSec"), F.Float(2.5f)), FK2Arg::Named(TEXT("SparkDelaySec"), F.Float(0.96f)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004")), true);
            K2Ops::SetSelfTimer(F, TEXT("PlayDelayedDrawSpeech"), F.Float(3.8f));
        });
        F.If(EvC == F.Name(TEXT("RoundBustPlayer")), [&] {
            F.If(F.Var(TEXT("JukeboxController")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("JukeboxController")), JBClass, TEXT("StopRoundBGM"));
            });
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_StartDefeatSequence"), {
                    FK2Arg::Named(TEXT("PukeRow"), F.Name(TEXT("DA_FamAnim_Win_00"))), FK2Arg::Named(TEXT("DrunkHoldRow"), F.Name(TEXT("DA_FamAnim_Win_01"))),
                    FK2Arg::Named(TEXT("HoldSeconds"), F.Float(-1.0f)), FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
                    FK2Arg::Named(TEXT("PukeHoldSec"), F.Float(0.0f)), FK2Arg::Named(TEXT("SparkDelaySec"), F.Float(-1.0f)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004")), true);
        });

        F.SelfCall(TEXT("SyncActivePlayerHUDState"));
        F.End();
    }

    // 3. SyncActivePlayerHUDState() — delegates economy fields to single-writer SyncBridgeEconomyFromKey
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncActivePlayerHUDState"), Diag);
        FK2Val FB = F.Var(TEXT("FemmeBillboard")), BC = F.Var(TEXT("BattleCore"));
        F.IfAnd({ [&] { return FB.IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
            FK2Val Ready = F.BoolAnd(F.BoolAnd(F.ExtGet(FB, FemmeClass, TEXT("BackroomState")) == 0,
                                               !F.ExtGet(FB, FemmeClass, TEXT("bDefeatSequenceActive"))),
                                     F.Var(TEXT("bRoundActive")));
            F.If(Ready, [&] {
                F.If(!F.ExtGet(FB, FemmeClass, TEXT("bCombatMode")), [&] {
                    F.CallOn(FB, FemmeClass, TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
                });
                FK2Val IdleR = ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")),
                                                F.ExtGet(BC, CoreClass, TEXT("CurrentLevel")),
                                                F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol")),
                                                F.ExtGet(BC, CoreClass, TEXT("CurrentRound")));
                F.CallOn(FB, FemmeClass, TEXT("SetIdleClipSoft"), { FK2Arg::Named(TEXT("NewIdleClip"), IdleR) });
            });
        });

        F.If(BC.IsValidObj(), [&] {
            F.ForEach(F.MapKeys(F.Var(TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& PS) {
                FK2Val Br;
                F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                    FK2Val Key;
                    F.If(F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, Key), [&] {
                        F.SelfCall(TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), Key) });
                    });
                    FK2Val SC = F.Var(TEXT("SeatController"));
                    FK2Val Seated = F.Select(F.BoolAnd(F.Var(TEXT("bRoundActive")), SC.IsValidObj()), BoolT,
                                             [&] { return F.ExtGet(SC, SeatClass, TEXT("SeatedPlayerState")) == PS; },
                                             [&] { return F.Bool(false); });
                    F.ExtSet(Br, BridgeClass, TEXT("RepIsSeatedAtCounter"), Seated);
                    F.If(Seated, [&] {
                        FK2Val Cards, Sealed, Remain;
                        F.SelfCall(TEXT("GetPlayerHandArrays"), {
                            FK2Arg::Named(TEXT("PlayerKey"), Key),
                            FK2Arg::Out(Cards, TEXT("Cards")), FK2Arg::Out(Sealed, TEXT("Sealed")), FK2Arg::Out(Remain, TEXT("Remain")),
                        });
                        F.DeclareLocal(TEXT("Ranks"), IntArrT);  F.ArrClear(F.Var(TEXT("Ranks")));
                        F.DeclareLocal(TEXT("CanU"),  BoolArrT); F.ArrClear(F.Var(TEXT("CanU")));
                        F.DeclareLocal(TEXT("ReqA"),  IntArrT);  F.ArrClear(F.Var(TEXT("ReqA")));
                        F.ForEach(Cards, [&](const FK2Val& Idx, const FK2Val& CID) {
                            FK2Val UsableRk, bHasUsable, CU, Req;
                            F.CallOn(BC, CoreClass, TEXT("ResolveUsableSkillRank"), {
                                FK2Arg::Named(TEXT("SkillID"), CID),
                                FK2Arg::Out(UsableRk,   TEXT("UsableRank")),
                                FK2Arg::Out(bHasUsable, TEXT("bHasUsableRank")),
                            });
                            FK2Val DispRk = K2Ops::SelectInt(F, bHasUsable, UsableRk, F.Int(0));
                            F.ArrAdd(F.Var(TEXT("Ranks")), DispRk + 1);
                            F.CallOn(BC, CoreClass, TEXT("CanUseTrick"), { FK2Arg::Named(TEXT("HandIndex"), Idx), FK2Arg::Out(CU, TEXT("bCanUse")) });
                            F.ArrAdd(F.Var(TEXT("CanU")), CU);
                            F.CallOn(BC, CoreClass, TEXT("GetEffectiveCardRequirement"), {
                                FK2Arg::Named(TEXT("SkillID"), CID), FK2Arg::Named(TEXT("Rank"), DispRk), FK2Arg::Out(Req, TEXT("RequiredAlcohol")),
                            });
                            F.ArrAdd(F.Var(TEXT("ReqA")), Req);
                        });
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCards"),            Cards);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandSealed"),           Sealed);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandRemainTurns"),      Remain);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCardRanks"),        F.Var(TEXT("Ranks")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCanUse"),           F.Var(TEXT("CanU")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandRequiredAlcohol"),  F.Var(TEXT("ReqA")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepPlayerCurrentAlcohol"), F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol")));
                        FK2Val EffM; F.CallOn(BC, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                        F.ExtSet(Br, BridgeClass, TEXT("RepPlayerAlcoholMax"), EffM);
                        F.ExtSet(Br, BridgeClass, TEXT("RepCanStandUp"), F.ExtGet(BC, CoreClass, TEXT("BattlePhase")) == 1);

                        FK2Val CM; F.CallOn(BC, CoreClass, TEXT("GetActiveCoinAndCostMult"), { FK2Arg::Out(CM, TEXT("Mult")) });
                        FK2Val Base = F.Call(MathClass, TEXT("GetRerollCostBase"), {
                            FK2Arg::Named(TEXT("Level"), F.ExtGet(BC, CoreClass, TEXT("CurrentLevel"))),
                            FK2Arg::Named(TEXT("Round"), F.ExtGet(BC, CoreClass, TEXT("CurrentRound"))),
                        });
                        FK2Val RC = F.Call(MathClass, TEXT("GetRerollCost"), {
                            FK2Arg::Named(TEXT("TurnRerolls"),            F.ExtGet(BC, CoreClass, TEXT("CurrentTurnRerolls"))),
                            FK2Arg::Named(TEXT("FreeChangeCountPerTurn"), F.ExtGet(BC, CoreClass, TEXT("PlayerFreeChangeCount"))),
                            FK2Arg::Named(TEXT("RerollCostBase"),         Base),
                            FK2Arg::Named(TEXT("CostCoinMultiplier"),     CM),
                        });
                        F.ExtSet(Br, BridgeClass, TEXT("RepRerollCost"), RC);
                        FK2Val SCost = F.Call(MathClass, TEXT("GetFamRuleChangeCost"), {
                            FK2Arg::Named(TEXT("BaseChangeCost"),     F.ExtGet(BC, CoreClass, TEXT("SuggestedBaseChangeCost"))),
                            FK2Arg::Named(TEXT("CostCoinMultiplier"), CM),
                        });
                        F.ExtSet(Br, BridgeClass, TEXT("RepSuggestedChangeCost"), SCost);
                        FK2Val HasTax; F.CallOn(BC, CoreClass, TEXT("HasActiveFamTrick"), { FK2Arg::Named(TEXT("TrickID"), F.Int(19)), FK2Arg::Out(HasTax, TEXT("bActive")) });
                        FK2Val TCost = F.Call(MathClass, TEXT("GetTrickUseCoinCost"), {
                            FK2Arg::Named(TEXT("bTaxActive"), HasTax), FK2Arg::Named(TEXT("CostCoinMultiplier"), CM),
                        });
                        F.ExtSet(Br, BridgeClass, TEXT("RepTrickUseCoinCost"), TCost);
                        F.ExtSet(Br, BridgeClass, TEXT("RepPlayerHandLimit"), F.ExtGet(BC, CoreClass, TEXT("PlayerHandLimit")));
                    });
                    F.ExtSet(Br, BridgeClass, TEXT("RepCombatHudRevision"), F.ExtGet(Br, BridgeClass, TEXT("RepCombatHudRevision")) + 1);
                });
            });
            F.SelfCall(TEXT("SyncDiegeticScreenState"));
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
