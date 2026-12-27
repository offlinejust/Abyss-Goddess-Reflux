#include "DGRK2PlayerHUDInternal.h"

#include "CommunicationComponent.h"
#include "Components/Widget.h"
#include "GameFramework/Pawn.h"
#include "PlayerCharacter.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

bool BuildPlayerHUDAnimations(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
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

    // 3. UpdateGlassTooltip() — displays DRG beer description + mapped DGR card below top-left finish menu
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("UpdateGlassTooltip"), Diag);
        F.Local(TEXT("L_ShowTip"), F.Bool(false));
        FK2Val GIdx = F.Var(TEXT("LocalHoveredGlassIdx"));
        F.If(F.BoolAnd(F.Var(TEXT("bGlassHoverActive")), F.BoolAnd(GIdx >= 0, GIdx < F.ArrLen(F.Var(TEXT("CachedBoardDrinkIDs"))))), [&] {
            FK2Val IsOpen = F.Select(GIdx < F.ArrLen(F.Var(TEXT("CachedBoardGlassOpened"))), FK2Emitter::PinBool(),
                [&] { return F.ArrGet(F.Var(TEXT("CachedBoardGlassOpened")), GIdx); },
                [&] { return F.Bool(false); });
            FK2Val IsBrk  = F.Select(GIdx < F.ArrLen(F.Var(TEXT("CachedBoardGlassBroken"))), FK2Emitter::PinBool(),
                [&] { return F.ArrGet(F.Var(TEXT("CachedBoardGlassBroken")), GIdx); },
                [&] { return F.Bool(false); });
            F.If(F.BoolAnd(F.BoolOr(IsOpen, F.Var(TEXT("CachedBattlePhase")) == 1), !IsBrk), [&] {
                FK2Val DID = F.ArrGet(F.Var(TEXT("CachedBoardDrinkIDs")), GIdx);
                FK2Val bOk, DN, DD, AlcT, CN, CD;
                F.Call(C.Loc, TEXT("GetDrinkCardTooltipByID"), {
                    FK2Arg::Named(TEXT("DrinkID"),         DID),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(bOk,  TEXT("bFound")),
                    FK2Arg::Out(DN,   TEXT("DrinkName")),
                    FK2Arg::Out(DD,   TEXT("DrinkDesc")),
                    FK2Arg::Out(AlcT, TEXT("AlcoholText")),
                    FK2Arg::Out(CN,   TEXT("CardName")),
                    FK2Arg::Out(CD,   TEXT("CardDesc")),
                });
                F.If(bOk, [&] {
                    F.Set(TEXT("L_ShowTip"), true);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerName"), DN);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerAlc"),  AlcT);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerDesc"), DD);
                    SetTextBlockString(F, TEXT("TxtGlassTipCardName"), CN);
                    SetTextBlockString(F, TEXT("TxtGlassTipCardDesc"), CD);
                });
            });
        });
        SetWidgetVisibilityIf(F, TEXT("GlassTooltipBox"), F.Var(TEXT("L_ShowTip")));
        F.End();
    }

    // 4. OnClosed override (UWindowWidget) — always clear bLastVisible, close help drawer, and restore native Space Rig HUD
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("OnClosed"), Diag);
        Ev.Set(TEXT("bLastVisible"), false);
        SetWidgetVisibility(Ev, TEXT("GlassTooltipBox"), ESlateVisibility::Collapsed);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            Ev.CallOn(Br, C.Bridge, TEXT("CloseHelpDrawer"));
            Ev.CallOn(Br, C.Bridge, TEXT("RestoreVanillaSpaceRigHUD"));
        });
        Ev.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
