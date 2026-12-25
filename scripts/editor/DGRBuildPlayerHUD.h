#pragma once

#include "CoreMinimal.h"
#include "CommunicationComponent.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "FirstPersonSkeletalMeshComponent.h"
#include "FSDGameUserSettings.h"
#include "PlayerCharacter.h"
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
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SceneComponent.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_RemoveDelegate.h"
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
    Btn->SetBackgroundColor(FLinearColor::White);
    FButtonStyle Style = Btn->WidgetStyle;
    UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
    UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
    UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
    if (BtnNorm && BtnHov && BtnPrs) {
        Style.Normal.SetResourceObject(BtnNorm);
        Style.Normal.DrawAs = ESlateBrushDrawType::Image;
        Style.Normal.TintColor = FSlateColor(FLinearColor::White);
        Style.Hovered.SetResourceObject(BtnHov);
        Style.Hovered.DrawAs = ESlateBrushDrawType::Image;
        Style.Hovered.TintColor = FSlateColor(FLinearColor::White);
        Style.Pressed.SetResourceObject(BtnPrs);
        Style.Pressed.DrawAs = ESlateBrushDrawType::Image;
        Style.Pressed.TintColor = FSlateColor(FLinearColor::White);
        Style.Disabled.SetResourceObject(BtnNorm);
        Style.Disabled.DrawAs = ESlateBrushDrawType::Image;
        Style.Disabled.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
    } else {
        Style.Normal.TintColor = FSlateColor(FLinearColor(0.137f, 0.122f, 0.125f, 0.98f));
        Style.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
        Style.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
        Style.Disabled.TintColor = FSlateColor(FLinearColor(0.085f, 0.075f, 0.085f, 0.85f));
    }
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

inline UEdGraphNode* WireSetRenderOpacity(UEdGraph* G, const TCHAR* WidgetVar, UEdGraphPin* OpacityPin,
                                          int32 X, int32 Y, UEdGraphNode* Prev,
                                          FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, WidgetVar, X, Y + 100);
    UK2Node_CallFunction* CallOp = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetRenderOpacity"), X + 140, Y);
    DGRBP::Connect(GetW->FindPin(WidgetVar), CallOp->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(OpacityPin, CallOp->FindPin(TEXT("InOpacity")));
    if (Prev) DGRBP::Exec(Prev, CallOp, PrevPin);
    return CallOp;
}

inline UEdGraphNode* WireSetTextColor(UEdGraph* G, const TCHAR* TextVar,
                                      float R, float Gr, float B, float A,
                                      int32 X, int32 Y, UEdGraphNode* Prev,
                                      FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* MkCol = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeColor"), X, Y + 180);
    MkCol->FindPin(TEXT("R"))->DefaultValue = FString::SanitizeFloat(R);
    MkCol->FindPin(TEXT("G"))->DefaultValue = FString::SanitizeFloat(Gr);
    MkCol->FindPin(TEXT("B"))->DefaultValue = FString::SanitizeFloat(B);
    MkCol->FindPin(TEXT("A"))->DefaultValue = FString::SanitizeFloat(A);
    UK2Node_MakeStruct* MkSC = DGRBP::SpawnNode<UK2Node_MakeStruct>(G, X + 160, Y + 180);
    MkSC->StructType = FSlateColor::StaticStruct();
    MkSC->AllocateDefaultPins();
    DGRBP::Connect(MkCol->GetReturnValuePin(), MkSC->FindPin(TEXT("SpecifiedColor")));
    if (UEdGraphPin* RuleP = MkSC->FindPin(TEXT("ColorUseRule"))) {
        RuleP->DefaultValue = TEXT("UseColor_Specified");
    }
    UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(G, TextVar, X, Y + 80);
    UK2Node_CallFunction* SetC = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetColorAndOpacity"), X + 280, Y);
    DGRBP::Connect(GetTB->FindPin(TextVar), SetC->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(MkSC->FindPin(FSlateColor::StaticStruct()->GetFName()), SetC->FindPin(TEXT("InColorAndOpacity")));
    if (Prev) DGRBP::Exec(Prev, SetC, PrevPin);
    return SetC;
}

inline UEdGraphNode* WireSetBrushSize(UEdGraph* G, const TCHAR* ImgVar, UEdGraphPin* WPin, UEdGraphPin* HPin,
                                      int32 X, int32 Y, UEdGraphNode* Prev,
                                      FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* MkV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), X, Y + 140);
    DGRBP::Connect(WPin, MkV->FindPin(TEXT("X")));
    DGRBP::Connect(HPin, MkV->FindPin(TEXT("Y")));
    UK2Node_VariableGet* GetImg = DGRBP::AddVarGet(G, ImgVar, X, Y + 60);
    UK2Node_CallFunction* SetSz = DGRBP::AddCall(G, UImage::StaticClass(), TEXT("SetBrushSize"), X + 180, Y);
    DGRBP::Connect(GetImg->FindPin(ImgVar), SetSz->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(MkV->GetReturnValuePin(), SetSz->FindPin(TEXT("DesiredSize")));
    if (Prev) DGRBP::Exec(Prev, SetSz, PrevPin);
    return SetSz;
}

