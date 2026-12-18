#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRImportSession2Commandlet.generated.h"

UCLASS()
class UDGRImportSession2Commandlet : public UCommandlet {
    GENERATED_BODY()

public:
    UDGRImportSession2Commandlet();
    virtual int32 Main(const FString& Params) override;

    UFUNCTION(BlueprintCallable, Category = "DGR|Preview")
    static bool RenderAssetThumbnail(UObject* Asset, const FString& OutPngPath, int32 Size = 512);
};
