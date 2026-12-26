#pragma once

#include "CoreMinimal.h"
#include "AssetRegistryModule.h"
#include "BlueprintActionDatabase.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/DataTable.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "HAL/FileManager.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_CallArrayFunction.h"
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
#include "K2Node_Knot.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_Self.h"
#include "K2Node_SpawnActorFromClass.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/TextBlock.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

namespace DGRBP {

inline FEdGraphPinType MakePinType(FName Category, UObject* SubCatObj = nullptr,
                                   EPinContainerType Container = EPinContainerType::None) {
    FEdGraphPinType T;
    T.PinCategory = Category;
    T.PinSubCategoryObject = SubCatObj;
    T.ContainerType = Container;
    return T;
}

inline FEdGraphPinType MakeMapPinType(FName KeyCategory, UObject* KeySubCatObj,
                                      FName ValCategory, UObject* ValSubCatObj) {
    FEdGraphPinType T;
    T.PinCategory = KeyCategory;
    T.PinSubCategoryObject = KeySubCatObj;
    T.ContainerType = EPinContainerType::Map;
    T.PinValueType.TerminalCategory = ValCategory;
    T.PinValueType.TerminalSubCategoryObject = ValSubCatObj;
    return T;
}

inline UBlueprint* CreateFreshBlueprint(const FString& PackagePath, const FString& AssetName,
                                        UClass* ParentClass,
                                        UClass* BlueprintClass = UBlueprint::StaticClass(),
                                        UClass* GeneratedClass = UBlueprintGeneratedClass::StaticClass()) {
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Package = CreatePackage(*FullPkg);
    if (!Package) return nullptr;
    Package->FullyLoad();

    if (UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Package, FName(*AssetName))) {
        Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Existing->ClearFlags(RF_Public | RF_Standalone);
    }

    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        ParentClass, Package, FName(*AssetName), BPTYPE_Normal, BlueprintClass, GeneratedClass);
    if (!BP) return nullptr;

    // Clear default stub nodes in EventGraph so graphs are deterministic
    if (UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP)) {
        TArray<UEdGraphNode*> ToRemove = EG->Nodes;
        for (UEdGraphNode* N : ToRemove) {
            EG->RemoveNode(N);
        }
    }
    return BP;
}

inline bool CompileAndSaveBlueprint(UBlueprint* BP, FString& OutError) {
    if (!BP) {
        OutError = TEXT("Null Blueprint");
        return false;
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::SkipGarbageCollection, &Results);
    if (Results.NumErrors != 0 || BP->Status != BS_UpToDate) {
        FString MsgSummary;
        for (const TSharedRef<FTokenizedMessage>& M : Results.Messages) {
            if (M->GetSeverity() == EMessageSeverity::Error) {
                MsgSummary += M->ToText().ToString() + TEXT(" | ");
            }
        }
        OutError = FString::Printf(TEXT("Compile failed for %s: errors=%d warnings=%d status=%d msgs=[%s]"),
                                   *BP->GetName(), Results.NumErrors, Results.NumWarnings,
                                   static_cast<int32>(BP->Status), *MsgSummary);
        return false;
    }

    UPackage* Pkg = BP->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(BP);
    if (!UPackage::SavePackage(Pkg, BP, RF_Public | RF_Standalone, *Filename,
                               GError, nullptr, false, true, SAVE_NoError)) {
        OutError = FString::Printf(TEXT("SavePackage failed for %s"), *Filename);
        return false;
    }
    return true;
}

