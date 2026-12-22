#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildPlayerProgressSSOT.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerState.h"
#include "K2Node_MakeStruct.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"

namespace DGRScreens {

namespace Detail {

inline UTextBlock* MakeText(UWidgetTree* T, FName Name, const TCHAR* Default, int32 Size, const FLinearColor& Color, UFont* NativeFont) {
    UTextBlock* TB = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    TB->bIsVariable = true;
    TB->SetText(FText::FromString(Default));
    FSlateFontInfo FI = TB->Font;
    if (NativeFont) FI.FontObject = NativeFont;
    FI.Size = Size;
    TB->SetFont(FI);
    TB->SetColorAndOpacity(FSlateColor(Color));
    return TB;
}

struct FScreenFontSpec {
    const TCHAR* Name;
    const TCHAR* SizeStr;
};

inline UEdGraphNode* WireLoadNativeFontAndApply(UEdGraph* EG, const TArray<FScreenFontSpec>& Specs,
                                                int32 BaseX, int32 BaseY, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), BaseX, BaseY + 140);
    MakeSoft->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed");
    UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), BaseX + 200, BaseY + 140);
    DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
    UK2Node_CallFunction* LoadFont = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), BaseX + 420, BaseY);
    DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadFont->FindPin(TEXT("Asset")));
    if (Prev) DGRBP::Exec(Prev, LoadFont, PrevPin);

    UK2Node_DynamicCast* CastFont = DGRBP::AddCast(EG, UFont::StaticClass(), BaseX + 680, BaseY);
    DGRBP::Connect(LoadFont->GetReturnValuePin(), CastFont->GetCastSourcePin());
    DGRBP::Exec(LoadFont, CastFont);

    UEdGraphNode* Cur = CastFont;
    for (int32 i = 0; i < Specs.Num(); ++i) {
        const int32 FX = BaseX + 940 + i * 280;
        UK2Node_MakeStruct* MakeFI = DGRBP::SpawnNode<UK2Node_MakeStruct>(EG, FX, BaseY + 180);
        MakeFI->StructType = FSlateFontInfo::StaticStruct();
        MakeFI->AllocateDefaultPins();
        DGRBP::Connect(CastFont->GetCastResultPin(), MakeFI->FindPin(TEXT("FontObject")));
        if (UEdGraphPin* SzP = MakeFI->FindPin(TEXT("Size"))) SzP->DefaultValue = Specs[i].SizeStr;
        UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(EG, Specs[i].Name, FX, BaseY - 120);
        UK2Node_CallFunction* SetFnt = DGRBP::AddCall(EG, UTextBlock::StaticClass(), TEXT("SetFont"), FX + 120, BaseY);
        DGRBP::Connect(GetTB->FindPin(Specs[i].Name), SetFnt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MakeFI->FindPin(FSlateFontInfo::StaticStruct()->GetFName()), SetFnt->FindPin(TEXT("InFontInfo")));
        DGRBP::Exec(Cur, SetFnt);
        Cur = SetFnt;
    }
    return Cur;
}

inline UEdGraphNode* WireSetTextStr(UEdGraph* G, const TCHAR* TxtVar, UEdGraphPin* StrPin, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* Conv = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), X, Y + 120);
    DGRBP::Connect(StrPin, Conv->FindPin(TEXT("InString")));
    UK2Node_VariableGet* GetTB = DGRBP::AddVarGet(G, TxtVar, X + 140, Y - 100);
    UK2Node_CallFunction* SetT = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), X + 200, Y);
    DGRBP::Connect(GetTB->FindPin(TxtVar), SetT->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(Conv->GetReturnValuePin(), SetT->FindPin(TEXT("InText")));
    if (Prev) DGRBP::Exec(Prev, SetT, PrevPin);
    return SetT;
}

inline UEdGraphNode* WireSetPct(UEdGraph* G, const TCHAR* BarVar, UEdGraphPin* CurInt, UEdGraphPin* MaxInt, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* CF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X, Y + 120);
    DGRBP::Connect(CurInt, CF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* MSafe = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), X, Y + 200);
    DGRBP::Connect(MaxInt, MSafe->FindPin(TEXT("A")));
    MSafe->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* MF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 130, Y + 200);
    DGRBP::Connect(MSafe->GetReturnValuePin(), MF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* Div = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), X + 260, Y + 160);
    DGRBP::Connect(CF->GetReturnValuePin(), Div->FindPin(TEXT("A")));
    DGRBP::Connect(MF->GetReturnValuePin(), Div->FindPin(TEXT("B")));
    UK2Node_CallFunction* Clp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), X + 400, Y + 160);
    DGRBP::Connect(Div->GetReturnValuePin(), Clp->FindPin(TEXT("Value")));
    Clp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    Clp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UK2Node_VariableGet* GetB = DGRBP::AddVarGet(G, BarVar, X + 500, Y - 100);
    UK2Node_CallFunction* SetP = DGRBP::AddCall(G, UProgressBar::StaticClass(), TEXT("SetPercent"), X + 560, Y);
    DGRBP::Connect(GetB->FindPin(BarVar), SetP->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(Clp->GetReturnValuePin(), SetP->FindPin(TEXT("InPercent")));
    if (Prev) DGRBP::Exec(Prev, SetP, PrevPin);
    return SetP;
}

inline UEdGraphPin* Concat2(UEdGraph* G, UEdGraphPin* A, const TCHAR* ALit, UEdGraphPin* B, const TCHAR* BLit, int32 X, int32 Y) {
    UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X, Y);
    if (A) DGRBP::Connect(A, C->FindPin(TEXT("A")));
    else C->FindPin(TEXT("A"))->DefaultValue = ALit ? ALit : TEXT("");
    if (B) DGRBP::Connect(B, C->FindPin(TEXT("B")));
    else C->FindPin(TEXT("B"))->DefaultValue = BLit ? BLit : TEXT("");
    return C->GetReturnValuePin();
}

inline UEdGraphPin* IntStr(UEdGraph* G, UEdGraphPin* V, int32 X, int32 Y) {
    UK2Node_CallFunction* C = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X, Y);
    DGRBP::Connect(V, C->FindPin(TEXT("InInt")));
    return C->GetReturnValuePin();
}

inline UEdGraphNode* WireBumpRefreshCount(UEdGraph* G, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetR = DGRBP::AddVarGet(G, TEXT("RefreshCount"), X, Y + 120);
    UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), X + 140, Y + 120);
    DGRBP::Connect(GetR->FindPin(TEXT("RefreshCount")), Inc->FindPin(TEXT("A")));
    Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_VariableSet* SetR = DGRBP::AddVarSet(G, TEXT("RefreshCount"), X + 280, Y);
    DGRBP::Connect(Inc->GetReturnValuePin(), SetR->FindPin(TEXT("RefreshCount")));
    if (Prev) DGRBP::Exec(Prev, SetR, PrevPin);
    return SetR;
}

