#include "DGRK2PlayerHUD.h"
#include "DGRK2PlayerHUDInternal.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CommunicationComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "FSDGameUserSettings.h"
#include "PlayerCharacter.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "WindowWidget.h"

namespace DGRK2 {
namespace {

UTextBlock* MakeHUDText(UWidgetTree* Tree, FName Name, const TCHAR* Default, int32 FontSize, UFont* NativeFont) {
    UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    TB->bIsVariable = true;
    TB->SetText(FText::FromString(Default));
    FSlateFontInfo FI = TB->Font;
    if (NativeFont) FI.FontObject = NativeFont;
    FI.Size = FontSize;
    TB->SetFont(FI);
    TB->SetColorAndOpacity(FSlateColor(FLinearColor::White));
    return TB;
}

void ApplyStandardBtnStyle(UButton* Btn, UTexture2D* BtnNorm, UTexture2D* BtnHov, UTexture2D* BtnPrs) {
    Btn->SetBackgroundColor(FLinearColor::White);
    FButtonStyle Style = Btn->WidgetStyle;
    if (BtnNorm && BtnHov && BtnPrs) {
        auto SetBrush = [](FSlateBrush& B, UTexture2D* Tex, const FLinearColor& Tint) {
            B.SetResourceObject(Tex);
            B.DrawAs = ESlateBrushDrawType::Image;
            B.TintColor = FSlateColor(Tint);
        };
        SetBrush(Style.Normal,   BtnNorm, FLinearColor::White);
        SetBrush(Style.Hovered,  BtnHov,  FLinearColor::White);
        SetBrush(Style.Pressed,  BtnPrs,  FLinearColor::White);
        SetBrush(Style.Disabled, BtnNorm, FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
    } else {
        Style.Normal.TintColor   = FSlateColor(FLinearColor(0.137f, 0.122f, 0.125f, 0.98f));
        Style.Hovered.TintColor  = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
        Style.Pressed.TintColor  = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
        Style.Disabled.TintColor = FSlateColor(FLinearColor(0.085f, 0.075f, 0.085f, 0.85f));
    }
    Style.NormalPadding  = FMargin(14.0f, 7.0f);
    Style.PressedPadding = FMargin(14.0f, 8.0f, 14.0f, 6.0f);
    Btn->SetStyle(Style);
}

void ApplyInvisibleBtnStyle(UButton* Btn) {
    Btn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
    FButtonStyle InvsStyle;
    FSlateBrush EmptyBrush;
    EmptyBrush.DrawAs = ESlateBrushDrawType::Image;
    EmptyBrush.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
    InvsStyle.Normal   = EmptyBrush;
    InvsStyle.Hovered  = EmptyBrush;
    InvsStyle.Pressed  = EmptyBrush;
    InvsStyle.Disabled = EmptyBrush;
    InvsStyle.NormalPadding  = FMargin(0.0f);
    InvsStyle.PressedPadding = FMargin(0.0f);
    Btn->SetStyle(InvsStyle);
}

} // namespace

UWidgetBlueprint* BuildPlayerHUDSkeleton(
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_PlayerHUD"),
        UWindowWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create W_DGR_PlayerHUD");
        return nullptr;
    }

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
    UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
    UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
    UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"));

    auto Txt = [&](FName Name, const TCHAR* Def, int32 Sz = 15) { return MakeHUDText(T, Name, Def, Sz, NativeFont); };
    auto BtnLbl = [&](FName BtnName, FName TxtName, const TCHAR* Label, int32 Sz = 15) -> UButton* {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
        Btn->bIsVariable = true;
        ApplyStandardBtnStyle(Btn, BtnNorm, BtnHov, BtnPrs);
        Btn->AddChild(Txt(TxtName, Label, Sz));
        return Btn;
    };

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    T->RootWidget = Root;

