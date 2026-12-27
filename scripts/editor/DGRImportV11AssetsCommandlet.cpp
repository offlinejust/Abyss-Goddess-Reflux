#include "DGRImportV11AssetsCommandlet.h"

#include "k2/infra/DGRMaterialBuilder.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetImportTask.h"
#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Factories/TextureFactory.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRImportV11, Log, All);

namespace {

bool SaveAssetPkg(UObject* Asset) {
    if (!Asset) return false;
    UPackage* Pkg = Asset->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString File = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
    return UPackage::SavePackage(Pkg, Asset, RF_Public | RF_Standalone, *File,
                                 GError, nullptr, false, true, SAVE_NoError);
}

UMaterialInterface* CreatePbrMaterial(
    const FString& Folder, const FString& Name,
    const FLinearColor& BaseColor, float Metallic, float Roughness,
    const FLinearColor& Emissive = FLinearColor::Black) {
    DGRK2::Infra::FMaterialGraphBuilder MB;
    FString Err;
    if (!MB.Begin(Folder, Name, Err, true)) {
        UE_LOG(LogDGRImportV11, Error, TEXT("CreatePbrMaterial(%s) Begin failed: %s"), *Name, *Err);
        return nullptr;
    }
    MB.Mat->BlendMode = BLEND_Opaque;
    MB.Mat->SetShadingModel(MSM_DefaultLit);

    auto* BaseC = MB.AddExpr<UMaterialExpressionConstant3Vector>();
    BaseC->Constant = BaseColor;
    MB.Mat->BaseColor.Expression = BaseC;
    MB.Mat->Metallic.Expression  = MB.Const(Metallic);
    MB.Mat->Roughness.Expression = MB.Const(Roughness);

    if (!Emissive.IsAlmostBlack()) {
        auto* EmC = MB.AddExpr<UMaterialExpressionConstant3Vector>();
        EmC->Constant = Emissive;
        MB.Mat->EmissiveColor.Expression = EmC;
    }

    UMaterialInterface* Out = MB.FinalizeAndSave(Err);
    if (!Out) {
        UE_LOG(LogDGRImportV11, Error, TEXT("CreatePbrMaterial(%s) Save failed: %s"), *Name, *Err);
    }
    return Out;
}

UStaticMesh* ImportStaticMeshFbx(
    const FString& FbxPath, const FString& DestPkgPath, const FString& AssetName,
    bool bPreserveExistingCollision) {
    if (!FPaths::FileExists(FbxPath)) {
        UE_LOG(LogDGRImportV11, Error, TEXT("FBX not found: %s"), *FbxPath);
        return nullptr;
    }

    FKAggregateGeom SavedAggGeom;
    bool bHasSavedCol = false;
    if (bPreserveExistingCollision) {
        const FString ExistingPath = FString::Printf(TEXT("%s/%s.%s"), *DestPkgPath, *AssetName, *AssetName);
        if (UStaticMesh* OldSM = LoadObject<UStaticMesh>(nullptr, *ExistingPath)) {
            if (OldSM->BodySetup && OldSM->BodySetup->AggGeom.GetElementCount() > 0) {
                SavedAggGeom = OldSM->BodySetup->AggGeom;
                bHasSavedCol = true;
            }
        }
    }

    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_StaticMesh;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->bImportAsSkeletal = false;
    UI->bImportMesh = true;
    UI->bImportAnimations = false;
    UI->StaticMeshImportData->bCombineMeshes = true;
    UI->StaticMeshImportData->bAutoGenerateCollision = false;
    UI->StaticMeshImportData->bOneConvexHullPerUCX = true;
    UI->StaticMeshImportData->bGenerateLightmapUVs = false;
    UI->StaticMeshImportData->bConvertScene = true;
    UI->StaticMeshImportData->bConvertSceneUnit = true;

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPkgPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
    AssetTools.Get().ImportAssetTasks({ Task });

    UStaticMesh* SM = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        if (UStaticMesh* Loaded = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *ObjPath))) {
            SM = Loaded;
            break;
        }
    }
    if (!SM) {
        const FString FallbackPath = FString::Printf(TEXT("%s/%s.%s"), *DestPkgPath, *AssetName, *AssetName);
        SM = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *FallbackPath));
    }

    Task->RemoveFromRoot();
    UI->RemoveFromRoot();

    if (!SM) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Failed to import StaticMesh %s -> %s/%s"), *FbxPath, *DestPkgPath, *AssetName);
        return nullptr;
    }

    if (bHasSavedCol) {
        if (!SM->BodySetup) {
            SM->CreateBodySetup();
        }
        if (SM->BodySetup && SM->BodySetup->AggGeom.GetElementCount() == 0) {
            SM->BodySetup->AggGeom = SavedAggGeom;
            SM->BodySetup->InvalidatePhysicsData();
            SM->BodySetup->CreatePhysicsMeshes();
        }
    }
    return SM;
}

