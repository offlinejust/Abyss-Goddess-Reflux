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
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

static const TCHAR* kDigitFontPath = TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits");

// Fixed-coordinate 512x512 screen canvas — zero ScaleBox, zero vertical reflow, flush inside 3D gothic bezel
UCanvasPanel* BuildFixedScreenCanvas(FWidgetTreeBuilder& UI, const FLinearColor& EdgeAccent) {
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);
    UBorder* Edge = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerAccentEdge"));
    Edge->SetBrushColor(EdgeAccent);
    Edge->SetPadding(FMargin(2.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Edge)) {
        S->SetAnchors(FAnchors(0, 0, 1, 1));
        S->SetOffsets(FMargin(0));
    }
    UBorder* Inner = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.028f, 0.024f, 0.038f, 1.0f));
    Inner->SetPadding(FMargin(0.0f));
    Edge->SetContent(Inner);

    UCanvasPanel* Body = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ScreenBodyCanvas"));
    Inner->SetContent(Body);
    return Body;
}

void PlaceInCanvas(UCanvasPanel* Canvas, UWidget* W, float X, float Y, float Wd, float Ht,
                   const FVector2D& Align = FVector2D(0.0f, 0.0f), bool bAutoSize = false, int32 ZOrder = 0) {
    if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(W)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
        S->SetAlignment(Align);
        S->SetOffsets(FMargin(X, Y, Wd, Ht));
        S->SetAutoSize(bAutoSize);
        S->SetZOrder(ZOrder);
    }
}

void AddFixedHeadingBanner(FWidgetTreeBuilder& UI, UCanvasPanel* Body, FName TextName, const TCHAR* DefaultText,
                           int32 FontSize, const FLinearColor& TextColor, const FLinearColor& FrameTint, float Y, float Height) {
    UOverlay* Banner = UI.Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("HeaderBanner"));
    UTexture2D* FrameTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame"));
    UImage* BgImg = UI.AddImage(TEXT("ImgHeaderBannerBg"), FVector2D(476.0f, Height), FrameTex);
    BgImg->SetColorAndOpacity(FrameTint);
    if (UOverlaySlot* OS = Banner->AddChildToOverlay(BgImg)) {
        OS->SetHorizontalAlignment(HAlign_Fill);
        OS->SetVerticalAlignment(VAlign_Fill);
    }
    UTextBlock* Txt = UI.AddTextBlock(TextName, DefaultText, FontSize, TextColor, true);
    Txt->SetJustification(ETextJustify::Center);
    if (UOverlaySlot* OS = Banner->AddChildToOverlay(Txt)) {
        OS->SetHorizontalAlignment(HAlign_Center);
        OS->SetVerticalAlignment(VAlign_Center);
        OS->SetPadding(FMargin(16.0f, 0.0f, 16.0f, 2.0f));
    }
    PlaceInCanvas(Body, Banner, 16.0f, Y, 476.0f, Height);
}

