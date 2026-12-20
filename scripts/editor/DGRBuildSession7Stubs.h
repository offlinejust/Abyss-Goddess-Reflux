#pragma once

#include "DGRBlueprintBuilder.h"

#include "Curves/CurveFloat.h"
#include "DialogDataAsset.h"
#include "DrinkableDataAsset.h"
#include "EDrinkableAlcoholStrength.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Materials/Material.h"
#include "PlayerCharacter.h"

namespace DGRStubsS7 {

inline bool SaveDataAsset(UObject* Asset, FString& OutErr) {
    if (!Asset) {
        OutErr = TEXT("Null asset passed to SaveDataAsset");
        return false;
    }
    UPackage* Pkg = Asset->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(Asset);
    if (!UPackage::SavePackage(Pkg, Asset, RF_Public | RF_Standalone, *Filename,
                               GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = FString::Printf(TEXT("SavePackage failed for %s"), *Filename);
        return false;
    }
    return true;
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

// Vanilla stub for /Game/GameElements/Bar/LIB_Intoxication (UBlueprintFunctionLibrary)
// NOT packaged into mod .pak; resolves to vanilla FSD LIB_Intoxication_C at runtime.
inline UBlueprint* GetOrCreateLibIntoxicationStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/LIB_Intoxication.LIB_Intoxication");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("GetAlcoholStrengthPct"))) {
            return Existing;
        }
    }

    const FString FullPkg = TEXT("/Game/GameElements/Bar/LIB_Intoxication");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) {
        OutErr = TEXT("Failed to create LIB_Intoxication package");
        return nullptr;
    }
    Pkg->FullyLoad();
    if (UObject* Ex = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("LIB_Intoxication"))) {
        Ex->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Ex->ClearFlags(RF_Public | RF_Standalone);
    }
    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        UBlueprintFunctionLibrary::StaticClass(), Pkg, TEXT("LIB_Intoxication"),
        BPTYPE_FunctionLibrary, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create LIB_Intoxication stub");
        return nullptr;
    }

    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetAlcoholStrengthPct"), Entry);
        Entry->AddExtraFlags(FUNC_Static | FUNC_BlueprintPure);
        Entry->CreateUserDefinedPin(
            TEXT("Strength"),
            DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte, StaticEnum<EDrinkableAlcoholStrength>()),
            EGPD_Output);
        Entry->CreateUserDefinedPin(
            TEXT("Character"),
            DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()),
            EGPD_Output);

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 360, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutPct = Res->CreateUserDefinedPin(
            TEXT("Percent"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        OutPct->DefaultValue = TEXT("10");
        DGRBP::Exec(Entry, Res);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// Mod asset: /Game/DGR_Mod/Data/DA_DGR_SyncAlcohol (UDrinkableDataAsset)
// Packaged into mod .pak; used by BP_IntoxicationComponent::SyncDGRAlcohol with Consume().
inline UDrinkableDataAsset* CreateOrUpdateDGRSyncAlcoholAsset(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Data/DA_DGR_SyncAlcohol");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) {
        OutErr = TEXT("Failed to create package for DA_DGR_SyncAlcohol");
        return nullptr;
    }
    Pkg->FullyLoad();

    UDrinkableDataAsset* Asset = FindObject<UDrinkableDataAsset>(Pkg, TEXT("DA_DGR_SyncAlcohol"));
    if (!Asset) {
        Asset = NewObject<UDrinkableDataAsset>(Pkg, TEXT("DA_DGR_SyncAlcohol"), RF_Public | RF_Standalone);
    }
    if (!Asset) {
        OutErr = TEXT("Failed to instantiate DA_DGR_SyncAlcohol");
        return nullptr;
    }

    Asset->DrinkableName = FText::FromString(TEXT("DGR Sync Alcohol"));
    Asset->DrinkableDescription = FText::FromString(TEXT("Internal DGR intoxication sync drinkable"));
    Asset->DrinkablePrice = 0;
    Asset->IsSpecialBeer = false;
    Asset->RequiredPlayerRank = 0;
    Asset->ParticipatesInFreeBeerEvent = false;
    Asset->AlcoholStrength = EDrinkableAlcoholStrength::Light;
    Asset->SpecialEdition = nullptr;
    Asset->RequiredDLC = nullptr;
    Asset->bPlayFireworks = false;
    Asset->bFreeIfWearingDLC = false;
    Asset->StatConsumed = nullptr;
    Asset->StatRoundOrdered = nullptr;
    Asset->OrderShout = nullptr;
    Asset->OrderCheeringShout = nullptr;
    Asset->DrinkSaluteShout = nullptr;
    Asset->buff = nullptr;
    Asset->OneEffectComponentPerCharacter = false;

    if (!SaveDataAsset(Asset, OutErr)) return nullptr;
    return Asset;
}

// Vanilla stub for /Game/GameElements/Bar/Bar_Glass_Physics_Base (AActor)
// NOT packaged into mod .pak; resolves to vanilla FSD Bar_Glass_Physics_Base_C at runtime.
inline UBlueprint* GetOrCreateBarGlassPhysicsBaseStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/GameElements/Bar/Bar_Glass_Physics_Base.Bar_Glass_Physics_Base");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass) return Existing;
    }
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"),
        TEXT("Bar_Glass_Physics_Base"),
        AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create Bar_Glass_Physics_Base stub");
        return nullptr;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// Vanilla stub for /Game/Art/Environments/ShipTesting/IJukebox (Blueprint Interface)
// NOT packaged into mod .pak; resolves to vanilla FSD IJukebox_C at runtime.
inline UBlueprint* GetOrCreateIJukeboxStub(FString& OutErr) {
    const FString FullPath = TEXT("/Game/Art/Environments/ShipTesting/IJukebox.IJukebox");
    if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *FullPath)) {
        if (Existing->GeneratedClass && Existing->GeneratedClass->FindFunctionByName(TEXT("StopJukebox"))) {
            return Existing;
        }
    }
    const FString FullPkg = TEXT("/Game/Art/Environments/ShipTesting/IJukebox");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) {
        OutErr = TEXT("Failed to create IJukebox package");
        return nullptr;
    }
    Pkg->FullyLoad();
    if (UObject* Ex = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("IJukebox"))) {
        Ex->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Ex->ClearFlags(RF_Public | RF_Standalone);
    }
    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        UInterface::StaticClass(), Pkg, TEXT("IJukebox"),
        BPTYPE_Interface, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create IJukebox stub");
        return nullptr;
    }
    UK2Node_FunctionEntry* Entry = nullptr;
    DGRBP::AddFunctionGraph(BP, TEXT("StopJukebox"), Entry);
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRStubsS7
