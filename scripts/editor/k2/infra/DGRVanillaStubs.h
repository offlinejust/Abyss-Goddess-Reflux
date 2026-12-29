#pragma once

#include "CoreMinimal.h"
#include "infra/DGRAssetInfra.h"

class UBlueprint;
class UWidgetBlueprint;
class UDrinkableDataAsset;

namespace DGRStubs {

inline bool SaveDataAsset(UObject* Asset, FString& OutErr) {
    return DGRK2::Infra::SaveDataAsset(Asset, OutErr);
}

template <typename TAsset>
inline TAsset* GetOrCreateSimpleAssetStub(const FString& PackagePath, const FString& AssetName, FString& OutErr) {
    const FString FullPath = PackagePath / AssetName + TEXT(".") + AssetName;
    if (TAsset* Existing = LoadObject<TAsset>(nullptr, *FullPath)) {
        return Existing;
    }
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) {
        OutErr = FString::Printf(TEXT("Failed to create package %s"), *FullPkg);
        return nullptr;
    }
    Pkg->FullyLoad();
    TAsset* Obj = NewObject<TAsset>(Pkg, FName(*AssetName), RF_Public | RF_Standalone);
    if (!Obj) {
        OutErr = FString::Printf(TEXT("Failed to create %s"), *AssetName);
        return nullptr;
    }
    if (!SaveDataAsset(Obj, OutErr)) return nullptr;
    return Obj;
}

// Editor-only vanilla Blueprint stubs (NEVER packaged into mod .pak)
UBlueprint* GetOrCreateDrinksBoxStub(FString& OutErr);
UBlueprint* GetOrCreateBartenderStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateBarOrderMenuPreviewStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateBarOrderMenuStub(UWidgetBlueprint* PreviewStub, FString& OutErr);
UWidgetBlueprint* GetOrCreateTopBarResourcesStub(FString& OutErr);
UBlueprint* GetOrCreateJukeboxStub(FString& OutErr);
UBlueprint* GetOrCreatePlayerControllerSpaceRigStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateUISubtitleStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateHUDSubtitlesStub(UWidgetBlueprint* UISubtitleStub, FString& OutErr);
UWidgetBlueprint* GetOrCreateHUDSpaceRigStub(FString& OutErr);
UBlueprint* GetOrCreateNativeHoldStub(FString& OutErr);
UBlueprint* GetOrCreateLibIntoxicationStub(FString& OutErr);
UBlueprint* GetOrCreateBarGlassPhysicsBaseStub(FString& OutErr);
UBlueprint* GetOrCreateIJukeboxStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateClaimableRewardsViewStub(FString& OutErr);
UWidgetBlueprint* GetOrCreateWNDClaimableRewardsStub(FString& OutErr);

// Mod asset packaged into .pak (/Game/DGR_Mod/Data/DA_DGR_SyncAlcohol)
UDrinkableDataAsset* CreateOrUpdateDGRSyncAlcoholAsset(FString& OutErr);

} // namespace DGRStubs
