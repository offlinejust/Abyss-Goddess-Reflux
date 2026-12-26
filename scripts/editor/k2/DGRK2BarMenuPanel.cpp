#include "DGRK2BarMenuPanel.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"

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
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Styling/SlateTypes.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {
namespace {

FK2Val I2S(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
}
FK2Val F2S(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_FloatToString"), { V });
}
FK2Val S2T(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { V });
}
FK2Val SelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelFlt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
void SetTBStr(FK2Builder& F, const TCHAR* VarName, const FK2Val& S) {
    F.CallOn(F.Var(VarName), UTextBlock::StaticClass(), TEXT("SetText"), { S2T(F, S) });
}

} // namespace

UWidgetBlueprint* BuildBarMenuPanelSkeleton(UBlueprint* LocBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!LocBP || !BattleMathBP) { OutErr = TEXT("Null LocBP or BattleMathBP passed to BuildBarMenuPanelSkeleton"); return nullptr; }
    UClass* LocClass  = LocBP->GeneratedClass;
    UClass* MathClass = BattleMathBP->GeneratedClass;

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_BarMenuPanel"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_BarMenuPanel"); return nullptr; }

    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    auto ApplyFont = [&](UTextBlock* TB, int32 Size) {
        if (!TB || !NativeFont) return;
        FSlateFontInfo FI = TB->Font; FI.FontObject = NativeFont; FI.Size = Size; TB->SetFont(FI);
    };
    auto MkTB = [&](const TCHAR* Name, const TCHAR* Text, FLinearColor Color, int32 Size) -> UTextBlock* {
        UTextBlock* TB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true; TB->SetText(FText::FromString(Text));
        TB->SetColorAndOpacity(FSlateColor(Color)); ApplyFont(TB, Size);
        return TB;
    };

    USizeBox* RootSizeBox = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RootSizeBox"));
    RootSizeBox->bIsVariable = true; RootSizeBox->SetMinDesiredWidth(660.0f); RootSizeBox->SetMaxDesiredWidth(720.0f);
    WBP->WidgetTree->RootWidget = RootSizeBox;

    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        RootBorder->SetBrushFromTexture(DlgBoxTex); RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.095f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(14.0f, 8.0f));
    RootSizeBox->SetContent(RootBorder);

    UVerticalBox* MainVBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    MainVBox->bIsVariable = true; RootBorder->SetContent(MainVBox);

    // 1. Header row: Title + Hard Mode checkbox
    UHorizontalBox* HeaderRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderRow"));
    HeaderRow->bIsVariable = true;
    UTextBlock* TitleText = MkTB(TEXT("TitleText"), TEXT("DRUNKEN GODDESS REFLUX"), FLinearColor(0.95f, 0.72f, 0.25f, 1.0f), 17);
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(TitleText)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetHorizontalAlignment(HAlign_Left); HS->SetVerticalAlignment(VAlign_Center);
    }
    UHorizontalBox* HardRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HardModeRow"));
    HardRow->bIsVariable = true;
    UCheckBox* ChkHard = WBP->WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("ChkHardMode"));
    ChkHard->bIsVariable = true; ChkHard->IsFocusable = true;
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(ChkHard)) { HS->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f)); HS->SetVerticalAlignment(VAlign_Center); }
    UTextBlock* HardLbl = MkTB(TEXT("HardModeLabel"), TEXT("Hard Mode (x1.5 / x1.25)"), FLinearColor(0.92f, 0.86f, 0.96f, 1.0f), 14);
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(HardLbl)) { HS->SetVerticalAlignment(VAlign_Center); }
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(HardRow)) {
        HS->SetPadding(FMargin(14.0f, 0.0f, 0.0f, 0.0f)); HS->SetHorizontalAlignment(HAlign_Right); HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(HeaderRow)) { S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f)); S->SetHorizontalAlignment(HAlign_Fill); }

    // 2. Action Buttons Row: Start/Continue + Cash Out
    UHorizontalBox* ButtonsRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonsRow"));
    ButtonsRow->bIsVariable = true;
    UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
    UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
    UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));

    UButton* BtnStart = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnStartContinue"));
    BtnStart->bIsVariable = true; BtnStart->IsFocusable = true; BtnStart->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle St = BtnStart->WidgetStyle;
        if (BtnNorm && BtnHov && BtnPrs) {
            auto SetB = [](FSlateBrush& B, UTexture2D* T, FLinearColor C) { B.SetResourceObject(T); B.DrawAs = ESlateBrushDrawType::Image; B.TintColor = FSlateColor(C); };
            SetB(St.Normal, BtnNorm, FLinearColor::White); SetB(St.Hovered, BtnHov, FLinearColor::White);
            SetB(St.Pressed, BtnPrs, FLinearColor::White); SetB(St.Disabled, BtnNorm, FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            St.Normal.TintColor = FSlateColor(FLinearColor(0.14f, 0.12f, 0.14f, 0.98f));
            St.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            St.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
            St.Disabled.TintColor = FSlateColor(FLinearColor(0.09f, 0.08f, 0.10f, 0.85f));
        }
        St.NormalPadding = FMargin(10.0f, 5.0f); St.PressedPadding = FMargin(10.0f, 6.0f, 10.0f, 4.0f);
        BtnStart->SetStyle(St);
    }
    BtnStart->SetContent(MkTB(TEXT("StartContinueText"), TEXT("Начать игру"), FLinearColor(1.0f, 0.98f, 0.94f, 1.0f), 15));
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnStart)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Fill); HS->SetVerticalAlignment(VAlign_Fill);
    }

    UButton* BtnCash = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCashOut"));
    BtnCash->bIsVariable = true; BtnCash->IsFocusable = true; BtnCash->SetIsEnabled(false); BtnCash->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle St = BtnCash->WidgetStyle;
        if (BtnNorm) {
            for (FSlateBrush* B : { &St.Normal, &St.Hovered, &St.Pressed, &St.Disabled }) { B->SetResourceObject(BtnNorm); B->DrawAs = ESlateBrushDrawType::Image; }
        }
        St.Normal.TintColor = FSlateColor(FLinearColor(0.95f, 0.70f, 0.22f, 1.0f));
        St.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.84f, 0.36f, 1.0f));
        St.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.50f, 0.14f, 1.0f));
        St.Disabled.TintColor = FSlateColor(FLinearColor(0.40f, 0.38f, 0.42f, 0.85f));
        St.NormalPadding = FMargin(10.0f, 5.0f);
        BtnCash->SetStyle(St);
    }
    BtnCash->SetContent(MkTB(TEXT("CashOutText"), TEXT("Обналичить монеты ада"), FLinearColor(0.92f, 0.88f, 0.82f, 1.0f), 14));
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnCash)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetHorizontalAlignment(HAlign_Fill); HS->SetVerticalAlignment(VAlign_Fill);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(ButtonsRow)) { S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f)); S->SetHorizontalAlignment(HAlign_Fill); }

    // 3. Compact Meta-Stats strip
    UBorder* MetaBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MetaStatsBorder"));
    MetaBorder->bIsVariable = true; MetaBorder->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.062f, 0.90f)); MetaBorder->SetPadding(FMargin(10.0f, 5.0f));
    UVerticalBox* MetaVBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MetaStatsVBox"));
    MetaVBox->bIsVariable = true; MetaBorder->SetContent(MetaVBox);

    UHorizontalBox* LiverRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LiverHeaderRow"));
    LiverRow->bIsVariable = true;
    if (UHorizontalBoxSlot* LS = LiverRow->AddChildToHorizontalBox(MkTB(TEXT("TxtLiverLevel"), TEXT("Уровень печени: 1"), FLinearColor(1.0f, 0.86f, 0.42f, 1.0f), 13)))
        LS->SetVerticalAlignment(VAlign_Center);
    USizeBox* XPBarSB = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LiverXPBarSize"));
    XPBarSB->bIsVariable = true; XPBarSB->SetHeightOverride(10.0f);
    UProgressBar* BarXP = WBP->WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarLiverXP"));
    BarXP->bIsVariable = true; BarXP->SetFillColorAndOpacity(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
    XPBarSB->SetContent(BarXP);
    if (UHorizontalBoxSlot* BS = LiverRow->AddChildToHorizontalBox(XPBarSB)) {
        BS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); BS->SetPadding(FMargin(12.0f, 0.0f)); BS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* XS = LiverRow->AddChildToHorizontalBox(MkTB(TEXT("TxtLiverXP"), TEXT("0 / 10 XP"), FLinearColor(0.86f, 0.78f, 0.96f, 1.0f), 13))) {
        XS->SetHorizontalAlignment(HAlign_Right); XS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(LiverRow)) { MS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f)); MS->SetHorizontalAlignment(HAlign_Fill); }

    UHorizontalBox* MetaStatsRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MetaStatsRow"));
    MetaStatsRow->bIsVariable = true;
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(MkTB(TEXT("TxtMetaStatsLine1"), TEXT("Опьянение: 15  |  Рука: 2  |  Трюки: 0"), FLinearColor(0.88f, 0.90f, 0.96f, 1.0f), 12))) {
        MS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); MS->SetHorizontalAlignment(HAlign_Left); MS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(MkTB(TEXT("TxtMetaStatsLine2"), TEXT("Железная воля: 0 / 0  |  Монеты: 0  |  Души: 0/3"), FLinearColor(0.70f, 0.88f, 1.0f, 1.0f), 12))) {
        MS->SetPadding(FMargin(14.0f, 0.0f, 0.0f, 0.0f)); MS->SetHorizontalAlignment(HAlign_Right); MS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(MetaStatsRow)) MS->SetHorizontalAlignment(HAlign_Fill);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(MetaBorder)) { S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f)); S->SetHorizontalAlignment(HAlign_Fill); }

    // 4. Status notice text
    UTextBlock* NoticeTxt = MkTB(TEXT("StatusNoticeText"), TEXT(""), FLinearColor(1.0f, 0.45f, 0.25f, 1.0f), 12);
    NoticeTxt->SetAutoWrapText(true);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(NoticeTxt)) { S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f)); S->SetHorizontalAlignment(HAlign_Center); }

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();

    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"), FK2Emitter::PinObject(AActor::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastNotice"),   StrT, { TEXT("") }, Diag);

    // ShowNotice(InNotice)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ShowNotice"), Diag, { FK2ParamSpec::In(TEXT("InNotice"), StrT) });
        F.Set(TEXT("LastNotice"), F.Param(TEXT("InNotice")));
        SetTBStr(F, TEXT("StatusNoticeText"), F.Param(TEXT("InNotice")));
        F.End();
    }

    // GetExchangeRate(WonLevel, bHardMode) -> Rate (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("GetExchangeRate"), Diag, {
            FK2ParamSpec::In(TEXT("WonLevel"), IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),
            FK2ParamSpec::Out(TEXT("Rate"), FltT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val L = F.Param(TEXT("WonLevel"));
        FK2Val Base = SelFlt(F, L >= F.Int(5), F.Float(25.0f),
                             SelFlt(F, L == F.Int(4), F.Float(18.0f),
                                    SelFlt(F, L == F.Int(3), F.Float(12.0f),
                                           SelFlt(F, L == F.Int(2), F.Float(8.0f), F.Float(5.5f)))));
        F.Set(TEXT("Rate"), Base * SelFlt(F, F.Param(TEXT("bHardMode")), F.Float(1.25f), F.Float(1.0f)));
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
        FK2Val LvPref, MaxLbl, AlcPref, HandPref, TrkPref, IWPref, CoinsPref, SoulsPref;
        F.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(HardLblS, TEXT("HardModeLabel")),   FK2Arg::Out(ContPref, TEXT("ContinuePrefix")),
            FK2Arg::Out(LvlShort, TEXT("LevelShort")),      FK2Arg::Out(RndShort, TEXT("RoundShort")),
            FK2Arg::Out(StartLbl, TEXT("StartGameLabel")),  FK2Arg::Out(CashPref, TEXT("CashOutPrefix")),
            FK2Arg::Out(CoinsShort, TEXT("CoinsShort")),    FK2Arg::Out(CredSuf, TEXT("CreditsSuffix")),
            FK2Arg::Out(CashIdle, TEXT("CashOutIdleLabel")),FK2Arg::Out(LvPref, TEXT("LiverLevelPrefix")),
            FK2Arg::Out(MaxLbl, TEXT("MaxLabel")),          FK2Arg::Out(AlcPref, TEXT("MetaAlcPrefix")),
            FK2Arg::Out(HandPref, TEXT("MetaHandPrefix")),  FK2Arg::Out(TrkPref, TEXT("MetaTricksPrefix")),
            FK2Arg::Out(IWPref, TEXT("MetaIWPrefix")),      FK2Arg::Out(CoinsPref, TEXT("MetaCoinsPrefix")),
            FK2Arg::Out(SoulsPref, TEXT("MetaSoulsPrefix")),
        });

        SetTBStr(F, TEXT("HardModeLabel"), HardLblS);
        FK2Val ContS = ContPref + LvlShort + I2S(F, F.Param(TEXT("Level"))) + RndShort + I2S(F, F.Param(TEXT("Round"))) + F.Str(TEXT(")"));
        SetTBStr(F, TEXT("StartContinueText"), SelStr(F, F.Param(TEXT("bRunInProgress")), ContS, StartLbl));

        F.CallOn(F.Var(TEXT("ChkHardMode")), UWidget::StaticClass(), TEXT("SetIsEnabled"), { !F.Param(TEXT("bRunInProgress")) });
        F.If(F.Param(TEXT("bRunInProgress")), [&] {
            F.CallOn(F.Var(TEXT("ChkHardMode")), UCheckBox::StaticClass(), TEXT("SetIsChecked"), { F.Param(TEXT("bHardMode")) });
        });

        FK2Val HasCoins = F.Param(TEXT("HellCoins")) > F.Int(0);
        F.CallOn(F.Var(TEXT("BtnCashOut")), UWidget::StaticClass(), TEXT("SetIsEnabled"),
                 { F.BoolAnd(F.BoolAnd(F.Param(TEXT("bInIntermission")), F.Param(TEXT("bCanCashOut"))), HasCoins) });

        FK2Val Rate;
        F.SelfCall(TEXT("GetExchangeRate"), {
            FK2Arg::Named(TEXT("WonLevel"), F.Param(TEXT("LastWonLevel"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Rate, TEXT("Rate")),
        });
        FK2Val CoinsF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Param(TEXT("HellCoins")) });
        FK2Val Pay = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { CoinsF * Rate });
        FK2Val CashActiveS = CashPref + I2S(F, F.Param(TEXT("HellCoins"))) + CoinsShort + F2S(F, Rate) + F.Str(TEXT(") -> ")) + I2S(F, Pay) + CredSuf;
        SetTBStr(F, TEXT("CashOutText"), SelStr(F, HasCoins, CashActiveS, CashIdle));
        F.SelfCall(TEXT("ShowNotice"), { FK2Arg::Named(TEXT("InNotice"), F.Str(TEXT(""))) });

        FK2Val Lv, CurXP, ReqXP, Prog01, AlcMax, HLim, TrkCnt, MaxLP, SoulCap;
        F.Call(MathClass, TEXT("CalcLiverXPProgress"), {
            FK2Arg::Named(TEXT("TotalXP"), F.Param(TEXT("LiverXP"))),
            FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))),
            FK2Arg::Out(Lv, TEXT("Level")),             FK2Arg::Out(CurXP, TEXT("CurInLevelXP")),
            FK2Arg::Out(ReqXP, TEXT("ReqForNextXP")),   FK2Arg::Out(Prog01, TEXT("Progress01")),
            FK2Arg::Out(AlcMax, TEXT("AlcoholMax")),    FK2Arg::Out(HLim, TEXT("HandLimit")),
            FK2Arg::Out(TrkCnt, TEXT("TrickCount")),    FK2Arg::Out(MaxLP, TEXT("MaxLP")),
            FK2Arg::Out(SoulCap, TEXT("SoulCapacity")),
        });
        SetTBStr(F, TEXT("TxtLiverLevel"), LvPref + I2S(F, Lv));
        SetTBStr(F, TEXT("TxtLiverXP"), SelStr(F, ReqXP <= F.Int(0), MaxLbl, I2S(F, CurXP) + F.Str(TEXT(" / ")) + I2S(F, ReqXP) + F.Str(TEXT(" XP"))));
        F.CallOn(F.Var(TEXT("BarLiverXP")), UProgressBar::StaticClass(), TEXT("SetPercent"), { Prog01 });

        FK2Val EffAlc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { AlcMax - F.Param(TEXT("AlcPenalty")), F.Int(1) });
        SetTBStr(F, TEXT("TxtMetaStatsLine1"),
                 AlcPref + I2S(F, EffAlc) + F.Str(TEXT("  |  ")) + HandPref + I2S(F, HLim) + F.Str(TEXT("  |  ")) + TrkPref + I2S(F, TrkCnt));

        FK2Val PendSuf = SelStr(F, F.Param(TEXT("PendingSouls")) > F.Int(0),
                                F.Str(TEXT(" (+")) + I2S(F, F.Param(TEXT("PendingSouls"))) + F.Str(TEXT(")")), F.Str(TEXT("")));
        SetTBStr(F, TEXT("TxtMetaStatsLine2"),
                 IWPref + I2S(F, F.Param(TEXT("CurrentLP"))) + F.Str(TEXT(" / ")) + I2S(F, MaxLP) +
                 F.Str(TEXT("  |  ")) + CoinsPref + I2S(F, F.Param(TEXT("HellCoins"))) +
                 F.Str(TEXT("  |  ")) + SoulsPref + I2S(F, F.Param(TEXT("CurrentSouls"))) + F.Str(TEXT("/")) + I2S(F, SoulCap) + PendSuf);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr) {
    if (!PanelWBP || !BridgeBP || !LocBP) { OutErr = TEXT("Null Blueprint passed to FinalizeBarMenuPanel"); return false; }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* LocClass    = LocBP->GeneratedClass;

    FK2Diag Diag;
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(PanelWBP, TEXT("HandleStartContinueClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            FK2Val Hard = Ev.CallOn(Ev.Var(TEXT("ChkHardMode")), UCheckBox::StaticClass(), TEXT("IsChecked"));
            Ev.CallOn(Br, BridgeClass, TEXT("Server_RequestStartOrContinueGame"), { FK2Arg::Named(TEXT("bRequestedHardMode"), Hard) });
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
        FK2Builder Ev = FK2Builder::BeginEvent(PanelWBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("BtnStartContinue")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleStartContinueClicked"));
        Ev.BindDelegate(Ev.Var(TEXT("BtnCashOut")),       UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleCashOutClicked"));
        FK2Val FontObj = Ev.LoadAsset(Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
        Ev.If(FontObj.IsValidObj(), [&] {
            struct FSpec { const TCHAR* Name; int32 Sz; };
            const FSpec Specs[] = {
                { TEXT("TitleText"), 17 }, { TEXT("StartContinueText"), 15 }, { TEXT("HardModeLabel"), 14 },
                { TEXT("CashOutText"), 14 }, { TEXT("TxtLiverLevel"), 13 }, { TEXT("TxtLiverXP"), 13 },
                { TEXT("TxtMetaStatsLine1"), 12 }, { TEXT("TxtMetaStatsLine2"), 12 }, { TEXT("StatusNoticeText"), 12 },
            };
            for (const FSpec& Sp : Specs) {
                FK2Val FI = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), { { TEXT("FontObject"), FontObj }, { TEXT("Size"), Ev.Int(Sp.Sz) } });
                Ev.CallOn(Ev.Var(Sp.Name), UTextBlock::StaticClass(), TEXT("SetFont"), { FK2Arg::Named(TEXT("InFontInfo"), FI) });
            }
            FK2Val StartLbl, HardLbl, CashIdle;
            Ev.Call(LocClass, TEXT("GetBarMenuStrings"), {
                FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(StartLbl, TEXT("StartGameLabel")),
                FK2Arg::Out(HardLbl,  TEXT("HardModeLabel")),
                FK2Arg::Out(CashIdle, TEXT("CashOutIdleLabel")),
            });
            SetTBStr(Ev, TEXT("StartContinueText"), StartLbl);
            SetTBStr(Ev, TEXT("HardModeLabel"),     HardLbl);
            SetTBStr(Ev, TEXT("CashOutText"),       CashIdle);
        });
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return DGRBP::CompileAndSaveBlueprint(PanelWBP, OutErr);
}

} // namespace DGRK2
