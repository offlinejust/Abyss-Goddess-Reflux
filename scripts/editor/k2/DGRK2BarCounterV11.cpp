#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"

namespace DGRK2 {

bool BuildBarCounterV11IntoxAnim(UBlueprint* BP, UClass* LeftWCls, UClass* RightWCls, UClass* LocClass, FK2Diag& Diag) {
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FltT    = FK2Emitter::PinFloat();
    const FEdGraphPinType VecT    = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());
    const FEdGraphPinType MidT    = FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass());
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);

    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT("")) {
        FK2VarSpec Sp;
        Sp.DefaultValue = Def;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };

    // Stepped intoxication gain state
    AddV(TEXT("IntoxAnimTimer"),            FltT,  TEXT("0.0"));
    AddV(TEXT("IntoxAnimDuration"),         FltT,  TEXT("1.65"));
    AddV(TEXT("bIntoxManualRedrawPaused"),  BoolT, TEXT("false"));
    AddV(TEXT("IntoxAnimSeqCount"),         IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamFrom"),              IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamTo"),                IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamMax"),               IntT,  TEXT("6"));
    AddV(TEXT("IntoxFamStepCur"),           IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamBounce"),            FltT,  TEXT("0.0"));
    AddV(TEXT("IntoxFamDrink0"),            IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamDrink1"),            IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlFrom"),               IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlTo"),                 IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlMax"),                IntT,  TEXT("15"));
    AddV(TEXT("IntoxPlStepCur"),            IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlBounce"),             FltT,  TEXT("0.0"));
    AddV(TEXT("IntoxPlDrink0"),             IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlDrink1"),             IntT,  TEXT("0"));
    AddV(TEXT("IntoxStepPitchIdx"),         IntT,  TEXT("1"));
    AddV(TEXT("IntoxStepSoundCooldown"),    FltT,  TEXT("0.0"));
    AddV(TEXT("IntoxStepSoundCount"),       IntT,  TEXT("0"));
    AddV(TEXT("bIntoxLimitSfxPlayed"),      BoolT, TEXT("false"));

    // Floating world beer emblems above Left/Right monitors
    AddV(TEXT("LeftEmblemMID0"),            MidT);
    AddV(TEXT("LeftEmblemMID1"),            MidT);
    AddV(TEXT("RightEmblemMID0"),           MidT);
    AddV(TEXT("RightEmblemMID1"),           MidT);
    AddV(TEXT("bRightEmblemActive0"),       BoolT, TEXT("false"));
    AddV(TEXT("bRightEmblemActive1"),       BoolT, TEXT("false"));
    AddV(TEXT("RightEmblemHoldTimer"),      FltT,  TEXT("0.0"));
    AddV(TEXT("EmblemPopElapsed"),          FltT,  TEXT("0.0"));

    // World-space 3D FlyingCardMesh (emerges from right beer emblem -> flies into seated dwarf)
    AddV(TEXT("FlyingCardMID"),             MidT);
    AddV(TEXT("bWorldCardAnimActive"),      BoolT, TEXT("false"));
    AddV(TEXT("bWorldCardFlipped"),         BoolT, TEXT("false"));
    AddV(TEXT("WorldCardElapsed"),          FltT,  TEXT("0.0"));
    AddV(TEXT("WorldCardAnimCount"),        IntT,  TEXT("0"));
    AddV(TEXT("WorldCardStartLoc"),         VecT);
    AddV(TEXT("WorldCardCurCardTexPath"),   FK2Emitter::PinString(), TEXT(""));
    AddV(TEXT("PendingWorldCardDrinks"),    IntArrT);
    AddV(TEXT("PendingWorldCardSkills"),    IntArrT);
    AddV(TEXT("PendingWorldCardRanks"),     IntArrT);

    auto ApplyBothScreens = [&](FK2Builder& B, const FK2Val& FamInt, const FK2Val& FamF, const FK2Val& FamBnc,
                                const FK2Val& PlInt, const FK2Val& PlF, const FK2Val& PlBnc) {
        FK2Val LUO = B.CallOn(B.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        B.TryCast(LUO, LeftWCls, [&](const FK2Val& LW) {
            B.CallOn(LW, LeftWCls, TEXT("SetIntoxAnimFrame"), {
                FK2Arg::Named(TEXT("DisplayAlcInt"), FamInt),
                FK2Arg::Named(TEXT("DisplayAlcF"),   FamF),
                FK2Arg::Named(TEXT("MaxAlc"),        B.Var(TEXT("IntoxFamMax"))),
                FK2Arg::Named(TEXT("BounceAlpha"),   FamBnc),
            });
        });
        FK2Val RUO = B.CallOn(B.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        B.TryCast(RUO, RightWCls, [&](const FK2Val& RW) {
            B.CallOn(RW, RightWCls, TEXT("SetIntoxAnimFrame"), {
                FK2Arg::Named(TEXT("DisplayAlcInt"), PlInt),
                FK2Arg::Named(TEXT("DisplayAlcF"),   PlF),
                FK2Arg::Named(TEXT("MaxAlc"),        B.Var(TEXT("IntoxPlMax"))),
                FK2Arg::Named(TEXT("BounceAlpha"),   PlBnc),
            });
        });
    };

    auto SetPlaneTex = [&](FK2Builder& B, FName CompVar, FName MidVar, const FK2Val& TexPath) {
        B.If(K2Ops::StringLength(B, TexPath) > 0, [&] {
            FK2Val Tex = B.LoadAsset(TexPath, UTexture2D::StaticClass());
            B.If(Tex.IsValidObj(), [&] {
                B.If(!B.Var(MidVar).IsValidObj(), [&] {
                    B.Set(MidVar, B.CallOn(B.Var(CompVar), UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                        FK2Arg::Named(TEXT("ElementIndex"), B.Int(0)),
                    }));
                });
                B.If(B.Var(MidVar).IsValidObj(), [&] {
                    K2Ops::SetMIDTexture(B, B.Var(MidVar), TEXT("CardTex"), Tex);
                });
            });
        });
    };

    auto PlayBarSfx = [&](FK2Builder& B, const FK2Val& AssetPath) {
        FK2Val Sfx = B.LoadAsset(AssetPath, USoundBase::StaticClass());
        B.If(Sfx.IsValidObj(), [&] {
            FK2Val Loc = B.Call(AActor::StaticClass(), TEXT("K2_GetActorLocation"));
            B.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), {
                FK2Arg::Named(TEXT("Sound"),    Sfx),
                FK2Arg::Named(TEXT("Location"), Loc),
            });
        });
    };

    // Helper: PlayIntoxStepSE(bAscending) — original DGR SW_DGR_Baccuhs_NumberUp/Down_1..9 clamped 1..9 with 0.08s throttle
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayIntoxStepSE"), Diag, {
            FK2ParamSpec::In(TEXT("bAscending"), BoolT),
        });
        F.If(F.Var(TEXT("IntoxStepSoundCooldown")) <= 0.0f, [&] {
            FK2Val Idx = K2Ops::ClampInt(F, F.Var(TEXT("IntoxStepPitchIdx")), F.Int(1), F.Int(9));
            FK2Val Base = K2Ops::SelectString(F, F.Param(TEXT("bAscending")),
                F.Str(TEXT("SW_DGR_Baccuhs_NumberUp_")),
                F.Str(TEXT("SW_DGR_Baccuhs_NumberDown_")));
            FK2Val FullName = Base + K2Ops::IntToString(F, Idx);
            FK2Val Path = F.Str(TEXT("/Game/DGR_Mod/Audio/SE/")) + FullName + TEXT(".") + FullName;
            PlayBarSfx(F, Path);
            F.Set(TEXT("IntoxStepPitchIdx"),      K2Ops::MinInt(F, Idx + 1, F.Int(9)));
            F.Set(TEXT("IntoxStepSoundCooldown"), 0.08f);
            F.Set(TEXT("IntoxStepSoundCount"),    F.Var(TEXT("IntoxStepSoundCount")) + 1);
        });
        F.End();
    }

    // 1. StopIntoxGainAnim(bPreserveRightEmblems)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopIntoxGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("bPreserveRightEmblems"), BoolT),
        });
        FK2Val WasActive = F.BoolOr(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, F.Var(TEXT("bIntoxManualRedrawPaused")));
        F.Set(TEXT("IntoxAnimTimer"), 0.0f);
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("LeftDrinkEmblem0")), F.Bool(false));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("LeftDrinkEmblem1")), F.Bool(false));
        F.If(!F.Param(TEXT("bPreserveRightEmblems")), [&] {
            F.Set(TEXT("bRightEmblemActive0"),  false);
            F.Set(TEXT("bRightEmblemActive1"),  false);
            F.Set(TEXT("RightEmblemHoldTimer"), 0.0f);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem0")), F.Bool(false));
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem1")), F.Bool(false));
        });
        F.If(WasActive, [&] {
            F.Set(TEXT("IntoxFamStepCur"), F.Var(TEXT("IntoxFamTo")));
            F.Set(TEXT("IntoxPlStepCur"),  F.Var(TEXT("IntoxPlTo")));
            F.Set(TEXT("IntoxFamBounce"),  0.0f);
            F.Set(TEXT("IntoxPlBounce"),   0.0f);
            ApplyBothScreens(F,
                F.Var(TEXT("IntoxFamTo")), K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamTo"))), F.Float(0.0f),
                F.Var(TEXT("IntoxPlTo")),  K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlTo"))),  F.Float(0.0f));
            F.Set(TEXT("bIntoxManualRedrawPaused"), false);
            F.CallOn(F.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { F.Bool(true) });
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { F.Bool(true) });
            F.CallOn(F.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });
        F.End();
    }

    // 2. Multicast_PlayIntoxGainAnim(...)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayIntoxGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("FamDrink0"),    IntT),
            FK2ParamSpec::In(TEXT("FamDrink1"),    IntT),
            FK2ParamSpec::In(TEXT("PlayerDrink0"), IntT),
            FK2ParamSpec::In(TEXT("PlayerDrink1"), IntT),
            FK2ParamSpec::In(TEXT("FamFrom"),      IntT),
            FK2ParamSpec::In(TEXT("FamTo"),        IntT),
            FK2ParamSpec::In(TEXT("FamMax"),       IntT),
            FK2ParamSpec::In(TEXT("FamDelta"),     IntT),
            FK2ParamSpec::In(TEXT("PlayerFrom"),   IntT),
            FK2ParamSpec::In(TEXT("PlayerTo"),     IntT),
            FK2ParamSpec::In(TEXT("PlayerMax"),    IntT),
            FK2ParamSpec::In(TEXT("PlayerDelta"),  IntT),
            FK2ParamSpec::In(TEXT("AnimDuration"), FltT),
        }, FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);

        Ev.Set(TEXT("IntoxAnimSeqCount"),      Ev.Var(TEXT("IntoxAnimSeqCount")) + 1);
        Ev.Set(TEXT("IntoxFamDrink0"),         Ev.Param(TEXT("FamDrink0")));
        Ev.Set(TEXT("IntoxFamDrink1"),         Ev.Param(TEXT("FamDrink1")));
        Ev.Set(TEXT("IntoxPlDrink0"),          Ev.Param(TEXT("PlayerDrink0")));
        Ev.Set(TEXT("IntoxPlDrink1"),          Ev.Param(TEXT("PlayerDrink1")));
        Ev.Set(TEXT("IntoxFamFrom"),           Ev.Param(TEXT("FamFrom")));
        Ev.Set(TEXT("IntoxFamTo"),             Ev.Param(TEXT("FamTo")));
        Ev.Set(TEXT("IntoxFamMax"),            Ev.Param(TEXT("FamMax")));
        Ev.Set(TEXT("IntoxFamStepCur"),        Ev.Param(TEXT("FamFrom")));
        Ev.Set(TEXT("IntoxFamBounce"),         0.0f);
        Ev.Set(TEXT("IntoxPlFrom"),            Ev.Param(TEXT("PlayerFrom")));
        Ev.Set(TEXT("IntoxPlTo"),              Ev.Param(TEXT("PlayerTo")));
        Ev.Set(TEXT("IntoxPlMax"),             Ev.Param(TEXT("PlayerMax")));
        Ev.Set(TEXT("IntoxPlStepCur"),         Ev.Param(TEXT("PlayerFrom")));
        Ev.Set(TEXT("IntoxPlBounce"),          0.0f);
        Ev.Set(TEXT("IntoxStepPitchIdx"),      1);
        Ev.Set(TEXT("IntoxStepSoundCooldown"), 0.0f);
        Ev.Set(TEXT("bIntoxLimitSfxPlayed"),   false);
        Ev.Set(TEXT("EmblemPopElapsed"),       0.0f);

        // Configure large floating world-space beer emblems ABOVE Left & Right monitors (no background, no +X)
        auto ShowPair = [&](const FK2Val& D0, const FK2Val& D1, FName C0, FName M0, FName C1, FName M1, bool bRight) {
            FK2Val Two = Ev.BoolAnd(D0 > 0, D1 > 0);
            FK2Val X0  = K2Ops::SelectFloat(Ev, Two, Ev.Float(-12.0f), Ev.Float(0.0f));
            K2Ops::SetComponentRelLoc(Ev, Ev.Var(C0), K2Ops::MakeVector(Ev, X0, Ev.Float(1.5f), Ev.Float(60.0f)));
            K2Ops::SetComponentRelLoc(Ev, Ev.Var(C1), K2Ops::MakeVector(Ev, Ev.Float(12.0f), Ev.Float(1.5f), Ev.Float(60.0f)));
            auto One = [&](const FK2Val& DID, FName CV, FName MV, FName ActV) {
                Ev.IfElse(DID > 0, [&] {
                    FK2Val IconP;
                    Ev.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                        FK2Arg::Named(TEXT("DrinkID"),         DID),
                        FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                        FK2Arg::Out(IconP, TEXT("IconPath")),
                    });
                    SetPlaneTex(Ev, CV, MV, IconP);
                    K2Ops::SetComponentRelScale(Ev, Ev.Var(CV), K2Ops::MakeVector(Ev, 0.08f, 0.08f, 1.0f));
                    K2Ops::SetComponentVisibility(Ev, Ev.Var(CV), Ev.Bool(true));
                    if (bRight) Ev.Set(ActV, true);
                }, [&] {
                    K2Ops::SetComponentVisibility(Ev, Ev.Var(CV), Ev.Bool(false));
                    if (bRight) Ev.Set(ActV, false);
                });
            };
            One(D0, C0, M0, TEXT("bRightEmblemActive0"));
            One(D1, C1, M1, TEXT("bRightEmblemActive1"));
        };
        FK2Val Dur = Ev.Param(TEXT("AnimDuration"));
        Ev.IfElse(Dur > 0.0f, [&] {
            ShowPair(Ev.Param(TEXT("FamDrink0")),    Ev.Param(TEXT("FamDrink1")),
                     TEXT("LeftDrinkEmblem0"),  TEXT("LeftEmblemMID0"),  TEXT("LeftDrinkEmblem1"),  TEXT("LeftEmblemMID1"),  false);
            ShowPair(Ev.Param(TEXT("PlayerDrink0")), Ev.Param(TEXT("PlayerDrink1")),
                     TEXT("RightDrinkEmblem0"), TEXT("RightEmblemMID0"), TEXT("RightDrinkEmblem1"), TEXT("RightEmblemMID1"), true);
            FK2Val AnyEmblem = Ev.BoolOr(
                Ev.BoolOr(Ev.Param(TEXT("FamDrink0")) > 0, Ev.Param(TEXT("FamDrink1")) > 0),
                Ev.BoolOr(Ev.Param(TEXT("PlayerDrink0")) > 0, Ev.Param(TEXT("PlayerDrink1")) > 0));
            Ev.If(AnyEmblem, [&] {
                PlayBarSfx(Ev, Ev.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_JudgeBottleSlotin.SW_DGR_JudgeBottleSlotin")));
            });
            Ev.Set(TEXT("RightEmblemHoldTimer"), K2Ops::SelectFloat(Ev,
                Ev.BoolOr(Ev.Param(TEXT("PlayerDrink0")) > 0, Ev.Param(TEXT("PlayerDrink1")) > 0),
                Ev.Float(2.80f), Ev.Float(0.0f)));
            Ev.Set(TEXT("IntoxAnimDuration"),        Dur);
            Ev.Set(TEXT("IntoxAnimTimer"),           Dur);
            Ev.Set(TEXT("bIntoxManualRedrawPaused"), true);
            Ev.CallOn(Ev.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(false) });
            Ev.CallOn(Ev.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(false) });
            ApplyBothScreens(Ev,
                Ev.Var(TEXT("IntoxFamFrom")), K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxFamFrom"))), Ev.Float(0.0f),
                Ev.Var(TEXT("IntoxPlFrom")),  K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxPlFrom"))),  Ev.Float(0.0f));
        }, [&] {
            Ev.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), Ev.Bool(false)) });
        });
        Ev.End();
    }

    // 3. TickIntoxGainAnim(DeltaSeconds) — original DGR integer-stepped counter + NumberUp/Down_1..9 SFX + emblem pop-in
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickIntoxGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        FK2Val Dt = F.Param(TEXT("DeltaSeconds"));

        // Safety auto-hide timer for unconsumed right beer emblems (e.g. Breakthrough / no card gained)
        F.If(F.Var(TEXT("RightEmblemHoldTimer")) > 0.0f, [&] {
            F.Set(TEXT("RightEmblemHoldTimer"), K2Ops::FMax(F, F.Var(TEXT("RightEmblemHoldTimer")) - Dt, F.Float(0.0f)));
            F.If(F.Var(TEXT("RightEmblemHoldTimer")) <= 0.0f, [&] {
                F.Set(TEXT("bRightEmblemActive0"), false);
                F.Set(TEXT("bRightEmblemActive1"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem0")), F.Bool(false));
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem1")), F.Bool(false));
            });
        });

        F.If(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, [&] {
            F.Set(TEXT("IntoxAnimTimer"),         K2Ops::FMax(F, F.Var(TEXT("IntoxAnimTimer")) - Dt, F.Float(0.0f)));
            F.Set(TEXT("IntoxStepSoundCooldown"), K2Ops::FMax(F, F.Var(TEXT("IntoxStepSoundCooldown")) - Dt, F.Float(0.0f)));
            F.Set(TEXT("IntoxFamBounce"),         K2Ops::FMax(F, F.Var(TEXT("IntoxFamBounce")) - (Dt * 3.2f), F.Float(0.0f)));
            F.Set(TEXT("IntoxPlBounce"),          K2Ops::FMax(F, F.Var(TEXT("IntoxPlBounce"))  - (Dt * 3.2f), F.Float(0.0f)));
            F.Set(TEXT("EmblemPopElapsed"),       F.Var(TEXT("EmblemPopElapsed")) + Dt);

            // Smooth pop-in scale for visible floating beer emblems (0.08 -> 0.22 in 0.20s)
            FK2Val PopA = K2Ops::ClampFloat(F, F.Var(TEXT("EmblemPopElapsed")) / 0.20f, F.Float(0.0f), F.Float(1.0f));
            FK2Val EmbS = F.Float(0.08f) + (PopA * 0.14f);
            FK2Val EmbV = K2Ops::MakeVector(F, EmbS, EmbS, F.Float(1.0f));
            for (const TCHAR* EN : { TEXT("LeftDrinkEmblem0"), TEXT("LeftDrinkEmblem1"), TEXT("RightDrinkEmblem0"), TEXT("RightDrinkEmblem1") }) {
                K2Ops::SetComponentRelScale(F, F.Var(EN), EmbV);
            }

            FK2Val SafeDur = K2Ops::FMax(F, F.Var(TEXT("IntoxAnimDuration")), F.Float(0.05f));
            FK2Val RawT    = K2Ops::ClampFloat(F, F.Float(1.0f) - (F.Var(TEXT("IntoxAnimTimer")) / SafeDur), F.Float(0.0f), F.Float(1.0f));
            FK2Val StepT   = K2Ops::ClampFloat(F, RawT / 0.78f, F.Float(0.0f), F.Float(1.0f));

            auto StepSide = [&](FName FromV, FName ToV, FName MaxV, FName CurV, FName BncV) {
                FK2Val Diff = F.Var(ToV) - F.Var(FromV);
                F.If(Diff != 0, [&] {
                    FK2Val Tgt = F.Var(FromV) + F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), {
                        K2Ops::IntToFloat(F, Diff) * StepT,
                    });
                    F.If(F.Var(CurV) != Tgt, [&] {
                        FK2Val IsUp = Diff > 0;
                        F.Set(CurV, F.Var(CurV) + K2Ops::SelectInt(F, IsUp, F.Int(1), F.Int(-1)));
                        F.Set(BncV, 1.0f);
                        F.SelfCall(TEXT("PlayIntoxStepSE"), { FK2Arg::Named(TEXT("bAscending"), IsUp) });
                        F.If(F.BoolAnd(F.BoolAnd(IsUp, !F.Var(TEXT("bIntoxLimitSfxPlayed"))),
                                       F.BoolAnd(F.Var(FromV) < F.Var(MaxV), F.Var(CurV) >= F.Var(MaxV))), [&] {
                            F.Set(TEXT("bIntoxLimitSfxPlayed"), true);
                            PlayBarSfx(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Playerlimit.SW_DGR_Playerlimit")));
                        });
                    });
                });
            };
            StepSide(TEXT("IntoxFamFrom"), TEXT("IntoxFamTo"), TEXT("IntoxFamMax"), TEXT("IntoxFamStepCur"), TEXT("IntoxFamBounce"));
            StepSide(TEXT("IntoxPlFrom"),  TEXT("IntoxPlTo"),  TEXT("IntoxPlMax"),  TEXT("IntoxPlStepCur"),  TEXT("IntoxPlBounce"));

            FK2Val FamF = K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamFrom"))) + (K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamTo")) - F.Var(TEXT("IntoxFamFrom"))) * StepT);
            FK2Val PlF  = K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlFrom")))  + (K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlTo"))  - F.Var(TEXT("IntoxPlFrom")))  * StepT);

            F.IfElse(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, [&] {
                ApplyBothScreens(F,
                    F.Var(TEXT("IntoxFamStepCur")), FamF, F.Var(TEXT("IntoxFamBounce")),
                    F.Var(TEXT("IntoxPlStepCur")),  PlF,  F.Var(TEXT("IntoxPlBounce")));
            }, [&] {
                F.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), F.Bool(true)) });
            });
        });
        F.End();
    }

    // 4. ResetWorldCardGainAnim() — clears pending 3D card queue and hides FlyingCardMesh + floating emblems
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResetWorldCardGainAnim"), Diag);
        F.Set(TEXT("bWorldCardAnimActive"), false);
        F.Set(TEXT("bWorldCardFlipped"),    false);
        F.Set(TEXT("WorldCardElapsed"),     0.0f);
        F.Set(TEXT("RightEmblemHoldTimer"), 0.0f);
        F.Set(TEXT("bRightEmblemActive0"),  false);
        F.Set(TEXT("bRightEmblemActive1"),  false);
        F.ArrClear(F.Var(TEXT("PendingWorldCardDrinks")));
        F.ArrClear(F.Var(TEXT("PendingWorldCardSkills")));
        F.ArrClear(F.Var(TEXT("PendingWorldCardRanks")));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlyingCardMesh")),    F.Bool(false));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("LeftDrinkEmblem0")),  F.Bool(false));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("LeftDrinkEmblem1")),  F.Bool(false));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem0")), F.Bool(false));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem1")), F.Bool(false));
        F.End();
    }

    // 5. StartNextWorldCardGainAnim() — launches 3D card directly from Right monitor beer emblem toward seated dwarf
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartNextWorldCardGainAnim"), Diag);
        FK2Val HasQ = F.BoolAnd(F.ArrLen(F.Var(TEXT("PendingWorldCardDrinks"))) > 0,
                                F.ArrLen(F.Var(TEXT("PendingWorldCardSkills"))) > 0);
        F.IfElse(HasQ, [&] {
            FK2Val DID = F.Local(TEXT("L_DID"), F.ArrGet(F.Var(TEXT("PendingWorldCardDrinks")), 0));
            FK2Val SID = F.Local(TEXT("L_SID"), F.ArrGet(F.Var(TEXT("PendingWorldCardSkills")), 0));
            FK2Val Rk  = F.Local(TEXT("L_Rk"),  F.Select(F.ArrLen(F.Var(TEXT("PendingWorldCardRanks"))) > 0, IntT,
                                 [&] { return F.ArrGet(F.Var(TEXT("PendingWorldCardRanks")), 0); }, [&] { return F.Int(1); }));
            F.ArrRemoveAt(F.Var(TEXT("PendingWorldCardDrinks")), F.Int(0));
            F.ArrRemoveAt(F.Var(TEXT("PendingWorldCardSkills")), F.Int(0));
            F.If(F.ArrLen(F.Var(TEXT("PendingWorldCardRanks"))) > 0, [&] {
                F.ArrRemoveAt(F.Var(TEXT("PendingWorldCardRanks")), F.Int(0));
            });

            // Consume matching right floating beer emblem slot & read its exact position in BarCounter local space
            FK2Val UseSlot1 = F.BoolAnd(F.Var(TEXT("bRightEmblemActive1")),
                                        F.BoolOr(!F.Var(TEXT("bRightEmblemActive0")), F.Var(TEXT("IntoxPlDrink1")) == DID));
            FK2Val EmbComp = F.Select(UseSlot1, FK2Emitter::PinObject(USceneComponent::StaticClass()),
                                      [&] { return F.Var(TEXT("RightDrinkEmblem1")); },
                                      [&] { return F.Var(TEXT("RightDrinkEmblem0")); });
            FK2Val EmbWLoc = F.CallOn(EmbComp, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
            FK2Val RootTr  = F.CallOn(F.Var(TEXT("Root")), USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"));
            FK2Val LocalSt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("InverseTransformLocation"), {
                FK2Arg::Named(TEXT("T"),        RootTr),
                FK2Arg::Named(TEXT("Location"), EmbWLoc),
            });
            F.Set(TEXT("WorldCardStartLoc"), LocalSt);
            F.IfElse(UseSlot1, [&] {
                F.Set(TEXT("bRightEmblemActive1"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem1")), F.Bool(false));
            }, [&] {
                F.Set(TEXT("bRightEmblemActive0"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightDrinkEmblem0")), F.Bool(false));
            });

            FK2Val DrinkIcon, CardIcon;
            F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                FK2Arg::Named(TEXT("DrinkID"),         DID),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(DrinkIcon, TEXT("IconPath")),
            });
            F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                FK2Arg::Named(TEXT("SkillID"),         SID),
                FK2Arg::Named(TEXT("Rank"),            Rk),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(CardIcon, TEXT("IconPath")),
            });
            F.Set(TEXT("WorldCardCurCardTexPath"), CardIcon);
            SetPlaneTex(F, TEXT("FlyingCardMesh"), TEXT("FlyingCardMID"), DrinkIcon);
            K2Ops::SetComponentRelLoc(F, F.Var(TEXT("FlyingCardMesh")), F.Var(TEXT("WorldCardStartLoc")));
            K2Ops::SetComponentRelScale(F, F.Var(TEXT("FlyingCardMesh")), K2Ops::MakeVector(F, 0.24f, 0.24f, 1.0f));
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlyingCardMesh")), F.Bool(true));

            F.Set(TEXT("WorldCardElapsed"),     0.0f);
            F.Set(TEXT("bWorldCardFlipped"),    false);
            F.Set(TEXT("bWorldCardAnimActive"), true);
            F.Set(TEXT("WorldCardAnimCount"),   F.Var(TEXT("WorldCardAnimCount")) + 1);
        }, [&] {
            F.Set(TEXT("bWorldCardAnimActive"), false);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlyingCardMesh")), F.Bool(false));
        });
        F.End();
    }

    // 6. Multicast_PlayWorldCardGain(DrinkID, SkillID, Rank) — visible to seated player AND all observers
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Multicast_PlayWorldCardGain"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("Rank"),    IntT),
        }, FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        Ev.If(Ev.BoolAnd(Ev.Param(TEXT("DrinkID")) > 0, Ev.Param(TEXT("SkillID")) > 0), [&] {
            Ev.ArrAdd(Ev.Var(TEXT("PendingWorldCardDrinks")), Ev.Param(TEXT("DrinkID")));
            Ev.ArrAdd(Ev.Var(TEXT("PendingWorldCardSkills")), Ev.Param(TEXT("SkillID")));
            Ev.ArrAdd(Ev.Var(TEXT("PendingWorldCardRanks")),  Ev.Param(TEXT("Rank")));
            Ev.If(!Ev.Var(TEXT("bWorldCardAnimActive")), [&] {
                Ev.SelfCall(TEXT("StartNextWorldCardGainAnim"));
            });
        });
        Ev.End();
    }

    // 7. TickWorldCardGainAnim(DeltaSeconds): 0..0.28 pop -> 0.28..0.46 flip beer->card -> 0.46..0.95 3D arc into dwarf
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickWorldCardGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        F.If(F.Var(TEXT("bWorldCardAnimActive")), [&] {
            F.Set(TEXT("WorldCardElapsed"), F.Var(TEXT("WorldCardElapsed")) + F.Param(TEXT("DeltaSeconds")));
            FK2Val T = F.Var(TEXT("WorldCardElapsed"));
            F.IfElse(T < 0.28f, [&] {
                FK2Val A  = K2Ops::ClampFloat(F, T / 0.28f, F.Float(0.0f), F.Float(1.0f));
                FK2Val Sc = F.Float(0.24f) + (A * 0.04f);
                K2Ops::SetComponentRelLoc(F, F.Var(TEXT("FlyingCardMesh")),
                    F.Var(TEXT("WorldCardStartLoc")) + K2Ops::MakeVector(F, F.Float(0.0f), F.Float(0.0f), A * 6.0f));
                K2Ops::SetComponentRelScale(F, F.Var(TEXT("FlyingCardMesh")), K2Ops::MakeVector(F, Sc, Sc, F.Float(1.0f)));
            }, [&] {
                F.IfElse(T < 0.46f, [&] {
                    FK2Val A = K2Ops::ClampFloat(F, (T - 0.28f) / 0.18f, F.Float(0.0f), F.Float(1.0f));
                    F.If(F.BoolAnd(!F.Var(TEXT("bWorldCardFlipped")), A >= 0.50f), [&] {
                        F.Set(TEXT("bWorldCardFlipped"), true);
                        SetPlaneTex(F, TEXT("FlyingCardMesh"), TEXT("FlyingCardMID"), F.Var(TEXT("WorldCardCurCardTexPath")));
                        PlayBarSfx(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TrickCardServe.SW_DGR_TrickCardServe")));
                    });
                    FK2Val AbsF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { (A * 2.0f) - 1.0f });
                    FK2Val ScX  = K2Ops::FMax(F, AbsF * 0.22f, F.Float(0.01f));
                    FK2Val ScY  = K2Ops::SelectFloat(F, F.Var(TEXT("bWorldCardFlipped")), F.Float(0.32f), F.Float(0.26f));
                    K2Ops::SetComponentRelScale(F, F.Var(TEXT("FlyingCardMesh")), K2Ops::MakeVector(F, ScX, ScY, F.Float(1.0f)));
                }, [&] {
                    F.IfElse(T < 0.95f, [&] {
                        FK2Val A    = K2Ops::ClampFloat(F, (T - 0.46f) / 0.49f, F.Float(0.0f), F.Float(1.0f));
                        FK2Val Ease = A * A;
                        FK2Val StartP = F.Var(TEXT("WorldCardStartLoc")) + K2Ops::MakeVector(F, 0.0f, 0.0f, 6.0f);
                        FK2Val EndP   = K2Ops::MakeVector(F, 0.0f, -74.0f, 88.0f); // Seated dwarf chest/hand (avoids 1P camera near-clip)
                        FK2Val BaseP  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VLerp"), {
                            FK2Arg::Named(TEXT("A"), StartP), FK2Arg::Named(TEXT("B"), EndP), FK2Arg::Named(TEXT("Alpha"), Ease),
                        });
                        FK2Val ArcZ = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { A * 3.14159265f }) * 16.0f;
                        K2Ops::SetComponentRelLoc(F, F.Var(TEXT("FlyingCardMesh")), BaseP + K2Ops::MakeVector(F, F.Float(0.0f), F.Float(0.0f), ArcZ));
                        FK2Val Shr = F.Float(1.0f) - (Ease * 0.78f);
                        K2Ops::SetComponentRelScale(F, F.Var(TEXT("FlyingCardMesh")), K2Ops::MakeVector(F, Shr * 0.22f, Shr * 0.32f, F.Float(1.0f)));
                    }, [&] {
                        PlayBarSfx(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TakeTrickCard.SW_DGR_TakeTrickCard")));
                        F.SelfCall(TEXT("StartNextWorldCardGainAnim"));
                    });
                });
            });
        });
        F.End();
    }

    return !Diag.HasErrors();
}

