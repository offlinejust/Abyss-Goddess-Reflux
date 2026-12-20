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

namespace DGRSession7Systems {

// ============================================================================
// 1. W_DGR_IronWillHUD (styled after HUD_IronWill_Activation, SPEC.md §7)
//    Displays remaining LP charges and invokes Bridge->Server_ActivateIronWill()
// ============================================================================
inline UWidgetBlueprint* BuildIronWillHUDWidget(UBlueprint* BridgeBP, FString& OutErr) {
    if (!BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null BridgeBP in BuildIronWillHUDWidget");
        return nullptr;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;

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
        TEXT("/Game/UI/Art/Fonts/AcuminPro"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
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
    RootBorder->SetBrushColor(FLinearColor(0.22f, 0.04f, 0.04f, 0.90f));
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
    BtnAct->SetBackgroundColor(FLinearColor(0.75f, 0.18f, 0.10f, 1.0f));
    UTextBlock* TxtBtn = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ActivateBtn"));
    TxtBtn->SetText(FText::FromString(TEXT("ACTIVATE IRON WILL")));
    ApplyFont(TxtBtn, 16);
    BtnAct->AddChild(TxtBtn);
    VBox->AddChildToVerticalBox(BtnAct);

    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, BridgeClass));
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

    // EventGraph: Construct -> bind Btn_ActivateIronWill::OnClicked -> HandleActivateClicked -> OwningBridge->Server_ActivateIronWill()
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(WBP);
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
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 480);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), ValBr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(EG, 620, 360);
        DGRBP::Exec(EvClick, BrV);
        DGRBP::Connect(ValBr->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_ActivateIronWill"), 880, 360);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrV, CallRpc, UEdGraphSchema_K2::PN_Then);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 2. W_DGR_SurrenderHUD (SPEC.md §7)
//    Visible strictly for CounterHolderPlayerId when !AllPassedOut && ActivePlayerAtCounter == None && >= 10s
// ============================================================================
inline UWidgetBlueprint* BuildSurrenderHUDWidget(UBlueprint* BridgeBP, FString& OutErr) {
    if (!BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null BridgeBP in BuildSurrenderHUDWidget");
        return nullptr;
    }
    UClass* BridgeClass = BridgeBP->GeneratedClass;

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
        TEXT("/Game/UI/Art/Fonts/AcuminPro"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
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
    RootBorder->SetBrushColor(FLinearColor(0.08f, 0.06f, 0.12f, 0.88f));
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
    BtnSur->SetBackgroundColor(FLinearColor(0.45f, 0.12f, 0.18f, 1.0f));
    UTextBlock* TxtBtn = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_SurrenderBtn"));
    TxtBtn->SetText(FText::FromString(TEXT("СДАТЬСЯ")));
    ApplyFont(TxtBtn, 16);
    BtnSur->AddChild(TxtBtn);
    VBox->AddChildToVerticalBox(BtnSur);

    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, BridgeClass));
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

    // EventGraph: Construct -> bind Btn_Surrender::OnClicked -> HandleSurrenderClicked -> OwningBridge->Server_Surrender()
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(WBP);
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
        UK2Node_CallFunction* ValBr = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 480);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), ValBr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(EG, 620, 360);
        DGRBP::Exec(EvClick, BrV);
        DGRBP::Connect(ValBr->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_Surrender"), 880, 360);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrV, CallRpc, UEdGraphSchema_K2::PN_Then);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 3. Extend BP_DGR_PlayerBridge with 3 Reliable Server RPCs:
//    - Server_ActivateIronWill()
//    - Server_Surrender()
//    - Server_StopGame()
// ============================================================================
inline bool ExtendPlayerBridgeForSession7(UBlueprint* BridgeBP, UBlueprint* GMBP, FString& OutErr) {
    if (!BridgeBP || !GMBP || !GMBP->GeneratedClass) {
        OutErr = TEXT("Null BridgeBP or GMBP in ExtendPlayerBridgeForSession7");
        return false;
    }
    UClass* GMClass = GMBP->GeneratedClass;
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BridgeBP);
    if (!EG) {
        OutErr = TEXT("BP_DGR_PlayerBridge EventGraph missing");
        return false;
    }

    auto AddBridgeRpc = [&](const TCHAR* RpcName, const TCHAR* GMFuncName, int32 BaseY) {
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, RpcName, FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, GMFuncName, 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));

        DGRBP::Exec(EvRpc, GetGM);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, CallGM);
    };

    AddBridgeRpc(TEXT("Server_ActivateIronWill"), TEXT("Server_HandleActivateIronWill"), 2200);
    AddBridgeRpc(TEXT("Server_Surrender"), TEXT("Server_HandleSurrender"), 2600);
    AddBridgeRpc(TEXT("Server_StopGame"), TEXT("Server_HandleStopGame"), 3000);

    if (!DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr)) return false;
    return true;
}

