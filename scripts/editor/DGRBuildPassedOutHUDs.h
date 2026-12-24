#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "FSDGameState.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "K2Node_Self.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"
#include "WidgetBlueprint.h"

namespace DGRPassedOutHUDs {

// ============================================================================
// 1. W_DGR_IronWillHUD (styled after HUD_IronWill_Activation, SPEC.md §7)
//    Displays remaining LP charges and invokes Bridge->Server_ActivateIronWill()
// ============================================================================
inline UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr) {

    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_IronWillHUD"),
        UUserWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create W_DGR_IronWillHUD");
        return nullptr;
    }

    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    auto ApplyFont = [&](UTextBlock* TB, int32 Size) {
        if (!TB || !NativeFont) return;
        FSlateFontInfo FI = TB->Font;
        FI.FontObject = NativeFont;
        FI.Size = Size;
        TB->SetFont(FI);
    };

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    RootCanvas->bIsVariable = true;
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WBP->WidgetTree->RootWidget = RootCanvas;

    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        RootBorder->SetBrushFromTexture(DlgBoxTex);
        RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.09f, 0.075f, 0.085f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(16.0f, 12.0f, 16.0f, 12.0f));
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(RootBorder)) {
        Slot->SetAnchors(FAnchors(0.5f, 0.72f, 0.5f, 0.72f));
        Slot->SetAlignment(FVector2D(0.5f, 0.5f));
        Slot->SetSize(FVector2D(360.0f, 130.0f));
    }

    UVerticalBox* VBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    VBox->bIsVariable = true;
    RootBorder->AddChild(VBox);

    UTextBlock* TxtTitle = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Title"));
    TxtTitle->bIsVariable = true;
    TxtTitle->SetText(FText::FromString(TEXT("IRON WILL / ЖЕЛЕЗНАЯ ВОЛЯ")));
    TxtTitle->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.82f, 0.25f, 1.0f)));
    ApplyFont(TxtTitle, 20);
    VBox->AddChildToVerticalBox(TxtTitle);

    UTextBlock* TxtCharges = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Charges"));
    TxtCharges->bIsVariable = true;
    TxtCharges->SetText(FText::FromString(TEXT("LP: 0")));
    TxtCharges->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f)));
    ApplyFont(TxtCharges, 16);
    VBox->AddChildToVerticalBox(TxtCharges);

    UTextBlock* TxtWipe = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_WipeTimer"));
    TxtWipe->bIsVariable = true;
    TxtWipe->SetText(FText::FromString(TEXT("")));
    TxtWipe->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.35f, 0.25f, 1.0f)));
    ApplyFont(TxtWipe, 16);
    VBox->AddChildToVerticalBox(TxtWipe);

    UButton* BtnAct = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_ActivateIronWill"));
    BtnAct->bIsVariable = true;
    BtnAct->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle AStyle = BtnAct->WidgetStyle;
        UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
        UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
        UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
        if (BtnNorm && BtnHov && BtnPrs) {
            AStyle.Normal.SetResourceObject(BtnHov);
            AStyle.Normal.DrawAs = ESlateBrushDrawType::Image;
            AStyle.Normal.TintColor = FSlateColor(FLinearColor::White);
            AStyle.Hovered.SetResourceObject(BtnHov);
            AStyle.Hovered.DrawAs = ESlateBrushDrawType::Image;
            AStyle.Hovered.TintColor = FSlateColor(FLinearColor(1.0f, 0.25f, 0.50f, 1.0f));
            AStyle.Pressed.SetResourceObject(BtnPrs);
            AStyle.Pressed.DrawAs = ESlateBrushDrawType::Image;
            AStyle.Pressed.TintColor = FSlateColor(FLinearColor::White);
            AStyle.Disabled.SetResourceObject(BtnNorm);
            AStyle.Disabled.DrawAs = ESlateBrushDrawType::Image;
            AStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            AStyle.Normal.TintColor   = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            AStyle.Hovered.TintColor  = FSlateColor(FLinearColor(1.00f, 0.22f, 0.48f, 1.0f));
            AStyle.Pressed.TintColor  = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
            AStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.09f, 0.08f, 0.10f, 0.85f));
        }
        BtnAct->SetStyle(AStyle);
    }
    UTextBlock* TxtBtn = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ActivateBtn"));
    TxtBtn->SetText(FText::FromString(TEXT("ACTIVATE IRON WILL")));
    ApplyFont(TxtBtn, 16);
    BtnAct->AddChild(TxtBtn);
    VBox->AddChildToVerticalBox(BtnAct);

    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("RemainingLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bCanActivate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("WipeSecondsDisplay"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;

    // Function: RefreshIronWillState(bInVisible: bool, InRemainingLP: int32, bWipeActive: bool, InWipeRemaining: float)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshIronWillState"), Entry);
        UEdGraphPin* InVis = Entry->CreateUserDefinedPin(TEXT("bInVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InLP = Entry->CreateUserDefinedPin(TEXT("InRemainingLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InWipeAct = Entry->CreateUserDefinedPin(TEXT("bWipeActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InWipeRem = Entry->CreateUserDefinedPin(TEXT("InWipeRemaining"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_VariableSet* SetCan = DGRBP::AddVarSet(G, TEXT("bCanActivate"), 240, 0);
        DGRBP::Connect(InVis, SetCan->FindPin(TEXT("bCanActivate")));
        UK2Node_VariableSet* SetLP = DGRBP::AddVarSet(G, TEXT("RemainingLP"), 480, 0);
        DGRBP::Connect(InLP, SetLP->FindPin(TEXT("RemainingLP")));
        UK2Node_VariableSet* SetWR = DGRBP::AddVarSet(G, TEXT("WipeSecondsDisplay"), 720, 0);
        DGRBP::Connect(InWipeRem, SetWR->FindPin(TEXT("WipeSecondsDisplay")));

        UK2Node_CallFunction* IntToStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 720, 160);
        DGRBP::Connect(InLP, IntToStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* Concat = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 920, 160);
        Concat->FindPin(TEXT("A"))->DefaultValue = TEXT("LP: ");
        DGRBP::Connect(IntToStr->GetReturnValuePin(), Concat->FindPin(TEXT("B")));
        UK2Node_CallFunction* StrToTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1120, 160);
        DGRBP::Connect(Concat->GetReturnValuePin(), StrToTxt->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetTxt = DGRBP::AddVarGet(G, TEXT("Txt_Charges"), 1140, 240);
        UK2Node_CallFunction* SetTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 1360, 0);
        DGRBP::Connect(GetTxt->FindPin(TEXT("Txt_Charges")), SetTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(StrToTxt->GetReturnValuePin(), SetTxt->FindPin(TEXT("InText")));

        // Update Txt_WipeTimer: "WIPE: " + Ceil(InWipeRemaining) + "s" if bWipeActive else ""
        UK2Node_CallFunction* CeilW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FCeil"), 1360, 200);
        DGRBP::Connect(InWipeRem, CeilW->FindPin(TEXT("A")));
        UK2Node_CallFunction* WStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 1520, 200);
        DGRBP::Connect(CeilW->GetReturnValuePin(), WStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* WC1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1700, 200);
        WC1->FindPin(TEXT("A"))->DefaultValue = TEXT("WIPE: ");
        DGRBP::Connect(WStr->GetReturnValuePin(), WC1->FindPin(TEXT("B")));
        UK2Node_CallFunction* WC2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1880, 200);
        DGRBP::Connect(WC1->GetReturnValuePin(), WC2->FindPin(TEXT("A")));
        WC2->FindPin(TEXT("B"))->DefaultValue = TEXT("s");
        UK2Node_CallFunction* SelWStr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 2060, 200);
        DGRBP::Connect(WC2->GetReturnValuePin(), SelWStr->FindPin(TEXT("A")));
        SelWStr->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        DGRBP::Connect(InWipeAct, SelWStr->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* WToTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 2260, 200);
        DGRBP::Connect(SelWStr->GetReturnValuePin(), WToTxt->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetWTxt = DGRBP::AddVarGet(G, TEXT("Txt_WipeTimer"), 2260, 280);
        UK2Node_CallFunction* SetWTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 2480, 0);
        DGRBP::Connect(GetWTxt->FindPin(TEXT("Txt_WipeTimer")), SetWTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(WToTxt->GetReturnValuePin(), SetWTxt->FindPin(TEXT("InText")));

        // Show HUD when bInVisible || bWipeActive; button visible strictly when bInVisible
        UK2Node_CallFunction* OrShow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 2720, 140);
        DGRBP::Connect(InVis, OrShow->FindPin(TEXT("A")));
        DGRBP::Connect(InWipeAct, OrShow->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(G, 2900, 0);
        DGRBP::Connect(OrShow->GetReturnValuePin(), BrVis->GetConditionPin());

        UK2Node_CallFunction* SetVisOn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3140, -80);
        SetVisOn->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Visible");
        UK2Node_CallFunction* SetVisOff = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3140, 80);
        SetVisOff->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");

        UK2Node_IfThenElse* BrBtn = DGRBP::AddBranch(G, 3420, -80);
        DGRBP::Connect(InVis, BrBtn->GetConditionPin());
        UK2Node_VariableGet* GetBtnW = DGRBP::AddVarGet(G, TEXT("Btn_ActivateIronWill"), 3420, 80);
        UK2Node_CallFunction* BtnOn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3680, -140);
        DGRBP::Connect(GetBtnW->FindPin(TEXT("Btn_ActivateIronWill")), BtnOn->FindPin(UEdGraphSchema_K2::PN_Self));
        BtnOn->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Visible");
        UK2Node_CallFunction* BtnOff = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3680, -20);
        DGRBP::Connect(GetBtnW->FindPin(TEXT("Btn_ActivateIronWill")), BtnOff->FindPin(UEdGraphSchema_K2::PN_Self));
        BtnOff->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");

        DGRBP::Exec(Entry, SetCan);
        DGRBP::Exec(SetCan, SetLP);
        DGRBP::Exec(SetLP, SetWR);
        DGRBP::Exec(SetWR, SetTxt);
        DGRBP::Exec(SetTxt, SetWTxt);
        DGRBP::Exec(SetWTxt, BrVis);
        DGRBP::Exec(BrVis, SetVisOn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrVis, SetVisOff, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetVisOn, BrBtn);
        DGRBP::Exec(BrBtn, BtnOn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrBtn, BtnOff, UEdGraphSchema_K2::PN_Else);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

