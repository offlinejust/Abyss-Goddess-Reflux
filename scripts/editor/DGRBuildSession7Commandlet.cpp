#include "DGRBuildSession7Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildIntoxicationComponent.h"
#include "DGRBuildPassedOutManager.h"
#include "DGRBuildPassedOutState.h"
#include "DGRBuildSession6Commandlet.h"
#include "DGRBuildSession7Stubs.h"
#include "DGRBuildSession7Systems.h"

#include "FindInBlueprintManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession7, Log, All);

namespace {

bool ExtendSeatControllerForIntoxication(UBlueprint* SeatBP, UBlueprint* IntoxBP, FString& OutErr) {
    if (!SeatBP || !IntoxBP || !IntoxBP->GeneratedClass) {
        OutErr = TEXT("Null SeatController or IntoxicationComponent BP");
        return false;
    }
    UClass* IntoxClass = IntoxBP->GeneratedClass;

    // 1. Hook SeatPlayerAtCounter: right before L_Success = true, call SetDGRCounterMode(true) on TargetChar->IntoxicationComponent
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(SeatBP, TEXT("SeatPlayerAtCounter"), Entry);
        if (!G || !Entry) {
            OutErr = TEXT("SeatPlayerAtCounter graph missing");
            return false;
        }
        UEdGraphPin* InChar = Entry->FindPin(TEXT("TargetChar"));
        UK2Node_VariableSet* SetOkNode = nullptr;
        for (UEdGraphNode* N : G->Nodes) {
            if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
                if (VS->GetVarName() == TEXT("L_Success")) {
                    SetOkNode = VS;
                    break;
                }
            }
        }
        if (!InChar || !SetOkNode) {
            OutErr = TEXT("Could not find TargetChar or L_Success in SeatPlayerAtCounter");
            return false;
        }

        // Redirect incoming exec pins of SetOkNode to our Cast<BP_IntoxicationComponent> -> SetDGRCounterMode(true) -> SetOkNode
        UEdGraphPin* SetOkExec = SetOkNode->FindPin(UEdGraphSchema_K2::PN_Execute);
        TArray<UEdGraphPin*> PrevPins = SetOkExec->LinkedTo;
        SetOkExec->BreakAllPinLinks();

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 4680, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 4760, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());

        UK2Node_CallFunction* SetMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 5040, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), SetMode->FindPin(UEdGraphSchema_K2::PN_Self));
        SetMode->FindPin(TEXT("bInAtCounter"))->DefaultValue = TEXT("true");

        for (UEdGraphPin* P : PrevPins) {
            DGRBP::Connect(P, CastIntox->FindPin(UEdGraphSchema_K2::PN_Execute));
        }
        DGRBP::Exec(CastIntox, SetMode);
        DGRBP::Exec(SetMode, SetOkNode);
        DGRBP::Exec(CastIntox, SetOkNode, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 2. Hook UnseatCurrentPlayer: right after ChangeState(Walking), call SetDGRCounterMode(false) on SeatedCharacter->IntoxicationComponent
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::FindFunctionGraph(SeatBP, TEXT("UnseatCurrentPlayer"), Entry);
        if (!G || !Entry) {
            OutErr = TEXT("UnseatCurrentPlayer graph missing");
            return false;
        }
        UK2Node_CallFunction* SetWalkNode = nullptr;
        for (UEdGraphNode* N : G->Nodes) {
            if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N)) {
                if (Call->FunctionReference.GetMemberName() == TEXT("ChangeState")) {
                    SetWalkNode = Call;
                    break;
                }
            }
        }
        if (!SetWalkNode) {
            OutErr = TEXT("Could not find ChangeState in UnseatCurrentPlayer");
            return false;
        }

        UEdGraphPin* WalkThen = SetWalkNode->FindPin(UEdGraphSchema_K2::PN_Then);
        TArray<UEdGraphPin*> NextPins = WalkThen->LinkedTo;
        WalkThen->BreakAllPinLinks();

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 2760, 140);
        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2940, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("SeatedCharacter")), GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 2900, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());

        UK2Node_CallFunction* SetMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 3180, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), SetMode->FindPin(UEdGraphSchema_K2::PN_Self));
        SetMode->FindPin(TEXT("bInAtCounter"))->DefaultValue = TEXT("false");

        DGRBP::Exec(SetWalkNode, CastIntox);
        DGRBP::Exec(CastIntox, SetMode);
        for (UEdGraphPin* P : NextPins) {
            DGRBP::Connect(SetMode->FindPin(UEdGraphSchema_K2::PN_Then), P);
            DGRBP::Connect(CastIntox->FindPin(UEdGraphSchema_K2::PN_CastFailed), P);
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(SeatBP, OutErr)) return false;
    return true;
}