// ============================================================================
// 4. Extend BP_DGR_GameManager with:
//    - Femme idle sobering (15s idle + -2%/s via float FamSoberAccumulator)
//    - Cursed Soul spawn pool (0..7) + PendingCursedSoulQueue
//    - Iron Will (Server_HandleActivateIronWill, no duration timer, sober, Cursed Soul)
//    - 3rd Cool Off (HandleThirdCoolOffSelfDestruct + Femme voice BATTLE_TRICK_COOLDOWN_030)
//    - Surrender (CanPlayerSurrender + Server_HandleSurrender -> TriggerRunDefeat(false))
//    - Stop Game (Server_HandleStopGame -> reset current level to R1, wake downed at 99%)
//    - Full run-vs-meta reset in ResetRunProgressPreserveMeta() hooked into TriggerRunDefeat()
//    - WakeAllDownedInPlaceAt99() hooked into HandleBattleRoundEnded(Outcome=2)
// ============================================================================
inline bool ExtendGameManagerForSession7Systems(UBlueprint* GMBP, UBlueprint* BattleMathBP,
                                                UBlueprint* BattleCoreBP, UBlueprint* DeckRulesBP,
                                                UBlueprint* SeatCtrlBP, UBlueprint* IntoxBP,
                                                UBlueprint* PassedOutBP, FString& OutErr) {
    if (!GMBP || !BattleMathBP || !BattleCoreBP || !DeckRulesBP || !SeatCtrlBP || !IntoxBP || !PassedOutBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendGameManagerForSession7Systems");
        return false;
    }
    UClass* MathClass = BattleMathBP->GeneratedClass;
    UClass* CoreClass = BattleCoreBP->GeneratedClass;
    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* SeatClass = SeatCtrlBP->GeneratedClass;
    UClass* IntoxClass = IntoxBP->GeneratedClass;
    UClass* POClass = PassedOutBP->GeneratedClass;

    auto MakeStrIntMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Int;
        return T;
    };
    auto MakeStrBoolMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Boolean;
        return T;
    };

    // --- Femme idle sobering (§6.3) ---
    DGRBP::AddVariable(GMBP, TEXT("IdleElapsedSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(GMBP, TEXT("FamSoberAccumulator"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(GMBP, TEXT("bFamSoberingActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);

    // --- Cursed Souls & Run-level state (§7) ---
    DGRBP::AddVariable(GMBP, TEXT("SpawnedCursedSoulSpots"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, true);
    DGRBP::AddVariable(GMBP, TEXT("SpawnedCursedSoulIDs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("PendingCursedSoulQueue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CursedSoulSpawnCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("bLustSoulUnlocked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRabbitSpawned"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("LevelWinCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);

    // --- Per-player Meta-progression (PRESERVED on TriggerRunDefeat) ---
    DGRBP::AddVariable(GMBP, TEXT("PlayerLiverXPByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerLiverLevelByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHellCoinsByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHasPaidEntryByKey"), MakeStrBoolMap());

    // --- Per-player Run-progression (RESET on TriggerRunDefeat; LP restored from DT_DGR_PlayerLevelStatus) ---
    DGRBP::AddVariable(GMBP, TEXT("PlayerAlcoholMaxByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerRoundAlcPenaltyByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerIcepickCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerParticipatedRoundByKey"), MakeStrBoolMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerParticipatedWonByKey"), MakeStrBoolMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerActiveSoulsCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerPendingSoulsCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerCardRankByKey"), MakeStrIntMap());

    // --- Telemetry counters ---
    DGRBP::AddVariable(GMBP, TEXT("IronWillActivationCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("SurrenderTriggerCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("StopGameTriggerCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("ThirdCoolOffVoiceCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // (OnRep_SpawnedCursedSoulSpots is auto-created by DGRBP::AddVariable(..., bRepNotify=true))

    // 4a. NotifyCounterAction(): resets IdleElapsedSeconds=0, FamSoberAccumulator=0, bFamSoberingActive=false
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("NotifyCounterAction"), Entry);
        UK2Node_VariableSet* S1 = DGRBP::AddVarSet(G, TEXT("IdleElapsedSeconds"), 220, 0);
        S1->FindPin(TEXT("IdleElapsedSeconds"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* S2 = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 480, 0);
        S2->FindPin(TEXT("FamSoberAccumulator"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* S3 = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 760, 0);
        S3->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, S1);
        DGRBP::Exec(S1, S2);
        DGRBP::Exec(S2, S3);
    }

    // 4b. TickFemmeIdleSobering(DeltaSeconds: float) — SPEC.md §6.3
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TickFemmeIdleSobering"), Entry);
        UEdGraphPin* InDt = Entry->CreateUserDefinedPin(TEXT("DeltaSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_ShouldSober"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Drop"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Guard: bInDGRGame && IsValid(BattleCore) && BattleCore->FamCurrentAlcohol > 0
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 120);
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 180, 180);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 180);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(ValBC->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrG = DGRBP::AddBranch(G, 700, 0);
        DGRBP::Exec(Entry, BrG);
        DGRBP::Connect(And1->GetReturnValuePin(), BrG->GetConditionPin());

        // False branch: bFamSoberingActive = false
        UK2Node_VariableSet* SetOff = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 940, 180);
        SetOff->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrG, SetOff, UEdGraphSchema_K2::PN_Else);

        // Check FamCurrentAlcohol > 0
        UK2Node_VariableGet* GetFamAlc = DGRBP::AddVarGet(G, TEXT("FamCurrentAlcohol"), 940, -140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetFamAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FamGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1180, -140);
        DGRBP::Connect(GetFamAlc->FindPin(TEXT("FamCurrentAlcohol")), FamGt0->FindPin(TEXT("A")));
        FamGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrGt0 = DGRBP::AddBranch(G, 1360, 0);
        DGRBP::Exec(BrG, BrGt0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(FamGt0->GetReturnValuePin(), BrGt0->GetConditionPin());
        DGRBP::Exec(BrGt0, SetOff, UEdGraphSchema_K2::PN_Else);

        // Check if SeatController has a valid SeatedCharacter
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 1540, 160);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1720, 160);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeat = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(BrGt0, BrSeat, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSeat->GetReturnValuePin(), BrSeat->GetConditionPin());

        // SeatController valid -> check SeatedCharacter valid
        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 2100, 160, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2340, 160);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasSeated = DGRBP::AddBranch(G, 2520, -40);
        DGRBP::Exec(BrSeat, BrHasSeated, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), BrHasSeated->GetConditionPin());

        // If seated: IdleElapsedSeconds += DeltaSeconds; L_ShouldSober = (IdleElapsedSeconds >= 15.0)
        UK2Node_VariableGet* GetIdle = DGRBP::AddVarGet(G, TEXT("IdleElapsedSeconds"), 2720, -240);
        UK2Node_CallFunction* AddIdle = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 2940, -240);
        DGRBP::Connect(GetIdle->FindPin(TEXT("IdleElapsedSeconds")), AddIdle->FindPin(TEXT("A")));
        DGRBP::Connect(InDt, AddIdle->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(G, TEXT("IdleElapsedSeconds"), 3120, -140);
        DGRBP::Connect(AddIdle->GetReturnValuePin(), SetIdle->FindPin(TEXT("IdleElapsedSeconds")));

        UK2Node_CallFunction* Ge15 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 3340, -240);
        DGRBP::Connect(GetIdle->FindPin(TEXT("IdleElapsedSeconds")), Ge15->FindPin(TEXT("A")));
        Ge15->FindPin(TEXT("B"))->DefaultValue = TEXT("15.0");
        UK2Node_VariableSet* SetSh1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_ShouldSober"), 3560, -140);
        DGRBP::Connect(Ge15->GetReturnValuePin(), SetSh1->FindPin(TEXT("L_ShouldSober")));

        DGRBP::Exec(BrHasSeated, SetIdle, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetIdle, SetSh1);

        // If NOT seated (empty counter or no SeatController): L_ShouldSober = true immediately
        UK2Node_VariableSet* SetShTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_ShouldSober"), 3120, 80);
        SetShTrue->FindPin(TEXT("L_ShouldSober"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrHasSeated, SetShTrue, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrSeat, SetShTrue, UEdGraphSchema_K2::PN_Else);

        // Branch on L_ShouldSober
        UK2Node_VariableGet* GetSh = DGRBP::AddLocalVarGet(G, G, TEXT("L_ShouldSober"), 3760, 120);
        UK2Node_IfThenElse* BrSob = DGRBP::AddBranch(G, 3940, 0);
        DGRBP::Connect(GetSh->FindPin(TEXT("L_ShouldSober")), BrSob->GetConditionPin());
        DGRBP::Exec(SetSh1, BrSob);
        DGRBP::Exec(SetShTrue, BrSob);
        DGRBP::Exec(BrSob, SetOff, UEdGraphSchema_K2::PN_Else);

        // Sobering active: bFamSoberingActive = true; FamSoberAccumulator += 0.02 * float(FamAlcoholMax) * DeltaSeconds
        UK2Node_VariableSet* SetOn = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 4180, 0);
        SetOn->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrSob, SetOn, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetFMax = DGRBP::AddVarGet(G, TEXT("FamAlcoholMax"), 4200, 160, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetFMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FMaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4420, 160);
        DGRBP::Connect(GetFMax->FindPin(TEXT("FamAlcoholMax")), FMaxF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* MulRate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 4600, 160);
        DGRBP::Connect(FMaxF->GetReturnValuePin(), MulRate->FindPin(TEXT("A")));
        MulRate->FindPin(TEXT("B"))->DefaultValue = TEXT("0.02");
        UK2Node_CallFunction* MulDt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 4780, 160);
        DGRBP::Connect(MulRate->GetReturnValuePin(), MulDt->FindPin(TEXT("A")));
        DGRBP::Connect(InDt, MulDt->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetAcc = DGRBP::AddVarGet(G, TEXT("FamSoberAccumulator"), 4780, 260);
        UK2Node_CallFunction* AddAcc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4980, 180);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), AddAcc->FindPin(TEXT("A")));
        DGRBP::Connect(MulDt->GetReturnValuePin(), AddAcc->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetAcc = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 5160, 0);
        DGRBP::Connect(AddAcc->GetReturnValuePin(), SetAcc->FindPin(TEXT("FamSoberAccumulator")));
        DGRBP::Exec(SetOn, SetAcc);

        // If FamSoberAccumulator >= 1.0 -> L_Drop = Floor(Acc), Acc -= float(L_Drop), FamCurrentAlcohol = Max(0, FamCurrentAlcohol - L_Drop), BumpTableStateRevision()
        UK2Node_CallFunction* Ge1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 5400, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), Ge1->FindPin(TEXT("A")));
        Ge1->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        UK2Node_IfThenElse* BrDrop = DGRBP::AddBranch(G, 5580, 0);
        DGRBP::Exec(SetAcc, BrDrop);
        DGRBP::Connect(Ge1->GetReturnValuePin(), BrDrop->GetConditionPin());

        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 5800, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), Flr->FindPin(TEXT("A")));
        UK2Node_VariableSet* SetDrop = DGRBP::AddLocalVarSet(G, G, TEXT("L_Drop"), 5980, 0);
        DGRBP::Connect(Flr->GetReturnValuePin(), SetDrop->FindPin(TEXT("L_Drop")));
        DGRBP::Exec(BrDrop, SetDrop, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetDrop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Drop"), 6160, 160);
        UK2Node_CallFunction* DropF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 6320, 160);
        DGRBP::Connect(GetDrop->FindPin(TEXT("L_Drop")), DropF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RemAcc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 6500, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), RemAcc->FindPin(TEXT("A")));
        DGRBP::Connect(DropF->GetReturnValuePin(), RemAcc->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 6700, 0);
        DGRBP::Connect(RemAcc->GetReturnValuePin(), SetRem->FindPin(TEXT("FamSoberAccumulator")));
        DGRBP::Exec(SetDrop, SetRem);

        UK2Node_CallFunction* SubAlc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 6940, 160);
        DGRBP::Connect(GetFamAlc->FindPin(TEXT("FamCurrentAlcohol")), SubAlc->FindPin(TEXT("A")));
        DGRBP::Connect(GetDrop->FindPin(TEXT("L_Drop")), SubAlc->FindPin(TEXT("B")));
        UK2Node_CallFunction* Clamp0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 7120, 160);
        DGRBP::Connect(SubAlc->GetReturnValuePin(), Clamp0->FindPin(TEXT("A")));
        Clamp0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_VariableSet* SetFAlc = DGRBP::AddVarSet(G, TEXT("FamCurrentAlcohol"), 7300, 0, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetFAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Clamp0->GetReturnValuePin(), SetFAlc->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Exec(SetRem, SetFAlc);

        UK2Node_CallFunction* Bump = DGRBP::AddCall(G, CoreClass, TEXT("BumpTableStateRevision"), 7600, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), Bump->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetFAlc, Bump);
    }

    // 4c. TrySpawnOrQueueCursedSoul() -> int32 AssignedSpot (-1 if queued)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TrySpawnOrQueueCursedSoul"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Spot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSpot = Res->CreateUserDefinedPin(TEXT("AssignedSpot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Spot"), 2380, 120)->FindPin(TEXT("L_Spot")), OutSpot);

        // Loop L_Idx = 0..7 to find first free spot not in SpawnedCursedSoulSpots
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 200, 120);
        UK2Node_CallFunction* Lt8 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 360, 120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt8->FindPin(TEXT("A")));
        Lt8->FindPin(TEXT("B"))->DefaultValue = TEXT("8");

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrLoop);
        DGRBP::Connect(Lt8->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableGet* GetSpots = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 720, 160);
        UK2Node_CallArrayFunction* Cont = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 960, 160);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), Cont->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Cont->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrUsed = DGRBP::AddBranch(G, 1180, -40);
        DGRBP::Exec(BrLoop, BrUsed, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Cont->GetReturnValuePin(), BrUsed->GetConditionPin());

        // Used -> L_Idx++ -> back to BrLoop
        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1380, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1560, 80);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrUsed, SetIdx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetIdx, BrLoop);

        // Free spot found! Add L_Idx to SpawnedCursedSoulSpots, add DA_Soul_Unique_Ice01..03 to SpawnedCursedSoulIDs, CursedSoulSpawnCount++
        UK2Node_VariableSet* SetLSpot = DGRBP::AddLocalVarSet(G, G, TEXT("L_Spot"), 1420, -160);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), SetLSpot->FindPin(TEXT("L_Spot")));
        DGRBP::Exec(BrUsed, SetLSpot, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* AddSpot = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1660, -160);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), AddSpot->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), AddSpot->FindPin(TEXT("NewItem")));
        DGRBP::Exec(SetLSpot, AddSpot);

        // Build soul ID: "DA_Soul_Unique_Ice0" + ((CursedSoulSpawnCount % 3) + 1)
        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("CursedSoulSpawnCount"), 1660, -320);
        UK2Node_CallFunction* Mod3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 1860, -320);
        DGRBP::Connect(GetCnt->FindPin(TEXT("CursedSoulSpawnCount")), Mod3->FindPin(TEXT("A")));
        Mod3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* Tier = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2020, -320);
        DGRBP::Connect(Mod3->GetReturnValuePin(), Tier->FindPin(TEXT("A")));
        Tier->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* TierStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2180, -320);
        DGRBP::Connect(Tier->GetReturnValuePin(), TierStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SoulId = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2340, -320);
        SoulId->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_Soul_Unique_Ice0");
        DGRBP::Connect(TierStr->GetReturnValuePin(), SoulId->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetIds = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 1920, -40);
        UK2Node_CallArrayFunction* AddId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1940, -160);
        DGRBP::Connect(GetIds->FindPin(TEXT("SpawnedCursedSoulIDs")), AddId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SoulId->GetReturnValuePin(), AddId->FindPin(TEXT("NewItem")));
        DGRBP::Exec(AddSpot, AddId);

        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2140, -40);
        DGRBP::Connect(GetCnt->FindPin(TEXT("CursedSoulSpawnCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("CursedSoulSpawnCount"), 2260, -160);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("CursedSoulSpawnCount")));
        DGRBP::Exec(AddId, SetCnt);
        DGRBP::Exec(SetCnt, Res);

        // All 8 spots full -> PendingCursedSoulQueue++ -> return -1
        UK2Node_VariableGet* GetQ = DGRBP::AddVarGet(G, TEXT("PendingCursedSoulQueue"), 760, 320);
        UK2Node_CallFunction* IncQ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 980, 320);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), IncQ->FindPin(TEXT("A")));
        IncQ->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetQ = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 1180, 260);
        DGRBP::Connect(IncQ->GetReturnValuePin(), SetQ->FindPin(TEXT("PendingCursedSoulQueue")));
        DGRBP::Exec(BrLoop, SetQ, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetQ, Res);
    }

    // 4d. FreeCursedSoulSpot(SpotIndex: int32): removes SpotIndex and pops PendingCursedSoulQueue if > 0
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("FreeCursedSoulSpot"), Entry);
        UEdGraphPin* InSpot = Entry->CreateUserDefinedPin(TEXT("SpotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetSpots = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 200, 120);
        UK2Node_CallArrayFunction* FindIdx = DGRBP::AddArrayCall(G, TEXT("Array_Find"), 440, 120);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), FindIdx->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InSpot, FindIdx->FindPin(TEXT("ItemToFind")));

        UK2Node_CallFunction* Ge0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 680, 120);
        DGRBP::Connect(FindIdx->GetReturnValuePin(), Ge0->FindPin(TEXT("A")));
        Ge0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 860, 0);
        DGRBP::Exec(Entry, BrFound);
        DGRBP::Connect(Ge0->GetReturnValuePin(), BrFound->GetConditionPin());

        UK2Node_CallArrayFunction* RemSpot = DGRBP::AddArrayCall(G, TEXT("Array_Remove"), 1100, 0);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), RemSpot->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(FindIdx->GetReturnValuePin(), RemSpot->FindPin(TEXT("IndexToRemove")));

        UK2Node_VariableGet* GetIds = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 1140, 140);
        UK2Node_CallArrayFunction* RemId = DGRBP::AddArrayCall(G, TEXT("Array_Remove"), 1380, 0);
        DGRBP::Connect(GetIds->FindPin(TEXT("SpawnedCursedSoulIDs")), RemId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(FindIdx->GetReturnValuePin(), RemId->FindPin(TEXT("IndexToRemove")));

        UK2Node_VariableGet* GetQ = DGRBP::AddVarGet(G, TEXT("PendingCursedSoulQueue"), 1600, 140);
        UK2Node_CallFunction* QGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1820, 140);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), QGt0->FindPin(TEXT("A")));
        QGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrQ = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Connect(QGt0->GetReturnValuePin(), BrQ->GetConditionPin());

        UK2Node_CallFunction* DecQ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 2200, 140);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), DecQ->FindPin(TEXT("A")));
        DecQ->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetQ = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 2380, 0);
        DGRBP::Connect(DecQ->GetReturnValuePin(), SetQ->FindPin(TEXT("PendingCursedSoulQueue")));

        UK2Node_CallFunction* SpawnNext = DGRBP::AddSelfCall(G, TEXT("TrySpawnOrQueueCursedSoul"), 2680, 0);

        DGRBP::Exec(BrFound, RemSpot, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RemSpot, RemId);
        DGRBP::Exec(RemId, BrQ);
        DGRBP::Exec(BrQ, SetQ, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetQ, SpawnNext);
    }

    // 4e. CanPlayerActivateIronWill(PlayerKey: FString) -> bool bCanActivate
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CanPlayerActivateIronWill"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 220, 40);
        DGRBP::Connect(InKey, IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 240, 140);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 480, 140);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* LPGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 720, 140);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), LPGt0->FindPin(TEXT("A")));
        LPGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 920, 120);
        DGRBP::Connect(FindLP->GetReturnValuePin(), HasLP->FindPin(TEXT("A")));
        DGRBP::Connect(LPGt0->GetReturnValuePin(), HasLP->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 240, 280);
        UK2Node_CallFunction* FindBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 480, 280);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), FindBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindBlk->FindPin(TEXT("Key")));
        UK2Node_CallFunction* IsBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 720, 280);
        DGRBP::Connect(FindBlk->GetReturnValuePin(), IsBlk->FindPin(TEXT("A")));
        DGRBP::Connect(FindBlk->FindPin(TEXT("Value")), IsBlk->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 920, 280);
        DGRBP::Connect(IsBlk->GetReturnValuePin(), NotBlk->FindPin(TEXT("A")));

        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1120, 80);
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(HasLP->GetReturnValuePin(), And1->FindPin(TEXT("B")));
        UK2Node_CallFunction* And2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, 120);
        DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(NotBlk->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1560, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(TEXT("bCanActivate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(And2->GetReturnValuePin(), OutCan);
        DGRBP::Exec(Entry, Res);
    }

    // 4f. CanPlayerSurrender(PlayerKey: FString) -> bool bCanSurrender
    //     Strictly: bInDGRGame && PlayerKey == CounterHolderPlayerId && !IsAllPlayersPassedOut()
    //               && ActivePlayerAtCounter == None && (WorldTime - CounterHolderFallTime) >= 10.0
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CanPlayerSurrender"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Can"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2400, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(TEXT("bCanSurrender"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Can"), 2180, 120)->FindPin(TEXT("L_Can")), OutCan);

        // Check bInDGRGame && PlayerKey != "" && PlayerKey == CounterHolderPlayerId && CounterHolderFallTime >= 0
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 120);
        UK2Node_VariableGet* GetHold = DGRBP::AddVarGet(G, TEXT("CounterHolderPlayerId"), 180, 180);
        UK2Node_CallFunction* EqHold = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 420, 160);
        DGRBP::Connect(InKey, EqHold->FindPin(TEXT("A")));
        DGRBP::Connect(GetHold->FindPin(TEXT("CounterHolderPlayerId")), EqHold->FindPin(TEXT("B")));
        UK2Node_CallFunction* NonEmpty = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("NotEqual_StrStr"), 420, 240);
        DGRBP::Connect(InKey, NonEmpty->FindPin(TEXT("A")));
        NonEmpty->FindPin(TEXT("B"))->DefaultValue = TEXT("");

        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 420, 320);
        DGRBP::Connect(InKey, IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 640, 140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(EqHold->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_CallFunction* A2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 820, 180);
        DGRBP::Connect(A1->GetReturnValuePin(), A2->FindPin(TEXT("A")));
        DGRBP::Connect(NonEmpty->GetReturnValuePin(), A2->FindPin(TEXT("B")));
        UK2Node_CallFunction* A3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 940, 240);
        DGRBP::Connect(A2->GetReturnValuePin(), A3->FindPin(TEXT("A")));
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), A3->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 1060, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A3->GetReturnValuePin(), Br1->GetConditionPin());
        DGRBP::Exec(Br1, Res, UEdGraphSchema_K2::PN_Else);

        // Check !IsAllPlayersPassedOut() (BlueprintPure)
        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(G, TEXT("IsAllPlayersPassedOut"), 1220, 140);
        UK2Node_IfThenElse* BrPO = DGRBP::AddBranch(G, 1480, 0);
        DGRBP::Exec(Br1, BrPO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), BrPO->GetConditionPin());
        DGRBP::Exec(BrPO, Res, UEdGraphSchema_K2::PN_Then); // AllPassedOut == true -> false!

        // Check ActivePlayerAtCounter == None (SeatController->SeatedCharacter not valid)
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 1500, 160);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1680, 160);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeat = DGRBP::AddBranch(G, 1860, 0);
        DGRBP::Exec(BrPO, BrSeat, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValSeat->GetReturnValuePin(), BrSeat->GetConditionPin());

        // Check time >= 10s
        UK2Node_VariableGet* GetFallT = DGRBP::AddVarGet(G, TEXT("CounterHolderFallTime"), 1860, 280);
        UK2Node_CallFunction* FallGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 2080, 260);
        DGRBP::Connect(GetFallT->FindPin(TEXT("CounterHolderFallTime")), FallGe0->FindPin(TEXT("A")));
        FallGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 1860, 360);
        UK2Node_CallFunction* Elap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2080, 360);
        DGRBP::Connect(NowT->GetReturnValuePin(), Elap->FindPin(TEXT("A")));
        DGRBP::Connect(GetFallT->FindPin(TEXT("CounterHolderFallTime")), Elap->FindPin(TEXT("B")));
        UK2Node_CallFunction* Ge10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 2260, 360);
        DGRBP::Connect(Elap->GetReturnValuePin(), Ge10->FindPin(TEXT("A")));
        Ge10->FindPin(TEXT("B"))->DefaultValue = TEXT("10.0");
        UK2Node_CallFunction* TimeOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2440, 300);
        DGRBP::Connect(FallGe0->GetReturnValuePin(), TimeOk->FindPin(TEXT("A")));
        DGRBP::Connect(Ge10->GetReturnValuePin(), TimeOk->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetCanTime = DGRBP::AddLocalVarSet(G, G, TEXT("L_Can"), 2160, 40);
        DGRBP::Connect(TimeOk->GetReturnValuePin(), SetCanTime->FindPin(TEXT("L_Can")));

        // If SeatController valid -> check SeatedCharacter not valid before SetCanTime
        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 1860, -140, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2080, -140);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeated = DGRBP::AddBranch(G, 2120, -60);
        DGRBP::Connect(ValCh->GetReturnValuePin(), BrSeated->GetConditionPin());

        DGRBP::Exec(BrSeat, BrSeated, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrSeat, SetCanTime, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrSeated, Res, UEdGraphSchema_K2::PN_Then); // Someone seated -> false
        DGRBP::Exec(BrSeated, SetCanTime, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetCanTime, Res);
    }

    // 4g. WakeAllDownedInPlaceAt99(): wakes all DownedInGamePlayers in place at 99% (preserving DGRPlayerAlcoholMax)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("WakeAllDownedInPlaceAt99"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 180, 120);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 120);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 620, 200, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetArr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 880, 200);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 880, 120);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1080, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1260, 0);
        DGRBP::Exec(BrGS, BrLoop, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1480, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurChar = ArrGet->FindPin(TEXT("Item"));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1480, 320);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1680, 320);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetIdx, BrLoop);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1680, 160);
        DGRBP::Connect(CurChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1860, 0);
        DGRBP::Exec(BrLoop, BrC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, SetIdx, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2080, 160);
        DGRBP::Connect(CurChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* IsInD = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 2340, 160);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsInD->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 2600, 0);
        DGRBP::Connect(IsInD->FindPin(TEXT("bIsDowned")), BrD->GetConditionPin());
        DGRBP::Exec(BrC, BrD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrD, SetIdx, UEdGraphSchema_K2::PN_Else);

        // Usable->SetCanUse(true) -> ChangeState(Walking) -> SyncDGRAlcohol(Max, Max, false)
        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2800, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2860, 0);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3140, 0);
        DGRBP::Connect(CurChar, ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3360, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 3440, 0);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

        UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 3680, 160, IntoxClass);
        DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Sync99 = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 3760, 0);
        DGRBP::Connect(CastInt->GetCastResultPin(), Sync99->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("AlcoholMax")));
        Sync99->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrD, SetCan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetCan, ChgWalk);
        DGRBP::Exec(ChgWalk, CastInt);
        DGRBP::Exec(CastInt, Sync99);
        DGRBP::Exec(Sync99, SetIdx);
        DGRBP::Exec(CastInt, SetIdx, UEdGraphSchema_K2::PN_CastFailed);

        // Clear DownedInGamePlayers, DownedFallSlotByKey, and per-player round penalty maps (SPEC.md §5.2: Victory, BustBoth, StopGame)
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1300, 500);
        UK2Node_CallArrayFunction* ClrDown = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1540, 460);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), ClrDown->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 1560, 560);
        UK2Node_CallFunction* ClrSlots = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1820, 460);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), ClrSlots->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetBlkM = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 1840, 560);
        UK2Node_CallFunction* ClrBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2100, 460);
        DGRBP::Connect(GetBlkM->FindPin(TEXT("PlayerIronWillBlockedByKey")), ClrBlk->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetIceM = DGRBP::AddVarGet(G, TEXT("PlayerIcepickCountByKey"), 2120, 560);
        UK2Node_CallFunction* ClrIce = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2380, 460);
        DGRBP::Connect(GetIceM->FindPin(TEXT("PlayerIcepickCountByKey")), ClrIce->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetPenM = DGRBP::AddVarGet(G, TEXT("PlayerRoundAlcPenaltyByKey"), 2400, 560);
        UK2Node_CallFunction* ClrPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2660, 460);
        DGRBP::Connect(GetPenM->FindPin(TEXT("PlayerRoundAlcPenaltyByKey")), ClrPen->FindPin(TEXT("TargetMap")));

        DGRBP::Exec(BrLoop, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrGS, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrDown, ClrSlots);
        DGRBP::Exec(ClrSlots, ClrBlk);
        DGRBP::Exec(ClrBlk, ClrIce);
        DGRBP::Exec(ClrIce, ClrPen);
    }

    // 4g-2. GetPlayerCurrentLP(PlayerKey: FString) -> int32 CurrentLP (pure helper for HUD)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerCurrentLP"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 200, 140);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 440, 140);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* SelLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 720, 140);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), SelLP->FindPin(TEXT("A")));
        SelLP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        DGRBP::Connect(FindLP->GetReturnValuePin(), SelLP->FindPin(TEXT("bPickA")));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 980, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutLP = Res->CreateUserDefinedPin(TEXT("CurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(SelLP->GetReturnValuePin(), OutLP);
        DGRBP::Exec(Entry, Res);
    }

    // 4h. Server_HandleActivateIronWill(RequesterPS: APlayerState*) -> bool bActivated
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleActivateIronWill"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 4200, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bActivated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 3980, 120)->FindPin(TEXT("L_Ok")), OutOk);

        // Resolve pawn via RequesterPS->GetPawn() -> Cast<APlayerCharacter>
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPawn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 540, 140, APlayerState::StaticClass());
        DGRBP::Connect(InPS, GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 740, 0);
        DGRBP::Connect(GetPawn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(BrPS, CastCh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastCh, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 1020, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_VariableSet* SetKey = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1280, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetKey->FindPin(TEXT("L_Key")));

        UK2Node_CallFunction* CanIW = DGRBP::AddSelfCall(G, TEXT("CanPlayerActivateIronWill"), 1540, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanIW->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1820, 0);
        DGRBP::Connect(CanIW->FindPin(TEXT("bCanActivate")), BrCan->GetConditionPin());
        DGRBP::Exec(CastCh, SetKey);
        DGRBP::Exec(SetKey, CanIW);
        DGRBP::Exec(CanIW, BrCan);
        DGRBP::Exec(BrCan, Res, UEdGraphSchema_K2::PN_Else);

        // Valid! CancelWipeCountdown -> remove from DownedInGamePlayers & DownedFallSlotByKey -> LP -= 1
        UEdGraphPin* KeyPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 2040, 180)->FindPin(TEXT("L_Key"));
        UK2Node_CallFunction* CancelW = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 2060, 0);

        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 2280, 180);
        UK2Node_CallArrayFunction* RemD = DGRBP::AddArrayCall(G, TEXT("Array_RemoveItem"), 2340, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), RemD->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(KeyPin, RemD->FindPin(TEXT("Item")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 2540, 180);
        UK2Node_CallFunction* RemS = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 2620, 0);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), RemS->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, RemS->FindPin(TEXT("Key")));

        // If revived player was CounterHolderPlayerId, reset CounterHolderFallTime = -1.0 (no stale surrender eligibility)
        UK2Node_VariableGet* GetHold = DGRBP::AddVarGet(G, TEXT("CounterHolderPlayerId"), 2620, -200);
        UK2Node_CallFunction* EqHold = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 2840, -200);
        DGRBP::Connect(KeyPin, EqHold->FindPin(TEXT("A")));
        DGRBP::Connect(GetHold->FindPin(TEXT("CounterHolderPlayerId")), EqHold->FindPin(TEXT("B")));
        UK2Node_VariableGet* GetCurFT = DGRBP::AddVarGet(G, TEXT("CounterHolderFallTime"), 2840, -120);
        UK2Node_CallFunction* SelFT = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 3060, -160);
        SelFT->FindPin(TEXT("A"))->DefaultValue = TEXT("-1.0");
        DGRBP::Connect(GetCurFT->FindPin(TEXT("CounterHolderFallTime")), SelFT->FindPin(TEXT("B")));
        DGRBP::Connect(EqHold->GetReturnValuePin(), SelFT->FindPin(TEXT("bPickA")));
        UK2Node_VariableSet* SetFT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 2760, -80);
        DGRBP::Connect(SelFT->GetReturnValuePin(), SetFT->FindPin(TEXT("CounterHolderFallTime")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 2820, 200);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 3040, 200);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* DecLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 3240, 200);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), DecLP->FindPin(TEXT("A")));
        DecLP->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* ClampLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 3400, 200);
        DGRBP::Connect(DecLP->GetReturnValuePin(), ClampLP->FindPin(TEXT("A")));
        ClampLP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* SetLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2900, 0);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), SetLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, SetLP->FindPin(TEXT("Key")));
        DGRBP::Connect(ClampLP->GetReturnValuePin(), SetLP->FindPin(TEXT("Value")));

        // ClearIntoxication() + UsableComponent->SetCanUse(true) + WakeInBed=false + ChangeState(Walking) in place (NO duration timer!)
        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3120, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(CastCh->GetCastResultPin(), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ClrInt = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication"), 3180, 0);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ClrInt->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 3400, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(CastCh->GetCastResultPin(), GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 3440, 0);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3680, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

        // Immediately spawn (or queue) 1 Cursed Soul in Abyss Bar + sync BattleCore->PlayerCurrentAlcohol = 0 if valid
        UK2Node_CallFunction* SpawnCS = DGRBP::AddSelfCall(G, TEXT("TrySpawnOrQueueCursedSoul"), 3920, -80);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 3920, 160);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4100, 160);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 4280, -80);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());
        UK2Node_VariableSet* SetBCAlc0 = DGRBP::AddVarSet(G, TEXT("PlayerCurrentAlcohol"), 4520, -140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetBCAlc0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetBCAlc0->FindPin(TEXT("PlayerCurrentAlcohol"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetIWC = DGRBP::AddVarGet(G, TEXT("IronWillActivationCount"), 4560, -280);
        UK2Node_CallFunction* IncIWC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4760, -280);
        DGRBP::Connect(GetIWC->FindPin(TEXT("IronWillActivationCount")), IncIWC->FindPin(TEXT("A")));
        IncIWC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIWC = DGRBP::AddVarSet(G, TEXT("IronWillActivationCount"), 4840, -80);
        DGRBP::Connect(IncIWC->GetReturnValuePin(), SetIWC->FindPin(TEXT("IronWillActivationCount")));

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 5120, -80);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(BrCan, CancelW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CancelW, RemD);
        DGRBP::Exec(RemD, RemS);
        DGRBP::Exec(RemS, SetFT);
        DGRBP::Exec(SetFT, SetLP);
        DGRBP::Exec(SetLP, ClrInt);
        DGRBP::Exec(ClrInt, SetCan);
        DGRBP::Exec(SetCan, ChgWalk);
        DGRBP::Exec(ChgWalk, SpawnCS);
        DGRBP::Exec(SpawnCS, BrBC);
        DGRBP::Exec(BrBC, SetBCAlc0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBCAlc0, SetIWC);
        DGRBP::Exec(BrBC, SetIWC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIWC, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4i. Server_HandleSurrender(RequesterPS: APlayerState*) -> bool bSurrendered
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleSurrender"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2400, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSurrendered"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 2180, 120)->FindPin(TEXT("L_Ok")), OutOk);

        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPawn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 540, 140, APlayerState::StaticClass());
        DGRBP::Connect(InPS, GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 740, 0);
        DGRBP::Connect(GetPawn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(BrPS, CastCh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastCh, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 1020, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* CanSur = DGRBP::AddSelfCall(G, TEXT("CanPlayerSurrender"), 1300, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanSur->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1580, 0);
        DGRBP::Connect(CanSur->FindPin(TEXT("bCanSurrender")), BrCan->GetConditionPin());
        DGRBP::Exec(CastCh, CanSur);
        DGRBP::Exec(CanSur, BrCan);
        DGRBP::Exec(BrCan, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SurrenderTriggerCount"), 1760, 140);
        UK2Node_CallFunction* IncSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1960, 140);
        DGRBP::Connect(GetSC->FindPin(TEXT("SurrenderTriggerCount")), IncSC->FindPin(TEXT("A")));
        IncSC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("SurrenderTriggerCount"), 1820, 0);
        DGRBP::Connect(IncSC->GetReturnValuePin(), SetSC->FindPin(TEXT("SurrenderTriggerCount")));

        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(G, TEXT("TriggerRunDefeat"), 2080, 0);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 2260, -80);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(BrCan, SetSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSC, CallDef);
        DGRBP::Exec(CallDef, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4j. ResetRunProgressPreserveMeta(): full run-vs-meta split (SPEC.md §7, AMENDMENT 1)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ResetRunProgressPreserveMeta"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CurKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        // 1. Reset shared run fields on GM (L1 R1, bHardMode=false, bLustSoulUnlocked=false, bRabbitSpawned=false, Cursed Souls cleared)
        UK2Node_VariableSet* S1 = DGRBP::AddVarSet(G, TEXT("CurrentLevel"), 200, 0);
        S1->FindPin(TEXT("CurrentLevel"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* S2 = DGRBP::AddVarSet(G, TEXT("CurrentRound"), 420, 0);
        S2->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* S3 = DGRBP::AddVarSet(G, TEXT("LevelWinCount"), 640, 0);
        S3->FindPin(TEXT("LevelWinCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* S4 = DGRBP::AddVarSet(G, TEXT("bHardMode"), 860, 0);
        S4->FindPin(TEXT("bHardMode"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S5 = DGRBP::AddVarSet(G, TEXT("bLustSoulUnlocked"), 1080, 0);
        S5->FindPin(TEXT("bLustSoulUnlocked"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S6 = DGRBP::AddVarSet(G, TEXT("bRabbitSpawned"), 1300, 0);
        S6->FindPin(TEXT("bRabbitSpawned"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S7 = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 1520, 0);
        S7->FindPin(TEXT("PendingCursedSoulQueue"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CallAct = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 1760, 0);

        UK2Node_VariableGet* GetCS = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 1800, 140);
        UK2Node_CallArrayFunction* ClrCS = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2020, 0);
        DGRBP::Connect(GetCS->FindPin(TEXT("SpawnedCursedSoulSpots")), ClrCS->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetCI = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 2060, 140);
        UK2Node_CallArrayFunction* ClrCI = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2280, 0);
        DGRBP::Connect(GetCI->FindPin(TEXT("SpawnedCursedSoulIDs")), ClrCI->FindPin(TEXT("TargetArray")));

        DGRBP::Exec(Entry, S1);
        DGRBP::Exec(S1, S2); DGRBP::Exec(S2, S3); DGRBP::Exec(S3, S4);
        DGRBP::Exec(S4, S5); DGRBP::Exec(S5, S6); DGRBP::Exec(S6, S7);
        DGRBP::Exec(S7, CallAct); DGRBP::Exec(CallAct, ClrCS); DGRBP::Exec(ClrCS, ClrCI);

        // 2. Reset DeckAndRules to starter drinks [10, 20] (clears Astarquila 120 & BoostedSpecialDrinkIDs)
        UK2Node_VariableGet* GetDeck = DGRBP::AddVarGet(G, TEXT("DeckAndRules"), 2520, 140);
        UK2Node_CallFunction* ValDeck = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2700, 140);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), ValDeck->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrDeck = DGRBP::AddBranch(G, 2880, 0);
        DGRBP::Exec(ClrCI, BrDeck);
        DGRBP::Connect(ValDeck->GetReturnValuePin(), BrDeck->GetConditionPin());

        UK2Node_CallFunction* ResetDeck = DGRBP::AddCall(G, DeckClass, TEXT("ResetToInitialDeck"), 3120, -60);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), ResetDeck->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrDeck, ResetDeck, UEdGraphSchema_K2::PN_Then);

        // 3. Reset BattleCore run fields (Fam tricks, gauge, Astarquila, hand cards, penalties)
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 3340, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3520, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 3700, 0);
        DGRBP::Exec(ResetDeck, BrBC);
        DGRBP::Exec(BrDeck, BrBC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        auto SetBCVar = [&](const TCHAR* Name, const TCHAR* Def, int32 X) {
            UK2Node_VariableSet* N = DGRBP::AddVarSet(G, Name, X, -80, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), N->FindPin(UEdGraphSchema_K2::PN_Self));
            N->FindPin(Name)->DefaultValue = Def;
            return N;
        };
        UK2Node_VariableSet* BC1 = SetBCVar(TEXT("ActiveFamTrickA"), TEXT("0"), 3940);
        UK2Node_VariableSet* BC2 = SetBCVar(TEXT("ActiveFamTrickB"), TEXT("0"), 4160);
        UK2Node_VariableSet* BC3 = SetBCVar(TEXT("FamRuleGauge"), TEXT("0"), 4380);
        UK2Node_VariableSet* BC4 = SetBCVar(TEXT("FamRuleGaugeOverflow"), TEXT("0"), 4600);
        UK2Node_VariableSet* BC5 = SetBCVar(TEXT("bAstarquilaUnlocked"), TEXT("false"), 4820);
        UK2Node_VariableSet* BC6 = SetBCVar(TEXT("RoundAlcoholMaxPenalty"), TEXT("0"), 5040);
        UK2Node_VariableSet* BC7 = SetBCVar(TEXT("IcepickUseCount"), TEXT("0"), 5260);
        UK2Node_VariableSet* BC8 = SetBCVar(TEXT("bIronWillBlockedByIcepick"), TEXT("false"), 5480);

        UK2Node_VariableGet* GetHC = DGRBP::AddVarGet(G, TEXT("HandCards"), 5680, 60, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetHC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ClrHC = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 5720, -80);
        DGRBP::Connect(GetHC->FindPin(TEXT("HandCards")), ClrHC->FindPin(TEXT("TargetArray")));

        UK2Node_CallFunction* CleanV = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 5980, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CleanV->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* BumpV = DGRBP::AddCall(G, CoreClass, TEXT("BumpTableStateRevision"), 6240, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), BumpV->FindPin(UEdGraphSchema_K2::PN_Self));

        DGRBP::Exec(BrBC, BC1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BC1, BC2); DGRBP::Exec(BC2, BC3); DGRBP::Exec(BC3, BC4);
        DGRBP::Exec(BC4, BC5); DGRBP::Exec(BC5, BC6); DGRBP::Exec(BC6, BC7);
        DGRBP::Exec(BC7, BC8); DGRBP::Exec(BC8, ClrHC); DGRBP::Exec(ClrHC, CleanV); DGRBP::Exec(CleanV, BumpV);

        // 4. Clear run-only per-player maps (preserving LiverXP, LiverLevel, HellCoins, HasPaidEntry!)
        auto ClearMapNode = [&](const TCHAR* MapName, int32 X, int32 Y) {
            UK2Node_VariableGet* GMVar = DGRBP::AddVarGet(G, MapName, X - 40, Y + 120);
            UK2Node_CallFunction* Clr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, Y);
            DGRBP::Connect(GMVar->FindPin(MapName), Clr->FindPin(TEXT("TargetMap")));
            return Clr;
        };
        UK2Node_CallFunction* CM1 = ClearMapNode(TEXT("PlayerRoundAlcPenaltyByKey"), 3960, 420);
        UK2Node_CallFunction* CM2 = ClearMapNode(TEXT("PlayerIcepickCountByKey"), 4240, 420);
        UK2Node_CallFunction* CM3 = ClearMapNode(TEXT("PlayerIronWillBlockedByKey"), 4520, 420);
        UK2Node_CallFunction* CM4 = ClearMapNode(TEXT("PlayerParticipatedRoundByKey"), 4800, 420);
        UK2Node_CallFunction* CM5 = ClearMapNode(TEXT("PlayerParticipatedWonByKey"), 5080, 420);
        UK2Node_CallFunction* CM6 = ClearMapNode(TEXT("PlayerActiveSoulsCountByKey"), 5360, 420);
        UK2Node_CallFunction* CM7 = ClearMapNode(TEXT("PlayerPendingSoulsCountByKey"), 5640, 420);
        UK2Node_CallFunction* CM8 = ClearMapNode(TEXT("PlayerCardRankByKey"), 5920, 420);

        DGRBP::Exec(BumpV, CM1);
        DGRBP::Exec(BrBC, CM1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CM1, CM2); DGRBP::Exec(CM2, CM3); DGRBP::Exec(CM3, CM4);
        DGRBP::Exec(CM4, CM5); DGRBP::Exec(CM5, CM6); DGRBP::Exec(CM6, CM7); DGRBP::Exec(CM7, CM8);

        // 5. Loop PlayerLiverXPByKey keys: restore CurrentLP & base AlcoholMax from DT_DGR_PlayerLevelStatus via CalcLiverLevelFromXP
        UK2Node_VariableGet* GetXPMap = DGRBP::AddVarGet(G, TEXT("PlayerLiverXPByKey"), 6160, 560);
        UK2Node_CallFunction* MapKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 6260, 420);
        DGRBP::Connect(GetXPMap->FindPin(TEXT("PlayerLiverXPByKey")), MapKeys->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetKeys = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 6520, 420);
        DGRBP::Connect(MapKeys->FindPin(TEXT("Keys")), SetKeys->FindPin(TEXT("L_Keys")));
        DGRBP::Exec(CM8, MapKeys);
        DGRBP::Exec(MapKeys, SetKeys);

        UK2Node_VariableGet* GetKeys = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 6760, 560);
        UK2Node_CallArrayFunction* KeysLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 6960, 560);
        DGRBP::Connect(GetKeys->FindPin(TEXT("L_Keys")), KeysLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 6960, 480);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 7160, 500);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(KeysLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrK = DGRBP::AddBranch(G, 7340, 420);
        DGRBP::Exec(SetKeys, BrK);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrK->GetConditionPin());

        UK2Node_CallArrayFunction* GetK = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 7540, 560);
        DGRBP::Connect(GetKeys->FindPin(TEXT("L_Keys")), GetK->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), GetK->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetCurK = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurKey"), 7600, 420);
        DGRBP::Connect(GetK->FindPin(TEXT("Item")), SetCurK->FindPin(TEXT("L_CurKey")));
        DGRBP::Exec(BrK, SetCurK, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* CurK = DGRBP::AddLocalVarGet(G, G, TEXT("L_CurKey"), 7800, 580)->FindPin(TEXT("L_CurKey"));
        UK2Node_CallFunction* FindXP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 7960, 580);
        DGRBP::Connect(GetXPMap->FindPin(TEXT("PlayerLiverXPByKey")), FindXP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, FindXP->FindPin(TEXT("Key")));

        UK2Node_CallFunction* CallLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 7940, 420);
        DGRBP::Connect(FindXP->FindPin(TEXT("Value")), CallLv->FindPin(TEXT("TotalXP")));
        CallLv->FindPin(TEXT("bHardMode"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetCurK, CallLv);

        // Restore PlayerCurrentLPByKey[K] = LP, PlayerAlcoholMaxByKey[K] = AlcoholMax, PlayerLiverLevelByKey[K] = Level, PlayerCardRankByKey[K] = 1
        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 8260, 560);
        UK2Node_CallFunction* SetLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8300, 420);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), SetLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetLP->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("LP")), SetLP->FindPin(TEXT("Value")));

        UK2Node_VariableGet* GetAMMap = DGRBP::AddVarGet(G, TEXT("PlayerAlcoholMaxByKey"), 8540, 560);
        UK2Node_CallFunction* SetAM = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8580, 420);
        DGRBP::Connect(GetAMMap->FindPin(TEXT("PlayerAlcoholMaxByKey")), SetAM->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetAM->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("AlcoholMax")), SetAM->FindPin(TEXT("Value")));

        UK2Node_VariableGet* GetLvMap = DGRBP::AddVarGet(G, TEXT("PlayerLiverLevelByKey"), 8820, 560);
        UK2Node_CallFunction* SetLv = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8860, 420);
        DGRBP::Connect(GetLvMap->FindPin(TEXT("PlayerLiverLevelByKey")), SetLv->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetLv->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("Level")), SetLv->FindPin(TEXT("Value")));

        UK2Node_VariableGet* GetRkMap = DGRBP::AddVarGet(G, TEXT("PlayerCardRankByKey"), 9100, 560);
        UK2Node_CallFunction* SetRk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 9140, 420);
        DGRBP::Connect(GetRkMap->FindPin(TEXT("PlayerCardRankByKey")), SetRk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetRk->FindPin(TEXT("Key")));
        SetRk->FindPin(TEXT("Value"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* IncIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 9360, 560);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), IncIdx->FindPin(TEXT("A")));
        IncIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNextIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 9460, 420);
        DGRBP::Connect(IncIdx->GetReturnValuePin(), SetNextIdx->FindPin(TEXT("L_Idx")));

        DGRBP::Exec(CallLv, SetLP);
        DGRBP::Exec(SetLP, SetAM);
        DGRBP::Exec(SetAM, SetLv);
        DGRBP::Exec(SetLv, SetRk);
        DGRBP::Exec(SetRk, SetNextIdx);
        DGRBP::Exec(SetNextIdx, BrK);

        // 6. Loop ActivePlayerCharacters: ensure L1 (0 XP) players get LP/AlcoholMax restored AND sync Intox->DGRPlayerAlcoholMax + non-combat clamp (SPEC.md §6.1, §7)
        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 7540, 1020);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7780, 1020);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 7960, 900);
        DGRBP::Exec(BrK, BrGS, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 8000, 1120, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetArr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 8260, 1120);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetPIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_PIdx"), 8260, 1020);
        UK2Node_CallFunction* LtP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 8460, 1040);
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), LtP->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LtP->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(G, 8640, 900);
        DGRBP::Exec(BrGS, BrP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(LtP->GetReturnValuePin(), BrP->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 8840, 1080);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurChar = ArrGet->FindPin(TEXT("Item"));

        UK2Node_CallFunction* IncP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 8840, 1260);
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), IncP->FindPin(TEXT("A")));
        IncP->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNextP = DGRBP::AddLocalVarSet(G, G, TEXT("L_PIdx"), 9040, 1260);
        DGRBP::Connect(IncP->GetReturnValuePin(), SetNextP->FindPin(TEXT("L_PIdx")));
        DGRBP::Exec(SetNextP, BrP);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 9060, 1080);
        DGRBP::Connect(CurChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 9240, 900);
        DGRBP::Exec(BrP, BrC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, SetNextP, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ResPK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 9460, 1080);
        DGRBP::Connect(CurChar, ResPK->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* FindAM = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 9720, 1080);
        DGRBP::Connect(GetAMMap->FindPin(TEXT("PlayerAlcoholMaxByKey")), FindAM->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResPK->FindPin(TEXT("PlayerKey")), FindAM->FindPin(TEXT("Key")));

        // BaseMax = found ? Value : 15 (L1 base from DT_DGR_PlayerLevelStatus)
        UK2Node_CallFunction* SelBaseMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 9980, 1080);
        DGRBP::Connect(FindAM->FindPin(TEXT("Value")), SelBaseMax->FindPin(TEXT("A")));
        SelBaseMax->FindPin(TEXT("B"))->DefaultValue = TEXT("15");
        DGRBP::Connect(FindAM->GetReturnValuePin(), SelBaseMax->FindPin(TEXT("bPickA")));

        // Pull true CurrentAlcohol using OLD Intox->DGRPlayerAlcoholMax BEFORE applying reduction to SelBaseMax (SPEC.md §6.1)
        UK2Node_VariableGet* GetIntP = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 9460, 960, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetIntP->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntP = DGRBP::AddCast(G, IntoxClass, 9540, 880);
        DGRBP::Connect(GetIntP->FindPin(TEXT("IntoxicationComponent")), CastIntP->GetCastSourcePin());
        UK2Node_VariableGet* GetOldMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 9760, 1000, IntoxClass);
        DGRBP::Connect(CastIntP->GetCastResultPin(), GetOldMax->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* PullAlc = DGRBP::AddSelfCall(G, TEXT("PullCurrentAlcoholFromDRG"), 9840, 880);
        DGRBP::Connect(CurChar, PullAlc->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(GetOldMax->FindPin(TEXT("DGRPlayerAlcoholMax")), PullAlc->FindPin(TEXT("AlcoholMax")));

        UK2Node_CallFunction* ApplyRed = DGRBP::AddSelfCall(G, TEXT("ApplyNonCombatAlcoholMaxReduction"), 10200, 880);
        DGRBP::Connect(CurChar, ApplyRed->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(PullAlc->FindPin(TEXT("CurrentAlcohol")), ApplyRed->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(SelBaseMax->GetReturnValuePin(), ApplyRed->FindPin(TEXT("NewAlcoholMax")));

        DGRBP::Exec(BrC, CastIntP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntP, PullAlc);
        DGRBP::Exec(PullAlc, ApplyRed);
        DGRBP::Exec(ApplyRed, SetNextP);
        DGRBP::Exec(CastIntP, SetNextP, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 4k. Server_HandleStopGame(RequesterPS: APlayerState*) -> bool bStopped
    //     Allowed only for seated player. Resets CurrentRound=1, LevelWinCount=0 on current CurrentLevel
    //     (preserves CurrentLevel, bHardMode, spent LP, Cursed Souls), clears round penalties, wakes downed at 99%, EndRoundToSideA.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStopGame"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bStopped"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 3380, 120)->FindPin(TEXT("L_Ok")), OutOk);

        // Validate bInDGRGame && IsValid(SeatController) && IsValid(SeatedCharacter) && SeatedCharacter->GetPlayerState() == RequesterPS
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 140);
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 180, 200);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 200);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 160);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(ValSeat->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A1->GetReturnValuePin(), Br1->GetConditionPin());
        DGRBP::Exec(Br1, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 900, 160, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1120, 160);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 1300, 0);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), Br2->GetConditionPin());
        DGRBP::Exec(Br2, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSeatedPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1480, 160, APawn::StaticClass());
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), GetSeatedPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1700, 160);
        DGRBP::Connect(GetSeatedPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), Br3->GetConditionPin());
        DGRBP::Exec(Br3, Res, UEdGraphSchema_K2::PN_Else);

        // Authorized seated player! CancelWipeCountdown -> CurrentRound=1, LevelWinCount=0, clear round penalties -> WakeAllDownedInPlaceAt99 -> EndRoundToSideA
        UK2Node_CallFunction* CancelW = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 2140, 0);
        UK2Node_VariableSet* SetR1 = DGRBP::AddVarSet(G, TEXT("CurrentRound"), 2380, 0);
        SetR1->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetW0 = DGRBP::AddVarSet(G, TEXT("LevelWinCount"), 2600, 0);
        SetW0->FindPin(TEXT("LevelWinCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetInG0 = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 2820, 0);
        SetInG0->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrH = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 3040, 0);
        ClrH->FindPin(TEXT("CounterHolderPlayerId"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* ClrAct = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 3300, 0);

        // Clear round penalties on GM & BattleCore (bIronWillBlockedByIcepick, IcepickUseCount, RoundAlcoholMaxPenalty, FamTricks)
        auto ClrMap = [&](const TCHAR* Name, int32 X, int32 Y) {
            UK2Node_VariableGet* MV = DGRBP::AddVarGet(G, Name, X - 40, Y + 120);
            UK2Node_CallFunction* Clr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, Y);
            DGRBP::Connect(MV->FindPin(Name), Clr->FindPin(TEXT("TargetMap")));
            return Clr;
        };
        UK2Node_CallFunction* CM1 = ClrMap(TEXT("PlayerIronWillBlockedByKey"), 2140, 420);
        UK2Node_CallFunction* CM2 = ClrMap(TEXT("PlayerIcepickCountByKey"), 2420, 420);
        UK2Node_CallFunction* CM3 = ClrMap(TEXT("PlayerRoundAlcPenaltyByKey"), 2700, 420);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 2140, 740);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2320, 740);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2500, 680);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());
        auto SetBCVar = [&](const TCHAR* Name, const TCHAR* Def, int32 X) {
            UK2Node_VariableSet* N = DGRBP::AddVarSet(G, Name, X, 640, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), N->FindPin(UEdGraphSchema_K2::PN_Self));
            N->FindPin(Name)->DefaultValue = Def;
            return N;
        };
        UK2Node_VariableSet* SB1 = SetBCVar(TEXT("RoundAlcoholMaxPenalty"), TEXT("0"), 2740);
        UK2Node_VariableSet* SB2 = SetBCVar(TEXT("IcepickUseCount"), TEXT("0"), 2960);
        UK2Node_VariableSet* SB3 = SetBCVar(TEXT("bIronWillBlockedByIcepick"), TEXT("false"), 3180);
        UK2Node_VariableSet* SB4 = SetBCVar(TEXT("ActiveFamTrickA"), TEXT("0"), 3400);
        UK2Node_VariableSet* SB5 = SetBCVar(TEXT("ActiveFamTrickB"), TEXT("0"), 3620);
        UK2Node_VariableSet* SB6 = SetBCVar(TEXT("FamRuleGauge"), TEXT("0"), 3840);
        UK2Node_VariableSet* SB7 = SetBCVar(TEXT("FamRuleGaugeOverflow"), TEXT("0"), 4060);
        UK2Node_CallFunction* CleanBC = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 4300, 640);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CleanBC->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Wake99 = DGRBP::AddSelfCall(G, TEXT("WakeAllDownedInPlaceAt99"), 4600, 420);
        UK2Node_CallFunction* EndSideA = DGRBP::AddSelfCall(G, TEXT("EndRoundToSideA"), 4880, 420);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("StopGameTriggerCount"), 4880, 560);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5080, 560);
        DGRBP::Connect(GetCnt->FindPin(TEXT("StopGameTriggerCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("StopGameTriggerCount"), 5160, 420);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("StopGameTriggerCount")));

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 5420, 420);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(Br3, CancelW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CancelW, SetR1);
        DGRBP::Exec(SetR1, SetW0);
        DGRBP::Exec(SetW0, SetInG0);
        DGRBP::Exec(SetInG0, ClrH);
        DGRBP::Exec(ClrH, ClrAct);
        DGRBP::Exec(ClrAct, CM1);
        DGRBP::Exec(CM1, CM2);
        DGRBP::Exec(CM2, CM3);
        DGRBP::Exec(CM3, BrBC);
        DGRBP::Exec(BrBC, SB1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SB1, SB2); DGRBP::Exec(SB2, SB3); DGRBP::Exec(SB3, SB4);
        DGRBP::Exec(SB4, SB5); DGRBP::Exec(SB5, SB6); DGRBP::Exec(SB6, SB7);
        DGRBP::Exec(SB7, CleanBC);
        DGRBP::Exec(CleanBC, Wake99);
        DGRBP::Exec(BrBC, Wake99, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(Wake99, EndSideA);
        DGRBP::Exec(EndSideA, SetCnt);
        DGRBP::Exec(SetCnt, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4l. HandleThirdCoolOffSelfDestruct(TargetChar: APlayerCharacter*):
    //     Sets PlayerIronWillBlockedByKey[key] = true, PlayerIcepickCountByKey[key] = 3,
    //     calls BustPlayerInGame(TargetChar, key), plays Femme voice BATTLE_TRICK_COOLDOWN_030, increments ThirdCoolOffVoiceCount.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HandleThirdCoolOffSelfDestruct"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 580, 0);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 820, 140);
        UK2Node_CallFunction* SetBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 880, 0);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), SetBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetBlk->FindPin(TEXT("Key")));
        SetBlk->FindPin(TEXT("Value"))->DefaultValue = TEXT("true");

        UK2Node_VariableGet* GetIceMap = DGRBP::AddVarGet(G, TEXT("PlayerIcepickCountByKey"), 1120, 140);
        UK2Node_CallFunction* SetIce = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1180, 0);
        DGRBP::Connect(GetIceMap->FindPin(TEXT("PlayerIcepickCountByKey")), SetIce->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetIce->FindPin(TEXT("Key")));
        SetIce->FindPin(TEXT("Value"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* CallBust = DGRBP::AddSelfCall(G, TEXT("BustPlayerInGame"), 1480, 0);
        DGRBP::Connect(InChar, CallBust->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CallBust->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableGet* GetVC = DGRBP::AddVarGet(G, TEXT("ThirdCoolOffVoiceCount"), 1760, 140);
        UK2Node_CallFunction* IncVC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1960, 140);
        DGRBP::Connect(GetVC->FindPin(TEXT("ThirdCoolOffVoiceCount")), IncVC->FindPin(TEXT("A")));
        IncVC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetVC = DGRBP::AddVarSet(G, TEXT("ThirdCoolOffVoiceCount"), 1820, 0);
        DGRBP::Connect(IncVC->GetReturnValuePin(), SetVC->FindPin(TEXT("ThirdCoolOffVoiceCount")));

        UK2Node_CallFunction* CallSpeak = DGRBP::AddSelfCall(G, TEXT("Multicast_FemmeSpeak"), 2120, 0);
        CallSpeak->FindPin(TEXT("LocRowName"))->DefaultValue = TEXT("BATTLE_TRICK_COOLDOWN_030");
        CallSpeak->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_03");
        CallSpeak->FindPin(TEXT("Duration"))->DefaultValue = TEXT("3.5");

        DGRBP::Exec(BrC, SetBlk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBlk, SetIce);
        DGRBP::Exec(SetIce, CallBust);
        DGRBP::Exec(CallBust, SetVC);
        DGRBP::Exec(SetVC, CallSpeak);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // 4m. Hook ResetRunProgressPreserveMeta() into TriggerRunDefeat() right after CancelWipeCountdown
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(GMBP, TEXT("TriggerRunDefeat"), Entry);
        if (!G || !Entry) {
            OutErr = TEXT("TriggerRunDefeat graph missing on BP_DGR_GameManager");
            return false;
        }
        UK2Node_CallFunction* CancelNode = nullptr;
        for (UEdGraphNode* N : G->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("CancelWipeCountdown")) {
                    CancelNode = Call;
                    break;
                }
            }
        }
        if (!CancelNode) {
            OutErr = TEXT("CancelWipeCountdown not found in TriggerRunDefeat");
            return false;
        }
        UEdGraphPin* CancelThen = CancelNode->FindPin(UEdGraphSchema_K2::PN_Then);
        TArray<UEdGraphPin*> NextPins = CancelThen->LinkedTo;
        CancelThen->BreakAllPinLinks();

        UK2Node_CallFunction* CallReset = DGRBP::AddSelfCall(G, TEXT("ResetRunProgressPreserveMeta"), 320, -140);
        DGRBP::Exec(CancelNode, CallReset);
        for (UEdGraphPin* P : NextPins) {
            DGRBP::Connect(CallReset->FindPin(UEdGraphSchema_K2::PN_Then), P);
        }
    }

    // 4n. Hook HandleBattleRoundEnded (Outcome == 2 Victory): wake downed teammates at 99% & clear round penalties
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
        UK2Node_CallFunction* EndNode = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("EndRoundToSideA") && Call->NodePosY > 4700 && Call->NodePosY < 5300) {
                    EndNode = Call;
                    break;
                }
            }
        }
        if (EndNode) {
            UEdGraphPin* ExecIn = EndNode->FindPin(UEdGraphSchema_K2::PN_Execute);
            TArray<UEdGraphPin*> PrevPins = ExecIn->LinkedTo;
            ExecIn->BreakAllPinLinks();

            UK2Node_CallFunction* Wake99 = DGRBP::AddSelfCall(EG, TEXT("WakeAllDownedInPlaceAt99"), 2360, 4760);
            for (UEdGraphPin* P : PrevPins) {
                DGRBP::Connect(P, Wake99->FindPin(UEdGraphSchema_K2::PN_Execute));
            }
            DGRBP::Exec(Wake99, EndNode);
        }
    }

    // 4o. Wire repeating 0.25s Authority timer for TickFemmeIdleSobering in InitSession6Systems (after PrintS6)
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
        UK2Node_CustomEvent* EvSoberTick = DGRBP::AddCustomEvent(EG, TEXT("TickFemmeIdleSoberingTimer"), 0, 0, 7200);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

        UK2Node_CallFunction* CallTick = DGRBP::AddSelfCall(EG, TEXT("TickFemmeIdleSobering"), 340, 7200);
        CallTick->FindPin(TEXT("DeltaSeconds"))->DefaultValue = TEXT("0.25");
        DGRBP::Exec(EvSoberTick, CallTick);

        UK2Node_CallFunction* PrintS6 = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("PrintString")) {
                    if (UEdGraphPin* SP = Call->FindPin(TEXT("InString"))) {
                        if (SP->DefaultValue.Contains(TEXT("Session 6 BattleCore"))) {
                            PrintS6 = Call;
                            break;
                        }
                    }
                }
            }
        }
        if (PrintS6) {
            UK2Node_CallFunction* StartTimer = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 4460, 4400);
            UK2Node_Self* SelfN = DGRBP::SpawnNode<UK2Node_Self>(EG, 4280, 4540);
            SelfN->AllocateDefaultPins();
            DGRBP::Connect(SelfN->FindPin(UEdGraphSchema_K2::PN_Self), StartTimer->FindPin(TEXT("Object")));
            StartTimer->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TickFemmeIdleSoberingTimer");
            StartTimer->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
            StartTimer->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
            DGRBP::Exec(PrintS6, StartTimer);
        }
    }

    // 4p. Hook OnPlayerSeatedAtCounter(SeatedChar): pull DRG intoxication into BattleCore->PlayerCurrentAlcohol (SPEC.md §6.1)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(GMBP, TEXT("OnPlayerSeatedAtCounter"), Entry);
        if (G && Entry) {
            UEdGraphPin* InChar = Entry->FindPin(TEXT("SeatedChar"));
            UK2Node_VariableSet* ResetFallT = nullptr;
            for (UEdGraphNode* N : G->Nodes) {
                if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
                    if (VS->GetVarName() == TEXT("CounterHolderFallTime")) {
                        ResetFallT = VS;
                        break;
                    }
                }
            }
            if (InChar && ResetFallT) {
                UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1400, 160);
                UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1580, 160);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 1760, 0);
                DGRBP::Exec(ResetFallT, BrBC);
                DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

                UK2Node_CallFunction* GetEffM = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 2000, -40);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetEffM->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_CallFunction* PullAlc = DGRBP::AddSelfCall(G, TEXT("PullCurrentAlcoholFromDRG"), 2340, -40);
                DGRBP::Connect(InChar, PullAlc->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(GetEffM->FindPin(TEXT("MaxAlc")), PullAlc->FindPin(TEXT("AlcoholMax")));
                UK2Node_VariableSet* SetPAlc = DGRBP::AddVarSet(G, TEXT("PlayerCurrentAlcohol"), 2680, -40, CoreClass);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetPAlc->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(PullAlc->FindPin(TEXT("CurrentAlcohol")), SetPAlc->FindPin(TEXT("PlayerCurrentAlcohol")));

                DGRBP::Exec(BrBC, GetEffM, UEdGraphSchema_K2::PN_Then);
                DGRBP::Exec(GetEffM, PullAlc);
                DGRBP::Exec(PullAlc, SetPAlc);
            }
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    return true;
}

