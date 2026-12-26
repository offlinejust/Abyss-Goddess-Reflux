#include "DGRK2PlayerHUDInternal.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/SceneComponent.h"
#include "FirstPersonSkeletalMeshComponent.h"

namespace DGRK2 {

bool BuildPlayerHUDActions(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
    const TCHAR* ClickSE = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickButton.SW_DGR_ClickButton");

    // Simple RPC click handlers -> strictly BP_DGR_PlayerBridge::Server_*
    auto AddSimpleRpc = [&](const TCHAR* FuncName, const TCHAR* RpcName) {
        FK2Builder F = FK2Builder::BeginFunction(WBP, FuncName, Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            HUDPlaySE(F, ClickSE);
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

    // HandleStopGameClicked -> opens confirmation modal
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleStopGameClicked"), Diag);
        HUDPlaySE(F, ClickSE);
        F.Set(TEXT("bConfirmStopOpen"), F.Bool(true));
        HUDSetVis(F, TEXT("BoxConfirmStop"), ESlateVisibility::Visible);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        F.End();
    }

    // HandleConfirmStopYesClicked -> closes modal + Server_StopGame
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleConfirmStopYesClicked"), Diag);
        F.Set(TEXT("bConfirmStopOpen"), F.Bool(false));
        HUDSetVis(F, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            HUDPlaySE(F, ClickSE);
            F.CallOn(Br, C.Bridge, TEXT("Server_StopGame"));
        });
        F.End();
    }

