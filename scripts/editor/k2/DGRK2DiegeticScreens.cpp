#include "DGRK2DiegeticScreens.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

static const TCHAR* kDigitFontPath = TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits");

UVerticalBox* BuildDGRStyledScreenShell(FWidgetTreeBuilder& UI, const FLinearColor& FrameColor, const FMargin& InnerPad) {
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);
    UBorder* Outer = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FrameColor);
    Outer->SetPadding(FMargin(6.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) {
        S->SetAnchors(FAnchors(0, 0, 1, 1));
        S->SetOffsets(FMargin(0));
    }
    UBorder* Mid = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MidPlatinumTrim"));
    Mid->SetBrushColor(FLinearColor(0.18f, 0.20f, 0.24f, 1.0f));
    Mid->SetPadding(FMargin(3.0f));
    Outer->SetContent(Mid);

    UBorder* Inner = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.032f, 0.028f, 0.042f, 1.0f));
    Inner->SetPadding(InnerPad);
    Mid->SetContent(Inner);

    UScaleBox* FitBox = UI.Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ScreenFitScaleBox"));
    FitBox->SetStretch(EStretch::ScaleToFit);
    FitBox->SetStretchDirection(EStretchDirection::DownOnly);
    Inner->SetContent(FitBox);

    UVerticalBox* VB = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    FitBox->SetContent(VB);
    return VB;
}

void AddHeadingBanner(FWidgetTreeBuilder& UI, UVerticalBox* VB, FName HeaderTextName, const TCHAR* DefaultText,
                      int32 FontSize, const FLinearColor& TextColor, float BottomPad) {
    UOverlay* Ov = UI.Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("HeaderBanner"));
    UTexture2D* HeadingTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame"));
    UImage* Bg = UI.AddImage(TEXT("ImgHeaderBannerBg"), FVector2D(460.0f, 68.0f), HeadingTex);
    Bg->SetColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.92f, 0.92f));
    if (UOverlaySlot* OS = Ov->AddChildToOverlay(Bg)) {
        OS->SetHorizontalAlignment(HAlign_Fill);
        OS->SetVerticalAlignment(VAlign_Fill);
    }
    UTextBlock* Txt = UI.AddTextBlock(HeaderTextName, DefaultText, FontSize, TextColor, true);
    Txt->SetJustification(ETextJustify::Center);
    if (UOverlaySlot* OS = Ov->AddChildToOverlay(Txt)) {
        OS->SetHorizontalAlignment(HAlign_Center);
        OS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(Ov)) {
        S->SetPadding(FMargin(0, 0, 0, BottomPad));
        S->SetHorizontalAlignment(HAlign_Fill);
    }
}

void AddAlcoholDivider(FWidgetTreeBuilder& UI, UVerticalBox* VB, float BottomPad) {
    UTexture2D* LineTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol"));
    UImage* Line = UI.AddImage(TEXT("ImgAlcoholDivider"), FVector2D(440.0f, 10.0f), LineTex);
    Line->SetColorAndOpacity(FLinearColor(0.82f, 0.86f, 0.95f, 0.85f));
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(Line)) {
        S->SetPadding(FMargin(0, 0, 0, BottomPad));
        S->SetHorizontalAlignment(HAlign_Center);
    }
}

