#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/DataTable.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_CallDelegate.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_GetDataTableRow.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_RemoveDelegate.h"
#include "K2Node_SpawnActorFromClass.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/UnrealType.h"

// --- Scoped entry factories ---
FK2Builder FK2Builder::BeginFunction(
    UBlueprint* BP, FName Name, FK2Diag& Diag,
    const TArray<FK2ParamSpec>& InParams, const FEdGraphPinType* OptReturnType,
    FName CustomReturnPinName, uint32 ExtraFuncFlags) {
    if (!BP) {
        Diag.Error(TEXT("BeginFunction"), TEXT("Null Blueprint"));
        return FK2Builder(nullptr, nullptr, false, Diag);
    }
    UEdGraph* G = FK2Emitter::FindFunctionGraphByName(BP, Name);
    if (!G) {
        G = FBlueprintEditorUtils::CreateNewGraph(BP, Name, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, G, true, nullptr);
    }
    FK2Builder B(BP, G, false, Diag);
    B.FuncEntry = FK2Emitter::FindFunctionEntry(G);
    B.PrimaryResult = FK2Emitter::FindOrCreateFunctionResult(G, Diag);
    if (!B.FuncEntry || !B.PrimaryResult) {
        Diag.Error(TEXT("BeginFunction"), FString::Printf(TEXT("Entry/Result missing on %s"), *Name.ToString()));
        return B;
    }

    if (BP->BlueprintType == BPTYPE_FunctionLibrary) {
        B.FuncEntry->AddExtraFlags(FUNC_Static);
        B.bIsFunctionLibrary = true;
    }
    if (ExtraFuncFlags != 0) {
        B.FuncEntry->AddExtraFlags(ExtraFuncFlags);
    }

    // Clear any temporary stub link from Entry -> Result
    if (UEdGraphPin* ThenPin = B.FuncEntry->FindPin(UEdGraphSchema_K2::PN_Then)) {
        ThenPin->BreakAllPinLinks();
        B.CurrentExec = ThenPin;
    }

    bool bAddedAnyPin = false;
    for (const FK2ParamSpec& P : InParams) {
        if (P.bIsOut) {
            UEdGraphPin* OutPin = B.PrimaryResult->FindPin(P.Name);
            if (!OutPin) { OutPin = B.PrimaryResult->CreateUserDefinedPin(P.Name, P.PinType, EGPD_Input); bAddedAnyPin = true; }
            const FName LocalN = B.AllocTempVar(*FString::Printf(TEXT("out_%s"), *P.Name.ToString()), P.PinType);
            B.OutParamLocals.Add(P.Name, LocalN);
            B.Em.ApplyValToPin(B.GetTempVar(LocalN, P.PinType), OutPin, TEXT("BeginFunction.OutPin"));
        } else {
            FEdGraphPinType PType = P.PinType;
            if (P.bIsRef) PType.bIsReference = true;
            UEdGraphPin* InPin = B.FuncEntry->FindPin(P.Name);
            if (!InPin) {
                InPin = B.FuncEntry->CreateUserDefinedPin(P.Name, PType, EGPD_Output);
                bAddedAnyPin = true;
                if (InPin && !P.DefaultValue.IsEmpty()) {
                    if (B.FuncEntry->UserDefinedPins.Num() > 0) B.FuncEntry->UserDefinedPins.Last()->PinDefaultValue = P.DefaultValue;
                    InPin->DefaultValue = P.DefaultValue;
                }
            }
            B.Params.Add(P.Name, B.MakeVal(InPin, PType));
        }
    }
    for (UEdGraphPin* Existing : B.FuncEntry->Pins)
        if (Existing && Existing->Direction == EGPD_Output && Existing->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec && !B.Params.Contains(Existing->PinName))
            B.Params.Add(Existing->PinName, B.MakeVal(Existing, Existing->PinType));
    if (OptReturnType) {
        B.bHasReturnValue = true;
        B.ReturnPinName = CustomReturnPinName.IsNone() ? UEdGraphSchema_K2::PN_ReturnValue : CustomReturnPinName;
        B.ReturnPinType = *OptReturnType;
        UEdGraphPin* RetPin = B.PrimaryResult->FindPin(B.ReturnPinName);
        if (!RetPin) { RetPin = B.PrimaryResult->CreateUserDefinedPin(B.ReturnPinName, *OptReturnType, EGPD_Input); bAddedAnyPin = true; }
        B.RetLocalName = B.AllocTempVar(TEXT("ret"), *OptReturnType);
        B.Em.ApplyValToPin(B.GetTempVar(B.RetLocalName, *OptReturnType), RetPin, TEXT("BeginFunction.RetPin"));
    }
    if (bAddedAnyPin) FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    return B;
}

FK2Builder FK2Builder::BeginOverrideFunction(UBlueprint* BP, UClass* ParentClass, FName FuncName, FK2Diag& Diag) {
    if (!BP || !ParentClass) {
        Diag.Error(TEXT("BeginOverrideFunction"), TEXT("Null BP or ParentClass"));
        return FK2Builder(BP, nullptr, false, Diag);
    }
    UFunction* ParentFn = ParentClass->FindFunctionByName(FuncName);
    if (!ParentFn) {
        Diag.Error(TEXT("BeginOverrideFunction"),
                   FString::Printf(TEXT("Parent function '%s' not found on %s"), *FuncName.ToString(), *ParentClass->GetName()));
        return FK2Builder(BP, nullptr, false, Diag);
    }
    UEdGraph* G = FK2Emitter::FindFunctionGraphByName(BP, FuncName);
    if (!G) {
        G = FBlueprintEditorUtils::CreateNewGraph(BP, FuncName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph(BP, G, false, ParentClass);
    }
    FK2Builder B(BP, G, false, Diag);
    B.bIsOverride = true;
    B.FuncEntry = FK2Emitter::FindFunctionEntry(G);
    B.PrimaryResult = FK2Emitter::FindOrCreateFunctionResult(G, Diag);
    if (!B.FuncEntry || !B.PrimaryResult) {
        Diag.Error(TEXT("BeginOverrideFunction"), FString::Printf(TEXT("Entry/Result missing on override %s"), *FuncName.ToString()));
        return B;
    }

    if (UEdGraphPin* ThenPin = B.FuncEntry->FindPin(UEdGraphSchema_K2::PN_Then)) {
        ThenPin->BreakAllPinLinks();
        B.CurrentExec = ThenPin;
    }
    for (UEdGraphPin* P : B.FuncEntry->Pins) {
        if (P && P->Direction == EGPD_Output && P->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec) {
            B.Params.Add(P->PinName, B.MakeVal(P, P->PinType));
        }
    }
    // Classify PrimaryResult pins accurately using ParentFn->GetReturnProperty() (prevents Out-param mixup!)
    FProperty* RetProp = ParentFn->GetReturnProperty();
    TArray<UEdGraphPin*> ResultDataPins;
    for (UEdGraphPin* P : B.PrimaryResult->Pins) {
        if (P && P->Direction == EGPD_Input && P->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec) {
            ResultDataPins.Add(P);
        }
    }
    for (UEdGraphPin* P : ResultDataPins) {
        const bool bIsRetPin = RetProp
            ? (P->PinName == RetProp->GetFName())
            : (P->PinName == UEdGraphSchema_K2::PN_ReturnValue || ResultDataPins.Num() == 1);
        if (bIsRetPin && !B.bHasReturnValue) {
            B.bHasReturnValue = true;
            B.ReturnPinName = P->PinName;
            B.ReturnPinType = P->PinType;
            B.RetLocalName = B.AllocTempVar(TEXT("ret"), P->PinType);
            B.Em.ApplyValToPin(B.GetTempVar(B.RetLocalName, P->PinType), P, TEXT("Override.RetPin"));
        } else {
            const FName LocalN = B.AllocTempVar(*FString::Printf(TEXT("out_%s"), *P->PinName.ToString()), P->PinType);
            B.OutParamLocals.Add(P->PinName, LocalN);
            B.Em.ApplyValToPin(B.GetTempVar(LocalN, P->PinType), P, TEXT("Override.OutPin"));
        }
    }
    return B;
}

FK2Builder FK2Builder::BeginOnRep(UBlueprint* BP, FName VarName, FK2Diag& Diag) {
    const FName RepName = FName(*(FString(TEXT("OnRep_")) + VarName.ToString()));
    UEdGraph* G = FK2Emitter::FindFunctionGraphByName(BP, RepName);
    if (!G) {
        Diag.Error(TEXT("BeginOnRep"), FString::Printf(TEXT("OnRep graph '%s' not found"), *RepName.ToString()));
        return FK2Builder(BP, nullptr, false, Diag);
    }
    FK2Builder B(BP, G, false, Diag);
    B.FuncEntry = FK2Emitter::FindFunctionEntry(G);
    B.PrimaryResult = FK2Emitter::FindOrCreateFunctionResult(G, Diag);
    if (B.FuncEntry) {
        if (UEdGraphPin* ThenPin = B.FuncEntry->FindPin(UEdGraphSchema_K2::PN_Then)) {
            ThenPin->BreakAllPinLinks();
            B.CurrentExec = ThenPin;
        }
    }
    return B;
}

FK2Builder FK2Builder::BeginEvent(UBlueprint* BP, UClass* OwnerClass, FName FuncName, FK2Diag& Diag) {
    UEdGraph* EG = FK2Emitter::RequireEventGraph(BP, Diag);
    FK2Builder B(BP, EG, true, Diag);
    if (!EG || !OwnerClass) return B;
    B.Em.CursorY = EG->Nodes.Num() * 60;
    UK2Node_Event* Ev = B.Em.SpawnNode<UK2Node_Event>([OwnerClass, FuncName](UK2Node_Event* N) {
        N->EventReference.SetExternalMember(FuncName, OwnerClass);
        N->bOverrideFunction = true;
    }, false);
    B.EventEntryNode = Ev;
    if (Ev) {
        B.CurrentExec = Ev->FindPin(UEdGraphSchema_K2::PN_Then);
        for (UEdGraphPin* P : Ev->Pins) {
            if (P && P->Direction == EGPD_Output && P->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec) {
                B.Params.Add(P->PinName, B.MakeVal(P, P->PinType));
            }
        }
    }
    return B;
}

FK2Builder FK2Builder::BeginCustomEvent(UBlueprint* BP, FName Name, FK2Diag& Diag,
                                        const TArray<FK2ParamSpec>& InParams, uint32 FuncFlags) {
    UEdGraph* EG = FK2Emitter::RequireEventGraph(BP, Diag);
    FK2Builder B(BP, EG, true, Diag);
    if (!EG) return B;
    B.Em.CursorY = EG->Nodes.Num() * 60;
    UK2Node_CustomEvent* Ev = nullptr;
    for (UEdGraphNode* N : EG->Nodes)
        if (UK2Node_CustomEvent* Existing = Cast<UK2Node_CustomEvent>(N))
            if (Existing->CustomFunctionName == Name) { Ev = Existing; break; }
    const bool bReused = (Ev != nullptr);
    if (!Ev) Ev = B.Em.SpawnNode<UK2Node_CustomEvent>([Name, FuncFlags](UK2Node_CustomEvent* N) { N->CustomFunctionName = Name; N->FunctionFlags |= FuncFlags; }, false);
    else Ev->FunctionFlags |= FuncFlags;
    B.EventEntryNode = Ev;
    if (Ev) {
        if (UEdGraphPin* ThenP = Ev->FindPin(UEdGraphSchema_K2::PN_Then)) { if (bReused) ThenP->BreakAllPinLinks(); B.CurrentExec = ThenP; }
        bool bModified = !bReused;
        for (const FK2ParamSpec& P : InParams) {
            UEdGraphPin* Pin = Ev->FindPin(P.Name);
            if (!Pin) {
                Pin = Ev->CreateUserDefinedPin(P.Name, P.PinType, EGPD_Output); bModified = true;
                if (Pin && !P.DefaultValue.IsEmpty()) {
                    if (Ev->UserDefinedPins.Num() > 0) Ev->UserDefinedPins.Last()->PinDefaultValue = P.DefaultValue;
                    Pin->DefaultValue = P.DefaultValue;
                }
            }
            B.Params.Add(P.Name, B.MakeVal(Pin, P.PinType));
        }
        for (UEdGraphPin* Existing : Ev->Pins)
            if (Existing && Existing->Direction == EGPD_Output && Existing->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec && !B.Params.Contains(Existing->PinName))
                B.Params.Add(Existing->PinName, B.MakeVal(Existing, Existing->PinType));
        if (bModified) FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    }
    return B;
}

void FK2Builder::End() {
    if (!Em.bIsEventGraph && PrimaryResult && CurrentExec) {
        if (bHasReturnValue) {
            Em.Diag.Error(TEXT("End"), TEXT("Not all control paths return a value in non-void function"));
            return;
        }
        Em.Exec(CurrentExec, PrimaryResult, TEXT("End.TrailingReturn"));
        CurrentExec = nullptr;
    }
}

// --- Control Flow ---
void FK2Builder::If(const FK2Val& Cond, TFunctionRef<void()> ThenFn) {
    if (!CurrentExec) return;
    Em.BeginStatement();
    UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
    if (!Br) return;
    Em.ApplyValToPin(Cond, Br->GetConditionPin(), TEXT("If.Cond"));
    Em.Exec(CurrentExec, Br, TEXT("If.Exec"));

    Em.ClearBreakCache();
    CurrentExec = Br->GetThenPin();
    ThenFn();
    UEdGraphPin* EndThen = CurrentExec;
    UEdGraphPin* ElsePin = Br->GetElsePin();

    Em.ClearBreakCache();
    if (EndThen) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndThen, Merge, TEXT("If.MergeThen"));
        Em.Exec(ElsePin, Merge, TEXT("If.MergeElse"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = ElsePin;
    }
}

void FK2Builder::IfElse(const FK2Val& Cond, TFunctionRef<void()> ThenFn, TFunctionRef<void()> ElseFn) {
    if (!CurrentExec) return;
    Em.BeginStatement();
    UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
    if (!Br) return;
    Em.ApplyValToPin(Cond, Br->GetConditionPin(), TEXT("IfElse.Cond"));
    Em.Exec(CurrentExec, Br, TEXT("IfElse.Exec"));

    Em.ClearBreakCache();
    CurrentExec = Br->GetThenPin();
    ThenFn();
    UEdGraphPin* EndThen = CurrentExec;

    Em.AdvanceBranchY();
    Em.ClearBreakCache();
    CurrentExec = Br->GetElsePin();
    ElseFn();
    UEdGraphPin* EndElse = CurrentExec;

    Em.ClearBreakCache();
    if (EndThen && EndElse) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndThen, Merge, TEXT("IfElse.MergeThen"));
        Em.Exec(EndElse, Merge, TEXT("IfElse.MergeElse"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = EndThen ? EndThen : EndElse;
    }
}

void FK2Builder::IfAnd(const TArray<TFunction<FK2Val()>>& CondFns, TFunctionRef<void()> ThenFn,
                       TFunction<void()> ElseFn) {
    if (!CurrentExec) return;
    if (CondFns.Num() == 0) { ThenFn(); return; }
    TArray<UEdGraphPin*> FalseOuts;
    for (int32 i = 0; i < CondFns.Num(); ++i) {
        if (!CurrentExec) break;
        FK2Val C = CondFns[i]();
        UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
        Em.ApplyValToPin(C, Br->GetConditionPin(), TEXT("IfAnd.Cond"));
        Em.Exec(CurrentExec, Br, TEXT("IfAnd.Exec"));
        FalseOuts.Add(Br->GetElsePin());
        CurrentExec = Br->GetThenPin();
        Em.ClearBreakCache();
    }

    // Then branch
    ThenFn();
    UEdGraphPin* EndThen = CurrentExec;

    // Single merged Else entry (no duplication of ElseFn!)
    Em.AdvanceBranchY();
    Em.ClearBreakCache();
    UEdGraphPin* ElseStart = nullptr;
    if (FalseOuts.Num() == 1) {
        ElseStart = FalseOuts[0];
    } else if (FalseOuts.Num() > 1) {
        UK2Node_ExecutionSequence* ElseMerge = Em.MakeMergeNode();
        for (UEdGraphPin* FP : FalseOuts) {
            Em.Exec(FP, ElseMerge, TEXT("IfAnd.ElseMerge"));
        }
        ElseStart = ElseMerge->GetThenPinGivenIndex(0);
    }

    UEdGraphPin* EndElse = ElseStart;
    if (ElseFn && ElseStart) {
        CurrentExec = ElseStart;
        ElseFn();
        EndElse = CurrentExec;
    }

    Em.ClearBreakCache();
    if (EndThen && EndElse) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndThen, Merge, TEXT("IfAnd.MergeThen"));
        Em.Exec(EndElse, Merge, TEXT("IfAnd.MergeElse"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = EndThen ? EndThen : EndElse;
    }
}

void FK2Builder::IfOr(const TArray<TFunction<FK2Val()>>& CondFns, TFunctionRef<void()> ThenFn,
                      TFunction<void()> ElseFn) {
    if (!CurrentExec) return;
    if (CondFns.Num() == 0) { if (ElseFn) ElseFn(); return; }
    TArray<UEdGraphPin*> TrueOuts;
    for (int32 i = 0; i < CondFns.Num(); ++i) {
        if (!CurrentExec) break;
        FK2Val C = CondFns[i]();
        UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
        Em.ApplyValToPin(C, Br->GetConditionPin(), TEXT("IfOr.Cond"));
        Em.Exec(CurrentExec, Br, TEXT("IfOr.Exec"));
        TrueOuts.Add(Br->GetThenPin());
        CurrentExec = Br->GetElsePin();
        Em.ClearBreakCache();
    }

    // Else branch (all conditions false)
    UEdGraphPin* EndElse = CurrentExec;
    if (ElseFn && CurrentExec) {
        ElseFn();
        EndElse = CurrentExec;
    }

    // Single merged Then entry
    Em.AdvanceBranchY();
    Em.ClearBreakCache();
    UEdGraphPin* ThenStart = nullptr;
    if (TrueOuts.Num() == 1) {
        ThenStart = TrueOuts[0];
    } else if (TrueOuts.Num() > 1) {
        UK2Node_ExecutionSequence* ThenMerge = Em.MakeMergeNode();
        for (UEdGraphPin* TP : TrueOuts) {
            Em.Exec(TP, ThenMerge, TEXT("IfOr.ThenMerge"));
        }
        ThenStart = ThenMerge->GetThenPinGivenIndex(0);
    }
    UEdGraphPin* EndThen = nullptr;
    if (ThenStart) {
        CurrentExec = ThenStart;
        ThenFn();
        EndThen = CurrentExec;
    }

    Em.ClearBreakCache();
    if (EndThen && EndElse) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndThen, Merge, TEXT("IfOr.MergeThen"));
        Em.Exec(EndElse, Merge, TEXT("IfOr.MergeElse"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = EndThen ? EndThen : EndElse;
    }
}

FK2Val FK2Builder::Select(const FK2Val& Cond, const FEdGraphPinType& ResType,
                          TFunctionRef<FK2Val()> ThenValFn, TFunctionRef<FK2Val()> ElseValFn) {
    const FName SlotName = AllocTempVar(TEXT("sel"), ResType);
    IfElse(Cond,
           [&]() { SetTempVar(SlotName, ThenValFn()); },
           [&]() { SetTempVar(SlotName, ElseValFn()); });
    return GetTempVar(SlotName, ResType);
}

void FK2Builder::While(TFunctionRef<FK2Val()> CondFn, TFunctionRef<void()> BodyFn) {
    if (!CurrentExec) return;
    Em.BeginStatement();
    UK2Node_ExecutionSequence* LoopHead = Em.MakeMergeNode();
    Em.Exec(CurrentExec, LoopHead, TEXT("While.Enter"));
    CurrentExec = LoopHead->GetThenPinGivenIndex(0);
    Em.ClearBreakCache();

    FK2Val Cond = CondFn();
    UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
    Em.ApplyValToPin(Cond, Br->GetConditionPin(), TEXT("While.Cond"));
    Em.Exec(CurrentExec, Br, TEXT("While.Check"));

    UK2Node_ExecutionSequence* LoopExit = Em.MakeMergeNode();
    Em.Exec(Br->GetElsePin(), LoopExit, TEXT("While.Exit"));

    LoopStack.Push({ LoopHead, LoopExit });
    CurrentExec = Br->GetThenPin();
    Em.ClearBreakCache();
    BodyFn();
    if (CurrentExec) {
        Em.Exec(CurrentExec, LoopHead, TEXT("While.BackEdge"));
    }
    LoopStack.Pop();
    Em.ClearBreakCache();
    CurrentExec = LoopExit->GetThenPinGivenIndex(0);
}

void FK2Builder::ForRange(const FK2Val& StartVal, const FK2Val& EndExclusive,
                          TFunctionRef<void(const FK2Val& Idx)> BodyFn) {
    if (!CurrentExec) return;
    const FName IdxName = AllocTempVar(TEXT("idx"), FK2Emitter::PinInt());
    SetTempVar(IdxName, StartVal);

    UK2Node_ExecutionSequence* LoopHead = Em.MakeMergeNode();
    Em.Exec(CurrentExec, LoopHead, TEXT("ForRange.Enter"));
    CurrentExec = LoopHead->GetThenPinGivenIndex(0);
    Em.ClearBreakCache();

    FK2Val Cond = GetTempVar(IdxName, FK2Emitter::PinInt()) < EndExclusive;
    UK2Node_IfThenElse* Br = Em.SpawnNode<UK2Node_IfThenElse>([](UK2Node_IfThenElse*) {}, false);
    Em.ApplyValToPin(Cond, Br->GetConditionPin(), TEXT("ForRange.Cond"));
    Em.Exec(CurrentExec, Br, TEXT("ForRange.Check"));

    UK2Node_ExecutionSequence* StepMerge = Em.MakeMergeNode();
    UK2Node_ExecutionSequence* LoopExit = Em.MakeMergeNode();
    Em.Exec(Br->GetElsePin(), LoopExit, TEXT("ForRange.Exit"));

    LoopStack.Push({ StepMerge, LoopExit });
    CurrentExec = Br->GetThenPin();
    Em.ClearBreakCache();
    BodyFn(GetTempVar(IdxName, FK2Emitter::PinInt()));
    if (CurrentExec) {
        Em.Exec(CurrentExec, StepMerge, TEXT("ForRange.ToStep"));
    }
    LoopStack.Pop();

    CurrentExec = StepMerge->GetThenPinGivenIndex(0);
    Em.ClearBreakCache();
    SetTempVar(IdxName, GetTempVar(IdxName, FK2Emitter::PinInt()) + Int(1));
    Em.Exec(CurrentExec, LoopHead, TEXT("ForRange.BackEdge"));

    Em.ClearBreakCache();
    CurrentExec = LoopExit->GetThenPinGivenIndex(0);
}

void FK2Builder::ForEach(const FK2Val& ArrVal, TFunctionRef<void(const FK2Val& Idx, const FK2Val& Item)> BodyFn) {
    if (!CurrentExec) return;
    FEdGraphPinType ElemType = ArrVal.Type;
    ElemType.ContainerType = EPinContainerType::None;
    const FName ItemName = AllocTempVar(TEXT("item"), ElemType);
    ForRange(Int(0), ArrLen(ArrVal), [&](const FK2Val& Idx) {
        SetTempVar(ItemName, ArrGet(ArrVal, Idx));
        BodyFn(Idx, GetTempVar(ItemName, ElemType));
    });
}

void FK2Builder::Break() {
    if (LoopStack.Num() == 0) {
        Em.Diag.Error(TEXT("Break"), TEXT("Break() called outside of a loop"));
        return;
    }
    if (CurrentExec) {
        Em.Exec(CurrentExec, LoopStack.Last().BreakTarget, TEXT("Break"));
        CurrentExec = nullptr;
    }
}

void FK2Builder::Continue() {
    if (LoopStack.Num() == 0) {
        Em.Diag.Error(TEXT("Continue"), TEXT("Continue() called outside of a loop"));
        return;
    }
    if (CurrentExec) {
        Em.Exec(CurrentExec, LoopStack.Last().ContinueTarget, TEXT("Continue"));
        CurrentExec = nullptr;
    }
}

void FK2Builder::TryCast(const FK2Val& ObjVal, UClass* TargetClass,
                         TFunctionRef<void(const FK2Val& Casted)> ValidFn,
                         TFunction<void()> FailedFn) {
    if (!CurrentExec || !TargetClass) return;
    Em.BeginStatement();
    UK2Node_DynamicCast* CastNode = Em.SpawnNode<UK2Node_DynamicCast>([TargetClass](UK2Node_DynamicCast* N) {
        N->TargetType = TargetClass;
    }, false);
    if (!CastNode) return;
    Em.ApplyValToPin(ObjVal, CastNode->GetCastSourcePin(), TEXT("TryCast.Src"));
    Em.Exec(CurrentExec, CastNode, TEXT("TryCast.Exec"));

    Em.ClearBreakCache();
    CurrentExec = CastNode->GetValidCastPin();
    FK2Val CastedVal = MakeVal(CastNode->GetCastResultPin(), FK2Emitter::PinObject(TargetClass));
    if (Em.bIsEventGraph) {
        const FName SlotN = AllocTempVar(TEXT("cast"), FK2Emitter::PinObject(TargetClass));
        SetTempVar(SlotN, CastedVal);
        CastedVal = GetTempVar(SlotN, FK2Emitter::PinObject(TargetClass));
    }
    ValidFn(CastedVal);
    UEdGraphPin* EndValid = CurrentExec;

    Em.AdvanceBranchY();
    Em.ClearBreakCache();
    UEdGraphPin* EndFail = CastNode->GetInvalidCastPin();
    if (FailedFn) {
        CurrentExec = EndFail;
        FailedFn();
        EndFail = CurrentExec;
    }

    Em.ClearBreakCache();
    if (EndValid && EndFail) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndValid, Merge, TEXT("TryCast.MergeValid"));
        Em.Exec(EndFail, Merge, TEXT("TryCast.MergeFail"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = EndValid ? EndValid : EndFail;
    }
}

FK2Val FK2Builder::CastVal(const FK2Val& ObjVal, UClass* TargetClass) {
    const FEdGraphPinType ResType = FK2Emitter::PinObject(TargetClass);
    const FName SlotN = AllocTempVar(TEXT("cast"), ResType);
    TryCast(ObjVal, TargetClass,
            [&](const FK2Val& Casted) { SetTempVar(SlotN, Casted); },
            [&]() { SetTempVar(SlotN, NullObj(TargetClass)); });
    return GetTempVar(SlotN, ResType);
}

void FK2Builder::TryRow(UDataTable* Table, const FK2Val& RowNameVal,
                        TFunctionRef<void(const FK2Val& RowStruct)> FoundFn,
                        TFunction<void()> NotFoundFn) {
    if (!CurrentExec) return;
    if (!Table || !Table->RowStruct) {
        Em.Diag.Error(TEXT("TryRow"), TEXT("Null UDataTable or RowStruct"));
        return;
    }
    Em.BeginStatement();
    UK2Node_GetDataTableRow* Node = Em.SpawnNode<UK2Node_GetDataTableRow>([](UK2Node_GetDataTableRow*) {}, false);
    if (!Node) return;
    UEdGraphPin* TablePin = Node->GetDataTablePin();
    TablePin->DefaultObject = Table;
    Node->PinDefaultValueChanged(TablePin);
    Em.ApplyValToPin(RowNameVal, Node->GetRowNamePin(), TEXT("TryRow.RowName"));
    Em.Exec(CurrentExec, Node, TEXT("TryRow.Exec"));

    Em.ClearBreakCache();
    CurrentExec = Node->GetThenPin();
    FK2Val RowVal = MakeVal(Node->GetResultPin(), FK2Emitter::PinStruct(Table->RowStruct));
    if (Em.bIsEventGraph) {
        const FName SlotN = AllocTempVar(TEXT("row"), FK2Emitter::PinStruct(Table->RowStruct));
        SetTempVar(SlotN, RowVal);
        RowVal = GetTempVar(SlotN, FK2Emitter::PinStruct(Table->RowStruct));
    }
    FoundFn(RowVal);
    UEdGraphPin* EndFound = CurrentExec;

    Em.AdvanceBranchY();
    Em.ClearBreakCache();
    CurrentExec = Node->GetRowNotFoundPin();
    if (NotFoundFn) {
        NotFoundFn();
    } else {
        Print(Str(FString::Printf(TEXT("[K2 ERROR] Missing DataTable row in %s: "), *Table->GetName())) + RowNameVal, false);
    }
    UEdGraphPin* EndMissing = CurrentExec;

    Em.ClearBreakCache();
    if (EndFound && EndMissing) {
        UK2Node_ExecutionSequence* Merge = Em.MakeMergeNode();
        Em.Exec(EndFound, Merge, TEXT("TryRow.MergeFound"));
        Em.Exec(EndMissing, Merge, TEXT("TryRow.MergeMiss"));
        CurrentExec = Merge->GetThenPinGivenIndex(0);
    } else {
        CurrentExec = EndFound ? EndFound : EndMissing;
    }
}

FK2Val FK2Builder::SpawnActor(UClass* ActorClass, const FK2Val& TransformVal, const TArray<FK2Arg>& ExtraArgs) {
    if (!CurrentExec || !ActorClass) {
        Em.Diag.Error(TEXT("SpawnActor"), TEXT("Null ActorClass or inactive exec"));
        return FK2Val();
    }
    Em.BeginStatement();
    UK2Node_SpawnActorFromClass* Node = Em.SpawnNode<UK2Node_SpawnActorFromClass>([](UK2Node_SpawnActorFromClass*) {}, false);
    if (!Node) return FK2Val();
    if (UEdGraphPin* ClassPin = Node->GetClassPin()) {
        ClassPin->DefaultObject = ActorClass;
        Node->PinDefaultValueChanged(ClassPin);
    }
    // Private getters in UE 4.27 -> always use FindPin!
    Em.ApplyValToPin(TransformVal, Node->FindPin(TEXT("SpawnTransform")), TEXT("SpawnActor.Transform"));
    for (const FK2Arg& Arg : ExtraArgs) {
        if (!Arg.PinName.IsNone()) {
            UEdGraphPin* P = Node->FindPin(Arg.PinName);
            Em.ApplyValToPin(Arg.Value, P, TEXT("SpawnActor.ExtraArg"));
        }
    }
    EmitExecNode(Node, TEXT("SpawnActor"));
    return MakeVal(Node->GetResultPin(), FK2Emitter::PinObject(ActorClass));
}

FK2Val FK2Builder::LoadAsset(const FK2Val& PathStrVal, UClass* TargetClass) {
    FK2Val SoftPath = Call(UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), { PathStrVal });
    FK2Val SoftRef = Call(UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), { SoftPath });
    FK2Val Loaded = Call(UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), { SoftRef });
    if (!TargetClass || TargetClass == UObject::StaticClass()) {
        return Loaded;
    }
    return CastVal(Loaded, TargetClass);
}

void FK2Builder::AsyncLoadAsset(const FK2Val& PathStrVal, FName OnLoadedEventName) {
    if (!CurrentExec) return;
    if (!Em.bIsEventGraph) { Em.Diag.Error(TEXT("AsyncLoadAsset"), TEXT("EventGraph only")); return; }
    FK2Val SoftRef = Call(UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"),
        { Call(UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), { PathStrVal }) });
    UK2Node_CreateDelegate* CD = Em.SpawnNode<UK2Node_CreateDelegate>([OnLoadedEventName](UK2Node_CreateDelegate* N) { N->SetFunction(OnLoadedEventName); }, true);
    if (!CD) return;
    UEdGraphPin* DP = CD->GetDelegateOutPin();
    Call(UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset"), { FK2Arg::Named(TEXT("Asset"), SoftRef), FK2Arg::Named(TEXT("OnLoaded"), MakeVal(DP, DP->PinType)) });
}

FK2Val FK2Builder::CreateWidget(UClass* WidgetClass, const FK2Val& OwningPlayerVal) {
    FK2Val Created = Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), {
        FK2Arg::Named(TEXT("WidgetType"), Cls(WidgetClass)),
        FK2Arg::Named(TEXT("OwningPlayer"), OwningPlayerVal)
    });
    if (!WidgetClass || WidgetClass == UUserWidget::StaticClass()) {
        return Created;
    }
    return CastVal(Created, WidgetClass);
}

