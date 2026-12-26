#pragma once

#include "CoreMinimal.h"
#include "AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "HAL/FileManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundClass.h"
#include "UObject/Package.h"

// Thin asset/Blueprint infrastructure facade (zero manual K2 node wiring; all graph logic uses FK2Builder).
namespace DGRBP {

inline FEdGraphPinType MakePinType(FName Category, UObject* SubCatObj = nullptr,
                                   EPinContainerType Container = EPinContainerType::None) {
    FEdGraphPinType T;
    T.PinCategory = Category;
    T.PinSubCategoryObject = SubCatObj;
    T.ContainerType = Container;
    return T;
}

inline FEdGraphPinType MakeMapPinType(FName KeyCategory, UObject* KeySubCatObj,
                                      FName ValCategory, UObject* ValSubCatObj) {
    FEdGraphPinType T;
    T.PinCategory = KeyCategory;
    T.PinSubCategoryObject = KeySubCatObj;
    T.ContainerType = EPinContainerType::Map;
    T.PinValueType.TerminalCategory = ValCategory;
    T.PinValueType.TerminalSubCategoryObject = ValSubCatObj;
    return T;
}

inline UBlueprint* CreateFreshBlueprint(const FString& PackagePath, const FString& AssetName,
                                        UClass* ParentClass,
                                        UClass* BlueprintClass = UBlueprint::StaticClass(),
                                        UClass* GeneratedClass = UBlueprintGeneratedClass::StaticClass()) {
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Package = CreatePackage(*FullPkg);
    if (!Package) return nullptr;
    Package->FullyLoad();

    if (UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Package, FName(*AssetName))) {
        Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Existing->ClearFlags(RF_Public | RF_Standalone);
    }

    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        ParentClass, Package, FName(*AssetName), BPTYPE_Normal, BlueprintClass, GeneratedClass);
    if (!BP) return nullptr;

    if (UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP)) {
        TArray<UEdGraphNode*> ToRemove = EG->Nodes;
        for (UEdGraphNode* N : ToRemove) {
            EG->RemoveNode(N);
        }
    }
    return BP;
}

inline bool CompileAndSaveBlueprint(UBlueprint* BP, FString& OutError) {
    if (!BP) {
        OutError = TEXT("Null Blueprint");
        return false;
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::SkipGarbageCollection, &Results);
    if (Results.NumErrors != 0 || BP->Status != BS_UpToDate) {
        FString MsgSummary;
        for (const TSharedRef<FTokenizedMessage>& M : Results.Messages) {
            if (M->GetSeverity() == EMessageSeverity::Error) {
                MsgSummary += M->ToText().ToString() + TEXT(" | ");
            }
        }
        OutError = FString::Printf(TEXT("Compile failed for %s: errors=%d warnings=%d status=%d msgs=[%s]"),
                                   *BP->GetName(), Results.NumErrors, Results.NumWarnings,
                                   static_cast<int32>(BP->Status), *MsgSummary);
        return false;
    }

    UPackage* Pkg = BP->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(BP);
    if (!UPackage::SavePackage(Pkg, BP, RF_Public | RF_Standalone, *Filename,
                               GError, nullptr, false, true, SAVE_NoError)) {
        OutError = FString::Printf(TEXT("SavePackage failed for %s"), *Filename);
        return false;
    }
    return true;
}