bool ExtendGameManagerForIntoxication(UBlueprint* GMBP, UBlueprint* IntoxBP, FString& OutErr) {
    if (!GMBP || !IntoxBP || !IntoxBP->GeneratedClass) {
        OutErr = TEXT("Null GameManager or IntoxicationComponent BP");
        return false;
    }
    UClass* IntoxClass = IntoxBP->GeneratedClass;

    // 1. SyncPlayerIntoxication(TargetChar, CurrentAlcohol, AlcoholMax, bIsBust) -> int32 AppliedTargetPct
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SyncPlayerIntoxication"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBust = Entry->CreateUserDefinedPin(TEXT("bIsBust"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Pct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1280, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutPct = Res->CreateUserDefinedPin(TEXT("AppliedTargetPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLPct = DGRBP::AddLocalVarGet(G, G, TEXT("L_Pct"), 1060, 120);
        DGRBP::Connect(GetLPct->FindPin(TEXT("L_Pct")), OutPct);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 140);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallSync = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 860, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallSync->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAlc, CallSync->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallSync->FindPin(TEXT("AlcoholMax")));
        DGRBP::Connect(InBust, CallSync->FindPin(TEXT("bIsBust")));

        UK2Node_VariableSet* SetLPct = DGRBP::AddLocalVarSet(G, G, TEXT("L_Pct"), 1100, -40);
        DGRBP::Connect(CallSync->FindPin(TEXT("AppliedTargetPct")), SetLPct->FindPin(TEXT("L_Pct")));

        DGRBP::Exec(CastIntox, CallSync);
        DGRBP::Exec(CallSync, SetLPct);
        DGRBP::Exec(SetLPct, Res);
    }

    // 2. SetPlayerCounterIntoxicationMode(TargetChar, bAtCounter)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerCounterIntoxicationMode"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAtC = Entry->CreateUserDefinedPin(TEXT("bAtCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 860, 0);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallMode->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAtC, CallMode->FindPin(TEXT("bInAtCounter")));
        DGRBP::Exec(CastIntox, CallMode);
    }

    // 3. PullCurrentAlcoholFromDRG(TargetChar, AlcoholMax) -> int32 CurrentAlcohol
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PullCurrentAlcoholFromDRG"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Alc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1180, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLAlc = DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc"), 960, 120);
        DGRBP::Connect(GetLAlc->FindPin(TEXT("L_Alc")), OutAlc);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallCalc = DGRBP::AddCall(G, IntoxClass, TEXT("CalcSyncedCurrentAlcohol"), 840, 100);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallCalc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InMax, CallCalc->FindPin(TEXT("AlcoholMax")));

        UK2Node_VariableSet* SetLAlc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Alc"), 960, -40);
        DGRBP::Connect(CallCalc->FindPin(TEXT("CurrentAlcohol")), SetLAlc->FindPin(TEXT("L_Alc")));
        DGRBP::Exec(CastIntox, SetLAlc);
        DGRBP::Exec(SetLAlc, Res);
    }

    // 4. ApplyNonCombatAlcoholMaxReduction(TargetChar, CurrentAlcohol, NewAlcoholMax) -> int32 ClampedAlcohol
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ApplyNonCombatAlcoholMaxReduction"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("NewAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Clamped"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1520, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutClmp = Res->CreateUserDefinedPin(TEXT("ClampedAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLClmp = DGRBP::AddLocalVarGet(G, G, TEXT("L_Clamped"), 1300, 120);
        DGRBP::Connect(GetLClmp->FindPin(TEXT("L_Clamped")), OutClmp);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallClamp = DGRBP::AddCall(G, IntoxClass, TEXT("ClampNonCombatAlcoholReduction"), 840, 140);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallClamp->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAlc, CallClamp->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallClamp->FindPin(TEXT("NewAlcoholMax")));

        UK2Node_VariableSet* SetLClmp = DGRBP::AddLocalVarSet(G, G, TEXT("L_Clamped"), 920, -40);
        DGRBP::Connect(CallClamp->FindPin(TEXT("ClampedAlcohol")), SetLClmp->FindPin(TEXT("L_Clamped")));

        UK2Node_CallFunction* CallSync = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 1200, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallSync->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CallClamp->FindPin(TEXT("ClampedAlcohol")), CallSync->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallSync->FindPin(TEXT("AlcoholMax")));
        CallSync->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

        DGRBP::Exec(CastIntox, SetLClmp);
        DGRBP::Exec(SetLClmp, CallSync);
        DGRBP::Exec(CallSync, Res);
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    return true;
}

