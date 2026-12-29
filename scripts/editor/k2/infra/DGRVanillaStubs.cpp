#include "infra/DGRVanillaStubs.h"

#include "K2Builder.h"
#include "DGRBlueprintBuilder.h"

#include "BarMenuWidget.h"
#include "Blueprint/UserWidget.h"
#include "ClaimableRewardView.h"
#include "ClaimableRewardViewWidget.h"
#include "WindowWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CommunicationComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "DrinkableActor.h"
#include "DrinkableDataAsset.h"
#include "EDrinkableAlcoholStrength.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "InstantUsable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PlayerCharacter.h"
#include "SpaceRigBar.h"
#include "SpaceRigBarMenuItem.h"
#include "UObject/Interface.h"
#include "WidgetBlueprint.h"

namespace DGRStubs {
namespace {

bool CompileSave(UBlueprint* BP, FK2Diag& Diag, FString& OutErr) {
    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace

UBlueprint* GetOrCreateDrinksBoxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/LevelElements/Spacerig/Bar/DrinksDispenser/Assets/BP_DrinksBox.BP_DrinksBox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindPropertyByName(TEXT("OnStateChanged"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/LevelElements/Spacerig/Bar/DrinksDispenser/Assets"),
        TEXT("BP_DrinksBox"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    FK2Emitter::AddVariable(BP, TEXT("State"), FK2Emitter::PinByte(), { TEXT("0") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("DrinkableActor"), FK2Emitter::PinObject(ADrinkableActor::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BarSlotIndex"), FK2Emitter::PinInt(), { TEXT("0") }, Diag);

    if (!FK2Emitter::CompileBlueprint(BP, Diag)) { OutErr = Diag.FormatSummary(); return nullptr; }

    UClass* SelfClass = BP->GeneratedClass;
    FK2Emitter::AddDispatcher(BP, TEXT("OnStateChanged"), {
        FK2ParamSpec::In(TEXT("State"), FK2Emitter::PinByte()),
    }, Diag);
    FK2Emitter::AddDispatcher(BP, TEXT("OnDrinkReady"), {
        FK2ParamSpec::In(TEXT("DrinkBox"), FK2Emitter::PinObject(SelfClass)),
    }, Diag);
    FK2Emitter::AddDispatcher(BP, TEXT("OnAvailableForNewDrink"), {
        FK2ParamSpec::In(TEXT("DrinkBox"), FK2Emitter::PinObject(SelfClass)),
    }, Diag);

    {
        const FEdGraphPinType BoolT = FK2Emitter::PinBool();
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("IsAvailable"), Diag, {}, &BoolT, TEXT("IsAvailable"), FUNC_BlueprintPure);
        F.Return(F.Bool(true));
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UBlueprint* GetOrCreateBartenderStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/BP_SpaceRig_Bartender.BP_SpaceRig_Bartender");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("CanOrderNewRound"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"), TEXT("BP_SpaceRig_Bartender"), ASpaceRigBar::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    {
        const FEdGraphPinType BoolT = FK2Emitter::PinBool();
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("CanOrderNewRound"), Diag, {}, &BoolT, TEXT("CanOrder"), FUNC_BlueprintPure);
        F.Return(F.Bool(true));
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UWidgetBlueprint* GetOrCreateBarOrderMenuPreviewStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/UI/UI_Bar_OrderMenu_Preview.UI_Bar_OrderMenu_Preview");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("PreviewItem")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("PreviewDescription"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar/UI"), TEXT("UI_Bar_OrderMenu_Preview"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UVerticalBox* RootVB = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("VerticalBox_1"));
    WBP->WidgetTree->RootWidget = RootVB;
    UTextBlock* DescTB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PreviewDescription"));
    DescTB->bIsVariable = true;
    RootVB->AddChildToVerticalBox(DescTB);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Emitter::AddVariable(WBP, TEXT("PreviewItem"), FK2Emitter::PinObject(USpaceRigBarMenuItem::StaticClass()), {}, Diag);
    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UWidgetBlueprint* GetOrCreateBarOrderMenuStub(UWidgetBlueprint* PreviewStub, FString& OutErr) {
    if (!PreviewStub || !PreviewStub->GeneratedClass) {
        OutErr = TEXT("Null PreviewStub passed to GetOrCreateBarOrderMenuStub");
        return nullptr;
    }
    const FString FullPath = TEXT("/Game/GameElements/Bar/UI/UI_Bar_OrderMenu.UI_Bar_OrderMenu");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("MENU_SpaceRigTemplate")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("Preview"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar/UI"), TEXT("UI_Bar_OrderMenu"),
        UBarMenuWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    FK2Emitter::AddVariable(WBP, TEXT("MENU_SpaceRigTemplate"), FK2Emitter::PinObject(UUserWidget::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("Preview"),               FK2Emitter::PinObject(PreviewStub->GeneratedClass), {}, Diag);
    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UWidgetBlueprint* GetOrCreateTopBarResourcesStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/UI/Menu_TopBar/ITM_TopBar_Resources.ITM_TopBar_Resources");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindPropertyByName(TEXT("ParentBox"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/Menu_TopBar"), TEXT("ITM_TopBar_Resources"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UHorizontalBox* ParentHB = WBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ParentBox"));
    ParentHB->bIsVariable = true;
    WBP->WidgetTree->RootWidget = ParentHB;
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UWidgetBlueprint* GetOrCreateHUDSpaceRigStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/UI/HUD_SpaceRig/HUD_SpaceRig.HUD_SpaceRig");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass) return Existing;
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/HUD_SpaceRig"), TEXT("HUD_SpaceRig"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = Root;
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UBlueprint* GetOrCreateJukeboxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Art/Environments/ShipTesting/BP_JukeBox.BP_JukeBox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("StopJukebox"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/Art/Environments/ShipTesting"), TEXT("BP_JukeBox"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    FK2Emitter::AddVariable(BP, TEXT("InstantUsable"), FK2Emitter::PinObject(UInstantUsable::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("DanceSphere"), FK2Emitter::PinObject(USphereComponent::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("JukeBox_Random_Cue"), FK2Emitter::PinObject(UAudioComponent::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("MusicIndex"), FK2Emitter::PinInt(), { TEXT("-1") }, Diag);

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopJukebox"), Diag);
        F.Set(TEXT("MusicIndex"), -1);
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UBlueprint* GetOrCreatePlayerControllerSpaceRigStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Game/SpaceRig/BP_PlayerController_SpaceRig.BP_PlayerController_SpaceRig");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("Reset Player Scale On Clients"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/Game/SpaceRig"), TEXT("BP_PlayerController_SpaceRig"), APlayerController::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("Reset Player Scale On Clients"), Diag, {}, FUNC_Net | FUNC_NetClient);
        Ev.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UWidgetBlueprint* GetOrCreateUISubtitleStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/UI/MainOnscreenHUD/Subtitles/UI_Subtitle.UI_Subtitle");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("ShoutStart")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("SubtitleSender")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("SubtitleText"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/MainOnscreenHUD/Subtitles"), TEXT("UI_Subtitle"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = Root;
    UTextBlock* SenderTB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SubtitleSender"));
    SenderTB->bIsVariable = true;
    Root->AddChildToCanvas(SenderTB);
    UTextBlock* TextTB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SubtitleText"));
    TextTB->bIsVariable = true;
    Root->AddChildToCanvas(TextTB);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ShoutStart"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("InText"), FK2Emitter::PinText()),
            FK2ParamSpec::In(TEXT("InDuration"), FK2Emitter::PinFloat()),
        });
        F.CallOn(F.Var(TEXT("SubtitleText")), UTextBlock::StaticClass(), TEXT("SetText"), {
            FK2Arg::Named(TEXT("InText"), F.Param(TEXT("InText"))),
        });
        F.CallOn(F.Self(), UWidget::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("InVisibility"), F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::HitTestInvisible))),
        });
        F.End();
    }

    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UWidgetBlueprint* GetOrCreateHUDSubtitlesStub(UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Null UISubtitleStub passed to GetOrCreateHUDSubtitlesStub");
        return nullptr;
    }
    const FString FullPath = TEXT("/Game/UI/MainOnscreenHUD/Subtitles/HUD_Subtitles.HUD_Subtitles");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("SubtitleShout")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("PlayerShout")) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("Communication")) &&
            Existing->GeneratedClass->FindFunctionByName(TEXT("OnSubtitleShoutStart")) &&
            Existing->GeneratedClass->FindFunctionByName(TEXT("OnPlayerShoutStart"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/MainOnscreenHUD/Subtitles"), TEXT("HUD_Subtitles"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = Root;
    if (UUserWidget* SubChild = WBP->WidgetTree->ConstructWidget<UUserWidget>(
            TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("SubtitleShout"))) {
        SubChild->bIsVariable = true;
        Root->AddChildToCanvas(SubChild);
    }
    if (UUserWidget* PlChild = WBP->WidgetTree->ConstructWidget<UUserWidget>(
            TSubclassOf<UWidget>(UISubtitleStub->GeneratedClass.Get()), TEXT("PlayerShout"))) {
        PlChild->bIsVariable = true;
        Root->AddChildToCanvas(PlChild);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Emitter::AddVariable(WBP, TEXT("Communication"), FK2Emitter::PinObject(UCommunicationComponent::StaticClass()), {}, Diag);

    for (const auto& Pair : {
        TPair<const TCHAR*, const TCHAR*>(TEXT("OnSubtitleShoutStart"), TEXT("SubtitleShout")),
        TPair<const TCHAR*, const TCHAR*>(TEXT("OnPlayerShoutStart"),   TEXT("PlayerShout")),
    }) {
        FK2Builder F = FK2Builder::BeginFunction(WBP, Pair.Key, Diag, {
            FK2ParamSpec::In(TEXT("InSender"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("InText"), FK2Emitter::PinText()),
            FK2ParamSpec::In(TEXT("InDuration"), FK2Emitter::PinFloat()),
        });
        F.CallOn(F.Var(Pair.Value), UISubtitleStub->GeneratedClass, TEXT("ShoutStart"), {
            FK2Arg::Named(TEXT("InSender"), F.Param(TEXT("InSender"))),
            FK2Arg::Named(TEXT("InText"), F.Param(TEXT("InText"))),
            FK2Arg::Named(TEXT("InDuration"), F.Param(TEXT("InDuration"))),
        });
        F.End();
    }

    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UBlueprint* GetOrCreateNativeHoldStub(FString& OutErr) {
    const TCHAR* Path = TEXT("/Game/UI/MainOnscreenHUD/HUD_Hold_Activation.HUD_Hold_Activation");
    if (UBlueprint* Old = LoadObject<UBlueprint>(nullptr, Path)) {
        if (Old->GeneratedClass &&
            Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown"))->FindPropertyByName(TEXT("Finished")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown"))->FindPropertyByName(TEXT("HideCountDown"))) {
            return Old;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/MainOnscreenHUD"), TEXT("HUD_Hold_Activation"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    const FEdGraphPinType TextT  = FK2Emitter::PinText();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(BP, TEXT("ActionHeader"), TextT, {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InputText"), TextT, {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("Icon"), FK2Emitter::PinObject(UTexture2D::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(BP, TEXT("IconTint"), FK2Emitter::PinByte(), { TEXT("5") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("HoldDuration"), FloatT, { TEXT("0.5") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("CountDownDuration"), FloatT, { TEXT("0.0") }, Diag);
    FK2Emitter::AddDispatcher(BP, TEXT("OnHoldingFinished"), {}, Diag);

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetHolding"), Diag, {
            FK2ParamSpec::In(TEXT("IsHolding"), BoolT),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCountDown"), Diag, {
            FK2ParamSpec::In(TEXT("InTime"), FloatT),
            FK2ParamSpec::In(TEXT("InTotalDuration"), FloatT),
            FK2ParamSpec::Out(TEXT("Finished"), BoolT),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CancelCountDown"), Diag, {
            FK2ParamSpec::In(TEXT("HideCountDown"), BoolT),
        });
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UBlueprint* GetOrCreateLibIntoxicationStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/LIB_Intoxication.LIB_Intoxication");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("GetAlcoholStrengthPct"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"), TEXT("LIB_Intoxication"),
        UBlueprintFunctionLibrary::StaticClass(), Diag, BPTYPE_FunctionLibrary);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    {
        const FEdGraphPinType IntT = FK2Emitter::PinInt();
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetAlcoholStrengthPct"), Diag, {
            FK2ParamSpec::In(TEXT("Strength"), FK2Emitter::PinByte(StaticEnum<EDrinkableAlcoholStrength>())),
            FK2ParamSpec::In(TEXT("Character"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
        }, &IntT, TEXT("Percent"), FUNC_Static | FUNC_BlueprintPure);
        F.Return(F.Int(10));
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UDrinkableDataAsset* CreateOrUpdateDGRSyncAlcoholAsset(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Data/DA_DGR_SyncAlcohol");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package for DA_DGR_SyncAlcohol"); return nullptr; }
    Pkg->FullyLoad();

    UDrinkableDataAsset* Asset = FindObject<UDrinkableDataAsset>(Pkg, TEXT("DA_DGR_SyncAlcohol"));
    if (!Asset) {
        Asset = NewObject<UDrinkableDataAsset>(Pkg, TEXT("DA_DGR_SyncAlcohol"), RF_Public | RF_Standalone);
    }
    if (!Asset) { OutErr = TEXT("Failed to instantiate DA_DGR_SyncAlcohol"); return nullptr; }

    Asset->DrinkableName = FText::FromString(TEXT("DGR Sync Alcohol"));
    Asset->DrinkableDescription = FText::FromString(TEXT("Internal DGR intoxication sync drinkable"));
    Asset->DrinkablePrice = 0;
    Asset->IsSpecialBeer = false;
    Asset->RequiredPlayerRank = 0;
    Asset->ParticipatesInFreeBeerEvent = false;
    Asset->AlcoholStrength = EDrinkableAlcoholStrength::Light;
    Asset->SpecialEdition = nullptr;
    Asset->RequiredDLC = nullptr;
    Asset->bPlayFireworks = false;
    Asset->bFreeIfWearingDLC = false;
    Asset->StatConsumed = nullptr;
    Asset->StatRoundOrdered = nullptr;
    Asset->OrderShout = nullptr;
    Asset->OrderCheeringShout = nullptr;
    Asset->DrinkSaluteShout = nullptr;
    Asset->buff = nullptr;
    Asset->OneEffectComponentPerCharacter = false;

    return SaveDataAsset(Asset, OutErr) ? Asset : nullptr;
}

UBlueprint* GetOrCreateBarGlassPhysicsBaseStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/Bar_Glass_Physics_Base.Bar_Glass_Physics_Base");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass) return Existing;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"), TEXT("Bar_Glass_Physics_Base"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UBlueprint* GetOrCreateIJukeboxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Art/Environments/ShipTesting/IJukebox.IJukebox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("StopJukebox"))) {
            return Existing;
        }
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/Art/Environments/ShipTesting"), TEXT("IJukebox"),
        UInterface::StaticClass(), Diag, BPTYPE_Interface);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopJukebox"), Diag);
        F.End();
    }

    return CompileSave(BP, Diag, OutErr) ? BP : nullptr;
}