// ============================================================================
// 5. Hook BP_DGR_BattleCore to BP_DGR_GameManager:
//    - NotifyCounterAction() on StartBattleRound, RerollBoard, PlayBoard, UseTrickCard, SubmitPlayerGlassChoice
//    - 3rd Cool Off -> GM->HandleThirdCoolOffSelfDestruct(ActiveDrinkerChar)
//    - BustBoth -> ClearIntoxication() + GM->WakeAllDownedInPlaceAt99()
//    - BustPlayer -> GM->BustPlayerInGame(ActiveDrinkerChar, ResolvePlayerKeyForChar)
// ============================================================================
inline bool HookBattleCoreForSession7(UBlueprint* BattleCoreBP, UBlueprint* GMBP, FString& OutErr) {
    if (!BattleCoreBP || !GMBP || !GMBP->GeneratedClass) {
        OutErr = TEXT("Null BattleCoreBP or GMBP in HookBattleCoreForSession7");
        return false;
    }
    UClass* GMClass = GMBP->GeneratedClass;

    // 5a. Prepend GM->NotifyCounterAction() on valid counter action functions
    const TCHAR* ActionFuncs[] = {
        TEXT("StartBattleRound"),
        TEXT("RerollBoard"),
        TEXT("PlayBoard"),
        TEXT("UseTrickCard"),
        TEXT("SubmitPlayerGlassChoice")
    };
    for (const TCHAR* FnName : ActionFuncs) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(BattleCoreBP, FnName, Entry);
        if (!G || !Entry) continue;
        UEdGraphPin* EntryThen = Entry->FindPin(UEdGraphSchema_K2::PN_Then);
        if (!EntryThen || EntryThen->LinkedTo.Num() == 0) continue;
        TArray<UEdGraphPin*> NextPins = EntryThen->LinkedTo;
        EntryThen->BreakAllPinLinks();

        UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), -200, -240);
        UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), -20, -240);
        DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, 160, -320);
        DGRBP::Exec(Entry, BrGM);
        DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

        UK2Node_CallFunction* Notify = DGRBP::AddCall(G, GMClass, TEXT("NotifyCounterAction"), 400, -360);
        DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), Notify->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrGM, Notify, UEdGraphSchema_K2::PN_Then);

        for (UEdGraphPin* P : NextPins) {
            DGRBP::Connect(Notify->FindPin(UEdGraphSchema_K2::PN_Then), P);
            DGRBP::Connect(BrGM->FindPin(UEdGraphSchema_K2::PN_Else), P);
        }
    }

    // 5b. Hook 3rd Cool Off in UseTrickCard: right after bIronWillBlockedByIcepick = true, call GM->HandleThirdCoolOffSelfDestruct(ActiveDrinkerChar)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(BattleCoreBP, TEXT("UseTrickCard"), Entry);
        if (G) {
            UK2Node_VariableSet* SetBlkNode = nullptr;
            for (UEdGraphNode* N : G->Nodes) {
                if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
                    if (VS->GetVarName() == TEXT("bIronWillBlockedByIcepick")) {
                        SetBlkNode = VS;
                        break;
                    }
                }
            }
            if (SetBlkNode) {
                UEdGraphPin* ThenPin = SetBlkNode->FindPin(UEdGraphSchema_K2::PN_Then);
                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                ThenPin->BreakAllPinLinks();

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 1840, 1180);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2040, 1180);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, 2220, 1140);
                DGRBP::Exec(SetBlkNode, BrGM);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 2420, 1260);
                UK2Node_CallFunction* Call3rd = DGRBP::AddCall(G, GMClass, TEXT("HandleThirdCoolOffSelfDestruct"), 2480, 1100);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), Call3rd->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), Call3rd->FindPin(TEXT("TargetChar")));
                DGRBP::Exec(BrGM, Call3rd, UEdGraphSchema_K2::PN_Then);

                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(Call3rd->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrGM->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            }

            // 5b-2. Hook Card 0003 1st/2nd use in UseTrickCard:
            //       - Immediate bust (SetOutB: LastRoundOutcome == 3, NodePosY > 1400) -> GM->BustPlayerInGame
            //       - Non-bust (BrBust Else, NodePosX == 4040 && NodePosY == 1540) -> GM->SyncPlayerIntoxication
            UK2Node_VariableSet* SetCoolBust = nullptr;
            UK2Node_IfThenElse* BrCoolBust = nullptr;
            for (UEdGraphNode* N : G->Nodes) {
                if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
                    if (VS->GetVarName() == TEXT("LastRoundOutcome") && VS->NodePosY > 1400 && VS->NodePosY < 1700) {
                        if (UEdGraphPin* VP = VS->FindPin(TEXT("LastRoundOutcome"))) {
                            if (VP->DefaultValue == TEXT("3")) SetCoolBust = VS;
                        }
                    }
                } else if (UK2Node_IfThenElse* Br = Cast<UK2Node_IfThenElse>(N)) {
                    if (Br->NodePosX == 4040 && Br->NodePosY == 1540) BrCoolBust = Br;
                }
            }
            if (SetCoolBust) {
                UEdGraphPin* ThenPin = SetCoolBust->FindPin(UEdGraphSchema_K2::PN_Then);
                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                ThenPin->BreakAllPinLinks();

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 4280, 1740);
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 4280, 1800);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4480, 1740);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4480, 1800);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_CallFunction* BothV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4680, 1760);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BothV->FindPin(TEXT("A")));
                DGRBP::Connect(ValCh->GetReturnValuePin(), BothV->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrB = DGRBP::AddBranch(G, 4860, 1680);
                DGRBP::Exec(SetCoolBust, BrB);
                DGRBP::Connect(BothV->GetReturnValuePin(), BrB->GetConditionPin());

                UK2Node_CallFunction* ResK = DGRBP::AddCall(G, GMClass, TEXT("ResolvePlayerKeyForChar"), 5080, 1760);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ResK->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ResK->FindPin(TEXT("TargetChar")));
                UK2Node_CallFunction* BustCall = DGRBP::AddCall(G, GMClass, TEXT("BustPlayerInGame"), 5340, 1660);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), BustCall->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), BustCall->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), BustCall->FindPin(TEXT("PlayerKey")));
                DGRBP::Exec(BrB, BustCall, UEdGraphSchema_K2::PN_Then);
                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(BustCall->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrB->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            }
            if (BrCoolBust) {
                UEdGraphPin* ElsePin = BrCoolBust->FindPin(UEdGraphSchema_K2::PN_Else);
                TArray<UEdGraphPin*> NextPins = ElsePin->LinkedTo;
                ElsePin->BreakAllPinLinks();

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 4280, 1980);
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 4280, 2040);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4480, 1980);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4480, 2040);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_CallFunction* BothV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4680, 2000);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BothV->FindPin(TEXT("A")));
                DGRBP::Connect(ValCh->GetReturnValuePin(), BothV->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrS = DGRBP::AddBranch(G, 4860, 1920);
                DGRBP::Exec(BrCoolBust, BrS, UEdGraphSchema_K2::PN_Else);
                DGRBP::Connect(BothV->GetReturnValuePin(), BrS->GetConditionPin());

                UK2Node_CallFunction* GetEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 5080, 1900);
                UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), 5080, 2040);
                UK2Node_CallFunction* SyncCall = DGRBP::AddCall(G, GMClass, TEXT("SyncPlayerIntoxication"), 5380, 1900);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), SyncCall->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), SyncCall->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(GetPA->FindPin(TEXT("PlayerCurrentAlcohol")), SyncCall->FindPin(TEXT("CurrentAlcohol")));
                DGRBP::Connect(GetEM->FindPin(TEXT("MaxAlc")), SyncCall->FindPin(TEXT("AlcoholMax")));
                SyncCall->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

                DGRBP::Exec(BrS, GetEM, UEdGraphSchema_K2::PN_Then);
                DGRBP::Exec(GetEM, SyncCall);
                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(SyncCall->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrS->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            }
        }
    }

    // 5c. Hook BustBoth (LastRoundOutcome == 1) & BustPlayer (LastRoundOutcome == 3) in ExecuteCheerAndResolve
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(BattleCoreBP, TEXT("ExecuteCheerAndResolve"), Entry);
        if (G) {
            UK2Node_VariableSet* SetDrawOut = nullptr;
            UK2Node_VariableSet* SetWinOut = nullptr;
            UK2Node_VariableSet* SetBustOut = nullptr;
            TArray<UK2Node_CallFunction*> PostCheerNodes;
            for (UEdGraphNode* N : G->Nodes) {
                if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
                    if (VS->GetVarName() == TEXT("LastRoundOutcome")) {
                        if (UEdGraphPin* VP = VS->FindPin(TEXT("LastRoundOutcome"))) {
                            if (VP->DefaultValue == TEXT("1")) SetDrawOut = VS;
                            else if (VP->DefaultValue == TEXT("2")) SetWinOut = VS;
                            else if (VP->DefaultValue == TEXT("3")) SetBustOut = VS;
                        }
                    }
                } else if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                    if (Call->FunctionReference.GetMemberName() == TEXT("RunPostCheerPhases")) {
                        PostCheerNodes.Add(Call);
                    }
                }
            }
            auto InjectSyncNonBustAfter = [&](UEdGraphNode* AnchorNode, int32 BaseX, int32 BaseY) {
                if (!AnchorNode) return;
                UEdGraphPin* ThenPin = AnchorNode->FindPin(UEdGraphSchema_K2::PN_Then);
                if (!ThenPin) return;
                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                ThenPin->BreakAllPinLinks();

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), BaseX, BaseY + 100);
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), BaseX, BaseY + 160);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), BaseX + 200, BaseY + 100);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), BaseX + 200, BaseY + 160);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_CallFunction* BothV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), BaseX + 400, BaseY + 120);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BothV->FindPin(TEXT("A")));
                DGRBP::Connect(ValCh->GetReturnValuePin(), BothV->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrS = DGRBP::AddBranch(G, BaseX + 580, BaseY);
                DGRBP::Exec(AnchorNode, BrS);
                DGRBP::Connect(BothV->GetReturnValuePin(), BrS->GetConditionPin());

                UK2Node_CallFunction* GetEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), BaseX + 820, BaseY - 20);
                UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), BaseX + 820, BaseY + 120);
                UK2Node_CallFunction* SyncCall = DGRBP::AddCall(G, GMClass, TEXT("SyncPlayerIntoxication"), BaseX + 1120, BaseY - 20);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), SyncCall->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), SyncCall->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(GetPA->FindPin(TEXT("PlayerCurrentAlcohol")), SyncCall->FindPin(TEXT("CurrentAlcohol")));
                DGRBP::Connect(GetEM->FindPin(TEXT("MaxAlc")), SyncCall->FindPin(TEXT("AlcoholMax")));
                SyncCall->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

                DGRBP::Exec(BrS, GetEM, UEdGraphSchema_K2::PN_Then);
                DGRBP::Exec(GetEM, SyncCall);
                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(SyncCall->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrS->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            };
            InjectSyncNonBustAfter(SetWinOut, 5120, 2600);
            int32 PostIdx = 0;
            for (UK2Node_CallFunction* PostNode : PostCheerNodes) {
                const int32 BaseY = 2720 + PostIdx * 360;
                PostIdx++;
                UEdGraphPin* ExecIn = PostNode->FindPin(UEdGraphSchema_K2::PN_Execute);
                TArray<UEdGraphPin*> PrevPins = ExecIn->LinkedTo;
                ExecIn->BreakAllPinLinks();

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 2240, BaseY);
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 2240, BaseY + 60);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, BaseY);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, BaseY + 60);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_CallFunction* BothV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2640, BaseY + 20);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BothV->FindPin(TEXT("A")));
                DGRBP::Connect(ValCh->GetReturnValuePin(), BothV->FindPin(TEXT("B")));
                UK2Node_IfThenElse* BrS = DGRBP::AddBranch(G, 2820, BaseY - 80);
                for (UEdGraphPin* P : PrevPins) {
                    DGRBP::Connect(P, BrS->FindPin(UEdGraphSchema_K2::PN_Execute));
                }
                DGRBP::Connect(BothV->GetReturnValuePin(), BrS->GetConditionPin());

                UK2Node_CallFunction* GetEM = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 3060, BaseY - 100);
                UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), 3060, BaseY + 40);
                UK2Node_CallFunction* SyncCall = DGRBP::AddCall(G, GMClass, TEXT("SyncPlayerIntoxication"), 3360, BaseY - 100);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), SyncCall->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), SyncCall->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(GetPA->FindPin(TEXT("PlayerCurrentAlcohol")), SyncCall->FindPin(TEXT("CurrentAlcohol")));
                DGRBP::Connect(GetEM->FindPin(TEXT("MaxAlc")), SyncCall->FindPin(TEXT("AlcoholMax")));
                SyncCall->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

                DGRBP::Exec(BrS, GetEM, UEdGraphSchema_K2::PN_Then);
                DGRBP::Exec(GetEM, SyncCall);
                DGRBP::Exec(SyncCall, PostNode);
                DGRBP::Exec(BrS, PostNode, UEdGraphSchema_K2::PN_Else);
            }
            if (SetDrawOut) {
                UEdGraphPin* ThenPin = SetDrawOut->FindPin(UEdGraphSchema_K2::PN_Then);
                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                ThenPin->BreakAllPinLinks();

                // BustBoth: ClearIntoxication() on ActiveDrinkerChar + GM->WakeAllDownedInPlaceAt99()
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 3500, 1180);
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3700, 1180);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrCh = DGRBP::AddBranch(G, 3880, 1140);
                DGRBP::Exec(SetDrawOut, BrCh);
                DGRBP::Connect(ValCh->GetReturnValuePin(), BrCh->GetConditionPin());

                UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 4060, 1260, APlayerCharacter::StaticClass());
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_CallFunction* ClrInt = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication"), 4140, 1100);
                DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ClrInt->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Exec(BrCh, ClrInt, UEdGraphSchema_K2::PN_Then);

                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 4380, 1260);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4560, 1260);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrGM = DGRBP::AddBranch(G, 4740, 1140);
                DGRBP::Exec(ClrInt, BrGM);
                DGRBP::Exec(BrCh, BrGM, UEdGraphSchema_K2::PN_Else);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BrGM->GetConditionPin());

                UK2Node_CallFunction* Wake99 = DGRBP::AddCall(G, GMClass, TEXT("WakeAllDownedInPlaceAt99"), 4980, 1100);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), Wake99->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Exec(BrGM, Wake99, UEdGraphSchema_K2::PN_Then);

                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(Wake99->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrGM->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            }
            if (SetBustOut) {
                UEdGraphPin* ThenPin = SetBustOut->FindPin(UEdGraphSchema_K2::PN_Then);
                TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
                ThenPin->BreakAllPinLinks();

                // BustPlayer: if IsValid(OwnerGameManager) && IsValid(ActiveDrinkerChar) -> GM->BustPlayerInGame(ActiveDrinkerChar, ResolvePlayerKey)
                UK2Node_VariableGet* GetGM = DGRBP::AddVarGet(G, TEXT("OwnerGameManager"), 2240, 2320);
                UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 2240, 2380);
                UK2Node_CallFunction* ValGM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, 2320);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ValGM->FindPin(TEXT("Object")));
                UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, 2380);
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ValCh->FindPin(TEXT("Object")));
                UK2Node_CallFunction* BothV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2640, 2340);
                DGRBP::Connect(ValGM->GetReturnValuePin(), BothV->FindPin(TEXT("A")));
                DGRBP::Connect(ValCh->GetReturnValuePin(), BothV->FindPin(TEXT("B")));

                UK2Node_IfThenElse* BrB = DGRBP::AddBranch(G, 2820, 2240);
                DGRBP::Exec(SetBustOut, BrB);
                DGRBP::Connect(BothV->GetReturnValuePin(), BrB->GetConditionPin());

                UK2Node_CallFunction* ResK = DGRBP::AddCall(G, GMClass, TEXT("ResolvePlayerKeyForChar"), 3060, 2200);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), ResK->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), ResK->FindPin(TEXT("TargetChar")));

                UK2Node_CallFunction* BustCall = DGRBP::AddCall(G, GMClass, TEXT("BustPlayerInGame"), 3360, 2200);
                DGRBP::Connect(GetGM->FindPin(TEXT("OwnerGameManager")), BustCall->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(GetCh->FindPin(TEXT("ActiveDrinkerChar")), BustCall->FindPin(TEXT("TargetChar")));
                DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), BustCall->FindPin(TEXT("PlayerKey")));

                DGRBP::Exec(BrB, BustCall, UEdGraphSchema_K2::PN_Then);
                for (UEdGraphPin* P : NextPins) {
                    DGRBP::Connect(BustCall->FindPin(UEdGraphSchema_K2::PN_Then), P);
                    DGRBP::Connect(BrB->FindPin(UEdGraphSchema_K2::PN_Else), P);
                }
            }
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BattleCoreBP, OutErr)) return false;
    return true;
}

