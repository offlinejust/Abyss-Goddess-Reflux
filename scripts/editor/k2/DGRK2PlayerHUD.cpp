#include "DGRK2PlayerHUD.h"
#include "DGRK2DevCheats.h"
#include "DGRK2PlayerHUDInternal.h"
#include "DGRBlueprintBuilder.h"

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
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "FSDGameUserSettings.h"
#include "PlayerCharacter.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

void BuildHandChoiceObi(FWidgetTreeBuilder& UI, UCanvasPanel* Root, bool bIsLeft) {
    UOverlay* Box = UI.Tree->ConstructWidget<UOverlay>(
        UOverlay::StaticClass(), bIsLeft ? TEXT("BoxHandChoiceLeft") : TEXT("BoxHandChoiceRight"));
    Box->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box)) {
        S->SetAnchors(bIsLeft ? FAnchors(0.0f, 1.0f, 0.0f, 1.0f) : FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
        S->SetAlignment(bIsLeft ? FVector2D(0.0f, 1.0f) : FVector2D(1.0f, 1.0f));
        S->SetOffsets(bIsLeft ? FMargin(130.0f, -16.0f, 504.0f, 180.0f) : FMargin(-130.0f, -16.0f, 504.0f, 180.0f));
        S->SetAutoSize(false);
    }

    UOverlay* Vis = UI.Tree->ConstructWidget<UOverlay>(
        UOverlay::StaticClass(), bIsLeft ? TEXT("VisualHandLeft") : TEXT("VisualHandRight"));
    Vis->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UOverlaySlot* VS = Box->AddChildToOverlay(Vis)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
        VS->SetVerticalAlignment(VAlign_Fill);
    }

    UImage* ImgObi = UI.AddImage(bIsLeft ? TEXT("ImgObiLeft") : TEXT("ImgObiRight"), FVector2D(496.0f, 113.0f));
    ImgObi->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UOverlaySlot* OS = Vis->AddChildToOverlay(ImgObi)) {
        OS->SetHorizontalAlignment(HAlign_Center);
        OS->SetVerticalAlignment(VAlign_Center);
    }

    UVerticalBox* Cnt = UI.Tree->ConstructWidget<UVerticalBox>(
        UVerticalBox::StaticClass(), bIsLeft ? TEXT("BoxHandLeftContent") : TEXT("BoxHandRightContent"));
    Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
    Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    Cnt->RenderTransform.Angle = bIsLeft ? 4.0f : -4.0f;
    if (UOverlaySlot* CS = Vis->AddChildToOverlay(Cnt)) {
        CS->SetHorizontalAlignment(HAlign_Center);
        CS->SetVerticalAlignment(VAlign_Center);
    }

    UTextBlock* HandTxt = UI.AddTextBlock(bIsLeft ? TEXT("TxtHandLeft") : TEXT("TxtHandRight"), TEXT(""), 27, UI.Theme.White);
    HandTxt->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(HandTxt)) {
        TS->SetHorizontalAlignment(HAlign_Center);
    }

    UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(
        UHorizontalBox::StaticClass(), bIsLeft ? TEXT("BoxCoinLeft") : TEXT("BoxCoinRight"));
    CoinRow->SetVisibility(ESlateVisibility::Collapsed);
    if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) {
        CRS->SetHorizontalAlignment(HAlign_Center);
        CRS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
    }

    UImage* CoinImg = UI.AddImage(bIsLeft ? TEXT("ImgCoinLeft") : TEXT("ImgCoinRight"), FVector2D(38.0f, 38.0f));
    if (UHorizontalBoxSlot* CIS = CoinRow->AddChildToHorizontalBox(CoinImg)) {
        CIS->SetVerticalAlignment(VAlign_Center);
    }

    UTextBlock* CoinTxt = UI.AddTextBlock(
        bIsLeft ? TEXT("TxtCoinLeft") : TEXT("TxtCoinRight"), TEXT("10"), 28, FLinearColor(1.0f, 0.0f, 0.102241f, 1.0f));
    if (UHorizontalBoxSlot* CTS = CoinRow->AddChildToHorizontalBox(CoinTxt)) {
        CTS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
        CTS->SetVerticalAlignment(VAlign_Center);
    }

    UButton* Btn = UI.AddInvisibleButton(bIsLeft ? TEXT("BtnHandLeft") : TEXT("BtnHandRight"));
    Btn->IsFocusable = false;
    if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) {
        BS->SetHorizontalAlignment(HAlign_Fill);
        BS->SetVerticalAlignment(VAlign_Fill);
    }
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

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas();

    // Full-screen transparent world-pick catcher (behind UI panels)
    {
        UButton* PickBtn = UI.AddInvisibleButton(TEXT("BtnWorldPickCatcher"));
        PickBtn->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PickBtn)) {
            S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            S->SetOffsets(FMargin(0.0f));
        }
    }

    // Contextual CoinFlip stop button (Phase 4)
    UBorder* BoxCoin = UI.AddCanvasBorder(Root, TEXT("BoxCoinFlip"),
        FAnchors(0.5f, 0.80f, 0.5f, 0.80f), FMargin(0.0f), FVector2D(0.5f, 1.0f), Theme.Translucent);
    BoxCoin->SetVisibility(ESlateVisibility::Collapsed);
    BoxCoin->AddChild(UI.AddStandardButton(TEXT("BtnStopCoin"), TEXT("TxtStopCoin"), TEXT("STOP [Space]"), 18));

    // Contextual SuggestRule overlay (Phase 10 — choices live on 3D hands Obi)
    UBorder* BoxRule = UI.AddCanvasBorder(Root, TEXT("BoxSuggestRule"),
        FAnchors(0.5f, 0.52f, 0.5f, 0.52f), FMargin(0.0f), FVector2D(0.5f, 1.0f), FLinearColor(0.085f, 0.072f, 0.082f, 0.96f));
    BoxRule->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* RuleV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RuleBox"));
    USizeBox* RuleWidth = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RuleWidth"));
    RuleWidth->SetWidthOverride(560.0f);
    RuleWidth->SetContent(RuleV);
    BoxRule->AddChild(RuleWidth);
    UTextBlock* TxtSug = UI.AddTextBlock(TEXT("TxtSuggestedRule"), TEXT(""), 18, FLinearColor(1.0f, 0.84f, 0.42f, 1.0f));
    TxtSug->SetJustification(ETextJustify::Center);
    RuleV->AddChildToVerticalBox(TxtSug);
    UTextBlock* TxtSugDesc = UI.AddTextBlock(TEXT("TxtSuggestedRuleDesc"), TEXT(""), 14, Theme.White);
    TxtSugDesc->SetAutoWrapText(true);
    TxtSugDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* DS = RuleV->AddChildToVerticalBox(TxtSugDesc)) {
        DS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 4.0f));
    }

    // Card Tooltip pill (Phase 3 hover/selection)
    UBorder* CardTipB = UI.AddCanvasBorder(Root, TEXT("CardTooltipBox"),
        FAnchors(1.0f, 0.55f, 1.0f, 0.55f), FMargin(-28.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(1.0f, 0.5f), FLinearColor(0.075f, 0.065f, 0.075f, 0.94f));
    CardTipB->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* TipV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CardTipVBox"));
    USizeBox* TipWidth = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardTipWidth"));
    TipWidth->SetWidthOverride(340.0f);
    TipWidth->SetContent(TipV);
    CardTipB->AddChild(TipWidth);
    UTextBlock* TipTitle = UI.AddTextBlock(TEXT("TxtCardTooltipTitle"), TEXT(""), 16, Theme.Gold);
    TipTitle->SetJustification(ETextJustify::Center);
    TipV->AddChildToVerticalBox(TipTitle);
    UTextBlock* TipDesc = UI.AddTextBlock(TEXT("TxtCardTooltipDesc"), TEXT(""), 13, Theme.White);
    TipDesc->SetAutoWrapText(true);
    TipDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* TDS = TipV->AddChildToVerticalBox(TipDesc)) {
        TDS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
    }

    // Minimalist top-left column: finish menu (BottomPanel) + GlassTooltipBox docked cleanly beneath it
    UVerticalBox* TopLeftV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopLeftVBox"));
    TopLeftV->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (UCanvasPanelSlot* TLS = Root->AddChildToCanvas(TopLeftV)) {
        TLS->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
        TLS->SetOffsets(FMargin(20.0f, 20.0f, 0.0f, 0.0f));
        TLS->SetAlignment(FVector2D(0.0f, 0.0f));
        TLS->SetAutoSize(true);
    }

    UBorder* BotB = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BottomPanel"));
    if (Theme.DialogueBox) {
        BotB->SetBrushFromTexture(Theme.DialogueBox);
        BotB->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.90f));
    } else {
        BotB->SetBrushColor(FLinearColor(0.075f, 0.065f, 0.075f, 0.90f));
    }
    BotB->SetPadding(FMargin(14.0f, 10.0f));
    if (UVerticalBoxSlot* BS = TopLeftV->AddChildToVerticalBox(BotB)) {
        BS->SetHorizontalAlignment(HAlign_Left);
    }
    UVerticalBox* BotV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BotBox"));
    BotB->AddChild(BotV);

    UTextBlock* HintTB = UI.AddTextBlock(TEXT("TxtPhaseHint"), TEXT(""), 15, FLinearColor(0.95f, 0.90f, 0.80f, 1.0f));
    HintTB->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* HS = BotV->AddChildToVerticalBox(HintTB)) {
        HS->SetHorizontalAlignment(HAlign_Center);
        HS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }

    UHorizontalBox* RowA = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowActions"));
    if (UVerticalBoxSlot* AS = BotV->AddChildToVerticalBox(RowA)) {
        AS->SetHorizontalAlignment(HAlign_Center);
    }
    for (UButton* Btn : {
             UI.AddStandardButton(TEXT("BtnStandUp"),  TEXT("TxtStandUp"),  TEXT("Stand Up [ESC]")),
             UI.AddStandardButton(TEXT("BtnStopGame"), TEXT("TxtStopGame"), TEXT("Stop Game")),
         }) {
        if (UHorizontalBoxSlot* HS = RowA->AddChildToHorizontalBox(Btn)) {
            HS->SetPadding(FMargin(6.0f, 0.0f));
        }
    }
    {
        UTexture2D* HelpTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon"));
        UButton* BtnHelp = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnHelpInfo"));
        UI.ApplyStandardButtonStyle(BtnHelp, FMargin(4.0f, 2.0f));
        BtnHelp->AddChild(UI.AddImage(TEXT("ImgHelpBtnIcon"), FVector2D(28.0f, 28.0f), HelpTex));
        if (UHorizontalBoxSlot* HS = RowA->AddChildToHorizontalBox(BtnHelp)) {
            HS->SetPadding(FMargin(6.0f, 0.0f));
            HS->SetVerticalAlignment(VAlign_Center);
        }
    }

    // Shot-glass beer & card hover tooltip docked directly below top-left finish menu
    UBorder* GlassTipB = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GlassTooltipBox"));
    if (Theme.DialogueBox) {
        GlassTipB->SetBrushFromTexture(Theme.DialogueBox);
        GlassTipB->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
        GlassTipB->SetPadding(FMargin(20.0f, 14.0f));
    } else {
        GlassTipB->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.080f, 0.94f));
        GlassTipB->SetPadding(FMargin(14.0f, 10.0f));
    }
    GlassTipB->SetVisibility(ESlateVisibility::Collapsed);
    USizeBox* GlassTipSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GlassTooltipSizeBox"));
    GlassTipSB->SetWidthOverride(370.0f);
    GlassTipB->SetContent(GlassTipSB);
    UVerticalBox* GlassTipV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GlassTooltipVBox"));
    GlassTipSB->SetContent(GlassTipV);
    UHorizontalBox* GTHeader = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("GlassTipHeaderRow"));
    UTextBlock* GTBeerName = UI.AddTextBlock(TEXT("TxtGlassTipBeerName"), TEXT(""), 16, Theme.Gold, true);
    GTBeerName->SetAutoWrapText(true);
    if (UHorizontalBoxSlot* HS = GTHeader->AddChildToHorizontalBox(GTBeerName)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* GTBeerAlc = UI.AddTextBlock(TEXT("TxtGlassTipBeerAlc"), TEXT(""), 16, Theme.AccentPink, true);
    if (UHorizontalBoxSlot* HS = GTHeader->AddChildToHorizontalBox(GTBeerAlc)) {
        HS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* VS = GlassTipV->AddChildToVerticalBox(GTHeader)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
    }
    UTextBlock* GTBeerDesc = UI.AddTextBlock(TEXT("TxtGlassTipBeerDesc"), TEXT(""), 13, Theme.White);
    GTBeerDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = GlassTipV->AddChildToVerticalBox(GTBeerDesc)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    UTextBlock* GTCardName = UI.AddTextBlock(TEXT("TxtGlassTipCardName"), TEXT(""), 14, FLinearColor(0.45f, 0.90f, 1.0f, 1.0f), true);
    GTCardName->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = GlassTipV->AddChildToVerticalBox(GTCardName)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
    }
    UTextBlock* GTCardDesc = UI.AddTextBlock(TEXT("TxtGlassTipCardDesc"), TEXT(""), 12, Theme.MutedText);
    GTCardDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = GlassTipV->AddChildToVerticalBox(GTCardDesc)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
    }
    FK2Diag Diag;
    if (UVerticalBoxSlot* GTS = TopLeftV->AddChildToVerticalBox(GlassTipB)) {
        GTS->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
        GTS->SetHorizontalAlignment(HAlign_Left);
    }
    AddPouredBeersWidgetsOnPlayerHUD(UI, RowA, TopLeftV, WBP, Diag);
    AddDevCheatWidgetsOnPlayerHUD(UI, RowA, TopLeftV, WBP, Diag);

    // Stop Game Confirmation Modal (Yes/No choices live on 3D hands Obi)
    UBorder* BoxConfirm = UI.AddCanvasBorder(Root, TEXT("BoxConfirmStop"),
        FAnchors(0.5f, 0.45f, 0.5f, 0.45f), FMargin(0.0f), FVector2D(0.5f, 0.5f),
        FLinearColor(0.085f, 0.072f, 0.082f, 0.96f), true, FMargin(26.0f, 20.0f), true);
    BoxConfirm->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* ConfirmV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ConfirmStopVBox"));
    BoxConfirm->AddChild(ConfirmV);
    UTextBlock* TxtConfirm = UI.AddTextBlock(TEXT("TxtConfirmStop"), TEXT("Точно завершить игру?"), 24, FLinearColor(1.0f, 0.92f, 0.88f, 1.0f));
    TxtConfirm->SetJustification(ETextJustify::Center);
    TxtConfirm->SetAutoWrapText(true);
    if (FFloatProperty* WrapProp = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"))) {
        WrapProp->SetPropertyValue_InContainer(TxtConfirm, 520.0f);
    }
    if (UVerticalBoxSlot* CS = ConfirmV->AddChildToVerticalBox(TxtConfirm)) {
        CS->SetHorizontalAlignment(HAlign_Center);
    }

    // Trick Tax hover cost badge (Phase 3 card hover when RepTrickUseCoinCost > 0)
    UBorder* CostBadge = UI.AddCanvasBorder(Root, TEXT("BoxCardHoverCost"),
        FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FMargin(0.0f), FVector2D(0.5f, 1.0f),
        FLinearColor(0.08f, 0.05f, 0.07f, 0.94f), true, FMargin(10.0f, 4.0f), true);
    CostBadge->SetVisibility(ESlateVisibility::Collapsed);
    UTextBlock* CostTxt = UI.AddTextBlock(TEXT("TxtCardHoverCost"), TEXT("-10"), 20, Theme.Gold);
    CostTxt->SetJustification(ETextJustify::Center);
    CostBadge->AddChild(CostTxt);

    // DGR Hand Choice Overlays (Left & Right Obi banners)
    BuildHandChoiceObi(UI, Root, true);
    BuildHandChoiceObi(UI, Root, false);

    // Round subtitles: Femme UI_Subtitle bottom-anchored directly below the shot tray (~89.5% Y, grows UPWARD on 2-line wrap);
    // vanilla DRG HUD_Subtitles (RetainerBox_Parabolic requires full viewport) sits below Femme (18px bottom margin) for zero overlap.
    if (HUDSubtitlesStub && HUDSubtitlesStub->GeneratedClass) {
        if (UUserWidget* VanillaSub = UI.Tree->ConstructWidget<UUserWidget>(
                TSubclassOf<UWidget>(HUDSubtitlesStub->GeneratedClass.Get()), TEXT("RoundVanillaHUDSubtitles"))) {
            VanillaSub->SetVisibility(ESlateVisibility::HitTestInvisible);
            if (UCanvasPanelSlot* S = Root->AddChildToCanvas(VanillaSub)) {
                S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
                S->SetOffsets(FMargin(0.0f, 0.0f, 0.0f, 18.0f));
                S->SetAutoSize(false);
            }
        }
    }
    if (UISubtitleStub && UISubtitleStub->GeneratedClass) {
        if (UUserWidget* FemmeSub = UI.Tree->ConstructWidget<UUserWidget>(
                TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("FemmeNativeSubtitle"))) {
            FemmeSub->SetVisibility(ESlateVisibility::Collapsed);
            if (UCanvasPanelSlot* S = Root->AddChildToCanvas(FemmeSub)) {
                S->SetAnchors(FAnchors(0.5f, 0.895f, 0.5f, 0.895f));
                S->SetOffsets(FMargin(0.0f, 0.0f, 0.0f, 0.0f));
                S->SetAlignment(FVector2D(0.5f, 1.0f));
                S->SetAutoSize(true);
                S->SetZOrder(600);
            }
        }
    }

    // Fullscreen HitTestInvisible 1P Pukey Kiss HD video overlay (native Slate texture in 4x4 anchored CanvasPanel, 8 pages @ 1024x576 per frame)
    {
        UCanvasPanel* PkOv = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PukeyKissOverlay"));
        PkOv->SetClipping(EWidgetClipping::ClipToBounds);
        PkOv->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* PS = Root->AddChildToCanvas(PkOv)) {
            PS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            PS->SetOffsets(FMargin(0.0f));
            PS->SetZOrder(500);
        }
        UImage* PkImg = UI.AddImage(TEXT("ImgPukeyKissFrame"), FVector2D(4096.0f, 2304.0f));
        PkImg->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* IS = PkOv->AddChildToCanvas(PkImg)) {
            IS->SetAnchors(FAnchors(0.0f, 0.0f, 4.0f, 4.0f));
            IS->SetOffsets(FMargin(0.0f));
        }
    }

    TArray<UWidget*> AllWidgets;
    UI.Tree->GetAllWidgets(AllWidgets);
    for (UWidget* W : AllWidgets) {
        if (!W) continue;
        W->bIsVariable = true;
        if (UButton* B = Cast<UButton>(W)) B->IsFocusable = false;
    }

    // Member variables
    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT("")) {
        FK2VarSpec Sp;
        Sp.DefaultValue = Def;
        FK2Emitter::AddVariable(WBP, N, Ty, Sp, Diag);
    };
    const FEdGraphPinType ActT  = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType NmT   = FK2Emitter::PinName();

    AddV(TEXT("OwningBridge"), ActT);
    AddV(TEXT("CachedBarCounter"), ActT);
    AddV(TEXT("CachedShotGlass"), ActT);
    AddV(TEXT("bLastHandHasCards"), BoolT, TEXT("false"));
    AddV(TEXT("bHandChoicePending"), BoolT, TEXT("false"));
    AddV(TEXT("bNoGestureLock"), BoolT, TEXT("false"));
    AddV(TEXT("PendingHandChoiceMode"), IntT, TEXT("0"));
    AddV(TEXT("SelectedCardIdx"), IntT, TEXT("-1"));
    AddV(TEXT("PendingTwoHandsGlass0"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHoveredGlassIdx"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHoveredCardIdx"), IntT, TEXT("-1"));
    AddV(TEXT("LocalHandLen"), IntT, TEXT("0"));
    AddV(TEXT("bGlassPickActive"), BoolT, TEXT("false"));
    AddV(TEXT("bGlassHoverActive"), BoolT, TEXT("false"));
    AddV(TEXT("bCardPickActive"), BoolT, TEXT("false"));
    AddV(TEXT("CachedBoardDrinkIDs"),    FK2Emitter::PinArray(IntT));
    AddV(TEXT("CachedBoardGlassOpened"), FK2Emitter::PinArray(BoolT));
    AddV(TEXT("CachedBoardGlassBroken"), FK2Emitter::PinArray(BoolT));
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
    AddV(TEXT("CachedDiscardBaseLabel"), StrT, TEXT("Сбросить"));
    AddV(TEXT("CachedDiscardLabel"), StrT, TEXT("Сбросить (0/1)"));
    AddV(TEXT("CachedConfirmYesLabel"), StrT, TEXT("Да"));
    AddV(TEXT("CachedConfirmNoLabel"), StrT, TEXT("Нет"));
    AddV(TEXT("CachedDrawRestartLabel"), StrT, TEXT("Начать заново"));
    AddV(TEXT("CachedDrawContinueLaterLabel"), StrT, TEXT("Продолжить позже"));
    AddV(TEXT("CachedRerollCost"), IntT, TEXT("0"));
    AddV(TEXT("CachedRuleChangeCost"), IntT, TEXT("10"));
    AddV(TEXT("bCachedCanAffordBoardRR"), BoolT, TEXT("true"));
    AddV(TEXT("bCachedCanAffordRuleRR"), BoolT, TEXT("true"));
    AddV(TEXT("bCachedCanConfirmDiscard"), BoolT, TEXT("false"));

    // Dwarf subtitle rebinding & 1P Pukey Kiss video state
    AddV(TEXT("BoundDwarfCommComp"),     FK2Emitter::PinObject(UCommunicationComponent::StaticClass()));
    AddV(TEXT("DwarfSubRebindCount"),    IntT,  TEXT("0"));
    AddV(TEXT("bPukeyKissVideoPlaying"), BoolT, TEXT("false"));
    AddV(TEXT("PukeyKissElapsed"),       FltT,  TEXT("0.0"));
    AddV(TEXT("PukeyKissCurPage"),       IntT,  TEXT("-1"));
    AddV(TEXT("CachedPukeyTex"),         FK2Emitter::PinObject(UTexture2D::StaticClass()));

    // Forward-declare function signatures (zero call-order warnings across split files)
    auto StubFn = [&](FName N, const TArray<FK2ParamSpec>& Params = {}) {
        FK2Builder F = FK2Builder::BeginFunction(WBP, N, Diag, Params);
        F.End();
    };
    StubFn(TEXT("RebindDwarfSubtitles"));
    StubFn(TEXT("PlayPukeyKissVideo"));
    StubFn(TEXT("StopPukeyKissVideo"));
    StubFn(TEXT("TickPukeyKissVideo"), { FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT) });
    StubFn(TEXT("RefreshPouredBeersPanel"));
    StubFn(TEXT("UpdateGlassTooltip"));
    StubFn(TEXT("RefreshFromBattleState"), {
        FK2ParamSpec::In(TEXT("InBridge"), ActT),
        FK2ParamSpec::In(TEXT("InGM"), ActT),
        FK2ParamSpec::In(TEXT("InCore"), ActT),
    });
    StubFn(TEXT("UpdateCardTooltip"));
    StubFn(TEXT("UpdateCardHoverCostBadge"));
    StubFn(TEXT("HandleGlassUnhovered"), { FK2ParamSpec::In(TEXT("GlassIdx"), IntT) });
    StubFn(TEXT("HandleGlassClicked"), { FK2ParamSpec::In(TEXT("GlassIdx"), IntT) });
    StubFn(TEXT("RaycastWorldTargets"), {
        FK2ParamSpec::Out(TEXT("OutGlassIdx"), IntT),
        FK2ParamSpec::Out(TEXT("OutCardIdx"), IntT),
    });
    StubFn(TEXT("HandleConfirmStopNoClicked"));
    StubFn(TEXT("SendChoiceHandState"), { FK2ParamSpec::In(TEXT("GestureId"), NmT) });
    StubFn(TEXT("UpdateHandVisualState"), { FK2ParamSpec::In(TEXT("bIsLeft"), BoolT) });
    StubFn(TEXT("SyncChoiceModeUI"));
    StubFn(TEXT("SyncShotGlassCardHighlights"));
    StubFn(TEXT("SetDevModeVisible"), { FK2ParamSpec::In(TEXT("bEnabled"), BoolT) });

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    if (UUserWidget* CDO = Cast<UUserWidget>(WBP->GeneratedClass->GetDefaultObject())) {
        CDO->bIsFocusable = true;
        if (FBoolProperty* PClose = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bHandleCloseCommand"))) {
            PClose->SetPropertyValue_InContainer(CDO, true);
        }
        if (FBoolProperty* PDown = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bResolutionDownscaleWhenOpen"))) {
            PDown->SetPropertyValue_InContainer(CDO, false);
        }
    }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

