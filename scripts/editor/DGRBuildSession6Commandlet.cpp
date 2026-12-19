#include "DGRBuildSession6Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBattleCore.h"
#include "DGRBuildBattleMath.h"
#include "DGRBuildDeckAndRules.h"
#include "DGRBuildSession5Commandlet.h"
#include "DGRBuildSession5Stubs.h"
#include "DGRBuildVFXAndCoin.h"

#include "FindInBlueprintManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "K2Node_Self.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession6, Log, All);

namespace {

bool ExtendGameManagerForSession6(UBlueprint* GMBP, UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP,
                                  UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP, UBlueprint* BattleCoreBP,
                                  FString& OutErr) {
    if (!GMBP || !BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP || !BattleCoreBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendGameManagerForSession6");
        return false;
    }

    UClass* MathClass = BattleMathBP->GeneratedClass;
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

    // Locate PrintS5 at the end of InitSession5Systems and pre-declared HandleBattleRoundEnded
    UK2Node_CallFunction* PrintS5 = nullptr;
    UK2Node_CustomEvent* EvRoundEnded = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
            if (Call->FunctionReference.GetMemberName() == TEXT("PrintString")) {
                if (UEdGraphPin* StrPin = Call->FindPin(TEXT("InString"))) {
                    if (StrPin->DefaultValue.Contains(TEXT("Session 5 BarCounter"))) {
                        PrintS5 = Call;
                    }
                }
            }
        } else if (UK2Node_CustomEvent* Ev = Cast<UK2Node_CustomEvent>(N)) {
            if (Ev->CustomFunctionName == TEXT("HandleBattleRoundEnded")) {
                EvRoundEnded = Ev;
            }
        }
    }
    if (!PrintS5 || !EvRoundEnded) {
        OutErr = TEXT("Could not locate PrintS5 or HandleBattleRoundEnded node in BP_DGR_GameManager");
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

        // Wire BattleCore subsystem references including OwnerGameManager = Self
        UK2Node_Self* SelfNode = DGRBP::SpawnNode<UK2Node_Self>(EG, 2660, 4560);
        SelfNode->AllocateDefaultPins();
        UK2Node_VariableSet* LinkGM = DGRBP::AddVarSet(EG, TEXT("OwnerGameManager"), 2880, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), LinkGM->FindPin(TEXT("OwnerGameManager")));

        UK2Node_VariableSet* LinkDeck = DGRBP::AddVarSet(EG, TEXT("DeckAndRules"), 3180, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkDeck->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnDeck->GetResultPin(), LinkDeck->FindPin(TEXT("DeckAndRules")));

        UK2Node_VariableSet* LinkVFX = DGRBP::AddVarSet(EG, TEXT("DrinkVFXController"), 3480, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkVFX->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnVFX->GetResultPin(), LinkVFX->FindPin(TEXT("DrinkVFXController")));

        UK2Node_VariableSet* LinkCoin = DGRBP::AddVarSet(EG, TEXT("CoinFlipActor"), 3780, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkCoin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnCoin->GetResultPin(), LinkCoin->FindPin(TEXT("CoinFlipActor")));

        UK2Node_CallFunction* PrintS6 = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] Session 6 BattleCore, DeckAndRules, DrinkVFXController and CoinFlipActor spawned"), 4120, 4400, false);

        DGRBP::Exec(EvInitS6, SpawnDeck);
        DGRBP::Exec(SpawnDeck, SetDeck);
        DGRBP::Exec(SetDeck, SpawnVFX);
        DGRBP::Exec(SpawnVFX, SetVFX);
        DGRBP::Exec(SetVFX, SpawnCoin);
        DGRBP::Exec(SpawnCoin, SetCoin);
        DGRBP::Exec(SetCoin, SpawnCore);
        DGRBP::Exec(SpawnCore, SetCore);
        DGRBP::Exec(SetCore, LinkGM);
        DGRBP::Exec(LinkGM, LinkDeck);
        DGRBP::Exec(LinkDeck, LinkVFX);
        DGRBP::Exec(LinkVFX, LinkCoin);
        DGRBP::Exec(LinkCoin, PrintS6);
    }

    // Body of HandleBattleRoundEnded(Outcome, WonLevel):
    // If Outcome == 2 (Win): LastWonLevel = WonLevel, advance CurrentRound (1..3 -> Level+1, R1), call EndRoundToSideA()
    {
        UEdGraphPin* OutPin = EvRoundEnded->FindPin(TEXT("Outcome"));
        UEdGraphPin* WonPin = EvRoundEnded->FindPin(TEXT("WonLevel"));
        UK2Node_CallFunction* IsWin = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 280, 5020);
        DGRBP::Connect(OutPin, IsWin->FindPin(TEXT("A")));
        IsWin->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
        UK2Node_IfThenElse* BrWin = DGRBP::AddBranch(EG, 480, 4900);
        DGRBP::Exec(EvRoundEnded, BrWin);
        DGRBP::Connect(IsWin->GetReturnValuePin(), BrWin->GetConditionPin());

        UK2Node_VariableSet* SetWonL = DGRBP::AddVarSet(EG, TEXT("LastWonLevel"), 720, 4900);
        DGRBP::Connect(WonPin, SetWonL->FindPin(TEXT("LastWonLevel")));
        DGRBP::Exec(BrWin, SetWonL, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetCurR = DGRBP::AddVarGet(EG, TEXT("CurrentRound"), 960, 5040);
        UK2Node_CallFunction* RndLt3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1140, 5040);
        DGRBP::Connect(GetCurR->FindPin(TEXT("CurrentRound")), RndLt3->FindPin(TEXT("A")));
        RndLt3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_IfThenElse* BrRnd = DGRBP::AddBranch(EG, 1340, 4900);
        DGRBP::Exec(SetWonL, BrRnd);
        DGRBP::Connect(RndLt3->GetReturnValuePin(), BrRnd->GetConditionPin());

        // CurrentRound < 3 -> CurrentRound++
        UK2Node_CallFunction* IncR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1560, 4800);
        DGRBP::Connect(GetCurR->FindPin(TEXT("CurrentRound")), IncR->FindPin(TEXT("A")));
        IncR->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetRInc = DGRBP::AddVarSet(EG, TEXT("CurrentRound"), 1760, 4820);
        DGRBP::Connect(IncR->GetReturnValuePin(), SetRInc->FindPin(TEXT("CurrentRound")));
        DGRBP::Exec(BrRnd, SetRInc, UEdGraphSchema_K2::PN_Then);

        // CurrentRound >= 3 -> CurrentRound = 1, CurrentLevel++
        UK2Node_VariableSet* SetR1 = DGRBP::AddVarSet(EG, TEXT("CurrentRound"), 1580, 5040);
        SetR1->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableGet* GetCurL = DGRBP::AddVarGet(EG, TEXT("CurrentLevel"), 1780, 5160);
        UK2Node_CallFunction* IncL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1960, 5160);
        DGRBP::Connect(GetCurL->FindPin(TEXT("CurrentLevel")), IncL->FindPin(TEXT("A")));
        IncL->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetLInc = DGRBP::AddVarSet(EG, TEXT("CurrentLevel"), 2140, 5040);
        DGRBP::Connect(IncL->GetReturnValuePin(), SetLInc->FindPin(TEXT("CurrentLevel")));
        DGRBP::Exec(BrRnd, SetR1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetR1, SetLInc);

        UK2Node_CallFunction* CallEnd = DGRBP::AddSelfCall(EG, TEXT("EndRoundToSideA"), 2440, 4900);
        DGRBP::Exec(SetRInc, CallEnd);
        DGRBP::Exec(SetLInc, CallEnd);
    }

    // Hook Server_HandleStartOrContinueRequest -> preserve accumulated PlayerTotalXP & PlayerCoins via CalcLiverLevelFromXP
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

                // Read accumulated PlayerTotalXP and PlayerCoins from BattleCore and derive AlcoholMax/TrickCount/HandLimit
                UK2Node_VariableGet* GetXP = DGRBP::AddVarGet(StartG, TEXT("PlayerTotalXP"), 7520, 260, CoreClass);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetXP->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_VariableGet* GetCoins = DGRBP::AddVarGet(StartG, TEXT("PlayerCoins"), 7520, 340, CoreClass);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetCoins->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_VariableGet* GetHard = DGRBP::AddVarGet(StartG, TEXT("bHardMode"), 7520, 420);

                UK2Node_CallFunction* CallLv = DGRBP::AddCall(StartG, MathClass, TEXT("CalcLiverLevelFromXP"), 7760, -40);
                DGRBP::Connect(GetXP->FindPin(TEXT("PlayerTotalXP")), CallLv->FindPin(TEXT("TotalXP")));
                DGRBP::Connect(GetHard->FindPin(TEXT("bHardMode")), CallLv->FindPin(TEXT("bHardMode")));
                DGRBP::Exec(BrBC, CallLv, UEdGraphSchema_K2::PN_Then);

                UK2Node_CallFunction* CallStartR = DGRBP::AddCall(StartG, CoreClass, TEXT("StartBattleRound"), 8120, -40);
                DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallStartR->FindPin(UEdGraphSchema_K2::PN_Self));
                DGRBP::Connect(DGRBP::AddVarGet(StartG, TEXT("CurrentLevel"), 7880, 180)->FindPin(TEXT("CurrentLevel")), CallStartR->FindPin(TEXT("Level")));
                DGRBP::Connect(DGRBP::AddVarGet(StartG, TEXT("CurrentRound"), 7880, 240)->FindPin(TEXT("CurrentRound")), CallStartR->FindPin(TEXT("Round")));
                DGRBP::Connect(GetHard->FindPin(TEXT("bHardMode")), CallStartR->FindPin(TEXT("bInHardMode")));
                DGRBP::Connect(CallLv->FindPin(TEXT("AlcoholMax")), CallStartR->FindPin(TEXT("InPlayerAlcMax")));
                DGRBP::Connect(CallLv->FindPin(TEXT("TrickCount")), CallStartR->FindPin(TEXT("InPlayerTrickCount")));
                DGRBP::Connect(CallLv->FindPin(TEXT("HandLimit")), CallStartR->FindPin(TEXT("InPlayerHandLimit")));
                DGRBP::Connect(GetCoins->FindPin(TEXT("PlayerCoins")), CallStartR->FindPin(TEXT("InPlayerCoins")));
                DGRBP::Connect(GetXP->FindPin(TEXT("PlayerTotalXP")), CallStartR->FindPin(TEXT("InPlayerTotalXP")));
                DGRBP::Exec(CallLv, CallStartR);

                // Sync ActiveDrinkerChar from RequesterPS->GetOwner()->GetPawn() if available
                UK2Node_CallFunction* GetPSOwn = DGRBP::AddCall(StartG, AActor::StaticClass(), TEXT("GetOwner"), 8400, 180);
                if (UEdGraphPin* ReqPSPin = StartEntry ? StartEntry->FindPin(TEXT("RequesterPS")) : nullptr) {
                    DGRBP::Connect(ReqPSPin, GetPSOwn->FindPin(UEdGraphSchema_K2::PN_Self));
                }
                UK2Node_DynamicCast* CastC = DGRBP::AddCast(StartG, AController::StaticClass(), 8580, -40);
                DGRBP::Connect(GetPSOwn->GetReturnValuePin(), CastC->GetCastSourcePin());
                DGRBP::Exec(CallStartR, CastC);

                UK2Node_CallFunction* GetPwn = DGRBP::AddCall(StartG, AController::StaticClass(), TEXT("K2_GetPawn"), 8820, 180);
                DGRBP::Connect(CastC->GetCastResultPin(), GetPwn->FindPin(UEdGraphSchema_K2::PN_Self));
                UK2Node_DynamicCast* CastCh = DGRBP::AddCast(StartG, APlayerCharacter::StaticClass(), 8980, -40);
                DGRBP::Connect(GetPwn->GetReturnValuePin(), CastCh->GetCastSourcePin());
                DGRBP::Exec(CastC, CastCh);

                UK2Node_VariableSet* SetDrinker = DGRBP::AddVarSet(StartG, TEXT("ActiveDrinkerChar"), 9280, -40, CoreClass);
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
    // Authoritative owner check: RequesterPS must match BattleCore->ActiveDrinkerChar->PlayerState!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStopCoinFlip"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(
            TEXT("ClientStopPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 180, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 220);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 180);
        DGRBP::Connect(ValBC->GetReturnValuePin(), And1->FindPin(TEXT("A")));
        DGRBP::Connect(ValPS->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, BrBC);
        DGRBP::Connect(And1->GetReturnValuePin(), BrBC->GetConditionPin());

        // Check ActiveDrinkerChar valid & ActiveDrinkerChar->PlayerState == RequesterPS
        UK2Node_VariableGet* GetDr = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 920, 140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetDr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValDr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1140, 140);
        DGRBP::Connect(GetDr->FindPin(TEXT("ActiveDrinkerChar")), ValDr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrDr = DGRBP::AddBranch(G, 1340, -40);
        DGRBP::Exec(BrBC, BrDr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValDr->GetReturnValuePin(), BrDr->GetConditionPin());

        UK2Node_VariableGet* GetDrPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1540, 140, APawn::StaticClass());
        DGRBP::Connect(GetDr->FindPin(TEXT("ActiveDrinkerChar")), GetDrPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1760, 140);
        DGRBP::Connect(GetDrPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrOwn = DGRBP::AddBranch(G, 1980, -40);
        DGRBP::Exec(BrDr, BrOwn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), BrOwn->GetConditionPin());

        UK2Node_CallFunction* CallCF = DGRBP::AddCall(G, CoreClass, TEXT("CompleteCoinFlip"), 2260, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallCF->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InPhase, CallCF->FindPin(TEXT("ClientStopPhase")));
        DGRBP::Exec(BrOwn, CallCF, UEdGraphSchema_K2::PN_Then);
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

    UBlueprint* GameManagerBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager"));
    UBlueprint* PlayerBridgeBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge"));
    if (!GameManagerBP || !PlayerBridgeBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("Failed to load BP_DGR_GameManager or BP_DGR_PlayerBridge"));
        return 1;
    }

    // Pre-declare HandleBattleRoundEnded on GameManagerBP to break GM <-> BattleCore cycle cleanly
    {
        UEdGraph* GMEG = FBlueprintEditorUtils::FindEventGraph(GameManagerBP);
        UK2Node_CustomEvent* EvEnded = DGRBP::AddCustomEvent(GMEG, TEXT("HandleBattleRoundEnded"), 0, 0, 4900);
        DGRBP::AddCustomEventParam(EvEnded, TEXT("Outcome"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        DGRBP::AddCustomEventParam(EvEnded, TEXT("WonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
        if (!DGRBP::CompileAndSaveBlueprint(GameManagerBP, Err)) {
            UE_LOG(LogDGRSession6, Error, TEXT("Pre-declare HandleBattleRoundEnded failed: %s"), *Err);
            return 1;
        }
    }

    UBlueprint* BattleCoreBP = DGRBattleCore::BuildBattleCoreBlueprint(
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, GameManagerBP, Err);
    if (!BattleCoreBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildBattleCoreBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *BattleCoreBP->GetPathName());

    if (!ExtendGameManagerForSession6(GameManagerBP, BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, BattleCoreBP, Err)) {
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
