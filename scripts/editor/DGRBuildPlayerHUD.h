#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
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

    // 3 invisible 3D-projected shot glass hitboxes (direct hover + click over physical counter!)
    for (int32 i = 0; i < 3; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnGlass%d"), i));
        Btn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        FButtonStyle InvsStyle;
        FSlateBrush EmptyBrush;
        EmptyBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
        InvsStyle.Normal = EmptyBrush;
        InvsStyle.Hovered = EmptyBrush;
        InvsStyle.Pressed = EmptyBrush;
        InvsStyle.Disabled = EmptyBrush;
        InvsStyle.NormalPadding = FMargin(0.0f);
        InvsStyle.PressedPadding = FMargin(0.0f);
        Btn->SetStyle(InvsStyle);
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Btn)) {
            S->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
            S->SetAlignment(FVector2D(0.5f, 0.5f));
            S->SetSize(FVector2D(110.0f, 130.0f));
            S->SetPosition(FVector2D(520.0f + i * 120.0f, 440.0f));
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

    // Minimalist Bottom Panel: short phase hint + hand cards (Phase 3 only) + context-filtered buttons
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

    UHorizontalBox* RowC = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowCards"));
    RowC->SetVisibility(ESlateVisibility::Collapsed);
    if (UVerticalBoxSlot* CS = BotV->AddChildToVerticalBox(RowC)) {
        CS->SetHorizontalAlignment(HAlign_Center);
        CS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    for (int32 i = 0; i < 6; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnCard%d"), i));
        Btn->SetBackgroundColor(FLinearColor(0.16f, 0.11f, 0.24f, 0.94f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        UVerticalBox* CV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardBox%d"), i));
        UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("ImgCard%d"), i));
        Img->SetBrushSize(FVector2D(76.0f, 100.0f));
        CV->AddChildToVerticalBox(Img);
        UTextBlock* CT = Txt(*FString::Printf(TEXT("TxtCard%d"), i), TEXT(""), 12);
        CT->SetJustification(ETextJustify::Center);
        CV->AddChildToVerticalBox(CT);
        Btn->AddChild(CV);
        if (UHorizontalBoxSlot* HS = RowC->AddChildToHorizontalBox(Btn)) {
            HS->SetPadding(FMargin(5.0f, 2.0f));
        }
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
    AddActionBtn(BtnLbl(TEXT("BtnRerollBoard"),  TEXT("TxtRerollBoard"),  TEXT("Reroll")));
    AddActionBtn(BtnLbl(TEXT("BtnProceedGlass"), TEXT("TxtProceedGlass"), TEXT("Pick a Shot")));
    AddActionBtn(BtnLbl(TEXT("BtnStandUp"),      TEXT("TxtStandUp"),      TEXT("Stand Up [ESC]")));
    AddActionBtn(BtnLbl(TEXT("BtnStopGame"),     TEXT("TxtStopGame"),     TEXT("Stop Game")));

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
    DGRBP::AddVariable(WBP, TEXT("CachedBattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bLastVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("RefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // Forward-declare RefreshFromBattleState signature
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(WBP, TEXT("RefreshFromBattleState"), Entry);
        Entry->CreateUserDefinedPin(TEXT("InBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("InGM"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("InCore"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()), EGPD_Output);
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

        // Hidden path -> Collapse self
        UK2Node_CallFunction* HideSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 1580, 220);
        HideSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrVis, HideSelf, UEdGraphSchema_K2::PN_Else);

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
        UEdGraphPin* RRWithCost = Cat(Cat(Cat(Strs->FindPin(TEXT("RerollBoardLabel")), nullptr, TEXT(" ("), 3600, 140), IntS(GetBrVar(TEXT("RepRerollCost"), 3460, 200), 3580, 200), nullptr, 3720, 140), nullptr, TEXT(")"), 3860, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollBoard"), RRWithCost, 3740, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtProceedGlass"), Strs->FindPin(TEXT("PickShotLabel")), 4060, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStandUp"), Strs->FindPin(TEXT("StandUpLabel")), 4380, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopGame"), Strs->FindPin(TEXT("StopGameLabel")), 4700, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopCoin"), Strs->FindPin(TEXT("StopCoinLabel")), 5020, 0, Cur, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtAcceptRule"), Strs->FindPin(TEXT("AcceptRuleLabel")), 5340, 0, Cur, TEXT("then_0"));
        UEdGraphPin* RuleRRWithCost = Cat(Cat(Cat(Strs->FindPin(TEXT("RerollRuleLabel")), nullptr, TEXT(" ("), 5520, 140), IntS(GetBrVar(TEXT("RepSuggestedChangeCost"), 5380, 200), 5500, 200), nullptr, 5640, 140), nullptr, TEXT(")"), 5780, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollRule"), RuleRRWithCost, 5660, 0, Cur, TEXT("then_0"));

        auto EqPh = [&](int32 Val, int32 OX, int32 OY = 160) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, OY);
            DGRBP::Connect(LPhPin, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return E->GetReturnValuePin();
        };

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
        UEdGraphPin* H10 = PickHint(EqPh(10, 6360, 320), Strs->FindPin(TEXT("HintPhase10")), nullptr, TEXT(""), 6480);
        UEdGraphPin* H5  = PickHint(EqPh(5, 6560, 320), P5Hint->GetReturnValuePin(), H10, nullptr, 6680);
        UEdGraphPin* H4  = PickHint(EqPh(4, 6760, 320), Strs->FindPin(TEXT("HintPhase4")), H5, nullptr, 6880);
        UEdGraphPin* H3  = PickHint(EqPh(3, 6960, 320), P3Hint->GetReturnValuePin(), H4, nullptr, 7080);
        UEdGraphPin* H1  = PickHint(EqPh(1, 7160, 320), Strs->FindPin(TEXT("HintPhase1")), H3, nullptr, 7280);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtPhaseHint"), H1, 6060, 0, Cur, TEXT("then_0"));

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
        Cur = Detail::WireSetVisCond(G, TEXT("BtnProceedGlass"), EqPh(3, 10520, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 10620, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStandUp"), GetBrVar(TEXT("RepCanStandUp"), 11220, 120), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 11320, 0, Cur, TEXT("then_0"));
        Cur = Detail::WireSetVisCond(G, TEXT("BtnStopGame"), GetRA->FindPin(TEXT("bRoundActive")), ESlateVisibility::Visible, ESlateVisibility::Collapsed, 12020, 0, Cur, TEXT("then_0"));

        // Enable states for coin-gated Reroll buttons
        UK2Node_CallFunction* CanAffRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 12720, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 12580, 140), CanAffRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepRerollCost"), 12580, 200), CanAffRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollBoard"), CanAffRR->GetReturnValuePin(), 12860, 0, Cur, TEXT("then_0"));
        UK2Node_CallFunction* CanAffRuleRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 13180, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 13040, 140), CanAffRuleRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepSuggestedChangeCost"), 13040, 200), CanAffRuleRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollRule"), CanAffRuleRR->GetReturnValuePin(), 13320, 0, Cur);

        // 3D Glass hitbox visibility: Visible ONLY in Phase 5 OR (Phase 3 && SelectedCardIdx >= 0) AND !Broken[i]
        UK2Node_CallFunction* P3WithSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 13640, 160);
        DGRBP::Connect(EqPh(3, 13500, 160), P3WithSel->FindPin(TEXT("A")));
        DGRBP::Connect(SelGe0->GetReturnValuePin(), P3WithSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* GlassPickMode = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 13780, 160);
        DGRBP::Connect(EqPh(5, 13640, 220), GlassPickMode->FindPin(TEXT("A")));
        DGRBP::Connect(P3WithSel->GetReturnValuePin(), GlassPickMode->FindPin(TEXT("B")));

        UEdGraphPin* ArrBrk = GetCoreVar(TEXT("BoardGlassBroken"), 13500, 320);
        UK2Node_CallArrayFunction* BrkLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 13660, 320);
        DGRBP::Connect(ArrBrk, BrkLen->FindPin(TEXT("TargetArray")));
        for (int32 i = 0; i < 3; ++i) {
            UK2Node_CallFunction* HasIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 13840 + i * 700, 300);
            DGRBP::Connect(BrkLen->GetReturnValuePin(), HasIdx->FindPin(TEXT("A")));
            HasIdx->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GBr = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 13960 + i * 700, 360);
            DGRBP::Connect(ArrBrk, GBr->FindPin(TEXT("TargetArray")));
            GBr->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* NotBr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 14120 + i * 700, 260);
            DGRBP::Connect(GBr->FindPin(TEXT("Item")), NotBr->FindPin(TEXT("A")));
            UK2Node_CallFunction* NotBrokenOrOOB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 14120 + i * 700, 320);
            (void)NotBrokenOrOOB;
            UK2Node_CallFunction* CanClickG = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 14260 + i * 700, 200);
            DGRBP::Connect(GlassPickMode->GetReturnValuePin(), CanClickG->FindPin(TEXT("A")));
            DGRBP::Connect(NotBr->GetReturnValuePin(), CanClickG->FindPin(TEXT("B")));
            Cur = Detail::WireSetVisCond(G, *FString::Printf(TEXT("BtnGlass%d"), i), CanClickG->GetReturnValuePin(),
                ESlateVisibility::Visible, ESlateVisibility::Collapsed, 13900 + i * 700, 0, Cur, i == 0 ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));
        }

        // Hand Cards (RowCards Visible ONLY in Phase 3 && Len > 0!)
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
        UEdGraphPin* HC = GetBrVar(TEXT("RepHandCards"), 200, 1520);
        UEdGraphPin* HR = GetBrVar(TEXT("RepHandCardRanks"), 200, 1580);
        UEdGraphPin* HU = GetBrVar(TEXT("RepHandCanUse"), 200, 1640);
        UEdGraphPin* HS = GetBrVar(TEXT("RepHandSealed"), 200, 1700);
        UEdGraphPin* HLenPin = MinInt(
            ArrLenPin(HC, 420, 1520),
            MinInt(ArrLenPin(HR, 420, 1580), MinInt(ArrLenPin(HU, 420, 1640), ArrLenPin(HS, 420, 1700), 560, 1660), 700, 1600),
            840, 1540);
        UK2Node_CallFunction* HasAnyC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 980, 1540);
        DGRBP::Connect(HLenPin, HasAnyC->FindPin(TEXT("A")));
        HasAnyC->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ShowCardsRow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1120, 1540);
        DGRBP::Connect(EqPh(3, 980, 1460), ShowCardsRow->FindPin(TEXT("A")));
        DGRBP::Connect(HasAnyC->GetReturnValuePin(), ShowCardsRow->FindPin(TEXT("B")));
        Cur = Detail::WireSetVisCond(G, TEXT("RowCards"), ShowCardsRow->GetReturnValuePin(),
            ESlateVisibility::SelfHitTestInvisible, ESlateVisibility::Collapsed, 1280, 1400, Cur, TEXT("then_0"));

        for (int32 i = 0; i < 6; ++i) {
            const int32 CY = 1660 + i * 280;
            UK2Node_CallFunction* HasSlot = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 620, CY + 120);
            HasSlot->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(HLenPin, HasSlot->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrS = DGRBP::AddBranch(G, 780, CY);
            DGRBP::Exec(Cur, BrS, TEXT("then_0"));
            DGRBP::Connect(HasSlot->GetReturnValuePin(), BrS->GetConditionPin());

            UEdGraphNode* HideC = Detail::WireSetVis(G, *FString::Printf(TEXT("BtnCard%d"), i), ESlateVisibility::Collapsed, 1000, CY + 140, BrS, UEdGraphSchema_K2::PN_Else);
            UEdGraphNode* ShowC = Detail::WireSetVis(G, *FString::Printf(TEXT("BtnCard%d"), i), ESlateVisibility::Visible, 1000, CY - 40, BrS, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* CID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1240, CY - 120);
            DGRBP::Connect(HC, CID->FindPin(TEXT("TargetArray"))); CID->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* CRk = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1240, CY - 60);
            DGRBP::Connect(HR, CRk->FindPin(TEXT("TargetArray"))); CRk->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* CCU = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1240, CY);
            DGRBP::Connect(HU, CCU->FindPin(TEXT("TargetArray"))); CCU->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* CSd = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1240, CY + 60);
            DGRBP::Connect(HS, CSd->FindPin(TEXT("TargetArray"))); CSd->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* Info = DGRBP::AddCall(G, LocClass, TEXT("GetSkillCardDisplayInfo"), 1480, CY - 40);
            DGRBP::Connect(CID->FindPin(TEXT("Item")), Info->FindPin(TEXT("SkillID")));
            DGRBP::Connect(CRk->FindPin(TEXT("Item")), Info->FindPin(TEXT("Rank")));
            Info->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(ShowC, Info);

            UEdGraphNode* SetCTxt = DGRBP::AddSetTextStr(G, *FString::Printf(TEXT("TxtCard%d"), i), Info->FindPin(TEXT("Name")), 1760, CY - 40, Info);
            UEdGraphNode* SetCImg = Detail::WireSetImgFromPath(G, *FString::Printf(TEXT("ImgCard%d"), i), Info->FindPin(TEXT("IconPath")), 2820, CY - 40, SetCTxt, TEXT("then_0"));

            UK2Node_CallFunction* ToTip = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 4600, CY + 80);
            DGRBP::Connect(Info->FindPin(TEXT("Desc")), ToTip->FindPin(TEXT("InString")));
            UK2Node_CallFunction* SetTip = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetToolTipText"), 4760, CY - 40);
            DGRBP::Connect(DGRBP::AddVarGet(G, *FString::Printf(TEXT("BtnCard%d"), i), 4620, CY - 120)->FindPin(*FString::Printf(TEXT("BtnCard%d"), i)), SetTip->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ToTip->GetReturnValuePin(), SetTip->FindPin(TEXT("InToolTipText")));
            DGRBP::Exec(SetCImg, SetTip, TEXT("then_0"));

            UK2Node_CallFunction* NotS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4980, CY + 80);
            DGRBP::Connect(CSd->FindPin(TEXT("Item")), NotS->FindPin(TEXT("A")));
            UK2Node_CallFunction* En1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5120, CY + 80);
            DGRBP::Connect(CCU->FindPin(TEXT("Item")), En1->FindPin(TEXT("A")));
            DGRBP::Connect(NotS->GetReturnValuePin(), En1->FindPin(TEXT("B")));
            UK2Node_CallFunction* En2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5260, CY + 80);
            DGRBP::Connect(En1->GetReturnValuePin(), En2->FindPin(TEXT("A")));
            DGRBP::Connect(EqPh(3, 5120, CY + 140), En2->FindPin(TEXT("B")));
            UEdGraphNode* SetCEn = Detail::WireSetEnabled(G, *FString::Printf(TEXT("BtnCard%d"), i), En2->GetReturnValuePin(), 5360, CY - 40, SetTip);

            UK2Node_ExecutionSequence* MC = DGRBP::AddSequence(G, 1, 5660, CY);
            DGRBP::Exec(SetCEn, MC); DGRBP::Exec(HideC, MC);
            Cur = MC;
        }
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
    AddSimpleRpcHandler(TEXT("HandleStandUpClicked"),      TEXT("Server_StandUp"),              ClickSE);
    AddSimpleRpcHandler(TEXT("HandleStopGameClicked"),     TEXT("Server_StopGame"),             ClickSE);
    AddSimpleRpcHandler(TEXT("HandleAcceptRuleClicked"),   TEXT("Server_AcceptSuggestedRule"),  ClickSE);
    AddSimpleRpcHandler(TEXT("HandleRerollRuleClicked"),   TEXT("Server_RerollSuggestedRule"),  ClickSE);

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
        DGRBP::Exec(BrV, BrTgt, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(NeedsTarget, BrTgt->GetConditionPin());

        UK2Node_CallFunction* SameSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2040, -180);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 1900, -180)->FindPin(TEXT("SelectedCardIdx")), SameSel->FindPin(TEXT("A")));
        DGRBP::Connect(InIdx, SameSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* NewSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 2200, -180);
        DGRBP::Connect(SameSel->GetReturnValuePin(), NewSel->FindPin(TEXT("bPickA")));
        NewSel->FindPin(TEXT("A"))->DefaultValue = TEXT("-1"); DGRBP::Connect(InIdx, NewSel->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2380, -120);
        DGRBP::Connect(NewSel->GetReturnValuePin(), SetSel->FindPin(TEXT("SelectedCardIdx")));
        DGRBP::Exec(BrTgt, SetSel, UEdGraphSchema_K2::PN_Then);

        // Immediately toggle 3D shot glass hitboxes so player can click a shot right away!
        UK2Node_CallFunction* HasNewSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2560, -20);
        DGRBP::Connect(NewSel->GetReturnValuePin(), HasNewSel->FindPin(TEXT("A")));
        HasNewSel->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UEdGraphNode* VisTail = SetSel;
        for (int32 i = 0; i < 3; ++i) {
            VisTail = Detail::WireSetVisCond(G, *FString::Printf(TEXT("BtnGlass%d"), i), HasNewSel->GetReturnValuePin(),
                ESlateVisibility::Visible, ESlateVisibility::Collapsed, 2660 + i * 620, -120, VisTail, i == 0 ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));
        }

        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 2120, 120);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InIdx, CallUse->FindPin(TEXT("HandIndex")));
        CallUse->FindPin(TEXT("TargetGlassIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrTgt, CallUse, UEdGraphSchema_K2::PN_Else);
    }

    // HandleGlassClicked(GlassIdx: int32)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HandleGlassClicked"), Entry);
        UEdGraphPin* InG = Entry->CreateUserDefinedPin(TEXT("GlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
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

        // Escape -> StandUp (safe window) and consume so DRG Escape pause menu never opens while seated!
        UK2Node_IfThenElse* BrEsc = DGRBP::AddBranch(KG, 520, -240);
        DGRBP::Exec(Entry, BrEsc);
        DGRBP::Connect(IsKey(TEXT("Escape"), 340, -180), BrEsc->GetConditionPin());
        UK2Node_DynamicCast* CastBrEsc = DGRBP::AddCast(KG, BridgeClass, 780, -320);
        DGRBP::Connect(DGRBP::AddVarGet(KG, TEXT("OwningBridge"), 620, -200)->FindPin(TEXT("OwningBridge")), CastBrEsc->GetCastSourcePin());
        DGRBP::Exec(BrEsc, CastBrEsc, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableGet* GetCanSU = DGRBP::AddVarGet(KG, TEXT("RepCanStandUp"), 980, -200, BridgeClass);
        DGRBP::Connect(CastBrEsc->GetCastResultPin(), GetCanSU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrCanSU = DGRBP::AddBranch(KG, 1140, -320);
        DGRBP::Exec(CastBrEsc, BrCanSU);
        DGRBP::Connect(GetCanSU->FindPin(TEXT("RepCanStandUp")), BrCanSU->GetConditionPin());
        UK2Node_CallFunction* DoSU = DGRBP::AddSelfCall(KG, TEXT("HandleStandUpClicked"), 1420, -380);
        DGRBP::Exec(BrCanSU, DoSU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(DoSU, ResHandled);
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
    AddClickWrapper(TEXT("OnClick_ProceedGlass"), TEXT("HandleProceedGlassClicked"), 880);
    AddClickWrapper(TEXT("OnClick_StandUp"),      TEXT("HandleStandUpClicked"),      1020);
    AddClickWrapper(TEXT("OnClick_StopGame"),     TEXT("HandleStopGameClicked"),     1160);
    AddClickWrapper(TEXT("OnClick_AcceptRule"),   TEXT("HandleAcceptRuleClicked"),   1300);
    AddClickWrapper(TEXT("OnClick_RerollRule"),   TEXT("HandleRerollRuleClicked"),   1440);
    AddClickWrapper(TEXT("OnClick_StopCoin"),     TEXT("HandleStopCoinClicked"),     1580);
    for (int32 i = 0; i < 3; ++i) {
        AddClickWrapper(*FString::Printf(TEXT("OnClick_Glass%d"), i),   TEXT("HandleGlassClicked"),   1800 + i * 140, TEXT("GlassIdx"), i);
        AddClickWrapper(*FString::Printf(TEXT("OnHover_Glass%d"), i),   TEXT("HandleGlassHovered"),   2300 + i * 140, TEXT("GlassIdx"), i);
        AddClickWrapper(*FString::Printf(TEXT("OnUnhover_Glass%d"), i), TEXT("HandleGlassUnhovered"), 2800 + i * 140, TEXT("GlassIdx"), i);
    }
    for (int32 i = 0; i < 6; ++i) {
        AddClickWrapper(*FString::Printf(TEXT("OnClick_Card%d"), i), TEXT("HandleCardClicked"), 3300 + i * 140, TEXT("CardIdx"), i);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // Event ReceiveCloseCommand (UWindowWidget ESC handler!)
    {
        UK2Node_Event* CloseEv = DGRBP::AddEventNode(EG, UWindowWidget::StaticClass(), TEXT("ReceiveCloseCommand"), 0, 4400);
        UK2Node_CallFunction* Consume = DGRBP::AddCall(EG, UWindowWidget::StaticClass(), TEXT("ConsumeCommand"), 260, 4400);
        DGRBP::Exec(CloseEv, Consume);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 500, 4400);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 340, 4520)->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(Consume, CastBr);
        UK2Node_VariableGet* GetSU = DGRBP::AddVarGet(EG, TEXT("RepCanStandUp"), 720, 4520, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetSU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrSU = DGRBP::AddBranch(EG, 880, 4400);
        DGRBP::Exec(CastBr, BrSU);
        DGRBP::Connect(GetSU->FindPin(TEXT("RepCanStandUp")), BrSU->GetConditionPin());
        UK2Node_CallFunction* CallSU = DGRBP::AddSelfCall(EG, TEXT("HandleStandUpClicked"), 1140, 4400);
        DGRBP::Exec(BrSU, CallSU, UEdGraphSchema_K2::PN_Then);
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
        Bind(TEXT("BtnPlayBoard"),    TEXT("OnClicked"), TEXT("OnClick_PlayBoard"));
        Bind(TEXT("BtnRerollBoard"),  TEXT("OnClicked"), TEXT("OnClick_RerollBoard"));
        Bind(TEXT("BtnProceedGlass"), TEXT("OnClicked"), TEXT("OnClick_ProceedGlass"));
        Bind(TEXT("BtnStandUp"),      TEXT("OnClicked"), TEXT("OnClick_StandUp"));
        Bind(TEXT("BtnStopGame"),     TEXT("OnClicked"), TEXT("OnClick_StopGame"));
        Bind(TEXT("BtnAcceptRule"),   TEXT("OnClicked"), TEXT("OnClick_AcceptRule"));
        Bind(TEXT("BtnRerollRule"),   TEXT("OnClicked"), TEXT("OnClick_RerollRule"));
        Bind(TEXT("BtnStopCoin"),     TEXT("OnClicked"), TEXT("OnClick_StopCoin"));
        for (int32 i = 0; i < 3; ++i) {
            Bind(*FString::Printf(TEXT("BtnGlass%d"), i), TEXT("OnClicked"),   *FString::Printf(TEXT("OnClick_Glass%d"), i));
            Bind(*FString::Printf(TEXT("BtnGlass%d"), i), TEXT("OnHovered"),   *FString::Printf(TEXT("OnHover_Glass%d"), i));
            Bind(*FString::Printf(TEXT("BtnGlass%d"), i), TEXT("OnUnhovered"), *FString::Printf(TEXT("OnUnhover_Glass%d"), i));
        }
        for (int32 i = 0; i < 6; ++i) {
            Bind(*FString::Printf(TEXT("BtnCard%d"), i), TEXT("OnClicked"), *FString::Printf(TEXT("OnClick_Card%d"), i));
        }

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
            { TEXT("TxtProceedGlass"),      TEXT("15") },
            { TEXT("TxtStandUp"),           TEXT("15") },
            { TEXT("TxtStopGame"),          TEXT("15") },
            { TEXT("TxtStopCoin"),          TEXT("18") },
            { TEXT("TxtSuggestedRule"),     TEXT("18") },
            { TEXT("TxtSuggestedRuleDesc"), TEXT("14") },
            { TEXT("TxtAcceptRule"),        TEXT("15") },
            { TEXT("TxtRerollRule"),        TEXT("15") },
            { TEXT("TxtCard0"),             TEXT("12") },
            { TEXT("TxtCard1"),             TEXT("12") },
            { TEXT("TxtCard2"),             TEXT("12") },
            { TEXT("TxtCard3"),             TEXT("12") },
            { TEXT("TxtCard4"),             TEXT("12") },
            { TEXT("TxtCard5"),             TEXT("12") }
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
    }

    // Event Tick: project ShotGlass0..2 world locations onto screen so invisible BtnGlass0..2 track the 3D glasses exactly!
    {
        UK2Node_Event* Tick = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Tick"), 0, 4800);
        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(EG, 220, 4800);
        DGRBP::Exec(Tick, BrVis);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bLastVisible"), 40, 4920)->FindPin(TEXT("bLastVisible")), BrVis->GetConditionPin());

        // Lazily cache BP_DGR_BarCounter
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(EG, TEXT("CachedBarCounter"), 420, 4920);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 580, 4920);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasBC = DGRBP::AddBranch(EG, 740, 4800);
        DGRBP::Exec(BrVis, BrHasBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrHasBC->GetConditionPin());

        UK2Node_CallFunction* FindBC = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 960, 4940);
        FindBC->FindPin(TEXT("ActorClass"))->DefaultObject = CounterClass;
        DGRBP::Exec(BrHasBC, FindBC, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetBC = DGRBP::AddVarSet(EG, TEXT("CachedBarCounter"), 1220, 4940);
        DGRBP::Connect(FindBC->GetReturnValuePin(), SetBC->FindPin(TEXT("CachedBarCounter")));
        DGRBP::Exec(FindBC, SetBC);

        UK2Node_DynamicCast* CastBC = DGRBP::AddCast(EG, CounterClass, 1480, 4800);
        DGRBP::Connect(GetBC->FindPin(TEXT("CachedBarCounter")), CastBC->GetCastSourcePin());
        DGRBP::Exec(BrHasBC, CastBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBC, CastBC);

        UK2Node_CallFunction* GetPC = DGRBP::AddCall(EG, UUserWidget::StaticClass(), TEXT("GetOwningPlayer"), 1720, 4940);
        UEdGraphNode* PCur = CastBC;
        for (int32 i = 0; i < 3; ++i) {
            const int32 PX = 1820 + i * 760;
            const FString GName = FString::Printf(TEXT("ShotGlass%d"), i);
            const FString BName = FString::Printf(TEXT("BtnGlass%d"), i);

            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, *GName, PX - 60, 4940, CounterClass);
            DGRBP::Connect(CastBC->GetCastResultPin(), GetSG->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* WLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), PX + 80, 4940);
            DGRBP::Connect(GetSG->FindPin(*GName), WLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AddZ = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), PX + 240, 4940);
            DGRBP::Connect(WLoc->GetReturnValuePin(), AddZ->FindPin(TEXT("A")));
            AddZ->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0,0.0,5.0");

            UK2Node_CallFunction* Proj = DGRBP::AddCall(EG, UWidgetLayoutLibrary::StaticClass(), TEXT("ProjectWorldLocationToWidgetPosition"), PX + 320, 4800);
            DGRBP::Connect(GetPC->GetReturnValuePin(), Proj->FindPin(TEXT("PlayerController")));
            DGRBP::Connect(AddZ->GetReturnValuePin(), Proj->FindPin(TEXT("WorldLocation")));
            Proj->FindPin(TEXT("bPlayerViewportRelative"))->DefaultValue = TEXT("false");
            DGRBP::Exec(PCur, Proj);

            UK2Node_CallFunction* AsSlot = DGRBP::AddCall(EG, UWidgetLayoutLibrary::StaticClass(), TEXT("SlotAsCanvasSlot"), PX + 520, 4940);
            DGRBP::Connect(DGRBP::AddVarGet(EG, *BName, PX + 380, 5020)->FindPin(*BName), AsSlot->FindPin(TEXT("Widget")));
            UK2Node_CallFunction* SetPos = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"), PX + 560, 4800);
            DGRBP::Connect(AsSlot->GetReturnValuePin(), SetPos->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Proj->FindPin(TEXT("ScreenPosition")), SetPos->FindPin(TEXT("InPosition")));
            DGRBP::Exec(Proj, SetPos);
            PCur = SetPos;
        }
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRPlayerHUD
