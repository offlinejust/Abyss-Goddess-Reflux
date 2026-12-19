#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRBuildSession6Commandlet.generated.h"

UCLASS()
class UDGRBuildSession6Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRBuildSession6Commandlet();
    virtual int32 Main(const FString& Params) override;
};
