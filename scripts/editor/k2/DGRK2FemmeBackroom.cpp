#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

static constexpr float CounterHomeX = 2312.6f, CounterHomeY = -775.4f, CounterHomeZ = -693.0f;
static constexpr float WaypointX    = 2260.0f, WaypointY    = -820.0f, WaypointZ    = -693.0f;
static constexpr float BackroomX    = 2040.0f, BackroomY    = -860.0f, BackroomZ    = -693.0f;

FK2Val MkVec3(FK2Builder& F, float X, float Y, float Z) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(X), F.Float(Y), F.Float(Z) });
}

void SetActorLocTeleport(FK2Builder& F, const FK2Val& Loc) {
    F.Call(AActor::StaticClass(), TEXT("K2_SetActorLocation"), {
        FK2Arg::Named(TEXT("NewLocation"), Loc),
        FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
        FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
    });
}

FK2Val ComputeBeatSyncedFrameTime(FK2Builder& F, const FK2Val& NormalElapsed) {
    FK2Val Now   = F.Call(UGameplayStatics::StaticClass(), TEXT("GetAudioTimeSeconds"));
    FK2Val Age   = Now - F.Var(TEXT("MusicClockStamp"));
    FK2Val Fresh = F.BoolAnd(Age >= F.Float(0.0f), Age < F.Float(0.25f));
    FK2Val Valid = F.BoolAnd(F.BoolAnd(F.Var(TEXT("bCurrentLooping")), Fresh), F.Var(TEXT("MusicClockBpm")) > F.Float(0.0f));
    FK2Val SafeS = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), {
        (F.Var(TEXT("MusicClockSeconds")) + Age) - F.Var(TEXT("MusicClockOffset")), F.Float(0.0f),
    });
    FK2Val Scaled = SafeS * (F.Var(TEXT("MusicClockBpm")) / F.Float(120.0f));
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), Scaled), FK2Arg::Named(TEXT("B"), NormalElapsed), FK2Arg::Named(TEXT("bPickA"), Valid),
    });
}

FK2Val IsHeldFinalClip(FK2Builder& F) {
    return F.BoolAnd(F.Var(TEXT("bHoldLastFrame")),
                     F.BoolAnd(F.Var(TEXT("QueuedClipRowName")) == F.Name(NAME_None),
                               F.Var(TEXT("QueuedClipRowName2")) == F.Name(NAME_None)));
}

FK2Val CycleBoundary(FK2Builder& F, const FK2Val& Dt) {
    FK2Val Dur = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Var(TEXT("TotalFrames")) })
               / F.Var(TEXT("CurrentFPS"));
    FK2Val NowFl  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { F.Var(TEXT("AnimElapsed")) / Dur });
    FK2Val PrevFl = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { (F.Var(TEXT("AnimElapsed")) - Dt) / Dur });
    return NowFl > PrevFl;
}

FK2Val ReactionMinDurationSatisfied(FK2Builder& F) {
    FK2Val Cur = F.Var(TEXT("CurrentClipRowName"));
    FK2Val IsRes = F.Bool(false);
    for (const TCHAR* Name : {
            TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_B_00"), TEXT("DA_FamAnim_Result_C_00"),
            TEXT("DA_FamAnim_Result_A_01"), TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_C_01"),
            TEXT("DA_FamAnim_Idle_C_02"),   TEXT("DA_FamAnim_Idle_C_07") }) {
        IsRes = F.BoolOr(IsRes, Cur == F.Name(Name));
    }
    return F.BoolOr(!IsRes, F.Var(TEXT("AnimElapsed")) >= F.Float(1.50f));
}

} // namespace

