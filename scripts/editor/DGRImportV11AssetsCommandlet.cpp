#include "DGRImportV11AssetsCommandlet.h"

#include "k2/infra/DGRMaterialBuilder.h"

#include "AssetImportTask.h"
#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxImportUI.h"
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

bool ImportInlineDigitFont(const FString& TtfDiskPath, const FString& DestFolder) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *TtfDiskPath) || Bytes.Num() < 16) {
        UE_LOG(LogDGRImportV11, Error, TEXT("TTF not found or too small: %s"), *TtfDiskPath);
        return false;
    }
    const bool bIsTTF = (Bytes[0] == 0x00 && Bytes[1] == 0x01 && Bytes[2] == 0x00 && Bytes[3] == 0x00);
    const bool bIsOTF = (Bytes[0] == 'O'  && Bytes[1] == 'T'  && Bytes[2] == 'T'  && Bytes[3] == 'O');
    if (!bIsTTF && !bIsOTF) {
        UE_LOG(LogDGRImportV11, Error, TEXT("Invalid TTF/OTF magic in %s"), *TtfDiskPath);
        return false;
    }

    // 1. Create fresh inline UFontFace (idempotent on re-import; InitializeFromBulkData asserts !HasData())
    const FString FaceName = TEXT("FF_DGR_Digits");
    UPackage* FacePkg = CreatePackage(*(DestFolder / FaceName));
    if (!FacePkg) return false;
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
        return false;
    }

    // 2. Create Runtime composite UFont referencing the inline UFontFace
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
    FTypefaceEntry Entry(FName(TEXT("Regular")));
    Entry.Font = FFontData(Face);
    Font->CompositeFont.DefaultTypeface.Fonts.Add(Entry);
    Font->CompositeFont.FallbackTypeface.Typeface.Fonts.Empty();
    Font->PostEditChange();
    FAssetRegistryModule::AssetCreated(Font);
    const bool bOk = SaveAssetPkg(Font);
    UE_LOG(LogDGRImportV11, Display, TEXT("Font %s (Inline %d bytes) saved=%d"), *FontName, Bytes.Num(), bOk ? 1 : 0);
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

    // 4. Import DGR Digit Font (Oswald-Medium inline TTF) & V11 UI PNGs
    if (!ImportInlineDigitFont(FPaths::Combine(RepoRoot, TEXT("assets_src/fonts/Oswald-Medium.ttf")), TEXT("/Game/DGR_Mod/UI/Fonts"))) {
        ++Errors;
    }

    const FString UiSrc = FPaths::Combine(RepoRoot, TEXT("assets_src/ui/v11"));
    const FString UiDst = TEXT("/Game/DGR_Mod/UI/Common");
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("HELP_ICON.png")),            UiDst, TEXT("T_DGR_HelpIcon")))     ++Errors;
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("line_alcohol.png")),         UiDst, TEXT("T_DGR_LineAlcohol")))  ++Errors;
    if (!ImportUITexturePNG(FPaths::Combine(UiSrc, TEXT("FRAME_HEADING_NORMAL.png")), UiDst, TEXT("T_DGR_HeadingFrame"))) ++Errors;

    return Errors;
}

int32 ImportChairPhase(const FString& RepoRoot) {
    (void)RepoRoot;
    UE_LOG(LogDGRImportV11, Display, TEXT("Chair phase pending Codex chair/chains/sitting asset delivery (Task 4)."));
    return 0;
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
    if (Phase == TEXT("platinum") || Phase == TEXT("all")) {
        Errors += ImportPlatinumPhase(RepoRoot);
    }
    if (Phase == TEXT("chair") || Phase == TEXT("all")) {
        Errors += ImportChairPhase(RepoRoot);
    }
    UE_LOG(LogDGRImportV11, Display, TEXT("=== DGRImportV11Assets END (Errors=%d) ==="), Errors);
    return Errors == 0 ? 0 : 1;
}