bool AssignMaterialsBySlotName(
    UStaticMesh* SM, const TMap<FName, UMaterialInterface*>& NameMap,
    const TArray<UMaterialInterface*>& FallbackByIdx) {
    if (!SM) return false;
    TArray<FStaticMaterial>& Slots = SM->GetStaticMaterials();
    for (int32 i = 0; i < Slots.Num(); ++i) {
        UMaterialInterface* Chosen = nullptr;
        if (UMaterialInterface* const* Found = NameMap.Find(Slots[i].ImportedMaterialSlotName)) {
            Chosen = *Found;
        } else if (UMaterialInterface* const* Found2 = NameMap.Find(Slots[i].MaterialSlotName)) {
            Chosen = *Found2;
        } else if (FallbackByIdx.IsValidIndex(i)) {
            Chosen = FallbackByIdx[i];
        }
        if (Chosen) {
            Slots[i].MaterialInterface = Chosen;
        }
        UE_LOG(LogDGRImportV11, Display, TEXT("  %s slot[%d] imported='%s' -> '%s'"),
               *SM->GetName(), i, *Slots[i].ImportedMaterialSlotName.ToString(),
               Slots[i].MaterialInterface ? *Slots[i].MaterialInterface->GetName() : TEXT("<null>"));
    }
    SM->PostEditChange();
    const bool bOk = SaveAssetPkg(SM);
    const FVector Sz = SM->GetBounds().BoxExtent * 2.0f;
    UE_LOG(LogDGRImportV11, Display, TEXT("SM %s: mats=%d verts=%d uv=%d size=(%.1f,%.1f,%.1f) saved=%d"),
           *SM->GetName(), Slots.Num(), SM->GetNumVertices(0),
           SM->GetNumUVChannels(0), Sz.X, Sz.Y, Sz.Z, bOk ? 1 : 0);
    return bOk;
}

UTexture2D* ImportUITexturePNG(const FString& DiskPath, const FString& DestFolder, const FString& AssetName) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogDGRImportV11, Error, TEXT("UI PNG not found: %s"), *DiskPath);
        return nullptr;
    }
    UPackage* Pkg = CreatePackage(*(DestFolder / AssetName));
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();

    UTextureFactory* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    Factory->SuppressImportOverwriteDialog();
    Factory->NoCompression = false;
    Factory->MipGenSettings = TMGS_NoMipmaps;
    Factory->LODGroup = TEXTUREGROUP_UI;

    const uint8* Ptr = Bytes.GetData();
    UTexture2D* Tex = Cast<UTexture2D>(Factory->FactoryCreateBinary(
        UTexture2D::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone,
        nullptr, TEXT("png"), Ptr, Ptr + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Tex) {
        UE_LOG(LogDGRImportV11, Error, TEXT("UTextureFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    Tex->SRGB = true;
    Tex->LODGroup = TEXTUREGROUP_UI;
    Tex->MipGenSettings = TMGS_NoMipmaps;
    Tex->UpdateResource();
    FAssetRegistryModule::AssetCreated(Tex);
    SaveAssetPkg(Tex);
    UE_LOG(LogDGRImportV11, Display, TEXT("UI Tex %s: %dx%d saved"), *AssetName, Tex->GetSizeX(), Tex->GetSizeY());
    return Tex;
}

UFontFace* ImportSingleInlineFontFace(const FString& TtfDiskPath, const FString& DestFolder, const FString& FaceName) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *TtfDiskPath) || Bytes.Num() < 16) {
        UE_LOG(LogDGRImportV11, Error, TEXT("TTF not found or too small: %s"), *TtfDiskPath);
        return nullptr;
    }
    const bool bIsTTF = (Bytes[0] == 0x00 && Bytes[1] == 0x01 && Bytes[2] == 0x00 && Bytes[3] == 0x00);
    const bool bIsOTF = (Bytes[0] == 'O'  && Bytes[1] == 'T'  && Bytes[2] == 'T'  && Bytes[3] == 'O');
    if (!bIsTTF && !bIsOTF) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Invalid TTF/OTF magic in %s"), *TtfDiskPath);
        return nullptr;
    }
    UPackage* FacePkg = CreatePackage(*(DestFolder / FaceName));
    if (!FacePkg) return nullptr;
    FacePkg->FullyLoad();
    if (UObject* OldFace = StaticFindObjectFast(UObject::StaticClass(), FacePkg, FName(*FaceName))) {
        OldFace->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        OldFace->ClearFlags(RF_Public | RF_Standalone);
    }
    UFontFace* Face = NewObject<UFontFace>(FacePkg, *FaceName, RF_Public | RF_Standalone);
    Face->InitializeFromBulkData(TtfDiskPath, EFontHinting::Default, Bytes.GetData(), Bytes.Num());
    Face->LoadingPolicy = EFontLoadingPolicy::Inline;
    Face->Hinting       = EFontHinting::Default;
    Face->LayoutMethod  = EFontLayoutMethod::Metrics;
    Face->CacheSubFaces();
    Face->LoadingPolicy = EFontLoadingPolicy::Inline;
    FAssetRegistryModule::AssetCreated(Face);
    if (!SaveAssetPkg(Face)) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Failed to save UFontFace %s"), *FaceName);
        return nullptr;
    }
    UE_LOG(LogDGRImportV11, Display, TEXT("FontFace %s (Inline %d bytes) saved"), *FaceName, Bytes.Num());
    return Face;
}

bool ImportInlineDigitFont(const FString& PrimaryTtfPath, const FString& FallbackTtfPath, const FString& DestFolder) {
    UFontFace* PrimaryFace  = ImportSingleInlineFontFace(PrimaryTtfPath,  DestFolder, TEXT("FF_DGR_Digits_Amarante"));
    UFontFace* FallbackFace = ImportSingleInlineFontFace(FallbackTtfPath, DestFolder, TEXT("FF_DGR_Digits_CyrFallback"));
    if (!PrimaryFace || !FallbackFace) return false;

    const FString FontName = TEXT("F_DGR_Digits");
    UPackage* FontPkg = CreatePackage(*(DestFolder / FontName));
    if (!FontPkg) return false;
    FontPkg->FullyLoad();
    UFont* Font = FindObject<UFont>(FontPkg, *FontName);
    if (!Font) {
        Font = NewObject<UFont>(FontPkg, *FontName, RF_Public | RF_Standalone);
    }
    Font->FontCacheType = EFontCacheType::Runtime;
    Font->LegacyFontSize = 24;
    Font->CompositeFont.DefaultTypeface.Fonts.Empty();
    {
        FTypefaceEntry Entry(FName(TEXT("Regular")));
        Entry.Font = FFontData(PrimaryFace);
        Font->CompositeFont.DefaultTypeface.Fonts.Add(Entry);
    }
    Font->CompositeFont.FallbackTypeface.Typeface.Fonts.Empty();
    {
        FTypefaceEntry FbEntry(FName(TEXT("Regular")));
        FbEntry.Font = FFontData(FallbackFace);
        Font->CompositeFont.FallbackTypeface.Typeface.Fonts.Add(FbEntry);
        Font->CompositeFont.FallbackTypeface.ScalingFactor = 0.85f;
    }
    Font->PostEditChange();
    FAssetRegistryModule::AssetCreated(Font);
    const bool bOk = SaveAssetPkg(Font);
    UE_LOG(LogDGRImportV11, Display, TEXT("Composite Font %s (Amarante + NotoSerif-Black @0.85) saved=%d"), *FontName, bOk ? 1 : 0);
    return bOk;
}