inline bool FinalizeIronWillHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeIronWillHUD");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    // EventGraph: Construct -> bind Btn_ActivateIronWill::OnClicked -> HandleActivateClicked -> Cast<BridgeClass>(OwningBridge)->Server_ActivateIronWill()
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
        if (!EG) return false;
        UK2Node_CustomEvent* EvClick = DGRBP::AddCustomEvent(EG, TEXT("HandleActivateClicked"), 0, 0, 360);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

        UK2Node_Event* EvCtor = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
        UK2Node_VariableGet* GetBtn = DGRBP::AddVarGet(EG, TEXT("Btn_ActivateIronWill"), 220, 120);
        UK2Node_CreateDelegate* Del = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 220, -100);
        Del->SelectedFunctionName = TEXT("HandleActivateClicked");
        Del->AllocateDefaultPins();
        UK2Node_AddDelegate* Bind = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 460, 0);
        Bind->SetFromProperty(UButton::StaticClass()->FindPropertyByName(TEXT("OnClicked")), false, UButton::StaticClass());
        Bind->AllocateDefaultPins();
        DGRBP::Connect(GetBtn->FindPin(TEXT("Btn_ActivateIronWill")), Bind->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Del->GetDelegateOutPin(), Bind->GetDelegatePin());
        DGRBP::Exec(EvCtor, Bind);

        UK2Node_VariableGet* GetBr = DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 240, 480);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 460, 360);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(EvClick, CastBr);

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_ActivateIronWill"), 820, 360);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastBr, CallRpc);
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

