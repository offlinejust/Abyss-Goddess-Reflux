#pragma once

#include "DGRBlueprintBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"

namespace DGRLevelUpToast {

// Builds unobtrusive top-right line-by-line fade/slide level-up notification widget (AMENDMENT 13 Bug #2).
// Pure shadowed typography (zero heavy border box per AMENDMENT 9) using native Acumin_Pro_Condensed font.
inline UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("BuildLevelUpToastWidget: LocBP missing");
        return nullptr;
    }
    UClass* LocClass = LocBP->GeneratedClass;

    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_LevelUpToast"),
        UUserWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_LevelUpToast");
        return nullptr;
    }

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WBP->WidgetTree->RootWidget = RootCanvas;

    UVerticalBox* Stack = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ToastStack"));
    Stack->bIsVariable = true;
    Stack->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Stack)) {
        Slot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
        Slot->SetAlignment(FVector2D(1.0f, 0.0f));
        Slot->SetPosition(FVector2D(-36.0f, 160.0f));
        Slot->SetAutoSize(true);
    }

    auto MakeLine = [&](const TCHAR* Name, const FLinearColor& Color) -> UTextBlock* {
        UTextBlock* TB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetColorAndOpacity(FSlateColor(Color));
        TB->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.90f));
        TB->SetJustification(ETextJustify::Right);
        FSlateFontInfo DefaultFont=TB->Font;
        DefaultFont.Size=FCString::Strcmp(Name,TEXT("Line0"))==0?30:24;
        TB->SetFont(DefaultFont);
        TB->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* VS = Stack->AddChildToVerticalBox(TB)) {
            VS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 2.0f));
            VS->SetHorizontalAlignment(HAlign_Right);
        }
        return TB;
    };

    const FLinearColor GoldColor(1.0f, 0.85f, 0.36f, 1.0f);
    const FLinearColor CreamColor(0.96f, 0.94f, 0.88f, 1.0f);
    MakeLine(TEXT("Line0"), GoldColor);
    MakeLine(TEXT("Line1"), CreamColor);
    MakeLine(TEXT("Line2"), CreamColor);
    MakeLine(TEXT("Line3"), CreamColor);
    MakeLine(TEXT("Line4"), CreamColor);
    MakeLine(TEXT("Line5"), CreamColor);

    const TArray<FName> LineVars = { TEXT("Line0"), TEXT("Line1"), TEXT("Line2"), TEXT("Line3"), TEXT("Line4"), TEXT("Line5") };

    DGRBP::AddVariable(WBP, TEXT("bToastActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("ElapsedTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("ActiveLineCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("TotalDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("4.5"));
    DGRBP::AddVariable(WBP, TEXT("LastToastLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // Helper: HideAllLines()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("HideAllLines"), Entry);
        UEdGraphNode* Prev = Entry;
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            UK2Node_VariableGet* GV = DGRBP::AddVarGet(G, LineVars[i], 200 + i * 240, 120);
            UK2Node_CallFunction* SetV = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 240 + i * 240, 0);
            DGRBP::Connect(GV->FindPin(LineVars[i]), SetV->FindPin(UEdGraphSchema_K2::PN_Self));
            SetV->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
            DGRBP::Exec(Prev, SetV);
            Prev = SetV;
        }
    }

    // Helper: ApplyLineText(Index: int, Text: FString)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("ApplyLineText"), Entry);
        UEdGraphPin* InIdx = Entry->CreateUserDefinedPin(TEXT("Index"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InStr = Entry->CreateUserDefinedPin(TEXT("Text"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UK2Node_CallFunction* ToTxt = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 160, 160);
        DGRBP::Connect(InStr, ToTxt->FindPin(TEXT("InString")));

        UEdGraphNode* Prev = Entry;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            const int32 PY = i * 200;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 260, PY + 110);
            DGRBP::Connect(InIdx, Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 440, PY);
            DGRBP::Exec(Prev, Br, PrevPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_VariableGet* GV = DGRBP::AddVarGet(G, LineVars[i], 620, PY + 110);
            UK2Node_CallFunction* SetT = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 700, PY - 20);
            DGRBP::Connect(GV->FindPin(LineVars[i]), SetT->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ToTxt->GetReturnValuePin(), SetT->FindPin(TEXT("InText")));
            UK2Node_CallFunction* SetVis = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 960, PY - 20);
            DGRBP::Connect(GV->FindPin(LineVars[i]), SetVis->FindPin(UEdGraphSchema_K2::PN_Self));
            SetVis->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("HitTestInvisible");
            UK2Node_CallFunction* SetOp = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetRenderOpacity"), 1200, PY - 20);
            DGRBP::Connect(GV->FindPin(LineVars[i]), SetOp->FindPin(UEdGraphSchema_K2::PN_Self));
            SetOp->FindPin(TEXT("InOpacity"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* SetTr = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetRenderTranslation"), 1440, PY - 20);
            DGRBP::Connect(GV->FindPin(LineVars[i]), SetTr->FindPin(UEdGraphSchema_K2::PN_Self));
            SetTr->FindPin(TEXT("Translation"))->DefaultValue = TEXT("(X=28.0,Y=0.0)");

            DGRBP::Exec(Br, SetT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetT, SetVis);
            DGRBP::Exec(SetVis, SetOp);
            DGRBP::Exec(SetOp, SetTr);
            Prev = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
        }
    }

    // ShowLevelUpToast(OldLevel, NewLevel, OldAlcMax, NewAlcMax, OldHandLim, NewHandLim, OldTricks, NewTricks, OldLP, NewLP, OldSoulCap, NewSoulCap)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("ShowLevelUpToast"), Entry);
        const auto IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
        UEdGraphPin* OldLv = Entry->CreateUserDefinedPin(TEXT("OldLevel"), IntT, EGPD_Output);
        UEdGraphPin* NewLv = Entry->CreateUserDefinedPin(TEXT("NewLevel"), IntT, EGPD_Output);
        UEdGraphPin* OldAM = Entry->CreateUserDefinedPin(TEXT("OldAlcMax"), IntT, EGPD_Output);
        UEdGraphPin* NewAM = Entry->CreateUserDefinedPin(TEXT("NewAlcMax"), IntT, EGPD_Output);
        UEdGraphPin* OldHL = Entry->CreateUserDefinedPin(TEXT("OldHandLim"), IntT, EGPD_Output);
        UEdGraphPin* NewHL = Entry->CreateUserDefinedPin(TEXT("NewHandLim"), IntT, EGPD_Output);
        UEdGraphPin* OldTr = Entry->CreateUserDefinedPin(TEXT("OldTricks"), IntT, EGPD_Output);
        UEdGraphPin* NewTr = Entry->CreateUserDefinedPin(TEXT("NewTricks"), IntT, EGPD_Output);
        UEdGraphPin* OldLP = Entry->CreateUserDefinedPin(TEXT("OldLP"), IntT, EGPD_Output);
        UEdGraphPin* NewLP = Entry->CreateUserDefinedPin(TEXT("NewLP"), IntT, EGPD_Output);
        UEdGraphPin* OldSC = Entry->CreateUserDefinedPin(TEXT("OldSoulCap"), IntT, EGPD_Output);
        UEdGraphPin* NewSC = Entry->CreateUserDefinedPin(TEXT("NewSoulCap"), IntT, EGPD_Output);

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Cnt"), IntT, TEXT("0"));

        auto Cat = [&](UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) -> UEdGraphPin* {
            UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X, Y);
            DGRBP::Connect(A, C->FindPin(TEXT("A")));
            if (B) DGRBP::Connect(B, C->FindPin(TEXT("B")));
            else if (BDef) C->FindPin(TEXT("B"))->DefaultValue = BDef;
            return C->GetReturnValuePin();
        };
        auto I2S = [&](UEdGraphPin* P, int32 X, int32 Y) -> UEdGraphPin* {
            UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X, Y);
            DGRBP::Connect(P, C->FindPin(TEXT("InInt")));
            return C->GetReturnValuePin();
        };

        UK2Node_CallFunction* Hide0 = DGRBP::AddSelfCall(G, TEXT("HideAllLines"), 240, 0);
        UK2Node_CallFunction* GetCult = DGRBP::AddCall(G, UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentLanguage"), 240, 180);
        UK2Node_CallFunction* LocStr = DGRBP::AddCall(G, LocClass, TEXT("GetLevelUpToastStrings"), 480, 180);
        DGRBP::Connect(GetCult->GetReturnValuePin(), LocStr->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(Entry, Hide0);
        DGRBP::Exec(Hide0, LocStr);

        // Line 0: HeaderPrefix + OldLv + " -> " + NewLv
        UEdGraphPin* HdrS = Cat(Cat(Cat(LocStr->FindPin(TEXT("HeaderPrefix")), I2S(OldLv, 660, -140), nullptr, 760, -140),
                                    nullptr, TEXT(" → "), 920, -140),
                                I2S(NewLv, 920, -80), nullptr, 1080, -140);
        UK2Node_CallFunction* App0 = DGRBP::AddSelfCall(G, TEXT("ApplyLineText"), 1260, 0);
        App0->FindPin(TEXT("Index"))->DefaultValue = TEXT("0");
        DGRBP::Connect(HdrS, App0->FindPin(TEXT("Text")));
        UK2Node_VariableSet* SetCnt1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cnt"), 1500, 0);
        SetCnt1->FindPin(TEXT("L_Cnt"))->DefaultValue = TEXT("1");
        DGRBP::Exec(LocStr, App0);
        DGRBP::Exec(App0, SetCnt1);

        // Helper: conditionally append stat line if New > Old
        UEdGraphNode* CurExec = SetCnt1;
        FName CurPin = UEdGraphSchema_K2::PN_Then;
        int32 CurX = 1760;
        auto AddStatIfGt = [&](UEdGraphPin* LabelPin, UEdGraphPin* OldP, UEdGraphPin* NewP, int32 SY) {
            UK2Node_CallFunction* Gt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), CurX - 40, SY + 160);
            DGRBP::Connect(NewP, Gt->FindPin(TEXT("A")));
            DGRBP::Connect(OldP, Gt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, CurX, SY);
            DGRBP::Exec(CurExec, Br, CurPin);
            DGRBP::Connect(Gt->GetReturnValuePin(), Br->GetConditionPin());

            UEdGraphPin* LineS = Cat(Cat(Cat(LabelPin, I2S(OldP, CurX + 120, SY + 180), nullptr, CurX + 200, SY + 180),
                                         nullptr, TEXT(" → "), CurX + 340, SY + 180),
                                     I2S(NewP, CurX + 340, SY + 240), nullptr, CurX + 480, SY + 180);
            UK2Node_VariableGet* GCnt = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), CurX + 160, SY + 80);
            UK2Node_CallFunction* App = DGRBP::AddSelfCall(G, TEXT("ApplyLineText"), CurX + 260, SY - 40);
            DGRBP::Connect(GCnt->FindPin(TEXT("L_Cnt")), App->FindPin(TEXT("Index")));
            DGRBP::Connect(LineS, App->FindPin(TEXT("Text")));
            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), CurX + 480, SY + 80);
            DGRBP::Connect(GCnt->FindPin(TEXT("L_Cnt")), Inc->FindPin(TEXT("A")));
            Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cnt"), CurX + 540, SY - 40);
            DGRBP::Connect(Inc->GetReturnValuePin(), SC->FindPin(TEXT("L_Cnt")));
            DGRBP::Exec(Br, App, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(App, SC);

            UK2Node_ExecutionSequence* Join = DGRBP::AddSequence(G, 1, CurX + 780, SY);
            DGRBP::Exec(SC, Join);
            DGRBP::Exec(Br, Join, UEdGraphSchema_K2::PN_Else);
            CurExec = Join;
            CurPin = TEXT("then_0");
            CurX += 960;
        };
        AddStatIfGt(LocStr->FindPin(TEXT("AlcMaxLabel")),    OldAM, NewAM, 0);
        AddStatIfGt(LocStr->FindPin(TEXT("HandLimitLabel")), OldHL, NewHL, 0);
        AddStatIfGt(LocStr->FindPin(TEXT("TricksLabel")),    OldTr, NewTr, 0);
        AddStatIfGt(LocStr->FindPin(TEXT("IronWillLabel")),  OldLP, NewLP, 0);
        AddStatIfGt(LocStr->FindPin(TEXT("SoulCapLabel")),   OldSC, NewSC, 0);

        // Compute TotalDuration = (L_Cnt - 1) * 0.14 + 0.35 + 2.8 + (L_Cnt - 1) * 0.12 + 0.45
        //                       = (L_Cnt - 1) * 0.26 + 3.60
        UK2Node_VariableGet* GFCnt = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), CurX, 140);
        UK2Node_CallFunction* Sub1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), CurX + 140, 140);
        DGRBP::Connect(GFCnt->FindPin(TEXT("L_Cnt")), Sub1->FindPin(TEXT("A")));
        Sub1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* Sub1F = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), CurX + 280, 140);
        DGRBP::Connect(Sub1->GetReturnValuePin(), Sub1F->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* MulStag = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), CurX + 420, 140);
        DGRBP::Connect(Sub1F->GetReturnValuePin(), MulStag->FindPin(TEXT("A")));
        MulStag->FindPin(TEXT("B"))->DefaultValue = TEXT("0.26");
        UK2Node_CallFunction* AddBase = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), CurX + 560, 140);
        DGRBP::Connect(MulStag->GetReturnValuePin(), AddBase->FindPin(TEXT("A")));
        AddBase->FindPin(TEXT("B"))->DefaultValue = TEXT("5.60");

        UK2Node_VariableSet* SetActCnt = DGRBP::AddVarSet(G, TEXT("ActiveLineCount"), CurX + 200, 0);
        DGRBP::Connect(GFCnt->FindPin(TEXT("L_Cnt")), SetActCnt->FindPin(TEXT("ActiveLineCount")));
        UK2Node_VariableSet* SetDur = DGRBP::AddVarSet(G, TEXT("TotalDuration"), CurX + 440, 0);
        DGRBP::Connect(AddBase->GetReturnValuePin(), SetDur->FindPin(TEXT("TotalDuration")));
        UK2Node_VariableSet* SetEl = DGRBP::AddVarSet(G, TEXT("ElapsedTime"), CurX + 680, 0);
        SetEl->FindPin(TEXT("ElapsedTime"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* SetLastL = DGRBP::AddVarSet(G, TEXT("LastToastLevel"), CurX + 900, 0);
        DGRBP::Connect(NewLv, SetLastL->FindPin(TEXT("LastToastLevel")));
        UK2Node_VariableSet* SetOn = DGRBP::AddVarSet(G, TEXT("bToastActive"), CurX + 1120, 0);
        SetOn->FindPin(TEXT("bToastActive"))->DefaultValue = TEXT("true");

        DGRBP::Exec(CurExec, SetActCnt, CurPin);
        DGRBP::Exec(SetActCnt, SetDur);
        DGRBP::Exec(SetDur, SetEl);
        DGRBP::Exec(SetEl, SetLastL);
        DGRBP::Exec(SetLastL, SetOn);

        // Soft level-up chime (SW_DGR_LevelUp @ 0.45 volume; SW_DGR_* SE SoundWaves carry SoundClassObject=SFX)
        UK2Node_CallFunction* MkS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), CurX + 1120, 160);
        MkS->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LevelUp.SW_DGR_LevelUp");
        UK2Node_CallFunction* CvS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), CurX + 1340, 160);
        DGRBP::Connect(MkS->GetReturnValuePin(), CvS->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LdS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), CurX + 1560, 0);
        DGRBP::Connect(CvS->GetReturnValuePin(), LdS->FindPin(TEXT("Asset")));
        UK2Node_DynamicCast* CastSnd = DGRBP::AddCast(G, USoundBase::StaticClass(), CurX + 1800, 0);
        DGRBP::Connect(LdS->GetReturnValuePin(), CastSnd->GetCastSourcePin());
        UK2Node_CallFunction* Play2D = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), CurX + 2040, 0);
        DGRBP::Connect(CastSnd->GetCastResultPin(), Play2D->FindPin(TEXT("Sound")));
        if (UEdGraphPin* Vol = Play2D->FindPin(TEXT("VolumeMultiplier"))) Vol->DefaultValue = TEXT("0.45");
        DGRBP::Exec(SetOn, LdS);
        DGRBP::Exec(LdS, CastSnd);
        DGRBP::Exec(CastSnd, Play2D);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // EventGraph: Construct (load Acumin_Pro_Condensed font) + Tick (smooth line-by-line fade & slide)
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
        if (!EG) return nullptr;

        // Construct
        UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
        UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 240, 160);
        MakeSoft->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed");
        UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 480, 160);
        DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFont = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 720, 0);
        DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadFont->FindPin(TEXT("Asset")));
        UK2Node_DynamicCast* CastFont = DGRBP::AddCast(EG, UFont::StaticClass(), 980, 0);
        DGRBP::Connect(LoadFont->GetReturnValuePin(), CastFont->GetCastSourcePin());
        DGRBP::Exec(ConstructEv, LoadFont);
        DGRBP::Exec(LoadFont, CastFont);

        UK2Node_MakeStruct* MakeFontHdr = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, 1220, 140);
        MakeFontHdr->StructType = FSlateFontInfo::StaticStruct();
        MakeFontHdr->AllocateDefaultPins();
        DGRBP::Connect(CastFont->GetCastResultPin(), MakeFontHdr->FindPin(TEXT("FontObject")));
        if (UEdGraphPin* S = MakeFontHdr->FindPin(TEXT("Size"))) S->DefaultValue = TEXT("30");

        UK2Node_MakeStruct* MakeFontRow = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, 1220, 260);
        MakeFontRow->StructType = FSlateFontInfo::StaticStruct();
        MakeFontRow->AllocateDefaultPins();
        DGRBP::Connect(CastFont->GetCastResultPin(), MakeFontRow->FindPin(TEXT("FontObject")));
        if (UEdGraphPin* S = MakeFontRow->FindPin(TEXT("Size"))) S->DefaultValue = TEXT("24");

        UEdGraphNode* PrevF = CastFont;
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            const int32 X = 1480 + i * 280;
            UK2Node_VariableGet* GTB = DGRBP::AddVarGet(EG, LineVars[i], X - 40, -100);
            UK2Node_CallFunction* SetF = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetFont"), X, 0);
            DGRBP::Connect(GTB->FindPin(LineVars[i]), SetF->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_MakeStruct* FInfo = (i == 0) ? MakeFontHdr : MakeFontRow;
            DGRBP::Connect(FInfo->FindPin(FSlateFontInfo::StaticStruct()->GetFName()), SetF->FindPin(TEXT("InFontInfo")));
            DGRBP::Exec(PrevF, SetF);
            PrevF = SetF;
        }

        // Tick(MyGeometry, InDeltaTime)
        UK2Node_Event* TickEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Tick"), 0, 560);
        UEdGraphPin* DeltaPin = TickEv->FindPin(TEXT("InDeltaTime"));
        UK2Node_VariableGet* GAct = DGRBP::AddVarGet(EG, TEXT("bToastActive"), 200, 700);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 360, 560);
        DGRBP::Exec(TickEv, BrAct);
        DGRBP::Connect(GAct->FindPin(TEXT("bToastActive")), BrAct->GetConditionPin());

        UK2Node_VariableGet* GEl = DGRBP::AddVarGet(EG, TEXT("ElapsedTime"), 540, 700);
        UK2Node_CallFunction* AddEl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 680, 700);
        DGRBP::Connect(GEl->FindPin(TEXT("ElapsedTime")), AddEl->FindPin(TEXT("A")));
        DGRBP::Connect(DeltaPin, AddEl->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetEl = DGRBP::AddVarSet(EG, TEXT("ElapsedTime"), 860, 560);
        DGRBP::Connect(AddEl->GetReturnValuePin(), SetEl->FindPin(TEXT("ElapsedTime")));
        DGRBP::Exec(BrAct, SetEl, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GD = DGRBP::AddVarGet(EG, TEXT("TotalDuration"), 900, 720);
        UK2Node_CallFunction* Done = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 1060, 720);
        DGRBP::Connect(GEl->FindPin(TEXT("ElapsedTime")), Done->FindPin(TEXT("A")));
        DGRBP::Connect(GD->FindPin(TEXT("TotalDuration")), Done->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrDone = DGRBP::AddBranch(EG, 1120, 560);
        DGRBP::Exec(SetEl, BrDone);
        DGRBP::Connect(Done->GetReturnValuePin(), BrDone->GetConditionPin());

        UK2Node_VariableSet* StopT = DGRBP::AddVarSet(EG, TEXT("bToastActive"), 1360, 480);
        StopT->FindPin(TEXT("bToastActive"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* HideEnd = DGRBP::AddSelfCall(EG, TEXT("HideAllLines"), 1580, 480);
        DGRBP::Exec(BrDone, StopT, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(StopT, HideEnd);

        // Animate each active line i: stagger in 0.14s (ease-out 0.35s), hold 2.8s, stagger out 0.12s (ease-in 0.40s)
        UK2Node_VariableGet* GAC = DGRBP::AddVarGet(EG, TEXT("ActiveLineCount"), 1180, 900);
        UK2Node_CallFunction* SubC1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 1320, 900);
        DGRBP::Connect(GAC->FindPin(TEXT("ActiveLineCount")), SubC1->FindPin(TEXT("A")));
        SubC1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* Cm1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1460, 900);
        DGRBP::Connect(SubC1->GetReturnValuePin(), Cm1F->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* OutBaseM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1600, 900);
        DGRBP::Connect(Cm1F->GetReturnValuePin(), OutBaseM->FindPin(TEXT("A")));
        OutBaseM->FindPin(TEXT("B"))->DefaultValue = TEXT("0.14");
        UK2Node_CallFunction* OutBase = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 1740, 900);
        DGRBP::Connect(OutBaseM->GetReturnValuePin(), OutBase->FindPin(TEXT("A")));
        OutBase->FindPin(TEXT("B"))->DefaultValue = TEXT("5.15"); // 0.35 fade-in + 2.8 hold

        UEdGraphNode* PrevAnim = BrDone;
        FName PrevAnimPin = UEdGraphSchema_K2::PN_Else;
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            const int32 LY = 760 + i * 260;
            UK2Node_CallFunction* LtCnt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1900, LY + 120);
            LtCnt->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(GAC->FindPin(TEXT("ActiveLineCount")), LtCnt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(EG, 2060, LY);
            DGRBP::Exec(PrevAnim, BrL, PrevAnimPin);
            DGRBP::Connect(LtCnt->GetReturnValuePin(), BrL->GetConditionPin());

            // tIn = Clamp((El - i*0.14) / 0.35, 0, 1); eIn = 1 - (1 - tIn)^3
            UK2Node_CallFunction* ElSubIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2220, LY + 100);
            DGRBP::Connect(GEl->FindPin(TEXT("ElapsedTime")), ElSubIn->FindPin(TEXT("A")));
            ElSubIn->FindPin(TEXT("B"))->DefaultValue = FString::SanitizeFloat(i * 0.14f);
            UK2Node_CallFunction* DivIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 2360, LY + 100);
            DGRBP::Connect(ElSubIn->GetReturnValuePin(), DivIn->FindPin(TEXT("A")));
            DivIn->FindPin(TEXT("B"))->DefaultValue = TEXT("0.35");
            UK2Node_CallFunction* ClmpIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 2500, LY + 100);
            DGRBP::Connect(DivIn->GetReturnValuePin(), ClmpIn->FindPin(TEXT("Value")));
            ClmpIn->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
            ClmpIn->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
            UK2Node_CallFunction* InvIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2640, LY + 100);
            InvIn->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            DGRBP::Connect(ClmpIn->GetReturnValuePin(), InvIn->FindPin(TEXT("B")));
            UK2Node_CallFunction* SqIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2780, LY + 100);
            DGRBP::Connect(InvIn->GetReturnValuePin(), SqIn->FindPin(TEXT("A")));
            DGRBP::Connect(InvIn->GetReturnValuePin(), SqIn->FindPin(TEXT("B")));
            UK2Node_CallFunction* CubIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2920, LY + 100);
            DGRBP::Connect(SqIn->GetReturnValuePin(), CubIn->FindPin(TEXT("A")));
            DGRBP::Connect(InvIn->GetReturnValuePin(), CubIn->FindPin(TEXT("B")));
            UK2Node_CallFunction* EIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 3060, LY + 100);
            EIn->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            DGRBP::Connect(CubIn->GetReturnValuePin(), EIn->FindPin(TEXT("B")));

            // tOut = Clamp((El - (OutBase + i*0.12)) / 0.40, 0, 1); eOut = tOut * tOut
            UK2Node_CallFunction* OutSt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 2220, LY + 180);
            DGRBP::Connect(OutBase->GetReturnValuePin(), OutSt->FindPin(TEXT("A")));
            OutSt->FindPin(TEXT("B"))->DefaultValue = FString::SanitizeFloat(i * 0.12f);
            UK2Node_CallFunction* ElSubOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2360, LY + 180);
            DGRBP::Connect(GEl->FindPin(TEXT("ElapsedTime")), ElSubOut->FindPin(TEXT("A")));
            DGRBP::Connect(OutSt->GetReturnValuePin(), ElSubOut->FindPin(TEXT("B")));
            UK2Node_CallFunction* DivOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 2500, LY + 180);
            DGRBP::Connect(ElSubOut->GetReturnValuePin(), DivOut->FindPin(TEXT("A")));
            DivOut->FindPin(TEXT("B"))->DefaultValue = TEXT("0.40");
            UK2Node_CallFunction* ClmpOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 2640, LY + 180);
            DGRBP::Connect(DivOut->GetReturnValuePin(), ClmpOut->FindPin(TEXT("Value")));
            ClmpOut->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
            ClmpOut->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
            UK2Node_CallFunction* EOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2780, LY + 180);
            DGRBP::Connect(ClmpOut->GetReturnValuePin(), EOut->FindPin(TEXT("A")));
            DGRBP::Connect(ClmpOut->GetReturnValuePin(), EOut->FindPin(TEXT("B")));

            // Alpha = eIn * (1 - eOut)
            UK2Node_CallFunction* OneMOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 3060, LY + 180);
            OneMOut->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            DGRBP::Connect(EOut->GetReturnValuePin(), OneMOut->FindPin(TEXT("B")));
            UK2Node_CallFunction* Alpha = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3220, LY + 120);
            DGRBP::Connect(EIn->GetReturnValuePin(), Alpha->FindPin(TEXT("A")));
            DGRBP::Connect(OneMOut->GetReturnValuePin(), Alpha->FindPin(TEXT("B")));

            // OffsetX = (1 - eIn) * 28.0 + eOut * 20.0
            UK2Node_CallFunction* OneMIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 3220, LY + 200);
            OneMIn->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
            DGRBP::Connect(EIn->GetReturnValuePin(), OneMIn->FindPin(TEXT("B")));
            UK2Node_CallFunction* SlideIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3360, LY + 200);
            DGRBP::Connect(OneMIn->GetReturnValuePin(), SlideIn->FindPin(TEXT("A")));
            SlideIn->FindPin(TEXT("B"))->DefaultValue = TEXT("28.0");
            UK2Node_CallFunction* SlideOut = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3360, LY + 250);
            DGRBP::Connect(EOut->GetReturnValuePin(), SlideOut->FindPin(TEXT("A")));
            SlideOut->FindPin(TEXT("B"))->DefaultValue = TEXT("20.0");
            UK2Node_CallFunction* OffX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 3500, LY + 200);
            DGRBP::Connect(SlideIn->GetReturnValuePin(), OffX->FindPin(TEXT("A")));
            DGRBP::Connect(SlideOut->GetReturnValuePin(), OffX->FindPin(TEXT("B")));
            UK2Node_CallFunction* MkVec = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), 3640, LY + 200);
            DGRBP::Connect(OffX->GetReturnValuePin(), MkVec->FindPin(TEXT("X")));
            MkVec->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.0");

            UK2Node_VariableGet* GL = DGRBP::AddVarGet(EG, LineVars[i], 3240, LY - 80);
            UK2Node_CallFunction* SetOp = DGRBP::AddCall(EG, UWidget::StaticClass(), TEXT("SetRenderOpacity"), 3400, LY - 20);
            DGRBP::Connect(GL->FindPin(LineVars[i]), SetOp->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(Alpha->GetReturnValuePin(), SetOp->FindPin(TEXT("InOpacity")));
            UK2Node_CallFunction* SetTr = DGRBP::AddCall(EG, UWidget::StaticClass(), TEXT("SetRenderTranslation"), 3760, LY - 20);
            DGRBP::Connect(GL->FindPin(LineVars[i]), SetTr->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkVec->GetReturnValuePin(), SetTr->FindPin(TEXT("Translation")));

            DGRBP::Exec(BrL, SetOp, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetOp, SetTr);
            PrevAnim = SetTr;
            PrevAnimPin = UEdGraphSchema_K2::PN_Then;
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

} // namespace DGRLevelUpToast
