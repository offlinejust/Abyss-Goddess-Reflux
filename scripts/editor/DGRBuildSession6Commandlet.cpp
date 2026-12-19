#include "DGRBuildSession6Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBattleCore.h"
#include "DGRBuildBattleMath.h"
#include "DGRBuildDeckAndRules.h"
#include "DGRBuildSession5Commandlet.h"
#include "DGRBuildSession5Stubs.h"
#include "DGRBuildVFXAndCoin.h"

#include "FindInBlueprintManager.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession6, Log, All);

namespace {

bool ExtendGameManagerForSession6(UBlueprint* GMBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
                                  UBlueprint* CoinFlipBP, UBlueprint* BattleCoreBP, FString& OutErr) {
    if (!GMBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP || !BattleCoreBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendGameManagerForSession6");
        return false;
    }

    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* VFXClass = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass = CoinFlipBP->GeneratedClass;
    UClass* CoreClass = BattleCoreBP->GeneratedClass;

    DGRBP::AddVariable(GMBP, TEXT("DeckAndRules"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DeckClass), TEXT(""), false, false);
    DGRBP::AddVariable(GMBP, TEXT("DrinkVFXController"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, VFXClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CoinFlipActor"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CoinClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("BattleCore"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CoreClass), TEXT(""), true, false);

    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
    if (!EG) {
        OutErr = TEXT("BP_DGR_GameManager EventGraph missing");
        return false;
    }

    // Locate PrintS5 at the end of InitSession5Systems
    UK2Node_CallFunction* PrintS5 = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
            if (Call->FunctionReference.GetMemberName() == TEXT("PrintString")) {
                if (UEdGraphPin* StrPin = Call->FindPin(TEXT("InString"))) {
                    if (StrPin->DefaultValue.Contains(TEXT("Session 5 BarCounter"))) {
                        PrintS5 = Call;
                        break;
                    }
                }
            }
        }
    }
    if (!PrintS5) {
        OutErr = TEXT("Could not locate PrintS5 node in BP_DGR_GameManager");
        return false;
    }

    UK2Node_CustomEvent* EvInitS6 = DGRBP::AddCustomEvent(EG, TEXT("InitSession6Systems"), 0, 0, 4400);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    UK2Node_CallFunction* CallInitS6 = DGRBP::AddSelfCall(EG, TEXT("InitSession6Systems"), 3200, 3200);
    DGRBP::Exec(PrintS5, CallInitS6);

    // Body of InitSession6Systems: spawn DeckAndRules, DrinkVFXController, CoinFlipActor, BattleCore and link them
    {
        UK2Node_SpawnActorFromClass* SpawnDeck = DGRBP::AddSpawnActor(
            EG, DeckClass, 320, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetDeck = DGRBP::AddVarSet(EG, TEXT("DeckAndRules"), 660, 4400);
        DGRBP::Connect(SpawnDeck->GetResultPin(), SetDeck->FindPin(TEXT("DeckAndRules")));

        UK2Node_SpawnActorFromClass* SpawnVFX = DGRBP::AddSpawnActor(
            EG, VFXClass, 960, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetVFX = DGRBP::AddVarSet(EG, TEXT("DrinkVFXController"), 1300, 4400);
        DGRBP::Connect(SpawnVFX->GetResultPin(), SetVFX->FindPin(TEXT("DrinkVFXController")));

        UK2Node_SpawnActorFromClass* SpawnCoin = DGRBP::AddSpawnActor(
            EG, CoinClass, 1600, 4400, FVector(2323.0f, -610.0f, -565.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetCoin = DGRBP::AddVarSet(EG, TEXT("CoinFlipActor"), 1940, 4400);
        DGRBP::Connect(SpawnCoin->GetResultPin(), SetCoin->FindPin(TEXT("CoinFlipActor")));

        UK2Node_SpawnActorFromClass* SpawnCore = DGRBP::AddSpawnActor(
            EG, CoreClass, 2240, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetCore = DGRBP::AddVarSet(EG, TEXT("BattleCore"), 2580, 4400);
        DGRBP::Connect(SpawnCore->GetResultPin(), SetCore->FindPin(TEXT("BattleCore")));

        // Wire BattleCore subsystem references
        UK2Node_VariableSet* LinkDeck = DGRBP::AddVarSet(EG, TEXT("DeckAndRules"), 2880, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkDeck->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnDeck->GetResultPin(), LinkDeck->FindPin(TEXT("DeckAndRules")));

        UK2Node_VariableSet* LinkVFX = DGRBP::AddVarSet(EG, TEXT("DrinkVFXController"), 3180, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkVFX->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnVFX->GetResultPin(), LinkVFX->FindPin(TEXT("DrinkVFXController")));

        UK2Node_VariableSet* LinkCoin = DGRBP::AddVarSet(EG, TEXT("CoinFlipActor"), 3480, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkCoin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnCoin->GetResultPin(), LinkCoin->FindPin(TEXT("CoinFlipActor")));

        UK2Node_CallFunction* PrintS6 = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] Session 6 BattleCore, DeckAndRules, DrinkVFXController and CoinFlipActor spawned"), 3820, 4400, false);

        DGRBP::Exec(EvInitS6, SpawnDeck);
        DGRBP::Exec(SpawnDeck, SetDeck);
        DGRBP::Exec(SetDeck, SpawnVFX);
        DGRBP::Exec(SpawnVFX, SetVFX);
        DGRBP::Exec(SetVFX, SpawnCoin);
        DGRBP::Exec(SpawnCoin, SetCoin);
        DGRBP::Exec(SetCoin, SpawnCore);
        DGRBP::Exec(SpawnCore, SetCore);
        DGRBP::Exec(SetCore, LinkDeck);
        DGRBP::Exec(LinkDeck, LinkVFX);
        DGRBP::Exec(LinkVFX, LinkCoin);
        DGRBP::Exec(LinkCoin, PrintS6);
    }

    // Hook Server_HandleStartOrContinueRequest -> BattleCore->StartBattleRound
    {
        UK2Node_FunctionEntry* StartEntry = nullptr;
        UEdGraph* StartG = DGRBP::FindFunctionGraph(GMBP, TEXT("Server_HandleStartOrContinueRequest"), StartEntry);
        if (StartG) {
            UK2Node_CallFunction* PrintStart = nullptr;
            for (UEdGraphNode* N : StartG->Nodes) {
                if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                    if (Call->FunctionReference.GetMemberName() == TEXT("PrintString")) {
                        if (UEdGraphPin* StrPin = Call->FindPin(TEXT("InString"))) {
                            if (StrPin->DefaultValue.Contains(TEXT("Round started via BarMenuPanel"))) {
                                PrintStart = Call;
                                break;
                            }
                        }
                    }
                }
            }
            if (PrintStart) {
                UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(StartG, TEXT("BattleCore"), 7020, 140);
                UK2Node_CallFunction* ValBC = DGRBP::AddCall(StartG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7200, 140);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(StartG, 7380, 0);
                DGRBP::Exec(PrintStart, BrBC);
                DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

                UK2Node_CallFunction* CallStartR = DGRBP::AddCall(StartG, CoreClass, TEXT("StartBattleRound"), 7640, -40);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallStartR->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(DGRBP::AddVarGet(StartG, TEXT("CurrentLevel"), 7440, 180)->FindPin(TEXT("CurrentLevel")), CallStartR->FindPin(TEXT("Level")));
                DGRBP::Connect(DGRBP::AddVarGet(StartG, TEXT("CurrentRound"), 7440, 240)->FindPin(TEXT("CurrentRound")), CallStartR->FindPin(TEXT("Round")));
                DGRBP::Connect(DGRBP::AddVarGet(StartG, TEXT("bHardMode"), 7440, 300)->FindPin(TEXT("bHardMode")), CallStartR->FindPin(TEXT("bInHardMode")));
                CallStartR->FindPin(TEXT("InPlayerAlcMax"))->DefaultValue = TEXT("15");
                CallStartR->FindPin(TEXT("InPlayerTrickCount"))->DefaultValue = TEXT("0");
                CallStartR->FindPin(TEXT("InPlayerHandLimit"))->DefaultValue = TEXT("2");
                CallStartR->FindPin(TEXT("InPlayerCoins"))->DefaultValue = TEXT("100");
                CallStartR->FindPin(TEXT("InPlayerTotalXP"))->DefaultValue = TEXT("0");
                DGRBP::Exec(BrBC, CallStartR, UEdGraphSchema_K2::PN_Then);

                // Sync ActiveDrinkerChar from RequesterPS->GetOwner()->GetPawn() if available
                UK2Node_CallFunction* GetPSOwn = DGRBP::AddCall(StartG, AActor::StaticClass(), TEXT("GetOwner"), 7900, 180);
                if (UEdGraphPin* ReqPSPin = StartEntry ? StartEntry->FindPin(TEXT("RequesterPS")) : nullptr) {
                    DGRBP::Connect(ReqPSPin, GetPSOwn->FindPin(UEdGraphSchema_K2::PN_Self));
                }
                UK2Node_DynamicCast* CastC = DGRBP::AddCast(StartG, AController::StaticClass(), 8080, -40);
                DGRBP::Connect(GetPSOwn->GetReturnValuePin(), CastC->GetCastSourcePin());
                DGRBP::Exec(CallStartR, CastC);

                UK2Node_CallFunction* GetPwn = DGRBP::AddCall(StartG, AController::StaticClass(), TEXT("K2_GetPawn"), 8320, 180);
                DGRBP::Connect(CastC->GetCastResultPin(), GetPwn->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_DynamicCast* CastCh = DGRBP::AddCast(StartG, APlayerCharacter::StaticClass(), 8480, -40);
                DGRBP::Connect(GetPwn->GetReturnValuePin(), CastCh->GetCastSourcePin());
                DGRBP::Exec(CastC, CastCh);

                UK2Node_VariableSet* SetDrinker = DGRBP::AddVarSet(StartG, TEXT("ActiveDrinkerChar"), 8780, -40, CoreClass);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetDrinker->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(CastCh->GetCastResultPin(), SetDrinker->FindPin(TEXT("ActiveDrinkerChar")));
                DGRBP::Exec(CastCh, SetDrinker);
            }
        }
    }

    // Hook HandleCounterUsableUsed -> BattleCore->ActiveDrinkerChar = User
    {
        UK2Node_CallFunction* CallSeat = nullptr;
        UK2Node_CustomEvent* EvCounterUsed = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("SeatPlayerAtCounter")) {
                    CallSeat = Call;
                }
            } else if (UK2Node_CustomEvent* Ev = Cast<UK2Node_CustomEvent>(N)) {
                if (Ev->CustomFunctionName == TEXT("HandleCounterUsableUsed")) {
                    EvCounterUsed = Ev;
                }
            }
        }
        if (CallSeat && EvCounterUsed) {
            if (UEdGraphPin* UserPin = EvCounterUsed->FindPin(TEXT("User"))) {
                UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(EG, TEXT("BattleCore"), 1400, 4040);
                UK2Node_CallFunction* ValBC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1580, 4040);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(EG, 1760, 3900);
                DGRBP::Exec(CallSeat, BrBC);
                DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

                UK2Node_VariableSet* SetDr = DGRBP::AddVarSet(EG, TEXT("ActiveDrinkerChar"), 2020, 3900, CoreClass);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetDr->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(UserPin, SetDr->FindPin(TEXT("ActiveDrinkerChar")));
                DGRBP::Exec(BrBC, SetDr, UEdGraphSchema_K2::PN_Then);
            }
        }
    }

    // Hook EndRoundToSideA -> BattleCore->CleanupRoundVisuals
    {
        UK2Node_FunctionEntry* EndEntry = nullptr;
        UEdGraph* EndG = DGRBP::FindFunctionGraph(GMBP, TEXT("EndRoundToSideA"), EndEntry);
        if (EndG) {
            UK2Node_CallFunction* StopBgm = nullptr;
            for (UEdGraphNode* N : EndG->Nodes) {
                if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                    if (Call->FunctionReference.GetMemberName() == TEXT("StopRoundBGM")) {
                        StopBgm = Call;
                        break;
                    }
                }
            }
            if (StopBgm) {
                UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(EndG, TEXT("BattleCore"), 3340, 140);
                UK2Node_CallFunction* ValBC = DGRBP::AddCall(EndG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3520, 140);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(EndG, 3700, 0);
                DGRBP::Exec(StopBgm, BrBC);
                DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

                UK2Node_CallFunction* CallClean = DGRBP::AddCall(EndG, CoreClass, TEXT("CleanupRoundVisuals"), 3960, -40);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallClean->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Exec(BrBC, CallClean, UEdGraphSchema_K2::PN_Then);
            }
        }
    }

