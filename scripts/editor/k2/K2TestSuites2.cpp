#include "K2TestSuites.h"

#include "Components/SlateWrapperTypes.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRTestHarness.h"
#include "infra/DGRMaterialBuilder.h"
#include "infra/DGRWidgetBuilder.h"
#include "K2Node_CallFunction.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/Interface.h"
#include "UObject/UnrealType.h"

namespace {

struct FK2Call2 {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    TArray<uint8> Buf;

    FK2Call2(UObject* InTarget, const TCHAR* FuncName) : Target(InTarget) {
        if (Target) Func = Target->FindFunction(FName(FuncName));
        if (Func) {
            Buf.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->InitializeValue_InContainer(Buf.GetData());
            }
        }
    }
    ~FK2Call2() {
        if (Func && Buf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->DestroyValue_InContainer(Buf.GetData());
            }
        }
    }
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
        if (!Target || !Func) return false;
        Target->ProcessEvent(Func, Buf.GetData());
        return true;
    }
};

// Critical #1: Two events in the same BP with identical logical local names + temp slots
void TestT12_MultiEventLocalCollision(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T12_MultiEv"), AActor::StaticClass(), Diag);
    FK2Emitter::AddVariable(BP, TEXT("Acc"), FK2Emitter::PinInt(), {}, Diag);

    {
        auto Ev1 = FK2Builder::BeginCustomEvent(BP, TEXT("EvOne"), Diag);
        FK2Val Init = Ev1.Int(10);
        Ev1.DeclareLocal(TEXT("X"), FK2Emitter::PinInt(), &Init);
        Ev1.ForRange(Ev1.Int(0), Ev1.Int(2), [&](const FK2Val& Idx) {
            Ev1.Set(TEXT("Acc"), Ev1.Var(TEXT("Acc")) + Ev1.Var(TEXT("X")) + Idx);
        });
        Ev1.End();
    }
    {
        auto Ev2 = FK2Builder::BeginCustomEvent(BP, TEXT("EvTwo"), Diag);
        FK2Val Init = Ev2.Int(100);
        Ev2.DeclareLocal(TEXT("X"), FK2Emitter::PinInt(), &Init);
        Ev2.ForRange(Ev2.Int(0), Ev2.Int(2), [&](const FK2Val& Idx) {
            Ev2.Set(TEXT("Acc"), Ev2.Var(TEXT("Acc")) + Ev2.Var(TEXT("X")) + Idx);
        });
        Ev2.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T12_MultiEventLocalNoCollision"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2Call2 C1(Inst, TEXT("EvOne")); C1.Exec();
    FK2Call2 C2(Inst, TEXT("EvTwo")); C2.Exec();
    FIntProperty* PAcc = CastField<FIntProperty>(BP->GeneratedClass->FindPropertyByName(TEXT("Acc")));
    const int32 AccVal = PAcc ? PAcc->GetPropertyValue_InContainer(Inst) : -1;
    // Ev1: (10+0)+(10+1) = 21; Ev2: (100+0)+(100+1) = 201 => 222
    R.Expect(AccVal == 222, TEXT("T12_MultiEventRuntimeSum"), FString::Printf(TEXT("got=%d"), AccVal));
    Inst->Destroy();
}

// Critical #2: Reading two HiddenByDefault fields from the same BreakStruct without pin UAF
void TestT13_BreakStructHiddenPinNoDangle(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T13_HiddenStruct"), AActor::StaticClass(), Diag);
    FEdGraphPinType FltT = FK2Emitter::PinFloat();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("SumHidden"), Diag, {}, &FltT);
        FK2Val PP = B.MakeStruct(FPostProcessSettings::StaticStruct(), {
            { TEXT("BloomIntensity"), B.Float(2.5f) },
            { TEXT("VignetteIntensity"), B.Float(0.75f) }
        });
        FK2Val Bloom = PP.Field(TEXT("BloomIntensity"));
        FK2Val Vig = PP.Field(TEXT("VignetteIntensity"));
        B.Return(Bloom + Vig);
        B.End();
    }
    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T13_HiddenStructCompile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2Call2 C(Inst, TEXT("SumHidden"));
    const float Got = C.Exec() ? C.Get<float>(TEXT("ReturnValue"), -1.0f) : -1.0f;
    R.Expect(FMath::IsNearlyEqual(Got, 3.25f, 0.01f), TEXT("T13_HiddenStructSumRuntime"),
             FString::Printf(TEXT("got=%.2f"), Got));
    Inst->Destroy();
}

