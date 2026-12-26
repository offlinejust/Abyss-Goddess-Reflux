#include "DGRK2CombatAV.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

constexpr uint32 kNetMulticastRel = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;

FK2Val SelStr(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val SelInt(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val ToNm(FK2Builder& F, const FK2Val& S) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { S });
}

void PlayAudio(FK2Builder& F, const FK2Val& PathStr, bool bIs2D) {
    F.SelfCall(TEXT("Multicast_PlayCombatAudio"), {
        FK2Arg::Named(TEXT("SoundAssetPath"), PathStr), FK2Arg::Named(TEXT("bIs2D"), F.Bool(bIs2D)),
    });
}
void FemmeSpeak(FK2Builder& F, const FK2Val& LocRow, float Dur) {
    F.SelfCall(TEXT("Multicast_FemmeSpeak"), {
        FK2Arg::Named(TEXT("LocRowName"), LocRow), FK2Arg::Named(TEXT("ClipRowName"), F.Name(TEXT("None"))),
        FK2Arg::Named(TEXT("Duration"), F.Float(Dur)),
    });
}
void SetSelfTimer(FK2Builder& F, const TCHAR* Fn, const FK2Val& Secs) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
        FK2Arg::Named(TEXT("Object"), F.Self()), FK2Arg::Named(TEXT("FunctionName"), F.Str(Fn)),
        FK2Arg::Named(TEXT("Time"), Secs), FK2Arg::Named(TEXT("bLooping"), F.Bool(false)),
    });
}
void CoreSafeInts(FK2Builder& F, UClass* CoreClass, FK2Val& OutLvl, FK2Val& OutRnd, FK2Val& OutAlc, FK2Val& OutMax) {
    FK2Val BC = F.Var(TEXT("BattleCore"));
    FK2Val Ok = BC.IsValidObj();
    OutLvl = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentLevel")); }, [&] { return F.Int(1); });
    OutRnd = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentRound")); }, [&] { return F.Int(1); });
    OutAlc = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol")); }, [&] { return F.Int(0); });
    OutMax = F.Select(Ok, FK2Emitter::PinInt(), [&] { return F.ExtGet(BC, CoreClass, TEXT("FamAlcoholMax")); }, [&] { return F.Int(6); });
}
FK2Val ComputePhase(FK2Builder& F, const FK2Val& Lvl, const FK2Val& Rnd, const FK2Val& Alc) {
    FK2Val Ph;
    F.SelfCall(TEXT("ComputeFemmePhase"), {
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
            FK2Arg::Named(TEXT("QueuedClip2"), Q2), FK2Arg::Named(TEXT("IdleFallback"), Idle),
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
    FK2Val IsBot = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { FK2Arg::Named(TEXT("SearchIn"), Raw), FK2Arg::Named(TEXT("Substring"), F.Str(TEXT("Bottle"))) });
    FK2Val IsCrd = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { FK2Arg::Named(TEXT("SearchIn"), Raw), FK2Arg::Named(TEXT("Substring"), F.Str(TEXT("Card"))) });
    return SelStr(F, IsBot, F.Str(TEXT("BOTTLE")), SelStr(F, IsCrd, F.Str(TEXT("CARD")), F.Str(TEXT("RULE"))));
}

} // namespace

void AddCombatAVSkeletonOnGameManager(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType NameT = FK2Emitter::PinName(), IntT = FK2Emitter::PinInt(), StrT = FK2Emitter::PinString(), BoolT = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(GMBP, TEXT("LastAVEventName"),         NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("AVEventCount"),            IntT,  { TEXT("0") },    Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastPlayedCombatSoundPath"),StrT, { TEXT("") },     Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastPlayedVfxBanner"),     NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastSpokenLocRow"),        NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingTrickVfxRow"),      NameT, { TEXT("None") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingTrickSEPath"),      StrT,  { TEXT("") },     Diag);

    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_PlayCombatAudio"), Diag, {
        FK2ParamSpec::In(TEXT("SoundAssetPath"), StrT), FK2ParamSpec::In(TEXT("bIs2D"), BoolT),
    }, kNetMulticastRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_SyncTrayGlasses"), Diag, {
        FK2ParamSpec::In(TEXT("bBroken0"), BoolT), FK2ParamSpec::In(TEXT("bBroken1"), BoolT), FK2ParamSpec::In(TEXT("bBroken2"), BoolT),
    }, kNetMulticastRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedPukeyKiss"),  Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedTrickCutIn"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("NotifyBattlePhaseAV"), Diag, {
        FK2ParamSpec::In(TEXT("EventCode"), NameT), FK2ParamSpec::In(TEXT("ParamA"), IntT), FK2ParamSpec::In(TEXT("ParamB"), IntT),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("SyncActivePlayerHUDState"), Diag).End();
}

