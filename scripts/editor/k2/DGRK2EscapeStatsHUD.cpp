#include "DGRK2EscapeStatsHUD.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

UWidgetBlueprint* BuildEscapeStatsPanel(UBlueprint* BattleMathBP, UBlueprint* SoulCatalogBP, UBlueprint* LocBP, FString& OutErr) {
    if (!BattleMathBP || !BattleMathBP->GeneratedClass ||
        !SoulCatalogBP || !SoulCatalogBP->GeneratedClass ||
        !LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("Null BP dependency in BuildEscapeStatsPanel");
        return nullptr;
    }

    FK2Diag Diag;
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_EscapeStatsPanel"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create W_DGR_EscapeStatsPanel");
        return nullptr;
    }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas();

    FFloatProperty* WrapAtProp = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"));
    auto MakeWrapTxt = [&](FName Name, const TCHAR* DefText, int32 Size, const FLinearColor& Col, float WrapPx = 340.0f) {
        UTextBlock* TB = UI.AddTextBlock(Name, DefText, Size, Col, true);
        TB->SetAutoWrapText(true);
        if (WrapAtProp && WrapPx > 0.0f) WrapAtProp->SetPropertyValue_InContainer(TB, WrapPx);
        return TB;
    };

    // Toggle button styled 1:1 like vanilla DRG ESC "ВЫЙТИ" button (crisp 1px white-steel outline, pure dark fill, shadowless white uppercase)
    UBorder* BtnFrame = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BtnToggleFrame"));
    BtnFrame->SetBrushColor(FLinearColor(0.84f, 0.86f, 0.90f, 0.92f));
    BtnFrame->SetPadding(FMargin(1.0f));
    UButton* BtnToggle = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnToggleDGRStats"));
    BtnToggle->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle St = BtnToggle->WidgetStyle;
        auto SetFlat = [](FSlateBrush& B, const FLinearColor& Col) {
            B.SetResourceObject(nullptr);
            B.DrawAs = ESlateBrushDrawType::Box;
            B.TintColor = FSlateColor(Col);
        };
        SetFlat(St.Normal,   FLinearColor(0.015f, 0.018f, 0.022f, 0.86f));
        SetFlat(St.Hovered,  FLinearColor(0.14f,  0.16f,  0.20f,  0.94f));
        SetFlat(St.Pressed,  FLinearColor(0.24f,  0.27f,  0.32f,  0.98f));
        SetFlat(St.Disabled, FLinearColor(0.02f,  0.025f, 0.03f,  0.60f));
        St.NormalPadding  = FMargin(10.0f, 4.0f);
        St.PressedPadding = FMargin(10.0f, 5.0f, 10.0f, 3.0f);
        BtnToggle->WidgetStyle = St;
    }
    UTextBlock* ToggleLbl = UI.AddTextBlock(TEXT("TxtToggleLabel"), TEXT("DGR СТАТУС"), 14, FLinearColor(0.96f, 0.97f, 0.99f, 1.0f), false);
    ToggleLbl->SetJustification(ETextJustify::Center);
    ToggleLbl->SetShadowOffset(FVector2D::ZeroVector);
    ToggleLbl->SetShadowColorAndOpacity(FLinearColor::Transparent);
    BtnToggle->SetContent(ToggleLbl);
    BtnFrame->SetContent(BtnToggle);
    if (UCanvasPanelSlot* BS = Root->AddChildToCanvas(BtnFrame)) {
        BS->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
        BS->SetAlignment(FVector2D(1.0f, 1.0f));
        BS->SetOffsets(FMargin(-32.0f, -26.0f, 160.0f, 32.0f));
    }

    // Auto-sized collapsible stats drawer anchored above bottom-right toggle button (never clips long card/soul lists)
    UBorder* Drawer = UI.AddCanvasBorder(Root, TEXT("StatsDrawer"),
        FAnchors(1.0f, 1.0f, 1.0f, 1.0f), FMargin(-32.0f, -68.0f, 0.0f, 0.0f),
        FVector2D(1.0f, 1.0f), FLinearColor(0.035f, 0.038f, 0.055f, 0.94f), false, FMargin(22.0f, 16.0f), true);
    Drawer->SetVisibility(ESlateVisibility::Collapsed);

    USizeBox* DrawerSizeBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DrawerSizeBox"));
    DrawerSizeBox->SetWidthOverride(760.0f);
    Drawer->SetContent(DrawerSizeBox);

    UVerticalBox* MainVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DrawerVBox"));
    DrawerSizeBox->SetContent(MainVBox);

    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtHeader"), TEXT("DRUNKEN GODDESS REFLUX"), 20, FLinearColor(1.0f, 0.72f, 0.16f, 1.0f), 700.0f))) {
        VS->SetPadding(FMargin(0, 0, 0, 8));
    }
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtRunLine"), TEXT(""), 15, FLinearColor(0.95f, 0.92f, 0.85f, 1.0f), 700.0f))) {
        VS->SetPadding(FMargin(0, 0, 0, 10));
    }

    UHorizontalBox* Cols = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ColsHBox"));
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(Cols)) VS->SetHorizontalAlignment(HAlign_Fill);

    UVerticalBox* LeftCol = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftCol"));
    if (UHorizontalBoxSlot* HS = Cols->AddChildToHorizontalBox(LeftCol)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetPadding(FMargin(0, 0, 16, 0));
    }
    LeftCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtStatsTitle"), TEXT("ХАРАКТЕРИСТИКИ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f)));
    if (UVerticalBoxSlot* VS = LeftCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtStatsBody"), TEXT(""), 14, FLinearColor(0.92f, 0.94f, 0.98f, 1.0f)))) {
        VS->SetPadding(FMargin(0, 4, 0, 10));
    }
    LeftCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtCardsTitle"), TEXT("РАНГИ КАРТ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f)));
    if (UVerticalBoxSlot* VS = LeftCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtCardsBody"), TEXT(""), 13, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f)))) {
        VS->SetPadding(FMargin(0, 4, 0, 0));
    }

    UVerticalBox* RightCol = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightCol"));
    if (UHorizontalBoxSlot* HS = Cols->AddChildToHorizontalBox(RightCol)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    RightCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtSoulsTitle"), TEXT("ДУШИ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f)));
    if (UVerticalBoxSlot* VS = RightCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtSoulsBody"), TEXT(""), 13, FLinearColor(0.88f, 0.96f, 0.90f, 1.0f)))) {
        VS->SetPadding(FMargin(0, 4, 0, 10));
    }
    RightCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtBuffsTitle"), TEXT("ДУШИ НА РАУНД"), 15, FLinearColor(0.60f, 0.85f, 1.0f, 1.0f)));
    if (UVerticalBoxSlot* VS = RightCol->AddChildToVerticalBox(MakeWrapTxt(TEXT("TxtBuffsBody"), TEXT(""), 13, FLinearColor(0.84f, 0.92f, 1.0f, 1.0f)))) {
        VS->SetPadding(FMargin(0, 4, 0, 0));
    }

    UI.MarkAllVariables();
    FK2Emitter::AddVariable(WBP, TEXT("bDrawerOpen"), FK2Emitter::PinBool(), { TEXT("false") }, Diag);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    UClass* MathCls = BattleMathBP->GeneratedClass;
    UClass* CatCls  = SoulCatalogBP->GeneratedClass;
    UClass* LocCls  = LocBP->GeneratedClass;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();

    // RefreshStatsData(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshStatsData"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentLevel"),   IntT),
            FK2ParamSpec::In(TEXT("CurrentRound"),   IntT),
            FK2ParamSpec::In(TEXT("bHardMode"),      BoolT),
            FK2ParamSpec::In(TEXT("bPaidEntry"),     BoolT),
            FK2ParamSpec::In(TEXT("HellCoins"),      IntT),
            FK2ParamSpec::In(TEXT("LiverXP"),        IntT),
            FK2ParamSpec::In(TEXT("AlcoholMax"),     IntT),
            FK2ParamSpec::In(TEXT("AlcPenalty"),     IntT),
            FK2ParamSpec::In(TEXT("CurrentLP"),      IntT),
            FK2ParamSpec::In(TEXT("ActiveSoulsCsv"), StrT),
            FK2ParamSpec::In(TEXT("RoundBuffsCsv"),  StrT),
            FK2ParamSpec::In(TEXT("CardRanksCsv"),   StrT),
        });

        FK2Val Col;
        F.Call(LocCls, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Str(TEXT(""))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = StringEqualsIgnoreCase(F, Col, F.Str(TEXT("ru")));
        auto LocPick = [&](const TCHAR* Ru, const TCHAR* En) {
            return SelectString(F, IsRu, F.Str(Ru), F.Str(En));
        };

        SetTextBlockString(F, TEXT("TxtToggleLabel"), LocPick(TEXT("DGR СТАТУС"),    TEXT("DGR STATUS")));
        SetTextBlockString(F, TEXT("TxtStatsTitle"),  LocPick(TEXT("ПЕЧЕНЬ И СТАТЫ"), TEXT("LIVER & STATS")));
        SetTextBlockString(F, TEXT("TxtCardsTitle"),  LocPick(TEXT("РАНГИ КАРТ"),     TEXT("CARD RANKS")));
        SetTextBlockString(F, TEXT("TxtBuffsTitle"),  LocPick(TEXT("ДУШИ НА РАУНД"),  TEXT("ROUND SOULS")));

        FK2Val Lv, CurXP, ReqXP, BaseAlc, BaseHand, Tricks, MaxLP, SoulCap;
        F.Call(MathCls, TEXT("CalcLiverXPProgress"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Param(TEXT("LiverXP"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Lv, TEXT("Level")),       FK2Arg::Out(CurXP, TEXT("CurInLevelXP")),
            FK2Arg::Out(ReqXP, TEXT("ReqForNextXP")), FK2Arg::Out(BaseAlc, TEXT("AlcoholMax")),
            FK2Arg::Out(BaseHand, TEXT("HandLimit")), FK2Arg::Out(Tricks, TEXT("TrickCount")),
            FK2Arg::Out(MaxLP, TEXT("MaxLP")),    FK2Arg::Out(SoulCap, TEXT("SoulCapacity")),
        });

        FK2Val HardStr = SelectString(F, F.Param(TEXT("bHardMode")), LocPick(TEXT("  [СЛОЖНЫЙ]"), TEXT("  [HARD]")), F.Str(TEXT("")));
        FK2Val PaidStr = SelectString(F, F.Param(TEXT("bPaidEntry")),
            LocPick(TEXT("Вход оплачен"), TEXT("Entry paid")),
            LocPick(TEXT("Вход не оплачен"), TEXT("Entry unpaid")));
        FK2Val RunLine = LocPick(TEXT("Забег: Ур. "), TEXT("Run: Lv. ")) + IntToString(F, F.Param(TEXT("CurrentLevel")))
                       + LocPick(TEXT(", Раунд "), TEXT(", Round ")) + IntToString(F, F.Param(TEXT("CurrentRound")))
                       + HardStr + TEXT("  |  ") + PaidStr
                       + LocPick(TEXT("  |  Монеты ада: "), TEXT("  |  Hell Coins: ")) + IntToString(F, F.Param(TEXT("HellCoins"))) + TEXT("/999");
        SetTextBlockString(F, TEXT("TxtRunLine"), RunLine);

        // Passive souls list & bonuses
        F.Local(TEXT("PassHandB"), F.Int(0));
        F.Local(TEXT("PassFreeB"), F.Int(0));
        F.Local(TEXT("PassCnt"),   F.Int(0));
        F.Local(TEXT("SoulsOut"),  F.Str(TEXT("")));

        F.If(StringLength(F, F.Param(TEXT("ActiveSoulsCsv"))) > 0, [&] {
            F.ForEach(ParseIntoArray(F, F.Param(TEXT("ActiveSoulsCsv")), TEXT(",")), [&](const FK2Val&, const FK2Val& Tok) {
                F.If(StringLength(F, Tok) > 0, [&] {
                    F.Set(TEXT("PassCnt"), F.Var(TEXT("PassCnt")) + 1);
                    FK2Val RN = StringToName(F, Tok);
                    FK2Val HB, FB;
                    F.Call(CatCls, TEXT("GetSoulSpec"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Out(HB, TEXT("HandLimitBonus")),
                        FK2Arg::Out(FB, TEXT("FreeChangeBonus")),
                    });
                    F.Set(TEXT("PassHandB"), F.Var(TEXT("PassHandB")) + HB);
                    F.Set(TEXT("PassFreeB"), F.Var(TEXT("PassFreeB")) + FB);
                    FK2Val SN, SE;
                    F.Call(CatCls, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SN, TEXT("SoulName")),
                    });
                    F.Call(CatCls, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SE, TEXT("ShortEffect")),
                    });
                    F.Set(TEXT("SoulsOut"), F.Var(TEXT("SoulsOut")) + TEXT("• ") + SN + TEXT(" — ") + SE + TEXT("\n"));
                });
            });
        });
        F.If(F.Var(TEXT("PassCnt")) == 0, [&] {
            F.Set(TEXT("SoulsOut"), LocPick(TEXT("Нет пассивных душ"), TEXT("No passive souls")));
        });
        SetTextBlockString(F, TEXT("TxtSoulsTitle"),
            LocPick(TEXT("ПАССИВНЫЕ ДУШИ ("), TEXT("PASSIVE SOULS (")) + IntToString(F, F.Var(TEXT("PassCnt"))) + TEXT("/") + IntToString(F, SoulCap) + TEXT(")"));
        SetTextBlockString(F, TEXT("TxtSoulsBody"), F.Var(TEXT("SoulsOut")));

        // Round buffs list
        F.Local(TEXT("BuffsOut"), F.Str(TEXT("")));
        F.If(StringLength(F, F.Param(TEXT("RoundBuffsCsv"))) > 0, [&] {
            F.ForEach(ParseIntoArray(F, F.Param(TEXT("RoundBuffsCsv")), TEXT(",")), [&](const FK2Val&, const FK2Val& Tok) {
                F.If(StringLength(F, Tok) > 0, [&] {
                    FK2Val RN = StringToName(F, Tok);
                    FK2Val SN, SE;
                    F.Call(CatCls, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SN, TEXT("SoulName")),
                    });
                    F.Call(CatCls, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SE, TEXT("ShortEffect")),
                    });
                    F.Set(TEXT("BuffsOut"), F.Var(TEXT("BuffsOut")) + TEXT("• ") + SN + TEXT(" — ") + SE + TEXT("\n"));
                });
            });
        });
        F.If(StringLength(F, F.Var(TEXT("BuffsOut"))) == 0, [&] {
            F.Set(TEXT("BuffsOut"), LocPick(TEXT("Нет активных/ожидающих баффов"), TEXT("No active/pending round buffs")));
        });
        SetTextBlockString(F, TEXT("TxtBuffsBody"), F.Var(TEXT("BuffsOut")));

        // Core liver stats block
        FK2Val RawAlc = MaxInt(F, F.Param(TEXT("AlcoholMax")), BaseAlc);
        FK2Val Pen    = MaxInt(F, F.Param(TEXT("AlcPenalty")), F.Int(0));
        FK2Val EffAlc = MaxInt(F, RawAlc - Pen, F.Int(1));
        FK2Val PenSuf = SelectString(F, Pen > 0, F.Str(TEXT(", -")) + IntToString(F, Pen), F.Str(TEXT("")));
        FK2Val StatsBody =
            LocPick(TEXT("Уровень печени: "), TEXT("Liver Level: ")) + IntToString(F, Lv) + TEXT(" (XP ") + IntToString(F, CurXP) + TEXT("/") + IntToString(F, ReqXP) + TEXT(")\n")
            + LocPick(TEXT("Предел опьянения: "), TEXT("Alcohol Max: ")) + IntToString(F, EffAlc) + LocPick(TEXT(" (база "), TEXT(" (base ")) + IntToString(F, BaseAlc) + PenSuf + TEXT(")\n")
            + LocPick(TEXT("Лимит руки: "), TEXT("Hand Limit: ")) + IntToString(F, BaseHand + F.Var(TEXT("PassHandB")))
            + LocPick(TEXT("  |  Трюки: "), TEXT("  |  Tricks: ")) + IntToString(F, Tricks) + TEXT("\n")
            + LocPick(TEXT("Бесплатные замены: "), TEXT("Free rerolls: ")) + IntToString(F, F.Var(TEXT("PassFreeB")))
            + LocPick(TEXT("  |  Железная воля: "), TEXT("  |  Iron Will: ")) + IntToString(F, F.Param(TEXT("CurrentLP"))) + TEXT("/") + IntToString(F, MaxLP);
        SetTextBlockString(F, TEXT("TxtStatsBody"), StatsBody);

        // Card ranks CSV
        F.Local(TEXT("CardsOut"), F.Str(TEXT("")));
        FK2Val RankParts = ParseIntoArray(F, F.Param(TEXT("CardRanksCsv")), TEXT(","));
        F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& SkId) {
            FK2Val CName;
            F.Call(LocCls, TEXT("GetSkillCardDisplayInfo"), {
                FK2Arg::Named(TEXT("SkillID"), SkId),
                FK2Arg::Named(TEXT("Rank"), F.Int(1)),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(CName, TEXT("Name")),
            });
            F.Local(TEXT("RkStr"), F.Str(TEXT("R1")));
            FK2Val ArrI = SkId - 1;
            F.If(ArrI < F.ArrLen(RankParts), [&] {
                FK2Val Tok = F.ArrGet(RankParts, ArrI);
                F.If(StringLength(F, Tok) > 0, [&] { F.Set(TEXT("RkStr"), Tok); });
            });
            F.Set(TEXT("CardsOut"), F.Var(TEXT("CardsOut")) + CName + TEXT(": ") + F.Var(TEXT("RkStr")) + TEXT("\n"));
        });
        SetTextBlockString(F, TEXT("TxtCardsBody"), F.Var(TEXT("CardsOut")));
        F.End();
    }

    // Toggle click & Construct
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnToggleClicked"), Diag);
        Ev.Set(TEXT("bDrawerOpen"), !Ev.Var(TEXT("bDrawerOpen")));
        SetWidgetVisibilityIf(Ev, TEXT("StatsDrawer"), Ev.Var(TEXT("bDrawerOpen")),
                              ESlateVisibility::Visible, ESlateVisibility::Collapsed);
        Ev.End();
    }
    {
        FK2Builder C = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        C.BindDelegate(C.Var(TEXT("BtnToggleDGRStats")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnToggleClicked"));
        C.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return WBP;
}

} // namespace DGRK2
