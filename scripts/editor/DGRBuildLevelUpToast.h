#pragma once

#include "DGRBlueprintBuilder.h"
#include "k2/DGRK2ToastQueue.h"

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

    // Add FIFO queue helpers BEFORE ShowLevelUpToast & Tick so both use the same non-overlapping queue
    if (!DGRK2::AddToastQueueSupport(WBP, OutErr)) return nullptr;

    // ShowLevelUpToast(OldLevel, NewLevel, OldAlcMax, NewAlcMax, OldHandLim, NewHandLim, OldTricks, NewTricks, OldLP, NewLP, OldSoulCap, NewSoulCap)
    // Builds up to 6 lines and routes through EnqueueEncodedToast so level-up, soul-absorbed, and souls-ejected toasts NEVER overlap!
    {
        FK2Diag QDiag;
        const FEdGraphPinType IntT = FK2Emitter::PinInt();
        const FEdGraphPinType StrT = FK2Emitter::PinString();
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ShowLevelUpToast"), QDiag, {
            FK2ParamSpec::In(TEXT("OldLevel"),   IntT),
            FK2ParamSpec::In(TEXT("NewLevel"),   IntT),
            FK2ParamSpec::In(TEXT("OldAlcMax"),  IntT),
            FK2ParamSpec::In(TEXT("NewAlcMax"),  IntT),
            FK2ParamSpec::In(TEXT("OldHandLim"), IntT),
            FK2ParamSpec::In(TEXT("NewHandLim"), IntT),
            FK2ParamSpec::In(TEXT("OldTricks"),  IntT),
            FK2ParamSpec::In(TEXT("NewTricks"),  IntT),
            FK2ParamSpec::In(TEXT("OldLP"),      IntT),
            FK2ParamSpec::In(TEXT("NewLP"),      IntT),
            FK2ParamSpec::In(TEXT("OldSoulCap"), IntT),
            FK2ParamSpec::In(TEXT("NewSoulCap"), IntT),
        });
        F.Set(TEXT("LastToastLevel"), F.Param(TEXT("NewLevel")));
        FK2Val Cult = F.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentLanguage"));
        FK2Val HdrPref, LblAlc, LblHnd, LblTrk, LblLP, LblSC;
        F.Call(LocClass, TEXT("GetLevelUpToastStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), Cult),
            FK2Arg::Out(HdrPref, TEXT("HeaderPrefix")),
            FK2Arg::Out(LblAlc,  TEXT("AlcMaxLabel")),
            FK2Arg::Out(LblHnd,  TEXT("HandLimitLabel")),
            FK2Arg::Out(LblTrk,  TEXT("TricksLabel")),
            FK2Arg::Out(LblLP,   TEXT("IronWillLabel")),
            FK2Arg::Out(LblSC,   TEXT("SoulCapLabel")),
        });
        auto I2S = [&](const FK2Val& V) {
            return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
        };
        auto StatLine = [&](const FK2Val& Lbl, const FK2Val& OldV, const FK2Val& NewV) {
            FK2Val Txt = Lbl + I2S(OldV) + F.Str(TEXT(" → ")) + I2S(NewV);
            return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), Txt),
                FK2Arg::Named(TEXT("B"), F.Str(TEXT(""))),
                FK2Arg::Named(TEXT("bPickA"), NewV > OldV),
            });
        };
        FK2Val Sep = F.Str(TEXT("\t"));
        FK2Val L0 = HdrPref + I2S(F.Param(TEXT("OldLevel"))) + F.Str(TEXT(" → ")) + I2S(F.Param(TEXT("NewLevel")));
        FK2Val L1 = StatLine(LblAlc, F.Param(TEXT("OldAlcMax")),  F.Param(TEXT("NewAlcMax")));
        FK2Val L2 = StatLine(LblHnd, F.Param(TEXT("OldHandLim")), F.Param(TEXT("NewHandLim")));
        FK2Val L3 = StatLine(LblTrk, F.Param(TEXT("OldTricks")),  F.Param(TEXT("NewTricks")));
        FK2Val L4 = StatLine(LblLP,  F.Param(TEXT("OldLP")),      F.Param(TEXT("NewLP")));
        FK2Val L5 = StatLine(LblSC,  F.Param(TEXT("OldSoulCap")), F.Param(TEXT("NewSoulCap")));
        FK2Val Payload = L0 + Sep + L1 + Sep + L2 + Sep + L3 + Sep + L4 + Sep + L5 + Sep + F.Str(TEXT("levelup"));
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Payload) });
        F.End();
        if (QDiag.HasErrors()) {
            OutErr = QDiag.FormatSummary();
            return nullptr;
        }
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
        UK2Node_CallFunction* DeqNext = DGRBP::AddSelfCall(EG, TEXT("TryDequeueNextToast"), 1800, 480);
        DGRBP::Exec(BrDone, StopT, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(StopT, HideEnd);
        DGRBP::Exec(HideEnd, DeqNext);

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