inline UEdGraphNode* WireSetImgFromPath(UEdGraph* G, const TCHAR* ImgVar, UEdGraphPin* PathPin, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* LenP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, Y + 140);
    DGRBP::Connect(PathPin, LenP->FindPin(TEXT("S")));
    UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 120, Y + 140);
    DGRBP::Connect(LenP->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
    Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 260, Y);
    if (Prev) DGRBP::Exec(Prev, Br, PrevPin);
    DGRBP::Connect(Gt0->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_DynamicCast* CastTex = DGRBP::AddSoftLoadObject(G, PathPin, UTexture2D::StaticClass(), X + 460, Y - 40, Br, UEdGraphSchema_K2::PN_Then);
    UK2Node_VariableGet* GetImg = DGRBP::AddVarGet(G, ImgVar, X + 1280, Y + 100);
    UK2Node_CallFunction* SetBr = DGRBP::AddCall(G, UImage::StaticClass(), TEXT("SetBrushFromTexture"), X + 1380, Y - 40);
    DGRBP::Connect(GetImg->FindPin(ImgVar), SetBr->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(CastTex->GetCastResultPin(), SetBr->FindPin(TEXT("Texture")));
    SetBr->FindPin(TEXT("bMatchSize"))->DefaultValue = TEXT("false");
    DGRBP::Exec(CastTex, SetBr);

    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 1680, Y);
    DGRBP::Exec(SetBr, Merge);
    DGRBP::Exec(CastTex, Merge, UEdGraphSchema_K2::PN_CastFailed);
    DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

} // namespace Detail

