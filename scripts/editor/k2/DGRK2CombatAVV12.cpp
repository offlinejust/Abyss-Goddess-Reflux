#include "DGRK2CombatAV.h"
#include "DGRK2GameManager.h"
#include "DGRK2GameManagerInternal.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {
namespace {

void PlayAudioV12(FK2Builder& F, const FK2Val& PathStr, bool bIs2D) {
    F.SelfCall(TEXT("Multicast_PlayCombatAudio"), {
        FK2Arg::Named(TEXT("SoundAssetPath"), PathStr),
        FK2Arg::Named(TEXT("bIs2D"),          F.Bool(bIs2D)),
        FK2Arg::Named(TEXT("StartTime"),      F.Float(0.0f)),
    });
}

void FemmeSpeakV12(FK2Builder& F, const FK2Val& LocRow, float Dur) {
    F.SelfCall(TEXT("Multicast_FemmeSpeak"), {
        FK2Arg::Named(TEXT("LocRowName"),  LocRow),
        FK2Arg::Named(TEXT("ClipRowName"), F.Name(TEXT("None"))),
        FK2Arg::Named(TEXT("Duration"),    F.Float(Dur)),
    });
}

FK2Val ResolveFemmeClipV12(FK2Builder& F, UClass* FemmeClass, const FK2Val& Cat, const FK2Val& Lvl, const FK2Val& Alc, const FK2Val& Rnd) {
    FK2Val Row;
    F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("ResolveDGRAnimClip"), {
        FK2Arg::Named(TEXT("Category"), Cat), FK2Arg::Named(TEXT("Level"), Lvl),
        FK2Arg::Named(TEXT("FamAlcohol"), Alc), FK2Arg::Named(TEXT("Round"), Rnd),
        FK2Arg::Out(Row, TEXT("ClipRowName")),
    });
    return Row;
}

void PlayFemmeSeqV12(FK2Builder& F, UClass* FemmeClass, const FK2Val& First, const FK2Val& Q1, const FK2Val& Q2, const FK2Val& Idle) {
    F.If(F.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayCombatClipSeqEx"), {
            FK2Arg::Named(TEXT("FirstClip"), First), FK2Arg::Named(TEXT("QueuedClip"), Q1),
            FK2Arg::Named(TEXT("QueuedClip2"), Q2),  FK2Arg::Named(TEXT("IdleFallback"), Idle),
            FK2Arg::Named(TEXT("bHoldFinal"), F.Bool(false)),
        });
    });
}

void PlaySeatGestureV12(FK2Builder& F, UClass* SeatClass, const TCHAR* GestureId, bool bShowShot) {
    F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
        F.CallOn(F.Var(TEXT("SeatController")), SeatClass, TEXT("Multicast_PlayDGRGesture"), {
            FK2Arg::Named(TEXT("GestureId"), F.Name(GestureId)), FK2Arg::Named(TEXT("bShowShotGlass"), F.Bool(bShowShot)),
        });
    });
}

} // namespace