// Critical #3: Single-pass SelfCall and EmitDelegate WITHOUT intermediate CompileBlueprint
void TestT14_SinglePassSelfCallAndEmit(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T14_SinglePass"), AActor::StaticClass(), Diag);
    FK2Emitter::AddVariable(BP, TEXT("Sum"), FK2Emitter::PinInt(), {}, Diag);
    FK2Emitter::AddDispatcher(BP, TEXT("OnFast"), { FK2ParamSpec::In(TEXT("V"), FK2Emitter::PinInt()) }, Diag);
    // Intentionally NO intermediate CompileBlueprint here!
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto H = FK2Builder::BeginFunction(BP, TEXT("DoubleIt"), Diag,
            { FK2ParamSpec::In(TEXT("X"), IntT) }, &IntT);
        H.Return(H.Param(TEXT("X")) * H.Int(2));
        H.End();
    }
    {
        auto Handler = FK2Builder::BeginCustomEvent(BP, TEXT("OnFastHandler"), Diag,
            { FK2ParamSpec::In(TEXT("V"), IntT) });
        Handler.Set(TEXT("Sum"), Handler.Var(TEXT("Sum")) + Handler.Param(TEXT("V")));
        Handler.End();
    }
    {
        auto Caller = FK2Builder::BeginFunction(BP, TEXT("RunAll"), Diag, {}, &IntT);
        FK2Val D = Caller.SelfCall(TEXT("DoubleIt"), { Caller.Int(11) });
        Caller.BindDelegate(Caller.Self(), BP->SkeletonGeneratedClass, TEXT("OnFast"), TEXT("OnFastHandler"));
        Caller.EmitDelegate(TEXT("OnFast"), { D });
        Caller.Return(Caller.Var(TEXT("Sum")));
        Caller.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T14_SinglePassSelfCallEmitCompile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2Call2 C(Inst, TEXT("RunAll"));
    const int32 Got = C.Exec() ? C.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 22, TEXT("T14_SinglePassSelfCallEmitRuntime"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

// Important #4, #5, #6: Fail-fast checks on override, return/end, literals & enum bounds
void TestT15_T16_T17_StrictFailFast(FK2SuiteCounters& R) {
    // #4: Non-existent parent function in BeginOverrideFunction must fail fast
    {
        FK2Diag D;
        UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T15_BadOv"), AActor::StaticClass(), D);
        FK2Builder::BeginOverrideFunction(BP, AActor::StaticClass(), TEXT("NoSuchParentOverride_XYZ"), D);
        R.Expect(D.HasErrors(), TEXT("T15_OverrideMissingParentFailsFast"));
    }
    // #5: Return() in non-void, Return(Val) in void, End() without Return in non-void
    {
        FK2Diag D;
        UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T16_Ret"), AActor::StaticClass(), D);
        FEdGraphPinType IntT = FK2Emitter::PinInt();

        auto F1 = FK2Builder::BeginFunction(BP, TEXT("NonVoidBareRet"), D, {}, &IntT);
        D.Clear(); F1.Return();
        R.Expect(D.HasErrors(), TEXT("T16_BareReturnInNonVoidFails"));

        auto F2 = FK2Builder::BeginFunction(BP, TEXT("VoidValRet"), D);
        D.Clear(); F2.Return(F2.Int(5));
        R.Expect(D.HasErrors(), TEXT("T16_ValueReturnInVoidFails"));

        auto F3 = FK2Builder::BeginFunction(BP, TEXT("NonVoidMissingRet"), D, {}, &IntT);
        D.Clear(); F3.End();
        R.Expect(D.HasErrors(), TEXT("T16_NonVoidReachingEndFails"));
    }
    // #6: Literal type mismatch in ApplyValToPin + invalid Enum value
    {
        FK2Diag D;
        UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T17_LitCheck"), AActor::StaticClass(), D);
        auto F = FK2Builder::BeginFunction(BP, TEXT("LitChecks"), D);
        UK2Node_CallFunction* AddN = F.Em.SpawnNode<UK2Node_CallFunction>([](UK2Node_CallFunction* N) {
            N->SetFromFunction(UKismetMathLibrary::StaticClass()->FindFunctionByName(TEXT("Add_IntInt")));
        }, true);

        D.Clear();
        const bool bFloatToInt = F.Em.ApplyValToPin(F.Float(3.5f), AddN->FindPin(TEXT("A")), TEXT("T17_F2I"));
        R.Expect(!bFloatToInt && D.HasErrors(), TEXT("T17_FloatLitToIntPinFails"));

        D.Clear();
        F.Enum(StaticEnum<ESlateVisibility>(), 9999);
        R.Expect(D.HasErrors(), TEXT("T17_InvalidEnumValueFails"));
    }
}

// Important #7: Polymorphic MakeArray (Pawn + Actor into Array<AActor*>)
void TestT18_PolymorphicMakeArray(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T18_PolyArr"), AActor::StaticClass(), Diag);
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto B = FK2Builder::BeginFunction(BP, TEXT("PackActors"), Diag, {
            FK2ParamSpec::In(TEXT("P"), FK2Emitter::PinObject(APawn::StaticClass())),
            FK2ParamSpec::In(TEXT("A"), FK2Emitter::PinObject(AActor::StaticClass()))
        }, &IntT);
        FK2Val Arr = B.MakeArray(FK2Emitter::PinObject(AActor::StaticClass()), { B.Param(TEXT("P")), B.Param(TEXT("A")) });
        B.Return(B.ArrLen(Arr));
        B.End();
    }
    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T18_PolymorphicMakeArrayCompile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2Call2 C(Inst, TEXT("PackActors"));
    C.Set<APawn*>(TEXT("P"), nullptr);
    C.Set<AActor*>(TEXT("A"), Inst);
    const int32 Got = C.Exec() ? C.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 2, TEXT("T18_PolymorphicMakeArrayRuntime"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

// Important #8: InterfaceCall (UK2Node_Message) across transient BPTYPE_Interface
void TestT19_InterfaceCall(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* IfaceBP = FK2Emitter::CreateTransientBlueprint(
        TEXT("BPI_K2T19_Iface"), UInterface::StaticClass(), Diag, BPTYPE_Interface);
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto Sig = FK2Builder::BeginFunction(IfaceBP, TEXT("ComputeVal"), Diag,
            { FK2ParamSpec::In(TEXT("X"), IntT) }, &IntT);
        Sig.Return(Sig.Int(0));
        Sig.End();
    }
    const bool bIfaceOk = FK2Emitter::CompileBlueprint(IfaceBP, Diag) && !Diag.HasErrors();
    R.Expect(bIfaceOk, TEXT("T19_IfaceCompile"), Diag.FormatSummary());
    if (!bIfaceOk) return;

    UBlueprint* ImplBP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T19_Impl"), AActor::StaticClass(), Diag);
    FBlueprintEditorUtils::ImplementNewInterface(ImplBP, FName(*IfaceBP->GeneratedClass->GetPathName()));
    {
        auto Ov = FK2Builder::BeginOverrideFunction(ImplBP, IfaceBP->GeneratedClass, TEXT("ComputeVal"), Diag);
        Ov.Return(Ov.Param(TEXT("X")) * Ov.Int(2));
        Ov.End();
    }
    {
        auto Caller = FK2Builder::BeginFunction(ImplBP, TEXT("CallViaIface"), Diag,
            { FK2ParamSpec::In(TEXT("Target"), FK2Emitter::PinObject(AActor::StaticClass())) }, &IntT);
        FK2Val Res = Caller.InterfaceCall(Caller.Param(TEXT("Target")), IfaceBP->GeneratedClass, TEXT("ComputeVal"), { Caller.Int(21) });
        Caller.Return(Res);
        Caller.End();
    }

    const bool bImplOk = FK2Emitter::CompileBlueprint(ImplBP, Diag) && !Diag.HasErrors();
    R.Expect(bImplOk, TEXT("T19_ImplCompile"), Diag.FormatSummary());
    if (!bImplOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(ImplBP->GeneratedClass);
    FK2Call2 C(Inst, TEXT("CallViaIface"));
    C.Set<AActor*>(TEXT("Target"), Inst);
    const int32 Got = C.Exec() ? C.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 42, TEXT("T19_InterfaceCallRuntime"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

// Important #10: RefSet, IfOr short-circuit, BeginOnRep, BeginEvent, MapKeys/Remove/Len, ArrRemoveAt
void TestT20_FullCoverageExtras(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T20_Extras"), AActor::StaticClass(), Diag);
    FK2VarSpec RepS; RepS.bReplicated = true; RepS.bRepNotify = true;
    FK2Emitter::AddVariable(BP, TEXT("RepNum"), FK2Emitter::PinInt(), RepS, Diag);
    FK2Emitter::AddVariable(BP, TEXT("OnRepHits"), FK2Emitter::PinInt(), {}, Diag);

    {
        auto Rep = FK2Builder::BeginOnRep(BP, TEXT("RepNum"), Diag);
        Rep.Set(TEXT("OnRepHits"), Rep.Var(TEXT("OnRepHits")) + Rep.Int(1));
        Rep.End();
    }
    {
        auto Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.End();
    }
    FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        auto RefFn = FK2Builder::BeginFunction(BP, TEXT("BumpRef"), Diag,
            { FK2ParamSpec::Ref(TEXT("Val"), IntT) });
        RefFn.RefSet(TEXT("Val"), RefFn.Param(TEXT("Val")) + RefFn.Int(10));
        RefFn.End();
    }
    {
        auto F = FK2Builder::BeginFunction(BP, TEXT("RunExtras"), Diag,
            { FK2ParamSpec::In(TEXT("NullObj"), FK2Emitter::PinObject(AActor::StaticClass())) }, &IntT);
        FK2Val Five = F.Int(5);
        F.DeclareLocal(TEXT("N"), IntT, &Five);
        F.SelfCall(TEXT("BumpRef"), { FK2Arg::Ref(F.Var(TEXT("N"))) }); // N -> 15

        // IfOr short-circuit: first branch is true so NullObj deref never executes!
        F.IfOr({
            [&]() { return F.Var(TEXT("N")) == F.Int(15); },
            [&]() { return F.CallOn(F.Param(TEXT("NullObj")), AActor::StaticClass(), TEXT("K2_GetActorLocation")).Field(TEXT("X")) > F.Float(0.0f); }
        }, [&]() {
            F.Set(TEXT("N"), F.Var(TEXT("N")) + F.Int(1)); // 16
        });

        FK2Val Arr = F.MakeArray(IntT, { F.Int(1), F.Int(2), F.Int(3) });
        F.ArrRemoveAt(Arr, F.Int(0)); // len=2
        F.DeclareLocal(TEXT("M"), FK2Emitter::PinMap(FK2Emitter::PinString(), IntT));
        F.MapAdd(F.Var(TEXT("M")), F.Str(TEXT("a")), F.Int(1));
        F.MapAdd(F.Var(TEXT("M")), F.Str(TEXT("b")), F.Int(2));
        F.MapRemove(F.Var(TEXT("M")), F.Str(TEXT("a"))); // len=1
        FK2Val Keys = F.MapKeys(F.Var(TEXT("M"))); // len=1
        F.Return(F.Var(TEXT("N")) + F.ArrLen(Arr) + F.MapLen(F.Var(TEXT("M"))) + F.ArrLen(Keys)); // 16+2+1+1 = 20
        F.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T20_ExtrasCompile"), Diag.FormatSummary());
    if (!bOk || !World) return;

    AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
    FK2Call2 C(Inst, TEXT("RunExtras"));
    C.Set<AActor*>(TEXT("NullObj"), nullptr);
    const int32 Got = C.Exec() ? C.Get<int32>(TEXT("ReturnValue"), -1) : -1;
    R.Expect(Got == 20, TEXT("T20_RefSetIfOrMapKeysRuntime"), FString::Printf(TEXT("got=%d"), Got));
    Inst->Destroy();
}

// Phase 1A: Layer 0 (scalar operators, Local, K2CommonOps) & Layer 1 (MaterialBuilder, Theme, TestHarness)
void TestT21_CommonOpsAndInfra(FK2SuiteCounters& R, UWorld* World) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateTransientBlueprint(TEXT("BP_K2T21_OpsInfra"), AActor::StaticClass(), Diag);
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();
    {
        auto F = FK2Builder::BeginFunction(BP, TEXT("EvalOps"), Diag, {
            FK2ParamSpec::In(TEXT("BaseVal"), IntT),
            FK2ParamSpec::In(TEXT("Json"), FK2Emitter::PinString()),
        }, &IntT);

        // Scalar operators + Local() + scalar Set() + int32 ArrGet/ArrSet
        FK2Val Acc = F.Local(TEXT("Acc"), F.Param(TEXT("BaseVal")) * 2 + 3);
        FK2Val Arr = F.MakeArray(IntT, { F.Int(10), F.Int(20), F.Int(30) });
        F.ArrSet(Arr, 1, F.ArrGet(Arr, 2) + 5); // Arr[1] = 35
        FK2Val Elem1 = F.ArrGet(Arr, 1);

        // K2Ops: SelectInt, ClampInt, MakeZeroPaddedRowName, ExtractJsonInt
        FK2Val Clamped = DGRK2::K2Ops::ClampInt(F, Acc, F.Int(0), F.Int(100));
        FK2Val Extracted = DGRK2::K2Ops::ExtractJsonInt(F, F.Param(TEXT("Json")), TEXT("\"alc\":"), TEXT(","), -1);
        FK2Val RowNm = DGRK2::K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_Drink_"), F.Int(20));
        FK2Val RowBonus = DGRK2::K2Ops::SelectInt(F, RowNm == FName(TEXT("DA_Drink_0020")), F.Int(7), F.Int(0));

        // EmitWeightedPick with leading & trailing zero weights + EmitWeightedPickInt (two calls in same graph!)
        FK2Val Weights = F.MakeArray(FltT, { F.Float(0.0f), F.Float(0.0f), F.Float(10.0f), F.Float(0.0f) });
        F.Local(TEXT("PickedIdx"), F.Int(-1));
        DGRK2::K2Ops::EmitWeightedPick(F, Weights, TEXT("PickedIdx"));
        FK2Val IntWeights = F.MakeArray(IntT, { F.Int(0), F.Int(5), F.Int(0) });
        F.Local(TEXT("PickedIntIdx"), F.Int(-1));
        DGRK2::K2Ops::EmitWeightedPickInt(F, IntWeights, TEXT("PickedIntIdx"));

        F.Set(TEXT("Acc"), Clamped + Elem1 + Extracted + RowBonus + F.Var(TEXT("PickedIdx")) + F.Var(TEXT("PickedIntIdx")));
        F.Return(F.Var(TEXT("Acc")));
        F.End();
    }

    const bool bOk = FK2Emitter::CompileBlueprint(BP, Diag) && !Diag.HasErrors();
    R.Expect(bOk, TEXT("T21_CommonOpsCompile"), Diag.FormatSummary());
    if (bOk && World) {
        AActor* Inst = World->SpawnActor<AActor>(BP->GeneratedClass);
        DGRK2::FDGRFunctionCall C(Inst, TEXT("EvalOps"));
        C.Set<int32>(TEXT("BaseVal"), 5); // 5*2+3 = 13
        C.Set<FString>(TEXT("Json"), TEXT("{\"alc\":42,\"ok\":1}")); // 42
        const int32 Got = C.Exec() ? C.Get<int32>(TEXT("ReturnValue"), -1) : -1;
        // 13 + 35 + 42 + 7 + 2 + 1 = 100
        R.Expect(Got == 100, TEXT("T21_CommonOpsRuntime"), FString::Printf(TEXT("got=%d expected=100"), Got));
        Inst->Destroy();
    }

    // Layer 1 MaterialGraphBuilder transient graph check
    DGRK2::Infra::FMaterialGraphBuilder MB;
    const bool bMatOk = MB.BeginTransient(TEXT("M_K2T21_SubUVTest"));
    if (bMatOk) {
        MB.SetUnlit(BLEND_Masked, true, 0.35f);
        auto Sub = MB.BuildSubUVSampler(TEXT("SubUVTex"), 0.006f);
        R.Expect(Sub.TextureSample != nullptr && Sub.UMask != nullptr && Sub.VMask != nullptr && MB.Mat->Expressions.Num() >= 15,
                 TEXT("T21_MaterialSubUVBuilder"),
                 FString::Printf(TEXT("exprs=%d"), MB.Mat->Expressions.Num()));
    } else {
        R.Expect(false, TEXT("T21_MaterialSubUVBuilder"), TEXT("BeginTransient failed"));
    }

    // Layer 1 FDGRTheme check (verifies exact asset names T_DGR_UI_Btn_Hovered/Pressed)
    const DGRK2::Infra::FDGRTheme Theme = DGRK2::Infra::FDGRTheme::LoadDefault();
    R.Expect(Theme.BtnNormal != nullptr && Theme.BtnHovered != nullptr && Theme.BtnPressed != nullptr && Theme.DialogueBox != nullptr,
             TEXT("T21_FDGRThemeLoadDefault"),
             FString::Printf(TEXT("norm=%d hov=%d prs=%d dlg=%d"),
                             Theme.BtnNormal != nullptr, Theme.BtnHovered != nullptr,
                             Theme.BtnPressed != nullptr, Theme.DialogueBox != nullptr));
}

} // namespace

void RunK2ReviewFixSuites(FK2SuiteCounters& R, UWorld* World) {
    TestT12_MultiEventLocalCollision(R, World);
    TestT13_BreakStructHiddenPinNoDangle(R, World);
    TestT14_SinglePassSelfCallAndEmit(R, World);
    TestT15_T16_T17_StrictFailFast(R);
    TestT18_PolymorphicMakeArray(R, World);
    TestT19_InterfaceCall(R, World);
    TestT20_FullCoverageExtras(R, World);
    TestT21_CommonOpsAndInfra(R, World);
}
