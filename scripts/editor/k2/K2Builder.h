#pragma once

#include "K2Emitter.h"
#include "Templates/Function.h"

class UDataTable;
class UUserWidget;
class UK2Node_CustomEvent;
class UK2Node_Event;

struct FK2Arg {
    FName PinName = NAME_None; // NAME_None => positional
    FK2Val Value;
    FK2Val* OutTarget = nullptr;
    bool bIsOut = false;
    bool bIsRef = false;

    FK2Arg() = default;
    FK2Arg(const FK2Val& InVal) : Value(InVal) {}

    static FK2Arg Named(FName InName, const FK2Val& InVal) {
        FK2Arg A;
        A.PinName = InName;
        A.Value = InVal;
        return A;
    }
    static FK2Arg Out(FK2Val& OutVal, FName InName = NAME_None) {
        FK2Arg A;
        A.PinName = InName;
        A.OutTarget = &OutVal;
        A.bIsOut = true;
        return A;
    }
    static FK2Arg Ref(const FK2Val& RefVal, FName InName = NAME_None) {
        FK2Arg A;
        A.PinName = InName;
        A.Value = RefVal;
        A.bIsRef = true;
        return A;
    }
};

struct FK2LoopFrame {
    UEdGraphNode* ContinueTarget = nullptr;
    UEdGraphNode* BreakTarget = nullptr;
};

struct FK2LocalSlot {
    FName UE4Name;
    FEdGraphPinType Type;
    bool bIsEventMember = false;
};

class FK2Builder {
public:
    FK2Emitter Em;
    UEdGraphPin* CurrentExec = nullptr;
    UK2Node_FunctionEntry* FuncEntry = nullptr;
    UK2Node_FunctionResult* PrimaryResult = nullptr;
    UEdGraphNode* EventEntryNode = nullptr;
    FName ReturnPinName = UEdGraphSchema_K2::PN_ReturnValue;
    FEdGraphPinType ReturnPinType;
    bool bHasReturnValue = false;
    bool bIsOverride = false;
    bool bIsFunctionLibrary = false;

    TMap<FName, FK2LocalSlot> Locals;
    TMap<FName, FK2Val> Params;
    TMap<FName, FName> OutParamLocals;
    FName RetLocalName = NAME_None;
    TArray<FK2LoopFrame> LoopStack;

    FK2Builder(UBlueprint* InBP, UEdGraph* InGraph, bool bInEventGraph, FK2Diag& InDiag);

    // Scoped entry factories (auto-create/attach graph, pins, and primary result)
    static FK2Builder BeginFunction(
        UBlueprint* BP, FName Name, FK2Diag& Diag,
        const TArray<FK2ParamSpec>& Params = {},
        const FEdGraphPinType* OptReturnType = nullptr,
        FName CustomReturnPinName = UEdGraphSchema_K2::PN_ReturnValue,
        uint32 ExtraFuncFlags = 0);
    static FK2Builder BeginOverrideFunction(UBlueprint* BP, UClass* ParentClass, FName FuncName, FK2Diag& Diag);
    static FK2Builder BeginOnRep(UBlueprint* BP, FName VarName, FK2Diag& Diag);
    static FK2Builder BeginEvent(UBlueprint* BP, UClass* OwnerClass, FName FuncName, FK2Diag& Diag);
    static FK2Builder BeginCustomEvent(UBlueprint* BP, FName Name, FK2Diag& Diag,
                                       const TArray<FK2ParamSpec>& Params = {}, uint32 FuncFlags = 0);

    // Finishes function wiring (connects trailing exec to PrimaryResult for void functions)
    void End();

    // Literals & special values
    FK2Val Bool(bool V);
    FK2Val Byte(uint8 V);
    FK2Val Int(int32 V);
    FK2Val Int64(int64 V);
    FK2Val Float(float V);
    FK2Val Str(const FString& V);
    FK2Val Name(FName V);
    FK2Val Text(const FString& V);
    FK2Val LocText(const FString& Namespace, const FString& Key, const FString& DefaultText);
    FK2Val Key(FName KeyName);
    FK2Val Enum(UEnum* EnumObj, int64 Value);
    FK2Val Obj(UObject* Object, UClass* ClassHint = nullptr);
    FK2Val Cls(UClass* ClassObj);
    FK2Val NullObj(UClass* ClassObj);
    FK2Val Self();
    FK2Val Param(FName ParamName);

    // Variables & properties (FunctionGraph local OR EventGraph CPF_Transient member)
    FName DeclareLocal(FName LogicalName, const FEdGraphPinType& PinType, const FK2Val* OptInit = nullptr);
    FK2Val Local(FName LogicalName, const FEdGraphPinType& PinType) {
        DeclareLocal(LogicalName, PinType, nullptr);
        return Var(LogicalName);
    }
    FK2Val Local(FName LogicalName, const FK2Val& InitVal) {
        DeclareLocal(LogicalName, InitVal.Type, &InitVal);
        return Var(LogicalName);
    }
    FK2Val Var(FName Name);
    void Set(FName Name, const FK2Val& Val);
    void Set(FName Name, bool V) { Set(Name, Bool(V)); }
    void Set(FName Name, int32 V) { Set(Name, Int(V)); }
    void Set(FName Name, float V) { Set(Name, Float(V)); }
    void Set(FName Name, const TCHAR* V) { Set(Name, Str(V ? FString(V) : FString())); }
    void Set(FName Name, const FString& V) { Set(Name, Str(V)); }
    void Set(FName Name, FName V) { Set(Name, NameVal(V)); }
    FK2Val NameVal(FName V) { return Name(V); }
    FK2Val ExtGet(const FK2Val& TargetObj, UClass* OwnerClass, FName PropName);
    void ExtSet(const FK2Val& TargetObj, UClass* OwnerClass, FName PropName, const FK2Val& Val);
    void RefSet(FName RefParamName, const FK2Val& Val);

    // Expressions, operators & structs
    FK2Val BinaryOp(const TCHAR* Op, const FK2Val& Lhs, const FK2Val& Rhs);
    FK2Val UnaryNeg(const FK2Val& Val);
    FK2Val UnaryNot(const FK2Val& Val);
    FK2Val BoolAnd(const FK2Val& A, const FK2Val& B);
    FK2Val BoolOr(const FK2Val& A, const FK2Val& B);
    FK2Val MakeStruct(UScriptStruct* StructType, const TArray<FK2FieldInit>& Fields);
    FK2Val Field(const FK2Val& StructVal, FName FieldName);
    FK2Val IsValidObj(const FK2Val& ObjVal);

    // Calls (auto K2_ prefix, auto WorldContext/__WorldContext, auto self SetFromField, named args & out pins)
    FK2Val Call(UClass* TargetClass, FName FuncName, const TArray<FK2Arg>& Args = {});
    FK2Val CallOn(const FK2Val& TargetObj, UClass* TargetClass, FName FuncName, const TArray<FK2Arg>& Args = {});
    FK2Val SelfCall(FName FuncName, const TArray<FK2Arg>& Args = {});
    FK2Val SuperCall(UClass* ParentClass, FName FuncName, const TArray<FK2Arg>& Args = {});
    FK2Val InterfaceCall(const FK2Val& TargetObj, UClass* InterfaceClass, FName FuncName, const TArray<FK2Arg>& Args = {});

    // Arrays & Maps (strict TargetArray/TargetMap wildcard-first wiring)
    FK2Val MakeArray(const FEdGraphPinType& ElemType, const TArray<FK2Val>& Elements);
    FK2Val ArrLen(const FK2Val& Arr);
    FK2Val ArrGet(const FK2Val& Arr, const FK2Val& Index);
    FK2Val ArrGet(const FK2Val& Arr, int32 Index) { return ArrGet(Arr, Int(Index)); }
    void ArrSet(const FK2Val& Arr, const FK2Val& Index, const FK2Val& Val, bool bSizeToFit = false);
    void ArrSet(const FK2Val& Arr, int32 Index, const FK2Val& Val, bool bSizeToFit = false) {
        ArrSet(Arr, Int(Index), Val, bSizeToFit);
    }
    FK2Val ArrAdd(const FK2Val& Arr, const FK2Val& Val);
    FK2Val ArrAddUnique(const FK2Val& Arr, const FK2Val& Val);
    void ArrRemoveAt(const FK2Val& Arr, const FK2Val& Index);
    FK2Val ArrRemoveItem(const FK2Val& Arr, const FK2Val& Val);
    FK2Val ArrFind(const FK2Val& Arr, const FK2Val& Val);
    void ArrAppend(const FK2Val& Arr, const FK2Val& SourceArr);
    void ArrClear(const FK2Val& Arr);
    FK2Val ArrContains(const FK2Val& Arr, const FK2Val& Val);

    void MapAdd(const FK2Val& Map, const FK2Val& KeyVal, const FK2Val& Val);
    FK2Val MapRemove(const FK2Val& Map, const FK2Val& KeyVal);
    void MapClear(const FK2Val& Map);
    FK2Val MapContains(const FK2Val& Map, const FK2Val& KeyVal);
    FK2Val MapLen(const FK2Val& Map);
    FK2Val MapTryGet(const FK2Val& Map, const FK2Val& KeyVal, FK2Val& OutVal);
    FK2Val MapGetOrDefault(const FK2Val& Map, const FK2Val& KeyVal, const FK2Val& DefaultVal);
    FK2Val MapKeys(const FK2Val& Map);
    FK2Val MapValues(const FK2Val& Map);

    // Control flow (zero manual Merge, true short-circuit, loops without StandardMacros)
    void If(const FK2Val& Cond, TFunctionRef<void()> ThenFn);
    void IfElse(const FK2Val& Cond, TFunctionRef<void()> ThenFn, TFunctionRef<void()> ElseFn);
    void IfAnd(const TArray<TFunction<FK2Val()>>& CondFns, TFunctionRef<void()> ThenFn,
               TFunction<void()> ElseFn = nullptr);
    void IfOr(const TArray<TFunction<FK2Val()>>& CondFns, TFunctionRef<void()> ThenFn,
              TFunction<void()> ElseFn = nullptr);
    FK2Val Select(const FK2Val& Cond, const FEdGraphPinType& ResType,
                  TFunctionRef<FK2Val()> ThenValFn, TFunctionRef<FK2Val()> ElseValFn);

    void While(TFunctionRef<FK2Val()> CondFn, TFunctionRef<void()> BodyFn);
    void ForRange(const FK2Val& StartVal, const FK2Val& EndExclusive,
                  TFunctionRef<void(const FK2Val& Idx)> BodyFn);
    void ForEach(const FK2Val& ArrVal, TFunctionRef<void(const FK2Val& Idx, const FK2Val& Item)> BodyFn);
    void Break();
    void Continue();

    void TryCast(const FK2Val& ObjVal, UClass* TargetClass,
                 TFunctionRef<void(const FK2Val& Casted)> ValidFn,
                 TFunction<void()> FailedFn = nullptr);
    FK2Val CastVal(const FK2Val& ObjVal, UClass* TargetClass);
    void TryRow(UDataTable* Table, const FK2Val& RowNameVal,
                TFunctionRef<void(const FK2Val& RowStruct)> FoundFn,
                TFunction<void()> NotFoundFn = nullptr);

    FK2Val SpawnActor(UClass* ActorClass, const FK2Val& TransformVal, const TArray<FK2Arg>& ExtraArgs = {});
    FK2Val LoadAsset(const FK2Val& PathStrVal, UClass* TargetClass);
    void   AsyncLoadAsset(const FK2Val& PathStrVal, FName OnLoadedEventName);
    FK2Val CreateWidget(UClass* WidgetClass, const FK2Val& OwningPlayerVal);
    void Delay(const FK2Val& SecondsVal);

    void BindDelegate(const FK2Val& TargetObj, UClass* OwnerClass, FName DelegateName, FName HandlerName);
    void UnbindDelegate(const FK2Val& TargetObj, UClass* OwnerClass, FName DelegateName, FName HandlerName);
    void EmitDelegate(FName DispatcherName, const TArray<FK2Arg>& Args = {});

    void Print(const FK2Val& MsgVal, bool bToScreen = false);
    void Return();
    void Return(const FK2Val& Val);

private:
    FK2Val MakeVal(UEdGraphPin* Pin, const FEdGraphPinType& Type);
    FName AllocTempVar(const TCHAR* Prefix, const FEdGraphPinType& PinType);
    FK2Val GetTempVar(FName VarName, const FEdGraphPinType& PinType);
    void SetTempVar(FName VarName, const FK2Val& Val);
    bool EmitExecNode(UEdGraphNode* Node, const TCHAR* Context);
    FK2Val InvokeFunctionNode(UClass* TargetClass, UFunction* Fn, const FK2Val* OptTargetObj,
                              bool bIsSelfCall, bool bIsSuperCall, bool bIsInterfaceCall,
                              const TArray<FK2Arg>& Args, const TCHAR* Context);
    UFunction* ResolveFunction(UClass* TargetClass, FName FuncName) const;
};

// Inline scalar operator overloads on FK2Val (avoids bloating K2Builder.cpp past 800 lines)
inline FK2Val FK2Val::operator+(int32 Rhs) const { return Owner ? (*this + Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator-(int32 Rhs) const { return Owner ? (*this - Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator*(int32 Rhs) const { return Owner ? (*this * Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator/(int32 Rhs) const { return Owner ? (*this / Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator%(int32 Rhs) const { return Owner ? (*this % Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator==(int32 Rhs) const { return Owner ? (*this == Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator!=(int32 Rhs) const { return Owner ? (*this != Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator<(int32 Rhs) const { return Owner ? (*this < Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator<=(int32 Rhs) const { return Owner ? (*this <= Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator>(int32 Rhs) const { return Owner ? (*this > Owner->Int(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator>=(int32 Rhs) const { return Owner ? (*this >= Owner->Int(Rhs)) : FK2Val(); }

inline FK2Val FK2Val::operator+(float Rhs) const { return Owner ? (*this + Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator-(float Rhs) const { return Owner ? (*this - Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator*(float Rhs) const { return Owner ? (*this * Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator/(float Rhs) const { return Owner ? (*this / Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator==(float Rhs) const { return Owner ? (*this == Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator!=(float Rhs) const { return Owner ? (*this != Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator<(float Rhs) const { return Owner ? (*this < Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator<=(float Rhs) const { return Owner ? (*this <= Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator>(float Rhs) const { return Owner ? (*this > Owner->Float(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator>=(float Rhs) const { return Owner ? (*this >= Owner->Float(Rhs)) : FK2Val(); }

inline FK2Val FK2Val::operator+(const TCHAR* Rhs) const {
    return Owner ? (*this + Owner->Str(Rhs ? FString(Rhs) : FString())) : FK2Val();
}
inline FK2Val FK2Val::operator==(const TCHAR* Rhs) const {
    return Owner ? (*this == Owner->Str(Rhs ? FString(Rhs) : FString())) : FK2Val();
}
inline FK2Val FK2Val::operator!=(const TCHAR* Rhs) const {
    return Owner ? (*this != Owner->Str(Rhs ? FString(Rhs) : FString())) : FK2Val();
}

inline FK2Val FK2Val::operator==(FName Rhs) const { return Owner ? (*this == Owner->Name(Rhs)) : FK2Val(); }
inline FK2Val FK2Val::operator!=(FName Rhs) const { return Owner ? (*this != Owner->Name(Rhs)) : FK2Val(); }
