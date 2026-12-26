#pragma once

#include "CoreMinimal.h"
#include "UObject/UnrealType.h"

namespace DGRK2 {

// Safe RAII helper for invoking Blueprint UFunctions in headless tests without leaking FString/TArray params.
struct FDGRFunctionCall {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    TArray<uint8> Buffer;

    FDGRFunctionCall(UObject* InTarget, const TCHAR* FuncName) : Target(InTarget) {
        if (Target) {
            Func = Target->FindFunction(FName(FuncName));
        }
        if (Func) {
            Buffer.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->InitializeValue_InContainer(Buffer.GetData());
                }
            }
        }
    }

    ~FDGRFunctionCall() {
        if (Func && Buffer.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->DestroyValue_InContainer(Buffer.GetData());
                }
            }
        }
    }

    FDGRFunctionCall(const FDGRFunctionCall&) = delete;
    FDGRFunctionCall& operator=(const FDGRFunctionCall&) = delete;
    FDGRFunctionCall(FDGRFunctionCall&&) = delete;
    FDGRFunctionCall& operator=(FDGRFunctionCall&&) = delete;

    bool IsValid() const { return Target != nullptr && Func != nullptr; }

    template <typename T>
    bool Set(const TCHAR* ParamName, const T& Val) {
        if (!Func) return false;
        if (FProperty* Prop = Func->FindPropertyByName(FName(ParamName))) {
            if (Prop->GetSize() != sizeof(T)) return false;
            *Prop->ContainerPtrToValuePtr<T>(Buffer.GetData()) = Val;
            return true;
        }
        return false;
    }

    template <typename T>
    T Get(const TCHAR* ParamName, T DefaultVal = T()) const {
        if (!Func) return DefaultVal;
        if (FProperty* Prop = Func->FindPropertyByName(FName(ParamName))) {
            if (Prop->GetSize() != sizeof(T)) return DefaultVal;
            return *Prop->ContainerPtrToValuePtr<T>(Buffer.GetData());
        }
        return DefaultVal;
    }

    bool Exec() {
        if (!Target || !Func) return false;
        Target->ProcessEvent(Func, Buffer.GetData());
        return true;
    }
};

} // namespace DGRK2