int32 ImportPlatinumPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    const FString MatFolder  = TEXT("/Game/DGR_Mod/Art/Materials");
    const FString MeshFolder = TEXT("/Game/DGR_Mod/Art/Meshes");
    const FString FbxDir     = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/meshes_v11"));

    // 1. Black-platinum PBR materials (Linear RGB from Codex asset-spec.json)
    UMaterialInterface* MatPlatinum  = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Candelabra_Platinum"), FLinearColor(0.62f, 0.65f, 0.70f), 1.0f,  0.32f);
    UMaterialInterface* MatIron      = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Candelabra_Iron"),     FLinearColor(0.018f, 0.020f, 0.026f), 0.90f, 0.42f);
    UMaterialInterface* MatBarSteel  = CreatePbrMaterial(MatFolder, TEXT("M_DGR_BarSteel"),            FLinearColor(0.035f, 0.040f, 0.050f), 0.70f, 0.48f);
    UMaterialInterface* MatTrayInlay = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Tray_Inlay"),          FLinearColor(0.012f, 0.014f, 0.022f), 0.35f, 0.38f);
    UMaterialInterface* MatMonDisp   = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Monitor_Display"),     FLinearColor(0.015f, 0.020f, 0.028f), 0.15f, 0.12f);
    UMaterialInterface* MatMonRecess = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Monitor_Recess"),      FLinearColor(0.008f, 0.009f, 0.012f), 0.30f, 0.55f);
    UMaterialInterface* MatAmethyst  = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_Candelabra_Amethyst.M_DGR_Candelabra_Amethyst"));
    if (!MatAmethyst) {
        MatAmethyst = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Candelabra_Amethyst"), FLinearColor(0.32f, 0.04f, 0.60f), 0.0f, 0.08f, FLinearColor(0.55f, 0.12f, 1.0f) * 2.5f);
    }
    if (!MatPlatinum || !MatIron || !MatBarSteel || !MatTrayInlay || !MatMonDisp || !MatMonRecess || !MatAmethyst) {
        return 1;
    }

    TMap<FName, UMaterialInterface*> SlotNameMap;
    SlotNameMap.Add(TEXT("M_DGR_Candelabra_Platinum"), MatPlatinum);
    SlotNameMap.Add(TEXT("M_DGR_Candelabra_Gold"),     MatPlatinum);
    SlotNameMap.Add(TEXT("M_DGR_Candelabra_Iron"),     MatIron);
    SlotNameMap.Add(TEXT("M_DGR_Tray_Inlay"),          MatTrayInlay);
    SlotNameMap.Add(TEXT("M_DGR_Monitor_Display"),     MatMonDisp);
    SlotNameMap.Add(TEXT("M_DGR_Monitor_Recess"),      MatMonRecess);
    SlotNameMap.Add(TEXT("M_DGR_Candelabra_Amethyst"), MatAmethyst);

    // 2. Import Codex gothic black-platinum StaticMeshes (match by ImportedMaterialSlotName!)
    if (UStaticMesh* MonSM = ImportStaticMeshFbx(FPaths::Combine(FbxDir, TEXT("SM_DGR_ScreenFrame_Gothic_Platinum.fbx")), MeshFolder, TEXT("SM_DGR_ScreenFrame"), false)) {
        if (!AssignMaterialsBySlotName(MonSM, SlotNameMap, { MatPlatinum, MatIron, MatMonDisp, MatAmethyst, MatMonRecess })) ++Errors;
    } else { ++Errors; }

    if (UStaticMesh* TraySM = ImportStaticMeshFbx(FPaths::Combine(FbxDir, TEXT("SM_DGR_Tray_Gothic_Platinum.fbx")), MeshFolder, TEXT("SM_DGR_Tray"), false)) {
        if (!AssignMaterialsBySlotName(TraySM, SlotNameMap, { MatIron, MatPlatinum, MatTrayInlay, MatAmethyst })) ++Errors;
    } else { ++Errors; }

    if (UStaticMesh* CandSM = ImportStaticMeshFbx(FPaths::Combine(FbxDir, TEXT("SM_DGR_Candelabra_Platinum.fbx")), MeshFolder, TEXT("SM_DGR_Candelabra"), true)) {
        if (!AssignMaterialsBySlotName(CandSM, SlotNameMap, { MatIron, MatPlatinum, MatAmethyst })) ++Errors;
    } else { ++Errors; }

    // 3. Recolor existing BarCounter Base & Lid in-place (preserves BlockAll collision and avoids excluded vanilla stubs)
    TMap<FName, UMaterialInterface*> EmptyMap;
    for (const TCHAR* CounterMesh : { TEXT("SM_DGR_BarCounter_Base"), TEXT("SM_DGR_BarCounter_Lid") }) {
        const FString ObjPath = FString::Printf(TEXT("%s/%s.%s"), *MeshFolder, CounterMesh, CounterMesh);
        if (UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *ObjPath)) {
            if (!AssignMaterialsBySlotName(SM, EmptyMap, { MatBarSteel, MatPlatinum })) ++Errors;
        } else {
            UE_LOG(LogDGRImportV11, Error, TEXT("Missing existing bar counter mesh: %s"), *ObjPath);
            ++Errors;
        }
    }

    // 4. Import DGR Round Font (Amarante-Regular + NotoSerif-Black Cyrillic fallback inline TTF) & V11 UI PNGs
    if (!ImportInlineDigitFont(
            FPaths::Combine(RepoRoot, TEXT("assets_src/fonts/Amarante-Regular.ttf")),
            FPaths::Combine(RepoRoot, TEXT("assets_src/fonts/NotoSerif-Black.ttf")),
            TEXT("/Game/DGR_Mod/UI/Fonts"))) {
        ++Errors;
    }

    const FString UiSrc = FPaths::Combine(RepoRoot, TEXT("assets_src/ui/v11"));
    const FString UiDst = TEXT("/Game/DGR_Mod/UI/Common");
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("HELP_ICON.png")),            UiDst, TEXT("T_DGR_HelpIcon")))     ++Errors;
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("line_alcohol.png")),         UiDst, TEXT("T_DGR_LineAlcohol")))  ++Errors;
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("FRAME_HEADING_NORMAL.png")), UiDst, TEXT("T_DGR_HeadingFrame"))) ++Errors;

    return Errors;
}

