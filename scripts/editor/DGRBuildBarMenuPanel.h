#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"

namespace DGRBarMenu {

// Build W_DGR_BarMenuPanel (injected into UI_Bar_OrderMenu CanvasPanel at runtime)
// Supports mouse and gamepad focus; invokes Bridge RPCs when buttons are clicked.
inline UWidgetBlueprint* BuildBarMenuPanelSkeleton(FString& OutErr) {
    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_BarMenuPanel"),
        UUserWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_BarMenuPanel");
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

    // WidgetTree: RootBorder -> MainVBox
    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    RootBorder->SetBrushColor(FLinearColor(0.05f, 0.03f, 0.08f, 0.88f));
    RootBorder->SetPadding(FMargin(18.0f, 14.0f, 18.0f, 14.0f));
    WBP->WidgetTree->RootWidget = RootBorder;

    UVerticalBox* MainVBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    MainVBox->bIsVariable = true;
    RootBorder->SetContent(MainVBox);

    // 1. Title
    UTextBlock* TitleText = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
    TitleText->bIsVariable = true;
    TitleText->SetText(FText::FromString(TEXT("DRUNKEN GODDESS REFLUX")));
    TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.72f, 0.25f, 1.0f)));
    ApplyFont(TitleText, 20);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(TitleText)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
        S->SetHorizontalAlignment(HAlign_Center);
    }

    // 2. Start / Continue Button
    UButton* BtnStart = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnStartContinue"));
    BtnStart->bIsVariable = true;
    BtnStart->IsFocusable = true;
    BtnStart->SetBackgroundColor(FLinearColor(0.45f, 0.14f, 0.65f, 1.0f));
    UTextBlock* StartTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StartContinueText"));
    StartTxt->bIsVariable = true;
    StartTxt->SetText(FText::FromString(TEXT("Начать игру")));
    StartTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.98f, 0.94f, 1.0f)));
    ApplyFont(StartTxt, 18);
    BtnStart->SetContent(StartTxt);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(BtnStart)) {
        S->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Hard Mode Checkbox Row
    UHorizontalBox* HardRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HardModeRow"));
    HardRow->bIsVariable = true;
    UCheckBox* ChkHard = WBP->WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("ChkHardMode"));
    ChkHard->bIsVariable = true;
    ChkHard->IsFocusable = true;
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(ChkHard)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* HardLbl = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HardModeLabel"));
    HardLbl->bIsVariable = true;
    HardLbl->SetText(FText::FromString(TEXT("Hard Mode (x1.5 / x1.25)")));
    HardLbl->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.86f, 0.96f, 1.0f)));
    ApplyFont(HardLbl, 15);
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(HardLbl)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(HardRow)) {
        S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 8.0f));
    }

    // 4. Cash Out Button
    UButton* BtnCash = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCashOut"));
    BtnCash->bIsVariable = true;
    BtnCash->IsFocusable = true;
    BtnCash->SetIsEnabled(false);
    BtnCash->SetBackgroundColor(FLinearColor(0.75f, 0.52f, 0.12f, 1.0f));
    UTextBlock* CashTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CashOutText"));
    CashTxt->bIsVariable = true;
    CashTxt->SetText(FText::FromString(TEXT("Обналичить монеты ада")));
    CashTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.98f, 0.92f, 1.0f)));
    ApplyFont(CashTxt, 16);
    BtnCash->SetContent(CashTxt);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(BtnCash)) {
        S->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 6.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 5. Status Notice Text
    UTextBlock* NoticeTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusNoticeText"));
    NoticeTxt->bIsVariable = true;
    NoticeTxt->SetText(FText::FromString(TEXT("")));
    NoticeTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.45f, 0.25f, 1.0f)));
    NoticeTxt->SetAutoWrapText(true);
    ApplyFont(NoticeTxt, 14);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(NoticeTxt)) {
        S->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
        S->SetHorizontalAlignment(HAlign_Center);
    }

    // Member variables
    DGRBP::AddVariable(WBP, TEXT("OwningBridge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    DGRBP::AddVariable(WBP, TEXT("LastNotice"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

    // --- Function: ShowNotice(InNotice: FString) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("ShowNotice"), Entry);
        UEdGraphPin* InStr = Entry->CreateUserDefinedPin(
            TEXT("InNotice"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("LastNotice"), 260, 0);
        DGRBP::Connect(InStr, SetLast->FindPin(TEXT("LastNotice")));
        DGRBP::Exec(Entry, SetLast);

        UK2Node_CallFunction* ToTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 460, 140);
        DGRBP::Connect(InStr, ToTxt->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetNT = DGRBP::AddVarGet(G, TEXT("StatusNoticeText"), 520, -100);
        UK2Node_CallFunction* SetTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 700, 0);
        DGRBP::Connect(GetNT->FindPin(TEXT("StatusNoticeText")), SetTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ToTxt->GetReturnValuePin(), SetTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(SetLast, SetTxt);
    }

    // --- Function: RefreshFromGameState(...) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshFromGameState"), Entry);
        UEdGraphPin* InRun = Entry->CreateUserDefinedPin(TEXT("bRunInProgress"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InInter = Entry->CreateUserDefinedPin(TEXT("bInIntermission"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRnd = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InCanCash = Entry->CreateUserDefinedPin(TEXT("bCanCashOut"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InCoins = Entry->CreateUserDefinedPin(TEXT("HellCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        // Build "Продолжить игру (Ур. X, Раунд Y)"
        UK2Node_CallFunction* LvlStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 240, 160);
        DGRBP::Connect(InLvl, LvlStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RndStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 240, 260);
        DGRBP::Connect(InRnd, RndStr->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* C1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 440, 160);
        C1->FindPin(TEXT("A"))->DefaultValue = TEXT("Продолжить игру (Ур. ");
        DGRBP::Connect(LvlStr->GetReturnValuePin(), C1->FindPin(TEXT("B")));
        UK2Node_CallFunction* C2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 640, 160);
        DGRBP::Connect(C1->GetReturnValuePin(), C2->FindPin(TEXT("A")));
        C2->FindPin(TEXT("B"))->DefaultValue = TEXT(", Раунд ");
        UK2Node_CallFunction* C3 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 840, 160);
        DGRBP::Connect(C2->GetReturnValuePin(), C3->FindPin(TEXT("A")));
        DGRBP::Connect(RndStr->GetReturnValuePin(), C3->FindPin(TEXT("B")));
        UK2Node_CallFunction* C4 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1040, 160);
        DGRBP::Connect(C3->GetReturnValuePin(), C4->FindPin(TEXT("A")));
        C4->FindPin(TEXT("B"))->DefaultValue = TEXT(")");

        UK2Node_CallFunction* SelLbl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1260, 160);
        DGRBP::Connect(C4->GetReturnValuePin(), SelLbl->FindPin(TEXT("A")));
        SelLbl->FindPin(TEXT("B"))->DefaultValue = TEXT("Начать игру");
        DGRBP::Connect(InRun, SelLbl->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* LblTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1480, 160);
        DGRBP::Connect(SelLbl->GetReturnValuePin(), LblTxt->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetStartTxt = DGRBP::AddVarGet(G, TEXT("StartContinueText"), 1540, -100);
        UK2Node_CallFunction* SetStartTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 1740, 0);
        DGRBP::Connect(GetStartTxt->FindPin(TEXT("StartContinueText")), SetStartTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(LblTxt->GetReturnValuePin(), SetStartTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(Entry, SetStartTxt);

        // ChkHardMode enabled only before run starts (!bRunInProgress)
        UK2Node_CallFunction* NotRun = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1980, 160);
        DGRBP::Connect(InRun, NotRun->FindPin(TEXT("A")));
        UK2Node_VariableGet* GetChk = DGRBP::AddVarGet(G, TEXT("ChkHardMode"), 2000, -100);
        UK2Node_CallFunction* SetChkEn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetIsEnabled"), 2200, 0);
        DGRBP::Connect(GetChk->FindPin(TEXT("ChkHardMode")), SetChkEn->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NotRun->GetReturnValuePin(), SetChkEn->FindPin(TEXT("bInIsEnabled")));
        DGRBP::Exec(SetStartTxt, SetChkEn);

        // If bRunInProgress -> sync ChkHardMode checked state to bHardMode indicator
        UK2Node_IfThenElse* BrSyncHard = DGRBP::AddBranch(G, 2460, 0);
        DGRBP::Exec(SetChkEn, BrSyncHard);
        DGRBP::Connect(InRun, BrSyncHard->GetConditionPin());

        UK2Node_CallFunction* SetChkVal = DGRBP::AddCall(G, UCheckBox::StaticClass(), TEXT("SetIsChecked"), 2720, -60);
        DGRBP::Connect(GetChk->FindPin(TEXT("ChkHardMode")), SetChkVal->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InHard, SetChkVal->FindPin(TEXT("InIsChecked")));
        DGRBP::Exec(BrSyncHard, SetChkVal, UEdGraphSchema_K2::PN_Then);

        // BtnCashOut enabled strictly when bInIntermission && bCanCashOut && HellCoins > 0
        UK2Node_CallFunction* HasCoins = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2720, 220);
        DGRBP::Connect(InCoins, HasCoins->FindPin(TEXT("A")));
        HasCoins->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2920, 180);
        DGRBP::Connect(InInter, And1->FindPin(TEXT("A")));
        DGRBP::Connect(InCanCash, And1->FindPin(TEXT("B")));
        UK2Node_CallFunction* And2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3100, 180);
        DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(HasCoins->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetBtnCash = DGRBP::AddVarGet(G, TEXT("BtnCashOut"), 3120, -100);
        UK2Node_CallFunction* SetCashEn = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetIsEnabled"), 3340, 0);
        DGRBP::Connect(GetBtnCash->FindPin(TEXT("BtnCashOut")), SetCashEn->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(And2->GetReturnValuePin(), SetCashEn->FindPin(TEXT("bInIsEnabled")));
        DGRBP::Exec(SetChkVal, SetCashEn);
        DGRBP::Exec(BrSyncHard, SetCashEn, UEdGraphSchema_K2::PN_Else);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// Wire W_DGR_BarMenuPanel button OnClicked events -> BP_DGR_PlayerBridge RPCs
inline bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!PanelWBP || !BridgeBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizeBarMenuPanel");
        return false;
    }

    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(PanelWBP);

    UK2Node_CustomEvent* EvStartClick = DGRBP::AddCustomEvent(EG, TEXT("HandleStartContinueClicked"), 0, 0, 420);
    UK2Node_CustomEvent* EvCashClick = DGRBP::AddCustomEvent(EG, TEXT("HandleCashOutClicked"), 0, 0, 820);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(PanelWBP);

    // EventConstruct -> bind BtnStartContinue.OnClicked & BtnCashOut.OnClicked
    {
        UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);

        UK2Node_VariableGet* GetBtnS = DGRBP::AddVarGet(EG, TEXT("BtnStartContinue"), 200, 120);
        UK2Node_CreateDelegate* DelS = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 280, -120);
        DelS->SelectedFunctionName = TEXT("HandleStartContinueClicked");
        DelS->AllocateDefaultPins();
        UK2Node_AddDelegate* BindS = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 460, 0);
        BindS->SetFromProperty(UButton::StaticClass()->FindPropertyByName(TEXT("OnClicked")), false, UButton::StaticClass());
        BindS->AllocateDefaultPins();
        DGRBP::Connect(GetBtnS->FindPin(TEXT("BtnStartContinue")), BindS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelS->GetDelegateOutPin(), BindS->GetDelegatePin());
        DGRBP::Exec(ConstructEv, BindS);

        UK2Node_VariableGet* GetBtnC = DGRBP::AddVarGet(EG, TEXT("BtnCashOut"), 700, 120);
        UK2Node_CreateDelegate* DelC = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 780, -120);
        DelC->SelectedFunctionName = TEXT("HandleCashOutClicked");
        DelC->AllocateDefaultPins();
        UK2Node_AddDelegate* BindC = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 960, 0);
        BindC->SetFromProperty(UButton::StaticClass()->FindPropertyByName(TEXT("OnClicked")), false, UButton::StaticClass());
        BindC->AllocateDefaultPins();
        DGRBP::Connect(GetBtnC->FindPin(TEXT("BtnCashOut")), BindC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelC->GetDelegateOutPin(), BindC->GetDelegatePin());
        DGRBP::Exec(BindS, BindC);
    }

    // HandleStartContinueClicked -> Cast<BP_DGR_PlayerBridge>(OwningBridge) -> Server_RequestStartOrContinueGame(ChkHardMode->IsChecked())
    {
        UK2Node_VariableGet* GetBr = DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 220, 520);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 420, 420);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(EvStartClick, CastBr);

        UK2Node_VariableGet* GetChk = DGRBP::AddVarGet(EG, TEXT("ChkHardMode"), 640, 560);
        UK2Node_CallFunction* IsChk = DGRBP::AddCall(EG, UCheckBox::StaticClass(), TEXT("IsChecked"), 840, 560);
        DGRBP::Connect(GetChk->FindPin(TEXT("ChkHardMode")), IsChk->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_RequestStartOrContinueGame"), 1060, 420);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(IsChk->GetReturnValuePin(), CallRpc->FindPin(TEXT("bRequestedHardMode")));
        DGRBP::Exec(CastBr, CallRpc);
    }

    // HandleCashOutClicked -> Cast<BP_DGR_PlayerBridge>(OwningBridge) -> Server_RequestCashOut()
    {
        UK2Node_VariableGet* GetBr = DGRBP::AddVarGet(EG, TEXT("OwningBridge"), 220, 920);
        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(EG, BridgeClass, 420, 820);
        DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")), CastBr->GetCastSourcePin());
        DGRBP::Exec(EvCashClick, CastBr);

        UK2Node_CallFunction* CallRpc = DGRBP::AddCall(EG, BridgeClass, TEXT("Server_RequestCashOut"), 720, 820);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRpc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastBr, CallRpc);
    }

    return DGRBP::CompileAndSaveBlueprint(PanelWBP, OutErr);
}

} // namespace DGRBarMenu