inline bool AddVariable(UBlueprint* BP, FName VarName, const FEdGraphPinType& PinType,
                        const FString& DefaultValue = TEXT(""),
                        bool bReplicated = false, bool bRepNotify = false) {
    if (!FBlueprintEditorUtils::AddMemberVariable(BP, VarName, PinType, DefaultValue)) {
        return false;
    }
    if (bReplicated || bRepNotify) {
        const FName RepFuncName = FName(*(FString(TEXT("OnRep_")) + VarName.ToString()));
        if (bRepNotify) {
            bool bHasGraph = false;
            for (UEdGraph* G : BP->FunctionGraphs) {
                if (G && G->GetFName() == RepFuncName) {
                    bHasGraph = true;
                    break;
                }
            }
            if (!bHasGraph) {
                UEdGraph* RepGraph = FBlueprintEditorUtils::CreateNewGraph(
                    BP, RepFuncName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
                FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, RepGraph, true, nullptr);
            }
        }
        for (FBPVariableDescription& Var : BP->NewVariables) {
            if (Var.VarName == VarName) {
                Var.PropertyFlags |= CPF_Net;
                if (bRepNotify) {
                    Var.PropertyFlags |= CPF_RepNotify;
                    Var.RepNotifyFunc = RepFuncName;
                }
                break;
            }
        }
        if (bRepNotify) {
            FBlueprintEditorUtils::SetBlueprintVariableRepNotifyFunc(BP, VarName, RepFuncName);
        }
    }
    return true;
}

inline UEdGraph* RequireEventGraph(UBlueprint* BP, FString& OutErr) {
    UEdGraph* EG = BP ? FBlueprintEditorUtils::FindEventGraph(BP) : nullptr;
    if (!EG) {
        OutErr = FString::Printf(TEXT("RequireEventGraph(%s): EventGraph missing"),
                                 BP ? *BP->GetName() : TEXT("NULL"));
    }
    return EG;
}

template <typename TAsset>
TAsset* RequireAsset(const TCHAR* AssetPath, FString& OutErr) {
    TAsset* Asset = LoadObject<TAsset>(nullptr, AssetPath);
    if (!Asset) {
        OutErr = FString::Printf(TEXT("RequireAsset: failed to load %s"), AssetPath);
    }
    return Asset;
}

inline USCS_Node* AddSCSComponent(UBlueprint* BP, UClass* CompClass, FName CompName, USCS_Node* ParentNode = nullptr) {
    if (!BP || !BP->SimpleConstructionScript) return nullptr;
    USCS_Node* Node = BP->SimpleConstructionScript->CreateNode(CompClass, CompName);
    if (ParentNode) {
        ParentNode->AddChildNode(Node);
    } else {
        BP->SimpleConstructionScript->AddNode(Node);
    }
    return Node;
}

inline USoundClass* GetOrCreateVanillaSfxSoundClass() {
    const FString FullPath = TEXT("/Game/Audio/SoundControl/SoundClasses/SFX.SFX");
    if (USoundClass* Existing = LoadObject<USoundClass>(nullptr, *FullPath)) {
        return Existing;
    }
    UPackage* Pkg = CreatePackage(TEXT("/Game/Audio/SoundControl/SoundClasses/SFX"));
    if (!Pkg) return nullptr;
    USoundClass* Obj = NewObject<USoundClass>(Pkg, TEXT("SFX"), RF_Public | RF_Standalone);
    if (!Obj) return nullptr;
    FAssetRegistryModule::AssetCreated(Obj);
    Pkg->MarkPackageDirty();
    const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
    UPackage::SavePackage(Pkg, Obj, RF_Public | RF_Standalone, *File, GError, nullptr, false, true, SAVE_NoError);
    return Obj;
}

inline UObject* GetOrCreateVanillaStubAsset(const FString& PackagePath, const FString& AssetName, UClass* AssetClass) {
    const FString FullObjPath = FString::Printf(TEXT("%s/%s.%s"), *PackagePath, *AssetName, *AssetName);
    if (UObject* Existing = LoadObject<UObject>(nullptr, *FullObjPath)) {
        return Existing;
    }
    const FString FullPkgName = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkgName);
    if (!Pkg) return nullptr;
    UObject* Obj = NewObject<UObject>(Pkg, AssetClass, FName(*AssetName), RF_Public | RF_Standalone);
    if (!Obj) return nullptr;
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        FullPkgName, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    FAssetRegistryModule::AssetCreated(Obj);
    UPackage::SavePackage(Pkg, Obj, RF_Public | RF_Standalone, *Filename,
                          GError, nullptr, false, true, SAVE_NoError);
    return Obj;
}

} // namespace DGRBP
