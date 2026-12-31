#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

static constexpr float CounterHomeX = 2312.6f, CounterHomeY = -775.4f,  CounterHomeZ = -693.0f;
// 3-waypoint collision-free route around barrels/crates via 159cm doorway between Crate_D4 & Crate_D3 into West walkway
static constexpr float Waypoint1X   = 2205.0f, Waypoint1Y   = -904.5f,  Waypoint1Z   = -693.0f;
static constexpr float Waypoint2X   = 2025.0f, Waypoint2Y   = -904.5f,  Waypoint2Z   = -693.0f;
static constexpr float Waypoint3X   = 2035.0f, Waypoint3Y   = -1185.0f, Waypoint3Z   = -700.4f;
// Exact front-cushion alignment of LVL_SpaceRig SM_Furniture_Chair_5 & Chair_6 (front = World -X, floor = -700.4; BillboardMesh LocZ=58 puts torso on seat -656.2)
static constexpr float BackroomX    = 2088.0f, BackroomY    = -1218.2f, BackroomZ    = -700.4f;

void SetActorLocTeleport(FK2Builder& F, const FK2Val& Loc) {
    F.Call(AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
        FK2Arg::Named(TEXT("NewLocation"), Loc),
        FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
        FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
    });
}

FK2Val ComputeBeatSyncedFrameTime(FK2Builder& F, const FK2Val& NormalElapsed) {
    FK2Val Now     = K2Ops::GetAudioTimeSeconds(F);
    FK2Val Age     = Now - F.Var(TEXT("MusicClockStamp"));
    FK2Val IsIdle  = F.BoolAnd(!F.Var(TEXT("bDefeatSequenceActive")),
                               F.Var(TEXT("CurrentClipRowName")) == F.Var(TEXT("CurrentIdleRowName")));
    FK2Val Valid   = F.BoolAnd(F.BoolAnd(F.Var(TEXT("bCurrentLooping")), IsIdle),
                               F.BoolAnd(Age >= 0.0f, F.Var(TEXT("MusicClockBpm")) > 0.0f));
    FK2Val SafeS   = K2Ops::FMax(F, (F.Var(TEXT("MusicClockSeconds")) + Age) - F.Var(TEXT("MusicClockOffset")), F.Float(0.0f));
    FK2Val Divisor = K2Ops::SelectFloat(F, F.Var(TEXT("TotalFrames")) >= 48, F.Float(180.0f), F.Float(120.0f));
    FK2Val Scaled  = SafeS * (F.Var(TEXT("MusicClockBpm")) / Divisor);
    return K2Ops::SelectFloat(F, Valid, Scaled, NormalElapsed);
}

FK2Val IsHeldFinalClip(FK2Builder& F) {
    return F.BoolAnd(F.Var(TEXT("bHoldLastFrame")),
        F.BoolAnd(F.Var(TEXT("QueuedClipRowName")) == F.Name(NAME_None),
                  F.Var(TEXT("QueuedClipRowName2")) == F.Name(NAME_None)));
}

FK2Val CycleBoundary(FK2Builder& F, const FK2Val& Dt) {
    FK2Val Dur    = K2Ops::IntToFloat(F, F.Var(TEXT("TotalFrames"))) / F.Var(TEXT("CurrentFPS"));
    FK2Val NowFl  = K2Ops::FloorFloat(F, F.Var(TEXT("AnimElapsed")) / Dur);
    FK2Val PrevFl = K2Ops::FloorFloat(F, (F.Var(TEXT("AnimElapsed")) - Dt) / Dur);
    return NowFl > PrevFl;
}

FK2Val ReactionMinDurationSatisfied(FK2Builder& F) {
    FK2Val Cur   = F.Var(TEXT("CurrentClipRowName"));
    FK2Val IsRes = F.Bool(false);
    for (const TCHAR* Name : {
        TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_B_00"), TEXT("DA_FamAnim_Result_C_00"),
        TEXT("DA_FamAnim_Result_A_01"), TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_C_01"),
        TEXT("DA_FamAnim_Idle_C_02"),   TEXT("DA_FamAnim_Idle_C_07") }) {
        IsRes = F.BoolOr(IsRes, Cur == F.Name(Name));
    }
    return F.BoolOr(!IsRes, F.Var(TEXT("AnimElapsed")) >= 1.50f);
}

} // namespace

