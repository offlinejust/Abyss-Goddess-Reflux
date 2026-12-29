#include "DGRK2BarMenuPanel.h"
#include "DGRK2DevCheats.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateTypes.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

UWidgetBlueprint* BuildBarMenuPanelSkeleton(UBlueprint* LocBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!LocBP || !BattleMathBP) {
        OutErr = TEXT("Null LocBP or BattleMathBP passed to BuildBarMenuPanelSkeleton");
        return nullptr;
    }
    UClass* LocClass  = LocBP->GeneratedClass;
    UClass* MathClass = BattleMathBP->GeneratedClass;

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_BarMenuPanel"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_BarMenuPanel");
        return nullptr;
    }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);

    USizeBox* RootSizeBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RootSizeBox"));
    RootSizeBox->SetMinDesiredWidth(560.0f);
    RootSizeBox->SetMaxDesiredWidth(608.0f);
    UI.Tree->RootWidget = RootSizeBox;

    UBorder* RootBorder = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    if (Theme.DialogueBox) {
        RootBorder->SetBrushFromTexture(Theme.DialogueBox);
        RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.095f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(14.0f, 8.0f));
    RootSizeBox->SetContent(RootBorder);

    UVerticalBox* MainVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    RootBorder->SetContent(MainVBox);

    // 1. Header row: Title + Hard Mode checkbox
    UHorizontalBox* HeaderRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderRow"));
    UTextBlock* TitleText = UI.AddTextBlock(TEXT("TitleText"), TEXT("ABYSS GODDESS REFLUX"), 17, FLinearColor(0.95f, 0.72f, 0.25f, 1.0f));
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(TitleText)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetHorizontalAlignment(HAlign_Left);
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UHorizontalBox* HardRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HardModeRow"));
    UCheckBox* ChkHard = UI.Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("ChkHardMode"));
    ChkHard->IsFocusable = true;
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(ChkHard)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* HardLbl = UI.AddTextBlock(TEXT("HardModeLabel"), TEXT("Hard Mode (x1.5 / x1.25)"), 14, FLinearColor(0.92f, 0.86f, 0.96f, 1.0f));
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(HardLbl)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(HardRow)) {
        HS->SetPadding(FMargin(10.0f, 0.0f, 0.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Right);
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTexture2D* HelpTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon"));
    UButton* BtnHelp = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnHelpInfo"));
    BtnHelp->IsFocusable = false;
    UI.ApplyStandardButtonStyle(BtnHelp, FMargin(4.0f, 2.0f));
    BtnHelp->SetContent(UI.AddImage(TEXT("ImgHelpBtnIcon"), FVector2D(28.0f, 28.0f), HelpTex));
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(BtnHelp)) {
        HS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Right);
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(HeaderRow)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 2. Action Buttons Row: Start/Continue + Cash Out
    UHorizontalBox* ButtonsRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonsRow"));
    UButton* BtnStart = UI.AddStandardButton(TEXT("BtnStartContinue"), TEXT("StartContinueText"), TEXT("Начать игру"), 15, FMargin(10.0f, 5.0f));
    BtnStart->IsFocusable = true;
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnStart)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Fill);
        HS->SetVerticalAlignment(VAlign_Fill);
    }

    UButton* BtnCash = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCashOut"));
    BtnCash->IsFocusable = true;
    BtnCash->SetIsEnabled(false);
    BtnCash->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle St = BtnCash->WidgetStyle;
        if (Theme.BtnNormal) {
            for (FSlateBrush* B : { &St.Normal, &St.Hovered, &St.Pressed, &St.Disabled }) {
                B->SetResourceObject(Theme.BtnNormal);
                B->DrawAs = ESlateBrushDrawType::Image;
            }
        }
        St.Normal.TintColor   = FSlateColor(FLinearColor(0.95f, 0.70f, 0.22f, 1.0f));
        St.Hovered.TintColor  = FSlateColor(FLinearColor(1.00f, 0.84f, 0.36f, 1.0f));
        St.Pressed.TintColor  = FSlateColor(FLinearColor(0.72f, 0.50f, 0.14f, 1.0f));
        St.Disabled.TintColor = FSlateColor(FLinearColor(0.40f, 0.38f, 0.42f, 0.85f));
        St.NormalPadding = FMargin(10.0f, 5.0f);
        BtnCash->SetStyle(St);
    }
    UTextBlock* CashTxt = UI.AddTextBlock(TEXT("CashOutText"), TEXT("Обналичить монеты ада"), 13, FLinearColor(0.92f, 0.88f, 0.82f, 1.0f));
    CashTxt->SetAutoWrapText(false);
    CashTxt->SetJustification(ETextJustify::Center);
    BtnCash->SetContent(UI.WrapScaleDown(CashTxt, TEXT("SB_BtnCashOut")));
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnCash)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetHorizontalAlignment(HAlign_Fill);
        HS->SetVerticalAlignment(VAlign_Fill);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(ButtonsRow)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Compact Meta-Stats strip
    UBorder* MetaBorder = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MetaStatsBorder"));
    MetaBorder->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.062f, 0.90f));
    MetaBorder->SetPadding(FMargin(10.0f, 5.0f));
    UVerticalBox* MetaVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MetaStatsVBox"));
    MetaBorder->SetContent(MetaVBox);

    UHorizontalBox* LiverRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LiverHeaderRow"));
    if (UHorizontalBoxSlot* LS = LiverRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtLiverLevel"), TEXT("Уровень печени: 1"), 13, FLinearColor(1.0f, 0.86f, 0.42f, 1.0f)))) {
        LS->SetVerticalAlignment(VAlign_Center);
    }
    USizeBox* XPBarSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LiverXPBarSize"));
    XPBarSB->SetHeightOverride(10.0f);
    UProgressBar* BarXP = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarLiverXP"));
    BarXP->SetFillColorAndOpacity(Theme.AccentPink);
    XPBarSB->SetContent(BarXP);
    if (UHorizontalBoxSlot* BS = LiverRow->AddChildToHorizontalBox(XPBarSB)) {
        BS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        BS->SetPadding(FMargin(12.0f, 0.0f));
        BS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* XS = LiverRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtLiverXP"), TEXT("0 / 10 XP"), 13, FLinearColor(0.86f, 0.78f, 0.96f, 1.0f)))) {
        XS->SetHorizontalAlignment(HAlign_Right);
        XS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(LiverRow)) {
        MS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
        MS->SetHorizontalAlignment(HAlign_Fill);
    }

    UHorizontalBox* MetaStatsRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MetaStatsRow"));
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtMetaStatsLine1"), TEXT("Опьянение: 15  |  Рука: 2"), 12, FLinearColor(0.88f, 0.90f, 0.96f, 1.0f)))) {
        MS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        MS->SetHorizontalAlignment(HAlign_Left);
        MS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtMetaStatsLine2"), TEXT("Железная воля: 0 / 0  |  Монеты: 0  |  Души: 0/3"), 12, FLinearColor(0.70f, 0.88f, 1.0f, 1.0f)))) {
        MS->SetPadding(FMargin(14.0f, 0.0f, 0.0f, 0.0f));
        MS->SetHorizontalAlignment(HAlign_Right);
        MS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(MetaStatsRow)) {
        MS->SetHorizontalAlignment(HAlign_Fill);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(MetaBorder)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    AddDevCheatWidgetOnBarMenu(UI, MainVBox);

    // 4. Status notice text & Space Rig reset warning
    UTextBlock* NoticeTxt = UI.AddTextBlock(TEXT("StatusNoticeText"), TEXT(""), 12, FLinearColor(1.0f, 0.45f, 0.25f, 1.0f));
    NoticeTxt->SetAutoWrapText(true);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(NoticeTxt)) {
        S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
        S->SetHorizontalAlignment(HAlign_Center);
    }
    UTextBlock* ResetWarn = UI.AddTextBlock(TEXT("TxtSpaceRigResetWarn"),
        TEXT("Внимание: пересоздание Space Rig сбрасывает прогресс и монеты мода"),
        11, FLinearColor(0.95f, 0.72f, 0.36f, 0.92f));
    ResetWarn->SetAutoWrapText(true);
    ResetWarn->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(ResetWarn)) {
        S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
        S->SetHorizontalAlignment(HAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();

    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"), FK2Emitter::PinObject(AActor::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastNotice"),   StrT, { TEXT("") }, Diag);

    // ShowNotice(InNotice)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ShowNotice"), Diag, {
            FK2ParamSpec::In(TEXT("InNotice"), StrT),
        });
        FK2Val LocNotice;
        F.Call(LocClass, TEXT("LocalizeSystemNotice"), {
            FK2Arg::Named(TEXT("InNotice"),        F.Param(TEXT("InNotice"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(LocNotice, TEXT("LocalizedNotice")),
        });
        F.Set(TEXT("LastNotice"), LocNotice);
        SetTextBlockString(F, TEXT("StatusNoticeText"), LocNotice);
        F.End();
    }

    // RefreshFromGameState(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshFromGameState"), Diag, {
            FK2ParamSpec::In(TEXT("bRunInProgress"),  BoolT),
            FK2ParamSpec::In(TEXT("bInIntermission"), BoolT),
            FK2ParamSpec::In(TEXT("bHardMode"),       BoolT),
            FK2ParamSpec::In(TEXT("Level"),           IntT),
            FK2ParamSpec::In(TEXT("Round"),           IntT),
            FK2ParamSpec::In(TEXT("LastWonLevel"),    IntT),
            FK2ParamSpec::In(TEXT("bCanCashOut"),     BoolT),
            FK2ParamSpec::In(TEXT("HellCoins"),       IntT),
            FK2ParamSpec::In(TEXT("LiverXP"),         IntT),
            FK2ParamSpec::In(TEXT("CurrentSouls"),    IntT),
            FK2ParamSpec::In(TEXT("PendingSouls"),    IntT),
            FK2ParamSpec::In(TEXT("CurrentLP"),       IntT),
            FK2ParamSpec::In(TEXT("AlcPenalty"),      IntT),
        });
        FK2Val HardLblS, ContPref, LvlShort, RndShort, StartLbl, CashPref, CoinsShort, CredSuf, CashIdle;
        FK2Val LvPref, MaxLbl, AlcPref, HandPref, IWPref, CoinsPref, SoulsPref;
        F.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(HardLblS,   TEXT("HardModeLabel")),    FK2Arg::Out(ContPref,  TEXT("ContinuePrefix")),
            FK2Arg::Out(LvlShort,   TEXT("LevelShort")),       FK2Arg::Out(RndShort,  TEXT("RoundShort")),
            FK2Arg::Out(StartLbl,   TEXT("StartGameLabel")),   FK2Arg::Out(CashPref,  TEXT("CashOutPrefix")),
            FK2Arg::Out(CoinsShort, TEXT("CoinsShort")),       FK2Arg::Out(CredSuf,   TEXT("CreditsSuffix")),
            FK2Arg::Out(CashIdle,   TEXT("CashOutIdleLabel")), FK2Arg::Out(LvPref,    TEXT("LiverLevelPrefix")),
            FK2Arg::Out(MaxLbl,     TEXT("MaxLabel")),         FK2Arg::Out(AlcPref,   TEXT("MetaAlcPrefix")),
            FK2Arg::Out(HandPref,   TEXT("MetaHandPrefix")),   FK2Arg::Out(IWPref,    TEXT("MetaIWPrefix")),
            FK2Arg::Out(CoinsPref,  TEXT("MetaCoinsPrefix")),  FK2Arg::Out(SoulsPref, TEXT("MetaSoulsPrefix")),
        });

        SetTextBlockString(F, TEXT("HardModeLabel"), HardLblS);
        FK2Val ContS = ContPref + LvlShort + IntToString(F, F.Param(TEXT("Level"))) + RndShort + IntToString(F, F.Param(TEXT("Round"))) + TEXT(")");
        SetTextBlockString(F, TEXT("StartContinueText"), SelectString(F, F.Param(TEXT("bRunInProgress")), ContS, StartLbl));

        SetWidgetEnabled(F, TEXT("ChkHardMode"), !F.Param(TEXT("bRunInProgress")));
        F.If(F.Param(TEXT("bRunInProgress")), [&] {
            F.CallOn(F.Var(TEXT("ChkHardMode")), UCheckBox::StaticClass(), TEXT("SetIsChecked"), { F.Param(TEXT("bHardMode")) });
        });

        FK2Val HasCoins = F.Param(TEXT("HellCoins")) > 0;
        SetWidgetEnabled(F, TEXT("BtnCashOut"), F.BoolAnd(F.BoolAnd(F.Param(TEXT("bInIntermission")), F.Param(TEXT("bCanCashOut"))), HasCoins));

        FK2Val Rate;
        F.Call(MathClass, TEXT("GetCashOutExchangeRate"), {
            FK2Arg::Named(TEXT("WonLevel"), F.Param(TEXT("LastWonLevel"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Rate, TEXT("Rate")),
        });
        FK2Val Pay = FloorFloat(F, IntToFloat(F, F.Param(TEXT("HellCoins"))) * Rate);
        FK2Val CashActiveS = CashPref + IntToString(F, F.Param(TEXT("HellCoins"))) + CoinsShort + FloatToString(F, Rate)
                           + TEXT(") -> ") + IntToString(F, Pay) + CredSuf;
        SetTextBlockString(F, TEXT("CashOutText"), SelectString(F, HasCoins, CashActiveS, CashIdle));
        F.SelfCall(TEXT("ShowNotice"), { FK2Arg::Named(TEXT("InNotice"), F.Str(TEXT(""))) });

        FK2Val Lv, CurXP, ReqXP, Prog01, AlcMax, HLim, MaxLP, SoulCap;
        F.Call(MathClass, TEXT("CalcLiverXPProgress"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Param(TEXT("LiverXP"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Lv, TEXT("Level")),             FK2Arg::Out(CurXP, TEXT("CurInLevelXP")),
            FK2Arg::Out(ReqXP, TEXT("ReqForNextXP")),   FK2Arg::Out(Prog01, TEXT("Progress01")),
            FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),    FK2Arg::Out(HLim, TEXT("HandLimit")),
            FK2Arg::Out(MaxLP, TEXT("MaxLP")),          FK2Arg::Out(SoulCap, TEXT("SoulCapacity")),
        });
        SetTextBlockString(F, TEXT("TxtLiverLevel"), LvPref + IntToString(F, Lv));
        SetTextBlockString(F, TEXT("TxtLiverXP"), SelectString(F, ReqXP <= 0, MaxLbl,
            IntToString(F, CurXP) + TEXT(" / ") + IntToString(F, ReqXP) + TEXT(" XP")));
        F.CallOn(F.Var(TEXT("BarLiverXP")), UProgressBar::StaticClass(), TEXT("SetPercent"), { Prog01 });

        FK2Val EffAlc = MaxInt(F, AlcMax - F.Param(TEXT("AlcPenalty")), F.Int(1));
        SetTextBlockString(F, TEXT("TxtMetaStatsLine1"),
            AlcPref + IntToString(F, EffAlc) + TEXT("  |  ") + HandPref + IntToString(F, HLim));

        FK2Val PendSuf = SelectString(F, F.Param(TEXT("PendingSouls")) > 0,
            F.Str(TEXT(" (+")) + IntToString(F, F.Param(TEXT("PendingSouls"))) + TEXT(")"), F.Str(TEXT("")));
        SetTextBlockString(F, TEXT("TxtMetaStatsLine2"),
            IWPref + IntToString(F, F.Param(TEXT("CurrentLP"))) + TEXT(" / ") + IntToString(F, MaxLP)
            + TEXT("  |  ") + CoinsPref + IntToString(F, F.Param(TEXT("HellCoins")))
            + TEXT("  |  ") + SoulsPref + IntToString(F, F.Param(TEXT("CurrentSouls"))) + TEXT("/") + IntToString(F, SoulCap) + PendSuf);

        FK2Val ResetWarnS;
        F.Call(LocClass, TEXT("GetV11UIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(ResetWarnS, TEXT("SpaceRigResetWarning")),
        });
        SetTextBlockString(F, TEXT("TxtSpaceRigResetWarn"), ResetWarnS);
        F.End();
    }

    FK2Builder::BeginFunction(WBP, TEXT("SetDevModeVisible"), Diag, { FK2ParamSpec::In(TEXT("bEnabled"), BoolT) }).End();

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr) {
    if (!PanelWBP || !BridgeBP || !LocBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizeBarMenuPanel");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* LocClass    = LocBP->GeneratedClass;

    FK2Diag Diag;
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(PanelWBP, TEXT("HandleStartContinueClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            FK2Val Hard = Ev.CallOn(Ev.Var(TEXT("ChkHardMode")), UCheckBox::StaticClass(), TEXT("IsChecked"));
            Ev.CallOn(Br, BridgeClass, TEXT("Server_RequestStartOrContinueGame"), {
                FK2Arg::Named(TEXT("bRequestedHardMode"), Hard),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(PanelWBP, TEXT("HandleCashOutClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_RequestCashOut"));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(PanelWBP, TEXT("HandleHelpInfoClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("ToggleHelpDrawer"));
        });
        Ev.End();
    }
    AddDevCheatEventsOnBarMenu(PanelWBP, BridgeClass, Diag);
    {
        FK2Builder Ev = FK2Builder::BeginEvent(PanelWBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("BtnStartContinue")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleStartContinueClicked"));
        Ev.BindDelegate(Ev.Var(TEXT("BtnCashOut")),       UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleCashOutClicked"));
        Ev.BindDelegate(Ev.Var(TEXT("BtnHelpInfo")),      UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleHelpInfoClicked"));
        BindDevCheatInBarMenuConstruct(Ev);
        EmitConstructFonts(Ev, {
            { TEXT("TitleText"), 17, 2 }, { TEXT("StartContinueText"), 15, 1 },
            { TEXT("CashOutText"), 13, 1 }, { TEXT("TxtLiverLevel"), 13, 1 }, { TEXT("TxtLiverXP"), 13, 1 },
        }, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        EmitConstructFonts(Ev, {
            { TEXT("HardModeLabel"), 14 },
            { TEXT("TxtMetaStatsLine1"), 12 }, { TEXT("TxtMetaStatsLine2"), 12 },
            { TEXT("StatusNoticeText"), 12 }, { TEXT("TxtSpaceRigResetWarn"), 11 },
        });
        SetImageFromPath(Ev, TEXT("ImgHelpBtnIcon"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon")));
        FK2Val StartLbl, HardLbl, CashIdle, ResetWarnS;
        Ev.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
            FK2Arg::Out(StartLbl, TEXT("StartGameLabel")),
            FK2Arg::Out(HardLbl,  TEXT("HardModeLabel")),
            FK2Arg::Out(CashIdle, TEXT("CashOutIdleLabel")),
        });
        Ev.Call(LocClass, TEXT("GetV11UIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
            FK2Arg::Out(ResetWarnS, TEXT("SpaceRigResetWarning")),
        });
        SetTextBlockString(Ev, TEXT("StartContinueText"),    StartLbl);
        SetTextBlockString(Ev, TEXT("HardModeLabel"),        HardLbl);
        SetTextBlockString(Ev, TEXT("CashOutText"),          CashIdle);
        SetTextBlockString(Ev, TEXT("TxtSpaceRigResetWarn"), ResetWarnS);
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return DGRBP::CompileAndSaveBlueprint(PanelWBP, OutErr);
}

} // namespace DGRK2