UWidgetBlueprint* GetOrCreateClaimableRewardsViewStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/UI/ClaimableRewards/UI_ClaimableRewards_View.UI_ClaimableRewards_View");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->IsChildOf(UClaimableRewardViewWidget::StaticClass())) {
            return Existing;
        }
    }
    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/ClaimableRewards"), TEXT("UI_ClaimableRewards_View"),
        UClaimableRewardViewWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!WBP->WidgetTree->RootWidget) {
        UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
        WBP->WidgetTree->RootWidget = Root;
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    }
    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

UWidgetBlueprint* GetOrCreateWNDClaimableRewardsStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/UI/ClaimableRewards/WND_ClaimableRewards.WND_ClaimableRewards");
    if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass &&
            Existing->GeneratedClass->IsChildOf(UWindowWidget::StaticClass()) &&
            Existing->GeneratedClass->FindPropertyByName(TEXT("Data"))) {
            return Existing;
        }
    }
    FK2Diag Diag;
    UBlueprint* BaseBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/UI/ClaimableRewards"), TEXT("WND_ClaimableRewards"),
        UWindowWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(BaseBP);
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!WBP->WidgetTree->RootWidget) {
        UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
        WBP->WidgetTree->RootWidget = Root;
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    }
    FK2Emitter::AddVariable(WBP, TEXT("Data"), FK2Emitter::PinStruct(FClaimableRewardView::StaticStruct()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("RewardView"), FK2Emitter::PinObject(UClaimableRewardViewWidget::StaticClass()), {}, Diag);
    return CompileSave(WBP, Diag, OutErr) ? WBP : nullptr;
}

} // namespace DGRStubs