inline UEdGraphNode* WireSetRenderTransY(UEdGraph* G, const TCHAR* WidgetVar, UEdGraphPin* YPin,
                                         int32 X, int32 Y, UEdGraphNode* Prev,
                                         FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* MkV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), X, Y + 140);
    MkV->FindPin(TEXT("X"))->DefaultValue = TEXT("0.0");
    DGRBP::Connect(YPin, MkV->FindPin(TEXT("Y")));
    UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, WidgetVar, X, Y + 60);
    UK2Node_CallFunction* SetTr = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetRenderTranslation"), X + 180, Y);
    DGRBP::Connect(GetW->FindPin(WidgetVar), SetTr->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(MkV->GetReturnValuePin(), SetTr->FindPin(TEXT("Translation")));
    if (Prev) DGRBP::Exec(Prev, SetTr, PrevPin);
    return SetTr;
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
inline UWidgetBlueprint* BuildPlayerHUDSkeleton(UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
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

    UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"));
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
        FVector2D(0.5f, 1.0f), FLinearColor(0.085f, 0.072f, 0.082f, 0.94f));
    BoxCoin->SetVisibility(ESlateVisibility::Collapsed);
    BoxCoin->AddChild(BtnLbl(TEXT("BtnStopCoin"), TEXT("TxtStopCoin"), TEXT("STOP [Space]"), 18));

    // Contextual SuggestRule overlay (visible ONLY in Phase 10, positioned above hand choices)
    UBorder* BoxRule = PlaceBorder(TEXT("BoxSuggestRule"),
        FAnchors(0.5f, 0.52f, 0.5f, 0.52f), FMargin(0.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.085f, 0.072f, 0.082f, 0.96f));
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
    if (UVerticalBoxSlot* DS = RuleV->AddChildToVerticalBox(TxtSugDesc)) {
        DS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f));
    }
    UHorizontalBox* RuleBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRuleBtns"));
    RuleBtns->SetVisibility(ESlateVisibility::Collapsed); // Replaced by hand choices; kept for automated tests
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
        FAnchors(1.0f, 0.55f, 1.0f, 0.55f), FMargin(-28.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(1.0f, 0.5f), FLinearColor(0.075f, 0.065f, 0.075f, 0.94f));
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
    if (UVerticalBoxSlot* TDS = TipV->AddChildToVerticalBox(TipDesc)) {
        TDS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
    }

    // Minimalist Bottom Panel: short phase hint + context-filtered buttons (cards are in-world 3D fan!)
    UBorder* BotB = PlaceBorder(TEXT("BottomPanel"),
        FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FMargin(20.0f, 20.0f, 0.0f, 0.0f),
        FVector2D(0.0f, 0.0f), FLinearColor(0.075f, 0.065f, 0.075f, 0.90f));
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
        RrBtn->SetBackgroundColor(FLinearColor::White);
        FButtonStyle RrStyle = RrBtn->WidgetStyle;
        UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
        UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
        UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
        if (BtnNorm && BtnHov && BtnPrs) {
            RrStyle.Normal.SetResourceObject(BtnNorm);
            RrStyle.Normal.DrawAs = ESlateBrushDrawType::Image;
            RrStyle.Normal.TintColor = FSlateColor(FLinearColor::White);
            RrStyle.Hovered.SetResourceObject(BtnHov);
            RrStyle.Hovered.DrawAs = ESlateBrushDrawType::Image;
            RrStyle.Hovered.TintColor = FSlateColor(FLinearColor::White);
            RrStyle.Pressed.SetResourceObject(BtnPrs);
            RrStyle.Pressed.DrawAs = ESlateBrushDrawType::Image;
            RrStyle.Pressed.TintColor = FSlateColor(FLinearColor::White);
            RrStyle.Disabled.SetResourceObject(BtnNorm);
            RrStyle.Disabled.DrawAs = ESlateBrushDrawType::Image;
            RrStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            RrStyle.Normal.TintColor = FSlateColor(FLinearColor(0.137f, 0.122f, 0.125f, 0.98f));
            RrStyle.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            RrStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
            RrStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.085f, 0.075f, 0.085f, 0.85f));
        }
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
        DiscBtn->SetBackgroundColor(FLinearColor(1.0f, 0.35f, 0.42f, 1.0f));
        DiscBtn->SetVisibility(ESlateVisibility::Collapsed);
        AddActionBtn(DiscBtn);
    }
    AddActionBtn(BtnLbl(TEXT("BtnStandUp"),      TEXT("TxtStandUp"),      TEXT("Stand Up [ESC]")));
    AddActionBtn(BtnLbl(TEXT("BtnStopGame"),     TEXT("TxtStopGame"),     TEXT("Stop Game")));

    // Stop Game Confirmation Modal (question text positioned above hand choices; old 2D buttons kept Collapsed)
    UBorder* BoxConfirm = PlaceBorder(TEXT("BoxConfirmStop"),
        FAnchors(0.5f, 0.45f, 0.5f, 0.45f), FMargin(0.0f, 0.0f, 0.0f, 0.0f),
        FVector2D(0.5f, 0.5f), FLinearColor(0.085f, 0.072f, 0.082f, 0.96f));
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
    ConfirmBtns->SetVisibility(ESlateVisibility::Collapsed); // Replaced by hand choices; kept for automated tests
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

    // DGR Hand Choice Overlays (top Z-order over BtnWorldPickCatcher & BottomPanel)
    // Original Obi banners sit over 3D dwarf hands (1P/3P Choice* montages).
    auto MakeHandChoice = [&](bool bIsLeft) {
        const TCHAR* RootName = bIsLeft ? TEXT("BoxHandChoiceLeft") : TEXT("BoxHandChoiceRight");
        const TCHAR* VisName  = bIsLeft ? TEXT("VisualHandLeft")    : TEXT("VisualHandRight");
        const TCHAR* ObiName  = bIsLeft ? TEXT("ImgObiLeft")        : TEXT("ImgObiRight");
        const TCHAR* CntName  = bIsLeft ? TEXT("BoxHandLeftContent"): TEXT("BoxHandRightContent");
        const TCHAR* TxtName  = bIsLeft ? TEXT("TxtHandLeft")       : TEXT("TxtHandRight");
        const TCHAR* CoinBoxN = bIsLeft ? TEXT("BoxCoinLeft")       : TEXT("BoxCoinRight");
        const TCHAR* CoinImgN = bIsLeft ? TEXT("ImgCoinLeft")       : TEXT("ImgCoinRight");
        const TCHAR* CoinTxtN = bIsLeft ? TEXT("TxtCoinLeft")       : TEXT("TxtCoinRight");
        const TCHAR* BtnName  = bIsLeft ? TEXT("BtnHandLeft")       : TEXT("BtnHandRight");

        UOverlay* Box = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), RootName);
        Box->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box)) {
            if (bIsLeft) {
                S->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
                S->SetAlignment(FVector2D(0.0f, 1.0f));
                S->SetOffsets(FMargin(130.0f, -16.0f, 504.0f, 180.0f));
            } else {
                S->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
                S->SetAlignment(FVector2D(1.0f, 1.0f));
                S->SetOffsets(FMargin(-130.0f, -16.0f, 504.0f, 180.0f));
            }
            S->SetAutoSize(false);
        }

        UOverlay* Vis = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), VisName);
        Vis->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* VS = Box->AddChildToOverlay(Vis)) {
            VS->SetHorizontalAlignment(HAlign_Fill);
            VS->SetVerticalAlignment(VAlign_Fill);
        }

        UImage* ImgObi = T->ConstructWidget<UImage>(UImage::StaticClass(), ObiName);
        ImgObi->SetBrushSize(FVector2D(496.0f, 113.0f));
        ImgObi->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* OS = Vis->AddChildToOverlay(ImgObi)) {
            OS->SetHorizontalAlignment(HAlign_Center);
            OS->SetVerticalAlignment(VAlign_Center);
        }

        UVerticalBox* Cnt = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), CntName);
        Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        Cnt->RenderTransform.Angle = bIsLeft ? 4.0f : -4.0f;
        if (UOverlaySlot* CS = Vis->AddChildToOverlay(Cnt)) {
            CS->SetHorizontalAlignment(HAlign_Center);
            CS->SetVerticalAlignment(VAlign_Center);
        }

        UTextBlock* HandTxt = Txt(TxtName, TEXT(""), 27);
        HandTxt->SetJustification(ETextJustify::Center);
        HandTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(HandTxt)) {
            TS->SetHorizontalAlignment(HAlign_Center);
        }

        UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), CoinBoxN);
        CoinRow->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) {
            CRS->SetHorizontalAlignment(HAlign_Center);
            CRS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
        }

        UImage* CoinImg = T->ConstructWidget<UImage>(UImage::StaticClass(), CoinImgN);
        CoinImg->SetBrushSize(FVector2D(38.0f, 38.0f));
        if (UHorizontalBoxSlot* CIS = CoinRow->AddChildToHorizontalBox(CoinImg)) {
            CIS->SetVerticalAlignment(VAlign_Center);
        }

        UTextBlock* CoinTxt = Txt(CoinTxtN, TEXT("10"), 28);
        CoinTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.0f, 0.102241f, 1.0f)));
        if (UHorizontalBoxSlot* CTS = CoinRow->AddChildToHorizontalBox(CoinTxt)) {
            CTS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
            CTS->SetVerticalAlignment(VAlign_Center);
        }

        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
        Btn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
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
        Btn->SetStyle(InvsStyle);
        Btn->IsFocusable = false;
        if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) {
            BS->SetHorizontalAlignment(HAlign_Fill);
            BS->SetVerticalAlignment(VAlign_Fill);
        }
    };
    MakeHandChoice(true);
    MakeHandChoice(false);

    // Separate round-only native subtitles (vanilla Space Rig HUD_Subtitles untouched outside rounds!):
    // - FemmeNativeSubtitle (UI_Subtitle_C): TOP-CENTER (36px below top edge, clear of Femme & top-left button)
    // - DwarfNativeSubtitle (UI_Subtitle_C): BOTTOM-CENTER (-140px above bottom, bound directly to CommunicationComponent)
    (void)HUDSubtitlesStub;
    if (UISubtitleStub && UISubtitleStub->GeneratedClass) {
        if (UUserWidget* FemmeSub = T->ConstructWidget<UUserWidget>(
                TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("FemmeNativeSubtitle"))) {
            FemmeSub->SetVisibility(ESlateVisibility::Collapsed);
            if (UCanvasPanelSlot* FSlot = Root->AddChildToCanvas(FemmeSub)) {
                FSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
                FSlot->SetOffsets(FMargin(0.0f, 36.0f, 0.0f, 0.0f));
                FSlot->SetAlignment(FVector2D(0.5f, 0.0f));
                FSlot->SetAutoSize(true);
            }
        }
        if (UUserWidget* DwarfSub = T->ConstructWidget<UUserWidget>(
                TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("DwarfNativeSubtitle"))) {
            DwarfSub->SetVisibility(ESlateVisibility::Collapsed);
            if (UCanvasPanelSlot* DSlot = Root->AddChildToCanvas(DwarfSub)) {
                DSlot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
                DSlot->SetOffsets(FMargin(0.0f, -140.0f, 0.0f, 0.0f));
                DSlot->SetAlignment(FVector2D(0.5f, 1.0f));
                DSlot->SetAutoSize(true);
            }
        }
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
    DGRBP::AddVariable(WBP, TEXT("CachedShotGlass"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("bLastHandHasCards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bDwarfSubBound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("BoundCommComp"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UCommunicationComponent::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("bHandChoicePending"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bNoGestureLock"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("PendingHandChoiceMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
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

    // Hand choice state variables (0=none, 1=ConfirmStop, 2=Phase1Board, 3=Phase10Rule, 4=Phase13DrawOffer, 5=Phase3Proceed, 6=Discard)
    DGRBP::AddVariable(WBP, TEXT("ActiveChoiceMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("LastSentChoiceGesture"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(WBP, TEXT("bHandLeftHovered"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bHandRightHovered"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("HandLeftHoverAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("HandRightHoverAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("bHandLeftEnabled"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(WBP, TEXT("bHandRightEnabled"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(WBP, TEXT("bHandLeftUseCoin"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bHandRightUseCoin"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bHandChoiceIsNoLoop"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bHandChoiceMuteLeftSE"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("CachedPlayBoardLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Играть"));
    DGRBP::AddVariable(WBP, TEXT("CachedRerollBoardLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Замена"));
    DGRBP::AddVariable(WBP, TEXT("CachedAcceptRuleLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Принять"));
    DGRBP::AddVariable(WBP, TEXT("CachedRerollRuleLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Заменить"));
    DGRBP::AddVariable(WBP, TEXT("CachedPickShotLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Сыграть"));
    DGRBP::AddVariable(WBP, TEXT("CachedDiscardLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Сбросить"));
    DGRBP::AddVariable(WBP, TEXT("CachedConfirmYesLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Да"));
    DGRBP::AddVariable(WBP, TEXT("CachedConfirmNoLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Нет"));
    DGRBP::AddVariable(WBP, TEXT("CachedDrawRestartLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Начать заново"));
    DGRBP::AddVariable(WBP, TEXT("CachedDrawContinueLaterLabel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("Продолжить позже"));
    DGRBP::AddVariable(WBP, TEXT("CachedRerollCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
    DGRBP::AddVariable(WBP, TEXT("CachedRuleChangeCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
    DGRBP::AddVariable(WBP, TEXT("bCachedCanAffordBoardRR"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(WBP, TEXT("bCachedCanAffordRuleRR"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(WBP, TEXT("bCachedCanConfirmDiscard"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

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

        UK2Node_FunctionEntry* SendChEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("SendChoiceHandState"), SendChEntry);
        SendChEntry->CreateUserDefinedPin(TEXT("GestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_FunctionEntry* UpdHandEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("UpdateHandVisualState"), UpdHandEntry);
        UpdHandEntry->CreateUserDefinedPin(TEXT("bIsLeft"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_FunctionEntry* SyncChEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("SyncChoiceModeUI"), SyncChEntry);

        UK2Node_FunctionEntry* BindDwarfEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("EnsureDwarfSubtitleBound"), BindDwarfEntry);

        UK2Node_FunctionEntry* SyncCardHlEntry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("SyncShotGlassCardHighlights"), SyncCardHlEntry);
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
                              UBlueprint* ShotGlassBP, UBlueprint* LocBP, UWidgetBlueprint* UISubtitleStub,
                              FString& OutErr) {
    if (!WBP || !BridgeBP || !GMBP || !CoreBP || !CoinBP || !BarCounterBP || !ShotGlassBP || !LocBP ||
        !UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerHUD");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* GMClass = GMBP->GeneratedClass;
    UClass* CoreClass = CoreBP->GeneratedClass;
    UClass* CoinClass = CoinBP->GeneratedClass;
    UClass* CounterClass = BarCounterBP->GeneratedClass;
    UClass* ShotClass = ShotGlassBP->GeneratedClass;
    UClass* LocClass = LocBP->GeneratedClass;
    UClass* UISubClass = UISubtitleStub->GeneratedClass;

    // 0a. SyncShotGlassCardHighlights(): lazily resolves ITM_DGR_ShotGlass_Item and updates local highlight/discard mask
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("SyncShotGlassCardHighlights"), Entry, OutErr);
        if (!G) return false;

        UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 180, 140);
        UK2Node_CallFunction* ValSG = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 340, 140);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), ValSG->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(G, 500, 0);
        DGRBP::Exec(Entry, BrSG);
        DGRBP::Connect(ValSG->GetReturnValuePin(), BrSG->GetConditionPin());
        UK2Node_CallFunction* FindSG = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 720, 140);
        FindSG->FindPin(TEXT("ActorClass"))->DefaultObject = ShotClass;
        DGRBP::Exec(BrSG, FindSG, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetSG = DGRBP::AddVarSet(G, TEXT("CachedShotGlass"), 980, 140);
        DGRBP::Connect(FindSG->GetReturnValuePin(), SetSG->FindPin(TEXT("CachedShotGlass")));
        DGRBP::Exec(FindSG, SetSG);

        UK2Node_DynamicCast* CastSG = DGRBP::AddCast(G, ShotClass, 1240, 0);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), CastSG->GetCastSourcePin());
        DGRBP::Exec(BrSG, CastSG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSG, CastSG);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1520, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 1360, 140)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(CastSG, CastBr);

        UK2Node_VariableGet* GetHU = DGRBP::AddVarGet(G, TEXT("RepHandCanUse"), 1760, 160, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetHS = DGRBP::AddVarGet(G, TEXT("RepHandSealed"), 1760, 220, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetHC = DGRBP::AddVarGet(G, TEXT("HellCoins"), 1760, 280, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetHC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetCC = DGRBP::AddVarGet(G, TEXT("RepTrickUseCoinCost"), 1760, 340, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetCC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CanAff = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1960, 300);
        DGRBP::Connect(GetHC->FindPin(TEXT("HellCoins")), CanAff->FindPin(TEXT("A")));
        DGRBP::Connect(GetCC->FindPin(TEXT("RepTrickUseCoinCost")), CanAff->FindPin(TEXT("B")));

        UK2Node_CallFunction* SetM = DGRBP::AddCall(G, ShotClass, TEXT("SetCardDiscardMask"), 1820, 0);
        DGRBP::Connect(CastSG->GetCastResultPin(), SetM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 1660, 100)->FindPin(TEXT("DiscardMarkedMask")), SetM->FindPin(TEXT("Mask")));
        DGRBP::Exec(CastBr, SetM);

        UK2Node_CallFunction* UpdH = DGRBP::AddCall(G, ShotClass, TEXT("UpdateCardFanHighlights"), 2120, 0);
        DGRBP::Connect(CastSG->GetCastResultPin(), UpdH->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetHU->FindPin(TEXT("RepHandCanUse")), UpdH->FindPin(TEXT("CanUse")));
        DGRBP::Connect(GetHS->FindPin(TEXT("RepHandSealed")), UpdH->FindPin(TEXT("Sealed")));
        DGRBP::Connect(CanAff->GetReturnValuePin(), UpdH->FindPin(TEXT("bCanAffordCost")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 1960, 140)->FindPin(TEXT("LocalHoveredCardIdx")), UpdH->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 1960, 200)->FindPin(TEXT("SelectedCardIdx")), UpdH->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(SetM, UpdH);
    }

    // 0b. EnsureDwarfSubtitleBound(): binds local pawn's CommunicationComponent OnPlayerShout & OnSubtitleShout -> HandleLocalDwarfShout
    //     so dwarf shouts ALWAYS show at bottom-center during rounds without modifying vanilla Space Rig subtitles outside rounds!
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
        if (!EG) return false;
        UK2Node_CustomEvent* EvDwarfShout = DGRBP::AddCustomEvent(EG, TEXT("HandleLocalDwarfShout"), 0, 0, 15200);
        UEdGraphPin* PinSender = EvDwarfShout->CreateUserDefinedPin(TEXT("InSender"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* PinText   = EvDwarfShout->CreateUserDefinedPin(TEXT("InText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Text), EGPD_Output);
        UEdGraphPin* PinDur    = EvDwarfShout->CreateUserDefinedPin(TEXT("InDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

        UK2Node_IfThenElse* BrVisS = DGRBP::AddBranch(EG, 280, 15200);
        DGRBP::Exec(EvDwarfShout, BrVisS);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bLastVisible"), 100, 15320)->FindPin(TEXT("bLastVisible")), BrVisS->GetConditionPin());

        UK2Node_CallFunction* GetSet = DGRBP::AddCall(EG, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 440, 15340);
        UK2Node_CallFunction* ValSet = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 640, 15340);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ValSet->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSet = DGRBP::AddBranch(EG, 760, 15200);
        DGRBP::Exec(BrVisS, BrSet, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSet->GetReturnValuePin(), BrSet->GetConditionPin());

        UK2Node_CallFunction* ShowSub = DGRBP::AddCall(EG, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"), 940, 15340);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ShowSub->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetDS = DGRBP::AddVarGet(EG, TEXT("DwarfNativeSubtitle"), 940, 15420);
        UK2Node_CallFunction* ValDS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1140, 15420);
        DGRBP::Connect(GetDS->FindPin(TEXT("DwarfNativeSubtitle")), ValDS->FindPin(TEXT("Object")));
        UK2Node_CallFunction* CanDS = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1300, 15360);
        DGRBP::Connect(ShowSub->GetReturnValuePin(), CanDS->FindPin(TEXT("A")));
        DGRBP::Connect(ValDS->GetReturnValuePin(), CanDS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrDS = DGRBP::AddBranch(EG, 1460, 15200);
        DGRBP::Exec(BrSet, BrDS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanDS->GetReturnValuePin(), BrDS->GetConditionPin());

        UK2Node_CallFunction* CallStart = DGRBP::AddCall(EG, UISubClass, TEXT("ShoutStart"), 1720, 15200);
        DGRBP::Connect(GetDS->FindPin(TEXT("DwarfNativeSubtitle")), CallStart->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PinSender, CallStart->FindPin(TEXT("InSender")));
        DGRBP::Connect(PinText, CallStart->FindPin(TEXT("InText")));
        DGRBP::Connect(PinDur, CallStart->FindPin(TEXT("InDuration")));
        DGRBP::Exec(BrDS, CallStart, UEdGraphSchema_K2::PN_Then);

        // Function body: EnsureDwarfSubtitleBound()
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("EnsureDwarfSubtitleBound"), Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* NotB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 180, 120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bDwarfSubBound"), 20, 120)->FindPin(TEXT("bDwarfSubBound")), NotB->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrNotB = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrNotB);
        DGRBP::Connect(NotB->GetReturnValuePin(), BrNotB->GetConditionPin());

        UK2Node_CallFunction* GetPawn = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 540, 140);
        GetPawn->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_DynamicCast* CastChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 620, 0);
        DGRBP::Connect(GetPawn->GetReturnValuePin(), CastChar->GetCastSourcePin());
        DGRBP::Exec(BrNotB, CastChar, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetComm = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"), 880, 140);
        DGRBP::Connect(CastChar->GetCastResultPin(), GetComm->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValComm = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1120, 140);
        DGRBP::Connect(GetComm->GetReturnValuePin(), ValComm->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrComm = DGRBP::AddBranch(G, 1260, 0);
        DGRBP::Exec(CastChar, BrComm);
        DGRBP::Connect(ValComm->GetReturnValuePin(), BrComm->GetConditionPin());

        auto BindShoutDel = [&](const TCHAR* DelName, int32 DX, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) -> UEdGraphNode* {
            UK2Node_CreateDelegate* Cr = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, DX, 160);
            Cr->SelectedFunctionName = FName(TEXT("HandleLocalDwarfShout"));
            Cr->AllocateDefaultPins();
            UK2Node_AddDelegate* AddD = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, DX + 240, 0);
            AddD->SetFromProperty(UCommunicationComponent::StaticClass()->FindPropertyByName(DelName), false, UCommunicationComponent::StaticClass());
            AddD->AllocateDefaultPins();
            DGRBP::Connect(GetComm->GetReturnValuePin(), AddD->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Cr->GetDelegateOutPin(), AddD->GetDelegatePin());
            DGRBP::Exec(Prev, AddD, PrevPin);
            return AddD;
        };
        UEdGraphNode* A1 = BindShoutDel(TEXT("OnPlayerShout"),   1480, BrComm, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* A2 = BindShoutDel(TEXT("OnSubtitleShout"), 1980, A1);

        UK2Node_VariableSet* StoreCC = DGRBP::AddVarSet(G, TEXT("BoundCommComp"), 2480, 0);
        DGRBP::Connect(GetComm->GetReturnValuePin(), StoreCC->FindPin(TEXT("BoundCommComp")));
        UK2Node_VariableSet* SetBound = DGRBP::AddVarSet(G, TEXT("bDwarfSubBound"), 2720, 0);
        SetBound->FindPin(TEXT("bDwarfSubBound"))->DefaultValue = TEXT("true");
        DGRBP::Exec(A2, StoreCC);
        DGRBP::Exec(StoreCC, SetBound);
    }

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

        UK2Node_VariableGet* GetSGH = DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 2380, 340);
        UK2Node_DynamicCast* CastSGH = DGRBP::AddCast(G, ShotClass, 2460, 220);
        DGRBP::Connect(GetSGH->FindPin(TEXT("CachedShotGlass")), CastSGH->GetCastSourcePin());
        DGRBP::Exec(ClrSelDH, CastSGH);
        UK2Node_CallFunction* HideFanH = DGRBP::AddCall(G, ShotClass, TEXT("SetCardFanForceHidden"), 2700, 180);
        DGRBP::Connect(CastSGH->GetCastResultPin(), HideFanH->FindPin(UEdGraphSchema_K2::PN_Self));
        HideFanH->FindPin(TEXT("bHidden"))->DefaultValue = TEXT("true");
        UK2Node_CallFunction* ClrFanMaskH = DGRBP::AddCall(G, ShotClass, TEXT("SetCardDiscardMask"), 2960, 180);
        DGRBP::Connect(CastSGH->GetCastResultPin(), ClrFanMaskH->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrFanMaskH->FindPin(TEXT("Mask"))->DefaultValue = TEXT("0");
        DGRBP::Exec(CastSGH, HideFanH); DGRBP::Exec(HideFanH, ClrFanMaskH);

        UK2Node_ExecutionSequence* AftFanH = DGRBP::AddSequence(G, 1, 3220, 220);
        DGRBP::Exec(ClrFanMaskH, AftFanH);
        DGRBP::Exec(CastSGH, AftFanH, UEdGraphSchema_K2::PN_CastFailed);
        UEdGraphNode* HideCfm = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed, 3360, 220, AftFanH, TEXT("then_0"));
        UEdGraphNode* SyncH = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 3580, 220);
        DGRBP::Exec(HideCfm, SyncH);
        UK2Node_CallFunction* HideSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3820, 220);
        HideSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(SyncH, HideSelf);

        // Visible path -> SelfHitTestInvisible + EnsureDwarfSubtitleBound
        UK2Node_CallFunction* ShowSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 1580, 0);
        ShowSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
        DGRBP::Exec(BrVis, ShowSelf, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* EnsureDSub = DGRBP::AddSelfCall(G, TEXT("EnsureDwarfSubtitleBound"), 1720, -140);
        DGRBP::Exec(ShowSelf, EnsureDSub);

        // Cache BattlePhase & reset selection on phase change
        UK2Node_VariableSet* SetLPh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Phase"), 1840, 0);
        DGRBP::Connect(GetCoreVar(TEXT("BattlePhase"), 1700, 120), SetLPh->FindPin(TEXT("L_Phase")));
        DGRBP::Exec(EnsureDSub, SetLPh);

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
        UEdGraphPin* H13 = PickHint(EqPh(13, 6260, 360), Strs->FindPin(TEXT("HintPhase13")), nullptr, TEXT(""), 6380);
        UEdGraphPin* H10 = PickHint(EqPh(10, 6360, 320), Strs->FindPin(TEXT("HintPhase10")), H13, nullptr, 6480);
        UEdGraphPin* H5  = PickHint(EqPh(5, 6560, 320), P5Hint->GetReturnValuePin(), H10, nullptr, 6680);
        UEdGraphPin* H4  = PickHint(EqPh(4, 6760, 320), Strs->FindPin(TEXT("HintPhase4")), H5, nullptr, 6880);
        UK2Node_CallFunction* NoCardHint = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 6960, 320);
        DGRBP::Connect(EqPh(3, 6800, 420), NoCardHint->FindPin(TEXT("bPickA")));
        // Selection is already explained by the hand choice; keep the card fan unobstructed.
        NoCardHint->FindPin(TEXT("A"))->DefaultValue = TEXT("");
        DGRBP::Connect(H4, NoCardHint->FindPin(TEXT("B")));
        UEdGraphPin* H3 = NoCardHint->GetReturnValuePin();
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

        // Contextual overlay & action button VISIBILITY (old 2D action buttons stay Collapsed; replaced by DGR hand choices)
        Cur = Detail::WireSetVisCond(G, TEXT("BoxCoinFlip"), EqPh(4, 7720, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 7820, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BoxSuggestRule"), EqPh(10, 8420, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 8520, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVis(G, TEXT("BtnPlayBoard"), ESlateVisibility::Collapsed, 9220, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVis(G, TEXT("BtnRerollBoard"), ESlateVisibility::Collapsed, 9620, 0, Cur);
        UK2Node_CallFunction* NotInDProc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 10380, 120);
        DGRBP::Connect(LInDPin, NotInDProc->FindPin(TEXT("A")));
        UK2Node_CallFunction* ShowProc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 10440, 120);
        DGRBP::Connect(EqPh(3, 10300, 160), ShowProc->FindPin(TEXT("A")));
        DGRBP::Connect(NotInDProc->GetReturnValuePin(), ShowProc->FindPin(TEXT("B")));
        (void)ShowProc;
        Cur = Detail::WireSetVis(G, TEXT("BtnProceedGlass"), ESlateVisibility::Collapsed, 10120, 0, Cur);
        Cur = Detail::WireSetVis(G, TEXT("BtnConfirmDiscard"), ESlateVisibility::Collapsed, 10520, 0, Cur);
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStandUp"), GetBrVar(TEXT("RepCanStandUp"), 11220, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 11320, 0, Cur);
        UK2Node_CallFunction* NotPh13Stop = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 11720, 120);
        DGRBP::Connect(EqPh(13, 11560, 120), NotPh13Stop->FindPin(TEXT("A")));
        UK2Node_CallFunction* ShowStop = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 11880, 120);
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), ShowStop->FindPin(TEXT("A")));
        DGRBP::Connect(NotPh13Stop->GetReturnValuePin(), ShowStop->FindPin(TEXT("B")));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStopGame"), ShowStop->GetReturnValuePin(), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 12020, 0, Cur, TEXT("then_0"));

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

        // Cache labels, costs & afford flags for synchronous hand-choice updates, then call SyncChoiceModeUI()
        auto CacheStr = [&](const TCHAR* VarN, UEdGraphPin* SrcPin, int32 CX) {
            UK2Node_VariableSet* S = DGRBP::AddVarSet(G, VarN, CX, -240);
            DGRBP::Connect(SrcPin, S->FindPin(VarN));
            DGRBP::Exec(Cur, S);
            Cur = S;
        };
        auto CacheInt = [&](const TCHAR* VarN, UEdGraphPin* SrcPin, int32 CX) {
            UK2Node_VariableSet* S = DGRBP::AddVarSet(G, VarN, CX, -240);
            DGRBP::Connect(SrcPin, S->FindPin(VarN));
            DGRBP::Exec(Cur, S);
            Cur = S;
        };
        auto CacheBool = [&](const TCHAR* VarN, UEdGraphPin* SrcPin, int32 CX) {
            UK2Node_VariableSet* S = DGRBP::AddVarSet(G, VarN, CX, -240);
            DGRBP::Connect(SrcPin, S->FindPin(VarN));
            DGRBP::Exec(Cur, S);
            Cur = S;
        };
        CacheStr(TEXT("CachedPlayBoardLabel"),   Strs->FindPin(TEXT("PlayBoardLabel")),   12800);
        CacheStr(TEXT("CachedRerollBoardLabel"), Strs->FindPin(TEXT("RerollBoardLabel")), 12960);
        CacheStr(TEXT("CachedAcceptRuleLabel"),  Strs->FindPin(TEXT("AcceptRuleLabel")),  13120);
        CacheStr(TEXT("CachedRerollRuleLabel"),  Strs->FindPin(TEXT("RerollRuleLabel")),  13280);
        CacheStr(TEXT("CachedPickShotLabel"),    Strs->FindPin(TEXT("PickShotLabel")),    13440);
        CacheStr(TEXT("CachedDiscardLabel"),     Strs->FindPin(TEXT("DiscardBtn")),       13600);
        CacheStr(TEXT("CachedConfirmYesLabel"),       Strs->FindPin(TEXT("ConfirmYesLabel")),       13760);
        CacheStr(TEXT("CachedConfirmNoLabel"),        Strs->FindPin(TEXT("ConfirmNoLabel")),        13920);
        CacheStr(TEXT("CachedDrawRestartLabel"),      Strs->FindPin(TEXT("DrawRestartLabel")),      14000);
        CacheStr(TEXT("CachedDrawContinueLaterLabel"),Strs->FindPin(TEXT("DrawContinueLaterLabel")),14040);
        CacheInt(TEXT("CachedRerollCost"),       GetBrVar(TEXT("RepRerollCost"), 13960, -80),          14080);
        CacheInt(TEXT("CachedRuleChangeCost"),   GetBrVar(TEXT("RepSuggestedChangeCost"), 14120, -80), 14240);
        CacheBool(TEXT("bCachedCanAffordBoardRR"),  CanAffRR->GetReturnValuePin(),       14400);
        CacheBool(TEXT("bCachedCanAffordRuleRR"),   CanAffRuleRR->GetReturnValuePin(),   14560);
        CacheBool(TEXT("bCachedCanConfirmDiscard"), CanConfirmDisc->GetReturnValuePin(), 14720);
        UK2Node_CallFunction* SyncChoiceN = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 14880, -240);
        DGRBP::Exec(Cur, SyncChoiceN);
        Cur = SyncChoiceN;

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

        // Push hand data to ITM_DGR_ShotGlass_Item's 1P/3P Dwarf_ArmLHand 3D card fan (lazily find ShotGlassItem if needed)
        UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 15420, 140);
        UK2Node_CallFunction* ValSG = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 15560, 140);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), ValSG->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasSG = DGRBP::AddBranch(G, 15580, 0);
        if (!DGRBP::Exec(Cur, BrHasSG, TEXT("then_0"))) {
            OutErr = TEXT("RefreshFromBattleState: failed to wire BtnWorldPickCatcher -> BrHasSG");
            return false;
        }
        DGRBP::Connect(ValSG->GetReturnValuePin(), BrHasSG->GetConditionPin());
        UK2Node_CallFunction* FindSG = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 15780, 140);
        FindSG->FindPin(TEXT("ActorClass"))->DefaultObject = ShotClass;
        DGRBP::Exec(BrHasSG, FindSG, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetSG = DGRBP::AddVarSet(G, TEXT("CachedShotGlass"), 16020, 140);
        DGRBP::Connect(FindSG->GetReturnValuePin(), SetSG->FindPin(TEXT("CachedShotGlass")));
        DGRBP::Exec(FindSG, SetSG);
        UK2Node_DynamicCast* CastSG = DGRBP::AddCast(G, ShotClass, 16240, 0);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), CastSG->GetCastSourcePin());
        DGRBP::Exec(BrHasSG, CastSG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSG, CastSG);

        UK2Node_CallFunction* CanAffTC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 16320, 260);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 16160, 240), CanAffTC->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepTrickUseCoinCost"), 16160, 300), CanAffTC->FindPin(TEXT("B")));

        // Sync force-hide latch with bHandChoicePending (stay hidden while right-hand snap confirm is pending!)
        UK2Node_CallFunction* SyncFH = DGRBP::AddCall(G, ShotClass, TEXT("SetCardFanForceHidden"), 16420, -40);
        DGRBP::Connect(CastSG->GetCastResultPin(), SyncFH->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoicePending"), 16260, -140)->FindPin(TEXT("bHandChoicePending")), SyncFH->FindPin(TEXT("bHidden")));
        DGRBP::Exec(CastSG, SyncFH);

        UK2Node_CallFunction* RefFan = DGRBP::AddCall(G, ShotClass, TEXT("RefreshHandCards"), 16620, -40);
        DGRBP::Connect(CastSG->GetCastResultPin(), RefFan->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(HC, RefFan->FindPin(TEXT("Cards")));
        DGRBP::Connect(HR, RefFan->FindPin(TEXT("Ranks")));
        DGRBP::Connect(LPhPin, RefFan->FindPin(TEXT("BattlePhase")));
        DGRBP::Connect(ShouldVis->GetReturnValuePin(), RefFan->FindPin(TEXT("bHasSeated")));
        DGRBP::Exec(SyncFH, RefFan);

        UK2Node_CallFunction* SetMask = DGRBP::AddCall(G, ShotClass, TEXT("SetCardDiscardMask"), 16820, -40);
        DGRBP::Connect(CastSG->GetCastResultPin(), SetMask->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), 16660, 140)->FindPin(TEXT("DiscardMarkedMask")), SetMask->FindPin(TEXT("Mask")));
        UK2Node_CallFunction* UpdFan = DGRBP::AddCall(G, ShotClass, TEXT("UpdateCardFanHighlights"), 17020, -40);
        DGRBP::Connect(CastSG->GetCastResultPin(), UpdFan->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(HU, UpdFan->FindPin(TEXT("CanUse")));
        DGRBP::Connect(HS, UpdFan->FindPin(TEXT("Sealed")));
        DGRBP::Connect(CanAffTC->GetReturnValuePin(), UpdFan->FindPin(TEXT("bCanAffordCost")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHoveredCardIdx"), 16820, 140)->FindPin(TEXT("LocalHoveredCardIdx")), UpdFan->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 16820, 200)->FindPin(TEXT("SelectedCardIdx")), UpdFan->FindPin(TEXT("SelectedIdx")));
        DGRBP::Exec(RefFan, SetMask);
        DGRBP::Exec(SetMask, UpdFan);
        UK2Node_CallFunction* UpdTip = DGRBP::AddSelfCall(G, TEXT("UpdateCardTooltip"), 17320, 0);
        DGRBP::Exec(UpdFan, UpdTip);
        DGRBP::Exec(CastSG, UpdTip, UEdGraphSchema_K2::PN_CastFailed);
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
    AddSimpleRpcHandler(TEXT("HandleAcceptRuleClicked"),        TEXT("Server_AcceptSuggestedRule"), ClickSE);
    AddSimpleRpcHandler(TEXT("HandleRerollRuleClicked"),        TEXT("Server_RerollSuggestedRule"), ClickSE);
    AddSimpleRpcHandler(TEXT("HandleDrawRestartClicked"),       TEXT("Server_DrawRestartRound"),    ClickSE);
    AddSimpleRpcHandler(TEXT("HandleDrawContinueLaterClicked"), TEXT("Server_DrawContinueLater"),   ClickSE);

    // HandleStopGameClicked -> opens confirmation modal ("Точно завершить игру?") instead of stopping immediately
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleStopGameClicked"), Entry);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, ClickSE, 220, 0, Entry);
        UK2Node_VariableSet* SetOpen = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 2340, 0);
        SetOpen->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("true");
        DGRBP::Exec(AftS, SetOpen, TEXT("then_0"));
        UEdGraphNode* ShowM = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Visible, 2580, 0, SetOpen);
        UK2Node_CallFunction* SyncS = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 2860, 0);
        DGRBP::Exec(ShowM, SyncS);
    }

    // HandleConfirmStopYesClicked -> closes modal + sends Server_StopGame
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleConfirmStopYesClicked"), Entry);
        UK2Node_VariableSet* SetClosed = DGRBP::AddVarSet(G, TEXT("bConfirmStopOpen"), 200, 0);
        SetClosed->FindPin(TEXT("bConfirmStopOpen"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetClosed);
        UEdGraphNode* HideM = Detail::WireSetVis(G, TEXT("BoxConfirmStop"), ESlateVisibility::Collapsed, 420, 0, SetClosed);
        UK2Node_CallFunction* SyncS = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 660, 0);
        DGRBP::Exec(HideM, SyncS);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 900, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 740, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(SyncS, CastBr);
        UEdGraphNode* AftS = Detail::WirePlayClickSE(G, ClickSE, 1160, 0, CastBr, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_StopGame"), 3260, 0);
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
        UK2Node_CallFunction* SyncS = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 660, 0);
        DGRBP::Exec(HideM, SyncS);
        Detail::WirePlayClickSE(G, ClickSE, 900, 0, SyncS);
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

        UK2Node_CallFunction* SyncHlD = DGRBP::AddSelfCall(G, TEXT("SyncShotGlassCardHighlights"), 3860, 0);
        DGRBP::Exec(ClrMsk, SyncHlD);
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
        UK2Node_VariableSet* SetCanDisc = DGRBP::AddVarSet(G, TEXT("bCachedCanConfirmDiscard"), 3120, -140);
        DGRBP::Connect(ReadyD->GetReturnValuePin(), SetCanDisc->FindPin(TEXT("bCachedCanConfirmDiscard")));
        DGRBP::Exec(EnDisc, SetCanDisc);
        UK2Node_CallFunction* SyncDisc = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 3260, -140);
        DGRBP::Exec(SetCanDisc, SyncDisc);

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
        UEdGraphNode* SetHintD = DGRBP::AddSetTextStr(G, TEXT("TxtPhaseHint"), HintClean, 3260, -280, SyncDisc);

        UK2Node_CallFunction* SyncHlT = DGRBP::AddSelfCall(G, TEXT("SyncShotGlassCardHighlights"), 3560, -280);
        DGRBP::Exec(SetHintD, SyncHlT, TEXT("then_0"));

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

        UK2Node_CallFunction* SyncHlC = DGRBP::AddSelfCall(G, TEXT("SyncShotGlassCardHighlights"), 2880, -120);
        DGRBP::Exec(SetGPA, SyncHlC);
        UK2Node_CallFunction* UpdTip = DGRBP::AddSelfCall(G, TEXT("UpdateCardTooltip"), 3200, -120);
        DGRBP::Exec(SyncHlC, UpdTip);

        UK2Node_DynamicCast* CastSGI = DGRBP::AddCast(G, ShotClass, 2060, 180);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 1900, 240)->FindPin(TEXT("CachedShotGlass")), CastSGI->GetCastSourcePin());
        DGRBP::Exec(BrTgt, CastSGI, UEdGraphSchema_K2::PN_Else);
        UK2Node_CallFunction* LaunchC = DGRBP::AddCall(G, ShotClass, TEXT("TriggerCardLaunch"), 2280, 120);
        DGRBP::Connect(CastSGI->GetCastResultPin(), LaunchC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, LaunchC->FindPin(TEXT("CardIdx")));
        DGRBP::Exec(CastSGI, LaunchC);

        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 2560, 120);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, CallUse->FindPin(TEXT("HandIndex")));
        CallUse->FindPin(TEXT("TargetGlassIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(LaunchC, CallUse);
        DGRBP::Exec(CastSGI, CallUse, UEdGraphSchema_K2::PN_CastFailed);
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
        auto* ReqArray = DGRBP::AddVarGet(G, TEXT("RepHandRequiredAlcohol"), 520, 460, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), ReqArray->FindPin(UEdGraphSchema_K2::PN_Self));
        auto* ReqLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 720, 460);
        DGRBP::Connect(ReqArray->FindPin(TEXT("RepHandRequiredAlcohol")), ReqLen->FindPin(TEXT("TargetArray")));
        auto* AllLen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 900, 460);
        DGRBP::Connect(ReqLen->GetReturnValuePin(), AllLen->FindPin(TEXT("A")));
        DGRBP::Connect(MinLen->GetReturnValuePin(), AllLen->FindPin(TEXT("B")));
        DGRBP::Connect(AllLen->GetReturnValuePin(), InRng->FindPin(TEXT("B")));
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
        auto* Labels = DGRBP::AddCall(G, LocClass, TEXT("GetBarMenuStrings"), 2300, -60);
        Labels->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(SetT, Labels, TEXT("then_0"));
        auto* Req = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2300, 180);
        auto* Requirements = DGRBP::AddVarGet(G, TEXT("RepHandRequiredAlcohol"), 1900, 440, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), Requirements->FindPin(UEdGraphSchema_K2::PN_Self));
        auto* Required = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2100, 440);
        DGRBP::Connect(Requirements->FindPin(TEXT("RepHandRequiredAlcohol")), Required->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(IdxSel->GetReturnValuePin(), Required->FindPin(TEXT("Index")));
        DGRBP::Connect(Required->FindPin(TEXT("Item")), Req->FindPin(TEXT("InInt")));
        auto* Prefix = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2500, 180);
        DGRBP::Connect(Labels->FindPin(TEXT("CardRequiredAlcoholLabel")), Prefix->FindPin(TEXT("A")));
        DGRBP::Connect(Req->GetReturnValuePin(), Prefix->FindPin(TEXT("B")));
        auto* Desc = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2700, 180);
        DGRBP::Connect(Info->FindPin(TEXT("Desc")), Desc->FindPin(TEXT("A")));
        Desc->FindPin(TEXT("B"))->DefaultValue = TEXT("\n\n");
        auto* Full = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2900, 180);
        DGRBP::Connect(Desc->GetReturnValuePin(), Full->FindPin(TEXT("A")));
        DGRBP::Connect(Prefix->GetReturnValuePin(), Full->FindPin(TEXT("B")));

        // Append card coin cost line whenever RepTrickUseCoinCost > 0 (e.g. Femme's Trick Tax!)
        UK2Node_VariableGet* GetCostV = DGRBP::AddVarGet(G, TEXT("RepTrickUseCoinCost"), 2500, 340, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetCostV->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetCoinsV = DGRBP::AddVarGet(G, TEXT("HellCoins"), 2500, 400, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetCoinsV->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* HasCost = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2700, 340);
        DGRBP::Connect(GetCostV->FindPin(TEXT("RepTrickUseCoinCost")), HasCost->FindPin(TEXT("A")));
        HasCost->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CanAff = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2700, 400);
        DGRBP::Connect(GetCoinsV->FindPin(TEXT("HellCoins")), CanAff->FindPin(TEXT("A")));
        DGRBP::Connect(GetCostV->FindPin(TEXT("RepTrickUseCoinCost")), CanAff->FindPin(TEXT("B")));
        UK2Node_CallFunction* CostLbl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2860, 400);
        DGRBP::Connect(CanAff->GetReturnValuePin(), CostLbl->FindPin(TEXT("bPickA")));
        CostLbl->FindPin(TEXT("A"))->DefaultValue = TEXT("\nСтоимость: ");
        CostLbl->FindPin(TEXT("B"))->DefaultValue = TEXT("\nНе хватает монет: ");
        UK2Node_CallFunction* CostStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2860, 320);
        DGRBP::Connect(GetCostV->FindPin(TEXT("RepTrickUseCoinCost")), CostStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* CostLine = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3020, 360);
        DGRBP::Connect(CostLbl->GetReturnValuePin(), CostLine->FindPin(TEXT("A")));
        DGRBP::Connect(CostStr->GetReturnValuePin(), CostLine->FindPin(TEXT("B")));
        UK2Node_CallFunction* FullWithCost = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3160, 280);
        DGRBP::Connect(Full->GetReturnValuePin(), FullWithCost->FindPin(TEXT("A")));
        DGRBP::Connect(CostLine->GetReturnValuePin(), FullWithCost->FindPin(TEXT("B")));
        UK2Node_CallFunction* FinalDesc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3300, 220);
        DGRBP::Connect(HasCost->GetReturnValuePin(), FinalDesc->FindPin(TEXT("bPickA")));
        DGRBP::Connect(FullWithCost->GetReturnValuePin(), FinalDesc->FindPin(TEXT("A")));
        DGRBP::Connect(Full->GetReturnValuePin(), FinalDesc->FindPin(TEXT("B")));
        DGRBP::AddSetTextStr(G, TEXT("TxtCardTooltipDesc"), FinalDesc->GetReturnValuePin(), 3440, -60, Labels);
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
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_BestCardDist"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("5.5"));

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

        // --- B. 3D Left-Hand Card Fan Raycast on ITM_DGR_ShotGlass_Item::FPCard0..9 (1P FOV-corrected!) ---
        UK2Node_VariableSet* InitCD = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestCardDist"), 5400, 0);
        InitCD->FindPin(TEXT("L_BestCardDist"))->DefaultValue = TEXT("4.8");
        DGRBP::Exec(GCur, InitCD, GPin);
        DGRBP::Exec(BrGP, InitCD, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* NotShufC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 5400, 220);
        DGRBP::Connect(GetShufG->FindPin(TEXT("ShuffleTimer")), NotShufC->FindPin(TEXT("A")));
        NotShufC->FindPin(TEXT("B"))->DefaultValue = TEXT("0.22");
        UK2Node_CallFunction* DoCardPick = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5540, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bCardPickActive"), 5400, 160)->FindPin(TEXT("bCardPickActive")), DoCardPick->FindPin(TEXT("A")));
        DGRBP::Connect(NotShufC->GetReturnValuePin(), DoCardPick->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCP = DGRBP::AddBranch(G, 5680, 0);
        DGRBP::Exec(InitCD, BrCP);
        DGRBP::Connect(DoCardPick->GetReturnValuePin(), BrCP->GetConditionPin());

        // Lazily resolve CachedShotGlass
        UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 5780, 140);
        UK2Node_CallFunction* ValSG = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5920, 140);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), ValSG->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasSG = DGRBP::AddBranch(G, 6060, 0);
        DGRBP::Exec(BrCP, BrHasSG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSG->GetReturnValuePin(), BrHasSG->GetConditionPin());
        UK2Node_CallFunction* FindSG = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 6260, 140);
        FindSG->FindPin(TEXT("ActorClass"))->DefaultObject = ShotClass;
        DGRBP::Exec(BrHasSG, FindSG, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetSG = DGRBP::AddVarSet(G, TEXT("CachedShotGlass"), 6500, 140);
        DGRBP::Connect(FindSG->GetReturnValuePin(), SetSG->FindPin(TEXT("CachedShotGlass")));
        DGRBP::Exec(FindSG, SetSG);
        UK2Node_DynamicCast* CastSG = DGRBP::AddCast(G, ShotClass, 6720, 0);
        DGRBP::Connect(GetSG->FindPin(TEXT("CachedShotGlass")), CastSG->GetCastSourcePin());
        DGRBP::Exec(BrHasSG, CastSG, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSG, CastSG);
        DGRBP::Exec(CastSG, Res, UEdGraphSchema_K2::PN_CastFailed);

        UEdGraphNode* CCur = CastSG;
        FName CPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CX = 7000 + i * 680;
            const int32 CY = (i % 2 == 0) ? 0 : 480;
            const FString FPN = FString::Printf(TEXT("FPCard%d"), i);
            UK2Node_CallFunction* InH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, CY + 180);
            InH->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHandLen"), CX - 120, CY + 180)->FindPin(TEXT("LocalHandLen")), InH->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrInH = DGRBP::AddBranch(G, CX + 40, CY);
            DGRBP::Exec(CCur, BrInH, CPin);
            DGRBP::Connect(InH->GetReturnValuePin(), BrInH->GetConditionPin());

            UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(G, *FPN, CX + 140, CY + 240, ShotClass);
            DGRBP::Connect(CastSG->GetCastResultPin(), GetCF->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* CLoc = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), CX + 240, CY + 240);
            DGRBP::Connect(GetCF->FindPin(*FPN), CLoc->FindPin(UEdGraphSchema_K2::PN_Self));

            // Convert 1P-FOV card position to apparent World-FOV ray space using DRG's native CalcFirstPersonFOVPositionCorrection!
            UK2Node_CallFunction* CorrPos = DGRBP::AddCall(G, UFirstPersonSkeletalMeshComponent::StaticClass(), TEXT("CalcFirstPersonFOVPositionCorrection"), CX + 240, CY - 40);
            DGRBP::Connect(GetPC->GetReturnValuePin(), CorrPos->FindPin(TEXT("PlayerController")));
            DGRBP::Connect(CLoc->GetReturnValuePin(), CorrPos->FindPin(TEXT("origPos")));

            UEdGraphNode* AftCorr = BrInH;
            FName AftCorrPin = UEdGraphSchema_K2::PN_Then;
            if (CorrPos->FindPin(UEdGraphSchema_K2::PN_Execute) != nullptr) {
                DGRBP::Exec(BrInH, CorrPos, UEdGraphSchema_K2::PN_Then);
                AftCorr = CorrPos;
                AftCorrPin = UEdGraphSchema_K2::PN_Then;
            }

            UK2Node_CallFunction* CDist = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GetPointDistanceToLine"), CX + 380, CY + 220);
            DGRBP::Connect(CorrPos->GetReturnValuePin(), CDist->FindPin(TEXT("Point")));
            DGRBP::Connect(RayO, CDist->FindPin(TEXT("LineOrigin")));
            DGRBP::Connect(RayD, CDist->FindPin(TEXT("LineDirection")));
            UK2Node_CallFunction* CCloser = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), CX + 480, CY + 180);
            DGRBP::Connect(CDist->GetReturnValuePin(), CCloser->FindPin(TEXT("A")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_BestCardDist"), CX + 380, CY + 120)->FindPin(TEXT("L_BestCardDist")), CCloser->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrCW = DGRBP::AddBranch(G, CX + 440, CY);
            DGRBP::Exec(AftCorr, BrCW, AftCorrPin);
            DGRBP::Connect(CCloser->GetReturnValuePin(), BrCW->GetConditionPin());
            UK2Node_VariableSet* SetCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestCard"), CX + 540, CY - 80);
            SetCI->FindPin(TEXT("L_BestCard"))->DefaultValue = FString::FromInt(i);
            UK2Node_VariableSet* SetCD = DGRBP::AddLocalVarSet(G, G, TEXT("L_BestCardDist"), CX + 620, CY - 80);
            DGRBP::Connect(CDist->GetReturnValuePin(), SetCD->FindPin(TEXT("L_BestCardDist")));
            DGRBP::Exec(BrCW, SetCI, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCI, SetCD);
            UK2Node_ExecutionSequence* MC = DGRBP::AddSequence(G, 1, CX + 660, CY);
            DGRBP::Exec(SetCD, MC);
            DGRBP::Exec(BrCW, MC, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrInH, MC, UEdGraphSchema_K2::PN_Else);
            CCur = MC;
            CPin = TEXT("then_0");
        }
        Res->NodePosX = 14200;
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

    // ========================================================================
    // 2c. DGR Hand Choice Helpers & Handlers (WB_Choise / WB_ChoiseHandItem_Right)
    // ========================================================================

    // SendChoiceHandState(GestureId: FName) -> deduplicated OwningBridge->Server_SetChoiceHandState(GestureId)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("SendChoiceHandState"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InGest = DGRBP::RequirePin(Entry, TEXT("GestureId"), OutErr);
        if (!InGest) return false;
        UK2Node_CallFunction* Diff = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 180, 140);
        DGRBP::Connect(InGest, Diff->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastSentChoiceGesture"), 20, 180)->FindPin(TEXT("LastSentChoiceGesture")), Diff->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrDiff = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrDiff);
        DGRBP::Connect(Diff->GetReturnValuePin(), BrDiff->GetConditionPin());
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("LastSentChoiceGesture"), 580, 0);
        DGRBP::Connect(InGest, SetLast->FindPin(TEXT("LastSentChoiceGesture")));
        DGRBP::Exec(BrDiff, SetLast, UEdGraphSchema_K2::PN_Then);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 820, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("OwningBridge"), 640, 120)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(SetLast, CastBr);
        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SetChoiceHandState"), 1100, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InGest, CallRpc->FindPin(TEXT("ChoiceGestureId")));
        DGRBP::Exec(CastBr, CallRpc);
    }

    // UpdateHandVisualState(bIsLeft: bool)
    // Updates Obi texture (Normal/Focus x 1W/2W), BrushSize, Btn enabled, Visual opacity (1.0/0.7), text & coin colors
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("UpdateHandVisualState"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InLeft = DGRBP::RequirePin(Entry, TEXT("bIsLeft"), OutErr);
        if (!InLeft) return false;

        UK2Node_IfThenElse* BrSide = DGRBP::AddBranch(G, 200, 0);
        DGRBP::Exec(Entry, BrSide);
        DGRBP::Connect(InLeft, BrSide->GetConditionPin());

        auto BuildSide = [&](bool bLeft, UEdGraphNode* Prev, FName PrevPin, int32 BY) {
            const TCHAR* HovVar  = bLeft ? TEXT("bHandLeftHovered")   : TEXT("bHandRightHovered");
            const TCHAR* EnVar   = bLeft ? TEXT("bHandLeftEnabled")   : TEXT("bHandRightEnabled");
            const TCHAR* CoinVar = bLeft ? TEXT("bHandLeftUseCoin")   : TEXT("bHandRightUseCoin");
            const TCHAR* ObiVar  = bLeft ? TEXT("ImgObiLeft")         : TEXT("ImgObiRight");
            const TCHAR* VisVar  = bLeft ? TEXT("VisualHandLeft")     : TEXT("VisualHandRight");
            const TCHAR* BtnVar  = bLeft ? TEXT("BtnHandLeft")        : TEXT("BtnHandRight");
            const TCHAR* TxtVar  = bLeft ? TEXT("TxtHandLeft")        : TEXT("TxtHandRight");
            const TCHAR* CTxtVar = bLeft ? TEXT("TxtCoinLeft")        : TEXT("TxtCoinRight");
            const TCHAR* Norm1W  = bLeft
                ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L")
                : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R");
            const TCHAR* Norm2W  = bLeft
                ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_2W_L.T_DGR_HandObi_Normal_2W_L")
                : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_2W_R.T_DGR_HandObi_Normal_2W_R");
            const TCHAR* Foc1W   = bLeft
                ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L")
                : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R");
            const TCHAR* Foc2W   = bLeft
                ? TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_2W_L.T_DGR_HandObi_Focus_2W_L")
                : TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_2W_R.T_DGR_HandObi_Focus_2W_R");

            UEdGraphPin* HovPin  = DGRBP::AddVarGet(G, HovVar,  340, BY + 160)->FindPin(HovVar);
            UEdGraphPin* EnPin   = DGRBP::AddVarGet(G, EnVar,   340, BY + 220)->FindPin(EnVar);
            UEdGraphPin* CoinPin = DGRBP::AddVarGet(G, CoinVar, 340, BY + 280)->FindPin(CoinVar);

            // Pick Obi texture path
            UK2Node_CallFunction* NormSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 520, BY + 180);
            DGRBP::Connect(CoinPin, NormSel->FindPin(TEXT("bPickA")));
            NormSel->FindPin(TEXT("A"))->DefaultValue = Norm2W;
            NormSel->FindPin(TEXT("B"))->DefaultValue = Norm1W;
            UK2Node_CallFunction* FocSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 520, BY + 280);
            DGRBP::Connect(CoinPin, FocSel->FindPin(TEXT("bPickA")));
            FocSel->FindPin(TEXT("A"))->DefaultValue = Foc2W;
            FocSel->FindPin(TEXT("B"))->DefaultValue = Foc1W;
            UK2Node_CallFunction* PathSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 720, BY + 200);
            DGRBP::Connect(HovPin, PathSel->FindPin(TEXT("bPickA")));
            DGRBP::Connect(FocSel->GetReturnValuePin(), PathSel->FindPin(TEXT("A")));
            DGRBP::Connect(NormSel->GetReturnValuePin(), PathSel->FindPin(TEXT("B")));

            UEdGraphNode* Cur = Detail::WireSetImgFromPath(G, ObiVar, PathSel->GetReturnValuePin(), 500, BY, Prev, PrevPin);

            // Set BrushSize: 504x175 for 2W (coin), 496x113 for 1W
            UK2Node_CallFunction* WSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2340, BY + 180);
            DGRBP::Connect(CoinPin, WSel->FindPin(TEXT("bPickA")));
            WSel->FindPin(TEXT("A"))->DefaultValue = TEXT("504.0");
            WSel->FindPin(TEXT("B"))->DefaultValue = TEXT("496.0");
            UK2Node_CallFunction* HSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2340, BY + 260);
            DGRBP::Connect(CoinPin, HSel->FindPin(TEXT("bPickA")));
            HSel->FindPin(TEXT("A"))->DefaultValue = TEXT("175.0");
            HSel->FindPin(TEXT("B"))->DefaultValue = TEXT("113.0");
            Cur = Detail::WireSetBrushSize(G, ObiVar, WSel->GetReturnValuePin(), HSel->GetReturnValuePin(), 2520, BY, Cur, TEXT("then_0"));

            // Set button enabled & visual opacity (1.0 enabled, 0.7 disabled)
            Cur = Detail::WireSetEnabled(G, BtnVar, EnPin, 2860, BY, Cur);
            UK2Node_CallFunction* OpSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 3080, BY + 160);
            DGRBP::Connect(EnPin, OpSel->FindPin(TEXT("bPickA")));
            OpSel->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            OpSel->FindPin(TEXT("B"))->DefaultValue = TEXT("0.7");
            Cur = Detail::WireSetRenderOpacity(G, VisVar, OpSel->GetReturnValuePin(), 3260, BY, Cur);

            // Text & coin colors: hover -> near-black (0.009721, 0.006995, 0.009721), normal -> white / #FF005A
            UK2Node_IfThenElse* BrHov = DGRBP::AddBranch(G, 3620, BY);
            DGRBP::Exec(Cur, BrHov);
            DGRBP::Connect(HovPin, BrHov->GetConditionPin());
            UEdGraphNode* TC1 = Detail::WireSetTextColor(G, TxtVar,  0.009721f, 0.006995f, 0.009721f, 1.0f, 3860, BY - 160, BrHov, UEdGraphSchema_K2::PN_Then);
            Detail::WireSetTextColor(G, CTxtVar, 0.009721f, 0.006995f, 0.009721f, 1.0f, 4340, BY - 160, TC1);
            UEdGraphNode* TC2 = Detail::WireSetTextColor(G, TxtVar,  1.0f, 1.0f, 1.0f, 1.0f, 3860, BY + 120, BrHov, UEdGraphSchema_K2::PN_Else);
            Detail::WireSetTextColor(G, CTxtVar, 1.0f, 0.0f, 0.102241f, 1.0f, 4340, BY + 120, TC2);
        };
        BuildSide(true,  BrSide, UEdGraphSchema_K2::PN_Then, -400);
        BuildSide(false, BrSide, UEdGraphSchema_K2::PN_Else,  400);
    }

    // SyncChoiceModeUI(): derives ActiveChoiceMode from HUD state, updates both hands, drives enter/idle/exit gestures
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("SyncChoiceModeUI"), Entry, OutErr);
        if (!G) return false;

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_OldMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_NewMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Save L_OldMode
        UK2Node_VariableSet* SetOld = DGRBP::AddLocalVarSet(G, G, TEXT("L_OldMode"), 200, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), 40, 120)->FindPin(TEXT("ActiveChoiceMode")), SetOld->FindPin(TEXT("L_OldMode")));
        UK2Node_CallFunction* Free = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), -420, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoicePending"), -600, -120)->FindPin(TEXT("bHandChoicePending")), Free->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrFree = DGRBP::AddBranch(G, -220, -240);
        DGRBP::Exec(Entry, BrFree); DGRBP::Connect(Free->GetReturnValuePin(), BrFree->GetConditionPin());
        DGRBP::Exec(BrFree, SetOld, UEdGraphSchema_K2::PN_Then);

        // Compute L_NewMode: !bLastVisible->0, bConfirmStopOpen->1, Phase==1->2, Phase==10->3, Phase==13->4, bDiscardMode->6, Phase==3->5, else 0
        auto EqPh = [&](int32 Val, int32 OX, int32 OY) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBattlePhase"), OX - 140, OY)->FindPin(TEXT("CachedBattlePhase")), E->FindPin(TEXT("A")));
            E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return E->GetReturnValuePin();
        };
        auto SelInt = [&](UEdGraphPin* Cond, int32 A, UEdGraphPin* BPin, int32 DefB, int32 OX, int32 OY) {
            UK2Node_CallFunction* S = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), OX, OY);
            DGRBP::Connect(Cond, S->FindPin(TEXT("bPickA")));
            S->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(A);
            if (BPin) DGRBP::Connect(BPin, S->FindPin(TEXT("B")));
            else S->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(DefB);
            return S->GetReturnValuePin();
        };
        UEdGraphPin* M3  = SelInt(EqPh(3, 520, 480), 5, nullptr, 0, 680, 480);
        UEdGraphPin* MD  = SelInt(DGRBP::AddVarGet(G, TEXT("bDiscardMode"), 520, 400)->FindPin(TEXT("bDiscardMode")), 6, M3, 0, 680, 400);
        UEdGraphPin* M13 = SelInt(EqPh(13, 520, 320), 4, MD, 0, 680, 320);
        UEdGraphPin* M10 = SelInt(EqPh(10, 520, 240), 3, M13, 0, 680, 240);
        UEdGraphPin* M1  = SelInt(EqPh(1, 520, 160), 2, M10, 0, 680, 160);
        UEdGraphPin* MCf = SelInt(DGRBP::AddVarGet(G, TEXT("bConfirmStopOpen"), 520, 80)->FindPin(TEXT("bConfirmStopOpen")), 1, M1, 0, 680, 80);
        UEdGraphPin* MVis = SelInt(DGRBP::AddVarGet(G, TEXT("bLastVisible"), 520, 20)->FindPin(TEXT("bLastVisible")), 0, MCf, 0, 680, 20);
        // Flip because we want bLastVisible ? MCf : 0
        UK2Node_CallFunction* MFinalN = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 860, 120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bLastVisible"), 700, 120)->FindPin(TEXT("bLastVisible")), MFinalN->FindPin(TEXT("bPickA")));
        DGRBP::Connect(MCf, MFinalN->FindPin(TEXT("A")));
        MFinalN->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        (void)MVis;

        UK2Node_VariableSet* SetNewL = DGRBP::AddLocalVarSet(G, G, TEXT("L_NewMode"), 1040, 0);
        DGRBP::Connect(MFinalN->GetReturnValuePin(), SetNewL->FindPin(TEXT("L_NewMode")));
        UK2Node_VariableSet* SetCurM = DGRBP::AddVarSet(G, TEXT("ActiveChoiceMode"), 1240, 0);
        DGRBP::Connect(MFinalN->GetReturnValuePin(), SetCurM->FindPin(TEXT("ActiveChoiceMode")));
        DGRBP::Exec(SetOld, SetNewL);
        DGRBP::Exec(SetNewL, SetCurM);

        UEdGraphPin* NewPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_NewMode"), 1420, 160)->FindPin(TEXT("L_NewMode"));
        UEdGraphPin* OldPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_OldMode"), 1420, 220)->FindPin(TEXT("L_OldMode"));

        auto EqM = [&](int32 Val, int32 OX, int32 OY) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(NewPin, E->FindPin(TEXT("A")));
            E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return E->GetReturnValuePin();
        };
        auto OrP = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
            UK2Node_CallFunction* O = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), OX, OY);
            DGRBP::Connect(A, O->FindPin(TEXT("A")));
            DGRBP::Connect(B, O->FindPin(TEXT("B")));
            return O->GetReturnValuePin();
        };

        // Show Left for modes 1, 2, 3, 4; Show Right for modes 1..6
        UK2Node_CallFunction* ShowL = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), 1620, 120);
        DGRBP::Connect(NewPin, ShowL->FindPin(TEXT("Value")));
        ShowL->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
        ShowL->FindPin(TEXT("Max"))->DefaultValue = TEXT("4");
        UK2Node_CallFunction* ShowR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1620, 220);
        DGRBP::Connect(NewPin, ShowR->FindPin(TEXT("A")));
        ShowR->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UEdGraphNode* Cur = Detail::WireSetVisCond(G, TEXT("BoxHandChoiceLeft"),  ShowL->GetReturnValuePin(), ESlateVisibility::SelfHitTestInvisible, ESlateVisibility::Collapsed, 1820, 0, SetCurM);
        Cur = Detail::WireSetVisCond(G, TEXT("BoxHandChoiceRight"), ShowR->GetReturnValuePin(), ESlateVisibility::SelfHitTestInvisible, ESlateVisibility::Collapsed, 2400, 0, Cur, TEXT("then_0"));

        // Coin flag: Left coin in modes 2, 3; Right coin false for all current modes
        UEdGraphPin* IsM2 = EqM(2, 2940, 180);
        UEdGraphPin* IsM3 = EqM(3, 2940, 240);
        UEdGraphPin* LeftCoin = OrP(IsM2, IsM3, 3100, 210);
        UK2Node_VariableSet* SetLCoin = DGRBP::AddVarSet(G, TEXT("bHandLeftUseCoin"), 3260, 0);
        DGRBP::Connect(LeftCoin, SetLCoin->FindPin(TEXT("bHandLeftUseCoin")));
        UK2Node_VariableSet* SetRCoin = DGRBP::AddVarSet(G, TEXT("bHandRightUseCoin"), 3460, 0);
        SetRCoin->FindPin(TEXT("bHandRightUseCoin"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Cur, SetLCoin, TEXT("then_0"));
        DGRBP::Exec(SetLCoin, SetRCoin);

        Cur = Detail::WireSetVisCond(G, TEXT("BoxCoinLeft"),  LeftCoin, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed, 3660, 0, SetRCoin);
        Cur = Detail::WireSetVis(G, TEXT("BoxCoinRight"), ESlateVisibility::Collapsed, 4240, 0, Cur, TEXT("then_0"));

        // NoLoop = (mode 2 || 3), MuteLeftSE = (mode 3)
        UK2Node_VariableSet* SetNoLoop = DGRBP::AddVarSet(G, TEXT("bHandChoiceIsNoLoop"), 4520, 0);
        DGRBP::Connect(LeftCoin, SetNoLoop->FindPin(TEXT("bHandChoiceIsNoLoop")));
        UK2Node_VariableSet* SetMuteL = DGRBP::AddVarSet(G, TEXT("bHandChoiceMuteLeftSE"), 4740, 0);
        DGRBP::Connect(IsM3, SetMuteL->FindPin(TEXT("bHandChoiceMuteLeftSE")));
        DGRBP::Exec(Cur, SetNoLoop);
        DGRBP::Exec(SetNoLoop, SetMuteL);

        // Left & Right text labels
        auto SelStrV = [&](UEdGraphPin* Cond, const TCHAR* VarA, UEdGraphPin* BPin, int32 OX, int32 OY) {
            UK2Node_CallFunction* S = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), OX, OY);
            DGRBP::Connect(Cond, S->FindPin(TEXT("bPickA")));
            DGRBP::Connect(DGRBP::AddVarGet(G, VarA, OX - 140, OY)->FindPin(VarA), S->FindPin(TEXT("A")));
            if (BPin) DGRBP::Connect(BPin, S->FindPin(TEXT("B")));
            else S->FindPin(TEXT("B"))->DefaultValue = TEXT("");
            return S->GetReturnValuePin();
        };
        UEdGraphPin* L4 = SelStrV(EqM(4, 4960, 340), TEXT("CachedDrawContinueLaterLabel"), nullptr, 5120, 340);
        UEdGraphPin* L3 = SelStrV(EqM(3, 4960, 260), TEXT("CachedRerollRuleLabel"),        L4,      5120, 260);
        UEdGraphPin* L2 = SelStrV(EqM(2, 4960, 180), TEXT("CachedRerollBoardLabel"),       L3,      5120, 180);
        UEdGraphPin* L1 = SelStrV(EqM(1, 4960, 100), TEXT("CachedConfirmNoLabel"),         L2,      5120, 100);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtHandLeft"), L1, 4980, 0, SetMuteL);

        UEdGraphPin* R6 = SelStrV(EqM(6, 5360, 500), TEXT("CachedDiscardLabel"),     nullptr, 5520, 500);
        UEdGraphPin* R5 = SelStrV(EqM(5, 5360, 420), TEXT("CachedPickShotLabel"),    R6,      5520, 420);
        UEdGraphPin* R4 = SelStrV(EqM(4, 5360, 340), TEXT("CachedDrawRestartLabel"), R5,      5520, 340);
        UEdGraphPin* R3 = SelStrV(EqM(3, 5360, 260), TEXT("CachedAcceptRuleLabel"),  R4,      5520, 260);
        UEdGraphPin* R2 = SelStrV(EqM(2, 5360, 180), TEXT("CachedPlayBoardLabel"),   R3,      5520, 180);
        UEdGraphPin* R1 = SelStrV(EqM(1, 5360, 100), TEXT("CachedConfirmYesLabel"),  R2,      5520, 100);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtHandRight"), R1, 5380, 0, Cur, TEXT("then_0"));

        // Left coin cost text
        UK2Node_CallFunction* CostSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 5760, 180);
        DGRBP::Connect(EqM(3, 5600, 180), CostSel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedRuleChangeCost"), 5600, 240)->FindPin(TEXT("CachedRuleChangeCost")), CostSel->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedRerollCost"),     5600, 300)->FindPin(TEXT("CachedRerollCost")),     CostSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* CostStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 5920, 180);
        DGRBP::Connect(CostSel->GetReturnValuePin(), CostStr->FindPin(TEXT("InInt")));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtCoinLeft"), CostStr->GetReturnValuePin(), 5800, 0, Cur, TEXT("then_0"));

        // Enabled flags: Left = (mode==1) || (mode==2 && bCachedCanAffordBoardRR) || (mode==3 && bCachedCanAffordRuleRR)
        //                Right = (mode!=5) || bCachedCanConfirmDiscard
        auto SelBool = [&](UEdGraphPin* Cond, UEdGraphPin* PinA, bool DefA, UEdGraphPin* PinB, bool DefB, int32 OX, int32 OY) {
            UK2Node_CallFunction* S = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), OX, OY);
            DGRBP::Connect(Cond, S->FindPin(TEXT("bPickA")));
            if (PinA) {
                UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), OX - 140, OY);
                DGRBP::Connect(PinA, C->FindPin(TEXT("InBool")));
                DGRBP::Connect(C->GetReturnValuePin(), S->FindPin(TEXT("A")));
            } else {
                S->FindPin(TEXT("A"))->DefaultValue = DefA ? TEXT("1") : TEXT("0");
            }
            if (PinB) {
                UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), OX - 140, OY + 60);
                DGRBP::Connect(PinB, C->FindPin(TEXT("InBool")));
                DGRBP::Connect(C->GetReturnValuePin(), S->FindPin(TEXT("B")));
            } else {
                S->FindPin(TEXT("B"))->DefaultValue = DefB ? TEXT("1") : TEXT("0");
            }
            UK2Node_CallFunction* OutB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), OX + 140, OY);
            DGRBP::Connect(S->GetReturnValuePin(), OutB->FindPin(TEXT("A")));
            OutB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            return OutB->GetReturnValuePin();
        };
        UEdGraphPin* EnL4 = SelBool(EqM(4, 6160, 340), nullptr, true, nullptr, false, 6320, 340);
        UEdGraphPin* EnL3 = SelBool(EqM(3, 6160, 260), DGRBP::AddVarGet(G, TEXT("bCachedCanAffordRuleRR"),  6000, 320)->FindPin(TEXT("bCachedCanAffordRuleRR")),  true, EnL4, false, 6320, 260);
        UEdGraphPin* EnL2 = SelBool(EqM(2, 6160, 180), DGRBP::AddVarGet(G, TEXT("bCachedCanAffordBoardRR"), 6000, 240)->FindPin(TEXT("bCachedCanAffordBoardRR")), true, EnL3, false, 6320, 180);
        UEdGraphPin* EnL  = SelBool(EqM(1, 6160, 100), nullptr, true, EnL2, false, 6320, 100);
        UEdGraphPin* EnR  = SelBool(EqM(6, 6160, 420), DGRBP::AddVarGet(G, TEXT("bCachedCanConfirmDiscard"), 6000, 480)->FindPin(TEXT("bCachedCanConfirmDiscard")), true, nullptr, true, 6320, 420);

        UK2Node_VariableSet* SetEnL = DGRBP::AddVarSet(G, TEXT("bHandLeftEnabled"), 6260, 0);
        DGRBP::Connect(EnL, SetEnL->FindPin(TEXT("bHandLeftEnabled")));
        UK2Node_VariableSet* SetEnR = DGRBP::AddVarSet(G, TEXT("bHandRightEnabled"), 6460, 0);
        DGRBP::Connect(EnR, SetEnR->FindPin(TEXT("bHandRightEnabled")));
        DGRBP::Exec(Cur, SetEnL, TEXT("then_0"));
        DGRBP::Exec(SetEnL, SetEnR);

        // Mode / hand-card-presence / cleared-gesture change detection:
        // Also refreshes pose when HandCount flips 0 <-> >0 in Phase 3 (mode >= 5) OR when LastSentChoiceGesture == None (post-snap restore!)
        UK2Node_CallFunction* HasCardsNow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 6460, 260);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHandLen"), 6300, 260)->FindPin(TEXT("LocalHandLen")), HasCardsNow->FindPin(TEXT("A")));
        HasCardsNow->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CardsChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_BoolBool"), 6600, 260);
        DGRBP::Connect(HasCardsNow->GetReturnValuePin(), CardsChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bLastHandHasCards"), 6440, 320)->FindPin(TEXT("bLastHandHasCards")), CardsChg->FindPin(TEXT("B")));
        UK2Node_CallFunction* NewIsRO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 6600, 200);
        DGRBP::Connect(NewPin, NewIsRO->FindPin(TEXT("A"))); NewIsRO->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UK2Node_CallFunction* CardPoseChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 6740, 220);
        DGRBP::Connect(NewIsRO->GetReturnValuePin(), CardPoseChg->FindPin(TEXT("A")));
        DGRBP::Connect(CardsChg->GetReturnValuePin(), CardPoseChg->FindPin(TEXT("B")));

        UK2Node_CallFunction* NewGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 6600, 380);
        DGRBP::Connect(NewPin, NewGt0->FindPin(TEXT("A"))); NewGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* GestIsNone = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 6600, 440);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastSentChoiceGesture"), 6420, 440)->FindPin(TEXT("LastSentChoiceGesture")), GestIsNone->FindPin(TEXT("A")));
        GestIsNone->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* NeedRevive = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 6760, 400);
        DGRBP::Connect(NewGt0->GetReturnValuePin(), NeedRevive->FindPin(TEXT("A")));
        DGRBP::Connect(GestIsNone->GetReturnValuePin(), NeedRevive->FindPin(TEXT("B")));

        UK2Node_CallFunction* ModeChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 6600, 140);
        DGRBP::Connect(NewPin, ModeChg->FindPin(TEXT("A")));
        DGRBP::Connect(OldPin, ModeChg->FindPin(TEXT("B")));
        UK2Node_CallFunction* AnyChg1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6760, 160);
        DGRBP::Connect(ModeChg->GetReturnValuePin(), AnyChg1->FindPin(TEXT("A")));
        DGRBP::Connect(CardPoseChg->GetReturnValuePin(), AnyChg1->FindPin(TEXT("B")));
        UK2Node_CallFunction* AnyChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6880, 180);
        DGRBP::Connect(AnyChg1->GetReturnValuePin(), AnyChg->FindPin(TEXT("A")));
        DGRBP::Connect(NeedRevive->GetReturnValuePin(), AnyChg->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetLastHC = DGRBP::AddVarSet(G, TEXT("bLastHandHasCards"), 6620, 0);
        DGRBP::Connect(HasCardsNow->GetReturnValuePin(), SetLastHC->FindPin(TEXT("bLastHandHasCards")));
        DGRBP::Exec(SetEnR, SetLastHC);

        UK2Node_IfThenElse* BrChg = DGRBP::AddBranch(G, 6860, 0);
        DGRBP::Exec(SetLastHC, BrChg);
        DGRBP::Connect(AnyChg->GetReturnValuePin(), BrChg->GetConditionPin());

        // Clear hover & alphas on mode change
        UK2Node_VariableSet* ClrHL = DGRBP::AddVarSet(G, TEXT("bHandLeftHovered"), 7060, -160);
        ClrHL->FindPin(TEXT("bHandLeftHovered"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrHR = DGRBP::AddVarSet(G, TEXT("bHandRightHovered"), 7220, -160);
        ClrHR->FindPin(TEXT("bHandRightHovered"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrAL = DGRBP::AddVarSet(G, TEXT("HandLeftHoverAlpha"), 7380, -160);
        ClrAL->FindPin(TEXT("HandLeftHoverAlpha"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ClrAR = DGRBP::AddVarSet(G, TEXT("HandRightHoverAlpha"), 7540, -160);
        ClrAR->FindPin(TEXT("HandRightHoverAlpha"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(BrChg, ClrHL, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrHL, ClrHR);
        DGRBP::Exec(ClrHR, ClrAL);
        DGRBP::Exec(ClrAL, ClrAR);

        // If NewMode == 0 -> clear bNoGestureLock and SendChoiceHandState("None")
        UK2Node_IfThenElse* BrExit = DGRBP::AddBranch(G, 7740, -160);
        DGRBP::Exec(ClrAR, BrExit);
        DGRBP::Connect(EqM(0, 7600, -20), BrExit->GetConditionPin());
        UK2Node_VariableSet* ClrNoLk = DGRBP::AddVarSet(G, TEXT("bNoGestureLock"), 7900, -280);
        ClrNoLk->FindPin(TEXT("bNoGestureLock"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* SendNone = DGRBP::AddSelfCall(G, TEXT("SendChoiceHandState"), 8160, -280);
        SendNone->FindPin(TEXT("GestureId"))->DefaultValue = TEXT("None");
        DGRBP::Exec(BrExit, ClrNoLk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrNoLk, SendNone);

        // Else if OldMode == 0 -> SendChoiceHandState("ChoiceEnter") + timer 0.50s FinishChoiceEnterAnim
        UK2Node_CallFunction* OldWas0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 7840, 40);
        DGRBP::Connect(OldPin, OldWas0->FindPin(TEXT("A")));
        OldWas0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrEnter = DGRBP::AddBranch(G, 8000, -60);
        DGRBP::Exec(BrExit, BrEnter, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(OldWas0->GetReturnValuePin(), BrEnter->GetConditionPin());
        UK2Node_CallFunction* SendEnt = DGRBP::AddSelfCall(G, TEXT("SendChoiceHandState"), 8240, -140);
        SendEnt->FindPin(TEXT("GestureId"))->DefaultValue = TEXT("ChoiceEnter");
        UK2Node_CallFunction* TmrEnt = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 8500, -140);
        TmrEnt->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishChoiceEnterAnim");
        TmrEnt->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.50");
        TmrEnt->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrEnter, SendEnt, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SendEnt, TmrEnt);

        // Else (old > 0 && new > 0) -> Mode >= 5: LeftHand_Cards ONLY when LocalHandLen > 0, else ChoiceIdle_RightOnly! Mode < 5: ChoiceIdle_Both
        UK2Node_CallFunction* Mode5Nm = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 8100, 220);
        DGRBP::Connect(HasCardsNow->GetReturnValuePin(), Mode5Nm->FindPin(TEXT("bPickA")));
        Mode5Nm->FindPin(TEXT("A"))->DefaultValue = TEXT("LeftHand_Cards");
        Mode5Nm->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceIdle_RightOnly");
        UK2Node_CallFunction* IdleNm = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 8260, 140);
        DGRBP::Connect(NewIsRO->GetReturnValuePin(), IdleNm->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Mode5Nm->GetReturnValuePin(), IdleNm->FindPin(TEXT("A")));
        IdleNm->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceIdle_Both");
        UK2Node_CallFunction* IdleToN = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 8420, 140);
        DGRBP::Connect(IdleNm->GetReturnValuePin(), IdleToN->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SendIdle = DGRBP::AddSelfCall(G, TEXT("SendChoiceHandState"), 8520, 20);
        DGRBP::Connect(IdleToN->GetReturnValuePin(), SendIdle->FindPin(TEXT("GestureId")));
        DGRBP::Exec(BrEnter, SendIdle, UEdGraphSchema_K2::PN_Else);

        // Always refresh left & right visuals (texture, size, enabled, opacity, colors)
        UK2Node_ExecutionSequence* MergeV = DGRBP::AddSequence(G, 1, 8760, 0);
        DGRBP::Exec(BrChg, MergeV, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SendNone, MergeV);
        DGRBP::Exec(TmrEnt, MergeV);
        DGRBP::Exec(SendIdle, MergeV);
        UK2Node_CallFunction* UpdL = DGRBP::AddSelfCall(G, TEXT("UpdateHandVisualState"), 8960, 0);
        UpdL->FindPin(TEXT("bIsLeft"))->DefaultValue = TEXT("true");
        UK2Node_CallFunction* UpdR = DGRBP::AddSelfCall(G, TEXT("UpdateHandVisualState"), 9220, 0);
        UpdR->FindPin(TEXT("bIsLeft"))->DefaultValue = TEXT("false");
        DGRBP::Exec(MergeV, UpdL, TEXT("then_0"));
        DGRBP::Exec(UpdL, UpdR);
    }

    // Hover / Unhover handlers for left & right hands
    auto AddHandHoverHandler = [&](bool bLeft, bool bHover) {
        const TCHAR* FnName = bLeft
            ? (bHover ? TEXT("HandleHandLeftHovered")  : TEXT("HandleHandLeftUnhovered"))
            : (bHover ? TEXT("HandleHandRightHovered") : TEXT("HandleHandRightUnhovered"));
        const TCHAR* HovVar = bLeft ? TEXT("bHandLeftHovered") : TEXT("bHandRightHovered");
        const TCHAR* EnVar  = bLeft ? TEXT("bHandLeftEnabled") : TEXT("bHandRightEnabled");
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, FnName, Entry);

        UK2Node_CallFunction* Free = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), -420, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoicePending"), -600, -120)->FindPin(TEXT("bHandChoicePending")), Free->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrFree = DGRBP::AddBranch(G, -220, -240);
        DGRBP::Exec(Entry, BrFree); DGRBP::Connect(Free->GetReturnValuePin(), BrFree->GetConditionPin());
        UEdGraphNode* StartNode = BrFree;
        FName StartPin = UEdGraphSchema_K2::PN_Then;
        // Mode guard: prevents delayed Slate OnUnhovered after hiding buttons from reviving hands during shot selection!
        UEdGraphPin* ModeOkPin = nullptr;
        if (bLeft) {
            UK2Node_CallFunction* InR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), 40, 220);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), -120, 220)->FindPin(TEXT("ActiveChoiceMode")), InR->FindPin(TEXT("Value")));
            InR->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
            InR->FindPin(TEXT("Max"))->DefaultValue = TEXT("4");
            ModeOkPin = InR->GetReturnValuePin();
        } else {
            UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 40, 220);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), -120, 220)->FindPin(TEXT("ActiveChoiceMode")), Gt0->FindPin(TEXT("A")));
            Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            ModeOkPin = Gt0->GetReturnValuePin();
        }
        UK2Node_IfThenElse* BrMode = DGRBP::AddBranch(G, 100, 0);
        DGRBP::Exec(StartNode, BrMode, StartPin);
        DGRBP::Connect(ModeOkPin, BrMode->GetConditionPin());
        StartNode = BrMode;
        StartPin = UEdGraphSchema_K2::PN_Then;
        if (bHover) {
            UK2Node_IfThenElse* BrEn = DGRBP::AddBranch(G, 260, 0);
            DGRBP::Exec(StartNode, BrEn, StartPin);
            DGRBP::Connect(DGRBP::AddVarGet(G, EnVar, 100, 120)->FindPin(EnVar), BrEn->GetConditionPin());
            StartNode = BrEn;
        }
        UK2Node_VariableSet* SetH = DGRBP::AddVarSet(G, HovVar, 420, 0);
        SetH->FindPin(HovVar)->DefaultValue = bHover ? TEXT("true") : TEXT("false");
        DGRBP::Exec(StartNode, SetH, StartPin);
        UK2Node_CallFunction* Upd = DGRBP::AddSelfCall(G, TEXT("UpdateHandVisualState"), 660, 0);
        Upd->FindPin(TEXT("bIsLeft"))->DefaultValue = bLeft ? TEXT("true") : TEXT("false");
        DGRBP::Exec(SetH, Upd);

        UEdGraphNode* AfterSE = Upd;
        FName AfterSEPin = UEdGraphSchema_K2::PN_Then;
        if (bHover) {
            AfterSE = Detail::WirePlayClickSE(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_FocusHand.SW_DGR_FocusHand"), 900, 0, Upd);
            AfterSEPin = TEXT("then_0");
        }

        // SendChoiceHandState(ChoiceHover_L / ChoiceHover_R / LeftHand_Cards / ChoiceIdle_Both)
        UK2Node_CallFunction* IsRO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2980, 160);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), 2820, 160)->FindPin(TEXT("ActiveChoiceMode")), IsRO->FindPin(TEXT("A")));
        IsRO->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UK2Node_CallFunction* SelG = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3140, 160);
        DGRBP::Connect(IsRO->GetReturnValuePin(), SelG->FindPin(TEXT("bPickA")));
        if (bHover) {
            SelG->FindPin(TEXT("A"))->DefaultValue = bLeft ? TEXT("ChoiceHover_L") : TEXT("LeftHand_Cards");
            SelG->FindPin(TEXT("B"))->DefaultValue = bLeft ? TEXT("ChoiceHover_L") : TEXT("ChoiceHover_R");
        } else {
            SelG->FindPin(TEXT("A"))->DefaultValue = TEXT("LeftHand_Cards");
            SelG->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceIdle_Both");
        }
        UK2Node_CallFunction* ToNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 3320, 160);
        DGRBP::Connect(SelG->GetReturnValuePin(), ToNm->FindPin(TEXT("InString")));

        auto* FlushTimer=DGRBP::AddCall(G,UKismetSystemLibrary::StaticClass(),TEXT("K2_SetTimer"),3520,0);
        FlushTimer->FindPin(TEXT("FunctionName"))->DefaultValue=TEXT("FlushHandHoverState");
        FlushTimer->FindPin(TEXT("Time"))->DefaultValue=TEXT("0.025");FlushTimer->FindPin(TEXT("bLooping"))->DefaultValue=TEXT("false");
        DGRBP::Exec(AfterSE,FlushTimer,AfterSEPin);
    };
    AddHandHoverHandler(true,  true);
    AddHandHoverHandler(true,  false);
    AddHandHoverHandler(false, true);
    AddHandHoverHandler(false, false);

    {
 auto* HG=DGRBP::RequireEventGraph(WBP,OutErr);if(!HG)return false;
 auto* Ev=DGRBP::AddCustomEvent(HG,TEXT("FlushHandHoverState"),0,0,14600);
 auto* Pending=DGRBP::AddVarGet(HG,TEXT("bHandChoicePending"),0,14800);
 auto* Free=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("Not_PreBool"),200,14800);DGRBP::Connect(Pending->FindPin(TEXT("bHandChoicePending")),Free->FindPin(TEXT("A")));
 auto* NotNoLk=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("Not_PreBool"),200,14720);DGRBP::Connect(DGRBP::AddVarGet(HG,TEXT("bNoGestureLock"),0,14720)->FindPin(TEXT("bNoGestureLock")),NotNoLk->FindPin(TEXT("A")));
 auto* Free2=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),340,14760);DGRBP::Connect(Free->GetReturnValuePin(),Free2->FindPin(TEXT("A")));DGRBP::Connect(NotNoLk->GetReturnValuePin(),Free2->FindPin(TEXT("B")));
 auto* Guard=DGRBP::AddBranch(HG,520,14600);DGRBP::Exec(Ev,Guard);
 auto* HasMode=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("Greater_IntInt"),200,14900);DGRBP::Connect(DGRBP::AddVarGet(HG,TEXT("ActiveChoiceMode"),0,14900)->FindPin(TEXT("ActiveChoiceMode")),HasMode->FindPin(TEXT("A")));HasMode->FindPin(TEXT("B"))->DefaultValue=TEXT("0");
 auto* Allow=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),460,14900);DGRBP::Connect(Free2->GetReturnValuePin(),Allow->FindPin(TEXT("A")));DGRBP::Connect(HasMode->GetReturnValuePin(),Allow->FindPin(TEXT("B")));DGRBP::Connect(Allow->GetReturnValuePin(),Guard->GetConditionPin());
 auto Select=[&](UEdGraphPin* Cond,const TCHAR* A,const TCHAR* B){auto* N=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("SelectString"),600,14800);DGRBP::Connect(Cond,N->FindPin(TEXT("bPickA")));N->FindPin(TEXT("A"))->DefaultValue=A;N->FindPin(TEXT("B"))->DefaultValue=B;return N;};
 auto* RO=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("GreaterEqual_IntInt"),400,15000);DGRBP::Connect(DGRBP::AddVarGet(HG,TEXT("ActiveChoiceMode"),200,15000)->FindPin(TEXT("ActiveChoiceMode")),RO->FindPin(TEXT("A")));RO->FindPin(TEXT("B"))->DefaultValue=TEXT("5");
 auto* HasC=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("Greater_IntInt"),400,15280);DGRBP::Connect(DGRBP::AddVarGet(HG,TEXT("LocalHandLen"),200,15280)->FindPin(TEXT("LocalHandLen")),HasC->FindPin(TEXT("A")));HasC->FindPin(TEXT("B"))->DefaultValue=TEXT("0");
 auto* R=Select(DGRBP::AddVarGet(HG,TEXT("bHandRightHovered"),400,15100)->FindPin(TEXT("bHandRightHovered")),TEXT("ChoiceHover_R"),TEXT("ChoiceIdle_Both"));
 auto* ROnlyNoCard=Select(DGRBP::AddVarGet(HG,TEXT("bHandRightHovered"),400,15200)->FindPin(TEXT("bHandRightHovered")),TEXT("ChoiceHover_RightOnly"),TEXT("ChoiceIdle_RightOnly"));
 auto* ROnly=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("SelectString"),720,15240);DGRBP::Connect(HasC->GetReturnValuePin(),ROnly->FindPin(TEXT("bPickA")));ROnly->FindPin(TEXT("A"))->DefaultValue=TEXT("LeftHand_Cards");DGRBP::Connect(ROnlyNoCard->GetReturnValuePin(),ROnly->FindPin(TEXT("B")));
 auto* Right=DGRBP::AddCall(HG,UKismetMathLibrary::StaticClass(),TEXT("SelectString"),900,14800);DGRBP::Connect(RO->GetReturnValuePin(),Right->FindPin(TEXT("bPickA")));DGRBP::Connect(ROnly->GetReturnValuePin(),Right->FindPin(TEXT("A")));DGRBP::Connect(R->GetReturnValuePin(),Right->FindPin(TEXT("B")));
 auto* Final=Select(DGRBP::AddVarGet(HG,TEXT("bHandLeftHovered"),600,15300)->FindPin(TEXT("bHandLeftHovered")),TEXT("ChoiceHover_L"),TEXT("ChoiceIdle_Both"));DGRBP::Connect(Right->GetReturnValuePin(),Final->FindPin(TEXT("B")));
 auto* Name=DGRBP::AddCall(HG,UKismetStringLibrary::StaticClass(),TEXT("Conv_StringToName"),1000,14800);DGRBP::Connect(Final->GetReturnValuePin(),Name->FindPin(TEXT("InString")));
 auto* Send=DGRBP::AddSelfCall(HG,TEXT("SendChoiceHandState"),1200,14600);DGRBP::Connect(Name->GetReturnValuePin(),Send->FindPin(TEXT("GestureId")));DGRBP::Exec(Guard,Send,UEdGraphSchema_K2::PN_Then);
}
// HandleHandLeftClicked()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleHandLeftClicked"), Entry);
        UK2Node_CallFunction* InRL = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("InRange_IntInt"), 20, 220);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), -140, 220)->FindPin(TEXT("ActiveChoiceMode")), InRL->FindPin(TEXT("Value")));
        InRL->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
        InRL->FindPin(TEXT("Max"))->DefaultValue = TEXT("4");
        UK2Node_CallFunction* CanClickL = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 100, 140);
        DGRBP::Connect(InRL->GetReturnValuePin(), CanClickL->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandLeftEnabled"), -80, 120)->FindPin(TEXT("bHandLeftEnabled")), CanClickL->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrEn = DGRBP::AddBranch(G, 180, 0);
        UK2Node_CallFunction* Free = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), -420, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoicePending"), -600, -120)->FindPin(TEXT("bHandChoicePending")), Free->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrFree = DGRBP::AddBranch(G, -220, -240);
        DGRBP::Exec(Entry, BrFree); DGRBP::Connect(Free->GetReturnValuePin(), BrFree->GetConditionPin());
        DGRBP::Exec(BrFree, BrEn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanClickL->GetReturnValuePin(), BrEn->GetConditionPin());

        // Lock hover-cancel while ChoiceNo_L / ChoiceNo_Loop_L refuse animation plays to completion!
        UK2Node_VariableSet* LockNo = DGRBP::AddVarSet(G, TEXT("bNoGestureLock"), 290, 0);
        LockNo->FindPin(TEXT("bNoGestureLock"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrEn, LockNo, UEdGraphSchema_K2::PN_Then);

        // ClickHand SE unless MuteLeftHandSE
        UK2Node_IfThenElse* BrMute = DGRBP::AddBranch(G, 460, 0);
        DGRBP::Exec(LockNo, BrMute);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoiceMuteLeftSE"), 240, 140)->FindPin(TEXT("bHandChoiceMuteLeftSE")), BrMute->GetConditionPin());
        UEdGraphNode* PlayC1 = Detail::WirePlayClickSE(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"), 620, 80, BrMute, UEdGraphSchema_K2::PN_Else);
        UK2Node_ExecutionSequence* AftC1 = DGRBP::AddSequence(G, 1, 2740, 0);
        DGRBP::Exec(BrMute, AftC1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(PlayC1, AftC1, TEXT("then_0"));

        // Delay 0.25s -> ClickLeftHand2
        UK2Node_CallFunction* TmrSE2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2960, 0);
        TmrSE2->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PlayDelayedClickLeft2");
        TmrSE2->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        TmrSE2->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(AftC1, TmrSE2, TEXT("then_0"));

        // Send ChoiceNo_Loop_L / ChoiceNo_L
        UK2Node_CallFunction* SelNo = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 3160, 160);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoiceIsNoLoop"), 2980, 160)->FindPin(TEXT("bHandChoiceIsNoLoop")), SelNo->FindPin(TEXT("bPickA")));
        SelNo->FindPin(TEXT("A"))->DefaultValue = TEXT("ChoiceNo_Loop_L");
        SelNo->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceNo_L");
        UK2Node_CallFunction* NoNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 3340, 160);
        DGRBP::Connect(SelNo->GetReturnValuePin(), NoNm->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SendNo = DGRBP::AddSelfCall(G, TEXT("SendChoiceHandState"), 3240, 0);
        DGRBP::Connect(NoNm->GetReturnValuePin(), SendNo->FindPin(TEXT("GestureId")));
        DGRBP::Exec(TmrSE2, SendNo);

        // Always schedule RestoreChoiceIdleAfterNoLoop (1.35s for ChoiceNo_Loop_L, 0.95s for ChoiceNo_L) to release bNoGestureLock
        UK2Node_CallFunction* SelDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 3540, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoiceIsNoLoop"), 3380, 140)->FindPin(TEXT("bHandChoiceIsNoLoop")), SelDur->FindPin(TEXT("bPickA")));
        SelDur->FindPin(TEXT("A"))->DefaultValue = TEXT("1.35");
        SelDur->FindPin(TEXT("B"))->DefaultValue = TEXT("0.95");
        UK2Node_CallFunction* TmrRst = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 3740, 0);
        TmrRst->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RestoreChoiceIdleAfterNoLoop");
        DGRBP::Connect(SelDur->GetReturnValuePin(), TmrRst->FindPin(TEXT("Time")));
        TmrRst->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SendNo, TmrRst);
        UK2Node_ExecutionSequence* AftNL = DGRBP::AddSequence(G, 1, 4000, 0);
        DGRBP::Exec(TmrRst, AftNL);

        // Dispatch by ActiveChoiceMode: 1 -> ConfirmStopNo, 2 -> RerollBoard, 3 -> RerollRule, 4 -> DrawContinueLater
        UEdGraphPin* MPin = DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), 4020, 200)->FindPin(TEXT("ActiveChoiceMode"));
        auto EqM = [&](int32 V, int32 OX, int32 OY) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(MPin, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
            return E->GetReturnValuePin();
        };
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 4220, 0);
        DGRBP::Exec(AftNL, Br1, TEXT("then_0")); DGRBP::Connect(EqM(1, 4080, 120), Br1->GetConditionPin());
        DGRBP::Exec(Br1, DGRBP::AddSelfCall(G, TEXT("HandleConfirmStopNoClicked"), 4480, -120), UEdGraphSchema_K2::PN_Then);
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 4460, 80);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(EqM(2, 4320, 180), Br2->GetConditionPin());
        DGRBP::Exec(Br2, DGRBP::AddSelfCall(G, TEXT("HandleRerollClicked"), 4720, 0), UEdGraphSchema_K2::PN_Then);
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 4700, 160);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(EqM(3, 4560, 260), Br3->GetConditionPin());
        DGRBP::Exec(Br3, DGRBP::AddSelfCall(G, TEXT("HandleRerollRuleClicked"), 4960, 120), UEdGraphSchema_K2::PN_Then);
        UK2Node_IfThenElse* Br4 = DGRBP::AddBranch(G, 4940, 240);
        DGRBP::Exec(Br3, Br4, UEdGraphSchema_K2::PN_Else); DGRBP::Connect(EqM(4, 4800, 340), Br4->GetConditionPin());
        DGRBP::Exec(Br4, DGRBP::AddSelfCall(G, TEXT("HandleDrawContinueLaterClicked"), 5200, 200), UEdGraphSchema_K2::PN_Then);
    }

    // Commit the choice after the complete DGR confirmation gesture (0.65s + 0.15s).
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("FinishHandRightChoice"), Entry);
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_ClickMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_VariableSet* Save = DGRBP::AddLocalVarSet(G, G, TEXT("L_ClickMode"), 180, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PendingHandChoiceMode"), 20, 120)->FindPin(TEXT("PendingHandChoiceMode")), Save->FindPin(TEXT("L_ClickMode")));
        UK2Node_VariableSet* Clear = DGRBP::AddVarSet(G, TEXT("bHandChoicePending"), 400, 0);
        Clear->FindPin(TEXT("bHandChoicePending"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClearMode = DGRBP::AddVarSet(G, TEXT("PendingHandChoiceMode"), 620, 0);
        ClearMode->FindPin(TEXT("PendingHandChoiceMode"))->DefaultValue = TEXT("0");
        // Reset LastSentChoiceGesture = None so hands ALWAYS revive cleanly after one-shot confirm snap (Item 2 rapid-click fix!)
        UK2Node_VariableSet* ClearGest = DGRBP::AddVarSet(G, TEXT("LastSentChoiceGesture"), 840, 0);
        ClearGest->FindPin(TEXT("LastSentChoiceGesture"))->DefaultValue = TEXT("None");
        DGRBP::Exec(Entry, Save); DGRBP::Exec(Save, Clear); DGRBP::Exec(Clear, ClearMode); DGRBP::Exec(ClearMode, ClearGest);
        UEdGraphPin* MPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_ClickMode"), 980, 160)->FindPin(TEXT("L_ClickMode"));
        UK2Node_CallFunction* Same = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1100, 180);
        DGRBP::Connect(MPin, Same->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), 920, 260)->FindPin(TEXT("ActiveChoiceMode")), Same->FindPin(TEXT("B")));
        UK2Node_CallFunction* Visible = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1280, 180);
        DGRBP::Connect(Same->GetReturnValuePin(), Visible->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bLastVisible"), 1100, 280)->FindPin(TEXT("bLastVisible")), Visible->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Ready = DGRBP::AddBranch(G, 1480, 0);
        DGRBP::Exec(ClearGest, Ready); DGRBP::Connect(Visible->GetReturnValuePin(), Ready->GetConditionPin());
        // Dispatch by ActiveChoiceMode: 1->ConfirmStopYes, 2->PlayBoard, 3->AcceptRule, 4->DrawRestart, 5->ProceedGlass, 6->ConfirmDiscard
        auto EqM = [&](int32 V, int32 OX, int32 OY) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(MPin, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
            return E->GetReturnValuePin();
        };
        const TCHAR* Targets[6] = {
            TEXT("HandleConfirmStopYesClicked"),
            TEXT("HandlePlayBoardClicked"),
            TEXT("HandleAcceptRuleClicked"),
            TEXT("HandleDrawRestartClicked"),
            TEXT("HandleProceedGlassClicked"),
            TEXT("HandleConfirmDiscardClicked")
        };
        UK2Node_ExecutionSequence* AfterAll = DGRBP::AddSequence(G, 1, 5100, 0);
        DGRBP::Exec(Ready, AfterAll, UEdGraphSchema_K2::PN_Else);
        UEdGraphNode* Prev = Ready;
        FName PPin = UEdGraphSchema_K2::PN_Then;
        for (int32 m = 0; m < 6; ++m) {
            const int32 MX = 3180 + m * 240;
            const int32 MY = m * 80;
            UK2Node_IfThenElse* BrM = DGRBP::AddBranch(G, MX, MY);
            DGRBP::Exec(Prev, BrM, PPin);
            DGRBP::Connect(EqM(m + 1, MX - 140, MY + 120), BrM->GetConditionPin());
            UK2Node_CallFunction* CallT = DGRBP::AddSelfCall(G, Targets[m], MX + 240, MY - 120);
            DGRBP::Exec(BrM, CallT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CallT, AfterAll);
            Prev = BrM;
            PPin = UEdGraphSchema_K2::PN_Else;
        }
        DGRBP::Exec(Prev, AfterAll, PPin);
        // Always re-sync choice UI & hand idle pose after confirm finishes so rapid clicking NEVER leaves hands gone!
        UK2Node_CallFunction* PostSync = DGRBP::AddSelfCall(G, TEXT("SyncChoiceModeUI"), 5340, 0);
        DGRBP::Exec(AfterAll, PostSync, TEXT("then_0"));
        UK2Node_CallFunction* PostFlush = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 5620, 0);
        PostFlush->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FlushHandHoverState");
        PostFlush->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.05");
        PostFlush->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(PostSync, PostFlush);
    }

    // PlayRightHandSnapConfirm(): plays click SE, ChoiceYes_RightOnly/ChoiceYes_R finger-snap, and schedules FinishHandRightChoice
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("PlayRightHandSnapConfirm"), Entry);

        UEdGraphNode* PlayC1 = Detail::WirePlayClickSE(G, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickHand.SW_DGR_ClickHand"), 220, 0, Entry, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* TmrSE2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2360, 0);
        TmrSE2->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PlayDelayedClickRight2");
        TmrSE2->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.38");
        TmrSE2->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(PlayC1, TmrSE2, TEXT("then_0"));

        UEdGraphPin* MPin = DGRBP::AddVarGet(G, TEXT("PendingHandChoiceMode"), 2440, 200)->FindPin(TEXT("PendingHandChoiceMode"));
        UK2Node_CallFunction* IsRO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2580, 160);
        DGRBP::Connect(MPin, IsRO->FindPin(TEXT("A"))); IsRO->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UK2Node_CallFunction* SelYes = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2740, 160);
        DGRBP::Connect(IsRO->GetReturnValuePin(), SelYes->FindPin(TEXT("bPickA")));
        SelYes->FindPin(TEXT("A"))->DefaultValue = TEXT("ChoiceYes_RightOnly");
        SelYes->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceYes_R");
        UK2Node_CallFunction* YesNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2920, 160);
        DGRBP::Connect(SelYes->GetReturnValuePin(), YesNm->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SendYes = DGRBP::AddSelfCall(G, TEXT("SendChoiceHandState"), 2660, 0);
        DGRBP::Connect(YesNm->GetReturnValuePin(), SendYes->FindPin(TEXT("GestureId")));
        DGRBP::Exec(TmrSE2, SendYes);

        UK2Node_CallFunction* Finish = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 3020, 0);
        Finish->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("FinishHandRightChoice");
        Finish->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.15");
        Finish->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SendYes, Finish);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // HandleHandRightClicked(): when cards are in hand (mode >= 5: "Сыграть" / "Сбросить"),
    // retract the deck off the bottom of the screen FIRST (0.24s) BEFORE the finger-snap animation!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleHandRightClicked"), Entry);
        UK2Node_CallFunction* Gt0R = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 20, 220);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), -140, 220)->FindPin(TEXT("ActiveChoiceMode")), Gt0R->FindPin(TEXT("A")));
        Gt0R->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CanClickR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 100, 140);
        DGRBP::Connect(Gt0R->GetReturnValuePin(), CanClickR->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandRightEnabled"), -80, 120)->FindPin(TEXT("bHandRightEnabled")), CanClickR->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrEn = DGRBP::AddBranch(G, 180, 0);
        UK2Node_CallFunction* Free = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), -420, -120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHandChoicePending"), -600, -120)->FindPin(TEXT("bHandChoicePending")), Free->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrFree = DGRBP::AddBranch(G, -220, -240);
        DGRBP::Exec(Entry, BrFree); DGRBP::Connect(Free->GetReturnValuePin(), BrFree->GetConditionPin());
        DGRBP::Exec(BrFree, BrEn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanClickR->GetReturnValuePin(), BrEn->GetConditionPin());

        UEdGraphPin* MPin = DGRBP::AddVarGet(G, TEXT("ActiveChoiceMode"), 360, 200)->FindPin(TEXT("ActiveChoiceMode"));
        UK2Node_VariableSet* Pending = DGRBP::AddVarSet(G, TEXT("bHandChoicePending"), 420, 0);
        Pending->FindPin(TEXT("bHandChoicePending"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* Mode = DGRBP::AddVarSet(G, TEXT("PendingHandChoiceMode"), 660, 0);
        DGRBP::Connect(MPin, Mode->FindPin(TEXT("PendingHandChoiceMode")));
        DGRBP::Exec(BrEn, Pending, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Pending, Mode);

        // If ActiveChoiceMode >= 5 && LocalHandLen > 0 (cards are actually in hand): retract cards first (0.24s) then snap!
        UK2Node_CallFunction* IsCardMode = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 780, 140);
        DGRBP::Connect(MPin, IsCardMode->FindPin(TEXT("A"))); IsCardMode->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UK2Node_CallFunction* HasCardsR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 780, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LocalHandLen"), 640, 200)->FindPin(TEXT("LocalHandLen")), HasCardsR->FindPin(TEXT("A")));
        HasCardsR->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasCardsToRetract = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 900, 160);
        DGRBP::Connect(IsCardMode->GetReturnValuePin(), HasCardsToRetract->FindPin(TEXT("A")));
        DGRBP::Connect(HasCardsR->GetReturnValuePin(), HasCardsToRetract->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCards = DGRBP::AddBranch(G, 1020, 0);
        DGRBP::Exec(Mode, BrCards);
        DGRBP::Connect(HasCardsToRetract->GetReturnValuePin(), BrCards->GetConditionPin());

        // True (mode >= 5 && LocalHandLen > 0): disable card picking + hide tooltip + ShotGlass->SetCardFanForceHidden(true) -> timer 0.24s -> PlayRightHandSnapConfirm
        UK2Node_VariableSet* ClrCP = DGRBP::AddVarSet(G, TEXT("bCardPickActive"), 1220, -140);
        ClrCP->FindPin(TEXT("bCardPickActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrHC = DGRBP::AddVarSet(G, TEXT("LocalHoveredCardIdx"), 1440, -140);
        ClrHC->FindPin(TEXT("LocalHoveredCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_CallFunction* HideTip = DGRBP::AddSelfCall(G, TEXT("UpdateCardTooltip"), 1680, -140);
        DGRBP::Exec(BrCards, ClrCP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrCP, ClrHC);
        DGRBP::Exec(ClrHC, HideTip);

        UK2Node_DynamicCast* CastSG = DGRBP::AddCast(G, ShotClass, 1920, -140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedShotGlass"), 1760, -20)->FindPin(TEXT("CachedShotGlass")), CastSG->GetCastSourcePin());
        DGRBP::Exec(HideTip, CastSG);
        UK2Node_CallFunction* ForceHide = DGRBP::AddCall(G, ShotClass, TEXT("SetCardFanForceHidden"), 2180, -180);
        DGRBP::Connect(CastSG->GetCastResultPin(), ForceHide->FindPin(UEdGraphSchema_K2::PN_Self));
        ForceHide->FindPin(TEXT("bHidden"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CastSG, ForceHide);

        UK2Node_CallFunction* DelaySnap = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2480, -140);
        DelaySnap->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PlayRightHandSnapConfirm");
        DelaySnap->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.24");
        DelaySnap->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(ForceHide, DelaySnap);
        DGRBP::Exec(CastSG, DelaySnap, UEdGraphSchema_K2::PN_CastFailed);

        // False (modes 1..4 OR 0 cards in hand): snap immediately!
        UK2Node_CallFunction* SnapNow = DGRBP::AddSelfCall(G, TEXT("PlayRightHandSnapConfirm"), 1260, 120);
        DGRBP::Exec(BrCards, SnapNow, UEdGraphSchema_K2::PN_Else);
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
    AddClickWrapper(TEXT("OnHover_HandLeft"),     TEXT("HandleHandLeftHovered"),     2000);
    AddClickWrapper(TEXT("OnUnhover_HandLeft"),   TEXT("HandleHandLeftUnhovered"),   2120);
    AddClickWrapper(TEXT("OnClick_HandLeft"),     TEXT("HandleHandLeftClicked"),     2240);
    AddClickWrapper(TEXT("OnHover_HandRight"),    TEXT("HandleHandRightHovered"),    2360);
    AddClickWrapper(TEXT("OnUnhover_HandRight"),  TEXT("HandleHandRightUnhovered"),  2480);
    AddClickWrapper(TEXT("OnClick_HandRight"),    TEXT("HandleHandRightClicked"),    2600);
    {
        UK2Node_CustomEvent* EvC2L = DGRBP::AddCustomEvent(EG, TEXT("PlayDelayedClickLeft2"), 0, 0, 2740);
        Detail::WirePlayClickSE(EG, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickLeftHand2.SW_DGR_ClickLeftHand2"), 240, 2740, EvC2L);
        UK2Node_CustomEvent* EvC2R = DGRBP::AddCustomEvent(EG, TEXT("PlayDelayedClickRight2"), 0, 0, 2900);
        Detail::WirePlayClickSE(EG, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickRightHand2.SW_DGR_ClickRightHand2"), 240, 2900, EvC2R);
    }
    auto AddIdleRestoreEv = [&](const TCHAR* EvName, int32 Y, bool bReleaseNoLock) {
        UK2Node_CustomEvent* Ev = DGRBP::AddCustomEvent(EG, EvName, 0, 0, Y);
        UEdGraphNode* StartExec = Ev;
        if (bReleaseNoLock) {
            UK2Node_VariableSet* ClrNo = DGRBP::AddVarSet(EG, TEXT("bNoGestureLock"), 220, Y);
            ClrNo->FindPin(TEXT("bNoGestureLock"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Ev, ClrNo);
            StartExec = ClrNo;
        }
        UEdGraphPin* MPin = DGRBP::AddVarGet(EG, TEXT("ActiveChoiceMode"), 160, Y + 120)->FindPin(TEXT("ActiveChoiceMode"));
        UK2Node_CallFunction* Active = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 320, Y + 120);
        DGRBP::Connect(MPin, Active->FindPin(TEXT("A"))); Active->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 520, Y);
        UK2Node_CallFunction* Free = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 120, Y - 120);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bHandChoicePending"), -60, Y - 120)->FindPin(TEXT("bHandChoicePending")), Free->FindPin(TEXT("A")));
        UK2Node_CallFunction* CanRestore = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 360, Y - 120);
        DGRBP::Connect(Free->GetReturnValuePin(), CanRestore->FindPin(TEXT("A")));
        DGRBP::Connect(Active->GetReturnValuePin(), CanRestore->FindPin(TEXT("B")));
        DGRBP::Exec(StartExec, BrAct); DGRBP::Connect(CanRestore->GetReturnValuePin(), BrAct->GetConditionPin());

        UK2Node_CallFunction* IsRO = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 620, Y + 160);
        DGRBP::Connect(MPin, IsRO->FindPin(TEXT("A"))); IsRO->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
        UEdGraphPin* HL = DGRBP::AddVarGet(EG, TEXT("bHandLeftHovered"),  620, Y + 220)->FindPin(TEXT("bHandLeftHovered"));
        UEdGraphPin* HR = DGRBP::AddVarGet(EG, TEXT("bHandRightHovered"), 620, Y + 280)->FindPin(TEXT("bHandRightHovered"));

        UK2Node_CallFunction* HasCardsRest = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 620, Y + 340);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHandLen"), 460, Y + 340)->FindPin(TEXT("LocalHandLen")), HasCardsRest->FindPin(TEXT("A")));
        HasCardsRest->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* SelRONoCard = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 800, Y + 160);
        DGRBP::Connect(HR, SelRONoCard->FindPin(TEXT("bPickA")));
        SelRONoCard->FindPin(TEXT("A"))->DefaultValue = TEXT("ChoiceHover_RightOnly");
        SelRONoCard->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceIdle_RightOnly");
        UK2Node_CallFunction* SelRO = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 980, Y + 180);
        DGRBP::Connect(HasCardsRest->GetReturnValuePin(), SelRO->FindPin(TEXT("bPickA")));
        SelRO->FindPin(TEXT("A"))->DefaultValue = TEXT("LeftHand_Cards");
        DGRBP::Connect(SelRONoCard->GetReturnValuePin(), SelRO->FindPin(TEXT("B")));

        UK2Node_CallFunction* SelBR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 800, Y + 320);
        DGRBP::Connect(HR, SelBR->FindPin(TEXT("bPickA")));
        SelBR->FindPin(TEXT("A"))->DefaultValue = TEXT("ChoiceHover_R");
        SelBR->FindPin(TEXT("B"))->DefaultValue = TEXT("ChoiceIdle_Both");

        UK2Node_CallFunction* SelBL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 980, Y + 320);
        DGRBP::Connect(HL, SelBL->FindPin(TEXT("bPickA")));
        SelBL->FindPin(TEXT("A"))->DefaultValue = TEXT("ChoiceHover_L");
        DGRBP::Connect(SelBR->GetReturnValuePin(), SelBL->FindPin(TEXT("B")));

        UK2Node_CallFunction* SelFin = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1160, Y + 220);
        DGRBP::Connect(IsRO->GetReturnValuePin(), SelFin->FindPin(TEXT("bPickA")));
        DGRBP::Connect(SelRO->GetReturnValuePin(), SelFin->FindPin(TEXT("A")));
        DGRBP::Connect(SelBL->GetReturnValuePin(), SelFin->FindPin(TEXT("B")));

        UK2Node_CallFunction* ToNm = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 1340, Y + 220);
        DGRBP::Connect(SelFin->GetReturnValuePin(), ToNm->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SendG = DGRBP::AddSelfCall(EG, TEXT("SendChoiceHandState"), 1240, Y);
        DGRBP::Connect(ToNm->GetReturnValuePin(), SendG->FindPin(TEXT("GestureId")));
        DGRBP::Exec(BrAct, SendG, UEdGraphSchema_K2::PN_Then);
    };
    AddIdleRestoreEv(TEXT("FinishChoiceEnterAnim"), 3120, false);
    AddIdleRestoreEv(TEXT("RestoreChoiceIdleAfterNoLoop"), 3540, true);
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
        Bind(TEXT("BtnHandLeft"),         TEXT("OnHovered"),   TEXT("OnHover_HandLeft"));
        Bind(TEXT("BtnHandLeft"),         TEXT("OnUnhovered"), TEXT("OnUnhover_HandLeft"));
        Bind(TEXT("BtnHandLeft"),         TEXT("OnClicked"),   TEXT("OnClick_HandLeft"));
        Bind(TEXT("BtnHandRight"),        TEXT("OnHovered"),   TEXT("OnHover_HandRight"));
        Bind(TEXT("BtnHandRight"),        TEXT("OnUnhovered"), TEXT("OnUnhover_HandRight"));
        Bind(TEXT("BtnHandRight"),        TEXT("OnClicked"),   TEXT("OnClick_HandRight"));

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
            { TEXT("TxtCardTooltipDesc"),   TEXT("13") },
            { TEXT("TxtHandLeft"),          TEXT("27") },
            { TEXT("TxtHandRight"),         TEXT("27") },
            { TEXT("TxtCoinLeft"),          TEXT("28") },
            { TEXT("TxtCoinRight"),         TEXT("28") }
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
        // Load Hell Coin icon onto ImgRerollCoinIcon and hand-choice coin icons at runtime (no stub dependency in shipping pak)
        UK2Node_CallFunction* CoinPathLit = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BX + 7000, 160);
        CoinPathLit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        CoinPathLit->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        CoinPathLit->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        UEdGraphNode* AftRrCoin = Detail::WireSetImgFromPath(EG, TEXT("ImgRerollCoinIcon"), CoinPathLit->GetReturnValuePin(), BX + 7180, 0, FCur);

        UK2Node_CallFunction* HandCoinLit = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BX + 9000, 160);
        HandCoinLit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        HandCoinLit->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin");
        HandCoinLit->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Coin.T_DGR_HandObi_Coin");
        UEdGraphNode* AftHCoinL = Detail::WireSetImgFromPath(EG, TEXT("ImgCoinLeft"), HandCoinLit->GetReturnValuePin(), BX + 9180, 0, AftRrCoin, TEXT("then_0"));
        UEdGraphNode* AftHCoinR = Detail::WireSetImgFromPath(EG, TEXT("ImgCoinRight"), HandCoinLit->GetReturnValuePin(), BX + 11100, 0, AftHCoinL, TEXT("then_0"));
        UK2Node_CallFunction* BindDSub = DGRBP::AddSelfCall(EG, TEXT("EnsureDwarfSubtitleBound"), BX + 13060, 0);
        DGRBP::Exec(AftHCoinR, BindDSub, TEXT("then_0"));
    }

    // Event Destruct: cleanly unbind dwarf subtitle delegates from BoundCommComp
    {
        UK2Node_Event* DestructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Destruct"), 0, 15600);
        UK2Node_VariableGet* GetCC = DGRBP::AddVarGet(EG, TEXT("BoundCommComp"), 180, 15740);
        UK2Node_CallFunction* ValCC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 15740);
        DGRBP::Connect(GetCC->FindPin(TEXT("BoundCommComp")), ValCC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* DoUnb = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 520, 15700);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bDwarfSubBound"), 360, 15660)->FindPin(TEXT("bDwarfSubBound")), DoUnb->FindPin(TEXT("A")));
        DGRBP::Connect(ValCC->GetReturnValuePin(), DoUnb->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrUnb = DGRBP::AddBranch(EG, 680, 15600);
        DGRBP::Exec(DestructEv, BrUnb);
        DGRBP::Connect(DoUnb->GetReturnValuePin(), BrUnb->GetConditionPin());

        auto UnbindDel = [&](const TCHAR* DelName, int32 DX, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) -> UEdGraphNode* {
            UK2Node_CreateDelegate* Cr = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, DX, 15760);
            Cr->SelectedFunctionName = FName(TEXT("HandleLocalDwarfShout"));
            Cr->AllocateDefaultPins();
            UK2Node_RemoveDelegate* RemD = DGRBP::SpawnNode<UK2Node_RemoveDelegate>(EG, DX + 240, 15600);
            RemD->SetFromProperty(UCommunicationComponent::StaticClass()->FindPropertyByName(DelName), false, UCommunicationComponent::StaticClass());
            RemD->AllocateDefaultPins();
            DGRBP::Connect(GetCC->FindPin(TEXT("BoundCommComp")), RemD->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Cr->GetDelegateOutPin(), RemD->GetDelegatePin());
            DGRBP::Exec(Prev, RemD, PrevPin);
            return RemD;
        };
        UEdGraphNode* R1 = UnbindDel(TEXT("OnPlayerShout"),   900,  BrUnb, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* R2 = UnbindDel(TEXT("OnSubtitleShout"), 1400, R1);
        UK2Node_VariableSet* ClrB = DGRBP::AddVarSet(EG, TEXT("bDwarfSubBound"), 1900, 15600);
        ClrB->FindPin(TEXT("bDwarfSubBound"))->DefaultValue = TEXT("false");
        DGRBP::Exec(R2, ClrB);
    }

    // Event Tick: interpolate hand-choice hover lift (even when ConfirmStop modal is open!),
    // then call Slate-safe RaycastWorldTargets() while HUD is visible & confirm modal is closed
    {
        UK2Node_Event* Tick = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Tick"), 0, 4800);
        UEdGraphPin* DeltaPin = Tick->FindPin(TEXT("InDeltaTime"));

        UK2Node_IfThenElse* BrVis0 = DGRBP::AddBranch(EG, 220, 4800);
        DGRBP::Exec(Tick, BrVis0);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bLastVisible"), 40, 4920)->FindPin(TEXT("bLastVisible")), BrVis0->GetConditionPin());

        auto WireHoverLift = [&](bool bLeft, UEdGraphNode* Prev, FName PrevPin, int32 HX) {
            const TCHAR* HovVar   = bLeft ? TEXT("bHandLeftHovered")   : TEXT("bHandRightHovered");
            const TCHAR* AlphaVar = bLeft ? TEXT("HandLeftHoverAlpha") : TEXT("HandRightHoverAlpha");
            const TCHAR* VisVar   = bLeft ? TEXT("VisualHandLeft")     : TEXT("VisualHandRight");

            UK2Node_CallFunction* Tgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), HX, 4960);
            DGRBP::Connect(DGRBP::AddVarGet(EG, HovVar, HX - 160, 4960)->FindPin(HovVar), Tgt->FindPin(TEXT("bPickA")));
            Tgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            Tgt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

            UK2Node_CallFunction* Interp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo_Constant"), HX + 180, 4960);
            DGRBP::Connect(DGRBP::AddVarGet(EG, AlphaVar, HX, 5040)->FindPin(AlphaVar), Interp->FindPin(TEXT("Current")));
            DGRBP::Connect(Tgt->GetReturnValuePin(), Interp->FindPin(TEXT("Target")));
            if (DeltaPin) DGRBP::Connect(DeltaPin, Interp->FindPin(TEXT("DeltaTime")));
            Interp->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("4.0");

            UK2Node_VariableSet* SetA = DGRBP::AddVarSet(EG, AlphaVar, HX + 240, 4800);
            DGRBP::Connect(Interp->GetReturnValuePin(), SetA->FindPin(AlphaVar));
            DGRBP::Exec(Prev, SetA, PrevPin);

            UK2Node_CallFunction* MulY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), HX + 380, 4960);
            DGRBP::Connect(Interp->GetReturnValuePin(), MulY->FindPin(TEXT("A")));
            MulY->FindPin(TEXT("B"))->DefaultValue = TEXT("-60.0");
            return Detail::WireSetRenderTransY(EG, VisVar, MulY->GetReturnValuePin(), HX + 480, 4800, SetA);
        };
        UEdGraphNode* AftLiftL = WireHoverLift(true,  BrVis0,   UEdGraphSchema_K2::PN_Then, 520);
        UEdGraphNode* AftLiftR = WireHoverLift(false, AftLiftL, UEdGraphSchema_K2::PN_Then, 1280);

        UK2Node_CallFunction* NotModal = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1980, 4920);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bConfirmStopOpen"), 1820, 4920)->FindPin(TEXT("bConfirmStopOpen")), NotModal->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(EG, 2120, 4800);
        DGRBP::Exec(AftLiftR, BrVis);
        DGRBP::Connect(NotModal->GetReturnValuePin(), BrVis->GetConditionPin());

        UK2Node_CallFunction* Ray = DGRBP::AddSelfCall(EG, TEXT("RaycastWorldTargets"), 2380, 4800);
        if (!Ray->FindPin(TEXT("OutGlassIdx")) || !Ray->FindPin(TEXT("OutCardIdx"))) {
            OutErr = TEXT("EventTick: RaycastWorldTargets missing OutGlassIdx/OutCardIdx output pins");
            return false;
        }
        DGRBP::Exec(BrVis, Ray, UEdGraphSchema_K2::PN_Then);

        // Apply glass hover when changed
        UK2Node_CallFunction* GChg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 2660, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), GChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredGlassIdx"), 2520, 4980)->FindPin(TEXT("LocalHoveredGlassIdx")), GChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrGChg = DGRBP::AddBranch(EG, 2760, 4800);
        DGRBP::Exec(Ray, BrGChg);
        DGRBP::Connect(GChg->GetReturnValuePin(), BrGChg->GetConditionPin());

        UK2Node_CallFunction* BestGGe0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2980, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), BestGGe0->FindPin(TEXT("A")));
        BestGGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrGH = DGRBP::AddBranch(EG, 3020, 4740);
        DGRBP::Exec(BrGChg, BrGH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(BestGGe0->GetReturnValuePin(), BrGH->GetConditionPin());
        UK2Node_CallFunction* DoHov = DGRBP::AddSelfCall(EG, TEXT("HandleGlassHovered"), 3280, 4680);
        DGRBP::Connect(Ray->FindPin(TEXT("OutGlassIdx")), DoHov->FindPin(TEXT("GlassIdx")));
        DGRBP::Exec(BrGH, DoHov, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* DoUnhov = DGRBP::AddSelfCall(EG, TEXT("HandleGlassUnhovered"), 3280, 4800);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredGlassIdx"), 3140, 4860)->FindPin(TEXT("LocalHoveredGlassIdx")), DoUnhov->FindPin(TEXT("GlassIdx")));
        DGRBP::Exec(BrGH, DoUnhov, UEdGraphSchema_K2::PN_Else);

        // Apply card hover when changed
        UK2Node_CallFunction* CChg = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 3600, 4920);
        DGRBP::Connect(Ray->FindPin(TEXT("OutCardIdx")), CChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredCardIdx"), 3460, 4980)->FindPin(TEXT("LocalHoveredCardIdx")), CChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCChg = DGRBP::AddBranch(EG, 3680, 4800);
        DGRBP::Exec(DoHov, BrCChg);
        DGRBP::Exec(DoUnhov, BrCChg);
        DGRBP::Exec(BrGChg, BrCChg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(CChg->GetReturnValuePin(), BrCChg->GetConditionPin());

        UK2Node_VariableSet* SetHC = DGRBP::AddVarSet(EG, TEXT("LocalHoveredCardIdx"), 3940, 4800);
        DGRBP::Connect(Ray->FindPin(TEXT("OutCardIdx")), SetHC->FindPin(TEXT("LocalHoveredCardIdx")));
        DGRBP::Exec(BrCChg, SetHC, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* SyncHlT = DGRBP::AddSelfCall(EG, TEXT("SyncShotGlassCardHighlights"), 4220, 4800);
        DGRBP::Exec(SetHC, SyncHlT);
        UK2Node_CallFunction* UpdCT = DGRBP::AddSelfCall(EG, TEXT("UpdateCardTooltip"), 4520, 4800);
        DGRBP::Exec(SyncHlT, UpdCT);
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRPlayerHUD
