#include "DGRBuildSession5Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBarCounter.h"
#include "DGRBuildSession4Commandlet.h"
#include "DGRBuildSession5Stubs.h"

#include "FindInBlueprintManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession5, Log, All);

namespace {

bool ExtendGameManagerForSession5(UBlueprint* GMBP, UBlueprint* BarCounterBP, FString& OutErr) {
    if (!GMBP || !BarCounterBP) {
        OutErr = TEXT("Null Blueprint passed to ExtendGameManagerForSession5");
        return false;
    }

    UClass* CounterClass = BarCounterBP->GeneratedClass;
    DGRBP::AddVariable(GMBP, TEXT("BarCounter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CounterClass), TEXT(""), true, false);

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

    // Custom event InitSession5Systems (runs on Authority immediately after Session 4 BeginPlay init)
    UK2Node_CustomEvent* EvInitS5 = DGRBP::AddCustomEvent(EG, TEXT("InitSession5Systems"), 0, 0, 3200);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Wire PrintReady -> InitSession5Systems
    UK2Node_CallFunction* CallInitS5 = DGRBP::AddSelfCall(EG, TEXT("InitSession5Systems"), 2900, 0);
    DGRBP::Exec(PrintReady, CallInitS5);

    // Body of InitSession5Systems: Spawn BP_DGR_BarCounter at exact SM_Bar_2 transform (2312.6, -693.6, -687.6), Yaw=-180
    UK2Node_SpawnActorFromClass* SpawnCounter = DGRBP::AddSpawnActor(
        EG, CounterClass, 340, 3200, FVector(2312.6f, -693.6f, -687.6f), FRotator(0.0f, -180.0f, 0.0f));
    DGRBP::Exec(EvInitS5, SpawnCounter);

    UK2Node_VariableSet* SetCounter = DGRBP::AddVarSet(EG, TEXT("BarCounter"), 680, 3200);
    DGRBP::Connect(SpawnCounter->GetResultPin(), SetCounter->FindPin(TEXT("BarCounter")));
    DGRBP::Exec(SpawnCounter, SetCounter);

    UK2Node_CallFunction* PrintS5 = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] Session 5 BarCounter spawned"), 980, 3200, false);
    DGRBP::Exec(SetCounter, PrintS5);

    return DGRBP::CompileAndSaveBlueprint(GMBP, OutErr);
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

    // 3. Build BP_DGR_BeerTaps and BP_DGR_BarCounter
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

    // 4. Extend BP_DGR_GameManager to spawn BP_DGR_BarCounter
    UBlueprint* GameManagerBP = LoadObject<UBlueprint>(
        nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager"));
    if (!GameManagerBP) {
        UE_LOG(LogDGRSession5, Error, TEXT("Failed to load BP_DGR_GameManager"));
        return 1;
    }
    if (!ExtendGameManagerForSession5(GameManagerBP, BarCounterBP, Err)) {
        UE_LOG(LogDGRSession5, Error, TEXT("ExtendGameManagerForSession5 failed: %s"), *Err);
        return 1;
    }

    UE_LOG(LogDGRSession5, Display,
           TEXT("DGR_BUILD_SESSION5_PASS: built BP_DGR_BeerTaps, BP_DGR_BarCounter and extended BP_DGR_GameManager"));
    return 0;
}
