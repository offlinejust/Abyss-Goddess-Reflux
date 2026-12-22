#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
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
#include "Components/SceneComponent.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "K2Node_MakeStruct.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetInputLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "WidgetBlueprint.h"
#include "WindowWidget.h"

namespace DGRPlayerHUD {

namespace Detail {

inline UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Default, int32 FontSize = 15, UFont* NativeFont = nullptr) {
    UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    TB->bIsVariable = true;
    TB->SetText(FText::FromString(Default));
    FSlateFontInfo F = TB->Font;
    if (NativeFont) F.FontObject = NativeFont;
    F.Size = FontSize;
    TB->SetFont(F);
    TB->SetColorAndOpacity(FSlateColor(FLinearColor::White));
    return TB;
}

inline UButton* MakeButtonWithLabel(UWidgetTree* Tree, FName BtnName, FName TxtName, const TCHAR* Label, int32 FontSize = 15, UFont* NativeFont = nullptr) {
    UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
    Btn->bIsVariable = true;
    Btn->SetBackgroundColor(FLinearColor(0.24f, 0.14f, 0.34f, 0.96f));
    FButtonStyle Style = Btn->WidgetStyle;
    Style.Normal.TintColor = FSlateColor(FLinearColor(0.24f, 0.14f, 0.34f, 0.96f));
    Style.Hovered.TintColor = FSlateColor(FLinearColor(0.42f, 0.24f, 0.58f, 1.0f));
    Style.Pressed.TintColor = FSlateColor(FLinearColor(0.16f, 0.08f, 0.24f, 1.0f));
    Style.Disabled.TintColor = FSlateColor(FLinearColor(0.12f, 0.10f, 0.16f, 0.85f));
    Style.NormalPadding = FMargin(14.0f, 7.0f);
    Style.PressedPadding = FMargin(14.0f, 8.0f, 14.0f, 6.0f);
    Btn->SetStyle(Style);
    UTextBlock* TB = MakeText(Tree, TxtName, Label, FontSize, NativeFont);
    Btn->AddChild(TB);
    return Btn;
}

inline UEdGraphNode* WireSetImgFromPath(UEdGraph* G, const TCHAR* ImgVarName, UEdGraphPin* PathStrPin,
                                        int32 X, int32 Y, UEdGraphNode* Prev,
                                        FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* LenP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, Y + 140);
    DGRBP::Connect(PathStrPin, LenP->FindPin(TEXT("S")));
    UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 140, Y + 140);
    DGRBP::Connect(LenP->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
    Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 280, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(Gt0->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_DynamicCast* CastTex = DGRBP::AddSoftLoadObject(G, PathStrPin, UTexture2D::StaticClass(), X + 480, Y - 40, Br, UEdGraphSchema_K2::PN_Then);
    UK2Node_VariableGet* GetImg = DGRBP::AddVarGet(G, ImgVarName, X + 1320, Y + 100);
    UK2Node_CallFunction* SetBr = DGRBP::AddCall(G, UImage::StaticClass(), TEXT("SetBrushFromTexture"), X + 1420, Y - 40);
    DGRBP::Connect(GetImg->FindPin(ImgVarName), SetBr->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(CastTex->GetCastResultPin(), SetBr->FindPin(TEXT("Texture")));
    SetBr->FindPin(TEXT("bMatchSize"))->DefaultValue = TEXT("false");
    DGRBP::Exec(CastTex, SetBr);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 1740, Y);
    DGRBP::Exec(SetBr, Merge);
    DGRBP::Exec(CastTex, Merge, UEdGraphSchema_K2::PN_CastFailed);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* WireSetEnabled(UEdGraph* G, const TCHAR* WidgetVar, UEdGraphPin* CondPin,
                                    int32 X, int32 Y, UEdGraphNode* Prev,
                                    FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, WidgetVar, X, Y + 100);
    UK2Node_CallFunction* CallEn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetIsEnabled"), X + 140, Y);
    DGRBP::Connect(GetW->FindPin(WidgetVar), CallEn->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(CondPin, CallEn->FindPin(TEXT("bInIsEnabled")));
    if (Prev) DGRBP::Exec(Prev, CallEn, PrevPin);
    return CallEn;
}

inline UEdGraphNode* WireSetVis(UEdGraph* G, const TCHAR* WidgetVar, ESlateVisibility Vis,
                                int32 X, int32 Y, UEdGraphNode* Prev,
                                FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, WidgetVar, X, Y + 100);
    UK2Node_CallFunction* CallV = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), X + 140, Y);
    DGRBP::Connect(GetW->FindPin(WidgetVar), CallV->FindPin(UEdGraphSchema_K2::PN_Self));
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    CallV->FindPin(TEXT("InVisibility"))->DefaultValue = VisEnum->GetNameStringByValue(static_cast<int64>(Vis));
    if (Prev) DGRBP::Exec(Prev, CallV, PrevPin);
    return CallV;
}

inline UEdGraphNode* WireSetVisCond(UEdGraph* G, const TCHAR* WidgetVar, UEdGraphPin* CondPin,
                                    ESlateVisibility TrueVis, ESlateVisibility FalseVis,
                                    int32 X, int32 Y, UEdGraphNode* Prev,
                                    FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(CondPin, Br->GetConditionPin());
    UEdGraphNode* TNode = WireSetVis(G, WidgetVar, TrueVis, X + 200, Y - 60, Br, UEdGraphSchema_K2::PN_Then);
    UEdGraphNode* FNode = WireSetVis(G, WidgetVar, FalseVis, X + 200, Y + 60, Br, UEdGraphSchema_K2::PN_Else);
    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 520, Y);
    DGRBP::Exec(TNode, Merge);
    DGRBP::Exec(FNode, Merge);
    return Merge;
}

inline UEdGraphNode* WirePlayClickSE(UEdGraph* G, const TCHAR* SoundPath, int32 X, int32 Y,
                                     UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* Lit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X, Y + 140);
    Lit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
    Lit->FindPin(TEXT("A"))->DefaultValue = SoundPath;
    Lit->FindPin(TEXT("B"))->DefaultValue = SoundPath;
    return DGRBP::AddPlaySound2DByPath(G, Lit->GetReturnValuePin(), X + 160, Y, Prev, PrevPin);
}

inline UEdGraphNode* WireBindButtonDelegate(UEdGraph* EG, const TCHAR* BtnVar, const TCHAR* DelegateProp,
                                            const TCHAR* EventFuncName, int32 X, int32 Y, UEdGraphNode* Prev,
                                            FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetBtn = DGRBP::AddVarGet(EG, BtnVar, X, Y + 120);
    UK2Node_CreateDelegate* Del = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, X + 80, Y - 110);
    Del->SelectedFunctionName = FName(EventFuncName);
    Del->AllocateDefaultPins();
    UK2Node_AddDelegate* Bind = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, X + 280, Y);
    Bind->SetFromProperty(UButton::StaticClass()->FindPropertyByName(DelegateProp), false, UButton::StaticClass());
    Bind->AllocateDefaultPins();
    DGRBP::Connect(GetBtn->FindPin(BtnVar), Bind->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(Del->GetDelegateOutPin(), Bind->GetDelegatePin());
    if (Prev) DGRBP::Exec(Prev, Bind, PrevPin);
    return Bind;
}

} // namespace Detail