bool BuildFemmeEventsAndBackroom(UBlueprint* BP, UMaterialInterface* SubUVMat, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType NmT   = FK2Emitter::PinName();
    const FEdGraphPinType VecT  = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());
    const uint32 McFlags = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;

    // --- 1. Multicast & Voice Custom Events ---
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayVoiceLine"), Diag, {
            FK2ParamSpec::In(TEXT("InSound"), FK2Emitter::PinObject(USoundWave::StaticClass())),
            FK2ParamSpec::In(TEXT("OptionalClipRow"), NmT),
        }, McFlags);
        E.SelfCall(TEXT("PlayVoiceLine"), {
            FK2Arg::Named(TEXT("InSound"), E.Param(TEXT("InSound"))),
            FK2Arg::Named(TEXT("OptionalClipRow"), E.Param(TEXT("OptionalClipRow"))),
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleVoiceEnvelope"), Diag, {
            FK2ParamSpec::In(TEXT("PlayingSoundWave"), FK2Emitter::PinObject(USoundWave::StaticClass())),
            FK2ParamSpec::In(TEXT("EnvelopeValue"), FltT),
        });
        FK2Val Env = E.Param(TEXT("EnvelopeValue"));
        E.Set(TEXT("LastEnvelopeValue"),     Env);
        E.Set(TEXT("EnvelopeCallbackCount"), E.Var(TEXT("EnvelopeCallbackCount")) + E.Int(1));
        E.Set(TEXT("PeakEnvelopeValue"),     E.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { E.Var(TEXT("PeakEnvelopeValue")), Env }));
        E.IfElse(Env >= E.Float(0.015f), [&] {
            E.Set(TEXT("CurrentMouthState"), E.Int(2));
        }, [&] {
            E.IfElse(Env >= E.Float(0.0015f), [&] { E.Set(TEXT("CurrentMouthState"), E.Int(1)); },
                                              [&] { E.Set(TEXT("CurrentMouthState"), E.Int(0)); });
        });
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginCustomEvent(BP, TEXT("HandleVoiceFinished"), Diag);
        E.Set(TEXT("bIsSpeaking"),       E.Bool(false));
        E.Set(TEXT("CurrentMouthState"), E.Int(0));
        E.Set(TEXT("LastEnvelopeValue"), E.Float(0.0f));
        E.If(!E.Var(TEXT("bCombatMode")), [&] { E.SelfCall(TEXT("ApplyStandingPose")); });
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
        E.Set(TEXT("bHoldLastFrame"),       E.Bool(false));
        E.If(E.BoolAnd(E.Var(TEXT("bCombatMode")), E.Param(TEXT("FirstClip")) != E.Name(NAME_None)), [&] {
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
        E.Set(TEXT("bExitCombatOnClipEnd"), E.Bool(false));
        E.Set(TEXT("bHoldLastFrame"),       E.Param(TEXT("bHoldFinal")));
        E.If(E.BoolAnd(E.Var(TEXT("bCombatMode")), E.Param(TEXT("FirstClip")) != E.Name(NAME_None)), [&] {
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
        E.Set(TEXT("bDefeatSequenceActive"),  E.Bool(true));
        E.Set(TEXT("bCombatMode"),            E.Bool(true));
        E.Set(TEXT("bExitCombatOnClipEnd"),   E.Bool(false));
        E.Set(TEXT("bHoldLastFrame"),         E.Bool(false));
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
        E.Set(TEXT("bDefeatSequenceActive"),  E.Bool(false));
        E.Set(TEXT("DefeatHoldRemaining"),    E.Float(0.0f));
        E.Set(TEXT("PukeHoldRemaining"),      E.Float(0.0f));
        E.Set(TEXT("DefeatHoldClipRow"),      E.Name(NAME_None));
        E.Set(TEXT("bGoBackroomAfterDefeat"), E.Bool(false));
        E.Set(TEXT("bHoldLastFrame"),         E.Bool(false));
        E.End();
    }

    // --- 2. StartNormalDefeatPuke + Backroom Functions ---
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartNormalDefeatPuke"), Diag, {
            FK2ParamSpec::In(TEXT("WonLevel"), IntT), FK2ParamSpec::In(TEXT("WonRound"), IntT),
        });
        FK2Val PukeClip = F.SelfCall(TEXT("ResolveDGRAnimClip"), {
            FK2Arg::Named(TEXT("Category"),   F.Name(TEXT("Puke"))),
            FK2Arg::Named(TEXT("Level"),      F.Param(TEXT("WonLevel"))),
            FK2Arg::Named(TEXT("FamAlcohol"), F.Int(0)),
            FK2Arg::Named(TEXT("Round"),      F.Param(TEXT("WonRound"))),
        });
        F.SelfCall(TEXT("Multicast_StartDefeatSequence"), {
            FK2Arg::Named(TEXT("PukeRow"),          PukeClip),
            FK2Arg::Named(TEXT("DrunkHoldRow"),     F.Name(TEXT("DA_FamAnim_Idle_A_03"))),
            FK2Arg::Named(TEXT("HoldSeconds"),      F.Float(4.5f)),
            FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(false)),
            FK2Arg::Named(TEXT("PukeHoldSec"),      F.Float(2.5f)),
            FK2Arg::Named(TEXT("SparkDelaySec"),    F.Float(0.96f)),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("BackroomState"), Diag);
        FK2Val St = F.Var(TEXT("BackroomState"));
        F.IfElse(St == F.Int(0), [&] {
            SetActorLocTeleport(F, MkVec3(F, CounterHomeX, CounterHomeY, CounterHomeZ));
        }, [&] {
            F.IfElse(St == F.Int(1), [&] {
                F.Set(TEXT("bCombatMode"), F.Bool(true));
            }, [&] {
                F.IfElse(St == F.Int(2), [&] {
                    F.Set(TEXT("BackroomMoveSegment"), F.Int(0));
                    F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                }, [&] {
                    F.IfElse(St == F.Int(3), [&] {
                        SetActorLocTeleport(F, MkVec3(F, BackroomX, BackroomY, BackroomZ));
                        F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                    }, [&] {
                        F.If(St == F.Int(4), [&] {
                            F.Set(TEXT("BackroomMoveSegment"), F.Int(0));
                            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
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
        FK2Val Ge4 = F.Param(TEXT("WonLevel")) >= F.Int(4);
        FK2Val RowStr = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
            FK2Arg::Named(TEXT("A"), F.Str(TEXT("DA_FamAnim_Puke_05"))),
            FK2Arg::Named(TEXT("B"), F.Str(TEXT("DA_FamAnim_Puke_03"))),
            FK2Arg::Named(TEXT("bPickA"), Ge4),
        });
        FK2Val RowNm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { RowStr });
        SetActorLocTeleport(F, MkVec3(F, CounterHomeX, CounterHomeY, CounterHomeZ));
        F.Set(TEXT("PendingPukeClipRow"),      RowNm);
        F.Set(TEXT("BackroomMoveSegment"),     F.Int(0));
        F.Set(TEXT("BackroomState"),           F.Int(1));
        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + F.Int(1));
        FK2Val HoldS = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), { FK2Arg::Named(TEXT("A"), F.Float(1.5f)), FK2Arg::Named(TEXT("B"), F.Float(2.0f)), FK2Arg::Named(TEXT("bPickA"), Ge4) });
        FK2Val SpkS  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), { FK2Arg::Named(TEXT("A"), F.Float(-1.0f)), FK2Arg::Named(TEXT("B"), F.Float(4.5f)), FK2Arg::Named(TEXT("bPickA"), Ge4) });
        F.SelfCall(TEXT("Multicast_StartDefeatSequence"), {
            FK2Arg::Named(TEXT("PukeRow"),          RowNm),
            FK2Arg::Named(TEXT("DrunkHoldRow"),     F.Name(NAME_None)),
            FK2Arg::Named(TEXT("HoldSeconds"),      F.Float(0.0f)),
            FK2Arg::Named(TEXT("bGoBackroomAfter"), F.Bool(true)),
            FK2Arg::Named(TEXT("PukeHoldSec"),      HoldS),
            FK2Arg::Named(TEXT("SparkDelaySec"),    SpkS),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ReturnFromBackroom"), Diag, {
            FK2ParamSpec::In(TEXT("bEnterCombatOnArrival"), BoolT),
        });
        F.IfElse(F.Var(TEXT("BackroomState")) == F.Int(0), [&] {
            F.If(F.Param(TEXT("bEnterCombatOnArrival")), [&] {
                F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
            });
        }, [&] {
            F.Set(TEXT("bPendingCombatAfterReturn"), F.Param(TEXT("bEnterCombatOnArrival")));
            F.Set(TEXT("BackroomMoveSegment"),       F.Int(0));
            F.Set(TEXT("BackroomState"),             F.Int(4));
            F.Set(TEXT("BackroomTransitionCount"),   F.Var(TEXT("BackroomTransitionCount")) + F.Int(1));
            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AdvanceAfterPukeFinished"), Diag);
        F.Set(TEXT("bDefeatSequenceActive"),   F.Bool(false));
        F.Set(TEXT("DefeatHoldRemaining"),     F.Float(0.0f));
        F.Set(TEXT("bGoBackroomAfterDefeat"),  F.Bool(false));
        F.Set(TEXT("BackroomMoveSegment"),     F.Int(0));
        F.Set(TEXT("BackroomState"),           F.Int(2));
        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + F.Int(1));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickBackroomMovement"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        FK2Val IsDep = F.Var(TEXT("BackroomState")) == F.Int(2);
        FK2Val IsRet = F.Var(TEXT("BackroomState")) == F.Int(4);
        F.If(F.BoolOr(IsDep, IsRet), [&] {
            FK2Val FinalDest = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), {
                FK2Arg::Named(TEXT("A"), MkVec3(F, BackroomX, BackroomY, BackroomZ)),
                FK2Arg::Named(TEXT("B"), MkVec3(F, CounterHomeX, CounterHomeY, CounterHomeZ)),
                FK2Arg::Named(TEXT("bPickA"), IsDep),
            });
            FK2Val SegDest = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), {
                FK2Arg::Named(TEXT("A"), MkVec3(F, WaypointX, WaypointY, WaypointZ)),
                FK2Arg::Named(TEXT("B"), FinalDest),
                FK2Arg::Named(TEXT("bPickA"), F.Var(TEXT("BackroomMoveSegment")) == F.Int(0)),
            });
            FK2Val Spd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), F.Float(140.0f)), FK2Arg::Named(TEXT("B"), F.Float(220.0f)), FK2Arg::Named(TEXT("bPickA"), IsDep),
            });
            F.DeclareLocal(TEXT("L_Target"), VecT, &SegDest);
            F.DeclareLocal(TEXT("L_Speed"),  FltT, &Spd);

            FK2Val CurLoc = F.Call(AActor::StaticClass(), TEXT("K2_GetActorLocation"));
            FK2Val Dir    = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetDirectionUnitVector"), {
                FK2Arg::Named(TEXT("From"), CurLoc), FK2Arg::Named(TEXT("To"), F.Var(TEXT("L_Target"))),
            });
            FK2Val TraceEnd = CurLoc + (Dir * F.Float(45.0f));
            FK2Val Ign = F.MakeArray(FK2Emitter::PinObject(AActor::StaticClass()), { F.Self() });
            FK2Val OutHit;
            FK2Val HitOk = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("SphereTraceSingle"), {
                FK2Arg::Named(TEXT("Start"), CurLoc), FK2Arg::Named(TEXT("End"), TraceEnd),
                FK2Arg::Named(TEXT("Radius"), F.Float(22.0f)),
                FK2Arg::Named(TEXT("TraceChannel"), F.Enum(StaticEnum<ETraceTypeQuery>(), ETraceTypeQuery::TraceTypeQuery1)),
                FK2Arg::Named(TEXT("bTraceComplex"), F.Bool(false)),
                FK2Arg::Named(TEXT("ActorsToIgnore"), Ign),
                FK2Arg::Named(TEXT("DrawDebugType"), F.Enum(StaticEnum<EDrawDebugTrace::Type>(), EDrawDebugTrace::None)),
                FK2Arg::Out(OutHit, TEXT("OutHit")),
                FK2Arg::Named(TEXT("bIgnoreSelf"), F.Bool(true)),
            });
            FK2Val HitActor;
            F.Call(UGameplayStatics::StaticClass(), TEXT("BreakHitResult"), {
                FK2Arg::Named(TEXT("Hit"), OutHit), FK2Arg::Out(HitActor, TEXT("HitActor")),
            });
            FK2Val HitCrate = F.Select(HitOk, BoolT, [&]() {
                return F.Select(HitActor.IsValidObj(), BoolT, [&]() {
                    FK2Val HNm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { HitActor });
                    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), {
                        FK2Arg::Named(TEXT("SearchIn"), HNm), FK2Arg::Named(TEXT("Substring"), F.Str(TEXT("SM_Crate_D"))),
                    });
                }, [&]() { return F.Bool(false); });
            }, [&]() { return F.Bool(false); });
            FK2Val UseTgt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), {
                FK2Arg::Named(TEXT("A"), F.Var(TEXT("L_Target")) + MkVec3(F, 0.0f, -28.0f, 0.0f)),
                FK2Arg::Named(TEXT("B"), F.Var(TEXT("L_Target"))),
                FK2Arg::Named(TEXT("bPickA"), HitCrate),
            });
            FK2Val NextPos = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VInterpTo_Constant"), {
                FK2Arg::Named(TEXT("Current"), CurLoc), FK2Arg::Named(TEXT("Target"), UseTgt),
                FK2Arg::Named(TEXT("DeltaTime"), F.Param(TEXT("DeltaSeconds"))), FK2Arg::Named(TEXT("InterpSpeed"), F.Var(TEXT("L_Speed"))),
            });
            F.DeclareLocal(TEXT("L_NextPos"), VecT, &NextPos);
            SetActorLocTeleport(F, F.Var(TEXT("L_NextPos")));

            FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), {
                FK2Arg::Named(TEXT("V1"), F.Var(TEXT("L_NextPos"))), FK2Arg::Named(TEXT("V2"), F.Var(TEXT("L_Target"))),
            });
            F.If(Dist < F.Float(4.0f), [&] {
                F.IfElse(F.Var(TEXT("BackroomMoveSegment")) == F.Int(0), [&] {
                    F.Set(TEXT("BackroomMoveSegment"), F.Int(1));
                }, [&] {
                    F.IfElse(F.Var(TEXT("BackroomState")) == F.Int(2), [&] {
                        F.Set(TEXT("BackroomState"),           F.Int(3));
                        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + F.Int(1));
                    }, [&] {
                        F.Set(TEXT("BackroomState"),           F.Int(0));
                        F.Set(TEXT("BackroomTransitionCount"), F.Var(TEXT("BackroomTransitionCount")) + F.Int(1));
                        F.If(F.Var(TEXT("bPendingCombatAfterReturn")), [&] {
                            F.Set(TEXT("bPendingCombatAfterReturn"), F.Bool(false));
                            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(true)) });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // --- 3. ReceiveBeginPlay ---
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val MID = E.CallOn(E.Var(TEXT("BillboardMesh")), UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
            FK2Arg::Named(TEXT("ElementIndex"), E.Int(0)),
            FK2Arg::Named(TEXT("SourceMaterial"), E.Obj(SubUVMat, UMaterialInterface::StaticClass())),
        });
        E.Set(TEXT("BillboardMID"), MID);
        FK2Val ClpBr = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { E.Var(TEXT("Brightness")), E.Float(0.0f), E.Float(0.95f) });
        E.CallOn(E.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("Brightness")), ClpBr });

        E.BindDelegate(E.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("OnAudioSingleEnvelopeValue"), TEXT("HandleVoiceEnvelope"));
        E.BindDelegate(E.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("OnAudioFinished"),            TEXT("HandleVoiceFinished"));

        E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("SetAbsolute"), {
            FK2Arg::Named(TEXT("bNewAbsoluteLocation"), E.Bool(true)),
            FK2Arg::Named(TEXT("bNewAbsoluteRotation"), E.Bool(true)),
            FK2Arg::Named(TEXT("bNewAbsoluteScale"),    E.Bool(true)),
        });
        E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), MkVec3(E, 2312.6f, -632.0f, -568.0f)),
            FK2Arg::Named(TEXT("bSweep"), E.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), E.Bool(true)),
        });

        FK2Val VMID = E.CallOn(E.Var(TEXT("VfxOverlayPlane")), UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
            FK2Arg::Named(TEXT("ElementIndex"), E.Int(0)),
            FK2Arg::Named(TEXT("SourceMaterial"), E.Obj(SubUVMat, UMaterialInterface::StaticClass())),
        });
        E.Set(TEXT("VfxOverlayMID"), VMID);
        E.CallOn(E.Var(TEXT("VfxOverlayMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("Brightness")),  E.Float(0.95f) });
        E.CallOn(E.Var(TEXT("VfxOverlayMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("MouthEnable")), E.Float(0.0f) });

        E.SelfCall(TEXT("OnRep_bCombatMode"));
        E.Print(E.Str(TEXT("[DGR_MOD] BP_DGR_FemmeBillboard initialized")), false);
        E.End();
    }

    // --- 4. ReceiveTick (Billboard Yaw, SubUV + Beat Sync + Defeat + Blink, Lipsync Mouth, VFX Flipbook, Backroom Walk) ---
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt = E.Param(TEXT("DeltaSeconds"));

        // Branch 0: Billboard Yaw toward local camera
        FK2Val Cam = E.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"), { E.Int(0) });
        E.If(Cam.IsValidObj(), [&] {
            FK2Val CamLoc = E.CallOn(Cam, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"));
            FK2Val Look1  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), {
                FK2Arg::Named(TEXT("Start"), E.Call(AActor::StaticClass(), TEXT("K2_GetActorLocation"))),
                FK2Arg::Named(TEXT("Target"), CamLoc),
            });
            E.Call(AActor::StaticClass(), TEXT("K2_SetActorRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), {
                    FK2Arg::Named(TEXT("Yaw"), Look1.Field(TEXT("Yaw"))),
                })),
            });
            FK2Val PivLoc = E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
            FK2Val Look2  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), {
                FK2Arg::Named(TEXT("Start"), PivLoc), FK2Arg::Named(TEXT("Target"), CamLoc),
            });
            E.CallOn(E.Var(TEXT("VfxWorldPivot")), USceneComponent::StaticClass(), TEXT("K2_SetWorldRotation"), {
                FK2Arg::Named(TEXT("NewRotation"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), {
                    FK2Arg::Named(TEXT("Yaw"), Look2.Field(TEXT("Yaw"))),
                })),
                FK2Arg::Named(TEXT("bSweep"), E.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), E.Bool(true)),
            });
        });

        // Branch 1: SubUV Frame Advance
        E.If(E.Var(TEXT("TotalFrames")) > E.Int(1), [&] {
            E.Set(TEXT("AnimElapsed"), E.Var(TEXT("AnimElapsed")) + Dt);
            FK2Val DoSpark = E.BoolAnd(
                E.BoolAnd(E.Var(TEXT("bDefeatSequenceActive")), !E.Var(TEXT("bPukeSparkSpawned"))),
                E.BoolAnd(E.Var(TEXT("PukeSparkDelay")) >= E.Float(0.0f), E.Var(TEXT("AnimElapsed")) >= E.Var(TEXT("PukeSparkDelay"))));
            E.If(DoSpark, [&] { E.SelfCall(TEXT("SpawnPukeSparks")); });

            FK2Val RawFr   = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { ComputeBeatSyncedFrameTime(E, E.Var(TEXT("AnimElapsed"))) * E.Var(TEXT("CurrentFPS")) });
            FK2Val SafeTot = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { E.Var(TEXT("TotalFrames")), E.Int(1) });
            FK2Val PushMid = E.Bool(true);
            E.DeclareLocal(TEXT("L_PushMID"), BoolT, &PushMid);

            E.IfElse(E.Var(TEXT("bCurrentLooping")), [&] {
                E.Set(TEXT("CurrentFrameIdx"), RawFr % SafeTot);
                FK2Val CycEnd  = CycleBoundary(E, Dt);
                FK2Val FinHeld = IsHeldFinalClip(E);
                FK2Val EndReact = E.BoolAnd(
                    E.BoolAnd(E.BoolAnd(CycEnd, ReactionMinDurationSatisfied(E)), E.Var(TEXT("CurrentClipRowName")) != E.Var(TEXT("CurrentIdleRowName"))),
                    E.BoolAnd(!FinHeld, !E.Var(TEXT("bDefeatSequenceActive"))));
                E.IfElse(EndReact, [&] {
                    E.SelfCall(TEXT("AdvanceCombatClipQueue"));
                    E.Set(TEXT("L_PushMID"), E.Bool(false));
                }, [&] {
                    E.IfElse(E.Var(TEXT("bDefeatSequenceActive")), [&] {
                        E.IfElse(E.Var(TEXT("PukeHoldRemaining")) > E.Float(0.0f), [&] {
                            E.Set(TEXT("PukeHoldRemaining"), E.Var(TEXT("PukeHoldRemaining")) - Dt);
                            E.If(E.Var(TEXT("PukeHoldRemaining")) <= E.Float(0.0f), [&] {
                                E.SelfCall(TEXT("AdvanceCombatClipQueue"));
                                E.Set(TEXT("L_PushMID"), E.Bool(false));
                            });
                        }, [&] {
                            E.Set(TEXT("DefeatHoldRemaining"), E.Var(TEXT("DefeatHoldRemaining")) - Dt);
                            E.If(E.BoolAnd(E.Var(TEXT("DefeatHoldRemaining")) <= E.Float(0.0f), CycEnd), [&] {
                                E.SelfCall(TEXT("FinishDefeatSequence"));
                                E.Set(TEXT("L_PushMID"), E.Bool(false));
                            });
                        });
                    }, [&] {
                        FK2Val CanBlink = E.BoolAnd(E.Var(TEXT("bCombatMode")), E.Var(TEXT("CurrentClipRowName")) == E.Name(TEXT("DA_FamAnim_Idle_A_00")));
                        E.If(CanBlink, [&] {
                            E.Set(TEXT("IdleBlinkTimer"), E.Var(TEXT("IdleBlinkTimer")) + Dt);
                            E.If(E.Var(TEXT("IdleBlinkTimer")) >= E.Float(4.2f), [&] {
                                E.Set(TEXT("IdleBlinkTimer"), E.Float(0.0f));
                                E.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), E.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_MABATAKI"))) });
                                E.Set(TEXT("bCurrentLooping"), E.Bool(false));
                                E.Set(TEXT("L_PushMID"), E.Bool(false));
                            });
                        });
                    });
                });
            }, [&] {
                E.IfElse(RawFr >= SafeTot, [&] {
                    E.IfElse(E.BoolAnd(E.Var(TEXT("bDefeatSequenceActive")), E.Var(TEXT("PukeHoldRemaining")) > E.Float(0.0f)), [&] {
                        E.Set(TEXT("PukeHoldRemaining"), E.Var(TEXT("PukeHoldRemaining")) - Dt);
                        E.Set(TEXT("CurrentFrameIdx"), SafeTot - E.Int(1));
                    }, [&] {
                        E.IfElse(IsHeldFinalClip(E), [&] {
                            E.Set(TEXT("CurrentFrameIdx"), SafeTot - E.Int(1));
                        }, [&] {
                            E.SelfCall(TEXT("AdvanceCombatClipQueue"));
                            E.Set(TEXT("L_PushMID"), E.Bool(false));
                        });
                    });
                }, [&] {
                    E.Set(TEXT("CurrentFrameIdx"), RawFr);
                });
            });

            E.IfAnd({
                [&] { return E.Var(TEXT("L_PushMID")); },
                [&] { return E.Var(TEXT("BillboardMID")).IsValidObj(); },
            }, [&] {
                FK2Val MID = E.Var(TEXT("BillboardMID"));
                E.IfElse(E.Var(TEXT("CurrentFrameIdx")) < E.Var(TEXT("Frames0")), [&] {
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { E.Name(TEXT("SubUVTex")), E.Var(TEXT("CurrentAtlas0")) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("Cols")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("Cols0")) }) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("Rows")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("Rows0")) }) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("FrameIndex")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("CurrentFrameIdx")) }) });
                }, [&] {
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { E.Name(TEXT("SubUVTex")), E.Var(TEXT("CurrentAtlas1")) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("Cols")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("Cols1")) }) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("Rows")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("Rows1")) }) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("FrameIndex")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("CurrentFrameIdx")) - E.Var(TEXT("Frames0")) }) });
                });
            });
        });

        // Branch 2: Lipsync Mouth Overlay
        E.If(E.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = E.Var(TEXT("BillboardMID"));
            FK2Val ShowMouth = E.BoolAnd(
                E.BoolAnd(E.BoolAnd(E.Var(TEXT("bCombatMode")), E.Var(TEXT("bIsSpeaking"))), E.Var(TEXT("bHasMouthData"))),
                E.BoolAnd(E.Var(TEXT("CurrentMouthState")) > E.Int(0), E.Var(TEXT("PukeHoldRemaining")) <= E.Float(0.0f)));
            E.IfElse(ShowMouth, [&] {
                FK2Val SafeMFC = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { E.Var(TEXT("MouthFrameCount")), E.Int(1) });
                FK2Val MIdx = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { E.Var(TEXT("AnimElapsed")) * E.Var(TEXT("MouthFrameRate")) }) % SafeMFC;
                auto ApplyMouth = [&](bool bLarge) {
                    const FName TexV = bLarge ? TEXT("MouthLargeTex")       : TEXT("MouthSmallTex");
                    const FName PUV  = bLarge ? TEXT("LargePosU")           : TEXT("SmallPosU");
                    const FName PVV  = bLarge ? TEXT("LargePosV")           : TEXT("SmallPosV");
                    const FName SUV  = bLarge ? TEXT("LargeSizeU")          : TEXT("SmallSizeU");
                    const FName SVV  = bLarge ? TEXT("LargeSizeV")          : TEXT("SmallSizeV");
                    const FName ArrV = bLarge ? TEXT("LargeOffsetYStrings") : TEXT("SmallOffsetYStrings");
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { E.Name(TEXT("MouthTex")),   E.Var(TexV) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("MouthPosU")),  E.Var(PUV) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("MouthSizeU")), E.Var(SUV) });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { E.Name(TEXT("MouthSizeV")), E.Var(SVV) });
                    E.IfElse(MIdx < E.ArrLen(E.Var(ArrV)), [&] {
                        FK2Val OffF = E.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToFloat"), { E.ArrGet(E.Var(ArrV), MIdx) });
                        E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("MouthPosV")), OffF / E.Var(TEXT("MouthSourceHeight")) });
                    }, [&] {
                        E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("MouthPosV")), E.Var(PVV) });
                    });
                    E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("MouthEnable")), E.Float(1.0f) });
                };
                E.IfElse(E.Var(TEXT("CurrentMouthState")) == E.Int(2), [&] { ApplyMouth(true); }, [&] { ApplyMouth(false); });
            }, [&] {
                E.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), { E.Name(TEXT("MouthEnable")), E.Float(0.0f) });
            });
        });

        // Branch 3: VFX SubUV Flipbook
        E.If(E.Var(TEXT("bVfxPlaying")), [&] {
            E.Set(TEXT("VfxElapsed"), E.Var(TEXT("VfxElapsed")) + Dt);
            FK2Val FlV = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { E.Var(TEXT("VfxElapsed")) * E.Var(TEXT("VfxFPS")) });
            E.IfElse(FlV >= E.Var(TEXT("VfxTotalFrames")), [&] {
                E.Set(TEXT("bVfxPlaying"), E.Bool(false));
                E.CallOn(E.Var(TEXT("VfxOverlayPlane")), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), E.Bool(false)) });
            }, [&] {
                E.If(E.Var(TEXT("VfxOverlayMID")).IsValidObj(), [&] {
                    E.CallOn(E.Var(TEXT("VfxOverlayMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                        E.Name(TEXT("FrameIndex")), E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { FlV }),
                    });
                });
            });
        });

        // Branch 4: Backroom Walk
        E.SelfCall(TEXT("TickBackroomMovement"), { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });
        E.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
