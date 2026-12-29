#include "K2TestSuites.h"

#include "CharacterIntoxicationComponent.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "K2Builder.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRTestK2Suites, Log, All);

void FK2SuiteCounters::Expect(bool Cond, const TCHAR* Name, const FString& Detail) {
    if (Cond) {
        ++Passed;
        UE_LOG(LogDGRTestK2Suites, Display, TEXT("[PASS] %s"), Name);
    } else {
        ++Failed;
        UE_LOG(LogDGRTestK2Suites, Error, TEXT("[FAIL] %s %s"), Name, *Detail);
    }
}

namespace {

struct FK2SuiteCall {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    TArray<uint8> Buf;

    FK2SuiteCall(UObject* InTarget, const TCHAR* FuncName) : Target(InTarget) {
        if (Target) Func = Target->FindFunction(FName(FuncName));
        if (Func) {
            Buf.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->InitializeValue_InContainer(Buf.GetData());
            }
        }
    }
    ~FK2SuiteCall() {
        if (Func && Buf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->DestroyValue_InContainer(Buf.GetData());
            }
        }
    }
    bool IsValid() const { return Target && Func; }
    template <typename T>
    bool Set(const TCHAR* Name, const T& V) {
        if (!Func) return false;
        if (FProperty* P = Func->FindPropertyByName(FName(Name))) {
            *P->ContainerPtrToValuePtr<T>(Buf.GetData()) = V;
            return true;
        }
        return false;
    }
    template <typename T>
    T Get(const TCHAR* Name, T Def = T()) const {
        if (!Func) return Def;
        if (FProperty* P = Func->FindPropertyByName(FName(Name))) {
            return *P->ContainerPtrToValuePtr<T>(Buf.GetData());
        }
        return Def;
    }
    bool Exec() {
        if (!IsValid()) return false;
        Target->ProcessEvent(Func, Buf.GetData());
        return true;
    }
};

void TestT03_ShortCircuit(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T03_ShortCircuit"), AActor::StaticClass(), Diag);
    if (!BP) { R.Expect(false, TEXT("T03_CreateBP"), Diag.FormatSummary()); return; }

    FEdGraphPinType FltT = FK2Emitter::PinFloat();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("CheckNull"), Diag,
            { FK2ParamSpec::In(TEXT("Obj"), FK2Emitter::PinObject(AActor::StaticClass())) }, &FltT);
        FK2Val ObjP = B.Param(TEXT("Obj"));
        B.IfAnd({
            [&]() { return ObjP.IsValidObj(); },
            [&]() { return B.CallOn(ObjP, AActor::StaticClass(), TEXT("K2_GetActorLocation")).Field(TEXT("X")) > B.Float(0.0f); }
        }, [&]() {
            B.Return(B.Float(99.0f));
        });
        FK2Val Pick = B.Select(ObjP.IsValidObj(), FltT,
            [&]() { return B.CallOn(ObjP, AActor::StaticClass(), TEXT("K2_GetActorLocation")).Field(TEXT("X")); },
            [&]() { return B.Float(42.0f); });
        B.Return(Pick);
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T03_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall Call(Inst, TEXT("CheckNull"));
    AActor* NullA = nullptr;
    Call.Set<AActor*>(TEXT("Obj"), NullA);
    const bool bRan = Call.Exec();
    const float Res = Call.Get<float>(TEXT("ReturnValue"), -1.0f);
    R.Expect(bRan && FMath::IsNearlyEqual(Res, 42.0f, 0.01f), TEXT("T03_ShortCircuitNoAccessedNone"),
             FString::Printf(TEXT("got=%.2f"), Res));
    Inst->Destroy();
}

void TestT04_ArithmeticStringsAndKey(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T04_Expr"), AActor::StaticClass(), Diag);
    if (!BP) { R.Expect(false, TEXT("T04_CreateBP"), Diag.FormatSummary()); return; }

    FEdGraphPinType StrT = FK2Emitter::PinString();
    FEdGraphPinType BoolT = FK2Emitter::PinBool();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("FormatMath"), Diag,
            { FK2ParamSpec::In(TEXT("A"), FK2Emitter::PinInt()), FK2ParamSpec::In(TEXT("BVal"), FK2Emitter::PinFloat()) }, &StrT);
        FK2Val Sum = (B.Param(TEXT("A")) + B.Param(TEXT("BVal"))) * B.Float(2.0f);
        FK2Val Rem = B.Param(TEXT("A")) % B.Int(3);
        FK2Val Neg = -Rem;
        FK2Val Out = B.Str(TEXT("S=")) + Sum + B.Str(TEXT(",N=")) + Neg;
        B.Return(Out);
        B.End();
    }
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("IsEscKey"), Diag,
            { FK2ParamSpec::In(TEXT("InKey"), FK2Emitter::PinStruct(TBaseStructure<FKey>::Get())) }, &BoolT);
        B.Return(B.Param(TEXT("InKey")) == B.Key(TEXT("Escape")));
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T04_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall C1(Inst, TEXT("FormatMath"));
    C1.Set<int32>(TEXT("A"), 7);
    C1.Set<float>(TEXT("BVal"), 2.5f);
    R.Expect(C1.Exec() && C1.Get<FString>(TEXT("ReturnValue")) == TEXT("S=19.0,N=-1"),
             TEXT("T04_MixedArithmeticAndConcat"), C1.Get<FString>(TEXT("ReturnValue")));

    FK2SuiteCall C2(Inst, TEXT("IsEscKey"));
    C2.Set<FKey>(TEXT("InKey"), EKeys::Escape);
    R.Expect(C2.Exec() && C2.Get<bool>(TEXT("ReturnValue")), TEXT("T04_FKeyEqual"));
    Inst->Destroy();
}

