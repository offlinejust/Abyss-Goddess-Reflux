#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRImportV11AssetsCommandlet.generated.h"

UCLASS()
class UDGRImportV11AssetsCommandlet : public UCommandlet {
    GENERATED_BODY()

public:
    UDGRImportV11AssetsCommandlet();
    virtual int32 Main(const FString& Params) override;
};