    // Full-screen transparent world-pick catcher (behind UI panels)
    {
        UButton* PickBtn = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnWorldPickCatcher"));
        ApplyInvisibleBtnStyle(PickBtn);
        PickBtn->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PickBtn)) {
            S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            S->SetOffsets(FMargin(0.0f));
        }
    }

    auto PlaceBorder = [&](FName Name, const FAnchors& Anch, const FMargin& Off, const FVector2D& Align, const FLinearColor& Col) -> UBorder* {
        UBorder* B = T->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        if (DlgBoxTex) {
            B->SetBrushFromTexture(DlgBoxTex);
            B->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, Col.A));
        } else {
            B->SetBrushColor(Col);
        }
        B->SetPadding(FMargin(14.0f, 10.0f));
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(B)) {
            S->SetAnchors(Anch); S->SetOffsets(Off); S->SetAlignment(Align); S->SetAutoSize(true);
        }
        return B;
    };

    // Contextual CoinFlip stop button (Phase 4)
    UBorder* BoxCoin = PlaceBorder(TEXT("BoxCoinFlip"),
        FAnchors(0.5f, 0.80f, 0.5f, 0.80f), FMargin(0.0f), FVector2D(0.5f, 1.0f), FLinearColor(0.085f, 0.072f, 0.082f, 0.94f));
    BoxCoin->SetVisibility(ESlateVisibility::Collapsed);
    BoxCoin->AddChild(BtnLbl(TEXT("BtnStopCoin"), TEXT("TxtStopCoin"), TEXT("STOP [Space]"), 18));

    // Contextual SuggestRule overlay (Phase 10)
    UBorder* BoxRule = PlaceBorder(TEXT("BoxSuggestRule"),
        FAnchors(0.5f, 0.52f, 0.5f, 0.52f), FMargin(0.0f), FVector2D(0.5f, 1.0f), FLinearColor(0.085f, 0.072f, 0.082f, 0.96f));
    BoxRule->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* RuleV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RuleBox"));
    USizeBox* RuleWidth = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RuleWidth"));
    RuleWidth->SetWidthOverride(560.0f);
    RuleWidth->SetContent(RuleV);
    BoxRule->AddChild(RuleWidth);
    UTextBlock* TxtSug = Txt(TEXT("TxtSuggestedRule"), TEXT(""), 18);
    TxtSug->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.84f, 0.42f, 1.0f)));
    TxtSug->SetJustification(ETextJustify::Center);
    RuleV->AddChildToVerticalBox(TxtSug);
    UTextBlock* TxtSugDesc = Txt(TEXT("TxtSuggestedRuleDesc"), TEXT(""), 14);
    TxtSugDesc->SetAutoWrapText(true);
    TxtSugDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* DS = RuleV->AddChildToVerticalBox(TxtSugDesc)) { DS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f)); }
    UHorizontalBox* RuleBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRuleBtns"));
    RuleBtns->SetVisibility(ESlateVisibility::Collapsed);
    if (UHorizontalBoxSlot* S1 = RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnAcceptRule"), TEXT("TxtAcceptRule"), TEXT("Accept"), 15))) S1->SetPadding(FMargin(6.0f, 0.0f));
    if (UHorizontalBoxSlot* S2 = RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnRerollRule"), TEXT("TxtRerollRule"), TEXT("Change"), 15))) S2->SetPadding(FMargin(6.0f, 0.0f));
    if (UVerticalBoxSlot* RS = RuleV->AddChildToVerticalBox(RuleBtns)) RS->SetHorizontalAlignment(HAlign_Center);

    // Card Tooltip pill (Phase 3 hover/selection)
    UBorder* CardTipB = PlaceBorder(TEXT("CardTooltipBox"),
        FAnchors(1.0f, 0.55f, 1.0f, 0.55f), FMargin(-28.0f, 0.0f, 0.0f, 0.0f), FVector2D(1.0f, 0.5f), FLinearColor(0.075f, 0.065f, 0.075f, 0.94f));
    CardTipB->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* TipV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CardTipVBox"));
    USizeBox* TipWidth = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardTipWidth"));
    TipWidth->SetWidthOverride(340.0f);
    TipWidth->SetContent(TipV);
    CardTipB->AddChild(TipWidth);
    UTextBlock* TipTitle = Txt(TEXT("TxtCardTooltipTitle"), TEXT(""), 16);
    TipTitle->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.36f, 1.0f)));
    TipTitle->SetJustification(ETextJustify::Center);
    TipV->AddChildToVerticalBox(TipTitle);
    UTextBlock* TipDesc = Txt(TEXT("TxtCardTooltipDesc"), TEXT(""), 13);
    TipDesc->SetAutoWrapText(true);
    TipDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* TDS = TipV->AddChildToVerticalBox(TipDesc)) TDS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));

    // Minimalist BottomPanel (top-left anchor): phase hint + action buttons
    UBorder* BotB = PlaceBorder(TEXT("BottomPanel"),
        FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FMargin(20.0f, 20.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f), FLinearColor(0.075f, 0.065f, 0.075f, 0.90f));
    UVerticalBox* BotV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BotBox"));
    BotB->AddChild(BotV);

    UTextBlock* HintTB = Txt(TEXT("TxtPhaseHint"), TEXT(""), 15);
    HintTB->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.90f, 0.80f, 1.0f)));
    HintTB->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* HS = BotV->AddChildToVerticalBox(HintTB)) {
        HS->SetHorizontalAlignment(HAlign_Center);
        HS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }

    UHorizontalBox* RowA = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowActions"));
    if (UVerticalBoxSlot* AS = BotV->AddChildToVerticalBox(RowA)) AS->SetHorizontalAlignment(HAlign_Center);
    auto AddActionBtn = [&](UButton* B) {
        if (UHorizontalBoxSlot* HS = RowA->AddChildToHorizontalBox(B)) HS->SetPadding(FMargin(6.0f, 0.0f));
    };
    AddActionBtn(BtnLbl(TEXT("BtnPlayBoard"), TEXT("TxtPlayBoard"), TEXT("Play")));
    {
        UButton* RrBtn = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnRerollBoard"));
        RrBtn->bIsVariable = true;
        ApplyStandardBtnStyle(RrBtn, BtnNorm, BtnHov, BtnPrs);
        UHorizontalBox* RrRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRerollBtn"));
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(Txt(TEXT("TxtRerollBoard"), TEXT("Замена"), 15))) {
            S->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f)); S->SetVerticalAlignment(VAlign_Center);
        }
        USizeBox* RrCoinSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxRerollCoinIcon"));
        RrCoinSB->SetWidthOverride(22.0f); RrCoinSB->SetHeightOverride(22.0f); RrCoinSB->Clipping = EWidgetClipping::ClipToBounds;
        UImage* RrCoinImg = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgRerollCoinIcon"));
        RrCoinImg->SetBrushSize(FVector2D(22.0f, 22.0f));
        RrCoinImg->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        RrCoinImg->RenderTransform.Scale = FVector2D(1.90f, 1.90f);
        if (UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"))) {
            RrCoinImg->SetBrushFromTexture(CoinTex, false);
        }
        RrCoinSB->SetContent(RrCoinImg);
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(RrCoinSB)) {
            S->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 0.0f)); S->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* RrCost = Txt(TEXT("TxtRerollCost"), TEXT("10"), 15);
        RrCost->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.86f, 0.24f, 1.0f)));
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(RrCost)) S->SetVerticalAlignment(VAlign_Center);
        RrBtn->AddChild(RrRow);
        AddActionBtn(RrBtn);
    }
    AddActionBtn(BtnLbl(TEXT("BtnProceedGlass"), TEXT("TxtProceedGlass"), TEXT("Pick a Shot")));
    {
        UButton* DiscBtn = BtnLbl(TEXT("BtnConfirmDiscard"), TEXT("TxtConfirmDiscard"), TEXT("Сбросить"));
        DiscBtn->SetBackgroundColor(FLinearColor(1.0f, 0.35f, 0.42f, 1.0f));
        DiscBtn->SetVisibility(ESlateVisibility::Collapsed);
        AddActionBtn(DiscBtn);
    }
    AddActionBtn(BtnLbl(TEXT("BtnStandUp"),  TEXT("TxtStandUp"),  TEXT("Stand Up [ESC]")));
    AddActionBtn(BtnLbl(TEXT("BtnStopGame"), TEXT("TxtStopGame"), TEXT("Stop Game")));

    // Stop Game Confirmation Modal
    UBorder* BoxConfirm = PlaceBorder(TEXT("BoxConfirmStop"),
        FAnchors(0.5f, 0.45f, 0.5f, 0.45f), FMargin(0.0f), FVector2D(0.5f, 0.5f), FLinearColor(0.085f, 0.072f, 0.082f, 0.96f));
    BoxConfirm->SetPadding(FMargin(26.0f, 20.0f));
    BoxConfirm->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* ConfirmV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ConfirmStopVBox"));
    BoxConfirm->AddChild(ConfirmV);
    UTextBlock* TxtConfirm = Txt(TEXT("TxtConfirmStop"), TEXT("Точно завершить игру?"), 24);
    TxtConfirm->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.92f, 0.88f, 1.0f)));
    TxtConfirm->SetJustification(ETextJustify::Center);
    TxtConfirm->SetAutoWrapText(true);
    if (FFloatProperty* WrapProp = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"))) {
        WrapProp->SetPropertyValue_InContainer(TxtConfirm, 520.0f);
    }
    if (UVerticalBoxSlot* CS = ConfirmV->AddChildToVerticalBox(TxtConfirm)) CS->SetHorizontalAlignment(HAlign_Center);
    UHorizontalBox* ConfirmBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowConfirmStopBtns"));
    ConfirmBtns->SetVisibility(ESlateVisibility::Collapsed);
    if (UVerticalBoxSlot* CBS = ConfirmV->AddChildToVerticalBox(ConfirmBtns)) {
        CBS->SetHorizontalAlignment(HAlign_Center); CBS->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
    }
    UButton* BtnYes = BtnLbl(TEXT("BtnConfirmStopYes"), TEXT("TxtConfirmStopYes"), TEXT("Да"), 16);
    BtnYes->SetBackgroundColor(FLinearColor(0.72f, 0.14f, 0.22f, 1.0f));
    if (UHorizontalBoxSlot* YS = ConfirmBtns->AddChildToHorizontalBox(BtnYes)) YS->SetPadding(FMargin(10.0f, 0.0f));
    UButton* BtnNo = BtnLbl(TEXT("BtnConfirmStopNo"), TEXT("TxtConfirmStopNo"), TEXT("Нет"), 16);
    if (UHorizontalBoxSlot* NS = ConfirmBtns->AddChildToHorizontalBox(BtnNo)) NS->SetPadding(FMargin(10.0f, 0.0f));

    // DGR Hand Choice Overlays (Left & Right Obi banners)
    auto MakeHandChoice = [&](bool bIsLeft) {
        UOverlay* Box = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), bIsLeft ? TEXT("BoxHandChoiceLeft") : TEXT("BoxHandChoiceRight"));
        Box->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box)) {
            S->SetAnchors(bIsLeft ? FAnchors(0.0f, 1.0f, 0.0f, 1.0f) : FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
            S->SetAlignment(bIsLeft ? FVector2D(0.0f, 1.0f) : FVector2D(1.0f, 1.0f));
            S->SetOffsets(bIsLeft ? FMargin(130.0f, -16.0f, 504.0f, 180.0f) : FMargin(-130.0f, -16.0f, 504.0f, 180.0f));
            S->SetAutoSize(false);
        }
        UOverlay* Vis = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), bIsLeft ? TEXT("VisualHandLeft") : TEXT("VisualHandRight"));
        Vis->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* VS = Box->AddChildToOverlay(Vis)) { VS->SetHorizontalAlignment(HAlign_Fill); VS->SetVerticalAlignment(VAlign_Fill); }

        UImage* ImgObi = T->ConstructWidget<UImage>(UImage::StaticClass(), bIsLeft ? TEXT("ImgObiLeft") : TEXT("ImgObiRight"));
        ImgObi->SetBrushSize(FVector2D(496.0f, 113.0f));
        ImgObi->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* OS = Vis->AddChildToOverlay(ImgObi)) { OS->SetHorizontalAlignment(HAlign_Center); OS->SetVerticalAlignment(VAlign_Center); }

        UVerticalBox* Cnt = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), bIsLeft ? TEXT("BoxHandLeftContent") : TEXT("BoxHandRightContent"));
        Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        Cnt->RenderTransform.Angle = bIsLeft ? 4.0f : -4.0f;
        if (UOverlaySlot* CS = Vis->AddChildToOverlay(Cnt)) { CS->SetHorizontalAlignment(HAlign_Center); CS->SetVerticalAlignment(VAlign_Center); }

        UTextBlock* HandTxt = Txt(bIsLeft ? TEXT("TxtHandLeft") : TEXT("TxtHandRight"), TEXT(""), 27);
        HandTxt->SetJustification(ETextJustify::Center);
        HandTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(HandTxt)) TS->SetHorizontalAlignment(HAlign_Center);

        UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), bIsLeft ? TEXT("BoxCoinLeft") : TEXT("BoxCoinRight"));
        CoinRow->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) { CRS->SetHorizontalAlignment(HAlign_Center); CRS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f)); }

        UImage* CoinImg = T->ConstructWidget<UImage>(UImage::StaticClass(), bIsLeft ? TEXT("ImgCoinLeft") : TEXT("ImgCoinRight"));
        CoinImg->SetBrushSize(FVector2D(38.0f, 38.0f));
        if (UHorizontalBoxSlot* CIS = CoinRow->AddChildToHorizontalBox(CoinImg)) CIS->SetVerticalAlignment(VAlign_Center);

        UTextBlock* CoinTxt = Txt(bIsLeft ? TEXT("TxtCoinLeft") : TEXT("TxtCoinRight"), TEXT("10"), 28);
        CoinTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.0f, 0.102241f, 1.0f)));
        if (UHorizontalBoxSlot* CTS = CoinRow->AddChildToHorizontalBox(CoinTxt)) { CTS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f)); CTS->SetVerticalAlignment(VAlign_Center); }

        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), bIsLeft ? TEXT("BtnHandLeft") : TEXT("BtnHandRight"));
        ApplyInvisibleBtnStyle(Btn);
        Btn->IsFocusable = false;
        if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) { BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill); }
    };
    MakeHandChoice(true);
    MakeHandChoice(false);

    // Round-only native subtitles (Femme top-center, Dwarf bottom-center)
    (void)HUDSubtitlesStub;
    if (UISubtitleStub && UISubtitleStub->GeneratedClass) {
        if (UUserWidget* FemmeSub = T->ConstructWidget<UUserWidget>(TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("FemmeNativeSubtitle"))) {
            FemmeSub->SetVisibility(ESlateVisibility::Collapsed);
            if (UCanvasPanelSlot* S = Root->AddChildToCanvas(FemmeSub)) {
                S->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f)); S->SetOffsets(FMargin(0.0f, 36.0f, 0.0f, 0.0f));
                S->SetAlignment(FVector2D(0.5f, 0.0f)); S->SetAutoSize(true);
            }
        }
        if (UUserWidget* DwarfSub = T->ConstructWidget<UUserWidget>(TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("DwarfNativeSubtitle"))) {
            DwarfSub->SetVisibility(ESlateVisibility::Collapsed);
            if (UCanvasPanelSlot* S = Root->AddChildToCanvas(DwarfSub)) {
                S->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f)); S->SetOffsets(FMargin(0.0f, -140.0f, 0.0f, 0.0f));
                S->SetAlignment(FVector2D(0.5f, 1.0f)); S->SetAutoSize(true);
            }
        }
    }

    TArray<UWidget*> AllWidgets;
    T->GetAllWidgets(AllWidgets);
    for (UWidget* W : AllWidgets) {
        if (!W) continue;
        W->bIsVariable = true;
        if (UButton* B = Cast<UButton>(W)) B->IsFocusable = false;
    }

    // Member variables
    FK2Diag Diag;
    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT("")) {
        FK2VarSpec Sp; Sp.DefaultValue = Def;
        FK2Emitter::AddVariable(WBP, N, Ty, Sp, Diag);
    };
    const FEdGraphPinType ActT = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    const FEdGraphPinType NmT  = FK2Emitter::PinName();

    AddV(TEXT("OwningBridge"), ActT);
    AddV(TEXT("CachedBarCounter"), ActT);
    AddV(TEXT("CachedShotGlass"), ActT);
    AddV(TEXT("bLastHandHasCards"), BoolT, TEXT("false"));
    AddV(TEXT("bDwarfSubBound"), BoolT, TEXT("false"));
    AddV(TEXT("BoundCommComp"), FK2Emitter::PinObject(UCommunicationComponent::StaticClass()));
    AddV(TEXT("bHandChoicePending"), BoolT, TEXT("false"));
    AddV(TEXT("bNoGestureLock"), BoolT, TEXT("false"));
    AddV(TEXT("PendingHandChoiceMode"), IntT, TEXT("0"));
    AddV(TEXT("SelectedCardIdx"), IntT, TEXT("-1"));
    AddV(TEXT("PendingTwoHandsGlass0"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHoveredGlassIdx"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHoveredCardIdx"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHandLen"), IntT, TEXT("0"));
    AddV(TEXT("bGlassPickActive"), BoolT, TEXT("false"));
    AddV(TEXT("bCardPickActive"), BoolT, TEXT("false"));
    AddV(TEXT("bDiscardMode"), BoolT, TEXT("false"));
    AddV(TEXT("DiscardRequiredCount"), IntT, TEXT("0"));
    AddV(TEXT("SelectedDiscardIndices"), FK2Emitter::PinArray(IntT));
    AddV(TEXT("DiscardMarkedMask"), IntT, TEXT("0"));
    AddV(TEXT("CachedHandLimitExceededText"), StrT, TEXT("Превышен лимит руки"));
    AddV(TEXT("bEscStandUpPending"), BoolT, TEXT("false"));
    AddV(TEXT("bConfirmStopOpen"), BoolT, TEXT("false"));
    AddV(TEXT("TickBestIdx"), IntT, TEXT("-1"));
    AddV(TEXT("TickBestDist"), FltT, TEXT("999.0"));
    AddV(TEXT("CachedBattlePhase"), IntT, TEXT("0"));
    AddV(TEXT("bLastVisible"), BoolT, TEXT("false"));
    AddV(TEXT("RefreshCount"), IntT, TEXT("0"));

    AddV(TEXT("ActiveChoiceMode"), IntT, TEXT("0"));
    AddV(TEXT("LastSentChoiceGesture"), NmT, TEXT("None"));
    AddV(TEXT("bHandLeftHovered"), BoolT, TEXT("false"));
    AddV(TEXT("bHandRightHovered"), BoolT, TEXT("false"));
    AddV(TEXT("HandLeftHoverAlpha"), FltT, TEXT("0.0"));
    AddV(TEXT("HandRightHoverAlpha"), FltT, TEXT("0.0"));
    AddV(TEXT("bHandLeftEnabled"), BoolT, TEXT("true"));
    AddV(TEXT("bHandRightEnabled"), BoolT, TEXT("true"));
    AddV(TEXT("bHandLeftUseCoin"), BoolT, TEXT("false"));
    AddV(TEXT("bHandRightUseCoin"), BoolT, TEXT("false"));
    AddV(TEXT("bHandChoiceIsNoLoop"), BoolT, TEXT("false"));
    AddV(TEXT("bHandChoiceMuteLeftSE"), BoolT, TEXT("false"));
    AddV(TEXT("CachedPlayBoardLabel"), StrT, TEXT("Играть"));
    AddV(TEXT("CachedRerollBoardLabel"), StrT, TEXT("Замена"));
    AddV(TEXT("CachedAcceptRuleLabel"), StrT, TEXT("Принять"));
    AddV(TEXT("CachedRerollRuleLabel"), StrT, TEXT("Заменить"));
    AddV(TEXT("CachedPickShotLabel"), StrT, TEXT("Сыграть"));
    AddV(TEXT("CachedDiscardLabel"), StrT, TEXT("Сбросить"));
    AddV(TEXT("CachedConfirmYesLabel"), StrT, TEXT("Да"));
    AddV(TEXT("CachedConfirmNoLabel"), StrT, TEXT("Нет"));
    AddV(TEXT("CachedDrawRestartLabel"), StrT, TEXT("Начать заново"));
    AddV(TEXT("CachedDrawContinueLaterLabel"), StrT, TEXT("Продолжить позже"));
    AddV(TEXT("CachedRerollCost"), IntT, TEXT("10"));
    AddV(TEXT("CachedRuleChangeCost"), IntT, TEXT("10"));
    AddV(TEXT("bCachedCanAffordBoardRR"), BoolT, TEXT("true"));
    AddV(TEXT("bCachedCanAffordRuleRR"), BoolT, TEXT("true"));
    AddV(TEXT("bCachedCanConfirmDiscard"), BoolT, TEXT("false"));

    // Forward-declare function signatures (zero call-order warnings across split files)
    auto StubFn = [&](FName N, const TArray<FK2ParamSpec>& Params = {}) {
        FK2Builder F = FK2Builder::BeginFunction(WBP, N, Diag, Params);
        F.End();
    };
    StubFn(TEXT("RefreshFromBattleState"), {
        FK2ParamSpec::In(TEXT("InBridge"), ActT),
        FK2ParamSpec::In(TEXT("InGM"), ActT),
        FK2ParamSpec::In(TEXT("InCore"), ActT),
    });
    StubFn(TEXT("UpdateCardTooltip"));
    StubFn(TEXT("HandleGlassClicked"), { FK2ParamSpec::In(TEXT("GlassIdx"), IntT) });
    StubFn(TEXT("RaycastWorldTargets"), {
        FK2ParamSpec::Out(TEXT("OutGlassIdx"), IntT),
        FK2ParamSpec::Out(TEXT("OutCardIdx"), IntT),
    });
    StubFn(TEXT("HandleConfirmStopNoClicked"));
    StubFn(TEXT("SendChoiceHandState"), { FK2ParamSpec::In(TEXT("GestureId"), NmT) });
    StubFn(TEXT("UpdateHandVisualState"), { FK2ParamSpec::In(TEXT("bIsLeft"), BoolT) });
    StubFn(TEXT("SyncChoiceModeUI"));
    StubFn(TEXT("EnsureDwarfSubtitleBound"));
    StubFn(TEXT("SyncShotGlassCardHighlights"));

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    if (UUserWidget* CDO = Cast<UUserWidget>(WBP->GeneratedClass->GetDefaultObject())) {
        CDO->bIsFocusable = true;
        if (FBoolProperty* PClose = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bHandleCloseCommand")))
            PClose->SetPropertyValue_InContainer(CDO, true);
        if (FBoolProperty* PDown = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bResolutionDownscaleWhenOpen")))
            PDown->SetPropertyValue_InContainer(CDO, false);
    }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

bool FinalizePlayerHUD(
    UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
    UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
    UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!WBP || !BridgeBP || !GMBP || !CoreBP || !CoinBP || !BarCounterBP || !ShotGlassBP || !LocBP ||
        !UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerHUD");
        return false;
    }

    FHUDClasses C;
    C.Bridge  = BridgeBP->GeneratedClass;
    C.GM      = GMBP->GeneratedClass;
    C.Core    = CoreBP->GeneratedClass;
    C.Coin    = CoinBP->GeneratedClass;
    C.Counter = BarCounterBP->GeneratedClass;
    C.Shot    = ShotGlassBP->GeneratedClass;
    C.Loc     = LocBP->GeneratedClass;
    C.UISub   = UISubtitleStub->GeneratedClass;

    FK2Diag Diag;

    // 0a. SyncShotGlassCardHighlights()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SyncShotGlassCardHighlights"), Diag);
        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
            F.Set(TEXT("CachedShotGlass"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.Shot)),
            }));
        });
        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                FK2Val CanAff = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
                F.CallOn(SG, C.Shot, TEXT("SetCardDiscardMask"), {
                    FK2Arg::Named(TEXT("Mask"), F.Var(TEXT("DiscardMarkedMask"))),
                });
                F.CallOn(SG, C.Shot, TEXT("UpdateCardFanHighlights"), {
                    FK2Arg::Named(TEXT("CanUse"), F.ExtGet(Br, C.Bridge, TEXT("RepHandCanUse"))),
                    FK2Arg::Named(TEXT("Sealed"), F.ExtGet(Br, C.Bridge, TEXT("RepHandSealed"))),
                    FK2Arg::Named(TEXT("bCanAffordCost"), CanAff),
                    FK2Arg::Named(TEXT("HoveredIdx"), F.Var(TEXT("LocalHoveredCardIdx"))),
                    FK2Arg::Named(TEXT("SelectedIdx"), F.Var(TEXT("SelectedCardIdx"))),
                });
            });
        });
        F.End();
    }

    // 0b. HandleLocalDwarfShout + EnsureDwarfSubtitleBound
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleLocalDwarfShout"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("InText"), FK2Emitter::PinText()),
            FK2ParamSpec::In(TEXT("InDuration"), FK2Emitter::PinFloat()),
        });
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            FK2Val Settings = Ev.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
            Ev.If(Settings.IsValidObj(), [&] {
                FK2Val ShowSub = Ev.CallOn(Settings, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"));
                Ev.IfAnd({
                    [&] { return ShowSub; },
                    [&] { return Ev.Var(TEXT("DwarfNativeSubtitle")).IsValidObj(); },
                }, [&] {
                    Ev.CallOn(Ev.Var(TEXT("DwarfNativeSubtitle")), C.UISub, TEXT("ShoutStart"), {
                        FK2Arg::Named(TEXT("InSender"), Ev.Param(TEXT("InSender"))),
                        FK2Arg::Named(TEXT("InText"), Ev.Param(TEXT("InText"))),
                        FK2Arg::Named(TEXT("InDuration"), Ev.Param(TEXT("InDuration"))),
                    });
                });
            });
        });
        Ev.End();

        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnsureDwarfSubtitleBound"), Diag);
        F.If(!F.Var(TEXT("bDwarfSubBound")), [&] {
            FK2Val Pawn = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), { F.Int(0) });
            F.TryCast(Pawn, APlayerCharacter::StaticClass(), [&](const FK2Val& Char) {
                FK2Val Comm = F.CallOn(Char, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"));
                F.If(Comm.IsValidObj(), [&] {
                    F.BindDelegate(Comm, UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleLocalDwarfShout"));
                    F.BindDelegate(Comm, UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleLocalDwarfShout"));
                    F.Set(TEXT("BoundCommComp"), Comm);
                    F.Set(TEXT("bDwarfSubBound"), F.Bool(true));
                });
            });
        });
        F.End();
    }

    // 1. RefreshFromBattleState(InBridge, InGM, InCore)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshFromBattleState"), Diag, {
            FK2ParamSpec::In(TEXT("InBridge"), FK2Emitter::PinObject(AActor::StaticClass())),
            FK2ParamSpec::In(TEXT("InGM"),     FK2Emitter::PinObject(AActor::StaticClass())),
            FK2ParamSpec::In(TEXT("InCore"),   FK2Emitter::PinObject(AActor::StaticClass())),
        });
        F.DeclareLocal(TEXT("L_Phase"),     FK2Emitter::PinInt());
        F.DeclareLocal(TEXT("L_Overflow"),  FK2Emitter::PinInt());
        F.DeclareLocal(TEXT("L_InDiscard"), FK2Emitter::PinBool());
        F.DeclareLocal(TEXT("L_ShouldVis"), FK2Emitter::PinBool());

        F.TryCast(F.Param(TEXT("InBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.TryCast(F.Param(TEXT("InGM")), C.GM, [&](const FK2Val& GM) {
                F.TryCast(F.Param(TEXT("InCore")), C.Core, [&](const FK2Val& Cr) {
                    F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + F.Int(1));
                    FK2Val RoundAct = F.ExtGet(GM, C.GM, TEXT("bRoundActive"));
                    FK2Val ShouldVis = F.BoolAnd(F.ExtGet(Br, C.Bridge, TEXT("RepIsSeatedAtCounter")), RoundAct);
                    F.Set(TEXT("L_ShouldVis"), ShouldVis);
                    F.Set(TEXT("bLastVisible"), F.Var(TEXT("L_ShouldVis")));

                    F.IfElse(F.Var(TEXT("L_ShouldVis")), [&] {
                        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
                        });
                        F.SelfCall(TEXT("EnsureDwarfSubtitleBound"));

                        F.Set(TEXT("L_Phase"), F.ExtGet(Cr, C.Core, TEXT("BattlePhase")));
                        F.If(F.Var(TEXT("L_Phase")) != F.Var(TEXT("CachedBattlePhase")), [&] {
                            F.Set(TEXT("SelectedCardIdx"), F.Int(-1));
                            F.Set(TEXT("PendingTwoHandsGlass0"), F.Int(-1));
                        });
                        F.Set(TEXT("CachedBattlePhase"), F.Var(TEXT("L_Phase")));

                        // Fetch localized strings once
                        FK2Val SPlay, SRr, SPick, SDiscBtn, SHLE, SStand, SStop, SConfTitle, SConfYes, SConfNo;
                        FK2Val SStopCoin, SAccRule, SRrRule, SDrawRest, SDrawLater;
                        FK2Val SH1, SH4, SH5, SH5_2H, SH10, SH13;
                        F.Call(C.Loc, TEXT("GetBarMenuStrings"), {
                            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                            FK2Arg::Out(SPlay,      TEXT("PlayBoardLabel")),
                            FK2Arg::Out(SRr,        TEXT("RerollBoardLabel")),
                            FK2Arg::Out(SPick,      TEXT("PickShotLabel")),
                            FK2Arg::Out(SDiscBtn,   TEXT("DiscardBtn")),
                            FK2Arg::Out(SHLE,       TEXT("HandLimitExceeded")),
                            FK2Arg::Out(SStand,     TEXT("StandUpLabel")),
                            FK2Arg::Out(SStop,      TEXT("StopGameLabel")),
                            FK2Arg::Out(SConfTitle, TEXT("ConfirmStopTitle")),
                            FK2Arg::Out(SConfYes,   TEXT("ConfirmYesLabel")),
                            FK2Arg::Out(SConfNo,    TEXT("ConfirmNoLabel")),
                            FK2Arg::Out(SStopCoin,  TEXT("StopCoinLabel")),
                            FK2Arg::Out(SAccRule,   TEXT("AcceptRuleLabel")),
                            FK2Arg::Out(SRrRule,    TEXT("RerollRuleLabel")),
                            FK2Arg::Out(SDrawRest,  TEXT("DrawRestartLabel")),
                            FK2Arg::Out(SDrawLater, TEXT("DrawContinueLaterLabel")),
                            FK2Arg::Out(SH1,        TEXT("HintPhase1")),
                            FK2Arg::Out(SH4,        TEXT("HintPhase4")),
                            FK2Arg::Out(SH5,        TEXT("HintPhase5")),
                            FK2Arg::Out(SH5_2H,     TEXT("HintPhase5TwoHands")),
                            FK2Arg::Out(SH10,       TEXT("HintPhase10")),
                            FK2Arg::Out(SH13,       TEXT("HintPhase13")),
                        });

                        HUDSetTB(F, TEXT("TxtPlayBoard"), SPlay);
                        HUDSetTB(F, TEXT("TxtRerollBoard"), SRr);
                        HUDSetTB(F, TEXT("TxtRerollCost"), HUDI2S(F, F.ExtGet(Br, C.Bridge, TEXT("RepRerollCost"))));
                        HUDSetTB(F, TEXT("TxtProceedGlass"), SPick);
                        HUDSetTB(F, TEXT("TxtConfirmDiscard"), SDiscBtn);
                        F.Set(TEXT("CachedHandLimitExceededText"), SHLE);
                        HUDSetTB(F, TEXT("TxtStandUp"), SStand);
                        HUDSetTB(F, TEXT("TxtStopGame"), SStop);
                        HUDSetTB(F, TEXT("TxtConfirmStop"), SConfTitle);
                        HUDSetTB(F, TEXT("TxtConfirmStopYes"), SConfYes);
                        HUDSetTB(F, TEXT("TxtConfirmStopNo"), SConfNo);
                        HUDSetTB(F, TEXT("TxtStopCoin"), SStopCoin);
                        HUDSetTB(F, TEXT("TxtAcceptRule"), SAccRule);
                        HUDSetTB(F, TEXT("TxtRerollRule"), SRrRule + F.Str(TEXT(" (")) + HUDI2S(F, F.ExtGet(Br, C.Bridge, TEXT("RepSuggestedChangeCost"))) + F.Str(TEXT(")")));

                        // Hand length & discard overflow
                        FK2Val HC = F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"));
                        FK2Val HR = F.ExtGet(Br, C.Bridge, TEXT("RepHandCardRanks"));
                        FK2Val HU = F.ExtGet(Br, C.Bridge, TEXT("RepHandCanUse"));
                        FK2Val HS = F.ExtGet(Br, C.Bridge, TEXT("RepHandSealed"));
                        FK2Val Min3 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(HU), F.ArrLen(HS) });
                        FK2Val Min2 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(HR), Min3 });
                        FK2Val HLen = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(HC), Min2 });
                        F.Set(TEXT("LocalHandLen"), HLen);

                        FK2Val SafeLim = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.ExtGet(Br, C.Bridge, TEXT("RepPlayerHandLimit")), F.Int(1) });
                        FK2Val ClampedOv = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Var(TEXT("LocalHandLen")) - SafeLim, F.Int(0) });
                        F.Set(TEXT("L_Overflow"), ClampedOv);
                        F.Set(TEXT("L_InDiscard"), F.BoolAnd(F.Var(TEXT("L_Phase")) == F.Int(3), F.Var(TEXT("L_Overflow")) > F.Int(0)));

                        F.If(F.BoolOr(!F.Var(TEXT("L_InDiscard")), F.Var(TEXT("L_Overflow")) != F.Var(TEXT("DiscardRequiredCount"))), [&] {
                            F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                            F.Set(TEXT("DiscardMarkedMask"), F.Int(0));
                        });
                        F.Set(TEXT("bDiscardMode"), F.Var(TEXT("L_InDiscard")));
                        F.Set(TEXT("DiscardRequiredCount"), HUDSelInt(F, F.Var(TEXT("L_InDiscard")), F.Var(TEXT("L_Overflow")), F.Int(0)));
                        F.If(F.Var(TEXT("L_InDiscard")), [&] { F.Set(TEXT("SelectedCardIdx"), F.Int(-1)); });

                        // Contextual phase hint
                        FK2Val DiscLen = F.ArrLen(F.Var(TEXT("SelectedDiscardIndices")));
                        FK2Val DiscHint = SHLE + F.Str(TEXT(" (")) + HUDI2S(F, DiscLen) + F.Str(TEXT("/")) + HUDI2S(F, F.Var(TEXT("L_Overflow"))) + F.Str(TEXT(")"));
                        FK2Val P5Hint = HUDSelStr(F, F.ExtGet(Cr, C.Core, TEXT("bTwoHandsActive")), SH5_2H, SH5);
                        FK2Val Ph = F.Var(TEXT("L_Phase"));
                        FK2Val H13 = HUDSelStr(F, Ph == F.Int(13), SH13, F.Str(TEXT("")));
                        FK2Val H10 = HUDSelStr(F, Ph == F.Int(10), SH10, H13);
                        FK2Val H5  = HUDSelStr(F, Ph == F.Int(5),  P5Hint, H10);
                        FK2Val H4  = HUDSelStr(F, Ph == F.Int(4),  SH4, H5);
                        FK2Val H3  = HUDSelStr(F, Ph == F.Int(3),  F.Str(TEXT("")), H4);
                        FK2Val H1  = HUDSelStr(F, Ph == F.Int(1),  SH1, H3);
                        HUDSetTB(F, TEXT("TxtPhaseHint"), HUDSelStr(F, F.Var(TEXT("L_InDiscard")), DiscHint, H1));

                        // Suggested Femme trick (Phase 10 overlay)
                        FK2Val SugA = F.ExtGet(Cr, C.Core, TEXT("SuggestedFamTrickA"));
                        FK2Val SugB = F.ExtGet(Cr, C.Core, TEXT("SuggestedFamTrickB"));
                        FK2Val NmA, DsA, NmB, DsB;
                        F.Call(C.Loc, TEXT("GetFamTrickDisplayInfo"), {
                            FK2Arg::Named(TEXT("TrickID"), SugA), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                            FK2Arg::Out(NmA, TEXT("Name")), FK2Arg::Out(DsA, TEXT("Desc")),
                        });
                        F.Call(C.Loc, TEXT("GetFamTrickDisplayInfo"), {
                            FK2Arg::Named(TEXT("TrickID"), SugB), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                            FK2Arg::Out(NmB, TEXT("Name")), FK2Arg::Out(DsB, TEXT("Desc")),
                        });
                        FK2Val HasA = SugA > F.Int(0);
                        FK2Val HasBoth = F.BoolAnd(HasA, SugB > F.Int(0));
                        HUDSetTB(F, TEXT("TxtSuggestedRule"),     HUDSelStr(F, HasA, HUDSelStr(F, HasBoth, NmA + F.Str(TEXT(" + ")) + NmB, NmA), F.Str(TEXT(""))));
                        HUDSetTB(F, TEXT("TxtSuggestedRuleDesc"), HUDSelStr(F, HasA, HUDSelStr(F, HasBoth, DsA + F.Str(TEXT("\n")) + DsB, DsA), F.Str(TEXT(""))));

                        // Overlay & action button visibility
                        HUDSetVisCond(F, TEXT("BoxCoinFlip"),    Ph == F.Int(4),  ESlateVisibility::Visible, ESlateVisibility::Collapsed);
                        HUDSetVisCond(F, TEXT("BoxSuggestRule"), Ph == F.Int(10), ESlateVisibility::Visible, ESlateVisibility::Collapsed);
                        HUDSetVis(F, TEXT("BtnPlayBoard"),      ESlateVisibility::Collapsed);
                        HUDSetVis(F, TEXT("BtnRerollBoard"),    ESlateVisibility::Collapsed);
                        HUDSetVis(F, TEXT("BtnProceedGlass"),   ESlateVisibility::Collapsed);
                        HUDSetVis(F, TEXT("BtnConfirmDiscard"), ESlateVisibility::Collapsed);
                        HUDSetVisCond(F, TEXT("BtnStandUp"),  F.ExtGet(Br, C.Bridge, TEXT("RepCanStandUp")), ESlateVisibility::Visible, ESlateVisibility::Collapsed);
                        HUDSetVisCond(F, TEXT("BtnStopGame"), F.BoolAnd(RoundAct, Ph != F.Int(13)), ESlateVisibility::Visible, ESlateVisibility::Collapsed);

                        // Afford / enable states & cache for SyncChoiceModeUI
                        FK2Val Coins = F.ExtGet(Br, C.Bridge, TEXT("HellCoins"));
                        FK2Val CanAffRR     = Coins >= F.ExtGet(Br, C.Bridge, TEXT("RepRerollCost"));
                        FK2Val CanAffRuleRR = Coins >= F.ExtGet(Br, C.Bridge, TEXT("RepSuggestedChangeCost"));
                        FK2Val CanConfirmD  = F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) == F.Var(TEXT("L_Overflow"));
                        HUDSetEnabled(F, TEXT("BtnRerollBoard"),    CanAffRR);
                        HUDSetEnabled(F, TEXT("BtnRerollRule"),     CanAffRuleRR);
                        HUDSetEnabled(F, TEXT("BtnConfirmDiscard"), CanConfirmD);

                        F.Set(TEXT("CachedPlayBoardLabel"),        SPlay);
                        F.Set(TEXT("CachedRerollBoardLabel"),      SRr);
                        F.Set(TEXT("CachedAcceptRuleLabel"),       SAccRule);
                        F.Set(TEXT("CachedRerollRuleLabel"),       SRrRule);
                        F.Set(TEXT("CachedPickShotLabel"),         SPick);
                        F.Set(TEXT("CachedDiscardLabel"),          SDiscBtn);
                        F.Set(TEXT("CachedConfirmYesLabel"),       SConfYes);
                        F.Set(TEXT("CachedConfirmNoLabel"),        SConfNo);
                        F.Set(TEXT("CachedDrawRestartLabel"),      SDrawRest);
                        F.Set(TEXT("CachedDrawContinueLaterLabel"),SDrawLater);
                        F.Set(TEXT("CachedRerollCost"),            F.ExtGet(Br, C.Bridge, TEXT("RepRerollCost")));
                        F.Set(TEXT("CachedRuleChangeCost"),        F.ExtGet(Br, C.Bridge, TEXT("RepSuggestedChangeCost")));
                        F.Set(TEXT("bCachedCanAffordBoardRR"),     CanAffRR);
                        F.Set(TEXT("bCachedCanAffordRuleRR"),      CanAffRuleRR);
                        F.Set(TEXT("bCachedCanConfirmDiscard"),    CanConfirmD);
                        F.SelfCall(TEXT("SyncChoiceModeUI"));

                        // 3D Glass & Card pick mode flags
                        FK2Val P3GlassOk = F.BoolAnd(F.BoolAnd(Ph == F.Int(3), F.Var(TEXT("SelectedCardIdx")) >= F.Int(0)), !F.Var(TEXT("L_InDiscard")));
                        FK2Val GlassPick = F.BoolOr(Ph == F.Int(5), P3GlassOk);
                        FK2Val CardPick  = F.BoolAnd(Ph == F.Int(3), F.Var(TEXT("LocalHandLen")) > F.Int(0));
                        F.Set(TEXT("bGlassPickActive"), GlassPick);
                        F.Set(TEXT("bCardPickActive"),  CardPick);
                        HUDSetVisCond(F, TEXT("BtnWorldPickCatcher"), F.BoolOr(F.Var(TEXT("bGlassPickActive")), F.Var(TEXT("bCardPickActive"))),
                                      ESlateVisibility::Visible, ESlateVisibility::Collapsed);

                        // Push hand data to ITM_DGR_ShotGlass_Item 3D card fan
                        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedShotGlass"), F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                                FK2Arg::Named(TEXT("ActorClass"), F.Cls(C.Shot)),
                            }));
                        });
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            FK2Val CanAffTC = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
                            F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), {
                                FK2Arg::Named(TEXT("bHidden"), F.Var(TEXT("bHandChoicePending"))),
                            });
                            F.CallOn(SG, C.Shot, TEXT("RefreshHandCards"), {
                                FK2Arg::Named(TEXT("Cards"),       F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"))),
                                FK2Arg::Named(TEXT("Ranks"),       F.ExtGet(Br, C.Bridge, TEXT("RepHandCardRanks"))),
                                FK2Arg::Named(TEXT("BattlePhase"), F.Var(TEXT("L_Phase"))),
                                FK2Arg::Named(TEXT("bHasSeated"),  F.Var(TEXT("L_ShouldVis"))),
                            });
                            F.CallOn(SG, C.Shot, TEXT("SetCardDiscardMask"), {
                                FK2Arg::Named(TEXT("Mask"), F.Var(TEXT("DiscardMarkedMask"))),
                            });
                            F.CallOn(SG, C.Shot, TEXT("UpdateCardFanHighlights"), {
                                FK2Arg::Named(TEXT("CanUse"),         F.ExtGet(Br, C.Bridge, TEXT("RepHandCanUse"))),
                                FK2Arg::Named(TEXT("Sealed"),         F.ExtGet(Br, C.Bridge, TEXT("RepHandSealed"))),
                                FK2Arg::Named(TEXT("bCanAffordCost"), CanAffTC),
                                FK2Arg::Named(TEXT("HoveredIdx"),     F.Var(TEXT("LocalHoveredCardIdx"))),
                                FK2Arg::Named(TEXT("SelectedIdx"),    F.Var(TEXT("SelectedCardIdx"))),
                            });
                        });
                        F.SelfCall(TEXT("UpdateCardTooltip"));
                    }, [&] {
                        // Hidden path
                        F.Set(TEXT("bConfirmStopOpen"), F.Bool(false));
                        F.Set(TEXT("bGlassPickActive"), F.Bool(false));
                        F.Set(TEXT("bCardPickActive"),  F.Bool(false));
                        F.Set(TEXT("SelectedCardIdx"),  F.Int(-1));
                        F.Set(TEXT("LocalHoveredCardIdx"), F.Int(-1));
                        F.Set(TEXT("bDiscardMode"),     F.Bool(false));
                        F.Set(TEXT("DiscardRequiredCount"), F.Int(0));
                        F.Set(TEXT("DiscardMarkedMask"), F.Int(0));
                        F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), { FK2Arg::Named(TEXT("bHidden"), F.Bool(true)) });
                            F.CallOn(SG, C.Shot, TEXT("SetCardDiscardMask"),    { FK2Arg::Named(TEXT("Mask"), F.Int(0)) });
                        });
                        HUDSetVis(F, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed);
                        F.SelfCall(TEXT("SyncChoiceModeUI"));
                        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
                        });
                    });
                });
            });
        });
        F.End();
    }

    if (!BuildPlayerHUDActions(WBP, C, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    if (!BuildPlayerHUDChoiceAndEvents(WBP, C, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRK2
