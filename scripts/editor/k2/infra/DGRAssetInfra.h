#pragma once

#include "CoreMinimal.h"
#include "AssetRegistryModule.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "InstantUsable.h"
#include "K2Emitter.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UsableComponent.h"
#include "UsableComponentBase.h"

namespace DGRK2 {
namespace Infra {

struct FActorCDOOptions {
    bool bReplicates = false;
    bool bAlwaysRelevant = false;
    bool bOnlyRelevantToOwner = false;
    bool bDisableReplicateMovement = false;
    float NetUpdateFrequency = 0.0f; // <= 0 => leave UE4 default
    bool bOverrideTick = false;
    bool bCanEverTick = false;
    bool bStartWithTickEnabled = true;
    float TickInterval = 0.0f;
};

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

inline bool CompileAndFinalizeActor(UBlueprint* BP, FK2Diag& Diag, FString& OutErr,
                                    const FActorCDOOptions& Opts) {
    if (!BP) {
        OutErr = TEXT("CompileAndFinalizeActor: null Blueprint");
        return false;
    }
    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    AActor* CDO = BP->GeneratedClass ? Cast<AActor>(BP->GeneratedClass->GetDefaultObject()) : nullptr;
    if (!CDO) {
        OutErr = FString::Printf(TEXT("CompileAndFinalizeActor(%s): GeneratedClass CDO is not an AActor"), *BP->GetName());
        return false;
    }
    CDO->SetReplicates(Opts.bReplicates);
    if (Opts.bReplicates) {
        CDO->bAlwaysRelevant = Opts.bAlwaysRelevant;
        CDO->bOnlyRelevantToOwner = Opts.bOnlyRelevantToOwner;
        if (Opts.bDisableReplicateMovement) {
            CDO->SetReplicatingMovement(false);
        }
        if (Opts.NetUpdateFrequency > 0.0f) {
            CDO->NetUpdateFrequency = Opts.NetUpdateFrequency;
        }
    }
    if (Opts.bOverrideTick) {
        CDO->PrimaryActorTick.bCanEverTick = Opts.bCanEverTick;
        CDO->PrimaryActorTick.bStartWithTickEnabled = Opts.bCanEverTick && Opts.bStartWithTickEnabled;
        if (Opts.TickInterval > 0.0f) {
            CDO->PrimaryActorTick.TickInterval = Opts.TickInterval;
        }
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

inline UStaticMeshComponent* ConfigureStaticMesh(
    USCS_Node* Node, UStaticMesh* Mesh,
    const FVector& RelLoc = FVector::ZeroVector,
    const FRotator& RelRot = FRotator::ZeroRotator,
    const FVector& RelScale = FVector::OneVector,
    bool bNoCollision = true,
    UMaterialInterface* OptMat = nullptr) {
    UStaticMeshComponent* SMC = Node ? Cast<UStaticMeshComponent>(Node->ComponentTemplate) : nullptr;
    if (!SMC) return nullptr;
    if (Mesh) SMC->SetStaticMesh(Mesh);
    SMC->SetRelativeLocation(RelLoc);
    SMC->SetRelativeRotation(RelRot);
    SMC->SetRelativeScale3D(RelScale);
    if (bNoCollision) {
        SMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (OptMat) {
        SMC->SetMaterial(0, OptMat);
    }
    return SMC;
}

inline UAudioComponent* ConfigureAudio(
    USCS_Node* Node,
    USoundClass* SoundClass = nullptr,
    USoundAttenuation* Attenuation = nullptr,
    bool bAutoActivate = false,
    bool bIsUISound = false) {
    UAudioComponent* AC = Node ? Cast<UAudioComponent>(Node->ComponentTemplate) : nullptr;
    if (!AC) return nullptr;
    AC->bAutoActivate = bAutoActivate;
    AC->bIsUISound = bIsUISound;
    if (SoundClass) {
        AC->SoundClassOverride = SoundClass;
    }
    if (Attenuation) {
        AC->AttenuationSettings = Attenuation;
        AC->bAllowSpatialization = true;
    }
    return AC;
}

inline void ConfigureInstantUsable(UInstantUsable* Usable, const TCHAR* DefaultText,
                                   int32 PriorityVal = 0, bool bInitialUsable = true) {
    if (!Usable) return;
    if (FBoolProperty* PU = FindFProperty<FBoolProperty>(UInstantUsable::StaticClass(), TEXT("Usable"))) {
        PU->SetPropertyValue_InContainer(Usable, bInitialUsable);
    }
    if (FBoolProperty* PUI = FindFProperty<FBoolProperty>(UInstantUsable::StaticClass(), TEXT("bShowUsingUI"))) {
        PUI->SetPropertyValue_InContainer(Usable, true);
    }
    if (FBoolProperty* PRT = FindFProperty<FBoolProperty>(UUsableComponentBase::StaticClass(), TEXT("IsRayTraceTriggered"))) {
        PRT->SetPropertyValue_InContainer(Usable, true);
    }
    if (FTextProperty* PT = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) {
        PT->SetPropertyValue_InContainer(Usable, FText::FromString(DefaultText));
    }
    if (FIntProperty* PP = FindFProperty<FIntProperty>(UUsableComponentBase::StaticClass(), TEXT("Priority"))) {
        PP->SetPropertyValue_InContainer(Usable, PriorityVal);
    }
}

inline bool PopulateCDONameStringMap(UBlueprint* BP, FName PropName, const TMap<FName, FString>& Entries) {
    if (!BP || !BP->GeneratedClass) return false;
    UObject* CDO = BP->GeneratedClass->GetDefaultObject();
    FMapProperty* MapProp = CastField<FMapProperty>(BP->GeneratedClass->FindPropertyByName(PropName));
    if (!CDO || !MapProp) return false;
    if (!CastField<FNameProperty>(MapProp->KeyProp) || !CastField<FStrProperty>(MapProp->ValueProp)) {
        return false;
    }
    FScriptMapHelper Helper(MapProp, MapProp->ContainerPtrToValuePtr<void>(CDO));
    Helper.EmptyValues();
    for (const TPair<FName, FString>& Pair : Entries) {
        const int32 Idx = Helper.AddDefaultValue_Invalid_NeedsRehash();
        *reinterpret_cast<FName*>(Helper.GetKeyPtr(Idx)) = Pair.Key;
        *reinterpret_cast<FString*>(Helper.GetValuePtr(Idx)) = Pair.Value;
    }
    Helper.Rehash();
    return true;
}

} // namespace Infra
} // namespace DGRK2
