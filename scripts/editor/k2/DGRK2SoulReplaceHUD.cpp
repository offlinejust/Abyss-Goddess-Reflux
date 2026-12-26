#include "DGRK2SoulReplaceHUD.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"

namespace DGRK2 {

UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP in BuildSoulReplaceHUDSkeleton");
        return nullptr;
    }

    FK2Diag Diag;
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SoulReplaceHUD"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create W_DGR_SoulReplaceHUD");
        return nullptr;
    }

    UWidgetTree* T = WBP->WidgetTree;
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;

    UBorder* DimBg = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ModalOverlay"));
    DimBg->bIsVariable = true;
    DimBg->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.78f));
    DimBg->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(DimBg)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }

    UBorder* Card = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ModalCard"));
    Card->SetBrushColor(FLinearColor(0.07f, 0.06f, 0.09f, 0.96f));
    Card->SetPadding(FMargin(32.0f, 24.0f));
    Card->SetHorizontalAlignment(HAlign_Center);
    Card->SetVerticalAlignment(VAlign_Center);
    DimBg->SetContent(Card);

    UVerticalBox* VBox = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ModalVBox"));
    Card->SetContent(VBox);

    auto MakeLabel = [&](const TCHAR* Name, const TCHAR* Text, int32 Size, const FLinearColor& Col) {
        UTextBlock* TB = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetText(FText::FromString(Text));
        FSlateFontInfo FI = TB->Font;
        FI.Size = Size;
        TB->SetFont(FI);
        TB->SetColorAndOpacity(FSlateColor(Col));
        return TB;
    };

    UTextBlock* TxtTitle = MakeLabel(TEXT("TxtTitle"), TEXT("SOUL"), 22, FLinearColor(1.0f, 0.80f, 0.28f, 1.0f));
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(TxtTitle)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    UTextBlock* TxtIncoming = MakeLabel(TEXT("TxtIncomingSoul"), TEXT(""), 18, FLinearColor(0.95f, 0.92f, 1.0f, 1.0f));
    TxtIncoming->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(TxtIncoming)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    UTextBlock* TxtSoulDesc = MakeLabel(TEXT("TxtSoulDesc"), TEXT(""), 15, FLinearColor(0.80f, 0.82f, 0.90f, 1.0f));
    TxtSoulDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(TxtSoulDesc)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    UTextBlock* TxtCoinsInfo = MakeLabel(TEXT("TxtCoinsInfo"), TEXT(""), 15, FLinearColor(1.0f, 0.88f, 0.45f, 1.0f));
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(TxtCoinsInfo)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    // Direct absorb button (shown when inspecting a soul that does NOT need slot replacement)
    UButton* BtnConfirmAbsorb = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnConfirmAbsorb"));
    BtnConfirmAbsorb->bIsVariable = true;
    BtnConfirmAbsorb->SetBackgroundColor(FLinearColor(0.14f, 0.36f, 0.22f, 1.0f));
    BtnConfirmAbsorb->SetVisibility(ESlateVisibility::Collapsed);
    UTextBlock* TxtConfirmAbsorb = MakeLabel(TEXT("TxtConfirmAbsorb"), TEXT("ABSORB"), 18, FLinearColor(0.95f, 1.0f, 0.95f, 1.0f));
    BtnConfirmAbsorb->SetContent(TxtConfirmAbsorb);
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(BtnConfirmAbsorb)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    // 7 possible passive soul replacement slots (SoulCap = 3..7, shown when bNeedsReplace == true)
    for (int32 i = 0; i < 7; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnSlot%d"), i));
        Btn->bIsVariable = true;
        Btn->SetBackgroundColor(FLinearColor(0.16f, 0.13f, 0.22f, 1.0f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        UTextBlock* Txt = MakeLabel(*FString::Printf(TEXT("TxtSlot%d"), i), TEXT("Slot"),
                                    17, FLinearColor(0.95f, 0.96f, 1.0f, 1.0f));
        Btn->SetContent(Txt);
        if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(Btn)) {
            VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    UButton* BtnCancel = T->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnCancel"));
    BtnCancel->bIsVariable = true;
    BtnCancel->SetBackgroundColor(FLinearColor(0.35f, 0.12f, 0.16f, 1.0f));
    UTextBlock* TxtCancel = MakeLabel(TEXT("TxtCancel"), TEXT("CANCEL"), 18, FLinearColor(1.0f, 0.90f, 0.90f, 1.0f));
    BtnCancel->SetContent(TxtCancel);
    if (UVerticalBoxSlot* VS = VBox->AddChildToVerticalBox(BtnCancel)) {
        VS->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    TArray<UWidget*> AllW;
    T->GetAllWidgets(AllW);
    for (UWidget* W : AllW) { if (W) W->bIsVariable = true; }

    FK2VarSpec Plain;
    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"), FK2Emitter::PinObject(AActor::StaticClass()), Plain, Diag);
    Plain.DefaultValue = TEXT("-1"); FK2Emitter::AddVariable(WBP, TEXT("PendingSpotIndex"), FK2Emitter::PinInt(), Plain, Diag);
    Plain.DefaultValue = TEXT("");   FK2Emitter::AddVariable(WBP, TEXT("PendingSoulRow"),   FK2Emitter::PinName(), Plain, Diag);
    Plain.DefaultValue = TEXT("0");  FK2Emitter::AddVariable(WBP, TEXT("CurrentSlotCount"), FK2Emitter::PinInt(), Plain, Diag);
    Plain.DefaultValue = TEXT("");   FK2Emitter::AddVariable(WBP, TEXT("CurrentSoulRows"),  FK2Emitter::PinArray(FK2Emitter::PinName()), Plain, Diag);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;

    // 1. OpenReplaceModal(SpotIndex, IncomingSoulRow, IncomingPrice, PlayerCoins, bNeedsReplace, CurrentRows)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("OpenReplaceModal"), Diag, {
            FK2ParamSpec::In(TEXT("SpotIndex"),       FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("IncomingSoulRow"), FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("IncomingPrice"),   FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("PlayerCoins"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bNeedsReplace"),   FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("CurrentRows"),     FK2Emitter::PinArray(FK2Emitter::PinName())),
        });
        F.Set(TEXT("PendingSpotIndex"), F.Param(TEXT("SpotIndex")));
        F.Set(TEXT("PendingSoulRow"),   F.Param(TEXT("IncomingSoulRow")));
        F.Set(TEXT("CurrentSoulRows"),  F.Param(TEXT("CurrentRows")));
        F.Set(TEXT("CurrentSlotCount"), F.ArrLen(F.Param(TEXT("CurrentRows"))));

        FK2Val LocTitle, LocCancel, LocAbsPref, LocAbsFree, LocNoCoins, LocBalPref;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(LocTitle,   TEXT("ReplaceModalTitle")),
            FK2Arg::Out(LocCancel,  TEXT("CancelLabel")),
            FK2Arg::Out(LocAbsPref, TEXT("AbsorbBtnPrefix")),
            FK2Arg::Out(LocAbsFree, TEXT("AbsorbFreeLabel")),
            FK2Arg::Out(LocNoCoins, TEXT("NotEnoughCoinsLabel")),
            FK2Arg::Out(LocBalPref, TEXT("CoinsBalancePrefix")),
        });
        F.CallOn(F.Var(TEXT("TxtCancel")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocCancel }) });

        FK2Val IncName, IncMain, IncSub;
        F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(IncName, TEXT("SoulName")),
            FK2Arg::Out(IncMain, TEXT("DescMain")),
            FK2Arg::Out(IncSub,  TEXT("DescSub")),
        });

        FK2Val PStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Param(TEXT("IncomingPrice")) });
        FK2Val CStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Param(TEXT("PlayerCoins")) });
        FK2Val Header = IncName + F.Str(TEXT(" (")) + PStr + F.Str(TEXT(")"));
        F.CallOn(F.Var(TEXT("TxtIncomingSoul")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Header }) });
        FK2Val FullDesc = IncSub + F.Str(TEXT("\n")) + IncMain;
        F.CallOn(F.Var(TEXT("TxtSoulDesc")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { FullDesc }) });
        F.CallOn(F.Var(TEXT("TxtCoinsInfo")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocBalPref + CStr }) });

        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        FK2Val CanAfford = F.Param(TEXT("PlayerCoins")) >= F.Param(TEXT("IncomingPrice"));

        F.IfElse(F.Param(TEXT("bNeedsReplace")), [&] {
            F.CallOn(F.Var(TEXT("TxtTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                     { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocTitle }) });
            F.CallOn(F.Var(TEXT("BtnConfirmAbsorb")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
            for (int32 i = 0; i < 7; ++i) {
                const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
                const FName TxtN(*FString::Printf(TEXT("TxtSlot%d"), i));
                F.IfElse(F.Int(i) < F.Var(TEXT("CurrentSlotCount")), [&] {
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetVisibility"),
                             { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetIsEnabled"), { CanAfford });
                    FK2Val RowN = F.ArrGet(F.Param(TEXT("CurrentRows")), F.Int(i));
                    FK2Val SlotName, SlotDesc;
                    F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SlotName, TEXT("SoulName")),
                        FK2Arg::Out(SlotDesc, TEXT("DescSub")),
                    });
                    FK2Val Line = F.Str(FString::Printf(TEXT("[%d] "), i + 1)) + SlotName + F.Str(TEXT(" — ")) + SlotDesc;
                    F.CallOn(F.Var(TxtN), UTextBlock::StaticClass(), TEXT("SetText"),
                             { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Line }) });
                }, [&] {
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetVisibility"),
                             { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                });
            }
        }, [&] {
            F.CallOn(F.Var(TEXT("TxtTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                     { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { IncName }) });
            for (int32 i = 0; i < 7; ++i) {
                const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
                F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetVisibility"),
                         { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
            }
            F.CallOn(F.Var(TEXT("BtnConfirmAbsorb")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
            F.CallOn(F.Var(TEXT("BtnConfirmAbsorb")), UWidget::StaticClass(), TEXT("SetIsEnabled"), { CanAfford });
            F.DeclareLocal(TEXT("AbsLbl"), FK2Emitter::PinString());
            F.IfElse(CanAfford, [&] {
                F.IfElse(F.Param(TEXT("IncomingPrice")) > F.Int(0), [&] {
                    F.Set(TEXT("AbsLbl"), LocAbsPref + PStr + F.Str(TEXT(")")));
                }, [&] {
                    F.Set(TEXT("AbsLbl"), LocAbsFree);
                });
            }, [&] {
                F.Set(TEXT("AbsLbl"), LocNoCoins + F.Str(TEXT(" (")) + PStr + F.Str(TEXT(")")));
            });
            F.CallOn(F.Var(TEXT("TxtConfirmAbsorb")), UTextBlock::StaticClass(), TEXT("SetText"),
                     { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Var(TEXT("AbsLbl")) }) });
        });

        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.If(PC.IsValidObj(), [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(true));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"),
                   { FK2Arg::Named(TEXT("PlayerController"), PC), FK2Arg::Named(TEXT("InWidgetToFocus"), F.Self()) });
        });
        F.End();
    }

    // 2. CloseReplaceModal() (stub; finalized with cursor guard in FinalizeSoulReplaceHUD)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), F.Int(-1));
        F.Set(TEXT("PendingSoulRow"),   F.Name(NAME_None));
        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(StaticEnum<ESlateVisibility>(), (int64)ESlateVisibility::Collapsed) });
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return WBP;
}

bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeSoulReplaceHUD");
        return false;
    }

    FK2Diag Diag;
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    // 1. CloseReplaceModal() with cursor/input-mode guard
    {
        if (UEdGraph* OldClose = FK2Emitter::FindFunctionGraphByName(WBP, TEXT("CloseReplaceModal"))) {
            FBlueprintEditorUtils::RemoveGraph(WBP, OldClose);
        }
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), F.Int(-1));
        F.Set(TEXT("PendingSoulRow"),   F.Name(NAME_None));
        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(StaticEnum<ESlateVisibility>(), (int64)ESlateVisibility::Collapsed) });

        F.DeclareLocal(TEXT("bKeepCursor"), FK2Emitter::PinBool());
        F.Set(TEXT("bKeepCursor"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            F.IfOr({
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("RepIsSeatedAtCounter")); },
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("bWasSession7HudCursorActive")); },
            }, [&] {
                F.Set(TEXT("bKeepCursor"), F.Bool(true));
            });
        });
        FK2Val WinMgr = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WinMgr.IsValidObj(), [&] {
            FK2Val AnyOpen = F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen"));
            F.If(AnyOpen, [&] {
                F.Set(TEXT("bKeepCursor"), F.Bool(true));
            });
        });

        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.IfAnd({
            [&] { return !F.Var(TEXT("bKeepCursor")); },
            [&] { return PC.IsValidObj(); },
        }, [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"),
                   { FK2Arg::Named(TEXT("PlayerController"), PC) });
        });
        F.End();
    }

    // 2. HandleSlotClicked(SlotIndex: -1 = absorb directly, 0..6 = replace passive slot)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleSlotClicked"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIndex"), FK2Emitter::PinInt()),
        });
        F.DeclareLocal(TEXT("Spot"), FK2Emitter::PinInt());
        F.DeclareLocal(TEXT("Row"),  FK2Emitter::PinName());
        F.Set(TEXT("Spot"), F.Var(TEXT("PendingSpotIndex")));
        F.Set(TEXT("Row"),  F.Var(TEXT("PendingSoulRow")));
        F.SelfCall(TEXT("CloseReplaceModal"));
        F.If(F.Var(TEXT("Spot")) >= F.Int(0), [&] {
            F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
                if (BridgeClass->FindFunctionByName(TEXT("Server_ReplaceSoulSlot"))) {
                    F.CallOn(Br, BridgeClass, TEXT("Server_ReplaceSoulSlot"), {
                        FK2Arg::Named(TEXT("SpotIndex"), F.Var(TEXT("Spot"))),
                        FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("SlotIndex"))),
                        FK2Arg::Named(TEXT("ExpectedSoulRow"), F.Var(TEXT("Row"))),
                    });
                }
            });
        });
        F.End();
    }

    // 3. EventGraph: button click handlers + Construct binding
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnConfirmAbsorbClicked"), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(-1)) });
        Ev.End();
    }
    for (int32 i = 0; i < 7; ++i) {
        const FName EvName(*FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(i)) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnCancelClicked"), Diag);
        Ev.SelfCall(TEXT("CloseReplaceModal"));
        Ev.End();
    }
    {
        FK2Builder C = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnConfirmAbsorbClicked"));
        for (int32 i = 0; i < 7; ++i) {
            const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
            const FName EvName(*FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
            C.BindDelegate(C.Var(BtnN), UButton::StaticClass(), TEXT("OnClicked"), EvName);
        }
        C.BindDelegate(C.Var(TEXT("BtnCancel")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnCancelClicked"));
        C.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
