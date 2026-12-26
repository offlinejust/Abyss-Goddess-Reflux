#pragma once

#include "DGRBlueprintBuilder.h"
#include "k2/DGRK2PlayerBridgeHooks.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "FSDGameInstance.h"
#include "FSDSaveGame.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetGuidLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"
#include "WindowWidget.h"

namespace DGRPlayerBridge {

inline UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_PlayerBridge"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_PlayerBridge");
        return nullptr;
    }
    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    DGRBP::AddVariable(BP, TEXT("OwnerPlayerState"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("RegisteredPlayerKey"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    DGRBP::AddVariable(BP, TEXT("bLocalClientInitialized"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("HellCoins"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("bHasPaidEntry"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("bEntryPaymentPending"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastPendingEntryCost"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), false, false);
    DGRBP::AddVariable(BP, TEXT("LastCashOutPayout"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("bParticipatedInWonRound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("bRepCanActivateIronWill"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepCurrentLP"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepSoulsCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepPendingSoulsCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepActiveSoulRowsCsv"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("RepPendingSoulRowsCsv"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("RepActiveBuffRowsCsv"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("RepCardRanksCsv"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("LastNotifiedLiverLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("RepLiverXP"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RepAlcPenalty"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("bRepCanSurrender"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    // Combat HUD replicated state (plain replicated fields + single RepNotify revision bumped once per SyncActivePlayerHUDState)
    DGRBP::AddVariable(BP, TEXT("RepIsSeatedAtCounter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepCanStandUp"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepPlayerCurrentAlcohol"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepPlayerAlcoholMax"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepRerollCost"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepTrickUseCoinCost"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepSuggestedChangeCost"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandCards"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandSealed"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandRemainTurns"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandCardRanks"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandRequiredAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepHandCanUse"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(BP, TEXT("RepPlayerHandLimit"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("4"), true, false);
    DGRBP::AddVariable(BP, TEXT("RepCombatHudRevision"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);

    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;
    UK2Node_CustomEvent* EvNotice = DGRBP::AddCustomEvent(
        EG, TEXT("Client_ShowBarMenuNotice"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 1600);
    DGRBP::AddCustomEventParam(EvNotice, TEXT("Notice"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    DGRBP::AddCustomEvent(
        EG, TEXT("Client_RefreshBarMenuPanel"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 1720);
    // Bug #2: Unobtrusive top-right line-by-line liver level-up toast RPC (declared on skeleton so GM SSOT can call it)
    {
        UK2Node_CustomEvent* EvLvUp = DGRBP::AddCustomEvent(
            EG, TEXT("Client_NotifyLiverLevelUp"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 2240);
        const auto IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldLevel"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewLevel"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldAlcMax"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewAlcMax"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldHandLim"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewHandLim"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldTricks"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewTricks"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldLP"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewLP"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("OldSoulCap"), IntT);
        DGRBP::AddCustomEventParam(EvLvUp, TEXT("NewSoulCap"), IntT);
    }
    UK2Node_CustomEvent* EvGrant = DGRBP::AddCustomEvent(
        EG, TEXT("Client_GrantCreditsPayout"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 1840);
    DGRBP::AddCustomEventParam(EvGrant, TEXT("CreditsPayout"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    UK2Node_CustomEvent* EvReqPay = DGRBP::AddCustomEvent(
        EG, TEXT("Client_RequestEntryPayment"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 1960);
    DGRBP::AddCustomEventParam(EvReqPay, TEXT("EntryCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    UK2Node_CustomEvent* EvCancelPay = DGRBP::AddCustomEvent(
        EG, TEXT("Client_CancelEntryPayment"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 2040);
    DGRBP::AddCustomEventParam(EvCancelPay, TEXT("Reason"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    UK2Node_CustomEvent* EvSoulRep = DGRBP::AddCustomEvent(
        EG, TEXT("Client_OpenSoulReplaceModal"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 2380);
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("SpotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("IncomingSoulRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("IncomingPrice"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("PlayerCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("bNeedsReplace"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
    DGRBP::AddCustomEventParam(EvSoulRep, TEXT("CurrentSoulRows"),
                               DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name, nullptr, EPinContainerType::Array));
    DGRBP::AddCustomEvent(
        EG, TEXT("Client_CloseSoulReplaceModal"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 2480);
    DGRBP::AddCustomEvent(EG, TEXT("TryInjectBarMenuPanel"), 0, 0, 2100);
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(BP, TEXT("RefreshLocalSession7HUDs"), Entry);
        UK2Node_FunctionEntry* CEntry = nullptr;
        DGRBP::AddFunctionGraph(BP, TEXT("RefreshLocalCombatHUD"), CEntry);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bOnlyRelevantToOwner = true;
        CDO->bAlwaysRelevant = false;
        CDO->NetUpdateFrequency = 10.0f;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}


inline bool FinalizePlayerBridge(UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* SaveBP,
                                 UWidgetBlueprint* BarMenuPanelWBP, UWidgetBlueprint* IronWillHUD,
                                 UWidgetBlueprint* SurrenderHUD, UWidgetBlueprint* PlayerHUDWBP,
                                 UWidgetBlueprint* LevelUpToastWBP, UWidgetBlueprint* SoulReplaceWBP,
                                 UWidgetBlueprint* EscapeStatsWBP, UBlueprint* SoulCatalogBP,
                                 UBlueprint* BarOrderMenuStub, FString& OutErr) {
    if (!BridgeBP || !GMBP || !SaveBP || !BarMenuPanelWBP || !IronWillHUD || !SurrenderHUD || !PlayerHUDWBP || !LevelUpToastWBP || !SoulReplaceWBP || !EscapeStatsWBP || !SoulCatalogBP || !BarOrderMenuStub) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerBridge");
        return false;
    }
    UBlueprint* GameManagerBP = GMBP;
    (void)GameManagerBP;
    UClass* GMClass = GMBP->GeneratedClass;
    UClass* SaveClass = SaveBP->GeneratedClass;
    UEdGraph* EG = DGRBP::RequireEventGraph(BridgeBP, OutErr);
    if (!EG) return false;

    // 1. Session 7 HUD variables + RefreshLocalSession7HUDs + OnRep handlers
    UClass* IWClass = IronWillHUD->GeneratedClass;
    UClass* SurClass = SurrenderHUD->GeneratedClass;
    UClass* PHUDClass = PlayerHUDWBP->GeneratedClass;
    UClass* ToastClass = LevelUpToastWBP->GeneratedClass;
    UClass* SoulRepClass = SoulReplaceWBP->GeneratedClass;

    DGRBP::AddVariable(BridgeBP, TEXT("IronWillHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, IWClass));
    DGRBP::AddVariable(BridgeBP, TEXT("SurrenderHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SurClass));
    DGRBP::AddVariable(BridgeBP, TEXT("PlayerHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, PHUDClass));
    DGRBP::AddVariable(BridgeBP, TEXT("LevelUpToastWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, ToastClass));
    DGRBP::AddVariable(BridgeBP, TEXT("SoulReplaceHUDWidget"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SoulRepClass));
    DGRBP::AddVariable(BridgeBP, TEXT("bWasSession7HudCursorActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    if (!DGRK2::AddPlayerBridgeSoulAndEscapeHooks(
            BridgeBP, GMClass, EscapeStatsWBP->GeneratedClass, ToastClass, SoulCatalogBP->GeneratedClass, OutErr)) {
        return false;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr)) return false;

    // 6a. RefreshLocalSession7HUDs() on BP_DGR_PlayerBridge (reads ONLY replicated Bridge & GM fields)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(BridgeBP, TEXT("RefreshLocalSession7HUDs"), Entry, OutErr);
        if (!G) return false;

        // Guard: Owner -> Cast<APlayerController> -> IsLocalController()
        UK2Node_CallFunction* GetOwn = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 180, 140);
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, APlayerController::StaticClass(), 380, 0);
        DGRBP::Connect(GetOwn->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(Entry, CastPC);
        UK2Node_CallFunction* LogNoPC7 = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalSession7HUDs: Owner is not APlayerController"), 380, -180, false);
        DGRBP::Exec(CastPC, LogNoPC7, UEdGraphSchema_K2::PN_CastFailed);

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
        // Also poll TryInjectBarMenuPanel on local 0.25s timer as timing-race safeguard for UI_Bar_OrderMenu
        UK2Node_CallFunction* CallTryInjPoll = DGRBP::AddSelfCall(G, TEXT("TryInjectBarMenuPanel"), 1120, -120);
        DGRBP::Exec(BrLoc, CallTryInjPoll, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallTryInjPoll, BrIW);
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
        UK2Node_CallFunction* LogNoIW = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalSession7HUDs: failed to cast W_DGR_IronWillHUD"), 1980, -320, false);
        DGRBP::Exec(BrIW, BrSur, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddIW, BrSur);
        DGRBP::Exec(CastIW, LogNoIW, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(LogNoIW, BrSur);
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
        UK2Node_CallFunction* LogNoSur = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalSession7HUDs: failed to cast W_DGR_SurrenderHUD"), 3820, -320, false);
        UK2Node_CallFunction* LogNoGM7 = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalSession7HUDs: BP_DGR_GameManager not found"), 5240, -180, false);
        DGRBP::Exec(BrSur, GetGM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddSur, GetGM);
        DGRBP::Exec(CastSur, LogNoSur, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(LogNoSur, GetGM);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, LogNoGM7, UEdGraphSchema_K2::PN_CastFailed);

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
        UK2Node_CallFunction* CallRefCombat = DGRBP::AddSelfCall(G, TEXT("RefreshLocalCombatHUD"), 6440, 0);
        DGRBP::Exec(RefSur, CallRefCombat);

        // Manage mouse cursor & GameAndUI input mode strictly while IronWill or Surrender button is interactive
        UK2Node_CallFunction* AnyInt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 6600, 140);
        DGRBP::Connect(GetRepCanIW->FindPin(TEXT("bRepCanActivateIronWill")), AnyInt->FindPin(TEXT("A")));
        DGRBP::Connect(GetRepCanSur->FindPin(TEXT("bRepCanSurrender")), AnyInt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrAny = DGRBP::AddBranch(G, 6780, 0);
        DGRBP::Exec(CallRefCombat, BrAny);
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

        // Interactive == false: drop Session7 cursor flag, and ONLY hide mouse cursor / restore GameOnly
        // when NOT seated at DGR counter AND no vanilla DRG window (ESC menu, Settings, Bar Order Menu) is open!
        UK2Node_VariableGet* GetWas2 = DGRBP::AddVarGet(G, TEXT("bWasSession7HudCursorActive"), 6960, 160);
        UK2Node_VariableGet* GetSeatGuard = DGRBP::AddVarGet(G, TEXT("RepIsSeatedAtCounter"), 6960, 220);
        UK2Node_CallFunction* NotSeated = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 7080, 220);
        DGRBP::Connect(GetSeatGuard->FindPin(TEXT("RepIsSeatedAtCounter")), NotSeated->FindPin(TEXT("A")));
        UK2Node_CallFunction* CanDropCur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 7120, 180);
        DGRBP::Connect(GetWas2->FindPin(TEXT("bWasSession7HudCursorActive")), CanDropCur->FindPin(TEXT("A")));
        DGRBP::Connect(NotSeated->GetReturnValuePin(), CanDropCur->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrWasOff = DGRBP::AddBranch(G, 7220, 140);
        DGRBP::Exec(BrAny, BrWasOff, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(CanDropCur->GetReturnValuePin(), BrWasOff->GetConditionPin());

        UK2Node_VariableSet* SetWasF = DGRBP::AddVarSet(G, TEXT("bWasSession7HudCursorActive"), 7420, 140);
        SetWasF->FindPin(TEXT("bWasSession7HudCursorActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrWasOff, SetWasF, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetWmS7 = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 7660, 240);
        UK2Node_CallFunction* ValWmS7 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7880, 240);
        DGRBP::Connect(GetWmS7->GetReturnValuePin(), ValWmS7->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValWmS7 = DGRBP::AddBranch(G, 7980, 140);
        DGRBP::Exec(SetWasF, BrValWmS7);
        DGRBP::Connect(ValWmS7->GetReturnValuePin(), BrValWmS7->GetConditionPin());

        UK2Node_CallFunction* AnyWinS7 = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen"), 8180, 240);
        DGRBP::Connect(GetWmS7->GetReturnValuePin(), AnyWinS7->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrAnyWinS7 = DGRBP::AddBranch(G, 8300, 140);
        DGRBP::Exec(BrValWmS7, BrAnyWinS7, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AnyWinS7->GetReturnValuePin(), BrAnyWinS7->GetConditionPin());

        UK2Node_VariableSet* SetCurF = DGRBP::AddVarSet(G, TEXT("bShowMouseCursor"), 8580, 140, APlayerController::StaticClass());
        DGRBP::Connect(CastPC->GetCastResultPin(), SetCurF->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCurF->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* SetModeG = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), 8860, 140);
        DGRBP::Connect(CastPC->GetCastResultPin(), SetModeG->FindPin(TEXT("PlayerController")));

        DGRBP::Exec(BrAnyWinS7, SetCurF, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrValWmS7, SetCurF, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetCurF, SetModeG);
    }

    // 6a-1b. RefreshLocalCombatHUD(): manages W_DGR_PlayerHUD (UWindowWidget) via UWindowManager
    //        (NEVER AddToViewport above DRG pause menu; cleanly opens/closes window & handles ESC!)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(BridgeBP, TEXT("RefreshLocalCombatHUD"), Entry, OutErr);
        if (!G) return false;

        UK2Node_CallFunction* GetOwn = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 180, 140);
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, APlayerController::StaticClass(), 380, 0);
        DGRBP::Connect(GetOwn->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(Entry, CastPC);
        UK2Node_CallFunction* LogNoPC = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalCombatHUD: Owner is not APlayerController"), 380, -180, false);
        DGRBP::Exec(CastPC, LogNoPC, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* IsLoc = DGRBP::AddCall(G, AController::StaticClass(), TEXT("IsLocalController"), 620, 140);
        DGRBP::Connect(CastPC->GetCastResultPin(), IsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(CastPC, BrLoc);
        DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

        UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 1020, 140);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(BrLoc, GetGM, UEdGraphSchema_K2::PN_Then);
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 1280, 0);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(GetGM, CastGM);
        UK2Node_CallFunction* LogNoGM = DGRBP::AddPrint(G, TEXT("[DGR ERROR] RefreshLocalCombatHUD: BP_DGR_GameManager not found"), 1280, -180, false);
        DGRBP::Exec(CastGM, LogNoGM, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1500, 140, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetBC->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1660, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 1820, 0);
        DGRBP::Exec(CastGM, BrBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("RepIsSeatedAtCounter"), 1900, 140);
        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 1900, 200, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetRA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ShouldShow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2060, 160);
        DGRBP::Connect(GetSeat->FindPin(TEXT("RepIsSeatedAtCounter")), ShouldShow->FindPin(TEXT("A")));
        DGRBP::Connect(GetRA->FindPin(TEXT("bRoundActive")), ShouldShow->FindPin(TEXT("B")));

        UK2Node_CallFunction* GetWM = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 1960, -140);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2160, -140);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));

        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 2320, 0);
        DGRBP::Exec(BrBC, BrShow, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ShouldShow->GetReturnValuePin(), BrShow->GetConditionPin());

        // ==================== SHOW path (ShouldShow == true) ====================
        UK2Node_IfThenElse* BrWMOn = DGRBP::AddBranch(G, 2560, -140);
        DGRBP::Exec(BrShow, BrWMOn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWMOn->GetConditionPin());

        // --- SHOW with WindowManager: OpenWindowFromClass(PHUDClass, ZOrder=5, ShowCursor=true) ---
        UK2Node_VariableGet* GetWOn = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 2640, -280);
        UK2Node_CallFunction* ValWOn = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2800, -280);
        DGRBP::Connect(GetWOn->FindPin(TEXT("PlayerHUDWidget")), ValWOn->FindPin(TEXT("Object")));
        UK2Node_CallFunction* IsOpenOn = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), 2800, -360);
        DGRBP::Connect(GetWM->GetReturnValuePin(), IsOpenOn->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetWOn->FindPin(TEXT("PlayerHUDWidget")), IsOpenOn->FindPin(TEXT("Window")));
        UK2Node_CallFunction* AlreadyOpen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2980, -300);
        DGRBP::Connect(ValWOn->GetReturnValuePin(), AlreadyOpen->FindPin(TEXT("A")));
        DGRBP::Connect(IsOpenOn->GetReturnValuePin(), AlreadyOpen->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrAlreadyOpen = DGRBP::AddBranch(G, 3140, -220);
        DGRBP::Exec(BrWMOn, BrAlreadyOpen, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AlreadyOpen->GetReturnValuePin(), BrAlreadyOpen->GetConditionPin());

        UK2Node_CallFunction* AnyOpen = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen"), 3340, -340);
        DGRBP::Connect(GetWM->GetReturnValuePin(), AnyOpen->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrAnyO = DGRBP::AddBranch(G, 3500, -220);
        DGRBP::Exec(BrAlreadyOpen, BrAnyO, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(AnyOpen->GetReturnValuePin(), BrAnyO->GetConditionPin());

        UK2Node_CallFunction* CloseAll = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("CloseAllWindows"), 3740, -300);
        DGRBP::Connect(GetWM->GetReturnValuePin(), CloseAll->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrAnyO, CloseAll, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* OpenWinCls = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("OpenWindowFromClass"), 4000, -220);
        DGRBP::Connect(GetWM->GetReturnValuePin(), OpenWinCls->FindPin(UEdGraphSchema_K2::PN_Self));
        OpenWinCls->FindPin(TEXT("WindowClass"))->DefaultObject = PHUDClass;
        OpenWinCls->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("5");
        OpenWinCls->FindPin(TEXT("ShowCursor"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CloseAll, OpenWinCls);
        DGRBP::Exec(BrAnyO, OpenWinCls, UEdGraphSchema_K2::PN_Else);

        UK2Node_DynamicCast* CastWMWin = DGRBP::AddCast(G, PHUDClass, 4300, -220);
        DGRBP::Connect(OpenWinCls->GetReturnValuePin(), CastWMWin->GetCastSourcePin());
        DGRBP::Exec(OpenWinCls, CastWMWin);
        UK2Node_VariableSet* SetWWM = DGRBP::AddVarSet(G, TEXT("PlayerHUDWidget"), 4560, -220);
        DGRBP::Connect(CastWMWin->GetCastResultPin(), SetWWM->FindPin(TEXT("PlayerHUDWidget")));
        DGRBP::Exec(CastWMWin, SetWWM);
        UK2Node_VariableSet* SetOwWM = DGRBP::AddVarSet(G, TEXT("OwningBridge"), 4800, -220, PHUDClass);
        DGRBP::Connect(CastWMWin->GetCastResultPin(), SetOwWM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_Self* SelfWM = DGRBP::SpawnNode<UK2Node_Self>(G, 4640, -340);
        SelfWM->AllocateDefaultPins();
        DGRBP::Connect(SelfWM->FindPin(UEdGraphSchema_K2::PN_Self), SetOwWM->FindPin(TEXT("OwningBridge")));
        DGRBP::Exec(SetWWM, SetOwWM);

        // Seamless subtitle handoff into W_DGR_PlayerHUD::FemmeNativeSubtitle on open (once per open)
        UK2Node_CallFunction* ResOpen = DGRBP::AddCall(G, GMClass, TEXT("ScheduleResumeFemmeSubtitle"), 5000, -220);
        DGRBP::Connect(CastGM->GetCastResultPin(), ResOpen->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetOwWM, ResOpen);

        // Safety net: ensure viewport attachment after OpenWindowFromClass (e.g. if CloseWindow previously removed from parent)
        UK2Node_VariableGet* GetWChk = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 5200, -340);
        UK2Node_CallFunction* InVPWM = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("IsInViewport"), 5340, -340);
        DGRBP::Connect(GetWChk->FindPin(TEXT("PlayerHUDWidget")), InVPWM->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrInVPWM = DGRBP::AddBranch(G, 5480, -220);
        DGRBP::Exec(ResOpen, BrInVPWM);
        DGRBP::Exec(BrAlreadyOpen, BrInVPWM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InVPWM->GetReturnValuePin(), BrInVPWM->GetConditionPin());
        UK2Node_CallFunction* AddVPWM = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("AddToViewport"), 5720, -300);
        DGRBP::Connect(GetWChk->FindPin(TEXT("PlayerHUDWidget")), AddVPWM->FindPin(UEdGraphSchema_K2::PN_Self));
        AddVPWM->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("5");
        DGRBP::Exec(BrInVPWM, AddVPWM, UEdGraphSchema_K2::PN_Else);

        // --- SHOW without WindowManager (headless DGRVerifyCombat fallback) ---
        UK2Node_VariableGet* GetWHl = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 2640, 80);
        UK2Node_CallFunction* ValWHl = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2800, 80);
        DGRBP::Connect(GetWHl->FindPin(TEXT("PlayerHUDWidget")), ValWHl->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasWHl = DGRBP::AddBranch(G, 2980, 0);
        DGRBP::Exec(BrWMOn, BrHasWHl, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValWHl->GetReturnValuePin(), BrHasWHl->GetConditionPin());

        UK2Node_CallFunction* CreateW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 3240, 80);
        CreateW->FindPin(TEXT("WidgetType"))->DefaultObject = PHUDClass;
        DGRBP::Connect(CastPC->GetCastResultPin(), CreateW->FindPin(TEXT("OwningPlayer")));
        DGRBP::Exec(BrHasWHl, CreateW, UEdGraphSchema_K2::PN_Else);
        UK2Node_DynamicCast* CastW = DGRBP::AddCast(G, PHUDClass, 3520, 80);
        DGRBP::Connect(CreateW->GetReturnValuePin(), CastW->GetCastSourcePin());
        DGRBP::Exec(CreateW, CastW);
        UK2Node_VariableSet* SetW = DGRBP::AddVarSet(G, TEXT("PlayerHUDWidget"), 3780, 80);
        DGRBP::Connect(CastW->GetCastResultPin(), SetW->FindPin(TEXT("PlayerHUDWidget")));
        DGRBP::Exec(CastW, SetW);
        UK2Node_VariableSet* SetOw = DGRBP::AddVarSet(G, TEXT("OwningBridge"), 4020, 80, PHUDClass);
        DGRBP::Connect(CastW->GetCastResultPin(), SetOw->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_Self* SelfN1 = DGRBP::SpawnNode<UK2Node_Self>(G, 3860, 180);
        SelfN1->AllocateDefaultPins();
        DGRBP::Connect(SelfN1->FindPin(UEdGraphSchema_K2::PN_Self), SetOw->FindPin(TEXT("OwningBridge")));
        DGRBP::Exec(SetW, SetOw);

        UK2Node_VariableGet* GetW2 = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 4240, 160);
        UK2Node_CallFunction* InVP = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("IsInViewport"), 4400, 160);
        DGRBP::Connect(GetW2->FindPin(TEXT("PlayerHUDWidget")), InVP->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrInVP = DGRBP::AddBranch(G, 4560, 40);
        DGRBP::Exec(BrHasWHl, BrInVP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetOw, BrInVP);
        DGRBP::Connect(InVP->GetReturnValuePin(), BrInVP->GetConditionPin());
        UK2Node_CallFunction* AddVP = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("AddToViewport"), 4820, 80);
        DGRBP::Connect(GetW2->FindPin(TEXT("PlayerHUDWidget")), AddVP->FindPin(UEdGraphSchema_K2::PN_Self));
        AddVP->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrInVP, AddVP, UEdGraphSchema_K2::PN_Else);

        // Merge SHOW paths -> RefreshFromBattleState + SetKeyboardFocus
        UK2Node_VariableGet* GetWRef = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 5680, -40);
        UK2Node_CallFunction* RefHUD = DGRBP::AddCall(G, PHUDClass, TEXT("RefreshFromBattleState"), 5840, -140);
        DGRBP::Connect(GetWRef->FindPin(TEXT("PlayerHUDWidget")), RefHUD->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_Self* SelfN2 = DGRBP::SpawnNode<UK2Node_Self>(G, 5660, 80);
        SelfN2->AllocateDefaultPins();
        DGRBP::Connect(SelfN2->FindPin(UEdGraphSchema_K2::PN_Self), RefHUD->FindPin(TEXT("InBridge")));
        DGRBP::Connect(CastGM->GetCastResultPin(), RefHUD->FindPin(TEXT("InGM")));
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), RefHUD->FindPin(TEXT("InCore")));
        DGRBP::Exec(BrInVPWM, RefHUD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddVPWM, RefHUD);
        DGRBP::Exec(BrInVP, RefHUD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddVP, RefHUD);

        // Keep keyboard focus on W_DGR_PlayerHUD when open so 1-4 / Space / Escape work immediately
        UK2Node_CallFunction* HasKBF = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("HasKeyboardFocus"), 6080, 20);
        DGRBP::Connect(GetWRef->FindPin(TEXT("PlayerHUDWidget")), HasKBF->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrKBF = DGRBP::AddBranch(G, 6260, -140);
        DGRBP::Exec(RefHUD, BrKBF);
        DGRBP::Connect(HasKBF->GetReturnValuePin(), BrKBF->GetConditionPin());
        UK2Node_CallFunction* FocusHUD = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetKeyboardFocus"), 6500, -140);
        DGRBP::Connect(GetWRef->FindPin(TEXT("PlayerHUDWidget")), FocusHUD->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrKBF, FocusHUD, UEdGraphSchema_K2::PN_Else);

        // ==================== HIDE path (ShouldShow == false) ====================
        UK2Node_VariableGet* GetWOff = DGRBP::AddVarGet(G, TEXT("PlayerHUDWidget"), 2560, 420);
        UK2Node_CallFunction* ValWOff = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2720, 420);
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), ValWOff->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasWOff = DGRBP::AddBranch(G, 2900, 320);
        DGRBP::Exec(BrShow, BrHasWOff, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValWOff->GetReturnValuePin(), BrHasWOff->GetConditionPin());

        UK2Node_VariableGet* GetLVOff = DGRBP::AddVarGet(G, TEXT("bLastVisible"), 3100, 420, PHUDClass);
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), GetLVOff->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsOpenOff = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), 3100, 520);
        DGRBP::Connect(GetWM->GetReturnValuePin(), IsOpenOff->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), IsOpenOff->FindPin(TEXT("Window")));
        UK2Node_CallFunction* WMAndOpen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3320, 500);
        DGRBP::Connect(ValWM->GetReturnValuePin(), WMAndOpen->FindPin(TEXT("A")));
        DGRBP::Connect(IsOpenOff->GetReturnValuePin(), WMAndOpen->FindPin(TEXT("B")));
        UK2Node_CallFunction* NeedHide = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 3480, 440);
        DGRBP::Connect(GetLVOff->FindPin(TEXT("bLastVisible")), NeedHide->FindPin(TEXT("A")));
        DGRBP::Connect(WMAndOpen->GetReturnValuePin(), NeedHide->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrNeedHide = DGRBP::AddBranch(G, 3660, 320);
        DGRBP::Exec(BrHasWOff, BrNeedHide, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NeedHide->GetReturnValuePin(), BrNeedHide->GetConditionPin());

        UK2Node_CallFunction* RefHide = DGRBP::AddCall(G, PHUDClass, TEXT("RefreshFromBattleState"), 3920, 320);
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), RefHide->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfN2->FindPin(UEdGraphSchema_K2::PN_Self), RefHide->FindPin(TEXT("InBridge")));
        DGRBP::Connect(CastGM->GetCastResultPin(), RefHide->FindPin(TEXT("InGM")));
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), RefHide->FindPin(TEXT("InCore")));
        DGRBP::Exec(BrNeedHide, RefHide, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrWMOff = DGRBP::AddBranch(G, 4240, 320);
        DGRBP::Exec(RefHide, BrWMOff);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWMOff->GetConditionPin());

        UK2Node_IfThenElse* BrNeedClose = DGRBP::AddBranch(G, 4520, 320);
        DGRBP::Exec(BrWMOff, BrNeedClose, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsOpenOff->GetReturnValuePin(), BrNeedClose->GetConditionPin());

        UK2Node_CallFunction* CloseWin = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("CloseWindow"), 4800, 320);
        DGRBP::Connect(GetWM->GetReturnValuePin(), CloseWin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), CloseWin->FindPin(TEXT("Window")));
        DGRBP::Exec(BrNeedClose, CloseWin, UEdGraphSchema_K2::PN_Then);

        // Guarantee cursor & GameOnly input are restored when no window remains open (prevents locked bar interactions after StopGame/EndRound!)
        UK2Node_CallFunction* AnyStillOpen = DGRBP::AddCall(G, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen"), 5040, 420);
        DGRBP::Connect(GetWM->GetReturnValuePin(), AnyStillOpen->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NoWin = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 5200, 420);
        DGRBP::Connect(AnyStillOpen->GetReturnValuePin(), NoWin->FindPin(TEXT("A")));
        UK2Node_CallFunction* NotS7 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 5200, 480);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bWasSession7HudCursorActive"), 5040, 480)->FindPin(TEXT("bWasSession7HudCursorActive")), NotS7->FindPin(TEXT("A")));
        UK2Node_CallFunction* RestoreGO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5340, 440);
        DGRBP::Connect(NoWin->GetReturnValuePin(), RestoreGO->FindPin(TEXT("A")));
        DGRBP::Connect(NotS7->GetReturnValuePin(), RestoreGO->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrGO = DGRBP::AddBranch(G, 5400, 320);
        DGRBP::Exec(CloseWin, BrGO);
        DGRBP::Connect(RestoreGO->GetReturnValuePin(), BrGO->GetConditionPin());
        UK2Node_VariableSet* HideCur = DGRBP::AddVarSet(G, TEXT("bShowMouseCursor"), 5660, 320, APlayerController::StaticClass());
        DGRBP::Connect(CastPC->GetCastResultPin(), HideCur->FindPin(UEdGraphSchema_K2::PN_Self));
        HideCur->FindPin(TEXT("bShowMouseCursor"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrGO, HideCur, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* SetGO = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), 5920, 320);
        DGRBP::Connect(CastPC->GetCastResultPin(), SetGO->FindPin(TEXT("PlayerController")));
        DGRBP::Exec(HideCur, SetGO);

        // Seamless subtitle handoff back to Space Rig HUD_Subtitles on close (e.g. defeat voice lines)
        UK2Node_CallFunction* ResClose = DGRBP::AddCall(G, GMClass, TEXT("ScheduleResumeFemmeSubtitle"), 6180, 380);
        DGRBP::Connect(CastGM->GetCastResultPin(), ResClose->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetGO, ResClose);
        DGRBP::Exec(BrGO, ResClose, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* RemVP = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("RemoveFromParent"), 4520, 480);
        DGRBP::Connect(GetWOff->FindPin(TEXT("PlayerHUDWidget")), RemVP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrWMOff, RemVP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(RemVP, ResClose);
    }

    // Single atomic RepNotify for combat HUD state (fires once per SyncActivePlayerHUDState on both host and remote clients)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BridgeBP, TEXT("OnRep_RepCombatHudRevision"), Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(G, TEXT("RefreshLocalCombatHUD"), 280, 0);
        DGRBP::Exec(Entry, CallRef);
    }

    // 6a-2. Wire OnRep_bRepCanActivateIronWill, OnRep_RepCurrentLP, OnRep_bRepCanSurrender -> RefreshLocalSession7HUDs()
    for (const TCHAR* RepFn : {TEXT("OnRep_bRepCanActivateIronWill"), TEXT("OnRep_RepCurrentLP"), TEXT("OnRep_bRepCanSurrender")}) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BridgeBP, RepFn, Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(G, TEXT("RefreshLocalSession7HUDs"), 260, 0);
        DGRBP::Exec(Entry, CallRef);
    }

    // 2. Bar menu injection variables, RPCs & WindowManager events
    UClass* PanelClass = BarMenuPanelWBP->GeneratedClass;
    UClass* OrderMenuClass = BarOrderMenuStub->GeneratedClass;

    DGRBP::AddVariable(BridgeBP, TEXT("InjectedBarMenuPanel"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, PanelClass));
    DGRBP::AddVariable(BridgeBP, TEXT("BarMenuInjectionCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BridgeBP, TEXT("bWindowManagerBound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));


    // RPCs & WindowManager event
    UK2Node_CustomEvent* EvReqStart = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RequestStartOrContinueGame"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 950);
    UEdGraphPin* ReqHardPin = DGRBP::AddCustomEventParam(
        EvReqStart, TEXT("bRequestedHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

    UK2Node_CustomEvent* EvReqCash = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RequestCashOut"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 1300);

    // Find pre-declared Client_ShowBarMenuNotice, Client_RefreshBarMenuPanel, & TryInjectBarMenuPanel custom events
    UK2Node_CustomEvent* EvClientNotice = nullptr;
    UK2Node_CustomEvent* EvClientRefresh = nullptr;
    UK2Node_CustomEvent* EvTryInject = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
            if (CE->CustomFunctionName == TEXT("Client_ShowBarMenuNotice")) {
                EvClientNotice = CE;
            } else if (CE->CustomFunctionName == TEXT("Client_RefreshBarMenuPanel")) {
                EvClientRefresh = CE;
            } else if (CE->CustomFunctionName == TEXT("TryInjectBarMenuPanel")) {
                EvTryInject = CE;
            }
        }
    }
    UEdGraphPin* NoticePin = EvClientNotice ? EvClientNotice->FindPin(TEXT("Notice")) : nullptr;
    if (!EvClientNotice || !NoticePin || !EvClientRefresh || !EvTryInject) {
        OutErr = TEXT("Pre-declared BarMenu custom events not found on BP_DGR_PlayerBridge");
        return false;
    }

    UK2Node_CustomEvent* EvWinOpened = DGRBP::AddCustomEvent(EG, TEXT("HandleFirstWindowOpened"), 0, 0, 1800);
    UK2Node_CustomEvent* EvBindWM = DGRBP::AddCustomEvent(EG, TEXT("BindWindowManagerForBarMenu"), 0, 0, 2500);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);

    // HandleFirstWindowOpened -> TryInjectBarMenuPanel + Client_RefreshBarMenuPanel immediately & via one-shot next-frame timers
    // (guarantees fresh state on cached UI_Bar_OrderMenu reopen without clearing active notices on 0.25s poll ticks)
    {
        UK2Node_CallFunction* CallNow = DGRBP::AddSelfCall(EG, TEXT("TryInjectBarMenuPanel"), 320, 1800);
        DGRBP::Exec(EvWinOpened, CallNow);
        UK2Node_CallFunction* RefNow = DGRBP::AddSelfCall(EG, TEXT("Client_RefreshBarMenuPanel"), 580, 1800);
        DGRBP::Exec(CallNow, RefNow);
        UK2Node_CallFunction* TimerInj = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 860, 1800);
        TimerInj->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInjectBarMenuPanel");
        TimerInj->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.05");
        TimerInj->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(RefNow, TimerInj);
        UK2Node_CallFunction* TimerRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1160, 1800);
        TimerRef->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("Client_RefreshBarMenuPanel");
        TimerRef->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.06");
        TimerRef->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(TimerInj, TimerRef);
    }


    // 3. Session 4 ClientId save/load, TryInitLocalClient, Server_RegisterClientId, BeginPlay

    // Server_RegisterClientId(InClientGuid: FString)
    UK2Node_CustomEvent* EvServerReg = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RegisterClientId"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 500);
    UEdGraphPin* InGuidPin = DGRBP::AddCustomEventParam(
        EvServerReg, TEXT("InClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    UK2Node_CustomEvent* EvTryInit = DGRBP::AddCustomEvent(EG, TEXT("TryInitLocalClient"), 0, 0, 0);
    // Refresh skeleton class so AddSelfCall sees CustomEvent signatures and Exec pins
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);
    {
        UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 320, 500);
        FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(EvServerReg, FindGM);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, 500);
        DGRBP::Exec(FindGM, CastGM);
        DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

        UK2Node_CallFunction* GetOwnSrv = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 820, 660);
        UK2Node_DynamicCast* CastPCSrv = DGRBP::AddCast(EG, APlayerController::StaticClass(), 1020, 500);
        DGRBP::Exec(CastGM, CastPCSrv);
        DGRBP::Connect(GetOwnSrv->GetReturnValuePin(), CastPCSrv->GetCastSourcePin());

        UK2Node_VariableGet* GetPCPS = DGRBP::AddVarGet(EG, TEXT("PlayerState"), 1260, 640, AController::StaticClass());
        DGRBP::Connect(CastPCSrv->GetCastResultPin(), GetPCPS->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallReg = DGRBP::AddCall(EG, GMClass, TEXT("RegisterPlayerClientId"), 1480, 500);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallReg->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPCPS->FindPin(TEXT("PlayerState")), CallReg->FindPin(TEXT("InPlayerState")));
        DGRBP::Connect(InGuidPin, CallReg->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(CastPCSrv, CallReg);
    }

    // TryInitLocalClient() — runs on owning client (or listen-host)
    {
        // Guard: if bLocalClientInitialized -> return
        UK2Node_VariableGet* GetInit = DGRBP::AddVarGet(EG, TEXT("bLocalClientInitialized"), 220, 120);
        UK2Node_IfThenElse* BrInit = DGRBP::AddBranch(EG, 400, 0);
        DGRBP::Exec(EvTryInit, BrInit);
        DGRBP::Connect(GetInit->FindPin(TEXT("bLocalClientInitialized")), BrInit->GetConditionPin());

        // Check GetOwner() == GetPlayerController(0)
        UK2Node_CallFunction* GetOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 600, 120);
        UK2Node_CallFunction* GetPC0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 600, 220);
        GetPC0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* EqOwn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 840, 160);
        DGRBP::Connect(GetOwn->GetReturnValuePin(), EqOwn->FindPin(TEXT("A")));
        DGRBP::Connect(GetPC0->GetReturnValuePin(), EqOwn->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrIsLocal = DGRBP::AddBranch(EG, 1060, 0);
        DGRBP::Exec(BrInit, BrIsLocal, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(EqOwn->GetReturnValuePin(), BrIsLocal->GetConditionPin());

        // Set bLocalClientInitialized = true -> K2_ClearTimer("TryInitLocalClient")
        UK2Node_VariableSet* SetInit = DGRBP::AddVarSet(EG, TEXT("bLocalClientInitialized"), 1280, 0);
        SetInit->FindPin(TEXT("bLocalClientInitialized"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrIsLocal, SetInit, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* ClearTryTimer = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 1540, 0);
        ClearTryTimer->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInitLocalClient");
        DGRBP::Exec(SetInit, ClearTryTimer);

        // DoesSaveGameExist("DGR_ClientId", 0)
        UK2Node_CallFunction* DoesExist = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"), 1820, 0);
        DoesExist->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        DoesExist->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrExist = DGRBP::AddBranch(EG, 2080, 0);
        DGRBP::Exec(ClearTryTimer, DoesExist);
        DGRBP::Exec(DoesExist, BrExist);
        DGRBP::Connect(DoesExist->GetReturnValuePin(), BrExist->GetConditionPin());

        // True: LoadGameFromSlot -> Cast<BP_DGR_ClientIdSave> -> Server_RegisterClientId(ClientGuid) -> BindWindowManagerForBarMenu
        UK2Node_CallFunction* LoadSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"), 2020, -100);
        LoadSG->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        LoadSG->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrExist, LoadSG, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastLoaded = DGRBP::AddCast(EG, SaveClass, 2280, -100);
        DGRBP::Exec(LoadSG, CastLoaded);
        DGRBP::Connect(LoadSG->GetReturnValuePin(), CastLoaded->GetCastSourcePin());

        UK2Node_VariableGet* GetLoadedGuid = DGRBP::AddVarGet(EG, TEXT("ClientGuid"), 2540, -20, SaveClass);
        DGRBP::Connect(CastLoaded->GetCastResultPin(), GetLoadedGuid->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallReg1 = DGRBP::AddSelfCall(EG, TEXT("Server_RegisterClientId"), 2760, -100);
        DGRBP::Connect(GetLoadedGuid->FindPin(TEXT("ClientGuid")), CallReg1->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(CastLoaded, CallReg1);
        UK2Node_CallFunction* CallBindWM1 = DGRBP::AddSelfCall(EG, TEXT("BindWindowManagerForBarMenu"), 3060, -100);
        DGRBP::Exec(CallReg1, CallBindWM1);

        // False (or CastFailed): CreateSaveGameObject(SaveClass) -> NewGuid -> SaveGameToSlot -> Server_RegisterClientId -> BindWindowManagerForBarMenu
        UK2Node_CallFunction* CreateSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), 2020, 200);
        CreateSG->FindPin(TEXT("SaveGameClass"))->DefaultObject = SaveClass;
        DGRBP::Exec(BrExist, CreateSG, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastLoaded, CreateSG, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_DynamicCast* CastCreated = DGRBP::AddCast(EG, SaveClass, 2300, 200);
        DGRBP::Exec(CreateSG, CastCreated);
        DGRBP::Connect(CreateSG->GetReturnValuePin(), CastCreated->GetCastSourcePin());

        UK2Node_CallFunction* NewGuid = DGRBP::AddCall(EG, UKismetGuidLibrary::StaticClass(), TEXT("NewGuid"), 2300, 360);
        UK2Node_CallFunction* GuidStr = DGRBP::AddCall(EG, UKismetGuidLibrary::StaticClass(), TEXT("Conv_GuidToString"), 2520, 360);
        DGRBP::Connect(NewGuid->GetReturnValuePin(), GuidStr->FindPin(TEXT("InGuid")));

        UK2Node_VariableSet* SetGuid = DGRBP::AddVarSet(EG, TEXT("ClientGuid"), 2740, 200, SaveClass);
        DGRBP::Connect(CastCreated->GetCastResultPin(), SetGuid->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GuidStr->GetReturnValuePin(), SetGuid->FindPin(TEXT("ClientGuid")));
        DGRBP::Exec(CastCreated, SetGuid);

        UK2Node_CallFunction* SaveSG = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), 3020, 200);
        DGRBP::Connect(CastCreated->GetCastResultPin(), SaveSG->FindPin(TEXT("SaveGameObject")));
        SaveSG->FindPin(TEXT("SlotName"))->DefaultValue = TEXT("DGR_ClientId");
        SaveSG->FindPin(TEXT("UserIndex"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetGuid, SaveSG);

        UK2Node_CallFunction* CallReg2 = DGRBP::AddSelfCall(EG, TEXT("Server_RegisterClientId"), 3320, 200);
        DGRBP::Connect(GuidStr->GetReturnValuePin(), CallReg2->FindPin(TEXT("InClientGuid")));
        DGRBP::Exec(SaveSG, CallReg2);
        UK2Node_CallFunction* CallBindWM2 = DGRBP::AddSelfCall(EG, TEXT("BindWindowManagerForBarMenu"), 3620, 200);
        DGRBP::Exec(CallReg2, CallBindWM2);
    }

    // ReceiveBeginPlay -> TryInitLocalClient; on remote clients (!HasAuthority && !bLocalClientInitialized), start 0.25s retry timer (cleared on init)
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, -240);
        UK2Node_CallFunction* StartHudT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 140, -440);
        UK2Node_Self* SelfHudT = DGRBP::SpawnNode<UK2Node_Self>(EG, -40, -340);
        SelfHudT->AllocateDefaultPins();
        DGRBP::Connect(SelfHudT->FindPin(UEdGraphSchema_K2::PN_Self), StartHudT->FindPin(TEXT("Object")));
        StartHudT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("RefreshLocalSession7HUDs");
        StartHudT->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        StartHudT->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BeginPlay, StartHudT);
        UK2Node_CallFunction* CallTry = DGRBP::AddSelfCall(EG, TEXT("TryInitLocalClient"), 380, -240);
        DGRBP::Exec(StartHudT, CallTry);

        UK2Node_CallFunction* HasAuthBP = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 480, -340);
        UK2Node_IfThenElse* BrIsAuthBP = DGRBP::AddBranch(EG, 680, -240);
        DGRBP::Exec(CallTry, BrIsAuthBP);
        DGRBP::Connect(HasAuthBP->GetReturnValuePin(), BrIsAuthBP->GetConditionPin());

        UK2Node_VariableGet* GetInitAfter = DGRBP::AddVarGet(EG, TEXT("bLocalClientInitialized"), 860, -140);
        UK2Node_IfThenElse* BrNeedTimer = DGRBP::AddBranch(EG, 1060, -240);
        DGRBP::Exec(BrIsAuthBP, BrNeedTimer, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetInitAfter->FindPin(TEXT("bLocalClientInitialized")), BrNeedTimer->GetConditionPin());

        UK2Node_CallFunction* TimerTry = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1300, -240);
        TimerTry->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInitLocalClient");
        TimerTry->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        TimerTry->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrNeedTimer, TimerTry, UEdGraphSchema_K2::PN_Else);
    }

    // 4. Bar menu injection & RefreshInjectedBarMenuPanel + OnRep handlers

    // Body: BindWindowManagerForBarMenu (local client subscribes to UWindowManager::OnFirstWindowOpened)
    {
        UK2Node_VariableGet* GetB = DGRBP::AddVarGet(EG, TEXT("bWindowManagerBound"), 240, 2600);
        UK2Node_IfThenElse* BrB = DGRBP::AddBranch(EG, 420, 2500);
        DGRBP::Exec(EvBindWM, BrB);
        DGRBP::Connect(GetB->FindPin(TEXT("bWindowManagerBound")), BrB->GetConditionPin());

        UK2Node_CallFunction* GetWM = DGRBP::AddCall(EG, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 660, 2600);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 900, 2600);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrWM = DGRBP::AddBranch(EG, 1100, 2500);
        DGRBP::Exec(BrB, BrWM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWM->GetConditionPin());

        UK2Node_VariableSet* SetB = DGRBP::AddVarSet(EG, TEXT("bWindowManagerBound"), 1340, 2500);
        SetB->FindPin(TEXT("bWindowManagerBound"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrWM, SetB, UEdGraphSchema_K2::PN_Then);

        UK2Node_CreateDelegate* DelWM = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 1580, 2380);
        DelWM->SelectedFunctionName = TEXT("HandleFirstWindowOpened");
        DelWM->AllocateDefaultPins();
        UK2Node_AddDelegate* BindWM = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 1780, 2500);
        BindWM->SetFromProperty(UWindowManager::StaticClass()->FindPropertyByName(TEXT("OnFirstWindowOpened")),
                                false, UWindowManager::StaticClass());
        BindWM->AllocateDefaultPins();
        DGRBP::Connect(GetWM->GetReturnValuePin(), BindWM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelWM->GetDelegateOutPin(), BindWM->GetDelegatePin());
        DGRBP::Exec(SetB, BindWM);
    }

    // Body: TryInjectBarMenuPanel -> sync ESC stats overlay, then Cast<UI_Bar_OrderMenu>(GetCurrentWindow) -> AddChildToCanvas(W_DGR_BarMenuPanel)
    {
        UK2Node_CallFunction* CallEsc = DGRBP::AddSelfCall(EG, TEXT("TryInjectOrRefreshEscapeStats"), 220, 1950);
        DGRBP::Exec(EvTryInject, CallEsc);

        UK2Node_CallFunction* GetWM = DGRBP::AddCall(EG, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 240, 2060);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 480, 2060);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrWM = DGRBP::AddBranch(EG, 680, 1950);
        DGRBP::Exec(CallEsc, BrWM);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWM->GetConditionPin());

        UK2Node_CallFunction* GetWin = DGRBP::AddCall(EG, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"), 920, 2060);
        DGRBP::Connect(GetWM->GetReturnValuePin(), GetWin->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastOrder = DGRBP::AddCast(EG, OrderMenuClass, 1200, 1950);
        DGRBP::Connect(GetWin->GetReturnValuePin(), CastOrder->GetCastSourcePin());
        DGRBP::Exec(BrWM, CastOrder, UEdGraphSchema_K2::PN_Then);

        // MENU_SpaceRigTemplate -> GetParent() -> Cast<UCanvasPanel>
        UK2Node_VariableGet* GetTmpl = DGRBP::AddVarGet(EG, TEXT("MENU_SpaceRigTemplate"), 1460, 2080, OrderMenuClass);
        DGRBP::Connect(CastOrder->GetCastResultPin(), GetTmpl->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* GetPar = DGRBP::AddCall(EG, UWidget::StaticClass(), TEXT("GetParent"), 1740, 2080);
        DGRBP::Connect(GetTmpl->FindPin(TEXT("MENU_SpaceRigTemplate")), GetPar->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastCanvas = DGRBP::AddCast(EG, UCanvasPanel::StaticClass(), 2020, 1950);
        DGRBP::Connect(GetPar->GetReturnValuePin(), CastCanvas->GetCastSourcePin());
        DGRBP::Exec(CastOrder, CastCanvas);

        // Check if InjectedBarMenuPanel already attached to this CanvasPanel
        UK2Node_VariableGet* GetOldP = DGRBP::AddVarGet(EG, TEXT("InjectedBarMenuPanel"), 2260, 2120);
        UK2Node_CallFunction* ValOldP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2480, 2120);
        DGRBP::Connect(GetOldP->FindPin(TEXT("InjectedBarMenuPanel")), ValOldP->FindPin(TEXT("Object")));

        UK2Node_CallFunction* OldPar = DGRBP::AddCall(EG, UWidget::StaticClass(), TEXT("GetParent"), 2480, 2220);
        DGRBP::Connect(GetOldP->FindPin(TEXT("InjectedBarMenuPanel")), OldPar->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPar = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 2700, 2180);
        DGRBP::Connect(OldPar->GetReturnValuePin(), EqPar->FindPin(TEXT("A")));
        DGRBP::Connect(CastCanvas->GetCastResultPin(), EqPar->FindPin(TEXT("B")));

        UK2Node_CallFunction* AlreadyIn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2900, 2140);
        DGRBP::Connect(ValOldP->GetReturnValuePin(), AlreadyIn->FindPin(TEXT("A")));
        DGRBP::Connect(EqPar->GetReturnValuePin(), AlreadyIn->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrAlready = DGRBP::AddBranch(EG, 3100, 1950);
        DGRBP::Exec(CastCanvas, BrAlready);
        DGRBP::Connect(AlreadyIn->GetReturnValuePin(), BrAlready->GetConditionPin());

        // Not attached yet -> Create W_DGR_BarMenuPanel -> AddChildToCanvas -> SetSlot -> OwningBridge = this
        UK2Node_CallFunction* GetPC0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 3340, 2120);
        GetPC0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CreateP = DGRBP::AddCall(EG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 3560, 1950);
        CreateP->FindPin(TEXT("WidgetType"))->DefaultObject = PanelClass;
        DGRBP::Connect(GetPC0->GetReturnValuePin(), CreateP->FindPin(TEXT("OwningPlayer")));
        DGRBP::Exec(BrAlready, CreateP, UEdGraphSchema_K2::PN_Else);

        UK2Node_DynamicCast* CastP = DGRBP::AddCast(EG, PanelClass, 3860, 1950);
        DGRBP::Connect(CreateP->GetReturnValuePin(), CastP->GetCastSourcePin());
        DGRBP::Exec(CreateP, CastP);

        UK2Node_VariableSet* SetP = DGRBP::AddVarSet(EG, TEXT("InjectedBarMenuPanel"), 4140, 1950);
        DGRBP::Connect(CastP->GetCastResultPin(), SetP->FindPin(TEXT("InjectedBarMenuPanel")));
        DGRBP::Exec(CastP, SetP);

        UK2Node_VariableSet* SetOwnBr = DGRBP::AddVarSet(EG, TEXT("OwningBridge"), 4420, 1950, PanelClass);
        DGRBP::Connect(CastP->GetCastResultPin(), SetOwnBr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SelfRef = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), 0, 0); // unused
        EG->RemoveNode(SelfRef);
        // Set OwningBridge = Self via Self node
        UK2Node_Self* SelfNode = DGRBP::SpawnNode<UK2Node_Self>(EG, 4240, 2100);
        SelfNode->AllocateDefaultPins();
        DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), SetOwnBr->FindPin(TEXT("OwningBridge")));
        DGRBP::Exec(SetP, SetOwnBr);

        UK2Node_CallFunction* AddChild = DGRBP::AddCall(EG, UCanvasPanel::StaticClass(), TEXT("AddChildToCanvas"), 4720, 1950);
        DGRBP::Connect(CastCanvas->GetCastResultPin(), AddChild->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastP->GetCastResultPin(), AddChild->FindPin(TEXT("Content")));
        DGRBP::Exec(SetOwnBr, AddChild);

        UK2Node_CallFunction* SetAuto = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetAutoSize"), 5020, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetAuto->FindPin(UEdGraphSchema_K2::PN_Self));
        SetAuto->FindPin(TEXT("InbAutoSize"))->DefaultValue = TEXT("true");
        DGRBP::Exec(AddChild, SetAuto);

        UK2Node_CallFunction* SetAnch = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetAnchors"), 5160, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetAnch->FindPin(UEdGraphSchema_K2::PN_Self));
        SetAnch->FindPin(TEXT("InAnchors"))->DefaultValue = TEXT("(Minimum=(X=0.5,Y=1.0),Maximum=(X=0.5,Y=1.0))");
        DGRBP::Exec(SetAuto, SetAnch);

        UK2Node_CallFunction* SetAlign = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetAlignment"), 5380, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetAlign->FindPin(UEdGraphSchema_K2::PN_Self));
        SetAlign->FindPin(TEXT("InAlignment"))->DefaultValue = TEXT("(X=0.5,Y=1.0)");
        DGRBP::Exec(SetAnch, SetAlign);

        UK2Node_CallFunction* SetPos = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"), 5600, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetPos->FindPin(UEdGraphSchema_K2::PN_Self));
        SetPos->FindPin(TEXT("InPosition"))->DefaultValue = TEXT("(X=0.0,Y=-22.0)");
        DGRBP::Exec(SetAlign, SetPos);

        UK2Node_CallFunction* SetZOrd = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetZOrder"), 5760, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetZOrd->FindPin(UEdGraphSchema_K2::PN_Self));
        SetZOrd->FindPin(TEXT("InZOrder"))->DefaultValue = TEXT("100");
        DGRBP::Exec(SetPos, SetZOrd);

        UK2Node_VariableGet* GetIC = DGRBP::AddVarGet(EG, TEXT("BarMenuInjectionCount"), 5960, 2100);
        UK2Node_CallFunction* IncIC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6140, 2100);
        DGRBP::Connect(GetIC->FindPin(TEXT("BarMenuInjectionCount")), IncIC->FindPin(TEXT("A")));
        IncIC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIC = DGRBP::AddVarSet(EG, TEXT("BarMenuInjectionCount"), 6040, 1950);
        DGRBP::Connect(IncIC->GetReturnValuePin(), SetIC->FindPin(TEXT("BarMenuInjectionCount")));
        DGRBP::Exec(SetZOrd, SetIC);

        // Call Client_RefreshBarMenuPanel on fresh injection only (avoid clearing active notices on 0.25s poll ticks)
        UK2Node_CallFunction* CallRefFn = DGRBP::AddSelfCall(EG, TEXT("Client_RefreshBarMenuPanel"), 6200, 1950);
        DGRBP::Exec(SetIC, CallRefFn);
    }

    // Body: Client_RefreshBarMenuPanel() -> clear bEntryPaymentPending if bHasPaidEntry, then if IsValid(InjectedBarMenuPanel) -> RefreshFromGameState(...)
    {
        UK2Node_VariableGet* GetPaidRef = DGRBP::AddVarGet(EG, TEXT("bHasPaidEntry"), 180, 2940);
        UK2Node_IfThenElse* BrClearPend = DGRBP::AddBranch(EG, 280, 2820);
        DGRBP::Exec(EvClientRefresh, BrClearPend);
        DGRBP::Connect(GetPaidRef->FindPin(TEXT("bHasPaidEntry")), BrClearPend->GetConditionPin());
        UK2Node_VariableSet* SetPendCleared = DGRBP::AddVarSet(EG, TEXT("bEntryPaymentPending"), 480, 2700);
        SetPendCleared->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetCostCleared = DGRBP::AddVarSet(EG, TEXT("LastPendingEntryCost"), 620, 2700);
        SetCostCleared->FindPin(TEXT("LastPendingEntryCost"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrClearPend, SetPendCleared, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetPendCleared, SetCostCleared);

        UK2Node_VariableGet* GetCurP = DGRBP::AddVarGet(EG, TEXT("InjectedBarMenuPanel"), 480, 2940);
        UK2Node_CallFunction* ValP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 680, 2940);
        DGRBP::Connect(GetCurP->FindPin(TEXT("InjectedBarMenuPanel")), ValP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(EG, 760, 2820);
        DGRBP::Exec(SetCostCleared, BrP);
        DGRBP::Exec(BrClearPend, BrP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValP->GetReturnValuePin(), BrP->GetConditionPin());

        UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 920, 2820);
        FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(BrP, FindGM, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 1200, 2820);
        DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(FindGM, CastGM);

        UK2Node_VariableGet* GRun = DGRBP::AddVarGet(EG, TEXT("bRunInProgress"), 1420, 2960, GMClass);
        UK2Node_VariableGet* GInt = DGRBP::AddVarGet(EG, TEXT("bInIntermission"), 1420, 3040, GMClass);
        UK2Node_VariableGet* GHard = DGRBP::AddVarGet(EG, TEXT("bHardMode"), 1420, 3120, GMClass);
        UK2Node_VariableGet* GLvl = DGRBP::AddVarGet(EG, TEXT("CurrentLevel"), 1420, 3200, GMClass);
        UK2Node_VariableGet* GRnd = DGRBP::AddVarGet(EG, TEXT("CurrentRound"), 1420, 3280, GMClass);
        UK2Node_VariableGet* GWonLvl = DGRBP::AddVarGet(EG, TEXT("LastWonLevel"), 1420, 3360, GMClass);
        UK2Node_VariableGet* GMyPart = DGRBP::AddVarGet(EG, TEXT("bParticipatedInWonRound"), 1420, 3440);
        UK2Node_VariableGet* GMyCoins = DGRBP::AddVarGet(EG, TEXT("HellCoins"), 1420, 3520);
        UK2Node_VariableGet* GMyXP = DGRBP::AddVarGet(EG, TEXT("RepLiverXP"), 1420, 3600);
        UK2Node_VariableGet* GMyLP = DGRBP::AddVarGet(EG, TEXT("RepCurrentLP"), 1420, 3680);
        UK2Node_VariableGet* GMyAlcPen = DGRBP::AddVarGet(EG, TEXT("RepAlcPenalty"), 1420, 3760);
        DGRBP::Connect(CastGM->GetCastResultPin(), GRun->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastGM->GetCastResultPin(), GInt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastGM->GetCastResultPin(), GHard->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastGM->GetCastResultPin(), GLvl->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastGM->GetCastResultPin(), GRnd->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastGM->GetCastResultPin(), GWonLvl->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CallRef = DGRBP::AddCall(EG, PanelClass, TEXT("RefreshFromGameState"), 1760, 2820);
        DGRBP::Connect(GetCurP->FindPin(TEXT("InjectedBarMenuPanel")), CallRef->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GRun->FindPin(TEXT("bRunInProgress")), CallRef->FindPin(TEXT("bRunInProgress")));
        DGRBP::Connect(GInt->FindPin(TEXT("bInIntermission")), CallRef->FindPin(TEXT("bInIntermission")));
        DGRBP::Connect(GHard->FindPin(TEXT("bHardMode")), CallRef->FindPin(TEXT("bHardMode")));
        DGRBP::Connect(GLvl->FindPin(TEXT("CurrentLevel")), CallRef->FindPin(TEXT("Level")));
        DGRBP::Connect(GRnd->FindPin(TEXT("CurrentRound")), CallRef->FindPin(TEXT("Round")));
        DGRBP::Connect(GWonLvl->FindPin(TEXT("LastWonLevel")), CallRef->FindPin(TEXT("LastWonLevel")));
        DGRBP::Connect(GMyPart->FindPin(TEXT("bParticipatedInWonRound")), CallRef->FindPin(TEXT("bCanCashOut")));
        DGRBP::Connect(GMyCoins->FindPin(TEXT("HellCoins")), CallRef->FindPin(TEXT("HellCoins")));
        DGRBP::Connect(GMyXP->FindPin(TEXT("RepLiverXP")), CallRef->FindPin(TEXT("LiverXP")));
        DGRBP::Connect(GMyLP->FindPin(TEXT("RepCurrentLP")), CallRef->FindPin(TEXT("CurrentLP")));
        DGRBP::Connect(GMyAlcPen->FindPin(TEXT("RepAlcPenalty")), CallRef->FindPin(TEXT("AlcPenalty")));
        UK2Node_VariableGet* Souls = DGRBP::AddVarGet(EG, TEXT("RepSoulsCount"), 1500, 3840);
        DGRBP::Connect(Souls->FindPin(TEXT("RepSoulsCount")), CallRef->FindPin(TEXT("CurrentSouls")));
        UK2Node_VariableGet* PendSouls = DGRBP::AddVarGet(EG, TEXT("RepPendingSoulsCount"), 1500, 3920);
        DGRBP::Connect(PendSouls->FindPin(TEXT("RepPendingSoulsCount")), CallRef->FindPin(TEXT("PendingSouls")));
        DGRBP::Exec(CastGM, CallRef);
    }

    // Body: Server_RequestStartOrContinueGame(bRequestedHardMode)
    {
        UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 320, 950);
        FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(EvReqStart, FindGM);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 600, 950);
        DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(FindGM, CastGM);

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 840, 1080);
        UK2Node_CallFunction* CallStart = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleStartOrContinueRequest"), 920, 950);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallStart->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallStart->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(ReqHardPin, CallStart->FindPin(TEXT("bRequestedHardMode")));
        DGRBP::Exec(CastGM, CallStart);
    }

    // Body: Server_RequestCashOut()
    {
        UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 320, 1300);
        FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        DGRBP::Exec(EvReqCash, FindGM);

        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 600, 1300);
        DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        DGRBP::Exec(FindGM, CastGM);

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 840, 1420);
        UK2Node_CallFunction* CallCash = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleCashOutRequest"), 920, 1300);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallCash->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallCash->FindPin(TEXT("RequesterPS")));
        DGRBP::Exec(CastGM, CallCash);
    }

    // Body: Client_ShowBarMenuNotice(Notice)
    {
        UK2Node_VariableGet* GetP = DGRBP::AddVarGet(EG, TEXT("InjectedBarMenuPanel"), 280, 1700);
        UK2Node_CallFunction* ValP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 480, 1700);
        DGRBP::Connect(GetP->FindPin(TEXT("InjectedBarMenuPanel")), ValP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(EG, 680, 1600);
        DGRBP::Exec(EvClientNotice, BrP);
        DGRBP::Connect(ValP->GetReturnValuePin(), BrP->GetConditionPin());

        UK2Node_CallFunction* CallShow = DGRBP::AddCall(EG, PanelClass, TEXT("ShowNotice"), 940, 1600);
        DGRBP::Connect(GetP->FindPin(TEXT("InjectedBarMenuPanel")), CallShow->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NoticePin, CallShow->FindPin(TEXT("InNotice")));
        DGRBP::Exec(BrP, CallShow, UEdGraphSchema_K2::PN_Then);
    }

    // Wire OnRep_HellCoins, OnRep_bParticipatedInWonRound, OnRep_RepLiverXP & OnRep_RepAlcPenalty -> Client_RefreshBarMenuPanel (eliminates RPC-before-property-replication race on remote clients)
    for (const TCHAR* RepFn : { TEXT("OnRep_HellCoins"), TEXT("OnRep_bParticipatedInWonRound"), TEXT("OnRep_RepLiverXP"), TEXT("OnRep_RepAlcPenalty"), TEXT("OnRep_RepSoulsCount") }) {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BridgeBP, RepFn, RepEntry, OutErr);
        if (!RepG) return false;
        UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(RepG, TEXT("Client_RefreshBarMenuPanel"), 280, 0);
        DGRBP::Exec(RepEntry, CallRef);
    }
    {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BridgeBP, TEXT("OnRep_bHasPaidEntry"), RepEntry, OutErr);
        if (!RepG) return false;
        UK2Node_VariableSet* SetPendF = DGRBP::AddVarSet(RepG, TEXT("bEntryPaymentPending"), 260, 0);
        SetPendF->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetCost0 = DGRBP::AddVarSet(RepG, TEXT("LastPendingEntryCost"), 460, 0);
        SetCost0->FindPin(TEXT("LastPendingEntryCost"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(RepG, TEXT("Client_RefreshBarMenuPanel"), 700, 0);
        DGRBP::Exec(RepEntry, SetPendF);
        DGRBP::Exec(SetPendF, SetCost0);
        DGRBP::Exec(SetCost0, CallRef);
    }


    // 5. Combat RPCs (Server_StopCoinFlip)
    {
    if (!EG) {
        OutErr = TEXT("BP_DGR_PlayerBridge EventGraph missing");
        return false;
    }

    // Server Reliable RPC: Server_StopCoinFlip(ClientStopPhase)
    UK2Node_CustomEvent* EvStopCoin = DGRBP::AddCustomEvent(
        EG, TEXT("Server_StopCoinFlip"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 3200);
    UEdGraphPin* PhasePin = DGRBP::AddCustomEventParam(
        EvStopCoin, TEXT("ClientStopPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);

    UK2Node_CallFunction* FindGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 320, 3200);
    FindGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
    DGRBP::Exec(EvStopCoin, FindGM);

    UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 600, 3200);
    DGRBP::Connect(FindGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
    DGRBP::Exec(FindGM, CastGM);

    UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 840, 3340);
    UK2Node_CallFunction* CallHandle = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleStopCoinFlip"), 920, 3200);
    DGRBP::Connect(CastGM->GetCastResultPin(), CallHandle->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallHandle->FindPin(TEXT("RequesterPS")));
    DGRBP::Connect(PhasePin, CallHandle->FindPin(TEXT("ClientStopPhase")));
    DGRBP::Exec(CastGM, CallHandle);
    UK2Node_CallFunction* LogStopErr = DGRBP::AddPrint(EG, TEXT("[DGR ERROR] Server_StopCoinFlip: BP_DGR_GameManager not found"), 920, 3360, false);
    DGRBP::Exec(CastGM, LogStopErr, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 6. PassedOut / IronWill / Surrender / StopGame RPCs
    {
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

        UK2Node_CallFunction* LogRpcErr = DGRBP::AddPrint(
            EG, FString::Printf(TEXT("[DGR ERROR] %s: BP_DGR_GameManager not found"), RpcName), 900, BaseY + 180, false);
        DGRBP::Exec(EvRpc, GetGM);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, CallGM);
        DGRBP::Exec(CastGM, LogRpcErr, UEdGraphSchema_K2::PN_CastFailed);
    };

    AddBridgeRpc(TEXT("Server_ActivateIronWill"), TEXT("Server_HandleActivateIronWill"), 2200);
    AddBridgeRpc(TEXT("Server_Surrender"), TEXT("Server_HandleSurrender"), 2600);
    AddBridgeRpc(TEXT("Server_StopGame"), TEXT("Server_HandleStopGame"), 3000);
    {
        const int32 BaseY = 3600;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_ConfirmEntryPaid"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleConfirmEntryPaid"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        UK2Node_CallFunction* CancelNoGM = DGRBP::AddSelfCall(EG, TEXT("Client_CancelEntryPayment"), 900, BaseY + 220);
        CancelNoGM->FindPin(TEXT("Reason"))->DefaultValue = TEXT("Менеджер игры недоступен — оплата входа возвращена");
        DGRBP::Exec(EvRpc, GetGM);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, CallGM);
        DGRBP::Exec(CastGM, CancelNoGM, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 7. Combat Reliable Server RPCs (PLAN.md Stage 2 §4)
    AddBridgeRpc(TEXT("Server_PlayBoard"), TEXT("Server_HandlePlayBoard"), 4000);
    AddBridgeRpc(TEXT("Server_ProceedToSelectGlass"), TEXT("Server_HandleProceedToSelectGlass"), 4400);
    AddBridgeRpc(TEXT("Server_RerollBoard"), TEXT("Server_HandleRerollBoard"), 4800);
    AddBridgeRpc(TEXT("Server_StandUp"), TEXT("Server_HandleStandUp"), 5200);
    AddBridgeRpc(TEXT("Server_AcceptSuggestedRule"), TEXT("Server_HandleAcceptSuggestedRule"), 5600);
    AddBridgeRpc(TEXT("Server_RerollSuggestedRule"), TEXT("Server_HandleRerollSuggestedRule"), 6000);
    // Bug #5: Draw offer choice RPCs
    AddBridgeRpc(TEXT("Server_DrawRestartRound"), TEXT("Server_HandleDrawRestartRound"), 6080);
    AddBridgeRpc(TEXT("Server_DrawContinueLater"), TEXT("Server_HandleDrawContinueLater"), 6140);

    // Server_SetChoiceHandState(ChoiceGestureId: FName) — replicates v0.24 choice hand hover/click/idle pose
    {
        const int32 BaseY = 6200;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_SetChoiceHandState"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PGest = DGRBP::AddCustomEventParam(EvRpc, TEXT("ChoiceGestureId"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleSetChoiceHandState"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PGest, CallGM->FindPin(TEXT("ChoiceGestureId")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
        UK2Node_CallFunction* LogErr = DGRBP::AddPrint(EG, TEXT("[DGR ERROR] Server_SetChoiceHandState: BP_DGR_GameManager not found"), 900, BaseY + 160, false);
        DGRBP::Exec(CastGM, LogErr, UEdGraphSchema_K2::PN_CastFailed);
    }

    // Server_UseTrickCard(HandIndex, TargetGlassIdx)
    {
        const int32 BaseY = 6400;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_UseTrickCard"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PHand = DGRBP::AddCustomEventParam(EvRpc, TEXT("HandIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UEdGraphPin* PGlass = DGRBP::AddCustomEventParam(EvRpc, TEXT("TargetGlassIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleUseTrickCard"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PHand, CallGM->FindPin(TEXT("HandIndex")));
        DGRBP::Connect(PGlass, CallGM->FindPin(TEXT("TargetGlassIdx")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
        UK2Node_CallFunction* LogUseErr = DGRBP::AddPrint(EG, TEXT("[DGR ERROR] Server_UseTrickCard: BP_DGR_GameManager not found"), 900, BaseY + 180, false);
        DGRBP::Exec(CastGM, LogUseErr, UEdGraphSchema_K2::PN_CastFailed);
    }

    // Server_DiscardCards(DiscardIndices: TArray<int32>) (snap12 Item 4)
    {
        const int32 BaseY = 6600;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_DiscardCards"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PIndices = DGRBP::AddCustomEventParam(
            EvRpc, TEXT("DiscardIndices"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleDiscardCards"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PIndices, CallGM->FindPin(TEXT("DiscardIndices")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
        UK2Node_CallFunction* LogDiscErr = DGRBP::AddPrint(EG, TEXT("[DGR ERROR] Server_DiscardCards: BP_DGR_GameManager not found"), 900, BaseY + 180, false);
        DGRBP::Exec(CastGM, LogDiscErr, UEdGraphSchema_K2::PN_CastFailed);
    }

    // Server_SelectGlass(GlassIdx0, GlassIdx1)
    {
        const int32 BaseY = 6800;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_SelectGlass"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PG0 = DGRBP::AddCustomEventParam(EvRpc, TEXT("GlassIdx0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UEdGraphPin* PG1 = DGRBP::AddCustomEventParam(EvRpc, TEXT("GlassIdx1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleSelectGlass"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PG0, CallGM->FindPin(TEXT("GlassIdx0")));
        DGRBP::Connect(PG1, CallGM->FindPin(TEXT("GlassIdx1")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
        UK2Node_CallFunction* LogSelErr = DGRBP::AddPrint(EG, TEXT("[DGR ERROR] Server_SelectGlass: BP_DGR_GameManager not found"), 900, BaseY + 180, false);
        DGRBP::Exec(CastGM, LogSelErr, UEdGraphSchema_K2::PN_CastFailed);
    }

    // Server_SetHoveredGlass(HoveredIdx, Selected0Idx)
    {
        const int32 BaseY = 7020;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_SetHoveredGlass"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PH = DGRBP::AddCustomEventParam(EvRpc, TEXT("HoveredIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UEdGraphPin* PS = DGRBP::AddCustomEventParam(EvRpc, TEXT("Selected0Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleSetHoveredGlass"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PH, CallGM->FindPin(TEXT("HoveredIdx")));
        DGRBP::Connect(PS, CallGM->FindPin(TEXT("Selected0Idx")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
    }

    // Server_ReplaceSoulSlot(SpotIndex, ReplaceSlotIndex, ExpectedSoulRow) -> GM->Server_HandleReplaceSoulSlot(...)
    {
        const int32 BaseY = 7160;
        UK2Node_CustomEvent* EvRpc = DGRBP::AddCustomEvent(
            EG, TEXT("Server_ReplaceSoulSlot"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, BaseY);
        UEdGraphPin* PSpot = DGRBP::AddCustomEventParam(EvRpc, TEXT("SpotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UEdGraphPin* PSlot = DGRBP::AddCustomEventParam(EvRpc, TEXT("ReplaceSlotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        UEdGraphPin* PRow  = DGRBP::AddCustomEventParam(EvRpc, TEXT("ExpectedSoulRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, BaseY);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 580, BaseY);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(EG, TEXT("OwnerPlayerState"), 600, BaseY + 140);
        UK2Node_CallFunction* CallGM = DGRBP::AddCall(EG, GMClass, TEXT("Server_HandleReplaceSoulSlot"), 900, BaseY);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), CallGM->FindPin(TEXT("RequesterPS")));
        DGRBP::Connect(PSpot, CallGM->FindPin(TEXT("SpotIndex")));
        DGRBP::Connect(PSlot, CallGM->FindPin(TEXT("ReplaceSlotIndex")));
        DGRBP::Connect(PRow,  CallGM->FindPin(TEXT("ExpectedSoulRow")));
        DGRBP::Exec(EvRpc, GetGM); DGRBP::Exec(GetGM, CastGM); DGRBP::Exec(CastGM, CallGM);
    }

    // Client_OpenSoulReplaceModal: lazily creates W_DGR_SoulReplaceHUD on local client and opens slot selector
    {
        UK2Node_CustomEvent* EvSR = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
                if (CE->CustomFunctionName == TEXT("Client_OpenSoulReplaceModal")) { EvSR = CE; break; }
            }
        }
        if (EvSR) {
            const int32 SY = 9600;
            UK2Node_CallFunction* GetOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 180, SY + 140);
            UK2Node_DynamicCast* CastPC = DGRBP::AddCast(EG, APlayerController::StaticClass(), 360, SY);
            DGRBP::Connect(GetOwn->GetReturnValuePin(), CastPC->GetCastSourcePin());
            DGRBP::Exec(EvSR, CastPC);

            UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("IsLocalController"), 620, SY + 140);
            DGRBP::Connect(CastPC->GetCastResultPin(), IsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(EG, 800, SY);
            DGRBP::Exec(CastPC, BrLoc);
            DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

            UK2Node_VariableGet* GetW = DGRBP::AddVarGet(EG, TEXT("SoulReplaceHUDWidget"), 980, SY + 140);
            UK2Node_CallFunction* ValW = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1180, SY + 140);
            DGRBP::Connect(GetW->FindPin(TEXT("SoulReplaceHUDWidget")), ValW->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrW = DGRBP::AddBranch(EG, 1360, SY);
            DGRBP::Exec(BrLoc, BrW, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValW->GetReturnValuePin(), BrW->GetConditionPin());

            UK2Node_CallFunction* CrW = DGRBP::AddCall(EG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 1600, SY - 120);
            CrW->FindPin(TEXT("WidgetType"))->DefaultObject = SoulRepClass;
            DGRBP::Connect(CastPC->GetCastResultPin(), CrW->FindPin(TEXT("OwningPlayer")));
            UK2Node_DynamicCast* CastW = DGRBP::AddCast(EG, SoulRepClass, 1900, SY - 120);
            DGRBP::Connect(CrW->GetReturnValuePin(), CastW->GetCastSourcePin());
            UK2Node_VariableSet* SetW = DGRBP::AddVarSet(EG, TEXT("SoulReplaceHUDWidget"), 2160, SY - 120);
            DGRBP::Connect(CastW->GetCastResultPin(), SetW->FindPin(TEXT("SoulReplaceHUDWidget")));
            UK2Node_Self* SelfSR = DGRBP::SpawnNode<UK2Node_Self>(EG, 2360, SY - 220);
            SelfSR->AllocateDefaultPins();
            UK2Node_VariableSet* SetBrW = DGRBP::AddVarSet(EG, TEXT("OwningBridge"), 2420, SY - 120, SoulRepClass);
            DGRBP::Connect(CastW->GetCastResultPin(), SetBrW->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(SelfSR->FindPin(UEdGraphSchema_K2::PN_Self), SetBrW->FindPin(TEXT("OwningBridge")));
            UK2Node_CallFunction* AddVP = DGRBP::AddCall(EG, UUserWidget::StaticClass(), TEXT("AddToViewport"), 2700, SY - 120);
            DGRBP::Connect(CastW->GetCastResultPin(), AddVP->FindPin(UEdGraphSchema_K2::PN_Self));
            AddVP->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("60");
            DGRBP::Exec(BrW, CrW, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CrW, CastW); DGRBP::Exec(CastW, SetW); DGRBP::Exec(SetW, SetBrW); DGRBP::Exec(SetBrW, AddVP);

            UK2Node_VariableGet* GetW2 = DGRBP::AddVarGet(EG, TEXT("SoulReplaceHUDWidget"), 2900, SY + 140);
            UK2Node_CallFunction* OpenM = DGRBP::AddCall(EG, SoulRepClass, TEXT("OpenReplaceModal"), 3060, SY);
            DGRBP::Connect(GetW2->FindPin(TEXT("SoulReplaceHUDWidget")), OpenM->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(EvSR->FindPin(TEXT("SpotIndex")), OpenM->FindPin(TEXT("SpotIndex")));
            DGRBP::Connect(EvSR->FindPin(TEXT("IncomingSoulRow")), OpenM->FindPin(TEXT("IncomingSoulRow")));
            DGRBP::Connect(EvSR->FindPin(TEXT("IncomingPrice")), OpenM->FindPin(TEXT("IncomingPrice")));
            DGRBP::Connect(EvSR->FindPin(TEXT("PlayerCoins")), OpenM->FindPin(TEXT("PlayerCoins")));
            DGRBP::Connect(EvSR->FindPin(TEXT("bNeedsReplace")), OpenM->FindPin(TEXT("bNeedsReplace")));
            DGRBP::Connect(EvSR->FindPin(TEXT("CurrentSoulRows")), OpenM->FindPin(TEXT("CurrentRows")));
            UK2Node_CallFunction* RaiseHands = DGRBP::AddSelfCall(EG, TEXT("Server_SetSoulInspectHandState"), 3340, SY);
            RaiseHands->FindPin(TEXT("GestureId"))->DefaultValue = TEXT("ChoiceIdle_Both");
            DGRBP::Exec(BrW, OpenM, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(AddVP, OpenM);
            DGRBP::Exec(OpenM, RaiseHands);
        }
    }

    // Client_CloseSoulReplaceModal: closes W_DGR_SoulReplaceHUD on local client if open
    {
        UK2Node_CustomEvent* EvSRC = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
                if (CE->CustomFunctionName == TEXT("Client_CloseSoulReplaceModal")) { EvSRC = CE; break; }
            }
        }
        if (EvSRC) {
            const int32 SY = 9950;
            UK2Node_VariableGet* GetW = DGRBP::AddVarGet(EG, TEXT("SoulReplaceHUDWidget"), 240, SY + 120);
            UK2Node_CallFunction* ValW = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 460, SY + 120);
            DGRBP::Connect(GetW->FindPin(TEXT("SoulReplaceHUDWidget")), ValW->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrW = DGRBP::AddBranch(EG, 660, SY);
            DGRBP::Exec(EvSRC, BrW);
            DGRBP::Connect(ValW->GetReturnValuePin(), BrW->GetConditionPin());
            UK2Node_CallFunction* CloseM = DGRBP::AddCall(EG, SoulRepClass, TEXT("CloseReplaceModal"), 920, SY);
            DGRBP::Connect(GetW->FindPin(TEXT("SoulReplaceHUDWidget")), CloseM->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* StopHands = DGRBP::AddSelfCall(EG, TEXT("Server_SetSoulInspectHandState"), 1180, SY);
            StopHands->FindPin(TEXT("GestureId"))->DefaultValue = TEXT("None");
            DGRBP::Exec(BrW, CloseM, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CloseM, StopHands);
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);

    // 8. Sandbox UFSDSaveGame Client Economy RPCs (Client_GrantCreditsPayout, Client_RequestEntryPayment, Client_CancelEntryPayment)
    {
        UK2Node_CustomEvent* EvGrant = nullptr;
        UK2Node_CustomEvent* EvReqPay = nullptr;
        UK2Node_CustomEvent* EvCancelPay = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
                if (CE->CustomFunctionName == TEXT("Client_GrantCreditsPayout")) EvGrant = CE;
                else if (CE->CustomFunctionName == TEXT("Client_RequestEntryPayment")) EvReqPay = CE;
                else if (CE->CustomFunctionName == TEXT("Client_CancelEntryPayment")) EvCancelPay = CE;
            }
        }
        if (EvGrant) {
            UEdGraphPin* PayPin = EvGrant->FindPin(TEXT("CreditsPayout"));
            UK2Node_CallFunction* GetGI = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetGameInstance"), 280, 7200);
            UK2Node_DynamicCast* CastGI = DGRBP::AddCast(EG, UFSDGameInstance::StaticClass(), 560, 7200);
            DGRBP::Connect(GetGI->GetReturnValuePin(), CastGI->GetCastSourcePin());
            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, TEXT("SaveGame"), 800, 7320, UFSDGameInstance::StaticClass());
            DGRBP::Connect(CastGI->GetCastResultPin(), GetSG->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValSG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1000, 7320);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), ValSG->FindPin(TEXT("Object")));
            UK2Node_CallFunction* PayGt0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1000, 7400);
            DGRBP::Connect(PayPin, PayGt0->FindPin(TEXT("A")));
            PayGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* CanPay = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1180, 7340);
            DGRBP::Connect(ValSG->GetReturnValuePin(), CanPay->FindPin(TEXT("A")));
            DGRBP::Connect(PayGt0->GetReturnValuePin(), CanPay->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(EG, 1340, 7200);
            DGRBP::Connect(CanPay->GetReturnValuePin(), BrSG->GetConditionPin());

            UK2Node_CallFunction* AddCr = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("AddCredits"), 1600, 7200);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), AddCr->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(PayPin, AddCr->FindPin(TEXT("amount")));
            UK2Node_CallFunction* SaveD = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"), 1860, 7200);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), SaveD->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* RefUI = DGRBP::AddSelfCall(EG, TEXT("Client_RefreshBarMenuPanel"), 2120, 7200);

            UK2Node_CallFunction* LogGrantErr = DGRBP::AddPrint(
                EG, TEXT("[DGR ERROR] Client_GrantCreditsPayout failed: invalid FSDGameInstance/SaveGame or CreditsPayout<=0"), 1600, 7420, false);
            UK2Node_CallFunction* NoticeGrantErr = DGRBP::AddSelfCall(EG, TEXT("Client_ShowBarMenuNotice"), 1900, 7420);
            NoticeGrantErr->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Ошибка начисления кредитов");

            DGRBP::Exec(EvGrant, CastGI);
            DGRBP::Exec(CastGI, LogGrantErr, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(CastGI, BrSG);
            DGRBP::Exec(BrSG, AddCr, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(BrSG, LogGrantErr, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(LogGrantErr, NoticeGrantErr);
            DGRBP::Exec(AddCr, SaveD);
            DGRBP::Exec(SaveD, RefUI);
        }
        if (EvReqPay) {
            UK2Node_VariableGet* GetPaid = DGRBP::AddVarGet(EG, TEXT("bHasPaidEntry"), 180, 7740);
            UK2Node_CallFunction* NotPaid = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 360, 7740);
            DGRBP::Connect(GetPaid->FindPin(TEXT("bHasPaidEntry")), NotPaid->FindPin(TEXT("A")));
            UK2Node_VariableGet* GetPend = DGRBP::AddVarGet(EG, TEXT("bEntryPaymentPending"), 180, 7820);
            UK2Node_CallFunction* NotPend = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 360, 7820);
            DGRBP::Connect(GetPend->FindPin(TEXT("bEntryPaymentPending")), NotPend->FindPin(TEXT("A")));
            UK2Node_CallFunction* CanReq = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 7760);
            DGRBP::Connect(NotPaid->GetReturnValuePin(), CanReq->FindPin(TEXT("A")));
            DGRBP::Connect(NotPend->GetReturnValuePin(), CanReq->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrGuard = DGRBP::AddBranch(EG, 280, 7600);
            DGRBP::Connect(CanReq->GetReturnValuePin(), BrGuard->GetConditionPin());

            UK2Node_VariableSet* SetPendT = DGRBP::AddVarSet(EG, TEXT("bEntryPaymentPending"), 520, 7600);
            SetPendT->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("true");

            UK2Node_CallFunction* GetGI = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetGameInstance"), 780, 7600);
            UK2Node_DynamicCast* CastGI = DGRBP::AddCast(EG, UFSDGameInstance::StaticClass(), 1060, 7600);
            DGRBP::Connect(GetGI->GetReturnValuePin(), CastGI->GetCastSourcePin());
            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, TEXT("SaveGame"), 1300, 7720, UFSDGameInstance::StaticClass());
            DGRBP::Connect(CastGI->GetCastResultPin(), GetSG->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValSG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1500, 7720);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), ValSG->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(EG, 1700, 7600);
            DGRBP::Connect(ValSG->GetReturnValuePin(), BrSG->GetConditionPin());

            UK2Node_VariableSet* SetPendFail = DGRBP::AddVarSet(EG, TEXT("bEntryPaymentPending"), 1980, 7880);
            SetPendFail->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* SetCostFail = DGRBP::AddVarSet(EG, TEXT("LastPendingEntryCost"), 2140, 7880);
            SetCostFail->FindPin(TEXT("LastPendingEntryCost"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* LogPayErr = DGRBP::AddPrint(
                EG, TEXT("[DGR ERROR] Client_RequestEntryPayment failed: invalid FSDGameInstance or SaveGame"), 2340, 7880, false);
            UK2Node_CallFunction* NoticePayErr = DGRBP::AddSelfCall(EG, TEXT("Client_ShowBarMenuNotice"), 2640, 7880);
            NoticePayErr->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Ошибка оплаты входа (SaveGame недоступен)");

            UEdGraphPin* CostPin = EvReqPay->FindPin(TEXT("EntryCost"));
            UK2Node_CallFunction* Deduct = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("TryDeductCredits"), 1980, 7600);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), Deduct->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CostPin, Deduct->FindPin(TEXT("amount")));
            UK2Node_IfThenElse* BrDed = DGRBP::AddBranch(EG, 2280, 7600);
            DGRBP::Connect(Deduct->GetReturnValuePin(), BrDed->GetConditionPin());

            UK2Node_VariableSet* SetLastCost = DGRBP::AddVarSet(EG, TEXT("LastPendingEntryCost"), 2460, 7560);
            DGRBP::Connect(CostPin, SetLastCost->FindPin(TEXT("LastPendingEntryCost")));
            UK2Node_CallFunction* SaveD = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"), 2700, 7560);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), SaveD->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* Conf = DGRBP::AddSelfCall(EG, TEXT("Server_ConfirmEntryPaid"), 2960, 7560);

            UK2Node_VariableSet* SetPendNoCred = DGRBP::AddVarSet(EG, TEXT("bEntryPaymentPending"), 2540, 7760);
            SetPendNoCred->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* SetCostNoCred = DGRBP::AddVarSet(EG, TEXT("LastPendingEntryCost"), 2700, 7760);
            SetCostNoCred->FindPin(TEXT("LastPendingEntryCost"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* CostStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2380, 7960);
            DGRBP::Connect(CostPin, CostStr->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* MsgPre = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2580, 7960);
            MsgPre->FindPin(TEXT("A"))->DefaultValue = TEXT("Недостаточно кредитов (нужно ");
            DGRBP::Connect(CostStr->GetReturnValuePin(), MsgPre->FindPin(TEXT("B")));
            UK2Node_CallFunction* MsgFull = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2780, 7960);
            DGRBP::Connect(MsgPre->GetReturnValuePin(), MsgFull->FindPin(TEXT("A")));
            MsgFull->FindPin(TEXT("B"))->DefaultValue = TEXT(")");
            UK2Node_CallFunction* NoCred = DGRBP::AddSelfCall(EG, TEXT("Client_ShowBarMenuNotice"), 2980, 7760);
            DGRBP::Connect(MsgFull->GetReturnValuePin(), NoCred->FindPin(TEXT("Notice")));

            DGRBP::Exec(EvReqPay, BrGuard);
            DGRBP::Exec(BrGuard, SetPendT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetPendT, CastGI);
            DGRBP::Exec(CastGI, SetPendFail, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(CastGI, BrSG);
            DGRBP::Exec(BrSG, SetPendFail, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetPendFail, SetCostFail);
            DGRBP::Exec(SetCostFail, LogPayErr);
            DGRBP::Exec(LogPayErr, NoticePayErr);
            DGRBP::Exec(BrSG, Deduct, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(Deduct, BrDed);
            DGRBP::Exec(BrDed, SetLastCost, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetLastCost, SaveD);
            DGRBP::Exec(SaveD, Conf);
            DGRBP::Exec(BrDed, SetPendNoCred, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetPendNoCred, SetCostNoCred);
            DGRBP::Exec(SetCostNoCred, NoCred);
        }
        if (EvCancelPay) {
            UEdGraphPin* ReasonPin = EvCancelPay->FindPin(TEXT("Reason"));
            UK2Node_VariableSet* SetPendC = DGRBP::AddVarSet(EG, TEXT("bEntryPaymentPending"), 280, 8200);
            SetPendC->FindPin(TEXT("bEntryPaymentPending"))->DefaultValue = TEXT("false");
            UK2Node_VariableGet* GetLC = DGRBP::AddVarGet(EG, TEXT("LastPendingEntryCost"), 520, 8340);
            UK2Node_CallFunction* LCGt0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 700, 8340);
            DGRBP::Connect(GetLC->FindPin(TEXT("LastPendingEntryCost")), LCGt0->FindPin(TEXT("A")));
            LCGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrHasCost = DGRBP::AddBranch(EG, 560, 8200);
            DGRBP::Connect(LCGt0->GetReturnValuePin(), BrHasCost->GetConditionPin());

            UK2Node_CallFunction* GetGI = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetGameInstance"), 820, 8200);
            UK2Node_DynamicCast* CastGI = DGRBP::AddCast(EG, UFSDGameInstance::StaticClass(), 1080, 8200);
            DGRBP::Connect(GetGI->GetReturnValuePin(), CastGI->GetCastSourcePin());
            UK2Node_VariableGet* GetSG = DGRBP::AddVarGet(EG, TEXT("SaveGame"), 1320, 8340, UFSDGameInstance::StaticClass());
            DGRBP::Connect(CastGI->GetCastResultPin(), GetSG->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ValSG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1500, 8340);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), ValSG->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSG = DGRBP::AddBranch(EG, 1680, 8200);
            DGRBP::Connect(ValSG->GetReturnValuePin(), BrSG->GetConditionPin());

            UK2Node_CallFunction* AddCr = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("AddCredits"), 1940, 8200);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), AddCr->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetLC->FindPin(TEXT("LastPendingEntryCost")), AddCr->FindPin(TEXT("amount")));
            UK2Node_CallFunction* SaveD = DGRBP::AddCall(EG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"), 2200, 8200);
            DGRBP::Connect(GetSG->FindPin(TEXT("SaveGame")), SaveD->FindPin(UEdGraphSchema_K2::PN_Self));

            UK2Node_CallFunction* LogRefErr = DGRBP::AddPrint(
                EG, TEXT("[DGR ERROR] Client_CancelEntryPayment: failed to refund credits (invalid SaveGame)"), 1940, 8420, false);

            UK2Node_VariableSet* SetLC0 = DGRBP::AddVarSet(EG, TEXT("LastPendingEntryCost"), 2460, 8200);
            SetLC0->FindPin(TEXT("LastPendingEntryCost"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* ShowR = DGRBP::AddSelfCall(EG, TEXT("Client_ShowBarMenuNotice"), 2720, 8200);
            DGRBP::Connect(ReasonPin, ShowR->FindPin(TEXT("Notice")));

            DGRBP::Exec(EvCancelPay, SetPendC);
            DGRBP::Exec(SetPendC, BrHasCost);
            DGRBP::Exec(BrHasCost, CastGI, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CastGI, BrSG);
            DGRBP::Exec(CastGI, LogRefErr, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(BrSG, AddCr, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(AddCr, SaveD);
            DGRBP::Exec(SaveD, SetLC0);
            DGRBP::Exec(BrSG, LogRefErr, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(LogRefErr, SetLC0);
            DGRBP::Exec(SetLC0, ShowR);
            DGRBP::Exec(BrHasCost, ShowR, UEdGraphSchema_K2::PN_Else);
        }
    }

    // 7b. Implement Client_NotifyLiverLevelUp body (Bug #2: lazy-creates W_DGR_LevelUpToast at ZOrder=45)
    {
        UK2Node_CustomEvent* EvLvUp = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
                if (CE->CustomFunctionName == TEXT("Client_NotifyLiverLevelUp")) { EvLvUp = CE; break; }
            }
        }
        if (EvLvUp) {
            const int32 LY = 9000;
            UK2Node_CallFunction* GetOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 180, LY + 140);
            UK2Node_DynamicCast* CastPC = DGRBP::AddCast(EG, APlayerController::StaticClass(), 360, LY);
            DGRBP::Connect(GetOwn->GetReturnValuePin(), CastPC->GetCastSourcePin());
            UK2Node_VariableSet* LastLevel = DGRBP::AddVarSet(EG, TEXT("LastNotifiedLiverLevel"), 100, LY);
        DGRBP::Connect(EvLvUp->FindPin(TEXT("NewLevel")), LastLevel->FindPin(TEXT("LastNotifiedLiverLevel")));
        DGRBP::Exec(EvLvUp, LastLevel); DGRBP::Exec(LastLevel, CastPC);

            UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, AController::StaticClass(), TEXT("IsLocalController"), 620, LY + 140);
            DGRBP::Connect(CastPC->GetCastResultPin(), IsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(EG, 800, LY);
            DGRBP::Exec(CastPC, BrLoc);
            DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

            UK2Node_VariableGet* GetTW = DGRBP::AddVarGet(EG, TEXT("LevelUpToastWidget"), 980, LY + 140);
            UK2Node_CallFunction* ValTW = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1180, LY + 140);
            DGRBP::Connect(GetTW->FindPin(TEXT("LevelUpToastWidget")), ValTW->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrTW = DGRBP::AddBranch(EG, 1360, LY);
            DGRBP::Exec(BrLoc, BrTW, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValTW->GetReturnValuePin(), BrTW->GetConditionPin());

            UK2Node_CallFunction* CrTW = DGRBP::AddCall(EG, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), 1600, LY - 120);
            CrTW->FindPin(TEXT("WidgetType"))->DefaultObject = ToastClass;
            DGRBP::Connect(CastPC->GetCastResultPin(), CrTW->FindPin(TEXT("OwningPlayer")));
            UK2Node_DynamicCast* CastTW = DGRBP::AddCast(EG, ToastClass, 1900, LY - 120);
            DGRBP::Connect(CrTW->GetReturnValuePin(), CastTW->GetCastSourcePin());
            UK2Node_VariableSet* SetTW = DGRBP::AddVarSet(EG, TEXT("LevelUpToastWidget"), 2160, LY - 120);
            DGRBP::Connect(CastTW->GetCastResultPin(), SetTW->FindPin(TEXT("LevelUpToastWidget")));
            UK2Node_CallFunction* AddVP = DGRBP::AddCall(EG, UUserWidget::StaticClass(), TEXT("AddToViewport"), 2420, LY - 120);
            DGRBP::Connect(GetTW->FindPin(TEXT("LevelUpToastWidget")), AddVP->FindPin(UEdGraphSchema_K2::PN_Self));
            AddVP->FindPin(TEXT("ZOrder"))->DefaultValue = TEXT("100000");
            DGRBP::Exec(BrTW, CrTW, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CrTW, CastTW);
            DGRBP::Exec(CastTW, SetTW);
            DGRBP::Exec(SetTW, AddVP);

            UK2Node_VariableGet* GetTW2 = DGRBP::AddVarGet(EG, TEXT("LevelUpToastWidget"), 2640, LY + 140);
            UK2Node_CallFunction* ShowT = DGRBP::AddCall(EG, ToastClass, TEXT("ShowLevelUpToast"), 2800, LY);
            DGRBP::Connect(GetTW2->FindPin(TEXT("LevelUpToastWidget")), ShowT->FindPin(UEdGraphSchema_K2::PN_Self));
            for (const TCHAR* PName : { TEXT("OldLevel"), TEXT("NewLevel"), TEXT("OldAlcMax"), TEXT("NewAlcMax"),
                                        TEXT("OldHandLim"), TEXT("NewHandLim"), TEXT("OldTricks"), TEXT("NewTricks"),
                                        TEXT("OldLP"), TEXT("NewLP"), TEXT("OldSoulCap"), TEXT("NewSoulCap") }) {
                DGRBP::Connect(EvLvUp->FindPin(PName), ShowT->FindPin(PName));
            }
            UK2Node_CallFunction* InViewport = DGRBP::AddCall(EG, UUserWidget::StaticClass(), TEXT("IsInViewport"), 1500, LY + 260);
            DGRBP::Connect(GetTW->FindPin(TEXT("LevelUpToastWidget")), InViewport->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_IfThenElse* BrAttached = DGRBP::AddBranch(EG, 1700, LY + 180);
            DGRBP::Exec(BrTW, BrAttached, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(InViewport->GetReturnValuePin(), BrAttached->GetConditionPin());
            DGRBP::Exec(BrAttached, ShowT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(BrAttached, AddVP, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(AddVP, ShowT);
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr)) return false;
    }

    return DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr);
}

} // namespace DGRPlayerBridge
