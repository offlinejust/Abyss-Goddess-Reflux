#pragma once

#include "Commandlets/Commandlet.h"
#include "DGRBuildModCommandlet.generated.h"

UCLASS()
class UDGRBuildModCommandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRBuildModCommandlet();
    virtual int32 Main(const FString& Params) override;
};
