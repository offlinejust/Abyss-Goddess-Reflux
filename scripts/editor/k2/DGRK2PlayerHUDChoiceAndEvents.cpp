#include "DGRK2PlayerHUDInternal.h"
#include "DGRK2DevCheats.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CommunicationComponent.h"
#include "Components/Button.h"
#include "Engine/Texture2D.h"
#include "Kismet/KismetInputLibrary.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

FK2Val ComputeRestoredChoiceGesture(FK2Builder& F) {
    FK2Val IsRO     = F.Var(TEXT("ActiveChoiceMode")) >= 5;
    FK2Val HasCards = F.Var(TEXT("LocalHandLen")) > 0;
    FK2Val RONoCard = SelectString(F, F.Var(TEXT("bHandRightHovered")), F.Str(TEXT("ChoiceHover_RightOnly")), F.Str(TEXT("ChoiceIdle_RightOnly")));
    FK2Val ROStr    = SelectString(F, HasCards, F.Str(TEXT("LeftHand_Cards")), RONoCard);
    FK2Val BothR    = SelectString(F, F.Var(TEXT("bHandRightHovered")), F.Str(TEXT("ChoiceHover_R")), F.Str(TEXT("ChoiceIdle_Both")));
    FK2Val BothL    = SelectString(F, F.Var(TEXT("bHandLeftHovered")),  F.Str(TEXT("ChoiceHover_L")), BothR);
    return StringToName(F, SelectString(F, IsRO, ROStr, BothL));
}

void EmitDeferredStandUpCheck(FK2Builder& F, UClass* BridgeClass) {
    F.Local(TEXT("L_HandledEsc"), F.Bool(false));
    F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
        F.If(F.ExtGet(Br, BridgeClass, TEXT("bHelpDrawerOpen")), [&] {
            F.CallOn(Br, BridgeClass, TEXT("CloseHelpDrawer"));
            F.Set(TEXT("L_HandledEsc"), true);
        });
    });
    F.If(!F.Var(TEXT("L_HandledEsc")), [&] {
        F.IfElse(F.Var(TEXT("bConfirmStopOpen")), [&] {
            F.SelfCall(TEXT("HandleConfirmStopNoClicked"));
        }, [&] {
            F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
                F.If(F.BoolAnd(!F.Var(TEXT("bEscStandUpPending")), F.ExtGet(Br, BridgeClass, TEXT("RepCanStandUp"))), [&] {
                    F.Set(TEXT("bEscStandUpPending"), true);
                    SetSelfTimer(F, TEXT("ExecuteDeferredStandUp"), F.Float(0.12f));
                });
            });
        });
    });
}

} // namespace