    // HandleConfirmStopNoClicked -> closes modal
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleConfirmStopNoClicked"), Diag);
        F.Set(TEXT("bConfirmStopOpen"), F.Bool(false));
        HUDSetVis(F, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed);
        F.SelfCall(TEXT("SyncChoiceModeUI"));
        HUDPlaySE(F, ClickSE);
        F.End();
    }

    // HandleGlassHovered(GlassIdx) / HandleGlassUnhovered(GlassIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleGlassHovered"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx"), FK2Emitter::PinInt()),
        });
        F.Set(TEXT("LocalHoveredGlassIdx"), F.Param(TEXT("GlassIdx")));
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
            F.Set(TEXT("LocalHoveredGlassIdx"), F.Int(-1));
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

    // HandleStopCoinClicked (fixes latent legacy pin name: BP_DGR_CoinFlipActor::GetCurrentPhase outputs "Phase")
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleStopCoinClicked"), Diag);
        F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            FK2Val GMAct = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.GM)),
            });
            F.TryCast(GMAct, C.GM, [&](const FK2Val& GM) {
                FK2Val CF = F.ExtGet(GM, C.GM, TEXT("CoinFlipActor"));
                F.If(CF.IsValidObj(), [&] {
                    FK2Val CurPhase;
                    F.CallOn(CF, C.Coin, TEXT("GetCurrentPhase"), { FK2Arg::Out(CurPhase, TEXT("Phase")) });
                    F.DeclareLocal(TEXT("L_StopPhase"), FK2Emitter::PinInt(), &CurPhase);
                    HUDPlaySE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss_Decided.SW_DGR_Cointoss_Decided"));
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
            F.BoolAnd(F.Var(TEXT("bDiscardMode")), F.Var(TEXT("DiscardRequiredCount")) > F.Int(0)),
            F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) == F.Var(TEXT("DiscardRequiredCount")));
        F.If(Ok, [&] {
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                HUDPlaySE(F, ClickSE);
                F.CallOn(Br, C.Bridge, TEXT("Server_DiscardCards"), {
                    FK2Arg::Named(TEXT("DiscardIndices"), F.Var(TEXT("SelectedDiscardIndices"))),
                });
                F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                F.Set(TEXT("DiscardMarkedMask"), F.Int(0));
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
                    // Exact bitmask (1 << CardIdx) for CardIdx in 0..9
                    FK2Val Bit = F.Int(0);
                    for (int32 b = 0; b < 10; ++b) {
                        Bit = HUDSelInt(F, F.Param(TEXT("CardIdx")) == F.Int(b), F.Int(1 << b), Bit);
                    }
                    F.DeclareLocal(TEXT("L_Bit"), FK2Emitter::PinInt(), &Bit);
                    FK2Val FBool = F.Bool(false);
                    F.DeclareLocal(TEXT("L_Toggled"), FK2Emitter::PinBool(), &FBool);

                    F.IfElse(F.ArrContains(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx"))), [&] {
                        F.ArrRemoveItem(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx")));
                        FK2Val XorM = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Xor_IntInt"), { F.Var(TEXT("DiscardMarkedMask")), F.Var(TEXT("L_Bit")) });
                        F.Set(TEXT("DiscardMarkedMask"), XorM);
                        F.Set(TEXT("L_Toggled"), F.Bool(true));
                    }, [&] {
                        F.If(F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) < F.Var(TEXT("DiscardRequiredCount")), [&] {
                            F.ArrAdd(F.Var(TEXT("SelectedDiscardIndices")), F.Param(TEXT("CardIdx")));
                            FK2Val OrM = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Or_IntInt"), { F.Var(TEXT("DiscardMarkedMask")), F.Var(TEXT("L_Bit")) });
                            F.Set(TEXT("DiscardMarkedMask"), OrM);
                            F.Set(TEXT("L_Toggled"), F.Bool(true));
                        });
                    });

                    F.If(F.Var(TEXT("L_Toggled")), [&] {
                        FK2Val NewLen = F.ArrLen(F.Var(TEXT("SelectedDiscardIndices")));
                        FK2Val Ready = NewLen == F.Var(TEXT("DiscardRequiredCount"));
                        HUDSetEnabled(F, TEXT("BtnConfirmDiscard"), Ready);
                        F.Set(TEXT("bCachedCanConfirmDiscard"), Ready);
                        F.SelfCall(TEXT("SyncChoiceModeUI"));
                        FK2Val Hint = F.Var(TEXT("CachedHandLimitExceededText")) + F.Str(TEXT(" ("))
                            + HUDI2S(F, NewLen) + F.Str(TEXT("/")) + HUDI2S(F, F.Var(TEXT("DiscardRequiredCount"))) + F.Str(TEXT(")"));
                        HUDSetTB(F, TEXT("TxtPhaseHint"), Hint);
                        F.SelfCall(TEXT("SyncShotGlassCardHighlights"));
                    });
                }, [&] {
                    FK2Val CardID = F.ArrGet(HC, F.Param(TEXT("CardIdx")));
                    FK2Val NeedsTarget = F.BoolOr(CardID == F.Int(1), F.BoolOr(CardID == F.Int(4), CardID == F.Int(8)));
                    F.IfElse(NeedsTarget, [&] {
                        FK2Val NewSel = HUDSelInt(F, F.Var(TEXT("SelectedCardIdx")) == F.Param(TEXT("CardIdx")), F.Int(-1), F.Param(TEXT("CardIdx")));
                        F.Set(TEXT("SelectedCardIdx"), NewSel);
                        F.Set(TEXT("bGlassPickActive"), F.Var(TEXT("SelectedCardIdx")) >= F.Int(0));
                        F.SelfCall(TEXT("SyncShotGlassCardHighlights"));
                        F.SelfCall(TEXT("UpdateCardTooltip"));
                    }, [&] {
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
            FK2Val Idx = HUDSelInt(F, F.Var(TEXT("LocalHoveredCardIdx")) >= F.Int(0), F.Var(TEXT("LocalHoveredCardIdx")), F.Var(TEXT("SelectedCardIdx")));
            F.DeclareLocal(TEXT("L_Idx"), FK2Emitter::PinInt(), &Idx);

            FK2Val HC  = F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"));
            FK2Val HR  = F.ExtGet(Br, C.Bridge, TEXT("RepHandCardRanks"));
            FK2Val HReq = F.ExtGet(Br, C.Bridge, TEXT("RepHandRequiredAlcohol"));
            FK2Val MinCR = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(HC), F.ArrLen(HR) });
            FK2Val AllLen = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(HReq), MinCR });
            FK2Val ShowOk = F.BoolAnd(
                F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == F.Int(3), F.Var(TEXT("L_Idx")) >= F.Int(0)),
                F.Var(TEXT("L_Idx")) < AllLen);

            F.IfElse(ShowOk, [&] {
                HUDSetVis(F, TEXT("CardTooltipBox"), ESlateVisibility::HitTestInvisible);
                FK2Val CardName, CardDesc;
                F.Call(C.Loc, TEXT("GetSkillCardDisplayInfo"), {
                    FK2Arg::Named(TEXT("SkillID"), F.ArrGet(HC, F.Var(TEXT("L_Idx")))),
                    FK2Arg::Named(TEXT("Rank"),    F.ArrGet(HR, F.Var(TEXT("L_Idx")))),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(CardName, TEXT("Name")),
                    FK2Arg::Out(CardDesc, TEXT("Desc")),
                });
                HUDSetTB(F, TEXT("TxtCardTooltipTitle"), CardName);

                FK2Val ReqLbl;
                F.Call(C.Loc, TEXT("GetBarMenuStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(ReqLbl, TEXT("CardRequiredAlcoholLabel")),
                });
                FK2Val Full = CardDesc + F.Str(TEXT("\n\n")) + ReqLbl + HUDI2S(F, F.ArrGet(HReq, F.Var(TEXT("L_Idx"))));
                FK2Val CostVal = F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
                FK2Val CanAff = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= CostVal;
                FK2Val CostLbl = HUDSelStr(F, CanAff, F.Str(TEXT("\nСтоимость: ")), F.Str(TEXT("\nНе хватает монет: ")));
                FK2Val FinalDesc = HUDSelStr(F, CostVal > F.Int(0), Full + CostLbl + HUDI2S(F, CostVal), Full);
                HUDSetTB(F, TEXT("TxtCardTooltipDesc"), FinalDesc);
            }, [&] {
                HUDSetVis(F, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed);
            });
        }, [&] {
            HUDSetVis(F, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    // RaycastWorldTargets(Out OutGlassIdx, Out OutCardIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RaycastWorldTargets"), Diag, {
            FK2ParamSpec::Out(TEXT("OutGlassIdx"), FK2Emitter::PinInt()),
            FK2ParamSpec::Out(TEXT("OutCardIdx"),  FK2Emitter::PinInt()),
        });
        FK2Val Neg1 = F.Int(-1);
        FK2Val InitGD = F.Float(11.5f);
        FK2Val InitCD = F.Float(4.8f);
        F.Set(TEXT("OutGlassIdx"), Neg1);
        F.Set(TEXT("OutCardIdx"),  Neg1);
        F.DeclareLocal(TEXT("L_BestGlassDist"), FK2Emitter::PinFloat(), &InitGD);
        F.DeclareLocal(TEXT("L_BestCardDist"),  FK2Emitter::PinFloat(), &InitCD);

        F.If(!F.Var(TEXT("CachedBarCounter")).IsValidObj(), [&] {
            F.Set(TEXT("CachedBarCounter"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.Counter)),
            }));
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
                    F.DeclareLocal(TEXT("L_RayO"), FK2Emitter::PinStruct(TBaseStructure<FVector>::Get()), &RayO);
                    F.DeclareLocal(TEXT("L_RayD"), FK2Emitter::PinStruct(TBaseStructure<FVector>::Get()), &RayD);

                    // A. 3D Shot Glass Raycast (stationary ShotRing0..2 + (0,0,5.5))
                    FK2Val ShufT = F.ExtGet(BC, C.Counter, TEXT("ShuffleTimer"));
                    F.If(F.BoolAnd(F.Var(TEXT("bGlassPickActive")), ShufT <= F.Float(0.0f)), [&] {
                        FK2Val OffZ = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(0.0f), F.Float(0.0f), F.Float(5.5f) });
                        for (int32 i = 0; i < 3; ++i) {
                            const FName RingN(*FString::Printf(TEXT("ShotRing%d"), i));
                            const FName BrkN(*FString::Printf(TEXT("GlassBroken%d"), i));
                            const FName TknN(*FString::Printf(TEXT("GlassTaken%d"), i));
                            FK2Val CanG = !F.BoolOr(F.ExtGet(BC, C.Counter, BrkN), F.ExtGet(BC, C.Counter, TknN));
                            F.If(CanG, [&] {
                                FK2Val WLoc = F.CallOn(F.ExtGet(BC, C.Counter, RingN), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                                FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), {
                                    FK2Arg::Named(TEXT("Point"), WLoc + OffZ),
                                    FK2Arg::Named(TEXT("LineOrigin"), F.Var(TEXT("L_RayO"))),
                                    FK2Arg::Named(TEXT("LineDirection"), F.Var(TEXT("L_RayD"))),
                                });
                                F.If(Dist < F.Var(TEXT("L_BestGlassDist")), [&] {
                                    F.Set(TEXT("OutGlassIdx"), F.Int(i));
                                    F.Set(TEXT("L_BestGlassDist"), Dist);
                                });
                            });
                        }
                    });

                    // B. 3D Left-Hand Card Fan Raycast (1P FOV-corrected FPCard0..9)
                    F.If(F.BoolAnd(F.Var(TEXT("bCardPickActive")), F.ExtGet(BC, C.Counter, TEXT("ShuffleTimer")) <= F.Float(0.22f)), [&] {
                        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedShotGlass"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                                FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.Shot)),
                            }));
                        });
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            for (int32 i = 0; i < 10; ++i) {
                                const FName FPN(*FString::Printf(TEXT("FPCard%d"), i));
                                F.If(F.Int(i) < F.Var(TEXT("LocalHandLen")), [&] {
                                    FK2Val CLoc = F.CallOn(F.ExtGet(SG, C.Shot, FPN), USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"));
                                    FK2Val Corr = F.Call(UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("CalcFirstPersonFOVPositionCorrection"), {
                                        FK2Arg::Named(TEXT("PlayerController"), PC),
                                        FK2Arg::Named(TEXT("origPos"), CLoc),
                                    });
                                    FK2Val CDist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), {
                                        FK2Arg::Named(TEXT("Point"), Corr),
                                        FK2Arg::Named(TEXT("LineOrigin"), F.Var(TEXT("L_RayO"))),
                                        FK2Arg::Named(TEXT("LineDirection"), F.Var(TEXT("L_RayD"))),
                                    });
                                    F.If(CDist < F.Var(TEXT("L_BestCardDist")), [&] {
                                        F.Set(TEXT("OutCardIdx"), F.Int(i));
                                        F.Set(TEXT("L_BestCardDist"), CDist);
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
        F.If(!F.Var(TEXT("bConfirmStopOpen")), [&] {
            FK2Val OutG, OutC;
            F.SelfCall(TEXT("RaycastWorldTargets"), {
                FK2Arg::Out(OutG, TEXT("OutGlassIdx")),
                FK2Arg::Out(OutC, TEXT("OutCardIdx")),
            });
            F.DeclareLocal(TEXT("L_G"), FK2Emitter::PinInt(), &OutG);
            F.DeclareLocal(TEXT("L_C"), FK2Emitter::PinInt(), &OutC);
            F.IfElse(F.BoolAnd(F.Var(TEXT("bGlassPickActive")), F.Var(TEXT("L_G")) >= F.Int(0)), [&] {
                F.SelfCall(TEXT("HandleGlassClicked"), { FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("L_G"))) });
            }, [&] {
                F.If(F.BoolAnd(F.Var(TEXT("bCardPickActive")), F.Var(TEXT("L_C")) >= F.Int(0)), [&] {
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
            FK2Val DoCard = F.BoolAnd(F.Var(TEXT("CachedBattlePhase")) == F.Int(3), F.Var(TEXT("SelectedCardIdx")) >= F.Int(0));
            F.IfElse(DoCard, [&] {
                F.CallOn(Br, C.Bridge, TEXT("Server_UseTrickCard"), {
                    FK2Arg::Named(TEXT("HandIndex"), F.Var(TEXT("SelectedCardIdx"))),
                    FK2Arg::Named(TEXT("TargetGlassIdx"), F.Param(TEXT("GlassIdx"))),
                });
                F.Set(TEXT("SelectedCardIdx"), F.Int(-1));
            }, [&] {
                F.If(F.Var(TEXT("CachedBattlePhase")) == F.Int(5), [&] {
                    FK2Val GMAct = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                        FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.GM)),
                    });
                    F.TryCast(GMAct, C.GM, [&](const FK2Val& GM) {
                        FK2Val BC = F.ExtGet(GM, C.GM, TEXT("BattleCore"));
                        F.If(BC.IsValidObj(), [&] {
                            F.IfElse(F.ExtGet(BC, C.Core, TEXT("bTwoHandsActive")), [&] {
                                FK2Val P0 = F.Var(TEXT("PendingTwoHandsGlass0"));
                                F.DeclareLocal(TEXT("L_P0"), FK2Emitter::PinInt(), &P0);
                                F.IfElse(F.Var(TEXT("L_P0")) >= F.Int(0), [&] {
                                    F.If(F.Var(TEXT("L_P0")) != F.Param(TEXT("GlassIdx")), [&] {
                                        F.CallOn(Br, C.Bridge, TEXT("Server_SelectGlass"), {
                                            FK2Arg::Named(TEXT("GlassIdx0"), F.Var(TEXT("L_P0"))),
                                            FK2Arg::Named(TEXT("GlassIdx1"), F.Param(TEXT("GlassIdx"))),
                                        });
                                        F.Set(TEXT("PendingTwoHandsGlass0"), F.Int(-1));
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