// Shared drunk-drink emblem + delta strip shown during IntoxGain animation (Left = Femme, Right = Dwarf)
void BuildDrunkDrinksStrip(FWidgetTreeBuilder& UI, UVerticalBox* VB, const FLinearColor& DeltaColor, float BottomPad) {
    UBorder* Box = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxDrunkDrinks"));
    Box->SetBrushColor(FLinearColor(0.085f, 0.068f, 0.115f, 0.95f));
    Box->SetPadding(FMargin(14.0f, 8.0f));
    Box->SetVisibility(ESlateVisibility::Collapsed);

    UHorizontalBox* Row = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DrunkDrinksRow"));
    UImage* Img0 = UI.AddImage(TEXT("ImgDrunk0"), FVector2D(86.0f, 86.0f));
    Img0->SetVisibility(ESlateVisibility::Collapsed);
    if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(Img0)) {
        HS->SetPadding(FMargin(0, 0, 10, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UImage* Img1 = UI.AddImage(TEXT("ImgDrunk1"), FVector2D(86.0f, 86.0f));
    Img1->SetVisibility(ESlateVisibility::Collapsed);
    if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(Img1)) {
        HS->SetPadding(FMargin(0, 0, 12, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* DeltaTxt = UI.AddTextBlock(TEXT("TxtAlcDelta"), TEXT("+0"), 64, DeltaColor, true);
    if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(DeltaTxt)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    Box->SetContent(Row);
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(Box)) {
        S->SetPadding(FMargin(0, 0, 0, BottomPad));
        S->SetHorizontalAlignment(HAlign_Center);
    }
}

void EmitSetIntoxAnimFrameFunction(UWidgetBlueprint* WBP, UClass* LocClass, FName AlcTextVar, FName BarVar,
                                   bool bHideCardRowsDuringAnim, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();

    FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetIntoxAnimFrame"), Diag, {
        FK2ParamSpec::In(TEXT("bAnimActive"), BoolT),
        FK2ParamSpec::In(TEXT("DisplayAlcF"), FltT),
        FK2ParamSpec::In(TEXT("MaxAlc"),      IntT),
        FK2ParamSpec::In(TEXT("Delta"),       IntT),
        FK2ParamSpec::In(TEXT("DrinkID0"),    IntT),
        FK2ParamSpec::In(TEXT("DrinkID1"),    IntT),
    });
    FK2Val SafeMax = MaxInt(F, F.Param(TEXT("MaxAlc")), F.Int(1));
    FK2Val Rounded = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { F.Param(TEXT("DisplayAlcF")) });
    SetTextBlockString(F, AlcTextVar, IntToString(F, Rounded) + TEXT(" / ") + IntToString(F, SafeMax));
    FK2Val Pct = ClampFloat(F, F.Param(TEXT("DisplayAlcF")) / IntToFloat(F, SafeMax), F.Float(0.0f), F.Float(1.0f));
    F.CallOn(F.Var(BarVar), UProgressBar::StaticClass(), TEXT("SetPercent"), { Pct });

    FK2Val ShowStrip = F.BoolAnd(F.Param(TEXT("bAnimActive")),
                                 F.BoolOr(F.Param(TEXT("DrinkID0")) > 0, F.Param(TEXT("DrinkID1")) > 0));
    F.IfElse(ShowStrip, [&] {
        SetWidgetVisibility(F, TEXT("BoxDrunkDrinks"), ESlateVisibility::SelfHitTestInvisible);
        auto ApplyDrinkImg = [&](FName ParamN, FName ImgN) {
            FK2Val DID = F.Param(ParamN);
            F.IfElse(DID > 0, [&] {
                FK2Val IconP;
                F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                    FK2Arg::Named(TEXT("DrinkID"), DID),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(IconP, TEXT("IconPath")),
                });
                SetImageFromPath(F, ImgN, IconP);
                SetWidgetVisibility(F, ImgN, ESlateVisibility::SelfHitTestInvisible);
            }, [&] {
                SetWidgetVisibility(F, ImgN, ESlateVisibility::Collapsed);
            });
        };
        ApplyDrinkImg(TEXT("DrinkID0"), TEXT("ImgDrunk0"));
        ApplyDrinkImg(TEXT("DrinkID1"), TEXT("ImgDrunk1"));
        FK2Val D = F.Param(TEXT("Delta"));
        FK2Val DStr = SelectString(F, D >= 0, F.Str(TEXT("+")) + IntToString(F, D), IntToString(F, D));
        SetTextBlockString(F, TEXT("TxtAlcDelta"), DStr);
        if (bHideCardRowsDuringAnim) {
            SetWidgetVisibility(F, TEXT("RowCards0"), ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("RowCards1"), ESlateVisibility::Collapsed);
        }
    }, [&] {
        SetWidgetVisibility(F, TEXT("BoxDrunkDrinks"), ESlateVisibility::Collapsed);
        if (bHideCardRowsDuringAnim) {
            SetWidgetVisibility(F, TEXT("RowCards0"), ESlateVisibility::SelfHitTestInvisible);
            SetWidgetVisibility(F, TEXT("RowCards1"), ESlateVisibility::SelfHitTestInvisible);
        }
    });
    F.End();
}

} // namespace

