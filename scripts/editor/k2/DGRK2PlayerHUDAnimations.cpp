#include "DGRK2PlayerHUDInternal.h"

#include "CommunicationComponent.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/Widget.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMathLibrary.h"
#include "PlayerCharacter.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

bool BuildPlayerHUDAnimations(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType TxtT  = FK2Emitter::PinText();

    // 1. Dwarf shout forwarding handlers (guarded by bLastVisible so cached HUD never fires outside round)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleDwarfSubtitleShout"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"),   CharT),
            FK2ParamSpec::In(TEXT("InText"),     TxtT),
            FK2ParamSpec::In(TEXT("InDuration"), FltT),
        });
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            FK2Val SubW = Ev.Var(TEXT("RoundVanillaHUDSubtitles"));
            Ev.If(SubW.IsValidObj(), [&] {
                Ev.CallOn(SubW, C.HUDSub, TEXT("OnSubtitleShoutStart"), {
                    FK2Arg::Named(TEXT("InSender"),   Ev.Param(TEXT("InSender"))),
                    FK2Arg::Named(TEXT("InText"),     Ev.Param(TEXT("InText"))),
                    FK2Arg::Named(TEXT("InDuration"), Ev.Param(TEXT("InDuration"))),
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleDwarfPlayerShout"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"),   CharT),
            FK2ParamSpec::In(TEXT("InText"),     TxtT),
            FK2ParamSpec::In(TEXT("InDuration"), FltT),
        });
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            FK2Val SubW = Ev.Var(TEXT("RoundVanillaHUDSubtitles"));
            Ev.If(SubW.IsValidObj(), [&] {
                Ev.CallOn(SubW, C.HUDSub, TEXT("OnPlayerShoutStart"), {
                    FK2Arg::Named(TEXT("InSender"),   Ev.Param(TEXT("InSender"))),
                    FK2Arg::Named(TEXT("InText"),     Ev.Param(TEXT("InText"))),
                    FK2Arg::Named(TEXT("InDuration"), Ev.Param(TEXT("InDuration"))),
                });
            });
        });
        Ev.End();
    }

    // 2. RebindDwarfSubtitles() — avoids double-firing if vanilla HUD_Subtitles already bound to CurrentComm,
    //    and rebinds cleanly if the player swapped dwarf class while W_DGR_PlayerHUD stayed cached in WindowManager.
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RebindDwarfSubtitles"), Diag);
        FK2Val SubW = F.Var(TEXT("RoundVanillaHUDSubtitles"));
        F.If(SubW.IsValidObj(), [&] {
            FK2Val Pawn = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayerPawn"));
            F.TryCast(Pawn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                FK2Val CurComm = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"));
                F.If(CurComm.IsValidObj(), [&] {
                    FK2Val VanillaComm = F.ExtGet(SubW, C.HUDSub, TEXT("Communication"));
                    FK2Val AlreadySame = F.BoolOr(CurComm == F.Var(TEXT("BoundDwarfCommComp")), CurComm == VanillaComm);
                    F.If(!AlreadySame, [&] {
                        FK2Val OldC = F.Var(TEXT("BoundDwarfCommComp"));
                        F.If(OldC.IsValidObj(), [&] {
                            F.UnbindDelegate(OldC, UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleDwarfSubtitleShout"));
                            F.UnbindDelegate(OldC, UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleDwarfPlayerShout"));
                        });
                        F.BindDelegate(CurComm, UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleDwarfSubtitleShout"));
                        F.BindDelegate(CurComm, UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleDwarfPlayerShout"));
                        F.Set(TEXT("BoundDwarfCommComp"), CurComm);
                        F.ExtSet(SubW, C.HUDSub, TEXT("Communication"), CurComm);
                        F.Set(TEXT("DwarfSubRebindCount"), F.Var(TEXT("DwarfSubRebindCount")) + 1);
                    });
                });
            });
        });
        F.End();
    }

    // 3. ResetCardGainAnim()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ResetCardGainAnim"), Diag);
        F.Set(TEXT("bCardGainAnimActive"), false);
        F.Set(TEXT("bCardGainFlipped"),    false);
        F.Set(TEXT("CardGainElapsed"),     0.0f);
        F.ArrClear(F.Var(TEXT("PendingCardGainDrinks")));
        F.ArrClear(F.Var(TEXT("PendingCardGainSkills")));
        F.ArrClear(F.Var(TEXT("PendingCardGainRanks")));
        SetWidgetVisibility(F, TEXT("BoxCardGainFly"), ESlateVisibility::Collapsed);
        F.End();
    }

    // 4. StartNextCardGainAnim()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("StartNextCardGainAnim"), Diag);
        FK2Val HasQ = F.BoolAnd(F.ArrLen(F.Var(TEXT("PendingCardGainDrinks"))) > 0,
                                F.ArrLen(F.Var(TEXT("PendingCardGainSkills"))) > 0);
        F.IfElse(HasQ, [&] {
            FK2Val DID = F.ArrGet(F.Var(TEXT("PendingCardGainDrinks")), 0);
            FK2Val SID = F.ArrGet(F.Var(TEXT("PendingCardGainSkills")), 0);
            FK2Val Rk  = F.Select(F.ArrLen(F.Var(TEXT("PendingCardGainRanks"))) > 0, IntT,
                                  [&] { return F.ArrGet(F.Var(TEXT("PendingCardGainRanks")), 0); },
                                  [&] { return F.Int(1); });
            F.ArrRemoveAt(F.Var(TEXT("PendingCardGainDrinks")), F.Int(0));
            F.ArrRemoveAt(F.Var(TEXT("PendingCardGainSkills")), F.Int(0));
            F.If(F.ArrLen(F.Var(TEXT("PendingCardGainRanks"))) > 0, [&] {
                F.ArrRemoveAt(F.Var(TEXT("PendingCardGainRanks")), F.Int(0));
            });

            FK2Val DrinkIcon;
            F.Call(C.Loc, TEXT("GetDrinkDisplayInfo"), {
                FK2Arg::Named(TEXT("DrinkID"),         DID),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(DrinkIcon, TEXT("IconPath")),
            });
            FK2Val CardName, CardIcon;
            F.Call(C.Loc, TEXT("GetSkillCardDisplayInfo"), {
                FK2Arg::Named(TEXT("SkillID"),         SID),
                FK2Arg::Named(TEXT("Rank"),            Rk),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(CardName, TEXT("Name")),
                FK2Arg::Out(CardIcon, TEXT("IconPath")),
            });

            SetImageFromPath(F, TEXT("ImgCardGainDrink"), DrinkIcon);
            SetImageFromPath(F, TEXT("ImgCardGainCard"),  CardIcon);
            SetTextBlockString(F, TEXT("TxtCardGainName"), CardName);

            SetWidgetVisibility(F, TEXT("ImgCardGainDrink"), ESlateVisibility::HitTestInvisible);
            SetWidgetVisibility(F, TEXT("ImgCardGainCard"),  ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("TxtCardGainName"),  ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("BoxCardGainFly"),   ESlateVisibility::HitTestInvisible);

            F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
                FK2Arg::Named(TEXT("Translation"), MakeVector2D(F, F.Float(0.0f), F.Float(0.0f))),
            });
            F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderScale"), {
                FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, F.Float(0.6f), F.Float(0.6f))),
            });
            F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), {
                FK2Arg::Named(TEXT("InOpacity"), F.Float(1.0f)),
            });

            F.Set(TEXT("CardGainElapsed"),     0.0f);
            F.Set(TEXT("bCardGainFlipped"),    false);
            F.Set(TEXT("bCardGainAnimActive"), true);
            F.Set(TEXT("CardGainAnimCount"),   F.Var(TEXT("CardGainAnimCount")) + 1);
        }, [&] {
            F.Set(TEXT("bCardGainAnimActive"), false);
            SetWidgetVisibility(F, TEXT("BoxCardGainFly"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    // 5. EnqueueCardGainAnim(DrinkID, SkillID, Rank)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnqueueCardGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
            FK2ParamSpec::In(TEXT("Rank"),    IntT),
        });
        F.If(F.BoolAnd(F.Param(TEXT("DrinkID")) > 0, F.Param(TEXT("SkillID")) > 0), [&] {
            F.ArrAdd(F.Var(TEXT("PendingCardGainDrinks")), F.Param(TEXT("DrinkID")));
            F.ArrAdd(F.Var(TEXT("PendingCardGainSkills")), F.Param(TEXT("SkillID")));
            F.ArrAdd(F.Var(TEXT("PendingCardGainRanks")),  F.Param(TEXT("Rank")));
            F.If(!F.Var(TEXT("bCardGainAnimActive")), [&] {
                F.SelfCall(TEXT("StartNextCardGainAnim"));
            });
        });
        F.End();
    }

    // 6. TickCardGainAnim(DeltaTime): 0..0.38 beer pop-in -> 0.38..0.55 flip to card -> 0.55..0.95 fly into dwarf
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("TickCardGainAnim"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaTime"), FltT),
        });
        F.If(F.Var(TEXT("bCardGainAnimActive")), [&] {
            F.Set(TEXT("CardGainElapsed"), F.Var(TEXT("CardGainElapsed")) + F.Param(TEXT("DeltaTime")));
            FK2Val T = F.Var(TEXT("CardGainElapsed"));
            F.IfElse(T < 0.38f, [&] {
                FK2Val A  = ClampFloat(F, T / 0.38f, F.Float(0.0f), F.Float(1.0f));
                FK2Val Sc = F.Float(0.60f) + (A * 0.55f);
                F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderScale"), {
                    FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, Sc, Sc)),
                });
            }, [&] {
                F.IfElse(T < 0.55f, [&] {
                    FK2Val A = ClampFloat(F, (T - 0.38f) / 0.17f, F.Float(0.0f), F.Float(1.0f));
                    F.If(F.BoolAnd(!F.Var(TEXT("bCardGainFlipped")), A >= 0.50f), [&] {
                        F.Set(TEXT("bCardGainFlipped"), true);
                        SetWidgetVisibility(F, TEXT("ImgCardGainDrink"), ESlateVisibility::Collapsed);
                        SetWidgetVisibility(F, TEXT("ImgCardGainCard"),  ESlateVisibility::HitTestInvisible);
                        SetWidgetVisibility(F, TEXT("TxtCardGainName"),  ESlateVisibility::HitTestInvisible);
                        PlayHUDClickSE(F, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TrickCardServe.SW_DGR_TrickCardServe"));
                    });
                    FK2Val AbsFlip = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), { (A * 2.0f) - 1.0f });
                    FK2Val ScX     = FMax(F, AbsFlip * 1.10f, F.Float(0.04f));
                    F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderScale"), {
                        FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, ScX, F.Float(1.10f))),
                    });
                }, [&] {
                    F.IfElse(T < 0.95f, [&] {
                        FK2Val A   = ClampFloat(F, (T - 0.55f) / 0.40f, F.Float(0.0f), F.Float(1.0f));
                        FK2Val Ease = A * A;
                        FK2Val Sc  = F.Float(1.10f) - (Ease * 0.75f);
                        FK2Val Op  = F.Float(1.0f)  - (Ease * 0.92f);
                        F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
                            FK2Arg::Named(TEXT("Translation"), MakeVector2D(F, F.Float(0.0f), Ease * 420.0f)),
                        });
                        F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderScale"), {
                            FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, Sc, Sc)),
                        });
                        F.CallOn(F.Var(TEXT("BoxCardGainFly")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), {
                            FK2Arg::Named(TEXT("InOpacity"), Op),
                        });
                    }, [&] {
                        F.SelfCall(TEXT("StartNextCardGainAnim"));
                    });
                });
            });
        });
        F.End();
    }

    // 7. OnClosed override (UWindowWidget) — always clear bLastVisible, reset card flight, close help drawer, and restore native Space Rig HUD
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("OnClosed"), Diag);
        Ev.Set(TEXT("bLastVisible"), false);
        Ev.SelfCall(TEXT("ResetCardGainAnim"));
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            Ev.CallOn(Br, C.Bridge, TEXT("CloseHelpDrawer"));
            Ev.CallOn(Br, C.Bridge, TEXT("RestoreVanillaSpaceRigHUD"));
        });
        Ev.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
