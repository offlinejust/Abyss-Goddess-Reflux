#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Components/WidgetComponent.h"
#include "Kismet/KismetMathLibrary.h"

namespace DGRK2 {

bool BuildBarCounterV11IntoxAnim(UBlueprint* BP, UClass* LeftWCls, UClass* RightWCls, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();

    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT("")) {
        FK2VarSpec Sp;
        Sp.DefaultValue = Def;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };

    AddV(TEXT("IntoxAnimTimer"),            FltT,  TEXT("0.0"));
    AddV(TEXT("IntoxAnimDuration"),         FltT,  TEXT("1.65"));
    AddV(TEXT("bIntoxManualRedrawPaused"),  BoolT, TEXT("false"));
    AddV(TEXT("IntoxAnimSeqCount"),         IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamFrom"),              IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamTo"),                IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamMax"),               IntT,  TEXT("6"));
    AddV(TEXT("IntoxFamDelta"),             IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamDrink0"),            IntT,  TEXT("0"));
    AddV(TEXT("IntoxFamDrink1"),            IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlFrom"),               IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlTo"),                 IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlMax"),                IntT,  TEXT("15"));
    AddV(TEXT("IntoxPlDelta"),              IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlDrink0"),             IntT,  TEXT("0"));
    AddV(TEXT("IntoxPlDrink1"),             IntT,  TEXT("0"));

    auto ApplyBothScreens = [&](FK2Builder& B, const FK2Val& bActive, const FK2Val& FamValF, const FK2Val& PlValF) {
        FK2Val LUO = B.CallOn(B.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        B.TryCast(LUO, LeftWCls, [&](const FK2Val& LW) {
            B.CallOn(LW, LeftWCls, TEXT("SetIntoxAnimFrame"), {
                FK2Arg::Named(TEXT("bAnimActive"), bActive),
                FK2Arg::Named(TEXT("DisplayAlcF"), FamValF),
                FK2Arg::Named(TEXT("MaxAlc"),      B.Var(TEXT("IntoxFamMax"))),
                FK2Arg::Named(TEXT("Delta"),       B.Var(TEXT("IntoxFamDelta"))),
                FK2Arg::Named(TEXT("DrinkID0"),    B.Var(TEXT("IntoxFamDrink0"))),
                FK2Arg::Named(TEXT("DrinkID1"),    B.Var(TEXT("IntoxFamDrink1"))),
            });
        });
        FK2Val RUO = B.CallOn(B.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        B.TryCast(RUO, RightWCls, [&](const FK2Val& RW) {
            B.CallOn(RW, RightWCls, TEXT("SetIntoxAnimFrame"), {
                FK2Arg::Named(TEXT("bAnimActive"), bActive),
                FK2Arg::Named(TEXT("DisplayAlcF"), PlValF),
                FK2Arg::Named(TEXT("MaxAlc"),      B.Var(TEXT("IntoxPlMax"))),
                FK2Arg::Named(TEXT("Delta"),       B.Var(TEXT("IntoxPlDelta"))),
                FK2Arg::Named(TEXT("DrinkID0"),    B.Var(TEXT("IntoxPlDrink0"))),
                FK2Arg::Named(TEXT("DrinkID1"),    B.Var(TEXT("IntoxPlDrink1"))),
            });
        });
    };

    // 1. StopIntoxGainAnim() — restores bManuallyRedraw = true and hides drunk-drink strip
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopIntoxGainAnim"), Diag);
        FK2Val WasActive = F.BoolOr(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, F.Var(TEXT("bIntoxManualRedrawPaused")));
        F.Set(TEXT("IntoxAnimTimer"), 0.0f);
        F.If(WasActive, [&] {
            ApplyBothScreens(F, F.Bool(false),
                K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamTo"))),
                K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlTo"))));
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

        Ev.Set(TEXT("IntoxAnimSeqCount"), Ev.Var(TEXT("IntoxAnimSeqCount")) + 1);
        Ev.Set(TEXT("IntoxFamDrink0"),    Ev.Param(TEXT("FamDrink0")));
        Ev.Set(TEXT("IntoxFamDrink1"),    Ev.Param(TEXT("FamDrink1")));
        Ev.Set(TEXT("IntoxPlDrink0"),     Ev.Param(TEXT("PlayerDrink0")));
        Ev.Set(TEXT("IntoxPlDrink1"),     Ev.Param(TEXT("PlayerDrink1")));
        Ev.Set(TEXT("IntoxFamFrom"),      Ev.Param(TEXT("FamFrom")));
        Ev.Set(TEXT("IntoxFamTo"),        Ev.Param(TEXT("FamTo")));
        Ev.Set(TEXT("IntoxFamMax"),       Ev.Param(TEXT("FamMax")));
        Ev.Set(TEXT("IntoxFamDelta"),     Ev.Param(TEXT("FamDelta")));
        Ev.Set(TEXT("IntoxPlFrom"),       Ev.Param(TEXT("PlayerFrom")));
        Ev.Set(TEXT("IntoxPlTo"),         Ev.Param(TEXT("PlayerTo")));
        Ev.Set(TEXT("IntoxPlMax"),        Ev.Param(TEXT("PlayerMax")));
        Ev.Set(TEXT("IntoxPlDelta"),      Ev.Param(TEXT("PlayerDelta")));

        FK2Val Dur = Ev.Param(TEXT("AnimDuration"));
        Ev.IfElse(Dur > 0.0f, [&] {
            Ev.Set(TEXT("IntoxAnimDuration"),        Dur);
            Ev.Set(TEXT("IntoxAnimTimer"),           Dur);
            Ev.Set(TEXT("bIntoxManualRedrawPaused"), true);
            Ev.CallOn(Ev.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(false) });
            Ev.CallOn(Ev.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(false) });
            ApplyBothScreens(Ev, Ev.Bool(true),
                K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxFamFrom"))),
                K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxPlFrom"))));
        }, [&] {
            Ev.Set(TEXT("IntoxAnimTimer"),           0.0f);
            Ev.Set(TEXT("bIntoxManualRedrawPaused"), false);
            ApplyBothScreens(Ev, Ev.Bool(false),
                K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxFamTo"))),
                K2Ops::IntToFloat(Ev, Ev.Var(TEXT("IntoxPlTo"))));
            Ev.CallOn(Ev.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(true) });
            Ev.CallOn(Ev.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), { Ev.Bool(true) });
            Ev.CallOn(Ev.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
            Ev.CallOn(Ev.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });
        Ev.End();
    }

    // 3. TickIntoxGainAnim(DeltaSeconds)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickIntoxGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        F.If(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, [&] {
            F.Set(TEXT("IntoxAnimTimer"), K2Ops::FMax(F, F.Var(TEXT("IntoxAnimTimer")) - F.Param(TEXT("DeltaSeconds")), F.Float(0.0f)));
            FK2Val SafeDur = K2Ops::FMax(F, F.Var(TEXT("IntoxAnimDuration")), F.Float(0.05f));
            FK2Val RawT    = K2Ops::ClampFloat(F, F.Float(1.0f) - (F.Var(TEXT("IntoxAnimTimer")) / SafeDur), F.Float(0.0f), F.Float(1.0f));
            // Smooth cubic ease-out: 1 - (1 - t)^3 (finishes alcohol count in first 72%, holds peak briefly)
            FK2Val FillT   = K2Ops::ClampFloat(F, RawT / 0.72f, F.Float(0.0f), F.Float(1.0f));
            FK2Val InvT    = F.Float(1.0f) - FillT;
            FK2Val Ease    = F.Float(1.0f) - ((InvT * InvT) * InvT);

            FK2Val FamF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
                FK2Arg::Named(TEXT("A"),     K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamFrom")))),
                FK2Arg::Named(TEXT("B"),     K2Ops::IntToFloat(F, F.Var(TEXT("IntoxFamTo")))),
                FK2Arg::Named(TEXT("Alpha"), Ease),
            });
            FK2Val PlF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Lerp"), {
                FK2Arg::Named(TEXT("A"),     K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlFrom")))),
                FK2Arg::Named(TEXT("B"),     K2Ops::IntToFloat(F, F.Var(TEXT("IntoxPlTo")))),
                FK2Arg::Named(TEXT("Alpha"), Ease),
            });

            F.IfElse(F.Var(TEXT("IntoxAnimTimer")) > 0.0f, [&] {
                ApplyBothScreens(F, F.Bool(true), FamF, PlF);
            }, [&] {
                F.SelfCall(TEXT("StopIntoxGainAnim"));
            });
        });
        F.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
