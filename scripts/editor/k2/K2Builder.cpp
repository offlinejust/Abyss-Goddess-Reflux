#include "K2Builder.h"

#include "InputCoreTypes.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_MakeArray.h"
#include "K2Node_Message.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_VariableSetRef.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetInputLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "UObject/UnrealType.h"

// Fluent operators on FK2Val
FK2Val FK2Val::operator+(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("+"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator-(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("-"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator*(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("*"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator/(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("/"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator%(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("%"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator-() const { return Owner ? Owner->UnaryNeg(*this) : FK2Val(); }
FK2Val FK2Val::operator!() const { return Owner ? Owner->UnaryNot(*this) : FK2Val(); }
FK2Val FK2Val::operator==(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("=="), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator!=(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("!="), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator<(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("<"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator<=(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT("<="), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator>(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT(">"), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::operator>=(const FK2Val& Rhs) const { return Owner ? Owner->BinaryOp(TEXT(">="), *this, Rhs) : FK2Val(); }
FK2Val FK2Val::Field(FName FieldName) const { return Owner ? Owner->Field(*this, FieldName) : FK2Val(); }
FK2Val FK2Val::IsValidObj() const { return Owner ? Owner->IsValidObj(*this) : FK2Val(); }

FK2Builder::FK2Builder(UBlueprint* InBP, UEdGraph* InGraph, bool bInEventGraph, FK2Diag& InDiag)
    : Em(InBP, InGraph, bInEventGraph, InDiag) {
    if (InBP && InBP->BlueprintType == BPTYPE_FunctionLibrary) {
        bIsFunctionLibrary = true;
    }
}

FK2Val FK2Builder::MakeVal(UEdGraphPin* Pin, const FEdGraphPinType& Type) {
    FK2Val V;
    V.Pin = Pin;
    V.Type = Type;
    V.Owner = this;
    return V;
}

// --- Literals ---
FK2Val FK2Builder::Bool(bool V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinBool(); R.LiteralDefault = V ? TEXT("true") : TEXT("false"); R.Owner = this; return R;
}
FK2Val FK2Builder::Byte(uint8 V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinByte(); R.LiteralDefault = FString::FromInt(V); R.Owner = this; return R;
}
FK2Val FK2Builder::Int(int32 V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinInt(); R.LiteralDefault = FString::FromInt(V); R.Owner = this; return R;
}
FK2Val FK2Builder::Int64(int64 V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinInt64(); R.LiteralDefault = FString::Printf(TEXT("%lld"), V); R.Owner = this; return R;
}
FK2Val FK2Builder::Float(float V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinFloat(); R.LiteralDefault = FString::SanitizeFloat(V); R.Owner = this; return R;
}
FK2Val FK2Builder::Str(const FString& V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinString(); R.LiteralDefault = V; R.Owner = this; return R;
}
FK2Val FK2Builder::Name(FName V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinName(); R.LiteralDefault = V.ToString(); R.Owner = this; return R;
}
FK2Val FK2Builder::Text(const FString& V) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinText(); R.LiteralText = FText::FromString(V); R.LiteralDefault = V; R.Owner = this; return R;
}
FK2Val FK2Builder::LocText(const FString& Namespace, const FString& KeyStr, const FString& DefaultText) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinText();
    R.LiteralText = FText::ChangeKey(Namespace, KeyStr, FText::FromString(DefaultText));
    R.LiteralDefault = DefaultText;
    R.Owner = this;
    return R;
}
FK2Val FK2Builder::Key(FName KeyName) {
    const FKey K(KeyName);
    if (!EKeys::GetKeyDetails(K).IsValid()) {
        Em.Diag.Error(TEXT("Key"), FString::Printf(TEXT("Invalid FKey name '%s'"), *KeyName.ToString()));
        return FK2Val();
    }
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinStruct(TBaseStructure<FKey>::Get());
    R.LiteralDefault = KeyName.ToString(); R.Owner = this; return R;
}
FK2Val FK2Builder::Enum(UEnum* EnumObj, int64 Value) {
    if (!EnumObj) {
        Em.Diag.Error(TEXT("Enum"), TEXT("Null UEnum"));
        return FK2Val();
    }
    if (!EnumObj->IsValidEnumValue(Value)) {
        Em.Diag.Error(TEXT("Enum"), FString::Printf(TEXT("Invalid enum value %lld for %s"), Value, *EnumObj->GetName()));
        return FK2Val();
    }
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinByte(EnumObj);
    R.LiteralEnumValue = Value;
    R.LiteralDefault = EnumObj->GetNameStringByValue(Value);
    R.Owner = this;
    return R;
}
FK2Val FK2Builder::Obj(UObject* Object, UClass* ClassHint) {
    UClass* ClsObj = ClassHint ? ClassHint : (Object ? Object->GetClass() : UObject::StaticClass());
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinObject(ClsObj); R.LiteralObject = Object; R.Owner = this; return R;
}
FK2Val FK2Builder::Cls(UClass* ClassObj) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinClass(ClassObj ? ClassObj : UObject::StaticClass());
    R.LiteralObject = ClassObj; R.Owner = this; return R;
}
FK2Val FK2Builder::NullObj(UClass* ClassObj) {
    FK2Val R; R.bIsLiteral = true; R.Type = FK2Emitter::PinObject(ClassObj ? ClassObj : UObject::StaticClass());
    R.LiteralObject = nullptr; R.Owner = this; return R;
}
FK2Val FK2Builder::Self() {
    UK2Node_Self* Node = Em.SpawnNode<UK2Node_Self>([](UK2Node_Self*) {}, true);
    UEdGraphPin* P = Node ? Node->FindPin(UEdGraphSchema_K2::PN_Self) : nullptr;
    UClass* SelfCls = Em.BP ? (Em.BP->GeneratedClass ? Em.BP->GeneratedClass.Get() : Em.BP->ParentClass.Get()) : UObject::StaticClass();
    return MakeVal(P, FK2Emitter::PinObject(SelfCls));
}
FK2Val FK2Builder::Param(FName ParamName) {
    if (const FK2Val* Found = Params.Find(ParamName)) {
        FK2Val Copy = *Found;
        Copy.Owner = this;
        return Copy;
    }
    Em.Diag.Error(TEXT("Param"), FString::Printf(TEXT("Parameter '%s' not found in current scope"), *ParamName.ToString()));
    return FK2Val();
}

// --- Variables ---
FName FK2Builder::AllocTempVar(const TCHAR* Prefix, const FEdGraphPinType& PinType) {
    const FName UniqueName = Em.bIsEventGraph
        ? Em.NextTempName(*FString::Printf(TEXT("ev_%s"), Prefix ? Prefix : TEXT("t")))
        : Em.NextTempName(Prefix);
    if (Em.bIsEventGraph) {
        FK2VarSpec Spec;
        Spec.bTransient = true;
        FK2Emitter::AddVariable(Em.BP, UniqueName, PinType, Spec, Em.Diag);
    } else {
        FK2Emitter::AddLocalVariable(Em.BP, Em.Graph, UniqueName, PinType, TEXT(""), Em.Diag);
    }
    return UniqueName;
}

FK2Val FK2Builder::GetTempVar(FName VarName, const FEdGraphPinType& PinType) {
    UK2Node_VariableGet* Node = Em.SpawnNode<UK2Node_VariableGet>([&](UK2Node_VariableGet* N) {
        if (Em.bIsEventGraph) {
            N->VariableReference.SetSelfMember(VarName);
        } else {
            N->VariableReference.SetLocalMember(VarName, Em.Graph->GetName(), FGuid());
        }
    }, true);
    UEdGraphPin* P = Node ? Node->GetValuePin() : nullptr;
    return MakeVal(P, P ? P->PinType : PinType);
}

void FK2Builder::SetTempVar(FName VarName, const FK2Val& Val) {
    if (!CurrentExec) return;
    UK2Node_VariableSet* Node = Em.SpawnNode<UK2Node_VariableSet>([&](UK2Node_VariableSet* N) {
        if (Em.bIsEventGraph) {
            N->VariableReference.SetSelfMember(VarName);
        } else {
            N->VariableReference.SetLocalMember(VarName, Em.Graph->GetName(), FGuid());
        }
    }, false);
    if (!Node) return;
    UEdGraphPin* ValPin = nullptr;
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == EGPD_Input && P->PinName == VarName) { ValPin = P; break; }
    }
    Em.ApplyValToPin(Val, ValPin, TEXT("SetTempVar"));
    EmitExecNode(Node, TEXT("SetTempVar"));
}

FName FK2Builder::DeclareLocal(FName LogicalName, const FEdGraphPinType& PinType, const FK2Val* OptInit) {
    const FName UE4Name = Em.bIsEventGraph
        ? Em.NextTempName(*FString::Printf(TEXT("ev_%s"), *LogicalName.ToString()))
        : LogicalName;
    if (Em.bIsEventGraph) {
        FK2VarSpec Spec;
        Spec.bTransient = true;
        FK2Emitter::AddVariable(Em.BP, UE4Name, PinType, Spec, Em.Diag);
    } else {
        FK2Emitter::AddLocalVariable(Em.BP, Em.Graph, UE4Name, PinType, TEXT(""), Em.Diag);
    }
    FK2LocalSlot Slot;
    Slot.UE4Name = UE4Name;
    Slot.Type = PinType;
    Slot.bIsEventMember = Em.bIsEventGraph;
    Locals.Add(LogicalName, Slot);
    if (OptInit && OptInit->IsValid()) {
        Set(LogicalName, *OptInit);
    }
    return UE4Name;
}

FK2Val FK2Builder::Var(FName Name) {
    if (const FName* OutLocal = OutParamLocals.Find(Name)) {
        return GetTempVar(*OutLocal, FEdGraphPinType());
    }
    if (const FK2LocalSlot* Slot = Locals.Find(Name)) {
        return GetTempVar(Slot->UE4Name, Slot->Type);
    }
    if (const FK2Val* P = Params.Find(Name)) {
        FK2Val Copy = *P;
        Copy.Owner = this;
        return Copy;
    }
    UK2Node_VariableGet* Node = Em.SpawnNode<UK2Node_VariableGet>([Name](UK2Node_VariableGet* N) {
        N->VariableReference.SetSelfMember(Name);
    }, true);
    UEdGraphPin* Pin = Node ? Node->GetValuePin() : nullptr;
    if (!Pin) {
        Em.Diag.Error(TEXT("Var"), FString::Printf(TEXT("Variable '%s' not found on %s"), *Name.ToString(), Em.BP ? *Em.BP->GetName() : TEXT("NULL")));
        return FK2Val();
    }
    return MakeVal(Pin, Pin->PinType);
}

void FK2Builder::Set(FName Name, const FK2Val& Val) {
    if (!CurrentExec) return;
    Em.BeginStatement();
    if (const FName* OutLocal = OutParamLocals.Find(Name)) {
        SetTempVar(*OutLocal, Val);
        return;
    }
    if (const FK2LocalSlot* Slot = Locals.Find(Name)) {
        SetTempVar(Slot->UE4Name, Val);
        return;
    }
    UK2Node_VariableSet* Node = Em.SpawnNode<UK2Node_VariableSet>([Name](UK2Node_VariableSet* N) {
        N->VariableReference.SetSelfMember(Name);
    }, false);
    if (!Node) return;
    UEdGraphPin* ValPin = nullptr;
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == EGPD_Input && P->PinName == Name) { ValPin = P; break; }
    }
    Em.ApplyValToPin(Val, ValPin, TEXT("Set"));
    EmitExecNode(Node, TEXT("Set"));
}

FK2Val FK2Builder::ExtGet(const FK2Val& TargetObj, UClass* OwnerClass, FName PropName) {
    if (!OwnerClass) {
        Em.Diag.Error(TEXT("ExtGet"), TEXT("Null OwnerClass"));
        return FK2Val();
    }
    UK2Node_VariableGet* Node = Em.SpawnNode<UK2Node_VariableGet>([PropName, OwnerClass](UK2Node_VariableGet* N) {
        N->VariableReference.SetExternalMember(PropName, OwnerClass);
    }, true);
    if (!Node) return FK2Val();
    Em.ApplyValToPin(TargetObj, Node->FindPin(UEdGraphSchema_K2::PN_Self), TEXT("ExtGet.Self"));
    UEdGraphPin* ValPin = Node->GetValuePin();
    return MakeVal(ValPin, ValPin ? ValPin->PinType : FEdGraphPinType());
}

void FK2Builder::ExtSet(const FK2Val& TargetObj, UClass* OwnerClass, FName PropName, const FK2Val& Val) {
    if (!CurrentExec || !OwnerClass) return;
    Em.BeginStatement();
    UK2Node_VariableSet* Node = Em.SpawnNode<UK2Node_VariableSet>([PropName, OwnerClass](UK2Node_VariableSet* N) {
        N->VariableReference.SetExternalMember(PropName, OwnerClass);
    }, false);
    if (!Node) return;
    Em.ApplyValToPin(TargetObj, Node->FindPin(UEdGraphSchema_K2::PN_Self), TEXT("ExtSet.Self"));
    UEdGraphPin* ValPin = nullptr;
    for (UEdGraphPin* P : Node->Pins) {
        if (P && P->Direction == EGPD_Input && P->PinName == PropName) { ValPin = P; break; }
    }
    Em.ApplyValToPin(Val, ValPin, TEXT("ExtSet.Val"));
    EmitExecNode(Node, TEXT("ExtSet"));
}

void FK2Builder::RefSet(FName RefParamName, const FK2Val& Val) {
    if (!CurrentExec) return;
    const FK2Val* RefVal = Params.Find(RefParamName);
    if (!RefVal || !RefVal->Pin) {
        Em.Diag.Error(TEXT("RefSet"), FString::Printf(TEXT("Ref param '%s' not found"), *RefParamName.ToString()));
        return;
    }
    UK2Node_VariableSetRef* Node = Em.SpawnNode<UK2Node_VariableSetRef>([](UK2Node_VariableSetRef*) {}, false);
    if (!Node) return;
    // Target pin MUST be connected first so UE4 deduces the ref type!
    Em.Connect(RefVal->Pin, Node->GetTargetPin(), TEXT("RefSet.Target"));
    Em.ApplyValToPin(Val, Node->GetValuePin(), TEXT("RefSet.Value"));
    EmitExecNode(Node, TEXT("RefSet"));
}

// --- Operators, Structs, Calls ---
FK2Val FK2Builder::BinaryOp(const TCHAR* Op, const FK2Val& Lhs, const FK2Val& Rhs) {
    if (!Lhs.IsValid() || !Rhs.IsValid()) {
        Em.Diag.Error(TEXT("BinaryOp"), FString::Printf(TEXT("Invalid operand for '%s'"), Op));
        return FK2Val();
    }
    const FName LC = Lhs.Type.PinCategory;
    const FName RC = Rhs.Type.PinCategory;

    // String concatenation (+)
    if (FCString::Strcmp(Op, TEXT("+")) == 0 && (LC == UEdGraphSchema_K2::PC_String || RC == UEdGraphSchema_K2::PC_String)) {
        FK2Val LStr = (LC == UEdGraphSchema_K2::PC_String) ? Lhs : Em.ConvertVal(Lhs, FK2Emitter::PinString(), TEXT("Concat.L"));
        FK2Val RStr = (RC == UEdGraphSchema_K2::PC_String) ? Rhs : Em.ConvertVal(Rhs, FK2Emitter::PinString(), TEXT("Concat.R"));
        return Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), { LStr, RStr });
    }

    // String / Text / FKey equality
    if (FCString::Strcmp(Op, TEXT("==")) == 0 || FCString::Strcmp(Op, TEXT("!=")) == 0) {
        const bool bEq = (FCString::Strcmp(Op, TEXT("==")) == 0);
        if (LC == UEdGraphSchema_K2::PC_String) {
            return Call(UKismetStringLibrary::StaticClass(), bEq ? TEXT("EqualEqual_StrStr") : TEXT("NotEqual_StrStr"), { Lhs, Rhs });
        }
        if (LC == UEdGraphSchema_K2::PC_Text) {
            return Call(UKismetTextLibrary::StaticClass(), bEq ? TEXT("EqualEqual_TextText") : TEXT("NotEqual_TextText"), { Lhs, Rhs });
        }
        if (LC == UEdGraphSchema_K2::PC_Struct && Lhs.Type.PinSubCategoryObject.Get() == TBaseStructure<FKey>::Get()) {
            FK2Val EqVal = Call(UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), { Lhs, Rhs });
            return bEq ? EqVal : UnaryNot(EqVal);
        }
    }

    // Promote mixed int + float -> float
    FK2Val A = Lhs;
    FK2Val B = Rhs;
    FName Cat = LC;
    if ((LC == UEdGraphSchema_K2::PC_Int && RC == UEdGraphSchema_K2::PC_Float) ||
        (LC == UEdGraphSchema_K2::PC_Float && RC == UEdGraphSchema_K2::PC_Int)) {
        Cat = UEdGraphSchema_K2::PC_Float;
        if (LC == UEdGraphSchema_K2::PC_Int) A = Em.ConvertVal(A, FK2Emitter::PinFloat(), TEXT("Op.PromoteL"));
        if (RC == UEdGraphSchema_K2::PC_Int) B = Em.ConvertVal(B, FK2Emitter::PinFloat(), TEXT("Op.PromoteR"));
    }

    FString Suffix;
    if (Cat == UEdGraphSchema_K2::PC_Int) Suffix = TEXT("IntInt");
    else if (Cat == UEdGraphSchema_K2::PC_Int64) Suffix = TEXT("Int64Int64");
    else if (Cat == UEdGraphSchema_K2::PC_Float) Suffix = TEXT("FloatFloat");
    else if (Cat == UEdGraphSchema_K2::PC_Byte) Suffix = TEXT("ByteByte");
    else if (Cat == UEdGraphSchema_K2::PC_Boolean) Suffix = TEXT("BoolBool");
    else if (Cat == UEdGraphSchema_K2::PC_Name) Suffix = TEXT("NameName");
    else if (Cat == UEdGraphSchema_K2::PC_Object) Suffix = TEXT("ObjectObject");
    else if (Cat == UEdGraphSchema_K2::PC_Class) Suffix = TEXT("ClassClass");
    else if (Cat == UEdGraphSchema_K2::PC_Struct && A.Type.PinSubCategoryObject.Get() == TBaseStructure<FVector>::Get()) {
        Suffix = (B.Type.PinCategory == UEdGraphSchema_K2::PC_Float) ? TEXT("VectorFloat") : TEXT("VectorVector");
    } else if (Cat == UEdGraphSchema_K2::PC_Struct && A.Type.PinSubCategoryObject.Get() == TBaseStructure<FVector2D>::Get()) {
        Suffix = (B.Type.PinCategory == UEdGraphSchema_K2::PC_Float) ? TEXT("Vector2DFloat") : TEXT("Vector2DVector2D");
    }

    FString Prefix;
    if (FCString::Strcmp(Op, TEXT("+")) == 0) Prefix = TEXT("Add_");
    else if (FCString::Strcmp(Op, TEXT("-")) == 0) Prefix = TEXT("Subtract_");
    else if (FCString::Strcmp(Op, TEXT("*")) == 0) Prefix = TEXT("Multiply_");
    else if (FCString::Strcmp(Op, TEXT("/")) == 0) Prefix = TEXT("Divide_");
    else if (FCString::Strcmp(Op, TEXT("%")) == 0) Prefix = TEXT("Percent_");
    else if (FCString::Strcmp(Op, TEXT("==")) == 0) Prefix = TEXT("EqualEqual_");
    else if (FCString::Strcmp(Op, TEXT("!=")) == 0) Prefix = TEXT("NotEqual_");
    else if (FCString::Strcmp(Op, TEXT("<")) == 0) Prefix = TEXT("Less_");
    else if (FCString::Strcmp(Op, TEXT("<=")) == 0) Prefix = TEXT("LessEqual_");
    else if (FCString::Strcmp(Op, TEXT(">")) == 0) Prefix = TEXT("Greater_");
    else if (FCString::Strcmp(Op, TEXT(">=")) == 0) Prefix = TEXT("GreaterEqual_");

    if (Prefix.IsEmpty() || Suffix.IsEmpty()) {
        Em.Diag.Error(TEXT("BinaryOp"), FString::Printf(TEXT("Unsupported op '%s' for %s/%s"), Op, *LC.ToString(), *RC.ToString()));
        return FK2Val();
    }
    return Call(UKismetMathLibrary::StaticClass(), FName(*(Prefix + Suffix)), { A, B });
}

FK2Val FK2Builder::UnaryNeg(const FK2Val& Val) {
    const FName C = Val.Type.PinCategory;
    if (C == UEdGraphSchema_K2::PC_Int) return BinaryOp(TEXT("-"), Int(0), Val);
    if (C == UEdGraphSchema_K2::PC_Int64) return BinaryOp(TEXT("-"), Int64(0), Val);
    if (C == UEdGraphSchema_K2::PC_Float) return BinaryOp(TEXT("-"), Float(0.0f), Val);
    if (C == UEdGraphSchema_K2::PC_Struct && Val.Type.PinSubCategoryObject.Get() == TBaseStructure<FVector>::Get()) {
        return Call(UKismetMathLibrary::StaticClass(), TEXT("NegateVector"), { Val });
    }
    Em.Diag.Error(TEXT("UnaryNeg"), FString::Printf(TEXT("Unsupported unary '-' for %s"), *C.ToString()));
    return FK2Val();
}

FK2Val FK2Builder::UnaryNot(const FK2Val& Val) {
    return Call(UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), { Val });
}

FK2Val FK2Builder::MakeStruct(UScriptStruct* StructType, const TArray<FK2FieldInit>& Fields) {
    FK2Val R = Em.MakeStruct(StructType, Fields, TEXT("MakeStruct"));
    R.Owner = this;
    return R;
}

FK2Val FK2Builder::Field(const FK2Val& StructVal, FName FieldName) {
    FK2Val R = Em.BreakStructField(StructVal, FieldName, TEXT("Field"));
    R.Owner = this;
    return R;
}

FK2Val FK2Builder::IsValidObj(const FK2Val& ObjVal) {
    return Call(UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), { ObjVal });
}

UFunction* FK2Builder::ResolveFunction(UClass* TargetClass, FName FuncName) const {
    if (!TargetClass) return nullptr;
    if (UFunction* Fn = TargetClass->FindFunctionByName(FuncName)) return Fn;
    return TargetClass->FindFunctionByName(FName(*(FString(TEXT("K2_")) + FuncName.ToString())));
}

bool FK2Builder::EmitExecNode(UEdGraphNode* Node, const TCHAR* Context) {
    if (!CurrentExec || !Node) return false;
    if (!Em.Exec(CurrentExec, Node, Context)) return false;
    UEdGraphPin* NextPin = Node->FindPin(UEdGraphSchema_K2::PN_Then);
    if (!NextPin) NextPin = Node->FindPin(TEXT("then_0"));
    CurrentExec = NextPin;
    return true;
}

FK2Val FK2Builder::InvokeFunctionNode(UClass* TargetClass, UFunction* Fn, const FK2Val* OptTargetObj,
                                      bool bIsSelfCall, bool bIsSuperCall, bool bIsInterfaceCall,
                                      const TArray<FK2Arg>& Args, const TCHAR* Context) {
    if (!TargetClass || !Fn) {
        Em.Diag.Error(Context, TEXT("InvokeFunctionNode: null TargetClass or UFunction"));
        return FK2Val();
    }
    const bool bPure = !bIsInterfaceCall && Fn->HasAnyFunctionFlags(FUNC_BlueprintPure);
    UK2Node_CallFunction* CallNode = nullptr;
    if (bIsSuperCall) {
        CallNode = Em.SpawnNode<UK2Node_CallParentFunction>([Fn](UK2Node_CallParentFunction* N) {
            N->SetFromFunction(Fn);
        }, bPure);
    } else if (bIsInterfaceCall) {
        CallNode = Em.SpawnNode<UK2Node_Message>([Fn, TargetClass](UK2Node_Message* N) {
            N->SetFromFunction(Fn);
            N->FunctionReference.SetExternalMember(Fn->GetFName(), TargetClass);
        }, false);
    } else {
        CallNode = Em.SpawnNode<UK2Node_CallFunction>([Fn, bIsSelfCall](UK2Node_CallFunction* N) {
            N->SetFromFunction(Fn);
            if (bIsSelfCall) {
                N->FunctionReference.SetFromField<UFunction>(Fn, true);
            }
        }, bPure);
    }
    if (!CallNode) return FK2Val();

    if (OptTargetObj && !bIsSelfCall) {
        Em.ApplyValToPin(*OptTargetObj, CallNode->FindPin(UEdGraphSchema_K2::PN_Self), Context);
    }

    // Auto-wire WorldContext / __WorldContext unless explicitly passed by name
    auto HasNamedArg = [&](FName PinN) {
        for (const FK2Arg& A : Args) { if (A.PinName == PinN) return true; }
        return false;
    };
    const FString WorldCtxName = Fn->GetMetaData(TEXT("WorldContext"));
    if (!WorldCtxName.IsEmpty() && !HasNamedArg(FName(*WorldCtxName))) {
        if (UEdGraphPin* WCPin = CallNode->FindPin(FName(*WorldCtxName))) {
            if (bIsFunctionLibrary && FuncEntry) {
                if (UEdGraphPin* AutoWC = FuncEntry->GetAutoWorldContextPin()) {
                    Em.Connect(AutoWC, WCPin, Context);
                }
            }
        }
    }
    if (UEdGraphPin* LibWCPin = CallNode->FindPin(TEXT("__WorldContext"))) {
        if (!HasNamedArg(TEXT("__WorldContext"))) {
            if (bIsFunctionLibrary && FuncEntry) {
                if (UEdGraphPin* AutoWC = FuncEntry->GetAutoWorldContextPin()) {
                    Em.Connect(AutoWC, LibWCPin, Context);
                }
            } else {
                Em.ApplyValToPin(Self(), LibWCPin, Context);
            }
        }
    }

    const FString DefaultToSelfName = Fn->GetMetaData(TEXT("DefaultToSelf"));
    const FString LatentInfoName = Fn->GetMetaData(TEXT("LatentInfo"));

    // Build ordered list of positional parameter pins
    TArray<UEdGraphPin*> PositionalPins;
    UEdGraphPin* ReturnPin = CallNode->GetReturnValuePin();
    for (TFieldIterator<FProperty> It(Fn); It; ++It) {
        FProperty* P = *It;
        if (!P->HasAnyPropertyFlags(CPF_Parm)) continue;
        const FName PName = P->GetFName();
        if (P->HasAnyPropertyFlags(CPF_ReturnParm)) continue;
        if (P->HasAnyPropertyFlags(CPF_OutParm) && !P->HasAnyPropertyFlags(CPF_ReferenceParm) &&
            PName == UEdGraphSchema_K2::PN_ReturnValue) continue;
        if (!WorldCtxName.IsEmpty() && PName == FName(*WorldCtxName)) continue;
        if (PName == FName(TEXT("__WorldContext"))) continue;
        if (!DefaultToSelfName.IsEmpty() && PName == FName(*DefaultToSelfName)) continue;
        if (!LatentInfoName.IsEmpty() && PName == FName(*LatentInfoName)) continue;
        if (UEdGraphPin* Pin = CallNode->FindPin(PName)) {
            PositionalPins.Add(Pin);
        }
    }

    int32 PosIdx = 0;
    for (const FK2Arg& Arg : Args) {
        UEdGraphPin* TargetPin = nullptr;
        if (!Arg.PinName.IsNone()) {
            TargetPin = CallNode->FindPin(Arg.PinName);
        } else if (PosIdx < PositionalPins.Num()) {
            TargetPin = PositionalPins[PosIdx++];
        }
        if (!TargetPin) {
            Em.Diag.Error(Context, FString::Printf(TEXT("Argument pin not found on %s::%s"), *TargetClass->GetName(), *Fn->GetName()));
            continue;
        }
        if (Arg.bIsOut) {
            if (Arg.OutTarget) {
                *Arg.OutTarget = MakeVal(TargetPin, TargetPin->PinType);
            }
        } else {
            Em.ApplyValToPin(Arg.Value, TargetPin, Context);
        }
    }

    if (!CallNode->IsNodePure()) {
        EmitExecNode(CallNode, Context);
    }

    if (!ReturnPin) {
        // Support custom single-output Blueprint functions (e.g. AllPassedOut / Percent)
        TArray<UEdGraphPin*> DataOuts;
        for (UEdGraphPin* P : CallNode->Pins) {
            if (P && P->Direction == EGPD_Output && P->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec) {
                DataOuts.Add(P);
            }
        }
        if (DataOuts.Num() == 1) {
            ReturnPin = DataOuts[0];
        }
    }
    return ReturnPin ? MakeVal(ReturnPin, ReturnPin->PinType) : FK2Val();
}

FK2Val FK2Builder::Call(UClass* TargetClass, FName FuncName, const TArray<FK2Arg>& Args) {
    UFunction* Fn = ResolveFunction(TargetClass, FuncName);
    if (!Fn) {
        Em.Diag.Error(TEXT("Call"), FString::Printf(TEXT("Function %s not found on %s"),
                                                    *FuncName.ToString(), TargetClass ? *TargetClass->GetName() : TEXT("NULL")));
        return FK2Val();
    }
    return InvokeFunctionNode(TargetClass, Fn, nullptr, false, false, false, Args, TEXT("Call"));
}

FK2Val FK2Builder::CallOn(const FK2Val& TargetObj, UClass* TargetClass, FName FuncName, const TArray<FK2Arg>& Args) {
    UFunction* Fn = ResolveFunction(TargetClass, FuncName);
    if (!Fn) {
        Em.Diag.Error(TEXT("CallOn"), FString::Printf(TEXT("Function %s not found on %s"),
                                                      *FuncName.ToString(), TargetClass ? *TargetClass->GetName() : TEXT("NULL")));
        return FK2Val();
    }
    return InvokeFunctionNode(TargetClass, Fn, &TargetObj, false, false, false, Args, TEXT("CallOn"));
}

FK2Val FK2Builder::SelfCall(FName FuncName, const TArray<FK2Arg>& Args) {
    if (!Em.BP) { Em.Diag.Error(TEXT("SelfCall"), TEXT("Null Blueprint")); return FK2Val(); }
    UClass* SelfCls = Em.BP->SkeletonGeneratedClass ? Em.BP->SkeletonGeneratedClass.Get() : Em.BP->GeneratedClass.Get();
    UFunction* Fn = ResolveFunction(SelfCls, FuncName);
    if (!Fn && Em.BP->GeneratedClass && Em.BP->GeneratedClass.Get() != SelfCls) {
        SelfCls = Em.BP->GeneratedClass.Get();
        Fn = ResolveFunction(SelfCls, FuncName);
    }
    if (!Fn) {
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Em.BP);
        SelfCls = Em.BP->SkeletonGeneratedClass ? Em.BP->SkeletonGeneratedClass.Get() : Em.BP->GeneratedClass.Get();
        Fn = ResolveFunction(SelfCls, FuncName);
    }
    if (!Fn) {
        Em.Diag.Error(TEXT("SelfCall"), FString::Printf(TEXT("Self function %s not found"), *FuncName.ToString()));
        return FK2Val();
    }
    return InvokeFunctionNode(SelfCls, Fn, nullptr, true, false, false, Args, TEXT("SelfCall"));
}

FK2Val FK2Builder::SuperCall(UClass* ParentClass, FName FuncName, const TArray<FK2Arg>& Args) {
    UFunction* Fn = ResolveFunction(ParentClass, FuncName);
    if (!Fn) {
        Em.Diag.Error(TEXT("SuperCall"), FString::Printf(TEXT("Parent function %s not found"), *FuncName.ToString()));
        return FK2Val();
    }
    return InvokeFunctionNode(ParentClass, Fn, nullptr, false, true, false, Args, TEXT("SuperCall"));
}

FK2Val FK2Builder::InterfaceCall(const FK2Val& TargetObj, UClass* InterfaceClass, FName FuncName, const TArray<FK2Arg>& Args) {
    UFunction* Fn = ResolveFunction(InterfaceClass, FuncName);
    if (!Fn) {
        Em.Diag.Error(TEXT("InterfaceCall"), FString::Printf(TEXT("Interface function %s not found"), *FuncName.ToString()));
        return FK2Val();
    }
    return InvokeFunctionNode(InterfaceClass, Fn, &TargetObj, false, false, true, Args, TEXT("InterfaceCall"));
}

// --- Arrays & Maps (strict wildcard-first wiring) ---
FK2Val FK2Builder::MakeArray(const FEdGraphPinType& ElemType, const TArray<FK2Val>& Elements) {
    if (!CurrentExec) {
        Em.Diag.Error(TEXT("MakeArray"), TEXT("MakeArray called on unreachable exec path"));
        return FK2Val();
    }
    const FEdGraphPinType ArrType = FK2Emitter::PinArray(ElemType);
    const FName TempArr = AllocTempVar(TEXT("arr"), ArrType);
    if (Elements.Num() == 0) {
        FK2Val ArrVal = GetTempVar(TempArr, ArrType);
        ArrClear(ArrVal);
        return ArrVal;
    }
    UK2Node_MakeArray* Node = Em.SpawnNode<UK2Node_MakeArray>([&](UK2Node_MakeArray* N) {
        N->NumInputs = Elements.Num();
    }, true);
    if (!Node) return FK2Val();

    UEdGraphPin* OutPin = Node->GetOutputPin();
    OutPin->PinType = ArrType;
    // Anchor OutPin on typed VariableSet FIRST so element connections never narrow polymorphic types!
    SetTempVar(TempArr, MakeVal(OutPin, ArrType));
    for (int32 i = 0; i < Elements.Num(); ++i) {
        UEdGraphPin* InPin = Node->FindPin(Node->GetPinName(i));
        if (InPin) {
            InPin->PinType = ElemType;
            Em.ApplyValToPin(Elements[i], InPin, TEXT("MakeArray.Elem"));
        }
    }
    return GetTempVar(TempArr, ArrType);
}

static UK2Node_CallArrayFunction* SpawnArrayOp(FK2Builder& B, FName FnName, const FK2Val& Arr, const TCHAR* Ctx) {
    UFunction* Fn = UKismetArrayLibrary::StaticClass()->FindFunctionByName(FnName);
    if (!Fn) { B.Em.Diag.Error(Ctx, FString::Printf(TEXT("Array op %s not found"), *FnName.ToString())); return nullptr; }
    const bool bPure = Fn->HasAnyFunctionFlags(FUNC_BlueprintPure);
    UK2Node_CallArrayFunction* Node = B.Em.SpawnNode<UK2Node_CallArrayFunction>([Fn](UK2Node_CallArrayFunction* N) {
        N->SetFromFunction(Fn);
    }, bPure);
    if (!Node) return nullptr;
    // TargetArray MUST be wired first to trigger wildcard propagation
    B.Em.ApplyValToPin(Arr, Node->FindPin(TEXT("TargetArray")), Ctx);
    return Node;
}

FK2Val FK2Builder::ArrLen(const FK2Val& Arr) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Length"), Arr, TEXT("ArrLen"));
    return N ? MakeVal(N->GetReturnValuePin(), FK2Emitter::PinInt()) : FK2Val();
}
FK2Val FK2Builder::ArrGet(const FK2Val& Arr, const FK2Val& Index) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Get"), Arr, TEXT("ArrGet"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Index, N->FindPin(TEXT("Index")), TEXT("ArrGet.Idx"));
    UEdGraphPin* ItemPin = N->FindPin(TEXT("Item"));
    return MakeVal(ItemPin, ItemPin ? ItemPin->PinType : FEdGraphPinType());
}
void FK2Builder::ArrSet(const FK2Val& Arr, const FK2Val& Index, const FK2Val& Val, bool bSizeToFit) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Set"), Arr, TEXT("ArrSet"));
    if (!N) return;
    Em.ApplyValToPin(Index, N->FindPin(TEXT("Index")), TEXT("ArrSet.Idx"));
    Em.ApplyValToPin(Val, N->FindPin(TEXT("Item")), TEXT("ArrSet.Item"));
    Em.ApplyValToPin(Bool(bSizeToFit), N->FindPin(TEXT("bSizeToFit")), TEXT("ArrSet.Fit"));
    EmitExecNode(N, TEXT("ArrSet"));
}
FK2Val FK2Builder::ArrAdd(const FK2Val& Arr, const FK2Val& Val) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Add"), Arr, TEXT("ArrAdd"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Val, N->FindPin(TEXT("NewItem")), TEXT("ArrAdd.Item"));
    EmitExecNode(N, TEXT("ArrAdd"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinInt());
}
FK2Val FK2Builder::ArrAddUnique(const FK2Val& Arr, const FK2Val& Val) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_AddUnique"), Arr, TEXT("ArrAddUnique"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Val, N->FindPin(TEXT("NewItem")), TEXT("ArrAddUnique.Item"));
    EmitExecNode(N, TEXT("ArrAddUnique"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinInt());
}
void FK2Builder::ArrRemoveAt(const FK2Val& Arr, const FK2Val& Index) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Remove"), Arr, TEXT("ArrRemoveAt"));
    if (!N) return;
    Em.ApplyValToPin(Index, N->FindPin(TEXT("IndexToRemove")), TEXT("ArrRemoveAt.Idx"));
    EmitExecNode(N, TEXT("ArrRemoveAt"));
}
FK2Val FK2Builder::ArrRemoveItem(const FK2Val& Arr, const FK2Val& Val) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_RemoveItem"), Arr, TEXT("ArrRemoveItem"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Val, N->FindPin(TEXT("Item")), TEXT("ArrRemoveItem.Item"));
    EmitExecNode(N, TEXT("ArrRemoveItem"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinBool());
}
FK2Val FK2Builder::ArrFind(const FK2Val& Arr, const FK2Val& Val) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Find"), Arr, TEXT("ArrFind"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Val, N->FindPin(TEXT("ItemToFind")), TEXT("ArrFind.Item"));
    if (!N->IsNodePure()) EmitExecNode(N, TEXT("ArrFind"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinInt());
}
void FK2Builder::ArrAppend(const FK2Val& Arr, const FK2Val& SourceArr) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Append"), Arr, TEXT("ArrAppend"));
    if (!N) return;
    Em.ApplyValToPin(SourceArr, N->FindPin(TEXT("SourceArray")), TEXT("ArrAppend.Src"));
    EmitExecNode(N, TEXT("ArrAppend"));
}
FK2Val FK2Builder::BoolAnd(const FK2Val& A, const FK2Val& B) {
    return Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), { FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B) });
}
FK2Val FK2Builder::BoolOr(const FK2Val& A, const FK2Val& B) {
    return Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B) });
}
void FK2Builder::ArrClear(const FK2Val& Arr) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Clear"), Arr, TEXT("ArrClear"));
    if (N) EmitExecNode(N, TEXT("ArrClear"));
}
FK2Val FK2Builder::ArrContains(const FK2Val& Arr, const FK2Val& Val) {
    UK2Node_CallArrayFunction* N = SpawnArrayOp(*this, TEXT("Array_Contains"), Arr, TEXT("ArrContains"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(Val, N->FindPin(TEXT("ItemToFind")), TEXT("ArrContains.Item"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinBool());
}

static UK2Node_CallFunction* SpawnMapOp(FK2Builder& B, FName FnName, const FK2Val& Map, const TCHAR* Ctx) {
    UFunction* Fn = UBlueprintMapLibrary::StaticClass()->FindFunctionByName(FnName);
    if (!Fn) { B.Em.Diag.Error(Ctx, FString::Printf(TEXT("Map op %s not found"), *FnName.ToString())); return nullptr; }
    const bool bPure = Fn->HasAnyFunctionFlags(FUNC_BlueprintPure);
    UK2Node_CallFunction* Node = B.Em.SpawnNode<UK2Node_CallFunction>([Fn](UK2Node_CallFunction* N) {
        N->SetFromFunction(Fn);
    }, bPure);
    if (!Node) return nullptr;
    B.Em.ApplyValToPin(Map, Node->FindPin(TEXT("TargetMap")), Ctx);
    return Node;
}

void FK2Builder::MapAdd(const FK2Val& Map, const FK2Val& KeyVal, const FK2Val& Val) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Add"), Map, TEXT("MapAdd"));
    if (!N) return;
    Em.ApplyValToPin(KeyVal, N->FindPin(TEXT("Key")), TEXT("MapAdd.Key"));
    Em.ApplyValToPin(Val, N->FindPin(TEXT("Value")), TEXT("MapAdd.Val"));
    EmitExecNode(N, TEXT("MapAdd"));
}
FK2Val FK2Builder::MapRemove(const FK2Val& Map, const FK2Val& KeyVal) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Remove"), Map, TEXT("MapRemove"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(KeyVal, N->FindPin(TEXT("Key")), TEXT("MapRemove.Key"));
    EmitExecNode(N, TEXT("MapRemove"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinBool());
}
void FK2Builder::MapClear(const FK2Val& Map) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Clear"), Map, TEXT("MapClear"));
    if (N) EmitExecNode(N, TEXT("MapClear"));
}
FK2Val FK2Builder::MapContains(const FK2Val& Map, const FK2Val& KeyVal) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Contains"), Map, TEXT("MapContains"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(KeyVal, N->FindPin(TEXT("Key")), TEXT("MapContains.Key"));
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinBool());
}
FK2Val FK2Builder::MapLen(const FK2Val& Map) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Length"), Map, TEXT("MapLen"));
    return N ? MakeVal(N->GetReturnValuePin(), FK2Emitter::PinInt()) : FK2Val();
}
FK2Val FK2Builder::MapTryGet(const FK2Val& Map, const FK2Val& KeyVal, FK2Val& OutVal) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Find"), Map, TEXT("MapTryGet"));
    if (!N) return FK2Val();
    Em.ApplyValToPin(KeyVal, N->FindPin(TEXT("Key")), TEXT("MapTryGet.Key"));
    if (!N->IsNodePure()) EmitExecNode(N, TEXT("MapTryGet"));
    UEdGraphPin* VPin = N->FindPin(TEXT("Value"));
    OutVal = MakeVal(VPin, VPin ? VPin->PinType : FEdGraphPinType());
    return MakeVal(N->GetReturnValuePin(), FK2Emitter::PinBool());
}
FK2Val FK2Builder::MapGetOrDefault(const FK2Val& Map, const FK2Val& KeyVal, const FK2Val& DefaultVal) {
    FK2Val FoundVal;
    FK2Val Found = MapTryGet(Map, KeyVal, FoundVal);
    return Select(Found, DefaultVal.Type, [&]() { return FoundVal; }, [&]() { return DefaultVal; });
}
FK2Val FK2Builder::MapKeys(const FK2Val& Map) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Keys"), Map, TEXT("MapKeys"));
    if (!N) return FK2Val();
    EmitExecNode(N, TEXT("MapKeys"));
    UEdGraphPin* KPin = N->FindPin(TEXT("Keys"));
    return MakeVal(KPin, KPin ? KPin->PinType : FEdGraphPinType());
}
FK2Val FK2Builder::MapValues(const FK2Val& Map) {
    UK2Node_CallFunction* N = SpawnMapOp(*this, TEXT("Map_Values"), Map, TEXT("MapValues"));
    if (!N) return FK2Val();
    EmitExecNode(N, TEXT("MapValues"));
    UEdGraphPin* VPin = N->FindPin(TEXT("Values"));
    return MakeVal(VPin, VPin ? VPin->PinType : FEdGraphPinType());
}
