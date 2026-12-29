#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRImportV12AssetsCommandlet.generated.h"

/**
 * Headless v1.2.0 asset importer (Boris permanent headwear mask + 4 Class Trick 1P/3P animations).
 * Usage: UE4Editor-Cmd.exe FSD.uproject -run=DGRImportV12Assets [-Only=Boris|ClassTricks|All]
 */
UCLASS()
class UDGRImportV12AssetsCommandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRImportV12AssetsCommandlet();
    virtual int32 Main(const FString& Params) override;
};