bool BuildBarCounterV11ChairAndChains(UBlueprint* BP, UAnimSequence* ChainsAnim, UAnimSequence* ChainsBreakAnim, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType ActT  = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType PsCT  = FK2Emitter::PinObject(UParticleSystemComponent::StaticClass());

    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec Sp;
        Sp.DefaultValue = Def;
        Sp.bReplicated = bRep;
        Sp.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };

    AddV(TEXT("ChairAlpha"),           FltT,  TEXT("0.0"));
    AddV(TEXT("bStoolCollisionActive"), BoolT, TEXT("false"));
    AddV(TEXT("RepIgnoredSeatActor"),  ActT,  TEXT(""), true, true);
    AddV(TEXT("LastIgnoredSeatActor"), ActT);
    AddV(TEXT("bChainsLocked"),        BoolT, TEXT("false"));
    AddV(TEXT("ChainsAlpha"),          FltT,  TEXT("0.0"));
    AddV(TEXT("ChainsAnimScrubCount"), FK2Emitter::PinInt(), TEXT("0"));
    AddV(TEXT("bChainsAnimBound"),     BoolT, TEXT("false"));
    AddV(TEXT("bChainFloorSparkDone"), BoolT, TEXT("false"));
    AddV(TEXT("bChainTightSparkDone"), BoolT, TEXT("false"));
    AddV(TEXT("bChainFreeSparkDone"),  BoolT, TEXT("false"));
    AddV(TEXT("ActiveChainSparkComp"), PsCT);
    AddV(TEXT("bChainBreakSeqActive"), BoolT, TEXT("false"));
    AddV(TEXT("ChainBreakElapsed"),    FltT,  TEXT("0.0"));
    AddV(TEXT("bChainBreakElecDone"),  BoolT, TEXT("false"));
    AddV(TEXT("bChainBreakSnapDone"),  BoolT, TEXT("false"));

    auto EmitSetStoolIgnore = [](FK2Builder& B, const FK2Val& TargetAct, bool bIgnore) {
        B.CallOn(B.Var(TEXT("RestraintStoolMesh")), UPrimitiveComponent::StaticClass(), TEXT("IgnoreActorWhenMoving"), {
            FK2Arg::Named(TEXT("Actor"),         TargetAct),
            FK2Arg::Named(TEXT("bShouldIgnore"), B.Bool(bIgnore)),
        });
        B.TryCast(TargetAct, ACharacter::StaticClass(), [&](const FK2Val& Ch) {
            FK2Val Cap = B.ExtGet(Ch, ACharacter::StaticClass(), TEXT("CapsuleComponent"));
            B.If(Cap.IsValidObj(), [&] {
                B.CallOn(Cap, UPrimitiveComponent::StaticClass(), TEXT("IgnoreComponentWhenMoving"), {
                    FK2Arg::Named(TEXT("Component"),     B.Var(TEXT("RestraintStoolMesh"))),
                    FK2Arg::Named(TEXT("bShouldIgnore"), B.Bool(bIgnore)),
                });
            });
        });
    };

    // Sync bidirectional stool collision ignore for seated dwarf across Host & all Remote Clients
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("RepIgnoredSeatActor"), Diag);
        FK2Val Prev = R.Var(TEXT("LastIgnoredSeatActor"));
        FK2Val Cur  = R.Var(TEXT("RepIgnoredSeatActor"));
        R.If(R.BoolAnd(Prev.IsValidObj(), Prev != Cur), [&] {
            EmitSetStoolIgnore(R, Prev, false);
        });
        R.Set(TEXT("LastIgnoredSeatActor"), Cur);
        R.If(Cur.IsValidObj(), [&] {
            EmitSetStoolIgnore(R, Cur, true);
        });
        R.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetStoolIgnoredActor"), Diag, {
            FK2ParamSpec::In(TEXT("InActor"), ActT),
        });
        F.If(F.Var(TEXT("RepIgnoredSeatActor")) != F.Param(TEXT("InActor")), [&] {
            F.Set(TEXT("RepIgnoredSeatActor"), F.Param(TEXT("InActor")));
            F.SelfCall(TEXT("OnRep_RepIgnoredSeatActor"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopChainSparks"), Diag);
        K2Ops::ClearSelfTimer(F, TEXT("StopChainSparks"));
        F.If(F.Var(TEXT("ActiveChainSparkComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActiveChainSparkComp")), UActorComponent::StaticClass(), TEXT("Deactivate"));
            F.CallOn(F.Var(TEXT("ActiveChainSparkComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), {
                FK2Arg::Named(TEXT("Object"), F.Self()),
            });
            F.Set(TEXT("ActiveChainSparkComp"), F.NullObj(UParticleSystemComponent::StaticClass()));
        });
        F.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Multicast_StartChainBreakSequence"), Diag, {},
            FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable);
        Ev.Set(TEXT("bChainBreakSeqActive"), true);
        Ev.Set(TEXT("ChainBreakElapsed"),    0.0f);
        Ev.Set(TEXT("bChainBreakElecDone"),  false);
        Ev.Set(TEXT("bChainBreakSnapDone"),  false);
        K2Ops::SetComponentVisibility(Ev, Ev.Var(TEXT("PowerLightningMesh")),    Ev.Bool(false));
        K2Ops::SetComponentVisibility(Ev, Ev.Var(TEXT("PukeyKissStreamMesh")),   Ev.Bool(false));
        Ev.End();
    }

    // TickChairAndChains(DeltaSeconds)
    // - Chains lock strictly when Stand Up [ESC] is hidden (bIsSideB && bHasSeatedPlayer && BattlePhase >= 2 && BattlePhase != 12).
    // - Chair rises while bIsSideB == true, has UCX collision (ignoring SeatedCharacter), and retracts ONLY AFTER chains fully retract!
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickChairAndChains"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        FK2Val Dt = F.Param(TEXT("DeltaSeconds"));

        // 1. Flower chains bind/release animation (fast directional speed: 1.35x bind ~0.74s, 1.90x retract ~0.53s)
        FK2Val PrevChains   = F.Local(TEXT("L_PrevChains"), F.Var(TEXT("ChainsAlpha")));
        FK2Val TargetChains = K2Ops::SelectFloat(F, F.Var(TEXT("bChainsLocked")), F.Float(1.0f), F.Float(0.0f));
        FK2Val ChainsSpeed  = K2Ops::SelectFloat(F, F.Var(TEXT("bChainsLocked")), F.Float(1.35f), F.Float(1.90f));
        F.Set(TEXT("ChainsAlpha"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"),     F.Var(TEXT("ChainsAlpha"))),
            FK2Arg::Named(TEXT("Target"),      TargetChains),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), ChainsSpeed),
        }));
        FK2Val CurChains = F.Var(TEXT("ChainsAlpha"));
        FK2Val ChainsVis = CurChains > 0.005f;
        FK2Val InBreakShatter = F.BoolAnd(F.Var(TEXT("bChainBreakSeqActive")),
            F.BoolAnd(F.Var(TEXT("ChainBreakElapsed")) >= 1.87f, F.Var(TEXT("ChainBreakElapsed")) < 2.67f));
        F.If(!InBreakShatter, [&] {
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlowerChainsMesh")), ChainsVis);
            F.If(F.BoolOr(F.BoolAnd(ChainsVis, !F.Var(TEXT("bChainsAnimBound"))), CurChains != PrevChains), [&] {
                FK2Val ChComp = F.Var(TEXT("FlowerChainsMesh"));
                F.If(!F.Var(TEXT("bChainsAnimBound")), [&] {
                    F.Set(TEXT("bChainsAnimBound"), true);
                    F.CallOn(ChComp, USkeletalMeshComponent::StaticClass(), TEXT("SetAnimationMode"), {
                        FK2Arg::Named(TEXT("InAnimationMode"), F.Enum(StaticEnum<EAnimationMode::Type>(), static_cast<int64>(EAnimationMode::AnimationSingleNode))),
                    });
                    F.CallOn(ChComp, USkeletalMeshComponent::StaticClass(), TEXT("SetAnimation"), {
                        FK2Arg::Named(TEXT("NewAnimToPlay"), F.Obj(ChainsAnim, UAnimationAsset::StaticClass())),
                    });
                });
                F.CallOn(ChComp, USkeletalMeshComponent::StaticClass(), TEXT("SetPosition"), {
                    FK2Arg::Named(TEXT("InPos"),         CurChains * 3.0f),
                    FK2Arg::Named(TEXT("bFireNotifies"), F.Bool(false)),
                });
                F.CallOn(ChComp, USkeletalMeshComponent::StaticClass(), TEXT("Stop"));
                F.Set(TEXT("ChainsAnimScrubCount"), F.Var(TEXT("ChainsAnimScrubCount")) + 1);
            });
        });

        // 2. Restraint stool lift (stays raised until chains fully retract: WantChairUp = bIsSideB || ChainsAlpha > 0.005f)
        FK2Val WantChairUp = F.BoolOr(F.Var(TEXT("bIsSideB")), ChainsVis);
        FK2Val TargetChair = K2Ops::SelectFloat(F, WantChairUp, F.Float(1.0f), F.Float(0.0f));
        F.Set(TEXT("ChairAlpha"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
            FK2Arg::Named(TEXT("Current"),     F.Var(TEXT("ChairAlpha"))),
            FK2Arg::Named(TEXT("Target"),      TargetChair),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), F.Float(2.0f)),
        }));
        FK2Val ChairZ = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
            FK2Arg::Named(TEXT("A"),     F.Float(-95.0f)),
            FK2Arg::Named(TEXT("B"),     F.Float(0.0f)),
            FK2Arg::Named(TEXT("Alpha"), F.Var(TEXT("ChairAlpha"))),
        });
        K2Ops::SetComponentRelLoc(F, F.Var(TEXT("RestraintStoolMesh")),
            K2Ops::MakeVector(F, F.Float(0.0f), F.Float(-90.6f), ChairZ));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("RestraintStoolMesh")), F.Var(TEXT("ChairAlpha")) > 0.02f);

        // Toggle UCX collision on transitions only; drop collision immediately when round leaves Side B OR while anyone is seated so stool physics never bumps seated dwarf capsule up
        FK2Val WantStoolCol = F.BoolAnd(F.Var(TEXT("bIsSideB")),
            F.BoolAnd(F.Var(TEXT("ChairAlpha")) > 0.05f, !F.Var(TEXT("RepIgnoredSeatActor")).IsValidObj()));
        F.If(WantStoolCol != F.Var(TEXT("bStoolCollisionActive")), [&] {
            F.Set(TEXT("bStoolCollisionActive"), WantStoolCol);
            F.IfElse(WantStoolCol, [&] {
                F.CallOn(F.Var(TEXT("RestraintStoolMesh")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), {
                    FK2Arg::Named(TEXT("InCollisionProfileName"), F.Name(TEXT("BlockAllDynamic"))),
                    FK2Arg::Named(TEXT("bUpdateOverlaps"),        F.Bool(false)),
                });
                F.CallOn(F.Var(TEXT("RestraintStoolMesh")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                    FK2Arg::Named(TEXT("NewType"), F.Enum(StaticEnum<ECollisionEnabled::Type>(), static_cast<int64>(ECollisionEnabled::QueryAndPhysics))),
                });
                F.If(F.Var(TEXT("RepIgnoredSeatActor")).IsValidObj(), [&] {
                    EmitSetStoolIgnore(F, F.Var(TEXT("RepIgnoredSeatActor")), true);
                });
            }, [&] {
                F.CallOn(F.Var(TEXT("RestraintStoolMesh")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                    FK2Arg::Named(TEXT("NewType"), F.Enum(StaticEnum<ECollisionEnabled::Type>(), static_cast<int64>(ECollisionEnabled::NoCollision))),
                });
            });
        });

        // 3. Tracked metallic forge spark burst (NEVER P_DiscoStarDust!) with explicit 0.70s deactivate+destroy cleanup
        auto SpawnChainSpark = [&](float ZOffset) {
            F.SelfCall(TEXT("StopChainSparks"));
            FK2Val PS = F.LoadAsset(F.Str(TEXT("/Game/CharacterStructure/Forge/P_ForgeHandleSparks_A.P_ForgeHandleSparks_A")), UParticleSystem::StaticClass());
            F.If(PS.IsValidObj(), [&] {
                FK2Val BaseLoc = F.CallOn(F.Var(TEXT("FlowerChainsMesh")), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                F.Set(TEXT("ActiveChainSparkComp"), F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAtLocation"), {
                    FK2Arg::Named(TEXT("EmitterTemplate"), PS),
                    FK2Arg::Named(TEXT("Location"),        BaseLoc + K2Ops::MakeVector(F, 0.0f, 0.0f, ZOffset)),
                    FK2Arg::Named(TEXT("Scale"),           K2Ops::MakeVector(F, 0.45f, 0.45f, 0.45f)),
                    FK2Arg::Named(TEXT("bAutoDestroy"),    F.Bool(true)),
                }));
                K2Ops::SetSelfTimer(F, TEXT("StopChainSparks"), F.Float(0.70f), false);
            });
        };
        F.IfElse(F.Var(TEXT("bChainsLocked")), [&] {
            F.Set(TEXT("bChainFreeSparkDone"), false);
            F.If(F.BoolAnd(!F.Var(TEXT("bChainFloorSparkDone")), CurChains >= 0.20f), [&] {
                F.Set(TEXT("bChainFloorSparkDone"), true);
                SpawnChainSpark(8.0f);
            });
            F.If(F.BoolAnd(!F.Var(TEXT("bChainTightSparkDone")), CurChains >= 0.78f), [&] {
                F.Set(TEXT("bChainTightSparkDone"), true);
                SpawnChainSpark(52.0f);
            });
        }, [&] {
            F.Set(TEXT("bChainFloorSparkDone"), false);
            F.Set(TEXT("bChainTightSparkDone"), false);
            F.If(F.BoolAnd(!F.Var(TEXT("bChainFreeSparkDone")), F.BoolAnd(PrevChains > 0.10f, CurChains < PrevChains)), [&] {
                F.Set(TEXT("bChainFreeSparkDone"), true);
                SpawnChainSpark(8.0f);
            });
        });

        // 4. Codex 3P ChainBreak CountertopKiss VFX timeline (synced from frame 88 / 2.93s)
        F.If(F.Var(TEXT("bChainBreakSeqActive")), [&] {
            F.Set(TEXT("ChainBreakElapsed"), F.Var(TEXT("ChainBreakElapsed")) + Dt);
            FK2Val T = F.Var(TEXT("ChainBreakElapsed"));
            FK2Val ShowArcs = F.BoolAnd(T >= 0.20f, T <= 2.35f);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("PowerLightningMesh")), ShowArcs);
            F.If(ShowArcs, [&] {
                FK2Val Pul = F.Float(0.92f) + (F.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { T * 28.0f }) * 0.16f);
                K2Ops::SetComponentRelScale(F, F.Var(TEXT("PowerLightningMesh")), K2Ops::MakeVector(F, Pul, Pul, F.Float(1.0f)));
                K2Ops::SetComponentRelRot(F, F.Var(TEXT("PowerLightningMesh")), K2Ops::MakeRotator(F, F.Float(0.0f), T * 180.0f, F.Float(0.0f)));
                F.If(!F.Var(TEXT("bChainBreakElecDone")), [&] {
                    F.Set(TEXT("bChainBreakElecDone"), true);
                    FK2Val EPS = F.LoadAsset(F.Str(TEXT("/Game/Art/Particles/ActorFX/P_Jellyfish_ElectricDischarge.P_Jellyfish_ElectricDischarge")), UParticleSystem::StaticClass());
                    F.If(EPS.IsValidObj(), [&] {
                        FK2Val BL = F.CallOn(F.Var(TEXT("FlowerChainsMesh")), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                        F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAtLocation"), {
                            FK2Arg::Named(TEXT("EmitterTemplate"), EPS),
                            FK2Arg::Named(TEXT("Location"),        BL + K2Ops::MakeVector(F, 0.0f, 0.0f, 70.0f)),
                            FK2Arg::Named(TEXT("Scale"),           K2Ops::MakeVector(F, 0.65f, 0.65f, 0.65f)),
                            FK2Arg::Named(TEXT("bAutoDestroy"),    F.Bool(true)),
                        });
                    });
                });
            });
            F.If(F.BoolAnd(!F.Var(TEXT("bChainBreakSnapDone")), T >= 1.87f), [&] {
                F.Set(TEXT("bChainBreakSnapDone"), true);
                F.Set(TEXT("bChainsLocked"), false);
                F.Set(TEXT("ChainsAlpha"),   0.0f);
                F.Set(TEXT("bChainsAnimBound"), false);
                FK2Val ChC = F.Var(TEXT("FlowerChainsMesh"));
                K2Ops::SetComponentVisibility(F, ChC, F.Bool(true));
                F.CallOn(ChC, USkeletalMeshComponent::StaticClass(), TEXT("SetAnimationMode"), {
                    FK2Arg::Named(TEXT("InAnimationMode"), F.Enum(StaticEnum<EAnimationMode::Type>(), static_cast<int64>(EAnimationMode::AnimationSingleNode))),
                });
                F.CallOn(ChC, USkeletalMeshComponent::StaticClass(), TEXT("SetAnimation"), {
                    FK2Arg::Named(TEXT("NewAnimToPlay"), F.Obj(ChainsBreakAnim, UAnimationAsset::StaticClass())),
                });
                F.CallOn(ChC, USkeletalMeshComponent::StaticClass(), TEXT("SetPosition"), {
                    FK2Arg::Named(TEXT("InPos"),         F.Float(4.80f)),
                    FK2Arg::Named(TEXT("bFireNotifies"), F.Bool(false)),
                });
                F.CallOn(ChC, USkeletalMeshComponent::StaticClass(), TEXT("Play"), { FK2Arg::Named(TEXT("bLooping"), F.Bool(false)) });
                SpawnChainSpark(65.0f);
            });
            F.If(T >= 2.67f, [&] { K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlowerChainsMesh")), F.Bool(false)); });
            FK2Val ShowKiss = F.BoolAnd(T >= 5.67f, T <= 7.47f);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("PukeyKissStreamMesh")), ShowKiss);
            F.If(ShowKiss, [&] {
                FK2Val KS = F.Float(0.045f) + (F.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { T * 24.0f }) * 0.012f);
                K2Ops::SetComponentRelScale(F, F.Var(TEXT("PukeyKissStreamMesh")), K2Ops::MakeVector(F, KS, KS, F.Float(0.16f)));
            });
            F.If(T >= 11.30f, [&] {
                F.Set(TEXT("bChainBreakSeqActive"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("PowerLightningMesh")),  F.Bool(false));
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("PukeyKissStreamMesh")), F.Bool(false));
            });
        });
        F.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