bool ExtendSeatControllerForPassedOut(UBlueprint* SeatBP, UBlueprint* GameManagerBP, FString& OutErr) {
    if (!SeatBP || !GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("Null SeatController or GameManager BP");
        return false;
    }
    UClass* GMClass = GameManagerBP->GeneratedClass;

    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* G = DGRBP::FindFunctionGraph(SeatBP, TEXT("SeatPlayerAtCounter"), Entry);
    if (!G || !Entry) {
        OutErr = TEXT("SeatPlayerAtCounter graph missing");
        return false;
    }
    UEdGraphPin* InChar = Entry->FindPin(TEXT("TargetChar"));
    UK2Node_VariableSet* SetOkNode = nullptr;
    for (UEdGraphNode* N : G->Nodes) {
        if (UK2Node_VariableSet* VS = Cast<UK2Node_VariableSet>(N)) {
            if (VS->GetVarName() == TEXT("L_Success")) {
                SetOkNode = VS;
                break;
            }
        }
    }
    if (!InChar || !SetOkNode) {
        OutErr = TEXT("Could not find TargetChar or L_Success in SeatPlayerAtCounter");
        return false;
    }

    UEdGraphPin* SetOkExec = SetOkNode->FindPin(UEdGraphSchema_K2::PN_Execute);
    TArray<UEdGraphPin*> PrevPins = SetOkExec->LinkedTo;
    SetOkExec->BreakAllPinLinks();

    UK2Node_CallFunction* GetGM = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 5280, 0);
    GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
    UK2Node_DynamicCast* CastGM = DGRBP::AddCast(G, GMClass, 5580, 0);
    DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

    UK2Node_CallFunction* CallSeated = DGRBP::AddCall(G, GMClass, TEXT("OnPlayerSeatedAtCounter"), 5880, -40);
    DGRBP::Connect(CastGM->GetCastResultPin(), CallSeated->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(InChar, CallSeated->FindPin(TEXT("SeatedChar")));

    for (UEdGraphPin* P : PrevPins) {
        DGRBP::Connect(P, GetGM->FindPin(UEdGraphSchema_K2::PN_Execute));
    }
    DGRBP::Exec(GetGM, CastGM);
    DGRBP::Exec(CastGM, CallSeated);
    DGRBP::Exec(CallSeated, SetOkNode);
    DGRBP::Exec(CastGM, SetOkNode, UEdGraphSchema_K2::PN_CastFailed);

    if (!DGRBP::CompileAndSaveBlueprint(SeatBP, OutErr)) return false;
    return true;
}

} // namespace

