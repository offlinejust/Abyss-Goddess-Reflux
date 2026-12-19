#include "DGRBuildSession5Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBarCounter.h"
#include "DGRBuildBarMenuPanel.h"
#include "DGRBuildJukeboxController.h"
#include "DGRBuildSeatAndHands.h"
#include "DGRBuildSession4Commandlet.h"
#include "DGRBuildSession5Stubs.h"

#include "BarMenuWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/Widget.h"
#include "EInputKeys.h"
#include "FindInBlueprintManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "InstantUsable.h"
#include "K2Node_Self.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "WindowManager.h"
#include "WindowWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession5, Log, All);

namespace {

bool ExtendGameManagerForSession5(UBlueprint* GMBP, UBlueprint* BarCounterBP, UBlueprint* JukeboxCtrlBP,
                                  UBlueprint* SeatCtrlBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!GMBP || !BarCounterBP || !JukeboxCtrlBP || !SeatCtrlBP || !BridgeBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendGameManagerForSession5");
        return false;
    }

    UClass* CounterClass = BarCounterBP->GeneratedClass;
    UClass* JukeboxCtrlClass = JukeboxCtrlBP->GeneratedClass;
    UClass* SeatCtrlClass = SeatCtrlBP->GeneratedClass;
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    // Session 5 replicated table/run state
    DGRBP::AddVariable(GMBP, TEXT("BarCounter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CounterClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("JukeboxController"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, JukeboxCtrlClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("SeatController"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SeatCtrlClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRoundActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRunInProgress"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bInIntermission"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bHardMode"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CurrentLevel"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CurrentRound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("LastWonLevel"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("StartRequestCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("CashOutRequestCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(GMBP);
    if (!EG) {
        OutErr = TEXT("BP_DGR_GameManager EventGraph missing");
        return false;
    }

    // Find PrintReady node at the end of Authority BeginPlay chain
    UK2Node_CallFunction* PrintReady = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
            if (Call->FunctionReference.GetMemberName() == TEXT("PrintString")) {
                if (UEdGraphPin* StrPin = Call->FindPin(TEXT("InString"))) {
                    if (StrPin->DefaultValue.Contains(TEXT("BP_DGR_GameManager Authority initialized"))) {
                        PrintReady = Call;
                        break;
                    }
                }
            }
        }
    }
    if (!PrintReady) {
        OutErr = TEXT("Could not locate Authority PrintReady node in BP_DGR_GameManager");
        return false;
    }

    UK2Node_CustomEvent* EvInitS5 = DGRBP::AddCustomEvent(EG, TEXT("InitSession5Systems"), 0, 0, 3200);
    UK2Node_CustomEvent* EvCloseMenus = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_CloseBarMenus"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 3550);
    UK2Node_CustomEvent* EvCounterUsed = DGRBP::AddCustomEvent(EG, TEXT("HandleCounterUsableUsed"), 0, 0, 3900);
    UEdGraphPin* UsedUserPin = EvCounterUsed->CreateUserDefinedPin(
        TEXT("User"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
    EvCounterUsed->CreateUserDefinedPin(
        TEXT("Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte, StaticEnum<EInputKeys>()), EGPD_Output);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Wire PrintReady -> InitSession5Systems
    UK2Node_CallFunction* CallInitS5 = DGRBP::AddSelfCall(EG, TEXT("InitSession5Systems"), 2900, 0);
    DGRBP::Exec(PrintReady, CallInitS5);

    // Body of InitSession5Systems: Spawn BP_DGR_BarCounter + BP_DGR_JukeboxController + BP_DGR_SeatController + bind CounterUsable::OnUsedBy
    {
        UK2Node_SpawnActorFromClass* SpawnCounter = DGRBP::AddSpawnActor(
            EG, CounterClass, 340, 3200, FVector(2312.6f, -693.6f, -687.6f), FRotator(0.0f, -180.0f, 0.0f));
        DGRBP::Exec(EvInitS5, SpawnCounter);

        UK2Node_VariableSet* SetCounter = DGRBP::AddVarSet(EG, TEXT("BarCounter"), 680, 3200);
        DGRBP::Connect(SpawnCounter->GetResultPin(), SetCounter->FindPin(TEXT("BarCounter")));
        DGRBP::Exec(SpawnCounter, SetCounter);

        UK2Node_SpawnActorFromClass* SpawnJB = DGRBP::AddSpawnActor(
            EG, JukeboxCtrlClass, 1020, 3200, FVector(2329.8f, 427.7f, -699.5f), FRotator(0.0f, -180.0f, 0.0f));
        DGRBP::Exec(SetCounter, SpawnJB);

        UK2Node_VariableSet* SetJB = DGRBP::AddVarSet(EG, TEXT("JukeboxController"), 1380, 3200);
        DGRBP::Connect(SpawnJB->GetResultPin(), SetJB->FindPin(TEXT("JukeboxController")));
        DGRBP::Exec(SpawnJB, SetJB);

        UK2Node_SpawnActorFromClass* SpawnSeat = DGRBP::AddSpawnActor(
            EG, SeatCtrlClass, 1720, 3200, FVector(2323.0f, -565.0f, -625.0f), FRotator(0.0f, -90.0f, 0.0f));
        DGRBP::Exec(SetJB, SpawnSeat);

        UK2Node_VariableSet* SetSeat = DGRBP::AddVarSet(EG, TEXT("SeatController"), 2080, 3200);
        DGRBP::Connect(SpawnSeat->GetResultPin(), SetSeat->FindPin(TEXT("SeatController")));
        DGRBP::Exec(SpawnSeat, SetSeat);

        // Bind BarCounter->CounterUsable->OnUsedBy -> HandleCounterUsableUsed
        UK2Node_VariableGet* GetCU = DGRBP::AddVarGet(EG, TEXT("CounterUsable"), 2340, 3340, CounterClass);
        DGRBP::Connect(SpawnCounter->GetResultPin(), GetCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CreateDelegate* DelCU = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 2340, 3060);
        DelCU->SelectedFunctionName = TEXT("HandleCounterUsableUsed");
        DelCU->AllocateDefaultPins();
        UK2Node_AddDelegate* BindCU = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 2560, 3200);
        BindCU->SetFromProperty(UInstantUsable::StaticClass()->FindPropertyByName(TEXT("OnUsedBy")),
                                false, UInstantUsable::StaticClass());
        BindCU->AllocateDefaultPins();
        DGRBP::Connect(GetCU->FindPin(TEXT("CounterUsable")), BindCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelCU->GetDelegateOutPin(), BindCU->GetDelegatePin());
        DGRBP::Exec(SetSeat, BindCU);

        UK2Node_CallFunction* PrintS5 = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] Session 5 BarCounter, JukeboxController and SeatController spawned"), 2880, 3200, false);
        DGRBP::Exec(BindCU, PrintS5);
    }

    // Body of HandleCounterUsableUsed(User, Key): if bRoundActive && IsValid(SeatController) -> SeatPlayerAtCounter(User)
    {
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bRoundActive"), 260, 4040);
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(EG, TEXT("SeatController"), 260, 4120);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 460, 4120);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* AndUse = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 660, 4060);
        DGRBP::Connect(GetAct->FindPin(TEXT("bRoundActive")), AndUse->FindPin(TEXT("A")));
        DGRBP::Connect(ValSC->GetReturnValuePin(), AndUse->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrUse = DGRBP::AddBranch(EG, 860, 3900);
        DGRBP::Exec(EvCounterUsed, BrUse);
        DGRBP::Connect(AndUse->GetReturnValuePin(), BrUse->GetConditionPin());

        UK2Node_CallFunction* CallSeat = DGRBP::AddCall(EG, SeatCtrlClass, TEXT("SeatPlayerAtCounter"), 1120, 3900);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), CallSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(UsedUserPin, CallSeat->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(BrUse, CallSeat, UEdGraphSchema_K2::PN_Then);
    }

    // Body of Multicast_CloseBarMenus: GetWindowManager -> GetCurrentWindow -> Cast<UBarMenuWidget> -> CloseWindow
    {
        UK2Node_CallFunction* GetWM = DGRBP::AddCall(EG, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 280, 3650);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 520, 3650);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrWM = DGRBP::AddBranch(EG, 720, 3550);
        DGRBP::Exec(EvCloseMenus, BrWM);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWM->GetConditionPin());

        UK2Node_CallFunction* GetWin = DGRBP::AddCall(EG, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"), 960, 3650);
        DGRBP::Connect(GetWM->GetReturnValuePin(), GetWin->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastBarWin = DGRBP::AddCast(EG, UBarMenuWidget::StaticClass(), 1240, 3550);
        DGRBP::Connect(GetWin->GetReturnValuePin(), CastBarWin->GetCastSourcePin());
        DGRBP::Exec(BrWM, CastBarWin, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CloseWin = DGRBP::AddCall(EG, UWindowManager::StaticClass(), TEXT("CloseWindow"), 1540, 3550);
        DGRBP::Connect(GetWM->GetReturnValuePin(), CloseWin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastBarWin->GetCastResultPin(), CloseWin->FindPin(TEXT("Window")));
        DGRBP::Exec(CastBarWin, CloseWin);
    }

    // --- Function: Server_HandleStartOrContinueRequest(RequesterPS: APlayerState*, bRequestedHardMode: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStartOrContinueRequest"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(
            TEXT("bRequestedHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        // Concurrency guard: if bRoundActive -> return immediately
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 200, 120);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bRoundActive")), BrAct->GetConditionPin());

        // Check BarCounter valid -> FlipToSideB()
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 560, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 740, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 920, 0);
        DGRBP::Exec(BrAct, BrBC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* CallFlip = DGRBP::AddCall(G, CounterClass, TEXT("FlipToSideB"), 1180, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), CallFlip->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBC, CallFlip, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrFlipOk = DGRBP::AddBranch(G, 1480, 0);
        DGRBP::Exec(CallFlip, BrFlipOk);
        DGRBP::Connect(CallFlip->FindPin(TEXT("bSuccess")), BrFlipOk->GetConditionPin());

        // Flip blocked -> notify requesting player via PlayerBridges[RequesterPS]->Client_ShowBarMenuNotice
        {
            UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 1680, 320);
            UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1880, 320);
            DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFind->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InPS, MapFind->FindPin(TEXT("Key")));

            UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 2120, 260);
            DGRBP::Exec(BrFlipOk, BrFound, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(MapFind->GetReturnValuePin(), BrFound->GetConditionPin());

            UK2Node_CallFunction* CallNotice = DGRBP::AddCall(G, BridgeClass, TEXT("Client_ShowBarMenuNotice"), 2380, 260);
            DGRBP::Connect(MapFind->FindPin(TEXT("Value")), CallNotice->FindPin(UEdGraphSchema_K2::PN_Self));
            CallNotice->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Дождитесь окончания разлива");
            DGRBP::Exec(BrFound, CallNotice, UEdGraphSchema_K2::PN_Then);
        }