inline bool AddVariable(UBlueprint* BP, FName VarName, const FEdGraphPinType& PinType,
                        const FString& DefaultValue = TEXT(""),
                        bool bReplicated = false, bool bRepNotify = false) {
    if (!FBlueprintEditorUtils::AddMemberVariable(BP, VarName, PinType, DefaultValue)) {
        return false;
    }
    if (bReplicated || bRepNotify) {
        const FName RepFuncName = FName(*(FString(TEXT("OnRep_")) + VarName.ToString()));
        if (bRepNotify) {
            bool bHasGraph = false;
            for (UEdGraph* G : BP->FunctionGraphs) {
                if (G && G->GetFName() == RepFuncName) {
                    bHasGraph = true;
                    break;
                }
            }
            if (!bHasGraph) {
                UEdGraph* RepGraph = FBlueprintEditorUtils::CreateNewGraph(
                    BP, RepFuncName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
                FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, RepGraph, true, nullptr);
            }
        }
        for (FBPVariableDescription& Var : BP->NewVariables) {
            if (Var.VarName == VarName) {
                Var.PropertyFlags |= CPF_Net;
                if (bRepNotify) {
                    Var.PropertyFlags |= CPF_RepNotify;
                    Var.RepNotifyFunc = RepFuncName;
                }
                break;
            }
        }
        if (bRepNotify) {
            FBlueprintEditorUtils::SetBlueprintVariableRepNotifyFunc(BP, VarName, RepFuncName);
        }
    }
    return true;
}

inline void AddLocalVariable(UBlueprint* BP, UEdGraph* FuncGraph, FName VarName,
                             const FEdGraphPinType& PinType, const FString& DefaultValue = TEXT("")) {
    FBlueprintEditorUtils::AddLocalVariable(BP, FuncGraph, VarName, PinType, DefaultValue);
}

inline bool Connect(UEdGraphPin* A, UEdGraphPin* B) {
    if (!A || !B) return false;
    const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
    return Schema->TryCreateConnection(A, B);
}

inline bool Exec(UEdGraphNode* From, UEdGraphNode* To, FName OutPin = UEdGraphSchema_K2::PN_Then) {
    if (!From || !To) return false;
    UEdGraphPin* SrcPin = From->FindPin(OutPin);
    if (!SrcPin && OutPin == UEdGraphSchema_K2::PN_Then) {
        SrcPin = From->FindPin(TEXT("then_0"));
    }
    return Connect(SrcPin, To->FindPin(UEdGraphSchema_K2::PN_Execute));
}

template <typename TNode>
TNode* SpawnNode(UEdGraph* Graph, int32 X = 0, int32 Y = 0) {
    TNode* Node = NewObject<TNode>(Graph);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_Event* AddEventNode(UEdGraph* Graph, UClass* OwnerClass, FName FuncName, int32 X = 0, int32 Y = 0) {
    UK2Node_Event* Ev = NewObject<UK2Node_Event>(Graph);
    Ev->EventReference.SetExternalMember(FuncName, OwnerClass);
    Ev->bOverrideFunction = true;
    Graph->AddNode(Ev, false, false);
    Ev->CreateNewGuid();
    Ev->PostPlacedNewNode();
    Ev->AllocateDefaultPins();
    Ev->NodePosX = X;
    Ev->NodePosY = Y;
    return Ev;
}

inline UK2Node_CustomEvent* AddCustomEvent(UEdGraph* Graph, FName EventName, uint32 FunctionFlags = 0,
                                           int32 X = 0, int32 Y = 0) {
    UK2Node_CustomEvent* Ev = NewObject<UK2Node_CustomEvent>(Graph);
    Ev->CustomFunctionName = EventName;
    Ev->FunctionFlags |= FunctionFlags;
    Graph->AddNode(Ev, false, false);
    Ev->CreateNewGuid();
    Ev->PostPlacedNewNode();
    Ev->AllocateDefaultPins();
    Ev->NodePosX = X;
    Ev->NodePosY = Y;
    return Ev;
}

inline UEdGraphPin* AddCustomEventParam(UK2Node_CustomEvent* Ev, FName ParamName, const FEdGraphPinType& PinType) {
    return Ev->CreateUserDefinedPin(ParamName, PinType, EGPD_Output);
}

inline UK2Node_CallFunction* AddCall(UEdGraph* Graph, UClass* TargetClass, FName FuncName, int32 X = 0, int32 Y = 0) {
    UFunction* Func = TargetClass ? TargetClass->FindFunctionByName(FuncName) : nullptr;
    if (!Func) {
        UE_LOG(LogTemp, Error, TEXT("DGRBP::AddCall: Function %s not found on %s"),
               *FuncName.ToString(), TargetClass ? *TargetClass->GetName() : TEXT("NULL"));
        return nullptr;
    }
    UK2Node_CallFunction* Node = NewObject<UK2Node_CallFunction>(Graph);
    Node->SetFromFunction(Func);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_CallFunction* AddSelfCall(UEdGraph* Graph, FName FuncName, int32 X = 0, int32 Y = 0) {
    UK2Node_CallFunction* Node = NewObject<UK2Node_CallFunction>(Graph);
    Node->FunctionReference.SetSelfMember(FuncName);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_CallArrayFunction* AddArrayCall(UEdGraph* Graph, FName FuncName, int32 X = 0, int32 Y = 0) {
    UFunction* Func = UKismetArrayLibrary::StaticClass()->FindFunctionByName(FuncName);
    if (!Func) return nullptr;
    UK2Node_CallArrayFunction* Node = NewObject<UK2Node_CallArrayFunction>(Graph);
    Node->SetFromFunction(Func);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_VariableGet* AddVarGet(UEdGraph* Graph, FName VarName, int32 X = 0, int32 Y = 0,
                                      UClass* ExternalClass = nullptr) {
    UK2Node_VariableGet* Node = NewObject<UK2Node_VariableGet>(Graph);
    if (ExternalClass) {
        Node->VariableReference.SetExternalMember(VarName, ExternalClass);
    } else {
        Node->VariableReference.SetSelfMember(VarName);
    }
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_VariableSet* AddVarSet(UEdGraph* Graph, FName VarName, int32 X = 0, int32 Y = 0,
                                      UClass* ExternalClass = nullptr) {
    UK2Node_VariableSet* Node = NewObject<UK2Node_VariableSet>(Graph);
    if (ExternalClass) {
        Node->VariableReference.SetExternalMember(VarName, ExternalClass);
    } else {
        Node->VariableReference.SetSelfMember(VarName);
    }
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_VariableGet* AddLocalVarGet(UEdGraph* Graph, UEdGraph* ScopeGraph, FName VarName,
                                           int32 X = 0, int32 Y = 0) {
    UK2Node_VariableGet* Node = NewObject<UK2Node_VariableGet>(Graph);
    Node->VariableReference.SetLocalMember(VarName, ScopeGraph->GetName(), FGuid());
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_VariableSet* AddLocalVarSet(UEdGraph* Graph, UEdGraph* ScopeGraph, FName VarName,
                                           int32 X = 0, int32 Y = 0) {
    UK2Node_VariableSet* Node = NewObject<UK2Node_VariableSet>(Graph);
    Node->VariableReference.SetLocalMember(VarName, ScopeGraph->GetName(), FGuid());
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

inline UK2Node_IfThenElse* AddBranch(UEdGraph* Graph, int32 X = 0, int32 Y = 0) {
    UK2Node_IfThenElse* Node = SpawnNode<UK2Node_IfThenElse>(Graph, X, Y);
    Node->AllocateDefaultPins();
    return Node;
}

inline UK2Node_ExecutionSequence* AddSequence(UEdGraph* Graph, int32 NumOutputs = 2, int32 X = 0, int32 Y = 0) {
    UK2Node_ExecutionSequence* Node = SpawnNode<UK2Node_ExecutionSequence>(Graph, X, Y);
    Node->AllocateDefaultPins();
    for (int32 i = 2; i < NumOutputs; ++i) {
        Node->AddInputPin();
    }
    return Node;
}

inline UK2Node_DynamicCast* AddCast(UEdGraph* Graph, UClass* TargetClass, int32 X = 0, int32 Y = 0) {
    UK2Node_DynamicCast* Node = SpawnNode<UK2Node_DynamicCast>(Graph, X, Y);
    Node->TargetType = TargetClass;
    Node->AllocateDefaultPins();
    return Node;
}

inline UK2Node_SpawnActorFromClass* AddSpawnActor(UEdGraph* Graph, UClass* ActorClass, int32 X = 0, int32 Y = 0,
                                                  const FVector& Location = FVector::ZeroVector,
                                                  const FRotator& Rotation = FRotator::ZeroRotator) {
    UK2Node_SpawnActorFromClass* Node = SpawnNode<UK2Node_SpawnActorFromClass>(Graph, X, Y);
    Node->AllocateDefaultPins();
    if (UEdGraphPin* ClassPin = Node->GetClassPin()) {
        ClassPin->DefaultObject = ActorClass;
        Node->PinDefaultValueChanged(ClassPin);
    }
    if (UEdGraphPin* TransPin = Node->FindPin(TEXT("SpawnTransform"))) {
        UK2Node_CallFunction* MakeTr = AddCall(
            Graph, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), X - 240, Y + 140);
        if (MakeTr) {
            if (!Location.IsNearlyZero()) {
                if (UEdGraphPin* LocPin = MakeTr->FindPin(TEXT("Location"))) {
                    LocPin->DefaultValue = FString::Printf(TEXT("%.2f,%.2f,%.2f"), Location.X, Location.Y, Location.Z);
                }
            }
            if (!Rotation.IsNearlyZero()) {
                if (UEdGraphPin* RotPin = MakeTr->FindPin(TEXT("Rotation"))) {
                    RotPin->DefaultValue = FString::Printf(TEXT("%.2f,%.2f,%.2f"), Rotation.Pitch, Rotation.Yaw, Rotation.Roll);
                }
            }
            Connect(MakeTr->GetReturnValuePin(), TransPin);
        }
    }
    return Node;
}

inline UK2Node_GetDataTableRow* AddGetDataTableRow(UEdGraph* Graph, UDataTable* Table, int32 X = 0, int32 Y = 0) {
    UK2Node_GetDataTableRow* Node = SpawnNode<UK2Node_GetDataTableRow>(Graph, X, Y);
    Node->AllocateDefaultPins();
    if (Table) {
        if (UEdGraphPin* TablePin = Node->GetDataTablePin()) {
            TablePin->DefaultObject = Table;
            Node->PinDefaultValueChanged(TablePin);
        }
    }
    return Node;
}

inline UK2Node_BreakStruct* AddBreakStruct(UEdGraph* Graph, UScriptStruct* StructType, int32 X = 0, int32 Y = 0) {
    UK2Node_BreakStruct* Node = SpawnNode<UK2Node_BreakStruct>(Graph, X, Y);
    Node->StructType = StructType;
    Node->AllocateDefaultPins();
    return Node;
}

inline UEdGraphPin* FindStructPin(UK2Node_BreakStruct* Node, const FString& FieldName) {
    if (!Node) return nullptr;
    for (UEdGraphPin* P : Node->Pins) {
        if (!P || P->Direction != EGPD_Output) continue;
        if (P->PinName.ToString() == FieldName ||
            P->GetDisplayName().ToString() == FieldName ||
            P->PinName.ToString().StartsWith(FieldName + TEXT("_"))) {
            return P;
        }
    }
    UE_LOG(LogTemp, Error, TEXT("DGRBP::FindStructPin: field '%s' not found on BreakStruct"), *FieldName);
    return nullptr;
}

inline UK2Node_CallFunction* AddPrint(UEdGraph* Graph, const FString& Msg, int32 X = 0, int32 Y = 0,
                                      bool bToScreen = false) {
    UK2Node_CallFunction* Node = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("PrintString"), X, Y);
    if (!Node) return nullptr;
    if (UEdGraphPin* P = Node->FindPin(TEXT("InString"))) P->DefaultValue = Msg;
    if (UEdGraphPin* P = Node->FindPin(TEXT("bPrintToScreen"))) P->DefaultValue = bToScreen ? TEXT("true") : TEXT("false");
    if (UEdGraphPin* P = Node->FindPin(TEXT("bPrintToLog"))) P->DefaultValue = TEXT("true");
    if (UEdGraphPin* P = Node->FindPin(TEXT("Duration"))) P->DefaultValue = TEXT("4.0");
    return Node;
}

inline UK2Node_CallFunction* ExecRowNotFoundWithLog(UEdGraph* Graph, UK2Node_GetDataTableRow* GetRow,
                                                    UEdGraphNode* NextNode, int32 X = 0, int32 Y = 0) {
    if (!Graph || !GetRow) return nullptr;
    FString TableName = TEXT("UnknownDT");
    if (UEdGraphPin* TPin = GetRow->GetDataTablePin()) {
        if (TPin->DefaultObject) {
            TableName = TPin->DefaultObject->GetName();
        }
    }
    const FString Prefix = FString::Printf(TEXT("[DGR ERROR] Missing DataTable row in %s: "), *TableName);
    UK2Node_CallFunction* PrintNode = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("PrintString"), X, Y);
    if (!PrintNode) return nullptr;
    if (UEdGraphPin* P = PrintNode->FindPin(TEXT("bPrintToScreen"))) P->DefaultValue = TEXT("false");
    if (UEdGraphPin* P = PrintNode->FindPin(TEXT("bPrintToLog"))) P->DefaultValue = TEXT("true");
    if (UEdGraphPin* P = PrintNode->FindPin(TEXT("Duration"))) P->DefaultValue = TEXT("0.0");

    UEdGraphPin* KeyPin = GetRow->GetRowNamePin();
    if (KeyPin && KeyPin->LinkedTo.Num() > 0 && KeyPin->LinkedTo[0]) {
        UK2Node_CallFunction* NameToStr = AddCall(Graph, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), X - 360, Y + 120);
        Connect(KeyPin->LinkedTo[0], NameToStr->FindPin(TEXT("InName")));
        UK2Node_CallFunction* Concat = AddCall(Graph, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X - 180, Y + 120);
        if (UEdGraphPin* A = Concat->FindPin(TEXT("A"))) A->DefaultValue = Prefix;
        Connect(NameToStr->GetReturnValuePin(), Concat->FindPin(TEXT("B")));
        Connect(Concat->GetReturnValuePin(), PrintNode->FindPin(TEXT("InString")));
    } else {
        const FString LitKey = KeyPin ? KeyPin->DefaultValue : TEXT("<empty>");
        if (UEdGraphPin* P = PrintNode->FindPin(TEXT("InString"))) P->DefaultValue = Prefix + LitKey;
    }

    Exec(GetRow, PrintNode, GetRow->GetRowNotFoundPin()->PinName);
    if (NextNode) {
        Exec(PrintNode, NextNode);
    }
    return PrintNode;
}

inline UEdGraph* AddFunctionGraph(UBlueprint* BP, FName FuncName, UK2Node_FunctionEntry*& OutEntry) {
    UEdGraph* Graph = FBlueprintEditorUtils::CreateNewGraph(
        BP, FuncName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, Graph, true, nullptr);
    OutEntry = nullptr;
    for (UEdGraphNode* N : Graph->Nodes) {
        if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) {
            OutEntry = E;
            break;
        }
    }
    return Graph;
}

inline UEdGraph* RequireFunctionGraph(UBlueprint* BP, FName FuncName, UK2Node_FunctionEntry*& OutEntry, FString& OutErr) {
    OutEntry = nullptr;
    if (!BP) {
        OutErr = FString::Printf(TEXT("RequireFunctionGraph(%s): Null Blueprint"), *FuncName.ToString());
        return nullptr;
    }
    for (UEdGraph* G : BP->FunctionGraphs) {
        if (G && G->GetFName() == FuncName) {
            for (UEdGraphNode* N : G->Nodes) {
                if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) {
                    OutEntry = E;
                    break;
                }
            }
            if (!OutEntry) {
                OutErr = FString::Printf(TEXT("RequireFunctionGraph(%s on %s): FunctionEntry node missing"),
                                         *FuncName.ToString(), *BP->GetName());
                return nullptr;
            }
            return G;
        }
    }
    OutErr = FString::Printf(TEXT("RequireFunctionGraph(%s on %s): graph not found"),
                             *FuncName.ToString(), *BP->GetName());
    return nullptr;
}

inline UEdGraph* RequireEmptyFunctionGraph(UBlueprint* BP, FName FuncName, UK2Node_FunctionEntry*& OutEntry, FString& OutErr) {
    UEdGraph* G = RequireFunctionGraph(BP, FuncName, OutEntry, OutErr);
    if (!G) return nullptr;
    if (UEdGraphPin* ThenPin = OutEntry->FindPin(UEdGraphSchema_K2::PN_Then)) {
        if (ThenPin->LinkedTo.Num() > 0) {
            OutErr = FString::Printf(TEXT("RequireEmptyFunctionGraph(%s on %s): graph already implemented (post-patching forbidden)"),
                                     *FuncName.ToString(), *BP->GetName());
            return nullptr;
        }
    }
    return G;
}

inline UEdGraph* RequireEventGraph(UBlueprint* BP, FString& OutErr) {
    UEdGraph* EG = BP ? FBlueprintEditorUtils::FindEventGraph(BP) : nullptr;
    if (!EG) {
        OutErr = FString::Printf(TEXT("RequireEventGraph(%s): EventGraph missing"),
                                 BP ? *BP->GetName() : TEXT("NULL"));
    }
    return EG;
}

inline UEdGraphPin* RequirePin(UEdGraphNode* Node, FName PinName, FString& OutErr) {
    UEdGraphPin* P = Node ? Node->FindPin(PinName) : nullptr;
    if (!P) {
        OutErr = FString::Printf(TEXT("RequirePin(%s on %s): pin not found"),
                                 *PinName.ToString(), Node ? *Node->GetName() : TEXT("NULL"));
    }
    return P;
}

template <typename TAsset>
TAsset* RequireAsset(const TCHAR* AssetPath, FString& OutErr) {
    TAsset* Asset = LoadObject<TAsset>(nullptr, AssetPath);
    if (!Asset) {
        OutErr = FString::Printf(TEXT("RequireAsset: failed to load %s"), AssetPath);
    }
    return Asset;
}

inline bool RequireConnect(UEdGraphPin* A, UEdGraphPin* B, FString& OutErr, const TCHAR* Context = TEXT("")) {
    if (!Connect(A, B)) {
        OutErr = FString::Printf(TEXT("RequireConnect failed (%s): A=%s B=%s"),
                                 Context,
                                 A ? *A->PinName.ToString() : TEXT("NULL"),
                                 B ? *B->PinName.ToString() : TEXT("NULL"));
        return false;
    }
    return true;
}

inline bool RequireExec(UEdGraphNode* From, UEdGraphNode* To, FString& OutErr,
                        FName OutPin = UEdGraphSchema_K2::PN_Then, const TCHAR* Context = TEXT("")) {
    if (!Exec(From, To, OutPin)) {
        OutErr = FString::Printf(TEXT("RequireExec failed (%s): From=%s To=%s OutPin=%s"),
                                 Context,
                                 From ? *From->GetName() : TEXT("NULL"),
                                 To ? *To->GetName() : TEXT("NULL"),
                                 *OutPin.ToString());
        return false;
    }
    return true;
}

inline USCS_Node* AddSCSComponent(UBlueprint* BP, UClass* CompClass, FName CompName, USCS_Node* ParentNode = nullptr) {
    if (!BP || !BP->SimpleConstructionScript) return nullptr;
    USCS_Node* Node = BP->SimpleConstructionScript->CreateNode(CompClass, CompName);
    if (ParentNode) {
        ParentNode->AddChildNode(Node);
    } else {
        BP->SimpleConstructionScript->AddNode(Node);
    }
    return Node;
}

inline UK2Node_DynamicCast* AddSoftLoadObject(UEdGraph* Graph, UEdGraphPin* PathStrPin, UClass* TargetClass,
                                              int32 X, int32 Y, UEdGraphNode* Prev,
                                              FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* MakeSoft = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), X, Y + 140);
    Connect(PathStrPin, MakeSoft->FindPin(TEXT("PathString")));
    UK2Node_CallFunction* ToRef = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), X + 220, Y + 140);
    Connect(MakeSoft->GetReturnValuePin(), ToRef->FindPin(TEXT("SoftObjectPath")));
    UK2Node_CallFunction* LoadBlk = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), X + 460, Y);
    Connect(ToRef->GetReturnValuePin(), LoadBlk->FindPin(TEXT("Asset")));
    if (Prev) Exec(Prev, LoadBlk, PrevPin);
    UK2Node_DynamicCast* CastObj = AddCast(Graph, TargetClass, X + 740, Y);
    Connect(LoadBlk->GetReturnValuePin(), CastObj->GetCastSourcePin());
    Exec(LoadBlk, CastObj);
    return CastObj;
}

inline USoundClass* GetOrCreateVanillaSfxSoundClass() {
    const FString FullPath = TEXT("/Game/Audio/SoundControl/SoundClasses/SFX.SFX");
    if (USoundClass* Existing = LoadObject<USoundClass>(nullptr, *FullPath)) {
        return Existing;
    }
    UPackage* Pkg = CreatePackage(TEXT("/Game/Audio/SoundControl/SoundClasses/SFX"));
    if (!Pkg) return nullptr;
    USoundClass* Obj = NewObject<USoundClass>(Pkg, TEXT("SFX"), RF_Public | RF_Standalone);
    if (!Obj) return nullptr;
    FAssetRegistryModule::AssetCreated(Obj);
    Pkg->MarkPackageDirty();
    const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
    UPackage::SavePackage(Pkg, Obj, RF_Public | RF_Standalone, *File, GError, nullptr, false, true, SAVE_NoError);
    return Obj;
}

inline UEdGraphNode* AddPlaySound2DByPath(UEdGraph* Graph, UEdGraphPin* PathStrPin, int32 X, int32 Y,
                                          UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* LenN = AddCall(Graph, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, Y + 140);
    Connect(PathStrPin, LenN->FindPin(TEXT("S")));
    UK2Node_CallFunction* Gt0 = AddCall(Graph, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 160, Y + 140);
    Connect(LenN->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
    Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_IfThenElse* Br = AddBranch(Graph, X + 320, Y);
    if (Prev) Exec(Prev, Br, PrevPin);
    Connect(Gt0->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_DynamicCast* CastSW = AddSoftLoadObject(Graph, PathStrPin, USoundWave::StaticClass(), X + 520, Y - 60, Br, UEdGraphSchema_K2::PN_Then);
    UK2Node_CallFunction* PlayN = AddCall(Graph, UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), X + 1540, Y - 60);
    Connect(CastSW->GetCastResultPin(), PlayN->FindPin(TEXT("Sound")));
    Exec(CastSW, PlayN);

    UK2Node_CallFunction* PrintFail = AddPrint(Graph, TEXT("[DGR_MOD] ERROR: PlaySound2DByPath failed to load SoundWave"), X + 1540, Y + 180, false);
    Connect(PathStrPin, PrintFail->FindPin(TEXT("InString")));
    Exec(CastSW, PrintFail, UEdGraphSchema_K2::PN_CastFailed);

    UK2Node_ExecutionSequence* Merge = AddSequence(Graph, 1, X + 1900, Y);
    Exec(PlayN, Merge);
    Exec(PrintFail, Merge);
    Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* AddPlaySoundAtLocationByPath(UEdGraph* Graph, UEdGraphPin* PathStrPin, const FVector& Loc,
                                                  int32 X, int32 Y, UEdGraphNode* Prev,
                                                  FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* LenN = AddCall(Graph, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, Y + 140);
    Connect(PathStrPin, LenN->FindPin(TEXT("S")));
    UK2Node_CallFunction* Gt0 = AddCall(Graph, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 160, Y + 140);
    Connect(LenN->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
    Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_IfThenElse* Br = AddBranch(Graph, X + 320, Y);
    if (Prev) Exec(Prev, Br, PrevPin);
    Connect(Gt0->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_DynamicCast* CastSW = AddSoftLoadObject(Graph, PathStrPin, USoundWave::StaticClass(), X + 520, Y - 60, Br, UEdGraphSchema_K2::PN_Then);
    UK2Node_CallFunction* PlayN = AddCall(Graph, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), X + 1540, Y - 60);
    Connect(CastSW->GetCastResultPin(), PlayN->FindPin(TEXT("Sound")));
    if (UEdGraphPin* LocPin = PlayN->FindPin(TEXT("Location"))) {
        LocPin->DefaultValue = FString::Printf(TEXT("%.1f,%.1f,%.1f"), Loc.X, Loc.Y, Loc.Z);
    }
    Exec(CastSW, PlayN);

    UK2Node_CallFunction* PrintFail = AddPrint(Graph, TEXT("[DGR_MOD] ERROR: PlaySoundAtLocationByPath failed to load SoundWave"), X + 1540, Y + 180, false);
    Connect(PathStrPin, PrintFail->FindPin(TEXT("InString")));
    Exec(CastSW, PrintFail, UEdGraphSchema_K2::PN_CastFailed);

    UK2Node_ExecutionSequence* Merge = AddSequence(Graph, 1, X + 1900, Y);
    Exec(PlayN, Merge);
    Exec(PrintFail, Merge);
    Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UEdGraphNode* AddSetTextStr(UEdGraph* Graph, const TCHAR* WidgetVarName, UEdGraphPin* StrPin,
                                   int32 X, int32 Y, UEdGraphNode* Prev,
                                   FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetW = AddVarGet(Graph, WidgetVarName, X, Y + 120);
    UEdGraphPin* WPin = GetW->FindPin(WidgetVarName);
    if (!WPin) {
        UE_LOG(LogTemp, Error, TEXT("DGRBP::AddSetTextStr: variable pin '%s' not found in graph '%s'"),
               WidgetVarName, Graph ? *Graph->GetName() : TEXT("NULL"));
    }
    UK2Node_CallFunction* ValW = AddCall(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), X + 180, Y + 120);
    Connect(WPin, ValW->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* Br = AddBranch(Graph, X + 360, Y);
    if (Prev) Exec(Prev, Br, PrevPin);
    Connect(ValW->GetReturnValuePin(), Br->GetConditionPin());

    UK2Node_CallFunction* ToTxt = AddCall(Graph, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), X + 540, Y + 120);
    Connect(StrPin, ToTxt->FindPin(TEXT("InString")));
    UK2Node_CallFunction* SetTxt = AddCall(Graph, UTextBlock::StaticClass(), TEXT("SetText"), X + 760, Y - 40);
    Connect(WPin, SetTxt->FindPin(UEdGraphSchema_K2::PN_Self));
    Connect(ToTxt->GetReturnValuePin(), SetTxt->FindPin(TEXT("InText")));
    Exec(Br, SetTxt, UEdGraphSchema_K2::PN_Then);

    UK2Node_ExecutionSequence* Merge = AddSequence(Graph, 1, X + 1040, Y);
    Exec(SetTxt, Merge);
    Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
    return Merge;
}

inline UObject* GetOrCreateVanillaStubAsset(const FString& PackagePath, const FString& AssetName, UClass* AssetClass) {
    const FString FullObjPath = FString::Printf(TEXT("%s/%s.%s"), *PackagePath, *AssetName, *AssetName);
    if (UObject* Existing = LoadObject<UObject>(nullptr, *FullObjPath)) {
        return Existing;
    }
    const FString FullPkgName = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkgName);
    if (!Pkg) return nullptr;
    UObject* Obj = NewObject<UObject>(Pkg, AssetClass, FName(*AssetName), RF_Public | RF_Standalone);
    if (!Obj) return nullptr;
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        FullPkgName, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(Obj);
    UPackage::SavePackage(Pkg, Obj, RF_Public | RF_Standalone, *Filename,
                          GError, nullptr, false, true, SAVE_NoError);
    return Obj;
}

} // namespace DGRBP

namespace DGRFemme {
inline UObject* GetOrCreateVanillaStubAsset(const FString& PackagePath, const FString& AssetName, UClass* AssetClass) {
    return DGRBP::GetOrCreateVanillaStubAsset(PackagePath, AssetName, AssetClass);
}
} // namespace DGRFemme