    // Function: Server_HandleStopCoinFlip(RequesterPS, ClientStopPhase)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStopCoinFlip"), Entry);
        Entry->CreateUserDefinedPin(TEXT("RequesterPS"),
                                    DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(
            TEXT("ClientStopPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 200, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 400, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 580, 0);
        DGRBP::Exec(Entry, BrBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* CallCF = DGRBP::AddCall(G, CoreClass, TEXT("CompleteCoinFlip"), 840, -40);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallCF->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InPhase, CallCF->FindPin(TEXT("ClientStopPhase")));
        DGRBP::Exec(BrBC, CallCF, UEdGraphSchema_K2::PN_Then);
    }

    return DGRBP::CompileAndSaveBlueprint(GMBP, OutErr);
}

bool ExtendPlayerBridgeForSession6(UBlueprint* BridgeBP, UBlueprint* GMBP, FString& OutErr) {
    if (!BridgeBP || !GMBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendPlayerBridgeForSession6");
        return false;
    }

    UClass* GMClass = GMBP->GeneratedClass;
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BridgeBP);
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

    return DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr);
}

} // namespace

UDGRBuildSession6Commandlet::UDGRBuildSession6Commandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRBuildSession6Commandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRSession6, Display, TEXT("=== DGR Session 6 Blueprint Builder ==="));

    // 1. Build fresh Session 4 + Session 5 base so GameManager & PlayerBridge are cleanly extended
    UDGRBuildSession5Commandlet* S5 = NewObject<UDGRBuildSession5Commandlet>();
    if (!S5 || S5->Main(Params) != 0) {
        UE_LOG(LogDGRSession6, Error, TEXT("Session 5 base build failed"));
        return 1;
    }

    FString Err;
    UBlueprint* BattleMathBP = DGRBattleMath::BuildBattleMathLibrary(Err);
    if (!BattleMathBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildBattleMathLibrary failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *BattleMathBP->GetPathName());

    UBlueprint* DeckRulesBP = DGRDeckRules::BuildDeckAndRulesBlueprint(BattleMathBP, Err);
    if (!DeckRulesBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildDeckAndRulesBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *DeckRulesBP->GetPathName());

    UBlueprint* PCStubBP = DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(Err);
    if (!PCStubBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("GetOrCreatePlayerControllerSpaceRigStub failed: %s"), *Err);
        return 1;
    }

    UBlueprint* DrinkVFXBP = DGRVFXCoin::BuildDrinkVFXControllerBlueprint(PCStubBP, Err);
    if (!DrinkVFXBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildDrinkVFXControllerBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *DrinkVFXBP->GetPathName());

    UBlueprint* CoinBP = DGRVFXCoin::BuildCoinFlipActorBlueprint(Err);
    if (!CoinBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildCoinFlipActorBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *CoinBP->GetPathName());

    UBlueprint* BattleCoreBP = DGRBattleCore::BuildBattleCoreBlueprint(
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, Err);
    if (!BattleCoreBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildBattleCoreBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *BattleCoreBP->GetPathName());

    UBlueprint* GameManagerBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager"));
    UBlueprint* PlayerBridgeBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge"));
    if (!GameManagerBP || !PlayerBridgeBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("Failed to load BP_DGR_GameManager or BP_DGR_PlayerBridge"));
        return 1;
    }

    if (!ExtendGameManagerForSession6(GameManagerBP, DeckRulesBP, DrinkVFXBP, CoinBP, BattleCoreBP, Err)) {
        UE_LOG(LogDGRSession6, Error, TEXT("ExtendGameManagerForSession6 failed: %s"), *Err);
        return 1;
    }

    if (!ExtendPlayerBridgeForSession6(PlayerBridgeBP, GameManagerBP, Err)) {
        UE_LOG(LogDGRSession6, Error, TEXT("ExtendPlayerBridgeForSession6 failed: %s"), *Err);
        return 1;
    }

    UE_LOG(LogDGRSession6, Display, TEXT("=== DGR Session 6 Builder SUCCEEDED ==="));
    return 0;
}
