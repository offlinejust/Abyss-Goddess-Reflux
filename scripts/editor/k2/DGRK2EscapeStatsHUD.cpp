#include "DGRK2EscapeStatsHUD.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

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

    UWidgetTree* T = WBP->WidgetTree;
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    T->RootWidget = Root;

    auto MakeTxt = [&](const TCHAR* Name, const TCHAR* DefText, int32 Size, const FLinearColor& Col) {
        UTextBlock* TB = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetText(FText::FromString(DefText));
        FSlateFontInfo FI = TB->Font;
        FI.Size = Size;
        TB->SetFont(FI);
        TB->SetColorAndOpacity(FSlateColor(Col));
        TB->SetShadowOffset(FVector2D(1.0f, 1.0f));
        TB->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.88f));
        TB->SetAutoWrapText(true);
        return TB;
    };

    // Compact toggle button anchored on right edge (above the Loadout/Build mod hex button so zero overlap!)
    UButton* BtnToggle = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnToggleDGRStats"));
    BtnToggle->bIsVariable = true;
    BtnToggle->SetBackgroundColor(FLinearColor(0.85f, 0.52f, 0.08f, 0.96f));
    UTextBlock* TxtToggle = MakeTxt(TEXT("TxtToggleLabel"), TEXT("DGR СТАТУС"), 16, FLinearColor(0.05f, 0.04f, 0.03f, 1.0f));
    BtnToggle->SetContent(TxtToggle);
    if (UCanvasPanelSlot* BS = Root->AddChildToCanvas(BtnToggle)) {
        BS->SetAnchors(FAnchors(1.0f, 0.44f, 1.0f, 0.44f));
        BS->SetAlignment(FVector2D(1.0f, 0.5f));
        BS->SetOffsets(FMargin(-24.0f, 0.0f, 152.0f, 44.0f));
    }

    // Collapsible stats drawer (styled like DRG's dark translucent ESC panels, anchored right-bottom-center)
    UBorder* Drawer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StatsDrawer"));
    Drawer->bIsVariable = true;
    Drawer->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.90f));
    Drawer->SetPadding(FMargin(22.0f, 16.0f));
    Drawer->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* DS = Root->AddChildToCanvas(Drawer)) {
        DS->SetAnchors(FAnchors(1.0f, 0.50f, 1.0f, 0.50f));
        DS->SetAlignment(FVector2D(1.0f, 0.5f));
        DS->SetOffsets(FMargin(-190.0f, 20.0f, 760.0f, 470.0f));
    }

    UVerticalBox* MainVBox = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DrawerVBox"));
    Drawer->SetContent(MainVBox);

    UTextBlock* TxtHeader = MakeTxt(TEXT("TxtHeader"), TEXT("DRUNKEN GODDESS REFLUX"), 20, FLinearColor(1.0f, 0.72f, 0.16f, 1.0f));
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(TxtHeader)) VS->SetPadding(FMargin(0, 0, 0, 8));

    UTextBlock* TxtRunLine = MakeTxt(TEXT("TxtRunLine"), TEXT(""), 15, FLinearColor(0.95f, 0.92f, 0.85f, 1.0f));
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(TxtRunLine)) VS->SetPadding(FMargin(0, 0, 0, 10));

    // Two-column body: Left = Liver & Core Stats + Card Ranks; Right = Active Passive Souls & Round Buffs
    UHorizontalBox* Cols = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ColsHBox"));
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(Cols)) VS->SetHorizontalAlignment(HAlign_Fill);

    UVerticalBox* LeftCol = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftCol"));
    if (UHorizontalBoxSlot* HS = Cols->AddChildToHorizontalBox(LeftCol)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetPadding(FMargin(0, 0, 16, 0));
    }
    UTextBlock* TxtStatsTitle = MakeTxt(TEXT("TxtStatsTitle"), TEXT("ХАРАКТЕРИСТИКИ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f));
    UTextBlock* TxtStatsBody  = MakeTxt(TEXT("TxtStatsBody"),  TEXT(""), 14, FLinearColor(0.92f, 0.94f, 0.98f, 1.0f));
    UTextBlock* TxtCardsTitle = MakeTxt(TEXT("TxtCardsTitle"), TEXT("РАНГИ КАРТ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f));
    UTextBlock* TxtCardsBody  = MakeTxt(TEXT("TxtCardsBody"),  TEXT(""), 13, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f));
    LeftCol->AddChildToVerticalBox(TxtStatsTitle);
    if (UVerticalBoxSlot* VS = LeftCol->AddChildToVerticalBox(TxtStatsBody))  VS->SetPadding(FMargin(0, 4, 0, 10));
    LeftCol->AddChildToVerticalBox(TxtCardsTitle);
    if (UVerticalBoxSlot* VS = LeftCol->AddChildToVerticalBox(TxtCardsBody))  VS->SetPadding(FMargin(0, 4, 0, 0));

    UVerticalBox* RightCol = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightCol"));
    if (UHorizontalBoxSlot* HS = Cols->AddChildToHorizontalBox(RightCol)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    UTextBlock* TxtSoulsTitle = MakeTxt(TEXT("TxtSoulsTitle"), TEXT("ДУШИ"), 15, FLinearColor(1.0f, 0.78f, 0.28f, 1.0f));
    UTextBlock* TxtSoulsBody  = MakeTxt(TEXT("TxtSoulsBody"),  TEXT(""), 13, FLinearColor(0.88f, 0.96f, 0.90f, 1.0f));
    UTextBlock* TxtBuffsTitle = MakeTxt(TEXT("TxtBuffsTitle"), TEXT("ДУШИ НА РАУНД"), 15, FLinearColor(0.60f, 0.85f, 1.0f, 1.0f));
    UTextBlock* TxtBuffsBody  = MakeTxt(TEXT("TxtBuffsBody"),  TEXT(""), 13, FLinearColor(0.84f, 0.92f, 1.0f, 1.0f));
    RightCol->AddChildToVerticalBox(TxtSoulsTitle);
    if (UVerticalBoxSlot* VS = RightCol->AddChildToVerticalBox(TxtSoulsBody))  VS->SetPadding(FMargin(0, 4, 0, 10));
    RightCol->AddChildToVerticalBox(TxtBuffsTitle);
    if (UVerticalBoxSlot* VS = RightCol->AddChildToVerticalBox(TxtBuffsBody))  VS->SetPadding(FMargin(0, 4, 0, 0));

    TArray<UWidget*> AllW;
    T->GetAllWidgets(AllW);
    for (UWidget* W : AllW) { if (W) W->bIsVariable = true; }

    FK2VarSpec Plain;
    Plain.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(WBP, TEXT("bDrawerOpen"), FK2Emitter::PinBool(), Plain, Diag);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    UClass* MathCls = BattleMathBP->GeneratedClass;
    UClass* CatCls  = SoulCatalogBP->GeneratedClass;
    UClass* LocCls  = LocBP->GeneratedClass;

    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();

    // 1. RefreshStatsData(...) -> updates every text block in RU or EN
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshStatsData"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentLevel"),  IntT),
            FK2ParamSpec::In(TEXT("CurrentRound"),  IntT),
            FK2ParamSpec::In(TEXT("bHardMode"),     BoolT),
            FK2ParamSpec::In(TEXT("bPaidEntry"),    BoolT),
            FK2ParamSpec::In(TEXT("HellCoins"),     IntT),
            FK2ParamSpec::In(TEXT("LiverXP"),       IntT),
            FK2ParamSpec::In(TEXT("AlcoholMax"),    IntT),
            FK2ParamSpec::In(TEXT("AlcPenalty"),    IntT),
            FK2ParamSpec::In(TEXT("CurrentLP"),     IntT),
            FK2ParamSpec::In(TEXT("ActiveSoulsCsv"),StrT),
            FK2ParamSpec::In(TEXT("RoundBuffsCsv"), StrT),
            FK2ParamSpec::In(TEXT("CardRanksCsv"),  StrT),
        });

        FK2Val Col;
        F.Call(LocCls, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Str(TEXT(""))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Col, F.Str(TEXT("ru")) });
        auto Sel = [&](const TCHAR* Ru, const TCHAR* En) {
            return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), F.Str(Ru)), FK2Arg::Named(TEXT("B"), F.Str(En)), FK2Arg::Named(TEXT("bPickA"), IsRu),
            });
        };
        auto I2S = [&](const FK2Val& V) {
            return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
        };

        F.CallOn(F.Var(TEXT("TxtToggleLabel")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Sel(TEXT("DGR СТАТУС"), TEXT("DGR STATUS")) }) });
        F.CallOn(F.Var(TEXT("TxtStatsTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Sel(TEXT("ПЕЧЕНЬ И СТАТЫ"), TEXT("LIVER & STATS")) }) });
        F.CallOn(F.Var(TEXT("TxtCardsTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Sel(TEXT("РАНГИ КАРТ"), TEXT("CARD RANKS")) }) });
        F.CallOn(F.Var(TEXT("TxtBuffsTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Sel(TEXT("ДУШИ НА РАУНД"), TEXT("ROUND SOULS")) }) });

        FK2Val Lv, CurXP, ReqXP, BaseAlc, BaseHand, Tricks, MaxLP, SoulCap;
        F.Call(MathCls, TEXT("CalcLiverXPProgress"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Param(TEXT("LiverXP"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Lv, TEXT("Level")), FK2Arg::Out(CurXP, TEXT("CurInLevelXP")),
            FK2Arg::Out(ReqXP, TEXT("ReqForNextXP")), FK2Arg::Out(BaseAlc, TEXT("AlcoholMax")),
            FK2Arg::Out(BaseHand, TEXT("HandLimit")), FK2Arg::Out(Tricks, TEXT("TrickCount")),
            FK2Arg::Out(MaxLP, TEXT("MaxLP")), FK2Arg::Out(SoulCap, TEXT("SoulCapacity")),
        });

        FK2Val HardStr = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
            FK2Arg::Named(TEXT("A"), Sel(TEXT("  [СЛОЖНЫЙ]"), TEXT("  [HARD]"))),
            FK2Arg::Named(TEXT("B"), F.Str(TEXT(""))),
            FK2Arg::Named(TEXT("bPickA"), F.Param(TEXT("bHardMode"))),
        });
        FK2Val PaidStr = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
            FK2Arg::Named(TEXT("A"), Sel(TEXT("Вход оплачен"), TEXT("Entry paid"))),
            FK2Arg::Named(TEXT("B"), Sel(TEXT("Вход не оплачен"), TEXT("Entry unpaid"))),
            FK2Arg::Named(TEXT("bPickA"), F.Param(TEXT("bPaidEntry"))),
        });
        FK2Val RunLine = Sel(TEXT("Забег: Ур. "), TEXT("Run: Lv. ")) + I2S(F.Param(TEXT("CurrentLevel"))) +
                         Sel(TEXT(", Раунд "), TEXT(", Round ")) + I2S(F.Param(TEXT("CurrentRound"))) +
                         HardStr + F.Str(TEXT("  |  ")) + PaidStr +
                         Sel(TEXT("  |  Монеты ада: "), TEXT("  |  Hell Coins: ")) + I2S(F.Param(TEXT("HellCoins"))) + F.Str(TEXT("/999"));
        F.CallOn(F.Var(TEXT("TxtRunLine")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { RunLine }) });

        // Compute passive soul bonuses from ActiveSoulsCsv and build bullet list
        F.DeclareLocal(TEXT("PassHandB"), IntT);
        F.DeclareLocal(TEXT("PassFreeB"), IntT);
        F.DeclareLocal(TEXT("PassCnt"),   IntT);
        F.DeclareLocal(TEXT("SoulsOut"),  StrT);
        F.Set(TEXT("PassHandB"), F.Int(0));
        F.Set(TEXT("PassFreeB"), F.Int(0));
        F.Set(TEXT("PassCnt"),   F.Int(0));
        F.Set(TEXT("SoulsOut"),  F.Str(TEXT("")));

        F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("ActiveSoulsCsv")) }) > F.Int(0), [&] {
            FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                  { F.Param(TEXT("ActiveSoulsCsv")), F.Str(TEXT(",")), F.Bool(true) });
            F.ForEach(Parts, [&](const FK2Val&, const FK2Val& Tok) {
                F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Tok }) > F.Int(0), [&] {
                    F.Set(TEXT("PassCnt"), F.Var(TEXT("PassCnt")) + F.Int(1));
                    FK2Val RN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Tok });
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
                        FK2Arg::Named(TEXT("SoulRowName"), RN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SN, TEXT("SoulName")),
                    });
                    F.Call(CatCls, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SE, TEXT("ShortEffect")),
                    });
                    F.Set(TEXT("SoulsOut"), F.Var(TEXT("SoulsOut")) + F.Str(TEXT("• ")) + SN + F.Str(TEXT(" — ")) + SE + F.Str(TEXT("\n")));
                });
            });
        });
        F.If(F.Var(TEXT("PassCnt")) == F.Int(0), [&] {
            F.Set(TEXT("SoulsOut"), Sel(TEXT("Нет пассивных душ"), TEXT("No passive souls")));
        });
        FK2Val SoulsHdr = Sel(TEXT("ПАССИВНЫЕ ДУШИ ("), TEXT("PASSIVE SOULS (")) + I2S(F.Var(TEXT("PassCnt"))) +
                          F.Str(TEXT("/")) + I2S(SoulCap) + F.Str(TEXT(")"));
        F.CallOn(F.Var(TEXT("TxtSoulsTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { SoulsHdr }) });
        F.CallOn(F.Var(TEXT("TxtSoulsBody")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Var(TEXT("SoulsOut")) }) });

        // Round buffs list
        F.DeclareLocal(TEXT("BuffsOut"), StrT);
        F.Set(TEXT("BuffsOut"), F.Str(TEXT("")));
        F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("RoundBuffsCsv")) }) > F.Int(0), [&] {
            FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                  { F.Param(TEXT("RoundBuffsCsv")), F.Str(TEXT(",")), F.Bool(true) });
            F.ForEach(Parts, [&](const FK2Val&, const FK2Val& Tok) {
                F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Tok }) > F.Int(0), [&] {
                    FK2Val RN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Tok });
                    FK2Val SN, SE;
                    F.Call(CatCls, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SN, TEXT("SoulName")),
                    });
                    F.Call(CatCls, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SE, TEXT("ShortEffect")),
                    });
                    F.Set(TEXT("BuffsOut"), F.Var(TEXT("BuffsOut")) + F.Str(TEXT("• ")) + SN + F.Str(TEXT(" — ")) + SE + F.Str(TEXT("\n")));
                });
            });
        });
        F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Var(TEXT("BuffsOut")) }) == F.Int(0), [&] {
            F.Set(TEXT("BuffsOut"), Sel(TEXT("Нет активных/ожидающих баффов"), TEXT("No active/pending round buffs")));
        });
        F.CallOn(F.Var(TEXT("TxtBuffsBody")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Var(TEXT("BuffsOut")) }) });

        // Core liver stats block
        FK2Val EffAlc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("AlcoholMax")), BaseAlc });
        FK2Val StatsBody =
            Sel(TEXT("Уровень печени: "), TEXT("Liver Level: ")) + I2S(Lv) + F.Str(TEXT(" (XP ")) + I2S(CurXP) + F.Str(TEXT("/")) + I2S(ReqXP) + F.Str(TEXT(")\n")) +
            Sel(TEXT("Предел опьянения: "), TEXT("Alcohol Max: ")) + I2S(EffAlc) + Sel(TEXT(" (база "), TEXT(" (base ")) + I2S(BaseAlc) + F.Str(TEXT(")\n")) +
            Sel(TEXT("Лимит руки: "), TEXT("Hand Limit: ")) + I2S(BaseHand + F.Var(TEXT("PassHandB"))) +
            Sel(TEXT("  |  Трюки: "), TEXT("  |  Tricks: ")) + I2S(Tricks) + F.Str(TEXT("\n")) +
            Sel(TEXT("Бесплатные замены: "), TEXT("Free rerolls: ")) + I2S(F.Var(TEXT("PassFreeB"))) +
            Sel(TEXT("  |  Железная воля: "), TEXT("  |  Iron Will: ")) + I2S(F.Param(TEXT("CurrentLP"))) + F.Str(TEXT("/")) + I2S(MaxLP);
        F.CallOn(F.Var(TEXT("TxtStatsBody")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { StatsBody }) });

        // Card ranks CSV (formatted as "R1,R2,...") -> display localized names of cards 1..10 with R1..R4
        F.DeclareLocal(TEXT("CardsOut"), StrT);
        F.Set(TEXT("CardsOut"), F.Str(TEXT("")));
        FK2Val RankParts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                  { F.Param(TEXT("CardRanksCsv")), F.Str(TEXT(",")), F.Bool(true) });
        F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& SkId) {
            FK2Val CName;
            F.Call(LocCls, TEXT("GetSkillCardDisplayInfo"), {
                FK2Arg::Named(TEXT("SkillID"), SkId),
                FK2Arg::Named(TEXT("Rank"), F.Int(1)),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(CName, TEXT("Name")),
            });
            F.DeclareLocal(TEXT("RkStr"), StrT);
            F.Set(TEXT("RkStr"), F.Str(TEXT("R1")));
            FK2Val ArrI = SkId - F.Int(1);
            F.If(ArrI < F.ArrLen(RankParts), [&] {
                FK2Val Tok = F.ArrGet(RankParts, ArrI);
                F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Tok }) > F.Int(0), [&] {
                    F.Set(TEXT("RkStr"), Tok);
                });
            });
            F.Set(TEXT("CardsOut"), F.Var(TEXT("CardsOut")) + CName + F.Str(TEXT(": ")) + F.Var(TEXT("RkStr")) + F.Str(TEXT("\n")));
        });
        F.CallOn(F.Var(TEXT("TxtCardsBody")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Var(TEXT("CardsOut")) }) });
        F.End();
    }

    // 2. Toggle click event -> open/close StatsDrawer
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnToggleClicked"), Diag);
        Ev.Set(TEXT("bDrawerOpen"), !Ev.Var(TEXT("bDrawerOpen")));
        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        Ev.IfElse(Ev.Var(TEXT("bDrawerOpen")), [&] {
            Ev.CallOn(Ev.Var(TEXT("StatsDrawer")), UWidget::StaticClass(), TEXT("SetVisibility"),
                      { Ev.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
        }, [&] {
            Ev.CallOn(Ev.Var(TEXT("StatsDrawer")), UWidget::StaticClass(), TEXT("SetVisibility"),
                      { Ev.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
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