        // Flip succeeded -> if !bRunInProgress: bHardMode = bRequestedHardMode, bRunInProgress = true
        UK2Node_VariableGet* GetRun = DGRBP::AddVarGet(G, TEXT("bRunInProgress"), 1700, 120);
        UK2Node_IfThenElse* BrRun = DGRBP::AddBranch(G, 1880, 0);
        DGRBP::Exec(BrFlipOk, BrRun, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(GetRun->FindPin(TEXT("bRunInProgress")), BrRun->GetConditionPin());

        UK2Node_VariableSet* SetHard = DGRBP::AddVarSet(G, TEXT("bHardMode"), 2140, 100);
        DGRBP::Connect(InHard, SetHard->FindPin(TEXT("bHardMode")));
        DGRBP::Exec(BrRun, SetHard, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetRun = DGRBP::AddVarSet(G, TEXT("bRunInProgress"), 2400, 100);
        SetRun->FindPin(TEXT("bRunInProgress"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetHard, SetRun);

        // Merge -> bRoundActive = true, bInIntermission = false, StartRequestCount++, Multicast_CloseBarMenus
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bRoundActive"), 2680, 0);
        SetAct->FindPin(TEXT("bRoundActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrRun, SetAct, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRun, SetAct);

        UK2Node_VariableSet* SetInter = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 2940, 0);
        SetInter->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetAct, SetInter);

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("StartRequestCount"), 3160, 120);
        UK2Node_CallFunction* IncSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3320, 120);
        DGRBP::Connect(GetSC->FindPin(TEXT("StartRequestCount")), IncSC->FindPin(TEXT("A")));
        IncSC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("StartRequestCount"), 3240, 0);
        DGRBP::Connect(IncSC->GetReturnValuePin(), SetSC->FindPin(TEXT("StartRequestCount")));
        DGRBP::Exec(SetInter, SetSC);