void FK2Builder::Delay(const FK2Val& SecondsVal) {
    if (!Em.bIsEventGraph) {
        Em.Diag.Error(TEXT("Delay"), TEXT("Latent Delay() is forbidden inside FunctionGraph; use EventGraph"));
        return;
    }
    Call(UKismetSystemLibrary::StaticClass(), TEXT("Delay"), { FK2Arg::Named(TEXT("Duration"), SecondsVal) });
}

static FMulticastDelegateProperty* FindDelegateProp(UClass* OwnerClass, FName DelegateName, FK2Diag& Diag, const TCHAR* Ctx) {
    if (!OwnerClass) { Diag.Error(Ctx, TEXT("Null OwnerClass")); return nullptr; }
    FMulticastDelegateProperty* Prop = CastField<FMulticastDelegateProperty>(OwnerClass->FindPropertyByName(DelegateName));
    if (!Prop) {
        Diag.Error(Ctx, FString::Printf(TEXT("MulticastDelegate '%s' not found on %s"), *DelegateName.ToString(), *OwnerClass->GetName()));
    }
    return Prop;
}

void FK2Builder::BindDelegate(const FK2Val& TargetObj, UClass* OwnerClass, FName DelegateName, FName HandlerName) {
    if (!CurrentExec) return;
    FMulticastDelegateProperty* MCProp = FindDelegateProp(OwnerClass, DelegateName, Em.Diag, TEXT("BindDelegate"));
    if (!MCProp) return;
    UK2Node_CreateDelegate* CreateDel = Em.SpawnNode<UK2Node_CreateDelegate>([HandlerName](UK2Node_CreateDelegate* N) {
        N->SetFunction(HandlerName);
    }, true);
    UK2Node_AddDelegate* AddDel = Em.SpawnNode<UK2Node_AddDelegate>([MCProp, OwnerClass](UK2Node_AddDelegate* N) {
        N->SetFromProperty(MCProp, false, OwnerClass);
    }, false);
    if (!CreateDel || !AddDel) return;
    Em.ApplyValToPin(TargetObj, AddDel->FindPin(UEdGraphSchema_K2::PN_Self), TEXT("BindDelegate.Self"));
    Em.Connect(CreateDel->GetDelegateOutPin(), AddDel->GetDelegatePin(), TEXT("BindDelegate.Del"));
    EmitExecNode(AddDel, TEXT("BindDelegate"));
}