void TestT05_LoopsBreakContinue(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T05_Loops"), AActor::StaticClass(), Diag);
    if (!BP) { R.Expect(false, TEXT("T05_CreateBP"), Diag.FormatSummary()); return; }

    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        // Sum 0..9 skipping 3 and breaking at 7 -> 0+1+2+4+5+6 = 18
        auto B = FK2Builder::BeginFunction(BP, TEXT("SumLoop"), Diag, {}, &IntT);
        FK2Val Zero = B.Int(0);
        B.DeclareLocal(TEXT("Total"), IntT, &Zero);
        B.ForRange(B.Int(0), B.Int(10), [&](const FK2Val& Idx) {
            B.If(Idx == B.Int(3), [&]() { B.Continue(); });
            B.If(Idx == B.Int(7), [&]() { B.Break(); });
            B.Set(TEXT("Total"), B.Var(TEXT("Total")) + Idx);
        });
        // While loop adding 10 twice -> 18 + 20 = 38
        B.DeclareLocal(TEXT("W"), IntT, &Zero);
        B.While([&]() { return B.Var(TEXT("W")) < B.Int(2); }, [&]() {
            B.Set(TEXT("Total"), B.Var(TEXT("Total")) + B.Int(10));
            B.Set(TEXT("W"), B.Var(TEXT("W")) + B.Int(1));
        });
        B.Return(B.Var(TEXT("Total")));
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T05_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall Call(Inst, TEXT("SumLoop"));
    const bool bRan = Call.Exec();
    const int32 Got = Call.Get<int32>(TEXT("ReturnValue"), -1);
    R.Expect(bRan && Got == 38, TEXT("T05_ForRangeWhileBreakContinue"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

void TestT06_ArraysAndMaps(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T06_Containers"), AActor::StaticClass(), Diag);
    if (!BP) { R.Expect(false, TEXT("T06_CreateBP"), Diag.FormatSummary()); return; }

    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("ContainerMath"), Diag, {}, &IntT);
        FK2Val Arr = B.MakeArray(IntT, { B.Int(10), B.Int(20), B.Int(30) });
        B.ArrAdd(Arr, B.Int(40));
        B.ArrSet(Arr, B.Int(1), B.Int(25)); // [10, 25, 30, 40] -> sum=105
        FK2Val Zero = B.Int(0);
        B.DeclareLocal(TEXT("Sum"), IntT, &Zero);
        B.ForEach(Arr, [&](const FK2Val&, const FK2Val& Item) {
            B.Set(TEXT("Sum"), B.Var(TEXT("Sum")) + Item);
        });

        B.DeclareLocal(TEXT("M"), FK2Emitter::PinMap(FK2Emitter::PinString(), IntT));
        B.MapAdd(B.Var(TEXT("M")), B.Str(TEXT("hp")), B.Int(5));
        FK2Val FoundVal = B.MapGetOrDefault(B.Var(TEXT("M")), B.Str(TEXT("hp")), B.Int(0));
        FK2Val MissVal = B.MapGetOrDefault(B.Var(TEXT("M")), B.Str(TEXT("none")), B.Int(7));
        B.Return(B.Var(TEXT("Sum")) + FoundVal + MissVal); // 105 + 5 + 7 = 117
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T06_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall Call(Inst, TEXT("ContainerMath"));
    const bool bRan = Call.Exec();
    const int32 Got = Call.Get<int32>(TEXT("ReturnValue"), -1);
    R.Expect(bRan && Got == 117, TEXT("T06_ArrayForEachAndMapOps"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

void TestT07_DataTableTryRow(FK2SuiteCounters& R, UWorld* World) {
    UDataTable* DrinksDT = LoadObject<UDataTable>(nullptr, TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"));
    if (!DrinksDT || DrinksDT->GetRowNames().Num() == 0) { R.Expect(false, TEXT("T07_LoadDT")); return; }
    const FName ValidRow = DrinksDT->GetRowNames()[0];

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T07_TryRow"), AActor::StaticClass(), Diag);
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("LookupAlc"), Diag,
            { FK2ParamSpec::In(TEXT("RowKey"), FK2Emitter::PinName()) }, &IntT);
        B.TryRow(DrinksDT, B.Param(TEXT("RowKey")),
            [&](const FK2Val& Row) { B.Return(Row.Field(TEXT("Alcohol"))); },
            [&]() { B.Return(B.Int(-99)); });
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T07_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall C1(Inst, TEXT("LookupAlc"));
    C1.Set<FName>(TEXT("RowKey"), ValidRow);
    R.Expect(C1.Exec() && C1.Get<int32>(TEXT("ReturnValue"), -1) > 0, TEXT("T07_TryRowFound"));

    FK2SuiteCall C2(Inst, TEXT("LookupAlc"));
    C2.Set<FName>(TEXT("RowKey"), FName(TEXT("NO_SUCH_DRINK_ROW")));
    R.Expect(C2.Exec() && C2.Get<int32>(TEXT("ReturnValue"), 0) == -99, TEXT("T07_TryRowNotFoundBranch"));
    Inst->Destroy();
}

void TestT08_CastAndLoadFallback(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T08_CastLoad"), AActor::StaticClass(), Diag);
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("CheckCast"), Diag,
            { FK2ParamSpec::In(TEXT("InActor"), FK2Emitter::PinObject(AActor::StaticClass())) }, &IntT);
        FK2Val AsPawn = B.CastVal(B.Param(TEXT("InActor")), APawn::StaticClass());
        FK2Val Tex = B.LoadAsset(B.Str(TEXT("/Game/DGR_Mod/NoSuchTexture_K2Test")), UTexture2D::StaticClass());
        FK2Val Score = B.Int(0);
        B.DeclareLocal(TEXT("Score"), IntT, &Score);
        B.If(!AsPawn.IsValidObj(), [&]() { B.Set(TEXT("Score"), B.Var(TEXT("Score")) + B.Int(10)); });
        B.If(!Tex.IsValidObj(), [&]() { B.Set(TEXT("Score"), B.Var(TEXT("Score")) + B.Int(20)); });
        B.TryCast(B.Param(TEXT("InActor")), AActor::StaticClass(),
            [&](const FK2Val&) { B.Set(TEXT("Score"), B.Var(TEXT("Score")) + B.Int(3)); });
        B.Return(B.Var(TEXT("Score"))); // 33
        B.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T08_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall Call(Inst, TEXT("CheckCast"));
    Call.Set<AActor*>(TEXT("InActor"), Inst);
    const int32 Got = Call.Exec() ? Call.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 33, TEXT("T08_CastValAndLoadFallbackNoAbort"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

void TestT09_EventsRpcDelayAndSpawn(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* SpawnedBP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T09_Spawned"), AActor::StaticClass(), Diag);
    FK2VarSpec ExpSpec;
    ExpSpec.bExposeOnSpawn = true;
    ExpSpec.DefaultValue = TEXT("1");
    FK2Emitter::AddVariable(SpawnedBP, TEXT("InitCode"), FK2Emitter::PinInt(), ExpSpec, Diag);
    const bool bSubOk = FK2Emitter::CompileBlueprint(SpawnedBP, Diag);
    R.Expect(bSubOk, TEXT("T09_CompileSpawnedBP"), Diag.FormatSummary());
    if (!bSubOk) return;

    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T09_Events"), AActor::StaticClass(), Diag);
    {
        auto Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DoWork"), Diag,
            { FK2ParamSpec::In(TEXT("Code"), FK2Emitter::PinInt()) }, FUNC_Net | FUNC_NetServer | FUNC_NetReliable);
        FK2Val Init = Ev.Param(TEXT("Code"));
        Ev.DeclareLocal(TEXT("SavedCode"), FK2Emitter::PinInt(), &Init);
        Ev.Delay(Ev.Float(0.01f));
        Ev.Print(Ev.Str(TEXT("Code=")) + Ev.Var(TEXT("SavedCode")));
        Ev.End();
    }
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto F = FK2Builder::BeginFunction(BP, TEXT("SpawnAndRead"), Diag, {}, &IntT);
        FK2Val Tr = F.MakeStruct(TBaseStructure<FTransform>::Get(), {});
        FK2Val Child = F.SpawnActor(SpawnedBP->GeneratedClass, Tr, { FK2Arg::Named(TEXT("InitCode"), F.Int(77)) });
        FK2Val Code = F.ExtGet(Child, SpawnedBP->GeneratedClass, TEXT("InitCode"));
        F.Return(Code);
        F.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T09_Compile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    UFunction* RpcFn = BP->GeneratedClass->FindFunctionByName(TEXT("Server_DoWork"));
    R.Expect(RpcFn && RpcFn->HasAllFunctionFlags(FUNC_Net | FUNC_NetServer | FUNC_NetReliable), TEXT("T09_RpcFlags"));

    bool bFoundTransientEvVar = false;
    for (TFieldIterator<FProperty> It(BP->GeneratedClass); It; ++It) {
        if (It->GetName().StartsWith(TEXT("__k2_ev_")) && It->HasAnyPropertyFlags(CPF_Transient)) {
            bFoundTransientEvVar = true;
            break;
        }
    }
    R.Expect(bFoundTransientEvVar, TEXT("T09_EventLocalIsTransientMember"));

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2SuiteCall Call(Inst, TEXT("SpawnAndRead"));
    const int32 Got = Call.Exec() ? Call.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 77, TEXT("T09_SpawnActorExposeOnSpawn"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

void TestT10_OverrideCustomReturnAndLibrary(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    // 1. Custom return pin name (AllPassedOut) + Override non-void BlueprintNativeEvent (GetAlcoholPct)
    UBlueprint* CompBP = FK2Emitter::CreateTransientBlueprint(
        TEXT("BP_K2T10_Intox"), UCharacterIntoxicationComponent::StaticClass(), Diag);
    {
        auto Ov = FK2Builder::BeginOverrideFunction(CompBP, UCharacterIntoxicationComponent::StaticClass(), TEXT("GetAlcoholPct"), Diag);
        Ov.Return(Ov.Int(55));
        Ov.End();
    }
    FEdGraphPinType BoolT = FK2Emitter::PinBool();
    {
        auto Cust = FK2Builder::BeginFunction(CompBP, TEXT("CheckAll"), Diag, {}, &BoolT, TEXT("AllPassedOut"));
        Cust.Return(Cust.Bool(true));
        Cust.End();
    }
    const bool bCompOk = FK2Emitter::CompileBlueprint(CompBP, Diag) && !Diag.HasErrors();
    R.Expect(bCompOk, TEXT("T10_OverrideAndCustomReturnCompile"), Diag.FormatSummary());
    if (bCompOk) {
        UFunction* CheckFn = CompBP->GeneratedClass->FindFunctionByName(TEXT("CheckAll"));
        R.Expect(CheckFn && CheckFn->FindPropertyByName(TEXT("AllPassedOut")) != nullptr, TEXT("T10_CustomReturnPinName"));
    }

    // 2. FunctionLibrary (FUNC_Static + auto __WorldContext + no default NewFunction_0)
    UBlueprint* LibBP = FK2Emitter::CreateTransientBlueprint(
        TEXT("BPFL_K2T10_Lib"), UBlueprintFunctionLibrary::StaticClass(), Diag, BPTYPE_FunctionLibrary);
    FEdGraphPinType FltT = FK2Emitter::PinFloat();
    {
        auto LibFn = FK2Builder::BeginFunction(LibBP, TEXT("GetNowPlusOne"), Diag, {}, &FltT);
        FK2Val T = LibFn.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
        LibFn.Return(T + LibFn.Float(1.0f));
        LibFn.End();
    }
    const bool bLibOk = FK2Emitter::CompileBlueprint(LibBP, Diag) && !Diag.HasErrors();
    R.Expect(bLibOk && LibBP->FunctionGraphs.Num() == 1, TEXT("T10_FunctionLibraryStaticAndClean"), Diag.FormatSummary());

    // 3. Call FunctionLibrary from an Actor BP (auto __WorldContext -> self)
    if (bLibOk && World) {
        UBlueprint* CallerBP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T10_Caller"), AActor::StaticClass(), Diag);
        {
            auto F = FK2Builder::BeginFunction(CallerBP, TEXT("Run"), Diag, {}, &FltT);
            F.Return(F.Call(LibBP->GeneratedClass, TEXT("GetNowPlusOne")));
            F.End();
        }
        const bool bCallerOk = FK2Emitter::CompileBlueprint(CallerBP, Diag) && !Diag.HasErrors();
        R.Expect(bCallerOk, TEXT("T10_CallLibraryAutoWorldContext"), Diag.FormatSummary());
        if (bCallerOk) {
            AActor* Inst = World->SpawnActor<AActor>(CallerBP->GeneratedClass);
            FK2SuiteCall Call(Inst, TEXT("Run"));
            R.Expect(Call.Exec() && Call.Get<float>(TEXT("ReturnValue"), -1.0f) >= 1.0f, TEXT("T10_LibraryRuntimeCall"));
            Inst->Destroy();
        }
    }
}

void TestT11_DispatchersAndNegativeFailFast(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T11_Dispatch"), AActor::StaticClass(), Diag);
    FK2Emitter::AddVariable(BP, TEXT("Hits"), FK2Emitter::PinInt(), {}, Diag);
    FK2Emitter::AddDispatcher(BP, TEXT("OnPing"), { FK2ParamSpec::In(TEXT("Delta"), FK2Emitter::PinInt()) }, Diag);
    FK2Emitter::CompileBlueprint(BP, Diag);

    {
        auto Handler = FK2Builder::BeginCustomEvent(BP, TEXT("HandlePing"), Diag,
            { FK2ParamSpec::In(TEXT("Delta"), FK2Emitter::PinInt()) });
        Handler.Set(TEXT("Hits"), Handler.Var(TEXT("Hits")) + Handler.Param(TEXT("Delta")));
        Handler.End();
    }
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto Run = FK2Builder::BeginFunction(BP, TEXT("RunPingTest"), Diag, {}, &IntT);
        Run.BindDelegate(Run.Self(), BP->GeneratedClass, TEXT("OnPing"), TEXT("HandlePing"));
        Run.EmitDelegate(TEXT("OnPing"), { Run.Int(5) });
        Run.EmitDelegate(TEXT("OnPing"), { Run.Int(7) });
        Run.UnbindDelegate(Run.Self(), BP->GeneratedClass, TEXT("OnPing"), TEXT("HandlePing"));
        Run.EmitDelegate(TEXT("OnPing"), { Run.Int(100) }); // must NOT fire after unbind
        Run.Return(Run.Var(TEXT("Hits")));
        Run.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T11_DispatcherCompile"), Diag.FormatSummary());
    if (bOk && World) {
        AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
        FK2SuiteCall Call(Inst, TEXT("RunPingTest"));
        const int32 Got = Call.Exec() ? Call.Get<int32>(TEXT("ReturnValue"), -1) : -1;
        R.Expect(Got == 12, TEXT("T11_DispatcherBindEmitUnbind"), FString::Printf(TEXT("got=%d"), Got));
        Inst->Destroy();
    }

    // Negative fail-fast tests (N01..N04)
    {
        FK2Diag NDiag;
        UBlueprint* NBP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2N_Neg"), AActor::StaticClass(), NDiag);
        auto F = FK2Builder::BeginFunction(NBP, TEXT("BadFunc"), NDiag);
        NDiag.Clear();
        F.Delay(F.Float(0.1f));
        R.Expect(NDiag.HasErrors(), TEXT("N01_DelayInFunctionGraphFails"));

        NDiag.Clear();
        F.Break();
        R.Expect(NDiag.HasErrors(), TEXT("N02_BreakOutsideLoopFails"));

        NDiag.Clear();
        F.Call(AActor::StaticClass(), TEXT("NoSuchFunction_XYZ"));
        R.Expect(NDiag.HasErrors(), TEXT("N03_MissingFunctionFails"));

        NDiag.Clear();
        F.Key(TEXT("DefinitelyNotARealKey_XYZ"));
        R.Expect(NDiag.HasErrors(), TEXT("N04_InvalidFKeyFails"));

        NDiag.Clear();
        F.Em.ConvertVal(F.Float(3.5f), FK2Emitter::PinInt(), TEXT("N05_FloatToInt"));
        R.Expect(NDiag.HasErrors(), TEXT("N05_FloatToIntImplicitConvFails"));
    }
}

} // namespace

void RunK2BuilderTestSuites(FK2SuiteCounters& R, UWorld* World) {
    TestT03_ShortCircuit(R, World);
    TestT04_ArithmeticStringsAndKey(R, World);
    TestT05_LoopsBreakContinue(R, World);
    TestT06_ArraysAndMaps(R, World);
    TestT07_DataTableTryRow(R, World);
    TestT08_CastAndLoadFallback(R, World);
    TestT09_EventsRpcDelayAndSpawn(R, World);
    TestT10_OverrideCustomReturnAndLibrary(R, World);
    TestT11_DispatchersAndNegativeFailFast(R, World);
}