// ============================================================================
// W_DGR_PlayerHUD (UWindowWidget via UWindowManager)
// Minimalist UI per INTENT.md (AMENDMENT 9):
//   - NO TopBar, NO duplicate player status row, NO 2D glass cards!
//   - 3 invisible 3D-projected hitboxes (BtnGlass0..2) over physical shot glasses
//     for direct hover ring + lift animation + click!
//   - Contextual overlays (BoxCoinFlip in Phase 4, BoxSuggestRule in Phase 10)
//   - Compact bottom strip: short phase hint, hand cards (Phase 3 only),
//     and ONLY the buttons relevant to the current phase.
// ============================================================================
inline UWidgetBlueprint* BuildPlayerHUDSkeleton(FString& OutErr) {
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
    auto Txt = [&](FName Name, const TCHAR* Default, int32 FontSize = 15) -> UTextBlock* {
        return Detail::MakeText(T, Name, Default, FontSize, NativeFont);
    };
    auto BtnLbl = [&](FName BtnName, FName TxtName, const TCHAR* Label, int32 FontSize = 15) -> UButton* {
        return Detail::MakeButtonWithLabel(T, BtnName, TxtName, Label, FontSize, NativeFont);
    };

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    T->RootWidget = Root;

    // Single full-screen transparent world-pick catcher (behind UI panels!) for resolution-independent 3D raycast clicking
    {
        UButton* PickBtn = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnWorldPickCatcher"));
        PickBtn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        FButtonStyle InvsStyle;
        FSlateBrush EmptyBrush;
        EmptyBrush.DrawAs = ESlateBrushDrawType::Image;
        EmptyBrush.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        InvsStyle.Normal = EmptyBrush;
        InvsStyle.Hovered = EmptyBrush;
        InvsStyle.Pressed = EmptyBrush;
        InvsStyle.Disabled = EmptyBrush;
        InvsStyle.NormalPadding = FMargin(0.0f);
        InvsStyle.PressedPadding = FMargin(0.0f);
        PickBtn->SetStyle(InvsStyle);
        PickBtn->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PickBtn)) {
            S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            S->SetOffsets(FMargin(0.0f));
        }
    }

    auto PlaceBorder = [&](FName Name, const FAnchors& Anch, const FMargin& Off, const FVector2D& Align, const FLinearColor& Col) -> UBorder* {
        UBorder* B = T->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        B->SetBrushColor(Col);
        B->SetPadding(FMargin(14.0f, 10.0f));
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(B)) {
            S->SetAnchors(Anch);
            S->SetOffsets(Off);
            S->SetAlignment(Align);
            S->SetAutoSize(true);
        }
        return B;
    };

    // Contextual CoinFlip stop button (visible ONLY in Phase 4)
    UBorder* BoxCoin = PlaceBorder(TEXT("BoxCoinFlip"),
        FAnchors(0.5f, 0.80f, 0.5f, 0.80f), FMargin(0.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.10f, 0.04f, 0.16f, 0.90f));
    BoxCoin->SetVisibility(ESlateVisibility::Collapsed);
    BoxCoin->AddChild(BtnLbl(TEXT("BtnStopCoin"), TEXT("TxtStopCoin"), TEXT("STOP [Space]"), 18));

    // Contextual SuggestRule overlay (visible ONLY in Phase 10)
    UBorder* BoxRule = PlaceBorder(TEXT("BoxSuggestRule"),
        FAnchors(0.5f, 0.72f, 0.5f, 0.72f), FMargin(0.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.12f, 0.05f, 0.18f, 0.94f));
    BoxRule->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* RuleV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RuleBox"));
    BoxRule->AddChild(RuleV);
    UTextBlock* TxtSug = Txt(TEXT("TxtSuggestedRule"), TEXT(""), 18);
    TxtSug->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.84f, 0.42f, 1.0f)));
    TxtSug->SetJustification(ETextJustify::Center);
    RuleV->AddChildToVerticalBox(TxtSug);
    UTextBlock* TxtSugDesc = Txt(TEXT("TxtSuggestedRuleDesc"), TEXT(""), 14);
    TxtSugDesc->SetAutoWrapText(true);
    TxtSugDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* DS = RuleV->AddChildToVerticalBox(TxtSugDesc)) {
        DS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f));
    }
    UHorizontalBox* RuleBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRuleBtns"));
    if (UHorizontalBoxSlot* S1 = RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnAcceptRule"), TEXT("TxtAcceptRule"), TEXT("Accept"), 15))) {
        S1->SetPadding(FMargin(6.0f, 0.0f));
    }
    if (UHorizontalBoxSlot* S2 = RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnRerollRule"), TEXT("TxtRerollRule"), TEXT("Change"), 15))) {
        S2->SetPadding(FMargin(6.0f, 0.0f));
    }
    if (UVerticalBoxSlot* RS = RuleV->AddChildToVerticalBox(RuleBtns)) {
        RS->SetHorizontalAlignment(HAlign_Center);
    }

    // Subtle tooltip pill shown ONLY while hovering or selecting a 3D card in Phase 3
    UBorder* CardTipB = PlaceBorder(TEXT("CardTooltipBox"),
        FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(0.0f, -94.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.04f, 0.025f, 0.08f, 0.88f));
    CardTipB->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* TipV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CardTipVBox"));
    CardTipB->AddChild(TipV);
    UTextBlock* TipTitle = Txt(TEXT("TxtCardTooltipTitle"), TEXT(""), 16);
    TipTitle->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.36f, 1.0f)));
    TipTitle->SetJustification(ETextJustify::Center);
    TipV->AddChildToVerticalBox(TipTitle);
    UTextBlock* TipDesc = Txt(TEXT("TxtCardTooltipDesc"), TEXT(""), 13);
    TipDesc->SetAutoWrapText(true);
    TipDesc->SetJustification(ETextJustify::Center);
    if (UVerticalBoxSlot* TDS = TipV->AddChildToVerticalBox(TipDesc)) {
        TDS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
    }

    // Minimalist Bottom Panel: short phase hint + context-filtered buttons (cards are in-world 3D fan!)
    UBorder* BotB = PlaceBorder(TEXT("BottomPanel"),
        FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(0.0f, -14.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.03f, 0.02f, 0.06f, 0.78f));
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
    if (UVerticalBoxSlot* AS = BotV->AddChildToVerticalBox(RowA)) {
        AS->SetHorizontalAlignment(HAlign_Center);
    }
    auto AddActionBtn = [&](UButton* B) {
        if (UHorizontalBoxSlot* HS = RowA->AddChildToHorizontalBox(B)) {
            HS->SetPadding(FMargin(6.0f, 0.0f));
        }
    };
    AddActionBtn(BtnLbl(TEXT("BtnPlayBoard"),    TEXT("TxtPlayBoard"),    TEXT("Play")));
    // Reroll button with embedded Hell Coin icon + gold cost number
    {
        UButton* RrBtn = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnRerollBoard"));
        RrBtn->bIsVariable = true;
        RrBtn->SetBackgroundColor(FLinearColor(0.24f, 0.14f, 0.34f, 0.96f));
        FButtonStyle RrStyle = RrBtn->WidgetStyle;
        RrStyle.Normal.TintColor = FSlateColor(FLinearColor(0.24f, 0.14f, 0.34f, 0.96f));
        RrStyle.Hovered.TintColor = FSlateColor(FLinearColor(0.42f, 0.24f, 0.58f, 1.0f));
        RrStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.16f, 0.08f, 0.24f, 1.0f));
        RrStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.12f, 0.10f, 0.16f, 0.85f));
        RrStyle.NormalPadding = FMargin(14.0f, 7.0f);
        RrStyle.PressedPadding = FMargin(14.0f, 8.0f, 14.0f, 6.0f);
        RrBtn->SetStyle(RrStyle);
        UHorizontalBox* RrRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRerollBtn"));
        UTextBlock* RrLbl = Txt(TEXT("TxtRerollBoard"), TEXT("Замена"), 15);
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(RrLbl)) {
            S->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
            S->SetVerticalAlignment(VAlign_Center);
        }
        USizeBox* RrCoinSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxRerollCoinIcon"));
        RrCoinSB->SetWidthOverride(22.0f);
        RrCoinSB->SetHeightOverride(22.0f);
        RrCoinSB->Clipping = EWidgetClipping::ClipToBounds;
        UImage* RrCoinImg = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgRerollCoinIcon"));
        RrCoinImg->SetBrushSize(FVector2D(22.0f, 22.0f));
        RrCoinImg->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        RrCoinImg->RenderTransform.Scale = FVector2D(1.90f, 1.90f);
        if (UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"))) {
            RrCoinImg->SetBrushFromTexture(CoinTex, false);
        }
        RrCoinSB->SetContent(RrCoinImg);
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(RrCoinSB)) {
            S->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 0.0f));
            S->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* RrCost = Txt(TEXT("TxtRerollCost"), TEXT("10"), 15);
        RrCost->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.86f, 0.24f, 1.0f)));
        if (UHorizontalBoxSlot* S = RrRow->AddChildToHorizontalBox(RrCost)) {
            S->SetVerticalAlignment(VAlign_Center);
        }
        RrBtn->AddChild(RrRow);
        AddActionBtn(RrBtn);
    }
    AddActionBtn(BtnLbl(TEXT("BtnProceedGlass"), TEXT("TxtProceedGlass"), TEXT("Pick a Shot")));
    {
        UButton* DiscBtn = BtnLbl(TEXT("BtnConfirmDiscard"), TEXT("TxtConfirmDiscard"), TEXT("Сбросить"));
        DiscBtn->SetBackgroundColor(FLinearColor(0.58f, 0.12f, 0.16f, 0.96f));
        DiscBtn->SetVisibility(ESlateVisibility::Collapsed);
        AddActionBtn(DiscBtn);
    }
    AddActionBtn(BtnLbl(TEXT("BtnStandUp"),      TEXT("TxtStandUp"),      TEXT("Stand Up [ESC]")));
    AddActionBtn(BtnLbl(TEXT("BtnStopGame"),     TEXT("TxtStopGame"),     TEXT("Stop Game")));

    // Stop Game Confirmation Modal (top Z-order child of RootCanvas, Collapsed by default)
    UBorder* BoxConfirm = PlaceBorder(TEXT("BoxConfirmStop"),
        FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FMargin(0.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 0.5f), FLinearColor(0.10f, 0.03f, 0.06f, 0.96f));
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
    if (UVerticalBoxSlot* CS = ConfirmV->AddChildToVerticalBox(TxtConfirm)) {
        CS->SetHorizontalAlignment(HAlign_Center);
    }
    UHorizontalBox* ConfirmBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowConfirmStopBtns"));
    if (UVerticalBoxSlot* CBS = ConfirmV->AddChildToVerticalBox(ConfirmBtns)) {
        CBS->SetHorizontalAlignment(HAlign_Center);
        CBS->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
    }
    UButton* BtnYes = BtnLbl(TEXT("BtnConfirmStopYes"), TEXT("TxtConfirmStopYes"), TEXT("Да"), 16);
    BtnYes->SetBackgroundColor(FLinearColor(0.72f, 0.14f, 0.22f, 1.0f));
    if (UHorizontalBoxSlot* YS = ConfirmBtns->AddChildToHorizontalBox(BtnYes)) {
        YS->SetPadding(FMargin(10.0f, 0.0f));
    }
    UButton* BtnNo = BtnLbl(TEXT("BtnConfirmStopNo"), TEXT("TxtConfirmStopNo"), TEXT("Нет"), 16);
    if (UHorizontalBoxSlot* NS = ConfirmBtns->AddChildToHorizontalBox(BtnNo)) {
        NS->SetPadding(FMargin(10.0f, 0.0f));
    }

    TArray<UWidget*> AllWidgets;
    T->GetAllWidgets(AllWidgets);
    for (UWidget* W : AllWidgets) {
        if (!W) continue;
        W->bIsVariable = true;
        if (UButton* B = Cast<UButton>(W)) {
            B->IsFocusable = false;
        }
    }

    // Variables
    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("CachedBarCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("SelectedCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("PendingTwoHandsGlass0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("LocalHoveredGlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("LocalHoveredCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("LocalHandLen"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bGlassPickActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bCardPickActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bDiscardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("DiscardRequiredCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("SelectedDiscardIndices"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""));
    DGRBP::AddVariable(WBP, TEXT("DiscardMarkedMask"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("CachedHandLimitExceededText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Превышен лимит руки"));
    DGRBP::AddVariable(WBP, TEXT("bEscStandUpPending"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bConfirmStopOpen"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("TickBestIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("TickBestDist"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("999.0"));
    DGRBP::AddVariable(WBP, TEXT("CachedBattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bLastVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("RefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // Forward-declare RefreshFromBattleState, UpdateCardTooltip & HandleGlassClicked signatures (zero call-order warnings!)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("RefreshFromBattleState"), Entry);
        Entry->CreateUserDefinedPin(TEXT("InBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("InGM"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("InCore"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);

        UK2Node_FunctionEntry* TipEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("UpdateCardTooltip"), TipEntry);

        UK2Node_FunctionEntry* GClickEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("HandleGlassClicked"), GClickEntry);
        GClickEntry->CreateUserDefinedPin(TEXT("GlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_FunctionEntry* RayEntry = nullptr;
        UEdGraph* RayG = DGRBP::AddFunctionGraph(WBP, TEXT("RaycastWorldTargets"), RayEntry);
        UK2Node_FunctionResult* RayRes = DGRBP::SpawnNode<UK2Node_FunctionResult>(RayG, 320, 0);
        if (!RayRes->FindPin(UEdGraphSchema_K2::PN_Execute)) RayRes->AllocateDefaultPins();
        if (UEdGraphPin* OG = RayRes->CreateUserDefinedPin(TEXT("OutGlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input)) {
            OG->DefaultValue = TEXT("-1");
        }
        if (UEdGraphPin* OC = RayRes->CreateUserDefinedPin(TEXT("OutCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input)) {
            OC->DefaultValue = TEXT("-1");
        }
        (void)RayEntry;

        UK2Node_FunctionEntry* StopNoEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("HandleConfirmStopNoClicked"), StopNoEntry);
    }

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
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

inline bool FinalizePlayerHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP,
                              UBlueprint* CoreBP, UBlueprint* CoinBP, UBlueprint* BarCounterBP,
                              UBlueprint* LocBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !GMBP || !CoreBP || !CoinBP || !BarCounterBP || !LocBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerHUD");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* GMClass = GMBP->GeneratedClass;
    UClass* CoreClass = CoreBP->GeneratedClass;
    UClass* CoinClass = CoinBP->GeneratedClass;
    UClass* CounterClass = BarCounterBP->GeneratedClass;
    UClass* LocClass = LocBP->GeneratedClass;

    // 1. RefreshFromBattleState(InBridge, InGM, InCore)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("RefreshFromBattleState"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InBr = DGRBP::RequirePin(Entry, TEXT("InBridge"), OutErr);
        UEdGraphPin* InGM = DGRBP::RequirePin(Entry, TEXT("InGM"), OutErr);
        UEdGraphPin* InCr = DGRBP::RequirePin(Entry, TEXT("InCore"), OutErr);
        if (!InBr || !InGM || !InCr) return false;

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Phase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Hint"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Overflow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_InDiscard"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 200, 0);
        DGRBP::Connect(InBr, CastBr->GetCastSourcePin());
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 440, 0);
        DGRBP::Connect(InGM, CastGM->GetCastSourcePin());
        UK2Node_DynamicCast* CastCr = DGRBP::AddCast(G, CoreClass, 680, 0);
        DGRBP::Connect(InCr, CastCr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr); DGRBP::Exec(CastBr, CastGM); DGRBP::Exec(CastGM, CastCr);

        auto GetCoreVar = [&](const TCHAR* Name, int32 OX, int32 OY) {
            UK2Node_VariableGet* N = DGRBP::AddVarGet(G, Name, OX, OY, CoreClass);
            DGRBP::Connect(CastCr->GetCastResultPin(), N->FindPin(UEdGraphSchema_K2::PN_Self));
            return N->FindPin(Name);
        };
        auto GetBrVar = [&](const TCHAR* Name, int32 OX, int32 OY) {
            UK2Node_VariableGet* N = DGRBP::AddVarGet(G, Name, OX, OY, BridgeClass);
            DGRBP::Connect(CastBr->GetCastResultPin(), N->FindPin(UEdGraphSchema_K2::PN_Self));
            return N->FindPin(Name);
        };
        auto Cat = [&](UEdGraphPin* A, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), OX, OY);
            DGRBP::Connect(A, N->FindPin(TEXT("A")));
            if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
            else N->FindPin(TEXT("B"))->DefaultValue = DefB;
            return N->GetReturnValuePin();
        };
        auto IntS = [&](UEdGraphPin* P, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), OX, OY);
            DGRBP::Connect(P, N->FindPin(TEXT("InInt")));
            return N->GetReturnValuePin();
        };

        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 900, 180, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetRA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ShouldVis = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1080, 140);
        DGRBP::Connect(GetBrVar(TEXT("RepIsSeatedAtCounter"), 900, 120), ShouldVis->FindPin(TEXT("A")));
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), ShouldVis->FindPin(TEXT("B")));

        UK2Node_VariableSet* IncRef = DGRBP::AddVarSet(G, TEXT("RefreshCount"), 920, 0);
        UK2Node_CallFunction* AddR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 780, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RefreshCount"), 640, -120)->FindPin(TEXT("RefreshCount")), AddR->FindPin(TEXT("A")));
        AddR->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        DGRBP::Connect(AddR->GetReturnValuePin(), IncRef->FindPin(TEXT("RefreshCount")));
        DGRBP::Exec(CastCr, IncRef);

        UK2Node_VariableSet* SetLV = DGRBP::AddVarSet(G, TEXT("bLastVisible"), 1140, 0);
        DGRBP::Connect(ShouldVis->GetReturnValuePin(), SetLV->FindPin(TEXT("bLastVisible")));
        DGRBP::Exec(IncRef, SetLV);

        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetLV, BrVis);
        DGRBP::Connect(ShouldVis->GetReturnValuePin(), BrVis->GetConditionPin());

        // Hidden path -> reset pick state, hide 3D card fan, close confirm modal & collapse self (Item 8)
        UK2Node_VariableSet* ClrCfm = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 1540, 220);
        ClrCfm->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrGPH = DGRBP::AddVarSet(G, TEXT("bGlassPickActive"), 1720, 220);
        ClrGPH->FindPin(TEXT("bGlassPickActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrCPH = DGRBP::AddVarSet(G, TEXT("bCardPickActive"), 1900, 220);
        ClrCPH->FindPin(TEXT("bCardPickActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrSelH = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2080, 220);
        ClrSelH->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* ClrHovH = DGRBP::AddVarSet(G, TEXT("LocalHoveredCardIdx"), 2260, 220);
        ClrHovH->FindPin(TEXT("LocalHoveredCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* ClrDMH = DGRBP::AddVarSet(G, TEXT("bDiscardMode"), 2260, 290);
        ClrDMH->FindPin(TEXT("bDiscardMode"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrDRH = DGRBP::AddVarSet(G, TEXT("DiscardRequiredCount"), 2260, 340);
        ClrDRH->FindPin(TEXT("DiscardRequiredCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ClrMaskH = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 2260, 390);
        ClrMaskH->FindPin(TEXT("DiscardMarkedMask"))->DefaultValue = TEXT("0");
        UK2Node_CallArrayFunction* ClrSelDH = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2260, 440);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 2100, 440)->FindPin(TEXT("SelectedDiscardIndices")), ClrSelDH->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(BrVis, ClrCfm, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrCfm, ClrGPH); DGRBP::Exec(ClrGPH, ClrCPH);
        DGRBP::Exec(ClrCPH, ClrSelH); DGRBP::Exec(ClrSelH, ClrHovH);
        DGRBP::Exec(ClrHovH, ClrDMH); DGRBP::Exec(ClrDMH, ClrDRH);
        DGRBP::Exec(ClrDRH, ClrMaskH); DGRBP::Exec(ClrMaskH, ClrSelDH);

        UK2Node_VariableGet* GetBCH = DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 2380, 340);
        UK2Node_DynamicCast* CastBCH = DGRBP::AddCast(G, CounterClass, 2460, 220);
        DGRBP::Connect(GetBCH->FindPin(TEXT("CachedBarCounter")), CastBCH->GetCastSourcePin());
        DGRBP::Exec(ClrSelDH, CastBCH);
        UK2Node_VariableSet* HideFanSeat = DGRBP::AddVarSet(G, TEXT("FanHasSeated"), 2700, 180, CounterClass);
        DGRBP::Connect(CastBCH->GetCastResultPin(), HideFanSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        HideFanSeat->FindPin(TEXT("FanHasSeated"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* ClrFanMaskH = DGRBP::AddCall(G, CounterClass, TEXT("SetCardDiscardMask"), 2800, 180);
        DGRBP::Connect(CastBCH->GetCastResultPin(), ClrFanMaskH->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrFanMaskH->FindPin(TEXT("Mask"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HideFanVis = DGRBP::AddCall(G, CounterClass, TEXT("UpdateCardFanVisuals"), 2980, 180);
        DGRBP::Connect(CastBCH->GetCastResultPin(), HideFanVis->FindPin(UEdGraphSchema_K2::PN_Self));
        HideFanVis->FindPin(TEXT("HoveredIdx"))->DefaultValue = TEXT("-1");
        HideFanVis->FindPin(TEXT("SelectedIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(CastBCH, HideFanSeat); DGRBP::Exec(HideFanSeat, ClrFanMaskH); DGRBP::Exec(ClrFanMaskH, HideFanVis);

        UK2Node_ExecutionSequence* AftFanH = DGRBP::AddSequence(G, 1, 3140, 220);
        DGRBP::Exec(HideFanVis, AftFanH);
        DGRBP::Exec(CastBCH, AftFanH, UEdGraphSchema_K2::PN_CastFailed);
        UEdGraphNode* HideCfm = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed, 3260, 220, AftFanH, TEXT("then_0"));
        UK2Node_CallFunction* HideSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3500, 220);
        HideSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(HideCfm, HideSelf);

        // Visible path -> SelfHitTestInvisible
        UK2Node_CallFunction* ShowSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 1580, 0);
        ShowSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
        DGRBP::Exec(BrVis, ShowSelf, UEdGraphSchema_K2::PN_Then);

        // Cache BattlePhase & reset selection on phase change
        UK2Node_VariableSet* SetLPh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Phase"), 1840, 0);
        DGRBP::Connect(GetCoreVar(TEXT("BattlePhase"), 1700, 120), SetLPh->FindPin(TEXT("L_Phase")));
        DGRBP::Exec(ShowSelf, SetLPh);

        UEdGraphPin* LPhPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Phase"), 1980, 140)->FindPin(TEXT("L_Phase"));
        UK2Node_CallFunction* PhChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 2120, 140);
        DGRBP::Connect(LPhPin, PhChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBattlePhase"), 1980, 200)->FindPin(TEXT("CachedBattlePhase")), PhChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrChg = DGRBP::AddBranch(G, 2280, 0);
        DGRBP::Exec(SetLPh, BrChg);
        DGRBP::Connect(PhChg->GetReturnValuePin(), BrChg->GetConditionPin());

        UK2Node_VariableSet* RstSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2480, -100);
        RstSel->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* Rst2H = DGRBP::AddVarSet(G, TEXT("PendingTwoHandsGlass0"), 2680, -100);
        Rst2H->FindPin(TEXT("PendingTwoHandsGlass0"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* SetCPh = DGRBP::AddVarSet(G, TEXT("CachedBattlePhase"), 2900, 0);
        DGRBP::Connect(LPhPin, SetCPh->FindPin(TEXT("CachedBattlePhase")));
        DGRBP::Exec(BrChg, RstSel, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RstSel, Rst2H);
        DGRBP::Exec(Rst2H, SetCPh);
        DGRBP::Exec(BrChg, SetCPh, UEdGraphSchema_K2::PN_Else);

        // Fetch localized strings once via GetBarMenuStrings("")
        UK2Node_CallFunction* Strs = DGRBP::AddCall(G, LocClass, TEXT("GetBarMenuStrings"), 3140, 0);
        Strs->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(SetCPh, Strs);

        UEdGraphNode* Cur = Strs;
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtPlayBoard"), Strs->FindPin(TEXT("PlayBoardLabel")), 3420, 0, Cur);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollBoard"), Strs->FindPin(TEXT("RerollBoardLabel")), 3660, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollCost"), IntS(GetBrVar(TEXT("RepRerollCost"), 3540, 200), 3680, 200), 3820, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtProceedGlass"), Strs->FindPin(TEXT("PickShotLabel")), 4060, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtConfirmDiscard"), Strs->FindPin(TEXT("DiscardBtn")), 4220, 0, Cur, TEXT("then_0"));
        UK2Node_VariableSet* CacheHLE = DGRBP::AddVarSet(G, TEXT("CachedHandLimitExceededText"), 4300, 0);
        DGRBP::Connect(Strs->FindPin(TEXT("HandLimitExceeded")), CacheHLE->FindPin(TEXT("CachedHandLimitExceededText")));
        DGRBP::Exec(Cur, CacheHLE, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStandUp"), Strs->FindPin(TEXT("StandUpLabel")), 4460, 0, CacheHLE);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopGame"), Strs->FindPin(TEXT("StopGameLabel")), 4700, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtConfirmStop"), Strs->FindPin(TEXT("ConfirmStopTitle")), 4860, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtConfirmStopYes"), Strs->FindPin(TEXT("ConfirmYesLabel")), 4940, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtConfirmStopNo"), Strs->FindPin(TEXT("ConfirmNoLabel")), 4980, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopCoin"), Strs->FindPin(TEXT("StopCoinLabel")), 5020, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtAcceptRule"), Strs->FindPin(TEXT("AcceptRuleLabel")), 5340, 0, Cur, TEXT("then_0"));
        UEdGraphPin* RuleRRWithCost = Cat(Cat(Cat(Strs->FindPin(TEXT("RerollRuleLabel")), nullptr, TEXT(" ("), 5520, 140), IntS(GetBrVar(TEXT("RepSuggestedChangeCost"), 5380, 200), 5500, 200), nullptr, 5640, 140), nullptr, TEXT(")"), 5780, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollRule"), RuleRRWithCost, 5660, 0, Cur, TEXT("then_0"));

        // Hand lengths & discard overflow calculation (BEFORE hint and button visibility!)
        auto ArrLenPin = [&](UEdGraphPin* Arr, int32 OX, int32 OY) {
            UK2Node_CallArrayFunction* L = DGRBP::AddArrayCall(G, TEXT("Array_Length"), OX, OY);
            DGRBP::Connect(Arr, L->FindPin(TEXT("TargetArray")));
            return L->GetReturnValuePin();
        };
        auto MinInt = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
            UK2Node_CallFunction* M = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), OX, OY);
            DGRBP::Connect(A, M->FindPin(TEXT("A"))); DGRBP::Connect(B, M->FindPin(TEXT("B")));
            return M->GetReturnValuePin();
        };
        UEdGraphPin* HC = GetBrVar(TEXT("RepHandCards"), 5600, 260);
        UEdGraphPin* HR = GetBrVar(TEXT("RepHandCardRanks"), 5600, 320);
        UEdGraphPin* HU = GetBrVar(TEXT("RepHandCanUse"), 5600, 380);
        UEdGraphPin* HS = GetBrVar(TEXT("RepHandSealed"), 5600, 440);
        UEdGraphPin* HLenPin = MinInt(
            ArrLenPin(HC, 5740, 260),
            MinInt(ArrLenPin(HR, 5740, 320), MinInt(ArrLenPin(HU, 5740, 380), ArrLenPin(HS, 5740, 440), 5880, 400), 6020, 340),
            6160, 280);
        UK2Node_VariableSet* SetHLen = DGRBP::AddVarSet(G, TEXT("LocalHandLen"), 5860, 0);
        DGRBP::Connect(HLenPin, SetHLen->FindPin(TEXT("LocalHandLen")));
        DGRBP::Exec(Cur, SetHLen, TEXT("then_0"));

        auto EqPh = [&](int32 Val, int32 OX, int32 OY = 160) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(LPhPin, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return E->GetReturnValuePin();
        };

        UK2Node_CallFunction* SafeLim = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 5980, 200);
        DGRBP::Connect(GetBrVar(TEXT("RepPlayerHandLimit"), 5840, 200), SafeLim->FindPin(TEXT("A")));
        SafeLim->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* SubOv = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 6120, 200);
        DGRBP::Connect(HLenPin, SubOv->FindPin(TEXT("A")));
        DGRBP::Connect(SafeLim->GetReturnValuePin(), SubOv->FindPin(TEXT("B")));
        UK2Node_CallFunction* ClampOv = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 6260, 200);
        DGRBP::Connect(SubOv->GetReturnValuePin(), ClampOv->FindPin(TEXT("A")));
        ClampOv->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetLOv = DGRBP::AddLocalVarSet(G, G, TEXT("L_Overflow"), 6020, 0);
        DGRBP::Connect(ClampOv->GetReturnValuePin(), SetLOv->FindPin(TEXT("L_Overflow")));
        DGRBP::Exec(SetHLen, SetLOv);

        UK2Node_CallFunction* OvGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 6400, 200);
        DGRBP::Connect(ClampOv->GetReturnValuePin(), OvGt0->FindPin(TEXT("A")));
        OvGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* InDiscAnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 6540, 200);
        DGRBP::Connect(EqPh(3, 6400, 140), InDiscAnd->FindPin(TEXT("A")));
        DGRBP::Connect(OvGt0->GetReturnValuePin(), InDiscAnd->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetLInD = DGRBP::AddLocalVarSet(G, G, TEXT("L_InDiscard"), 6200, 0);
        DGRBP::Connect(InDiscAnd->GetReturnValuePin(), SetLInD->FindPin(TEXT("L_InDiscard")));
        DGRBP::Exec(SetLOv, SetLInD);

        // If !L_InDiscard || L_Overflow != DiscardRequiredCount -> clear SelectedDiscardIndices & DiscardMarkedMask
        UK2Node_CallFunction* NotInD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 6680, 140);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InDiscard"), 6540, 140)->FindPin(TEXT("L_InDiscard")), NotInD->FindPin(TEXT("A")));
        UK2Node_CallFunction* OvDiff = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 6680, 200);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Overflow"), 6540, 260)->FindPin(TEXT("L_Overflow")), OvDiff->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 6540, 320)->FindPin(TEXT("DiscardRequiredCount")), OvDiff->FindPin(TEXT("B")));
        UK2Node_CallFunction* NeedClrD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6820, 170);
        DGRBP::Connect(NotInD->GetReturnValuePin(), NeedClrD->FindPin(TEXT("A")));
        DGRBP::Connect(OvDiff->GetReturnValuePin(), NeedClrD->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrClrD = DGRBP::AddBranch(G, 6420, 0);
        DGRBP::Exec(SetLInD, BrClrD);
        DGRBP::Connect(NeedClrD->GetReturnValuePin(), BrClrD->GetConditionPin());

        UK2Node_CallArrayFunction* ClrSD = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 6660, -100);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 6520, -100)->FindPin(TEXT("SelectedDiscardIndices")), ClrSD->FindPin(TEXT("TargetArray")));
        UK2Node_VariableSet* ClrMK = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 6860, -100);
        ClrMK->FindPin(TEXT("DiscardMarkedMask"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrClrD, ClrSD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrSD, ClrMK);

        UK2Node_CallFunction* ReqSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 7000, 180);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InDiscard"), 6860, 180)->FindPin(TEXT("L_InDiscard")), ReqSel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Overflow"), 6860, 240)->FindPin(TEXT("L_Overflow")), ReqSel->FindPin(TEXT("A")));
        ReqSel->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetDM = DGRBP::AddVarSet(G, TEXT("bDiscardMode"), 7100, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InDiscard"), 6960, 100)->FindPin(TEXT("L_InDiscard")), SetDM->FindPin(TEXT("bDiscardMode")));
        UK2Node_VariableSet* SetDR = DGRBP::AddVarSet(G, TEXT("DiscardRequiredCount"), 7300, 0);
        DGRBP::Connect(ReqSel->GetReturnValuePin(), SetDR->FindPin(TEXT("DiscardRequiredCount")));
        DGRBP::Exec(ClrMK, SetDM);
        DGRBP::Exec(BrClrD, SetDM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetDM, SetDR);

        UK2Node_IfThenElse* BrClrSelD = DGRBP::AddBranch(G, 7500, 0);
        DGRBP::Exec(SetDR, BrClrSelD);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_InDiscard"), 7360, 120)->FindPin(TEXT("L_InDiscard")), BrClrSelD->GetConditionPin());
        UK2Node_VariableSet* ClrSelD = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 7700, -80);
        ClrSelD->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrClrSelD, ClrSelD, UEdGraphSchema_K2::PN_Then);
        UK2Node_ExecutionSequence* AftDM = DGRBP::AddSequence(G, 1, 7900, 0);
        DGRBP::Exec(ClrSelD, AftDM);
        DGRBP::Exec(BrClrSelD, AftDM, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* LInDPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_InDiscard"), 7960, 260)->FindPin(TEXT("L_InDiscard"));
        UEdGraphPin* DiscSelLen = ArrLenPin(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 7800, 320)->FindPin(TEXT("SelectedDiscardIndices")), 7960, 320);

        // Short contextual phase hint (only what the player should do RIGHT NOW)
        UK2Node_CallFunction* SelGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 5960, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 5820, 200)->FindPin(TEXT("SelectedCardIdx")), SelGe0->FindPin(TEXT("A")));
        SelGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* P3Hint = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 6100, 200);
        DGRBP::Connect(SelGe0->GetReturnValuePin(), P3Hint->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Strs->FindPin(TEXT("HintPhase3Target")), P3Hint->FindPin(TEXT("A")));
        DGRBP::Connect(Strs->FindPin(TEXT("HintPhase3")), P3Hint->FindPin(TEXT("B")));

        UK2Node_CallFunction* P5Hint = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 6260, 260);
        DGRBP::Connect(GetCoreVar(TEXT("bTwoHandsActive"), 6100, 280), P5Hint->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Strs->FindPin(TEXT("HintPhase5TwoHands")), P5Hint->FindPin(TEXT("A")));
        DGRBP::Connect(Strs->FindPin(TEXT("HintPhase5")), P5Hint->FindPin(TEXT("B")));

        auto PickHint = [&](UEdGraphPin* Cond, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* DefB, int32 OX) {
            UK2Node_CallFunction* S = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), OX, 160);
            DGRBP::Connect(Cond, S->FindPin(TEXT("bPickA")));
            DGRBP::Connect(A, S->FindPin(TEXT("A")));
            if (B) DGRBP::Connect(B, S->FindPin(TEXT("B")));
            else S->FindPin(TEXT("B"))->DefaultValue = DefB;
            return S->GetReturnValuePin();
        };
        UEdGraphPin* DiscHintTxt = Cat(Cat(Cat(Cat(Strs->FindPin(TEXT("HandLimitExceeded")), nullptr, TEXT(" ("), 7520, 320), IntS(DiscSelLen, 7660, 340), nullptr, 7780, 320), nullptr, TEXT("/"), 7900, 320), Cat(IntS(DGRBP::AddLocalVarGet(G, G, TEXT("L_Overflow"), 7780, 380)->FindPin(TEXT("L_Overflow")), 7920, 380), nullptr, TEXT(")"), 8040, 380), nullptr, 8160, 320);
        UEdGraphPin* H10 = PickHint(EqPh(10, 6360, 320), Strs->FindPin(TEXT("HintPhase10")), nullptr, TEXT(""), 6480);
        UEdGraphPin* H5  = PickHint(EqPh(5, 6560, 320), P5Hint->GetReturnValuePin(), H10, nullptr, 6680);
        UEdGraphPin* H4  = PickHint(EqPh(4, 6760, 320), Strs->FindPin(TEXT("HintPhase4")), H5, nullptr, 6880);
        UEdGraphPin* H3  = PickHint(EqPh(3, 6960, 320), P3Hint->GetReturnValuePin(), H4, nullptr, 7080);
        UEdGraphPin* H1  = PickHint(EqPh(1, 7160, 320), Strs->FindPin(TEXT("HintPhase1")), H3, nullptr, 7280);
        UEdGraphPin* HFinal = PickHint(LInDPin, DiscHintTxt, H1, nullptr, 7420);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtPhaseHint"), HFinal, 8080, 0, AftDM, TEXT("then_0"));

        // Suggested Femme trick (only for Phase 10 overlay)
        UEdGraphPin* SugAId = GetCoreVar(TEXT("SuggestedFamTrickA"), 6420, 120);
        UEdGraphPin* SugBId = GetCoreVar(TEXT("SuggestedFamTrickB"), 6420, 180);
        UK2Node_CallFunction* FTSug = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 6560, 0);
        DGRBP::Connect(SugAId, FTSug->FindPin(TEXT("TrickID")));
        FTSug->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Cur, FTSug, TEXT("then_0"));
        UK2Node_CallFunction* FTSugB = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 6820, 0);
        DGRBP::Connect(SugBId, FTSugB->FindPin(TEXT("TrickID")));
        FTSugB->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(FTSug, FTSugB);
        UK2Node_CallFunction* HasSugA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 6940, 100);
        DGRBP::Connect(SugAId, HasSugA->FindPin(TEXT("A"))); HasSugA->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasSugB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 6940, 160);
        DGRBP::Connect(SugBId, HasSugB->FindPin(TEXT("A"))); HasSugB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasSugBoth = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 7060, 120);
        DGRBP::Connect(HasSugA->GetReturnValuePin(), HasSugBoth->FindPin(TEXT("A")));
        DGRBP::Connect(HasSugB->GetReturnValuePin(), HasSugBoth->FindPin(TEXT("B")));
        UEdGraphPin* SugNm = PickHint(HasSugA->GetReturnValuePin(),
            PickHint(HasSugBoth->GetReturnValuePin(), Cat(Cat(FTSug->FindPin(TEXT("Name")), nullptr, TEXT(" + "), 6960, 220), FTSugB->FindPin(TEXT("Name")), nullptr, 7100, 220), FTSug->FindPin(TEXT("Name")), nullptr, 7220),
            nullptr, TEXT(""), 7360);
        UEdGraphPin* SugDs = PickHint(HasSugA->GetReturnValuePin(),
            PickHint(HasSugBoth->GetReturnValuePin(), Cat(Cat(FTSug->FindPin(TEXT("Desc")), nullptr, TEXT("\n"), 6960, 340), FTSugB->FindPin(TEXT("Desc")), nullptr, 7100, 340), FTSug->FindPin(TEXT("Desc")), nullptr, 7220),
            nullptr, TEXT(""), 7360);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtSuggestedRule"), SugNm, 7140, 0, FTSugB);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtSuggestedRuleDesc"), SugDs, 7460, 0, Cur, TEXT("then_0"));

        // Contextual overlay & action button VISIBILITY (show ONLY what applies RIGHT NOW!)
        Cur = Detail::WireSetVisCond(G, TEXT("BoxCoinFlip"), EqPh(4, 7720, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 7820, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BoxSuggestRule"), EqPh(10, 8420, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 8520, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnPlayBoard"), EqPh(1, 9120, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 9220, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnRerollBoard"), EqPh(1, 9820, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 9920, 0, Cur, TEXT("then_0"));
        UK2Node_CallFunction* NotInDProc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 10380, 120);
        DGRBP::Connect(LInDPin, NotInDProc->FindPin(TEXT("A")));
        UK2Node_CallFunction* ShowProc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 10440, 120);
        DGRBP::Connect(EqPh(3, 10300, 160), ShowProc->FindPin(TEXT("A")));
        DGRBP::Connect(NotInDProc->GetReturnValuePin(), ShowProc->FindPin(TEXT("B")));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnProceedGlass"), ShowProc->GetReturnValuePin(), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 10520, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnConfirmDiscard"), LInDPin, ESlateVisibility::Visible, ESlateVisibility::Collapsed, 10880, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStandUp"), GetBrVar(TEXT("RepCanStandUp"), 11220, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 11320, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStopGame"), GetRA->FindPin(TEXT("bRoundActive")), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 12020, 0, Cur, TEXT("then_0"));

        // Enable states for coin-gated Reroll buttons + discard confirm button
        UK2Node_CallFunction* CanAffRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 12720, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 12580, 140), CanAffRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepRerollCost"), 12580, 200), CanAffRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollBoard"), CanAffRR->GetReturnValuePin(), 12860, 0, Cur, TEXT("then_0"));
        UK2Node_CallFunction* CanAffRuleRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 13180, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 13040, 140), CanAffRuleRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepSuggestedChangeCost"), 13040, 200), CanAffRuleRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollRule"), CanAffRuleRR->GetReturnValuePin(), 13320, 0, Cur);
        UK2Node_CallFunction* CanConfirmDisc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 13440, 140);
        DGRBP::Connect(DiscSelLen, CanConfirmDisc->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Overflow"), 13300, 200)->FindPin(TEXT("L_Overflow")), CanConfirmDisc->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnConfirmDiscard"), CanConfirmDisc->GetReturnValuePin(), 13580, 0, Cur);

        // 3D Glass & Card pick mode flags (drives unified resolution-independent raycast in Tick!)
        UK2Node_CallFunction* P3WithSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 13640, 160);
        DGRBP::Connect(EqPh(3, 13500, 160), P3WithSel->FindPin(TEXT("A")));
        DGRBP::Connect(SelGe0->GetReturnValuePin(), P3WithSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* P3GlassOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 13720, 160);
        DGRBP::Connect(P3WithSel->GetReturnValuePin(), P3GlassOk->FindPin(TEXT("A")));
        DGRBP::Connect(NotInDProc->GetReturnValuePin(), P3GlassOk->FindPin(TEXT("B")));
        UK2Node_CallFunction* GlassPickMode = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 13840, 160);
        DGRBP::Connect(EqPh(5, 13640, 220), GlassPickMode->FindPin(TEXT("A")));
        DGRBP::Connect(P3GlassOk->GetReturnValuePin(), GlassPickMode->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetGP = DGRBP::AddVarSet(G, TEXT("bGlassPickActive"), 13960, 0);
        DGRBP::Connect(GlassPickMode->GetReturnValuePin(), SetGP->FindPin(TEXT("bGlassPickActive")));
        if (!DGRBP::Exec(Cur, SetGP)) {
            OutErr = TEXT("RefreshFromBattleState: failed to wire SetEnabled(BtnConfirmDiscard) -> SetGP");
            return false;
        }

        UK2Node_CallFunction* HasAnyC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 14740, 280);
        DGRBP::Connect(HLenPin, HasAnyC->FindPin(TEXT("A")));
        HasAnyC->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CardPickMode = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 14880, 220);
        DGRBP::Connect(EqPh(3, 14740, 200), CardPickMode->FindPin(TEXT("A")));
        DGRBP::Connect(HasAnyC->GetReturnValuePin(), CardPickMode->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetCP = DGRBP::AddVarSet(G, TEXT("bCardPickActive"), 14500, 0);
        DGRBP::Connect(CardPickMode->GetReturnValuePin(), SetCP->FindPin(TEXT("bCardPickActive")));
        if (!DGRBP::Exec(SetGP, SetCP)) {
            OutErr = TEXT("RefreshFromBattleState: failed to wire SetGP -> SetCP");
            return false;
        }

        UK2Node_CallFunction* AnyPick = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 15020, 180);
        DGRBP::Connect(GlassPickMode->GetReturnValuePin(), AnyPick->FindPin(TEXT("A")));
        DGRBP::Connect(CardPickMode->GetReturnValuePin(), AnyPick->FindPin(TEXT("B")));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnWorldPickCatcher"), AnyPick->GetReturnValuePin(),
            ESlateVisibility::Visible, ESlateVisibility::Collapsed, 14780, 0, SetCP);

        // Push hand data to BP_DGR_BarCounter's 3D curved card fan (lazily find BarCounter if needed)
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 15420, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 15560, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasBC = DGRBP::AddBranch(G, 15580, 0);
        if (!DGRBP::Exec(Cur, BrHasBC, TEXT("then_0"))) {
            OutErr = TEXT("RefreshFromBattleState: failed to wire BtnWorldPickCatcher -> BrHasBC");
            return false;
        }
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrHasBC->GetConditionPin());
        UK2Node_CallFunction* FindBC = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 15780, 140);
        FindBC->FindPin(TEXT("ActorClass"))->DefaultObject = CounterClass;
        DGRBP::Exec(BrHasBC, FindBC, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetBC = DGRBP::AddVarSet(G, TEXT("CachedBarCounter"), 16020, 140);
        DGRBP::Connect(FindBC->GetReturnValuePin(), SetBC->FindPin(TEXT("CachedBarCounter")));
        DGRBP::Exec(FindBC, SetBC);
        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 16240, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(BrHasBC, CastBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBC, CastBC);

        UK2Node_CallFunction* RefFan = DGRBP::AddCall(G, CounterClass, TEXT("RefreshCardFanData"), 16500, -40);
        DGRBP::Connect(CastBC->GetCastResultPin(), RefFan->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(HC, RefFan->FindPin(TEXT("Cards")));
        DGRBP::Connect(HR, RefFan->FindPin(TEXT("Ranks")));
        DGRBP::Connect(HU, RefFan->FindPin(TEXT("CanUse")));
        DGRBP::Connect(HS, RefFan->FindPin(TEXT("Sealed")));
        DGRBP::Connect(LPhPin, RefFan->FindPin(TEXT("BattlePhase")));
        DGRBP::Connect(ShouldVis->GetReturnValuePin(), RefFan->FindPin(TEXT("bHasSeated")));
        DGRBP::Exec(CastBC, RefFan);
        UK2Node_CallFunction* SetMask = DGRBP::AddCall(G, CounterClass, TEXT("SetCardDiscardMask"), 16660, -40);
        DGRBP::Connect(CastBC->GetCastResultPin(), SetMask->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 16500, 140)->FindPin(TEXT("DiscardMarkedMask")), SetMask->FindPin(TEXT("Mask")));
        UK2Node_CallFunction* UpdFan = DGRBP::AddCall(G, CounterClass, TEXT("UpdateCardFanVisuals"), 16860, -40);
        DGRBP::Connect(CastBC->GetCastResultPin(), UpdFan->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 16660, 140)->FindPin(TEXT("LocalHoveredCardIdx")), UpdFan->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 16660, 200)->FindPin(TEXT("SelectedCardIdx")), UpdFan->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(RefFan, SetMask);
        DGRBP::Exec(SetMask, UpdFan);
        UK2Node_CallFunction* UpdTip = DGRBP::AddSelfCall(G, TEXT("UpdateCardTooltip"), 17120, 0);
        DGRBP::Exec(UpdFan, UpdTip);
        DGRBP::Exec(CastBC, UpdTip, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 2. Simple RPC click handlers -> strictly BP_DGR_PlayerBridge::Server_*
    auto AddSimpleRpcHandler = [&](const TCHAR* FuncName, const TCHAR* RpcName, const TCHAR* SoundPath) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, FuncName, Entry);
        UK2Node_VariableGet* GetOw = DGRBP::AddVarGet(G, TEXT("OwningBridge"), 180, 120);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 360, 0);
        DGRBP::Connect(GetOw->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, SoundPath, 620, 0, CastBr, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(G, BridgeClass, RpcName, 2720, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(AftS, CallRpc, TEXT("then_0"));
    };
    const TCHAR* ClickSE = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickButton.SW_DGR_ClickButton");
    AddSimpleRpcHandler(TEXT("HandlePlayBoardClicked"),    TEXT("Server_PlayBoard"),            ClickSE);
    AddSimpleRpcHandler(TEXT("HandleRerollClicked"),       TEXT("Server_RerollBoard"),          ClickSE);
    AddSimpleRpcHandler(TEXT("HandleProceedGlassClicked"), TEXT("Server_ProceedToSelectGlass"), ClickSE);
    AddSimpleRpcHandler(TEXT("HandleStandUpClicked"),        TEXT("Server_StandUp"),             ClickSE);
    AddSimpleRpcHandler(TEXT("HandleAcceptRuleClicked"),     TEXT("Server_AcceptSuggestedRule"), ClickSE);
    AddSimpleRpcHandler(TEXT("HandleRerollRuleClicked"),     TEXT("Server_RerollSuggestedRule"), ClickSE);

    // HandleStopGameClicked -> opens confirmation modal ("Точно завершить игру?") instead of stopping immediately
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleStopGameClicked"), Entry);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, ClickSE, 220, 0, Entry);
        UK2Node_VariableSet* SetOpen = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 2340, 0);
        SetOpen->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("true");
        DGRBP::Exec(AftS, SetOpen, TEXT("then_0"));
        Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Visible, 2580, 0, SetOpen);
    }

    // HandleConfirmStopYesClicked -> closes modal + sends Server_StopGame
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleConfirmStopYesClicked"), Entry);
        UK2Node_VariableSet* SetClosed = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 200, 0);
        SetClosed->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetClosed);
        UEdGraphNode* HideM = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed, 420, 0, SetClosed);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 680, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 520, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(HideM, CastBr);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, ClickSE, 940, 0, CastBr, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_StopGame"), 3040, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(AftS, CallRpc, TEXT("then_0"));
    }

    // HandleConfirmStopNoClicked -> closes modal without standing up or stopping game
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("HandleConfirmStopNoClicked"), Entry, OutErr);
        if (!G) return false;
        UK2Node_VariableSet* SetClosed = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 200, 0);
        SetClosed->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetClosed);
        UEdGraphNode* HideM = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed, 420, 0, SetClosed);
        Detail::WirePlayClickSE(G, ClickSE, 680, 0, HideM);
    }

    // HandleGlassHovered(GlassIdx) / HandleGlassUnhovered(GlassIdx) -> local instant preview + Server_SetHoveredGlass
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleGlassHovered"), Entry);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(TEXT("GlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_VariableSet* SetLoc = DGRBP::AddVarSet(G, TEXT("LocalHoveredGlassIdx"), 200, 0);
        DGRBP::Connect(InIdx, SetLoc->FindPin(TEXT("LocalHoveredGlassIdx")));
        DGRBP::Exec(Entry, SetLoc);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 460, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 300, 120)->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(SetLoc, CastBC);
        UK2Node_VariableSet* SetPrev = DGRBP::AddVarSet(G, TEXT("RepHoveredGlassIdx"), 720, -40, CounterClass);
        DGRBP::Connect(CastBC->GetCastResultPin(), SetPrev->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, SetPrev->FindPin(TEXT("RepHoveredGlassIdx")));
        DGRBP::Exec(CastBC, SetPrev);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 980, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 820, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(SetPrev, CastBr);
        DGRBP::Exec(CastBC, CastBr, UEdGraphSchema_K2::PN_CastFailed);
        UK2Node_CallFunction* Rpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SetHoveredGlass"), 1240, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), Rpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, Rpc->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PendingTwoHandsGlass0"), 1080, 140)->FindPin(TEXT("PendingTwoHandsGlass0")), Rpc->FindPin(TEXT("Selected0Idx")));
        DGRBP::Exec(CastBr, Rpc);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleGlassUnhovered"), Entry);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(TEXT("GlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_CallFunction* EqCur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 200, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredGlassIdx"), 40, 140)->FindPin(TEXT("LocalHoveredGlassIdx")), EqCur->FindPin(TEXT("A")));
        DGRBP::Connect(InIdx, EqCur->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrEq = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrEq);
        DGRBP::Connect(EqCur->GetReturnValuePin(), BrEq->GetConditionPin());

        UK2Node_VariableSet* ClrLoc = DGRBP::AddVarSet(G, TEXT("LocalHoveredGlassIdx"), 560, 0);
        ClrLoc->FindPin(TEXT("LocalHoveredGlassIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrEq, ClrLoc, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 780, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 620, 120)->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(ClrLoc, CastBC);
        UK2Node_VariableSet* ClrPrev = DGRBP::AddVarSet(G, TEXT("RepHoveredGlassIdx"), 1040, -40, CounterClass);
        DGRBP::Connect(CastBC->GetCastResultPin(), ClrPrev->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrPrev->FindPin(TEXT("RepHoveredGlassIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(CastBC, ClrPrev);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1280, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 1120, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(ClrPrev, CastBr);
        DGRBP::Exec(CastBC, CastBr, UEdGraphSchema_K2::PN_CastFailed);
        UK2Node_CallFunction* Rpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SetHoveredGlass"), 1540, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), Rpc->FindPin(UEdGraphSchema_K2::PN_Self));
        Rpc->FindPin(TEXT("HoveredIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PendingTwoHandsGlass0"), 1380, 140)->FindPin(TEXT("PendingTwoHandsGlass0")), Rpc->FindPin(TEXT("Selected0Idx")));
        DGRBP::Exec(CastBr, Rpc);
    }

    // HandleStopCoinClicked
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleStopCoinClicked"), Entry);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 200, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 40, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr);
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 480, 120);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(CastBr, GetGM);
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 740, 0);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(GetGM, CastGM);
        UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(G, TEXT("CoinFlipActor"), 980, 120, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetCF->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCF = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1160, 120);
        DGRBP::Connect(GetCF->FindPin(TEXT("CoinFlipActor")), ValCF->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrCF = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(CastGM, BrCF);
        DGRBP::Connect(ValCF->GetReturnValuePin(), BrCF->GetConditionPin());
        UK2Node_CallFunction* GetPh = DGRBP::AddCall(G, CoinClass, TEXT("GetCurrentPhase"), 1580, -40);
        DGRBP::Connect(GetCF->FindPin(TEXT("CoinFlipActor")), GetPh->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrCF, GetPh, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Cointoss_Decided.SW_DGR_Cointoss_Decided"), 1840, 0, GetPh);
        UK2Node_CallFunction* StopRpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_StopCoinFlip"), 3960, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), StopRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPh->FindPin(TEXT("CurrentPhase")), StopRpc->FindPin(TEXT("ClientStopPhase")));
        DGRBP::Exec(AftS, StopRpc, TEXT("then_0"));
    }

    // HandleConfirmDiscardClicked -> validates exact count, sends Server_DiscardCards, clears local marks
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleConfirmDiscardClicked"), Entry);
        UK2Node_CallFunction* ReqGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 180, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 40, 140)->FindPin(TEXT("DiscardRequiredCount")), ReqGt0->FindPin(TEXT("A")));
        ReqGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallArrayFunction* SelLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 180, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 40, 200)->FindPin(TEXT("SelectedDiscardIndices")), SelLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* EqCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 320, 200);
        DGRBP::Connect(SelLen->GetReturnValuePin(), EqCnt->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 40, 260)->FindPin(TEXT("DiscardRequiredCount")), EqCnt->FindPin(TEXT("B")));
        UK2Node_CallFunction* Ok1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 360, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bDiscardMode"), 200, 80)->FindPin(TEXT("bDiscardMode")), Ok1->FindPin(TEXT("A")));
        DGRBP::Connect(ReqGt0->GetReturnValuePin(), Ok1->FindPin(TEXT("B")));
        UK2Node_CallFunction* OkAll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 480, 140);
        DGRBP::Connect(Ok1->GetReturnValuePin(), OkAll->FindPin(TEXT("A")));
        DGRBP::Connect(EqCnt->GetReturnValuePin(), OkAll->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrOk = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrOk);
        DGRBP::Connect(OkAll->GetReturnValuePin(), BrOk->GetConditionPin());

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 800, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 640, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(BrOk, CastBr, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, ClickSE, 1060, 0, CastBr, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallDisc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_DiscardCards"), 3160, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallDisc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 2980, 140)->FindPin(TEXT("SelectedDiscardIndices")), CallDisc->FindPin(TEXT("DiscardIndices")));
        DGRBP::Exec(AftS, CallDisc, TEXT("then_0"));

        UK2Node_CallArrayFunction* ClrIdx = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 3420, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 3260, 120)->FindPin(TEXT("SelectedDiscardIndices")), ClrIdx->FindPin(TEXT("TargetArray")));
        UK2Node_VariableSet* ClrMsk = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 3620, 0);
        ClrMsk->FindPin(TEXT("DiscardMarkedMask"))->DefaultValue = TEXT("0");
        DGRBP::Exec(CallDisc, ClrIdx);
        DGRBP::Exec(ClrIdx, ClrMsk);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 3860, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 3700, 120)->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(ClrMsk, CastBC);
        UK2Node_CallFunction* ResetFanM = DGRBP::AddCall(G, CounterClass, TEXT("SetCardDiscardMask"), 4120, 0);
        DGRBP::Connect(CastBC->GetCastResultPin(), ResetFanM->FindPin(UEdGraphSchema_K2::PN_Self));
        ResetFanM->FindPin(TEXT("Mask"))->DefaultValue = TEXT("0");
        DGRBP::Exec(CastBC, ResetFanM);
    }

    // HandleCardClicked(CardIdx: int32)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleCardClicked"), Entry);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(TEXT("CardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 200, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 40, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr);

        UK2Node_VariableGet* GetHC = DGRBP::AddVarGet(G, TEXT("RepHandCards"), 460, 140, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 640, 140);
        DGRBP::Connect(GetHC->FindPin(TEXT("RepHandCards")), Len->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* ValidI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 800, 140);
        DGRBP::Connect(InIdx, ValidI->FindPin(TEXT("A"))); DGRBP::Connect(Len->GetReturnValuePin(), ValidI->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 960, 0);
        DGRBP::Exec(CastBr, BrV); DGRBP::Connect(ValidI->GetReturnValuePin(), BrV->GetConditionPin());

        // Discard mode branch (MUST run before normal use/target logic!)
        UK2Node_IfThenElse* BrDisc = DGRBP::AddBranch(G, 1140, 0);
        DGRBP::Exec(BrV, BrDisc, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bDiscardMode"), 1000, 140)->FindPin(TEXT("bDiscardMode")), BrDisc->GetConditionPin());

        // Exact integer bitmask (1 << CardIdx) for CardIdx in 0..9
        UEdGraphPin* BitPin = nullptr;
        {
            UK2Node_CallFunction* LastSel = nullptr;
            for (int32 b = 0; b < 10; ++b) {
                UK2Node_CallFunction* EqB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1160 + b * 40, -560);
                DGRBP::Connect(InIdx, EqB->FindPin(TEXT("A")));
                EqB->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(b);
                UK2Node_CallFunction* SelB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1160 + b * 40, -480);
                DGRBP::Connect(EqB->GetReturnValuePin(), SelB->FindPin(TEXT("bPickA")));
                SelB->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(1 << b);
                if (LastSel) DGRBP::Connect(LastSel->GetReturnValuePin(), SelB->FindPin(TEXT("B")));
                else SelB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
                LastSel = SelB;
            }
            BitPin = LastSel->GetReturnValuePin();
        }
        UK2Node_VariableGet* GetSelArr = DGRBP::AddVarGet(G, TEXT("SelectedDiscardIndices"), 1200, -320);
        UK2Node_CallArrayFunction* HasIdx = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 1360, -320);
        DGRBP::Connect(GetSelArr->FindPin(TEXT("SelectedDiscardIndices")), HasIdx->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InIdx, HasIdx->FindPin(TEXT("ItemToFind")));
        UK2Node_IfThenElse* BrHasIdx = DGRBP::AddBranch(G, 1520, -240);
        DGRBP::Exec(BrDisc, BrHasIdx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasIdx->GetReturnValuePin(), BrHasIdx->GetConditionPin());

        // Already marked -> remove + Xor mask
        UK2Node_CallArrayFunction* RemIdx = DGRBP::AddArrayCall(G, TEXT("Array_RemoveItem"), 1760, -340);
        DGRBP::Connect(GetSelArr->FindPin(TEXT("SelectedDiscardIndices")), RemIdx->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InIdx, RemIdx->FindPin(TEXT("Item")));
        UK2Node_CallFunction* XorM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Xor_IntInt"), 1920, -420);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 1760, -420)->FindPin(TEXT("DiscardMarkedMask")), XorM->FindPin(TEXT("A")));
        DGRBP::Connect(BitPin, XorM->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetMRem = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 2040, -340);
        DGRBP::Connect(XorM->GetReturnValuePin(), SetMRem->FindPin(TEXT("DiscardMarkedMask")));
        DGRBP::Exec(BrHasIdx, RemIdx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RemIdx, SetMRem);

        // Not marked -> add if SelectedDiscardIndices.Num() < DiscardRequiredCount + Or mask
        UK2Node_CallArrayFunction* CurLenD = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1680, -140);
        DGRBP::Connect(GetSelArr->FindPin(TEXT("SelectedDiscardIndices")), CurLenD->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* CanAddD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1820, -140);
        DGRBP::Connect(CurLenD->GetReturnValuePin(), CanAddD->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 1680, -80)->FindPin(TEXT("DiscardRequiredCount")), CanAddD->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCanAdd = DGRBP::AddBranch(G, 1960, -180);
        DGRBP::Exec(BrHasIdx, BrCanAdd, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(CanAddD->GetReturnValuePin(), BrCanAdd->GetConditionPin());

        UK2Node_CallArrayFunction* AddIdx = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2180, -200);
        DGRBP::Connect(GetSelArr->FindPin(TEXT("SelectedDiscardIndices")), AddIdx->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InIdx, AddIdx->FindPin(TEXT("NewItem")));
        UK2Node_CallFunction* OrM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Or_IntInt"), 2340, -280);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 2180, -280)->FindPin(TEXT("DiscardMarkedMask")), OrM->FindPin(TEXT("A")));
        DGRBP::Connect(BitPin, OrM->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetMAdd = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 2460, -200);
        DGRBP::Connect(OrM->GetReturnValuePin(), SetMAdd->FindPin(TEXT("DiscardMarkedMask")));
        DGRBP::Exec(BrCanAdd, AddIdx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddIdx, SetMAdd);

        UK2Node_ExecutionSequence* AftToggle = DGRBP::AddSequence(G, 1, 2680, -280);
        DGRBP::Exec(SetMRem, AftToggle);
        DGRBP::Exec(SetMAdd, AftToggle);

        // Update BtnConfirmDiscard enabled state + hint counter + 3D card fan mask/highlight
        UK2Node_CallArrayFunction* NewLenD = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2720, -140);
        DGRBP::Connect(GetSelArr->FindPin(TEXT("SelectedDiscardIndices")), NewLenD->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* ReadyD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2860, -140);
        DGRBP::Connect(NewLenD->GetReturnValuePin(), ReadyD->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 2720, -80)->FindPin(TEXT("DiscardRequiredCount")), ReadyD->FindPin(TEXT("B")));
        UEdGraphNode* EnDisc = Detail::WireSetEnabled(G, TEXT("BtnConfirmDiscard"), ReadyD->GetReturnValuePin(), 2960, -280, AftToggle, TEXT("then_0"));

        auto CatD = [&](UEdGraphPin* A, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), OX, OY);
            DGRBP::Connect(A, N->FindPin(TEXT("A")));
            if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
            return N->GetReturnValuePin();
        };
        auto IntSD = [&](UEdGraphPin* P, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), OX, OY);
            DGRBP::Connect(P, N->FindPin(TEXT("InInt")));
            return N->GetReturnValuePin();
        };
        UEdGraphPin* ReqSD = IntSD(DGRBP::AddVarGet(G, TEXT("DiscardRequiredCount"), 3120, -360)->FindPin(TEXT("DiscardRequiredCount")), 3260, -360);
        UK2Node_CallFunction* SlashLit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3280, -640);
        SlashLit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        SlashLit->FindPin(TEXT("A"))->DefaultValue = TEXT("/");
        SlashLit->FindPin(TEXT("B"))->DefaultValue = TEXT("/");
        UEdGraphPin* HintClean = CatD(
            CatD(
                CatD(DGRBP::AddVarGet(G, TEXT("CachedHandLimitExceededText"), 2980, -640)->FindPin(TEXT("CachedHandLimitExceededText")), nullptr, TEXT(" ("), 3120, -640),
                IntSD(NewLenD->GetReturnValuePin(), 3120, -580), nullptr, 3260, -640),
            CatD(CatD(SlashLit->GetReturnValuePin(), ReqSD, nullptr, 3400, -640), nullptr, TEXT(")"), 3540, -640),
            nullptr, 3680, -640);
        UEdGraphNode* SetHintD = DGRBP::AddSetTextStr(G, TEXT("TxtPhaseHint"), HintClean, 3260, -280, EnDisc);

        UK2Node_DynamicCast* CastBCD = DGRBP::AddCast(G, CounterClass, 3560, -280);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 3400, -160)->FindPin(TEXT("CachedBarCounter")), CastBCD->GetCastSourcePin());
        DGRBP::Exec(SetHintD, CastBCD, TEXT("then_0"));
        UK2Node_CallFunction* SetMskD = DGRBP::AddCall(G, CounterClass, TEXT("SetCardDiscardMask"), 3820, -280);
        DGRBP::Connect(CastBCD->GetCastResultPin(), SetMskD->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 3660, -160)->FindPin(TEXT("DiscardMarkedMask")), SetMskD->FindPin(TEXT("Mask")));
        UK2Node_CallFunction* UpdFanD = DGRBP::AddCall(G, CounterClass, TEXT("UpdateCardFanVisuals"), 4060, -280);
        DGRBP::Connect(CastBCD->GetCastResultPin(), UpdFanD->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 3900, -160)->FindPin(TEXT("LocalHoveredCardIdx")), UpdFanD->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 3900, -100)->FindPin(TEXT("SelectedCardIdx")), UpdFanD->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(CastBCD, SetMskD);
        DGRBP::Exec(SetMskD, UpdFanD);

        // Normal card click branch (bDiscardMode == false)
        UK2Node_CallArrayFunction* GetID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1160, 140);
        DGRBP::Connect(GetHC->FindPin(TEXT("RepHandCards")), GetID->FindPin(TEXT("TargetArray"))); DGRBP::Connect(InIdx, GetID->FindPin(TEXT("Index")));
        auto EqID = [&](int32 V, int32 OX) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, 160);
            DGRBP::Connect(GetID->FindPin(TEXT("Item")), E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
            return E->GetReturnValuePin();
        };
        auto OrB = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX) {
            UK2Node_CallFunction* O = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), OX, 180);
            DGRBP::Connect(A, O->FindPin(TEXT("A"))); DGRBP::Connect(B, O->FindPin(TEXT("B")));
            return O->GetReturnValuePin();
        };
        UEdGraphPin* NeedsTarget = OrB(EqID(1, 1320), OrB(EqID(4, 1440), EqID(8, 1560), 1600), 1700);
        UK2Node_IfThenElse* BrTgt = DGRBP::AddBranch(G, 1840, 0);
        DGRBP::Exec(BrDisc, BrTgt, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(NeedsTarget, BrTgt->GetConditionPin());

        UK2Node_CallFunction* SameSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2040, -180);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 1900, -180)->FindPin(TEXT("SelectedCardIdx")), SameSel->FindPin(TEXT("A")));
        DGRBP::Connect(InIdx, SameSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* NewSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 2200, -180);
        DGRBP::Connect(SameSel->GetReturnValuePin(), NewSel->FindPin(TEXT("bPickA")));
        NewSel->FindPin(TEXT("A"))->DefaultValue = TEXT("-1"); DGRBP::Connect(InIdx, NewSel->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2380, -120);
        DGRBP::Connect(NewSel->GetReturnValuePin(), SetSel->FindPin(TEXT("SelectedCardIdx")));
        DGRBP::Exec(BrTgt, SetSel, UEdGraphSchema_K2::PN_Then);

        // Immediately update bGlassPickActive + 3D card fan highlight/pop-out + tooltip on click frame!
        UK2Node_CallFunction* HasNewSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2560, -20);
        DGRBP::Connect(NewSel->GetReturnValuePin(), HasNewSel->FindPin(TEXT("A")));
        HasNewSel->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetGPA = DGRBP::AddVarSet(G, TEXT("bGlassPickActive"), 2640, -120);
        DGRBP::Connect(HasNewSel->GetReturnValuePin(), SetGPA->FindPin(TEXT("bGlassPickActive")));
        DGRBP::Exec(SetSel, SetGPA);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 2880, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 2720, 0)->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(SetGPA, CastBC);
        UK2Node_CallFunction* UpdFan = DGRBP::AddCall(G, CounterClass, TEXT("UpdateCardFanVisuals"), 3140, -160);
        DGRBP::Connect(CastBC->GetCastResultPin(), UpdFan->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 2980, -20)->FindPin(TEXT("LocalHoveredCardIdx")), UpdFan->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(NewSel->GetReturnValuePin(), UpdFan->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(CastBC, UpdFan);
        UK2Node_CallFunction* UpdTip = DGRBP::AddSelfCall(G, TEXT("UpdateCardTooltip"), 3420, -120);
        DGRBP::Exec(UpdFan, UpdTip);
        DGRBP::Exec(CastBC, UpdTip, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 2120, 120);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, CallUse->FindPin(TEXT("HandIndex")));
        CallUse->FindPin(TEXT("TargetGlassIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrTgt, CallUse, UEdGraphSchema_K2::PN_Else);
    }

    // UpdateCardTooltip(): shows hovered (or selected) 3D card name & description in CardTooltipBox
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("UpdateCardTooltip"), Entry, OutErr);
        if (!G) return false;
        UK2Node_VariableGet* GetH = DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 40, 140);
        UK2Node_VariableGet* GetS = DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 40, 200);
        UK2Node_CallFunction* HGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 200, 140);
        DGRBP::Connect(GetH->FindPin(TEXT("LocalHoveredCardIdx")), HGe0->FindPin(TEXT("A"))); HGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* IdxSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 360, 140);
        DGRBP::Connect(HGe0->GetReturnValuePin(), IdxSel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(GetH->FindPin(TEXT("LocalHoveredCardIdx")), IdxSel->FindPin(TEXT("A")));
        DGRBP::Connect(GetS->FindPin(TEXT("SelectedCardIdx")), IdxSel->FindPin(TEXT("B")));

        UK2Node_CallFunction* IsP3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 360, 260);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBattlePhase"), 200, 260)->FindPin(TEXT("CachedBattlePhase")), IsP3->FindPin(TEXT("A")));
        IsP3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* IdxGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 520, 140);
        DGRBP::Connect(IdxSel->GetReturnValuePin(), IdxGe0->FindPin(TEXT("A"))); IdxGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* Want0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 660, 180);
        DGRBP::Connect(IsP3->GetReturnValuePin(), Want0->FindPin(TEXT("A")));
        DGRBP::Connect(IdxGe0->GetReturnValuePin(), Want0->FindPin(TEXT("B")));

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 240, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 60, 40)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr);

        UK2Node_VariableGet* GetHC = DGRBP::AddVarGet(G, TEXT("RepHandCards"), 500, 320, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetHR = DGRBP::AddVarGet(G, TEXT("RepHandCardRanks"), 500, 380, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHR->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* LenC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 680, 320);
        DGRBP::Connect(GetHC->FindPin(TEXT("RepHandCards")), LenC->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* LenR = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 680, 380);
        DGRBP::Connect(GetHR->FindPin(TEXT("RepHandCardRanks")), LenR->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* MinLen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 820, 340);
        DGRBP::Connect(LenC->GetReturnValuePin(), MinLen->FindPin(TEXT("A")));
        DGRBP::Connect(LenR->GetReturnValuePin(), MinLen->FindPin(TEXT("B")));
        UK2Node_CallFunction* InRng = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 960, 300);
        DGRBP::Connect(IdxSel->GetReturnValuePin(), InRng->FindPin(TEXT("A")));
        DGRBP::Connect(MinLen->GetReturnValuePin(), InRng->FindPin(TEXT("B")));
        UK2Node_CallFunction* ShowOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1100, 220);
        DGRBP::Connect(Want0->GetReturnValuePin(), ShowOk->FindPin(TEXT("A")));
        DGRBP::Connect(InRng->GetReturnValuePin(), ShowOk->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 1080, 0);
        DGRBP::Exec(CastBr, BrShow);
        DGRBP::Connect(ShowOk->GetReturnValuePin(), BrShow->GetConditionPin());

        Detail::WireSetVis(G, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed, 1340, 140, BrShow, UEdGraphSchema_K2::PN_Else);
        Detail::WireSetVis(G, TEXT("CardTooltipBox"), ESlateVisibility::Collapsed, 620, 120, CastBr, UEdGraphSchema_K2::PN_CastFailed);
        UEdGraphNode* ShTip = Detail::WireSetVis(G, TEXT("CardTooltipBox"), ESlateVisibility::HitTestInvisible, 1340, -60, BrShow, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* GC = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 140);
        DGRBP::Connect(GetHC->FindPin(TEXT("RepHandCards")), GC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(IdxSel->GetReturnValuePin(), GC->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GR = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 200);
        DGRBP::Connect(GetHR->FindPin(TEXT("RepHandCardRanks")), GR->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(IdxSel->GetReturnValuePin(), GR->FindPin(TEXT("Index")));
        UK2Node_CallFunction* Info = DGRBP::AddCall(G, LocClass, TEXT("GetSkillCardDisplayInfo"), 1720, -60);
        DGRBP::Connect(GC->FindPin(TEXT("Item")), Info->FindPin(TEXT("SkillID")));
        DGRBP::Connect(GR->FindPin(TEXT("Item")), Info->FindPin(TEXT("Rank")));
        Info->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(ShTip, Info);
        UEdGraphNode* SetT = DGRBP::AddSetTextStr(G, TEXT("TxtCardTooltipTitle"), Info->FindPin(TEXT("Name")), 2020, -60, Info);
        DGRBP::AddSetTextStr(G, TEXT("TxtCardTooltipDesc"), Info->FindPin(TEXT("Desc")), 2340, -60, SetT, TEXT("then_0"));
    }

    // RaycastWorldTargets(): Slate-safe 3D cursor raycast (GetMousePositionOnPlatform -> AbsoluteToViewport -> DeprojectScreenToWorld)
    // Works reliably even when full-screen BtnWorldPickCatcher is Visible above SViewport!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("RaycastWorldTargets"), Entry, OutErr);
        if (!G) return false;
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_BestGlass"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_BestGlassDist"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("11.5"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_BestCard"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_BestCardDist"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("6.2"));

        UK2Node_FunctionResult* Res = nullptr;
        for (UEdGraphNode* N : G->Nodes) {
            if (UK2Node_FunctionResult* ExistingRes = Cast<UK2Node_FunctionResult>(N)) {
                Res = ExistingRes;
                break;
            }
        }
        if (!Res) {
            Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 8200, 0);
            if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        }
        Res->NodePosX = 8200;
        Res->NodePosY = 0;
        UEdGraphPin* OutGlass = Res->FindPin(TEXT("OutGlassIdx"));
        if (!OutGlass) OutGlass = Res->CreateUserDefinedPin(TEXT("OutGlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutCard = Res->FindPin(TEXT("OutCardIdx"));
        if (!OutCard) OutCard = Res->CreateUserDefinedPin(TEXT("OutCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_BestGlass"), 7960, -80)->FindPin(TEXT("L_BestGlass")), OutGlass);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_BestCard"), 7960, -20)->FindPin(TEXT("L_BestCard")), OutCard);

        // Lazily cache BP_DGR_BarCounter
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("CachedBarCounter"), 200, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasBC = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(Entry, BrHasBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrHasBC->GetConditionPin());

        UK2Node_CallFunction* FindBC = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 740, 140);
        FindBC->FindPin(TEXT("ActorClass"))->DefaultObject = CounterClass;
        DGRBP::Exec(BrHasBC, FindBC, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetBC = DGRBP::AddVarSet(G, TEXT("CachedBarCounter"), 1000, 140);
        DGRBP::Connect(FindBC->GetReturnValuePin(), SetBC->FindPin(TEXT("CachedBarCounter")));
        DGRBP::Exec(FindBC, SetBC);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(G, CounterClass, 1260, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(BrHasBC, CastBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBC, CastBC);
        DGRBP::Exec(CastBC, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* GetPC = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("GetOwningPlayer"), 1480, 140);
        UK2Node_CallFunction* ValPC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1620, 140);
        DGRBP::Connect(GetPC->GetReturnValuePin(), ValPC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPC = DGRBP::AddBranch(G, 1740, 0);
        DGRBP::Exec(CastBC, BrPC);
        DGRBP::Connect(ValPC->GetReturnValuePin(), BrPC->GetConditionPin());
        DGRBP::Exec(BrPC, Res, UEdGraphSchema_K2::PN_Else);

        // GetMousePositionOnPlatform (exec) -> AbsoluteToViewport (pure) -> DeprojectScreenToWorld (pure)
        UK2Node_CallFunction* MouseAbs = DGRBP::AddCall(G, UWidgetLayoutLibrary::StaticClass(), TEXT("GetMousePositionOnPlatform"), 1980, 0);
        DGRBP::Exec(BrPC, MouseAbs, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* AbsToVP = DGRBP::AddCall(G, USlateBlueprintLibrary::StaticClass(), TEXT("AbsoluteToViewport"), 2180, 140);
        if (UEdGraphPin* WcoPin = AbsToVP->FindPin(TEXT("WorldContextObject"))) {
            if (!WcoPin->bHidden) {
                UK2Node_Self* SelfN = DGRBP::SpawnNode<UK2Node_Self>(G, 2020, 220);
                SelfN->AllocateDefaultPins();
                DGRBP::Connect(SelfN->FindPin(UEdGraphSchema_K2::PN_Self), WcoPin);
            }
        }
        DGRBP::Connect(MouseAbs->GetReturnValuePin(), AbsToVP->FindPin(TEXT("AbsoluteDesktopCoordinate")));
        UK2Node_CallFunction* Deproj = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("DeprojectScreenToWorld"), 2380, 140);
        DGRBP::Connect(GetPC->GetReturnValuePin(), Deproj->FindPin(TEXT("Player")));
        DGRBP::Connect(AbsToVP->FindPin(TEXT("PixelPosition")), Deproj->FindPin(TEXT("ScreenPosition")));

        UK2Node_IfThenElse* BrRay = DGRBP::AddBranch(G, 2460, 0);
        DGRBP::Exec(MouseAbs, BrRay);
        DGRBP::Connect(Deproj->GetReturnValuePin(), BrRay->GetConditionPin());
        DGRBP::Exec(BrRay, Res, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* RayO = Deproj->FindPin(TEXT("WorldPosition"));
        UEdGraphPin* RayD = Deproj->FindPin(TEXT("WorldDirection"));

        // --- A. 3D Shot Glass Raycast (threshold 11.0 uu, just under half of 24 uu spacing) ---
        UK2Node_VariableGet* GetShufG = DGRBP::AddVarGet(G, TEXT("ShuffleTimer"), 2560, 220, CounterClass);
        DGRBP::Connect(CastBC->GetCastResultPin(), GetShufG->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NotShufG = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 2700, 220);
        DGRBP::Connect(GetShufG->FindPin(TEXT("ShuffleTimer")), NotShufG->FindPin(TEXT("A")));
        NotShufG->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* DoGlassPick = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2840, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bGlassPickActive"), 2700, 160)->FindPin(TEXT("bGlassPickActive")), DoGlassPick->FindPin(TEXT("A")));
        DGRBP::Connect(NotShufG->GetReturnValuePin(), DoGlassPick->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrGP = DGRBP::AddBranch(G, 2940, 0);
        DGRBP::Exec(BrRay, BrGP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(DoGlassPick->GetReturnValuePin(), BrGP->GetConditionPin());

        UEdGraphNode* GCur = BrGP;
        FName GPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 3; ++i) {
            const int32 GX = 3180 + i * 740;
            const FString RName = FString::Printf(TEXT("ShotRing%d"), i);
            const FString BrkN = FString::Printf(TEXT("GlassBroken%d"), i);
            const FString TknN = FString::Printf(TEXT("GlassTaken%d"), i);
            UK2Node_VariableGet* GetBrk = DGRBP::AddVarGet(G, *BrkN, GX, 180, CounterClass);
            DGRBP::Connect(CastBC->GetCastResultPin(), GetBrk->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableGet* GetTkn = DGRBP::AddVarGet(G, *TknN, GX, 240, CounterClass);
            DGRBP::Connect(CastBC->GetCastResultPin(), GetTkn->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* OrGone = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), GX + 140, 200);
            DGRBP::Connect(GetBrk->FindPin(*BrkN), OrGone->FindPin(TEXT("A")));
            DGRBP::Connect(GetTkn->FindPin(*TknN), OrGone->FindPin(TEXT("B")));
            UK2Node_CallFunction* CanG = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), GX + 260, 200);
            DGRBP::Connect(OrGone->GetReturnValuePin(), CanG->FindPin(TEXT("A")));

            // Measure against stationary ShotRing{i} (+5.5 Z) so lifting ShotGlass{i} on hover never causes flicker!
            UK2Node_VariableGet* GetSR = DGRBP::AddVarGet(G, *RName, GX, 300, CounterClass);
            DGRBP::Connect(CastBC->GetCastResultPin(), GetSR->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* WLoc = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), GX + 140, 300);
            DGRBP::Connect(GetSR->FindPin(*RName), WLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AddZ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), GX + 280, 300);
            DGRBP::Connect(WLoc->GetReturnValuePin(), AddZ->FindPin(TEXT("A")));
            AddZ->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0,0.0,5.5");
            UK2Node_CallFunction* Dist = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), GX + 420, 300);
            DGRBP::Connect(AddZ->GetReturnValuePin(), Dist->FindPin(TEXT("Point")));
            DGRBP::Connect(RayO, Dist->FindPin(TEXT("LineOrigin")));
            DGRBP::Connect(RayD, Dist->FindPin(TEXT("LineDirection")));
            UK2Node_CallFunction* Closer = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), GX + 540, 260);
            DGRBP::Connect(Dist->GetReturnValuePin(), Closer->FindPin(TEXT("A")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_BestGlassDist"), GX + 420, 200)->FindPin(TEXT("L_BestGlassDist")), Closer->FindPin(TEXT("B")));
            UK2Node_CallFunction* WinG = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), GX + 620, 220);
            DGRBP::Connect(CanG->GetReturnValuePin(), WinG->FindPin(TEXT("A")));
            DGRBP::Connect(Closer->GetReturnValuePin(), WinG->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrWin = DGRBP::AddBranch(G, GX + 200, 0);
            DGRBP::Exec(GCur, BrWin, GPin);
            DGRBP::Connect(WinG->GetReturnValuePin(), BrWin->GetConditionPin());
            UK2Node_VariableSet* SetBI = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestGlass"), GX + 380, -60);
            SetBI->FindPin(TEXT("L_BestGlass"))->DefaultValue = FString::FromInt(i);
            UK2Node_VariableSet* SetBD = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestGlassDist"), GX + 540, -60);
            DGRBP::Connect(Dist->GetReturnValuePin(), SetBD->FindPin(TEXT("L_BestGlassDist")));
            DGRBP::Exec(BrWin, SetBI, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetBI, SetBD);
            UK2Node_ExecutionSequence* MG = DGRBP::AddSequence(G, 1, GX + 660, 0);
            DGRBP::Exec(SetBD, MG);
            DGRBP::Exec(BrWin, MG, UEdGraphSchema_K2::PN_Else);
            GCur = MG;
            GPin = TEXT("then_0");
        }

        // --- B. 3D Card Fan Raycast (threshold 6.2 uu) ---
        UK2Node_CallFunction* NotShufC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 5400, 220);
        DGRBP::Connect(GetShufG->FindPin(TEXT("ShuffleTimer")), NotShufC->FindPin(TEXT("A")));
        NotShufC->FindPin(TEXT("B"))->DefaultValue = TEXT("0.22");
        UK2Node_CallFunction* DoCardPick = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5540, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bCardPickActive"), 5400, 160)->FindPin(TEXT("bCardPickActive")), DoCardPick->FindPin(TEXT("A")));
        DGRBP::Connect(NotShufC->GetReturnValuePin(), DoCardPick->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCP = DGRBP::AddBranch(G, 5600, 0);
        DGRBP::Exec(GCur, BrCP, GPin);
        DGRBP::Exec(BrGP, BrCP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(DoCardPick->GetReturnValuePin(), BrCP->GetConditionPin());

        UEdGraphNode* CCur = BrCP;
        FName CPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CX = 5840 + i * 380;
            const int32 CY = (i % 2 == 0) ? 0 : 420;
            const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
            UK2Node_CallFunction* InH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, CY + 180);
            InH->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHandLen"), CX - 120, CY + 180)->FindPin(TEXT("LocalHandLen")), InH->FindPin(TEXT("B")));
            UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(G, *CFN, CX, CY + 240, CounterClass);
            DGRBP::Connect(CastBC->GetCastResultPin(), GetCF->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* CLoc = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), CX + 100, CY + 240);
            DGRBP::Connect(GetCF->FindPin(*CFN), CLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* CDist = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), CX + 200, CY + 240);
            DGRBP::Connect(CLoc->GetReturnValuePin(), CDist->FindPin(TEXT("Point")));
            DGRBP::Connect(RayO, CDist->FindPin(TEXT("LineOrigin")));
            DGRBP::Connect(RayD, CDist->FindPin(TEXT("LineDirection")));
            UK2Node_CallFunction* CCloser = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), CX + 280, CY + 200);
            DGRBP::Connect(CDist->GetReturnValuePin(), CCloser->FindPin(TEXT("A")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_BestCardDist"), CX + 180, CY + 160)->FindPin(TEXT("L_BestCardDist")), CCloser->FindPin(TEXT("B")));
            UK2Node_CallFunction* WinC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 340, CY + 180);
            DGRBP::Connect(InH->GetReturnValuePin(), WinC->FindPin(TEXT("A")));
            DGRBP::Connect(CCloser->GetReturnValuePin(), WinC->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrCW = DGRBP::AddBranch(G, CX + 80, CY);
            DGRBP::Exec(CCur, BrCW, CPin);
            DGRBP::Connect(WinC->GetReturnValuePin(), BrCW->GetConditionPin());
            UK2Node_VariableSet* SetCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestCard"), CX + 180, CY - 80);
            SetCI->FindPin(TEXT("L_BestCard"))->DefaultValue = FString::FromInt(i);
            UK2Node_VariableSet* SetCD = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestCardDist"), CX + 280, CY - 80);
            DGRBP::Connect(CDist->GetReturnValuePin(), SetCD->FindPin(TEXT("L_BestCardDist")));
            DGRBP::Exec(BrCW, SetCI, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCI, SetCD);
            UK2Node_ExecutionSequence* MC = DGRBP::AddSequence(G, 1, CX + 360, CY);
            DGRBP::Exec(SetCD, MC);
            DGRBP::Exec(BrCW, MC, UEdGraphSchema_K2::PN_Else);
            CCur = MC;
            CPin = TEXT("then_0");
        }
        DGRBP::Exec(CCur, Res, CPin);
        DGRBP::Exec(BrCP, Res, UEdGraphSchema_K2::PN_Else);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    }

    // HandleWorldPickClicked(): freshly raycasts on click so selection ALWAYS works regardless of prior hover tick!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleWorldPickClicked"), Entry);

        UK2Node_IfThenElse* BrNotModal = DGRBP::AddBranch(G, 180, 0);
        DGRBP::Exec(Entry, BrNotModal);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bConfirmStopOpen"), 40, 120)->FindPin(TEXT("bConfirmStopOpen")), BrNotModal->GetConditionPin());

        UK2Node_CallFunction* Ray = DGRBP::AddSelfCall(G, TEXT("RaycastWorldTargets"), 400, 0);
        UEdGraphPin* OutGPin = Ray->FindPin(TEXT("OutGlassIdx"));
        UEdGraphPin* OutCPin = Ray->FindPin(TEXT("OutCardIdx"));
        if (!OutGPin || !OutCPin) {
            OutErr = TEXT("HandleWorldPickClicked: RaycastWorldTargets missing OutGlassIdx/OutCardIdx output pins");
            return false;
        }
        DGRBP::Exec(BrNotModal, Ray, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* GOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 640, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bGlassPickActive"), 480, 120)->FindPin(TEXT("bGlassPickActive")), GOk->FindPin(TEXT("A")));
        UK2Node_CallFunction* HG0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 480, 180);
        DGRBP::Connect(OutGPin, HG0->FindPin(TEXT("A")));
        HG0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        DGRBP::Connect(HG0->GetReturnValuePin(), GOk->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrG = DGRBP::AddBranch(G, 800, 0);
        DGRBP::Exec(Ray, BrG);
        DGRBP::Connect(GOk->GetReturnValuePin(), BrG->GetConditionPin());
        UK2Node_CallFunction* ClickG = DGRBP::AddSelfCall(G, TEXT("HandleGlassClicked"), 1060, -60);
        DGRBP::Connect(OutGPin, ClickG->FindPin(TEXT("GlassIdx")));
        DGRBP::Exec(BrG, ClickG, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* COk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1040, 160);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bCardPickActive"), 880, 140)->FindPin(TEXT("bCardPickActive")), COk->FindPin(TEXT("A")));
        UK2Node_CallFunction* HC0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 880, 200);
        DGRBP::Connect(OutCPin, HC0->FindPin(TEXT("A")));
        HC0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        DGRBP::Connect(HC0->GetReturnValuePin(), COk->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1200, 80);
        DGRBP::Exec(BrG, BrC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(COk->GetReturnValuePin(), BrC->GetConditionPin());
        UK2Node_CallFunction* ClickC = DGRBP::AddSelfCall(G, TEXT("HandleCardClicked"), 1460, 80);
        DGRBP::Connect(OutCPin, ClickC->FindPin(TEXT("CardIdx")));
        DGRBP::Exec(BrC, ClickC, UEdGraphSchema_K2::PN_Then);
    }

    // Override ReceiveCanCloseWindow -> !bLastVisible (blocks DRG ESC auto-close while seated, allows CloseWindow when hiding!)
    {
        UEdGraph* CG = FBlueprintEditorUtils::CreateNewGraph(WBP, TEXT("ReceiveCanCloseWindow"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph(WBP, CG, /*bIsUserCreated=*/false, UWindowWidget::StaticClass());
        UK2Node_FunctionEntry* Entry = nullptr;
        for (UEdGraphNode* N : CG->Nodes) {
            if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) { Entry = E; break; }
        }
        UK2Node_CallFunction* NotVis = DGRBP::AddCall(CG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 180, 100);
        DGRBP::Connect(DGRBP::AddVarGet(CG, TEXT("bLastVisible"), 40, 100)->FindPin(TEXT("bLastVisible")), NotVis->FindPin(TEXT("A")));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(CG, 360, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        if (UEdGraphPin* Ret = Res->FindPin(UEdGraphSchema_K2::PN_ReturnValue)) DGRBP::Connect(NotVis->GetReturnValuePin(), Ret);
        if (Entry) DGRBP::Exec(Entry, Res);
    }

    // HandleGlassClicked(GlassIdx: int32)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("HandleGlassClicked"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InG = DGRBP::RequirePin(Entry, TEXT("GlassIdx"), OutErr);
        if (!InG) return false;
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 200, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 40, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr);

        UK2Node_VariableGet* GetCPh = DGRBP::AddVarGet(G, TEXT("CachedBattlePhase"), 440, 120);
        UK2Node_VariableGet* GetSel = DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 440, 180);
        UK2Node_CallFunction* IsP3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 620, 120);
        DGRBP::Connect(GetCPh->FindPin(TEXT("CachedBattlePhase")), IsP3->FindPin(TEXT("A"))); IsP3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* HasSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 620, 180);
        DGRBP::Connect(GetSel->FindPin(TEXT("SelectedCardIdx")), HasSel->FindPin(TEXT("A"))); HasSel->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* DoCard = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 780, 140);
        DGRBP::Connect(IsP3->GetReturnValuePin(), DoCard->FindPin(TEXT("A"))); DGRBP::Connect(HasSel->GetReturnValuePin(), DoCard->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCard = DGRBP::AddBranch(G, 940, 0);
        DGRBP::Exec(CastBr, BrCard); DGRBP::Connect(DoCard->GetReturnValuePin(), BrCard->GetConditionPin());

        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 1200, -120);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetSel->FindPin(TEXT("SelectedCardIdx")), CallUse->FindPin(TEXT("HandIndex")));
        DGRBP::Connect(InG, CallUse->FindPin(TEXT("TargetGlassIdx")));
        UK2Node_VariableSet* ClrSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 1480, -120);
        ClrSel->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrCard, CallUse, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(CallUse, ClrSel);

        UK2Node_CallFunction* IsP5 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1160, 140);
        DGRBP::Connect(GetCPh->FindPin(TEXT("CachedBattlePhase")), IsP5->FindPin(TEXT("A"))); IsP5->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UK2Node_IfThenElse* Br5 = DGRBP::AddBranch(G, 1320, 80);
        DGRBP::Exec(BrCard, Br5, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(IsP5->GetReturnValuePin(), Br5->GetConditionPin());

        UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 1500, 180);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(Br5, GetGM, UEdGraphSchema_K2::PN_Then);
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 1740, 80);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(GetGM, CastGM);
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1980, 180, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetBC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2140, 180);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2300, 80);
        DGRBP::Exec(CastGM, BrBC); DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* Get2H = DGRBP::AddVarGet(G, TEXT("bTwoHandsActive"), 2480, 200, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), Get2H->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* Br2H = DGRBP::AddBranch(G, 2660, 80);
        DGRBP::Exec(BrBC, Br2H, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(Get2H->FindPin(TEXT("bTwoHandsActive")), Br2H->GetConditionPin());

        UK2Node_VariableGet* GetP0 = DGRBP::AddVarGet(G, TEXT("PendingTwoHandsGlass0"), 2860, -80);
        UK2Node_CallFunction* HasP0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 3020, -80);
        DGRBP::Connect(GetP0->FindPin(TEXT("PendingTwoHandsGlass0")), HasP0->FindPin(TEXT("A"))); HasP0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrStep2 = DGRBP::AddBranch(G, 3180, -140);
        DGRBP::Exec(Br2H, BrStep2, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(HasP0->GetReturnValuePin(), BrStep2->GetConditionPin());

        UK2Node_VariableSet* SetP0 = DGRBP::AddVarSet(G, TEXT("PendingTwoHandsGlass0"), 3400, -40);
        DGRBP::Connect(InG, SetP0->FindPin(TEXT("PendingTwoHandsGlass0")));
        DGRBP::Exec(BrStep2, SetP0, UEdGraphSchema_K2::PN_Else);
        // Replicate 1st selected glass so it stays lifted with glowing ring for ALL players!
        UK2Node_CallFunction* SyncP0 = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SetHoveredGlass"), 3640, -40);
        DGRBP::Connect(CastBr->GetCastResultPin(), SyncP0->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredGlassIdx"), 3480, 60)->FindPin(TEXT("LocalHoveredGlassIdx")), SyncP0->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(InG, SyncP0->FindPin(TEXT("Selected0Idx")));
        DGRBP::Exec(SetP0, SyncP0);

        UK2Node_CallFunction* Diff01 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 3400, -240);
        DGRBP::Connect(GetP0->FindPin(TEXT("PendingTwoHandsGlass0")), Diff01->FindPin(TEXT("A"))); DGRBP::Connect(InG, Diff01->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrDiff = DGRBP::AddBranch(G, 3560, -240);
        DGRBP::Exec(BrStep2, BrDiff, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(Diff01->GetReturnValuePin(), BrDiff->GetConditionPin());
        UK2Node_CallFunction* CallSG2 = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SelectGlass"), 3780, -240);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallSG2->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetP0->FindPin(TEXT("PendingTwoHandsGlass0")), CallSG2->FindPin(TEXT("GlassIdx0")));
        DGRBP::Connect(InG, CallSG2->FindPin(TEXT("GlassIdx1")));
        UK2Node_VariableSet* Clr2H = DGRBP::AddVarSet(G, TEXT("PendingTwoHandsGlass0"), 4060, -240);
        Clr2H->FindPin(TEXT("PendingTwoHandsGlass0"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrDiff, CallSG2, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(CallSG2, Clr2H);

        UK2Node_CallFunction* CallSG1 = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SelectGlass"), 2900, 180);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallSG1->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InG, CallSG1->FindPin(TEXT("GlassIdx0")));
        CallSG1->FindPin(TEXT("GlassIdx1"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(Br2H, CallSG1, UEdGraphSchema_K2::PN_Else);
    }

    // 2b. Override OnKeyDown (1-4 cards, 1-3 glasses, Space coin, Escape -> StandUp if allowed, ALWAYS handled while seated!)
    {
        UEdGraph* KG = FBlueprintEditorUtils::CreateNewGraph(WBP, TEXT("OnKeyDown"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph(WBP, KG, /*bIsUserCreated=*/false, UUserWidget::StaticClass());
        UK2Node_FunctionEntry* Entry = nullptr;
        for (UEdGraphNode* N : KG->Nodes) {
            if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) { Entry = E; break; }
        }
        if (!Entry || !Entry->FindPin(TEXT("InKeyEvent"))) {
            OutErr = TEXT("Failed to create OnKeyDown override graph on W_DGR_PlayerHUD");
            return false;
        }
        UK2Node_FunctionResult* ResHandled = DGRBP::SpawnNode<UK2Node_FunctionResult>(KG, 2600, -160);
        if (!ResHandled->FindPin(UEdGraphSchema_K2::PN_Execute)) ResHandled->AllocateDefaultPins();
        UK2Node_FunctionResult* ResUnhand = DGRBP::SpawnNode<UK2Node_FunctionResult>(KG, 2600, 260);
        if (!ResUnhand->FindPin(UEdGraphSchema_K2::PN_Execute)) ResUnhand->AllocateDefaultPins();

        UK2Node_CallFunction* CallH = DGRBP::AddCall(KG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Handled"), 2340, -160);
        UK2Node_CallFunction* CallUH = DGRBP::AddCall(KG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Unhandled"), 2340, 260);
        if (UEdGraphPin* RetH = ResHandled->FindPin(UEdGraphSchema_K2::PN_ReturnValue)) DGRBP::Connect(CallH->GetReturnValuePin(), RetH);
        if (UEdGraphPin* RetUH = ResUnhand->FindPin(UEdGraphSchema_K2::PN_ReturnValue)) DGRBP::Connect(CallUH->GetReturnValuePin(), RetUH);

        UK2Node_CallFunction* GetKey = DGRBP::AddCall(KG, UKismetInputLibrary::StaticClass(), TEXT("GetKey"), 220, 140);
        DGRBP::Connect(Entry->FindPin(TEXT("InKeyEvent")), GetKey->FindPin(TEXT("Input")));

        auto IsKey = [&](const TCHAR* KeyNameStr, int32 OX, int32 OY) {
            UK2Node_CallFunction* Eq = DGRBP::AddCall(KG, UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), OX, OY);
            DGRBP::Connect(GetKey->GetReturnValuePin(), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = KeyNameStr;
            return Eq->GetReturnValuePin();
        };

        // Escape -> if confirm modal is open close it; otherwise DEFERRED StandUp (0.12s) and consume so DRG Escape pause menu NEVER opens!
        UK2Node_IfThenElse* BrEsc = DGRBP::AddBranch(KG, 520, -240);
        DGRBP::Exec(Entry, BrEsc);
        DGRBP::Connect(IsKey(TEXT("Escape"), 340, -180), BrEsc->GetConditionPin());
        UK2Node_IfThenElse* BrModalK = DGRBP::AddBranch(KG, 680, -340);
        DGRBP::Exec(BrEsc, BrModalK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(DGRBP::AddVarGet(KG, TEXT("bConfirmStopOpen"), 520, -380)->FindPin(TEXT("bConfirmStopOpen")), BrModalK->GetConditionPin());
        UK2Node_CallFunction* CloseModalK = DGRBP::AddSelfCall(KG, TEXT("HandleConfirmStopNoClicked"), 940, -440);
        DGRBP::Exec(BrModalK, CloseModalK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CloseModalK, ResHandled);

        UK2Node_CallFunction* NotPend = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 700, -200);
        DGRBP::Connect(DGRBP::AddVarGet(KG, TEXT("bEscStandUpPending"), 540, -200)->FindPin(TEXT("bEscStandUpPending")), NotPend->FindPin(TEXT("A")));
        UK2Node_DynamicCast* CastBrEsc = DGRBP::AddCast(KG, BridgeClass, 840, -280);
        DGRBP::Connect(DGRBP::AddVarGet(KG, TEXT("OwningBridge"), 620, -200)->FindPin(TEXT("OwningBridge")), CastBrEsc->GetCastSourcePin());
        DGRBP::Exec(BrModalK, CastBrEsc, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableGet* GetCanSU = DGRBP::AddVarGet(KG, TEXT("RepCanStandUp"), 980, -200, BridgeClass);
        DGRBP::Connect(CastBrEsc->GetCastResultPin(), GetCanSU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CanEscNow = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1020, -240);
        DGRBP::Connect(NotPend->GetReturnValuePin(), CanEscNow->FindPin(TEXT("A")));
        DGRBP::Connect(GetCanSU->FindPin(TEXT("RepCanStandUp")), CanEscNow->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCanSU = DGRBP::AddBranch(KG, 1180, -320);
        DGRBP::Exec(CastBrEsc, BrCanSU);
        DGRBP::Connect(CanEscNow->GetReturnValuePin(), BrCanSU->GetConditionPin());
        UK2Node_VariableSet* SetPend = DGRBP::AddVarSet(KG, TEXT("bEscStandUpPending"), 1420, -380);
        SetPend->FindPin(TEXT("bEscStandUpPending"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrCanSU, SetPend, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* TmrEsc = DGRBP::AddCall(KG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1680, -380);
        TmrEsc->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("ExecuteDeferredStandUp");
        TmrEsc->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.12");
        TmrEsc->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetPend, TmrEsc);
        DGRBP::Exec(TmrEsc, ResHandled);
        DGRBP::Exec(BrCanSU, ResHandled, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastBrEsc, ResHandled, UEdGraphSchema_K2::PN_CastFailed);

        UEdGraphPin* PhPin = DGRBP::AddVarGet(KG, TEXT("CachedBattlePhase"), 620, 260)->FindPin(TEXT("CachedBattlePhase"));
        UEdGraphPin* SelPin = DGRBP::AddVarGet(KG, TEXT("SelectedCardIdx"), 620, 320)->FindPin(TEXT("SelectedCardIdx"));
        auto EqI = [&](UEdGraphPin* A, int32 V, int32 OX, int32 OY) {
            UK2Node_CallFunction* E = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(A, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
            return E->GetReturnValuePin();
        };

        // SpaceBar during CoinFlip (Phase == 4)
        UK2Node_CallFunction* IsCoinKey = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 860, 0);
        DGRBP::Connect(EqI(PhPin, 4, 780, 20), IsCoinKey->FindPin(TEXT("A")));
        DGRBP::Connect(IsKey(TEXT("SpaceBar"), 780, 80), IsCoinKey->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCoinK = DGRBP::AddBranch(KG, 1020, 0);
        DGRBP::Exec(BrEsc, BrCoinK, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsCoinKey->GetReturnValuePin(), BrCoinK->GetConditionPin());
        UK2Node_CallFunction* StopCoin = DGRBP::AddSelfCall(KG, TEXT("HandleStopCoinClicked"), 1280, -160);
        DGRBP::Exec(BrCoinK, StopCoin, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(StopCoin, ResHandled);

        // Digit keys 1..4
        const TCHAR* Digits[4] = { TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four") };
        UEdGraphNode* Prev = BrCoinK;
        FName PPin = UEdGraphSchema_K2::PN_Else;
        for (int32 d = 0; d < 4; ++d) {
            const int32 DY = 160 + d * 240;
            UK2Node_IfThenElse* BrD = DGRBP::AddBranch(KG, 1020, DY);
            DGRBP::Exec(Prev, BrD, PPin);
            DGRBP::Connect(IsKey(Digits[d], 840, DY + 80), BrD->GetConditionPin());
            if (d < 3) {
                UK2Node_CallFunction* SelGe0 = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1180, DY + 100);
                DGRBP::Connect(SelPin, SelGe0->FindPin(TEXT("A"))); SelGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
                UK2Node_CallFunction* P3Sel = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, DY + 100);
                DGRBP::Connect(EqI(PhPin, 3, 1180, DY + 160), P3Sel->FindPin(TEXT("A"))); DGRBP::Connect(SelGe0->GetReturnValuePin(), P3Sel->FindPin(TEXT("B")));
                UK2Node_CallFunction* GlassMode = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1480, DY + 100);
                DGRBP::Connect(EqI(PhPin, 5, 1320, DY + 160), GlassMode->FindPin(TEXT("A"))); DGRBP::Connect(P3Sel->GetReturnValuePin(), GlassMode->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(KG, 1640, DY);
                DGRBP::Exec(BrD, BrGM, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(GlassMode->GetReturnValuePin(), BrGM->GetConditionPin());
                UK2Node_CallFunction* ClickG = DGRBP::AddSelfCall(KG, TEXT("HandleGlassClicked"), 1900, DY - 60);
                ClickG->FindPin(TEXT("GlassIdx"))->DefaultValue = FString::FromInt(d);
                DGRBP::Exec(BrGM, ClickG, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(ClickG, ResHandled);

                UK2Node_IfThenElse* BrP3 = DGRBP::AddBranch(KG, 1840, DY + 80);
                DGRBP::Exec(BrGM, BrP3, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(EqI(PhPin, 3, 1680, DY + 140), BrP3->GetConditionPin());
                UK2Node_CallFunction* ClickC = DGRBP::AddSelfCall(KG, TEXT("HandleCardClicked"), 2080, DY + 40);
                ClickC->FindPin(TEXT("CardIdx"))->DefaultValue = FString::FromInt(d);
                DGRBP::Exec(BrP3, ClickC, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(ClickC, ResHandled);
                DGRBP::Exec(BrP3, ResUnhand, UEdGraphSchema_K2::PN_Else);
            } else {
                UK2Node_CallFunction* SelLt0 = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1180, DY + 100);
                DGRBP::Connect(SelPin, SelLt0->FindPin(TEXT("A"))); SelLt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
                UK2Node_CallFunction* P3NoSel = DGRBP::AddCall(KG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, DY + 100);
                DGRBP::Connect(EqI(PhPin, 3, 1180, DY + 160), P3NoSel->FindPin(TEXT("A"))); DGRBP::Connect(SelLt0->GetReturnValuePin(), P3NoSel->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrP3 = DGRBP::AddBranch(KG, 1640, DY);
                DGRBP::Exec(BrD, BrP3, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(P3NoSel->GetReturnValuePin(), BrP3->GetConditionPin());
                UK2Node_CallFunction* ClickC = DGRBP::AddSelfCall(KG, TEXT("HandleCardClicked"), 1900, DY - 40);
                ClickC->FindPin(TEXT("CardIdx"))->DefaultValue = FString::FromInt(d);
                DGRBP::Exec(BrP3, ClickC, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(ClickC, ResHandled);
                DGRBP::Exec(BrP3, ResUnhand, UEdGraphSchema_K2::PN_Else);
            }
            Prev = BrD;
            PPin = UEdGraphSchema_K2::PN_Else;
        }
        DGRBP::Exec(Prev, ResUnhand, PPin);
    }

    // 3. EventGraph: CustomEvent wrappers + reliable runtime delegate bindings in Construct + Tick (3D glass hitbox projection) + ReceiveCloseCommand (ESC)
    UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
    if (!EG) return false;

    auto AddClickWrapper = [&](const TCHAR* EvName, const TCHAR* HandlerName, int32 Y, const TCHAR* OptParam = nullptr, int32 OptVal = 0) {
        UK2Node_CustomEvent* Ev = DGRBP::AddCustomEvent(EG, EvName, 0, 0, Y);
        UK2Node_CallFunction* Call = DGRBP::AddSelfCall(EG, HandlerName, 300, Y);
        if (OptParam) {
            if (UEdGraphPin* P = Call->FindPin(OptParam)) P->DefaultValue = FString::FromInt(OptVal);
        }
        DGRBP::Exec(Ev, Call);
    };

    AddClickWrapper(TEXT("OnClick_PlayBoard"),    TEXT("HandlePlayBoardClicked"),    600);
    AddClickWrapper(TEXT("OnClick_RerollBoard"),  TEXT("HandleRerollClicked"),       740);
    AddClickWrapper(TEXT("OnClick_ProceedGlass"),   TEXT("HandleProceedGlassClicked"),   880);
    AddClickWrapper(TEXT("OnClick_ConfirmDiscard"), TEXT("HandleConfirmDiscardClicked"), 950);
    AddClickWrapper(TEXT("OnClick_StandUp"),        TEXT("HandleStandUpClicked"),        1020);
    AddClickWrapper(TEXT("OnClick_StopGame"),       TEXT("HandleStopGameClicked"),       1160);
    AddClickWrapper(TEXT("OnClick_ConfirmStopYes"), TEXT("HandleConfirmStopYesClicked"), 1230);
    AddClickWrapper(TEXT("OnClick_ConfirmStopNo"),  TEXT("HandleConfirmStopNoClicked"),  1260);
    AddClickWrapper(TEXT("OnClick_AcceptRule"),     TEXT("HandleAcceptRuleClicked"),     1300);
    AddClickWrapper(TEXT("OnClick_RerollRule"),   TEXT("HandleRerollRuleClicked"),   1440);
    AddClickWrapper(TEXT("OnClick_StopCoin"),     TEXT("HandleStopCoinClicked"),     1580);
    AddClickWrapper(TEXT("OnClick_WorldPick"),    TEXT("HandleWorldPickClicked"),    1720);
    {
        UK2Node_CustomEvent* EvDef = DGRBP::AddCustomEvent(EG, TEXT("ExecuteDeferredStandUp"), 0, 0, 1860);
        UK2Node_VariableSet* ClrP = DGRBP::AddVarSet(EG, TEXT("bEscStandUpPending"), 260, 1860);
        ClrP->FindPin(TEXT("bEscStandUpPending"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* CallSU = DGRBP::AddSelfCall(EG, TEXT("HandleStandUpClicked"), 520, 1860);
        DGRBP::Exec(EvDef, ClrP);
        DGRBP::Exec(ClrP, CallSU);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // Event ReceiveCloseCommand (UWindowWidget ESC handler -> close confirm modal if open, else deferred StandUp)
    {
        UK2Node_Event* CloseEv = DGRBP::AddEventNode(EG, UWindowWidget::StaticClass(), TEXT("ReceiveCloseCommand"), 0, 4400);
        UK2Node_CallFunction* Consume = DGRBP::AddCall(EG, UWindowWidget::StaticClass(), TEXT("ConsumeCommand"), 260, 4400);
        DGRBP::Exec(CloseEv, Consume);
        UK2Node_IfThenElse* BrModalC = DGRBP::AddBranch(EG, 420, 4340);
        DGRBP::Exec(Consume, BrModalC);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bConfirmStopOpen"), 260, 4280)->FindPin(TEXT("bConfirmStopOpen")), BrModalC->GetConditionPin());
        UK2Node_CallFunction* CloseModalC = DGRBP::AddSelfCall(EG, TEXT("HandleConfirmStopNoClicked"), 680, 4240);
        DGRBP::Exec(BrModalC, CloseModalC, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* NotPendC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 460, 4520);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bEscStandUpPending"), 320, 4520)->FindPin(TEXT("bEscStandUpPending")), NotPendC->FindPin(TEXT("A")));
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 620, 4400);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 380, 4440)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(BrModalC, CastBr, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableGet* GetSU = DGRBP::AddVarGet(EG, TEXT("RepCanStandUp"), 740, 4520, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetSU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CanEsc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 800, 4480);
        DGRBP::Connect(NotPendC->GetReturnValuePin(), CanEsc->FindPin(TEXT("A")));
        DGRBP::Connect(GetSU->FindPin(TEXT("RepCanStandUp")), CanEsc->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrSU = DGRBP::AddBranch(EG, 940, 4400);
        DGRBP::Exec(CastBr, BrSU);
        DGRBP::Connect(CanEsc->GetReturnValuePin(), BrSU->GetConditionPin());
        UK2Node_VariableSet* SetPendC = DGRBP::AddVarSet(EG, TEXT("bEscStandUpPending"), 1180, 4400);
        SetPendC->FindPin(TEXT("bEscStandUpPending"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrSU, SetPendC, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* TmrEscC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1440, 4400);
        TmrEscC->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("ExecuteDeferredStandUp");
        TmrEscC->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.12");
        TmrEscC->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetPendC, TmrEscC);
    }

    // Event Construct: bind ALL buttons via CreateDelegate + AddDelegate, and apply native DRG font (Cyrillic!)
    {
        UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
        UEdGraphNode* Cur = ConstructEv;
        int32 BX = 220;
        auto Bind = [&](const TCHAR* BtnVar, const TCHAR* DelProp, const TCHAR* EvFn) {
            Cur = Detail::WireBindButtonDelegate(EG, BtnVar, DelProp, EvFn, BX, 0, Cur);
            BX += 440;
        };
        Bind(TEXT("BtnPlayBoard"),        TEXT("OnClicked"), TEXT("OnClick_PlayBoard"));
        Bind(TEXT("BtnRerollBoard"),      TEXT("OnClicked"), TEXT("OnClick_RerollBoard"));
        Bind(TEXT("BtnProceedGlass"),     TEXT("OnClicked"), TEXT("OnClick_ProceedGlass"));
        Bind(TEXT("BtnConfirmDiscard"),   TEXT("OnClicked"), TEXT("OnClick_ConfirmDiscard"));
        Bind(TEXT("BtnStandUp"),          TEXT("OnClicked"), TEXT("OnClick_StandUp"));
        Bind(TEXT("BtnStopGame"),         TEXT("OnClicked"), TEXT("OnClick_StopGame"));
        Bind(TEXT("BtnConfirmStopYes"),   TEXT("OnClicked"), TEXT("OnClick_ConfirmStopYes"));
        Bind(TEXT("BtnConfirmStopNo"),    TEXT("OnClicked"), TEXT("OnClick_ConfirmStopNo"));
        Bind(TEXT("BtnAcceptRule"),       TEXT("OnClicked"), TEXT("OnClick_AcceptRule"));
        Bind(TEXT("BtnRerollRule"),       TEXT("OnClicked"), TEXT("OnClick_RerollRule"));
        Bind(TEXT("BtnStopCoin"),         TEXT("OnClicked"), TEXT("OnClick_StopCoin"));
        Bind(TEXT("BtnWorldPickCatcher"), TEXT("OnClicked"), TEXT("OnClick_WorldPick"));

        // Load real native DRG font and apply to all TextBlocks
        UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), BX, 160);
        MakeSoft->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed");
        UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), BX + 200, 160);
        DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFont = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), BX + 420, 0);
        DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadFont->FindPin(TEXT("Asset")));
        DGRBP::Exec(Cur, LoadFont);
        UK2Node_DynamicCast* CastFont = DGRBP::AddCast(EG, UFont::StaticClass(), BX + 680, 0);
        DGRBP::Connect(LoadFont->GetReturnValuePin(), CastFont->GetCastSourcePin());
        DGRBP::Exec(LoadFont, CastFont);

        struct FFontSpec { const TCHAR* Name; const TCHAR* Size; };
        const FFontSpec Specs[] = {
            { TEXT("TxtPhaseHint"),         TEXT("15") },
            { TEXT("TxtPlayBoard"),         TEXT("15") },
            { TEXT("TxtRerollBoard"),       TEXT("15") },
            { TEXT("TxtRerollCost"),        TEXT("15") },
            { TEXT("TxtProceedGlass"),      TEXT("15") },
            { TEXT("TxtConfirmDiscard"),    TEXT("15") },
            { TEXT("TxtStandUp"),           TEXT("15") },
            { TEXT("TxtStopGame"),          TEXT("15") },
            { TEXT("TxtConfirmStop"),       TEXT("24") },
            { TEXT("TxtConfirmStopYes"),    TEXT("16") },
            { TEXT("TxtConfirmStopNo"),     TEXT("16") },
            { TEXT("TxtStopCoin"),          TEXT("18") },
            { TEXT("TxtSuggestedRule"),     TEXT("18") },
            { TEXT("TxtSuggestedRuleDesc"), TEXT("14") },
            { TEXT("TxtAcceptRule"),        TEXT("15") },
            { TEXT("TxtRerollRule"),        TEXT("15") },
            { TEXT("TxtCardTooltipTitle"),  TEXT("16") },
            { TEXT("TxtCardTooltipDesc"),   TEXT("13") }
        };
        UEdGraphNode* FCur = CastFont;
        for (int32 i = 0; i < UE_ARRAY_COUNT(Specs); ++i) {
            const int32 FX = BX + 940 + i * 280;
            UK2Node_MakeStruct* MakeFI = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, FX, 180);
            MakeFI->StructType = FSlateFontInfo::StaticStruct();
            MakeFI->AllocateDefaultPins();
            DGRBP::Connect(CastFont->GetCastResultPin(), MakeFI->FindPin(TEXT("FontObject")));
            if (UEdGraphPin* SzP = MakeFI->FindPin(TEXT("Size"))) SzP->DefaultValue = Specs[i].Size;
            UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(EG, Specs[i].Name, FX, -120);
            UK2Node_CallFunction* SetFnt = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetFont"), FX + 120, 0);
            DGRBP::Connect(GetTB->FindPin(Specs[i].Name), SetFnt->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MakeFI->FindPin(FSlateFontInfo::StaticStruct()->GetFName()), SetFnt->FindPin(TEXT("InFontInfo")));
            DGRBP::Exec(FCur, SetFnt);
            FCur = SetFnt;
        }
        // Load Hell Coin icon onto ImgRerollCoinIcon at runtime (no stub dependency in shipping pak)
        UK2Node_CallFunction* CoinPathLit = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BX + 5600, 160);
        CoinPathLit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        CoinPathLit->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        CoinPathLit->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        Detail::WireSetImgFromPath(EG, TEXT("ImgRerollCoinIcon"), CoinPathLit->GetReturnValuePin(), BX + 5780, 0, FCur);
    }

    // Event Tick: call Slate-safe RaycastWorldTargets() while HUD is visible & confirm modal is closed
    {
        UK2Node_Event* Tick = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Tick"), 0, 4800);

        UK2Node_CallFunction* NotModal = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 40, 4980);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bConfirmStopOpen"), -120, 4980)->FindPin(TEXT("bConfirmStopOpen")), NotModal->FindPin(TEXT("A")));
        UK2Node_CallFunction* CanTick = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 180, 4920);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bLastVisible"), 40, 4920)->FindPin(TEXT("bLastVisible")), CanTick->FindPin(TEXT("A")));
        DGRBP::Connect(NotModal->GetReturnValuePin(), CanTick->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(EG, 280, 4800);
        DGRBP::Exec(Tick, BrVis);
        DGRBP::Connect(CanTick->GetReturnValuePin(), BrVis->GetConditionPin());

        UK2Node_CallFunction* Ray = DGRBP::AddSelfCall(EG, TEXT("RaycastWorldTargets"), 540, 4800);
        if (!Ray->FindPin(TEXT("OutGlassIdx")) || !Ray->FindPin(TEXT("OutCardIdx"))) {
            OutErr = TEXT("EventTick: RaycastWorldTargets missing OutGlassIdx/OutCardIdx output pins");
            return false;
        }
        DGRBP::Exec(BrVis, Ray, UEdGraphSchema_K2::PN_Then);

        // Apply glass hover when changed
        UK2Node_CallFunction* GChg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 820, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), GChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredGlassIdx"), 680, 4980)->FindPin(TEXT("LocalHoveredGlassIdx")), GChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrGChg = DGRBP::AddBranch(EG, 920, 4800);
        DGRBP::Exec(Ray, BrGChg);
        DGRBP::Connect(GChg->GetReturnValuePin(), BrGChg->GetConditionPin());

        UK2Node_CallFunction* BestGGe0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1140, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), BestGGe0->FindPin(TEXT("A")));
        BestGGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrGH = DGRBP::AddBranch(EG, 1180, 4740);
        DGRBP::Exec(BrGChg, BrGH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(BestGGe0->GetReturnValuePin(), BrGH->GetConditionPin());
        UK2Node_CallFunction* DoHov = DGRBP::AddSelfCall(EG, TEXT("HandleGlassHovered"), 1440, 4680);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), DoHov->FindPin(TEXT("GlassIdx")));
        DGRBP::Exec(BrGH, DoHov, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* DoUnhov = DGRBP::AddSelfCall(EG, TEXT("HandleGlassUnhovered"), 1440, 4800);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredGlassIdx"), 1300, 4860)->FindPin(TEXT("LocalHoveredGlassIdx")), DoUnhov->FindPin(TEXT("GlassIdx")));
        DGRBP::Exec(BrGH, DoUnhov, UEdGraphSchema_K2::PN_Else);

        // Apply card hover when changed
        UK2Node_CallFunction* CChg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 1760, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutCardIdx")), CChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredCardIdx"), 1620, 4980)->FindPin(TEXT("LocalHoveredCardIdx")), CChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCChg = DGRBP::AddBranch(EG, 1840, 4800);
        DGRBP::Exec(DoHov, BrCChg);
        DGRBP::Exec(DoUnhov, BrCChg);
        DGRBP::Exec(BrGChg, BrCChg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(CChg->GetReturnValuePin(), BrCChg->GetConditionPin());

        UK2Node_VariableSet* SetHC = DGRBP::AddVarSet(EG, TEXT("LocalHoveredCardIdx"), 2100, 4800);
        DGRBP::Connect(Ray->FindPin(TEXT("OutCardIdx")), SetHC->FindPin(TEXT("LocalHoveredCardIdx")));
        DGRBP::Exec(BrCChg, SetHC, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(EG, CounterClass, 2340, 4800);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CachedBarCounter"), 2180, 4920)->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(SetHC, CastBC);
        UK2Node_CallFunction* UpdFV = DGRBP::AddCall(EG, CounterClass, TEXT("UpdateCardFanVisuals"), 2600, 4760);
        DGRBP::Connect(CastBC->GetCastResultPin(), UpdFV->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Ray->FindPin(TEXT("OutCardIdx")), UpdFV->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("SelectedCardIdx"), 2440, 4920)->FindPin(TEXT("SelectedCardIdx")), UpdFV->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(CastBC, UpdFV);
        UK2Node_CallFunction* UpdCT = DGRBP::AddSelfCall(EG, TEXT("UpdateCardTooltip"), 2900, 4800);
        DGRBP::Exec(UpdFV, UpdCT);
        DGRBP::Exec(CastBC, UpdCT, UEdGraphSchema_K2::PN_CastFailed);
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRPlayerHUD
