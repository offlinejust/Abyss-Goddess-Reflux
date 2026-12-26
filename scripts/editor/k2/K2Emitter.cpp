#include "K2Emitter.h"

#include "AssetRegistryModule.h"
#include "FindInBlueprintManager.h"
#include "HAL/FileManager.h"
#include "K2Node.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_CallFunction.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_MakeStruct.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRK2Emitter, Log, All);

namespace {

bool ArePinTypesDirectlyCompatible(const FEdGraphPinType& Src, const FEdGraphPinType& Dst) {
    if (Dst.PinCategory == UEdGraphSchema_K2::PC_Wildcard) return true;
    if (Src.ContainerType != Dst.ContainerType) return false;
    if ((Src.PinCategory == UEdGraphSchema_K2::PC_Object && Dst.PinCategory == UEdGraphSchema_K2::PC_Interface) ||
        (Src.PinCategory == UEdGraphSchema_K2::PC_Interface && Dst.PinCategory == UEdGraphSchema_K2::PC_Object)) {
        return true;
    }
    if (Src.PinCategory == Dst.PinCategory) {
        if (Src.PinCategory == UEdGraphSchema_K2::PC_Object || Src.PinCategory == UEdGraphSchema_K2::PC_Class) {
            UClass* SrcC = Cast<UClass>(Src.PinSubCategoryObject.Get());
            UClass* DstC = Cast<UClass>(Dst.PinSubCategoryObject.Get());
            if (!SrcC || !DstC) return true;
            return SrcC->IsChildOf(DstC);
        }
        return true;
    }
    return false;
}

template <typename TStructNode>
bool EnableHiddenStructPin(TStructNode* Node, FName FieldName) {
    if (!Node || !Node->StructType) return false;
    for (FOptionalPinFromProperty& Opt : Node->ShowPinForProperties) {
        if (Opt.PropertyName == FieldName || Opt.PropertyFriendlyName.Equals(FieldName.ToString(), ESearchCase::IgnoreCase)) {
            if (!Opt.bShowPin) {
                Opt.bShowPin = true;
                Node->ReconstructNode();
                return true;
            }
        }
    }
    return false;
}

} // namespace

void FK2Diag::Error(const TCHAR* Context, const FString& Msg) {
    if (Errors.Num() < MaxErrors) {
        Errors.Add(FString::Printf(TEXT("[%s] %s"), Context ? Context : TEXT("K2"), *Msg));
    }
}

void FK2Diag::DumpToLog() const {
    for (const FString& E : Errors) {
        UE_LOG(LogDGRK2Emitter, Error, TEXT("K2_ERR: %s"), *E);
    }
}

FString FK2Diag::FormatSummary() const {
    return FString::Join(Errors, TEXT(" | "));
}

FEdGraphPinType FK2Emitter::PinBool() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Boolean; return T; }
FEdGraphPinType FK2Emitter::PinByte(UEnum* EnumObj) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Byte; T.PinSubCategoryObject = EnumObj; return T; }
FEdGraphPinType FK2Emitter::PinInt() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Int; return T; }
FEdGraphPinType FK2Emitter::PinInt64() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Int64; return T; }
FEdGraphPinType FK2Emitter::PinFloat() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Float; return T; }
FEdGraphPinType FK2Emitter::PinString() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_String; return T; }
FEdGraphPinType FK2Emitter::PinName() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Name; return T; }
FEdGraphPinType FK2Emitter::PinText() { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Text; return T; }
FEdGraphPinType FK2Emitter::PinStruct(UScriptStruct* S) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Struct; T.PinSubCategoryObject = S; return T; }
FEdGraphPinType FK2Emitter::PinObject(UClass* C) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Object; T.PinSubCategoryObject = C; return T; }
FEdGraphPinType FK2Emitter::PinClass(UClass* C) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Class; T.PinSubCategoryObject = C; return T; }
FEdGraphPinType FK2Emitter::PinSoftObject(UClass* C) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_SoftObject; T.PinSubCategoryObject = C; return T; }
FEdGraphPinType FK2Emitter::PinInterface(UClass* C) { FEdGraphPinType T; T.PinCategory = UEdGraphSchema_K2::PC_Interface; T.PinSubCategoryObject = C; return T; }
FEdGraphPinType FK2Emitter::PinArray(const FEdGraphPinType& E) { FEdGraphPinType T = E; T.ContainerType = EPinContainerType::Array; return T; }
FEdGraphPinType FK2Emitter::PinMap(const FEdGraphPinType& K, const FEdGraphPinType& V) {
    FEdGraphPinType T = K;
    T.ContainerType = EPinContainerType::Map;
    T.PinValueType.TerminalCategory = V.PinCategory;
    T.PinValueType.TerminalSubCategoryObject = V.PinSubCategoryObject;
    return T;
}

UBlueprint* FK2Emitter::CreateFreshBlueprint(
    const FString& PackagePath, const FString& AssetName, UClass* ParentClass,
    FK2Diag& OutDiag, EBlueprintType BPType, UClass* BlueprintClass, UClass* GeneratedClass) {
    FFindInBlueprintSearchManager::Get();
    if (!ParentClass) {
        OutDiag.Error(TEXT("CreateFreshBlueprint"), FString::Printf(TEXT("Null ParentClass for %s"), *AssetName));
        return nullptr;
    }
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) {
        OutDiag.Error(TEXT("CreateFreshBlueprint"), FString::Printf(TEXT("CreatePackage failed for %s"), *FullPkg));
        return nullptr;
    }
    Pkg->FullyLoad();

    if (UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Pkg, FName(*AssetName))) {
        Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Existing->ClearFlags(RF_Public | RF_Standalone);
    }

    UBlueprint* NewBP = FKismetEditorUtilities::CreateBlueprint(
        ParentClass, Pkg, FName(*AssetName), BPType, BlueprintClass, GeneratedClass);
    if (!NewBP) {
        OutDiag.Error(TEXT("CreateFreshBlueprint"), FString::Printf(TEXT("CreateBlueprint failed for %s"), *AssetName));
        return nullptr;
    }

    if (BPType == BPTYPE_FunctionLibrary || BPType == BPTYPE_Interface) {
        TArray<UEdGraph*> DefaultFuncs = NewBP->FunctionGraphs;
        for (UEdGraph* G : DefaultFuncs) {
            if (G) {
                FBlueprintEditorUtils::RemoveGraph(NewBP, G, EGraphRemoveFlags::None);
            }
        }
    } else if (UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(NewBP)) {
        TArray<UEdGraphNode*> StubNodes = EG->Nodes;
        for (UEdGraphNode* N : StubNodes) {
            EG->RemoveNode(N);
        }
    }
    return NewBP;
}

UBlueprint* FK2Emitter::CreateTransientBlueprint(
    const FString& TestName, UClass* ParentClass, FK2Diag& OutDiag,
    EBlueprintType BPType, UClass* BlueprintClass, UClass* GeneratedClass) {
    return CreateFreshBlueprint(TEXT("/Game/DGR_Mod/K2Tests"), TestName, ParentClass,
                                OutDiag, BPType, BlueprintClass, GeneratedClass);
}

bool FK2Emitter::CompileBlueprint(UBlueprint* InBP, FK2Diag& OutDiag) {
    if (!InBP) {
        OutDiag.Error(TEXT("CompileBlueprint"), TEXT("Null Blueprint"));
        return false;
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(InBP);
    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(InBP, EBlueprintCompileOptions::SkipGarbageCollection, &Results);
    if (Results.NumErrors != 0 || InBP->Status != BS_UpToDate) {
        FString Msg;
        for (const TSharedRef<FTokenizedMessage>& M : Results.Messages) {
            if (M->GetSeverity() == EMessageSeverity::Error || M->GetSeverity() == EMessageSeverity::Warning) {
                Msg += M->ToText().ToString() + TEXT(" ; ");
            }
        }
        OutDiag.Error(TEXT("CompileBlueprint"),
                      FString::Printf(TEXT("%s failed: errors=%d warnings=%d status=%d msgs=[%s]"),
                                      *InBP->GetName(), Results.NumErrors, Results.NumWarnings,
                                      static_cast<int32>(InBP->Status), *Msg));
        return false;
    }
    return true;
}

bool FK2Emitter::SaveBlueprint(UBlueprint* InBP, FK2Diag& OutDiag) {
    if (!InBP) {
        OutDiag.Error(TEXT("SaveBlueprint"), TEXT("Null Blueprint"));
        return false;
    }
    UPackage* Pkg = InBP->GetOutermost();
    if (!Pkg || Pkg->GetName().StartsWith(TEXT("/Game/DGR_Mod/K2Tests"))) {
        OutDiag.Error(TEXT("SaveBlueprint"), TEXT("Refusing to save K2Tests transient package to disk"));
        return false;
    }
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(InBP);
    if (!UPackage::SavePackage(Pkg, InBP, RF_Public | RF_Standalone, *Filename,
                               GError, nullptr, false, true, SAVE_NoError)) {
        OutDiag.Error(TEXT("SaveBlueprint"), FString::Printf(TEXT("SavePackage failed: %s"), *Filename));
        return false;
    }
    return true;
}

UEdGraph* FK2Emitter::RequireEventGraph(UBlueprint* InBP, FK2Diag& OutDiag) {
    UEdGraph* EG = InBP ? FBlueprintEditorUtils::FindEventGraph(InBP) : nullptr;
    if (!EG) {
        OutDiag.Error(TEXT("RequireEventGraph"),
                      FString::Printf(TEXT("Missing EventGraph on %s"), InBP ? *InBP->GetName() : TEXT("NULL")));
    }
    return EG;
}

bool FK2Emitter::AddVariable(UBlueprint* InBP, FName VarName, const FEdGraphPinType& PinType,
                             const FK2VarSpec& Spec, FK2Diag& OutDiag) {
    if (!InBP) {
        OutDiag.Error(TEXT("AddVariable"), TEXT("Null Blueprint"));
        return false;
    }
    if (!FBlueprintEditorUtils::AddMemberVariable(InBP, VarName, PinType, Spec.DefaultValue)) {
        OutDiag.Error(TEXT("AddVariable"),
                      FString::Printf(TEXT("AddMemberVariable failed for %s on %s"), *VarName.ToString(), *InBP->GetName()));
        return false;
    }

    if (Spec.bTransient) {
        FBlueprintEditorUtils::SetVariableTransientFlag(InBP, VarName, true);
    }

    if (Spec.bExposeOnSpawn) {
        for (FBPVariableDescription& V : InBP->NewVariables) {
            if (V.VarName == VarName) {
                V.PropertyFlags |= (CPF_ExposeOnSpawn | CPF_BlueprintVisible);
                break;
            }
        }
        FBlueprintEditorUtils::SetBlueprintOnlyEditableFlag(InBP, VarName, false);
    }

    if (Spec.bReplicated || Spec.bRepNotify) {
        const FName RepFuncName = FName(*(FString(TEXT("OnRep_")) + VarName.ToString()));
        if (Spec.bRepNotify) {
            UEdGraph* RepGraph = FindFunctionGraphByName(InBP, RepFuncName);
            if (!RepGraph) {
                RepGraph = FBlueprintEditorUtils::CreateNewGraph(
                    InBP, RepFuncName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
                FBlueprintEditorUtils::AddFunctionGraph<UClass>(InBP, RepGraph, true, nullptr);
            }
            UK2Node_FunctionEntry* RepEntry = FindFunctionEntry(RepGraph);
            UK2Node_FunctionResult* RepRes = FindOrCreateFunctionResult(RepGraph, OutDiag);
            if (RepEntry && RepRes) {
                UEdGraphPin* ThenPin = RepEntry->FindPin(UEdGraphSchema_K2::PN_Then);
                UEdGraphPin* ExecPin = RepRes->FindPin(UEdGraphSchema_K2::PN_Execute);
                if (ThenPin && ExecPin && ThenPin->LinkedTo.Num() == 0) {
                    GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(ThenPin, ExecPin);
                }
            }
        }
        for (FBPVariableDescription& V : InBP->NewVariables) {
            if (V.VarName == VarName) {
                V.PropertyFlags |= CPF_Net;
                if (Spec.bRepNotify) {
                    V.PropertyFlags |= CPF_RepNotify;
                    V.RepNotifyFunc = RepFuncName;
                }
                break;
            }
        }
        if (Spec.bRepNotify) {
            FBlueprintEditorUtils::SetBlueprintVariableRepNotifyFunc(InBP, VarName, RepFuncName);
        }
    }
    return true;
}

bool FK2Emitter::AddLocalVariable(UBlueprint* InBP, UEdGraph* FuncGraph, FName VarName,
                                  const FEdGraphPinType& PinType, const FString& DefaultVal, FK2Diag& OutDiag) {
    if (!InBP || !FuncGraph) {
        OutDiag.Error(TEXT("AddLocalVariable"), TEXT("Null Blueprint or FuncGraph"));
        return false;
    }
    if (!FBlueprintEditorUtils::AddLocalVariable(InBP, FuncGraph, VarName, PinType, DefaultVal)) {
        OutDiag.Error(TEXT("AddLocalVariable"),
                      FString::Printf(TEXT("AddLocalVariable failed for %s in %s"), *VarName.ToString(), *FuncGraph->GetName()));
        return false;
    }
    return true;
}

bool FK2Emitter::AddDispatcher(UBlueprint* InBP, FName Name, const TArray<FK2ParamSpec>& Params, FK2Diag& OutDiag) {
    if (!InBP) {
        OutDiag.Error(TEXT("AddDispatcher"), TEXT("Null Blueprint"));
        return false;
    }
    FEdGraphPinType DelPinType;
    DelPinType.PinCategory = UEdGraphSchema_K2::PC_MCDelegate;
    if (!FBlueprintEditorUtils::AddMemberVariable(InBP, Name, DelPinType)) {
        OutDiag.Error(TEXT("AddDispatcher"), FString::Printf(TEXT("AddMemberVariable failed for dispatcher %s"), *Name.ToString()));
        return false;
    }
    const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
    UEdGraph* SigGraph = FBlueprintEditorUtils::CreateNewGraph(
        InBP, Name, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    SigGraph->bEditable = false;
    Schema->CreateDefaultNodesForGraph(*SigGraph);
    Schema->CreateFunctionGraphTerminators(*SigGraph, static_cast<UClass*>(nullptr));
    Schema->AddExtraFunctionFlags(SigGraph, FUNC_BlueprintCallable | FUNC_BlueprintEvent | FUNC_Public);
    Schema->MarkFunctionEntryAsEditable(SigGraph, true);

    UK2Node_FunctionEntry* Entry = FindFunctionEntry(SigGraph);
    if (!Entry) {
        OutDiag.Error(TEXT("AddDispatcher"), FString::Printf(TEXT("Missing FunctionEntry on dispatcher %s"), *Name.ToString()));
        return false;
    }
    for (const FK2ParamSpec& P : Params) {
        if (!Entry->CreateUserDefinedPin(P.Name, P.PinType, EGPD_Output)) {
            OutDiag.Error(TEXT("AddDispatcher"), FString::Printf(TEXT("Failed adding param %s to dispatcher %s"), *P.Name.ToString(), *Name.ToString()));
            return false;
        }
    }
    InBP->DelegateSignatureGraphs.Add(SigGraph);
    return true;
}

UK2Node_FunctionResult* FK2Emitter::FindOrCreateFunctionResult(UEdGraph* FuncGraph, FK2Diag& OutDiag) {
    if (!FuncGraph) {
        OutDiag.Error(TEXT("FindOrCreateFunctionResult"), TEXT("Null FuncGraph"));
        return nullptr;
    }
    for (UEdGraphNode* N : FuncGraph->Nodes) {
        if (UK2Node_FunctionResult* R = Cast<UK2Node_FunctionResult>(N)) {
            return R;
        }
    }
    UK2Node_FunctionResult* Res = NewObject<UK2Node_FunctionResult>(FuncGraph);
    FuncGraph->AddNode(Res, false, false);
    Res->CreateNewGuid();
    Res->PostPlacedNewNode();
    if (Res->Pins.Num() == 0) {
        Res->AllocateDefaultPins();
    }
    Res->NodePosX = 960;
    Res->NodePosY = 0;
    return Res;
}

UEdGraph* FK2Emitter::FindFunctionGraphByName(UBlueprint* InBP, FName FuncName) {
    if (!InBP) return nullptr;
    for (const FBPInterfaceDescription& Iface : InBP->ImplementedInterfaces) {
        for (UEdGraph* G : Iface.Graphs) {
            if (G && G->GetFName() == FuncName) return G;
        }
    }
    for (UEdGraph* G : InBP->FunctionGraphs) {
        if (G && G->GetFName() == FuncName) return G;
    }
    return nullptr;
}

UK2Node_FunctionEntry* FK2Emitter::FindFunctionEntry(UEdGraph* FuncGraph) {
    if (!FuncGraph) return nullptr;
    for (UEdGraphNode* N : FuncGraph->Nodes) {
        if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) {
            return E;
        }
    }
    return nullptr;
}

FName FK2Emitter::NextTempName(const TCHAR* Prefix) {
    const TCHAR* P = Prefix ? Prefix : TEXT("t");
    for (;;) {
        const FName Candidate(*FString::Printf(TEXT("__k2_%s_%d"), P, ++TempCounter));
        bool bCollision = false;
        if (BP) {
            for (const FBPVariableDescription& V : BP->NewVariables) {
                if (V.VarName == Candidate) { bCollision = true; break; }
            }
            if (!bCollision && BP->ParentClass && BP->ParentClass->FindPropertyByName(Candidate)) {
                bCollision = true;
            }
        }
        if (!bCollision && !bIsEventGraph && Graph) {
            if (UK2Node_FunctionEntry* Entry = FindFunctionEntry(Graph)) {
                for (const FBPVariableDescription& LV : Entry->LocalVariables) {
                    if (LV.VarName == Candidate) { bCollision = true; break; }
                }
            }
        }
        if (!bCollision) return Candidate;
    }
}

bool FK2Emitter::Connect(UEdGraphPin* From, UEdGraphPin* To, const TCHAR* Context) {
    if (!From || !To) {
        Diag.Error(Context, FString::Printf(TEXT("Connect null pin: From=%s To=%s"),
                                            From ? *From->PinName.ToString() : TEXT("NULL"),
                                            To ? *To->PinName.ToString() : TEXT("NULL")));
        return false;
    }
    const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
    if (!Schema->TryCreateConnection(From, To)) {
        const FPinConnectionResponse Resp = Schema->CanCreateConnection(From, To);
        Diag.Error(Context, FString::Printf(TEXT("TryCreateConnection failed (%s -> %s): %s"),
                                            *From->PinName.ToString(), *To->PinName.ToString(), *Resp.Message.ToString()));
        return false;
    }
    return true;
}

bool FK2Emitter::Exec(UEdGraphPin* FromExecOut, UEdGraphNode* ToNode, const TCHAR* Context) {
    if (!FromExecOut || !ToNode) {
        Diag.Error(Context, FString::Printf(TEXT("Exec null arg: From=%s ToNode=%s"),
                                            FromExecOut ? *FromExecOut->PinName.ToString() : TEXT("NULL"),
                                            ToNode ? *ToNode->GetName() : TEXT("NULL")));
        return false;
    }
    if (UK2Node* K2N = Cast<UK2Node>(ToNode)) {
        if (K2N->IsNodePure()) {
            Diag.Error(Context, FString::Printf(TEXT("Attempted to wire Exec into Pure node '%s'"), *ToNode->GetName()));
            return false;
        }
    }
    UEdGraphPin* InExec = ToNode->FindPin(UEdGraphSchema_K2::PN_Execute);
    if (!InExec) {
        Diag.Error(Context, FString::Printf(TEXT("Target node '%s' has no PN_Execute pin"), *ToNode->GetName()));
        return false;
    }
    return Connect(FromExecOut, InExec, Context);
}

bool FK2Emitter::ApplyValToPin(const FK2Val& Val, UEdGraphPin* TargetPin, const TCHAR* Context) {
    if (!TargetPin) {
        Diag.Error(Context, TEXT("ApplyValToPin: TargetPin is null"));
        return false;
    }
    if (!Val.IsValid()) {
        Diag.Error(Context, FString::Printf(TEXT("ApplyValToPin: invalid FK2Val for pin '%s'"), *TargetPin->PinName.ToString()));
        return false;
    }
    if (Val.Pin != nullptr) {
        FK2Val Effective = Val;
        if (!ArePinTypesDirectlyCompatible(Val.Type, TargetPin->PinType)) {
            Effective = ConvertVal(Val, TargetPin->PinType, Context);
            if (!Effective.Pin) return false;
        }
        return Connect(Effective.Pin, TargetPin, Context);
    }

    // Constant literal — enforce strict type compatibility
    const FName Cat = TargetPin->PinType.PinCategory;
    const FName SrcCat = Val.Type.PinCategory;
    auto FailLit = [&](const TCHAR* Reason) {
        Diag.Error(Context, FString::Printf(TEXT("Literal %s -> %s pin '%s': %s"),
                                            *SrcCat.ToString(), *Cat.ToString(), *TargetPin->PinName.ToString(), Reason));
        return false;
    };
    if (Cat == UEdGraphSchema_K2::PC_Wildcard) return FailLit(TEXT("wildcard pin"));
    if (Cat == UEdGraphSchema_K2::PC_Text) {
        if (SrcCat != UEdGraphSchema_K2::PC_Text && SrcCat != UEdGraphSchema_K2::PC_String && SrcCat != UEdGraphSchema_K2::PC_Name) return FailLit(TEXT("type mismatch"));
        TargetPin->DefaultTextValue = Val.LiteralText.IsEmpty() ? FText::FromString(Val.LiteralDefault) : Val.LiteralText;
        return true;
    }
    if (Cat == UEdGraphSchema_K2::PC_Object || Cat == UEdGraphSchema_K2::PC_Class ||
        Cat == UEdGraphSchema_K2::PC_SoftObject || Cat == UEdGraphSchema_K2::PC_SoftClass ||
        Cat == UEdGraphSchema_K2::PC_Interface) {
        const bool bCatOk = (SrcCat == Cat) ||
            (SrcCat == UEdGraphSchema_K2::PC_Object && (Cat == UEdGraphSchema_K2::PC_Interface || Cat == UEdGraphSchema_K2::PC_SoftObject)) ||
            (SrcCat == UEdGraphSchema_K2::PC_Class && Cat == UEdGraphSchema_K2::PC_SoftClass);
        if (!bCatOk) return FailLit(TEXT("object/class mismatch"));
        if (Val.LiteralObject) {
            if (UClass* TargetCls = Cast<UClass>(TargetPin->PinType.PinSubCategoryObject.Get())) {
                if (Cat == UEdGraphSchema_K2::PC_Class || Cat == UEdGraphSchema_K2::PC_SoftClass) {
                    UClass* LitCls = Cast<UClass>(Val.LiteralObject);
                    if (!LitCls || !LitCls->IsChildOf(TargetCls)) return FailLit(TEXT("MetaClass mismatch"));
                } else if (Cat != UEdGraphSchema_K2::PC_Interface && !Val.LiteralObject->IsA(TargetCls)) {
                    return FailLit(TEXT("Object class mismatch"));
                }
            }
        }
        TargetPin->DefaultObject = Val.LiteralObject;
        TargetPin->DefaultValue = TEXT("");
        return true;
    }
    if (Cat == UEdGraphSchema_K2::PC_Struct) {
        if (SrcCat == UEdGraphSchema_K2::PC_Struct && TargetPin->PinType.PinSubCategoryObject.Get() == TBaseStructure<FKey>::Get() &&
            Val.Type.PinSubCategoryObject.Get() == TBaseStructure<FKey>::Get()) {
            TargetPin->DefaultValue = Val.LiteralDefault;
            return true;
        }
        return FailLit(TEXT("use MakeStruct for structs"));
    }
    const bool bScalarOk =
        (Cat == UEdGraphSchema_K2::PC_Boolean && SrcCat == UEdGraphSchema_K2::PC_Boolean) ||
        (Cat == UEdGraphSchema_K2::PC_Int && (SrcCat == UEdGraphSchema_K2::PC_Int || SrcCat == UEdGraphSchema_K2::PC_Byte)) ||
        (Cat == UEdGraphSchema_K2::PC_Int64 && (SrcCat == UEdGraphSchema_K2::PC_Int64 || SrcCat == UEdGraphSchema_K2::PC_Int || SrcCat == UEdGraphSchema_K2::PC_Byte)) ||
        (Cat == UEdGraphSchema_K2::PC_Float && (SrcCat == UEdGraphSchema_K2::PC_Float || SrcCat == UEdGraphSchema_K2::PC_Int || SrcCat == UEdGraphSchema_K2::PC_Byte)) ||
        ((Cat == UEdGraphSchema_K2::PC_String || Cat == UEdGraphSchema_K2::PC_Name) && (SrcCat == UEdGraphSchema_K2::PC_String || SrcCat == UEdGraphSchema_K2::PC_Name)) ||
        (Cat == UEdGraphSchema_K2::PC_Byte && SrcCat == UEdGraphSchema_K2::PC_Byte);
    if (!bScalarOk) return FailLit(TEXT("scalar mismatch"));
    if (Cat == UEdGraphSchema_K2::PC_Byte && Val.Type.PinSubCategoryObject.IsValid()) {
        if (TargetPin->PinType.PinSubCategoryObject.IsValid()) {
            if (TargetPin->PinType.PinSubCategoryObject != Val.Type.PinSubCategoryObject) return FailLit(TEXT("enum mismatch"));
            TargetPin->DefaultValue = Val.LiteralDefault;
        } else {
            TargetPin->DefaultValue = FString::FromInt(static_cast<int32>(Val.LiteralEnumValue));
        }
        return true;
    }
    TargetPin->DefaultValue = Val.LiteralDefault;
    return true;
}

FK2Val FK2Emitter::ConvertVal(const FK2Val& Val, const FEdGraphPinType& TargetType, const TCHAR* Context) {
    if (!Val.IsValid() || ArePinTypesDirectlyCompatible(Val.Type, TargetType)) {
        return Val;
    }
    UClass* ConvClass = nullptr;
    FName ConvFunc = NAME_None;
    FName InPinName = NAME_None;

    const FName S = Val.Type.PinCategory;
    const FName D = TargetType.PinCategory;
    if (S == UEdGraphSchema_K2::PC_Byte && D == UEdGraphSchema_K2::PC_Int) {
        ConvClass = UKismetMathLibrary::StaticClass(); ConvFunc = TEXT("Conv_ByteToInt"); InPinName = TEXT("InByte");
    } else if (S == UEdGraphSchema_K2::PC_Int && D == UEdGraphSchema_K2::PC_Float) {
        ConvClass = UKismetMathLibrary::StaticClass(); ConvFunc = TEXT("Conv_IntToFloat"); InPinName = TEXT("InInt");
    } else if (S == UEdGraphSchema_K2::PC_Int && D == UEdGraphSchema_K2::PC_Int64) {
        ConvClass = UKismetMathLibrary::StaticClass(); ConvFunc = TEXT("Conv_IntToInt64"); InPinName = TEXT("InInt");
    } else if (S == UEdGraphSchema_K2::PC_String && D == UEdGraphSchema_K2::PC_Text) {
        ConvClass = UKismetTextLibrary::StaticClass(); ConvFunc = TEXT("Conv_StringToText"); InPinName = TEXT("InString");
    } else if (S == UEdGraphSchema_K2::PC_Name && D == UEdGraphSchema_K2::PC_Text) {
        ConvClass = UKismetTextLibrary::StaticClass(); ConvFunc = TEXT("Conv_NameToText"); InPinName = TEXT("InName");
    } else if (S == UEdGraphSchema_K2::PC_Name && D == UEdGraphSchema_K2::PC_String) {
        ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_NameToString"); InPinName = TEXT("InName");
    } else if (S == UEdGraphSchema_K2::PC_String && D == UEdGraphSchema_K2::PC_Name) {
        ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_StringToName"); InPinName = TEXT("InString");
    } else if (S == UEdGraphSchema_K2::PC_Text && D == UEdGraphSchema_K2::PC_String) {
        ConvClass = UKismetTextLibrary::StaticClass(); ConvFunc = TEXT("Conv_TextToString"); InPinName = TEXT("InText");
    } else if (D == UEdGraphSchema_K2::PC_String) {
        if (S == UEdGraphSchema_K2::PC_Int) { ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_IntToString"); InPinName = TEXT("InInt"); }
        else if (S == UEdGraphSchema_K2::PC_Float) { ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_FloatToString"); InPinName = TEXT("InFloat"); }
        else if (S == UEdGraphSchema_K2::PC_Boolean) { ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_BoolToString"); InPinName = TEXT("InBool"); }
        else if (S == UEdGraphSchema_K2::PC_Byte) { ConvClass = UKismetStringLibrary::StaticClass(); ConvFunc = TEXT("Conv_ByteToString"); InPinName = TEXT("InByte"); }
    }

    if (!ConvClass || ConvFunc.IsNone()) {
        Diag.Error(Context, FString::Printf(TEXT("No implicit conversion from %s to %s"), *S.ToString(), *D.ToString()));
        return FK2Val();
    }
    UFunction* Fn = ConvClass->FindFunctionByName(ConvFunc);
    if (!Fn) {
        Diag.Error(Context, FString::Printf(TEXT("Conversion function %s not found"), *ConvFunc.ToString()));
        return FK2Val();
    }
    UK2Node_CallFunction* Node = SpawnNode<UK2Node_CallFunction>([Fn](UK2Node_CallFunction* N) {
        N->SetFromFunction(Fn);
    }, true);
    if (!Node) return FK2Val();

    UEdGraphPin* InPin = Node->FindPin(InPinName);
    if (!ApplyValToPin(Val, InPin, Context)) return FK2Val();

    FK2Val Out;
    Out.Pin = Node->GetReturnValuePin();
    Out.Type = Out.Pin ? Out.Pin->PinType : TargetType;
    Out.Owner = Val.Owner;
    return Out;
}

UK2Node_ExecutionSequence* FK2Emitter::MakeMergeNode() {
    UK2Node_ExecutionSequence* Node = SpawnNode<UK2Node_ExecutionSequence>([](UK2Node_ExecutionSequence*) {}, false);
    if (!Node) return nullptr;
    if (UEdGraphPin* ExtraThen = Node->GetThenPinGivenIndex(1)) {
        Node->RemovePinFromExecutionNode(ExtraThen);
    }
    return Node;
}

UEdGraphPin* FK2Emitter::FindStructPin(UEdGraphNode* Node, FName FieldName, EEdGraphPinDirection Dir, const TCHAR* Context) {
    if (!Node) {
        Diag.Error(Context, TEXT("FindStructPin: Node is null"));
        return nullptr;
    }
    const FString Target = FieldName.ToString();
    // 1. Exact PinName
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == Dir && P->PinName == FieldName) return P;
    }
    // 2. DisplayName (case-insensitive)
    TArray<UEdGraphPin*> Matches;
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == Dir && P->GetDisplayName().ToString().Equals(Target, ESearchCase::IgnoreCase)) {
            Matches.Add(P);
        }
    }
    if (Matches.Num() == 1) return Matches[0];
    if (Matches.Num() > 1) {
        Diag.Error(Context, FString::Printf(TEXT("Ambiguous struct field '%s' on %s"), *Target, *Node->GetName()));
        return nullptr;
    }
    // 3. UUserDefinedStruct prefix "<FieldName>_<digit>..."
    const FString Prefix = Target + TEXT("_");
    for (UEdGraphPin* P : Node->Pins) {
        if (!P || P->Direction != Dir) continue;
        const FString PName = P->PinName.ToString();
        if (PName.StartsWith(Prefix, ESearchCase::IgnoreCase) && PName.Len() > Prefix.Len() && FChar::IsDigit(PName[Prefix.Len()])) {
            Matches.Add(P);
        }
    }
    if (Matches.Num() == 1) return Matches[0];
    if (Matches.Num() > 1) {
        Diag.Error(Context, FString::Printf(TEXT("Ambiguous UDS field prefix '%s' on %s"), *Target, *Node->GetName()));
        return nullptr;
    }
    Diag.Error(Context, FString::Printf(TEXT("Struct field '%s' not found on %s"), *Target, *Node->GetName()));
    return nullptr;
}

UFunction* FK2Emitter::ResolveNativeStructFunc(const FString& MetaSpec) {
    if (MetaSpec.IsEmpty()) return nullptr;
    TArray<FString> Parts;
    MetaSpec.ParseIntoArray(Parts, TEXT("."), true);
    if (Parts.Num() < 2) return nullptr;
    const FString FuncName = Parts.Last();
    const FString ClassName = Parts[Parts.Num() - 2];
    UClass* Cls = FindObject<UClass>(ANY_PACKAGE, *ClassName);
    if (!Cls && (ClassName.StartsWith(TEXT("U")) || ClassName.StartsWith(TEXT("A")))) {
        Cls = FindObject<UClass>(ANY_PACKAGE, *ClassName.Mid(1));
    }
    return Cls ? Cls->FindFunctionByName(FName(*FuncName)) : nullptr;
}

UScriptStruct* FK2Emitter::FindStructByName(const FString& Name) {
    if (UScriptStruct* S = FindObject<UScriptStruct>(ANY_PACKAGE, *Name)) return S;
    if (Name.Len() > 1 && Name[0] == TEXT('F') && FChar::IsUpper(Name[1])) {
        if (UScriptStruct* S = FindObject<UScriptStruct>(ANY_PACKAGE, *Name.Mid(1))) return S;
    }
    return nullptr;
}

FK2Val FK2Emitter::MakeStruct(UScriptStruct* StructType, const TArray<FK2FieldInit>& Fields, const TCHAR* Context) {
    if (!StructType) {
        Diag.Error(Context, TEXT("MakeStruct: StructType is null"));
        return FK2Val();
    }
    const FString NativeMake = StructType->GetMetaData(TEXT("HasNativeMake"));
    if (UFunction* MakeFn = ResolveNativeStructFunc(NativeMake)) {
        UK2Node_CallFunction* CallNode = SpawnNode<UK2Node_CallFunction>([MakeFn](UK2Node_CallFunction* N) {
            N->SetFromFunction(MakeFn);
        }, true);
        if (!CallNode) return FK2Val();
        for (const FK2FieldInit& F : Fields) {
            UEdGraphPin* InPin = FindStructPin(CallNode, F.Name, EGPD_Input, Context);
            if (!InPin || !ApplyValToPin(F.Value, InPin, Context)) return FK2Val();
        }
        FK2Val Out;
        Out.Pin = CallNode->GetReturnValuePin();
        Out.Type = PinStruct(StructType);
        return Out;
    }

    UK2Node_MakeStruct* Node = SpawnNode<UK2Node_MakeStruct>([StructType](UK2Node_MakeStruct* N) {
        N->StructType = StructType;
        N->bMadeAfterOverridePinRemoval = true;
    }, true);
    if (!Node) return FK2Val();
    // Pass 1: expose all requested hidden pins ONCE before wiring any pin (prevents pin UAF!)
    bool bNeedReconstruct = false;
    for (const FK2FieldInit& F : Fields) {
        for (FOptionalPinFromProperty& Opt : Node->ShowPinForProperties) {
            if ((Opt.PropertyName == F.Name || Opt.PropertyFriendlyName.Equals(F.Name.ToString(), ESearchCase::IgnoreCase)) && !Opt.bShowPin) {
                Opt.bShowPin = true;
                bNeedReconstruct = true;
            }
        }
    }
    if (bNeedReconstruct) {
        Node->ReconstructNode();
    }
    // Pass 2: wire all requested fields onto stable pins
    for (const FK2FieldInit& F : Fields) {
        UEdGraphPin* InPin = FindStructPin(Node, F.Name, EGPD_Input, Context);
        if (!InPin || !ApplyValToPin(F.Value, InPin, Context)) return FK2Val();
    }
    UEdGraphPin* StructOut = nullptr;
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == EGPD_Output && P->PinName == StructType->GetFName()) {
            StructOut = P;
            break;
        }
    }
    if (!StructOut) {
        Diag.Error(Context, FString::Printf(TEXT("MakeStruct output pin not found for %s"), *StructType->GetName()));
        return FK2Val();
    }
    FK2Val Out;
    Out.Pin = StructOut;
    Out.Type = PinStruct(StructType);
    return Out;
}

FK2Val FK2Emitter::BreakStructField(const FK2Val& StructVal, FName FieldName, const TCHAR* Context) {
    if (!StructVal.Pin || StructVal.Type.PinCategory != UEdGraphSchema_K2::PC_Struct) {
        Diag.Error(Context, TEXT("BreakStructField requires a struct pin value"));
        return FK2Val();
    }
    UScriptStruct* StructType = Cast<UScriptStruct>(StructVal.Type.PinSubCategoryObject.Get());
    if (!StructType) {
        Diag.Error(Context, TEXT("BreakStructField: PinSubCategoryObject is not UScriptStruct"));
        return FK2Val();
    }

    UEdGraphNode* BreakNode = BreakStructCache.FindRef(StructVal.Pin);
    if (!BreakNode) {
        const FString NativeBreak = StructType->GetMetaData(TEXT("HasNativeBreak"));
        if (UFunction* BreakFn = ResolveNativeStructFunc(NativeBreak)) {
            UK2Node_CallFunction* CallNode = SpawnNode<UK2Node_CallFunction>([BreakFn](UK2Node_CallFunction* N) {
                N->SetFromFunction(BreakFn);
            }, true);
            if (!CallNode) return FK2Val();
            UEdGraphPin* StructIn = nullptr;
            for (UEdGraphPin* P : CallNode->Pins) {
                if (P && P->Direction == EGPD_Input && P->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct) {
                    StructIn = P;
                    break;
                }
            }
            if (!StructIn || !Connect(StructVal.Pin, StructIn, Context)) return FK2Val();
            BreakNode = CallNode;
        } else {
            UK2Node_BreakStruct* BS = SpawnNode<UK2Node_BreakStruct>([StructType](UK2Node_BreakStruct* N) {
                N->StructType = StructType;
                N->bMadeAfterOverridePinRemoval = true;
            }, true);
            if (!BS) return FK2Val();
            EnableHiddenStructPin(BS, FieldName);
            UEdGraphPin* StructIn = nullptr;
            for (UEdGraphPin* P : BS->Pins) {
                if (P && P->Direction == EGPD_Input && P->PinName == StructType->GetFName()) {
                    StructIn = P;
                    break;
                }
            }
            if (!StructIn || !Connect(StructVal.Pin, StructIn, Context)) return FK2Val();
            BreakNode = BS;
        }
        BreakStructCache.Add(StructVal.Pin, BreakNode);
    }

    // If cached BreakStruct does not expose FieldName (HiddenByDefault), spawn an uncached BreakStruct
    // instead of calling ReconstructNode() on the cached node (prevents dangling UEdGraphPin* UAF!).
    if (UK2Node_BreakStruct* CachedBS = Cast<UK2Node_BreakStruct>(BreakNode)) {
        bool bVisible = false;
        const FString Target = FieldName.ToString();
        const FString Prefix = Target + TEXT("_");
        for (UEdGraphPin* P : CachedBS->Pins) {
            if (!P || P->Direction != EGPD_Output) continue;
            const FString PN = P->PinName.ToString();
            if (P->PinName == FieldName || P->GetDisplayName().ToString().Equals(Target, ESearchCase::IgnoreCase) ||
                (PN.StartsWith(Prefix, ESearchCase::IgnoreCase) && PN.Len() > Prefix.Len() && FChar::IsDigit(PN[Prefix.Len()]))) {
                bVisible = true;
                break;
            }
        }
        if (!bVisible) {
            UK2Node_BreakStruct* FreshBS = SpawnNode<UK2Node_BreakStruct>([StructType](UK2Node_BreakStruct* N) {
                N->StructType = StructType;
                N->bMadeAfterOverridePinRemoval = true;
            }, true);
            if (!FreshBS) return FK2Val();
            EnableHiddenStructPin(FreshBS, FieldName);
            UEdGraphPin* StructIn = nullptr;
            for (UEdGraphPin* P : FreshBS->Pins) {
                if (P && P->Direction == EGPD_Input && P->PinName == StructType->GetFName()) {
                    StructIn = P;
                    break;
                }
            }
            if (!StructIn || !Connect(StructVal.Pin, StructIn, Context)) return FK2Val();
            BreakNode = FreshBS;
        }
    }

    UEdGraphPin* FieldPin = FindStructPin(BreakNode, FieldName, EGPD_Output, Context);
    if (!FieldPin) return FK2Val();

    FK2Val Out;
    Out.Pin = FieldPin;
    Out.Type = FieldPin->PinType;
    Out.Owner = StructVal.Owner;
    return Out;
}