USkeletalMesh* ImportSkeletalMeshFbx(
    const FString& FbxPath, const FString& DestPkgPath, const FString& AssetName) {
    if (!FPaths::FileExists(FbxPath)) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Skeletal FBX not found: %s"), *FbxPath);
        return nullptr;
    }
    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_SkeletalMesh;
    UI->bImportAsSkeletal = true;
    UI->bImportMesh = true;
    UI->bImportAnimations = false;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->bCreatePhysicsAsset = false;
    UI->SkeletalMeshImportData->bImportMorphTargets = false;
    UI->SkeletalMeshImportData->bUpdateSkeletonReferencePose = false;
    UI->SkeletalMeshImportData->bConvertScene = true;
    UI->SkeletalMeshImportData->bConvertSceneUnit = true;

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPkgPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
    AssetTools.Get().ImportAssetTasks({ Task });

    USkeletalMesh* SK = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        if (USkeletalMesh* Loaded = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, *ObjPath))) {
            SK = Loaded;
            break;
        }
    }
    if (!SK) {
        const FString FallbackPath = FString::Printf(TEXT("%s/%s.%s"), *DestPkgPath, *AssetName, *AssetName);
        SK = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, *FallbackPath));
    }
    Task->RemoveFromRoot();
    UI->RemoveFromRoot();
    return SK;
}

UAnimSequence* ImportAnimSequenceFbx(
    const FString& FbxPath, const FString& DestPkgPath, const FString& AssetName,
    USkeleton* TargetSkeleton, int32 CustomSampleRate) {
    if (!FPaths::FileExists(FbxPath) || !TargetSkeleton) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Anim FBX or TargetSkeleton missing: %s"), *FbxPath);
        return nullptr;
    }
    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_Animation;
    UI->bImportAsSkeletal = false;
    UI->bImportMesh = false;
    UI->bImportAnimations = true;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->Skeleton = TargetSkeleton;
    UI->AnimSequenceImportData->bConvertScene = true;
    UI->AnimSequenceImportData->bConvertSceneUnit = true;
    UI->AnimSequenceImportData->bImportBoneTracks = true;
    UI->AnimSequenceImportData->AnimationLength = FBXALIT_ExportedTime;
    UI->AnimSequenceImportData->bDoNotImportCurveWithZero = false;
    if (CustomSampleRate > 0) {
        UI->AnimSequenceImportData->bUseDefaultSampleRate = false;
        UI->AnimSequenceImportData->CustomSampleRate = CustomSampleRate;
    }

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPkgPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
    AssetTools.Get().ImportAssetTasks({ Task });

    UAnimSequence* Seq = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        if (UAnimSequence* Loaded = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, *ObjPath))) {
            Seq = Loaded;
            break;
        }
    }
    if (!Seq) {
        const FString FallbackPath = FString::Printf(TEXT("%s/%s.%s"), *DestPkgPath, *AssetName, *AssetName);
        Seq = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, *FallbackPath));
    }
    Task->RemoveFromRoot();
    UI->RemoveFromRoot();
    if (Seq) {
        Seq->PostEditChange();
        SaveAssetPkg(Seq);
        UE_LOG(LogDGRImportV11, Display, TEXT("AnimSeq %s: frames=%d len=%.2fs saved"),
               *Seq->GetName(), Seq->GetNumberOfFrames(), Seq->GetPlayLength());
    }
    return Seq;
}

UAnimMontage* CreateHoldLastFrameMontage(
    UAnimSequence* Seq, const FString& DestPkgPath, const FString& MontageName,
    const FName& SlotName, float BlendInSec, float BlendOutSec) {
    if (!Seq || !Seq->GetSkeleton()) return nullptr;
    USkeleton* Skel = Seq->GetSkeleton();
    Skel->RegisterSlotNode(SlotName);
    SaveAssetPkg(Skel);

    const FString FullPkg = DestPkgPath / MontageName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();
    UAnimMontage* Montage = NewObject<UAnimMontage>(Pkg, FName(*MontageName), RF_Public | RF_Standalone);
    Montage->SetSkeleton(Skel);

    FSlotAnimationTrack& SlotTrack = Montage->SlotAnimTracks[0];
    SlotTrack.SlotName = SlotName;

    FAnimSegment Seg;
    Seg.AnimReference = Seq;
    Seg.AnimStartTime = 0.0f;
    Seg.AnimEndTime = Seq->GetPlayLength();
    Seg.AnimPlayRate = 1.0f;
    Seg.LoopingCount = 1;
    Seg.StartPos = 0.0f;
    SlotTrack.AnimTrack.AnimSegments.Add(Seg);

    Montage->SequenceLength = Seq->GetPlayLength();
    Montage->BlendIn.SetBlendTime(BlendInSec);
    Montage->BlendOut.SetBlendTime(BlendOutSec);
    Montage->bEnableAutoBlendOut = false;

    FCompositeSection DefaultSec;
    DefaultSec.SectionName = FName(TEXT("Default"));
    DefaultSec.NextSectionName = NAME_None;
    DefaultSec.LinkMontage(Montage, 0.0f);
    Montage->CompositeSections.Add(DefaultSec);

    Montage->PostEditChange();
    FAssetRegistryModule::AssetCreated(Montage);
    SaveAssetPkg(Montage);
    UE_LOG(LogDGRImportV11, Display, TEXT("Montage %s: slot='%s' len=%.2fs holdLastFrame=1 saved"),
           *MontageName, *SlotName.ToString(), Montage->SequenceLength);
    return Montage;
}

UAnimMontage* CreateTrimmedMontage(
    UAnimSequence* Seq, const FString& DestPkgPath, const FString& MontageName,
    const FName& SlotName, float StartTimeSec, float BlendInSec, float BlendOutSec, bool bAutoBlendOut) {
    if (!Seq || !Seq->GetSkeleton()) return nullptr;
    USkeleton* Skel = Seq->GetSkeleton();
    Skel->RegisterSlotNode(SlotName);
    SaveAssetPkg(Skel);

    const float SafeStart = FMath::Clamp(StartTimeSec, 0.0f, FMath::Max(0.0f, Seq->GetPlayLength() - 0.1f));
    const float PlayLen   = FMath::Max(0.1f, Seq->GetPlayLength() - SafeStart);

    const FString FullPkg = DestPkgPath / MontageName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();
    UAnimMontage* Montage = NewObject<UAnimMontage>(Pkg, FName(*MontageName), RF_Public | RF_Standalone);
    Montage->SetSkeleton(Skel);

    FSlotAnimationTrack& SlotTrack = Montage->SlotAnimTracks[0];
    SlotTrack.SlotName = SlotName;

    FAnimSegment Seg;
    Seg.AnimReference = Seq;
    Seg.AnimStartTime = SafeStart;
    Seg.AnimEndTime = Seq->GetPlayLength();
    Seg.AnimPlayRate = 1.0f;
    Seg.LoopingCount = 1;
    Seg.StartPos = 0.0f;
    SlotTrack.AnimTrack.AnimSegments.Add(Seg);

    Montage->SequenceLength = PlayLen;
    Montage->BlendIn.SetBlendTime(BlendInSec);
    Montage->BlendOut.SetBlendTime(BlendOutSec);
    Montage->bEnableAutoBlendOut = bAutoBlendOut;

    FCompositeSection DefaultSec;
    DefaultSec.SectionName = FName(TEXT("Default"));
    DefaultSec.NextSectionName = NAME_None;
    DefaultSec.LinkMontage(Montage, 0.0f);
    Montage->CompositeSections.Add(DefaultSec);

    Montage->PostEditChange();
    FAssetRegistryModule::AssetCreated(Montage);
    SaveAssetPkg(Montage);
    UE_LOG(LogDGRImportV11, Display, TEXT("Montage %s: slot='%s' start=%.2fs len=%.2fs autoBlendOut=%d saved"),
           *MontageName, *SlotName.ToString(), SafeStart, Montage->SequenceLength, bAutoBlendOut ? 1 : 0);
    return Montage;
}

