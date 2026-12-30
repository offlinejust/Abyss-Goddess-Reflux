#include "DGRK2CombatAV.h"
#include "DGRK2GameManager.h"
#include "DGRK2GameManagerInternal.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "ActorFunctionLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "PlayerCharacter.h"
#include "PlayerCharacterID.h"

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
                FK2Val CanScout1 = Ev.BoolAnd(!Ev.ExtGet(BC, CoreClass, TEXT("bTwoHandsActive")),
                                              Ev.BoolAnd(Ev.ExtGet(BC, CoreClass, TEXT("LastPlayerDrinkCount")) == 1,
                                                         Ev.Var(TEXT("SeatController")).IsValidObj()));
                FK2Val IsScout1 = Ev.Select(CanScout1, BoolT, [&] {
                    FK2Val SCh = Ev.ExtGet(Ev.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
                    return Ev.Select(SCh.IsValidObj(), BoolT, [&] {
                        FK2Val CID = Ev.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), { FK2Arg::Named(TEXT("Character"), SCh) });
                        return Ev.Select(CID.IsValidObj(), BoolT, [&] {
                            return K2Ops::StringContains(Ev, Ev.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID")), Ev.Str(TEXT("Scout")));
                        }, [&] { return Ev.Bool(false); });
                    }, [&] { return Ev.Bool(false); });
                }, [&] { return Ev.Bool(false); });
                FK2Val PP0 = Ev.Select(IsScout1, IntT, [&] { return Ev.Int(-1); }, [&] { return Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0")); });
                FK2Val PP1 = Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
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
                FK2Val PP0 = F.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0"));
                FK2Val CheersGest = K2Ops::StringToName(F, K2Ops::SelectString(F, PP0 == 0, F.Str(TEXT("Cheers_0")),
                    K2Ops::SelectString(F, PP0 == 2, F.Str(TEXT("Cheers_2")), F.Str(TEXT("Cheers_1")))));
                F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("SeatController")), SeatClass, TEXT("Multicast_PlayDGRGesture"), {
                        FK2Arg::Named(TEXT("GestureId"), CheersGest), FK2Arg::Named(TEXT("bShowShotGlass"), F.Bool(true)),
                    });
                });
                F.If(F.Var(TEXT("SeatController")).IsValidObj(), [&] {
                    FK2Val SCh = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
                    F.If(SCh.IsValidObj(), [&] {
                        FK2Val CID = F.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), { FK2Arg::Named(TEXT("Character"), SCh) });
                        F.If(CID.IsValidObj(), [&] {
                            F.If(K2Ops::StringContains(F, F.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID")), F.Str(TEXT("Scout"))), [&] {
                                K2Ops::SetSelfTimer(F, TEXT("TriggerScoutTakeAndFly"), F.Float(0.43f));
                            });
                        });
                    });
                });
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
        FK2Val IsTheme4 = (((K2Ops::MaxInt(F, Lvl, F.Int(1)) - 1) % 4) + 1) == 4;
        FK2Val IsFinalC = F.BoolAnd(IsTheme4, F.BoolAnd(PA >= MaxA, F.BoolOr(!Has14, PA >= (MaxA + 10))));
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
        F.IfElse(IsFinalC, [&] {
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
        F.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return !F.ExtGet(BC, CoreClass, TEXT("bPukeyKissActive")); } }, [&] {
            FK2Val EndDur; F.CallOn(BC, CoreClass, TEXT("GetFullDrinkSequenceDuration"), { FK2Arg::Out(EndDur, TEXT("DrinkEndDuration")) });
            K2Ops::SetSelfTimer(F, TEXT("PlayDrinkReactionSpeech"), EndDur);
        });
        GMUpdateJukeboxAlcoholPhase(F, JBClass, MathClass, Lvl, PA, PB);
        F.End();
    }
    {
        // Live Engineer LaserPointer screen reveal (1, 2, or 3 revealed shots left-to-right at 0.73s, held 1.55s before tray glasses open)
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerEngineerScannerReveal"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        FK2Val SC = Ev.Var(TEXT("SeatController"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); }, [&] { return SC.IsValidObj(); } }, [&] {
            FK2Val SGI = Ev.ExtGet(SC, SeatClass, TEXT("ShotGlassItem"));
            Ev.If(SGI.IsValidObj(), [&] {
                FK2Val Pend = Ev.ExtGet(BC, CoreClass, TEXT("PendingEngineerRevealGlasses"));
                FK2Val Op   = Ev.ExtGet(BC, CoreClass, TEXT("BoardGlassOpened"));
                FK2Val IDs  = Ev.ExtGet(BC, CoreClass, TEXT("BoardDrinkIDs"));
                FK2Val Alcs = Ev.ExtGet(BC, CoreClass, TEXT("BoardDrinkAlcohols"));
                FK2Val Mults = Ev.ExtGet(BC, CoreClass, TEXT("BoardGlassMultipliers"));
                Ev.Local(TEXT("L_HasPend"), Ev.Bool(false));
                Ev.If(Ev.ArrLen(Pend) >= 3, [&] {
                    for (int32 gi = 0; gi < 3; ++gi) {
                        Ev.If(Ev.ArrGet(Pend, gi), [&] { Ev.Set(TEXT("L_HasPend"), true); });
                    }
                });
                Ev.Local(TEXT("L_Cnt"), Ev.Int(0));
                Ev.Local(TEXT("L_D0"), Ev.Int(0)); Ev.Local(TEXT("L_A0"), Ev.Int(0));
                Ev.Local(TEXT("L_D1"), Ev.Int(0)); Ev.Local(TEXT("L_A1"), Ev.Int(0));
                Ev.Local(TEXT("L_D2"), Ev.Int(0)); Ev.Local(TEXT("L_A2"), Ev.Int(0));
                Ev.If(Ev.BoolAnd(Ev.ArrLen(Op) >= 3, Ev.BoolAnd(Ev.ArrLen(IDs) >= 3, Ev.ArrLen(Alcs) >= 3)), [&] {
                    for (int32 gi = 0; gi < 3; ++gi) {
                        FK2Val ShowG = Ev.Select(Ev.Var(TEXT("L_HasPend")), BoolT,
                            [&] { return Ev.ArrGet(Pend, gi); },
                            [&] { return Ev.ArrGet(Op, gi); });
                        Ev.If(ShowG, [&] {
                            FK2Val DVal = Ev.ArrGet(IDs, gi);
                            FK2Val MVal = Ev.Select(Ev.ArrLen(Mults) > gi, FK2Emitter::PinFloat(), [&] { return Ev.ArrGet(Mults, gi); }, [&] { return Ev.Float(1.0f); });
                            FK2Val AVal = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), {
                                K2Ops::IntToFloat(Ev, Ev.ArrGet(Alcs, gi)) * K2Ops::FMax(Ev, MVal, Ev.Float(1.0f)),
                            });
                            Ev.If(Ev.Var(TEXT("L_Cnt")) == 0, [&] { Ev.Set(TEXT("L_D0"), DVal); Ev.Set(TEXT("L_A0"), AVal); });
                            Ev.If(Ev.Var(TEXT("L_Cnt")) == 1, [&] { Ev.Set(TEXT("L_D1"), DVal); Ev.Set(TEXT("L_A1"), AVal); });
                            Ev.If(Ev.Var(TEXT("L_Cnt")) == 2, [&] { Ev.Set(TEXT("L_D2"), DVal); Ev.Set(TEXT("L_A2"), AVal); });
                            Ev.Set(TEXT("L_Cnt"), Ev.Var(TEXT("L_Cnt")) + 1);
                        });
                    }
                });
                Ev.CallOn(SGI, Ctx.ShotGlassBP->GeneratedClass, TEXT("SetScannerScreenState"), {
                    FK2Arg::Named(TEXT("Count"),  Ev.Var(TEXT("L_Cnt"))),
                    FK2Arg::Named(TEXT("Drink0"), Ev.Var(TEXT("L_D0"))), FK2Arg::Named(TEXT("Alc0"), Ev.Var(TEXT("L_A0"))),
                    FK2Arg::Named(TEXT("Drink1"), Ev.Var(TEXT("L_D1"))), FK2Arg::Named(TEXT("Alc1"), Ev.Var(TEXT("L_A1"))),
                    FK2Arg::Named(TEXT("Drink2"), Ev.Var(TEXT("L_D2"))), FK2Arg::Named(TEXT("Alc2"), Ev.Var(TEXT("L_A2"))),
                });
                Ev.If(Ev.Var(TEXT("L_HasPend")), [&] {
                    K2Ops::SetSelfTimer(Ev, TEXT("TriggerEngineerRevealCommit"), Ev.Float(1.55f));
                });
            });
        });
        Ev.End();
    }
    {
        // Commits Engineer-scanned glasses to BoardGlassOpened after 1.55s scanner screen hold
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerEngineerRevealCommit"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); } }, [&] {
            Ev.CallOn(BC, CoreClass, TEXT("CommitPendingEngineerReveal"));
        });
        Ev.End();
    }
    {
        // Scout single-glass grapple hook contact (0.43s): hide tray glass and launch flying glass to left hand
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerScoutTakeAndFly"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        FK2Val SC = Ev.Var(TEXT("SeatController"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); }, [&] { return SC.IsValidObj(); } }, [&] {
            FK2Val PP0 = Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass0"));
            FK2Val PP1 = Ev.ExtGet(BC, CoreClass, TEXT("PlayerPickedGlass1"));
            FK2Val FP0 = Ev.ExtGet(BC, CoreClass, TEXT("FamPickedGlass0"));
            FK2Val FP1 = Ev.ExtGet(BC, CoreClass, TEXT("FamPickedGlass1"));
            Ev.If(Ev.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                auto Taken = [&](int32 Idx) { return Ev.BoolOr(Ev.BoolOr(PP0 == Idx, PP1 == Idx), Ev.BoolOr(FP0 == Idx, FP1 == Idx)); };
                Ev.CallOn(Ev.Var(TEXT("BarCounter")), CounterClass, TEXT("SetGlassesTaken"), {
                    FK2Arg::Named(TEXT("bTaken0"), Taken(0)), FK2Arg::Named(TEXT("bTaken1"), Taken(1)), FK2Arg::Named(TEXT("bTaken2"), Taken(2)),
                });
            });
            FK2Val SGI = Ev.ExtGet(SC, SeatClass, TEXT("ShotGlassItem"));
            Ev.IfAnd({ [&] { return SGI.IsValidObj(); }, [&] { return PP0 >= 0; } }, [&] {
                Ev.CallOn(SGI, Ctx.ShotGlassBP->GeneratedClass, TEXT("StartScoutGlassFlight"), {
                    FK2Arg::Named(TEXT("SlotIdx"), PP0),
                });
            });
        });
        Ev.End();
    }
    {
        // Triggered at t=3.87s after PukeyKiss start (frame 204): exact moment dwarf lands crouched on counter
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerPukeyKissFemmeFright"), Diag);
        FK2Val BC = Ev.Var(TEXT("BattleCore"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("bRoundActive")); }, [&] { return BC.IsValidObj(); }, [&] { return Ev.Var(TEXT("FemmeBillboard")).IsValidObj(); } }, [&] {
            FK2Val Lvl = Ev.ExtGet(BC, CoreClass, TEXT("CurrentLevel"));
            FK2Val Rnd = Ev.ExtGet(BC, CoreClass, TEXT("CurrentRound"));
            FK2Val Alc = Ev.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol"));
            Ev.CallOn(Ev.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_SetKissContactOffset"), {
                FK2Arg::Named(TEXT("bActive"), Ev.Bool(true)),
            });
            Ev.CallOn(Ev.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_PlayCombatClipSeqEx"), {
                FK2Arg::Named(TEXT("FirstClip"),    Ev.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_14"))),
                FK2Arg::Named(TEXT("QueuedClip"),   Ev.Name(TEXT("None"))),
                FK2Arg::Named(TEXT("QueuedClip2"),  Ev.Name(TEXT("None"))),
                FK2Arg::Named(TEXT("IdleFallback"), ResolveFemmeClipV12(Ev, FemmeClass, Ev.Name(TEXT("Idle")), Lvl, Alc, Rnd)),
                FK2Arg::Named(TEXT("bHoldFinal"),   Ev.Bool(true)),
            });
            K2Ops::SetSelfTimer(Ev, TEXT("TriggerPukeyKissFemmeRestore"), Ev.Float(7.60f));
        });
        Ev.End();
    }
    {
        // Triggered at t=10.82s after PukeyKiss start (release/return jump): restore Femme to CounterHomeY (-775.4)
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("TriggerPukeyKissFemmeRestore"), Diag);
        Ev.If(Ev.Var(TEXT("FemmeBillboard")).IsValidObj(), [&] {
            Ev.CallOn(Ev.Var(TEXT("FemmeBillboard")), FemmeClass, TEXT("Multicast_SetKissContactOffset"), {
                FK2Arg::Named(TEXT("bActive"), Ev.Bool(false)),
            });
        });
        Ev.End();
    }
    {
        // Auto-unseat seated dwarf after a completed drink turn if >1 dwarf is in the Abyss Bar zone (centered between counter & jukebox, radius 850cm)
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("AutoUnseatIfMultipleDwarvesInBar"), Diag);
        FK2Val SC = F.Var(TEXT("SeatController"));
        FK2Val BC = F.Var(TEXT("BattleCore"));
        F.IfAnd({
            [&] { return F.Call(AActor::StaticClass(), TEXT("HasAuthority")); },
            [&] { return F.Var(TEXT("bRoundActive")); },
            [&] { return SC.IsValidObj(); },
            [&] { return F.ExtGet(SC, SeatClass, TEXT("SeatedCharacter")).IsValidObj(); },
            [&] { return BC.IsValidObj(); },
            [&] { return F.ExtGet(BC, CoreClass, TEXT("BattlePhase")) == 1; },
        }, [&] {
            F.Local(TEXT("L_BarDwarves"), F.Int(0));
            FK2Val BarCenter = K2Ops::MakeVector(F, 2320.0f, -135.0f, -690.0f);
            F.ForEach(K2Ops::GetAllActorsOfClass(F, APlayerCharacter::StaticClass()), [&](const FK2Val&, const FK2Val& Ch) {
                F.If(Ch.IsValidObj(), [&] {
                    FK2Val Diff = F.CallOn(Ch, AActor::StaticClass(), TEXT("K2_GetActorLocation")) - BarCenter;
                    FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VSize"), { Diff });
                    F.If(Dist <= 850.0f, [&] {
                        F.Set(TEXT("L_BarDwarves"), F.Var(TEXT("L_BarDwarves")) + 1);
                    });
                });
            });
            F.If(F.Var(TEXT("L_BarDwarves")) > 1, [&] {
                F.CallOn(SC, SeatClass, TEXT("UnseatCurrentPlayer"));
                F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                F.SelfCall(TEXT("SyncDiegeticScreenState"));
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
