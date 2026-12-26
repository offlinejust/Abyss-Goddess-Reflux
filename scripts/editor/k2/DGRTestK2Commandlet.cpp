#include "DGRTestK2Commandlet.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "FindInBlueprintManager.h"
#include "GameFramework/Actor.h"
#include "K2Emitter.h"
#include "K2TestSuites.h"
#include "K2Node_CallFunction.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_GetDataTableRow.h"
#include "Kismet/KismetMathLibrary.h"
#include "Misc/OutputDevice.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRTestK2, Log, All);

namespace {

class FK2ScriptErrorCapture : public FOutputDevice {
public:
    int32 AccessedNoneCount = 0;
    int32 ArrayErrors = 0;

    virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override {
        if (Category == FName(TEXT("LogScript")) && FCString::Stristr(V, TEXT("Accessed None"))) {
            ++AccessedNoneCount;
        }
        if (Verbosity == ELogVerbosity::Error &&
            (Category == FName(TEXT("LogArray")) || FCString::Stristr(V, TEXT("Attempted to access index")))) {
            ++ArrayErrors;
        }
    }
};

struct FK2TestCall {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    TArray<uint8> Buf;

    FK2TestCall(UObject* InTarget, const TCHAR* FuncName) : Target(InTarget) {
        if (Target) {
            Func = Target->FindFunction(FName(FuncName));
        }
        if (Func) {
            Buf.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->InitializeValue_InContainer(Buf.GetData());
                }
            }
        }
    }

    ~FK2TestCall() {
        if (Func && Buf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->DestroyValue_InContainer(Buf.GetData());
                }
            }
        }
    }

    bool IsValid() const { return Target != nullptr && Func != nullptr; }

    template <typename T>
    bool Set(const TCHAR* Name, const T& Val) {
        if (!Func) return false;
        FProperty* P = Func->FindPropertyByName(FName(Name));
        if (!P) return false;
        *P->ContainerPtrToValuePtr<T>(Buf.GetData()) = Val;
        return true;
    }

    template <typename T>
    T Get(const TCHAR* Name, T Def = T()) const {
        if (!Func) return Def;
        FProperty* P = Func->FindPropertyByName(FName(Name));
        if (!P) return Def;
        return *P->ContainerPtrToValuePtr<T>(Buf.GetData());
    }

    bool Exec() {
        if (!IsValid()) return false;
        Target->ProcessEvent(Func, Buf.GetData());
        return true;
    }
};

struct FK2TestRunner {
    int32 Passed = 0;
    int32 Failed = 0;

    void Expect(bool Cond, const TCHAR* Name, const FString& Detail = TEXT("")) {
        if (Cond) {
            ++Passed;
            UE_LOG(LogDGRTestK2, Display, TEXT("[PASS] %s"), Name);
        } else {
            ++Failed;
            UE_LOG(LogDGRTestK2, Error, TEXT("[FAIL] %s %s"), Name, *Detail);
        }
    }
};

void RunT00_EmitterFailFast(FK2TestRunner& R) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T00_FailFast"), AActor::StaticClass(), Diag);
    if (!BP) {
        R.Expect(false, TEXT("T00_EmitterFailFast"), Diag.FormatSummary());
        return;
    }
    UEdGraph* EG = FK2Emitter::RequireEventGraph(BP, Diag);
    FK2Emitter Em(BP, EG, true, Diag);

    // 1. Connect(nullptr, nullptr) must record a diagnostic error
    const bool ConnNull = Em.Connect(nullptr, nullptr, TEXT("T00_Null"));
    R.Expect(!ConnNull && Diag.HasErrors(), TEXT("T00_ConnectNullRecordsError"), Diag.FormatSummary());
    Diag.Clear();

    // 2. Exec into a Pure node must fail fast with diagnostic
    UK2Node_CallFunction* PureNode = Em.SpawnNode<UK2Node_CallFunction>([](UK2Node_CallFunction* N) {
        N->SetFromFunction(UKismetMathLibrary::StaticClass()->FindFunctionByName(TEXT("Add_IntInt")));
    }, true);
    UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
    UEdGraphPin* OutPin = Merge ? Merge->FindPin(TEXT("then_0")) : nullptr;
    const bool ExecPure = Em.Exec(OutPin, PureNode, TEXT("T00_PureExec"));
    R.Expect(!ExecPure && Diag.HasErrors(), TEXT("T00_ExecIntoPureNodeFailsFast"), Diag.FormatSummary());
    Diag.Clear();

    // 3. Merge node must have exactly 1 then output (then_0, no then_1)
    R.Expect(Merge && Merge->FindPin(TEXT("then_0")) != nullptr && Merge->FindPin(TEXT("then_1")) == nullptr,
             TEXT("T00_MergeNodeHasSingleOutput"));
}

