#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "K2Node_ComponentBoundEvent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetInputLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"

namespace DGRPlayerHUD {

namespace Detail {

inline UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Default, int32 FontSize = 14, UFont* NativeFont = nullptr) {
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

inline UButton* MakeButtonWithLabel(UWidgetTree* Tree, FName BtnName, FName TxtName, const TCHAR* Label, int32 FontSize = 13, UFont* NativeFont = nullptr) {
    UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
    Btn->bIsVariable = true;
    Btn->SetBackgroundColor(FLinearColor(0.18f, 0.12f, 0.24f, 0.92f));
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
    UEdGraphPin* ImgPin = GetImg->FindPin(ImgVarName);
    if (!ImgPin) {
        UE_LOG(LogTemp, Error, TEXT("WireSetImgFromPath: variable pin '%s' not found in graph '%s'"), ImgVarName, G ? *G->GetName() : TEXT("NULL"));
    }
    UK2Node_CallFunction* SetBr = DGRBP::AddCall(G, UImage::StaticClass(), TEXT("SetBrushFromTexture"), X + 1420, Y - 40);
    DGRBP::Connect(ImgPin, SetBr->FindPin(UEdGraphSchema_K2::PN_Self));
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
    UEdGraphPin* WPin = GetW->FindPin(WidgetVar);
    if (!WPin) {
        UE_LOG(LogTemp, Error, TEXT("WireSetEnabled: variable pin '%s' not found in graph '%s'"), WidgetVar, G ? *G->GetName() : TEXT("NULL"));
    }
    UK2Node_CallFunction* CallEn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetIsEnabled"), X + 140, Y);
    DGRBP::Connect(WPin, CallEn->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(CondPin, CallEn->FindPin(TEXT("bInIsEnabled")));
    if (Prev) DGRBP::Exec(Prev, CallEn, PrevPin);
    return CallEn;
}

inline UEdGraphNode* WireSetVis(UEdGraph* G, const TCHAR* WidgetVar, ESlateVisibility Vis,
                                int32 X, int32 Y, UEdGraphNode* Prev,
                                FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, WidgetVar, X, Y + 100);
    UEdGraphPin* WPin = GetW->FindPin(WidgetVar);
    if (!WPin) {
        UE_LOG(LogTemp, Error, TEXT("WireSetVis: variable pin '%s' not found in graph '%s'"), WidgetVar, G ? *G->GetName() : TEXT("NULL"));
    }
    UK2Node_CallFunction* CallV = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), X + 140, Y);
    DGRBP::Connect(WPin, CallV->FindPin(UEdGraphSchema_K2::PN_Self));
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    CallV->FindPin(TEXT("InVisibility"))->DefaultValue = VisEnum->GetNameStringByValue(static_cast<int64>(Vis));
    if (Prev) DGRBP::Exec(Prev, CallV, PrevPin);
    return CallV;
}

inline UEdGraphNode* WireSetPct(UEdGraph* G, const TCHAR* BarVar, UEdGraphPin* CurInt, UEdGraphPin* MaxInt,
                                int32 X, int32 Y, UEdGraphNode* Prev,
                                FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* CurF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X, Y + 120);
    DGRBP::Connect(CurInt, CurF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* MaxSafe = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), X, Y + 200);
    DGRBP::Connect(MaxInt, MaxSafe->FindPin(TEXT("A")));
    MaxSafe->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 140, Y + 200);
    DGRBP::Connect(MaxSafe->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* Div = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), X + 280, Y + 160);
    DGRBP::Connect(CurF->GetReturnValuePin(), Div->FindPin(TEXT("A")));
    DGRBP::Connect(MaxF->GetReturnValuePin(), Div->FindPin(TEXT("B")));
    UK2Node_CallFunction* Clp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), X + 420, Y + 160);
    DGRBP::Connect(Div->GetReturnValuePin(), Clp->FindPin(TEXT("Value")));
    Clp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    Clp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UK2Node_VariableGet* GetB = DGRBP::AddVarGet(G, BarVar, X + 520, Y + 100);
    UEdGraphPin* BPin = GetB->FindPin(BarVar);
    if (!BPin) {
        UE_LOG(LogTemp, Error, TEXT("WireSetPct: variable pin '%s' not found in graph '%s'"), BarVar, G ? *G->GetName() : TEXT("NULL"));
    }
    UK2Node_CallFunction* SetP = DGRBP::AddCall(G, UProgressBar::StaticClass(), TEXT("SetPercent"), X + 580, Y);
    DGRBP::Connect(BPin, SetP->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(Clp->GetReturnValuePin(), SetP->FindPin(TEXT("InPercent")));
    if (Prev) DGRBP::Exec(Prev, SetP, PrevPin);
    return SetP;
}

inline UEdGraphNode* WirePlayClickSE(UEdGraph* G, const TCHAR* SoundPath, int32 X, int32 Y,
                                     UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    // Direct PlaySound2D using a literal string pin from SelectString(true)
    UK2Node_CallFunction* Lit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X, Y + 140);
    Lit->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
    Lit->FindPin(TEXT("A"))->DefaultValue = SoundPath;
    Lit->FindPin(TEXT("B"))->DefaultValue = SoundPath;
    return DGRBP::AddPlaySound2DByPath(G, Lit->GetReturnValuePin(), X + 160, Y, Prev, PrevPin);
}

inline bool BindBtnClicked(UWidgetBlueprint* WBP, UEdGraph* EG, FName BtnName, FName HandlerFunc, int32 X, int32 Y,
                           FString& OutErr, const TCHAR* OptIntParam = nullptr, int32 OptIntVal = 0) {
    FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(WBP->SkeletonGeneratedClass, BtnName);
    if (!Prop) Prop = FindFProperty<FObjectPropertyBase>(WBP->GeneratedClass, BtnName);
    if (!Prop) {
        OutErr = FString::Printf(TEXT("BindBtnClicked: button property '%s' not found on W_DGR_PlayerHUD"), *BtnName.ToString());
        return false;
    }
    UK2Node_ComponentBoundEvent* Ev = NewObject<UK2Node_ComponentBoundEvent>(EG);
    Ev->ComponentPropertyName = BtnName;
    Ev->DelegatePropertyName = TEXT("OnClicked");
    Ev->DelegateOwnerClass = UButton::StaticClass();
    EG->AddNode(Ev, false, false);
    Ev->CreateNewGuid();
    Ev->PostPlacedNewNode();
    Ev->AllocateDefaultPins();
    Ev->NodePosX = X;
    Ev->NodePosY = Y;
    UK2Node_CallFunction* Call = DGRBP::AddSelfCall(EG, HandlerFunc, X + 280, Y);
    if (OptIntParam) {
        UEdGraphPin* OptPin = Call->FindPin(OptIntParam);
        if (!OptPin) {
            OutErr = FString::Printf(TEXT("BindBtnClicked: param '%s' not found on '%s'"), OptIntParam, *HandlerFunc.ToString());
            return false;
        }
        OptPin->DefaultValue = FString::FromInt(OptIntVal);
    }
    DGRBP::Exec(Ev, Call);
    return true;
}

} // namespace Detail