bool AddCombatAVV12HelpersOnGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr) {
    UBlueprint* GMBP     = Ctx.GMBP;
    UClass* FemmeClass   = Ctx.FemmeBP->GeneratedClass;
    UClass* JBClass      = Ctx.JukeboxCtrlBP->GeneratedClass;
    UClass* CounterClass = Ctx.BarCounterBP->GeneratedClass;
    UClass* MathClass    = Ctx.BattleMathBP->GeneratedClass;
    UClass* SeatClass    = Ctx.SeatCtrlBP->GeneratedClass;
    UClass* CoreClass    = Ctx.BattleCoreBP->GeneratedClass;

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), BoolT = FK2Emitter::PinBool(), FltT = FK2Emitter::PinFloat();

    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("GetSeatedBreakthroughDelay"), Diag, {
            FK2ParamSpec::Out(TEXT("DelaySeconds"), FltT),
        });
        F.Local(TEXT("L_Delay"), F.Float(1.15f));
        FK2Val Seat = F.Var(TEXT("SeatController"));
        F.If(Seat.IsValidObj(), [&] {
            FK2Val SD;
            F.CallOn(Seat, SeatClass, TEXT("GetBreakthroughStrikeDelay"), {
                FK2Arg::Named(TEXT("TargetChar"), F.ExtGet(Seat, SeatClass, TEXT("SeatedCharacter"))),
                FK2Arg::Out(SD, TEXT("DelaySeconds")),
            });
            F.Set(TEXT("L_Delay"), SD);
        });
        F.Set(TEXT("DelaySeconds"), F.Var(TEXT("L_Delay")));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerBreakthroughShatter"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); } }, [&] {
            FK2Val Brk = Ev.ExtGet(BC, CoreClass, TEXT("BoardGlassBroken"));
            Ev.If(Ev.ArrLen(Brk) >= 3, [&] {
                Ev.SelfCall(TEXT("Multicast_SyncTrayGlasses"), { Ev.ArrGet(Brk, 0), Ev.ArrGet(Brk, 1), Ev.ArrGet(Brk, 2) });
            });
            PlayAudioV12(Ev, Ev.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Trick_Breakthrough_Shatter.SW_DGR_Trick_Breakthrough_Shatter")), false);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerBellSecondGlassTake"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); } }, [&] {
            Ev.If(Ev.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                FK2Val PP0 = Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0")), PP1 = Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
                FK2Val FP0 = Ev.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0")),    FP1 = Ev.ExtGet(BC, CoreClass, TEXT("FamPickedGlass1"));
                auto TakenAll = [&](int32 Idx) { return Ev.BoolOr(Ev.BoolOr(PP0 == Idx, PP1 == Idx), Ev.BoolOr(FP0 == Idx, FP1 == Idx)); };
                Ev.CallOn(Ev.Var(TEXT("BarCounter")), CounterClass, TEXT("SetGlassesTaken"), {
                    FK2Arg::Named(TEXT("bTaken0"), TakenAll(0)), FK2Arg::Named(TEXT("bTaken1"), TakenAll(1)), FK2Arg::Named(TEXT("bTaken2"), TakenAll(2)),
                });
            });
            Ev.SelfCall(TEXT("ExecuteCheerAVBody"), {
                FK2Arg::Named(TEXT("FamAlc"), Ev.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamMax"), Ev.ExtGet(BC, CoreClass, TEXT("FamAlcoholMax"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ExecuteCheerAVBody"), Diag, {
            FK2ParamSpec::In(TEXT("FamAlc"), IntT),
            FK2ParamSpec::In(TEXT("FamMax"), IntT),
        });
        FK2Val BC = F.Var(TEXT("BattleCore")), PA = F.Param(TEXT("FamAlc")), PB = F.Param(TEXT("FamMax"));
        F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("LastPlayerDrinkCount")) > 0; } }, [&] {
            F.IfElse(F.ExtGet(BC, CoreClass, TEXT("bTwoHandsActive")), [&] {
                PlaySeatGestureV12(F, SeatClass, TEXT("Cheers_Both"), true);
            }, [&] {
                PlaySeatGestureV12(F, SeatClass, TEXT("Cheers"), true);
            });
        });
        F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return F.ExtGet(BC, CoreClass, TEXT("bPukeyKissActive")); } }, [&] {
            K2Ops::SetSelfTimer(F, TEXT("TriggerDelayedPukeyKiss"), F.Float(2.45f));
        });
        FK2Val Ok   = BC.IsValidObj();
        FK2Val Lvl  = F.Select(Ok, IntT, [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentLevel")); },   [&] { return F.Int(1); });
        FK2Val Rnd  = F.Select(Ok, IntT, [&] { return F.ExtGet(BC, CoreClass, TEXT("CurrentRound")); },   [&] { return F.Int(1); });
        FK2Val MaxA = K2Ops::MaxInt(F, PB, F.Int(1));
        FK2Val Strong   = F.Select(Ok, BoolT, [&] { return F.ExtGet(BC, CoreClass, TEXT("bLastFamDrinkStrong")); }, [&] { return F.Bool(false); });
        F.Local(TEXT("L_Has14"), F.Bool(false));
        F.If(Ok, [&] {
            FK2Val H14;
            F.CallOn(BC, CoreClass, TEXT("HasActiveFamTrick"), {
                FK2Arg::Named(TEXT("TrickID"), F.Int(14)),
                FK2Arg::Out(H14, TEXT("bActive")),
            });
            F.Set(TEXT("L_Has14"), H14);
        });
        FK2Val Has14    = F.Var(TEXT("L_Has14"));
        FK2Val IsL4Or10 = F.BoolOr(Lvl == 4, F.BoolAnd(Lvl >= 5, (Rnd % 10) == 0));
        FK2Val IsFinalC = F.BoolAnd(IsL4Or10, F.BoolAnd(PA >= MaxA, F.BoolOr(!Has14, PA >= (MaxA + 10))));
        FK2Val DrinkCat = K2Ops::StringToName(F, K2Ops::SelectString(F, Strong, F.Str(TEXT("DrinkStrong")),  F.Str(TEXT("DrinkWeak"))));
        FK2Val ResCat   = K2Ops::StringToName(F, K2Ops::SelectString(F, Strong, F.Str(TEXT("ResultStrong")), F.Str(TEXT("ResultWeak"))));
        F.IfElse(IsFinalC, [&] {
            PlayFemmeSeqV12(F, FemmeClass, F.Name(TEXT("DA_FamAnim_Cheer_C_01")), F.Name(TEXT("DA_FamAnim_Drink_Final_C_00")),
                            F.Name(TEXT("DA_FamAnim_Result_Final_C_00")), ResolveFemmeClipV12(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, PA, Rnd));
        }, [&] {
            PlayFemmeSeqV12(F, FemmeClass,
                            ResolveFemmeClipV12(F, FemmeClass, F.Name(TEXT("Cheers")), Lvl, PA, Rnd),
                            ResolveFemmeClipV12(F, FemmeClass, DrinkCat, Lvl, PA, Rnd),
                            ResolveFemmeClipV12(F, FemmeClass, ResCat,   Lvl, PA, Rnd),
                            ResolveFemmeClipV12(F, FemmeClass, F.Name(TEXT("Idle")), Lvl, PA, Rnd));
        });
        PlayAudioV12(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_CheersReaction.SW_DGR_CheersReaction")), false);
        FK2Val UseHardCheer = F.BoolAnd(F.BoolOr(Lvl >= 4, F.Var(TEXT("bHardMode"))),
                                        F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloat")) < 0.25f);
        F.IfElse(UseHardCheer, [&] {
            FemmeSpeakV12(F, F.Name(TEXT("BATTLE_CHEERS_PHASE999_000")), 3.0f);
        }, [&] {
            FK2Val Ph;
            F.Call(MathClass, TEXT("ComputeFemmePhase"), {
                FK2Arg::Named(TEXT("Level"), Lvl), FK2Arg::Named(TEXT("Round"), Rnd), FK2Arg::Named(TEXT("FamAlcohol"), PA),
                FK2Arg::Out(Ph, TEXT("Phase")),
            });
            FK2Val Row; F.SelfCall(TEXT("PickBattlePhaseLine"), {
                FK2Arg::Named(TEXT("CategoryPrefix"), F.Str(TEXT("BATTLE_CHEERS"))), FK2Arg::Named(TEXT("Phase"), Ph),
                FK2Arg::Named(TEXT("CountP01"), F.Int(5)), FK2Arg::Named(TEXT("CountP23"), F.Int(6)),
                FK2Arg::Named(TEXT("CountP4"), F.Int(6)), FK2Arg::Named(TEXT("bUsePhase020"), F.Bool(true)),
                FK2Arg::Out(Row, TEXT("LocRowName")),
            });
            FemmeSpeakV12(F, Row, 3.0f);
        });
        F.If(BC.IsValidObj(), [&] {
            FK2Val EndDur; F.CallOn(BC, CoreClass, TEXT("GetFullDrinkSequenceDuration"), { FK2Arg::Out(EndDur, TEXT("DrinkEndDuration")) });
            K2Ops::SetSelfTimer(F, TEXT("PlayDrinkReactionSpeech"), EndDur);
        });
        GMUpdateJukeboxAlcoholPhase(F, JBClass, PA, PB);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