void RunT01_EmitterBlueprintAndVars(FK2TestRunner& R) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T01_Vars"), AActor::StaticClass(), Diag);
    if (!BP) {
        R.Expect(false, TEXT("T01_CreateBP"), Diag.FormatSummary());
        return;
    }

    FK2VarSpec RepSpec;
    RepSpec.bReplicated = true;
    RepSpec.bRepNotify = true;
    RepSpec.DefaultValue = TEXT("7");
    R.Expect(FK2Emitter::AddVariable(BP, TEXT("Score"), FK2Emitter::PinInt(), RepSpec, Diag),
             TEXT("T01_AddRepNotifyVar"), Diag.FormatSummary());

    FK2VarSpec TransSpec;
    TransSpec.bTransient = true;
    R.Expect(FK2Emitter::AddVariable(BP, TEXT("TempCache"), FK2Emitter::PinFloat(), TransSpec, Diag),
             TEXT("T01_AddTransientVar"), Diag.FormatSummary());

    FK2VarSpec SpawnSpec;
    SpawnSpec.bExposeOnSpawn = true;
    SpawnSpec.DefaultValue = TEXT("42");
    R.Expect(FK2Emitter::AddVariable(BP, TEXT("ExposedInit"), FK2Emitter::PinInt(), SpawnSpec, Diag),
             TEXT("T01_AddExposeOnSpawnVar"), Diag.FormatSummary());

    // OnRep_Score graph must exist and have a FunctionResult node
    UEdGraph* OnRepG = FK2Emitter::FindFunctionGraphByName(BP, TEXT("OnRep_Score"));
    bool bHasResult = false;
    if (OnRepG) {
        for (UEdGraphNode* N : OnRepG->Nodes) {
            if (Cast<UK2Node_FunctionResult>(N)) { bHasResult = true; break; }
        }
    }
    R.Expect(OnRepG != nullptr && bHasResult, TEXT("T01_OnRepGraphHasFunctionResult"));

    const bool bCompiled = FK2Emitter::CompileBlueprint(BP, Diag);
    R.Expect(bCompiled && BP->GeneratedClass != nullptr, TEXT("T01_CompileClean"), Diag.FormatSummary());
    if (!bCompiled || !BP->GeneratedClass) return;

    FProperty* PScore = BP->GeneratedClass->FindPropertyByName(TEXT("Score"));
    FProperty* PTemp = BP->GeneratedClass->FindPropertyByName(TEXT("TempCache"));
    FProperty* PExp = BP->GeneratedClass->FindPropertyByName(TEXT("ExposedInit"));
    R.Expect(PScore && PScore->HasAllPropertyFlags(CPF_Net | CPF_RepNotify), TEXT("T01_ScoreFlagsNetRepNotify"));
    R.Expect(PTemp && PTemp->HasAnyPropertyFlags(CPF_Transient) && !PTemp->HasAnyPropertyFlags(CPF_Net),
             TEXT("T01_TempFlagsTransient"));
    R.Expect(PExp && PExp->HasAnyPropertyFlags(CPF_ExposeOnSpawn) && !PExp->HasAnyPropertyFlags(CPF_DisableEditOnInstance),
             TEXT("T01_ExposeOnSpawnClearsDisableEditOnInstance"));
}