void FK2Builder::UnbindDelegate(const FK2Val& TargetObj, UClass* OwnerClass, FName DelegateName, FName HandlerName) {
    if (!CurrentExec) return;
    FMulticastDelegateProperty* MCProp = FindDelegateProp(OwnerClass, DelegateName, Em.Diag, TEXT("UnbindDelegate"));
    if (!MCProp) return;
    UK2Node_CreateDelegate* CreateDel = Em.SpawnNode<UK2Node_CreateDelegate>([HandlerName](UK2Node_CreateDelegate* N) {
        N->SetFunction(HandlerName);
    }, true);
    UK2Node_RemoveDelegate* RemDel = Em.SpawnNode<UK2Node_RemoveDelegate>([MCProp, OwnerClass](UK2Node_RemoveDelegate* N) {
        N->SetFromProperty(MCProp, false, OwnerClass);
    }, false);
    if (!CreateDel || !RemDel) return;
    Em.ApplyValToPin(TargetObj, RemDel->FindPin(UEdGraphSchema_K2::PN_Self), TEXT("UnbindDelegate.Self"));
    Em.Connect(CreateDel->GetDelegateOutPin(), RemDel->GetDelegatePin(), TEXT("UnbindDelegate.Del"));
    EmitExecNode(RemDel, TEXT("UnbindDelegate"));
}

void FK2Builder::EmitDelegate(FName DispatcherName, const TArray<FK2Arg>& Args) {
    if (!CurrentExec || !Em.BP) return;
    UClass* ClsObj = Em.BP->SkeletonGeneratedClass ? Em.BP->SkeletonGeneratedClass.Get() : Em.BP->GeneratedClass.Get();
    FMulticastDelegateProperty* MCProp = ClsObj ? CastField<FMulticastDelegateProperty>(ClsObj->FindPropertyByName(DispatcherName)) : nullptr;
    if (!MCProp && Em.BP->GeneratedClass && Em.BP->GeneratedClass.Get() != ClsObj) {
        ClsObj = Em.BP->GeneratedClass.Get();
        MCProp = CastField<FMulticastDelegateProperty>(ClsObj->FindPropertyByName(DispatcherName));
    }
    if (!MCProp) {
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Em.BP);
        ClsObj = Em.BP->SkeletonGeneratedClass ? Em.BP->SkeletonGeneratedClass.Get() : Em.BP->GeneratedClass.Get();
        MCProp = FindDelegateProp(ClsObj, DispatcherName, Em.Diag, TEXT("EmitDelegate"));
    }
    if (!MCProp) return;
    UK2Node_CallDelegate* CallDel = Em.SpawnNode<UK2Node_CallDelegate>([MCProp, ClsObj](UK2Node_CallDelegate* N) {
        N->SetFromProperty(MCProp, true, ClsObj);
    }, false);
    if (!CallDel) return;
    if (MCProp->SignatureFunction) {
        TArray<UEdGraphPin*> SigPins;
        for (TFieldIterator<FProperty> It(MCProp->SignatureFunction); It; ++It) {
            if (It->HasAnyPropertyFlags(CPF_Parm)) {
                if (UEdGraphPin* P = CallDel->FindPin(It->GetFName())) SigPins.Add(P);
            }
        }
        int32 Pos = 0;
        for (const FK2Arg& Arg : Args) {
            UEdGraphPin* Target = !Arg.PinName.IsNone() ? CallDel->FindPin(Arg.PinName) : (Pos < SigPins.Num() ? SigPins[Pos++] : nullptr);
            Em.ApplyValToPin(Arg.Value, Target, TEXT("EmitDelegate.Arg"));
        }
    }
    EmitExecNode(CallDel, TEXT("EmitDelegate"));
}

void FK2Builder::Print(const FK2Val& MsgVal, bool bToScreen) {
    Call(UKismetSystemLibrary::StaticClass(), TEXT("PrintString"), {
        FK2Arg::Named(TEXT("InString"), MsgVal),
        FK2Arg::Named(TEXT("bPrintToScreen"), Bool(bToScreen)),
        FK2Arg::Named(TEXT("bPrintToLog"), Bool(true)),
        FK2Arg::Named(TEXT("Duration"), Float(0.0f))
    });
}

void FK2Builder::Return() {
    if (!CurrentExec) return;
    if (Em.bIsEventGraph) {
        CurrentExec = nullptr;
        return;
    }
    if (bHasReturnValue) {
        Em.Diag.Error(TEXT("Return"), TEXT("Bare Return() forbidden in non-void function; pass a value"));
        return;
    }
    if (PrimaryResult) {
        Em.Exec(CurrentExec, PrimaryResult, TEXT("Return.Void"));
    }
    CurrentExec = nullptr;
}

void FK2Builder::Return(const FK2Val& Val) {
    if (!CurrentExec) return;
    if (Em.bIsEventGraph) {
        Em.Diag.Error(TEXT("Return"), TEXT("Return(Val) is forbidden in EventGraph"));
        return;
    }
    if (!bHasReturnValue || RetLocalName.IsNone()) {
        Em.Diag.Error(TEXT("Return"), TEXT("Return(Val) forbidden in void function"));
        return;
    }
    SetTempVar(RetLocalName, Val);
    if (PrimaryResult && CurrentExec) {
        Em.Exec(CurrentExec, PrimaryResult, TEXT("Return.Val"));
    }
    CurrentExec = nullptr;
}