// ============================================================================
// 1. W_DGR_ScreenLeft (512x512): Femme status, level/round, rule gauge, tricks, coin
// ============================================================================
inline UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenLeftWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenLeft"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenLeft"); return nullptr; }

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;
    UBorder* Outer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FLinearColor(0.85f, 0.50f, 0.08f, 1.0f));
    Outer->SetPadding(FMargin(8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }
    UBorder* Inner = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.03f, 0.05f, 0.09f, 1.0f));
    Inner->SetPadding(FMargin(22.0f, 20.0f));
    Outer->SetContent(Inner);

    UVerticalBox* VB = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    Inner->SetContent(VB);

    auto AddV = [&](UWidget* W, float BotPad = 14.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BotPad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddV(Detail::MakeText(T, TEXT("TxtLeftHeader"), TEXT("LV 1 · R1"), 34, FLinearColor(0.98f, 0.72f, 0.22f, 1.0f), NativeFont), 18.0f, HAlign_Center);
    AddV(Detail::MakeText(T, TEXT("TxtFamAlcohol"), TEXT("Femme: 0 / 6"), 28, FLinearColor(1.0f, 0.88f, 0.98f, 1.0f), NativeFont), 8.0f);
    USizeBox* AlcSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FamAlcBarSize"));
    AlcSB->SetHeightOverride(30.0f);
    UProgressBar* BarFam = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamAlcohol"));
    BarFam->SetFillColorAndOpacity(FLinearColor(0.86f, 0.20f, 0.72f, 1.0f));
    AlcSB->SetContent(BarFam);
    AddV(AlcSB, 20.0f);

    AddV(Detail::MakeText(T, TEXT("TxtFamRuleGauge"), TEXT("Rule Gauge: 0 / 3"), 26, FLinearColor(1.0f, 0.84f, 0.50f, 1.0f), NativeFont), 8.0f);
    USizeBox* GaugeSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GaugeBarSize"));
    GaugeSB->SetHeightOverride(22.0f);
    UProgressBar* BarGauge = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamRuleGauge"));
    BarGauge->SetFillColorAndOpacity(FLinearColor(0.95f, 0.62f, 0.12f, 1.0f));
    GaugeSB->SetContent(BarGauge);
    AddV(GaugeSB, 22.0f);

    UTextBlock* TxtTricks = Detail::MakeText(T, TEXT("TxtActiveTricks"), TEXT("Tricks: none"), 22, FLinearColor(0.92f, 0.85f, 0.98f, 1.0f), NativeFont);
    TxtTricks->SetAutoWrapText(true);
    AddV(TxtTricks, 20.0f);

    UBorder* CoinBox = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinIndicator"));
    CoinBox->bIsVariable = true;
    CoinBox->SetBrushColor(FLinearColor(0.14f, 0.06f, 0.22f, 1.0f));
    CoinBox->SetPadding(FMargin(14.0f, 10.0f));
    CoinBox->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    UImage* ImgCoin = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCoinFace"));
    ImgCoin->bIsVariable = true;
    ImgCoin->SetBrushSize(FVector2D(68.0f, 68.0f));
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(ImgCoin)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* TxtCoin = Detail::MakeText(T, TEXT("TxtCoinStatus"), TEXT("HEAVEN"), 28, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), NativeFont);
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(TxtCoin)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    CoinBox->SetContent(CoinRow);
    AddV(CoinBox, 0.0f, HAlign_Center);

    TArray<UWidget*> All;
    T->GetAllWidgets(All);
    for (UWidget* W : All) { if (W) W->bIsVariable = true; }

    DGRBP::AddVariable(WBP, TEXT("RefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(WBP, TEXT("bLastCoinIsHell"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(WBP, TEXT("bCoinFaceInitialized"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    // Construct: load real native DRG font so Cyrillic renders in shipping client
    UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
    if (!EG) return nullptr;
    UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
    Detail::WireLoadNativeFontAndApply(EG, {
        { TEXT("TxtLeftHeader"),   TEXT("34") },
        { TEXT("TxtFamAlcohol"),   TEXT("28") },
        { TEXT("TxtFamRuleGauge"), TEXT("26") },
        { TEXT("TxtActiveTricks"), TEXT("22") },
        { TEXT("TxtCoinStatus"),   TEXT("28") }
    }, 240, 0, ConstructEv);

    // RefreshLeftScreen(...)
    UClass* LocClass = LocBP->GeneratedClass;
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshLeftScreen"), Entry);
        UEdGraphPin* PLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PRnd = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PFA = Entry->CreateUserDefinedPin(TEXT("FamAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PFM = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PGauge = Entry->CreateUserDefinedPin(TEXT("FamRuleGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PTA = Entry->CreateUserDefinedPin(TEXT("TrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PTB = Entry->CreateUserDefinedPin(TEXT("TrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PPhase = Entry->CreateUserDefinedPin(TEXT("BattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoinP = Entry->CreateUserDefinedPin(TEXT("CoinPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoinAct = Entry->CreateUserDefinedPin(TEXT("bCoinActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(WBP, G, TEXT("L_Tricks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_CallFunction* Strs = DGRBP::AddCall(G, LocClass, TEXT("GetBarMenuStrings"), 180, 260);
        Strs->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Entry, Strs);

        UK2Node_CallFunction* HardTag = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 420, 400);
        DGRBP::Connect(PHard, HardTag->FindPin(TEXT("bPickA")));
        HardTag->FindPin(TEXT("A"))->DefaultValue = TEXT(" [HARD]");
        HardTag->FindPin(TEXT("B"))->DefaultValue = TEXT("");

        UEdGraphPin* H1 = Detail::Concat2(G, Strs->FindPin(TEXT("LevelShort")), nullptr, Detail::IntStr(G, PLvl, 200, 460), nullptr, 460, 480);
        UEdGraphPin* H2 = Detail::Concat2(G, H1, nullptr, Strs->FindPin(TEXT("RoundShort")), nullptr, 640, 480);
        UEdGraphPin* H3 = Detail::Concat2(G, H2, nullptr, Detail::IntStr(G, PRnd, 560, 560), nullptr, 820, 480);
        UEdGraphPin* H4 = Detail::Concat2(G, H3, nullptr, HardTag->GetReturnValuePin(), nullptr, 1000, 480);
        UEdGraphNode* SetHdr = Detail::WireSetTextStr(G, TEXT("TxtLeftHeader"), H4, 480, 0, Strs);

        // Femme alcohol text + bar
        UEdGraphPin* FA1 = Detail::Concat2(G, nullptr, TEXT("Femme: "), Detail::IntStr(G, PFA, 860, 240), nullptr, 1020, 240);
        UEdGraphPin* FA2 = Detail::Concat2(G, FA1, nullptr, nullptr, TEXT(" / "), 1180, 240);
        UEdGraphPin* FA3 = Detail::Concat2(G, FA2, nullptr, Detail::IntStr(G, PFM, 1180, 320), nullptr, 1340, 240);
        UEdGraphNode* SetFAT = Detail::WireSetTextStr(G, TEXT("TxtFamAlcohol"), FA3, 860, 0, SetHdr);
        UEdGraphNode* SetFAB = Detail::WireSetPct(G, TEXT("BarFamAlcohol"), PFA, PFM, 1260, 0, SetFAT);

        // Rule gauge text + bar (out of 3)
        UK2Node_CallFunction* Max3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1840, 360);
        Max3->FindPin(TEXT("bPickA"))->DefaultValue = TEXT("true");
        Max3->FindPin(TEXT("A"))->DefaultValue = TEXT("3");
        Max3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UEdGraphPin* RG1 = Detail::Concat2(G, nullptr, TEXT("T: "), Detail::IntStr(G, PGauge, 1840, 240), nullptr, 2000, 240);
        UEdGraphPin* RG2 = Detail::Concat2(G, RG1, nullptr, nullptr, TEXT(" / 3"), 2160, 240);
        UEdGraphNode* SetRGT = Detail::WireSetTextStr(G, TEXT("TxtFamRuleGauge"), RG2, 1940, 0, SetFAB);
        UEdGraphNode* SetRGB = Detail::WireSetPct(G, TEXT("BarFamRuleGauge"), PGauge, Max3->GetReturnValuePin(), 2340, 0, SetRGT);

        // Active tricks via GetFamTrickDisplayInfo
        UK2Node_VariableSet* InitTr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Tricks"), 3020, 0);
        DGRBP::Connect(Strs->FindPin(TEXT("NoTricksLabel")), InitTr->FindPin(TEXT("L_Tricks")));
        DGRBP::Exec(SetRGB, InitTr);

        UK2Node_CallFunction* HasA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3200, 140);
        DGRBP::Connect(PTA, HasA->FindPin(TEXT("A"))); HasA->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrA = DGRBP::AddBranch(G, 3360, 0);
        DGRBP::Exec(InitTr, BrA); DGRBP::Connect(HasA->GetReturnValuePin(), BrA->GetConditionPin());

        UK2Node_CallFunction* InfoA = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 3580, -100);
        DGRBP::Connect(PTA, InfoA->FindPin(TEXT("TrickID")));
        InfoA->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(BrA, InfoA, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* SetTrA = DGRBP::AddLocalVarSet(G, G, TEXT("L_Tricks"), 3860, -100);
        DGRBP::Connect(InfoA->FindPin(TEXT("Name")), SetTrA->FindPin(TEXT("L_Tricks")));
        DGRBP::Exec(InfoA, SetTrA);

        UK2Node_CallFunction* HasB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 4040, 140);
        DGRBP::Connect(PTB, HasB->FindPin(TEXT("A"))); HasB->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrB = DGRBP::AddBranch(G, 4200, 0);
        DGRBP::Exec(SetTrA, BrB); DGRBP::Exec(BrA, BrB, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(HasB->GetReturnValuePin(), BrB->GetConditionPin());

        UK2Node_CallFunction* InfoB = DGRBP::AddCall(G, LocClass, TEXT("GetFamTrickDisplayInfo"), 4420, -100);
        DGRBP::Connect(PTB, InfoB->FindPin(TEXT("TrickID")));
        InfoB->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(BrB, InfoB, UEdGraphSchema_K2::PN_Then);
        UEdGraphPin* CurTr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Tricks"), 4660, 100)->FindPin(TEXT("L_Tricks"));
        UEdGraphPin* TrBStr = Detail::Concat2(G, Detail::Concat2(G, CurTr, nullptr, nullptr, TEXT(" + "), 4700, 40), nullptr, InfoB->FindPin(TEXT("Name")), nullptr, 4880, 40);
        UK2Node_VariableSet* SetTrB = DGRBP::AddLocalVarSet(G, G, TEXT("L_Tricks"), 4740, -100);
        DGRBP::Connect(TrBStr, SetTrB->FindPin(TEXT("L_Tricks")));
        DGRBP::Exec(InfoB, SetTrB);

        UEdGraphNode* SetTrTxt = Detail::WireSetTextStr(G, TEXT("TxtActiveTricks"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_Tricks"), 4980, 140)->FindPin(TEXT("L_Tricks")), 5040, 0, nullptr);
        DGRBP::Exec(SetTrB, SetTrTxt);
        DGRBP::Exec(BrB, SetTrTxt, UEdGraphSchema_K2::PN_Else);

        // CoinFlip indicator visibility & texture cache (frames 6..14 = Hell, else Heaven)
        UK2Node_CallFunction* IsPh4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 5340, 140);
        DGRBP::Connect(PPhase, IsPh4->FindPin(TEXT("A"))); IsPh4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
        UK2Node_CallFunction* ShowCoin = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 5500, 140);
        DGRBP::Connect(PCoinAct, ShowCoin->FindPin(TEXT("A")));
        DGRBP::Connect(IsPh4->GetReturnValuePin(), ShowCoin->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrCoin = DGRBP::AddBranch(G, 5660, 0);
        DGRBP::Exec(SetTrTxt, BrCoin);
        DGRBP::Connect(ShowCoin->GetReturnValuePin(), BrCoin->GetConditionPin());

        UK2Node_VariableGet* GetCB = DGRBP::AddVarGet(G, TEXT("BoxCoinIndicator"), 5840, 260);
        UK2Node_CallFunction* HideCB = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 5960, 200);
        DGRBP::Connect(GetCB->FindPin(TEXT("BoxCoinIndicator")), HideCB->FindPin(UEdGraphSchema_K2::PN_Self));
        HideCB->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrCoin, HideCB, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ShowCB = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 5960, -80);
        DGRBP::Connect(GetCB->FindPin(TEXT("BoxCoinIndicator")), ShowCB->FindPin(UEdGraphSchema_K2::PN_Self));
        ShowCB->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
        DGRBP::Exec(BrCoin, ShowCB, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Ge6 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 6160, 100);
        DGRBP::Connect(PCoinP, Ge6->FindPin(TEXT("A"))); Ge6->FindPin(TEXT("B"))->DefaultValue = TEXT("6");
        UK2Node_CallFunction* Le14 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_IntInt"), 6160, 180);
        DGRBP::Connect(PCoinP, Le14->FindPin(TEXT("A"))); Le14->FindPin(TEXT("B"))->DefaultValue = TEXT("14");
        UK2Node_CallFunction* IsHell = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 6320, 140);
        DGRBP::Connect(Ge6->GetReturnValuePin(), IsHell->FindPin(TEXT("A")));
        DGRBP::Connect(Le14->GetReturnValuePin(), IsHell->FindPin(TEXT("B")));

        UK2Node_CallFunction* CoinLbl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 6480, 120);
        DGRBP::Connect(IsHell->GetReturnValuePin(), CoinLbl->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Strs->FindPin(TEXT("HellLabel")), CoinLbl->FindPin(TEXT("A")));
        DGRBP::Connect(Strs->FindPin(TEXT("HeavenLabel")), CoinLbl->FindPin(TEXT("B")));
        UEdGraphNode* SetCL = Detail::WireSetTextStr(G, TEXT("TxtCoinStatus"), CoinLbl->GetReturnValuePin(), 6280, -80, ShowCB);

        // Texture cache guard to avoid redundant LoadAsset_Blocking
        UK2Node_CallFunction* NeLast = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_BoolBool"), 6680, 60);
        DGRBP::Connect(IsHell->GetReturnValuePin(), NeLast->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bLastCoinIsHell"), 6520, 60)->FindPin(TEXT("bLastCoinIsHell")), NeLast->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotInit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 6680, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bCoinFaceInitialized"), 6520, 140)->FindPin(TEXT("bCoinFaceInitialized")), NotInit->FindPin(TEXT("A")));
        UK2Node_CallFunction* NeedTex = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6840, 100);
        DGRBP::Connect(NeLast->GetReturnValuePin(), NeedTex->FindPin(TEXT("A")));
        DGRBP::Connect(NotInit->GetReturnValuePin(), NeedTex->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrTex = DGRBP::AddBranch(G, 6720, -80);
        DGRBP::Exec(SetCL, BrTex); DGRBP::Connect(NeedTex->GetReturnValuePin(), BrTex->GetConditionPin());

        UK2Node_VariableSet* SetLH = DGRBP::AddVarSet(G, TEXT("bLastCoinIsHell"), 6940, -140);
        DGRBP::Connect(IsHell->GetReturnValuePin(), SetLH->FindPin(TEXT("bLastCoinIsHell")));
        UK2Node_VariableSet* SetCI = DGRBP::AddVarSet(G, TEXT("bCoinFaceInitialized"), 7140, -140);
        SetCI->FindPin(TEXT("bCoinFaceInitialized"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrTex, SetLH, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLH, SetCI);

        UK2Node_CallFunction* TexPath = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 7300, 40);
        DGRBP::Connect(IsHell->GetReturnValuePin(), TexPath->FindPin(TEXT("bPickA")));
        TexPath->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEB.T_COINFLIP_I_TYPEB");
        TexPath->FindPin(TEXT("B"))->DefaultValue = TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA");
        UEdGraphNode* AftImg = Detail::WireSetImgFromPath(G, TEXT("ImgCoinFace"), TexPath->GetReturnValuePin(), 7360, -140, SetCI);

        UEdGraphNode* Bump = Detail::WireBumpRefreshCount(G, 9200, 0, nullptr);
        DGRBP::Exec(HideCB, Bump);
        DGRBP::Exec(BrTex, Bump, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(AftImg, Bump, TEXT("then_0"));
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 2. W_DGR_ScreenRight (512x512): Active player alcohol, hand cards, coins, LP, souls
// ============================================================================
inline UWidgetBlueprint* BuildScreenRightWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenRightWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenRight"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenRight"); return nullptr; }

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;
    UBorder* Outer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FLinearColor(0.20f, 0.72f, 0.92f, 1.0f));
    Outer->SetPadding(FMargin(8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }
    UBorder* Inner = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.03f, 0.05f, 0.09f, 1.0f));
    Inner->SetPadding(FMargin(22.0f, 20.0f));
    Outer->SetContent(Inner);

    UVerticalBox* VB = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    Inner->SetContent(VB);
    auto AddV = [&](UWidget* W, float BotPad = 14.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BotPad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddV(Detail::MakeText(T, TEXT("TxtPlayerHeader"), TEXT("Waiting..."), 30, FLinearColor(0.45f, 0.90f, 1.0f, 1.0f), NativeFont), 16.0f, HAlign_Center);
    AddV(Detail::MakeText(T, TEXT("TxtPlayerAlcohol"), TEXT("0 / 15"), 28, FLinearColor(0.92f, 0.98f, 1.0f, 1.0f), NativeFont), 8.0f);
    USizeBox* AlcSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PlAlcBarSize"));
    AlcSB->SetHeightOverride(30.0f);
    UProgressBar* BarPl = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarPlayerAlcohol"));
    BarPl->SetFillColorAndOpacity(FLinearColor(0.22f, 0.78f, 0.96f, 1.0f));
    AlcSB->SetContent(BarPl);
    AddV(AlcSB, 18.0f);

    UHorizontalBox* MetaRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowMetaStats"));
    auto AddMeta = [&](FName Name, const TCHAR* Def, const FLinearColor& Col) {
        if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(Detail::MakeText(T, Name, Def, 24, Col, NativeFont))) {
            HS->SetPadding(FMargin(0.0f, 0.0f, 20.0f, 0.0f));
        }
    };
    AddMeta(TEXT("TxtHellCoins"), TEXT("C: 0"), FLinearColor(1.0f, 0.85f, 0.25f, 1.0f));
    AddMeta(TEXT("TxtCurrentLP"), TEXT("LP: 0"), FLinearColor(1.0f, 0.56f, 0.18f, 1.0f));
    AddMeta(TEXT("TxtSoulsCount"), TEXT("S: 0"), FLinearColor(0.84f, 0.52f, 1.0f, 1.0f));
    AddV(MetaRow, 18.0f, HAlign_Center);

    AddV(Detail::MakeText(T, TEXT("TxtEmptyHand"), TEXT("No cards"), 22, FLinearColor(0.68f, 0.72f, 0.80f, 1.0f), NativeFont), 8.0f, HAlign_Center);

    // 2 rows x 3 slots for up to 6 cards (large legible icons on 512x512 world quad)
    for (int32 r = 0; r < 2; ++r) {
        UHorizontalBox* Row = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowCards%d"), r));
        for (int32 c = 0; c < 3; ++c) {
            const int32 idx = r * 3 + c;
            UBorder* SlotB = T->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("SlotCard%d"), idx));
            SlotB->SetBrushColor(FLinearColor(0.10f, 0.08f, 0.16f, 1.0f));
            SlotB->SetPadding(FMargin(6.0f, 4.0f));
            SlotB->SetVisibility(ESlateVisibility::Collapsed);
            UVerticalBox* CV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardV%d"), idx));
            UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("ImgCard%d"), idx));
            Img->SetBrushSize(FVector2D(64.0f, 76.0f));
            CV->AddChildToVerticalBox(Img);
            UTextBlock* Rk = Detail::MakeText(T, *FString::Printf(TEXT("TxtCardRank%d"), idx), TEXT("R1"), 18, FLinearColor(1.0f, 0.92f, 0.65f, 1.0f), NativeFont);
            if (UVerticalBoxSlot* RS = CV->AddChildToVerticalBox(Rk)) RS->SetHorizontalAlignment(HAlign_Center);
            SlotB->SetContent(CV);
            if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(SlotB)) {
                HS->SetPadding(FMargin(8.0f, 4.0f));
            }
        }
        AddV(Row, 6.0f, HAlign_Center);
    }

    TArray<UWidget*> All;
    T->GetAllWidgets(All);
    for (UWidget* W : All) { if (W) W->bIsVariable = true; }

    DGRBP::AddVariable(WBP, TEXT("RefreshCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    UEdGraph* EG = DGRBP::RequireEventGraph(WBP, OutErr);
    if (!EG) return nullptr;
    UK2Node_Event* ConstructEv = DGRBP::AddEventNode(EG, UUserWidget::StaticClass(), TEXT("Construct"), 0, 0);
    Detail::WireLoadNativeFontAndApply(EG, {
        { TEXT("TxtPlayerHeader"),  TEXT("30") },
        { TEXT("TxtPlayerAlcohol"), TEXT("28") },
        { TEXT("TxtHellCoins"),     TEXT("24") },
        { TEXT("TxtCurrentLP"),     TEXT("24") },
        { TEXT("TxtSoulsCount"),    TEXT("24") },
        { TEXT("TxtEmptyHand"),     TEXT("22") },
        { TEXT("TxtCardRank0"),     TEXT("18") },
        { TEXT("TxtCardRank1"),     TEXT("18") },
        { TEXT("TxtCardRank2"),     TEXT("18") },
        { TEXT("TxtCardRank3"),     TEXT("18") },
        { TEXT("TxtCardRank4"),     TEXT("18") },
        { TEXT("TxtCardRank5"),     TEXT("18") }
    }, 240, 0, ConstructEv);

    UClass* LocClass = LocBP->GeneratedClass;
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(WBP, TEXT("RefreshRightScreen"), Entry);
        UEdGraphPin* PName = Entry->CreateUserDefinedPin(TEXT("PlayerName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* PHas = Entry->CreateUserDefinedPin(TEXT("bHasSeatedPlayer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PPA = Entry->CreateUserDefinedPin(TEXT("PlayerAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PPM = Entry->CreateUserDefinedPin(TEXT("PlayerAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCoins = Entry->CreateUserDefinedPin(TEXT("HellCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PLP = Entry->CreateUserDefinedPin(TEXT("CurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSouls = Entry->CreateUserDefinedPin(TEXT("ActiveSoulsCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PCards = Entry->CreateUserDefinedPin(TEXT("HandCards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PRanks = Entry->CreateUserDefinedPin(TEXT("HandRanks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);

        UK2Node_CallFunction* Strs = DGRBP::AddCall(G, LocClass, TEXT("GetBarMenuStrings"), 180, 260);
        Strs->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(Entry, Strs);

        UK2Node_CallFunction* HeaderSel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 420, 180);
        DGRBP::Connect(PHas, HeaderSel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(PName, HeaderSel->FindPin(TEXT("A")));
        DGRBP::Connect(Strs->FindPin(TEXT("WaitingDwarfLabel")), HeaderSel->FindPin(TEXT("B")));
        UEdGraphNode* SetHdr = Detail::WireSetTextStr(G, TEXT("TxtPlayerHeader"), HeaderSel->GetReturnValuePin(), 460, 0, Strs);

        UEdGraphPin* PA1 = Detail::Concat2(G, Detail::IntStr(G, PPA, 820, 220), nullptr, nullptr, TEXT(" / "), 960, 220);
        UEdGraphPin* PA2 = Detail::Concat2(G, PA1, nullptr, Detail::IntStr(G, PPM, 960, 300), nullptr, 1120, 220);
        UEdGraphNode* SetPAT = Detail::WireSetTextStr(G, TEXT("TxtPlayerAlcohol"), PA2, 840, 0, SetHdr);
        UEdGraphNode* SetPAB = Detail::WireSetPct(G, TEXT("BarPlayerAlcohol"), PPA, PPM, 1220, 0, SetPAT);

        UEdGraphNode* SetC = Detail::WireSetTextStr(G, TEXT("TxtHellCoins"), Detail::Concat2(G, nullptr, TEXT("C: "), Detail::IntStr(G, PCoins, 1840, 220), nullptr, 2000, 220), 1900, 0, SetPAB);
        UEdGraphNode* SetLP = Detail::WireSetTextStr(G, TEXT("TxtCurrentLP"), Detail::Concat2(G, nullptr, TEXT("LP: "), Detail::IntStr(G, PLP, 2240, 220), nullptr, 2400, 220), 2300, 0, SetC);
        UEdGraphNode* SetSL = Detail::WireSetTextStr(G, TEXT("TxtSoulsCount"), Detail::Concat2(G, nullptr, TEXT("S: "), Detail::IntStr(G, PSouls, 2640, 220), nullptr, 2800, 220), 2700, 0, SetLP);

        // Empty hand text & visibility (collapse when cards present so 2x3 grid fits cleanly in 512x512)
        UK2Node_CallArrayFunction* CardLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3060, 200);
        DGRBP::Connect(PCards, CardLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* IsEmpty = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 3220, 200);
        DGRBP::Connect(CardLen->GetReturnValuePin(), IsEmpty->FindPin(TEXT("A")));
        IsEmpty->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrEmp = DGRBP::AddBranch(G, 3040, 0);
        DGRBP::Exec(SetSL, BrEmp);
        DGRBP::Connect(IsEmpty->GetReturnValuePin(), BrEmp->GetConditionPin());

        UEdGraphNode* SetEmpTxt = Detail::WireSetTextStr(G, TEXT("TxtEmptyHand"), Strs->FindPin(TEXT("EmptyHandLabel")), 3220, -100, BrEmp, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableGet* GetEmpTB = DGRBP::AddVarGet(G, TEXT("TxtEmptyHand"), 3340, 260);
        UK2Node_CallFunction* ShowEmp = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3460, -100);
        DGRBP::Connect(GetEmpTB->FindPin(TEXT("TxtEmptyHand")), ShowEmp->FindPin(UEdGraphSchema_K2::PN_Self));
        ShowEmp->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
        DGRBP::Exec(SetEmpTxt, ShowEmp);

        UK2Node_CallFunction* HideEmp = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3460, 100);
        DGRBP::Connect(GetEmpTB->FindPin(TEXT("TxtEmptyHand")), HideEmp->FindPin(UEdGraphSchema_K2::PN_Self));
        HideEmp->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrEmp, HideEmp, UEdGraphSchema_K2::PN_Else);

        UK2Node_ExecutionSequence* MergeEmp = DGRBP::AddSequence(G, 1, 3660, 0);
        DGRBP::Exec(ShowEmp, MergeEmp);
        DGRBP::Exec(HideEmp, MergeEmp);

        // 6 card slots
        UK2Node_CallArrayFunction* RankLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3400, 360);
        DGRBP::Connect(PRanks, RankLen->FindPin(TEXT("TargetArray")));

        UEdGraphNode* Prev = MergeEmp;
        for (int32 i = 0; i < 6; ++i) {
            const int32 SY = i * 380;
            const FString SlotVar = FString::Printf(TEXT("SlotCard%d"), i);
            const FString ImgVar  = FString::Printf(TEXT("ImgCard%d"), i);
            const FString RkVar   = FString::Printf(TEXT("TxtCardRank%d"), i);

            UK2Node_CallFunction* HasSlot = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3580, SY + 140);
            DGRBP::Connect(CardLen->GetReturnValuePin(), HasSlot->FindPin(TEXT("A")));
            HasSlot->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_IfThenElse* BrS = DGRBP::AddBranch(G, 3740, SY);
            DGRBP::Exec(Prev, BrS);
            DGRBP::Connect(HasSlot->GetReturnValuePin(), BrS->GetConditionPin());

            UK2Node_VariableGet* GetSB = DGRBP::AddVarGet(G, *SlotVar, 3940, SY + 220);
            UK2Node_CallFunction* HideS = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 4060, SY + 180);
            DGRBP::Connect(GetSB->FindPin(*SlotVar), HideS->FindPin(UEdGraphSchema_K2::PN_Self));
            HideS->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
            DGRBP::Exec(BrS, HideS, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* ShowS = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 4060, SY - 40);
            DGRBP::Connect(GetSB->FindPin(*SlotVar), ShowS->FindPin(UEdGraphSchema_K2::PN_Self));
            ShowS->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("SelfHitTestInvisible");
            DGRBP::Exec(BrS, ShowS, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* GetCID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 4240, SY + 80);
            DGRBP::Connect(PCards, GetCID->FindPin(TEXT("TargetArray")));
            GetCID->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* HasRk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 4240, SY + 160);
            DGRBP::Connect(RankLen->GetReturnValuePin(), HasRk->FindPin(TEXT("A")));
            HasRk->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GetRk = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 4240, SY + 220);
            DGRBP::Connect(PRanks, GetRk->FindPin(TEXT("TargetArray")));
            GetRk->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* SafeRk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 4420, SY + 180);
            DGRBP::Connect(HasRk->GetReturnValuePin(), SafeRk->FindPin(TEXT("bPickA")));
            DGRBP::Connect(GetRk->FindPin(TEXT("Item")), SafeRk->FindPin(TEXT("A")));
            SafeRk->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

            UK2Node_CallFunction* Info = DGRBP::AddCall(G, LocClass, TEXT("GetSkillCardDisplayInfo"), 4560, SY - 40);
            DGRBP::Connect(GetCID->FindPin(TEXT("Item")), Info->FindPin(TEXT("SkillID")));
            DGRBP::Connect(SafeRk->GetReturnValuePin(), Info->FindPin(TEXT("Rank")));
            Info->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(ShowS, Info);

            UEdGraphNode* SetRkT = Detail::WireSetTextStr(G, *RkVar,
                Detail::Concat2(G, nullptr, TEXT("R"), Detail::IntStr(G, SafeRk->GetReturnValuePin(), 4740, SY + 140), nullptr, 4880, SY + 140),
                4860, SY - 40, Info);
            UEdGraphNode* AftImg = Detail::WireSetImgFromPath(G, *ImgVar, Info->FindPin(TEXT("IconPath")), 5260, SY - 40, SetRkT);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, 7060, SY);
            DGRBP::Exec(HideS, Merge);
            DGRBP::Exec(AftImg, Merge, TEXT("then_0"));
            Prev = Merge;
        }

        Detail::WireBumpRefreshCount(G, 7280, 0, Prev, TEXT("then_0"));
    }

    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 3. Replicated diegetic screen state on BP_DGR_GameManager (< 200 bytes)
// ============================================================================
inline void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP) {
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRepHasSeatedPlayer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActivePlayerSoulsCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActiveHandCards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepActiveHandRanks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRepCoinActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepCoinPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("RepDiegeticScreenRevision"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);

    UK2Node_FunctionEntry* Entry = nullptr;
    DGRBP::AddFunctionGraph(GMBP, TEXT("SyncDiegeticScreenState"), Entry);
}

