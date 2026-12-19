#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRBuildSession5Commandlet.generated.h"

UCLASS()
class UDGRBuildSession5Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRBuildSession5Commandlet();
    virtual int32 Main(const FString& Params) override;
};
