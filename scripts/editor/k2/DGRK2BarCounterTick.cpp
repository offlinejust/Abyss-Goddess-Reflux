#include "DGRK2BarCounter.h"
#include "K2Builder.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {

bool BuildBarCounterTick(UBlueprint* BP, FK2Diag& Diag) {
    FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
    FK2Val Dt = E.Param(TEXT("DeltaSeconds"));

    auto SelFlt = [&](const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
        });
    };
    auto LerpF = [&](float A, const FK2Val& B, const FK2Val& Alpha) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
            FK2Arg::Named(TEXT("A"), E.Float(A)), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("Alpha"), Alpha),
        });
    };
    auto Clamp01 = [&](const FK2Val& V) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), {
            FK2Arg::Named(TEXT("Value"), V), FK2Arg::Named(TEXT("Min"), E.Float(0.0f)), FK2Arg::Named(TEXT("Max"), E.Float(1.0f)),
        });
    };
    auto MkVec = [&](const FK2Val& X, const FK2Val& Y, const FK2Val& Z) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { X, Y, Z });
    };
    auto MkRot = [&](const FK2Val& Roll, const FK2Val& Pitch, const FK2Val& Yaw) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), {
            FK2Arg::Named(TEXT("Roll"), Roll), FK2Arg::Named(TEXT("Pitch"), Pitch), FK2Arg::Named(TEXT("Yaw"), Yaw),
        });
    };

    // 1. FlipAlpha (0 <-> 1) & LidPivot Roll (0..180)
    FK2Val TgtFlip = SelFlt(E.Var(TEXT("bIsSideB")), E.Float(1.0f), E.Float(0.0f));
    FK2Val NewFlip = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
        FK2Arg::Named(TEXT("Current"), E.Var(TEXT("FlipAlpha"))), FK2Arg::Named(TEXT("Target"), TgtFlip),
        FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(1.8f)),
    });
    E.Set(TEXT("FlipAlpha"), NewFlip);

    FK2Val FlipA = E.Var(TEXT("FlipAlpha"));
    E.CallOn(E.Var(TEXT("LidPivot")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
        FK2Arg::Named(TEXT("NewRotation"), MkRot(FlipA * E.Float(180.0f), E.Float(0.0f), E.Float(0.0f))),
    });

    // 2. 2-stage Left/Right screen deployment (lift Z 34->86.7, slide X +-112->+-72, Y 0->-6, Yaw +-90->+-152, Scale 1.0->1.22)
    FK2Val LiftA  = Clamp01(FlipA * E.Float(2.0f));
    FK2Val SlideA = Clamp01((FlipA - E.Float(0.5f)) * E.Float(2.0f));
    FK2Val ScrZ   = LerpF(34.0f, E.Float(86.7f), LiftA);
    FK2Val ScrY   = LerpF(0.0f,  E.Float(-6.0f), SlideA);

    E.CallOn(E.Var(TEXT("LeftScreenPivot")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
        FK2Arg::Named(TEXT("NewLocation"), MkVec(LerpF(112.0f, E.Float(72.0f), SlideA), ScrY, ScrZ)),
        FK2Arg::Named(TEXT("NewRotation"), MkRot(E.Float(0.0f), E.Float(0.0f), LerpF(90.0f, E.Float(152.0f), SlideA))),
    });
    E.CallOn(E.Var(TEXT("RightScreenPivot")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
        FK2Arg::Named(TEXT("NewLocation"), MkVec(LerpF(-112.0f, E.Float(-72.0f), SlideA), ScrY, ScrZ)),
        FK2Arg::Named(TEXT("NewRotation"), MkRot(E.Float(0.0f), E.Float(0.0f), LerpF(-90.0f, E.Float(-152.0f), SlideA))),
    });

    FK2Val ScrSclF = LerpF(1.0f, E.Float(1.22f), SlideA);
    FK2Val ScrSclV = MkVec(ScrSclF, ScrSclF, ScrSclF);
    E.CallOn(E.Var(TEXT("LeftScreenPivot")),  USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), ScrSclV) });
    E.CallOn(E.Var(TEXT("RightScreenPivot")), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), { FK2Arg::Named(TEXT("NewScale3D"), ScrSclV) });

    // 3. Advance RefillElapsed (0..2.0) & decrement ShuffleTimer (1.05..0.0)
    E.Set(TEXT("RefillElapsed"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("FMin"), { E.Var(TEXT("RefillElapsed")) + Dt, E.Float(2.0f) }));
    E.Set(TEXT("ShuffleTimer"),  E.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { E.Var(TEXT("ShuffleTimer")) - Dt, E.Float(0.0f) }));

    FK2Val AppearScale = Clamp01(E.Var(TEXT("RefillElapsed")) / E.Float(0.28f));
    FK2Val FillTarget  = Clamp01((E.Var(TEXT("RefillElapsed")) - E.Float(0.22f)) / E.Float(0.68f));
    FK2Val IsShuf      = E.Var(TEXT("ShuffleTimer")) > E.Float(0.0f);
    FK2Val ShufT       = E.Float(1.0f) - (E.Var(TEXT("ShuffleTimer")) / E.Float(1.05f));
    FK2Val ShufEnv     = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { ShufT * E.Float(3.14159265f) });
    FK2Val ShufSeed    = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("ShuffleSeqCount")) }) * E.Float(1.73f);

    // 4. Animate 3 candelabra eyes (lids part when Side B && RepFamRuleGauge >= i+1)
    for (int32 i = 0; i < 3; ++i) {
        const FName EAN(*FString::Printf(TEXT("EyeOpenAlpha%d"), i));
        const FName UPN(*FString::Printf(TEXT("EyeUpperLid%d"), i));
        const FName LWN(*FString::Printf(TEXT("EyeLowerLid%d"), i));
        FK2Val EyeWant = E.BoolAnd(E.Var(TEXT("bIsSideB")), E.Var(TEXT("RepFamRuleGauge")) >= E.Int(i + 1));
        FK2Val NewEA = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"), E.Var(EAN)), FK2Arg::Named(TEXT("Target"), SelFlt(EyeWant, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(6.0f)),
        });
        E.Set(EAN, NewEA);
        E.CallOn(E.Var(UPN), USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
            FK2Arg::Named(TEXT("NewRotation"), MkRot(E.Var(EAN) * E.Float(72.0f), E.Float(0.0f), E.Float(0.0f))),
        });
        E.CallOn(E.Var(LWN), USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
            FK2Arg::Named(TEXT("NewRotation"), MkRot(E.Var(EAN) * E.Float(-46.0f), E.Float(0.0f), E.Float(0.0f))),
        });
    }

    // 5. Animate 3 shot glasses: chaos shuffle + vanish/appear + rising liquid + hover lift/ring + badge sync
    const float TickShotXs[3] = { 24.0f, 0.0f, -24.0f };
    for (int32 i = 0; i < 3; ++i) {
        const FName GN(*FString::Printf(TEXT("ShotGlass%d"), i));
        const FName LN(*FString::Printf(TEXT("ShotLiquid%d"), i));
        const FName RN(*FString::Printf(TEXT("ShotRing%d"), i));
        const FName BN(*FString::Printf(TEXT("GlassBroken%d"), i));
        const FName TN(*FString::Printf(TEXT("GlassTaken%d"), i));
        const FName AN(*FString::Printf(TEXT("HoverLiftAlpha%d"), i));
        const FName SN(*FString::Printf(TEXT("GlassScaleAlpha%d"), i));
        const FName FN(*FString::Printf(TEXT("GlassFillAlpha%d"), i));
        const FName BdgN(*FString::Printf(TEXT("GlassBadge%d"), i));
        const FName WdgN(*FString::Printf(TEXT("bWantBadgeVis%d"), i));

        FK2Val Alive = E.BoolAnd(E.Var(TEXT("bIsSideB")), E.BoolAnd(!E.Var(BN), !E.Var(TN)));
        FK2Val OrHS  = E.BoolOr(E.Var(TEXT("RepHoveredGlassIdx")) == E.Int(i), E.Var(TEXT("RepSelectedGlass0")) == E.Int(i));
        FK2Val WantLift = E.BoolAnd(Alive, E.BoolAnd(OrHS, !IsShuf));

        E.Set(AN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"), E.Var(AN)), FK2Arg::Named(TEXT("Target"), SelFlt(WantLift, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(12.0f)),
        }));
        E.Set(SN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"), E.Var(SN)), FK2Arg::Named(TEXT("Target"), SelFlt(Alive, AppearScale, E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"), Dt), FK2Arg::Named(TEXT("InterpSpeed"), E.Float(11.0f)),
        }));
        E.Set(FN, FillTarget);

        // Chaos shuffle figure-8 offsets
        FK2Val PhX = ShufT * E.Float(29.0f) + E.Float(float(i) * 2.0944f) + ShufSeed;
        FK2Val PhY = ShufT * E.Float(23.0f) + E.Float(float(i) * 2.0944f) + ShufSeed * E.Float(1.41f);
        FK2Val PhM = ShufT * E.Float(11.7f) + E.Float(float(i) * 1.3f) + ShufSeed * E.Float(0.7f);
        FK2Val PhZ = ShufT * E.Float(19.0f) + E.Float(float(i) * 1.57f);

        FK2Val SinX = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { PhX });
        FK2Val CosY = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Cos"), { PhY });
        FK2Val CosM = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Cos"), { PhM });
        FK2Val AbsZ = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { PhZ }) });

        FK2Val ShufXRaw = E.Float(26.0f) * SinX * (E.Float(0.45f) + E.Float(0.55f) * CosM);
        FK2Val ShufX    = LerpF(TickShotXs[i], ShufXRaw, ShufEnv);
        FK2Val ShufY    = E.Float(9.5f) * CosY * ShufEnv;
        FK2Val ShufZ    = E.Float(1.2f) + E.Float(2.8f) * AbsZ * ShufEnv;
        FK2Val NormZ    = E.Float(1.2f) + E.Var(AN) * E.Float(7.5f) + (E.Float(1.0f) - E.Var(SN)) * E.Float(4.0f);

        E.CallOn(E.Var(GN), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), MkVec(SelFlt(IsShuf, ShufX, E.Float(TickShotXs[i])), SelFlt(IsShuf, ShufY, E.Float(0.0f)), SelFlt(IsShuf, ShufZ, NormZ))),
        });
        E.CallOn(E.Var(GN), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
            FK2Arg::Named(TEXT("NewScale3D"), MkVec(E.Var(SN), E.Var(SN), E.Var(SN))),
        });
        FK2Val GVisOk = E.Var(SN) > E.Float(0.03f);
        E.CallOn(E.Var(GN), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), GVisOk), FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(false)),
        });

        // Rising liquid cylinder
        FK2Val Fl = E.Var(FN);
        E.CallOn(E.Var(LN), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), E.BoolAnd(GVisOk, Fl > E.Float(0.02f))),
        });
        E.CallOn(E.Var(LN), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), MkVec(E.Float(0.0f), E.Float(0.0f), E.Float(1.65f) + Fl * E.Float(2.60f))),
        });
        FK2Val LqXY = E.Float(0.040f) + Fl * E.Float(0.005f);
        E.CallOn(E.Var(LN), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
            FK2Arg::Named(TEXT("NewScale3D"), MkVec(LqXY, LqXY, Fl * E.Float(0.052f))),
        });

        E.CallOn(E.Var(RN), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), WantLift),
        });
        FK2Val AnimReady = E.BoolAnd(!IsShuf, E.Var(TEXT("RefillElapsed")) >= E.Float(0.32f));
        E.CallOn(E.Var(BdgN), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), E.BoolAnd(E.Var(TEXT("bIsSideB")), E.BoolAnd(E.Var(WdgN), AnimReady))),
        });
    }

    E.End();
    return !Diag.HasErrors();
}

} // namespace DGRK2