        UK2Node_CallFunction* CallClose = DGRBP::AddSelfCall(G, TEXT("Multicast_CloseBarMenus"), 3560, 0);
        DGRBP::Exec(SetSC, CallClose);

        // Start DGR BGM on BP_DGR_JukeboxController for CurrentLevel (phase 0)
        UK2Node_VariableGet* GetJBC = DGRBP::AddVarGet(G, TEXT("JukeboxController"), 3820, 140);
        UK2Node_CallFunction* ValJBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4020, 140);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), ValJBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJBC = DGRBP::AddBranch(G, 4200, 0);
        DGRBP::Exec(CallClose, BrJBC);
        DGRBP::Connect(ValJBC->GetReturnValuePin(), BrJBC->GetConditionPin());

        UK2Node_VariableGet* GetCurLvl = DGRBP::AddVarGet(G, TEXT("CurrentLevel"), 4380, 140);
        UK2Node_CallFunction* StartBgm = DGRBP::AddCall(G, JukeboxCtrlClass, TEXT("StartRoundBGM"), 4500, -40);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), StartBgm->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCurLvl->FindPin(TEXT("CurrentLevel")), StartBgm->FindPin(TEXT("Level")));
        StartBgm->FindPin(TEXT("AlcoholPhase"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrJBC, StartBgm, UEdGraphSchema_K2::PN_Then);

        // Seat requester at counter if SeatController & RequesterPS->GetPawn() are valid
        UK2Node_VariableGet* GetSeatC = DGRBP::AddVarGet(G, TEXT("SeatController"), 4840, 160);
        UK2Node_CallFunction* ValSeatC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5040, 160);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), ValSeatC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeatC = DGRBP::AddBranch(G, 5220, 0);
        DGRBP::Exec(StartBgm, BrSeatC);
        DGRBP::Exec(BrJBC, BrSeatC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValSeatC->GetReturnValuePin(), BrSeatC->GetConditionPin());

        UK2Node_CallFunction* GetPSOwner = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 5340, 160);
        DGRBP::Connect(InPS, GetPSOwner->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastReqPC = DGRBP::AddCast(G, AController::StaticClass(), 5500, -40);
        DGRBP::Connect(GetPSOwner->GetReturnValuePin(), CastReqPC->GetCastSourcePin());
        DGRBP::Exec(BrSeatC, CastReqPC, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetReqPawn = DGRBP::AddCall(G, AController::StaticClass(), TEXT("K2_GetPawn"), 5720, 160);
        DGRBP::Connect(CastReqPC->GetCastResultPin(), GetReqPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastReqChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 5860, -40);
        DGRBP::Connect(GetReqPawn->GetReturnValuePin(), CastReqChar->GetCastSourcePin());
        DGRBP::Exec(CastReqPC, CastReqChar);

        UK2Node_CallFunction* CallSeatReq = DGRBP::AddCall(G, SeatCtrlClass, TEXT("SeatPlayerAtCounter"), 6160, -40);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), CallSeatReq->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastReqChar->GetCastResultPin(), CallSeatReq->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(CastReqChar, CallSeatReq);

        UK2Node_CallFunction* CallStartGest = DGRBP::AddCall(G, SeatCtrlClass, TEXT("Multicast_PlayDGRGesture"), 6480, -40);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), CallStartGest->FindPin(UEdGraphSchema_K2::PN_Self));
        CallStartGest->FindPin(TEXT("GestureId"))->DefaultValue = TEXT("GrabMug");
        CallStartGest->FindPin(TEXT("bShowShotGlass"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallSeatReq, CallStartGest);

        UK2Node_CallFunction* PrintStart = DGRBP::AddPrint(G, TEXT("[DGR_MOD] Round started via BarMenuPanel"), 6820, 0, false);
        DGRBP::Exec(CallStartGest, PrintStart);
        DGRBP::Exec(CastReqPC, PrintStart, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(CastReqChar, PrintStart, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrSeatC, PrintStart, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: EndRoundToSideA() (Authority: unseats player, ends active round, flips counter to Side A, unlocks BP_JukeBox) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("EndRoundToSideA"), Entry);

        UK2Node_VariableGet* GetSeatC = DGRBP::AddVarGet(G, TEXT("SeatController"), 200, 120);
        UK2Node_CallFunction* ValSeatC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 400, 120);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), ValSeatC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeatC = DGRBP::AddBranch(G, 580, 0);
        DGRBP::Exec(Entry, BrSeatC);
        DGRBP::Connect(ValSeatC->GetReturnValuePin(), BrSeatC->GetConditionPin());

        UK2Node_CallFunction* CallUnseat = DGRBP::AddCall(G, SeatCtrlClass, TEXT("UnseatCurrentPlayer"), 840, -40);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), CallUnseat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrSeatC, CallUnseat, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetActF = DGRBP::AddVarSet(G, TEXT("bRoundActive"), 1140, 0);
        SetActF->FindPin(TEXT("bRoundActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallUnseat, SetActF);
        DGRBP::Exec(BrSeatC, SetActF, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetIntT = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 1400, 0);
        SetIntT->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetActF, SetIntT);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 1640, 120);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1820, 120);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Exec(SetIntT, BrBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* FlipA = DGRBP::AddCall(G, CounterClass, TEXT("FlipToSideA"), 2260, -40);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), FlipA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBC, FlipA, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetJBC = DGRBP::AddVarGet(G, TEXT("JukeboxController"), 2500, 120);
        UK2Node_CallFunction* ValJBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2680, 120);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), ValJBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJBC = DGRBP::AddBranch(G, 2860, 0);
        DGRBP::Exec(FlipA, BrJBC);
        DGRBP::Exec(BrBC, BrJBC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValJBC->GetReturnValuePin(), BrJBC->GetConditionPin());

        UK2Node_CallFunction* StopBgm = DGRBP::AddCall(G, JukeboxCtrlClass, TEXT("StopRoundBGM"), 3120, 0);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), StopBgm->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrJBC, StopBgm, UEdGraphSchema_K2::PN_Then);
    }

    // --- Function: Server_HandleCashOutRequest(RequesterPS: APlayerState*) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleCashOutRequest"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        UK2Node_VariableGet* GetInter = DGRBP::AddVarGet(G, TEXT("bInIntermission"), 200, 120);
        UK2Node_IfThenElse* BrInter = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrInter);
        DGRBP::Connect(GetInter->FindPin(TEXT("bInIntermission")), BrInter->GetConditionPin());

        // Lookup requester's PlayerBridge in PlayerBridges
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 540, 140);
        UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 740, 140);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFind->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InPS, MapFind->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(BrInter, BrFound, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(MapFind->GetReturnValuePin(), BrFound->GetConditionPin());

        // Check per-player eligibility: bParticipatedInWonRound == true && HellCoins > 0
        UK2Node_VariableGet* GetPart = DGRBP::AddVarGet(G, TEXT("bParticipatedInWonRound"), 1180, 140, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), GetPart->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetCoins = DGRBP::AddVarGet(G, TEXT("HellCoins"), 1180, 240, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), GetCoins->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* CoinsGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1420, 240);
        DGRBP::Connect(GetCoins->FindPin(TEXT("HellCoins")), CoinsGt0->FindPin(TEXT("A")));
        CoinsGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* Eligible = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1620, 180);
        DGRBP::Connect(GetPart->FindPin(TEXT("bParticipatedInWonRound")), Eligible->FindPin(TEXT("A")));
        DGRBP::Connect(CoinsGt0->GetReturnValuePin(), Eligible->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrElig = DGRBP::AddBranch(G, 1820, 0);
        DGRBP::Exec(BrFound, BrElig, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Eligible->GetReturnValuePin(), BrElig->GetConditionPin());

        // Compute ExchangeRate(LastWonLevel, bHardMode): L1=5.5, L2=8, L3=12, L4=18, L5+=25, Hard x1.25
        UK2Node_VariableGet* GetWonLvl = DGRBP::AddVarGet(G, TEXT("LastWonLevel"), 1820, 320);
        UK2Node_VariableGet* GetHard = DGRBP::AddVarGet(G, TEXT("bHardMode"), 1820, 420);
        auto CmpL = [&](const TCHAR* Op, int32 Val, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, 2040, Y);
            DGRBP::Connect(GetWonLvl->FindPin(TEXT("LastWonLevel")), N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return N->GetReturnValuePin();
        };
        UEdGraphPin* Ge5 = CmpL(TEXT("GreaterEqual_IntInt"), 5, 220);
        UEdGraphPin* Eq4 = CmpL(TEXT("EqualEqual_IntInt"), 4, 300);
        UEdGraphPin* Eq3 = CmpL(TEXT("EqualEqual_IntInt"), 3, 380);
        UEdGraphPin* Eq2 = CmpL(TEXT("EqualEqual_IntInt"), 2, 460);

        UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2280, 460);
        S2->FindPin(TEXT("A"))->DefaultValue = TEXT("8.0");
        S2->FindPin(TEXT("B"))->DefaultValue = TEXT("5.5");
        DGRBP::Connect(Eq2, S2->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2480, 380);
        S3->FindPin(TEXT("A"))->DefaultValue = TEXT("12.0");
        DGRBP::Connect(S2->GetReturnValuePin(), S3->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3, S3->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2680, 300);
        S4->FindPin(TEXT("A"))->DefaultValue = TEXT("18.0");
        DGRBP::Connect(S3->GetReturnValuePin(), S4->FindPin(TEXT("B")));
        DGRBP::Connect(Eq4, S4->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S5 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2880, 220);
        S5->FindPin(TEXT("A"))->DefaultValue = TEXT("25.0");
        DGRBP::Connect(S4->GetReturnValuePin(), S5->FindPin(TEXT("B")));
        DGRBP::Connect(Ge5, S5->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* HMult = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2880, 400);
        HMult->FindPin(TEXT("A"))->DefaultValue = TEXT("1.25");
        HMult->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(GetHard->FindPin(TEXT("bHardMode")), HMult->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* RateF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3100, 280);
        DGRBP::Connect(S5->GetReturnValuePin(), RateF->FindPin(TEXT("A")));
        DGRBP::Connect(HMult->GetReturnValuePin(), RateF->FindPin(TEXT("B")));

        UK2Node_CallFunction* CoinsF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 3100, 180);
        DGRBP::Connect(GetCoins->FindPin(TEXT("HellCoins")), CoinsF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RawPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3300, 220);
        DGRBP::Connect(CoinsF->GetReturnValuePin(), RawPay->FindPin(TEXT("A")));
        DGRBP::Connect(RateF->GetReturnValuePin(), RawPay->FindPin(TEXT("B")));
        UK2Node_CallFunction* FloorPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 3480, 220);
        DGRBP::Connect(RawPay->GetReturnValuePin(), FloorPay->FindPin(TEXT("A")));

        // Apply per-player payout & reset HellCoins=0, bHasPaidEntry=false, bParticipatedInWonRound=false
        UK2Node_VariableSet* SetPay = DGRBP::AddVarSet(G, TEXT("LastCashOutPayout"), 2160, 0, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), SetPay->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FloorPay->GetReturnValuePin(), SetPay->FindPin(TEXT("LastCashOutPayout")));
        DGRBP::Exec(BrElig, SetPay, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ZeroCoins = DGRBP::AddVarSet(G, TEXT("HellCoins"), 2460, 0, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), ZeroCoins->FindPin(UEdGraphSchema_K2::PN_Self));
        ZeroCoins->FindPin(TEXT("HellCoins"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetPay, ZeroCoins);

        UK2Node_VariableSet* ClrPaid = DGRBP::AddVarSet(G, TEXT("bHasPaidEntry"), 2760, 0, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), ClrPaid->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrPaid->FindPin(TEXT("bHasPaidEntry"))->DefaultValue = TEXT("false");
        DGRBP::Exec(ZeroCoins, ClrPaid);

        UK2Node_VariableSet* ClrPart = DGRBP::AddVarSet(G, TEXT("bParticipatedInWonRound"), 3060, 0, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), ClrPart->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrPart->FindPin(TEXT("bParticipatedInWonRound"))->DefaultValue = TEXT("false");
        DGRBP::Exec(ClrPaid, ClrPart);

        UK2Node_VariableGet* GetCC = DGRBP::AddVarGet(G, TEXT("CashOutRequestCount"), 3340, 120);
        UK2Node_CallFunction* IncCC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3500, 120);
        DGRBP::Connect(GetCC->FindPin(TEXT("CashOutRequestCount")), IncCC->FindPin(TEXT("A")));
        IncCC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCC = DGRBP::AddVarSet(G, TEXT("CashOutRequestCount"), 3420, 0);
        DGRBP::Connect(IncCC->GetReturnValuePin(), SetCC->FindPin(TEXT("CashOutRequestCount")));
        DGRBP::Exec(ClrPart, SetCC);

        UK2Node_CallFunction* CallRefClient = DGRBP::AddCall(G, BridgeClass, TEXT("Client_RefreshBarMenuPanel"), 3740, 0);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), CallRefClient->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetCC, CallRefClient);

        UK2Node_CallFunction* PrintCash = DGRBP::AddPrint(G, TEXT("[DGR_MOD] CashOut request processed"), 4060, 0, false);
        DGRBP::Exec(CallRefClient, PrintCash);
    }

    return DGRBP::CompileAndSaveBlueprint(GMBP, OutErr);
}

