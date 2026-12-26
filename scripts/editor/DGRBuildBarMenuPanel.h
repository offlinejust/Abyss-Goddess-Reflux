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
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "K2Node_MakeStruct.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Styling/SlateTypes.h"
#include "WidgetBlueprint.h"

namespace DGRBarMenu {

// Build W_DGR_BarMenuPanel (injected into UI_Bar_OrderMenu CanvasPanel at runtime)
// Supports mouse and gamepad focus; invokes Bridge RPCs when buttons are clicked.
inline UWidgetBlueprint* BuildBarMenuPanelSkeleton(UBlueprint* LocBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!LocBP || !BattleMathBP) {
        OutErr = TEXT("Null LocBP or BattleMathBP passed to BuildBarMenuPanelSkeleton");
        return nullptr;
    }
    UClass* LocClass = LocBP->GeneratedClass;
    UClass* MathClass = BattleMathBP->GeneratedClass;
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
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));

    auto ApplyFont = [&](UTextBlock* TB, int32 Size) {
        if (!TB || !NativeFont) return;
        FSlateFontInfo FI = TB->Font;
        FI.FontObject = NativeFont;
        FI.Size = Size;
        TB->SetFont(FI);
    };

    // WidgetTree: RootSizeBox (wide compact bottom-center horizontal bar, MinDesiredWidth=660) -> RootBorder -> MainVBox
    USizeBox* RootSizeBox = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RootSizeBox"));
    RootSizeBox->bIsVariable = true;
    RootSizeBox->SetMinDesiredWidth(660.0f);
    RootSizeBox->SetMaxDesiredWidth(720.0f);
    WBP->WidgetTree->RootWidget = RootSizeBox;

    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"));
    if (DlgBoxTex) {
        RootBorder->SetBrushFromTexture(DlgBoxTex);
        RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.095f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(14.0f, 8.0f, 14.0f, 8.0f));
    RootSizeBox->SetContent(RootBorder);

    UVerticalBox* MainVBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    MainVBox->bIsVariable = true;
    RootBorder->SetContent(MainVBox);

    // 1. Compact Header Row: Title (left) + Hard Mode Checkbox (right)
    UHorizontalBox* HeaderRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderRow"));
    HeaderRow->bIsVariable = true;

    UTextBlock* TitleText = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
    TitleText->bIsVariable = true;
    TitleText->SetText(FText::FromString(TEXT("DRUNKEN GODDESS REFLUX")));
    TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.72f, 0.25f, 1.0f)));
    ApplyFont(TitleText, 17);
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(TitleText)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetHorizontalAlignment(HAlign_Left);
        HS->SetVerticalAlignment(VAlign_Center);
    }

    UHorizontalBox* HardRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HardModeRow"));
    HardRow->bIsVariable = true;
    UCheckBox* ChkHard = WBP->WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("ChkHardMode"));
    ChkHard->bIsVariable = true;
    ChkHard->IsFocusable = true;
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(ChkHard)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* HardLbl = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HardModeLabel"));
    HardLbl->bIsVariable = true;
    HardLbl->SetText(FText::FromString(TEXT("Hard Mode (x1.5 / x1.25)")));
    HardLbl->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.86f, 0.96f, 1.0f)));
    ApplyFont(HardLbl, 14);
    if (UHorizontalBoxSlot* HS = HardRow->AddChildToHorizontalBox(HardLbl)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = HeaderRow->AddChildToHorizontalBox(HardRow)) {
        HS->SetPadding(FMargin(14.0f, 0.0f, 0.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Right);
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(HeaderRow)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 2. Side-by-side Action Buttons Row: Start / Continue (left) + Cash Out (right)
    UHorizontalBox* ButtonsRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonsRow"));
    ButtonsRow->bIsVariable = true;

    UButton* BtnStart = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnStartContinue"));
    BtnStart->bIsVariable = true;
    BtnStart->IsFocusable = true;
    BtnStart->SetBackgroundColor(FLinearColor::White);
    UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
    UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
    UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
    {
        FButtonStyle StStyle = BtnStart->WidgetStyle;
        if (BtnNorm && BtnHov && BtnPrs) {
            StStyle.Normal.SetResourceObject(BtnNorm);
            StStyle.Normal.DrawAs = ESlateBrushDrawType::Image;
            StStyle.Normal.TintColor = FSlateColor(FLinearColor::White);
            StStyle.Hovered.SetResourceObject(BtnHov);
            StStyle.Hovered.DrawAs = ESlateBrushDrawType::Image;
            StStyle.Hovered.TintColor = FSlateColor(FLinearColor::White);
            StStyle.Pressed.SetResourceObject(BtnPrs);
            StStyle.Pressed.DrawAs = ESlateBrushDrawType::Image;
            StStyle.Pressed.TintColor = FSlateColor(FLinearColor::White);
            StStyle.Disabled.SetResourceObject(BtnNorm);
            StStyle.Disabled.DrawAs = ESlateBrushDrawType::Image;
            StStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            StStyle.Normal.TintColor   = FSlateColor(FLinearColor(0.14f, 0.12f, 0.14f, 0.98f));
            StStyle.Hovered.TintColor  = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            StStyle.Pressed.TintColor  = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
            StStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.09f, 0.08f, 0.10f, 0.85f));
        }
        StStyle.NormalPadding = FMargin(10.0f, 5.0f);
        StStyle.PressedPadding = FMargin(10.0f, 6.0f, 10.0f, 4.0f);
        BtnStart->SetStyle(StStyle);
    }
    UTextBlock* StartTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StartContinueText"));
    StartTxt->bIsVariable = true;
    StartTxt->SetText(FText::FromString(TEXT("Начать игру")));
    StartTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.98f, 0.94f, 1.0f)));
    ApplyFont(StartTxt, 15);
    BtnStart->SetContent(StartTxt);
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnStart)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Fill);
        HS->SetVerticalAlignment(VAlign_Fill);
    }

    UButton* BtnCash = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCashOut"));
    BtnCash->bIsVariable = true;
    BtnCash->IsFocusable = true;
    BtnCash->SetIsEnabled(false);
    BtnCash->SetBackgroundColor(FLinearColor::White);
    FButtonStyle CashStyle = BtnCash->WidgetStyle;
    if (BtnNorm) {
        CashStyle.Normal.SetResourceObject(BtnNorm);
        CashStyle.Normal.DrawAs = ESlateBrushDrawType::Image;
        CashStyle.Hovered.SetResourceObject(BtnNorm);
        CashStyle.Hovered.DrawAs = ESlateBrushDrawType::Image;
        CashStyle.Pressed.SetResourceObject(BtnNorm);
        CashStyle.Pressed.DrawAs = ESlateBrushDrawType::Image;
        CashStyle.Disabled.SetResourceObject(BtnNorm);
        CashStyle.Disabled.DrawAs = ESlateBrushDrawType::Image;
    }
    CashStyle.Normal.TintColor = FSlateColor(FLinearColor(0.95f, 0.70f, 0.22f, 1.0f));
    CashStyle.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.84f, 0.36f, 1.0f));
    CashStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.50f, 0.14f, 1.0f));
    CashStyle.Disabled.TintColor = FSlateColor(FLinearColor(0.40f, 0.38f, 0.42f, 0.85f));
    CashStyle.NormalPadding = FMargin(10.0f, 5.0f);
    BtnCash->SetStyle(CashStyle);
    UTextBlock* CashTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CashOutText"));
    CashTxt->bIsVariable = true;
    CashTxt->SetText(FText::FromString(TEXT("Обналичить монеты ада")));
    CashTxt->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.88f, 0.82f, 1.0f)));
    ApplyFont(CashTxt, 14);
    BtnCash->SetContent(CashTxt);
    if (UHorizontalBoxSlot* HS = ButtonsRow->AddChildToHorizontalBox(BtnCash)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetHorizontalAlignment(HAlign_Fill);
        HS->SetVerticalAlignment(VAlign_Fill);
    }
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(ButtonsRow)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Compact Horizontal Meta-Stats Strip: Liver Level + Bar + XP on one row, stats lines side-by-side below
    UBorder* MetaBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MetaStatsBorder"));
    MetaBorder->bIsVariable = true;
    MetaBorder->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.062f, 0.90f));
    MetaBorder->SetPadding(FMargin(10.0f, 5.0f));
    UVerticalBox* MetaVBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MetaStatsVBox"));
    MetaVBox->bIsVariable = true;
    MetaBorder->SetContent(MetaVBox);

    UHorizontalBox* LiverRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LiverHeaderRow"));
    LiverRow->bIsVariable = true;
    UTextBlock* TxtLiverLv = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TxtLiverLevel"));
    TxtLiverLv->bIsVariable = true;
    TxtLiverLv->SetText(FText::FromString(TEXT("Уровень печени: 1")));
    TxtLiverLv->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.86f, 0.42f, 1.0f)));
    ApplyFont(TxtLiverLv, 13);
    if (UHorizontalBoxSlot* LS = LiverRow->AddChildToHorizontalBox(TxtLiverLv)) {
        LS->SetVerticalAlignment(VAlign_Center);
    }

    USizeBox* XPBarSB = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LiverXPBarSize"));
    XPBarSB->bIsVariable = true;
    XPBarSB->SetHeightOverride(10.0f);
    UProgressBar* BarXP = WBP->WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarLiverXP"));
    BarXP->bIsVariable = true;
    BarXP->SetFillColorAndOpacity(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
    XPBarSB->SetContent(BarXP);
    if (UHorizontalBoxSlot* BS = LiverRow->AddChildToHorizontalBox(XPBarSB)) {
        BS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        BS->SetPadding(FMargin(12.0f, 0.0f, 12.0f, 0.0f));
        BS->SetVerticalAlignment(VAlign_Center);
    }

    UTextBlock* TxtLiverXP = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TxtLiverXP"));
    TxtLiverXP->bIsVariable = true;
    TxtLiverXP->SetText(FText::FromString(TEXT("0 / 10 XP")));
    TxtLiverXP->SetColorAndOpacity(FSlateColor(FLinearColor(0.86f, 0.78f, 0.96f, 1.0f)));
    ApplyFont(TxtLiverXP, 13);
    if (UHorizontalBoxSlot* XS = LiverRow->AddChildToHorizontalBox(TxtLiverXP)) {
        XS->SetHorizontalAlignment(HAlign_Right);
        XS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(LiverRow)) {
        MS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
        MS->SetHorizontalAlignment(HAlign_Fill);
    }

    UHorizontalBox* MetaStatsRow = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MetaStatsRow"));
    MetaStatsRow->bIsVariable = true;

    UTextBlock* TxtMeta1 = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TxtMetaStatsLine1"));
    TxtMeta1->bIsVariable = true;
    TxtMeta1->SetText(FText::FromString(TEXT("Опьянение: 15  |  Рука: 2  |  Трюки: 0")));
    TxtMeta1->SetColorAndOpacity(FSlateColor(FLinearColor(0.88f, 0.90f, 0.96f, 1.0f)));
    ApplyFont(TxtMeta1, 12);
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(TxtMeta1)) {
        MS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        MS->SetHorizontalAlignment(HAlign_Left);
        MS->SetVerticalAlignment(VAlign_Center);
    }

    UTextBlock* TxtMeta2 = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TxtMetaStatsLine2"));
    TxtMeta2->bIsVariable = true;
    TxtMeta2->SetText(FText::FromString(TEXT("Железная воля: 0 / 0  |  Монеты: 0  |  Души: 0/3")));
    TxtMeta2->SetColorAndOpacity(FSlateColor(FLinearColor(0.70f, 0.88f, 1.0f, 1.0f)));
    ApplyFont(TxtMeta2, 12);
    if (UHorizontalBoxSlot* MS = MetaStatsRow->AddChildToHorizontalBox(TxtMeta2)) {
        MS->SetPadding(FMargin(14.0f, 0.0f, 0.0f, 0.0f));
        MS->SetHorizontalAlignment(HAlign_Right);
        MS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* MS = MetaVBox->AddChildToVerticalBox(MetaStatsRow)) {
        MS->SetHorizontalAlignment(HAlign_Fill);
    }

    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(MetaBorder)) {
        S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
        S->SetHorizontalAlignment(HAlign_Fill);
    }

    // 4. Status Notice Text (compact)
    UTextBlock* NoticeTxt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusNoticeText"));
    NoticeTxt->bIsVariable = true;
    NoticeTxt->SetText(FText::FromString(TEXT("")));
    NoticeTxt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.45f, 0.25f, 1.0f)));
    NoticeTxt->SetAutoWrapText(true);
    ApplyFont(NoticeTxt, 12);
    if (UVerticalBoxSlot* S = MainVBox->AddChildToVerticalBox(NoticeTxt)) {
        S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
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

    // --- Function: GetExchangeRate(WonLevel: int32, bHardMode: bool) -> float ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("GetExchangeRate"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("WonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1800, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutRate = Res->CreateUserDefinedPin(TEXT("Rate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);

        // L1=5.5, L2=8.0, L3=12.0, L4=18.0, L5+=25.0
        auto Cmp = [&](const TCHAR* Op, int32 Val, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, 220, Y);
            DGRBP::Connect(InLvl, N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return N->GetReturnValuePin();
        };
        UEdGraphPin* Ge5 = Cmp(TEXT("GreaterEqual_IntInt"), 5, -160);
        UEdGraphPin* Eq4 = Cmp(TEXT("EqualEqual_IntInt"), 4, -60);
        UEdGraphPin* Eq3 = Cmp(TEXT("EqualEqual_IntInt"), 3, 40);
        UEdGraphPin* Eq2 = Cmp(TEXT("EqualEqual_IntInt"), 2, 140);

        UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 480, 140);
        S2->FindPin(TEXT("A"))->DefaultValue = TEXT("8.0");
        S2->FindPin(TEXT("B"))->DefaultValue = TEXT("5.5");
        DGRBP::Connect(Eq2, S2->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 720, 40);
        S3->FindPin(TEXT("A"))->DefaultValue = TEXT("12.0");
        DGRBP::Connect(S2->GetReturnValuePin(), S3->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3, S3->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 960, -60);
        S4->FindPin(TEXT("A"))->DefaultValue = TEXT("18.0");
        DGRBP::Connect(S3->GetReturnValuePin(), S4->FindPin(TEXT("B")));
        DGRBP::Connect(Eq4, S4->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S5 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1200, -160);
        S5->FindPin(TEXT("A"))->DefaultValue = TEXT("25.0");
        DGRBP::Connect(S4->GetReturnValuePin(), S5->FindPin(TEXT("B")));
        DGRBP::Connect(Ge5, S5->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* HardMult = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1200, 160);
        HardMult->FindPin(TEXT("A"))->DefaultValue = TEXT("1.25");
        HardMult->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(InHard, HardMult->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* FinalRate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1480, 0);
        DGRBP::Connect(S5->GetReturnValuePin(), FinalRate->FindPin(TEXT("A")));
        DGRBP::Connect(HardMult->GetReturnValuePin(), FinalRate->FindPin(TEXT("B")));

        DGRBP::Connect(FinalRate->GetReturnValuePin(), OutRate);
        DGRBP::Exec(Entry, Res);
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
        UEdGraphPin* InWonLvl = Entry->CreateUserDefinedPin(TEXT("LastWonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InCanCash = Entry->CreateUserDefinedPin(TEXT("bCanCashOut"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InCoins = Entry->CreateUserDefinedPin(TEXT("HellCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InLiverXP = Entry->CreateUserDefinedPin(TEXT("LiverXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InSouls = Entry->CreateUserDefinedPin(TEXT("CurrentSouls"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InPendingSouls = Entry->CreateUserDefinedPin(TEXT("PendingSouls"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InCurLP = Entry->CreateUserDefinedPin(TEXT("CurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InAlcPen = Entry->CreateUserDefinedPin(TEXT("AlcPenalty"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        // Localized labels via BPFL_DGR_Localization::GetBarMenuStrings("")
        UK2Node_CallFunction* LocStrs = DGRBP::AddCall(G, LocClass, TEXT("GetBarMenuStrings"), 180, 380);
        LocStrs->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Entry, LocStrs);

        UK2Node_CallFunction* LblHard = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 460, -140);
        DGRBP::Connect(LocStrs->FindPin(TEXT("HardModeLabel")), LblHard->FindPin(TEXT("InString")));
        UK2Node_VariableGet* GetHardLbl = DGRBP::AddVarGet(G, TEXT("HardModeLabel"), 520, -240);
        UK2Node_CallFunction* SetHardLbl = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 700, -140);
        DGRBP::Connect(GetHardLbl->FindPin(TEXT("HardModeLabel")), SetHardLbl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(LblHard->GetReturnValuePin(), SetHardLbl->FindPin(TEXT("InText")));
        DGRBP::Exec(LocStrs, SetHardLbl);

        // Build localized Continue / Start button text
        UK2Node_CallFunction* LvlStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 240, 160);
        DGRBP::Connect(InLvl, LvlStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RndStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 240, 260);
        DGRBP::Connect(InRnd, RndStr->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* C0 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 360, 160);
        DGRBP::Connect(LocStrs->FindPin(TEXT("ContinuePrefix")), C0->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("LevelShort")), C0->FindPin(TEXT("B")));
        UK2Node_CallFunction* C1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 480, 160);
        DGRBP::Connect(C0->GetReturnValuePin(), C1->FindPin(TEXT("A")));
        DGRBP::Connect(LvlStr->GetReturnValuePin(), C1->FindPin(TEXT("B")));
        UK2Node_CallFunction* C2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 640, 160);
        DGRBP::Connect(C1->GetReturnValuePin(), C2->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("RoundShort")), C2->FindPin(TEXT("B")));
        UK2Node_CallFunction* C3 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 840, 160);
        DGRBP::Connect(C2->GetReturnValuePin(), C3->FindPin(TEXT("A")));
        DGRBP::Connect(RndStr->GetReturnValuePin(), C3->FindPin(TEXT("B")));
        UK2Node_CallFunction* C4 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1040, 160);
        DGRBP::Connect(C3->GetReturnValuePin(), C4->FindPin(TEXT("A")));
        C4->FindPin(TEXT("B"))->DefaultValue = TEXT(")");

        UK2Node_CallFunction* SelLbl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1260, 160);
        DGRBP::Connect(C4->GetReturnValuePin(), SelLbl->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("StartGameLabel")), SelLbl->FindPin(TEXT("B")));
        DGRBP::Connect(InRun, SelLbl->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* LblTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1480, 160);
        DGRBP::Connect(SelLbl->GetReturnValuePin(), LblTxt->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetStartTxt = DGRBP::AddVarGet(G, TEXT("StartContinueText"), 1540, -100);
        UK2Node_CallFunction* SetStartTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 1740, 0);
        DGRBP::Connect(GetStartTxt->FindPin(TEXT("StartContinueText")), SetStartTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(LblTxt->GetReturnValuePin(), SetStartTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(SetHardLbl, SetStartTxt);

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

        // Update CashOutText with balance, level exchange rate, and credits payout (SPEC.md §3.3, §8.3)
        UK2Node_CallFunction* GetRate = DGRBP::AddSelfCall(G, TEXT("GetExchangeRate"), 3420, 220);
        DGRBP::Connect(InWonLvl, GetRate->FindPin(TEXT("WonLevel")));
        DGRBP::Connect(InHard, GetRate->FindPin(TEXT("bHardMode")));

        UK2Node_CallFunction* CoinsFlt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 3420, 340);
        DGRBP::Connect(InCoins, CoinsFlt->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* RawPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3640, 280);
        DGRBP::Connect(CoinsFlt->GetReturnValuePin(), RawPay->FindPin(TEXT("A")));
        DGRBP::Connect(GetRate->FindPin(TEXT("Rate")), RawPay->FindPin(TEXT("B")));

        UK2Node_CallFunction* FloorPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 3840, 280);
        DGRBP::Connect(RawPay->GetReturnValuePin(), FloorPay->FindPin(TEXT("A")));

        UK2Node_CallFunction* CoinsS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 4020, 180);
        DGRBP::Connect(InCoins, CoinsS->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RateS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_FloatToString"), 4020, 280);
        DGRBP::Connect(GetRate->FindPin(TEXT("Rate")), RateS->FindPin(TEXT("InFloat")));
        UK2Node_CallFunction* PayS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 4020, 380);
        DGRBP::Connect(FloorPay->GetReturnValuePin(), PayS->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* M1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 4240, 220);
        DGRBP::Connect(LocStrs->FindPin(TEXT("CashOutPrefix")), M1->FindPin(TEXT("A")));
        DGRBP::Connect(CoinsS->GetReturnValuePin(), M1->FindPin(TEXT("B")));
        UK2Node_CallFunction* M2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 4440, 220);
        DGRBP::Connect(M1->GetReturnValuePin(), M2->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("CoinsShort")), M2->FindPin(TEXT("B")));
        UK2Node_CallFunction* M3 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 4640, 220);
        DGRBP::Connect(M2->GetReturnValuePin(), M3->FindPin(TEXT("A")));
        DGRBP::Connect(RateS->GetReturnValuePin(), M3->FindPin(TEXT("B")));
        UK2Node_CallFunction* M4 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 4840, 220);
        DGRBP::Connect(M3->GetReturnValuePin(), M4->FindPin(TEXT("A")));
        M4->FindPin(TEXT("B"))->DefaultValue = TEXT(") -> ");
        UK2Node_CallFunction* M5 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 5040, 220);
        DGRBP::Connect(M4->GetReturnValuePin(), M5->FindPin(TEXT("A")));
        DGRBP::Connect(PayS->GetReturnValuePin(), M5->FindPin(TEXT("B")));
        UK2Node_CallFunction* M6 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 5240, 220);
        DGRBP::Connect(M5->GetReturnValuePin(), M6->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("CreditsSuffix")), M6->FindPin(TEXT("B")));

        UK2Node_CallFunction* CashSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 5360, 220);
        DGRBP::Connect(HasCoins->GetReturnValuePin(), CashSel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(M6->GetReturnValuePin(), CashSel->FindPin(TEXT("A")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("CashOutIdleLabel")), CashSel->FindPin(TEXT("B")));

        UK2Node_CallFunction* CashTxtConv = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 5460, 220);
        DGRBP::Connect(CashSel->GetReturnValuePin(), CashTxtConv->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetCashTxt = DGRBP::AddVarGet(G, TEXT("CashOutText"), 5500, -100);
        UK2Node_CallFunction* SetCashTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 5720, 0);
        DGRBP::Connect(GetCashTxt->FindPin(TEXT("CashOutText")), SetCashTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CashTxtConv->GetReturnValuePin(), SetCashTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(SetCashEn, SetCashTxt);

        // Clear any stale notice text when refreshing menu state
        UK2Node_CallFunction* ClrNotice = DGRBP::AddSelfCall(G, TEXT("ShowNotice"), 6020, 0);
        ClrNotice->FindPin(TEXT("InNotice"))->DefaultValue = TEXT("");
        DGRBP::Exec(SetCashTxt, ClrNotice);

        // Update Meta-Stats Block via BPFL_DGR_BattleMath::CalcLiverXPProgress(LiverXP, bHardMode)
        UK2Node_CallFunction* CalcXP = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverXPProgress"), 6300, 0);
        DGRBP::Connect(InLiverXP, CalcXP->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(InHard, CalcXP->FindPin(TEXT("bHardMode")));
        DGRBP::Exec(ClrNotice, CalcXP);

        auto Cat = [&](UEdGraphPin* A, const TCHAR* ALit, UEdGraphPin* B, const TCHAR* BLit, int32 OX, int32 OY) {
            UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), OX, OY);
            if (A) DGRBP::Connect(A, C->FindPin(TEXT("A"))); else C->FindPin(TEXT("A"))->DefaultValue = ALit ? ALit : TEXT("");
            if (B) DGRBP::Connect(B, C->FindPin(TEXT("B"))); else C->FindPin(TEXT("B"))->DefaultValue = BLit ? BLit : TEXT("");
            return C->GetReturnValuePin();
        };
        auto IntS = [&](UEdGraphPin* P, int32 OX, int32 OY) {
            UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), OX, OY);
            DGRBP::Connect(P, C->FindPin(TEXT("InInt")));
            return C->GetReturnValuePin();
        };
        auto SetTxt = [&](const TCHAR* VarName, UEdGraphPin* StrPin, int32 OX, int32 OY, UEdGraphNode* Prev) -> UEdGraphNode* {
            UK2Node_CallFunction* ToT = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), OX, OY + 120);
            DGRBP::Connect(StrPin, ToT->FindPin(TEXT("InString")));
            UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, VarName, OX + 120, OY - 100);
            UK2Node_CallFunction* SetT = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), OX + 180, OY);
            DGRBP::Connect(GetW->FindPin(VarName), SetT->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ToT->GetReturnValuePin(), SetT->FindPin(TEXT("InText")));
            DGRBP::Exec(Prev, SetT);
            return SetT;
        };

        UEdGraphPin* LvStrPin = Cat(LocStrs->FindPin(TEXT("LiverLevelPrefix")), nullptr, IntS(CalcXP->FindPin(TEXT("Level")), 6440, 180), nullptr, 6580, 180);
        UEdGraphNode* S_Lv = SetTxt(TEXT("TxtLiverLevel"), LvStrPin, 6620, 0, CalcXP);

        UK2Node_CallFunction* IsMaxLv = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_IntInt"), 6780, 260);
        DGRBP::Connect(CalcXP->FindPin(TEXT("ReqForNextXP")), IsMaxLv->FindPin(TEXT("A")));
        IsMaxLv->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UEdGraphPin* XPProgStr = Cat(
            Cat(
                Cat(IntS(CalcXP->FindPin(TEXT("CurInLevelXP")), 6780, 320), nullptr, nullptr, TEXT(" / "), 6900, 320),
                nullptr,
                IntS(CalcXP->FindPin(TEXT("ReqForNextXP")), 6900, 380),
                nullptr, 7040, 320),
            nullptr, nullptr, TEXT(" XP"), 7180, 320);
        UK2Node_CallFunction* SelXP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 7320, 260);
        DGRBP::Connect(IsMaxLv->GetReturnValuePin(), SelXP->FindPin(TEXT("bPickA")));
        DGRBP::Connect(LocStrs->FindPin(TEXT("MaxLabel")), SelXP->FindPin(TEXT("A")));
        DGRBP::Connect(XPProgStr, SelXP->FindPin(TEXT("B")));
        UEdGraphNode* S_XP = SetTxt(TEXT("TxtLiverXP"), SelXP->GetReturnValuePin(), 6940, 0, S_Lv);

        UK2Node_VariableGet* GetBarXP = DGRBP::AddVarGet(G, TEXT("BarLiverXP"), 7260, -100);
        UK2Node_CallFunction* SetPctXP = DGRBP::AddCall(G, UProgressBar::StaticClass(), TEXT("SetPercent"), 7340, 0);
        DGRBP::Connect(GetBarXP->FindPin(TEXT("BarLiverXP")), SetPctXP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcXP->FindPin(TEXT("Progress01")), SetPctXP->FindPin(TEXT("InPercent")));
        DGRBP::Exec(S_XP, SetPctXP);

        UK2Node_CallFunction* EffAlcSub = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 7300, 180);
        DGRBP::Connect(CalcXP->FindPin(TEXT("AlcoholMax")), EffAlcSub->FindPin(TEXT("A")));
        DGRBP::Connect(InAlcPen, EffAlcSub->FindPin(TEXT("B")));
        UK2Node_CallFunction* EffAlcMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 7380, 180);
        DGRBP::Connect(EffAlcSub->GetReturnValuePin(), EffAlcMax->FindPin(TEXT("A")));
        EffAlcMax->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UEdGraphPin* AlcPart = Cat(LocStrs->FindPin(TEXT("MetaAlcPrefix")), nullptr, IntS(EffAlcMax->GetReturnValuePin(), 7460, 180), nullptr, 7600, 180);
        UEdGraphPin* HandPart = Cat(nullptr, TEXT("  |  "), Cat(LocStrs->FindPin(TEXT("MetaHandPrefix")), nullptr, IntS(CalcXP->FindPin(TEXT("HandLimit")), 7600, 240), nullptr, 7740, 240), nullptr, 7880, 240);
        UEdGraphPin* TrickPart = Cat(nullptr, TEXT("  |  "), Cat(LocStrs->FindPin(TEXT("MetaTricksPrefix")), nullptr, IntS(CalcXP->FindPin(TEXT("TrickCount")), 7880, 300), nullptr, 8020, 300), nullptr, 8160, 300);
        UEdGraphPin* Line1 = Cat(Cat(AlcPart, nullptr, HandPart, nullptr, 8020, 180), nullptr, TrickPart, nullptr, 8300, 180);
        UEdGraphNode* S_L1 = SetTxt(TEXT("TxtMetaStatsLine1"), Line1, 7660, 0, SetPctXP);

        UEdGraphPin* IWPart = Cat(Cat(LocStrs->FindPin(TEXT("MetaIWPrefix")), nullptr, IntS(InCurLP, 7600, 420), nullptr, 7740, 420), nullptr, Cat(nullptr, TEXT(" / "), IntS(CalcXP->FindPin(TEXT("MaxLP")), 7740, 480), nullptr, 7880, 480), nullptr, 8020, 420);
        UEdGraphPin* CoinsPart = Cat(nullptr, TEXT("  |  "), Cat(LocStrs->FindPin(TEXT("MetaCoinsPrefix")), nullptr, IntS(InCoins, 7880, 540), nullptr, 8020, 540), nullptr, 8160, 540);
        UK2Node_CallFunction* HasPend = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 7820, 740);
        DGRBP::Connect(InPendingSouls, HasPend->FindPin(TEXT("A")));
        HasPend->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UEdGraphPin* PendSuffixRaw = Cat(nullptr, TEXT(" (+"), Cat(IntS(InPendingSouls, 7820, 820), nullptr, nullptr, TEXT(")"), 7960, 820), nullptr, 8040, 820);
        UK2Node_CallFunction* PendSuffix = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 8120, 760);
        DGRBP::Connect(HasPend->GetReturnValuePin(), PendSuffix->FindPin(TEXT("bPickA")));
        DGRBP::Connect(PendSuffixRaw, PendSuffix->FindPin(TEXT("A")));
        PendSuffix->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        UEdGraphPin* SoulsBase = Cat(IntS(InSouls, 7600, 660), nullptr, Cat(nullptr, TEXT("/"), IntS(CalcXP->FindPin(TEXT("SoulCapacity")), 7880, 600), nullptr, 8020, 660), nullptr, 8100, 660);
        UEdGraphPin* SoulsPart = Cat(nullptr, TEXT("  |  "), Cat(LocStrs->FindPin(TEXT("MetaSoulsPrefix")), nullptr, Cat(SoulsBase, nullptr, PendSuffix->GetReturnValuePin(), nullptr, 8200, 660), nullptr, 8280, 660), nullptr, 8340, 660);
        UEdGraphPin* Line2 = Cat(Cat(IWPart, nullptr, CoinsPart, nullptr, 8300, 420), nullptr, SoulsPart, nullptr, 8460, 420);
        SetTxt(TEXT("TxtMetaStatsLine2"), Line2, 8020, 0, S_L1);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// Wire W_DGR_BarMenuPanel button OnClicked events -> BP_DGR_PlayerBridge RPCs
