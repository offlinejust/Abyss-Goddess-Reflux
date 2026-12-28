#include "DGRK2PlayerHUDInternal.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SceneComponent.h"
#include "Components/Widget.h"
#include "FirstPersonSkeletalMeshComponent.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

bool BuildPlayerHUDActions(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
    const TCHAR* ClickSE = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickButton.SW_DGR_ClickButton");

    auto AddSimpleRpc = [&](const TCHAR* FuncName, const TCHAR* RpcName) {
        FK2Builder F = FK2Builder::BeginFunction(WBP, FuncName, Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            PlayHUDClickSE(F, ClickSE);
            F.CallOn(Br, C.Bridge, RpcName);
        });
        F.End();
    };
    AddSimpleRpc(TEXT("HandlePlayBoardClicked"),         TEXT("Server_PlayBoard"));
    AddSimpleRpc(TEXT("HandleRerollClicked"),            TEXT("Server_RerollBoard"));
    AddSimpleRpc(TEXT("HandleProceedGlassClicked"),      TEXT("Server_ProceedToSelectGlass"));
    AddSimpleRpc(TEXT("HandleStandUpClicked"),           TEXT("Server_StandUp"));
    AddSimpleRpc(TEXT("HandleAcceptRuleClicked"),        TEXT("Server_AcceptSuggestedRule"));
    AddSimpleRpc(TEXT("HandleRerollRuleClicked"),        TEXT("Server_RerollSuggestedRule"));
    AddSimpleRpc(TEXT("HandleDrawRestartClicked"),       TEXT("Server_DrawRestartRound"));
    AddSimpleRpc(TEXT("HandleDrawContinueLaterClicked"), TEXT("Server_DrawContinueLater"));
    AddSimpleRpc(TEXT("HandleHelpInfoClicked"),          TEXT("ToggleHelpDrawer"));

    // Stop Game modal handlers
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleStopGameClicked"), Diag);
        PlayHUDClickSE(F, ClickSE);
        F.Set(TEXT("bConfirmStopOpen"), true);
        SetWidgetVisibility(F, TEXT("BoxConfirmStop"), ESlateVisibility::Visible);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleConfirmStopYesClicked"), Diag);
        F.Set(TEXT("bConfirmStopOpen"), false);
        SetWidgetVisibility(F, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            PlayHUDClickSE(F, ClickSE);
            F.CallOn(Br, C.Bridge, TEXT("Server_StopGame"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleConfirmStopNoClicked"), Diag);
        F.Set(TEXT("bConfirmStopOpen"), false);
        SetWidgetVisibility(F, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        PlayHUDClickSE(F, ClickSE);
        F.End();
    }

    // Glass hover / unhover
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleGlassHovered"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx"), FK2Emitter::PinInt()),
        });
        F.Set(TEXT("LocalHoveredGlassIdx"), F.Param(TEXT("GlassIdx")));
        F.SelfCall(TEXT("UpdateGlassTooltip"));
        F.TryCast(F.Var(TEXT("CachedBarCounter")), C.Counter, [&](const FK2Val& BC) {
            F.ExtSet(BC, C.Counter, TEXT("RepHoveredGlassIdx"), F.Param(TEXT("GlassIdx")));
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.CallOn(Br, C.Bridge, TEXT("Server_SetHoveredGlass"), {
                FK2Arg::Named(TEXT("HoveredIdx"), F.Param(TEXT("GlassIdx"))),
                FK2Arg::Named(TEXT("Selected0Idx"), F.Var(TEXT("PendingTwoHandsGlass0"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleGlassUnhovered"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx"), FK2Emitter::PinInt()),
        });
        F.If(F.Var(TEXT("LocalHoveredGlassIdx")) == F.Param(TEXT("GlassIdx")), [&] {
            F.Set(TEXT("LocalHoveredGlassIdx"), -1);
            F.SelfCall(TEXT("UpdateGlassTooltip"));
            F.TryCast(F.Var(TEXT("CachedBarCounter")), C.Counter, [&](const FK2Val& BC) {
                F.ExtSet(BC, C.Counter, TEXT("RepHoveredGlassIdx"), F.Int(-1));
            });
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                F.CallOn(Br, C.Bridge, TEXT("Server_SetHoveredGlass"), {
                    FK2Arg::Named(TEXT("HoveredIdx"), F.Int(-1)),
                    FK2Arg::Named(TEXT("Selected0Idx"), F.Var(TEXT("PendingTwoHandsGlass0"))),
                });
            });
        });
        F.End();
    }

    // HandleStopCoinClicked
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleStopCoinClicked"), Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.TryCast(GetActorOfClass(F, C.GM), C.GM, [&](const FK2Val& GM) {
                FK2Val CF = F.ExtGet(GM, C.GM, TEXT("CoinFlipActor"));
                F.If(CF.IsValidObj(), [&] {
                    FK2Val CurPhase;
                    F.CallOn(CF, C.Coin, TEXT("GetCurrentPhase"), { FK2Arg::Out(CurPhase, TEXT("Phase")) });
                    F.Local(TEXT("L_StopPhase"), CurPhase);
                    PlayHUDClickSE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss_Decided.SW_DGR_Cointoss_Decided"));
                    F.CallOn(Br, C.Bridge, TEXT("Server_StopCoinFlip"), {
                        FK2Arg::Named(TEXT("ClientStopPhase"), F.Var(TEXT("L_StopPhase"))),
                    });
                });
            });
        });
        F.End();
    }

    // HandleConfirmDiscardClicked
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleConfirmDiscardClicked"), Diag);
        FK2Val Ok = F.BoolAnd(
            F.BoolAnd(F.Var(TEXT("bDiscardMode")), F.Var(TEXT("DiscardRequiredCount")) > 0),
            F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) == F.Var(TEXT("DiscardRequiredCount")));
        F.If(Ok, [&] {
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                PlayHUDClickSE(F, ClickSE);
                F.CallOn(Br, C.Bridge, TEXT("Server_DiscardCards"), {
                    FK2Arg::Named(TEXT("DiscardIndices"), F.Var(TEXT("SelectedDiscardIndices"))),
                });
                F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                F.Set(TEXT("DiscardMarkedMask"), 0);
                F.SelfCall(TEXT("SyncShotGlassCardHighlights"));
            });
        });
        F.End();
    }

    // HandleCardClicked(CardIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleCardClicked"), Diag, {
            FK2ParamSpec::In(TEXT("CardIdx"), FK2Emitter::PinInt()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            FK2Val HC = F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"));
            F.If(F.Param(TEXT("CardIdx")) < F.ArrLen(HC), [&] {
                F.IfElse(F.Var(TEXT("bDiscardMode")), [&] {
                    FK2Val Bit = F.Int(0);
                    for (int32 b = 0; b < 10; ++b) {
                        Bit = SelectInt(F, F.Param(TEXT("CardIdx")) == b, F.Int(1 << b), Bit);
                    }
                    F.Local(TEXT("L_Bit"), Bit);
                    F.Local(TEXT("L_Toggled"), F.Bool(false));

                    F.IfElse(F.ArrContains(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx"))), [&] {
                        F.ArrRemoveItem(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx")));
                        F.Set(TEXT("DiscardMarkedMask"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Xor_IntInt"), {
                            F.Var(TEXT("DiscardMarkedMask")), F.Var(TEXT("L_Bit")),
                        }));
                        F.Set(TEXT("L_Toggled"), true);
                    }, [&] {
                        F.If(F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) < F.Var(TEXT("DiscardRequiredCount")), [&] {
                            F.ArrAdd(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx")));
                            F.Set(TEXT("DiscardMarkedMask"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Or_IntInt"), {
                                F.Var(TEXT("DiscardMarkedMask")), F.Var(TEXT("L_Bit")),
                            }));
                            F.Set(TEXT("L_Toggled"), true);
                        });
                    });

                    F.If(F.Var(TEXT("L_Toggled")), [&] {
                        FK2Val NewLen = F.ArrLen(F.Var(TEXT("SelectedDiscardIndices")));
                        F.Set(TEXT("bCachedCanConfirmDiscard"), NewLen == F.Var(TEXT("DiscardRequiredCount")));
                        FK2Val DiscSuffix = F.Str(TEXT(" (")) + IntToString(F, NewLen) + TEXT("/") + IntToString(F, F.Var(TEXT("DiscardRequiredCount"))) + TEXT(")");
                        F.Set(TEXT("CachedDiscardLabel"), F.Var(TEXT("CachedDiscardBaseLabel")) + DiscSuffix);
                        F.SelfCall(TEXT("SyncChoiceModeUI"));
                        FK2Val Hint = F.Var(TEXT("CachedHandLimitExceededText")) + DiscSuffix;
                        SetTextBlockString(F, TEXT("TxtPhaseHint"), Hint);
                        F.SelfCall(TEXT("SyncShotGlassCardHighlights"));
                    });
                }, [&] {
                    FK2Val CardID = F.ArrGet(HC, F.Param(TEXT("CardIdx")));
                    FK2Val NeedsTarget = F.BoolOr(CardID == 1, F.BoolOr(CardID == 4, CardID == 8));
                    F.IfElse(NeedsTarget, [&] {
                        F.Set(TEXT("SelectedCardIdx"),
                            SelectInt(F, F.Var(TEXT("SelectedCardIdx")) == F.Param(TEXT("CardIdx")), F.Int(-1), F.Param(TEXT("CardIdx"))));
                        F.Set(TEXT("bGlassPickActive"),  F.Var(TEXT("SelectedCardIdx")) >= 0);
                        F.Set(TEXT("bGlassHoverActive"), F.Var(TEXT("SelectedCardIdx")) >= 0);
                        F.If(F.BoolAnd(F.Var(TEXT("SelectedCardIdx")) < 0, F.Var(TEXT("LocalHoveredGlassIdx")) >= 0), [&] {
                            F.SelfCall(TEXT("HandleGlassUnhovered"), {
                                FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))),
                            });
                        });
                        F.SelfCall(TEXT("SyncShotGlassCardHighlights"));
                        F.SelfCall(TEXT("UpdateCardTooltip"));
                    }, [&] {
                        F.Set(TEXT("SelectedCardIdx"),   -1);
                        F.Set(TEXT("bGlassPickActive"),  false);
                        F.Set(TEXT("bGlassHoverActive"), false);
                        F.If(F.Var(TEXT("LocalHoveredGlassIdx")) >= 0, [&] {
                            F.SelfCall(TEXT("HandleGlassUnhovered"), {
                                FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))),
                            });
                        });
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            F.CallOn(SG, C.Shot, TEXT("TriggerCardLaunch"), { FK2Arg::Named(TEXT("CardIdx"), F.Param(TEXT("CardIdx"))) });
                        });
                        F.CallOn(Br, C.Bridge, TEXT("Server_UseTrickCard"), {
                            FK2Arg::Named(TEXT("HandIndex"), F.Param(TEXT("CardIdx"))),
                            FK2Arg::Named(TEXT("TargetGlassIdx"), F.Int(0)),
                        });
                    });
                });
            });
        });
        F.End();
    }

    // UpdateCardTooltip()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("UpdateCardTooltip"), Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.Local(TEXT("L_Idx"), SelectInt(F, F.Var(TEXT("LocalHoveredCardIdx")) >= 0,
                                             F.Var(TEXT("LocalHoveredCardIdx")), F.Var(TEXT("SelectedCardIdx"))));

            FK2Val HC   = F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"));
            FK2Val HR   = F.ExtGet(Br, C.Bridge, TEXT("RepHandCardRanks"));
            FK2Val HReq = F.ExtGet(Br, C.Bridge, TEXT("RepHandRequiredAlcohol"));
            FK2Val AllLen = MinInt(F, F.ArrLen(HReq), MinInt(F, F.ArrLen(HC), F.ArrLen(HR)));
            FK2Val ShowOk = F.BoolAnd(
                F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == 3, F.Var(TEXT("L_Idx")) >= 0),
                F.Var(TEXT("L_Idx")) < AllLen);

            F.IfElse(ShowOk, [&] {
                SetWidgetVisibility(F, TEXT("CardTooltipBox"), ESlateVisibility::HitTestInvisible);
                FK2Val CardName, CardDesc;
                F.Call(C.Loc, TEXT("GetSkillCardDisplayInfo"), {
                    FK2Arg::Named(TEXT("SkillID"), F.ArrGet(HC, F.Var(TEXT("L_Idx")))),
                    FK2Arg::Named(TEXT("Rank"),    F.ArrGet(HR, F.Var(TEXT("L_Idx")))),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(CardName, TEXT("Name")),
                    FK2Arg::Out(CardDesc, TEXT("Desc")),
                });
                SetTextBlockString(F, TEXT("TxtCardTooltipTitle"), CardName);

                FK2Val ReqLbl;
                F.Call(C.Loc, TEXT("GetBarMenuStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(ReqLbl, TEXT("CardRequiredAlcoholLabel")),
                });
                FK2Val Full = CardDesc + TEXT("\n\n") + ReqLbl + IntToString(F, F.ArrGet(HReq, F.Var(TEXT("L_Idx"))));
                FK2Val CostVal = F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
                FK2Val CanAff = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= CostVal;
                FK2Val CostPref, NoCoinsPref;
                F.Call(C.Loc, TEXT("GetV11UIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(CostPref,    TEXT("CardCostPrefix")),
                    FK2Arg::Out(NoCoinsPref, TEXT("CardNotEnoughCoinsPrefix")),
                });
                FK2Val CostLbl = SelectString(F, CanAff, CostPref, NoCoinsPref);
                SetTextBlockString(F, TEXT("TxtCardTooltipDesc"),
                    SelectString(F, CostVal > 0, Full + CostLbl + IntToString(F, CostVal), Full));
            }, [&] {
                SetWidgetVisibility(F, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed);
            });
        }, [&] {
            SetWidgetVisibility(F, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    // UpdateCardHoverCostBadge() — shows Trick Tax coin cost above hovered 3D card
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("UpdateCardHoverCostBadge"), Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            FK2Val CostVal = F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
            FK2Val HovIdx  = F.Var(TEXT("LocalHoveredCardIdx"));
            FK2Val ModeOk  = F.BoolAnd(F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == 3, !F.Var(TEXT("bDiscardMode"))),
                                       !F.Var(TEXT("bConfirmStopOpen")));
            FK2Val ShowOk  = F.BoolAnd(ModeOk, F.BoolAnd(F.BoolAnd(HovIdx >= 0, HovIdx < F.Var(TEXT("LocalHandLen"))), CostVal > 0));
            F.IfElse(ShowOk, [&] {
                FK2Val CanAff = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= CostVal;
                SetTextBlockString(F, TEXT("TxtCardHoverCost"), F.Str(TEXT("-")) + IntToString(F, CostVal));
                F.IfElse(CanAff, [&] {
                    SetTextColor(F, TEXT("TxtCardHoverCost"), MakeLinearColor(F, 1.0f, 0.85f, 0.25f, 1.0f));
                }, [&] {
                    SetTextColor(F, TEXT("TxtCardHoverCost"), MakeLinearColor(F, 1.0f, 0.25f, 0.25f, 1.0f));
                });

                F.Local(TEXT("L_Placed"), F.Bool(false));
                FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
                F.If(PC.IsValidObj(), [&] {
                    F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
                        F.Set(TEXT("CachedShotGlass"), GetActorOfClass(F, C.Shot));
                    });
                    F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                        for (int32 i = 0; i < 10; ++i) {
                            const FName FPN(*FString::Printf(TEXT("FPCard%d"), i));
                            F.If(HovIdx == i, [&] {
                                FK2Val CLoc = F.CallOn(F.ExtGet(SG, C.Shot, FPN), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                                FK2Val Corr = F.Call(UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("CalcFirstPersonFOVPositionCorrection"), {
                                    FK2Arg::Named(TEXT("PlayerController"), PC),
                                    FK2Arg::Named(TEXT("origPos"), CLoc),
                                });
                                FK2Val ScrPos;
                                FK2Val ProjOk = F.Call(UWidgetLayoutLibrary::StaticClass(), TEXT("ProjectWorldLocationToWidgetPosition"), {
                                    FK2Arg::Named(TEXT("PlayerController"),        PC),
                                    FK2Arg::Named(TEXT("WorldLocation"),           Corr),
                                    FK2Arg::Out(ScrPos,                            TEXT("ScreenPosition")),
                                    FK2Arg::Named(TEXT("bPlayerViewportRelative"), F.Bool(true)),
                                });
                                F.If(ProjOk, [&] {
                                    FK2Val SlotObj = F.ExtGet(F.Var(TEXT("BoxCardHoverCost")), UWidget::StaticClass(), TEXT("Slot"));
                                    F.TryCast(SlotObj, UCanvasPanelSlot::StaticClass(), [&](const FK2Val& CSlot) {
                                        FK2Val Pos = MakeVector2D(F, ScrPos.Field(TEXT("X")), ScrPos.Field(TEXT("Y")) - 34.0f);
                                        F.CallOn(CSlot, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"), {
                                            FK2Arg::Named(TEXT("InPosition"), Pos),
                                        });
                                        F.Set(TEXT("L_Placed"), true);
                                    });
                                });
                            });
                        }
                    });
                });
                SetWidgetVisibilityIf(F, TEXT("BoxCardHoverCost"), F.Var(TEXT("L_Placed")), ESlateVisibility::HitTestInvisible);
            }, [&] {
                SetWidgetVisibility(F, TEXT("BoxCardHoverCost"), ESlateVisibility::Collapsed);
            });
        }, [&] {
            SetWidgetVisibility(F, TEXT("BoxCardHoverCost"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    // RaycastWorldTargets(Out OutGlassIdx, Out OutCardIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RaycastWorldTargets"), Diag, {
            FK2ParamSpec::Out(TEXT("OutGlassIdx"), FK2Emitter::PinInt()),
            FK2ParamSpec::Out(TEXT("OutCardIdx"),  FK2Emitter::PinInt()),
        });
        F.Set(TEXT("OutGlassIdx"), -1);
        F.Set(TEXT("OutCardIdx"),  -1);
        F.Local(TEXT("L_BestGlassDist"), F.Float(11.5f));
        F.Local(TEXT("L_BestCardDist"),  F.Float(4.8f));

        F.If(!F.Var(TEXT("CachedBarCounter")).IsValidObj(), [&] {
            F.Set(TEXT("CachedBarCounter"), GetActorOfClass(F, C.Counter));
        });
        F.TryCast(F.Var(TEXT("CachedBarCounter")), C.Counter, [&](const FK2Val& BC) {
            FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
            F.If(PC.IsValidObj(), [&] {
                FK2Val MouseAbs = F.Call(UWidgetLayoutLibrary::StaticClass(), TEXT("GetMousePositionOnPlatform"));
                FK2Val PixPos, VpPos;
                F.Call(USlateBlueprintLibrary::StaticClass(), TEXT("AbsoluteToViewport"), {
                    FK2Arg::Named(TEXT("WorldContextObject"), F.Self()),
                    FK2Arg::Named(TEXT("AbsoluteDesktopCoordinate"), MouseAbs),
                    FK2Arg::Out(PixPos, TEXT("PixelPosition")),
                    FK2Arg::Out(VpPos,  TEXT("ViewportPosition")),
                });
                FK2Val RayO, RayD;
                FK2Val RayOk = F.Call(UGameplayStatics::StaticClass(), TEXT("DeprojectScreenToWorld"), {
                    FK2Arg::Named(TEXT("Player"), PC),
                    FK2Arg::Named(TEXT("ScreenPosition"), PixPos),
                    FK2Arg::Out(RayO, TEXT("WorldPosition")),
                    FK2Arg::Out(RayD, TEXT("WorldDirection")),
                });
                F.If(RayOk, [&] {
                    F.Local(TEXT("L_RayO"), RayO);
                    F.Local(TEXT("L_RayD"), RayD);

                    // A. 3D Shot Glass & Floating Badge Hover Raycast (Phases 1..5 so badges show beer+card tooltip in Phase 1 too)
                    F.If(F.BoolAnd(F.Var(TEXT("bGlassHoverActive")), F.ExtGet(BC, C.Counter, TEXT("ShuffleTimer")) <= 0.0f), [&] {
                        FK2Val OffZ = MakeVector(F, 0.0f, 0.0f, 5.5f);
                        FK2Val BdgOffZ = MakeVector(F, 0.0f, 0.0f, 24.0f);
                        for (int32 i = 0; i < 3; ++i) {
                            const FName RingN(*FString::Printf(TEXT("ShotRing%d"), i));
                            const FName BrkN (*FString::Printf(TEXT("GlassBroken%d"), i));
                            const FName TknN (*FString::Printf(TEXT("GlassTaken%d"), i));
                            FK2Val CanG = !F.BoolOr(F.ExtGet(BC, C.Counter, BrkN), F.ExtGet(BC, C.Counter, TknN));
                            F.If(CanG, [&] {
                                FK2Val WLoc = F.CallOn(F.ExtGet(BC, C.Counter, RingN), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                                FK2Val DistG = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), {
                                    FK2Arg::Named(TEXT("Point"), WLoc + OffZ),
                                    FK2Arg::Named(TEXT("LineOrigin"), F.Var(TEXT("L_RayO"))),
                                    FK2Arg::Named(TEXT("LineDirection"), F.Var(TEXT("L_RayD"))),
                                });
                                FK2Val DistB = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), {
                                    FK2Arg::Named(TEXT("Point"), WLoc + BdgOffZ),
                                    FK2Arg::Named(TEXT("LineOrigin"), F.Var(TEXT("L_RayO"))),
                                    FK2Arg::Named(TEXT("LineDirection"), F.Var(TEXT("L_RayD"))),
                                });
                                FK2Val Dist = FMin(F, DistG, DistB);
                                F.If(Dist < F.Var(TEXT("L_BestGlassDist")), [&] {
                                    F.Set(TEXT("OutGlassIdx"), i);
                                    F.Set(TEXT("L_BestGlassDist"), Dist);
                                });
                            });
                        }
                    });

                    // B. 3D Left-Hand Card Fan Raycast (uses stable un-popped rest slot + 0.65cm hysteresis -> zero hover jitter!)
                    F.If(F.BoolAnd(F.Var(TEXT("bCardPickActive")), F.ExtGet(BC, C.Counter, TEXT("ShuffleTimer")) <= 0.22f), [&] {
                        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedShotGlass"), GetActorOfClass(F, C.Shot));
                        });
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            for (int32 i = 0; i < 10; ++i) {
                                F.If(F.Int(i) < F.Var(TEXT("LocalHandLen")), [&] {
                                    FK2Val CLoc;
                                    F.CallOn(SG, C.Shot, TEXT("GetCardRestWorldLocation"), {
                                        FK2Arg::Named(TEXT("CardIdx"), F.Int(i)),
                                        FK2Arg::Out(CLoc, TEXT("RestWorldLoc")),
                                    });
                                    FK2Val Corr = F.Call(UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("CalcFirstPersonFOVPositionCorrection"), {
                                        FK2Arg::Named(TEXT("PlayerController"), PC),
                                        FK2Arg::Named(TEXT("origPos"), CLoc),
                                    });
                                    FK2Val CDist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), {
                                        FK2Arg::Named(TEXT("Point"), Corr),
                                        FK2Arg::Named(TEXT("LineOrigin"), F.Var(TEXT("L_RayO"))),
                                        FK2Arg::Named(TEXT("LineDirection"), F.Var(TEXT("L_RayD"))),
                                    });
                                    F.If(CDist < 4.8f, [&] {
                                        FK2Val EffDist = SelectFloat(F, F.Var(TEXT("LocalHoveredCardIdx")) == i, CDist - 0.65f, CDist);
                                        F.If(EffDist < F.Var(TEXT("L_BestCardDist")), [&] {
                                            F.Set(TEXT("OutCardIdx"), i);
                                            F.Set(TEXT("L_BestCardDist"), EffDist);
                                        });
                                    });
                                });
                            }
                        });
                    });
                });
            });
        });
        F.End();
    }

    // HandleWorldPickClicked()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleWorldPickClicked"), Diag);
        F.Local(TEXT("L_HelpOpen"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.Set(TEXT("L_HelpOpen"), F.ExtGet(Br, C.Bridge, TEXT("bHelpDrawerOpen")));
        });
        F.If(F.BoolAnd(!F.Var(TEXT("bConfirmStopOpen")), !F.Var(TEXT("L_HelpOpen"))), [&] {
            FK2Val OutG, OutC;
            F.SelfCall(TEXT("RaycastWorldTargets"), {
                FK2Arg::Out(OutG, TEXT("OutGlassIdx")),
                FK2Arg::Out(OutC, TEXT("OutCardIdx")),
            });
            F.Local(TEXT("L_G"), OutG);
            F.Local(TEXT("L_C"), OutC);
            F.IfElse(F.BoolAnd(F.Var(TEXT("bGlassPickActive")), F.Var(TEXT("L_G")) >= 0), [&] {
                F.SelfCall(TEXT("HandleGlassClicked"), { FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("L_G"))) });
            }, [&] {
                F.If(F.BoolAnd(F.Var(TEXT("bCardPickActive")), F.Var(TEXT("L_C")) >= 0), [&] {
                    F.SelfCall(TEXT("HandleCardClicked"), { FK2Arg::Named(TEXT("CardIdx"), F.Var(TEXT("L_C"))) });
                });
            });
        });
        F.End();
    }

    // HandleGlassClicked(GlassIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleGlassClicked"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx"), FK2Emitter::PinInt()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            FK2Val DoCard = F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == 3, F.Var(TEXT("SelectedCardIdx")) >= 0);
            F.IfElse(DoCard, [&] {
                F.CallOn(Br, C.Bridge, TEXT("Server_UseTrickCard"), {
                    FK2Arg::Named(TEXT("HandIndex"), F.Var(TEXT("SelectedCardIdx"))),
                    FK2Arg::Named(TEXT("TargetGlassIdx"), F.Param(TEXT("GlassIdx"))),
                });
                F.Set(TEXT("SelectedCardIdx"),   -1);
                F.Set(TEXT("bGlassPickActive"),  false);
                F.Set(TEXT("bGlassHoverActive"), false);
                F.If(F.Var(TEXT("LocalHoveredGlassIdx")) >= 0, [&] {
                    F.SelfCall(TEXT("HandleGlassUnhovered"), {
                        FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))),
                    });
                });
            }, [&] {
                F.If(F.Var(TEXT("CachedBattlePhase")) == 5, [&] {
                    F.TryCast(GetActorOfClass(F, C.GM), C.GM, [&](const FK2Val& GM) {
                        FK2Val BC = F.ExtGet(GM, C.GM, TEXT("BattleCore"));
                        F.If(BC.IsValidObj(), [&] {
                            F.IfElse(F.ExtGet(BC, C.Core, TEXT("bTwoHandsActive")), [&] {
                                F.Local(TEXT("L_P0"), F.Var(TEXT("PendingTwoHandsGlass0")));
                                F.IfElse(F.Var(TEXT("L_P0")) >= 0, [&] {
                                    F.If(F.Var(TEXT("L_P0")) != F.Param(TEXT("GlassIdx")), [&] {
                                        F.CallOn(Br, C.Bridge, TEXT("Server_SelectGlass"), {
                                            FK2Arg::Named(TEXT("GlassIdx0"), F.Var(TEXT("L_P0"))),
                                            FK2Arg::Named(TEXT("GlassIdx1"), F.Param(TEXT("GlassIdx"))),
                                        });
                                        F.Set(TEXT("PendingTwoHandsGlass0"), -1);
                                    });
                                }, [&] {
                                    F.Set(TEXT("PendingTwoHandsGlass0"), F.Param(TEXT("GlassIdx")));
                                    F.CallOn(Br, C.Bridge, TEXT("Server_SetHoveredGlass"), {
                                        FK2Arg::Named(TEXT("HoveredIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))),
                                        FK2Arg::Named(TEXT("Selected0Idx"), F.Param(TEXT("GlassIdx"))),
                                    });
                                });
                            }, [&] {
                                F.CallOn(Br, C.Bridge, TEXT("Server_SelectGlass"), {
                                    FK2Arg::Named(TEXT("GlassIdx0"), F.Param(TEXT("GlassIdx"))),
                                    FK2Arg::Named(TEXT("GlassIdx1"), F.Int(-1)),
                                });
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
