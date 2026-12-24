#pragma once
#include "DGRBuildNativeIronWill.h"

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
inline UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr) {return DGRNativeIW::Build(OutErr);}
inline bool FinalizeIronWillHUD(UWidgetBlueprint* WBP,UBlueprint* BridgeBP,FString& OutErr) {return DGRNativeIW::Finalize(WBP,BridgeBP,OutErr);}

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