UDGRBuildSession7Commandlet::UDGRBuildSession7Commandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRBuildSession7Commandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRSession7, Display, TEXT("=== DGR Session 7 Blueprint Builder ==="));

    // 1. Build fresh Session 4 + 5 + 6 base
    UDGRBuildSession6Commandlet* S6 = NewObject<UDGRBuildSession6Commandlet>();
    if (!S6 || S6->Main(Params) != 0) {
        UE_LOG(LogDGRSession7, Error, TEXT("Session 6 base build failed"));
        return 1;
    }

    FString Err;
    UBlueprint* IntoxBP = DGRIntox::BuildIntoxicationComponentBlueprint(Err);
    if (!IntoxBP) {
        UE_LOG(LogDGRSession7, Error, TEXT("BuildIntoxicationComponentBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession7, Display, TEXT("Built and compiled: %s"), *IntoxBP->GetPathName());

    UBlueprint* SeatBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController"));
    UBlueprint* GameManagerBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager"));
    if (!SeatBP || !GameManagerBP) {
        UE_LOG(LogDGRSession7, Error, TEXT("Failed to load SeatController or GameManager"));
        return 1;
    }

    if (!ExtendSeatControllerForIntoxication(SeatBP, IntoxBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendSeatControllerForIntoxication failed: %s"), *Err);
        return 1;
    }

    if (!ExtendGameManagerForIntoxication(GameManagerBP, IntoxBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendGameManagerForIntoxication failed: %s"), *Err);
        return 1;
    }

    // 2. v0.15.0: Pre-declare PassedOut hooks on GameManager, build native BP_PassedOut, wire GameManager PassedOut logic
    if (!DGRPassedOutMgr::PreDeclarePassedOutHooksOnGameManager(GameManagerBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("PreDeclarePassedOutHooksOnGameManager failed: %s"), *Err);
        return 1;
    }

    UBlueprint* PassedOutBP = DGRPassedOut::BuildPassedOutBlueprint(GameManagerBP, Err);
    if (!PassedOutBP) {
        UE_LOG(LogDGRSession7, Error, TEXT("BuildPassedOutBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession7, Display, TEXT("Built and compiled: %s"), *PassedOutBP->GetPathName());

    if (!DGRPassedOutMgr::ExtendGameManagerForPassedOut(GameManagerBP, IntoxBP, PassedOutBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendGameManagerForPassedOut failed: %s"), *Err);
        return 1;
    }

    if (!ExtendSeatControllerForPassedOut(SeatBP, GameManagerBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendSeatControllerForPassedOut failed: %s"), *Err);
        return 1;
    }

    // 3. v0.16.0: Femme idle sobering, Iron Will, 3rd Cool Off, Surrender, Stop Game, full TriggerRunDefeat run-vs-meta reset
    UBlueprint* BattleMathBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.BPFL_DGR_BattleMath"));
    UBlueprint* BattleCoreBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore"));
    UBlueprint* DeckRulesBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules"));
    UBlueprint* BridgeBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge"));
    if (!BattleMathBP || !BattleCoreBP || !DeckRulesBP || !BridgeBP) {
        UE_LOG(LogDGRSession7, Error, TEXT("Failed to load Session 6/4 Blueprints for Session 7 systems"));
        return 1;
    }

    if (!DGRSession7Systems::ExtendGameManagerForSession7Systems(
            GameManagerBP, BattleMathBP, BattleCoreBP, DeckRulesBP, SeatBP, IntoxBP, PassedOutBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendGameManagerForSession7Systems failed: %s"), *Err);
        return 1;
    }

    if (!DGRSession7Systems::ExtendPlayerBridgeForSession7(BridgeBP, GameManagerBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("ExtendPlayerBridgeForSession7 failed: %s"), *Err);
        return 1;
    }

    UWidgetBlueprint* IronWillHUD = DGRSession7Systems::BuildIronWillHUDWidget(BridgeBP, Err);
    if (!IronWillHUD) {
        UE_LOG(LogDGRSession7, Error, TEXT("BuildIronWillHUDWidget failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession7, Display, TEXT("Built and compiled: %s"), *IronWillHUD->GetPathName());

    UWidgetBlueprint* SurrenderHUD = DGRSession7Systems::BuildSurrenderHUDWidget(BridgeBP, Err);
    if (!SurrenderHUD) {
        UE_LOG(LogDGRSession7, Error, TEXT("BuildSurrenderHUDWidget failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession7, Display, TEXT("Built and compiled: %s"), *SurrenderHUD->GetPathName());

    if (!DGRSession7Systems::WirePlayerBridgeSession7HUDs(BridgeBP, GameManagerBP, IronWillHUD, SurrenderHUD, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("WirePlayerBridgeSession7HUDs failed: %s"), *Err);
        return 1;
    }

    if (!DGRSession7Systems::HookBattleCoreForSession7(BattleCoreBP, GameManagerBP, Err)) {
        UE_LOG(LogDGRSession7, Error, TEXT("HookBattleCoreForSession7 failed: %s"), *Err);
        return 1;
    }

    UE_LOG(LogDGRSession7, Display, TEXT("=== DGR Session 7 Builder SUCCEEDED ==="));
    return 0;
}