bool FinalizePlayerHUD(
    UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
    UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!WBP || !BridgeBP || !GMBP || !CoreBP || !CoinBP || !BarCounterBP || !ShotGlassBP || !LocBP ||
        !HUDSubtitlesStub || !HUDSubtitlesStub->GeneratedClass ||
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
    C.HUDSub  = HUDSubtitlesStub->GeneratedClass;
    C.UISub   = UISubtitleStub->GeneratedClass;

    FK2Diag Diag;

    // 0a. SyncShotGlassCardHighlights()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SyncShotGlassCardHighlights"), Diag);
        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
            F.Set(TEXT("CachedShotGlass"), GetActorOfClass(F, C.Shot));
        });
        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
            F.TryCast(F.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
                FK2Val CanAff = F.ExtGet(Br, C.Bridge, TEXT("HellCoins")) >= F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
                F.CallOn(SG, C.Shot, TEXT("SetCardDiscardMask"), {
                    FK2Arg::Named(TEXT("Mask"), F.Var(TEXT("DiscardMarkedMask"))),
                });
                F.CallOn(SG, C.Shot, TEXT("UpdateCardFanHighlights"), {
                    FK2Arg::Named(TEXT("CanUse"),         F.ExtGet(Br, C.Bridge, TEXT("RepHandCanUse"))),
                    FK2Arg::Named(TEXT("Sealed"),         F.ExtGet(Br, C.Bridge, TEXT("RepHandSealed"))),
                    FK2Arg::Named(TEXT("bCanAffordCost"), CanAff),
                    FK2Arg::Named(TEXT("HoveredIdx"),     F.Var(TEXT("LocalHoveredCardIdx"))),
                    FK2Arg::Named(TEXT("SelectedIdx"),    F.Var(TEXT("SelectedCardIdx"))),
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
        F.Local(TEXT("L_Phase"),     FK2Emitter::PinInt());
        F.Local(TEXT("L_Overflow"),  FK2Emitter::PinInt());
        F.Local(TEXT("L_InDiscard"), FK2Emitter::PinBool());
        F.Local(TEXT("L_ShouldVis"), FK2Emitter::PinBool());

        F.TryCast(F.Param(TEXT("InBridge")), C.Bridge, [&](const FK2Val& Br) {
            F.TryCast(F.Param(TEXT("InGM")), C.GM, [&](const FK2Val& GM) {
                F.TryCast(F.Param(TEXT("InCore")), C.Core, [&](const FK2Val& Cr) {
                    F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
                    FK2Val RoundAct = F.ExtGet(GM, C.GM, TEXT("bRoundActive"));
                    F.Set(TEXT("L_ShouldVis"), F.BoolAnd(F.ExtGet(Br, C.Bridge, TEXT("RepIsSeatedAtCounter")), RoundAct));
                    F.Set(TEXT("bLastVisible"), F.Var(TEXT("L_ShouldVis")));

                    F.IfElse(F.Var(TEXT("L_ShouldVis")), [&] {
                        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
                        });
#if DGR_ENABLE_DEV_CHEATS
                        F.SelfCall(TEXT("SetDevModeVisible"), {
                            FK2Arg::Named(TEXT("bEnabled"), F.ExtGet(Br, C.Bridge, TEXT("bRepDevModeEnabled"))),
                        });
#endif
                        F.SelfCall(TEXT("RebindDwarfSubtitles"));

                        F.Set(TEXT("L_Phase"), F.ExtGet(Cr, C.Core, TEXT("BattlePhase")));
                        F.If(F.Var(TEXT("L_Phase")) != F.Var(TEXT("CachedBattlePhase")), [&] {
                            F.Set(TEXT("SelectedCardIdx"), -1);
                            F.Set(TEXT("PendingTwoHandsGlass0"), -1);
                        });
                        F.Set(TEXT("CachedBattlePhase"), F.Var(TEXT("L_Phase")));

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

                        F.Set(TEXT("CachedHandLimitExceededText"), SHLE);
                        SetTextBlockString(F, TEXT("TxtStandUp"),     SStand);
                        SetTextBlockString(F, TEXT("TxtStopGame"),    SStop);
                        SetTextBlockString(F, TEXT("TxtConfirmStop"), SConfTitle);
                        SetTextBlockString(F, TEXT("TxtStopCoin"),    SStopCoin);

                        // Hand length & discard overflow (guard against transient partial 4-array replication)
                        FK2Val HC = F.ExtGet(Br, C.Bridge, TEXT("RepHandCards"));
                        FK2Val HR = F.ExtGet(Br, C.Bridge, TEXT("RepHandCardRanks"));
                        FK2Val HU = F.ExtGet(Br, C.Bridge, TEXT("RepHandCanUse"));
                        FK2Val HS = F.ExtGet(Br, C.Bridge, TEXT("RepHandSealed"));
                        FK2Val LenC = F.ArrLen(HC);
                        FK2Val HLen = MinInt(F, LenC, MinInt(F, F.ArrLen(HR), MinInt(F, F.ArrLen(HU), F.ArrLen(HS))));
                        F.If(!F.BoolAnd(LenC > 0, HLen < LenC), [&] {
                            F.Set(TEXT("LocalHandLen"), HLen);
                        });

                        FK2Val SafeLim = MaxInt(F, F.ExtGet(Br, C.Bridge, TEXT("RepPlayerHandLimit")), F.Int(1));
                        F.Set(TEXT("L_Overflow"), MaxInt(F, F.Var(TEXT("LocalHandLen")) - SafeLim, F.Int(0)));
                        F.Set(TEXT("L_InDiscard"), F.BoolAnd(F.Var(TEXT("L_Phase")) == 3, F.Var(TEXT("L_Overflow")) > 0));

                        F.If(F.BoolOr(!F.Var(TEXT("L_InDiscard")), F.Var(TEXT("L_Overflow")) != F.Var(TEXT("DiscardRequiredCount"))), [&] {
                            F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                            F.Set(TEXT("DiscardMarkedMask"), 0);
                        });
                        F.Set(TEXT("bDiscardMode"), F.Var(TEXT("L_InDiscard")));
                        F.Set(TEXT("DiscardRequiredCount"), SelectInt(F, F.Var(TEXT("L_InDiscard")), F.Var(TEXT("L_Overflow")), F.Int(0)));
                        F.If(F.Var(TEXT("L_InDiscard")), [&] { F.Set(TEXT("SelectedCardIdx"), -1); });

                        // Contextual phase hint
                        FK2Val DiscLen = F.ArrLen(F.Var(TEXT("SelectedDiscardIndices")));
                        FK2Val DiscHint = SHLE + TEXT(" (") + IntToString(F, DiscLen) + TEXT("/") + IntToString(F, F.Var(TEXT("L_Overflow"))) + TEXT(")");
                        FK2Val P5Hint = SelectString(F, F.ExtGet(Cr, C.Core, TEXT("bTwoHandsActive")), SH5_2H, SH5);
                        FK2Val Ph = F.Var(TEXT("L_Phase"));
                        FK2Val H = SelectString(F, Ph == 13, SH13, F.Str(TEXT("")));
                        H = SelectString(F, Ph == 10, SH10, H);
                        H = SelectString(F, Ph == 5,  P5Hint, H);
                        H = SelectString(F, Ph == 4,  SH4, H);
                        H = SelectString(F, Ph == 3,  F.Str(TEXT("")), H);
                        H = SelectString(F, Ph == 1,  SH1, H);
                        SetTextBlockString(F, TEXT("TxtPhaseHint"), SelectString(F, F.Var(TEXT("L_InDiscard")), DiscHint, H));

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
                        FK2Val HasA = SugA > 0;
                        FK2Val HasBoth = F.BoolAnd(HasA, SugB > 0);
                        SetTextBlockString(F, TEXT("TxtSuggestedRule"),
                            SelectString(F, HasA, SelectString(F, HasBoth, NmA + TEXT(" + ") + NmB, NmA), F.Str(TEXT(""))));
                        SetTextBlockString(F, TEXT("TxtSuggestedRuleDesc"),
                            SelectString(F, HasA, SelectString(F, HasBoth, DsA + TEXT("\n") + DsB, DsA), F.Str(TEXT(""))));

                        // Overlay & live action button visibility (hide BoxSuggestRule immediately when SugA clears on Accept!)
                        SetWidgetVisibilityIf(F, TEXT("BoxCoinFlip"),    Ph == 4,                     ESlateVisibility::Visible);
                        SetWidgetVisibilityIf(F, TEXT("BoxSuggestRule"), F.BoolAnd(Ph == 10, HasA),   ESlateVisibility::Visible);
                        SetWidgetVisibilityIf(F, TEXT("BtnStandUp"),     F.ExtGet(Br, C.Bridge, TEXT("RepCanStandUp")), ESlateVisibility::Visible);
                        SetWidgetVisibilityIf(F, TEXT("BtnStopGame"),    F.BoolAnd(RoundAct, Ph != 13), ESlateVisibility::Visible);

                        // Cache labels & afford states for 3D hands SyncChoiceModeUI
                        FK2Val Coins = F.ExtGet(Br, C.Bridge, TEXT("HellCoins"));
                        F.Set(TEXT("CachedPlayBoardLabel"),         SPlay);
                        F.Set(TEXT("CachedRerollBoardLabel"),       SRr);
                        F.Set(TEXT("CachedAcceptRuleLabel"),        SAccRule);
                        F.Set(TEXT("CachedRerollRuleLabel"),        SRrRule);
                        F.Set(TEXT("CachedPickShotLabel"),          SPick);
                        F.Set(TEXT("CachedDiscardBaseLabel"),       SDiscBtn);
                        F.Set(TEXT("CachedDiscardLabel"),           SDiscBtn + TEXT(" (") + IntToString(F, DiscLen) + TEXT("/") + IntToString(F, F.Var(TEXT("L_Overflow"))) + TEXT(")"));
                        F.Set(TEXT("CachedConfirmYesLabel"),        SConfYes);
                        F.Set(TEXT("CachedConfirmNoLabel"),         SConfNo);
                        F.Set(TEXT("CachedDrawRestartLabel"),       SDrawRest);
                        F.Set(TEXT("CachedDrawContinueLaterLabel"), SDrawLater);
                        F.Set(TEXT("CachedRerollCost"),             F.ExtGet(Br, C.Bridge, TEXT("RepRerollCost")));
                        F.Set(TEXT("CachedRuleChangeCost"),         F.ExtGet(Br, C.Bridge, TEXT("RepSuggestedChangeCost")));
                        F.Set(TEXT("bCachedCanAffordBoardRR"),      Coins >= F.ExtGet(Br, C.Bridge, TEXT("RepRerollCost")));
                        F.Set(TEXT("bCachedCanAffordRuleRR"),       Coins >= F.ExtGet(Br, C.Bridge, TEXT("RepSuggestedChangeCost")));
                        F.Set(TEXT("bCachedCanConfirmDiscard"),     F.ArrLen(F.Var(TEXT("SelectedDiscardIndices"))) == F.Var(TEXT("L_Overflow")));
                        F.SelfCall(TEXT("SyncChoiceModeUI"));

                        // 3D Glass & Card pick mode flags: Phase 1 (memorize), Phase 5 (pick shot), or Phase 3 ONLY when target card selected
                        FK2Val P3GlassOk = F.BoolAnd(F.BoolAnd(Ph == 3, F.Var(TEXT("SelectedCardIdx")) >= 0), !F.Var(TEXT("L_InDiscard")));
                        F.Set(TEXT("bGlassPickActive"),  F.BoolOr(Ph == 5, P3GlassOk));
                        F.Set(TEXT("bGlassHoverActive"), F.BoolOr(Ph == 1, F.Var(TEXT("bGlassPickActive"))));
                        F.If(F.BoolAnd(!F.Var(TEXT("bGlassHoverActive")), F.Var(TEXT("LocalHoveredGlassIdx")) >= 0), [&] {
                            F.SelfCall(TEXT("HandleGlassUnhovered"), {
                                FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))),
                            });
                        });
                        F.Set(TEXT("bCardPickActive"),   F.BoolAnd(Ph == 3, F.Var(TEXT("LocalHandLen")) > 0));
                        F.Set(TEXT("CachedBoardDrinkIDs"),    F.ExtGet(Cr, C.Core, TEXT("BoardDrinkIDs")));
                        F.Set(TEXT("CachedBoardGlassOpened"), F.ExtGet(Cr, C.Core, TEXT("BoardGlassOpened")));
                        F.Set(TEXT("CachedBoardGlassBroken"), F.ExtGet(Cr, C.Core, TEXT("BoardGlassBroken")));
                        SetWidgetVisibilityIf(F, TEXT("BtnWorldPickCatcher"),
                            F.BoolOr(F.Var(TEXT("bGlassPickActive")), F.Var(TEXT("bCardPickActive"))),
                            ESlateVisibility::Visible);

                        // Push hand data to ITM_DGR_ShotGlass_Item 3D card fan
                        F.If(!F.Var(TEXT("CachedShotGlass")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedShotGlass"), GetActorOfClass(F, C.Shot));
                        });
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            FK2Val CanAffTC = Coins >= F.ExtGet(Br, C.Bridge, TEXT("RepTrickUseCoinCost"));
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
                        F.SelfCall(TEXT("UpdateCardHoverCostBadge"));
                        F.SelfCall(TEXT("UpdateGlassTooltip"));
                        F.SelfCall(TEXT("RefreshPouredBeersPanel"));
                    }, [&] {
                        F.Set(TEXT("bConfirmStopOpen"),     false);
                        F.Set(TEXT("bGlassPickActive"),     false);
                        F.Set(TEXT("bGlassHoverActive"),    false);
                        F.Set(TEXT("bCardPickActive"),      false);
                        F.Set(TEXT("SelectedCardIdx"),      -1);
                        F.If(F.Var(TEXT("LocalHoveredGlassIdx")) >= 0, [&] {
                            F.SelfCall(TEXT("HandleGlassUnhovered"), { FK2Arg::Named(TEXT("GlassIdx"), F.Var(TEXT("LocalHoveredGlassIdx"))) });
                        });
                        F.Set(TEXT("LocalHoveredCardIdx"),  -1);
                        F.Set(TEXT("bDiscardMode"),         false);
                        F.Set(TEXT("DiscardRequiredCount"), 0);
                        F.Set(TEXT("DiscardMarkedMask"),    0);
                        F.ArrClear(F.Var(TEXT("SelectedDiscardIndices")));
                        F.CallOn(Br, C.Bridge, TEXT("CloseHelpDrawer"));
                        F.TryCast(F.Var(TEXT("CachedShotGlass")), C.Shot, [&](const FK2Val& SG) {
                            F.CallOn(SG, C.Shot, TEXT("SetCardFanForceHidden"), { FK2Arg::Named(TEXT("bHidden"), F.Bool(true)) });
                            F.CallOn(SG, C.Shot, TEXT("SetCardDiscardMask"),    { FK2Arg::Named(TEXT("Mask"), F.Int(0)) });
                        });
                        F.SelfCall(TEXT("StopPukeyKissVideo"));
                        F.Set(TEXT("bPouredBeersOpen"), false);
                        SetWidgetVisibility(F, TEXT("BtnPouredBeers"), ESlateVisibility::Collapsed);
                        SetWidgetVisibility(F, TEXT("BoxPouredBeers"), ESlateVisibility::Collapsed);
#if DGR_ENABLE_DEV_CHEATS
                        F.Set(TEXT("bDevCardsOpen"), false);
                        SetWidgetVisibility(F, TEXT("BoxDevCards"), ESlateVisibility::Collapsed);
#endif
                        SetWidgetVisibility(F, TEXT("BoxConfirmStop"),   ESlateVisibility::Collapsed);
                        SetWidgetVisibility(F, TEXT("BoxCardHoverCost"), ESlateVisibility::Collapsed);
                        SetWidgetVisibility(F, TEXT("GlassTooltipBox"),  ESlateVisibility::Collapsed);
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

    if (!BuildPlayerHUDActions(WBP, C, Diag)) { OutErr = Diag.FormatSummary(); return false; }
    if (!BuildPlayerHUDChoiceAndEvents(WBP, C, Diag)) { OutErr = Diag.FormatSummary(); return false; }
    if (!BuildPlayerHUDAnimations(WBP, C, Diag)) { OutErr = Diag.FormatSummary(); return false; }
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRK2