// ============================================================================
// 2. W_DGR_SurrenderHUD (SPEC.md §7)
//    Visible strictly for CounterHolderPlayerId when !AllPassedOut && ActivePlayerAtCounter == None && >= 10s
// ============================================================================
inline UWidgetBlueprint* BuildSurrenderHUDSkeleton(FString& OutErr) {

    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SurrenderHUD"),
        UUserWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create W_DGR_SurrenderHUD");
        return nullptr;
    }

    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    auto ApplyFont = [&](UTextBlock* TB, int32 Size) {
        if (!TB || !NativeFont) return;
        FSlateFontInfo FI = TB->Font;
        FI.FontObject = NativeFont;
        FI.Size = Size;
        TB->SetFont(FI);
    };

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    RootCanvas->bIsVariable = true;
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WBP->WidgetTree->RootWidget = RootCanvas;

    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        RootBorder->SetBrushFromTexture(DlgBoxTex);
        RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.085f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(14.0f, 10.0f, 14.0f, 10.0f));
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(RootBorder)) {
        Slot->SetAnchors(FAnchors(0.5f, 0.87f, 0.5f, 0.87f));
        Slot->SetAlignment(FVector2D(0.5f, 0.5f));
        Slot->SetSize(FVector2D(320.0f, 92.0f));
    }

    UVerticalBox* VBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    VBox->bIsVariable = true;
    RootBorder->AddChild(VBox);

    UTextBlock* TxtPrompt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Prompt"));
    TxtPrompt->bIsVariable = true;
    TxtPrompt->SetText(FText::FromString(TEXT("SURRENDER RUN / СДАТЬСЯ")));
    TxtPrompt->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.72f, 0.30f, 1.0f)));
    ApplyFont(TxtPrompt, 18);
    VBox->AddChildToVerticalBox(TxtPrompt);

    UButton* BtnSur = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Surrender"));
    BtnSur->bIsVariable = true;
    BtnSur->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle SStyle = BtnSur->WidgetStyle;
        UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
        UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
        UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
        if (BtnNorm && BtnHov && BtnPrs) {
            SStyle.Normal.SetResourceObject(BtnNorm);
            SStyle.Normal.DrawAs = ESlateBrushDrawType::Image;
            SStyle.Normal.TintColor = FSlateColor(FLinearColor::White);
            SStyle.Hovered.SetResourceObject(BtnHov);
            SStyle.Hovered.DrawAs = ESlateBrushDrawType::Image;
            SStyle.Hovered.TintColor = FSlateColor(FLinearColor::White);
            SStyle.Pressed.SetResourceObject(BtnPrs);
            SStyle.Pressed.DrawAs = ESlateBrushDrawType::Image;
            SStyle.Pressed.TintColor = FSlateColor(FLinearColor::White);
            SStyle.Disabled.SetResourceObject(BtnNorm);
            SStyle.Disabled.DrawAs = ESlateBrushDrawType::Image;
            SStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            SStyle.Normal.TintColor  = FSlateColor(FLinearColor(0.14f, 0.12f, 0.14f, 0.98f));
            SStyle.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            SStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
        }
        BtnSur->SetStyle(SStyle);
    }
    UTextBlock* TxtBtn = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_SurrenderBtn"));
    TxtBtn->SetText(FText::FromString(TEXT("СДАТЬСЯ")));
    ApplyFont(TxtBtn, 16);
    BtnSur->AddChild(TxtBtn);
    VBox->AddChildToVerticalBox(BtnSur);

    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("bSurrenderAvailable"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;

    // Function: RefreshSurrenderState(bInVisible: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshSurrenderState"), Entry);
        UEdGraphPin* InVis = Entry->CreateUserDefinedPin(TEXT("bInVisible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableSet* SetAv = DGRBP::AddVarSet(G, TEXT("bSurrenderAvailable"), 240, 0);
        DGRBP::Connect(InVis, SetAv->FindPin(TEXT("bSurrenderAvailable")));

        UK2Node_IfThenElse* BrVis = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Connect(InVis, BrVis->GetConditionPin());

        UK2Node_CallFunction* SetVisOn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 760, -80);
        SetVisOn->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Visible");
        UK2Node_CallFunction* SetVisOff = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 760, 80);
        SetVisOff->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");

        DGRBP::Exec(Entry, SetAv);
        DGRBP::Exec(SetAv, BrVis);
        DGRBP::Exec(BrVis, SetVisOn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrVis, SetVisOff, UEdGraphSchema_K2::PN_Else);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

inline bool FinalizeSurrenderHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeSurrenderHUD");
        return false;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    // EventGraph: Construct -> bind Btn_Surrender::OnClicked -> HandleSurrenderClicked -> Cast<BridgeClass>(OwningBridge)->Server_Surrender()
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
        if (!EG) return false;
        UK2Node_CustomEvent* EvClick = DGRBP::AddCustomEvent(EG, TEXT("HandleSurrenderClicked"), 0, 0, 360);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

        UK2Node_Event* EvCtor = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
        UK2Node_VariableGet* GetBtn = DGRBP::AddVarGet(EG, TEXT("Btn_Surrender"), 220, 120);
        UK2Node_CreateDelegate* Del = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 220, -100);
        Del->SelectedFunctionName = TEXT("HandleSurrenderClicked");
        Del->AllocateDefaultPins();
        UK2Node_AddDelegate* Bind = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 460, 0);
        Bind->SetFromProperty(UButton::StaticClass()->FindPropertyByName(TEXT("OnClicked")), false, UButton::StaticClass());
        Bind->AllocateDefaultPins();
        DGRBP::Connect(GetBtn->FindPin(TEXT("Btn_Surrender")), Bind->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Del->GetDelegateOutPin(), Bind->GetDelegatePin());
        DGRBP::Exec(EvCtor, Bind);

        UK2Node_VariableGet* GetBr = DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 240, 480);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 460, 360);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(EvClick, CastBr);

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_Surrender"), 820, 360);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastBr, CallRpc);
    }

    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

// ============================================================================
// 3. Extend BP_DGR_PlayerBridge with 3 Reliable Server RPCs:
//    - Server_ActivateIronWill()
//    - Server_Surrender()
//    - Server_StopGame()
// ============================================================================

} // namespace DGRPassedOutHUDs