// Gothic-framed decorated intoxication gauge (bevelled platinum/accent frame + recessed trough + gloss + pulse glow)
void AddDecoratedIntoxGauge(FWidgetTreeBuilder& UI, UCanvasPanel* Body, FName OuterVar, FName BarVar,
                            const FLinearColor& FrameTint, const FLinearColor& FillColor, float Y, float Height) {
    UBorder* Outer = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), OuterVar);
    Outer->SetBrushColor(FrameTint);
    Outer->SetPadding(FMargin(4.0f));

    UBorder* InnerTrim = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AlcGaugeTrim"));
    InnerTrim->SetBrushColor(FLinearColor(0.76f, 0.78f, 0.86f, 0.88f));
    InnerTrim->SetPadding(FMargin(2.0f));
    Outer->SetContent(InnerTrim);

    UBorder* Track = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AlcGaugeTrack"));
    Track->SetBrushColor(FLinearColor(0.055f, 0.042f, 0.072f, 1.0f));
    Track->SetPadding(FMargin(3.0f));
    InnerTrim->SetContent(Track);

    UOverlay* BarOv = UI.Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("AlcGaugeOverlay"));
    Track->SetContent(BarOv);

    UProgressBar* Bar = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), BarVar);
    Bar->SetFillColorAndOpacity(FillColor);
    {
        FProgressBarStyle St = Bar->WidgetStyle;
        St.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.08f, 0.06f, 0.11f, 0.90f));
        Bar->WidgetStyle = St;
    }
    if (UOverlaySlot* OS = BarOv->AddChildToOverlay(Bar)) {
        OS->SetHorizontalAlignment(HAlign_Fill);
        OS->SetVerticalAlignment(VAlign_Fill);
    }

    // Subtle upper specular highlight strip across the gauge
    UBorder* Gloss = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ImgBarGloss"));
    Gloss->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.16f));
    if (UOverlaySlot* OS = BarOv->AddChildToOverlay(Gloss)) {
        OS->SetHorizontalAlignment(HAlign_Fill);
        OS->SetVerticalAlignment(VAlign_Top);
        OS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Height * 0.56f));
    }

    // Dynamic step-pulse glow overlay driven by BounceAlpha during count-up
    UBorder* Pulse = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ImgBarPulse"));
    Pulse->SetBrushColor(FLinearColor(1.0f, 0.96f, 0.82f, 1.0f));
    Pulse->SetRenderOpacity(0.0f);
    if (UOverlaySlot* OS = BarOv->AddChildToOverlay(Pulse)) {
        OS->SetHorizontalAlignment(HAlign_Fill);
        OS->SetVerticalAlignment(VAlign_Fill);
    }

    PlaceInCanvas(Body, Outer, 24.0f, Y, 460.0f, Height);
}

void AddFixedDivider(FWidgetTreeBuilder& UI, UCanvasPanel* Body, float Y) {
    UTexture2D* LineTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol"));
    UImage* Line = UI.AddImage(TEXT("ImgAlcoholDivider"), FVector2D(444.0f, 10.0f), LineTex);
    Line->SetColorAndOpacity(FLinearColor(0.84f, 0.88f, 0.96f, 0.85f));
    PlaceInCanvas(Body, Line, 32.0f, Y, 444.0f, 10.0f);
}

// Original-DGR integer-stepped counter bounce + decorated bar pulse
void EmitSetIntoxAnimFrameFunction(UWidgetBlueprint* WBP, FName AlcTextVar, FName BarVar, FK2Diag& Diag) {
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();

    FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetIntoxAnimFrame"), Diag, {
        FK2ParamSpec::In(TEXT("DisplayAlcInt"), IntT),
        FK2ParamSpec::In(TEXT("DisplayAlcF"),   FltT),
        FK2ParamSpec::In(TEXT("MaxAlc"),        IntT),
        FK2ParamSpec::In(TEXT("BounceAlpha"),   FltT),
    });
    FK2Val SafeMax = MaxInt(F, F.Param(TEXT("MaxAlc")), F.Int(1));
    SetTextBlockString(F, AlcTextVar, IntToString(F, F.Param(TEXT("DisplayAlcInt"))) + TEXT(" / ") + IntToString(F, SafeMax));
    FK2Val Pct = ClampFloat(F, F.Param(TEXT("DisplayAlcF")) / IntToFloat(F, SafeMax), F.Float(0.0f), F.Float(1.0f));
    F.CallOn(F.Var(BarVar), UProgressBar::StaticClass(), TEXT("SetPercent"), { Pct });

    FK2Val Bnc = ClampFloat(F, F.Param(TEXT("BounceAlpha")), F.Float(0.0f), F.Float(1.0f));
    FK2Val Sc  = F.Float(1.0f) + (Bnc * 0.22f);
    F.CallOn(F.Var(AlcTextVar), UWidget::StaticClass(), TEXT("SetRenderScale"), {
        FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, Sc, Sc)),
    });
    F.CallOn(F.Var(AlcTextVar), UWidget::StaticClass(), TEXT("SetRenderTransformAngle"), {
        FK2Arg::Named(TEXT("Angle"), Bnc * -5.0f),
    });
    F.CallOn(F.Var(TEXT("ImgBarPulse")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), {
        FK2Arg::Named(TEXT("InOpacity"), Bnc * 0.42f),
    });
    F.End();
}

} // namespace

// ============================================================================
// 1. W_DGR_ScreenLeft (Femme — Fixed Non-Shifting Bands)
// ============================================================================
UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenLeftWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenLeft"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenLeft"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Body = BuildFixedScreenCanvas(UI, FLinearColor(0.86f, 0.12f, 0.42f, 0.92f));

    AddFixedHeadingBanner(UI, Body, TEXT("TxtLeftHeader"), TEXT("1 - 1"), 32,
        FLinearColor(1.0f, 0.86f, 0.42f, 1.0f), FLinearColor(0.95f, 0.56f, 0.76f, 0.95f), 12.0f, 66.0f);

    UTextBlock* AlcTB = UI.AddTextBlock(TEXT("TxtFamAlcohol"), TEXT("0 / 6"), 72, FLinearColor(1.0f, 0.95f, 0.98f, 1.0f), true);
    AlcTB->SetJustification(ETextJustify::Center);
    AlcTB->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    PlaceInCanvas(Body, AlcTB, 254.0f, 141.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.5f), true, 2);

    AddDecoratedIntoxGauge(UI, Body, TEXT("FamAlcGaugeBox"), TEXT("BarFamAlcohol"),
        FLinearColor(0.55f, 0.08f, 0.28f, 0.95f), Theme.AccentPink, 204.0f, 44.0f);
    AddFixedDivider(UI, Body, 258.0f);

    UTextBlock* TxtTricks = UI.AddTextBlock(TEXT("TxtActiveTricks"), TEXT(""), 26, FLinearColor(1.0f, 0.84f, 0.50f, 1.0f), true);
    TxtTricks->SetAutoWrapText(true);
    if (FFloatProperty* WrapP = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"))) {
        WrapP->SetPropertyValue_InContainer(TxtTricks, 440.0f);
    }
    TxtTricks->SetJustification(ETextJustify::Center);
    TxtTricks->SetVisibility(ESlateVisibility::Collapsed);
    PlaceInCanvas(Body, TxtTricks, 24.0f, 270.0f, 460.0f, 82.0f);

    UTextBlock* TxtAllowed = UI.AddTextBlock(TEXT("TxtAllowedTrick"), TEXT(""), 20, FLinearColor(0.58f, 0.94f, 1.0f, 1.0f), true);
    TxtAllowed->SetAutoWrapText(true);
    if (FFloatProperty* WrapP = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"))) {
        WrapP->SetPropertyValue_InContainer(TxtAllowed, 448.0f);
    }
    TxtAllowed->SetJustification(ETextJustify::Center);
    TxtAllowed->SetVisibility(ESlateVisibility::Collapsed);
    PlaceInCanvas(Body, TxtAllowed, 254.0f, 354.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.0f), true);

    UBorder* CoinBox = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinIndicator"));
    CoinBox->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
    CoinBox->SetPadding(FMargin(0.0f));
    CoinBox->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    USizeBox* CoinFaceSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinFaceClip"));
    CoinFaceSB->SetWidthOverride(72.0f);
    CoinFaceSB->SetHeightOverride(72.0f);
    CoinFaceSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* ImgCoin = UI.AddImage(TEXT("ImgCoinFace"), FVector2D(72.0f, 72.0f));
    ImgCoin->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    ImgCoin->RenderTransform.Scale = FVector2D(1.85f, 1.85f);
    CoinFaceSB->SetContent(ImgCoin);
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(CoinFaceSB)) {
        HS->SetPadding(FMargin(0, 0, 12, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* TxtCoin = UI.AddTextBlock(TEXT("TxtCoinStatus"), TEXT("HEAVEN"), 38, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), true);
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(TxtCoin)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    CoinBox->SetContent(CoinRow);
    PlaceInCanvas(Body, CoinBox, 254.0f, 404.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.0f), true);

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
            { TEXT("TxtLeftHeader"), 32, 2 }, { TEXT("TxtFamAlcohol"), 72, 4 },
            { TEXT("TxtActiveTricks"), 26, 2 }, { TEXT("TxtAllowedTrick"), 20, 2 },
            { TEXT("TxtCoinStatus"), 38, 2 },
        }, kDigitFontPath);
        SetImageFromPath(Ev, TEXT("ImgHeaderBannerBg"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame")));
        SetImageFromPath(Ev, TEXT("ImgAlcoholDivider"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol")));
        Ev.End();
    }
    EmitSetIntoxAnimFrameFunction(WBP, TEXT("TxtFamAlcohol"), TEXT("BarFamAlcohol"), Diag);
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshLeftScreen"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),         FK2ParamSpec::In(TEXT("Round"), IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),    FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT), FK2ParamSpec::In(TEXT("FamRuleGauge"), IntT),
            FK2ParamSpec::In(TEXT("TrickA"), IntT),        FK2ParamSpec::In(TEXT("TrickB"), IntT),
            FK2ParamSpec::In(TEXT("BattlePhase"), IntT),   FK2ParamSpec::In(TEXT("CoinPhase"), IntT),
            FK2ParamSpec::In(TEXT("bCoinActive"), BoolT),  FK2ParamSpec::In(TEXT("bPreserveAlcoholAnim"), BoolT),
            FK2ParamSpec::In(TEXT("AllowedTrickID"), IntT),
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
            F.SelfCall(TEXT("SetIntoxAnimFrame"), {
                FK2Arg::Named(TEXT("DisplayAlcInt"), F.Param(TEXT("FamAlcohol"))),
                FK2Arg::Named(TEXT("DisplayAlcF"),   IntToFloat(F, F.Param(TEXT("FamAlcohol")))),
                FK2Arg::Named(TEXT("MaxAlc"),        F.Param(TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("BounceAlpha"),   F.Float(0.0f)),
            });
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

        FK2Val HasLimit = F.BoolAnd(F.Param(TEXT("AllowedTrickID")) > 0,
            F.BoolOr(F.Param(TEXT("TrickA")) == 12, F.Param(TEXT("TrickB")) == 12));
        F.IfElse(HasLimit, [&] {
            FK2Val CardNm, LocCol;
            F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                FK2Arg::Named(TEXT("SkillID"),         F.Param(TEXT("AllowedTrickID"))),
                FK2Arg::Named(TEXT("Rank"),            F.Int(1)),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(CardNm, TEXT("Name")),
            });
            F.Call(LocClass, TEXT("ResolveDGRLocale"), {
                FK2Arg::Named(TEXT("InCulture"), F.Str(TEXT(""))),
                FK2Arg::Out(LocCol, TEXT("LocaleColumn")),
            });
            FK2Val Pref = SelectString(F, StringEqualsIgnoreCase(F, LocCol, F.Str(TEXT("ru"))),
                F.Str(TEXT("Доступна карта: ")), F.Str(TEXT("Allowed card: ")));
            SetTextBlockString(F, TEXT("TxtAllowedTrick"), Pref + CardNm);
            SetWidgetVisibility(F, TEXT("TxtAllowedTrick"), ESlateVisibility::SelfHitTestInvisible);
        }, [&] {
            SetWidgetVisibility(F, TEXT("TxtAllowedTrick"), ESlateVisibility::Collapsed);
        });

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
// 2. W_DGR_ScreenRight (Dwarf — Fixed Bands + Single-Row Overlapping Half-Clipped Cards)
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
    UCanvasPanel* Body = BuildFixedScreenCanvas(UI, FLinearColor(0.20f, 0.72f, 0.92f, 0.92f));

    AddFixedHeadingBanner(UI, Body, TEXT("TxtPlayerHeader"), TEXT("-"), 28,
        FLinearColor(0.58f, 0.94f, 1.0f, 1.0f), FLinearColor(0.46f, 0.84f, 0.98f, 0.95f), 12.0f, 66.0f);

    UTextBlock* PlAlcTB = UI.AddTextBlock(TEXT("TxtPlayerAlcohol"), TEXT("0 / 15"), 68, FLinearColor(0.96f, 0.99f, 1.0f, 1.0f), true);
    PlAlcTB->SetJustification(ETextJustify::Center);
    PlAlcTB->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    PlaceInCanvas(Body, PlAlcTB, 254.0f, 135.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.5f), true, 2);

    AddDecoratedIntoxGauge(UI, Body, TEXT("PlAlcGaugeBox"), TEXT("BarPlayerAlcohol"),
        FLinearColor(0.12f, 0.42f, 0.58f, 0.95f), FLinearColor(0.22f, 0.82f, 0.98f, 1.0f), 192.0f, 40.0f);
    AddFixedDivider(UI, Body, 244.0f);

    UHorizontalBox* MetaRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowMetaStats"));
    USizeBox* CoinSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinIcon"));
    CoinSB->SetWidthOverride(72.0f);
    CoinSB->SetHeightOverride(72.0f);
    CoinSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* ImgCoinIcon = UI.AddImage(TEXT("ImgCoinIcon"), FVector2D(72.0f, 72.0f), CoinTex);
    ImgCoinIcon->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    ImgCoinIcon->RenderTransform.Scale = FVector2D(1.85f, 1.85f);
    CoinSB->SetContent(ImgCoinIcon);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(CoinSB)) {
        HS->SetPadding(FMargin(0, 0, 8, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtHellCoins"), TEXT("0"), 56, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f), true))) {
        HS->SetPadding(FMargin(0, 0, 22, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    USizeBox* IwSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxIronWillIcon"));
    IwSB->SetWidthOverride(64.0f);
    IwSB->SetHeightOverride(64.0f);
    UImage* ImgIW = UI.AddImage(TEXT("ImgIronWillIcon"), FVector2D(64.0f, 64.0f));
    ImgIW->SetColorAndOpacity(FLinearColor(0.24f, 0.80f, 1.0f, 1.0f));
    IwSB->SetContent(ImgIW);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(IwSB)) {
        HS->SetPadding(FMargin(0, 0, 8, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtCurrentLP"), TEXT("0"), 56, FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), true))) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    PlaceInCanvas(Body, MetaRow, 254.0f, 268.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.0f), true);

    // Fixed bottom ClipToBounds card band: single overlapping row of up to 10 large cards, bottom half clipped, NO R1 text
    UCanvasPanel* CardStrip = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CardStripCanvas"));
    CardStrip->Clipping = EWidgetClipping::ClipToBounds;
    PlaceInCanvas(Body, CardStrip, 10.0f, 358.0f, 488.0f, 150.0f);
    for (int32 i = 0; i < 10; ++i) {
        UImage* CardImg = UI.AddImage(*FString::Printf(TEXT("ImgCard%d"), i), FVector2D(124.0f, 174.0f));
        CardImg->SetVisibility(ESlateVisibility::Collapsed);
        PlaceInCanvas(CardStrip, CardImg, 0.0f, 26.0f, 124.0f, 174.0f, FVector2D(0.0f, 0.0f), false, i);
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
        EmitConstructFonts(Ev, {
            { TEXT("TxtPlayerHeader"), 28, 2 }, { TEXT("TxtPlayerAlcohol"), 68, 4 },
            { TEXT("TxtHellCoins"), 56, 2 },    { TEXT("TxtCurrentLP"), 56, 2 },
        }, kDigitFontPath);
        SetImageFromPath(Ev, TEXT("ImgHeaderBannerBg"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame")));
        SetImageFromPath(Ev, TEXT("ImgAlcoholDivider"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol")));
        SetImageFromPath(Ev, TEXT("ImgCoinIcon"),       Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        SetImageFromPath(Ev, TEXT("ImgIronWillIcon"),   Ev.Str(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks/Icon_Iron_Will.Icon_Iron_Will")));
        Ev.End();
    }
    EmitSetIntoxAnimFrameFunction(WBP, TEXT("TxtPlayerAlcohol"), TEXT("BarPlayerAlcohol"), Diag);
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshRightScreen"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerName"), StrT),            FK2ParamSpec::In(TEXT("bHasSeatedPlayer"), BoolT),
            FK2ParamSpec::In(TEXT("PlayerAlcohol"), IntT),         FK2ParamSpec::In(TEXT("PlayerAlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("HellCoins"), IntT),             FK2ParamSpec::In(TEXT("CurrentLP"), IntT),
            FK2ParamSpec::In(TEXT("ActiveSoulsCount"), IntT),      FK2ParamSpec::In(TEXT("HandCards"), IntArrT),
            FK2ParamSpec::In(TEXT("HandRanks"), IntArrT),          FK2ParamSpec::In(TEXT("bPreserveAlcoholAnim"), BoolT),
        });
        auto SetAllVis = [&](ESlateVisibility V) {
            for (const TCHAR* WN : { TEXT("HeaderBanner"), TEXT("TxtPlayerAlcohol"), TEXT("PlAlcGaugeBox"),
                                     TEXT("ImgAlcoholDivider"), TEXT("RowMetaStats"), TEXT("CardStripCanvas") }) {
                SetWidgetVisibility(F, WN, V);
            }
        };
        F.IfElse(F.Param(TEXT("bHasSeatedPlayer")), [&] {
            SetAllVis(ESlateVisibility::SelfHitTestInvisible);
            SetTextBlockString(F, TEXT("TxtPlayerHeader"), F.Param(TEXT("PlayerName")));
            F.If(!F.Param(TEXT("bPreserveAlcoholAnim")), [&] {
                F.SelfCall(TEXT("SetIntoxAnimFrame"), {
                    FK2Arg::Named(TEXT("DisplayAlcInt"), F.Param(TEXT("PlayerAlcohol"))),
                    FK2Arg::Named(TEXT("DisplayAlcF"),   IntToFloat(F, F.Param(TEXT("PlayerAlcohol")))),
                    FK2Arg::Named(TEXT("MaxAlc"),        F.Param(TEXT("PlayerAlcoholMax"))),
                    FK2Arg::Named(TEXT("BounceAlpha"),   F.Float(0.0f)),
                });
            });
            SetTextBlockString(F, TEXT("TxtHellCoins"), IntToString(F, F.Param(TEXT("HellCoins"))));
            SetTextBlockString(F, TEXT("TxtCurrentLP"), IntToString(F, F.Param(TEXT("CurrentLP"))));

            FK2Val Cards  = F.Param(TEXT("HandCards"));
            FK2Val Ranks  = F.Param(TEXT("HandRanks"));
            FK2Val Cnt    = ClampInt(F, F.ArrLen(Cards), F.Int(0), F.Int(10));
            FK2Val Denom  = FMax(F, IntToFloat(F, Cnt - 1), F.Float(1.0f));
            FK2Val StepX  = FMin(F, F.Float(130.0f), (F.Float(488.0f) - F.Float(124.0f)) / Denom);
            FK2Val TotalW = F.Float(124.0f) + (StepX * IntToFloat(F, MaxInt(F, Cnt - 1, F.Int(0))));
            FK2Val StartX = (F.Float(488.0f) - TotalW) * 0.5f;
            F.Local(TEXT("L_StepX"),  StepX);
            F.Local(TEXT("L_StartX"), StartX);

            for (int32 i = 0; i < 10; ++i) {
                const FName ImgN(*FString::Printf(TEXT("ImgCard%d"), i));
                F.IfElse(Cnt > i, [&] {
                    SetWidgetVisibility(F, ImgN, ESlateVisibility::SelfHitTestInvisible);
                    FK2Val CID = F.ArrGet(Cards, i);
                    FK2Val SafeRk = F.Select(F.ArrLen(Ranks) > i, IntT, [&] { return F.ArrGet(Ranks, i); }, [&] { return F.Int(1); });
                    FK2Val IconP;
                    F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"), CID),
                        FK2Arg::Named(TEXT("Rank"), SafeRk),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(IconP, TEXT("IconPath")),
                    });
                    SetImageFromPath(F, ImgN, IconP);
                    F.TryCast(F.ExtGet(F.Var(ImgN), UWidget::StaticClass(), TEXT("Slot")), UCanvasPanelSlot::StaticClass(), [&](const FK2Val& CS) {
                        FK2Val PosX = F.Var(TEXT("L_StartX")) + (F.Var(TEXT("L_StepX")) * F.Float(static_cast<float>(i)));
                        F.CallOn(CS, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"), {
                            FK2Arg::Named(TEXT("InPosition"), MakeVector2D(F, PosX, F.Float(26.0f))),
                        });
                    });
                }, [&] {
                    SetWidgetVisibility(F, ImgN, ESlateVisibility::Collapsed);
                });
            }
        }, [&] {
            SetAllVis(ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 3. W_DGR_GlassBadge (transparent, NO blue background, 2x larger emblem, Amarante-Regular outlined digits)
// ============================================================================
UWidgetBlueprint* BuildGlassBadgeWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildGlassBadgeWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_GlassBadge"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_GlassBadge"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::SelfHitTestInvisible);

    UImage* Img = UI.AddImage(TEXT("ImgDrink"), FVector2D(192.0f, 192.0f));
    Img->SetVisibility(ESlateVisibility::Collapsed);
    PlaceInCanvas(Root, Img, 160.0f, 0.0f, 192.0f, 192.0f, FVector2D(0.5f, 0.0f));

    UTextBlock* AlcTB = UI.AddTextBlock(TEXT("TxtAlcohol"), TEXT("+1"), 78, FLinearColor(1.0f, 0.94f, 0.45f, 1.0f), true);
    AlcTB->SetJustification(ETextJustify::Center);
    AlcTB->SetShadowOffset(FVector2D(2.0f, 2.0f));
    AlcTB->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    AlcTB->SetVisibility(ESlateVisibility::Collapsed);
    PlaceInCanvas(Root, AlcTB, 160.0f, 176.0f, 0.0f, 0.0f, FVector2D(0.5f, 0.0f), true);

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkName"), StrT,  { TEXT("") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkID"),   IntT,  { TEXT("0") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bIsFocused"),    BoolT, { TEXT("false") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, { { TEXT("TxtAlcohol"), 78, 5 } }, kDigitFontPath);
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetBadgeFocus"), Diag, {
            FK2ParamSpec::In(TEXT("bFocused"), BoolT),
        });
        F.If(F.Param(TEXT("bFocused")) != F.Var(TEXT("bIsFocused")), [&] {
            F.Set(TEXT("bIsFocused"), F.Param(TEXT("bFocused")));
            FK2Val Sc = SelectFloat(F, F.Param(TEXT("bFocused")), F.Float(1.18f), F.Float(1.0f));
            F.CallOn(F.Var(TEXT("TxtAlcohol")), UWidget::StaticClass(), TEXT("SetRenderScale"), {
                FK2Arg::Named(TEXT("Scale"), MakeVector2D(F, Sc, Sc)),
            });
            FK2Val Col = SelectColor(F, F.Param(TEXT("bFocused")),
                MakeLinearColor(F, 1.0f, 0.30f, 0.58f, 1.0f),
                MakeLinearColor(F, 1.0f, 0.94f, 0.45f, 1.0f));
            SetTextColor(F, TEXT("TxtAlcohol"), Col);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshGlassBadge"), Diag, {
            FK2ParamSpec::In(TEXT("bVisible"), BoolT),
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::In(TEXT("RuleAlcoholMult"), IntT),
        });
        F.IfElse(F.Param(TEXT("bVisible")), [&] {
            SetWidgetVisibility(F, TEXT("ImgDrink"),   ESlateVisibility::HitTestInvisible);
            SetWidgetVisibility(F, TEXT("TxtAlcohol"), ESlateVisibility::HitTestInvisible);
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
            SetWidgetVisibility(F, TEXT("ImgDrink"),   ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("TxtAlcohol"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

} // namespace DGRK2