inline UWidgetBlueprint* BuildPlayerHUDSkeleton(FString& OutErr) {
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_PlayerHUD"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create W_DGR_PlayerHUD");
        return nullptr;
    }

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    auto Txt = [&](FName Name, const TCHAR* Default, int32 FontSize = 14) -> UTextBlock* {
        return Detail::MakeText(T, Name, Default, FontSize, NativeFont);
    };
    auto BtnLbl = [&](FName BtnName, FName TxtName, const TCHAR* Label, int32 FontSize = 13) -> UButton* {
        return Detail::MakeButtonWithLabel(T, BtnName, TxtName, Label, FontSize, NativeFont);
    };
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;

    auto PlaceBorder = [&](FName Name, const FAnchors& Anch, const FMargin& Off, const FVector2D& Align, const FLinearColor& Col) -> UBorder* {
        UBorder* B = T->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        B->SetBrushColor(Col);
        B->SetPadding(FMargin(10.0f, 8.0f));
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(B)) {
            S->SetAnchors(Anch);
            S->SetOffsets(Off);
            S->SetAlignment(Align);
            S->SetAutoSize(true);
        }
        return B;
    };

    // --- Top Bar (Femme status, level/round, rule gauge, active Femme tricks) ---
    UBorder* TopB = PlaceBorder(TEXT("TopBar"), FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FMargin(0.0f, 16.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.0f), FLinearColor(0.05f, 0.02f, 0.09f, 0.85f));
    UVerticalBox* TopV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopBox"));
    TopB->AddChild(TopV);
    TopV->AddChildToVerticalBox(Txt(TEXT("TxtRoundHeader"), TEXT("L1 R1"), 16));
    TopV->AddChildToVerticalBox(Txt(TEXT("TxtFamAlcohol"), TEXT("Femme: 0 / 6"), 14));
    UProgressBar* BarFam = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamAlcohol"));
    BarFam->SetFillColorAndOpacity(FLinearColor(0.82f, 0.20f, 0.72f, 1.0f));
    TopV->AddChildToVerticalBox(BarFam);
    TopV->AddChildToVerticalBox(Txt(TEXT("TxtFamRuleGauge"), TEXT("Rule Gauge: 0 / 3"), 13));
    UProgressBar* BarGauge = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamRuleGauge"));
    BarGauge->SetFillColorAndOpacity(FLinearColor(0.95f, 0.62f, 0.12f, 1.0f));
    TopV->AddChildToVerticalBox(BarGauge);
    TopV->AddChildToVerticalBox(Txt(TEXT("TxtActiveFamTricks"), TEXT(""), 13));

    // --- Center Board (3 Glasses + CoinFlip overlay + SuggestRule overlay) ---
    UBorder* MidB = PlaceBorder(TEXT("CenterBoard"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FMargin(0.0f, 20.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.5f), FLinearColor(0.03f, 0.01f, 0.06f, 0.55f));
    UVerticalBox* MidV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MidBox"));
    MidB->AddChild(MidV);

    UHorizontalBox* RowG = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowGlasses"));
    MidV->AddChildToVerticalBox(RowG);
    for (int32 i = 0; i < 3; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnGlass%d"), i));
        Btn->SetBackgroundColor(FLinearColor(0.14f, 0.09f, 0.20f, 0.90f));
        UVerticalBox* GV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("GlassBox%d"), i));
        UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("ImgGlass%d"), i));
        Img->SetBrushSize(FVector2D(84.0f, 84.0f));
        GV->AddChildToVerticalBox(Img);
        GV->AddChildToVerticalBox(Txt(*FString::Printf(TEXT("TxtGlass%d"), i), TEXT("?"), 13));
        Btn->AddChild(GV);
        if (UHorizontalBoxSlot* HS = RowG->AddChildToHorizontalBox(Btn)) {
            HS->SetPadding(FMargin(8.0f, 4.0f));
        }
    }

    // CoinFlip overlay (visible only when BattlePhase == 4)
    UBorder* BoxCoin = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinFlip"));
    BoxCoin->SetBrushColor(FLinearColor(0.12f, 0.05f, 0.18f, 0.92f));
    BoxCoin->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* CoinV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CoinBox"));
    BoxCoin->AddChild(CoinV);
    UImage* ImgCoin = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCoinFace"));
    ImgCoin->SetBrushSize(FVector2D(96.0f, 96.0f));
    CoinV->AddChildToVerticalBox(ImgCoin);
    CoinV->AddChildToVerticalBox(Txt(TEXT("TxtCoinPhase"), TEXT("Heaven / Hell"), 14));
    CoinV->AddChildToVerticalBox(BtnLbl(TEXT("BtnStopCoin"), TEXT("TxtStopCoin"), TEXT("STOP COIN (Space)")));
    MidV->AddChildToVerticalBox(BoxCoin);

    // SuggestRule overlay (visible only when BattlePhase == 10)
    UBorder* BoxRule = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxSuggestRule"));
    BoxRule->SetBrushColor(FLinearColor(0.16f, 0.06f, 0.22f, 0.94f));
    BoxRule->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* RuleV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RuleBox"));
    BoxRule->AddChild(RuleV);
    RuleV->AddChildToVerticalBox(Txt(TEXT("TxtSuggestedRule"), TEXT(""), 14));
    UHorizontalBox* RuleBtns = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowRuleBtns"));
    RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnAcceptRule"), TEXT("TxtAcceptRule"), TEXT("Accept")));
    RuleBtns->AddChildToHorizontalBox(BtnLbl(TEXT("BtnRerollRule"), TEXT("TxtRerollRule"), TEXT("Change")));
    RuleV->AddChildToVerticalBox(RuleBtns);
    MidV->AddChildToVerticalBox(BoxRule);

    // --- Bottom Panel (Player status + 6 Hand Card slots + Action buttons) ---
    UBorder* BotB = PlaceBorder(TEXT("BottomPanel"), FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(0.0f, -14.0f, 0.0f, 0.0f), FVector2D(0.5f, 1.0f), FLinearColor(0.05f, 0.02f, 0.09f, 0.88f));
    UVerticalBox* BotV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BotBox"));
    BotB->AddChild(BotV);

    UHorizontalBox* StatusRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowPlayerStatus"));
    StatusRow->AddChildToHorizontalBox(Txt(TEXT("TxtPlayerAlcohol"), TEXT("Alcohol: 0 / 15"), 14));
    StatusRow->AddChildToHorizontalBox(Txt(TEXT("TxtHellCoins"), TEXT("  Coins: 0"), 14));
    StatusRow->AddChildToHorizontalBox(Txt(TEXT("TxtCurrentLP"), TEXT("  LP: 0"), 14));
    StatusRow->AddChildToHorizontalBox(Txt(TEXT("TxtDeckBonus"), TEXT("  Bonus: 0"), 14));
    BotV->AddChildToVerticalBox(StatusRow);
    UProgressBar* BarPl = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarPlayerAlcohol"));
    BarPl->SetFillColorAndOpacity(FLinearColor(0.22f, 0.78f, 0.96f, 1.0f));
    BotV->AddChildToVerticalBox(BarPl);
    BotV->AddChildToVerticalBox(Txt(TEXT("TxtHelpHint"), TEXT(""), 12));

    UHorizontalBox* RowC = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowCards"));
    BotV->AddChildToVerticalBox(RowC);
    for (int32 i = 0; i < 6; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnCard%d"), i));
        Btn->SetBackgroundColor(FLinearColor(0.16f, 0.11f, 0.24f, 0.92f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        UVerticalBox* CV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardBox%d"), i));
        UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("ImgCard%d"), i));
        Img->SetBrushSize(FVector2D(72.0f, 96.0f));
        CV->AddChildToVerticalBox(Img);
        CV->AddChildToVerticalBox(Txt(*FString::Printf(TEXT("TxtCard%d"), i), TEXT(""), 11));
        Btn->AddChild(CV);
        if (UHorizontalBoxSlot* HS = RowC->AddChildToHorizontalBox(Btn)) {
            HS->SetPadding(FMargin(4.0f, 4.0f));
        }
    }

    UHorizontalBox* RowA = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowActions"));
    RowA->AddChildToHorizontalBox(BtnLbl(TEXT("BtnPlayBoard"), TEXT("TxtPlayBoard"), TEXT("Lock In")));
    RowA->AddChildToHorizontalBox(BtnLbl(TEXT("BtnRerollBoard"), TEXT("TxtRerollBoard"), TEXT("Change")));
    RowA->AddChildToHorizontalBox(BtnLbl(TEXT("BtnProceedGlass"), TEXT("TxtProceedGlass"), TEXT("Pick a Shot")));
    RowA->AddChildToHorizontalBox(BtnLbl(TEXT("BtnStandUp"), TEXT("TxtStandUp"), TEXT("Stand Up")));
    RowA->AddChildToHorizontalBox(BtnLbl(TEXT("BtnStopGame"), TEXT("TxtStopGame"), TEXT("Stop Game")));
    BotV->AddChildToVerticalBox(RowA);

    // Expose every constructed widget as a Blueprint variable and prevent buttons from stealing keyboard focus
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
    DGRBP::AddVariable(WBP, TEXT("SelectedCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("PendingTwoHandsGlass0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(WBP, TEXT("CachedBattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("LastCoinPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bLastCoinIsHell"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bCoinFaceInitialized"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bLastVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("RefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // Mark focusable for OnKeyDown shortcuts (1-4 cards, 1-3 glasses, Space coin)
    if (UUserWidget* CDO = Cast<UUserWidget>(WBP->GeneratedClass ? WBP->GeneratedClass->GetDefaultObject() : nullptr)) {
        CDO->bIsFocusable = true;
    }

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
    }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

inline bool FinalizePlayerHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP,
                              UBlueprint* CoreBP, UBlueprint* CoinBP, UBlueprint* LocBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !GMBP || !CoreBP || !CoinBP || !LocBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerHUD");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* GMClass = GMBP->GeneratedClass;
    UClass* CoreClass = CoreBP->GeneratedClass;
    UClass* CoinClass = CoinBP->GeneratedClass;
    UClass* LocClass = LocBP->GeneratedClass;

    // 1. Implement RefreshFromBattleState(InBridge, InGM, InCore)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(WBP, TEXT("RefreshFromBattleState"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InBr = DGRBP::RequirePin(Entry, TEXT("InBridge"), OutErr);
        UEdGraphPin* InGM = DGRBP::RequirePin(Entry, TEXT("InGM"), OutErr);
        UEdGraphPin* InCr = DGRBP::RequirePin(Entry, TEXT("InCore"), OutErr);
        if (!InBr || !InGM || !InCr) return false;

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Phase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_DID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Open"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Brk"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Str"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_StrB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 200, 0);
        DGRBP::Connect(InBr, CastBr->GetCastSourcePin());
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 440, 0);
        DGRBP::Connect(InGM, CastGM->GetCastSourcePin());
        UK2Node_DynamicCast* CastCr = DGRBP::AddCast(G, CoreClass, 680, 0);
        DGRBP::Connect(InCr, CastCr->GetCastSourcePin());
        DGRBP::Exec(Entry, CastBr); DGRBP::Exec(CastBr, CastGM); DGRBP::Exec(CastGM, CastCr);

        // Compute visibility: RepIsSeatedAtCounter && bRoundActive
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("RepIsSeatedAtCounter"), 900, 120, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 900, 180, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetRA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ShouldVis = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1080, 140);
        DGRBP::Connect(GetSeat->FindPin(TEXT("RepIsSeatedAtCounter")), ShouldVis->FindPin(TEXT("A")));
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

        // Visible path -> show self (SelfHitTestInvisible) and keep keyboard focus for OnKeyDown shortcuts
        UK2Node_CallFunction* ShowSelf = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 1580, 0);
        ShowSelf->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
        DGRBP::Exec(BrVis, ShowSelf, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* HasKB = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("HasKeyboardFocus"), 1660, 120);
        UK2Node_IfThenElse* BrNeedKB = DGRBP::AddBranch(G, 1740, 0);
        DGRBP::Exec(ShowSelf, BrNeedKB);
        DGRBP::Connect(HasKB->GetReturnValuePin(), BrNeedKB->GetConditionPin());
        UK2Node_CallFunction* SetKB = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetKeyboardFocus"), 1840, -100);
        DGRBP::Exec(BrNeedKB, SetKB, UEdGraphSchema_K2::PN_Else);

        // Cache BattlePhase & reset selection when phase changes
        UK2Node_VariableGet* GetPh = DGRBP::AddVarGet(G, TEXT("BattlePhase"), 1900, 120, CoreClass);
        DGRBP::Connect(CastCr->GetCastResultPin(), GetPh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetLPh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Phase"), 1980, 0);
        DGRBP::Connect(GetPh->FindPin(TEXT("BattlePhase")), SetLPh->FindPin(TEXT("L_Phase")));
        DGRBP::Exec(BrNeedKB, SetLPh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetKB, SetLPh);

        UK2Node_CallFunction* PhChg = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 2040, 120);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Phase"), 1920, 120)->FindPin(TEXT("L_Phase")), PhChg->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CachedBattlePhase"), 1920, 180)->FindPin(TEXT("CachedBattlePhase")), PhChg->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrChg = DGRBP::AddBranch(G, 2200, 0);
        DGRBP::Exec(SetLPh, BrChg);
        DGRBP::Connect(PhChg->GetReturnValuePin(), BrChg->GetConditionPin());

        UK2Node_VariableSet* RstSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2400, -100);
        RstSel->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* Rst2H = DGRBP::AddVarSet(G, TEXT("PendingTwoHandsGlass0"), 2600, -100);
        Rst2H->FindPin(TEXT("PendingTwoHandsGlass0"))->DefaultValue = TEXT("-1");
        UK2Node_VariableSet* SetCPh = DGRBP::AddVarSet(G, TEXT("CachedBattlePhase"), 2820, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Phase"), 2660, 120)->FindPin(TEXT("L_Phase")), SetCPh->FindPin(TEXT("CachedBattlePhase")));
        DGRBP::Exec(BrChg, RstSel, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RstSel, Rst2H);
        DGRBP::Exec(Rst2H, SetCPh);
        DGRBP::Exec(BrChg, SetCPh, UEdGraphSchema_K2::PN_Else);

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

        auto PreCat = [&](const TCHAR* Prefix, UEdGraphPin* B, int32 OX, int32 OY) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), OX, OY);
            N->FindPin(TEXT("A"))->DefaultValue = Prefix;
            DGRBP::Connect(B, N->FindPin(TEXT("B")));
            return N->GetReturnValuePin();
        };
        auto LocTable = [&](const TCHAR* Table, const TCHAR* Row, int32 OX, int32 OY, UEdGraphNode* Prev, FName PPin, UEdGraphPin*& OutStr) -> UEdGraphNode* {
            UK2Node_CallFunction* Call = DGRBP::AddCall(G, LocClass, TEXT("GetLocalizedRowFromTable"), OX, OY);
            Call->FindPin(TEXT("TableCode"))->DefaultValue = Table;
            Call->FindPin(TEXT("RowName"))->DefaultValue = Row;
            Call->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(Prev, Call, PPin);
            OutStr = Call->FindPin(TEXT("LocalizedText"));
            return Call;
        };
        auto LocUI = [&](const TCHAR* Row, int32 OX, int32 OY, UEdGraphNode* Prev, FName PPin, UEdGraphPin*& OutStr) -> UEdGraphNode* {
            return LocTable(TEXT("UI"), Row, OX, OY, Prev, PPin, OutStr);
        };
        auto FormatZero = [&](UEdGraphPin* TemplatePin, UEdGraphPin* ValIntPin, int32 OX, int32 OY) {
            UK2Node_CallFunction* Rep = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"), OX, OY);
            DGRBP::Connect(TemplatePin, Rep->FindPin(TEXT("SourceString")));
            Rep->FindPin(TEXT("From"))->DefaultValue = TEXT("{0}");
            DGRBP::Connect(IntS(ValIntPin, OX - 140, OY + 60), Rep->FindPin(TEXT("To")));
            return Rep->GetReturnValuePin();
        };

        // TopBar text & bars (all labels read live from DT_DGR_Loc_UI / Help / Trick)
        UEdGraphPin* SLvlFmt = nullptr;
        UEdGraphPin* SRndFmt = nullptr;
        UEdGraphPin* SFamLbl = nullptr;
        UEdGraphPin* SYouLbl = nullptr;
        UEdGraphPin* SCoinsLbl = nullptr;
        UEdGraphPin* SLPLbl = nullptr;
        UEdGraphNode* Cur = LocUI(TEXT("SYS_05BTN_TURN_000"), 3020, 0, SetCPh, UEdGraphSchema_K2::PN_Then, SLvlFmt);
        Cur = LocUI(TEXT("SYS_05BTN_TURN_010"), 3240, 0, Cur, UEdGraphSchema_K2::PN_Then, SRndFmt);
        UEdGraphPin* HdrS = Cat(
            Cat(FormatZero(SLvlFmt, GetCoreVar(TEXT("CurrentLevel"), 3020, 220), 3360, 140), nullptr, TEXT("  "), 3520, 140),
            FormatZero(SRndFmt, GetCoreVar(TEXT("CurrentRound"), 3240, 220), 3520, 220),
            nullptr, 3700, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRoundHeader"), HdrS, 3820, 0, Cur);

        Cur = LocUI(TEXT("SYS_05BTN_BOARD_000"), 4020, 0, Cur, TEXT("then_0"), SFamLbl);
        UEdGraphPin* FamA = GetCoreVar(TEXT("FamCurrentAlcohol"), 3960, 160);
        UEdGraphPin* FamM = GetCoreVar(TEXT("FamAlcoholMax"), 3960, 220);
        UEdGraphPin* FamTxt = Cat(Cat(SFamLbl, nullptr, TEXT(": "), 4180, 140), Cat(Cat(IntS(FamA, 4120, 200), nullptr, TEXT(" / "), 4240, 200), IntS(FamM, 4120, 260), nullptr, 4360, 200), nullptr, 4460, 160);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtFamAlcohol"), FamTxt, 4380, 0, Cur);
        Cur = Detail::WireSetPct(G, TEXT("BarFamAlcohol"), FamA, FamM, 5240, 0, Cur, TEXT("then_0"));

        UEdGraphPin* SGaugeLbl = nullptr;
        Cur = LocUI(TEXT("SYS_05BTN_ING_060"), 5600, 0, Cur, UEdGraphSchema_K2::PN_Then, SGaugeLbl);
        UEdGraphPin* GgA = GetCoreVar(TEXT("FamRuleGauge"), 5720, 160);
        UK2Node_CallFunction* GgMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 5720, 220);
        GgMax->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        GgMax->FindPin(TEXT("A"))->DefaultValue = TEXT("3");
        UEdGraphPin* GgTxt = Cat(Cat(SGaugeLbl, nullptr, TEXT(": "), 5820, 160), Cat(IntS(GgA, 5860, 220), nullptr, TEXT(" / 3"), 5980, 220), nullptr, 6100, 160);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtFamRuleGauge"), GgTxt, 5920, 0, Cur);
        Cur = Detail::WireSetPct(G, TEXT("BarFamRuleGauge"), GgA, GgMax->GetReturnValuePin(), 7000, 0, Cur, TEXT("then_0"));

        // Player status texts & bar
        Cur = LocUI(TEXT("SYS_05BTN_BOARD_010"), 7440, 0, Cur, UEdGraphSchema_K2::PN_Then, SYouLbl);
        UEdGraphPin* PlA = GetBrVar(TEXT("RepPlayerCurrentAlcohol"), 7520, 160);
        UEdGraphPin* PlM = GetBrVar(TEXT("RepPlayerAlcoholMax"), 7520, 220);
        UEdGraphPin* PlTxt = Cat(Cat(SYouLbl, nullptr, TEXT(": "), 7660, 140), Cat(Cat(IntS(PlA, 7680, 200), nullptr, TEXT(" / "), 7800, 200), IntS(PlM, 7680, 260), nullptr, 7920, 200), nullptr, 8060, 160);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtPlayerAlcohol"), PlTxt, 7820, 0, Cur);
        Cur = Detail::WireSetPct(G, TEXT("BarPlayerAlcohol"), PlA, PlM, 8800, 0, Cur, TEXT("then_0"));

        Cur = LocTable(TEXT("Help"), TEXT("HELP_030_TITLE"), 9160, 0, Cur, UEdGraphSchema_K2::PN_Then, SCoinsLbl);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtHellCoins"), Cat(Cat(PreCat(TEXT("  "), SCoinsLbl, 9320, 160), nullptr, TEXT(": "), 9460, 160), IntS(GetBrVar(TEXT("HellCoins"), 9300, 220), 9440, 220), nullptr, 9600, 160), 9520, 0, Cur);

        Cur = LocUI(TEXT("SYS_05BTN_MNU_021"), 10200, 0, Cur, TEXT("then_0"), SLPLbl);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtCurrentLP"), Cat(Cat(PreCat(TEXT("  "), SLPLbl, 10360, 160), nullptr, TEXT(": "), 10500, 160), IntS(GetBrVar(TEXT("RepCurrentLP"), 10300, 220), 10440, 220), nullptr, 10640, 160), 10580, 0, Cur);

        UEdGraphPin* SBonusLbl = nullptr;
        Cur = LocUI(TEXT("SYS_05BTN_ING_010"), 11260, 0, Cur, TEXT("then_0"), SBonusLbl);
        UEdGraphPin* BonusTxt = Cat(Cat(PreCat(TEXT("  "), SBonusLbl, 11360, 160), nullptr, TEXT(": "), 11500, 160), IntS(GetCoreVar(TEXT("LastDeckBonus"), 11400, 220), 11540, 220), nullptr, 11680, 160);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtDeckBonus"), BonusTxt, 11600, 0, Cur);

        // Help & localized button labels from DT_DGR_Loc_UI / Help / Trick
        UEdGraphPin* SPlay = nullptr;
        UEdGraphPin* SRer = nullptr;
        UEdGraphPin* SPro = nullptr;
        UEdGraphPin* SAcc = nullptr;
        UEdGraphPin* SStand = nullptr;
        UEdGraphPin* SStop = nullptr;
        UEdGraphPin* SStopCoin = nullptr;
        Cur = LocUI(TEXT("SYS_05BTN_ING_001"), 12660, 0, Cur, TEXT("then_0"), SPlay);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtPlayBoard"), SPlay, 12940, 0, Cur);
        Cur = LocUI(TEXT("SYS_05BTN_ING_000"), 14000, 0, Cur, TEXT("then_0"), SRer);
        UEdGraphPin* RRWithCost = Cat(Cat(Cat(SRer, nullptr, TEXT(" ("), 14120, 120), IntS(GetBrVar(TEXT("RepRerollCost"), 13960, 180), 14100, 180), nullptr, 14240, 140), nullptr, TEXT(")"), 14380, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollBoard"), RRWithCost, 14420, 0, Cur);
        Cur = LocUI(TEXT("SYS_05BTN_ING_030"), 15340, 0, Cur, TEXT("then_0"), SPro);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtProceedGlass"), SPro, 15620, 0, Cur);
        Cur = LocUI(TEXT("SYS_05BTN_ING_051"), 16680, 0, Cur, TEXT("then_0"), SAcc);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtAcceptRule"), SAcc, 16960, 0, Cur);
        UEdGraphPin* RuleRRStr = nullptr;
        Cur = LocUI(TEXT("SYS_05BTN_ING_050"), 17420, 0, Cur, TEXT("then_0"), RuleRRStr);
        UEdGraphPin* RuleRRWithCost = Cat(Cat(Cat(RuleRRStr, nullptr, TEXT(" ("), 17560, 120), IntS(GetBrVar(TEXT("RepSuggestedChangeCost"), 17400, 180), 17540, 180), nullptr, 17680, 140), nullptr, TEXT(")"), 17820, 140);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtRerollRule"), RuleRRWithCost, 17760, 0, Cur);
        // Co-op counter Stand Up has no dedicated row in DT_DGR_Loc_UI (SYS_05BTN_MNU_014 is 'Back'/'Назад')
        UK2Node_CallFunction* ResLocSU = DGRBP::AddCall(G, LocClass, TEXT("ResolveDGRLocale"), 17840, 140);
        ResLocSU->FindPin(TEXT("InCulture"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* IsRuSU = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 17860, 140);
        DGRBP::Connect(ResLocSU->FindPin(TEXT("LocaleColumn")), IsRuSU->FindPin(TEXT("A")));
        IsRuSU->FindPin(TEXT("B"))->DefaultValue = TEXT("ru");
        UK2Node_CallFunction* StandLbl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 17880, 140);
        DGRBP::Connect(IsRuSU->GetReturnValuePin(), StandLbl->FindPin(TEXT("bPickA")));
        StandLbl->FindPin(TEXT("A"))->DefaultValue = TEXT("Встать");
        StandLbl->FindPin(TEXT("B"))->DefaultValue = TEXT("Stand Up");
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStandUp"), StandLbl->GetReturnValuePin(), 17900, 0, Cur, TEXT("then_0"));
        Cur = LocUI(TEXT("SYS_05BTN_MNU_013"), 17940, 0, Cur, TEXT("then_0"), SStop);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopGame"), SStop, 17980, 0, Cur);
        Cur = LocUI(TEXT("SYS_05BTN_SET_051"), 18000, 0, Cur, TEXT("then_0"), SStopCoin);
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtStopCoin"), SStopCoin, 18015, 0, Cur);

        UK2Node_CallFunction* CoinTitle = DGRBP::AddCall(G, LocClass, TEXT("GetSkillCardDisplayInfo"), 18018, 0);
        CoinTitle->FindPin(TEXT("SkillID"))->DefaultValue = TEXT("8");
        CoinTitle->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Cur, CoinTitle, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtCoinPhase"), CoinTitle->FindPin(TEXT("Name")), 18019, 0, CoinTitle);

        UK2Node_CallFunction* LocHelp = DGRBP::AddCall(G, LocClass, TEXT("GetLocalizedRowFromTable"), 18020, 0);
        LocHelp->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("Help");
        LocHelp->FindPin(TEXT("RowName"))->DefaultValue = TEXT("HELP_000_TITLE");
        LocHelp->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Cur, LocHelp, TEXT("then_0"));
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtHelpHint"), LocHelp->FindPin(TEXT("LocalizedText")), 18320, 0, LocHelp);

        // Active & Suggested Femme Tricks (A + optional B) via DT_DGR_FamTricks + DT_DGR_Loc_FamRule (ID <= 0 returns "")
        UEdGraphPin* ActAId = GetCoreVar(TEXT("ActiveFamTrickA"), 19240, 120);
        UEdGraphPin* ActBId = GetCoreVar(TEXT("ActiveFamTrickB"), 19240, 180);
        UK2Node_CallFunction* FTAct = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 19400, 0);
        DGRBP::Connect(ActAId, FTAct->FindPin(TEXT("TrickID")));
        FTAct->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Cur, FTAct, TEXT("then_0"));
        UK2Node_CallFunction* FTActB = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 19660, 0);
        DGRBP::Connect(ActBId, FTActB->FindPin(TEXT("TrickID")));
        FTActB->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(FTAct, FTActB);
        UK2Node_CallFunction* HasActA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 19780, 100);
        DGRBP::Connect(ActAId, HasActA->FindPin(TEXT("A"))); HasActA->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasActB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 19780, 160);
        DGRBP::Connect(ActBId, HasActB->FindPin(TEXT("A"))); HasActB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasActBoth = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 19900, 120);
        DGRBP::Connect(HasActA->GetReturnValuePin(), HasActBoth->FindPin(TEXT("A")));
        DGRBP::Connect(HasActB->GetReturnValuePin(), HasActBoth->FindPin(TEXT("B")));
        UK2Node_CallFunction* ActPair = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 20020, 140);
        DGRBP::Connect(HasActBoth->GetReturnValuePin(), ActPair->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Cat(Cat(FTAct->FindPin(TEXT("Name")), nullptr, TEXT(" + "), 19780, 220), FTActB->FindPin(TEXT("Name")), nullptr, 19940, 220), ActPair->FindPin(TEXT("A")));
        DGRBP::Connect(FTAct->FindPin(TEXT("Name")), ActPair->FindPin(TEXT("B")));
        UK2Node_CallFunction* ActFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 20080, 220);
        DGRBP::Connect(HasActA->GetReturnValuePin(), ActFinal->FindPin(TEXT("bPickA")));
        DGRBP::Connect(ActPair->GetReturnValuePin(), ActFinal->FindPin(TEXT("A")));
        ActFinal->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtActiveFamTricks"), ActFinal->GetReturnValuePin(), 20120, 0, FTActB);
        UK2Node_CallFunction* ActDescPair = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 20180, 320);
        DGRBP::Connect(HasActBoth->GetReturnValuePin(), ActDescPair->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Cat(Cat(FTAct->FindPin(TEXT("Desc")), nullptr, TEXT("\n"), 19900, 380), FTActB->FindPin(TEXT("Desc")), nullptr, 20040, 380), ActDescPair->FindPin(TEXT("A")));
        DGRBP::Connect(FTAct->FindPin(TEXT("Desc")), ActDescPair->FindPin(TEXT("B")));
        UK2Node_CallFunction* ActDescFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 20280, 320);
        DGRBP::Connect(HasActA->GetReturnValuePin(), ActDescFinal->FindPin(TEXT("bPickA")));
        DGRBP::Connect(ActDescPair->GetReturnValuePin(), ActDescFinal->FindPin(TEXT("A")));
        ActDescFinal->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* ActDescTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 20380, 320);
        DGRBP::Connect(ActDescFinal->GetReturnValuePin(), ActDescTxt->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SetActTip = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetToolTipText"), 20420, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("TxtActiveFamTricks"), 20280, -100)->FindPin(TEXT("TxtActiveFamTricks")), SetActTip->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ActDescTxt->GetReturnValuePin(), SetActTip->FindPin(TEXT("InToolTipText")));
        DGRBP::Exec(Cur, SetActTip, TEXT("then_0"));

        UEdGraphPin* SugAId = GetCoreVar(TEXT("SuggestedFamTrickA"), 20580, 120);
        UEdGraphPin* SugBId = GetCoreVar(TEXT("SuggestedFamTrickB"), 20580, 180);
        UK2Node_CallFunction* FTSug = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 20740, 0);
        DGRBP::Connect(SugAId, FTSug->FindPin(TEXT("TrickID")));
        FTSug->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(SetActTip, FTSug);
        UK2Node_CallFunction* FTSugB = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 21000, 0);
        DGRBP::Connect(SugBId, FTSugB->FindPin(TEXT("TrickID")));
        FTSugB->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(FTSug, FTSugB);
        UK2Node_CallFunction* HasSugA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 21120, 100);
        DGRBP::Connect(SugAId, HasSugA->FindPin(TEXT("A"))); HasSugA->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasSugB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 21120, 160);
        DGRBP::Connect(SugBId, HasSugB->FindPin(TEXT("A"))); HasSugB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasSugBoth = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 21240, 120);
        DGRBP::Connect(HasSugA->GetReturnValuePin(), HasSugBoth->FindPin(TEXT("A")));
        DGRBP::Connect(HasSugB->GetReturnValuePin(), HasSugBoth->FindPin(TEXT("B")));
        UK2Node_CallFunction* SugPair = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 21340, 140);
        DGRBP::Connect(HasSugBoth->GetReturnValuePin(), SugPair->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Cat(Cat(FTSug->FindPin(TEXT("Name")), nullptr, TEXT(" + "), 21120, 220), FTSugB->FindPin(TEXT("Name")), nullptr, 21280, 220), SugPair->FindPin(TEXT("A")));
        DGRBP::Connect(FTSug->FindPin(TEXT("Name")), SugPair->FindPin(TEXT("B")));
        UK2Node_CallFunction* SugFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 21400, 220);
        DGRBP::Connect(HasSugA->GetReturnValuePin(), SugFinal->FindPin(TEXT("bPickA")));
        DGRBP::Connect(SugPair->GetReturnValuePin(), SugFinal->FindPin(TEXT("A")));
        SugFinal->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        Cur = DGRBP::AddSetTextStr(G, TEXT("TxtSuggestedRule"), SugFinal->GetReturnValuePin(), 21460, 0, FTSugB);
        UK2Node_CallFunction* SugDescPair = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 21540, 320);
        DGRBP::Connect(HasSugBoth->GetReturnValuePin(), SugDescPair->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Cat(Cat(FTSug->FindPin(TEXT("Desc")), nullptr, TEXT("\n"), 21260, 380), FTSugB->FindPin(TEXT("Desc")), nullptr, 21400, 380), SugDescPair->FindPin(TEXT("A")));
        DGRBP::Connect(FTSug->FindPin(TEXT("Desc")), SugDescPair->FindPin(TEXT("B")));
        UK2Node_CallFunction* SugDescFinal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 21660, 320);
        DGRBP::Connect(HasSugA->GetReturnValuePin(), SugDescFinal->FindPin(TEXT("bPickA")));
        DGRBP::Connect(SugDescPair->GetReturnValuePin(), SugDescFinal->FindPin(TEXT("A")));
        SugDescFinal->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* SugDescTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 21780, 320);
        DGRBP::Connect(SugDescFinal->GetReturnValuePin(), SugDescTxt->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SetSugTip = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetToolTipText"), 21840, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("TxtSuggestedRule"), 21680, -100)->FindPin(TEXT("TxtSuggestedRule")), SetSugTip->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SugDescTxt->GetReturnValuePin(), SetSugTip->FindPin(TEXT("InToolTipText")));
        DGRBP::Exec(Cur, SetSugTip, TEXT("then_0"));

        // Toggle BoxCoinFlip (Phase == 4) and BoxSuggestRule (Phase == 10)
        UEdGraphPin* LPhPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Phase"), 22100, 140)->FindPin(TEXT("L_Phase"));
        auto EqPh = [&](int32 Val, int32 OX) {
            UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, 140);
            DGRBP::Connect(LPhPin, E->FindPin(TEXT("A"))); E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return E->GetReturnValuePin();
        };

        UK2Node_IfThenElse* BrCoin = DGRBP::AddBranch(G, 22280, 0);
        DGRBP::Exec(SetSugTip, BrCoin);
        DGRBP::Connect(EqPh(4, 22140), BrCoin->GetConditionPin());
        UEdGraphNode* VCOn = Detail::WireSetVis(G, TEXT("BoxCoinFlip"), ESlateVisibility::Visible, 22500, -80, BrCoin, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* VCOff = Detail::WireSetVis(G, TEXT("BoxCoinFlip"), ESlateVisibility::Collapsed, 22500, 80, BrCoin, UEdGraphSchema_K2::PN_Else);
        UK2Node_ExecutionSequence* AftCoin = DGRBP::AddSequence(G, 1, 22800, 0);
        DGRBP::Exec(VCOn, AftCoin); DGRBP::Exec(VCOff, AftCoin);

        UK2Node_IfThenElse* BrRule = DGRBP::AddBranch(G, 23000, 0);
        DGRBP::Exec(AftCoin, BrRule, TEXT("then_0"));
        DGRBP::Connect(EqPh(10, 22860), BrRule->GetConditionPin());
        UEdGraphNode* VROn = Detail::WireSetVis(G, TEXT("BoxSuggestRule"), ESlateVisibility::Visible, 23220, -80, BrRule, UEdGraphSchema_K2::PN_Then);
        UEdGraphNode* VROff = Detail::WireSetVis(G, TEXT("BoxSuggestRule"), ESlateVisibility::Collapsed, 23220, 80, BrRule, UEdGraphSchema_K2::PN_Else);
        UK2Node_ExecutionSequence* AftRule = DGRBP::AddSequence(G, 1, 23520, 0);
        DGRBP::Exec(VROn, AftRule); DGRBP::Exec(VROff, AftRule);

        // Action button enable states (SPEC.md §6.2)
        Cur = Detail::WireSetEnabled(G, TEXT("BtnPlayBoard"), EqPh(1, 23680), 23740, 0, AftRule, TEXT("then_0"));
        UK2Node_CallFunction* CanAffRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 24020, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 23880, 140), CanAffRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepRerollCost"), 23880, 200), CanAffRR->FindPin(TEXT("B")));
        UK2Node_CallFunction* CanRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 24180, 120);
        DGRBP::Connect(EqPh(1, 24020), CanRR->FindPin(TEXT("A")));
        DGRBP::Connect(CanAffRR->GetReturnValuePin(), CanRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollBoard"), CanRR->GetReturnValuePin(), 24260, 0, Cur);
        UK2Node_CallFunction* CanAffRuleRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 24360, 140);
        DGRBP::Connect(GetBrVar(TEXT("HellCoins"), 24220, 140), CanAffRuleRR->FindPin(TEXT("A")));
        DGRBP::Connect(GetBrVar(TEXT("RepSuggestedChangeCost"), 24220, 200), CanAffRuleRR->FindPin(TEXT("B")));
        UK2Node_CallFunction* CanRuleRR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 24480, 120);
        DGRBP::Connect(EqPh(10, 24360), CanRuleRR->FindPin(TEXT("A")));
        DGRBP::Connect(CanAffRuleRR->GetReturnValuePin(), CanRuleRR->FindPin(TEXT("B")));
        Cur = Detail::WireSetEnabled(G, TEXT("BtnRerollRule"), CanRuleRR->GetReturnValuePin(), 24500, 0, Cur);
        Cur = Detail::WireSetEnabled(G, TEXT("BtnProceedGlass"), EqPh(3, 24560), 24620, 0, Cur);
        Cur = Detail::WireSetEnabled(G, TEXT("BtnStandUp"), GetBrVar(TEXT("RepCanStandUp"), 24860, 120), 24980, 0, Cur);
        Cur = Detail::WireSetEnabled(G, TEXT("BtnStopGame"), GetRA->FindPin(TEXT("bRoundActive")), 25340, 0, Cur);

        // Update 3 Glasses from BoardDrinkIDs / BoardGlassOpened / BoardGlassBroken (bounds-guarded >= 3)
        UEdGraphPin* ArrDID = GetCoreVar(TEXT("BoardDrinkIDs"), 25600, 180);
        UEdGraphPin* ArrOp = GetCoreVar(TEXT("BoardGlassOpened"), 25600, 240);
        UEdGraphPin* ArrBrk = GetCoreVar(TEXT("BoardGlassBroken"), 25600, 300);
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
        UEdGraphPin* MinGlassLen = MinInt(ArrLenPin(ArrDID, 25760, 180), MinInt(ArrLenPin(ArrOp, 25760, 240), ArrLenPin(ArrBrk, 25760, 300), 25920, 260), 26080, 220);
        UK2Node_CallFunction* Has3G = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 26240, 220);
        DGRBP::Connect(MinGlassLen, Has3G->FindPin(TEXT("A"))); Has3G->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_IfThenElse* BrGlasses = DGRBP::AddBranch(G, 26400, 0);
        DGRBP::Exec(Cur, BrGlasses);
        DGRBP::Connect(Has3G->GetReturnValuePin(), BrGlasses->GetConditionPin());
        UK2Node_ExecutionSequence* AfterGlasses = DGRBP::AddSequence(G, 1, 5900, 480);
        DGRBP::Exec(BrGlasses, AfterGlasses, UEdGraphSchema_K2::PN_Else);

        UEdGraphNode* GCur = BrGlasses;
        FName GCurPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 3; ++i) {
            const int32 GY = 480 + i * 320;
            UK2Node_CallArrayFunction* GId = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 200, GY);
            DGRBP::Connect(ArrDID, GId->FindPin(TEXT("TargetArray"))); GId->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GOp = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 360, GY);
            DGRBP::Connect(ArrOp, GOp->FindPin(TEXT("TargetArray"))); GOp->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GBr = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 520, GY);
            DGRBP::Connect(ArrBrk, GBr->FindPin(TEXT("TargetArray"))); GBr->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* ShowFace = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 700, GY + 80);
            DGRBP::Connect(GOp->FindPin(TEXT("Item")), ShowFace->FindPin(TEXT("A")));
            DGRBP::Connect(EqPh(1, 680), ShowFace->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrFace = DGRBP::AddBranch(G, 880, GY);
            DGRBP::Exec(GCur, BrFace, GCurPin);
            DGRBP::Connect(ShowFace->GetReturnValuePin(), BrFace->GetConditionPin());

            UEdGraphNode* GOpenVis = Detail::WireSetVis(G, *FString::Printf(TEXT("ImgGlass%d"), i), ESlateVisibility::Visible, 1020, GY - 60, BrFace, UEdGraphSchema_K2::PN_Then);
            UK2Node_CallFunction* DrInfo = DGRBP::AddCall(G, LocClass, TEXT("GetDrinkDisplayInfo"), 1180, GY - 60);
            DGRBP::Connect(GId->FindPin(TEXT("Item")), DrInfo->FindPin(TEXT("DrinkID")));
            DrInfo->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(GOpenVis, DrInfo);
            UEdGraphNode* GOpenTxt = DGRBP::AddSetTextStr(G, *FString::Printf(TEXT("TxtGlass%d"), i), DrInfo->FindPin(TEXT("Name")), 1360, GY - 60, DrInfo);
            UEdGraphNode* GOpenImg = Detail::WireSetImgFromPath(G, *FString::Printf(TEXT("ImgGlass%d"), i), DrInfo->FindPin(TEXT("IconPath")), 2420, GY - 60, GOpenTxt, TEXT("then_0"));
            UEdGraphPin* GTipStr = Cat(Cat(Cat(DrInfo->FindPin(TEXT("Name")), nullptr, TEXT(" ("), 3960, GY - 140), IntS(DrInfo->FindPin(TEXT("Alcohol")), 3960, GY - 80), nullptr, 4040, GY - 140), nullptr, TEXT(")"), 4120, GY - 140);
            UK2Node_CallFunction* GTipTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 4160, GY - 140);
            DGRBP::Connect(GTipStr, GTipTxt->FindPin(TEXT("InString")));
            UK2Node_CallFunction* SetGTip = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetToolTipText"), 4180, GY - 60);
            DGRBP::Connect(DGRBP::AddVarGet(G, *FString::Printf(TEXT("BtnGlass%d"), i), 4080, GY - 200)->FindPin(*FString::Printf(TEXT("BtnGlass%d"), i)), SetGTip->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GTipTxt->GetReturnValuePin(), SetGTip->FindPin(TEXT("InToolTipText")));
            DGRBP::Exec(GOpenImg, SetGTip, TEXT("then_0"));

            UK2Node_CallFunction* HidS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1120, GY + 120);
            HidS->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true"); HidS->FindPin(TEXT("A"))->DefaultValue = TEXT("?");
            UEdGraphNode* GHidTxt = DGRBP::AddSetTextStr(G, *FString::Printf(TEXT("TxtGlass%d"), i), HidS->GetReturnValuePin(), 1360, GY + 100, BrFace, UEdGraphSchema_K2::PN_Else);
            UEdGraphNode* GHidImg = Detail::WireSetVis(G, *FString::Printf(TEXT("ImgGlass%d"), i), ESlateVisibility::Collapsed, 2420, GY + 100, GHidTxt, TEXT("then_0"));
            UK2Node_CallFunction* EmptyTipTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 3820, GY + 220);
            EmptyTipTxt->FindPin(TEXT("InString"))->DefaultValue = TEXT("");
            UK2Node_CallFunction* ClearGTip = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetToolTipText"), 3960, GY + 100);
            DGRBP::Connect(DGRBP::AddVarGet(G, *FString::Printf(TEXT("BtnGlass%d"), i), 3840, GY + 160)->FindPin(*FString::Printf(TEXT("BtnGlass%d"), i)), ClearGTip->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(EmptyTipTxt->GetReturnValuePin(), ClearGTip->FindPin(TEXT("InToolTipText")));
            DGRBP::Exec(GHidImg, ClearGTip);

            UK2Node_ExecutionSequence* MG = DGRBP::AddSequence(G, 1, 4220, GY);
            DGRBP::Exec(SetGTip, MG); DGRBP::Exec(ClearGTip, MG);

            UK2Node_CallFunction* NotBrk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4380, GY + 100);
            DGRBP::Connect(GBr->FindPin(TEXT("Item")), NotBrk->FindPin(TEXT("A")));
            GCur = Detail::WireSetEnabled(G, *FString::Printf(TEXT("BtnGlass%d"), i), NotBrk->GetReturnValuePin(), 4500, GY, MG, TEXT("then_0"));
            GCurPin = UEdGraphSchema_K2::PN_Then;
        }
        DGRBP::Exec(GCur, AfterGlasses, GCurPin);
        Cur = AfterGlasses;

        // Update 6 Hand Card slots from RepHandCards / RepHandCardRanks / RepHandCanUse / RepHandSealed (Min length guard)
        UEdGraphPin* HC = GetBrVar(TEXT("RepHandCards"), 200, 1520);
        UEdGraphPin* HR = GetBrVar(TEXT("RepHandCardRanks"), 200, 1580);
        UEdGraphPin* HU = GetBrVar(TEXT("RepHandCanUse"), 200, 1640);
        UEdGraphPin* HS = GetBrVar(TEXT("RepHandSealed"), 200, 1700);
        UEdGraphPin* HLenPin = MinInt(
            ArrLenPin(HC, 420, 1520),
            MinInt(ArrLenPin(HR, 420, 1580), MinInt(ArrLenPin(HU, 420, 1640), ArrLenPin(HS, 420, 1700), 560, 1660), 700, 1600),
            840, 1540);

        for (int32 i = 0; i < 6; ++i) {
            const int32 CY = 1520 + i * 280;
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
            DGRBP::Connect(EqPh(3, 5120), En2->FindPin(TEXT("B")));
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

    // HandleStopCoinClicked: read CoinFlipActor->GetCurrentPhase() -> Server_StopCoinFlip(Phase)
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
        // Cards requiring a glass target in Phase 3: Check (1), Blessing (4), CoinFlip (8). Breakthrough (6) ignores TargetGlassIdx.
        UEdGraphPin* NeedsTarget = OrB(EqID(1, 1320), OrB(EqID(4, 1440), EqID(8, 1560), 1600), 1700);
        UK2Node_IfThenElse* BrTgt = DGRBP::AddBranch(G, 1840, 0);
        DGRBP::Exec(BrV, BrTgt, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(NeedsTarget, BrTgt->GetConditionPin());

        // Needs glass target -> toggle SelectedCardIdx
        UK2Node_CallFunction* SameSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2040, -180);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("SelectedCardIdx"), 1900, -180)->FindPin(TEXT("SelectedCardIdx")), SameSel->FindPin(TEXT("A")));
        DGRBP::Connect(InIdx, SameSel->FindPin(TEXT("B")));
        UK2Node_CallFunction* NewSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 2200, -180);
        DGRBP::Connect(SameSel->GetReturnValuePin(), NewSel->FindPin(TEXT("bPickA")));
        NewSel->FindPin(TEXT("A"))->DefaultValue = TEXT("-1"); DGRBP::Connect(InIdx, NewSel->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 2380, -120);
        DGRBP::Connect(NewSel->GetReturnValuePin(), SetSel->FindPin(TEXT("SelectedCardIdx")));
        DGRBP::Exec(BrTgt, SetSel, UEdGraphSchema_K2::PN_Then);

        // No target required -> immediately call Server_UseTrickCard(CardIdx, 0)
        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 2120, 100);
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

        // Phase 3 + SelectedCardIdx >= 0 -> Server_UseTrickCard(SelectedCardIdx, GlassIdx)
        UK2Node_CallFunction* CallUse = DGRBP::AddCall(G, BridgeClass, TEXT("Server_UseTrickCard"), 1200, -120);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallUse->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetSel->FindPin(TEXT("SelectedCardIdx")), CallUse->FindPin(TEXT("HandIndex")));
        DGRBP::Connect(InG, CallUse->FindPin(TEXT("TargetGlassIdx")));
        UK2Node_VariableSet* ClrSel = DGRBP::AddVarSet(G, TEXT("SelectedCardIdx"), 1480, -120);
        ClrSel->FindPin(TEXT("SelectedCardIdx"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(BrCard, CallUse, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(CallUse, ClrSel);

        // Phase 5 -> 2-step choice when BattleCore->bTwoHandsActive == true, else direct Server_SelectGlass(GlassIdx, -1)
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

        // bTwoHandsActive == true: step 1 stores PendingTwoHandsGlass0, step 2 submits pair (if distinct)
        UK2Node_VariableGet* GetP0 = DGRBP::AddVarGet(G, TEXT("PendingTwoHandsGlass0"), 2860, -80);
        UK2Node_CallFunction* HasP0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 3020, -80);
        DGRBP::Connect(GetP0->FindPin(TEXT("PendingTwoHandsGlass0")), HasP0->FindPin(TEXT("A"))); HasP0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrStep2 = DGRBP::AddBranch(G, 3180, -140);
        DGRBP::Exec(Br2H, BrStep2, UEdGraphSchema_K2::PN_Then); DGRBP::Connect(HasP0->GetReturnValuePin(), BrStep2->GetConditionPin());

        UK2Node_VariableSet* SetP0 = DGRBP::AddVarSet(G, TEXT("PendingTwoHandsGlass0"), 3400, -40);
        DGRBP::Connect(InG, SetP0->FindPin(TEXT("PendingTwoHandsGlass0")));
        DGRBP::Exec(BrStep2, SetP0, UEdGraphSchema_K2::PN_Else);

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

        // bTwoHandsActive == false (or fallback): direct single-glass choice
        UK2Node_CallFunction* CallSG1 = DGRBP::AddCall(G, BridgeClass, TEXT("Server_SelectGlass"), 2900, 180);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallSG1->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InG, CallSG1->FindPin(TEXT("GlassIdx0")));
        CallSG1->FindPin(TEXT("GlassIdx1"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(Br2H, CallSG1, UEdGraphSchema_K2::PN_Else);
    }

    // 2b. Override OnKeyDown (SPEC.md §6.2: 1-4 cards, 1-3 glasses, Space coin flip; Enter/Z/Escape unhandled)
    {
        UEdGraph* KG = FBlueprintEditorUtils::CreateNewGraph(WBP, TEXT("OnKeyDown"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph(WBP, KG, /*bIsUserCreated=*/false, UUserWidget::StaticClass());
        UK2Node_FunctionEntry* Entry = nullptr;
        for (UEdGraphNode* N : KG->Nodes) {
            if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) { Entry = E; break; }
        }
        if (!Entry || !Entry->FindPin(TEXT("InKeyEvent"))) {
            OutErr = TEXT("Failed to create UUserWidget::OnKeyDown override graph on W_DGR_PlayerHUD");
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

        // Locale-independent key comparison via EqualEqual_KeyKey (FKey::KeyName)
        auto IsKey = [&](const TCHAR* KeyNameStr, int32 OX, int32 OY) {
            UK2Node_CallFunction* Eq = DGRBP::AddCall(KG, UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), OX, OY);
            DGRBP::Connect(GetKey->GetReturnValuePin(), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = KeyNameStr;
            return Eq->GetReturnValuePin();
        };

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
        DGRBP::Exec(Entry, BrCoinK); DGRBP::Connect(IsCoinKey->GetReturnValuePin(), BrCoinK->GetConditionPin());
        UK2Node_CallFunction* StopCoin = DGRBP::AddSelfCall(KG, TEXT("HandleStopCoinClicked"), 1280, -160);
        DGRBP::Exec(BrCoinK, StopCoin, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(StopCoin, ResHandled);

        // Digit keys 1..4 in Phase 3 (card) or 1..3 in Phase 5 / Phase 3 with SelectedCardIdx >= 0 (glass)
        const TCHAR* Digits[4] = { TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four") };
        UEdGraphNode* Prev = BrCoinK;
        FName PPin = UEdGraphSchema_K2::PN_Else;
        for (int32 d = 0; d < 4; ++d) {
            const int32 DY = 160 + d * 240;
            UK2Node_IfThenElse* BrD = DGRBP::AddBranch(KG, 1020, DY);
            DGRBP::Exec(Prev, BrD, PPin);
            DGRBP::Connect(IsKey(Digits[d], 840, DY + 80), BrD->GetConditionPin());

            // Glass mode: Phase == 5 || (Phase == 3 && SelectedCardIdx >= 0) — only for d < 3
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

    // 3. Bind button OnClicked events in EventGraph + Tick for live CoinFlip sync
    UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
    if (!EG) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnPlayBoard"),    TEXT("HandlePlayBoardClicked"),    0, 0,    OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnRerollBoard"),  TEXT("HandleRerollClicked"),       0, 160,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnProceedGlass"), TEXT("HandleProceedGlassClicked"), 0, 320,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnStandUp"),      TEXT("HandleStandUpClicked"),      0, 480,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnStopGame"),     TEXT("HandleStopGameClicked"),     0, 640,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnAcceptRule"),   TEXT("HandleAcceptRuleClicked"),   0, 800,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnRerollRule"),   TEXT("HandleRerollRuleClicked"),   0, 960,  OutErr)) return false;
    if (!Detail::BindBtnClicked(WBP, EG, TEXT("BtnStopCoin"),     TEXT("HandleStopCoinClicked"),     0, 1120, OutErr)) return false;
    for (int32 i = 0; i < 3; ++i) {
        if (!Detail::BindBtnClicked(WBP, EG, *FString::Printf(TEXT("BtnGlass%d"), i), TEXT("HandleGlassClicked"), 700, i * 160, OutErr, TEXT("GlassIdx"), i)) return false;
    }
    for (int32 i = 0; i < 6; ++i) {
        if (!Detail::BindBtnClicked(WBP, EG, *FString::Printf(TEXT("BtnCard%d"), i), TEXT("HandleCardClicked"), 1400, i * 160, OutErr, TEXT("CardIdx"), i)) return false;
    }

    // Tick: update 2D CoinFlip indicator live while CachedBattlePhase == 4 (only reload texture when face flips)
    {
        UK2Node_Event* Tick = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Tick"), 0, 1400);
        UK2Node_CallFunction* Is4 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 1520);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CachedBattlePhase"), 60, 1520)->FindPin(TEXT("CachedBattlePhase")), Is4->FindPin(TEXT("A")));
        Is4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
        UK2Node_IfThenElse* Br4 = DGRBP::AddBranch(EG, 380, 1400);
        DGRBP::Exec(Tick, Br4); DGRBP::Connect(Is4->GetReturnValuePin(), Br4->GetConditionPin());

        // Outside CoinFlip -> reset initialization flag so next flip always draws initial side
        UK2Node_VariableSet* ResetInit = DGRBP::AddVarSet(EG, TEXT("bCoinFaceInitialized"), 600, 1660);
        ResetInit->FindPin(TEXT("bCoinFaceInitialized"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Br4, ResetInit, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 600, 1520);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(Br4, GetGM, UEdGraphSchema_K2::PN_Then);
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 860, 1400);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(GetGM, CastGM);
        UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(EG, TEXT("CoinFlipActor"), 1100, 1520, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetCF->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCF = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1280, 1520);
        DGRBP::Connect(GetCF->FindPin(TEXT("CoinFlipActor")), ValCF->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrCF = DGRBP::AddBranch(EG, 1460, 1400);
        DGRBP::Exec(CastGM, BrCF); DGRBP::Connect(ValCF->GetReturnValuePin(), BrCF->GetConditionPin());
        UK2Node_CallFunction* GetPh = DGRBP::AddCall(EG, CoinClass, TEXT("GetCurrentPhase"), 1700, 1360);
        DGRBP::Connect(GetCF->FindPin(TEXT("CoinFlipActor")), GetPh->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrCF, GetPh, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* SetLCP = DGRBP::AddVarSet(EG, TEXT("LastCoinPhase"), 1960, 1360);
        DGRBP::Connect(GetPh->FindPin(TEXT("CurrentPhase")), SetLCP->FindPin(TEXT("LastCoinPhase")));
        DGRBP::Exec(GetPh, SetLCP);

        // Heaven (<=5 || >=15) vs Hell (6..14)
        UK2Node_CallFunction* Ge6 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 2160, 1500);
        DGRBP::Connect(GetPh->FindPin(TEXT("CurrentPhase")), Ge6->FindPin(TEXT("A"))); Ge6->FindPin(TEXT("B"))->DefaultValue = TEXT("6");
        UK2Node_CallFunction* Le14 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_IntInt"), 2160, 1560);
        DGRBP::Connect(GetPh->FindPin(TEXT("CurrentPhase")), Le14->FindPin(TEXT("A"))); Le14->FindPin(TEXT("B"))->DefaultValue = TEXT("14");
        UK2Node_CallFunction* IsHell = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2320, 1520);
        DGRBP::Connect(Ge6->GetReturnValuePin(), IsHell->FindPin(TEXT("A"))); DGRBP::Connect(Le14->GetReturnValuePin(), IsHell->FindPin(TEXT("B")));

        UK2Node_CallFunction* NotInit = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2320, 1620);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bCoinFaceInitialized"), 2160, 1620)->FindPin(TEXT("bCoinFaceInitialized")), NotInit->FindPin(TEXT("A")));
        UK2Node_CallFunction* SideChanged = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_BoolBool"), 2320, 1700);
        DGRBP::Connect(IsHell->GetReturnValuePin(), SideChanged->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bLastCoinIsHell"), 2160, 1700)->FindPin(TEXT("bLastCoinIsHell")), SideChanged->FindPin(TEXT("B")));
        UK2Node_CallFunction* NeedRedraw = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 2480, 1660);
        DGRBP::Connect(NotInit->GetReturnValuePin(), NeedRedraw->FindPin(TEXT("A")));
        DGRBP::Connect(SideChanged->GetReturnValuePin(), NeedRedraw->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrRedraw = DGRBP::AddBranch(EG, 2600, 1360);
        DGRBP::Exec(SetLCP, BrRedraw);
        DGRBP::Connect(NeedRedraw->GetReturnValuePin(), BrRedraw->GetConditionPin());

        UK2Node_VariableSet* SetInit = DGRBP::AddVarSet(EG, TEXT("bCoinFaceInitialized"), 2780, 1360);
        SetInit->FindPin(TEXT("bCoinFaceInitialized"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetSide = DGRBP::AddVarSet(EG, TEXT("bLastCoinIsHell"), 2980, 1360);
        DGRBP::Connect(IsHell->GetReturnValuePin(), SetSide->FindPin(TEXT("bLastCoinIsHell")));
        DGRBP::Exec(BrRedraw, SetInit, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetInit, SetSide);

        UK2Node_CallFunction* FacePath = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2860, 1520);
        DGRBP::Connect(IsHell->GetReturnValuePin(), FacePath->FindPin(TEXT("bPickA")));
        FacePath->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEB.T_COINFLIP_I_TYPEB");
        FacePath->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        Detail::WireSetImgFromPath(EG, TEXT("ImgCoinFace"), FacePath->GetReturnValuePin(), 3180, 1360, SetSide);
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRPlayerHUD
