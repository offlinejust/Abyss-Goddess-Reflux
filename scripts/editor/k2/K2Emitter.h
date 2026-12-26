#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/BlueprintEditorUtils.h"

class FK2Builder;
class UK2Node_ExecutionSequence;
class UK2Node_FunctionEntry;
class UK2Node_FunctionResult;

struct FK2Diag {
    static constexpr int32 MaxErrors = 50;
    TArray<FString> Errors;

    void Error(const TCHAR* Context, const FString& Msg);
    bool HasErrors() const { return Errors.Num() > 0; }
    int32 ErrorCount() const { return Errors.Num(); }
    void Clear() { Errors.Reset(); }
    void DumpToLog() const;
    FString FormatSummary() const;
};

struct FK2Val {
    UEdGraphPin* Pin = nullptr;
    FEdGraphPinType Type;
    bool bIsLiteral = false;
    FString LiteralDefault;
    int64 LiteralEnumValue = 0;
    UObject* LiteralObject = nullptr;
    FText LiteralText;
    FK2Builder* Owner = nullptr;

    bool IsValid() const { return Pin != nullptr || bIsLiteral; }
    bool IsLiteral() const { return bIsLiteral && Pin == nullptr; }

    // Fluent operators (implemented in K2Builder.cpp / K2Builder.h; require Owner != nullptr)
    FK2Val operator+(const FK2Val& Rhs) const;
    FK2Val operator-(const FK2Val& Rhs) const;
    FK2Val operator*(const FK2Val& Rhs) const;
    FK2Val operator/(const FK2Val& Rhs) const;
    FK2Val operator%(const FK2Val& Rhs) const;
    FK2Val operator-() const;
    FK2Val operator!() const;
    FK2Val operator==(const FK2Val& Rhs) const;
    FK2Val operator!=(const FK2Val& Rhs) const;
    FK2Val operator<(const FK2Val& Rhs) const;
    FK2Val operator<=(const FK2Val& Rhs) const;
    FK2Val operator>(const FK2Val& Rhs) const;
    FK2Val operator>=(const FK2Val& Rhs) const;

    // Scalar literal overloads (inline in K2Builder.h)
    FK2Val operator+(int32 Rhs) const;
    FK2Val operator-(int32 Rhs) const;
    FK2Val operator*(int32 Rhs) const;
    FK2Val operator/(int32 Rhs) const;
    FK2Val operator%(int32 Rhs) const;
    FK2Val operator==(int32 Rhs) const;
    FK2Val operator!=(int32 Rhs) const;
    FK2Val operator<(int32 Rhs) const;
    FK2Val operator<=(int32 Rhs) const;
    FK2Val operator>(int32 Rhs) const;
    FK2Val operator>=(int32 Rhs) const;

    FK2Val operator+(float Rhs) const;
    FK2Val operator-(float Rhs) const;
    FK2Val operator*(float Rhs) const;
    FK2Val operator/(float Rhs) const;
    FK2Val operator==(float Rhs) const;
    FK2Val operator!=(float Rhs) const;
    FK2Val operator<(float Rhs) const;
    FK2Val operator<=(float Rhs) const;
    FK2Val operator>(float Rhs) const;
    FK2Val operator>=(float Rhs) const;

    FK2Val operator+(const TCHAR* Rhs) const;
    FK2Val operator==(const TCHAR* Rhs) const;
    FK2Val operator!=(const TCHAR* Rhs) const;

    FK2Val operator==(FName Rhs) const;
    FK2Val operator!=(FName Rhs) const;

    FK2Val Field(FName FieldName) const;
    FK2Val IsValidObj() const;
};

struct FK2VarSpec {
    FString DefaultValue;
    bool bReplicated = false;
    bool bRepNotify = false;
    bool bTransient = false;
    bool bExposeOnSpawn = false;
};

struct FK2FieldInit {
    FName Name;
    FK2Val Value;
};

struct FK2ParamSpec {
    FName Name;
    FEdGraphPinType PinType;
    bool bIsOut = false;
    bool bIsRef = false;
    FString DefaultValue;

    static FK2ParamSpec In(FName InName, const FEdGraphPinType& InType, const FString& Def = TEXT("")) {
        FK2ParamSpec P;
        P.Name = InName;
        P.PinType = InType;
        P.DefaultValue = Def;
        return P;
    }
    static FK2ParamSpec Out(FName InName, const FEdGraphPinType& InType) {
        FK2ParamSpec P;
        P.Name = InName;
        P.PinType = InType;
        P.bIsOut = true;
        return P;
    }
    static FK2ParamSpec Ref(FName InName, const FEdGraphPinType& InType) {
        FK2ParamSpec P;
        P.Name = InName;
        P.PinType = InType;
        P.bIsRef = true;
        return P;
    }
};

class FK2Emitter {
public:
    UBlueprint* BP = nullptr;
    UEdGraph* Graph = nullptr;
    bool bIsEventGraph = false;
    FK2Diag& Diag;

    int32 CursorX = 0;
    int32 CursorY = 0;
    int32 PureCursorY = 160;
    int32 TempCounter = 0;
    TMap<UEdGraphPin*, UEdGraphNode*> BreakStructCache;

    FK2Emitter(UBlueprint* InBP, UEdGraph* InGraph, bool bInEventGraph, FK2Diag& InDiag)
        : BP(InBP), Graph(InGraph), bIsEventGraph(bInEventGraph), Diag(InDiag) {}

    // Pin type factories (UE 4.27 exact categories)
    static FEdGraphPinType PinBool();
    static FEdGraphPinType PinByte(UEnum* EnumObj = nullptr);
    static FEdGraphPinType PinInt();
    static FEdGraphPinType PinInt64();
    static FEdGraphPinType PinFloat();
    static FEdGraphPinType PinString();
    static FEdGraphPinType PinName();
    static FEdGraphPinType PinText();
    static FEdGraphPinType PinStruct(UScriptStruct* StructObj);
    static FEdGraphPinType PinObject(UClass* ClassObj);
    static FEdGraphPinType PinClass(UClass* MetaClass);
    static FEdGraphPinType PinSoftObject(UClass* ClassObj);
    static FEdGraphPinType PinInterface(UClass* InterfaceClass);
    static FEdGraphPinType PinArray(const FEdGraphPinType& ElemType);
    static FEdGraphPinType PinMap(const FEdGraphPinType& KeyType, const FEdGraphPinType& ValType);

    // Blueprint & asset lifecycle
    static UBlueprint* CreateFreshBlueprint(
        const FString& PackagePath, const FString& AssetName, UClass* ParentClass,
        FK2Diag& OutDiag, EBlueprintType BPType = BPTYPE_Normal,
        UClass* BlueprintClass = UBlueprint::StaticClass(),
        UClass* GeneratedClass = UBlueprintGeneratedClass::StaticClass());
    static UBlueprint* CreateTransientBlueprint(
        const FString& TestName, UClass* ParentClass, FK2Diag& OutDiag,
        EBlueprintType BPType = BPTYPE_Normal,
        UClass* BlueprintClass = UBlueprint::StaticClass(),
        UClass* GeneratedClass = UBlueprintGeneratedClass::StaticClass());
    static bool CompileBlueprint(UBlueprint* InBP, FK2Diag& OutDiag);
    static bool SaveBlueprint(UBlueprint* InBP, FK2Diag& OutDiag);
    static UEdGraph* RequireEventGraph(UBlueprint* InBP, FK2Diag& OutDiag);

    // Variables, locals, dispatchers, and graphs
    static bool AddVariable(UBlueprint* InBP, FName VarName, const FEdGraphPinType& PinType,
                            const FK2VarSpec& Spec, FK2Diag& OutDiag);
    static bool AddLocalVariable(UBlueprint* InBP, UEdGraph* FuncGraph, FName VarName,
                                 const FEdGraphPinType& PinType, const FString& DefaultVal, FK2Diag& OutDiag);
    static bool AddDispatcher(UBlueprint* InBP, FName Name, const TArray<FK2ParamSpec>& Params, FK2Diag& OutDiag);
    static UK2Node_FunctionResult* FindOrCreateFunctionResult(UEdGraph* FuncGraph, FK2Diag& OutDiag);
    static UEdGraph* FindFunctionGraphByName(UBlueprint* InBP, FName FuncName);
    static UK2Node_FunctionEntry* FindFunctionEntry(UEdGraph* FuncGraph);

    // Auto-layout helpers
    void BeginStatement() { PureCursorY = CursorY + 160; }
    void AdvanceBranchY() { CursorY += 320; PureCursorY = CursorY + 160; }
    void ClearBreakCache() { BreakStructCache.Reset(); }
    FName NextTempName(const TCHAR* Prefix);

    template <typename TNode, typename TSetupFn>
    TNode* SpawnNode(TSetupFn&& SetupFn, bool bIsPure = false) {
        if (!Graph) {
            Diag.Error(TEXT("SpawnNode"), TEXT("Graph is null"));
            return nullptr;
        }
        TNode* Node = NewObject<TNode>(Graph);
        SetupFn(Node);
        Graph->AddNode(Node, false, false);
        Node->CreateNewGuid();
        Node->PostPlacedNewNode();
        if (Node->Pins.Num() == 0) {
            Node->AllocateDefaultPins();
        }
        if (bIsPure) {
            Node->NodePosX = CursorX - 180;
            Node->NodePosY = PureCursorY;
            PureCursorY += 90;
        } else {
            Node->NodePosX = CursorX;
            Node->NodePosY = CursorY;
            CursorX += 280;
        }
        return Node;
    }

    // Strict fail-fast wiring
    bool Connect(UEdGraphPin* From, UEdGraphPin* To, const TCHAR* Context);
    bool Exec(UEdGraphPin* FromExecOut, UEdGraphNode* ToNode, const TCHAR* Context);
    bool ApplyValToPin(const FK2Val& Val, UEdGraphPin* TargetPin, const TCHAR* Context);
    FK2Val ConvertVal(const FK2Val& Val, const FEdGraphPinType& TargetType, const TCHAR* Context);
    UK2Node_ExecutionSequence* MakeMergeNode();

    // Struct helpers (HasNativeMake/HasNativeBreak + UK2Node_MakeStruct/BreakStruct + UUserDefinedStruct)
    UEdGraphPin* FindStructPin(UEdGraphNode* Node, FName FieldName, EEdGraphPinDirection Dir, const TCHAR* Context);
    FK2Val MakeStruct(UScriptStruct* StructType, const TArray<FK2FieldInit>& Fields, const TCHAR* Context);
    FK2Val BreakStructField(const FK2Val& StructVal, FName FieldName, const TCHAR* Context);

    static UFunction* ResolveNativeStructFunc(const FString& MetaSpec);
    static UScriptStruct* FindStructByName(const FString& Name);
};