bool FinalizeCombatAVOnGameManager(
    UBlueprint* GMBP, UBlueprint* LocBP, UBlueprint* FemmeBP,
    UBlueprint* CounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxBP,
    UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleCoreBP,
    UBlueprint* BridgeBP, UBlueprint* MathBP, FString& OutErr) {
    UClass* LocClass     = LocBP->GeneratedClass;
    UClass* FemmeClass   = FemmeBP->GeneratedClass;
    UClass* CounterClass = CounterBP->GeneratedClass;
    UClass* TapsClass    = BeerTapsBP->GeneratedClass;
    UClass* JBClass      = JukeboxBP->GeneratedClass;
    UClass* SeatClass    = SeatCtrlBP->GeneratedClass;
    UClass* ShotClass    = ShotGlassBP->GeneratedClass;
    UClass* CoreClass    = BattleCoreBP->GeneratedClass;
    UClass* BridgeClass  = BridgeBP->GeneratedClass;
    UClass* MathClass    = MathBP->GeneratedClass;

    FK2Diag Diag;
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType StrT     = FK2Emitter::PinString();
    const FEdGraphPinType NameT    = FK2Emitter::PinName();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);

    FK2Emitter::AddVariable(GMBP, TEXT("bFemmeSuggestedOnce"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("PendingPostWinLevel"), IntT,  { TEXT("1") },     Diag);
    if (!AddDialogueHelperFunctions(GMBP, OutErr)) return false;

    // 1. Speech & delayed AV custom events
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayDrinkReactionSpeech"), Diag);
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return Ev.Var(TEXT("BattleCore")).IsValidObj(); } }, [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(Ev, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Ph = ComputePhase(Ev, Lvl, Rnd, Alc);
            FK2Val Strong = Ev.ExtGet(Ev.Var(TEXT("BattleCore")), CoreClass, TEXT("bLastFamDrinkStrong"));
            FK2Val C01 = SelInt(Ev, Strong, Ev.Int(5), Ev.Int(4));
            FK2Val C4  = SelInt(Ev, Strong, Ev.Int(6), Ev.Int(4));
            FK2Val Row;
            Ev.SelfCall(TEXT("PickBattlePhaseLine"), {
                FK2Arg::Named(TEXT("CategoryPrefix"), SelStr(Ev, Strong, Ev.Str(TEXT("BATTLE_D-HIGH")), Ev.Str(TEXT("BATTLE_D-LOW")))),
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
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayDelayedDrawSpeech"), Diag);
        FK2Val Row; Ev.SelfCall(TEXT("PickDrawLine"), { FK2Arg::Out(Row, TEXT("LocRowName")) });
        FemmeSpeak(Ev, Row, 4.0f);
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedPukeyKiss"), Diag);
        PlaySeatGesture(Ev, SeatClass, TEXT("PukeyKiss"), false);
        PlayAudio(Ev, Ev.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_T_PLAYER_PUKEYKISS_A_SE.SW_DGR_T_PLAYER_PUKEYKISS_A_SE")), false);
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerDelayedTrickCutIn"), Diag);
        Ev.If(Ev.Var(TEXT("PendingTrickVfxRow")) != Ev.Name(TEXT("None")), [&] {
            PlayFemmeVfx(Ev, FemmeClass, Ev.Var(TEXT("PendingTrickVfxRow")));
        });
        Ev.If(Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Ev.Var(TEXT("PendingTrickSEPath")) }) > Ev.Int(0), [&] {
            PlayAudio(Ev, Ev.Var(TEXT("PendingTrickSEPath")), false);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_PlayCombatAudio"), Diag, {}, kNetMulticastRel);
        FK2Val Path = Ev.Param(TEXT("SoundAssetPath"));
        Ev.Set(TEXT("LastPlayedCombatSoundPath"), Path);
        Ev.If(Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Path }) > Ev.Int(0), [&] {
            Ev.IfElse(Ev.Param(TEXT("bIs2D")), [&] {
                FK2Val S = Ev.LoadAsset(Path, USoundBase::StaticClass());
                Ev.If(S.IsValidObj(), [&] { Ev.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), { FK2Arg::Named(TEXT("Sound"), S) }); });
            }, [&] {
                FK2Val SW = Ev.LoadAsset(Path, USoundWave::StaticClass());
                Ev.If(SW.IsValidObj(), [&] {
                    Ev.Set(TEXT("bUseCombatSfxB"), !Ev.Var(TEXT("bUseCombatSfxB")));
                    FK2Val BarLoc = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { Ev.Float(2312.6f), Ev.Float(-693.6f), Ev.Float(-600.0f) });
                    auto PlaySlot = [&](const TCHAR* Comp) {
                        FK2Val AC = Ev.Var(Comp);
                        Ev.CallOn(AC, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), {
                            FK2Arg::Named(TEXT("NewLocation"), BarLoc), FK2Arg::Named(TEXT("bSweep"), Ev.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), Ev.Bool(true)),
                        });
                        Ev.CallOn(AC, UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), SW) });
                        Ev.CallOn(AC, UAudioComponent::StaticClass(), TEXT("Play"));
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

    // 2. NotifyBattlePhaseAV(EventCode, ParamA, ParamB)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("NotifyBattlePhaseAV"), Diag, {
            FK2ParamSpec::In(TEXT("EventCode"), NameT), FK2ParamSpec::In(TEXT("ParamA"), IntT), FK2ParamSpec::In(TEXT("ParamB"), IntT),
        });
        FK2Val EvC = F.Param(TEXT("EventCode")), PA = F.Param(TEXT("ParamA")), PB = F.Param(TEXT("ParamB"));
        F.Set(TEXT("AVEventCount"), F.Var(TEXT("AVEventCount")) + F.Int(1));
        F.Set(TEXT("LastAVEventName"), EvC);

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
                                      F.BoolAnd(Rnd == F.Int(1), F.BoolAnd(Alc == F.Int(0), F.BoolAnd(PAlc == F.Int(0), PA == F.Int(0)))));
            F.IfElse(IsOpen, [&] {
                PlayFemmeSeqEx(F, FemmeClass, F.Name(TEXT("DA_FamAnim_Bow_A_01")), F.Name(TEXT("None")), F.Name(TEXT("None")), IdleR, false);
            }, [&] {
                F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("ReleaseHoldAndSetIdle"), { FK2Arg::Named(TEXT("NewIdleClip"), IdleR) });
                });
            });
            FK2Val Ph = ComputePhase(F, Lvl, Rnd, Alc);
            F.IfElse(PA > F.Int(0), [&] {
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
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayCombatClipSeq"), {
                    FK2Arg::Named(TEXT("FirstClip"), F.Name(TEXT("DA_FamAnim_Shuffle_A_00"))), FK2Arg::Named(TEXT("QueuedClip"), F.Name(TEXT("None"))),
                    FK2Arg::Named(TEXT("IdleFallback"), IdleR), FK2Arg::Named(TEXT("bExitAfterEnd"), F.Bool(false)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TrickCardServe.SW_DGR_TrickCardServe")), false);
            FK2Val Row; F.SelfCall(TEXT("PickBattlePhaseLine"), {
                FK2Arg::Named(TEXT("CategoryPrefix"), F.Str(TEXT("BATTLE_B-CONFIRM"))), FK2Arg::Named(TEXT("Phase"), ComputePhase(F, Lvl, Rnd, Alc)),
                FK2Arg::Named(TEXT("CountP01"), F.Int(4)), FK2Arg::Named(TEXT("CountP23"), F.Int(4)),
                FK2Arg::Named(TEXT("CountP4"), F.Int(6)), FK2Arg::Named(TEXT("bUsePhase020"), F.Bool(true)),
                FK2Arg::Out(Row, TEXT("LocRowName")),
            });
            FemmeSpeak(F, Row, 3.0f);
        });

        // UseTrickCard (SkillID 1..10)
        F.If(EvC == F.Name(TEXT("UseTrickCard")), [&] {
            struct FCardAV { int32 ID; const TCHAR* Gest; const TCHAR* SE; const TCHAR* Vfx; const TCHAR* Voice; const TCHAR* React; };
            static const FCardAV Cards[] = {
                { 1,  TEXT("Check"),        TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Lighter.SW_DGR_Trick_Lighter"),             TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_CHECK_"),         TEXT("None") },
                { 2,  TEXT("TwoHand"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_TwoHand.SW_DGR_Trick_TwoHand"),             TEXT("PF_TRICKEFFECT_HAMMER_A"),  TEXT("BATTLE_TRICK_TWOHAND_"),       TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 3,  TEXT("CoolOff"),      TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_IcePick.SW_DGR_Trick_IcePick"),             TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_COOLDOWN_"),      TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 4,  TEXT("Blessing"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_DemonBlessing.SW_DGR_Trick_DemonBlessing"), TEXT("PF_TRICKEFFECT_FIRE_A"),    TEXT("BATTLE_TRICK_DEMONBLESSING_"), TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 5,  TEXT("Bell"),         TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Bell.SW_DGR_Trick_Bell"),                   TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_MADNESSBELL_"),   TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 6,  TEXT("Breakthrough"), TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Hammer.SW_DGR_Trick_Hammer"),               TEXT("PF_TRICKEFFECT_HAMMER_A"),  TEXT("BATTLE_TRICK_BREAKTHROUGH_"),  TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
                { 7,  TEXT("Doping"),       TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Doping.SW_DGR_Trick_Doping"),               TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_DOPING_"),        TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 8,  TEXT("CoinFlip"),     TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss.SW_DGR_Cointoss"),                       TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT("BATTLE_TRICK_HEAVENHELL_"),    TEXT("DA_FamAnim_STANDBY_A_TYPEA_09") },
                { 9,  TEXT("None"),         TEXT(""),                                                                              TEXT("PF_TRICKEFFECT_CONFUSE_A"), TEXT("BATTLE_TRICK_PUKEYKISS_"),     TEXT("None") },
                { 10, TEXT("ResetShot"),    TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_ResetShot.SW_DGR_Trick_ResetShot"),         TEXT("PF_TRICKEFFECT_SMOKE_A"),   TEXT("BATTLE_TRICK_RESETSHOT_"),     TEXT("DA_FamAnim_STANDBY_A_TYPEA_05") },
            };
            for (const FCardAV& C : Cards) {
                F.If(PA == F.Int(C.ID), [&] {
                    if (FCString::Strcmp(C.Gest, TEXT("None")) != 0) PlaySeatGesture(F, SeatClass, C.Gest, false);
                    if (FCString::Strcmp(C.React, TEXT("None")) != 0) {
                        FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
                        PlayFemmeSeqEx(F, FemmeClass, F.Name(C.React), F.Name(TEXT("None")), F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), false);
                    }
                    PlayFemmeVfx(F, FemmeClass, F.Name(C.Vfx));
                    if (FCString::Strlen(C.SE) > 0) PlayAudio(F, F.Str(C.SE), false);
                    FK2Val Row; F.SelfCall(TEXT("PickPlayerCardLine"), { FK2Arg::Named(TEXT("CardPrefix"), F.Str(C.Voice)), FK2Arg::Out(Row, TEXT("LocRowName")) });
                    FemmeSpeak(F, Row, 3.0f);
                });
            }
        });

        // CoinFlipResult
        F.If(EvC == F.Name(TEXT("CoinFlipResult")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            PlayFemmeSeqEx(F, FemmeClass, F.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_08")), F.Name(TEXT("None")), F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), false);
            PlayAudio(F, SelStr(F, PA > F.Int(0),
                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Spirytus.SW_DGR_Trick_HeavenHell_Spirytus")),
                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_HeavenHell_Water.SW_DGR_Trick_HeavenHell_Water"))), false);
        });

        // SelectGlass
        F.If(EvC == F.Name(TEXT("SelectGlass")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            PlayFemmeSeqEx(F, FemmeClass, F.Name(TEXT("DA_FamAnim_Idle_A_01")), F.Name(TEXT("None")), F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), false);
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_SelectGlass.SW_DGR_SelectGlass")), false);
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.If(BC.IsValidObj(), [&] {
                FK2Val Brk = F.ExtGet(BC, CoreClass, TEXT("BoardGlassBroken"));
                F.If(F.ArrLen(Brk) >= F.Int(3), [&] {
                    F.SelfCall(TEXT("Multicast_SyncTrayGlasses"), { F.ArrGet(Brk, F.Int(0)), F.ArrGet(Brk, F.Int(1)), F.ArrGet(Brk, F.Int(2)) });
                });
            });
        });

        // Cheer
        F.If(EvC == F.Name(TEXT("Cheer")), [&] {
            FK2Val BC = F.Var(TEXT("BattleCore"));
            F.IfAnd({ [&] { return F.Var(TEXT("BarCounter")).IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
                FK2Val PP0 = F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0")), PP1 = F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
                FK2Val FP0 = F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0")),    FP1 = F.ExtGet(BC, CoreClass, TEXT("FamPickedGlass1"));
                auto Taken = [&](int32 Idx) {
                    return F.BoolOr(F.BoolOr(PP0 == F.Int(Idx), PP1 == F.Int(Idx)), F.BoolOr(FP0 == F.Int(Idx), FP1 == F.Int(Idx)));
                };
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetGlassesTaken"), {
                    FK2Arg::Named(TEXT("bTaken0"), Taken(0)), FK2Arg::Named(TEXT("bTaken1"), Taken(1)), FK2Arg::Named(TEXT("bTaken2"), Taken(2)),
                });
            });
            F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("bTwoHandsActive")); } }, [&] {
                PlaySeatGesture(F, SeatClass, TEXT("Cheers_Both"), true);
            }, [&] {
                PlaySeatGesture(F, SeatClass, TEXT("Cheers"), true);
            });
            F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("bPukeyKissActive")); } }, [&] {
                SetSelfTimer(F, TEXT("TriggerDelayedPukeyKiss"), F.Float(2.45f));
            });
            FK2Val Lvl, Rnd, AlcIgn, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, AlcIgn, MaxA);
            FK2Val Strong = F.Select(BC.IsValidObj(), BoolT,
                                     [&] { return F.ExtGet(BC, CoreClass, TEXT("bLastFamDrinkStrong")); },
                                     [&] { return F.Bool(false); });
            FK2Val DrinkCat = ToNm(F, SelStr(F, Strong, F.Str(TEXT("DrinkStrong")), F.Str(TEXT("DrinkWeak"))));
            FK2Val ResCat   = ToNm(F, SelStr(F, Strong, F.Str(TEXT("ResultStrong")), F.Str(TEXT("ResultWeak"))));
            PlayFemmeSeqEx(F, FemmeClass,
                           ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Cheers")), Lvl, PA, Rnd),
                           ResolveFemmeClip(F, FemmeClass, DrinkCat, Lvl, PA, Rnd),
                           ResolveFemmeClip(F, FemmeClass, ResCat,   Lvl, PA, Rnd),
                           ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, PA, Rnd), false);
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_CheersReaction.SW_DGR_CheersReaction")), false);
            FK2Val Row; F.SelfCall(TEXT("PickBattlePhaseLine"), {
                FK2Arg::Named(TEXT("CategoryPrefix"), F.Str(TEXT("BATTLE_CHEERS"))), FK2Arg::Named(TEXT("Phase"), ComputePhase(F, Lvl, Rnd, PA)),
                FK2Arg::Named(TEXT("CountP01"), F.Int(5)), FK2Arg::Named(TEXT("CountP23"), F.Int(6)),
                FK2Arg::Named(TEXT("CountP4"), F.Int(6)), FK2Arg::Named(TEXT("bUsePhase020"), F.Bool(true)),
                FK2Arg::Out(Row, TEXT("LocRowName")),
            });
            FemmeSpeak(F, Row, 3.0f);
            F.If(BC.IsValidObj(), [&] {
                FK2Val EndDur; F.CallOn(BC, CoreClass, TEXT("GetFullDrinkSequenceDuration"), { FK2Arg::Out(EndDur, TEXT("DrinkEndDuration")) });
                SetSelfTimer(F, TEXT("PlayDrinkReactionSpeech"), EndDur);
            });
            F.If(F.Var(TEXT("JukeboxController")).IsValidObj(), [&] {
                FK2Val CurF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { PA });
                FK2Val MaxF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { PB, F.Int(1) }) });
                FK2Val Pct = CurF / MaxF;
                FK2Val NewP = SelInt(F, Pct >= F.Float(0.67f), F.Int(2), SelInt(F, Pct >= F.Float(0.34f), F.Int(1), F.Int(0)));
                F.CallOn(F.Var(TEXT("JukeboxController")), JBClass, TEXT("UpdateAlcoholPhase"), { FK2Arg::Named(TEXT("NewPhase"), NewP) });
            });
        });

        // SuggestRule
        F.If(EvC == F.Name(TEXT("SuggestRule")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            PlayFemmeSeqEx(F, FemmeClass, ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Suggest")), Lvl, Alc, Rnd),
                           F.Name(TEXT("None")), F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), true);
            F.IfElse(F.Var(TEXT("bFemmeSuggestedOnce")), [&] {
                FK2Val Row; F.SelfCall(TEXT("PickSuggestTrickLine"), { FK2Arg::Named(TEXT("TrickA"), PA), FK2Arg::Named(TEXT("TrickB"), PB), FK2Arg::Out(Row, TEXT("LocRowName")) });
                FemmeSpeak(F, Row, 3.5f);
            }, [&] {
                F.Set(TEXT("bFemmeSuggestedOnce"), F.Bool(true));
                FemmeSpeak(F, F.Name(TEXT("BATTLE_F-TRICK_FIRST_000")), 3.5f);
            });
        });

        // AcceptRule
        F.If(EvC == F.Name(TEXT("AcceptRule")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Q1 = ToNm(F, SelStr(F, Lvl >= F.Int(4), F.Str(TEXT("DA_FamAnim_Idle_C_06_Loop")), F.Str(TEXT("None"))));
            PlayFemmeSeqEx(F, FemmeClass, ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("SuggestYes")), Lvl, Alc, Rnd),
                           Q1, F.Name(TEXT("None")), ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, Alc, Rnd), true);
            FK2Val RawA; F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), { FK2Arg::Named(TEXT("TrickID"), PA), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT("en"))), FK2Arg::Out(RawA, TEXT("CutInCategory")) });
            FK2Val CatA = NormCutInCat(F, RawA);
            F.IfElse(PB > F.Int(0), [&] {
                FK2Val RawB; F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), { FK2Arg::Named(TEXT("TrickID"), PB), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT("en"))), FK2Arg::Out(RawB, TEXT("CutInCategory")) });
                FK2Val Pair = CatA + F.Str(TEXT("_")) + NormCutInCat(F, RawB);
                Pair = SelStr(F, F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Pair, F.Str(TEXT("CARD_BOTTLE")) }), F.Str(TEXT("BOTTLE_CARD")), Pair);
                Pair = SelStr(F, F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Pair, F.Str(TEXT("RULE_BOTTLE")) }), F.Str(TEXT("BOTTLE_RULE")), Pair);
                Pair = SelStr(F, F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Pair, F.Str(TEXT("CARD_RULE")) }),   F.Str(TEXT("RULE_CARD")),   Pair);
                F.Set(TEXT("PendingTrickVfxRow"), ToNm(F, F.Str(TEXT("PF_FAM_TRICK_TYPE_")) + Pair));
                F.Set(TEXT("PendingTrickSEPath"), SelStr(F, Lvl >= F.Int(4),
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo2.SW_DGR_FemmeTrick_Combo2")),
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Combo1.SW_DGR_FemmeTrick_Combo1"))));
            }, [&] {
                F.Set(TEXT("PendingTrickVfxRow"), ToNm(F, F.Str(TEXT("PF_FAM_TRICK_TYPE_")) + CatA));
                FK2Val IsBot = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { CatA, F.Str(TEXT("BOTTLE")) });
                FK2Val IsCrd = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { CatA, F.Str(TEXT("CARD")) });
                F.Set(TEXT("PendingTrickSEPath"), SelStr(F, IsBot,
                    F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Bottle.SW_DGR_FemmeTrick_Bottle")),
                    SelStr(F, IsCrd, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Card.SW_DGR_FemmeTrick_Card")),
                           F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FemmeTrick_Rule.SW_DGR_FemmeTrick_Rule")))));
            });
            SetSelfTimer(F, TEXT("TriggerDelayedTrickCutIn"), F.Float(0.33f));
        });

        // RoundWin, RoundDraw, RoundBustPlayer
        F.If(EvC == F.Name(TEXT("RoundWin")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val Ph = ComputePhase(F, Lvl, Rnd, Alc);
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me002.SW_DGR_me002")), true);
            F.IfElse(PB > F.Int(0), [&] {
                F.IfElse(PA >= F.Int(4), [&] {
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
                SetSelfTimer(F, TEXT("PlayPostWinGreetingSpeech"), F.Float(3.8f));
            });
        });
        F.If(EvC == F.Name(TEXT("RoundDraw")), [&] {
            FK2Val Lvl, Rnd, Alc, MaxA; CoreSafeInts(F, CoreClass, Lvl, Rnd, Alc, MaxA);
            FK2Val PukeR = ResolveFemmeClip(F, FemmeClass, F.Name(TEXT("Puke")), Lvl, Alc, Rnd);
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_StartDefeatSequence"), {
                    FK2Arg::Named(TEXT("PukeRow"), PukeR), FK2Arg::Named(TEXT("DrunkHoldRow"), F.Name(TEXT("DA_FamAnim_Idle_A_03"))),
                    FK2Arg::Named(TEXT("HoldSeconds"), F.Float(4.5f)), FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
                    FK2Arg::Named(TEXT("PukeHoldSec"), F.Float(2.5f)), FK2Arg::Named(TEXT("SparkDelaySec"), F.Float(0.96f)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004")), true);
            SetSelfTimer(F, TEXT("PlayDelayedDrawSpeech"), F.Float(3.8f));
        });
        F.If(EvC == F.Name(TEXT("RoundBustPlayer")), [&] {
            F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_StartDefeatSequence"), {
                    FK2Arg::Named(TEXT("PukeRow"), F.Name(TEXT("DA_FamAnim_Win_00"))), FK2Arg::Named(TEXT("DrunkHoldRow"), F.Name(TEXT("DA_FamAnim_Win_01"))),
                    FK2Arg::Named(TEXT("HoldSeconds"), F.Float(4.0f)), FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
                    FK2Arg::Named(TEXT("PukeHoldSec"), F.Float(0.0f)), FK2Arg::Named(TEXT("SparkDelaySec"), F.Float(-1.0f)),
                });
            });
            PlayAudio(F, F.Str(TEXT("/Game/DGR_Mod/Audio/ME/SW_DGR_me004.SW_DGR_me004")), true);
        });

        F.SelfCall(TEXT("SyncActivePlayerHUDState"));
        F.End();
    }

    // 3. SyncActivePlayerHUDState()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncActivePlayerHUDState"), Diag);
        FK2Val FB = F.Var(TEXT("FemmeBillboard")), BC = F.Var(TEXT("BattleCore"));
        F.IfAnd({ [&] { return FB.IsValidObj(); }, [&] { return BC.IsValidObj(); } }, [&] {
            FK2Val Ready = F.BoolAnd(F.BoolAnd(F.ExtGet(FB, FemmeClass, TEXT("BackroomState")) == F.Int(0),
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
            FK2Val PSKeys = F.MapKeys(F.Var(TEXT("PlayerBridges")));
            F.ForEach(PSKeys, [&](const FK2Val&, const FK2Val& PS) {
                FK2Val Br; FK2Val HasBr = F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br);
                F.IfAnd({ [&] { return HasBr; }, [&] { return Br.IsValidObj(); } }, [&] {
                    FK2Val Key; FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, Key);
                    F.If(HasK, [&] {
                        FK2Val XPV, LPV, PenV, SlV;
                        F.MapTryGet(F.Var(TEXT("PlayerLiverXPByKey")), Key, XPV);
                        F.MapTryGet(F.Var(TEXT("PlayerCurrentLPByKey")), Key, LPV);
                        FK2Val HasPen = F.MapTryGet(F.Var(TEXT("PlayerRoundAlcPenaltyByKey")), Key, PenV);
                        F.MapTryGet(F.Var(TEXT("PlayerActiveSoulsCountByKey")), Key, SlV);
                        F.ExtSet(Br, BridgeClass, TEXT("RepLiverXP"),    XPV);
                        F.ExtSet(Br, BridgeClass, TEXT("RepCurrentLP"),  LPV);
                        F.ExtSet(Br, BridgeClass, TEXT("RepAlcPenalty"), SelInt(F, HasPen, PenV, F.Int(0)));
                        F.ExtSet(Br, BridgeClass, TEXT("RepSoulsCount"), SlV);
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
                            FK2Val Rk, CU, Req;
                            F.CallOn(BC, CoreClass, TEXT("GetSkillRank"), { FK2Arg::Named(TEXT("SkillID"), CID), FK2Arg::Out(Rk, TEXT("Rank")) });
                            F.ArrAdd(F.Var(TEXT("Ranks")), Rk + F.Int(1));
                            F.CallOn(BC, CoreClass, TEXT("CanUseTrick"), { FK2Arg::Named(TEXT("HandIndex"), Idx), FK2Arg::Out(CU, TEXT("bCanUse")) });
                            F.ArrAdd(F.Var(TEXT("CanU")), CU);
                            F.CallOn(BC, CoreClass, TEXT("GetEffectiveCardRequirement"), {
                                FK2Arg::Named(TEXT("SkillID"), CID), FK2Arg::Named(TEXT("Rank"), Rk), FK2Arg::Out(Req, TEXT("RequiredAlcohol")),
                            });
                            F.ArrAdd(F.Var(TEXT("ReqA")), Req);
                        });
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCards"),           Cards);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandSealed"),          Sealed);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandRemainTurns"),     Remain);
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCardRanks"),       F.Var(TEXT("Ranks")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandCanUse"),          F.Var(TEXT("CanU")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepHandRequiredAlcohol"), F.Var(TEXT("ReqA")));
                        F.ExtSet(Br, BridgeClass, TEXT("RepPlayerCurrentAlcohol"), F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol")));
                        FK2Val EffM; F.CallOn(BC, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                        F.ExtSet(Br, BridgeClass, TEXT("RepPlayerAlcoholMax"), EffM);
                        F.ExtSet(Br, BridgeClass, TEXT("RepCanStandUp"), F.ExtGet(BC, CoreClass, TEXT("BattlePhase")) == F.Int(1));

                        FK2Val CM; F.CallOn(BC, CoreClass, TEXT("GetActiveCoinAndCostMult"), { FK2Arg::Out(CM, TEXT("Mult")) });
                        FK2Val Base = F.Call(MathClass, TEXT("GetRerollCostBase"), {
                            FK2Arg::Named(TEXT("Level"), F.ExtGet(BC, CoreClass, TEXT("CurrentLevel"))),
                            FK2Arg::Named(TEXT("Round"), F.ExtGet(BC, CoreClass, TEXT("CurrentRound"))),
                        });
                        FK2Val RC = F.Call(MathClass, TEXT("GetRerollCost"), {
                            FK2Arg::Named(TEXT("TurnRerolls"),           F.ExtGet(BC, CoreClass, TEXT("CurrentTurnRerolls")) + F.Int(1)),
                            FK2Arg::Named(TEXT("FreeChangeCountPerTurn"),F.ExtGet(BC, CoreClass, TEXT("PlayerFreeChangeCount"))),
                            FK2Arg::Named(TEXT("RerollCostBase"),        Base),
                            FK2Arg::Named(TEXT("CostCoinMultiplier"),    CM),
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
                    F.ExtSet(Br, BridgeClass, TEXT("RepCombatHudRevision"), F.ExtGet(Br, BridgeClass, TEXT("RepCombatHudRevision")) + F.Int(1));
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
