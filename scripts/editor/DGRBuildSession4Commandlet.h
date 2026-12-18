#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRBuildSession4Commandlet.generated.h"

UCLASS()
class UDGRBuildSession4Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRBuildSession4Commandlet();
    virtual int32 Main(const FString& Params) override;
};
