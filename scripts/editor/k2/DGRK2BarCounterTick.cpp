#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Components/SceneComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {

bool BuildBarCounterTick(UBlueprint* BP, UClass* BadgeWCls, FK2Diag& Diag) {
    FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
    FK2Val Dt = E.Param(TEXT("DeltaSeconds"));

    auto LerpFloat = [&](float A, const FK2Val& B, const FK2Val& Alpha) {
        return E.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
            FK2Arg::Named(TEXT("A"),     E.Float(A)),
            FK2Arg::Named(TEXT("B"),     B),
            FK2Arg::Named(TEXT("Alpha"), Alpha),
        });
    };
    auto Clamp01 = [&](const FK2Val& V) {
        return K2Ops::ClampFloat(E, V, E.Float(0.0f), E.Float(1.0f));
    };

    // 1. FlipAlpha (0 <-> 1) & LidPivot Roll (0..180)
    FK2Val TargetFlip = K2Ops::SelectFloat(E, E.Var(TEXT("bIsSideB")), E.Float(1.0f), E.Float(0.0f));
    E.Set(TEXT("FlipAlpha"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
        FK2Arg::Named(TEXT("Current"),     E.Var(TEXT("FlipAlpha"))),
        FK2Arg::Named(TEXT("Target"),      TargetFlip),
        FK2Arg::Named(TEXT("DeltaTime"),   Dt),
        FK2Arg::Named(TEXT("InterpSpeed"), E.Float(1.8f)),
    }));

    FK2Val FlipA = E.Var(TEXT("FlipAlpha"));
    K2Ops::SetComponentRelRot(E, E.Var(TEXT("LidPivot")), K2Ops::MakeRotator(E, E.Float(0.0f), E.Float(0.0f), FlipA * 180.0f));

    // 2. 2-stage Left/Right screen deployment (lift Z 34->86.7, slide X +-112->+-69, Y 0->+12, Yaw +-90->+-148, Scale 1.0->1.08)
    FK2Val LiftA  = Clamp01(FlipA * 2.0f);
    FK2Val SlideA = Clamp01((FlipA - 0.5f) * 2.0f);
    FK2Val ScrZ   = LerpFloat(34.0f, E.Float(86.7f), LiftA);
    FK2Val ScrY   = LerpFloat(0.0f,  E.Float(12.0f), SlideA);

    E.CallOn(E.Var(TEXT("LeftScreenPivot")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
        FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(E, LerpFloat(112.0f, E.Float(69.0f), SlideA), ScrY, ScrZ)),
        FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(E, E.Float(0.0f), LerpFloat(90.0f, E.Float(148.0f), SlideA), E.Float(0.0f))),
    });
    E.CallOn(E.Var(TEXT("RightScreenPivot")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
        FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(E, LerpFloat(-112.0f, E.Float(-69.0f), SlideA), ScrY, ScrZ)),
        FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(E, E.Float(0.0f), LerpFloat(-90.0f, E.Float(-148.0f), SlideA), E.Float(0.0f))),
    });

    FK2Val ScrScaleF = LerpFloat(1.0f, E.Float(1.08f), SlideA);
    FK2Val ScrScaleV = K2Ops::MakeVector(E, ScrScaleF, ScrScaleF, ScrScaleF);
    K2Ops::SetComponentRelScale(E, E.Var(TEXT("LeftScreenPivot")),  ScrScaleV);
    K2Ops::SetComponentRelScale(E, E.Var(TEXT("RightScreenPivot")), ScrScaleV);

    // 3. Advance RefillElapsed (0..2.0) & decrement ShuffleTimer (1.05..0.0)
    E.Set(TEXT("RefillElapsed"), K2Ops::FMin(E, E.Var(TEXT("RefillElapsed")) + Dt, E.Float(2.0f)));
    E.Set(TEXT("ShuffleTimer"),  K2Ops::FMax(E, E.Var(TEXT("ShuffleTimer")) - Dt,  E.Float(0.0f)));

    FK2Val AppearScale = Clamp01(E.Var(TEXT("RefillElapsed")) / 0.28f);
    FK2Val FillTarget  = Clamp01((E.Var(TEXT("RefillElapsed")) - 0.22f) / 0.68f);
    FK2Val IsShuf      = E.Var(TEXT("ShuffleTimer")) > 0.0f;
    FK2Val ShufT       = E.Float(1.0f) - (E.Var(TEXT("ShuffleTimer")) / 1.05f);
    FK2Val ShufEnv     = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { ShufT * 3.14159265f });
    FK2Val ShufSeed    = K2Ops::IntToFloat(E, E.Var(TEXT("ShuffleSeqCount"))) * 1.73f;
    FK2Val NowSec      = E.Local(TEXT("L_NowSec"), E.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")));

    // 4. Animate 3 candelabra eyes (lids part when Side B && RepFamRuleGauge >= i+1)
    for (int32 i = 0; i < 3; ++i) {
        const FName EAN(*FString::Printf(TEXT("EyeOpenAlpha%d"), i));
        const FName UPN(*FString::Printf(TEXT("EyeUpperLid%d"),  i));
        const FName LWN(*FString::Printf(TEXT("EyeLowerLid%d"),  i));
        FK2Val EyeWant = E.BoolAnd(E.Var(TEXT("bIsSideB")), E.Var(TEXT("RepFamRuleGauge")) >= (i + 1));
        E.Set(EAN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(EAN)),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, EyeWant, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), E.Float(6.0f)),
        }));
        K2Ops::SetComponentRelRot(E, E.Var(UPN), K2Ops::MakeRotator(E, E.Float(0.0f), E.Float(0.0f), E.Var(EAN) * 72.0f));
        K2Ops::SetComponentRelRot(E, E.Var(LWN), K2Ops::MakeRotator(E, E.Float(0.0f), E.Float(0.0f), E.Var(EAN) * -46.0f));
    }

    // 5. Animate 3 shot glasses + DGR-style floating/bobbing/hovering GlassBadges
    const float TickShotXs[3] = { 24.0f, 0.0f, -24.0f };
    for (int32 i = 0; i < 3; ++i) {
        const FName GN(*FString::Printf(TEXT("ShotGlass%d"),       i));
        const FName LN(*FString::Printf(TEXT("ShotLiquid%d"),      i));
        const FName RN(*FString::Printf(TEXT("ShotRing%d"),        i));
        const FName BN(*FString::Printf(TEXT("GlassBroken%d"),     i));
        const FName TN(*FString::Printf(TEXT("GlassTaken%d"),      i));
        const FName AN(*FString::Printf(TEXT("HoverLiftAlpha%d"),  i));
        const FName SN(*FString::Printf(TEXT("GlassScaleAlpha%d"), i));
        const FName FN(*FString::Printf(TEXT("GlassFillAlpha%d"),  i));
        const FName BdgN(*FString::Printf(TEXT("GlassBadge%d"),    i));
        const FName WdgN(*FString::Printf(TEXT("bWantBadgeVis%d"), i));

        FK2Val Alive    = E.BoolAnd(E.Var(TEXT("bIsSideB")), E.BoolAnd(!E.Var(BN), !E.Var(TN)));
        FK2Val OrHS     = E.BoolOr(E.Var(TEXT("RepHoveredGlassIdx")) == i, E.Var(TEXT("RepSelectedGlass0")) == i);
        FK2Val WantLift = E.BoolAnd(Alive, E.BoolAnd(OrHS, !IsShuf));

        E.Set(AN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(AN)),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, WantLift, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), E.Float(12.0f)),
        }));
        E.Set(SN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(SN)),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, Alive, AppearScale, E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), E.Float(11.0f)),
        }));
        E.Set(FN, FillTarget);

        // Chaos shuffle figure-8 offsets
        FK2Val PhX = (ShufT * 29.0f) + (float(i) * 2.0944f) + ShufSeed;
        FK2Val PhY = (ShufT * 23.0f) + (float(i) * 2.0944f) + (ShufSeed * 1.41f);
        FK2Val PhM = (ShufT * 11.7f) + (float(i) * 1.3f)    + (ShufSeed * 0.7f);
        FK2Val PhZ = (ShufT * 19.0f) + (float(i) * 1.57f);

        FK2Val SinX = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { PhX });
        FK2Val CosY = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Cos"), { PhY });
        FK2Val CosM = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Cos"), { PhM });
        FK2Val AbsZ = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { PhZ }) });

        FK2Val ShufX = LerpFloat(TickShotXs[i], (SinX * 26.0f) * ((CosM * 0.55f) + 0.45f), ShufEnv);
        FK2Val ShufY = (CosY * 9.5f) * ShufEnv;
        FK2Val ShufZ = ((AbsZ * 2.8f) * ShufEnv) + 1.2f;
        FK2Val NormZ = (E.Var(AN) * 7.5f) + ((E.Float(1.0f) - E.Var(SN)) * 4.0f) + 1.2f;

        K2Ops::SetComponentRelLoc(E, E.Var(GN), K2Ops::MakeVector(E,
            K2Ops::SelectFloat(E, IsShuf, ShufX, E.Float(TickShotXs[i])),
            K2Ops::SelectFloat(E, IsShuf, ShufY, E.Float(0.0f)),
            K2Ops::SelectFloat(E, IsShuf, ShufZ, NormZ)));
        K2Ops::SetComponentRelScale(E, E.Var(GN), K2Ops::MakeVector(E, E.Var(SN), E.Var(SN), E.Var(SN)));
        FK2Val GlassVisOk = E.Var(SN) > 0.03f;
        K2Ops::SetComponentVisibility(E, E.Var(GN), GlassVisOk, false);

        // Rising liquid cylinder
        FK2Val Fl = E.Var(FN);
        K2Ops::SetComponentVisibility(E, E.Var(LN), E.BoolAnd(GlassVisOk, Fl > 0.02f));
        K2Ops::SetComponentRelLoc(E, E.Var(LN), K2Ops::MakeVector(E, E.Float(0.0f), E.Float(0.0f), (Fl * 2.60f) + 1.65f));
        FK2Val LqXY = (Fl * 0.005f) + 0.040f;
        K2Ops::SetComponentRelScale(E, E.Var(LN), K2Ops::MakeVector(E, LqXY, LqXY, Fl * 0.052f));

        K2Ops::SetComponentVisibility(E, E.Var(RN), WantLift);
        FK2Val AnimReady = E.BoolAnd(!IsShuf, E.Var(TEXT("RefillElapsed")) >= 0.32f);
        FK2Val ShowBadge = E.BoolAnd(Alive, E.BoolAnd(E.Var(WdgN), AnimReady));
        K2Ops::SetComponentVisibility(E, E.Var(BdgN), ShowBadge);

        // Original DGR gentle 1.95s bob + hover lift/scale/tilt + focus highlight on visible badges
        E.If(ShowBadge, [&] {
            FK2Val BobPh = (NowSec * 3.22f) + (float(i) * 1.45f);
            FK2Val BobZ  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { BobPh }) * 1.55f;
            FK2Val Tilt  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Cos"), { BobPh }) * 2.6f;
            FK2Val BdgZ  = E.Float(27.5f) + BobZ + (E.Var(AN) * 4.5f);
            FK2Val BdgS  = E.Float(0.115f) * (E.Float(1.0f) + (E.Var(AN) * 0.14f));
            K2Ops::SetComponentRelLoc(E, E.Var(BdgN), K2Ops::MakeVector(E, E.Float(TickShotXs[i]), E.Float(0.0f), BdgZ));
            K2Ops::SetComponentRelRot(E, E.Var(BdgN), K2Ops::MakeRotator(E, E.Float(0.0f), E.Float(-90.0f), Tilt));
            K2Ops::SetComponentRelScale(E, E.Var(BdgN), K2Ops::MakeVector(E, E.Float(1.0f), BdgS, BdgS));
            FK2Val BUO = E.CallOn(E.Var(BdgN), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
            E.TryCast(BUO, BadgeWCls, [&](const FK2Val& BW) {
                FK2Val WasFoc = E.ExtGet(BW, BadgeWCls, TEXT("bIsFocused"));
                E.If(WantLift != WasFoc, [&] {
                    E.CallOn(BW, BadgeWCls, TEXT("SetBadgeFocus"), { FK2Arg::Named(TEXT("bFocused"), WantLift) });
                    E.CallOn(E.Var(BdgN), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
                });
            });
        });
    }

    // 6. Animate stepped 3D screen intoxication gain + world floating beer emblems + 3D card flight
    E.SelfCall(TEXT("TickIntoxGainAnim"),    { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });
    E.SelfCall(TEXT("TickWorldCardGainAnim"), { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });

    // 7. Animate Restraint Stool (active round only) & Flower Chains (locked while seated)
    E.SelfCall(TEXT("TickChairAndChains"), { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });

    E.End();
    return !Diag.HasErrors();
}

} // namespace DGRK2
