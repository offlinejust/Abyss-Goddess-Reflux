#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRTestK2Commandlet.generated.h"

UCLASS()
class UDGRTestK2Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRTestK2Commandlet();
    virtual int32 Main(const FString& Params) override;
};
