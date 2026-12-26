#include "DGRK2PlayerHUDInternal.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CommunicationComponent.h"
#include "Components/Button.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/KismetInputLibrary.h"
#include "WindowWidget.h"

namespace DGRK2 {
namespace {

FK2Val ComputeRestoredChoiceGesture(FK2Builder& F) {
    FK2Val IsRO     = F.Var(TEXT("ActiveChoiceMode")) >= F.Int(5);
    FK2Val HasCards = F.Var(TEXT("LocalHandLen")) > F.Int(0);
    FK2Val RONoCard = HUDSelStr(F, F.Var(TEXT("bHandRightHovered")), F.Str(TEXT("ChoiceHover_RightOnly")), F.Str(TEXT("ChoiceIdle_RightOnly")));
    FK2Val ROStr    = HUDSelStr(F, HasCards, F.Str(TEXT("LeftHand_Cards")), RONoCard);
    FK2Val BothR    = HUDSelStr(F, F.Var(TEXT("bHandRightHovered")), F.Str(TEXT("ChoiceHover_R")), F.Str(TEXT("ChoiceIdle_Both")));
    FK2Val BothL    = HUDSelStr(F, F.Var(TEXT("bHandLeftHovered")),  F.Str(TEXT("ChoiceHover_L")), BothR);
    FK2Val FinalStr = HUDSelStr(F, IsRO, ROStr, BothL);
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { FinalStr });
}

void EmitDeferredStandUpCheck(FK2Builder& F, UClass* BridgeClass) {
    F.IfElse(F.Var(TEXT("bConfirmStopOpen")), [&] {
        F.SelfCall(TEXT("HandleConfirmStopNoClicked"));
    }, [&] {
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            F.If(F.BoolAnd(!F.Var(TEXT("bEscStandUpPending")), F.ExtGet(Br, BridgeClass, TEXT("RepCanStandUp"))), [&] {
                F.Set(TEXT("bEscStandUpPending"), F.Bool(true));
                HUDSetTimer(F, TEXT("ExecuteDeferredStandUp"), F.Float(0.12f));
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
        F.If(F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == F.Int(4), IsKey(TEXT("SpaceBar"))), [&] {
            F.SelfCall(TEXT("HandleStopCoinClicked"));
            RetHandled();
        });

        const FName Digits[4] = { TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four") };
        for (int32 d = 0; d < 4; ++d) {
            F.If(IsKey(Digits[d]), [&] {
                FK2Val Ph  = F.Var(TEXT("CachedBattlePhase"));
                FK2Val Sel = F.Var(TEXT("SelectedCardIdx"));
                if (d < 3) {
                    FK2Val GlassMode = F.BoolOr(Ph == F.Int(5), F.BoolAnd(Ph == F.Int(3), Sel >= F.Int(0)));
                    F.IfElse(GlassMode, [&] {
                        F.SelfCall(TEXT("HandleGlassClicked"), { FK2Arg::Named(TEXT("GlassIdx"), F.Int(d)) });
                        RetHandled();
                    }, [&] {
                        F.If(Ph == F.Int(3), [&] {
                            F.SelfCall(TEXT("HandleCardClicked"), { FK2Arg::Named(TEXT("CardIdx"), F.Int(d)) });
                            RetHandled();
                        });
                    });
                } else {
                    F.If(F.BoolAnd(Ph == F.Int(3), Sel < F.Int(0)), [&] {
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

            FK2Val NormP = HUDSelStr(F, F.Var(CoinV), F.Str(N2W), F.Str(N1W));
            FK2Val FocP  = HUDSelStr(F, F.Var(CoinV), F.Str(F2W), F.Str(F1W));
            HUDSetImgPath(F, ObiV, HUDSelStr(F, F.Var(HovV), FocP, NormP));

            FK2Val Sz = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), {
                FK2Arg::Named(TEXT("X"), HUDSelFlt(F, F.Var(CoinV), F.Float(504.0f), F.Float(496.0f))),
                FK2Arg::Named(TEXT("Y"), HUDSelFlt(F, F.Var(CoinV), F.Float(175.0f), F.Float(113.0f))),
            });
            F.CallOn(F.Var(ObiV), UImage::StaticClass(), TEXT("SetBrushSize"), { FK2Arg::Named(TEXT("DesiredSize"), Sz) });
            HUDSetEnabled(F, BtnV, F.Var(EnV));
            F.CallOn(F.Var(VisV), UWidget::StaticClass(), TEXT("SetRenderOpacity"), {
                FK2Arg::Named(TEXT("InOpacity"), HUDSelFlt(F, F.Var(EnV), F.Float(1.0f), F.Float(0.7f))),
            });
            F.IfElse(F.Var(HovV), [&] {
                HUDSetTextColor(F, TxtV,  0.009721f, 0.006995f, 0.009721f, 1.0f);
                HUDSetTextColor(F, CTxtV, 0.009721f, 0.006995f, 0.009721f, 1.0f);
            }, [&] {
                HUDSetTextColor(F, TxtV,  1.0f, 1.0f, 1.0f, 1.0f);
                HUDSetTextColor(F, CTxtV, 1.0f, 0.0f, 0.102241f, 1.0f);
            });
        };
        F.IfElse(F.Param(TEXT("bIsLeft")), [&] { BuildSide(true); }, [&] { BuildSide(false); });
        F.End();
    }

    // 5. SyncChoiceModeUI()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SyncChoiceModeUI"), Diag);
        F.DeclareLocal(TEXT("L_OldMode"), FK2Emitter::PinInt());
        F.DeclareLocal(TEXT("L_NewMode"), FK2Emitter::PinInt());

        F.If(!F.Var(TEXT("bHandChoicePending")), [&] {
            F.Set(TEXT("L_OldMode"), F.Var(TEXT("ActiveChoiceMode")));
            FK2Val Ph = F.Var(TEXT("CachedBattlePhase"));
            FK2Val M = HUDSelInt(F, Ph == F.Int(3), F.Int(5), F.Int(0));
            M = HUDSelInt(F, F.Var(TEXT("bDiscardMode")),     F.Int(6), M);
            M = HUDSelInt(F, Ph == F.Int(13),                 F.Int(4), M);
            M = HUDSelInt(F, Ph == F.Int(10),                 F.Int(3), M);
            M = HUDSelInt(F, Ph == F.Int(1),                  F.Int(2), M);
            M = HUDSelInt(F, F.Var(TEXT("bConfirmStopOpen")), F.Int(1), M);
            M = HUDSelInt(F, F.Var(TEXT("bLastVisible")),     M, F.Int(0));
            F.Set(TEXT("L_NewMode"), M);
            F.Set(TEXT("ActiveChoiceMode"), F.Var(TEXT("L_NewMode")));

            FK2Val NM = F.Var(TEXT("L_NewMode"));
            FK2Val ShowL = F.Call(UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), {
                FK2Arg::Named(TEXT("Value"), NM), FK2Arg::Named(TEXT("Min"), F.Int(1)), FK2Arg::Named(TEXT("Max"), F.Int(4)),
            });
            HUDSetVisCond(F, TEXT("BoxHandChoiceLeft"),  ShowL,          ESlateVisibility::SelfHitTestInvisible, ESlateVisibility::Collapsed);
            HUDSetVisCond(F, TEXT("BoxHandChoiceRight"), NM > F.Int(0),  ESlateVisibility::SelfHitTestInvisible, ESlateVisibility::Collapsed);

            FK2Val IsM2 = NM == F.Int(2);
            FK2Val IsM3 = NM == F.Int(3);
            FK2Val LeftCoin = F.BoolOr(IsM2, IsM3);
            F.Set(TEXT("bHandLeftUseCoin"),  LeftCoin);
            F.Set(TEXT("bHandRightUseCoin"), F.Bool(false));
            HUDSetVisCond(F, TEXT("BoxCoinLeft"), LeftCoin, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
            HUDSetVis(F, TEXT("BoxCoinRight"), ESlateVisibility::Collapsed);
            F.Set(TEXT("bHandChoiceIsNoLoop"),   LeftCoin);
            F.Set(TEXT("bHandChoiceMuteLeftSE"), IsM3);

            FK2Val LStr = HUDSelStr(F, NM == F.Int(4), F.Var(TEXT("CachedDrawContinueLaterLabel")), F.Str(TEXT("")));
            LStr = HUDSelStr(F, NM == F.Int(3), F.Var(TEXT("CachedRerollRuleLabel")),  LStr);
            LStr = HUDSelStr(F, NM == F.Int(2), F.Var(TEXT("CachedRerollBoardLabel")), LStr);
            LStr = HUDSelStr(F, NM == F.Int(1), F.Var(TEXT("CachedConfirmNoLabel")),   LStr);
            HUDSetTB(F, TEXT("TxtHandLeft"), LStr);

            FK2Val RStr = HUDSelStr(F, NM == F.Int(6), F.Var(TEXT("CachedDiscardLabel")),     F.Str(TEXT("")));
            RStr = HUDSelStr(F, NM == F.Int(5), F.Var(TEXT("CachedPickShotLabel")),    RStr);
            RStr = HUDSelStr(F, NM == F.Int(4), F.Var(TEXT("CachedDrawRestartLabel")), RStr);
            RStr = HUDSelStr(F, NM == F.Int(3), F.Var(TEXT("CachedAcceptRuleLabel")),  RStr);
            RStr = HUDSelStr(F, NM == F.Int(2), F.Var(TEXT("CachedPlayBoardLabel")),   RStr);
            RStr = HUDSelStr(F, NM == F.Int(1), F.Var(TEXT("CachedConfirmYesLabel")),  RStr);
            HUDSetTB(F, TEXT("TxtHandRight"), RStr);

            FK2Val CostI = HUDSelInt(F, NM == F.Int(3), F.Var(TEXT("CachedRuleChangeCost")), F.Var(TEXT("CachedRerollCost")));
            HUDSetTB(F, TEXT("TxtCoinLeft"), HUDI2S(F, CostI));

            FK2Val EnL = HUDSelBool(F, NM == F.Int(4), F.Bool(true), F.Bool(false));
            EnL = HUDSelBool(F, NM == F.Int(3), F.Var(TEXT("bCachedCanAffordRuleRR")),  EnL);
            EnL = HUDSelBool(F, NM == F.Int(2), F.Var(TEXT("bCachedCanAffordBoardRR")), EnL);
            EnL = HUDSelBool(F, NM == F.Int(1), F.Bool(true), EnL);
            FK2Val EnR = HUDSelBool(F, NM == F.Int(6), F.Var(TEXT("bCachedCanConfirmDiscard")), F.Bool(true));
            F.Set(TEXT("bHandLeftEnabled"),  EnL);
            F.Set(TEXT("bHandRightEnabled"), EnR);

            FK2Val HasCardsNow = F.Var(TEXT("LocalHandLen")) > F.Int(0);
            FK2Val NewIsRO     = NM >= F.Int(5);
            FK2Val CardPoseChg = F.BoolAnd(NewIsRO, HasCardsNow != F.Var(TEXT("bLastHandHasCards")));
            FK2Val NeedRevive  = F.BoolAnd(NM > F.Int(0), F.Var(TEXT("LastSentChoiceGesture")) == F.Name(NAME_None));
            FK2Val AnyChg      = F.BoolOr(F.BoolOr(NM != F.Var(TEXT("L_OldMode")), CardPoseChg), NeedRevive);
            F.DeclareLocal(TEXT("L_AnyChg"), FK2Emitter::PinBool(), &AnyChg);
            F.Set(TEXT("bLastHandHasCards"), HasCardsNow);

            F.If(F.Var(TEXT("L_AnyChg")), [&] {
                F.Set(TEXT("bHandLeftHovered"),    F.Bool(false));
                F.Set(TEXT("bHandRightHovered"),   F.Bool(false));
                F.Set(TEXT("HandLeftHoverAlpha"),  F.Float(0.0f));
                F.Set(TEXT("HandRightHoverAlpha"), F.Float(0.0f));

                F.IfElse(NM == F.Int(0), [&] {
                    F.Set(TEXT("bNoGestureLock"), F.Bool(false));
                    F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), F.Name(NAME_None)) });
                }, [&] {
                    F.IfElse(F.Var(TEXT("L_OldMode")) == F.Int(0), [&] {
                        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("ChoiceEnter"))) });
                        HUDSetTimer(F, TEXT("FinishChoiceEnterAnim"), F.Float(0.50f));
                    }, [&] {
                        FK2Val Mode5Nm = HUDSelStr(F, F.Var(TEXT("bLastHandHasCards")), F.Str(TEXT("LeftHand_Cards")), F.Str(TEXT("ChoiceIdle_RightOnly")));
                        FK2Val IdleStr = HUDSelStr(F, NM >= F.Int(5), Mode5Nm, F.Str(TEXT("ChoiceIdle_Both")));
                        FK2Val IdleNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { IdleStr });
                        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), IdleNm) });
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
        const TCHAR* FnN  = bLeft ? (bHover ? TEXT("HandleHandLeftHovered")  : TEXT("HandleHandLeftUnhovered"))
                                  : (bHover ? TEXT("HandleHandRightHovered") : TEXT("HandleHandRightUnhovered"));
        const FName HovV = bLeft ? TEXT("bHandLeftHovered") : TEXT("bHandRightHovered");
        const FName EnV  = bLeft ? TEXT("bHandLeftEnabled") : TEXT("bHandRightEnabled");
        FK2Builder F = FK2Builder::BeginFunction(WBP, FnN, Diag);
        F.If(!F.Var(TEXT("bHandChoicePending")), [&] {
            FK2Val ModeOk = bLeft
                ? F.Call(UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), {
                      FK2Arg::Named(TEXT("Value"), F.Var(TEXT("ActiveChoiceMode"))),
                      FK2Arg::Named(TEXT("Min"), F.Int(1)), FK2Arg::Named(TEXT("Max"), F.Int(4)),
                  })
                : (F.Var(TEXT("ActiveChoiceMode")) > F.Int(0));
            FK2Val Cond = bHover ? F.BoolAnd(ModeOk, F.Var(EnV)) : ModeOk;
            F.If(Cond, [&] {
                F.Set(HovV, F.Bool(bHover));
                F.SelfCall(TEXT("UpdateHandVisualState"), { FK2Arg::Named(TEXT("bIsLeft"), F.Bool(bLeft)) });
                if (bHover) HUDPlaySE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FocusHand.SW_DGR_FocusHand"));
                HUDSetTimer(F, TEXT("FlushHandHoverState"), F.Float(0.025f));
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
                                  Ev.Var(TEXT("ActiveChoiceMode")) > Ev.Int(0));
        Ev.If(Allow, [&] {
            Ev.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), ComputeRestoredChoiceGesture(Ev)) });
        });
        Ev.End();
    }

    // 7. HandleHandLeftClicked()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleHandLeftClicked"), Diag);
        FK2Val InRL = F.Call(UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), {
            FK2Arg::Named(TEXT("Value"), F.Var(TEXT("ActiveChoiceMode"))),
            FK2Arg::Named(TEXT("Min"), F.Int(1)), FK2Arg::Named(TEXT("Max"), F.Int(4)),
        });
        F.If(F.BoolAnd(!F.Var(TEXT("bHandChoicePending")), F.BoolAnd(InRL, F.Var(TEXT("bHandLeftEnabled")))), [&] {
            F.Set(TEXT("bNoGestureLock"), F.Bool(true));
            F.If(!F.Var(TEXT("bHandChoiceMuteLeftSE")), [&] {
                HUDPlaySE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"));
            });
            HUDSetTimer(F, TEXT("PlayDelayedClickLeft2"), F.Float(0.25f));
            FK2Val NoStr = HUDSelStr(F, F.Var(TEXT("bHandChoiceIsNoLoop")), F.Str(TEXT("ChoiceNo_Loop_L")), F.Str(TEXT("ChoiceNo_L")));
            FK2Val NoNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { NoStr });
            F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), NoNm) });
            HUDSetTimer(F, TEXT("RestoreChoiceIdleAfterNoLoop"), HUDSelFlt(F, F.Var(TEXT("bHandChoiceIsNoLoop")), F.Float(1.35f), F.Float(0.95f)));

            FK2Val M = F.Var(TEXT("ActiveChoiceMode"));
            F.IfElse(M == F.Int(1), [&] { F.SelfCall(TEXT("HandleConfirmStopNoClicked")); }, [&] {
                F.IfElse(M == F.Int(2), [&] { F.SelfCall(TEXT("HandleRerollClicked")); }, [&] {
                    F.IfElse(M == F.Int(3), [&] { F.SelfCall(TEXT("HandleRerollRuleClicked")); }, [&] {
                        F.If(M == F.Int(4), [&] { F.SelfCall(TEXT("HandleDrawContinueLaterClicked")); });
                    });
                });
            });
        });
        F.End();
    }

    // 8. FinishHandRightChoice()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("FinishHandRightChoice"), Diag);
        FK2Val Saved = F.Var(TEXT("PendingHandChoiceMode"));
        F.DeclareLocal(TEXT("L_ClickMode"), FK2Emitter::PinInt(), &Saved);
        F.Set(TEXT("bHandChoicePending"),    F.Bool(false));
        F.Set(TEXT("PendingHandChoiceMode"), F.Int(0));
        F.Set(TEXT("LastSentChoiceGesture"), F.Name(NAME_None));

        F.If(F.BoolAnd(F.Var(TEXT("L_ClickMode")) == F.Var(TEXT("ActiveChoiceMode")), F.Var(TEXT("bLastVisible"))), [&] {
            FK2Val M = F.Var(TEXT("L_ClickMode"));
            F.IfElse(M == F.Int(1), [&] { F.SelfCall(TEXT("HandleConfirmStopYesClicked")); }, [&] {
                F.IfElse(M == F.Int(2), [&] { F.SelfCall(TEXT("HandlePlayBoardClicked")); }, [&] {
                    F.IfElse(M == F.Int(3), [&] { F.SelfCall(TEXT("HandleAcceptRuleClicked")); }, [&] {
                        F.IfElse(M == F.Int(4), [&] { F.SelfCall(TEXT("HandleDrawRestartClicked")); }, [&] {
                            F.IfElse(M == F.Int(5), [&] { F.SelfCall(TEXT("HandleProceedGlassClicked")); }, [&] {
                                F.If(M == F.Int(6), [&] { F.SelfCall(TEXT("HandleConfirmDiscardClicked")); });
                            });
                        });
                    });
                });
            });
        });
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        HUDSetTimer(F, TEXT("FlushHandHoverState"), F.Float(0.05f));
        F.End();
    }

    // 9. PlayRightHandSnapConfirm()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("PlayRightHandSnapConfirm"), Diag);
        HUDPlaySE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"));
        HUDSetTimer(F, TEXT("PlayDelayedClickRight2"), F.Float(0.38f));
        FK2Val YesStr = HUDSelStr(F, F.Var(TEXT("PendingHandChoiceMode")) >= F.Int(5), F.Str(TEXT("ChoiceYes_RightOnly")), F.Str(TEXT("ChoiceYes_R")));
        FK2Val YesNm  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { YesStr });
        F.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), YesNm) });
        HUDSetTimer(F, TEXT("FinishHandRightChoice"), F.Float(1.15f));
        F.End();
    }

    // 10. HandleHandRightClicked()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleHandRightClicked"), Diag);
        F.If(F.BoolAnd(!F.Var(TEXT("bHandChoicePending")), F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) > F.Int(0), F.Var(TEXT("bHandRightEnabled")))), [&] {
            F.Set(TEXT("bHandChoicePending"),    F.Bool(true));
            F.Set(TEXT("PendingHandChoiceMode"), F.Var(TEXT("ActiveChoiceMode")));
            F.IfElse(F.BoolAnd(F.Var(TEXT("ActiveChoiceMode")) >= F.Int(5), F.Var(TEXT("LocalHandLen")) > F.Int(0)), [&] {
                F.Set(TEXT("bCardPickActive"),     F.Bool(false));
                F.Set(TEXT("LocalHoveredCardIdx"), F.Int(-1));
                F.SelfCall(TEXT("UpdateCardTooltip"));
                F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                    F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), { FK2Arg::Named(TEXT("bHidden"), F.Bool(true)) });
                });
                HUDSetTimer(F, TEXT("PlayRightHandSnapConfirm"), F.Float(0.24f));
            }, [&] {
                F.SelfCall(TEXT("PlayRightHandSnapConfirm"));
            });
        });
        F.End();
    }

    // 11. EventGraph button wrappers & timer callbacks
    struct FBtnBind { const TCHAR* Btn; const TCHAR* Del; const TCHAR* Ev; const TCHAR* Fn; };
    const FBtnBind Binds[] = {
        { TEXT("BtnPlayBoard"),        TEXT("OnClicked"),   TEXT("OnClick_PlayBoard"),    TEXT("HandlePlayBoardClicked") },
        { TEXT("BtnRerollBoard"),      TEXT("OnClicked"),   TEXT("OnClick_RerollBoard"),  TEXT("HandleRerollClicked") },
        { TEXT("BtnProceedGlass"),     TEXT("OnClicked"),   TEXT("OnClick_ProceedGlass"), TEXT("HandleProceedGlassClicked") },
        { TEXT("BtnConfirmDiscard"),   TEXT("OnClicked"),   TEXT("OnClick_ConfirmDiscard"), TEXT("HandleConfirmDiscardClicked") },
        { TEXT("BtnStandUp"),          TEXT("OnClicked"),   TEXT("OnClick_StandUp"),      TEXT("HandleStandUpClicked") },
        { TEXT("BtnStopGame"),         TEXT("OnClicked"),   TEXT("OnClick_StopGame"),     TEXT("HandleStopGameClicked") },
        { TEXT("BtnConfirmStopYes"),   TEXT("OnClicked"),   TEXT("OnClick_ConfirmStopYes"), TEXT("HandleConfirmStopYesClicked") },
        { TEXT("BtnConfirmStopNo"),    TEXT("OnClicked"),   TEXT("OnClick_ConfirmStopNo"),  TEXT("HandleConfirmStopNoClicked") },
        { TEXT("BtnAcceptRule"),       TEXT("OnClicked"),   TEXT("OnClick_AcceptRule"),   TEXT("HandleAcceptRuleClicked") },
        { TEXT("BtnRerollRule"),       TEXT("OnClicked"),   TEXT("OnClick_RerollRule"),   TEXT("HandleRerollRuleClicked") },
        { TEXT("BtnStopCoin"),         TEXT("OnClicked"),   TEXT("OnClick_StopCoin"),     TEXT("HandleStopCoinClicked") },
        { TEXT("BtnWorldPickCatcher"), TEXT("OnClicked"),   TEXT("OnClick_WorldPick"),    TEXT("HandleWorldPickClicked") },
        { TEXT("BtnHandLeft"),         TEXT("OnHovered"),   TEXT("OnHover_HandLeft"),     TEXT("HandleHandLeftHovered") },
        { TEXT("BtnHandLeft"),         TEXT("OnUnhovered"), TEXT("OnUnhover_HandLeft"),   TEXT("HandleHandLeftUnhovered") },
        { TEXT("BtnHandLeft"),         TEXT("OnClicked"),   TEXT("OnClick_HandLeft"),     TEXT("HandleHandLeftClicked") },
        { TEXT("BtnHandRight"),        TEXT("OnHovered"),   TEXT("OnHover_HandRight"),    TEXT("HandleHandRightHovered") },
        { TEXT("BtnHandRight"),        TEXT("OnUnhovered"), TEXT("OnUnhover_HandRight"),  TEXT("HandleHandRightUnhovered") },
        { TEXT("BtnHandRight"),        TEXT("OnClicked"),   TEXT("OnClick_HandRight"),    TEXT("HandleHandRightClicked") },
    };
    for (const FBtnBind& B : Binds) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, B.Ev, Diag);
        Ev.SelfCall(B.Fn);
        Ev.End();
    }
    {
        FK2Builder E1 = FK2Builder::BeginCustomEvent(WBP, TEXT("PlayDelayedClickLeft2"), Diag);
        HUDPlaySE(E1, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickLeftHand2.SW_DGR_ClickLeftHand2"));
        E1.End();

        FK2Builder E2 = FK2Builder::BeginCustomEvent(WBP, TEXT("PlayDelayedClickRight2"), Diag);
        HUDPlaySE(E2, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickRightHand2.SW_DGR_ClickRightHand2"));
        E2.End();
    }
    auto AddIdleRestore = [&](const TCHAR* EvName, bool bReleaseNoLock) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        if (bReleaseNoLock) Ev.Set(TEXT("bNoGestureLock"), Ev.Bool(false));
        Ev.If(Ev.BoolAnd(!Ev.Var(TEXT("bHandChoicePending")), Ev.Var(TEXT("ActiveChoiceMode")) > Ev.Int(0)), [&] {
            Ev.SelfCall(TEXT("SendChoiceHandState"), { FK2Arg::Named(TEXT("GestureId"), ComputeRestoredChoiceGesture(Ev)) });
        });
        Ev.End();
    };
    AddIdleRestore(TEXT("FinishChoiceEnterAnim"), false);
    AddIdleRestore(TEXT("RestoreChoiceIdleAfterNoLoop"), true);
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("ExecuteDeferredStandUp"), Diag);
        Ev.Set(TEXT("bEscStandUpPending"), Ev.Bool(false));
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

    // 13. Event Construct (bind all 18 buttons + native DRG Cyrillic font + coin icons + dwarf subtitle hook)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        for (const FBtnBind& B : Binds) {
            Ev.BindDelegate(Ev.Var(B.Btn), UButton::StaticClass(), B.Del, B.Ev);
        }
        FK2Val FontObj = Ev.LoadAsset(Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
        Ev.If(FontObj.IsValidObj(), [&] {
            struct FFontSpec { const TCHAR* Name; int32 Size; };
            const FFontSpec Specs[] = {
                { TEXT("TxtPhaseHint"), 15 }, { TEXT("TxtPlayBoard"), 15 }, { TEXT("TxtRerollBoard"), 15 },
                { TEXT("TxtRerollCost"), 15 }, { TEXT("TxtProceedGlass"), 15 }, { TEXT("TxtConfirmDiscard"), 15 },
                { TEXT("TxtStandUp"), 15 }, { TEXT("TxtStopGame"), 15 }, { TEXT("TxtConfirmStop"), 24 },
                { TEXT("TxtConfirmStopYes"), 16 }, { TEXT("TxtConfirmStopNo"), 16 }, { TEXT("TxtStopCoin"), 18 },
                { TEXT("TxtSuggestedRule"), 18 }, { TEXT("TxtSuggestedRuleDesc"), 14 }, { TEXT("TxtAcceptRule"), 15 },
                { TEXT("TxtRerollRule"), 15 }, { TEXT("TxtCardTooltipTitle"), 16 }, { TEXT("TxtCardTooltipDesc"), 13 },
                { TEXT("TxtHandLeft"), 27 }, { TEXT("TxtHandRight"), 27 }, { TEXT("TxtCoinLeft"), 28 }, { TEXT("TxtCoinRight"), 28 },
            };
            for (const FFontSpec& Sp : Specs) {
                FK2Val FI = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), {
                    { TEXT("FontObject"), FontObj },
                    { TEXT("Size"), Ev.Int(Sp.Size) },
                });
                Ev.CallOn(Ev.Var(Sp.Name), UTextBlock::StaticClass(), TEXT("SetFont"), { FK2Arg::Named(TEXT("InFontInfo"), FI) });
            }
        });
        HUDSetImgPath(Ev, TEXT("ImgRerollCoinIcon"), Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        HUDSetImgPath(Ev, TEXT("ImgCoinLeft"),       Ev.Str(TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin")));
        HUDSetImgPath(Ev, TEXT("ImgCoinRight"),      Ev.Str(TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin")));
        Ev.SelfCall(TEXT("EnsureDwarfSubtitleBound"));
        Ev.End();
    }

    // 14. Event Destruct (unbind dwarf shout delegates)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Destruct"), Diag);
        Ev.IfAnd({
            [&] { return Ev.Var(TEXT("bDwarfSubBound")); },
            [&] { return Ev.Var(TEXT("BoundCommComp")).IsValidObj(); },
        }, [&] {
            Ev.UnbindDelegate(Ev.Var(TEXT("BoundCommComp")), UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleLocalDwarfShout"));
            Ev.UnbindDelegate(Ev.Var(TEXT("BoundCommComp")), UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleLocalDwarfShout"));
            Ev.Set(TEXT("bDwarfSubBound"), Ev.Bool(false));
        });
        Ev.End();
    }

    // 15. Event Tick (hand hover lift + Slate-safe 3D raycast hover sync)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            auto HoverLift = [&](FName HovV, FName AlphaV, FName VisV) {
                FK2Val Tgt = HUDSelFlt(Ev, Ev.Var(HovV), Ev.Float(1.0f), Ev.Float(0.0f));
                FK2Val Interp = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), {
                    FK2Arg::Named(TEXT("Current"),     Ev.Var(AlphaV)),
                    FK2Arg::Named(TEXT("Target"),      Tgt),
                    FK2Arg::Named(TEXT("DeltaTime"),   Ev.Param(TEXT("InDeltaTime"))),
                    FK2Arg::Named(TEXT("InterpSpeed"), Ev.Float(4.0f)),
                });
                Ev.Set(AlphaV, Interp);
                FK2Val Tr = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), {
                    FK2Arg::Named(TEXT("X"), Ev.Float(0.0f)),
                    FK2Arg::Named(TEXT("Y"), Ev.Var(AlphaV) * Ev.Float(-60.0f)),
                });
                Ev.CallOn(Ev.Var(VisV), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
                    FK2Arg::Named(TEXT("Translation"), Tr),
                });
            };
            HoverLift(TEXT("bHandLeftHovered"),  TEXT("HandLeftHoverAlpha"),  TEXT("VisualHandLeft"));
            HoverLift(TEXT("bHandRightHovered"), TEXT("HandRightHoverAlpha"), TEXT("VisualHandRight"));

            Ev.If(!Ev.Var(TEXT("bConfirmStopOpen")), [&] {
                FK2Val OutG, OutC;
                Ev.SelfCall(TEXT("RaycastWorldTargets"), {
                    FK2Arg::Out(OutG, TEXT("OutGlassIdx")),
                    FK2Arg::Out(OutC, TEXT("OutCardIdx")),
                });
                Ev.DeclareLocal(TEXT("L_TickG"), FK2Emitter::PinInt(), &OutG);
                Ev.DeclareLocal(TEXT("L_TickC"), FK2Emitter::PinInt(), &OutC);

                Ev.If(Ev.Var(TEXT("L_TickG")) != Ev.Var(TEXT("LocalHoveredGlassIdx")), [&] {
                    Ev.IfElse(Ev.Var(TEXT("L_TickG")) >= Ev.Int(0), [&] {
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
            });
        });
        Ev.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