bool ExtendPlayerBridgeForSession5(UBlueprint* BridgeBP, UBlueprint* GMBP,
                                   UWidgetBlueprint* BarMenuPanelWBP, UWidgetBlueprint* BarOrderMenuStub,
                                   FString& OutErr) {
    if (!BridgeBP || !GMBP || !BarMenuPanelWBP || !BarOrderMenuStub) {
        OutErr = TEXT("Null Blueprint passed to ExtendPlayerBridgeForSession5");
        return false;
    }

    UClass* GMClass = GMBP->GeneratedClass;
    UClass* PanelClass = BarMenuPanelWBP->GeneratedClass;
    UClass* OrderMenuClass = BarOrderMenuStub->GeneratedClass;

    DGRBP::AddVariable(BridgeBP, TEXT("InjectedBarMenuPanel"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, PanelClass));
    DGRBP::AddVariable(BridgeBP, TEXT("BarMenuInjectionCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BridgeBP, TEXT("bWindowManagerBound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BridgeBP);

    // RPCs & WindowManager event
    UK2Node_CustomEvent* EvReqStart = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RequestStartOrContinueGame"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 950);
    UEdGraphPin* ReqHardPin = DGRBP::AddCustomEventParam(
        EvReqStart, TEXT("bRequestedHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

    UK2Node_CustomEvent* EvReqCash = DGRBP::AddCustomEvent(
        EG, TEXT("Server_RequestCashOut"), FUNC_Net | FUNC_NetServer | FUNC_NetReliable, 0, 1300);

    // Find pre-declared Client_ShowBarMenuNotice & Client_RefreshBarMenuPanel custom events
    UK2Node_CustomEvent* EvClientNotice = nullptr;
    UK2Node_CustomEvent* EvClientRefresh = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CustomEvent* CE = Cast<UK2Node_CustomEvent>(N)) {
            if (CE->CustomFunctionName == TEXT("Client_ShowBarMenuNotice")) {
                EvClientNotice = CE;
            } else if (CE->CustomFunctionName == TEXT("Client_RefreshBarMenuPanel")) {
                EvClientRefresh = CE;
            }
        }
    }
    UEdGraphPin* NoticePin = EvClientNotice ? EvClientNotice->FindPin(TEXT("Notice")) : nullptr;
    if (!EvClientNotice || !NoticePin || !EvClientRefresh) {
        OutErr = TEXT("Pre-declared Client_ShowBarMenuNotice or Client_RefreshBarMenuPanel not found on BP_DGR_PlayerBridge");
        return false;
    }

    UK2Node_CustomEvent* EvWinOpened = DGRBP::AddCustomEvent(EG, TEXT("HandleFirstWindowOpened"), 0, 0, 1800);
    UK2Node_CustomEvent* EvTryInject = DGRBP::AddCustomEvent(EG, TEXT("TryInjectBarMenuPanel"), 0, 0, 1950);
    UK2Node_CustomEvent* EvBindWM = DGRBP::AddCustomEvent(EG, TEXT("BindWindowManagerForBarMenu"), 0, 0, 2500);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BridgeBP);

    // HandleFirstWindowOpened -> TryInjectBarMenuPanel immediately + 0.05s next-frame timer (in case OnFirstWindowOpened fires before WindowStack push)
    {
        UK2Node_CallFunction* CallNow = DGRBP::AddSelfCall(EG, TEXT("TryInjectBarMenuPanel"), 320, 1800);
        DGRBP::Exec(EvWinOpened, CallNow);
        UK2Node_CallFunction* TimerInj = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 620, 1800);
        TimerInj->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TryInjectBarMenuPanel");
        TimerInj->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.05");
        TimerInj->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallNow, TimerInj);
    }

    // Wire TryInitLocalClient's ClearTryTimer -> BindWindowManagerForBarMenu (runs once on local client)
    UK2Node_CallFunction* ClearTryTimer = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
            if (Call->FunctionReference.GetMemberName() == TEXT("K2_ClearTimer")) {
                if (UEdGraphPin* FnPin = Call->FindPin(TEXT("FunctionName"))) {
                    if (FnPin->DefaultValue == TEXT("TryInitLocalClient")) {
                        ClearTryTimer = Call;
                        break;
                    }
                }
            }
        }
    }
    if (ClearTryTimer) {
        UEdGraphPin* OldThen = ClearTryTimer->FindPin(UEdGraphSchema_K2::PN_Then);
        UEdGraphPin* OldTarget = (OldThen && OldThen->LinkedTo.Num() > 0) ? OldThen->LinkedTo[0] : nullptr;
        if (OldThen && OldTarget) {
            OldThen->BreakAllPinLinks();
            UK2Node_CallFunction* CallBindWM = DGRBP::AddSelfCall(EG, TEXT("BindWindowManagerForBarMenu"), 1680, -140);
            DGRBP::Connect(OldThen, CallBindWM->FindPin(UEdGraphSchema_K2::PN_Execute));
            DGRBP::Connect(CallBindWM->FindPin(UEdGraphSchema_K2::PN_Then), OldTarget);
        }
    }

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

    // Body: TryInjectBarMenuPanel -> Cast<UI_Bar_OrderMenu>(GetCurrentWindow) -> MENU_SpaceRigTemplate->GetParent()->Cast<UCanvasPanel> -> AddChildToCanvas(W_DGR_BarMenuPanel)
    {
        UK2Node_CallFunction* GetWM = DGRBP::AddCall(EG, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 240, 2060);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 480, 2060);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrWM = DGRBP::AddBranch(EG, 680, 1950);
        DGRBP::Exec(EvTryInject, BrWM);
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
        SetAnch->FindPin(TEXT("InAnchors"))->DefaultValue = TEXT("(Minimum=(X=1.0,Y=0.0),Maximum=(X=1.0,Y=0.0))");
        DGRBP::Exec(SetAuto, SetAnch);

        UK2Node_CallFunction* SetAlign = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetAlignment"), 5380, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetAlign->FindPin(UEdGraphSchema_K2::PN_Self));
        SetAlign->FindPin(TEXT("InAlignment"))->DefaultValue = TEXT("(X=1.0,Y=0.0)");
        DGRBP::Exec(SetAnch, SetAlign);

        UK2Node_CallFunction* SetPos = DGRBP::AddCall(EG, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"), 5600, 1950);
        DGRBP::Connect(AddChild->GetReturnValuePin(), SetPos->FindPin(UEdGraphSchema_K2::PN_Self));
        SetPos->FindPin(TEXT("InPosition"))->DefaultValue = TEXT("(X=-40.0,Y=140.0)");
        DGRBP::Exec(SetAlign, SetPos);

        UK2Node_VariableGet* GetIC = DGRBP::AddVarGet(EG, TEXT("BarMenuInjectionCount"), 5800, 2100);
        UK2Node_CallFunction* IncIC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5980, 2100);
        DGRBP::Connect(GetIC->FindPin(TEXT("BarMenuInjectionCount")), IncIC->FindPin(TEXT("A")));
        IncIC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIC = DGRBP::AddVarSet(EG, TEXT("BarMenuInjectionCount"), 5880, 1950);
        DGRBP::Connect(IncIC->GetReturnValuePin(), SetIC->FindPin(TEXT("BarMenuInjectionCount")));
        DGRBP::Exec(SetPos, SetIC);

        // Merge -> Client_RefreshBarMenuPanel (updates panel from live GameManager & PlayerBridge state)
        UK2Node_CallFunction* CallRefFn = DGRBP::AddSelfCall(EG, TEXT("Client_RefreshBarMenuPanel"), 6200, 1950);
        DGRBP::Exec(BrAlready, CallRefFn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetIC, CallRefFn);
    }

    // Body: Client_RefreshBarMenuPanel() -> if IsValid(InjectedBarMenuPanel) -> RefreshFromGameState(...)
    {
        UK2Node_VariableGet* GetCurP = DGRBP::AddVarGet(EG, TEXT("InjectedBarMenuPanel"), 280, 2940);
        UK2Node_CallFunction* ValP = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 480, 2940);
        DGRBP::Connect(GetCurP->FindPin(TEXT("InjectedBarMenuPanel")), ValP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(EG, 680, 2820);
        DGRBP::Exec(EvClientRefresh, BrP);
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

    // Wire OnRep_HellCoins & OnRep_bParticipatedInWonRound -> Client_RefreshBarMenuPanel (eliminates RPC-before-property-replication race on remote clients)
    for (const TCHAR* RepFn : { TEXT("OnRep_HellCoins"), TEXT("OnRep_bParticipatedInWonRound") }) {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::FindFunctionGraph(BridgeBP, RepFn, RepEntry);
        if (RepG && RepEntry) {
            UK2Node_CallFunction* CallRef = DGRBP::AddSelfCall(RepG, TEXT("Client_RefreshBarMenuPanel"), 280, 0);
            DGRBP::Exec(RepEntry, CallRef);
        }
    }

    return DGRBP::CompileAndSaveBlueprint(BridgeBP, OutErr);
}

} // namespace