bool BuildPlayerHUDChoiceAndEvents(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
    // 1. Override ReceiveCanCloseWindow -> !bLastVisible
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(WBP, UWindowWidget::StaticClass(), TEXT("ReceiveCanCloseWindow"), Diag);
        F.Return(!F.Var(TEXT("bLastVisible")));
        F.End();
    }

    // 2. Override OnKeyDown (Escape, SpaceBar, 1..4)
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(WBP, UUserWidget::StaticClass(), TEXT("OnKeyDown"), Diag);
        FK2Val KeyVal = F.Call(UKismetInputLibrary::StaticClass(), TEXT("GetKey"), {
            FK2Arg::Named(TEXT("Input"), F.Param(TEXT("InKeyEvent"))),
        });
        auto IsKey = [&](FName KName) {
            return F.Call(UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), { KeyVal, F.Key(KName) });
        };
        auto RetHandled   = [&]() { F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Handled"))); };
        auto RetUnhandled = [&]() { F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Unhandled"))); };

        F.If(IsKey(TEXT("Escape")), [&] {
            EmitDeferredStandUpCheck(F, C.Bridge);
            RetHandled();
        });
        // Block SpaceBar & 1..4 shortcuts while Help Drawer or Stop Confirm modal is open
        F.Local(TEXT("L_ModalBlock"), F.Var(TEXT("bConfirmStopOpen")));
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.If(F.ExtGet(Br, C.Bridge, TEXT("bHelpDrawerOpen")), [&] {
                F.Set(TEXT("L_ModalBlock"), true);
            });
        });
        F.If(F.Var(TEXT("L_ModalBlock")), [&] {
            RetHandled();
        });
        F.If(F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == 4, IsKey(TEXT("SpaceBar"))), [&] {
            F.SelfCall(TEXT("HandleStopCoinClicked"));
            RetHandled();
        });

        const FName Digits[4] = { TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four") };
        for (int32 d = 0; d < 4; ++d) {
            F.If(F.BoolAnd(IsKey(Digits[d]), !F.Var(TEXT("bHandChoicePending"))), [&] {
                FK2Val Ph  = F.Var(TEXT("CachedBattlePhase"));
                FK2Val Sel = F.Var(TEXT("SelectedCardIdx"));
                if (d < 3) {
                    FK2Val GlassMode = F.BoolOr(Ph == 5, F.BoolAnd(Ph == 3, Sel >= 0));
                    F.IfElse(GlassMode, [&] {
                        F.SelfCall(TEXT("HandleGlassClicked"), { FK2Arg::Named(TEXT("GlassIdx"), F.Int(d)) });
                        RetHandled();
                    }, [&] {
                        F.If(Ph == 3, [&] {
                            F.SelfCall(TEXT("HandleCardClicked"), { FK2Arg::Named(TEXT("CardIdx"), F.Int(d)) });
                            RetHandled();
                        });
                    });
                } else {
                    F.If(F.BoolAnd(Ph == 3, Sel < 0), [&] {
                        F.SelfCall(TEXT("HandleCardClicked"), { FK2Arg::Named(TEXT("CardIdx"), F.Int(d)) });
                        RetHandled();
                    });
                }
                RetUnhandled();
            });
        }
        RetUnhandled();
        F.End();
    }

    // 3. SendChoiceHandState(GestureId)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SendChoiceHandState"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), FK2Emitter::PinName()),
        });
        F.If(F.Param(TEXT("GestureId")) != F.Var(TEXT("LastSentChoiceGesture")), [&] {
            F.Set(TEXT("LastSentChoiceGesture"), F.Param(TEXT("GestureId")));
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                F.CallOn(Br, C.Bridge, TEXT("Server_SetChoiceHandState"), {
                    FK2Arg::Named(TEXT("ChoiceGestureId"), F.Param(TEXT("GestureId"))),
                });
            });
        });
        F.End();
    }

    // 4. UpdateHandVisualState(bIsLeft)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("UpdateHandVisualState"), Diag, {
            FK2ParamSpec::In(TEXT("bIsLeft"), FK2Emitter::PinBool()),
        });
        auto BuildSide = [&](bool bLeft) {
            const FName HovV  = bLeft ? TEXT("bHandLeftHovered")  : TEXT("bHandRightHovered");
            const FName EnV   = bLeft ? TEXT("bHandLeftEnabled")  : TEXT("bHandRightEnabled");
            const FName CoinV = bLeft ? TEXT("bHandLeftUseCoin")  : TEXT("bHandRightUseCoin");
            const FName ObiV  = bLeft ? TEXT("ImgObiLeft")        : TEXT("ImgObiRight");
            const FName VisV  = bLeft ? TEXT("VisualHandLeft")    : TEXT("VisualHandRight");
            const FName BtnV  = bLeft ? TEXT("BtnHandLeft")       : TEXT("BtnHandRight");
            const FName TxtV  = bLeft ? TEXT("TxtHandLeft")       : TEXT("TxtHandRight");
            const FName CTxtV = bLeft ? TEXT("TxtCoinLeft")       : TEXT("TxtCoinRight");
            const TCHAR* N1W  = bLeft ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L")
                                      : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R");
            const TCHAR* N2W  = bLeft ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_2W_L.T_DGR_HandObi_Normal_2W_L")
                                      : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_2W_R.T_DGR_HandObi_Normal_2W_R");
            const TCHAR* F1W  = bLeft ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L")
                                      : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R");
            const TCHAR* F2W  = bLeft ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_2W_L.T_DGR_HandObi_Focus_2W_L")
                                      : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_2W_R.T_DGR_HandObi_Focus_2W_R");

            FK2Val NormP = SelectString(F, F.Var(CoinV), F.Str(N2W), F.Str(N1W));
            FK2Val FocP  = SelectString(F, F.Var(CoinV), F.Str(F2W), F.Str(F1W));
            SetImageFromPath(F, ObiV, SelectString(F, F.Var(HovV), FocP, NormP));

            FK2Val Sz = MakeVector2D(F,
                SelectFloat(F, F.Var(CoinV), F.Float(504.0f), F.Float(496.0f)),
                SelectFloat(F, F.Var(CoinV), F.Float(175.0f), F.Float(113.0f)));
            F.CallOn(F.Var(ObiV), UImage::StaticClass(), TEXT("SetBrushSize"), { FK2Arg::Named(TEXT("DesiredSize"), Sz) });
            SetWidgetEnabled(F, BtnV, F.Var(EnV));
            F.CallOn(F.Var(VisV), UWidget::StaticClass(), TEXT("SetRenderOpacity"), {
                FK2Arg::Named(TEXT("InOpacity"), SelectFloat(F, F.Var(EnV), F.Float(1.0f), F.Float(0.7f))),
            });
            F.IfElse(F.Var(HovV), [&] {
                FK2Val DarkC = MakeLinearColor(F, 0.009721f, 0.006995f, 0.009721f, 1.0f);
                SetTextColor(F, TxtV,  DarkC);
                SetTextColor(F, CTxtV, DarkC);
            }, [&] {
                SetTextColor(F, TxtV,  MakeLinearColor(F, 1.0f, 1.0f, 1.0f, 1.0f));
                SetTextColor(F, CTxtV, MakeLinearColor(F, 1.0f, 0.0f, 0.102241f, 1.0f));
            });
        };
        F.IfElse(F.Param(TEXT("bIsLeft")), [&] { BuildSide(true); }, [&] { BuildSide(false); });
        F.End();
    }

    // 5. SyncChoiceModeUI()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SyncChoiceModeUI"), Diag);
        F.Local(TEXT("L_OldMode"), FK2Emitter::PinInt());
        F.Local(TEXT("L_NewMode"), FK2Emitter::PinInt());

        F.If(!F.Var(TEXT("bHandChoicePending")), [&] {
            F.Set(TEXT("L_OldMode"), F.Var(TEXT("ActiveChoiceMode")));
            FK2Val Ph = F.Var(TEXT("CachedBattlePhase"));
            FK2Val M = SelectInt(F, Ph == 3, F.Int(5), F.Int(0));
            M = SelectInt(F, F.Var(TEXT("bDiscardMode")),     F.Int(6), M);
            M = SelectInt(F, Ph == 13,                        F.Int(4), M);
            M = SelectInt(F, Ph == 10,                        F.Int(3), M);
            M = SelectInt(F, Ph == 1,                         F.Int(2), M);
            M = SelectInt(F, F.Var(TEXT("bConfirmStopOpen")), F.Int(1), M);
            M = SelectInt(F, F.Var(TEXT("bLastVisible")),     M, F.Int(0));
            F.Set(TEXT("L_NewMode"), M);
            F.Set(TEXT("ActiveChoiceMode"), F.Var(TEXT("L_NewMode")));

            FK2Val NM = F.Var(TEXT("L_NewMode"));
            FK2Val ShowL = F.BoolAnd(NM >= 1, NM <= 4);
            SetWidgetVisibilityIf(F, TEXT("BoxHandChoiceLeft"),  ShowL);
            SetWidgetVisibilityIf(F, TEXT("BoxHandChoiceRight"), NM > 0);

            FK2Val IsM2 = NM == 2;
            FK2Val IsM3 = NM == 3;
            FK2Val LeftCoin = F.BoolOr(IsM2, IsM3);
            F.Set(TEXT("bHandLeftUseCoin"),  LeftCoin);
            F.Set(TEXT("bHandRightUseCoin"), false);
            SetWidgetVisibilityIf(F, TEXT("BoxCoinLeft"), LeftCoin, ESlateVisibility::HitTestInvisible);
            SetWidgetVisibility(F, TEXT("BoxCoinRight"), ESlateVisibility::Collapsed);
            F.Set(TEXT("bHandChoiceIsNoLoop"),   LeftCoin);
            F.Set(TEXT("bHandChoiceMuteLeftSE"), IsM3);

            FK2Val LStr = SelectString(F, NM == 4, F.Var(TEXT("CachedDrawContinueLaterLabel")), F.Str(TEXT("")));
            LStr = SelectString(F, NM == 3, F.Var(TEXT("CachedRerollRuleLabel")),  LStr);
            LStr = SelectString(F, NM == 2, F.Var(TEXT("CachedRerollBoardLabel")), LStr);
            LStr = SelectString(F, NM == 1, F.Var(TEXT("CachedConfirmNoLabel")),   LStr);
            SetTextBlockString(F, TEXT("TxtHandLeft"), LStr);

            FK2Val RStr = SelectString(F, NM == 6, F.Var(TEXT("CachedDiscardLabel")),     F.Str(TEXT("")));
            RStr = SelectString(F, NM == 5, F.Var(TEXT("CachedPickShotLabel")),    RStr);
            RStr = SelectString(F, NM == 4, F.Var(TEXT("CachedDrawRestartLabel")), RStr);
            RStr = SelectString(F, NM == 3, F.Var(TEXT("CachedAcceptRuleLabel")),  RStr);
            RStr = SelectString(F, NM == 2, F.Var(TEXT("CachedPlayBoardLabel")),   RStr);
            RStr = SelectString(F, NM == 1, F.Var(TEXT("CachedConfirmYesLabel")),  RStr);
            SetTextBlockString(F, TEXT("TxtHandRight"), RStr);

            FK2Val CostI = SelectInt(F, NM == 3, F.Var(TEXT("CachedRuleChangeCost")), F.Var(TEXT("CachedRerollCost")));
            SetTextBlockString(F, TEXT("TxtCoinLeft"), IntToString(F, CostI));

            FK2Val EnL = SelectBool(F, NM == 4, F.Bool(true), F.Bool(false));
            EnL = SelectBool(F, NM == 3, F.Var(TEXT("bCachedCanAffordRuleRR")),  EnL);
            EnL = SelectBool(F, NM == 2, F.Var(TEXT("bCachedCanAffordBoardRR")), EnL);
            EnL = SelectBool(F, NM == 1, F.Bool(true), EnL);
            FK2Val EnR = SelectBool(F, NM == 6, F.Var(TEXT("bCachedCanConfirmDiscard")), F.Bool(true));
            F.Set(TEXT("bHandLeftEnabled"),  EnL);
            F.Set(TEXT("bHandRightEnabled"), EnR);

            FK2Val HasCardsNow = F.Var(TEXT("LocalHandLen")) > 0;
            FK2Val CardPoseChg = F.BoolAnd(NM >= 5, HasCardsNow != F.Var(TEXT("bLastHandHasCards")));
            FK2Val NeedRevive  = F.BoolAnd(NM > 0, F.Var(TEXT("LastSentChoiceGesture")) == FName(NAME_None));
            F.Local(TEXT("L_AnyChg"), F.BoolOr(F.BoolOr(NM != F.Var(TEXT("L_OldMode")), CardPoseChg), NeedRevive));
            F.Set(TEXT("bLastHandHasCards"), HasCardsNow);

            F.If(F.Var(TEXT("L_AnyChg")), [&] {
                F.Set(TEXT("bHandLeftHovered"),    false);
                F.Set(TEXT("bHandRightHovered"),   false);
                F.Set(TEXT("HandLeftHoverAlpha"),  0.0f);
                F.Set(TEXT("HandRightHoverAlpha"), 0.0f);

                F.IfElse(NM == 0, [&] {
                    F.Set(TEXT("bNoGestureLock"), false);
                    F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), F.Name(NAME_None)) });
                }, [&] {
                    F.IfElse(F.Var(TEXT("L_OldMode")) == 0, [&] {
                        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("ChoiceEnter"))) });
                        SetSelfTimer(F, TEXT("FinishChoiceEnterAnim"), F.Float(0.50f));
                    }, [&] {
                        FK2Val Mode5Nm = SelectString(F, F.Var(TEXT("bLastHandHasCards")), F.Str(TEXT("LeftHand_Cards")), F.Str(TEXT("ChoiceIdle_RightOnly")));
                        FK2Val IdleStr = SelectString(F, NM >= 5, Mode5Nm, F.Str(TEXT("ChoiceIdle_Both")));
                        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), StringToName(F, IdleStr)) });
                    });
                });
            });

            F.SelfCall(TEXT("UpdateHandVisualState"), { FK2Arg::Named(TEXT("bIsLeft"), F.Bool(true)) });
            F.SelfCall(TEXT("UpdateHandVisualState"), { FK2Arg::Named(TEXT("bIsLeft"), F.Bool(false)) });
        });
        F.End();
    }

    // 6. Hand Hover/Unhover handlers + FlushHandHoverState
    auto AddHandHover = [&](bool bLeft, bool bHover) {
        const TCHAR* FnN = bLeft ? (bHover ? TEXT("HandleHandLeftHovered")  : TEXT("HandleHandLeftUnhovered"))
                                 : (bHover ? TEXT("HandleHandRightHovered") : TEXT("HandleHandRightUnhovered"));
        const FName HovV = bLeft ? TEXT("bHandLeftHovered") : TEXT("bHandRightHovered");
        const FName EnV  = bLeft ? TEXT("bHandLeftEnabled") : TEXT("bHandRightEnabled");
        FK2Builder F = FK2Builder::BeginFunction(WBP, FnN, Diag);
        F.If(!F.Var(TEXT("bHandChoicePending")), [&] {
            FK2Val ModeOk = bLeft
                ? F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) >= 1, F.Var(TEXT("ActiveChoiceMode")) <= 4)
                : (F.Var(TEXT("ActiveChoiceMode")) > 0);
            FK2Val Cond = bHover ? F.BoolAnd(ModeOk, F.Var(EnV)) : ModeOk;
            F.If(Cond, [&] {
                F.Set(HovV, bHover);
                F.SelfCall(TEXT("UpdateHandVisualState"), { FK2Arg::Named(TEXT("bIsLeft"), F.Bool(bLeft)) });
                if (bHover) PlayHUDClickSE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FocusHand.SW_DGR_FocusHand"));
                SetSelfTimer(F, TEXT("FlushHandHoverState"), F.Float(0.025f));
            });
        });
        F.End();
    };
    AddHandHover(true, true);
    AddHandHover(true, false);
    AddHandHover(false, true);
    AddHandHover(false, false);

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("FlushHandHoverState"), Diag);
        FK2Val Allow = Ev.BoolAnd(Ev.BoolAnd(!Ev.Var(TEXT("bHandChoicePending")), !Ev.Var(TEXT("bNoGestureLock"))),
                                  Ev.Var(TEXT("ActiveChoiceMode")) > 0);
        Ev.If(Allow, [&] {
            Ev.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), ComputeRestoredChoiceGesture(Ev)) });
        });
        Ev.End();
    }

    // 7. HandleHandLeftClicked()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleHandLeftClicked"), Diag);
        FK2Val InRL = F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) >= 1, F.Var(TEXT("ActiveChoiceMode")) <= 4);
        F.If(F.BoolAnd(!F.Var(TEXT("bHandChoicePending")), F.BoolAnd(InRL, F.Var(TEXT("bHandLeftEnabled")))), [&] {
            F.Set(TEXT("bNoGestureLock"), true);
            F.If(!F.Var(TEXT("bHandChoiceMuteLeftSE")), [&] {
                PlayHUDClickSE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"));
            });
            SetSelfTimer(F, TEXT("PlayDelayedClickLeft2"), F.Float(0.16f));
            FK2Val NoStr = SelectString(F, F.Var(TEXT("bHandChoiceIsNoLoop")), F.Str(TEXT("ChoiceNo_Loop_L")), F.Str(TEXT("ChoiceNo_L")));
            F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), StringToName(F, NoStr)) });
            SetSelfTimer(F, TEXT("RestoreChoiceIdleAfterNoLoop"),
                SelectFloat(F, F.Var(TEXT("bHandChoiceIsNoLoop")), F.Float(0.85f), F.Float(0.60f)));

            FK2Val M = F.Var(TEXT("ActiveChoiceMode"));
            F.IfElse(M == 1, [&] { F.SelfCall(TEXT("HandleConfirmStopNoClicked")); }, [&] {
                F.IfElse(M == 2, [&] { F.SelfCall(TEXT("HandleRerollClicked")); }, [&] {
                    F.IfElse(M == 3, [&] { F.SelfCall(TEXT("HandleRerollRuleClicked")); }, [&] {
                        F.If(M == 4, [&] { F.SelfCall(TEXT("HandleDrawContinueLaterClicked")); });
                    });
                });
            });
        });
        F.End();
    }

    // 8. FinishHandRightChoice() & 9. PlayRightHandSnapConfirm() & 10. HandleHandRightClicked()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("FinishHandRightChoice"), Diag);
        F.Local(TEXT("L_ClickMode"), F.Var(TEXT("PendingHandChoiceMode")));
        F.Set(TEXT("bHandChoicePending"),    false);
        F.Set(TEXT("PendingHandChoiceMode"), 0);
        F.Set(TEXT("LastSentChoiceGesture"), FName(NAME_None));
        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
            F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), { FK2Arg::Named(TEXT("bHidden"), F.Bool(false)) });
        });

        F.If(F.BoolAnd(F.Var(TEXT("L_ClickMode")) == F.Var(TEXT("ActiveChoiceMode")), F.Var(TEXT("bLastVisible"))), [&] {
            FK2Val M = F.Var(TEXT("L_ClickMode"));
            F.IfElse(M == 1, [&] { F.SelfCall(TEXT("HandleConfirmStopYesClicked")); }, [&] {
                F.IfElse(M == 2, [&] { F.SelfCall(TEXT("HandlePlayBoardClicked")); }, [&] {
                    F.IfElse(M == 3, [&] { F.SelfCall(TEXT("HandleAcceptRuleClicked")); }, [&] {
                        F.IfElse(M == 4, [&] { F.SelfCall(TEXT("HandleDrawRestartClicked")); }, [&] {
                            F.IfElse(M == 5, [&] { F.SelfCall(TEXT("HandleProceedGlassClicked")); }, [&] {
                                F.If(M == 6, [&] { F.SelfCall(TEXT("HandleConfirmDiscardClicked")); });
                            });
                        });
                    });
                });
            });
        });
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        SetSelfTimer(F, TEXT("FlushHandHoverState"), F.Float(0.05f));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("PlayRightHandSnapConfirm"), Diag);
        PlayHUDClickSE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"));
        SetSelfTimer(F, TEXT("PlayDelayedClickRight2"), F.Float(0.24f));
        FK2Val YesStr = SelectString(F, F.Var(TEXT("PendingHandChoiceMode")) >= 5, F.Str(TEXT("ChoiceYes_RightOnly")), F.Str(TEXT("ChoiceYes_R")));
        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), StringToName(F, YesStr)) });
        SetSelfTimer(F, TEXT("FinishHandRightChoice"), F.Float(0.72f));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleHandRightClicked"), Diag);
        F.If(F.BoolAnd(!F.Var(TEXT("bHandChoicePending")), F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) > 0, F.Var(TEXT("bHandRightEnabled")))), [&] {
            F.Set(TEXT("bHandChoicePending"),    true);
            F.Set(TEXT("PendingHandChoiceMode"), F.Var(TEXT("ActiveChoiceMode")));
            F.IfElse(F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) >= 5, F.Var(TEXT("LocalHandLen")) > 0), [&] {
                F.Set(TEXT("bCardPickActive"),     false);
                F.Set(TEXT("LocalHoveredCardIdx"), -1);
                F.SelfCall(TEXT("UpdateCardTooltip"));
                F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                    F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), { FK2Arg::Named(TEXT("bHidden"), F.Bool(true)) });
                });
                SetSelfTimer(F, TEXT("PlayRightHandSnapConfirm"), F.Float(0.15f));
            }, [&] {
                F.SelfCall(TEXT("PlayRightHandSnapConfirm"));
            });
        });
        F.End();
    }

    // 11. EventGraph button bindings (live widgets only) & timer callbacks
    struct FBtnBind { const TCHAR* Btn; const TCHAR* Del; const TCHAR* Ev; const TCHAR* Fn; };
    const FBtnBind Binds[] = {
        { TEXT("BtnStandUp"),          TEXT("OnClicked"),   TEXT("OnClick_StandUp"),     TEXT("HandleStandUpClicked") },
        { TEXT("BtnStopGame"),         TEXT("OnClicked"),   TEXT("OnClick_StopGame"),    TEXT("HandleStopGameClicked") },
        { TEXT("BtnHelpInfo"),         TEXT("OnClicked"),   TEXT("OnClick_HelpInfo"),    TEXT("HandleHelpInfoClicked") },
        { TEXT("BtnStopCoin"),         TEXT("OnClicked"),   TEXT("OnClick_StopCoin"),    TEXT("HandleStopCoinClicked") },
        { TEXT("BtnWorldPickCatcher"), TEXT("OnClicked"),   TEXT("OnClick_WorldPick"),   TEXT("HandleWorldPickClicked") },
        { TEXT("BtnHandLeft"),         TEXT("OnHovered"),   TEXT("OnHover_HandLeft"),    TEXT("HandleHandLeftHovered") },
        { TEXT("BtnHandLeft"),         TEXT("OnUnhovered"), TEXT("OnUnhover_HandLeft"),  TEXT("HandleHandLeftUnhovered") },
        { TEXT("BtnHandLeft"),         TEXT("OnClicked"),   TEXT("OnClick_HandLeft"),    TEXT("HandleHandLeftClicked") },
        { TEXT("BtnHandRight"),        TEXT("OnHovered"),   TEXT("OnHover_HandRight"),   TEXT("HandleHandRightHovered") },
        { TEXT("BtnHandRight"),        TEXT("OnUnhovered"), TEXT("OnUnhover_HandRight"), TEXT("HandleHandRightUnhovered") },
        { TEXT("BtnHandRight"),        TEXT("OnClicked"),   TEXT("OnClick_HandRight"),   TEXT("HandleHandRightClicked") },
    };
    for (const FBtnBind& B : Binds) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, B.Ev, Diag);
        Ev.SelfCall(B.Fn);
        Ev.End();
    }
    {
        FK2Builder E1 = FK2Builder::BeginCustomEvent(WBP, TEXT("PlayDelayedClickLeft2"), Diag);
        PlayHUDClickSE(E1, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickLeftHand2.SW_DGR_ClickLeftHand2"));
        E1.End();

        FK2Builder E2 = FK2Builder::BeginCustomEvent(WBP, TEXT("PlayDelayedClickRight2"), Diag);
        PlayHUDClickSE(E2, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickRightHand2.SW_DGR_ClickRightHand2"));
        E2.End();
    }
    auto AddIdleRestore = [&](const TCHAR* EvName, bool bReleaseNoLock) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        if (bReleaseNoLock) Ev.Set(TEXT("bNoGestureLock"), false);
        Ev.If(Ev.BoolAnd(!Ev.Var(TEXT("bHandChoicePending")), Ev.Var(TEXT("ActiveChoiceMode")) > 0), [&] {
            Ev.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), ComputeRestoredChoiceGesture(Ev)) });
        });
        Ev.End();
    };
    AddIdleRestore(TEXT("FinishChoiceEnterAnim"), false);
    AddIdleRestore(TEXT("RestoreChoiceIdleAfterNoLoop"), true);
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("ExecuteDeferredStandUp"), Diag);
        Ev.Set(TEXT("bEscStandUpPending"), false);
        Ev.SelfCall(TEXT("HandleStandUpClicked"));
        Ev.End();
    }

    // 12. ReceiveCloseCommand (ESC via UWindowWidget)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("ReceiveCloseCommand"), Diag);
        Ev.Call(UWindowWidget::StaticClass(), TEXT("ConsumeCommand"));
        EmitDeferredStandUpCheck(Ev, C.Bridge);
        Ev.End();
    }

    // Async preload Pukey Kiss 4K SubUV pages on HUD Construct so playback never hitches mid-cutscene
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandlePukeyPage1Loaded"), Diag, {
            FK2ParamSpec::In(TEXT("Loaded"), FK2Emitter::PinObject(UObject::StaticClass())),
        });
        Ev.TryCast(Ev.Param(TEXT("Loaded")), UTexture2D::StaticClass(), [&](const FK2Val& Tex) {
            Ev.Set(TEXT("CachedPukeyTex1"), Tex);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandlePukeyPage0Loaded"), Diag, {
            FK2ParamSpec::In(TEXT("Loaded"), FK2Emitter::PinObject(UObject::StaticClass())),
        });
        Ev.TryCast(Ev.Param(TEXT("Loaded")), UTexture2D::StaticClass(), [&](const FK2Val& Tex) {
            Ev.Set(TEXT("CachedPukeyTex0"), Tex);
        });
        Ev.AsyncLoadAsset(Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page1.T_DGR_PukeyKiss_Page1")), TEXT("HandlePukeyPage1Loaded"));
        Ev.End();
    }

    // 13. Event Construct (bind live buttons + native Cyrillic font + coin icons + dwarf subtitle hook)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        for (const FBtnBind& B : Binds) {
            Ev.BindDelegate(Ev.Var(B.Btn), UButton::StaticClass(), B.Del, B.Ev);
        }
        Ev.BindDelegate(Ev.Var(TEXT("BtnPouredBeers")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnClick_PouredBeersToggle"));
        BindDevCheatEventsInHUDConstruct(Ev);
        EmitConstructFonts(Ev, {
            { TEXT("TxtPhaseHint"), 15 }, { TEXT("TxtStandUp"), 15 }, { TEXT("TxtStopGame"), 15 },
            { TEXT("TxtConfirmStop"), 24 }, { TEXT("TxtStopCoin"), 18 },
            { TEXT("TxtSuggestedRule"), 18 }, { TEXT("TxtSuggestedRuleDesc"), 14 },
            { TEXT("TxtCardTooltipTitle"), 16 }, { TEXT("TxtCardTooltipDesc"), 13 },
            { TEXT("TxtCardHoverCost"), 20 },
            { TEXT("TxtGlassTipBeerName"), 16 }, { TEXT("TxtGlassTipBeerAlc"), 16 },
            { TEXT("TxtGlassTipBeerDesc"), 13 }, { TEXT("TxtGlassTipCardName"), 14 }, { TEXT("TxtGlassTipCardDesc"), 12 },
            { TEXT("TxtPouredBeersBtn"), 14 }, { TEXT("TxtPouredBeersTitle"), 14 }, { TEXT("TxtPouredBeersNote"), 12 },
            { TEXT("TxtPouredBeerName0"), 13 }, { TEXT("TxtPouredBeerName1"), 13 }, { TEXT("TxtPouredBeerName2"), 13 },
            { TEXT("TxtPouredBeerAlc0"), 14 }, { TEXT("TxtPouredBeerAlc1"), 14 }, { TEXT("TxtPouredBeerAlc2"), 14 },
            { TEXT("TxtHandLeft"), 27 }, { TEXT("TxtHandRight"), 27 },
            { TEXT("TxtCoinLeft"), 28 }, { TEXT("TxtCoinRight"), 28 },
        }, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        SetImageFromPath(Ev, TEXT("ImgCoinLeft"),    Ev.Str(TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin")));
        SetImageFromPath(Ev, TEXT("ImgCoinRight"),   Ev.Str(TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin")));
        SetImageFromPath(Ev, TEXT("ImgHelpBtnIcon"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon")));
        Ev.AsyncLoadAsset(Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page0.T_DGR_PukeyKiss_Page0")), TEXT("HandlePukeyPage0Loaded"));
        Ev.End();
    }

    // 14. Event Tick (hand hover lift + Pukey Kiss 1P video + 3D raycast hover sync + Trick Tax badge projection)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            Ev.SelfCall(TEXT("TickPukeyKissVideo"), {
                FK2Arg::Named(TEXT("DeltaSeconds"), Ev.Param(TEXT("InDeltaTime"))),
            });
            auto HoverLift = [&](FName HovV, FName AlphaV, FName VisV) {
                FK2Val Tgt = SelectFloat(Ev, Ev.Var(HovV), Ev.Float(1.0f), Ev.Float(0.0f));
                FK2Val Interp = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
                    FK2Arg::Named(TEXT("Current"),     Ev.Var(AlphaV)),
                    FK2Arg::Named(TEXT("Target"),      Tgt),
                    FK2Arg::Named(TEXT("DeltaTime"),   Ev.Param(TEXT("InDeltaTime"))),
                    FK2Arg::Named(TEXT("InterpSpeed"), Ev.Float(4.0f)),
                });
                Ev.Set(AlphaV, Interp);
                Ev.CallOn(Ev.Var(VisV), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
                    FK2Arg::Named(TEXT("Translation"), MakeVector2D(Ev, Ev.Float(0.0f), Ev.Var(AlphaV) * -60.0f)),
                });
            };
            HoverLift(TEXT("bHandLeftHovered"),  TEXT("HandLeftHoverAlpha"),  TEXT("VisualHandLeft"));
            HoverLift(TEXT("bHandRightHovered"), TEXT("HandRightHoverAlpha"), TEXT("VisualHandRight"));

            FK2Val HelpOpen = Ev.Bool(false);
            Ev.Local(TEXT("L_HelpOpen"), HelpOpen);
            Ev.TryCast(Ev.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                Ev.Set(TEXT("L_HelpOpen"), Ev.ExtGet(Br, C.Bridge, TEXT("bHelpDrawerOpen")));
            });
            Ev.If(Ev.BoolAnd(!Ev.Var(TEXT("bConfirmStopOpen")), !Ev.Var(TEXT("L_HelpOpen"))), [&] {
                FK2Val OutG, OutC;
                Ev.SelfCall(TEXT("RaycastWorldTargets"), {
                    FK2Arg::Out(OutG, TEXT("OutGlassIdx")),
                    FK2Arg::Out(OutC, TEXT("OutCardIdx")),
                });
                Ev.Local(TEXT("L_TickG"), OutG);
                Ev.Local(TEXT("L_TickC"), OutC);

                Ev.If(Ev.Var(TEXT("L_TickG")) != Ev.Var(TEXT("LocalHoveredGlassIdx")), [&] {
                    Ev.IfElse(Ev.Var(TEXT("L_TickG")) >= 0, [&] {
                        Ev.SelfCall(TEXT("HandleGlassHovered"), { FK2Arg::Named(TEXT("GlassIdx"), Ev.Var(TEXT("L_TickG"))) });
                    }, [&] {
                        Ev.SelfCall(TEXT("HandleGlassUnhovered"), { FK2Arg::Named(TEXT("GlassIdx"), Ev.Var(TEXT("LocalHoveredGlassIdx"))) });
                    });
                });
                Ev.If(Ev.Var(TEXT("L_TickC")) != Ev.Var(TEXT("LocalHoveredCardIdx")), [&] {
                    Ev.Set(TEXT("LocalHoveredCardIdx"), Ev.Var(TEXT("L_TickC")));
                    Ev.SelfCall(TEXT("SyncShotGlassCardHighlights"));
                    Ev.SelfCall(TEXT("UpdateCardTooltip"));
                });
                Ev.SelfCall(TEXT("UpdateCardHoverCostBadge"));
            });
        });
        Ev.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