int32 ImportPrayPhase(const FString& RepoRoot, const FString& PraySrc) {
    int32 Errors = 0;
    const bool bUseLegacy = PraySrc.Equals(TEXT("legacy"), ESearchCase::IgnoreCase);
    const FString PrayDir = FPaths::Combine(RepoRoot, bUseLegacy ? TEXT("assets_src/animations/soul_absorb") : TEXT("assets_src/animations/soul_absorb_straight"));
    const TCHAR* Suffix   = bUseLegacy ? TEXT("SoulAbsorb") : TEXT("SoulAbsorbFlat");
    auto ImportOne = [&](const TCHAR* RigLabel, const TCHAR* SubDir, const TCHAR* SkelPath, FName SlotName) {
        USkeleton* Skel = LoadObject<USkeleton>(nullptr, SkelPath);
        if (!Skel) {
            UE_LOG(LogDGRImportV11, Error, TEXT("Missing skeleton %s for PraySoul"), SkelPath);
            ++Errors;
            return;
        }
        const FString FbxFile  = FPaths::Combine(PrayDir, FString::Printf(TEXT("%s_DGR_%s.fbx"), RigLabel, Suffix));
        const FString DestPkg  = FString::Printf(TEXT("/Game/DGR_Mod/Animations/%s"), SubDir);
        const FString AnimName = FString::Printf(TEXT("%s_DGR_PraySoul"), RigLabel);
        UAnimSequence* Seq = ImportAnimSequenceFbx(FbxFile, DestPkg, AnimName, Skel, 48);
        if (!Seq) { ++Errors; return; }
        // Trim static 0..1.20s lead-in so prayer motion starts immediately on Absorb click (~2.925s)
        if (!CreateTrimmedMontage(Seq, DestPkg, AnimName + TEXT("_Montage"), SlotName, 1.20f, 0.12f, 0.18f, true)) {
            ++Errors;
        }
    };
    ImportOne(TEXT("1P"), TEXT("FP"), TEXT("/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton.1P_Dwarf_Rig_Skeleton"), FName(TEXT("DefaultSlot")));
    ImportOne(TEXT("3P"), TEXT("TP"), TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"), FName(TEXT("UpperBody_WithAim")));
    return Errors;
}

int32 ImportChairPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    const FString MatFolder  = TEXT("/Game/DGR_Mod/Art/Materials");
    const FString MeshFolder = TEXT("/Game/DGR_Mod/Art/Meshes");
    const FString FbxDir     = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/chair_v11"));

    UMaterialInterface* MatIron     = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_Candelabra_Iron.M_DGR_Candelabra_Iron"));
    UMaterialInterface* MatPlatinum = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_Candelabra_Platinum.M_DGR_Candelabra_Platinum"));
    UMaterialInterface* MatAmethyst = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_Candelabra_Amethyst.M_DGR_Candelabra_Amethyst"));
    UMaterialInterface* MatLeather  = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Stool_Leather"),   FLinearColor(0.025f, 0.018f, 0.035f), 0.05f, 0.69f);
    UMaterialInterface* MatChains   = CreatePbrMaterial(MatFolder, TEXT("M_DGR_Chains_Platinum"), FLinearColor(0.40f,  0.43f,  0.49f),  1.00f, 0.29f);
    if (!MatIron || !MatPlatinum || !MatAmethyst || !MatLeather || !MatChains) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Chair phase missing required PBR materials"));
        return 1;
    }

    // 1. Restraint Stool StaticMesh (match by ImportedMaterialSlotName)
    TMap<FName, UMaterialInterface*> StoolMap;
    StoolMap.Add(TEXT("M_DGR_Stool_BlackIron"), MatIron);
    StoolMap.Add(TEXT("M_DGR_Stool_Platinum"),  MatPlatinum);
    StoolMap.Add(TEXT("M_DGR_Stool_Leather"),   MatLeather);
    StoolMap.Add(TEXT("M_DGR_Stool_Amethyst"),  MatAmethyst);
    if (UStaticMesh* StoolSM = ImportStaticMeshFbx(FPaths::Combine(FbxDir, TEXT("SM_DGR_RestraintStool.fbx")), MeshFolder, TEXT("SM_DGR_RestraintStool"), false)) {
        if (!AssignMaterialsBySlotName(StoolSM, StoolMap, { MatIron, MatPlatinum, MatLeather, MatAmethyst })) ++Errors;
        const FBoxSphereBounds B = StoolSM->GetBounds();
        UE_LOG(LogDGRImportV11, Display, TEXT("SM_DGR_RestraintStool bounds origin=(%.2f,%.2f,%.2f) extent=(%.2f,%.2f,%.2f)"),
               B.Origin.X, B.Origin.Y, B.Origin.Z, B.BoxExtent.X, B.BoxExtent.Y, B.BoxExtent.Z);
    } else { ++Errors; }

    // 2. Flower Chains SkeletalMesh (own skeleton, NoPhysicsAsset, fixed bounds) + 60fps Bind AnimSequence
    if (USkeletalMesh* ChainsSK = ImportSkeletalMeshFbx(FPaths::Combine(FbxDir, TEXT("SK_DGR_FlowerChains_Bind.fbx")), MeshFolder, TEXT("SK_DGR_FlowerChains"))) {
        for (int32 i = 0; i < ChainsSK->Materials.Num(); ++i) {
            ChainsSK->Materials[i].MaterialInterface = MatChains;
        }
        // Codex manifest chain_bounds_cm: min=(-100,-80,-730), max=(100,110,160) -> conservative symmetric box so frustum culling never clips
        ChainsSK->SetImportedBounds(FBoxSphereBounds(FBox(FVector(-120.0f, -120.0f, -750.0f), FVector(120.0f, 120.0f, 180.0f))));
        ChainsSK->SetPositiveBoundsExtension(FVector(25.0f, 25.0f, 25.0f));
        ChainsSK->SetNegativeBoundsExtension(FVector(25.0f, 25.0f, 25.0f));
        ChainsSK->PostEditChange();
        if (ChainsSK->Skeleton) SaveAssetPkg(ChainsSK->Skeleton);
        if (!SaveAssetPkg(ChainsSK)) ++Errors;
        UE_LOG(LogDGRImportV11, Display, TEXT("SK_DGR_FlowerChains: bones=%d mats=%d boundsZ=[%.1f..%.1f]"),
               ChainsSK->RefSkeleton.GetNum(), ChainsSK->Materials.Num(),
               ChainsSK->GetBounds().Origin.Z - ChainsSK->GetBounds().BoxExtent.Z,
               ChainsSK->GetBounds().Origin.Z + ChainsSK->GetBounds().BoxExtent.Z);

        if (!ImportAnimSequenceFbx(FPaths::Combine(FbxDir, TEXT("SK_DGR_FlowerChains_Bind.fbx")),
                                   TEXT("/Game/DGR_Mod/Animations/Props"), TEXT("A_DGR_FlowerChains_Bind"),
                                   ChainsSK->Skeleton, 60)) {
            ++Errors;
        }
    } else { ++Errors; }

    // 3. 3P Dwarf Sit AnimSequence (30fps on vanilla 3P_Dwarf_Rig_Skeleton) + DefaultSlot hold-last-frame Montage
    USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
    if (!Skel3P) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Missing vanilla 3P_Dwarf_Rig_Skeleton"));
        return Errors + 1;
    }
    if (UAnimSequence* SitSeq = ImportAnimSequenceFbx(FPaths::Combine(FbxDir, TEXT("3P_DGR_Sit.fbx")),
                                                      TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_Sit"),
                                                      Skel3P, 30)) {
        if (!CreateHoldLastFrameMontage(SitSeq, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_Sit_Montage"),
                                        FName(TEXT("DefaultSlot")), 0.15f, 0.22f)) {
            ++Errors;
        }
    } else { ++Errors; }

    return Errors;
}

} // namespace

UDGRImportV11AssetsCommandlet::UDGRImportV11AssetsCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRImportV11AssetsCommandlet::Main(const FString& Params) {
    const FString RepoRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("..")));
    FString Phase = TEXT("all");
    FParse::Value(*Params, TEXT("Phase="), Phase, false);
    Phase = Phase.ToLower();

    UE_LOG(LogDGRImportV11, Display, TEXT("=== DGRImportV11Assets START (Phase=%s) ==="), *Phase);
    int32 Errors = 0;
    if (Phase == TEXT("fonts")) {
        if (!ImportInlineDigitFont(
                FPaths::Combine(RepoRoot, TEXT("assets_src/fonts/Amarante-Regular.ttf")),
                FPaths::Combine(RepoRoot, TEXT("assets_src/fonts/NotoSerif-Black.ttf")),
                TEXT("/Game/DGR_Mod/UI/Fonts"))) {
            ++Errors;
        }
        const FString UiSrc = FPaths::Combine(RepoRoot, TEXT("assets_src/ui/v11"));
        if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("HELP_ICON.png")), TEXT("/Game/DGR_Mod/UI/Common"), TEXT("T_DGR_HelpIcon"))) {
            ++Errors;
        }
    }
    if (Phase == TEXT("platinum") || Phase == TEXT("all")) {
        Errors += ImportPlatinumPhase(RepoRoot);
    }
    if (Phase == TEXT("chair") || Phase == TEXT("all")) {
        Errors += ImportChairPhase(RepoRoot);
    }
    if (Phase == TEXT("pray") || Phase == TEXT("all")) {
        FString PraySrc = TEXT("straight");
        FParse::Value(*Params, TEXT("PraySrc="), PraySrc, false);
        Errors += ImportPrayPhase(RepoRoot, PraySrc);
    }
    UE_LOG(LogDGRImportV11, Display, TEXT("=== DGRImportV11Assets END (Errors=%d) ==="), Errors);
    return Errors == 0 ? 0 : 1;
}