UDGRBuildSession5Commandlet::UDGRBuildSession5Commandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRBuildSession5Commandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRSession5, Display, TEXT("=== DGRBuildSession5Commandlet START ==="));

    // 1. Run Session 4 builder first so all Session 4 blueprints are freshly compiled & intact
    UDGRBuildSession4Commandlet* S4 = NewObject<UDGRBuildSession4Commandlet>();
    if (!S4 || S4->Main(Params) != 0) {
        UE_LOG(LogDGRSession5, Error, TEXT("Session 4 base build failed"));
        return 1;
    }

    FString Err;

    // 2. Ensure vanilla Blueprint stubs exist (not packaged into .pak)
    UBlueprint* DrinksBoxStub = DGRStubs::GetOrCreateDrinksBoxStub(Err);
    if (!DrinksBoxStub) {
        UE_LOG(LogDGRSession5, Error, TEXT("GetOrCreateDrinksBoxStub failed: %s"), *Err);
        return 1;
    }
    UBlueprint* BartenderStub = DGRStubs::GetOrCreateBartenderStub(Err);
    if (!BartenderStub) {
        UE_LOG(LogDGRSession5, Error, TEXT("GetOrCreateBartenderStub failed: %s"), *Err);
        return 1;
    }
    UWidgetBlueprint* BarOrderMenuStub = DGRStubs::GetOrCreateBarOrderMenuStub(Err);
    if (!BarOrderMenuStub) {
        UE_LOG(LogDGRSession5, Error, TEXT("GetOrCreateBarOrderMenuStub failed: %s"), *Err);
        return 1;
    }
    UBlueprint* JukeboxStub = DGRStubs::GetOrCreateJukeboxStub(Err);
    if (!JukeboxStub) {
        UE_LOG(LogDGRSession5, Error, TEXT("GetOrCreateJukeboxStub failed: %s"), *Err);
        return 1;
    }

    // 3. Build BP_DGR_BeerTaps, BP_DGR_BarCounter, BP_DGR_JukeboxController, W_DGR_BarMenuPanel skeleton
    UBlueprint* BeerTapsBP = DGRBarCounter::BuildBeerTaps(DrinksBoxStub, Err);
    if (!BeerTapsBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildBeerTaps failed: %s"), *Err);
        return 1;
    }
    UBlueprint* BarCounterBP = DGRBarCounter::BuildBarCounter(BeerTapsBP, DrinksBoxStub, BartenderStub, Err);
    if (!BarCounterBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildBarCounter failed: %s"), *Err);
        return 1;
    }
    UBlueprint* JukeboxCtrlBP = DGRJukebox::BuildJukeboxController(JukeboxStub, Err);
    if (!JukeboxCtrlBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildJukeboxController failed: %s"), *Err);
        return 1;
    }
    UBlueprint* ShotGlassBP = DGRSeatHands::BuildShotGlassItemBlueprint(Err);
    if (!ShotGlassBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildShotGlassItemBlueprint failed: %s"), *Err);
        return 1;
    }
    UBlueprint* SeatCtrlBP = DGRSeatHands::BuildSeatControllerBlueprint(ShotGlassBP, Err);
    if (!SeatCtrlBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildSeatControllerBlueprint failed: %s"), *Err);
        return 1;
    }
    UWidgetBlueprint* BarMenuPanelWBP = DGRBarMenu::BuildBarMenuPanelSkeleton(Err);
    if (!BarMenuPanelWBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("BuildBarMenuPanelSkeleton failed: %s"), *Err);
        return 1;
    }

    // 4. Load BP_DGR_GameManager and BP_DGR_PlayerBridge
    UBlueprint* GameManagerBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager"));
    UBlueprint* PlayerBridgeBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge"));
    if (!GameManagerBP || !PlayerBridgeBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("Failed to load BP_DGR_GameManager or BP_DGR_PlayerBridge"));
        return 1;
    }

    // Pre-declare Client_ShowBarMenuNotice & owner-replicated economy fields (RepNotify) on PlayerBridge to break GM <-> Bridge cycle cleanly
    {
        DGRBP::AddVariable(PlayerBridgeBP, TEXT("HellCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
        DGRBP::AddVariable(PlayerBridgeBP, TEXT("bParticipatedInWonRound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
        DGRBP::AddVariable(PlayerBridgeBP, TEXT("bHasPaidEntry"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
        DGRBP::AddVariable(PlayerBridgeBP, TEXT("LastCashOutPayout"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
        UEdGraph* BridgeEG = FBlueprintEditorUtils::FindEventGraph(PlayerBridgeBP);
        UK2Node_CustomEvent* EvNoticeDecl = DGRBP::AddCustomEvent(
            BridgeEG, TEXT("Client_ShowBarMenuNotice"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 1600);
        DGRBP::AddCustomEventParam(EvNoticeDecl, TEXT("Notice"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
        DGRBP::AddCustomEvent(
            BridgeEG, TEXT("Client_RefreshBarMenuPanel"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 2820);
        if (!DGRBP::CompileAndSaveBlueprint(PlayerBridgeBP, Err)) {
            UE_LOG(LogDGRSession5, Error, TEXT("Pre-declare Client_ShowBarMenuNotice failed: %s"), *Err);
            return 1;
        }
    }

    if (!ExtendGameManagerForSession5(GameManagerBP, BarCounterBP, JukeboxCtrlBP, SeatCtrlBP, PlayerBridgeBP, Err)) {
        UE_LOG(LogDGRSession5, Error, TEXT("ExtendGameManagerForSession5 failed: %s"), *Err);
        return 1;
    }

    if (!ExtendPlayerBridgeForSession5(PlayerBridgeBP, GameManagerBP, BarMenuPanelWBP, BarOrderMenuStub, Err)) {
        UE_LOG(LogDGRSession5, Error, TEXT("ExtendPlayerBridgeForSession5 failed: %s"), *Err);
        return 1;
    }

    if (!DGRBarMenu::FinalizeBarMenuPanel(BarMenuPanelWBP, PlayerBridgeBP, Err)) {
        UE_LOG(LogDGRSession5, Error, TEXT("FinalizeBarMenuPanel failed: %s"), *Err);
        return 1;
    }

    UE_LOG(LogDGRSession5, Display,
           TEXT("DGR_BUILD_SESSION5_PASS: built BP_DGR_BeerTaps, BP_DGR_BarCounter, W_DGR_BarMenuPanel and extended GameManager/PlayerBridge"));
    return 0;
}
