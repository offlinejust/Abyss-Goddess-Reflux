#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRImportSession3Commandlet.generated.h"

UCLASS()
class UDGRImportSession3Commandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRImportSession3Commandlet();
    virtual int32 Main(const FString& Params) override;
};