inline bool FinalizeDiegeticSyncOnGM(UBlueprint* GMBP, UBlueprint* CounterBP, UBlueprint* SeatCtrlBP,
                                     UBlueprint* CoreBP, UBlueprint* CoinBP, FString& OutErr) {
    UClass* CounterClass = CounterBP->GeneratedClass;
    UClass* SeatClass = SeatCtrlBP->GeneratedClass;
    UClass* CoreClass = CoreBP->GeneratedClass;
    UClass* CoinClass = CoinBP->GeneratedClass;

    // A. OnRep_RepDiegeticScreenRevision(): push replicated table + active player snapshot to BarCounter
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(GMBP, TEXT("OnRep_RepDiegeticScreenRevision"), Entry, OutErr);
        if (!G) return false;

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 160, 140);
        UK2Node_VariableGet* GetCr = DGRBP::AddVarGet(G, TEXT("BattleCore"), 160, 220);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 320, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* ValCr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 320, 220);
        DGRBP::Connect(GetCr->FindPin(TEXT("BattleCore")), ValCr->FindPin(TEXT("Object")));
        UK2Node_CallFunction* Both = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 480, 180);
        DGRBP::Connect(ValBC->GetReturnValuePin(), Both->FindPin(TEXT("A")));
        DGRBP::Connect(ValCr->GetReturnValuePin(), Both->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 640, 0);
        DGRBP::Exec(Entry, Br);
        DGRBP::Connect(Both->GetReturnValuePin(), Br->GetConditionPin());

        auto GetCrPin = [&](const TCHAR* Name, int32 OX, int32 OY) {
            UK2Node_VariableGet* V = DGRBP::AddVarGet(G, Name, OX, OY, CoreClass);
            DGRBP::Connect(GetCr->FindPin(TEXT("BattleCore")), V->FindPin(UEdGraphSchema_K2::PN_Self));
            return V->FindPin(Name);
        };

        UK2Node_CallFunction* CallRef = DGRBP::AddCall(G, CounterClass, TEXT("RefreshDiegeticScreens"), 920, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), CallRef->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCrPin(TEXT("CurrentLevel"), 680, 260), CallRef->FindPin(TEXT("Level")));
        DGRBP::Connect(GetCrPin(TEXT("CurrentRound"), 680, 310), CallRef->FindPin(TEXT("Round")));
        DGRBP::Connect(GetCrPin(TEXT("bHardMode"), 680, 360), CallRef->FindPin(TEXT("bHardMode")));
        DGRBP::Connect(GetCrPin(TEXT("FamCurrentAlcohol"), 680, 410), CallRef->FindPin(TEXT("FamAlcohol")));
        DGRBP::Connect(GetCrPin(TEXT("FamAlcoholMax"), 680, 460), CallRef->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Connect(GetCrPin(TEXT("FamRuleGauge"), 680, 510), CallRef->FindPin(TEXT("FamRuleGauge")));
        DGRBP::Connect(GetCrPin(TEXT("ActiveFamTrickA"), 680, 560), CallRef->FindPin(TEXT("TrickA")));
        DGRBP::Connect(GetCrPin(TEXT("ActiveFamTrickB"), 680, 610), CallRef->FindPin(TEXT("TrickB")));
        DGRBP::Connect(GetCrPin(TEXT("BattlePhase"), 680, 660), CallRef->FindPin(TEXT("BattlePhase")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepCoinPhase"), 680, 720)->FindPin(TEXT("RepCoinPhase")), CallRef->FindPin(TEXT("CoinPhase")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bRepCoinActive"), 680, 770)->FindPin(TEXT("bRepCoinActive")), CallRef->FindPin(TEXT("bCoinActive")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerName"), 680, 820)->FindPin(TEXT("RepActivePlayerName")), CallRef->FindPin(TEXT("PlayerName")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bRepHasSeatedPlayer"), 680, 870)->FindPin(TEXT("bRepHasSeatedPlayer")), CallRef->FindPin(TEXT("bHasSeatedPlayer")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerAlcohol"), 680, 920)->FindPin(TEXT("RepActivePlayerAlcohol")), CallRef->FindPin(TEXT("PlayerAlcohol")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerAlcoholMax"), 680, 970)->FindPin(TEXT("RepActivePlayerAlcoholMax")), CallRef->FindPin(TEXT("PlayerAlcoholMax")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerCoins"), 680, 1020)->FindPin(TEXT("RepActivePlayerCoins")), CallRef->FindPin(TEXT("HellCoins")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerLP"), 680, 1070)->FindPin(TEXT("RepActivePlayerLP")), CallRef->FindPin(TEXT("CurrentLP")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActivePlayerSoulsCount"), 680, 1120)->FindPin(TEXT("RepActivePlayerSoulsCount")), CallRef->FindPin(TEXT("ActiveSoulsCount")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActiveHandCards"), 680, 1170)->FindPin(TEXT("RepActiveHandCards")), CallRef->FindPin(TEXT("HandCards")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActiveHandRanks"), 680, 1220)->FindPin(TEXT("RepActiveHandRanks")), CallRef->FindPin(TEXT("HandRanks")));
        DGRBP::Exec(Br, CallRef, UEdGraphSchema_K2::PN_Then);
    }

    // B. SyncDiegeticScreenState() (Authority)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("SyncDiegeticScreenState"), Entry, OutErr);
        if (!G) return false;

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Cards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ranks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("HasAuthority"), 140, 140);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(G, 300, 0);
        DGRBP::Exec(Entry, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        // Tail: update coin state, bump revision, call OnRep locally for listen host
        UK2Node_VariableGet* GetCoinA = DGRBP::AddVarGet(G, TEXT("CoinFlipActor"), 4400, 180);
        UK2Node_CallFunction* ValCoin = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4560, 180);
        DGRBP::Connect(GetCoinA->FindPin(TEXT("CoinFlipActor")), ValCoin->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrCoin = DGRBP::AddBranch(G, 4720, 0);
        DGRBP::Connect(ValCoin->GetReturnValuePin(), BrCoin->GetConditionPin());

        UK2Node_VariableGet* GetCA = DGRBP::AddVarGet(G, TEXT("bCoinActive"), 4900, -140, CoinClass);
        DGRBP::Connect(GetCoinA->FindPin(TEXT("CoinFlipActor")), GetCA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* GetCP = DGRBP::AddCall(G, CoinClass, TEXT("GetCurrentPhase"), 4900, -60);
        DGRBP::Connect(GetCoinA->FindPin(TEXT("CoinFlipActor")), GetCP->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetCA = DGRBP::AddVarSet(G, TEXT("bRepCoinActive"), 5160, -100);
        DGRBP::Connect(GetCA->FindPin(TEXT("bCoinActive")), SetCA->FindPin(TEXT("bRepCoinActive")));
        UK2Node_VariableSet* SetCP = DGRBP::AddVarSet(G, TEXT("RepCoinPhase"), 5380, -100);
        DGRBP::Connect(GetCP->FindPin(TEXT("Phase")), SetCP->FindPin(TEXT("RepCoinPhase")));
        DGRBP::Exec(BrCoin, GetCP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetCP, SetCA);
        DGRBP::Exec(SetCA, SetCP);

        UK2Node_VariableSet* SetCAOff = DGRBP::AddVarSet(G, TEXT("bRepCoinActive"), 5160, 120);
        SetCAOff->FindPin(TEXT("bRepCoinActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrCoin, SetCAOff, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetRev = DGRBP::AddVarGet(G, TEXT("RepDiegeticScreenRevision"), 5600, 140);
        UK2Node_CallFunction* IncRev = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5780, 140);
        DGRBP::Connect(GetRev->FindPin(TEXT("RepDiegeticScreenRevision")), IncRev->FindPin(TEXT("A")));
        IncRev->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetRev = DGRBP::AddVarSet(G, TEXT("RepDiegeticScreenRevision"), 5920, 0);
        DGRBP::Connect(IncRev->GetReturnValuePin(), SetRev->FindPin(TEXT("RepDiegeticScreenRevision")));
        DGRBP::Exec(SetCP, SetRev);
        DGRBP::Exec(SetCAOff, SetRev);

        // Check round active + SeatController & BattleCore validity BEFORE dereferencing SeatController->SeatedPlayerState
        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 460, 140);
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 460, 220);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 620, 220);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_VariableGet* GetCrChk = DGRBP::AddVarGet(G, TEXT("BattleCore"), 460, 300);
        UK2Node_CallFunction* ValCrChk = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 620, 300);
        DGRBP::Connect(GetCrChk->FindPin(TEXT("BattleCore")), ValCrChk->FindPin(TEXT("Object")));
        UK2Node_CallFunction* CanSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 780, 260);
        DGRBP::Connect(ValSC->GetReturnValuePin(), CanSC->FindPin(TEXT("A")));
        DGRBP::Connect(ValCrChk->GetReturnValuePin(), CanSC->FindPin(TEXT("B")));
        UK2Node_CallFunction* CanRun = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 900, 180);
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), CanRun->FindPin(TEXT("A")));
        DGRBP::Connect(CanSC->GetReturnValuePin(), CanRun->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(BrAuth, BrSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanRun->GetReturnValuePin(), BrSC->GetConditionPin());

        // Only after BrSC::PN_Then may SeatController->SeatedPlayerState be read (avoids Accessed None on pure eval)
        UK2Node_VariableGet* GetSPS = DGRBP::AddVarGet(G, TEXT("SeatedPlayerState"), 1020, 300, SeatClass);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), GetSPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1180, 300);
        DGRBP::Connect(GetSPS->FindPin(TEXT("SeatedPlayerState")), ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 1180, 0);
        DGRBP::Exec(BrSC, BrPS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());

        // Not seated -> clear active player snapshot
        UK2Node_VariableSet* ClrHas = DGRBP::AddVarSet(G, TEXT("bRepHasSeatedPlayer"), 1360, 260);
        ClrHas->FindPin(TEXT("bRepHasSeatedPlayer"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrNm = DGRBP::AddVarSet(G, TEXT("RepActivePlayerName"), 1580, 260);
        ClrNm->FindPin(TEXT("RepActivePlayerName"))->DefaultValue = TEXT("");
        UK2Node_CallArrayFunction* ClrC = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1820, 260);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActiveHandCards"), 1660, 380)->FindPin(TEXT("RepActiveHandCards")), ClrC->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* ClrR = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2040, 260);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RepActiveHandRanks"), 1880, 380)->FindPin(TEXT("RepActiveHandRanks")), ClrR->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(BrSC, ClrHas, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrPS, ClrHas, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrHas, ClrNm); DGRBP::Exec(ClrNm, ClrC); DGRBP::Exec(ClrC, ClrR); DGRBP::Exec(ClrR, BrCoin);

        // Seated -> pull name, BattleCore alcohol/max, SSOT coins/LP/souls/hand/ranks
        UK2Node_VariableSet* SetHas = DGRBP::AddVarSet(G, TEXT("bRepHasSeatedPlayer"), 1360, -100);
        SetHas->FindPin(TEXT("bRepHasSeatedPlayer"))->DefaultValue = TEXT("true");
        UK2Node_CallFunction* GetPN = DGRBP::AddCall(G, APlayerState::StaticClass(), TEXT("GetPlayerName"), 1380, -240);
        DGRBP::Connect(GetSPS->FindPin(TEXT("SeatedPlayerState")), GetPN->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetNm = DGRBP::AddVarSet(G, TEXT("RepActivePlayerName"), 1600, -100);
        DGRBP::Connect(GetPN->GetReturnValuePin(), SetNm->FindPin(TEXT("RepActivePlayerName")));

        UK2Node_CallFunction* FindK = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerKeysByState"), GetSPS->FindPin(TEXT("SeatedPlayerState")), 1680, -240);
        UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1860, -100);
        DGRBP::Connect(FindK->FindPin(TEXT("Value")), SetK->FindPin(TEXT("L_Key")));

        UEdGraphPin* KPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 2000, -240)->FindPin(TEXT("L_Key"));
        UK2Node_CallFunction* GetCoins = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 2080, -100);
        DGRBP::Connect(KPin, GetCoins->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetCoins = DGRBP::AddVarSet(G, TEXT("RepActivePlayerCoins"), 2320, -100);
        DGRBP::Connect(GetCoins->FindPin(TEXT("Coins")), SetCoins->FindPin(TEXT("RepActivePlayerCoins")));

        UK2Node_CallFunction* GetLP = DGRBP::AddSelfCall(G, TEXT("GetPlayerCurrentLP"), 2540, -100);
        DGRBP::Connect(KPin, GetLP->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetLP = DGRBP::AddVarSet(G, TEXT("RepActivePlayerLP"), 2780, -100);
        DGRBP::Connect(GetLP->FindPin(TEXT("CurrentLP")), SetLP->FindPin(TEXT("RepActivePlayerLP")));

        UK2Node_CallFunction* FindSouls = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerActiveSoulsCountByKey"), KPin, 2860, -240);
        UK2Node_CallFunction* SafeSouls = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 3020, -240);
        DGRBP::Connect(FindSouls->GetReturnValuePin(), SafeSouls->FindPin(TEXT("bPickA")));
        DGRBP::Connect(FindSouls->FindPin(TEXT("Value")), SafeSouls->FindPin(TEXT("A")));
        SafeSouls->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSouls = DGRBP::AddVarSet(G, TEXT("RepActivePlayerSoulsCount"), 3020, -100);
        DGRBP::Connect(SafeSouls->GetReturnValuePin(), SetSouls->FindPin(TEXT("RepActivePlayerSoulsCount")));

        UK2Node_VariableGet* GetCr = DGRBP::AddVarGet(G, TEXT("BattleCore"), 3200, -260);
        UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerCurrentAlcohol"), 3360, -260, CoreClass);
        DGRBP::Connect(GetCr->FindPin(TEXT("BattleCore")), GetPA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetPA = DGRBP::AddVarSet(G, TEXT("RepActivePlayerAlcohol"), 3300, -100);
        DGRBP::Connect(GetPA->FindPin(TEXT("PlayerCurrentAlcohol")), SetPA->FindPin(TEXT("RepActivePlayerAlcohol")));
        UK2Node_CallFunction* GetEffM = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 3540, -100);
        DGRBP::Connect(GetCr->FindPin(TEXT("BattleCore")), GetEffM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetPM = DGRBP::AddVarSet(G, TEXT("RepActivePlayerAlcoholMax"), 3800, -100);
        DGRBP::Connect(GetEffM->FindPin(TEXT("MaxAlc")), SetPM->FindPin(TEXT("RepActivePlayerAlcoholMax")));

        UK2Node_CallFunction* GetH = DGRBP::AddSelfCall(G, TEXT("GetPlayerHandArrays"), 4020, -100);
        DGRBP::Connect(KPin, GetH->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetLC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cards"), 4240, -100);
        DGRBP::Connect(GetH->FindPin(TEXT("Cards")), SetLC->FindPin(TEXT("L_Cards")));
        UK2Node_CallArrayFunction* ClrLR = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 4020, -280);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 3880, -280)->FindPin(TEXT("L_Ranks")), ClrLR->FindPin(TEXT("TargetArray")));
        UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4240, -280);
        InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");

        DGRBP::Exec(BrPS, SetHas, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetHas, SetNm); DGRBP::Exec(SetNm, SetK); DGRBP::Exec(SetK, GetCoins);
        DGRBP::Exec(GetCoins, SetCoins); DGRBP::Exec(SetCoins, GetLP); DGRBP::Exec(GetLP, SetLP);
        DGRBP::Exec(SetLP, SetSouls); DGRBP::Exec(SetSouls, SetPA); DGRBP::Exec(SetPA, GetEffM);
        DGRBP::Exec(GetEffM, SetPM); DGRBP::Exec(SetPM, GetH); DGRBP::Exec(GetH, SetLC);
        DGRBP::Exec(SetLC, ClrLR); DGRBP::Exec(ClrLR, InitI);

        // Loop cards to gather 1-based ranks
        UK2Node_CallArrayFunction* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 4420, -400);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 4260, -400)->FindPin(TEXT("L_Cards")), CLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 4420, -340);
        UK2Node_CallFunction* More = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 4580, -380);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), More->FindPin(TEXT("A")));
        DGRBP::Connect(CLen->GetReturnValuePin(), More->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 4460, -280);
        DGRBP::Exec(InitI, BrL);
        DGRBP::Connect(More->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetCID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 4660, -520);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 4500, -520)->FindPin(TEXT("L_Cards")), GetCID->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), GetCID->FindPin(TEXT("Index")));
        UK2Node_CallFunction* GetRk = DGRBP::AddCall(G, CoreClass, TEXT("GetSkillRank"), 4840, -560);
        DGRBP::Connect(GetCr->FindPin(TEXT("BattleCore")), GetRk->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCID->FindPin(TEXT("Item")), GetRk->FindPin(TEXT("SkillID")));
        UK2Node_CallFunction* Rk1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5040, -460);
        DGRBP::Connect(GetRk->FindPin(TEXT("Rank")), Rk1->FindPin(TEXT("A")));
        Rk1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallArrayFunction* AddRk = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 5180, -560);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 5040, -560)->FindPin(TEXT("L_Ranks")), AddRk->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(Rk1->GetReturnValuePin(), AddRk->FindPin(TEXT("NewItem")));
        UK2Node_CallFunction* IncI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5360, -460);
        DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), IncI->FindPin(TEXT("A")));
        IncI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 5500, -560);
        DGRBP::Connect(IncI->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrL, GetRk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetRk, AddRk); DGRBP::Exec(AddRk, SetI); DGRBP::Exec(SetI, BrL);

        UK2Node_VariableSet* PushC = DGRBP::AddVarSet(G, TEXT("RepActiveHandCards"), 4740, -280);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cards"), 4580, -200)->FindPin(TEXT("L_Cards")), PushC->FindPin(TEXT("RepActiveHandCards")));
        UK2Node_VariableSet* PushR = DGRBP::AddVarSet(G, TEXT("RepActiveHandRanks"), 4980, -280);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ranks"), 4820, -200)->FindPin(TEXT("L_Ranks")), PushR->FindPin(TEXT("RepActiveHandRanks")));
        DGRBP::Exec(BrL, PushC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PushC, PushR);
        DGRBP::Exec(PushR, BrCoin);
    }

    return true;
}

} // namespace DGRScreens