// ============================================================================
// 6. Wire runtime HUD lifecycle on BP_DGR_PlayerBridge & GM RepNotify handlers:
//    - BP_DGR_PlayerBridge: IronWillHUDWidget, SurrenderHUDWidget, RefreshLocalSession7HUDs()
//      (lazily creates both widgets on local PlayerController + AddToViewport(50/51), sets OwningBridge,
//       queries GM->CanPlayerActivateIronWill / GetPlayerCurrentLP / bWipeCountdownActive / WipeCountdownRemaining /
//       CanPlayerSurrender, calls RefreshIronWillState & RefreshSurrenderState)
//    - Starts 0.25s repeating timer on BP_DGR_PlayerBridge BeginPlay
//    - Wires GM::OnRep_DownedInGamePlayers and GM::OnRep_bWipeCountdownActive to invoke RefreshLocalSession7HUDs
// ============================================================================
inline bool WirePlayerBridgeSession7HUDs(UBlueprint* BridgeBP, UBlueprint* GMBP,
                                         UWidgetBlueprint* IronWillHUD, UWidgetBlueprint* SurrenderHUD,
                                         FString& OutErr) {
    if (!BridgeBP || !GMBP || !IronWillHUD || !SurrenderHUD ||
        !BridgeBP->GeneratedClass || !GMBP->GeneratedClass ||
        !IronWillHUD->GeneratedClass || !SurrenderHUD->GeneratedClass) {
        OutErr = TEXT("Null Blueprint passed to WirePlayerBridgeSession7HUDs");
        return false;
    }
    UClass* GMClass = GMBP->GeneratedClass;
    UClass* IWClass = IronWillHUD->GeneratedClass;
    UClass* SurClass = SurrenderHUD->GeneratedClass;

    DGRBP::AddVariable(BridgeBP, TEXT("IronWillHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, IWClass));
    DGRBP::AddVariable(BridgeBP, TEXT("SurrenderHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SurClass));
    DGRBP::AddVariable(BridgeBP, TEXT("bWasSession7HudCursorActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    // Owner-replicated RepNotify HUD state pushed by GM Authority (zero client reads of unreplicated TMaps, SPEC.md §7, §8.1)
    DGRBP::AddVariable(BridgeBP, TEXT("bRepCanActivateIronWill"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BridgeBP, TEXT("RepCurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BridgeBP, TEXT("bRepCanSurrender"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    if (!DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr)) return false;

    // 6a. RefreshLocalSession7HUDs() on BP_DGR_PlayerBridge (reads ONLY replicated Bridge & GM fields)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BridgeBP, TEXT("RefreshLocalSession7HUDs"), Entry);

        // Guard: Owner -> Cast<APlayerController> -> IsLocalController()
        UK2Node_CallFunction* GetOwn = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 180, 140);
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, APlayerController::StaticClass(), 380, 0);
        DGRBP::Connect(GetOwn->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(Entry, CastPC);

        UK2Node_CallFunction* IsLoc = DGRBP::AddCall(G, AController::StaticClass(), TEXT("IsLocalController"), 640, 140);
        DGRBP::Connect(CastPC->GetCastResultPin(), IsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(G, 860, 0);
        DGRBP::Exec(CastPC, BrLoc);
        DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

        // Lazily create IronWillHUDWidget if not valid
        UK2Node_VariableGet* GetIW = DGRBP::AddVarGet(G, TEXT("IronWillHUDWidget"), 1060, 160);
        UK2Node_CallFunction* ValIW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1260, 160);
        DGRBP::Connect(GetIW->FindPin(TEXT("IronWillHUDWidget")), ValIW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrIW = DGRBP::AddBranch(G, 1440, 0);
        DGRBP::Exec(BrLoc, BrIW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValIW->GetReturnValuePin(), BrIW->GetConditionPin());

        UK2Node_CallFunction* CreateIW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 1680, -140);
        CreateIW->FindPin(TEXT("WidgetType"))->DefaultObject = IWClass;
        DGRBP::Connect(CastPC->GetCastResultPin(), CreateIW->FindPin(TEXT("OwningPlayer")));
        UK2Node_DynamicCast* CastIW = DGRBP::AddCast(G, IWClass, 1980, -140);
        DGRBP::Connect(CreateIW->GetReturnValuePin(), CastIW->GetCastSourcePin());
        UK2Node_VariableSet* SetIW = DGRBP::AddVarSet(G, TEXT("IronWillHUDWidget"), 2260, -140);
        DGRBP::Connect(CastIW->GetCastResultPin(), SetIW->FindPin(TEXT("IronWillHUDWidget")));
        UK2Node_Self* SelfN1 = DGRBP::SpawnNode<UK2Node_Self>(G, 2480, -240);
        SelfN1->AllocateDefaultPins();
        UK2Node_VariableSet* SetIWBr = DGRBP::AddVarSet(G, TEXT("OwningBridge"), 2540, -140, IWClass);
        DGRBP::Connect(CastIW->GetCastResultPin(), SetIWBr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfN1->FindPin(UEdGraphSchema_K2::PN_Self), SetIWBr->FindPin(TEXT("OwningBridge")));
        UK2Node_CallFunction* AddIW = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("AddToViewport"), 2820, -140);
        DGRBP::Connect(CastIW->GetCastResultPin(), AddIW->FindPin(UEdGraphSchema_K2::PN_Self));
        AddIW->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("50");

        DGRBP::Exec(BrIW, CreateIW, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CreateIW, CastIW);
        DGRBP::Exec(CastIW, SetIW);
        DGRBP::Exec(SetIW, SetIWBr);
        DGRBP::Exec(SetIWBr, AddIW);

        // Lazily create SurrenderHUDWidget if not valid
        UK2Node_VariableGet* GetSur = DGRBP::AddVarGet(G, TEXT("SurrenderHUDWidget"), 2900, 160);
        UK2Node_CallFunction* ValSur = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3100, 160);
        DGRBP::Connect(GetSur->FindPin(TEXT("SurrenderHUDWidget")), ValSur->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSur = DGRBP::AddBranch(G, 3280, 0);
        DGRBP::Exec(BrIW, BrSur, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddIW, BrSur);
        DGRBP::Exec(CastIW, BrSur, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Connect(ValSur->GetReturnValuePin(), BrSur->GetConditionPin());

        UK2Node_CallFunction* CreateSur = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 3520, -140);
        CreateSur->FindPin(TEXT("WidgetType"))->DefaultObject = SurClass;
        DGRBP::Connect(CastPC->GetCastResultPin(), CreateSur->FindPin(TEXT("OwningPlayer")));
        UK2Node_DynamicCast* CastSur = DGRBP::AddCast(G, SurClass, 3820, -140);
        DGRBP::Connect(CreateSur->GetReturnValuePin(), CastSur->GetCastSourcePin());
        UK2Node_VariableSet* SetSur = DGRBP::AddVarSet(G, TEXT("SurrenderHUDWidget"), 4100, -140);
        DGRBP::Connect(CastSur->GetCastResultPin(), SetSur->FindPin(TEXT("SurrenderHUDWidget")));
        UK2Node_Self* SelfN2 = DGRBP::SpawnNode<UK2Node_Self>(G, 4320, -240);
        SelfN2->AllocateDefaultPins();
        UK2Node_VariableSet* SetSurBr = DGRBP::AddVarSet(G, TEXT("OwningBridge"), 4380, -140, SurClass);
        DGRBP::Connect(CastSur->GetCastResultPin(), SetSurBr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfN2->FindPin(UEdGraphSchema_K2::PN_Self), SetSurBr->FindPin(TEXT("OwningBridge")));
        UK2Node_CallFunction* AddSur = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("AddToViewport"), 4660, -140);
        DGRBP::Connect(CastSur->GetCastResultPin(), AddSur->FindPin(UEdGraphSchema_K2::PN_Self));
        AddSur->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("51");

        DGRBP::Exec(BrSur, CreateSur, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CreateSur, CastSur);
        DGRBP::Exec(CastSur, SetSur);
        DGRBP::Exec(SetSur, SetSurBr);
        DGRBP::Exec(SetSurBr, AddSur);

        // Read replicated bWipeCountdownActive & WipeCountdownRemaining from BP_DGR_GameManager
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 4940, 0);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 5240, 0);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(BrSur, GetGM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddSur, GetGM);
        DGRBP::Exec(CastSur, GetGM, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(GetGM, CastGM);

        UK2Node_VariableGet* GetRepCanIW = DGRBP::AddVarGet(G, TEXT("bRepCanActivateIronWill"), 5520, 140);
        UK2Node_VariableGet* GetRepLP = DGRBP::AddVarGet(G, TEXT("RepCurrentLP"), 5520, 200);
        UK2Node_VariableGet* GetRepCanSur = DGRBP::AddVarGet(G, TEXT("bRepCanSurrender"), 5520, 260);
        UK2Node_VariableGet* GetWAct = DGRBP::AddVarGet(G, TEXT("bWipeCountdownActive"), 5520, 320, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetWAct->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetWRem = DGRBP::AddVarGet(G, TEXT("WipeCountdownRemaining"), 5520, 380, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetWRem->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableGet* GetIW2 = DGRBP::AddVarGet(G, TEXT("IronWillHUDWidget"), 5860, 140);
        UK2Node_CallFunction* RefIW = DGRBP::AddCall(G, IWClass, TEXT("RefreshIronWillState"), 5920, 0);
        DGRBP::Connect(GetIW2->FindPin(TEXT("IronWillHUDWidget")), RefIW->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetRepCanIW->FindPin(TEXT("bRepCanActivateIronWill")), RefIW->FindPin(TEXT("bInVisible")));
        DGRBP::Connect(GetRepLP->FindPin(TEXT("RepCurrentLP")), RefIW->FindPin(TEXT("InRemainingLP")));
        DGRBP::Connect(GetWAct->FindPin(TEXT("bWipeCountdownActive")), RefIW->FindPin(TEXT("bWipeActive")));
        DGRBP::Connect(GetWRem->FindPin(TEXT("WipeCountdownRemaining")), RefIW->FindPin(TEXT("InWipeRemaining")));

        UK2Node_VariableGet* GetSur2 = DGRBP::AddVarGet(G, TEXT("SurrenderHUDWidget"), 6240, 140);
        UK2Node_CallFunction* RefSur = DGRBP::AddCall(G, SurClass, TEXT("RefreshSurrenderState"), 6300, 0);
        DGRBP::Connect(GetSur2->FindPin(TEXT("SurrenderHUDWidget")), RefSur->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetRepCanSur->FindPin(TEXT("bRepCanSurrender")), RefSur->FindPin(TEXT("bInVisible")));

        DGRBP::Exec(CastGM, RefIW);
        DGRBP::Exec(RefIW, RefSur);

        // Manage mouse cursor & GameAndUI input mode strictly while IronWill or Surrender button is interactive
        UK2Node_CallFunction* AnyInt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6600, 140);
        DGRBP::Connect(GetRepCanIW->FindPin(TEXT("bRepCanActivateIronWill")), AnyInt->FindPin(TEXT("A")));
        DGRBP::Connect(GetRepCanSur->FindPin(TEXT("bRepCanSurrender")), AnyInt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrAny = DGRBP::AddBranch(G, 6780, 0);
        DGRBP::Exec(RefSur, BrAny);
        DGRBP::Connect(AnyInt->GetReturnValuePin(), BrAny->GetConditionPin());

        // Interactive == true: if !bWasSession7HudCursorActive -> bWas=true, PC->bShowMouseCursor=true, SetInputMode_GameAndUIEx(PC)
        UK2Node_VariableGet* GetWas1 = DGRBP::AddVarGet(G, TEXT("bWasSession7HudCursorActive"), 6960, -140);
        UK2Node_IfThenElse* BrWasOn = DGRBP::AddBranch(G, 7180, -120);
        DGRBP::Exec(BrAny, BrWasOn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(GetWas1->FindPin(TEXT("bWasSession7HudCursorActive")), BrWasOn->GetConditionPin());

        UK2Node_VariableSet* SetWasT = DGRBP::AddVarSet(G, TEXT("bWasSession7HudCursorActive"), 7420, -180);
        SetWasT->FindPin(TEXT("bWasSession7HudCursorActive"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetCurT = DGRBP::AddVarSet(G, TEXT("bShowMouseCursor"), 7700, -180, APlayerController::StaticClass());
        DGRBP::Connect(CastPC->GetCastResultPin(), SetCurT->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCurT->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("true");
        UK2Node_CallFunction* SetModeUI = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), 7980, -180);
        DGRBP::Connect(CastPC->GetCastResultPin(), SetModeUI->FindPin(TEXT("PlayerController")));
        SetModeUI->FindPin(TEXT("bHideCursorDuringCapture"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrWasOn, SetWasT, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetWasT, SetCurT);
        DGRBP::Exec(SetCurT, SetModeUI);

        // Interactive == false: if bWasSession7HudCursorActive -> bWas=false, PC->bShowMouseCursor=false, SetInputMode_GameOnly(PC)
        UK2Node_VariableGet* GetWas2 = DGRBP::AddVarGet(G, TEXT("bWasSession7HudCursorActive"), 6960, 160);
        UK2Node_IfThenElse* BrWasOff = DGRBP::AddBranch(G, 7180, 140);
        DGRBP::Exec(BrAny, BrWasOff, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetWas2->FindPin(TEXT("bWasSession7HudCursorActive")), BrWasOff->GetConditionPin());

        UK2Node_VariableSet* SetWasF = DGRBP::AddVarSet(G, TEXT("bWasSession7HudCursorActive"), 7420, 140);
        SetWasF->FindPin(TEXT("bWasSession7HudCursorActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetCurF = DGRBP::AddVarSet(G, TEXT("bShowMouseCursor"), 7700, 140, APlayerController::StaticClass());
        DGRBP::Connect(CastPC->GetCastResultPin(), SetCurF->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCurF->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* SetModeG = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), 7980, 140);
        DGRBP::Connect(CastPC->GetCastResultPin(), SetModeG->FindPin(TEXT("PlayerController")));

        DGRBP::Exec(BrWasOff, SetWasF, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetWasF, SetCurF);
        DGRBP::Exec(SetCurF, SetModeG);
    }

    // 6a-2. Wire OnRep_bRepCanActivateIronWill, OnRep_RepCurrentLP, OnRep_bRepCanSurrender -> RefreshLocalSession7HUDs()
    for (const TCHAR* RepFn : {TEXT("OnRep_bRepCanActivateIronWill"), TEXT("OnRep_RepCurrentLP"), TEXT("OnRep_bRepCanSurrender")}) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(BridgeBP, RepFn, Entry);
        if (!G || !Entry) continue;
        UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(G, TEXT("RefreshLocalSession7HUDs"), 260, 0);
        DGRBP::Exec(Entry, CallRef);
    }

    // 6b. Start 0.25s repeating timer on BP_DGR_PlayerBridge BeginPlay calling RefreshLocalSession7HUDs
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BridgeBP);
        UK2Node_Event* EvBP = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_Event* Ev = Cast<UK2Node_Event>(N)) {
                if (Ev->EventReference.GetMemberName() == TEXT("ReceiveBeginPlay")) {
                    EvBP = Ev;
                    break;
                }
            }
        }
        if (EvBP) {
            UEdGraphPin* ThenPin = EvBP->FindPin(UEdGraphSchema_K2::PN_Then);
            TArray<UEdGraphPin*> NextPins = ThenPin->LinkedTo;
            ThenPin->BreakAllPinLinks();

            UK2Node_CallFunction* StartT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 260, -440);
            UK2Node_Self* SelfN = DGRBP::SpawnNode<UK2Node_Self>(EG, 80, -340);
            SelfN->AllocateDefaultPins();
            DGRBP::Connect(SelfN->FindPin(UEdGraphSchema_K2::PN_Self), StartT->FindPin(TEXT("Object")));
            StartT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RefreshLocalSession7HUDs");
            StartT->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
            StartT->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");

            DGRBP::Exec(EvBP, StartT);
            for (UEdGraphPin* P : NextPins) {
                DGRBP::Connect(StartT->FindPin(UEdGraphSchema_K2::PN_Then), P);
            }
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr)) return false;

    // 6c. Add Authority SyncAllBridgeSession7HUDStates() on BP_DGR_GameManager and call it every 0.25s in TickFemmeIdleSoberingTimer
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SyncAllBridgeSession7HUDStates"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Bridges"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 220, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = BridgeClass;
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Bridges"), 540, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Bridges")));
        DGRBP::Exec(Entry, GetAll);
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridges"), 760, 140);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 960, 140);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Bridges")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 960, 60);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1160, 80);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetArr, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Bridges")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1540, 320);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNext = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1740, 320);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetNext->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetNext, BrL);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1740, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBr->GetCastSourcePin());
        DGRBP::Exec(BrL, CastBr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastBr, SetNext, UEdGraphSchema_K2::PN_CastFailed);

        // Resolve authoritative PlayerKey via Bridge->OwnerPlayerState->PawnPrivate -> ResolvePlayerKeyForChar
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(G, TEXT("OwnerPlayerState"), 2000, 160, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetPwn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 2220, 160, APlayerState::StaticClass());
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), GetPwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 2100, 0);
        DGRBP::Connect(GetPwn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(CastBr, CastCh);
        DGRBP::Exec(CastCh, SetNext, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2400, 160);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));

        UK2Node_CallFunction* CanIW = DGRBP::AddSelfCall(G, TEXT("CanPlayerActivateIronWill"), 2640, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanIW->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* CanSur = DGRBP::AddSelfCall(G, TEXT("CanPlayerSurrender"), 2920, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanSur->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* GetLP = DGRBP::AddSelfCall(G, TEXT("GetPlayerCurrentLP"), 2920, 160);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), GetLP->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableSet* SetRepIW = DGRBP::AddVarSet(G, TEXT("bRepCanActivateIronWill"), 3240, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepIW->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CanIW->FindPin(TEXT("bCanActivate")), SetRepIW->FindPin(TEXT("bRepCanActivateIronWill")));

        UK2Node_VariableSet* SetRepLP = DGRBP::AddVarSet(G, TEXT("RepCurrentLP"), 3560, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepLP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetLP->FindPin(TEXT("CurrentLP")), SetRepLP->FindPin(TEXT("RepCurrentLP")));

        UK2Node_VariableSet* SetRepSur = DGRBP::AddVarSet(G, TEXT("bRepCanSurrender"), 3860, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepSur->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CanSur->FindPin(TEXT("bCanSurrender")), SetRepSur->FindPin(TEXT("bRepCanSurrender")));

        DGRBP::Exec(CastCh, CanIW);
        DGRBP::Exec(CanIW, CanSur);
        DGRBP::Exec(CanSur, SetRepIW);
        DGRBP::Exec(SetRepIW, SetRepLP);
        DGRBP::Exec(SetRepLP, SetRepSur);
        DGRBP::Exec(SetRepSur, SetNext);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Call SyncAllBridgeSession7HUDStates() right after TickFemmeIdleSobering in TickFemmeIdleSoberingTimer
    {
        UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("TickFemmeIdleSobering")) {
                    UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncAllBridgeSession7HUDStates"), 680, 7200);
                    DGRBP::Exec(Call, CallSync);
                    break;
                }
            }
        }
    }

    // 6d. Add RefreshAllLocalSession7HUDs() looping GetAllActorsOfClass(BP_DGR_PlayerBridge) (works on listen-host & clients!)
    //     and call it from GM::OnRep_DownedInGamePlayers & OnRep_bWipeCountdownActive
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("RefreshAllLocalSession7HUDs"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Br"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_I"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 220, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = BridgeClass;
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Br"), 520, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Br")));
        DGRBP::Exec(Entry, GetAll);
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Br"), 740, 140);
        UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 940, 140);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Br")), Len->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 940, 60);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1140, 80);
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1320, 0);
        DGRBP::Exec(SetArr, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetEl = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1520, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Br")), GetEl->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), GetEl->FindPin(TEXT("Index")));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1520, 300);
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNext = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 1720, 300);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetNext->FindPin(TEXT("L_I")));
        DGRBP::Exec(SetNext, BrL);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1740, 0);
        DGRBP::Connect(GetEl->FindPin(TEXT("Item")), CastBr->GetCastSourcePin());
        UK2Node_CallFunction* CallRef = DGRBP::AddCall(G, BridgeClass, TEXT("RefreshLocalSession7HUDs"), 2040, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRef->FindPin(UEdGraphSchema_K2::PN_Self));

        DGRBP::Exec(BrL, CastBr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastBr, CallRef);
        DGRBP::Exec(CallRef, SetNext);
        DGRBP::Exec(CastBr, SetNext, UEdGraphSchema_K2::PN_CastFailed);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    for (const TCHAR* RepFn : {TEXT("OnRep_DownedInGamePlayers"), TEXT("OnRep_bWipeCountdownActive")}) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(GMBP, RepFn, Entry);
        if (!G || !Entry) continue;
        UK2Node_CallFunction* CallAll = DGRBP::AddSelfCall(G, TEXT("RefreshAllLocalSession7HUDs"), 260, 0);
        DGRBP::Exec(Entry, CallAll);
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    return true;
}

} // namespace DGRSession7Systems