inline bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr) {
    if (!PanelWBP || !BridgeBP || !LocBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizeBarMenuPanel");
        return false;
    }

    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* LocClass = LocBP->GeneratedClass;
    UEdGraph* EG = DGRBP::RequireEventGraph(PanelWBP, OutErr);
    if (!EG) return false;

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

        // Load real native DRG font (/Game/Art/Fonts/Acumin_Pro_Condensed) at runtime and apply to all text blocks
        UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 1220, 140);
        MakeSoft->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed");
        UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 1440, 140);
        DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFont = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 1680, 0);
        DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadFont->FindPin(TEXT("Asset")));
        DGRBP::Exec(BindC, LoadFont);

        UK2Node_DynamicCast* CastFont = DGRBP::AddCast(EG, UFont::StaticClass(), 1960, 0);
        DGRBP::Connect(LoadFont->GetReturnValuePin(), CastFont->GetCastSourcePin());
        DGRBP::Exec(LoadFont, CastFont);

        struct FTextFontSpec { const TCHAR* Name; const TCHAR* SizeStr; };
        const FTextFontSpec Specs[9] = {
            {TEXT("TitleText"), TEXT("17")},
            {TEXT("StartContinueText"), TEXT("15")},
            {TEXT("HardModeLabel"), TEXT("14")},
            {TEXT("CashOutText"), TEXT("14")},
            {TEXT("TxtLiverLevel"), TEXT("13")},
            {TEXT("TxtLiverXP"), TEXT("13")},
            {TEXT("TxtMetaStatsLine1"), TEXT("12")},
            {TEXT("TxtMetaStatsLine2"), TEXT("12")},
            {TEXT("StatusNoticeText"), TEXT("12")}
        };
        UEdGraphNode* PrevF = CastFont;
        for (int32 i = 0; i < 9; ++i) {
            const int32 FX = 2240 + i * 320;
            UK2Node_MakeStruct* MakeFI = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, FX, 180);
            MakeFI->StructType = FSlateFontInfo::StaticStruct();
            MakeFI->AllocateDefaultPins();
            DGRBP::Connect(CastFont->GetCastResultPin(), MakeFI->FindPin(TEXT("FontObject")));
            if (UEdGraphPin* SzP = MakeFI->FindPin(TEXT("Size"))) SzP->DefaultValue = Specs[i].SizeStr;
            UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(EG, Specs[i].Name, FX, -120);
            UK2Node_CallFunction* SetFnt = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetFont"), FX + 140, 0);
            DGRBP::Connect(GetTB->FindPin(Specs[i].Name), SetFnt->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MakeFI->FindPin(FSlateFontInfo::StaticStruct()->GetFName()), SetFnt->FindPin(TEXT("InFontInfo")));
            DGRBP::Exec(PrevF, SetFnt);
            PrevF = SetFnt;
        }
        // Apply localized default labels immediately on Construct (before first server RefreshFromGameState)
        UK2Node_CallFunction* CS = DGRBP::AddCall(EG, LocClass, TEXT("GetBarMenuStrings"), 3860, 140);
        CS->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(PrevF, CS);
        auto ApplyDefTxt = [&](const TCHAR* WidgetVar, const TCHAR* OutPinName, int32 AX, UEdGraphNode* PrevN) -> UEdGraphNode* {
            UK2Node_CallFunction* ToT = DGRBP::AddCall(EG, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), AX, 140);
            DGRBP::Connect(CS->FindPin(OutPinName), ToT->FindPin(TEXT("InString")));
            UK2Node_VariableGet* GetW = DGRBP::AddVarGet(EG, WidgetVar, AX + 120, -120);
            UK2Node_CallFunction* SetT = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetText"), AX + 180, 0);
            DGRBP::Connect(GetW->FindPin(WidgetVar), SetT->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ToT->GetReturnValuePin(), SetT->FindPin(TEXT("InText")));
            DGRBP::Exec(PrevN, SetT);
            return SetT;
        };
        UEdGraphNode* L1 = ApplyDefTxt(TEXT("StartContinueText"), TEXT("StartGameLabel"), 4120, CS);
        UEdGraphNode* L2 = ApplyDefTxt(TEXT("HardModeLabel"), TEXT("HardModeLabel"), 4460, L1);
        ApplyDefTxt(TEXT("CashOutText"), TEXT("CashOutIdleLabel"), 4800, L2);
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
