#include "DGRK2SoulReplaceHUD.h"
#include "DGRK2FlashbackMist.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInputLibrary.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass || !BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP or BattleMathBP in BuildSoulReplaceHUDSkeleton");
        return nullptr;
    }

    UTexture2D* DefGhostTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_GHOST_A.T_DGR_SubUV_PF_GHOST_A"));
    UTexture2D* ObiNormL    = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiNormR    = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* CoinTex     = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));

    FK2Diag Diag;
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SoulReplaceHUD"),
        UWindowWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create W_DGR_SoulReplaceHUD");
        return nullptr;
    }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    // Root MUST be SelfHitTestInvisible so a closed/idle widget can NEVER eat clicks for lower Z-order UIs!
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::SelfHitTestInvisible);

    // Full-screen transparent LMB catcher active ONLY while PraySoul absorb animation plays (allows click-to-skip)
    {
        UButton* SkipBtn = UI.AddInvisibleButton(TEXT("BtnSkipAbsorbAnim"));
        SkipBtn->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* SS = Root->AddChildToCanvas(SkipBtn)) {
            SS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            SS->SetOffsets(FMargin(0.0f));
        }
    }

    // Transparent full-screen container (no dark backdrop covering DRG world or 3D hands)
    UCanvasPanel* ModalOverlay = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ModalOverlay"));
    ModalOverlay->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(ModalOverlay)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }

    // 1. Floating animated Soul Ghost sprite: native UTexture2D SubUV atlas clipped to 720x720 (2x larger original DGR sprite)
    UCanvasPanel* GhostClipBox = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GhostClipBox"));
    GhostClipBox->SetVisibility(ESlateVisibility::HitTestInvisible);
    GhostClipBox->SetClipping(EWidgetClipping::ClipToBounds);
    if (UCanvasPanelSlot* CS = ModalOverlay->AddChildToCanvas(GhostClipBox)) {
        CS->SetAnchors(FAnchors(0.5f, 0.42f, 0.5f, 0.42f));
        CS->SetAlignment(FVector2D(0.5f, 0.5f));
        CS->SetOffsets(FMargin(0.0f, 0.0f, 720.0f, 720.0f));
    }
    UImage* ImgSoulGhost = UI.AddImage(TEXT("ImgSoulGhost"), FVector2D(3600.0f, 3600.0f), DefGhostTex);
    ImgSoulGhost->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* GS = GhostClipBox->AddChildToCanvas(ImgSoulGhost)) {
        GS->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
        GS->SetAlignment(FVector2D(0.0f, 0.0f));
        GS->SetOffsets(FMargin(0.0f, 0.0f, 3600.0f, 3600.0f));
    }

    // 2. Bottom-center DGR Dialogue Box (AutoSize with fixed width so long RU/EN lines never overflow)
    UBorder* DialogueBox = UI.AddCanvasBorder(ModalOverlay, TEXT("DialogueBox"),
        FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(0.0f, -190.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.03f, 0.02f, 0.05f, 0.84f), false, FMargin(28.0f, 16.0f), true);
    USizeBox* DiagSizeBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DialogueSizeBox"));
    DiagSizeBox->SetWidthOverride(704.0f);
    DiagSizeBox->SetMinDesiredHeight(116.0f);
    UVerticalBox* DiagVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogueVBox"));
    DiagSizeBox->SetContent(DiagVBox);
    DialogueBox->SetContent(DiagSizeBox);

    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtTitle"), TEXT("SOUL"), 24, FLinearColor(1.0f, 0.82f, 0.32f, 1.0f), true))) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    UTextBlock* TxtSoulDesc = UI.AddTextBlock(TEXT("TxtSoulDesc"), TEXT(""), 17, FLinearColor(0.95f, 0.94f, 0.98f, 1.0f), true);
    TxtSoulDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(TxtSoulDesc)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Right-side vertical stack: ReplaceSlotsPanel (top, auto-collapsed) ABOVE QuickEffectCard (bottom),
    //    bottom-aligned with DialogueBox at -190 so 4+ wrapped soul slots grow UPWARD and NEVER overlap QuickEffectCard.
    UVerticalBox* RightStack = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RightInfoStack"));
    if (UCanvasPanelSlot* RS = ModalOverlay->AddChildToCanvas(RightStack)) {
        RS->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
        RS->SetOffsets(FMargin(396.0f, -190.0f, 0.0f, 0.0f));
        RS->SetAlignment(FVector2D(0.0f, 1.0f));
        RS->SetAutoSize(true);
    }

    // 3a. SoulCap Replacement Slot Panel (placed above QuickEffectCard inside RightInfoStack)
    UBorder* RepPanel = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ReplaceSlotsPanel"));
    RepPanel->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.09f, 0.90f));
    RepPanel->SetPadding(FMargin(14.0f, 10.0f));
    RepPanel->SetVisibility(ESlateVisibility::Collapsed);
    if (UVerticalBoxSlot* RPS = RightStack->AddChildToVerticalBox(RepPanel)) {
        RPS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
        RPS->SetHorizontalAlignment(HAlign_Fill);
    }
    USizeBox* RepSizeBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ReplaceSlotsSizeBox"));
    RepSizeBox->SetWidthOverride(436.0f);
    RepPanel->SetContent(RepSizeBox);
    UVerticalBox* RepVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ReplaceVBox"));
    RepSizeBox->SetContent(RepVBox);
    UTextBlock* RepHdr = UI.AddTextBlock(TEXT("TxtReplaceHeader"), TEXT("SELECT SLOT TO REPLACE"), 15, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f), true);
    RepHdr->SetAutoWrapText(true);
    RepHdr->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(RepHdr)) {
        VS->SetPadding(FMargin(0, 0, 0, 3));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }
    UHorizontalBox* RepPriceRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoxReplacePrice"));
    if (UHorizontalBoxSlot* IS = RepPriceRow->AddChildToHorizontalBox(UI.AddImage(TEXT("ImgReplaceCoin"), FVector2D(20.0f, 20.0f), CoinTex))) {
        IS->SetPadding(FMargin(0, 0, 6, 0));
        IS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* RepPriceTB = UI.AddTextBlock(TEXT("TxtReplacePrice"), TEXT("50"), 15, FLinearColor(1.0f, 0.86f, 0.42f, 1.0f), true);
    if (UHorizontalBoxSlot* PS = RepPriceRow->AddChildToHorizontalBox(RepPriceTB)) {
        PS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(RepPriceRow)) {
        VS->SetPadding(FMargin(0, 0, 0, 6));
        VS->SetHorizontalAlignment(HAlign_Center);
    }
    for (int32 i = 0; i < 7; ++i) {
        UButton* Btn = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnSlot%d"), i));
        UI.ApplyStandardButtonStyle(Btn, FMargin(12.0f, 6.0f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        UTextBlock* SlotTB = UI.AddTextBlock(*FString::Printf(TEXT("TxtSlot%d"), i), TEXT("Slot"), 15, FLinearColor(0.95f, 0.96f, 1.0f, 1.0f), true);
        SlotTB->SetAutoWrapText(true);
        Btn->SetContent(SlotTB);
        if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(Btn)) {
            VS->SetPadding(FMargin(0, 0, 0, 4));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    // 3b. Compact Quick-Effect Info Card (AutoSize + matching width inside RightInfoStack)
    UBorder* QuickCard = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("QuickEffectCard"));
    if (Theme.DialogueBox) {
        QuickCard->SetBrushFromTexture(Theme.DialogueBox);
        QuickCard->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.95f));
        QuickCard->SetPadding(FMargin(24.0f, 18.0f));
    } else {
        QuickCard->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.09f, 0.88f));
        QuickCard->SetPadding(FMargin(18.0f, 14.0f));
    }
    if (UVerticalBoxSlot* QCS = RightStack->AddChildToVerticalBox(QuickCard)) {
        QCS->SetHorizontalAlignment(HAlign_Fill);
    }
    USizeBox* QuickSizeBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QuickSizeBox"));
    QuickSizeBox->SetWidthOverride(428.0f);
    QuickSizeBox->SetMinDesiredHeight(116.0f);
    UVerticalBox* QuickVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuickVBox"));
    QuickSizeBox->SetContent(QuickVBox);
    QuickCard->SetContent(QuickSizeBox);

    UTextBlock* TxtShortEffect = UI.AddTextBlock(TEXT("TxtShortEffect"), TEXT(""), 19, FLinearColor(0.55f, 1.0f, 0.72f, 1.0f), true);
    TxtShortEffect->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtShortEffect)) VS->SetPadding(FMargin(0, 0, 0, 8));
    UTextBlock* TxtIncoming = UI.AddTextBlock(TEXT("TxtIncomingSoul"), TEXT(""), 15, FLinearColor(0.82f, 0.86f, 0.94f, 1.0f), true);
    TxtIncoming->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtIncoming)) VS->SetPadding(FMargin(0, 0, 0, 6));
    UTextBlock* TxtCoins = UI.AddTextBlock(TEXT("TxtCoinsInfo"), TEXT(""), 15, FLinearColor(1.0f, 0.88f, 0.42f, 1.0f), true);
    TxtCoins->SetAutoWrapText(true);
    QuickVBox->AddChildToVerticalBox(TxtCoins);

    // 4. DGR Hand Choice Obi Banners (Left = Refuse; Right = Absorb + coin price)
    auto MakeHandObi = [&](bool bLeft, const TCHAR* RootN, const TCHAR* ImgN, const TCHAR* TxtN, const TCHAR* BtnN, UTexture2D* NormTex) {
        UOverlay* Box = UI.Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), RootN);
        if (UCanvasPanelSlot* S = ModalOverlay->AddChildToCanvas(Box)) {
            S->SetAnchors(bLeft ? FAnchors(0.0f, 1.0f, 0.0f, 1.0f) : FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
            S->SetAlignment(bLeft ? FVector2D(0.0f, 1.0f) : FVector2D(1.0f, 1.0f));
            S->SetOffsets(FMargin(bLeft ? 90.0f : -90.0f, -18.0f, 440.0f, 148.0f));
        }
        UImage* Img = UI.AddImage(ImgN, FVector2D(430.0f, 98.0f), NormTex);
        Img->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* OS = Box->AddChildToOverlay(Img)) {
            OS->SetHorizontalAlignment(HAlign_Center);
            OS->SetVerticalAlignment(VAlign_Center);
        }

        UVerticalBox* Cnt = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), bLeft ? TEXT("LeftObiCnt") : TEXT("RightObiCnt"));
        Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        Cnt->RenderTransform.Angle = bLeft ? 4.0f : -4.0f;
        if (UOverlaySlot* CS = Box->AddChildToOverlay(Cnt)) {
            CS->SetHorizontalAlignment(HAlign_Center);
            CS->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* TB = UI.AddTextBlock(TxtN, bLeft ? TEXT("Refuse") : TEXT("Absorb"), 26, Theme.White, true);
        TB->SetJustification(ETextJustify::Center);
        if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(TB)) TS->SetHorizontalAlignment(HAlign_Center);

        if (!bLeft) {
            UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoxAbsorbCoin"));
            if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) {
                CRS->SetHorizontalAlignment(HAlign_Center);
                CRS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
            }
            if (UHorizontalBoxSlot* IS = CoinRow->AddChildToHorizontalBox(UI.AddImage(TEXT("ImgAbsorbCoin"), FVector2D(30.0f, 30.0f), CoinTex))) {
                IS->SetVerticalAlignment(VAlign_Center);
            }
            if (UHorizontalBoxSlot* PS = CoinRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtAbsorbPrice"), TEXT("50"), 22, FLinearColor(1.0f, 0.86f, 0.42f, 1.0f), true))) {
                PS->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
                PS->SetVerticalAlignment(VAlign_Center);
            }
        }

        UButton* Btn = UI.AddInvisibleButton(BtnN);
        if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) {
            BS->SetHorizontalAlignment(HAlign_Fill);
            BS->SetVerticalAlignment(VAlign_Fill);
        }
    };
    MakeHandObi(true,  TEXT("BoxHandLeft"),  TEXT("ImgObiLeft"),  TEXT("TxtCancel"),        TEXT("BtnCancel"),        ObiNormL);
    MakeHandObi(false, TEXT("BoxHandRight"), TEXT("ImgObiRight"), TEXT("TxtConfirmAbsorb"), TEXT("BtnConfirmAbsorb"), ObiNormR);
    AddFlashbackMistWidgetAndVars(WBP, Root, Diag);

    UI.MarkAllVariables();
    TArray<UWidget*> AllWidgets;
    UI.Tree->GetAllWidgets(AllWidgets);
    for (UWidget* W : AllWidgets) {
        if (UButton* B = Cast<UButton>(W)) B->IsFocusable = false;
    }

    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"),       FK2Emitter::PinObject(AActor::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("PendingSpotIndex"),   FK2Emitter::PinInt(),   { TEXT("-1") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("PendingSoulRow"),     FK2Emitter::PinName(),  { TEXT("") },      Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CurrentSlotCount"),   FK2Emitter::PinInt(),   { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CurrentSoulRows"),    FK2Emitter::PinArray(FK2Emitter::PinName()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bModalVisible"),      FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bAbsorbAnimPlaying"), FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostAnimTime"),      FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostCols"),          FK2Emitter::PinInt(),   { TEXT("5") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostRows"),          FK2Emitter::PinInt(),   { TEXT("5") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostFrames"),        FK2Emitter::PinInt(),   { TEXT("24") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostFPS"),           FK2Emitter::PinFloat(), { TEXT("24.0") },  Diag);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    EmitFlashbackMistFunctions(WBP, Diag);
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UClass* MathClass    = BattleMathBP->GeneratedClass;

    // 1. OpenReplaceModal(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("OpenReplaceModal"), Diag, {
            FK2ParamSpec::In(TEXT("SpotIndex"),       FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("IncomingSoulRow"), FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("IncomingPrice"),   FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("PlayerCoins"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bNeedsReplace"),   FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("CurrentRows"),     FK2Emitter::PinArray(FK2Emitter::PinName())),
        });
        ClearSelfTimer(F, TEXT("OnAbsorbAnimFinished"));
        F.Set(TEXT("bAbsorbAnimPlaying"), false);
        SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Collapsed);
        F.Set(TEXT("PendingSpotIndex"), F.Param(TEXT("SpotIndex")));
        F.Set(TEXT("PendingSoulRow"),   F.Param(TEXT("IncomingSoulRow")));
        F.Set(TEXT("CurrentSoulRows"),  F.Param(TEXT("CurrentRows")));
        F.Set(TEXT("CurrentSlotCount"), F.ArrLen(F.Param(TEXT("CurrentRows"))));
        F.Set(TEXT("GhostAnimTime"),    0.0f);
        F.Set(TEXT("bModalVisible"),    true);

        // Load animated Ghost SubUV atlas texture directly onto ImgSoulGhost inside ClipToBounds GhostClipBox
        F.CallOn(F.Var(TEXT("ImgSoulGhost")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
            FK2Arg::Named(TEXT("Translation"), MakeVector2D(F, 0.0f, 0.0f)),
        });
        FK2Val bSpOk, IconId;
        F.Call(CatalogClass, TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Out(bSpOk,  TEXT("bFound")),
            FK2Arg::Out(IconId, TEXT("IconFlipbookID")),
        });
        F.If(bSpOk, [&] {
            FK2Val FbOk, AtlasPath, Cols, Rows, Frames, Fps;
            F.Call(MathClass, TEXT("GetFlipbookMetadata"), {
                FK2Arg::Named(TEXT("FlipbookRowName"), StringToName(F, IconId)),
                FK2Arg::Out(FbOk, TEXT("bFound")),       FK2Arg::Out(AtlasPath, TEXT("AtlasTexture")),
                FK2Arg::Out(Cols, TEXT("Cols")),         FK2Arg::Out(Rows, TEXT("Rows")),
                FK2Arg::Out(Frames, TEXT("FrameCount")), FK2Arg::Out(Fps, TEXT("FPS")),
            });
            F.If(FbOk, [&] {
                F.Set(TEXT("GhostCols"),   MaxInt(F, Cols, F.Int(1)));
                F.Set(TEXT("GhostRows"),   MaxInt(F, Rows, F.Int(1)));
                F.Set(TEXT("GhostFrames"), MaxInt(F, Frames, F.Int(1)));
                F.Set(TEXT("GhostFPS"),    Fps);
                FK2Val Tex = F.LoadAsset(AtlasPath, UTexture2D::StaticClass());
                F.If(Tex.IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("ImgSoulGhost")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                        FK2Arg::Named(TEXT("Texture"), Tex),
                        FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
                    });
                });
                FK2Val Slot = F.Call(UWidgetLayoutLibrary::StaticClass(), TEXT("SlotAsCanvasSlot"), {
                    FK2Arg::Named(TEXT("Widget"), F.Var(TEXT("ImgSoulGhost"))),
                });
                F.If(Slot.IsValidObj(), [&] {
                    F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetSize"), {
                        FK2Arg::Named(TEXT("InSize"), MakeVector2D(F,
                            IntToFloat(F, F.Var(TEXT("GhostCols"))) * 720.0f,
                            IntToFloat(F, F.Var(TEXT("GhostRows"))) * 720.0f)),
                    });
                });
            });
        });

        FK2Val LocRepTitle, LocRefuse, LocAbsorb, LocFree, LocNoCoins, LocBalPref, LocNoSlot, LocSlotsPref;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(LocRepTitle,  TEXT("ReplaceModalTitle")),
            FK2Arg::Out(LocRefuse,    TEXT("RefuseLabel")),
            FK2Arg::Out(LocAbsorb,    TEXT("AbsorbShortLabel")),
            FK2Arg::Out(LocFree,      TEXT("FreeShortLabel")),
            FK2Arg::Out(LocNoCoins,   TEXT("NotEnoughCoinsLabel")),
            FK2Arg::Out(LocBalPref,   TEXT("CoinsBalancePrefix")),
            FK2Arg::Out(LocNoSlot,    TEXT("NoSlotLabel")),
            FK2Arg::Out(LocSlotsPref, TEXT("SlotsPrefix")),
        });
        FK2Val IncName, IncMain, IncSub, ShortEff, bIsPassive;
        F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(IncName, TEXT("SoulName")),
            FK2Arg::Out(IncMain, TEXT("DescMain")),
            FK2Arg::Out(IncSub,  TEXT("DescSub")),
        });
        F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(ShortEff,   TEXT("ShortEffect")),
            FK2Arg::Out(bIsPassive, TEXT("bIsPassiveSlot")),
        });

        SetTextBlockString(F, TEXT("TxtTitle"),        IncName);
        SetTextBlockString(F, TEXT("TxtSoulDesc"),     IncMain);
        SetTextBlockString(F, TEXT("TxtShortEffect"),  ShortEff);
        SetTextBlockString(F, TEXT("TxtIncomingSoul"), IncSub);

        FK2Val PriceStr  = SelectString(F, F.Param(TEXT("IncomingPrice")) > 0, IntToString(F, F.Param(TEXT("IncomingPrice"))), LocFree);
        FK2Val SlotNote  = SelectString(F, bIsPassive, LocSlotsPref + IntToString(F, F.Var(TEXT("CurrentSlotCount"))), LocNoSlot);
        FK2Val CoinsLine = LocBalPref + IntToString(F, F.Param(TEXT("PlayerCoins"))) + TEXT("  |  ") + SlotNote;
        SetTextBlockString(F, TEXT("TxtCoinsInfo"), CoinsLine);
        SetTextBlockString(F, TEXT("TxtCancel"),        LocRefuse);
        FK2Val CanAfford = F.Param(TEXT("PlayerCoins")) >= F.Param(TEXT("IncomingPrice"));
        SetTextBlockString(F, TEXT("TxtReplaceHeader"), LocRepTitle);
        SetWidgetVisibilityIf(F, TEXT("ImgReplaceCoin"), F.Param(TEXT("IncomingPrice")) > 0, ESlateVisibility::Visible);
        SetTextBlockString(F, TEXT("TxtReplacePrice"), SelectString(F, CanAfford, PriceStr, PriceStr + TEXT(" - ") + LocNoCoins));
        if (ObiNormL) F.CallOn(F.Var(TEXT("ImgObiLeft")),  UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormL, UTexture2D::StaticClass()), F.Bool(false) });
        if (ObiNormR) F.CallOn(F.Var(TEXT("ImgObiRight")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormR, UTexture2D::StaticClass()), F.Bool(false) });

        F.IfElse(F.Param(TEXT("bNeedsReplace")), [&] {
            SetWidgetVisibility(F, TEXT("BoxHandRight"),      ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("ReplaceSlotsPanel"), ESlateVisibility::Visible);
            for (int32 i = 0; i < 7; ++i) {
                const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
                const FName TxtN(*FString::Printf(TEXT("TxtSlot%d"), i));
                F.IfElse(F.Int(i) < F.Var(TEXT("CurrentSlotCount")), [&] {
                    SetWidgetVisibility(F, BtnN, ESlateVisibility::Visible);
                    SetWidgetEnabled(F, BtnN, CanAfford);
                    FK2Val RowN = F.ArrGet(F.Param(TEXT("CurrentRows")), i);
                    FK2Val SName, SShort;
                    F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SName, TEXT("SoulName")),
                    });
                    F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SShort, TEXT("ShortEffect")),
                    });
                    SetTextBlockString(F, TxtN, F.Str(FString::Printf(TEXT("[%d] "), i + 1)) + SName + TEXT(" - ") + SShort);
                }, [&] {
                    SetWidgetVisibility(F, BtnN, ESlateVisibility::Collapsed);
                });
            }
        }, [&] {
            SetWidgetVisibility(F, TEXT("ReplaceSlotsPanel"), ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("BoxHandRight"),      ESlateVisibility::Visible);
            SetWidgetEnabled(F, TEXT("BtnConfirmAbsorb"), CanAfford);
            SetTextBlockString(F, TEXT("TxtConfirmAbsorb"), SelectString(F, CanAfford, LocAbsorb, LocNoCoins));
            SetTextBlockString(F, TEXT("TxtAbsorbPrice"), SelectString(F, F.Param(TEXT("IncomingPrice")) > 0,
                IntToString(F, F.Param(TEXT("IncomingPrice"))), LocFree));
        });

        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
        });
        SetWidgetVisibility(F, TEXT("ModalOverlay"), ESlateVisibility::SelfHitTestInvisible);
        // Original DGR soul inspect & subtle dialogue type SE
        {
            FK2Val SInt = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Interact.SW_DGR_Soul_Interact")), USoundBase::StaticClass());
            F.If(SInt.IsValidObj(), [&] {
                F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                    FK2Arg::Named(TEXT("Sound"), SInt),
                    FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.95f)),
                });
            });
            FK2Val STyp = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_TextType_SOUL.SW_DGR_TextType_SOUL")), USoundBase::StaticClass());
            F.If(STyp.IsValidObj(), [&] {
                F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                    FK2Arg::Named(TEXT("Sound"), STyp),
                    FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.55f)),
                });
            });
        }
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.If(PC.IsValidObj(), [&] {
            F.CallOn(PC, AController::StaticClass(), TEXT("SetIgnoreMoveInput"), { FK2Arg::Named(TEXT("bNewMoveInput"), F.Bool(true)) });
            F.CallOn(PC, AController::StaticClass(), TEXT("SetIgnoreLookInput"), { FK2Arg::Named(TEXT("bNewLookInput"), F.Bool(true)) });
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(true));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), {
                FK2Arg::Named(TEXT("PlayerController"), PC),
                FK2Arg::Named(TEXT("InWidgetToFocus"), F.Self()),
                FK2Arg::Named(TEXT("bHideCursorDuringCapture"), F.Bool(false)),
            });
        });
        F.End();
    }

    // 2. CloseReplaceModal() stub (replaced in FinalizeSoulReplaceHUD)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"),   -1);
        F.Set(TEXT("PendingSoulRow"),     FName(NAME_None));
        F.Set(TEXT("bModalVisible"),      false);
        F.Set(TEXT("bAbsorbAnimPlaying"), false);
        SetWidgetVisibility(F, TEXT("ModalOverlay"),      ESlateVisibility::Collapsed);
        SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Collapsed);
        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
        });
        F.End();
    }

    // 3. Tick: animate Ghost SubUV sprite via RenderTranslation inside ClipToBounds box
    {
        FK2Builder Tk = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Tk.If(Tk.Var(TEXT("bModalVisible")), [&] {
            Tk.Set(TEXT("GhostAnimTime"), Tk.Var(TEXT("GhostAnimTime")) + Tk.Param(TEXT("InDeltaTime")));
            FK2Val MaxF     = MaxInt(Tk, Tk.Var(TEXT("GhostFrames")), Tk.Int(1));
            FK2Val SafeCols = MaxInt(Tk, Tk.Var(TEXT("GhostCols")),   Tk.Int(1));
            FK2Val Fr       = FloorFloat(Tk, Tk.Var(TEXT("GhostAnimTime")) * Tk.Var(TEXT("GhostFPS"))) % MaxF;
            FK2Val Col      = Fr % SafeCols;
            FK2Val Row      = Fr / SafeCols;
            Tk.CallOn(Tk.Var(TEXT("ImgSoulGhost")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), {
                FK2Arg::Named(TEXT("Translation"), MakeVector2D(Tk,
                    IntToFloat(Tk, Col) * -720.0f,
                    IntToFloat(Tk, Row) * -720.0f)),
            });
        });
        Tk.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (UUserWidget* CDO = Cast<UUserWidget>(WBP->GeneratedClass->GetDefaultObject())) {
        CDO->bIsFocusable = true;
        if (FBoolProperty* PClose = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bHandleCloseCommand"))) {
            PClose->SetPropertyValue_InContainer(CDO, true);
        }
        if (FBoolProperty* PDown = FindFProperty<FBoolProperty>(WBP->GeneratedClass, TEXT("bResolutionDownscaleWhenOpen"))) {
            PDown->SetPropertyValue_InContainer(CDO, false);
        }
    }
    if (!FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return WBP;
}

bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeSoulReplaceHUD");
        return false;
    }

    UTexture2D* ObiNormL = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiFocL  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L"));
    UTexture2D* ObiNormR = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* ObiFocR  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R"));

    FK2Diag Diag;
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SendInspectHand"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), FK2Emitter::PinName()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            if (BridgeClass->FindFunctionByName(TEXT("Server_SetSoulInspectHandState"))) {
                F.CallOn(Br, BridgeClass, TEXT("Server_SetSoulInspectHandState"), {
                    FK2Arg::Named(TEXT("GestureId"), F.Param(TEXT("GestureId"))),
                });
            }
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SendSoulInteractLock"), Diag, {
            FK2ParamSpec::In(TEXT("bLocked"), FK2Emitter::PinBool()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            if (BridgeClass->FindFunctionByName(TEXT("Server_SetSoulInteractLock"))) {
                F.CallOn(Br, BridgeClass, TEXT("Server_SetSoulInteractLock"), {
                    FK2Arg::Named(TEXT("bLocked"), F.Param(TEXT("bLocked"))),
                });
            }
        });
        F.End();
    }

    // 1. CloseReplaceModal() with movement/drunk unlock, WindowManager close, and cursor/input-mode guard
    {
        if (UEdGraph* OldClose = FK2Emitter::FindFunctionGraphByName(WBP, TEXT("CloseReplaceModal"))) {
            FBlueprintEditorUtils::RemoveGraph(WBP, OldClose);
        }
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        ClearSelfTimer(F, TEXT("OnAbsorbAnimFinished"));
        F.SelfCall(TEXT("StopFlashbackMist"));
        F.Set(TEXT("PendingSpotIndex"),   -1);
        F.Set(TEXT("PendingSoulRow"),     FName(NAME_None));
        F.Set(TEXT("bModalVisible"),      false);
        F.Set(TEXT("bAbsorbAnimPlaying"), false);
        SetWidgetVisibility(F, TEXT("ModalOverlay"),      ESlateVisibility::Collapsed);
        SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Collapsed);
        F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
            F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
        });
        F.SelfCall(TEXT("SendSoulInteractLock"), { FK2Arg::Named(TEXT("bLocked"), F.Bool(false)) });

        FK2Val WinMgr = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WinMgr.IsValidObj(), [&] {
            F.If(F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), { F.Self() }), [&] {
                F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("CloseWindow"), { F.Self() });
            });
        });

        F.Local(TEXT("bSeated"),     F.Bool(false));
        F.Local(TEXT("bKeepCursor"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            F.If(F.ExtGet(Br, BridgeClass, TEXT("RepIsSeatedAtCounter")), [&] {
                F.Set(TEXT("bSeated"),     true);
                F.Set(TEXT("bKeepCursor"), true);
            });
            F.If(F.ExtGet(Br, BridgeClass, TEXT("bWasSession7HudCursorActive")), [&] {
                F.Set(TEXT("bKeepCursor"), true);
            });
        });
        F.If(WinMgr.IsValidObj(), [&] {
            F.If(F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen")), [&] {
                F.Set(TEXT("bKeepCursor"), true);
            });
        });
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.If(PC.IsValidObj(), [&] {
            F.If(!F.Var(TEXT("bSeated")), [&] {
                F.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreMoveInput"));
                F.CallOn(PC, AController::StaticClass(), TEXT("ResetIgnoreLookInput"));
            });
            F.If(!F.Var(TEXT("bKeepCursor")), [&] {
                F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
                F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), {
                    FK2Arg::Named(TEXT("PlayerController"), PC),
                });
            });
        });
        F.End();
    }

    // 2. FinishAbsorbAnim(bSkipped): unlocks movement & closes window after PraySoul finishes or LMB skip
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("FinishAbsorbAnim"), Diag, {
            FK2ParamSpec::In(TEXT("bSkipped"), FK2Emitter::PinBool()),
        });
        F.If(F.Var(TEXT("bAbsorbAnimPlaying")), [&] {
            F.Set(TEXT("bAbsorbAnimPlaying"), false);
            ClearSelfTimer(F, TEXT("OnAbsorbAnimFinished"));
            SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Collapsed);
            F.If(F.Param(TEXT("bSkipped")), [&] {
                F.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), F.Name(NAME_None)) });
            });
            F.SelfCall(TEXT("CloseReplaceModal"));
        });
        F.End();
    }

    // 3. HandleCancelOrEscape(): Refuse if modal open; skip PraySoul, NEVER skip story flashback mist!
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleCancelOrEscape"), Diag);
        F.If(!F.Var(TEXT("bFlashbackActive")), [&] {
            F.IfElse(F.Var(TEXT("bAbsorbAnimPlaying")), [&] {
                F.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), F.Bool(true)) });
            }, [&] {
                F.If(F.Var(TEXT("bModalVisible")), [&] {
                    F.SelfCall(TEXT("CloseReplaceModal"));
                    F.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("ChoiceNo_L"))) });
                });
            });
        });
        F.End();
    }

    // 4. HandleSlotClicked(SlotIndex): keeps movement locked during trimmed PraySoul (2.95s) with LMB skip catcher
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleSlotClicked"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIndex"), FK2Emitter::PinInt()),
        });
        F.Local(TEXT("Spot"), F.Var(TEXT("PendingSpotIndex")));
        F.Local(TEXT("Row"),  F.Var(TEXT("PendingSoulRow")));
        F.Set(TEXT("PendingSpotIndex"), -1);
        F.Set(TEXT("PendingSoulRow"),   FName(NAME_None));
        F.Set(TEXT("bModalVisible"),    false);
        SetWidgetVisibility(F, TEXT("ModalOverlay"), ESlateVisibility::Collapsed);
        F.IfElse(F.Var(TEXT("Spot")) >= 0, [&] {
            FK2Val R = F.Var(TEXT("Row"));
            FK2Val IsStory = F.BoolOr(F.BoolOr(R == F.Name(TEXT("DA_Soul_Unique_Lust01")), R == F.Name(TEXT("DA_Soul_Special_Silver01"))),
                                      F.BoolOr(R == F.Name(TEXT("DA_Soul_Special_Gold01")), StringContains(F, NameToString(F, R), F.Str(TEXT("Rose")))));
            F.IfElse(IsStory, [&] {
                // Story flashback starts ONLY after server confirms purchase via Client_NotifySoulAbsorbed (fail-safe 4.2s)
                F.Set(TEXT("bAbsorbAnimPlaying"), true);
                SetSelfTimer(F, TEXT("OnAbsorbAnimFinished"), F.Float(4.20f), false);
            }, [&] {
                FK2Val SConf = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Confess.SW_DGR_Soul_Confess")), USoundBase::StaticClass());
                F.If(SConf.IsValidObj(), [&] {
                    F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                        FK2Arg::Named(TEXT("Sound"), SConf),
                        FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(1.0f)),
                    });
                });
                F.Set(TEXT("bAbsorbAnimPlaying"), true);
                SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Visible);
                SetSelfTimer(F, TEXT("OnAbsorbAnimFinished"), F.Float(2.95f), false);
                F.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("PraySoul"))) });
            });
            F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
                if (BridgeClass->FindFunctionByName(TEXT("Server_ReplaceSoulSlot"))) {
                    F.CallOn(Br, BridgeClass, TEXT("Server_ReplaceSoulSlot"), {
                        FK2Arg::Named(TEXT("SpotIndex"), F.Var(TEXT("Spot"))),
                        FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("SlotIndex"))),
                        FK2Arg::Named(TEXT("ExpectedSoulRow"), F.Var(TEXT("Row"))),
                    });
                }
            });
        }, [&] {
            F.SelfCall(TEXT("CloseReplaceModal"));
        });
        F.End();
    }

    // 5. WindowWidget ESC overrides: ReceiveCanCloseWindow, OnKeyDown, ReceiveCloseCommand
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(WBP, UWindowWidget::StaticClass(), TEXT("ReceiveCanCloseWindow"), Diag);
        F.Return(!F.BoolOr(F.Var(TEXT("bModalVisible")), F.Var(TEXT("bAbsorbAnimPlaying"))));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(WBP, UUserWidget::StaticClass(), TEXT("OnKeyDown"), Diag);
        FK2Val KeyVal = F.Call(UKismetInputLibrary::StaticClass(), TEXT("GetKey"), {
            FK2Arg::Named(TEXT("Input"), F.Param(TEXT("InKeyEvent"))),
        });
        FK2Val IsEsc = F.Call(UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), { KeyVal, F.Key(TEXT("Escape")) });
        F.If(IsEsc, [&] {
            F.SelfCall(TEXT("HandleCancelOrEscape"));
            F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Handled")));
        });
        F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Unhandled")));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("ReceiveCloseCommand"), Diag);
        Ev.Call(UWindowWidget::StaticClass(), TEXT("ConsumeCommand"));
        Ev.SelfCall(TEXT("HandleCancelOrEscape"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("OnClosed"), Diag);
        Ev.If(Ev.BoolOr(Ev.Var(TEXT("bModalVisible")), Ev.Var(TEXT("bAbsorbAnimPlaying"))), [&] {
            Ev.SelfCall(TEXT("CloseReplaceModal"));
        });
        Ev.End();
    }

    // 6. Obi hover/unhover, click, timer & LMB skip events
    auto EmitHoverEv = [&](const TCHAR* EvName, const TCHAR* ImgVar, UTexture2D* Tex, const TCHAR* Gesture, bool bGuardVis) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        if (Tex) {
            Ev.CallOn(Ev.Var(ImgVar), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                Ev.Obj(Tex, UTexture2D::StaticClass()), Ev.Bool(false),
            });
        }
        auto Send = [&] { Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(Gesture)) }); };
        if (bGuardVis) Ev.If(Ev.Var(TEXT("bModalVisible")), Send);
        else Send();
        Ev.End();
    };
    EmitHoverEv(TEXT("OnLeftHovered"),    TEXT("ImgObiLeft"),  ObiFocL,  TEXT("ChoiceHover_L"),   false);
    EmitHoverEv(TEXT("OnLeftUnhovered"),  TEXT("ImgObiLeft"),  ObiNormL, TEXT("ChoiceIdle_Both"), true);
    EmitHoverEv(TEXT("OnRightHovered"),   TEXT("ImgObiRight"), ObiFocR,  TEXT("ChoiceHover_R"),   false);
    EmitHoverEv(TEXT("OnRightUnhovered"), TEXT("ImgObiRight"), ObiNormR, TEXT("ChoiceIdle_Both"), true);

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnConfirmAbsorbClicked"), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(-1)) }); Ev.End();
    }
    for (int32 i = 0; i < 7; ++i) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, *FString::Printf(TEXT("OnSlotBtnClicked%d"), i), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(i)) }); Ev.End();
    }
    { FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnCancelClicked"), Diag); Ev.SelfCall(TEXT("HandleCancelOrEscape")); Ev.End(); }
    { FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnAbsorbAnimFinished"), Diag); Ev.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), Ev.Bool(false)) }); Ev.End(); }
    { FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnSkipAbsorbClicked"), Diag); Ev.If(!Ev.Var(TEXT("bFlashbackActive")), [&] { Ev.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), Ev.Bool(true)) }); }); Ev.End(); }
    EmitFlashbackMistTickEvents(WBP, Diag);
    {
        FK2Builder C = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Infra::EmitConstructFonts(C, {
            { TEXT("TxtTitle"), 24 }, { TEXT("TxtSoulDesc"), 17 },
            { TEXT("TxtShortEffect"), 19 }, { TEXT("TxtIncomingSoul"), 15 }, { TEXT("TxtCoinsInfo"), 15 },
            { TEXT("TxtCancel"), 26 }, { TEXT("TxtConfirmAbsorb"), 26 }, { TEXT("TxtAbsorbPrice"), 22 },
            { TEXT("TxtReplaceHeader"), 16 }, { TEXT("TxtReplacePrice"), 16 },
            { TEXT("TxtSlot0"), 16 }, { TEXT("TxtSlot1"), 16 }, { TEXT("TxtSlot2"), 16 },
            { TEXT("TxtSlot3"), 16 }, { TEXT("TxtSlot4"), 16 }, { TEXT("TxtSlot5"), 16 }, { TEXT("TxtSlot6"), 16 },
        }, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        C.BindDelegate(C.Var(TEXT("BtnSkipAbsorbAnim")), UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnSkipAbsorbClicked"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),         UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnCancelClicked"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),         UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnLeftHovered"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),         UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnLeftUnhovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")),  UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnConfirmAbsorbClicked"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")),  UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnRightHovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")),  UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnRightUnhovered"));
        for (int32 i = 0; i < 7; ++i) {
            C.BindDelegate(C.Var(*FString::Printf(TEXT("BtnSlot%d"), i)), UButton::StaticClass(), TEXT("OnClicked"),
                           *FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
        }
        C.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