void RunT02_EmitterNativeAndUDStruct(FK2TestRunner& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T02_Structs"), AActor::StaticClass(), Diag);
    if (!BP) {
        R.Expect(false, TEXT("T02_CreateBP"), Diag.FormatSummary());
        return;
    }

    // Function ComputeVecY: makes FVector(10, 25.5, 3), breaks Y -> returns 25.5
    UEdGraph* VecG = FBlueprintEditorUtils::CreateNewGraph(
        BP, TEXT("ComputeVecY"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, VecG, true, nullptr);
    UK2Node_FunctionEntry* Entry = FK2Emitter::FindFunctionEntry(VecG);
    UK2Node_FunctionResult* Res = FK2Emitter::FindOrCreateFunctionResult(VecG, Diag);
    if (!Entry || !Res) {
        R.Expect(false, TEXT("T02_FuncSetup"), Diag.FormatSummary());
        return;
    }
    UEdGraphPin* RetPin = Res->CreateUserDefinedPin(UEdGraphSchema_K2::PN_ReturnValue, FK2Emitter::PinFloat(), EGPD_Input);

    FK2Emitter Em(BP, VecG, false, Diag);
    FK2Val LitX; LitX.bIsLiteral = true; LitX.Type = FK2Emitter::PinFloat(); LitX.LiteralDefault = TEXT("10.0");
    FK2Val LitY; LitY.bIsLiteral = true; LitY.Type = FK2Emitter::PinFloat(); LitY.LiteralDefault = TEXT("25.5");
    FK2Val LitZ; LitZ.bIsLiteral = true; LitZ.Type = FK2Emitter::PinFloat(); LitZ.LiteralDefault = TEXT("3.0");
    FK2Val Vec = Em.MakeStruct(TBaseStructure<FVector>::Get(), {
        { TEXT("X"), LitX }, { TEXT("Y"), LitY }, { TEXT("Z"), LitZ }
    }, TEXT("T02_MakeVec"));
    FK2Val OutY = Em.BreakStructField(Vec, TEXT("Y"), TEXT("T02_BreakVecY"));
    Em.ApplyValToPin(OutY, RetPin, TEXT("T02_RetY"));
    Em.Exec(Entry->FindPin(UEdGraphSchema_K2::PN_Then), Res, TEXT("T02_ExecRet"));

    // Function ReadDrinkAlcohol: reads DA_Drink_0001 from real DT_DGR_Drinks and breaks Alcohol field on ST_DGR_Drinks
    UDataTable* DrinksDT = LoadObject<UDataTable>(nullptr, TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"));
    R.Expect(DrinksDT != nullptr && DrinksDT->RowStruct != nullptr, TEXT("T02_LoadDrinksDT"));
    if (DrinksDT && DrinksDT->RowStruct) {
        UEdGraph* DtG = FBlueprintEditorUtils::CreateNewGraph(
            BP, TEXT("ReadDrinkAlcohol"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, DtG, true, nullptr);
        UK2Node_FunctionEntry* DtEntry = FK2Emitter::FindFunctionEntry(DtG);
        UK2Node_FunctionResult* DtRes = FK2Emitter::FindOrCreateFunctionResult(DtG, Diag);
        UEdGraphPin* DtRet = DtRes->CreateUserDefinedPin(UEdGraphSchema_K2::PN_ReturnValue, FK2Emitter::PinInt(), EGPD_Input);

        FK2Emitter DtEm(BP, DtG, false, Diag);
        UK2Node_GetDataTableRow* GetRow = DtEm.SpawnNode<UK2Node_GetDataTableRow>([](UK2Node_GetDataTableRow*) {}, false);
        GetRow->GetDataTablePin()->DefaultObject = DrinksDT;
        GetRow->PinDefaultValueChanged(GetRow->GetDataTablePin());
        const TArray<FName> RowNames = DrinksDT->GetRowNames();
        const FName FirstRow = RowNames.Num() > 0 ? RowNames[0] : FName(TEXT("DA_Drink_0001"));
        GetRow->GetRowNamePin()->DefaultValue = FirstRow.ToString();
        DtEm.Exec(DtEntry->FindPin(UEdGraphSchema_K2::PN_Then), GetRow, TEXT("T02_ExecRow"));

        FK2Val RowVal;
        RowVal.Pin = GetRow->GetResultPin();
        RowVal.Type = FK2Emitter::PinStruct(DrinksDT->RowStruct);
        FK2Val AlcVal = DtEm.BreakStructField(RowVal, TEXT("Alcohol"), TEXT("T02_BreakAlcohol"));
        DtEm.ApplyValToPin(AlcVal, DtRet, TEXT("T02_RetAlcohol"));
        DtEm.Exec(GetRow->GetThenPin(), DtRes, TEXT("T02_ExecDtRet"));
    }

    const bool bCompiled = FK2Emitter::CompileBlueprint(BP, Diag);
    R.Expect(bCompiled && !Diag.HasErrors(), TEXT("T02_CompileClean"), Diag.FormatSummary());
    if (!bCompiled || !BP->GeneratedClass || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    R.Expect(Inst != nullptr, TEXT("T02_SpawnActor"));
    if (!Inst) return;

    FK2TestCall CallY(Inst, TEXT("ComputeVecY"));
    R.Expect(CallY.Exec() && FMath::IsNearlyEqual(CallY.Get<float>(TEXT("ReturnValue")), 25.5f, 0.01f),
             TEXT("T02_NativeVecRoundtrip"),
             FString::Printf(TEXT("got=%.2f"), CallY.Get<float>(TEXT("ReturnValue"))));

    FK2TestCall CallAlc(Inst, TEXT("ReadDrinkAlcohol"));
    const bool bAlcOk = CallAlc.Exec();
    const int32 Alc = CallAlc.Get<int32>(TEXT("ReturnValue"), -1);
    R.Expect(bAlcOk && Alc > 0, TEXT("T02_UDStructGUIDFieldRead"),
             FString::Printf(TEXT("got=%d"), Alc));

    Inst->Destroy();
}

} // namespace

UDGRTestK2Commandlet::UDGRTestK2Commandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRTestK2Commandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRTestK2, Display, TEXT("=== DGRTestK2Commandlet START ==="));

    FK2ScriptErrorCapture Capture;
    GLog->AddOutputDevice(&Capture);
    FEditorScriptExecutionGuard ScriptGuard;

    UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);

    FK2TestRunner Runner;
    RunT00_EmitterFailFast(Runner);
    RunT01_EmitterBlueprintAndVars(Runner);
    RunT02_EmitterNativeAndUDStruct(Runner, TestWorld);

    FK2SuiteCounters SuiteCounters;
    RunK2BuilderTestSuites(SuiteCounters, TestWorld);
    RunK2ReviewFixSuites(SuiteCounters, TestWorld);
    Runner.Passed += SuiteCounters.Passed;
    Runner.Failed += SuiteCounters.Failed;

    if (TestWorld) {
        TestWorld->DestroyWorld(false);
    }

    GLog->RemoveOutputDevice(&Capture);

    Runner.Expect(Capture.AccessedNoneCount == 0, TEXT("ZeroAccessedNone"),
                  FString::Printf(TEXT("count=%d"), Capture.AccessedNoneCount));
    Runner.Expect(Capture.ArrayErrors == 0, TEXT("ZeroArrayErrors"),
                  FString::Printf(TEXT("count=%d"), Capture.ArrayErrors));

    if (Runner.Failed > 0) {
        UE_LOG(LogDGRTestK2, Error, TEXT("DGR_TEST_K2_FAIL (passed=%d failed=%d)"), Runner.Passed, Runner.Failed);
        return 1;
    }
    UE_LOG(LogDGRTestK2, Display, TEXT("DGR_TEST_K2_PASS (passed=%d failed=0)"), Runner.Passed);
    return 0;
}
