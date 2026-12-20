#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRBuildSession7Commandlet.generated.h"

UCLASS()
class UDGRBuildSession7Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRBuildSession7Commandlet();
    virtual int32 Main(const FString& Params) override;
};
