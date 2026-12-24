#pragma once

#include "DGRBlueprintBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Engine/Texture2D.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "FSDGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"

namespace DGRSubtitles {

inline UWidgetBlueprint* BuildSubtitlesOverlay(FString& OutErr) {
    UDataTable* LocBarFemmeDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Bar_Femme.DT_DGR_Loc_Bar_Femme"), OutErr);
    if (!LocBarFemmeDT) {
        OutErr = TEXT("DT_DGR_Loc_Bar_Femme not found");
        return nullptr;
    }

    UBlueprint* BaseBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SubtitlesOverlay"),
        UUserWidget::StaticClass(),
        UWidgetBlueprint::StaticClass(),
        UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_SubtitlesOverlay");
        return nullptr;
    }

    // Build WidgetTree: RootCanvas -> SubtitleContainer (Border) -> SubtitleStack (VerticalBox) -> Line0..Line2 (TextBlock)
    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = RootCanvas;

    UBorder* Container = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SubtitleContainer"));
    Container->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        Container->SetBrushFromTexture(DlgBoxTex);
        Container->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.90f));
    } else {
        Container->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.082f, 0.88f));
    }
    Container->SetPadding(FMargin(14.0f, 6.0f, 14.0f, 6.0f));
    Container->SetVisibility(ESlateVisibility::Collapsed);

    if (UCanvasPanelSlot* BorderSlot = RootCanvas->AddChildToCanvas(Container)) {
        BorderSlot->SetAnchors(FAnchors(0.5f, 0.75f, 0.5f, 0.75f));
        BorderSlot->SetAlignment(FVector2D(0.5f, 1.0f));
        BorderSlot->SetAutoSize(true);
        BorderSlot->SetPosition(FVector2D(0.0f, 0.0f));
    }

    USizeBox* SubSizeBox = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SubtitleSizeBox"));
    SubSizeBox->bIsVariable = true;
    SubSizeBox->SetMinDesiredWidth(580.0f);
    SubSizeBox->SetMaxDesiredWidth(860.0f);
    Container->SetContent(SubSizeBox);

    UVerticalBox* Stack = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SubtitleStack"));
    Stack->bIsVariable = true;
    SubSizeBox->SetContent(Stack);

    auto MakeLineText = [&](const TCHAR* Name) -> UTextBlock* {
        UTextBlock* TB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.94f, 0.88f, 1.0f)));
        TB->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
        TB->SetJustification(ETextJustify::Center);
        TB->SetAutoWrapText(true);
        TB->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* VSlot = Stack->AddChildToVerticalBox(TB)) {
            VSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 2.0f));
            VSlot->SetHorizontalAlignment(HAlign_Fill);
        }
        return TB;
    };

    MakeLineText(TEXT("Line0Text"));
    MakeLineText(TEXT("Line1Text"));
    MakeLineText(TEXT("Line2Text"));

    // Member variables for stack expiration & diagnostics
    DGRBP::AddVariable(WBP, TEXT("Line0ExpireTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("Line1ExpireTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("Line2ExpireTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(WBP, TEXT("LastDisplayedText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(WBP, TEXT("LastResolvedLocale"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));
    DGRBP::AddVariable(WBP, TEXT("DisplayedLineCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // --- Function: ResolveDGRLocale(InCulture: FString) -> FString ---
    // Exact 28 DRG <-> 15 DGR locale mapping (SPEC.md §4.3):
    // Direct (12): en, ja, ko, ru, fr, de, es-ES->es, es-419->es_419, it, pt-BR->pt_br, pl, tr
    // Remap (3): zh-CN->zh_hans, zh-TW->zh_hant, en-drg->en (+ zh-Hans/zh-Hant/th/es passthrough)
    // Fallback (13+): en
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("ResolveDGRLocale"), Entry);
        UEdGraphPin* InCultPin = Entry->CreateUserDefinedPin(
            TEXT("InCulture"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Out"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));

        UK2Node_VariableSet* InitOut = DGRBP::AddLocalVarSet(G, G, TEXT("L_Out"), 240, 0);
        InitOut->FindPin(TEXT("L_Out"))->DefaultValue = TEXT("en");
        DGRBP::Exec(Entry, InitOut);

        struct FLocMapEntry { const TCHAR* Cult; const TCHAR* Col; };
        const TArray<FLocMapEntry> Mappings = {
            { TEXT("en"),      TEXT("en") },
            { TEXT("en-drg"),  TEXT("en") },
            { TEXT("ja"),      TEXT("ja") },
            { TEXT("ko"),      TEXT("ko") },
            { TEXT("ru"),      TEXT("ru") },
            { TEXT("fr"),      TEXT("fr") },
            { TEXT("de"),      TEXT("de") },
            { TEXT("es-ES"),   TEXT("es") },
            { TEXT("es"),      TEXT("es") },
            { TEXT("es-419"),  TEXT("es_419") },
            { TEXT("it"),      TEXT("it") },
            { TEXT("pt-BR"),   TEXT("pt_br") },
            { TEXT("pl"),      TEXT("pl") },
            { TEXT("tr"),      TEXT("tr") },
            { TEXT("zh-CN"),   TEXT("zh_hans") },
            { TEXT("zh-Hans"), TEXT("zh_hans") },
            { TEXT("zh-TW"),   TEXT("zh_hant") },
            { TEXT("zh-Hant"), TEXT("zh_hant") },
            { TEXT("th"),      TEXT("th") },
        };

        UEdGraphNode* Prev = InitOut;
        FName PrevOutPin = UEdGraphSchema_K2::PN_Then;
        TArray<UEdGraphNode*> MatchSets;

        for (int32 i = 0; i < Mappings.Num(); ++i) {
            const int32 X = 520 + i * 320;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), X, 160);
            DGRBP::Connect(InCultPin, Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = Mappings[i].Cult;

            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 140, 0);
            DGRBP::Exec(Prev, Br, PrevOutPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_VariableSet* SetCol = DGRBP::AddLocalVarSet(G, G, TEXT("L_Out"), X + 220, -180);
            SetCol->FindPin(TEXT("L_Out"))->DefaultValue = Mappings[i].Col;
            DGRBP::Exec(Br, SetCol, UEdGraphSchema_K2::PN_Then);
            MatchSets.Add(SetCol);

            Prev = Br;
            PrevOutPin = UEdGraphSchema_K2::PN_Else;
        }

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 520 + Mappings.Num() * 320 + 240, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) {
            Res->AllocateDefaultPins();
        }
        UEdGraphPin* OutColPin = Res->CreateUserDefinedPin(
            TEXT("LocaleColumn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);

        UK2Node_VariableGet* GetOut = DGRBP::AddLocalVarGet(G, G, TEXT("L_Out"), 520 + Mappings.Num() * 320 + 40, 140);
        DGRBP::Connect(GetOut->FindPin(TEXT("L_Out")), OutColPin);

        DGRBP::Exec(Prev, Res, PrevOutPin);
        for (UEdGraphNode* MS : MatchSets) {
            DGRBP::Exec(MS, Res);
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // --- Function: GetLocalizedBarFemmeText(RowName: FName, CultureOverride: FString) -> FString ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("GetLocalizedBarFemmeText"), Entry);
        UEdGraphPin* InRowPin = Entry->CreateUserDefinedPin(
            TEXT("RowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UEdGraphPin* InCultOverride = Entry->CreateUserDefinedPin(
            TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Cult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Col"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Text"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        // Determine culture: CultureOverride if non-empty, else GetCurrentCulture()
        UK2Node_CallFunction* OverLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 240, 160);
        DGRBP::Connect(InCultOverride, OverLen->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasOver = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 420, 160);
        DGRBP::Connect(OverLen->GetReturnValuePin(), HasOver->FindPin(TEXT("A")));
        HasOver->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_IfThenElse* BrOver = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrOver);
        DGRBP::Connect(HasOver->GetReturnValuePin(), BrOver->GetConditionPin());

        UK2Node_VariableSet* SetCultOver = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cult"), 860, -100);
        DGRBP::Connect(InCultOverride, SetCultOver->FindPin(TEXT("L_Cult")));
        DGRBP::Exec(BrOver, SetCultOver, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetCurCult = DGRBP::AddCall(G, UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture"), 840, 160);
        UK2Node_VariableSet* SetCultCur = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cult"), 1080, 100);
        DGRBP::Connect(GetCurCult->GetReturnValuePin(), SetCultCur->FindPin(TEXT("L_Cult")));
        DGRBP::Exec(BrOver, SetCultCur, UEdGraphSchema_K2::PN_Else);

        // ResolveDGRLocale(L_Cult) -> L_Col & LastResolvedLocale
        UK2Node_VariableGet* GetCult = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cult"), 1320, 140);
        UK2Node_CallFunction* CallRes = DGRBP::AddSelfCall(G, TEXT("ResolveDGRLocale"), 1480, 0);
        DGRBP::Connect(GetCult->FindPin(TEXT("L_Cult")), CallRes->FindPin(TEXT("InCulture")));
        DGRBP::Exec(SetCultOver, CallRes);
        DGRBP::Exec(SetCultCur, CallRes);

        UK2Node_VariableSet* SetCol = DGRBP::AddLocalVarSet(G, G, TEXT("L_Col"), 1760, 0);
        DGRBP::Connect(CallRes->FindPin(TEXT("LocaleColumn")), SetCol->FindPin(TEXT("L_Col")));
        DGRBP::Exec(CallRes, SetCol);

        UK2Node_VariableSet* SetLastLoc = DGRBP::AddVarSet(G, TEXT("LastResolvedLocale"), 2000, 0);
        DGRBP::Connect(CallRes->FindPin(TEXT("LocaleColumn")), SetLastLoc->FindPin(TEXT("LastResolvedLocale")));
        DGRBP::Exec(SetCol, SetLastLoc);

        // Lookup DT_DGR_Loc_Bar_Femme
        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, LocBarFemmeDT, 2280, 0);
        DGRBP::Connect(InRowPin, GetRow->GetRowNamePin());
        DGRBP::Exec(SetLastLoc, GetRow);

        UK2Node_BreakStruct* BrkRow = DGRBP::AddBreakStruct(G, LocBarFemmeDT->RowStruct, 2600, 260);
        DGRBP::Connect(GetRow->GetResultPin(), BrkRow->FindPin(LocBarFemmeDT->RowStruct->GetFName()));

        // Default to "en"
        UK2Node_VariableSet* SetEnDef = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), 2640, 0);
        DGRBP::Connect(DGRBP::FindStructPin(BrkRow, TEXT("en")), SetEnDef->FindPin(TEXT("L_Text")));
        DGRBP::Exec(GetRow, SetEnDef);

        // Match L_Col against the 14 non-en columns
        const TArray<FString> NonEnCols = {
            TEXT("ru"), TEXT("ja"), TEXT("zh_hans"), TEXT("zh_hant"), TEXT("ko"),
            TEXT("fr"), TEXT("de"), TEXT("pl"), TEXT("pt_br"), TEXT("es"),
            TEXT("es_419"), TEXT("it"), TEXT("tr"), TEXT("th")
        };

        UK2Node_VariableGet* GetCol = DGRBP::AddLocalVarGet(G, G, TEXT("L_Col"), 2860, 200);
        UEdGraphNode* Prev = SetEnDef;
        FName PrevOutPin = UEdGraphSchema_K2::PN_Then;
        TArray<UEdGraphNode*> ColSets;

        for (int32 i = 0; i < NonEnCols.Num(); ++i) {
            const int32 X = 2960 + i * 320;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), X, 160);
            DGRBP::Connect(GetCol->FindPin(TEXT("L_Col")), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = NonEnCols[i];

            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 140, 0);
            DGRBP::Exec(Prev, Br, PrevOutPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_VariableSet* SetTxt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), X + 220, -180);
            DGRBP::Connect(DGRBP::FindStructPin(BrkRow, NonEnCols[i]), SetTxt->FindPin(TEXT("L_Text")));
            DGRBP::Exec(Br, SetTxt, UEdGraphSchema_K2::PN_Then);
            ColSets.Add(SetTxt);

            Prev = Br;
            PrevOutPin = UEdGraphSchema_K2::PN_Else;
        }

        const int32 EndX = 2960 + NonEnCols.Num() * 320 + 260;
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, EndX, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) {
            Res->AllocateDefaultPins();
        }
        UEdGraphPin* OutTxtPin = Res->CreateUserDefinedPin(
            TEXT("LocalizedText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);

        UK2Node_VariableGet* GetTxt = DGRBP::AddLocalVarGet(G, G, TEXT("L_Text"), EndX - 180, 140);
        DGRBP::Connect(GetTxt->FindPin(TEXT("L_Text")), OutTxtPin);

        DGRBP::Exec(GetRow, Res, GetRow->GetRowNotFoundPin()->PinName);
        DGRBP::Exec(Prev, Res, PrevOutPin);
        for (UEdGraphNode* CS : ColSets) {
            DGRBP::Exec(CS, Res);
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // --- Function: AddSubtitleLine(InSpeaker: FString, InText: FString, InDuration: float) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("AddSubtitleLine"), Entry);
        UEdGraphPin* InSpk = Entry->CreateUserDefinedPin(
            TEXT("InSpeaker"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* InTxt = Entry->CreateUserDefinedPin(
            TEXT("InText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* InDur = Entry->CreateUserDefinedPin(
            TEXT("InDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        // Guard 1: IsValid(GetFSDGameUserSettings()) && GetShowSubtitles() == true
        UK2Node_CallFunction* GetSettings = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 220, 140);
        UK2Node_CallFunction* ValSettings = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetSettings->GetReturnValuePin(), ValSettings->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSettings = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(Entry, BrSettings);
        DGRBP::Connect(ValSettings->GetReturnValuePin(), BrSettings->GetConditionPin());

        UK2Node_CallFunction* GetShowSub = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"), 600, 140);
        DGRBP::Connect(GetSettings->GetReturnValuePin(), GetShowSub->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 760, 0);
        DGRBP::Exec(BrSettings, BrShow, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(GetShowSub->GetReturnValuePin(), BrShow->GetConditionPin());

        // Guard 2: Len(InText) > 0
        UK2Node_CallFunction* TxtLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 880, 140);
        DGRBP::Connect(InTxt, TxtLen->FindPin(TEXT("S")));
        UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1060, 140);
        DGRBP::Connect(TxtLen->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
        Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrNonEmpty = DGRBP::AddBranch(G, 1240, 0);
        DGRBP::Exec(BrShow, BrNonEmpty, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Gt0->GetReturnValuePin(), BrNonEmpty->GetConditionPin());

        // Format: Speaker + ": " + Text
        UK2Node_CallFunction* C1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1440, 160);
        DGRBP::Connect(InSpk, C1->FindPin(TEXT("A")));
        C1->FindPin(TEXT("B"))->DefaultValue = TEXT(": ");
        UK2Node_CallFunction* C2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1640, 160);
        DGRBP::Connect(C1->GetReturnValuePin(), C2->FindPin(TEXT("A")));
        DGRBP::Connect(InTxt, C2->FindPin(TEXT("B")));
        UK2Node_CallFunction* StrToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1860, 160);
        DGRBP::Connect(C2->GetReturnValuePin(), StrToText->FindPin(TEXT("InString")));

        // Shift stack: Line2 <- Line1, Line1 <- Line0, Line0 <- New
        UK2Node_VariableGet* GetL0 = DGRBP::AddVarGet(G, TEXT("Line0Text"), 1900, 320);
        UK2Node_VariableGet* GetL1 = DGRBP::AddVarGet(G, TEXT("Line1Text"), 1900, 380);
        UK2Node_VariableGet* GetL2 = DGRBP::AddVarGet(G, TEXT("Line2Text"), 1900, 440);

        UK2Node_CallFunction* GetT1 = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("GetText"), 2120, 380);
        DGRBP::Connect(GetL1->FindPin(TEXT("Line1Text")), GetT1->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetT2 = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 2160, 0);
        DGRBP::Connect(GetL2->FindPin(TEXT("Line2Text")), SetT2->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetT1->GetReturnValuePin(), SetT2->FindPin(TEXT("InText")));
        DGRBP::Exec(BrNonEmpty, SetT2, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetE1 = DGRBP::AddVarGet(G, TEXT("Line1ExpireTime"), 2380, 140);
        UK2Node_VariableSet* SetE2 = DGRBP::AddVarSet(G, TEXT("Line2ExpireTime"), 2440, 0);
        DGRBP::Connect(GetE1->FindPin(TEXT("Line1ExpireTime")), SetE2->FindPin(TEXT("Line2ExpireTime")));
        DGRBP::Exec(SetT2, SetE2);

        UK2Node_CallFunction* GetV1 = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("GetVisibility"), 2640, 140);
        DGRBP::Connect(GetL1->FindPin(TEXT("Line1Text")), GetV1->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetV2 = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 2720, 0);
        DGRBP::Connect(GetL2->FindPin(TEXT("Line2Text")), SetV2->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetV1->GetReturnValuePin(), SetV2->FindPin(TEXT("InVisibility")));
        DGRBP::Exec(SetE2, SetV2);

        UK2Node_CallFunction* GetT0 = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("GetText"), 2940, 320);
        DGRBP::Connect(GetL0->FindPin(TEXT("Line0Text")), GetT0->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetT1 = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 3000, 0);
        DGRBP::Connect(GetL1->FindPin(TEXT("Line1Text")), SetT1->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetT0->GetReturnValuePin(), SetT1->FindPin(TEXT("InText")));
        DGRBP::Exec(SetV2, SetT1);

        UK2Node_VariableGet* GetE0 = DGRBP::AddVarGet(G, TEXT("Line0ExpireTime"), 3220, 140);
        UK2Node_VariableSet* SetE1 = DGRBP::AddVarSet(G, TEXT("Line1ExpireTime"), 3280, 0);
        DGRBP::Connect(GetE0->FindPin(TEXT("Line0ExpireTime")), SetE1->FindPin(TEXT("Line1ExpireTime")));
        DGRBP::Exec(SetT1, SetE1);

        UK2Node_CallFunction* GetV0 = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("GetVisibility"), 3480, 140);
        DGRBP::Connect(GetL0->FindPin(TEXT("Line0Text")), GetV0->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetV1 = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3560, 0);
        DGRBP::Connect(GetL1->FindPin(TEXT("Line1Text")), SetV1->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetV0->GetReturnValuePin(), SetV1->FindPin(TEXT("InVisibility")));
        DGRBP::Exec(SetE1, SetV1);

        // Set Line0Text, Line0ExpireTime = Now + Max(Duration, 1.5), Line0 Visible, Container Visible
        UK2Node_CallFunction* SetT0 = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 3840, 0);
        DGRBP::Connect(GetL0->FindPin(TEXT("Line0Text")), SetT0->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(StrToText->GetReturnValuePin(), SetT0->FindPin(TEXT("InText")));
        DGRBP::Exec(SetV1, SetT0);

        UK2Node_CallFunction* GetNow = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 3980, 180);
        UK2Node_CallFunction* SafeDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 3980, 260);
        DGRBP::Connect(InDur, SafeDur->FindPin(TEXT("A")));
        SafeDur->FindPin(TEXT("B"))->DefaultValue = TEXT("1.5");
        UK2Node_CallFunction* AddExp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4180, 200);
        DGRBP::Connect(GetNow->GetReturnValuePin(), AddExp->FindPin(TEXT("A")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), AddExp->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetE0 = DGRBP::AddVarSet(G, TEXT("Line0ExpireTime"), 4160, 0);
        DGRBP::Connect(AddExp->GetReturnValuePin(), SetE0->FindPin(TEXT("Line0ExpireTime")));
        DGRBP::Exec(SetT0, SetE0);

        UK2Node_CallFunction* SetV0 = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 4440, 0);
        DGRBP::Connect(GetL0->FindPin(TEXT("Line0Text")), SetV0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetV0->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("HitTestInvisible");
        DGRBP::Exec(SetE0, SetV0);

        UK2Node_VariableGet* GetCont = DGRBP::AddVarGet(G, TEXT("SubtitleContainer"), 4660, 140);
        UK2Node_CallFunction* SetContVis = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 4720, 0);
        DGRBP::Connect(GetCont->FindPin(TEXT("SubtitleContainer")), SetContVis->FindPin(UEdGraphSchema_K2::PN_Self));
        SetContVis->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("HitTestInvisible");
        DGRBP::Exec(SetV0, SetContVis);

        // Diagnostics: LastDisplayedText & DisplayedLineCount++
        UK2Node_VariableSet* SetLastTxt = DGRBP::AddVarSet(G, TEXT("LastDisplayedText"), 5000, 0);
        DGRBP::Connect(C2->GetReturnValuePin(), SetLastTxt->FindPin(TEXT("LastDisplayedText")));
        DGRBP::Exec(SetContVis, SetLastTxt);

        UK2Node_VariableGet* GetDC = DGRBP::AddVarGet(G, TEXT("DisplayedLineCount"), 5200, 140);
        UK2Node_CallFunction* IncDC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5340, 140);
        DGRBP::Connect(GetDC->FindPin(TEXT("DisplayedLineCount")), IncDC->FindPin(TEXT("A")));
        IncDC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetDC = DGRBP::AddVarSet(G, TEXT("DisplayedLineCount"), 5340, 0);
        DGRBP::Connect(IncDC->GetReturnValuePin(), SetDC->FindPin(TEXT("DisplayedLineCount")));
        DGRBP::Exec(SetLastTxt, SetDC);
    }

    // --- Function: RefreshExpiredLines() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshExpiredLines"), Entry);
        DGRBP::AddLocalVariable(WBP, G, TEXT("L_AnyVis"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_VariableSet* ResetAny = DGRBP::AddLocalVarSet(G, G, TEXT("L_AnyVis"), 220, 0);
        ResetAny->FindPin(TEXT("L_AnyVis"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, ResetAny);

        UK2Node_CallFunction* GetNow = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 220, 180);

        struct FSubLineVar { FName TextVar; FName ExpVar; };
        const TArray<FSubLineVar> Lines = {
            { FName(TEXT("Line0Text")), FName(TEXT("Line0ExpireTime")) },
            { FName(TEXT("Line1Text")), FName(TEXT("Line1ExpireTime")) },
            { FName(TEXT("Line2Text")), FName(TEXT("Line2ExpireTime")) }
        };

        UEdGraphNode* Cur = ResetAny;
        for (int32 i = 0; i < Lines.Num(); ++i) {
            const int32 X = 500 + i * 900;
            UK2Node_VariableGet* GetExp = DGRBP::AddVarGet(G, Lines[i].ExpVar, X, 160);
            UK2Node_CallFunction* StillAlive = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), X + 180, 160);
            DGRBP::Connect(GetExp->FindPin(Lines[i].ExpVar), StillAlive->FindPin(TEXT("A")));
            DGRBP::Connect(GetNow->GetReturnValuePin(), StillAlive->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrAlive = DGRBP::AddBranch(G, X + 360, 0);
            DGRBP::Exec(Cur, BrAlive);
            DGRBP::Connect(StillAlive->GetReturnValuePin(), BrAlive->GetConditionPin());

            UK2Node_VariableSet* MarkVis = DGRBP::AddLocalVarSet(G, G, TEXT("L_AnyVis"), X + 580, -100);
            MarkVis->FindPin(TEXT("L_AnyVis"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrAlive, MarkVis, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(G, Lines[i].TextVar, X + 540, 220);
            UK2Node_CallFunction* HideTB = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), X + 580, 100);
            DGRBP::Connect(GetTB->FindPin(Lines[i].TextVar), HideTB->FindPin(UEdGraphSchema_K2::PN_Self));
            HideTB->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
            DGRBP::Exec(BrAlive, HideTB, UEdGraphSchema_K2::PN_Else);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 820, 0);
            DGRBP::Exec(MarkVis, Merge);
            DGRBP::Exec(HideTB, Merge);
            Cur = Merge;
        }

        const int32 EndX = 500 + Lines.Num() * 900 + 80;
        UK2Node_VariableGet* GetAny = DGRBP::AddLocalVarGet(G, G, TEXT("L_AnyVis"), EndX, 140);
        UK2Node_IfThenElse* BrAny = DGRBP::AddBranch(G, EndX + 180, 0);
        DGRBP::Exec(Cur, BrAny);
        DGRBP::Connect(GetAny->FindPin(TEXT("L_AnyVis")), BrAny->GetConditionPin());

        UK2Node_VariableGet* GetCont = DGRBP::AddVarGet(G, TEXT("SubtitleContainer"), EndX + 380, 140);
        UK2Node_CallFunction* HideCont = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), EndX + 420, 100);
        DGRBP::Connect(GetCont->FindPin(TEXT("SubtitleContainer")), HideCont->FindPin(UEdGraphSchema_K2::PN_Self));
        HideCont->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrAny, HideCont, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: ClearSubtitles() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("ClearSubtitles"), Entry);

        UK2Node_VariableSet* E0 = DGRBP::AddVarSet(G, TEXT("Line0ExpireTime"), 240, 0);
        E0->FindPin(TEXT("Line0ExpireTime"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* E1 = DGRBP::AddVarSet(G, TEXT("Line1ExpireTime"), 500, 0);
        E1->FindPin(TEXT("Line1ExpireTime"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* E2 = DGRBP::AddVarSet(G, TEXT("Line2ExpireTime"), 760, 0);
        E2->FindPin(TEXT("Line2ExpireTime"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(Entry, E0);
        DGRBP::Exec(E0, E1);
        DGRBP::Exec(E1, E2);

        UEdGraphNode* Cur = E2;
        const TCHAR* HideVars[4] = { TEXT("Line0Text"), TEXT("Line1Text"), TEXT("Line2Text"), TEXT("SubtitleContainer") };
        for (int32 i = 0; i < 4; ++i) {
            const int32 X = 1040 + i * 280;
            UK2Node_VariableGet* GetW = DGRBP::AddVarGet(G, HideVars[i], X, 120);
            UK2Node_CallFunction* HideW = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), X + 80, 0);
            DGRBP::Connect(GetW->FindPin(HideVars[i]), HideW->FindPin(UEdGraphSchema_K2::PN_Self));
            HideW->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
            DGRBP::Exec(Cur, HideW);
            Cur = HideW;
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    // EventGraph: Construct -> load native DRG font (/Game/Art/Fonts/Acumin_Pro_Condensed) & apply to Line0..Line2 + 0.1s timer RefreshExpiredLines
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
    if (!EG) return nullptr;
        UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);

        UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 240, 180);
        MakeSoft->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed");
        UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 500, 180);
        DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadFont = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 760, 0);
        DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadFont->FindPin(TEXT("Asset")));
        DGRBP::Exec(ConstructEv, LoadFont);

        UK2Node_DynamicCast* CastFont = DGRBP::AddCast(EG, UFont::StaticClass(), 1060, 0);
        DGRBP::Connect(LoadFont->GetReturnValuePin(), CastFont->GetCastSourcePin());
        DGRBP::Exec(LoadFont, CastFont);

        UK2Node_MakeStruct* MakeFontInfo = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, 1340, 180);
        MakeFontInfo->StructType = FSlateFontInfo::StaticStruct();
        MakeFontInfo->AllocateDefaultPins();
        DGRBP::Connect(CastFont->GetCastResultPin(), MakeFontInfo->FindPin(TEXT("FontObject")));
        if (UEdGraphPin* SizePin = MakeFontInfo->FindPin(TEXT("Size"))) {
            SizePin->DefaultValue = TEXT("18");
        }

        const TArray<FName> LineVars = { TEXT("Line0Text"), TEXT("Line1Text"), TEXT("Line2Text") };
        UEdGraphNode* PrevFontExec = CastFont;
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            const int32 X = 1400 + i * 320;
            UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(EG, LineVars[i], X - 60, -120);
            UK2Node_CallFunction* SetFnt = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetFont"), X, 0);
            DGRBP::Connect(GetTB->FindPin(LineVars[i]), SetFnt->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MakeFontInfo->FindPin(FSlateFontInfo::StaticStruct()->GetFName()), SetFnt->FindPin(TEXT("InFontInfo")));
            DGRBP::Exec(PrevFontExec, SetFnt);
            PrevFontExec = SetFnt;
        }

        UK2Node_CallFunction* TimerRef = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2460, 0);
        TimerRef->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RefreshExpiredLines");
        TimerRef->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.1");
        TimerRef->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(PrevFontExec, TimerRef);
        DGRBP::Exec(CastFont, TimerRef, UEdGraphSchema_K2::PN_CastFailed);
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

} // namespace DGRSubtitles
