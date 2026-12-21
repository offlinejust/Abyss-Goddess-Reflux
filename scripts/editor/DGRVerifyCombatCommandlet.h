#pragma once

#include "Commandlets/Commandlet.h"
#include "DGRVerifyCombatCommandlet.generated.h"

UCLASS()
class UDGRVerifyCombatCommandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRVerifyCombatCommandlet();
    virtual int32 Main(const FString& Params) override;
};
