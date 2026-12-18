#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRInitSmokeCommandlet.generated.h"

UCLASS()
class UDGRInitSmokeCommandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRInitSmokeCommandlet();
    virtual int32 Main(const FString& Params) override;
};