// ============================================================================
// 1. W_DGR_ScreenLeft (Femme)
// ============================================================================
UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenLeftWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenLeft"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenLeft"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UVerticalBox* VB = BuildDGRStyledScreenShell(UI, Theme.AccentPink, FMargin(14.0f, 12.0f));

    auto AddV = [&](UWidget* W, float Pad = 10.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0, 0, 0, Pad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddHeadingBanner(UI, VB, TEXT("TxtLeftHeader"), TEXT("1 - 1"), 48, FLinearColor(1.0f, 0.82f, 0.30f, 1.0f), 10.0f);
    AddV(UI.AddTextBlock(TEXT("TxtFamAlcohol"), TEXT("0 / 6"), 86, FLinearColor(1.0f, 0.92f, 0.98f, 1.0f), true), 6.0f, HAlign_Center);

    USizeBox* AlcSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FamAlcBarSize"));
    AlcSB->SetHeightOverride(42.0f);
    UProgressBar* BarFam = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamAlcohol"));
    BarFam->SetFillColorAndOpacity(Theme.AccentPink);
    AlcSB->SetContent(BarFam);
    AddV(AlcSB, 8.0f);
    AddAlcoholDivider(UI, VB, 10.0f);
    BuildDrunkDrinksStrip(UI, VB, FLinearColor(1.0f, 0.36f, 0.62f, 1.0f), 10.0f);

    UTextBlock* TxtTricks = UI.AddTextBlock(TEXT("TxtActiveTricks"), TEXT(""), 32, FLinearColor(1.0f, 0.84f, 0.50f, 1.0f), true);
    TxtTricks->SetAutoWrapText(true);
    TxtTricks->SetJustification(ETextJustify::Center);
    TxtTricks->SetVisibility(ESlateVisibility::Collapsed);
    AddV(TxtTricks, 10.0f, HAlign_Fill);

    UBorder* CoinBox = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinIndicator"));
    CoinBox->SetBrushColor(FLinearColor(0.11f, 0.095f, 0.115f, 1.0f));
    CoinBox->SetPadding(FMargin(14.0f, 8.0f));
    CoinBox->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    UImage* ImgCoin = UI.AddImage(TEXT("ImgCoinFace"), FVector2D(96.0f, 96.0f));
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(ImgCoin)) {
        HS->SetPadding(FMargin(0, 0, 14, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* TxtCoin = UI.AddTextBlock(TEXT("TxtCoinStatus"), TEXT("HEAVEN"), 48, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), true);
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(TxtCoin)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    CoinBox->SetContent(CoinRow);
    AddV(CoinBox, 0.0f, HAlign_Center);

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    UClass* LocClass = LocBP->GeneratedClass;

    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"),         IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bLastCoinIsHell"),      BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bCoinFaceInitialized"), BoolT, { TEXT("false") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, {
            { TEXT("TxtActiveTricks"), 32 }, { TEXT("TxtCoinStatus"), 48 },
        });
        EmitConstructFonts(Ev, {
            { TEXT("TxtLeftHeader"), 48 }, { TEXT("TxtFamAlcohol"), 86 }, { TEXT("TxtAlcDelta"), 64 },
        }, kDigitFontPath);
        SetImageFromPath(Ev, TEXT("ImgHeaderBannerBg"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame")));
        SetImageFromPath(Ev, TEXT("ImgAlcoholDivider"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol")));
        Ev.End();
    }
    EmitSetIntoxAnimFrameFunction(WBP, LocClass, TEXT("TxtFamAlcohol"), TEXT("BarFamAlcohol"), false, Diag);
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshLeftScreen"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),         FK2ParamSpec::In(TEXT("Round"), IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),    FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT), FK2ParamSpec::In(TEXT("FamRuleGauge"), IntT),
            FK2ParamSpec::In(TEXT("TrickA"), IntT),        FK2ParamSpec::In(TEXT("TrickB"), IntT),
            FK2ParamSpec::In(TEXT("BattlePhase"), IntT),   FK2ParamSpec::In(TEXT("CoinPhase"), IntT),
            FK2ParamSpec::In(TEXT("bCoinActive"), BoolT),  FK2ParamSpec::In(TEXT("bPreserveAlcoholAnim"), BoolT),
        });
        FK2Val HellL, HeavL;
        F.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(HellL, TEXT("HellLabel")),
            FK2Arg::Out(HeavL, TEXT("HeavenLabel")),
        });
        FK2Val HeaderStr = IntToString(F, F.Param(TEXT("Level"))) + TEXT(" - ") + IntToString(F, F.Param(TEXT("Round")))
                         + SelectString(F, F.Param(TEXT("bHardMode")), F.Str(TEXT(" [H]")), F.Str(TEXT("")));
        SetTextBlockString(F, TEXT("TxtLeftHeader"), HeaderStr);
        F.If(!F.Param(TEXT("bPreserveAlcoholAnim")), [&] {
            SetTextBlockString(F, TEXT("TxtFamAlcohol"),
                IntToString(F, F.Param(TEXT("FamAlcohol"))) + TEXT(" / ") + IntToString(F, F.Param(TEXT("FamAlcoholMax"))));
            SetProgressBarPercent(F, TEXT("BarFamAlcohol"), F.Param(TEXT("FamAlcohol")), F.Param(TEXT("FamAlcoholMax")));
        });

        F.Local(TEXT("Tricks"), F.Str(TEXT("")));
        F.If(F.Param(TEXT("TrickA")) > 0, [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickA"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), Nm);
        });
        F.If(F.Param(TEXT("TrickB")) > 0, [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickB"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), F.Var(TEXT("Tricks")) + TEXT(" + ") + Nm);
        });
        SetTextBlockString(F, TEXT("TxtActiveTricks"), F.Var(TEXT("Tricks")));
        SetWidgetVisibilityIf(F, TEXT("TxtActiveTricks"), StringLength(F, F.Var(TEXT("Tricks"))) > 0);

        F.IfElse(F.BoolOr(F.Param(TEXT("bCoinActive")), F.Param(TEXT("BattlePhase")) == 4), [&] {
            SetWidgetVisibility(F, TEXT("BoxCoinIndicator"), ESlateVisibility::SelfHitTestInvisible);
            FK2Val IsHell = F.BoolAnd(F.Param(TEXT("CoinPhase")) >= 6, F.Param(TEXT("CoinPhase")) <= 14);
            SetTextBlockString(F, TEXT("TxtCoinStatus"), SelectString(F, IsHell, HellL, HeavL));
            F.If(F.BoolOr(IsHell != F.Var(TEXT("bLastCoinIsHell")), !F.Var(TEXT("bCoinFaceInitialized"))), [&] {
                F.Set(TEXT("bLastCoinIsHell"), IsHell);
                F.Set(TEXT("bCoinFaceInitialized"), true);
                SetImageFromPath(F, TEXT("ImgCoinFace"), SelectString(F, IsHell,
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEB.T_COINFLIP_I_TYPEB")),
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"))));
            });
        }, [&] {
            SetWidgetVisibility(F, TEXT("BoxCoinIndicator"), ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 2. W_DGR_ScreenRight (Dwarf)
// ============================================================================
UWidgetBlueprint* BuildScreenRightWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenRightWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenRight"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenRight"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));
    UVerticalBox* VB = BuildDGRStyledScreenShell(UI, FLinearColor(0.24f, 0.80f, 0.98f, 1.0f), FMargin(14.0f, 10.0f));

    auto AddV = [&](UWidget* W, float Pad = 8.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0, 0, 0, Pad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddHeadingBanner(UI, VB, TEXT("TxtPlayerHeader"), TEXT("—"), 38, FLinearColor(0.55f, 0.94f, 1.0f, 1.0f), 6.0f);
    AddV(UI.AddTextBlock(TEXT("TxtPlayerAlcohol"), TEXT("0 / 15"), 84, FLinearColor(0.96f, 0.99f, 1.0f, 1.0f), true), 4.0f, HAlign_Center);

    USizeBox* AlcSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PlAlcBarSize"));
    AlcSB->SetHeightOverride(40.0f);
    UProgressBar* BarPl = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarPlayerAlcohol"));
    BarPl->SetFillColorAndOpacity(FLinearColor(0.22f, 0.82f, 0.98f, 1.0f));
    AlcSB->SetContent(BarPl);
    AddV(AlcSB, 6.0f);
    AddAlcoholDivider(UI, VB, 6.0f);
    BuildDrunkDrinksStrip(UI, VB, FLinearColor(0.38f, 0.92f, 1.0f, 1.0f), 6.0f);

    UHorizontalBox* MetaRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowMetaStats"));
    USizeBox* CoinSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinIcon"));
    CoinSB->SetWidthOverride(108.0f);
    CoinSB->SetHeightOverride(108.0f);
    CoinSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* ImgCoinIcon = UI.AddImage(TEXT("ImgCoinIcon"), FVector2D(108.0f, 108.0f), CoinTex);
    ImgCoinIcon->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    ImgCoinIcon->RenderTransform.Scale = FVector2D(1.90f, 1.90f);
    CoinSB->SetContent(ImgCoinIcon);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(CoinSB)) {
        HS->SetPadding(FMargin(0, 0, 8, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtHellCoins"), TEXT("0"), 80, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f), true))) {
        HS->SetPadding(FMargin(0, 0, 18, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    USizeBox* IwSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxIronWillIcon"));
    IwSB->SetWidthOverride(108.0f);
    IwSB->SetHeightOverride(108.0f);
    UImage* ImgIW = UI.AddImage(TEXT("ImgIronWillIcon"), FVector2D(108.0f, 108.0f));
    ImgIW->SetColorAndOpacity(FLinearColor(0.24f, 0.80f, 1.0f, 1.0f));
    IwSB->SetContent(ImgIW);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(IwSB)) {
        HS->SetPadding(FMargin(0, 0, 8, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtCurrentLP"), TEXT("0"), 80, FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), true))) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    AddV(MetaRow, 6.0f, HAlign_Center);

    for (int32 r = 0; r < 2; ++r) {
        UHorizontalBox* Row = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowCards%d"), r));
        for (int32 c = 0; c < 3; ++c) {
            const int32 idx = r * 3 + c;
            UBorder* SlotB = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("SlotCard%d"), idx));
            SlotB->SetBrushColor(FLinearColor(0.09f, 0.082f, 0.115f, 1.0f));
            SlotB->SetPadding(FMargin(5.0f, 3.0f));
            SlotB->SetVisibility(ESlateVisibility::Collapsed);
            UVerticalBox* CV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardV%d"), idx));
            CV->AddChildToVerticalBox(UI.AddImage(*FString::Printf(TEXT("ImgCard%d"), idx), FVector2D(80.0f, 94.0f)));
            UTextBlock* Rk = UI.AddTextBlock(*FString::Printf(TEXT("TxtCardRank%d"), idx), TEXT("R1"), 24, FLinearColor(1.0f, 0.92f, 0.65f, 1.0f), true);
            if (UVerticalBoxSlot* RS = CV->AddChildToVerticalBox(Rk)) RS->SetHorizontalAlignment(HAlign_Center);
            SlotB->SetContent(CV);
            if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(SlotB)) HS->SetPadding(FMargin(6.0f, 3.0f));
        }
        AddV(Row, 4.0f, HAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"), IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, { { TEXT("TxtPlayerHeader"), 38 } });
        EmitConstructFonts(Ev, {
            { TEXT("TxtPlayerAlcohol"), 84 }, { TEXT("TxtAlcDelta"), 64 },
            { TEXT("TxtHellCoins"), 80 },     { TEXT("TxtCurrentLP"), 80 },
            { TEXT("TxtCardRank0"), 24 },     { TEXT("TxtCardRank1"), 24 }, { TEXT("TxtCardRank2"), 24 },
            { TEXT("TxtCardRank3"), 24 },     { TEXT("TxtCardRank4"), 24 }, { TEXT("TxtCardRank5"), 24 },
        }, kDigitFontPath);
        SetImageFromPath(Ev, TEXT("ImgHeaderBannerBg"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame")));
        SetImageFromPath(Ev, TEXT("ImgAlcoholDivider"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol")));
        SetImageFromPath(Ev, TEXT("ImgCoinIcon"),       Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        SetImageFromPath(Ev, TEXT("ImgIronWillIcon"),   Ev.Str(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks/Icon_Iron_Will.Icon_Iron_Will")));
        Ev.End();
    }
    EmitSetIntoxAnimFrameFunction(WBP, LocClass, TEXT("TxtPlayerAlcohol"), TEXT("BarPlayerAlcohol"), true, Diag);
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshRightScreen"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerName"), StrT),            FK2ParamSpec::In(TEXT("bHasSeatedPlayer"), BoolT),
            FK2ParamSpec::In(TEXT("PlayerAlcohol"), IntT),         FK2ParamSpec::In(TEXT("PlayerAlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("HellCoins"), IntT),             FK2ParamSpec::In(TEXT("CurrentLP"), IntT),
            FK2ParamSpec::In(TEXT("ActiveSoulsCount"), IntT),      FK2ParamSpec::In(TEXT("HandCards"), IntArrT),
            FK2ParamSpec::In(TEXT("HandRanks"), IntArrT),          FK2ParamSpec::In(TEXT("bPreserveAlcoholAnim"), BoolT),
        });
        auto SetAllVis = [&](ESlateVisibility V) {
            for (const TCHAR* WN : { TEXT("HeaderBanner"), TEXT("TxtPlayerAlcohol"), TEXT("PlAlcBarSize"),
                                     TEXT("ImgAlcoholDivider"), TEXT("RowMetaStats"), TEXT("RowCards0"), TEXT("RowCards1") }) {
                SetWidgetVisibility(F, WN, V);
            }
        };
        F.IfElse(F.Param(TEXT("bHasSeatedPlayer")), [&] {
            SetAllVis(ESlateVisibility::SelfHitTestInvisible);
            SetTextBlockString(F, TEXT("TxtPlayerHeader"), F.Param(TEXT("PlayerName")));
            F.If(!F.Param(TEXT("bPreserveAlcoholAnim")), [&] {
                SetTextBlockString(F, TEXT("TxtPlayerAlcohol"),
                    IntToString(F, F.Param(TEXT("PlayerAlcohol"))) + TEXT(" / ") + IntToString(F, F.Param(TEXT("PlayerAlcoholMax"))));
                SetProgressBarPercent(F, TEXT("BarPlayerAlcohol"), F.Param(TEXT("PlayerAlcohol")), F.Param(TEXT("PlayerAlcoholMax")));
            });
            SetTextBlockString(F, TEXT("TxtHellCoins"), IntToString(F, F.Param(TEXT("HellCoins"))));
            SetTextBlockString(F, TEXT("TxtCurrentLP"), IntToString(F, F.Param(TEXT("CurrentLP"))));

            FK2Val Cards = F.Param(TEXT("HandCards"));
            FK2Val Ranks = F.Param(TEXT("HandRanks"));
            for (int32 i = 0; i < 6; ++i) {
                const FName SlotN(*FString::Printf(TEXT("SlotCard%d"), i));
                const FName ImgN (*FString::Printf(TEXT("ImgCard%d"), i));
                const FName RkN  (*FString::Printf(TEXT("TxtCardRank%d"), i));
                F.IfElse(F.ArrLen(Cards) > i, [&] {
                    SetWidgetVisibility(F, SlotN, ESlateVisibility::SelfHitTestInvisible);
                    FK2Val CID = F.ArrGet(Cards, i);
                    FK2Val SafeRk = F.Select(F.ArrLen(Ranks) > i, IntT, [&] { return F.ArrGet(Ranks, i); }, [&] { return F.Int(1); });
                    FK2Val IconP;
                    F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"), CID),
                        FK2Arg::Named(TEXT("Rank"), SafeRk),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(IconP, TEXT("IconPath")),
                    });
                    SetTextBlockString(F, RkN, F.Str(TEXT("R")) + IntToString(F, SafeRk));
                    SetImageFromPath(F, ImgN, IconP);
                }, [&] {
                    SetWidgetVisibility(F, SlotN, ESlateVisibility::Collapsed);
                });
            }
        }, [&] {
            SetAllVis(ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("BoxDrunkDrinks"), ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 3. W_DGR_GlassBadge (enlarged icon & DGR digit font)
// ============================================================================
UWidgetBlueprint* BuildGlassBadgeWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildGlassBadgeWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_GlassBadge"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_GlassBadge"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);
    UBorder* Plate = UI.AddCanvasBorder(Root, TEXT("BadgePlate"), FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f),
        FVector2D(0.5f, 0.5f), FLinearColor(0.02f, 0.012f, 0.045f, 0.84f), false, FMargin(8.0f, 4.0f), false);
    UScaleBox* FitBox = UI.Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("BadgeFitScaleBox"));
    FitBox->SetStretch(EStretch::ScaleToFit);
    FitBox->SetStretchDirection(EStretchDirection::DownOnly);
    Plate->SetContent(FitBox);
    UVerticalBox* VB = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BadgeVBox"));
    FitBox->SetContent(VB);
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(UI.AddImage(TEXT("ImgDrink"), FVector2D(168.0f, 168.0f)))) {
        S->SetHorizontalAlignment(HAlign_Center);
    }
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtAlcohol"), TEXT("+1"), 76, FLinearColor(1.0f, 0.94f, 0.45f, 1.0f), true))) {
        S->SetHorizontalAlignment(HAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkName"), StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkID"),   IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, { { TEXT("TxtAlcohol"), 76 } }, kDigitFontPath);
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshGlassBadge"), Diag, {
            FK2ParamSpec::In(TEXT("bVisible"), BoolT),
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::In(TEXT("RuleAlcoholMult"), IntT),
        });
        F.IfElse(F.Param(TEXT("bVisible")), [&] {
            SetWidgetVisibility(F, TEXT("BadgePlate"), ESlateVisibility::HitTestInvisible);
            FK2Val Nm, IconP, BaseAlc;
            F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                FK2Arg::Named(TEXT("DrinkID"), F.Param(TEXT("DrinkID"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
                FK2Arg::Out(IconP, TEXT("IconPath")),
                FK2Arg::Out(BaseAlc, TEXT("Alcohol")),
            });
            F.Set(TEXT("LastDrinkName"), Nm);
            F.Set(TEXT("LastDrinkID"), F.Param(TEXT("DrinkID")));
            FK2Val Mult = MaxInt(F, F.Param(TEXT("RuleAlcoholMult")), F.Int(1));
            FK2Val Alc = ClampInt(F, BaseAlc * Mult, F.Int(-99), F.Int(99));
            FK2Val AlcS = SelectString(F, F.Param(TEXT("DrinkID")) == 120, F.Str(TEXT("X")),
                SelectString(F, Alc >= 0, F.Str(TEXT("+")) + IntToString(F, Alc), IntToString(F, Alc)));
            SetTextBlockString(F, TEXT("TxtAlcohol"), AlcS);
            SetImageFromPath(F, TEXT("ImgDrink"), IconP);
        }, [&] {
            SetWidgetVisibility(F, TEXT("BadgePlate"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

} // namespace DGRK2