bool BuildFemmeEventsAndBackroom(UBlueprint* BP, UMaterialInterface* SubUVMat, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType NmT   = FK2Emitter::PinName();
    const uint32 McFlags = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;

    // --- 1. Multicast & Voice Custom Events ---
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayVoiceLine"), Diag, {
            FK2ParamSpec::In(TEXT("InSound"), FK2Emitter::PinObject(USoundWave::StaticClass())),
            FK2ParamSpec::In(TEXT("OptionalClipRow"), NmT),
        }, McFlags);
        E.SelfCall(TEXT("PlayVoiceLine"), {
            FK2Arg::Named(TEXT("InSound"),         E.Param(TEXT("InSound"))),
            FK2Arg::Named(TEXT("OptionalClipRow"), E.Param(TEXT("OptionalClipRow"))),
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleVoiceEnvelope"), Diag, {
            FK2ParamSpec::In(TEXT("PlayingSoundWave"), FK2Emitter::PinObject(USoundWave::StaticClass())),
            FK2ParamSpec::In(TEXT("EnvelopeValue"),    FltT),
        });
        FK2Val Env = E.Param(TEXT("EnvelopeValue"));
        E.Set(TEXT("LastEnvelopeValue"),     Env);
        E.Set(TEXT("EnvelopeCallbackCount"), E.Var(TEXT("EnvelopeCallbackCount")) + 1);
        E.Set(TEXT("PeakEnvelopeValue"),     K2Ops::FMax(E, E.Var(TEXT("PeakEnvelopeValue")), Env));
        E.IfElse(Env >= 0.015f, [&] {
            E.Set(TEXT("CurrentMouthState"), 2);
        }, [&] {
            E.IfElse(Env >= 0.0015f, [&] { E.Set(TEXT("CurrentMouthState"), 1); },
                                     [&] { E.Set(TEXT("CurrentMouthState"), 0); });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleVoiceFinished"), Diag);
        E.Set(TEXT("bIsSpeaking"),       false);
        E.Set(TEXT("VoiceSafetyTimer"),  0.0f);
        E.Set(TEXT("CurrentMouthState"), 0);
        E.Set(TEXT("LastEnvelopeValue"), 0.0f);
        E.If(!E.Var(TEXT("bCombatMode")), [&] { E.SelfCall(TEXT("RefreshNonCombatVisualState")); });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayVfxFlipbook"), Diag, {
            FK2ParamSpec::In(TEXT("FlipbookRowName"), NmT),
        }, McFlags);
        E.SelfCall(TEXT("PlayVfxFlipbook"), { FK2Arg::Named(TEXT("FlipbookRowName"), E.Param(TEXT("FlipbookRowName"))) });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayCombatClipSeq"), Diag, {
            FK2ParamSpec::In(TEXT("FirstClip"),     NmT),
            FK2ParamSpec::In(TEXT("QueuedClip"),    NmT),
            FK2ParamSpec::In(TEXT("IdleFallback"),  NmT),
            FK2ParamSpec::In(TEXT("bExitAfterEnd"), BoolT),
        }, McFlags);
        E.If(E.Param(TEXT("IdleFallback")) != E.Name(NAME_None), [&] {
            E.Set(TEXT("CurrentIdleRowName"), E.Param(TEXT("IdleFallback")));
        });
        E.Set(TEXT("QueuedClipRowName"),    E.Param(TEXT("QueuedClip")));
        E.Set(TEXT("bExitCombatOnClipEnd"), E.Param(TEXT("bExitAfterEnd")));
        E.Set(TEXT("QueuedClipRowName2"),   E.Name(NAME_None));
        E.Set(TEXT("bHoldLastFrame"),       false);
        E.If(E.Param(TEXT("FirstClip")) != E.Name(NAME_None), [&] {
            E.Set(TEXT("bCombatMode"), true);
            E.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), E.Param(TEXT("FirstClip"))) });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayCombatClipSeqEx"), Diag, {
            FK2ParamSpec::In(TEXT("FirstClip"),    NmT),
            FK2ParamSpec::In(TEXT("QueuedClip"),   NmT),
            FK2ParamSpec::In(TEXT("QueuedClip2"),  NmT),
            FK2ParamSpec::In(TEXT("IdleFallback"), NmT),
            FK2ParamSpec::In(TEXT("bHoldFinal"),   BoolT),
        }, McFlags);
        E.If(E.Param(TEXT("IdleFallback")) != E.Name(NAME_None), [&] {
            E.Set(TEXT("CurrentIdleRowName"), E.Param(TEXT("IdleFallback")));
        });
        E.Set(TEXT("QueuedClipRowName"),    E.Param(TEXT("QueuedClip")));
        E.Set(TEXT("QueuedClipRowName2"),   E.Param(TEXT("QueuedClip2")));
        E.Set(TEXT("bExitCombatOnClipEnd"), false);
        E.Set(TEXT("bHoldLastFrame"),       E.Param(TEXT("bHoldFinal")));
        E.If(E.Param(TEXT("FirstClip")) != E.Name(NAME_None), [&] {
            E.Set(TEXT("bCombatMode"), true);
            E.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), E.Param(TEXT("FirstClip"))) });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_StartDefeatSequence"), Diag, {
            FK2ParamSpec::In(TEXT("PukeRow"),          NmT),
            FK2ParamSpec::In(TEXT("DrunkHoldRow"),     NmT),
            FK2ParamSpec::In(TEXT("HoldSeconds"),      FltT),
            FK2ParamSpec::In(TEXT("bGoBackroomAfter"), BoolT),
            FK2ParamSpec::In(TEXT("PukeHoldSec"),      FltT),
            FK2ParamSpec::In(TEXT("SparkDelaySec"),    FltT),
        }, McFlags);
        E.SelfCall(TEXT("StopPukeSparks"));
        E.Set(TEXT("bDefeatSequenceActive"),  true);
        E.Set(TEXT("bDefeatHoldIndefinite"),  E.Param(TEXT("HoldSeconds")) < 0.0f);
        E.Set(TEXT("bCombatMode"),            true);
        E.Set(TEXT("bExitCombatOnClipEnd"),   false);
        E.Set(TEXT("bHoldLastFrame"),         false);
        E.Set(TEXT("QueuedClipRowName"),      E.Name(NAME_None));
        E.Set(TEXT("QueuedClipRowName2"),     E.Name(NAME_None));
        E.Set(TEXT("DefeatHoldClipRow"),      E.Param(TEXT("DrunkHoldRow")));
        E.Set(TEXT("DefeatHoldRemaining"),    E.Param(TEXT("HoldSeconds")));
        E.Set(TEXT("PukeHoldRemaining"),      E.Param(TEXT("PukeHoldSec")));
        E.Set(TEXT("PukeSparkDelay"),         E.Param(TEXT("SparkDelaySec")));
        E.Set(TEXT("bGoBackroomAfterDefeat"), E.Param(TEXT("bGoBackroomAfter")));
        E.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), E.Param(TEXT("PukeRow"))) });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_CancelDefeatSequence"), Diag, {}, McFlags);
        E.SelfCall(TEXT("StopPukeSparks"));
        E.Set(TEXT("bDefeatSequenceActive"),  false);
        E.Set(TEXT("bDefeatHoldIndefinite"),  false);
        E.Set(TEXT("DefeatHoldRemaining"),    0.0f);
        E.Set(TEXT("PukeHoldRemaining"),      0.0f);
        E.Set(TEXT("DefeatHoldClipRow"),      E.Name(NAME_None));
        E.Set(TEXT("bGoBackroomAfterDefeat"), false);
        E.Set(TEXT("bHoldLastFrame"),         false);
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_ReleaseDefeatHold"), Diag, {
            FK2ParamSpec::In(TEXT("HoldSeconds"), FltT),
        }, McFlags);
        E.Set(TEXT("bDefeatHoldIndefinite"), false);
        E.IfElse(E.Param(TEXT("HoldSeconds")) <= 0.0f, [&] {
            E.Set(TEXT("DefeatHoldRemaining"), 0.0f);
            E.If(E.Var(TEXT("bDefeatSequenceActive")), [&] {
                E.SelfCall(TEXT("FinishDefeatSequence"));
            });
        }, [&] {
            E.Set(TEXT("DefeatHoldRemaining"), E.Param(TEXT("HoldSeconds")));
        });
        E.End();
    }

    // --- 2. StartNormalDefeatPuke + Backroom Functions ---
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartNormalDefeatPuke"), Diag, {
            FK2ParamSpec::In(TEXT("WonLevel"), IntT),
            FK2ParamSpec::In(TEXT("WonRound"), IntT),
        });
        FK2Val PukeClip = F.SelfCall(TEXT("ResolveDGRAnimClip"), {
            FK2Arg::Named(TEXT("Category"),   F.Name(TEXT("Puke"))),
            FK2Arg::Named(TEXT("Level"),      F.Param(TEXT("WonLevel"))),
            FK2Arg::Named(TEXT("FamAlcohol"), F.Int(0)),
            FK2Arg::Named(TEXT("Round"),      F.Param(TEXT("WonRound"))),
        });
        F.SelfCall(TEXT("Multicast_StartDefeatSequence"), {
            FK2Arg::Named(TEXT("PukeRow"),          PukeClip),
            FK2Arg::Named(TEXT("DrunkHoldRow"),     F.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_04"))),
            FK2Arg::Named(TEXT("HoldSeconds"),      F.Float(4.5f)),
            FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
            FK2Arg::Named(TEXT("PukeHoldSec"),      F.Float(2.5f)),
            FK2Arg::Named(TEXT("SparkDelaySec"),    F.Float(0.96f)),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bBackroomEasterEggUsed"), Diag);
        F.CallOn(F.Var(TEXT("BackroomUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), {
            FK2Arg::Named(TEXT("CanUse"), F.BoolAnd(F.Var(TEXT("BackroomState")) == 3, !F.Var(TEXT("bBackroomEasterEggUsed")))),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("BackroomState"), Diag);
        FK2Val St = F.Var(TEXT("BackroomState"));
        F.CallOn(F.Var(TEXT("BackroomUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), {
            FK2Arg::Named(TEXT("CanUse"), F.BoolAnd(St == 3, !F.Var(TEXT("bBackroomEasterEggUsed")))),
        });
        F.If(St != 0, [&] { F.Set(TEXT("bJukeboxDanceMode"), false); });
        F.IfElse(St == 0, [&] {
            SetActorLocTeleport(F, K2Ops::MakeVector(F, CounterHomeX, CounterHomeY, CounterHomeZ));
            F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        }, [&] {
            F.IfElse(St == 1, [&] {
                F.Set(TEXT("bCombatMode"), true);
            }, [&] {
                F.IfElse(St == 2, [&] {
                    F.Set(TEXT("BackroomMoveSegment"), 0);
                    F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                    F.SelfCall(TEXT("ApplyStandingPose"));
                }, [&] {
                    F.IfElse(St == 3, [&] {
                        SetActorLocTeleport(F, K2Ops::MakeVector(F, BackroomX, BackroomY, BackroomZ));
                        F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                        F.SelfCall(TEXT("ApplyStandingPose"));
                    }, [&] {
                        F.If(St == 4, [&] {
                            F.Set(TEXT("BackroomMoveSegment"), 0);
                            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                            F.SelfCall(TEXT("ApplyStandingPose"));
                        });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartOverkillPukeAndDepart"), Diag, {
            FK2ParamSpec::In(TEXT("WonLevel"), IntT),
        });
        FK2Val Ge4   = F.Param(TEXT("WonLevel")) >= 4;
        FK2Val RowNm = K2Ops::StringToName(F, K2Ops::SelectString(F, Ge4, F.Str(TEXT("DA_FamAnim_Puke_05")), F.Str(TEXT("DA_FamAnim_Puke_03"))));
        SetActorLocTeleport(F, K2Ops::MakeVector(F, CounterHomeX, CounterHomeY, CounterHomeZ));
        F.Set(TEXT("PendingPukeClipRow"),      RowNm);
        F.Set(TEXT("BackroomMoveSegment"),     0);
        F.Set(TEXT("BackroomState"),           1);
        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + 1);
        F.SelfCall(TEXT("Multicast_StartDefeatSequence"), {
            FK2Arg::Named(TEXT("PukeRow"),          RowNm),
            FK2Arg::Named(TEXT("DrunkHoldRow"),     F.Name(NAME_None)),
            FK2Arg::Named(TEXT("HoldSeconds"),      F.Float(0.0f)),
            FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(true)),
            FK2Arg::Named(TEXT("PukeHoldSec"),      K2Ops::SelectFloat(F, Ge4, F.Float(1.5f),  F.Float(2.0f))),
            FK2Arg::Named(TEXT("SparkDelaySec"),    K2Ops::SelectFloat(F, Ge4, F.Float(-1.0f), F.Float(4.5f))),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ReturnFromBackroom"), Diag, {
            FK2ParamSpec::In(TEXT("bEnterCombatOnArrival"), BoolT),
        });
        F.IfElse(F.Var(TEXT("BackroomState")) == 0, [&] {
            F.If(F.Param(TEXT("bEnterCombatOnArrival")), [&] {
                F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
            });
        }, [&] {
            F.Set(TEXT("bPendingCombatAfterReturn"), F.Param(TEXT("bEnterCombatOnArrival")));
            F.Set(TEXT("BackroomMoveSegment"),       0);
            F.Set(TEXT("BackroomState"),             4);
            F.Set(TEXT("BackroomTransitionCount"),   F.Var(TEXT("BackroomTransitionCount")) + 1);
            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AdvanceAfterPukeFinished"), Diag);
        F.SelfCall(TEXT("StopPukeSparks"));
        F.Set(TEXT("bDefeatSequenceActive"),   false);
        F.Set(TEXT("DefeatHoldRemaining"),     0.0f);
        F.Set(TEXT("bGoBackroomAfterDefeat"),  false);
        F.Set(TEXT("BackroomMoveSegment"),     0);
        F.Set(TEXT("BackroomState"),           2);
        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + 1);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickBackroomMovement"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        FK2Val IsDep = F.Var(TEXT("BackroomState")) == 2;
        FK2Val IsRet = F.Var(TEXT("BackroomState")) == 4;
        F.If(F.BoolOr(IsDep, IsRet), [&] {
            FK2Val Seg = F.Var(TEXT("BackroomMoveSegment"));
            FK2Val WP1 = K2Ops::MakeVector(F, Waypoint1X, Waypoint1Y, Waypoint1Z);
            FK2Val WP2 = K2Ops::MakeVector(F, Waypoint2X, Waypoint2Y, Waypoint2Z);
            FK2Val WP3 = K2Ops::MakeVector(F, Waypoint3X, Waypoint3Y, Waypoint3Z);
            FK2Val DepTgt = K2Ops::SelectVector(F, Seg == 0, WP1,
                K2Ops::SelectVector(F, Seg == 1, WP2,
                    K2Ops::SelectVector(F, Seg == 2, WP3, K2Ops::MakeVector(F, BackroomX, BackroomY, BackroomZ))));
            FK2Val RetTgt = K2Ops::SelectVector(F, Seg == 0, WP3,
                K2Ops::SelectVector(F, Seg == 1, WP2,
                    K2Ops::SelectVector(F, Seg == 2, WP1, K2Ops::MakeVector(F, CounterHomeX, CounterHomeY, CounterHomeZ))));
            F.Local(TEXT("L_Target"), K2Ops::SelectVector(F, IsDep, DepTgt, RetTgt));
            F.Local(TEXT("L_Speed"),  K2Ops::SelectFloat(F, IsDep, F.Float(140.0f), F.Float(220.0f)));

            FK2Val CurLoc = F.Call(AActor::StaticClass(), TEXT("K2_GetActorLocation"));
            FK2Val Dir    = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetDirectionUnitVector"), {
                FK2Arg::Named(TEXT("From"), CurLoc), FK2Arg::Named(TEXT("To"), F.Var(TEXT("L_Target"))),
            });
            FK2Val Ign = F.MakeArray(FK2Emitter::PinObject(AActor::StaticClass()), { F.Self() });
            FK2Val OutHit;
            FK2Val HitOk = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("SphereTraceSingle"), {
                FK2Arg::Named(TEXT("Start"),          CurLoc),
                FK2Arg::Named(TEXT("End"),            CurLoc + (Dir * 45.0f)),
                FK2Arg::Named(TEXT("Radius"),         F.Float(22.0f)),
                FK2Arg::Named(TEXT("TraceChannel"),   F.Enum(StaticEnum<ETraceTypeQuery>(), ETraceTypeQuery::TraceTypeQuery1)),
                FK2Arg::Named(TEXT("bTraceComplex"),  F.Bool(false)),
                FK2Arg::Named(TEXT("ActorsToIgnore"), Ign),
                FK2Arg::Named(TEXT("DrawDebugType"),  F.Enum(StaticEnum<EDrawDebugTrace::Type>(), EDrawDebugTrace::None)),
                FK2Arg::Out(OutHit, TEXT("OutHit")),
                FK2Arg::Named(TEXT("bIgnoreSelf"),    F.Bool(true)),
            });
            FK2Val HitActor;
            F.Call(UGameplayStatics::StaticClass(), TEXT("BreakHitResult"), {
                FK2Arg::Named(TEXT("Hit"), OutHit), FK2Arg::Out(HitActor, TEXT("HitActor")),
            });
            FK2Val HitCrate = F.Select(HitOk, BoolT, [&] {
                return F.Select(HitActor.IsValidObj(), BoolT, [&] {
                    FK2Val HNm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { HitActor });
                    return K2Ops::StringContains(F, HNm, F.Str(TEXT("SM_Crate_D")));
                }, [&] { return F.Bool(false); });
            }, [&] { return F.Bool(false); });
            FK2Val UseTgt = K2Ops::SelectVector(F, HitCrate,
                F.Var(TEXT("L_Target")) + K2Ops::MakeVector(F, 0.0f, -28.0f, 0.0f), F.Var(TEXT("L_Target")));
            F.Local(TEXT("L_NextPos"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("VInterpTo_Constant"), {
                FK2Arg::Named(TEXT("Current"),     CurLoc),
                FK2Arg::Named(TEXT("Target"),      UseTgt),
                FK2Arg::Named(TEXT("DeltaTime"),   F.Param(TEXT("DeltaSeconds"))),
                FK2Arg::Named(TEXT("InterpSpeed"), F.Var(TEXT("L_Speed"))),
            }));
            SetActorLocTeleport(F, F.Var(TEXT("L_NextPos")));

            FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), {
                FK2Arg::Named(TEXT("V1"), F.Var(TEXT("L_NextPos"))),
                FK2Arg::Named(TEXT("V2"), F.Var(TEXT("L_Target"))),
            });
            F.If(Dist < 4.0f, [&] {
                F.IfElse(F.Var(TEXT("BackroomMoveSegment")) < 3, [&] {
                    F.Set(TEXT("BackroomMoveSegment"), F.Var(TEXT("BackroomMoveSegment")) + 1);
                }, [&] {
                    F.IfElse(F.Var(TEXT("BackroomState")) == 2, [&] {
                        F.Set(TEXT("BackroomState"),           3);
                        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + 1);
                    }, [&] {
                        F.Set(TEXT("BackroomState"),           0);
                        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + 1);
                        F.IfElse(F.Var(TEXT("bPendingCombatAfterReturn")), [&] {
                            F.Set(TEXT("bPendingCombatAfterReturn"), false);
                            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
                        }, [&] {
                            F.SelfCall(TEXT("RefreshNonCombatVisualState"));
                        });
                    });
                });
            });
        });
        F.End();
    }

    // --- 3. Decomposed Tick Subsystems ---
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickBillboardYaw"), Diag);
        FK2Val Cam = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"), { F.Int(0) });
        F.If(Cam.IsValidObj(), [&] {
            FK2Val CamLoc = F.CallOn(Cam, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"));
            FK2Val Look1  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), {
                FK2Arg::Named(TEXT("Start"),  F.Call(AActor::StaticClass(), TEXT("K2_GetActorLocation"))),
                FK2Arg::Named(TEXT("Target"), CamLoc),
            });
            F.Call(AActor::StaticClass(), TEXT("K2_SetActorRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, F.Float(0.0f), Look1.Field(TEXT("Yaw")), F.Float(0.0f))),
            });
            FK2Val PivLoc = F.CallOn(F.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
            FK2Val Look2  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), {
                FK2Arg::Named(TEXT("Start"),  PivLoc),
                FK2Arg::Named(TEXT("Target"), CamLoc),
            });
            F.CallOn(F.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_SetWorldRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, F.Float(0.0f), Look2.Field(TEXT("Yaw")), F.Float(0.0f))),
                FK2Arg::Named(TEXT("bSweep"),    F.Bool(false)),
                FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickDefeatSequence"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
            FK2ParamSpec::In(TEXT("bCycleEnd"),    BoolT),
        }, &BoolT, TEXT("bTransitioned"));
        F.Local(TEXT("L_Trans"), F.Bool(false));
        FK2Val Dt = F.Param(TEXT("DeltaSeconds"));
        F.IfElse(F.Var(TEXT("PukeHoldRemaining")) > 0.0f, [&] {
            F.Set(TEXT("PukeHoldRemaining"), K2Ops::FMax(F, F.Var(TEXT("PukeHoldRemaining")) - Dt, F.Float(0.0f)));
            F.If(F.BoolAnd(F.Var(TEXT("PukeHoldRemaining")) <= 0.0f, !F.Var(TEXT("bIsSpeaking"))), [&] {
                F.SelfCall(TEXT("AdvanceCombatClipQueue"));
                F.Set(TEXT("L_Trans"), true);
            });
        }, [&] {
            F.If(!F.Var(TEXT("bDefeatHoldIndefinite")), [&] {
                F.Set(TEXT("DefeatHoldRemaining"), K2Ops::FMax(F, F.Var(TEXT("DefeatHoldRemaining")) - Dt, F.Float(0.0f)));
                F.If(F.BoolAnd(F.BoolAnd(F.Var(TEXT("DefeatHoldRemaining")) <= 0.0f, F.Param(TEXT("bCycleEnd"))),
                               !F.Var(TEXT("bIsSpeaking"))), [&] {
                    F.SelfCall(TEXT("FinishDefeatSequence"));
                    F.Set(TEXT("L_Trans"), true);
                });
            });
        });
        F.Return(F.Var(TEXT("L_Trans")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickSubUVAnimation"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        FK2Val Dt = F.Param(TEXT("DeltaSeconds"));
        // Safety timeout so missing OnAudioFinished (e.g. -nosound / dropped device) NEVER deadlocks defeat/puke hold
        F.If(F.BoolAnd(F.Var(TEXT("bIsSpeaking")), F.Var(TEXT("VoiceSafetyTimer")) > 0.0f), [&] {
            F.Set(TEXT("VoiceSafetyTimer"), F.Var(TEXT("VoiceSafetyTimer")) - Dt);
            F.If(F.Var(TEXT("VoiceSafetyTimer")) <= 0.0f, [&] {
                F.Set(TEXT("bIsSpeaking"),       false);
                F.Set(TEXT("VoiceSafetyTimer"),  0.0f);
                F.Set(TEXT("CurrentMouthState"), 0);
            });
        });
        F.If(F.Var(TEXT("TotalFrames")) > 1, [&] {
            F.Set(TEXT("AnimElapsed"), F.Var(TEXT("AnimElapsed")) + Dt);
            FK2Val DoSpark = F.BoolAnd(
                F.BoolAnd(F.Var(TEXT("bDefeatSequenceActive")), !F.Var(TEXT("bPukeSparkSpawned"))),
                F.BoolAnd(F.Var(TEXT("PukeSparkDelay")) >= 0.0f, F.Var(TEXT("AnimElapsed")) >= F.Var(TEXT("PukeSparkDelay"))));
            F.If(DoSpark, [&] { F.SelfCall(TEXT("SpawnPukeSparks")); });

            FK2Val RawFr   = K2Ops::FloorFloat(F, ComputeBeatSyncedFrameTime(F, F.Var(TEXT("AnimElapsed"))) * F.Var(TEXT("CurrentFPS")));
            FK2Val SafeTot = K2Ops::MaxInt(F, F.Var(TEXT("TotalFrames")), F.Int(1));
            F.Local(TEXT("L_PushMID"), F.Bool(true));

            F.IfElse(F.Var(TEXT("bCurrentLooping")), [&] {
                F.Set(TEXT("CurrentFrameIdx"), RawFr % SafeTot);
                FK2Val CycEnd  = CycleBoundary(F, Dt);
                FK2Val FinHeld = IsHeldFinalClip(F);
                FK2Val EndReact = F.BoolAnd(
                    F.BoolAnd(F.BoolAnd(CycEnd, ReactionMinDurationSatisfied(F)), F.Var(TEXT("CurrentClipRowName")) != F.Var(TEXT("CurrentIdleRowName"))),
                    F.BoolAnd(!FinHeld, !F.Var(TEXT("bDefeatSequenceActive"))));
                F.IfElse(EndReact, [&] {
                    F.SelfCall(TEXT("AdvanceCombatClipQueue"));
                    F.Set(TEXT("L_PushMID"), false);
                }, [&] {
                    F.IfElse(F.Var(TEXT("bDefeatSequenceActive")), [&] {
                        FK2Val Trans = F.SelfCall(TEXT("TickDefeatSequence"), {
                            FK2Arg::Named(TEXT("DeltaSeconds"), Dt),
                            FK2Arg::Named(TEXT("bCycleEnd"),    CycEnd),
                        });
                        F.If(Trans, [&] { F.Set(TEXT("L_PushMID"), false); });
                    }, [&] {
                        FK2Val CanBlink = F.BoolAnd(
                            F.BoolOr(F.Var(TEXT("bCombatMode")), F.Var(TEXT("bJukeboxDanceMode"))),
                            F.Var(TEXT("CurrentClipRowName")) == F.Name(TEXT("DA_FamAnim_Idle_A_00")));
                        F.If(CanBlink, [&] {
                            F.Set(TEXT("IdleBlinkTimer"), F.Var(TEXT("IdleBlinkTimer")) + Dt);
                            F.If(F.Var(TEXT("IdleBlinkTimer")) >= 4.2f, [&] {
                                F.Set(TEXT("IdleBlinkTimer"), 0.0f);
                                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_MABATAKI"))) });
                                F.Set(TEXT("bCurrentLooping"), false);
                                F.Set(TEXT("L_PushMID"),       false);
                            });
                        });
                    });
                });
            }, [&] {
                F.IfElse(RawFr >= SafeTot, [&] {
                    // Only wait on bIsSpeaking on the puke frame when there is NO post-defeat dripping hold clip (overkill).
                    // Normal defeat / draw transitions right into looping DA_FamAnim_Idle_A_03, which stretches for the voice line!
                    FK2Val WaitVoiceOnPuke = F.BoolAnd(F.Var(TEXT("DefeatHoldClipRow")) == F.Name(NAME_None), F.Var(TEXT("bIsSpeaking")));
                    F.IfElse(F.BoolAnd(F.Var(TEXT("bDefeatSequenceActive")),
                                       F.BoolOr(F.Var(TEXT("PukeHoldRemaining")) > 0.0f, WaitVoiceOnPuke)), [&] {
                        F.Set(TEXT("PukeHoldRemaining"), K2Ops::FMax(F, F.Var(TEXT("PukeHoldRemaining")) - Dt, F.Float(0.0f)));
                        F.Set(TEXT("CurrentFrameIdx"),   SafeTot - 1);
                    }, [&] {
                        F.IfElse(IsHeldFinalClip(F), [&] {
                            F.Set(TEXT("CurrentFrameIdx"), SafeTot - 1);
                        }, [&] {
                            F.SelfCall(TEXT("AdvanceCombatClipQueue"));
                            F.Set(TEXT("L_PushMID"), false);
                        });
                    });
                }, [&] {
                    F.Set(TEXT("CurrentFrameIdx"), RawFr);
                });
            });

            F.IfAnd({
                [&] { return F.Var(TEXT("L_PushMID")); },
                [&] { return F.Var(TEXT("BillboardMID")).IsValidObj(); },
            }, [&] {
                FK2Val MID = F.Var(TEXT("BillboardMID"));
                F.IfElse(F.Var(TEXT("CurrentFrameIdx")) < F.Var(TEXT("Frames0")), [&] {
                    K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),   F.Var(TEXT("CurrentAtlas0")));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),       K2Ops::IntToFloat(F, F.Var(TEXT("Cols0"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),       K2Ops::IntToFloat(F, F.Var(TEXT("Rows0"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"), K2Ops::IntToFloat(F, F.Var(TEXT("CurrentFrameIdx"))));
                }, [&] {
                    K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),   F.Var(TEXT("CurrentAtlas1")));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),       K2Ops::IntToFloat(F, F.Var(TEXT("Cols1"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),       K2Ops::IntToFloat(F, F.Var(TEXT("Rows1"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"), K2Ops::IntToFloat(F, F.Var(TEXT("CurrentFrameIdx")) - F.Var(TEXT("Frames0"))));
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickLipsyncMouth"), Diag);
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = F.Var(TEXT("BillboardMID"));
            FK2Val AnimMode  = F.BoolOr(F.Var(TEXT("bCombatMode")), F.BoolAnd(F.Var(TEXT("bJukeboxDanceMode")), F.Var(TEXT("BackroomState")) == 0));
            FK2Val ShowMouth = F.BoolAnd(
                F.BoolAnd(F.BoolAnd(AnimMode, F.Var(TEXT("bIsSpeaking"))), F.Var(TEXT("bHasMouthData"))),
                F.BoolAnd(F.Var(TEXT("CurrentMouthState")) > 0, F.Var(TEXT("PukeHoldRemaining")) <= 0.0f));
            F.IfElse(ShowMouth, [&] {
                FK2Val SafeMFC = K2Ops::MaxInt(F, F.Var(TEXT("MouthFrameCount")), F.Int(1));
                FK2Val MIdx    = K2Ops::FloorFloat(F, F.Var(TEXT("AnimElapsed")) * F.Var(TEXT("MouthFrameRate"))) % SafeMFC;
                auto ApplyMouth = [&](bool bLarge) {
                    const FName TexV = bLarge ? TEXT("MouthLargeTex")       : TEXT("MouthSmallTex");
                    const FName PUV  = bLarge ? TEXT("LargePosU")           : TEXT("SmallPosU");
                    const FName PVV  = bLarge ? TEXT("LargePosV")           : TEXT("SmallPosV");
                    const FName SUV  = bLarge ? TEXT("LargeSizeU")          : TEXT("SmallSizeU");
                    const FName SVV  = bLarge ? TEXT("LargeSizeV")          : TEXT("SmallSizeV");
                    const FName ArrV = bLarge ? TEXT("LargeOffsetYStrings") : TEXT("SmallOffsetYStrings");
                    K2Ops::SetMIDTexture(F, MID, TEXT("MouthTex"),   F.Var(TexV));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("MouthPosU"),  F.Var(PUV));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("MouthSizeU"), F.Var(SUV));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("MouthSizeV"), F.Var(SVV));
                    F.IfElse(MIdx < F.ArrLen(F.Var(ArrV)), [&] {
                        K2Ops::SetMIDScalar(F, MID, TEXT("MouthPosV"), K2Ops::StringToFloat(F, F.ArrGet(F.Var(ArrV), MIdx)) / F.Var(TEXT("MouthSourceHeight")));
                    }, [&] {
                        K2Ops::SetMIDScalar(F, MID, TEXT("MouthPosV"), F.Var(PVV));
                    });
                    K2Ops::SetMIDScalar(F, MID, TEXT("MouthEnable"), F.Float(1.0f));
                };
                F.IfElse(F.Var(TEXT("CurrentMouthState")) == 2, [&] { ApplyMouth(true); }, [&] { ApplyMouth(false); });
            }, [&] {
                K2Ops::SetMIDScalar(F, MID, TEXT("MouthEnable"), F.Float(0.0f));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickVfxOverlay"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        F.If(F.Var(TEXT("bVfxPlaying")), [&] {
            F.Set(TEXT("VfxElapsed"), F.Var(TEXT("VfxElapsed")) + F.Param(TEXT("DeltaSeconds")));
            FK2Val Frame = K2Ops::FloorFloat(F, F.Var(TEXT("VfxElapsed")) * F.Var(TEXT("VfxFPS")));
            F.IfElse(Frame >= F.Var(TEXT("VfxTotalFrames")), [&] {
                F.Set(TEXT("bVfxPlaying"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("VfxOverlayPlane")), F.Bool(false));
            }, [&] {
                F.If(F.Var(TEXT("VfxOverlayMID")).IsValidObj(), [&] {
                    K2Ops::SetMIDScalar(F, F.Var(TEXT("VfxOverlayMID")), TEXT("FrameIndex"), K2Ops::IntToFloat(F, Frame));
                });
            });
        });
        F.End();
    }

    // --- 4. Background Async Preload for Heavy Transition Atlases + ReceiveBeginPlay & ReceiveTick ---
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleFemmeAtlasPreloaded"), Diag, {
            FK2ParamSpec::In(TEXT("Loaded"), FK2Emitter::PinObject(UObject::StaticClass())),
        });
        FK2Val Idx = Ev.Var(TEXT("PreloadQueueIdx"));
        Ev.If(Idx < Ev.ArrLen(Ev.Var(TEXT("PreloadQueuePaths"))), [&] {
            Ev.TryCast(Ev.Param(TEXT("Loaded")), UTexture2D::StaticClass(), [&](const FK2Val& Tex) {
                Ev.MapAdd(Ev.Var(TEXT("AtlasTexCache")), Ev.ArrGet(Ev.Var(TEXT("PreloadQueuePaths")), Idx), Tex);
            });
            Ev.Set(TEXT("PreloadQueueIdx"), Idx + 1);
            K2Ops::SetSelfTimer(Ev, TEXT("PreloadNextFemmeAtlas"), Ev.Float(0.15f), false);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("PreloadNextFemmeAtlas"), Diag);
        FK2Val Idx = Ev.Var(TEXT("PreloadQueueIdx"));
        Ev.If(Idx < Ev.ArrLen(Ev.Var(TEXT("PreloadQueuePaths"))), [&] {
            Ev.AsyncLoadAsset(Ev.ArrGet(Ev.Var(TEXT("PreloadQueuePaths")), Idx), TEXT("HandleFemmeAtlasPreloaded"));
        });
        Ev.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.Set(TEXT("BillboardMID"), K2Ops::CreateDynamicMaterial(E, E.Var(TEXT("BillboardMesh")), SubUVMat));
        K2Ops::SetMIDScalar(E, E.Var(TEXT("BillboardMID")), TEXT("Brightness"),
            K2Ops::ClampFloat(E, E.Var(TEXT("Brightness")), E.Float(0.0f), E.Float(1.20f)));
        K2Ops::SetMIDScalar(E, E.Var(TEXT("BillboardMID")), TEXT("ContrastGamma"), E.Float(1.0f));

        E.BindDelegate(E.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("OnAudioSingleEnvelopeValue"), TEXT("HandleVoiceEnvelope"));
        E.BindDelegate(E.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("OnAudioFinished"),            TEXT("HandleVoiceFinished"));

        E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("SetAbsolute"), {
            FK2Arg::Named(TEXT("bNewAbsoluteLocation"), E.Bool(true)),
            FK2Arg::Named(TEXT("bNewAbsoluteRotation"), E.Bool(true)),
            FK2Arg::Named(TEXT("bNewAbsoluteScale"),    E.Bool(true)),
        });
        E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(E, 2312.6f, -670.0f, -560.5f)),
            FK2Arg::Named(TEXT("bSweep"),    E.Bool(false)),
            FK2Arg::Named(TEXT("bTeleport"), E.Bool(true)),
        });

        E.Set(TEXT("VfxOverlayMID"), K2Ops::CreateDynamicMaterial(E, E.Var(TEXT("VfxOverlayPlane")), SubUVMat));
        K2Ops::SetMIDScalar(E, E.Var(TEXT("VfxOverlayMID")), TEXT("Brightness"),  E.Float(0.95f));
        K2Ops::SetMIDScalar(E, E.Var(TEXT("VfxOverlayMID")), TEXT("MouthEnable"), E.Float(0.0f));

        E.SelfCall(TEXT("OnRep_bCombatMode"));
        // Stream heavy backroom/idle SubUV atlases asynchronously on IO thread to eliminate 1s transition hitches
        E.ArrClear(E.Var(TEXT("PreloadQueuePaths")));
        for (const TCHAR* P : {
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_STANDBY_A_TYPEA_01.T_DGR_SubUV_T_FAM_STANDBY_A_TYPEA_01"),
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_STANDBY_A_TYPEB.T_DGR_SubUV_T_FAM_STANDBY_A_TYPEB"),
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_PUKE_A_04_P0.T_DGR_SubUV_T_FAM_PUKE_A_04_P0"),
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_PUKE_A_04_P1.T_DGR_SubUV_T_FAM_PUKE_A_04_P1"),
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_PUKE_A_06_P0.T_DGR_SubUV_T_FAM_PUKE_A_06_P0"),
            TEXT("/Game/DGR_Mod/Media/SubUV/FamMP4/T_DGR_SubUV_T_FAM_PUKE_A_06_P1.T_DGR_SubUV_T_FAM_PUKE_A_06_P1"),
        }) {
            E.ArrAdd(E.Var(TEXT("PreloadQueuePaths")), E.Str(P));
        }
        E.Set(TEXT("PreloadQueueIdx"), 0);
        K2Ops::SetSelfTimer(E, TEXT("PreloadNextFemmeAtlas"), E.Float(0.5f), false);
        E.Print(E.Str(TEXT("[DGR_MOD] BP_DGR_FemmeBillboard initialized")), false);
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt = E.Param(TEXT("DeltaSeconds"));
        E.SelfCall(TEXT("TickBillboardYaw"));
        E.SelfCall(TEXT("TickSubUVAnimation"),   { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });
        E.SelfCall(TEXT("TickLipsyncMouth"));
        E.SelfCall(TEXT("TickVfxOverlay"),       { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });
        E.SelfCall(TEXT("TickBackroomMovement"), { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });
        // Original DGR Idle_C_01 (L4 >= 36 alcohol) glides horizontally along the bar counter (CurveVector_FamAnim_Idle_C_01)
        FK2Val WantSway = E.BoolAnd(E.Var(TEXT("bCombatMode")),
            E.BoolAnd(E.Var(TEXT("BackroomState")) == 0,
                E.BoolAnd(!E.Var(TEXT("bDefeatSequenceActive")),
                    E.Var(TEXT("CurrentClipRowName")) == E.Name(TEXT("DA_FamAnim_Idle_C_01")))));
        E.IfElse(WantSway, [&] {
            E.Set(TEXT("bBarSwayActive"), true);
            E.Set(TEXT("BarSwayElapsed"), E.Var(TEXT("BarSwayElapsed")) + Dt);
            // Constant-speed linear ping-pong along the bar counter + horizontal flip on direction reversal
            FK2Val PhaseT = E.Var(TEXT("BarSwayElapsed")) * 0.45f;
            FK2Val Cyc2   = PhaseT - (K2Ops::IntToFloat(E, K2Ops::FloorFloat(E, PhaseT / 2.0f)) * 2.0f);
            FK2Val GoingR = Cyc2 <= 1.0f;
            FK2Val Frac01 = K2Ops::SelectFloat(E, GoingR, Cyc2, E.Float(2.0f) - Cyc2);
            FK2Val OffX   = ((Frac01 * 2.0f) - 1.0f) * 52.0f;
            FK2Val FlipX  = K2Ops::SelectFloat(E, GoingR, E.Float(-2.24f), E.Float(2.24f));
            K2Ops::SetComponentRelScale(E, E.Var(TEXT("BillboardMesh")), K2Ops::MakeVector(E, FlipX, E.Float(1.26f), E.Float(1.0f)));
            E.Call(AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(E, E.Float(CounterHomeX) + OffX, E.Float(CounterHomeY), E.Float(CounterHomeZ))),
                FK2Arg::Named(TEXT("bSweep"),      E.Bool(false)),
                FK2Arg::Named(TEXT("bTeleport"),   E.Bool(true)),
            });
        }, [&] {
            E.If(E.Var(TEXT("bBarSwayActive")), [&] {
                E.Set(TEXT("bBarSwayActive"), false);
                E.Set(TEXT("BarSwayElapsed"), 0.0f);
                E.If(E.BoolOr(E.Var(TEXT("bCombatMode")), E.BoolAnd(E.Var(TEXT("bJukeboxDanceMode")), E.Var(TEXT("BackroomState")) == 0)), [&] {
                    K2Ops::SetComponentRelScale(E, E.Var(TEXT("BillboardMesh")), K2Ops::MakeVector(E, 2.24f, 1.26f, 1.0f));
                });
                E.If(E.Var(TEXT("BackroomState")) == 0, [&] {
                    E.Call(AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
                        FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(E, CounterHomeX, CounterHomeY, CounterHomeZ)),
                        FK2Arg::Named(TEXT("bSweep"),      E.Bool(false)),
                        FK2Arg::Named(TEXT("bTeleport"),   E.Bool(true)),
                    });
                });
            });
        });
        E.End();
    }
    {
        // Exact Codex 154cm Y-contact alignment during 3P ChainBreak CountertopKiss (CounterHomeY -775.4 -> -757.0 = 154.0cm from stool -603.0)
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_SetKissContactOffset"), Diag,
            { FK2ParamSpec::In(TEXT("bActive"), FK2Emitter::PinBool()) },
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        Ev.If(Ev.Var(TEXT("BackroomState")) == 0, [&] {
            FK2Val TargetY = K2Ops::SelectFloat(Ev, Ev.Param(TEXT("bActive")), Ev.Float(-757.0f), Ev.Float(CounterHomeY));
            SetActorLocTeleport(Ev, K2Ops::MakeVector(Ev, Ev.Float(CounterHomeX), TargetY, Ev.Float(CounterHomeZ)));
        });
        Ev.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveEndPlay"), Diag);
        E.SelfCall(TEXT("StopPukeSparks"));
        E.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
