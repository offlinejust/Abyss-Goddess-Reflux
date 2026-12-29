#include "DGRImportSession2Commandlet.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetImportTask.h"
#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Factories/MaterialFactoryNew.h"
#include "Factories/TextureFactory.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/FileHelper.h"
#include "Misc/ObjectThumbnail.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ObjectTools.h"
#include "PhysicsEngine/BodySetup.h"
#include "RenderingThread.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "ShaderCompiler.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace {

bool SaveAssetPackage(UObject* Asset) {
    if (!Asset) return false;
    UPackage* Pkg = Asset->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    return UPackage::SavePackage(Pkg, Asset, RF_Public | RF_Standalone, *Filename,
                                 GError, nullptr, false, true, SAVE_NoError);
}

UMaterial* CreateSimpleMaterial(
    const FString& PackagePath,
    const FString& AssetName,
    const FLinearColor& BaseColor,
    float Metallic,
    float Roughness,
    bool bTranslucent = false,
    float Opacity = 1.0f,
    bool bSeparateTranslucency = false,
    const FLinearColor& EmissiveColor = FLinearColor::Black,
    bool bUsedWithSkeletalMesh = false) {
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;

    UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
    UMaterial* Mat = Cast<UMaterial>(Factory->FactoryCreateNew(
        UMaterial::StaticClass(), Pkg, FName(*AssetName),
        RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Mat) return nullptr;

    if (bTranslucent) {
        Mat->BlendMode = BLEND_Translucent;
        Mat->TranslucencyLightingMode = TLM_Surface;
        Mat->bEnableSeparateTranslucency = bSeparateTranslucency;
    } else {
        Mat->BlendMode = BLEND_Opaque;
    }
    if (bUsedWithSkeletalMesh) {
        Mat->bUsedWithSkeletalMesh = true;
    }

    auto* ColorExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    ColorExpr->Constant = BaseColor;
    Mat->Expressions.Add(ColorExpr);
    Mat->BaseColor.Expression = ColorExpr;

    auto* MetExpr = NewObject<UMaterialExpressionConstant>(Mat);
    MetExpr->R = Metallic;
    Mat->Expressions.Add(MetExpr);
    Mat->Metallic.Expression = MetExpr;

    auto* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
    RoughExpr->R = Roughness;
    Mat->Expressions.Add(RoughExpr);
    Mat->Roughness.Expression = RoughExpr;

    if (bTranslucent) {
        auto* OpExpr = NewObject<UMaterialExpressionConstant>(Mat);
        OpExpr->R = Opacity;
        Mat->Expressions.Add(OpExpr);
        Mat->Opacity.Expression = OpExpr;
    }

    if (!EmissiveColor.IsAlmostBlack()) {
        auto* EmExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
        EmExpr->Constant = EmissiveColor;
        Mat->Expressions.Add(EmExpr);
        Mat->EmissiveColor.Expression = EmExpr;
    }

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    FAssetRegistryModule::AssetCreated(Mat);
    SaveAssetPackage(Mat);
    return Mat;
}

UTexture2D* ImportEyeTexturePNG(const FString& DiskPath, const FString& UEFolder, const FString& AssetName) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: texture not found: %s"), *DiskPath);
        return nullptr;
    }
    UPackage* Pkg = CreatePackage(*(UEFolder / AssetName));
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();
    UTextureFactory* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    Factory->SuppressImportOverwriteDialog();
    Factory->NoCompression = false;
    Factory->MipGenSettings = TMGS_FromTextureGroup;
    Factory->LODGroup = TEXTUREGROUP_World;
    const uint8* Ptr = Bytes.GetData();
    UTexture2D* Tex = Cast<UTexture2D>(Factory->FactoryCreateBinary(
        UTexture2D::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, TEXT("png"),
        Ptr, Ptr + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Tex) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: UTextureFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    Tex->CompressionSettings = TC_Default;   // DXT5: RGB albedo + A emissive mask
    Tex->MipGenSettings = TMGS_FromTextureGroup;
    Tex->LODGroup = TEXTUREGROUP_World;
    Tex->SRGB = true;
    Tex->AddressX = TA_Clamp;
    Tex->AddressY = TA_Clamp;
    Tex->PostEditChange();
    FAssetRegistryModule::AssetCreated(Tex);
    SaveAssetPackage(Tex);
    return Tex;
}

// Eyeball: BaseColor = T.rgb, Emissive = T.rgb * T.a * Boost (iris glows, sclera faintly self-lit), wet low roughness.
UMaterial* CreateEyeBallMaterial(const FString& PackagePath, UTexture2D* Tex) {
    const FString AssetName = TEXT("M_DGR_Eye_Ball");
    UPackage* Pkg = CreatePackage(*(PackagePath / AssetName));
    if (!Pkg || !Tex) return nullptr;
    UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
    UMaterial* Mat = Cast<UMaterial>(Factory->FactoryCreateNew(
        UMaterial::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Mat) return nullptr;
    Mat->BlendMode = BLEND_Opaque;
    auto* TS = NewObject<UMaterialExpressionTextureSample>(Mat);
    TS->Texture = Tex;
    TS->SamplerType = SAMPLERTYPE_Color;
    Mat->Expressions.Add(TS);
    Mat->BaseColor.Connect(0, TS);
    auto* EmA = NewObject<UMaterialExpressionMultiply>(Mat);
    EmA->A.Connect(0, TS);   // RGB
    EmA->B.Connect(4, TS);   // A
    Mat->Expressions.Add(EmA);
    auto* Boost = NewObject<UMaterialExpressionConstant>(Mat);
    Boost->R = 2.2f;
    Mat->Expressions.Add(Boost);
    auto* Em = NewObject<UMaterialExpressionMultiply>(Mat);
    Em->A.Expression = EmA;
    Em->B.Expression = Boost;
    Mat->Expressions.Add(Em);
    Mat->EmissiveColor.Expression = Em;
    auto* Rough = NewObject<UMaterialExpressionConstant>(Mat);
    Rough->R = 0.12f;
    Mat->Expressions.Add(Rough);
    Mat->Roughness.Expression = Rough;
    auto* Spec = NewObject<UMaterialExpressionConstant>(Mat);
    Spec->R = 0.7f;
    Mat->Expressions.Add(Spec);
    Mat->Specular.Expression = Spec;
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    FAssetRegistryModule::AssetCreated(Mat);
    SaveAssetPackage(Mat);
    return Mat;
}

// Eyelids: glossy black skin with a faint violet Fresnel rim so the closed (black) eye still reads in the dim bar.
UMaterial* CreateEyeLidMaterial(const FString& PackagePath) {
    const FString AssetName = TEXT("M_DGR_Eye_Lid");
    UPackage* Pkg = CreatePackage(*(PackagePath / AssetName));
    if (!Pkg) return nullptr;
    UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
    UMaterial* Mat = Cast<UMaterial>(Factory->FactoryCreateNew(
        UMaterial::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Mat) return nullptr;
    Mat->BlendMode = BLEND_Opaque;
    Mat->TwoSided = true;
    auto* BC = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    BC->Constant = FLinearColor(0.006f, 0.005f, 0.008f);
    Mat->Expressions.Add(BC);
    Mat->BaseColor.Expression = BC;
    auto* Rough = NewObject<UMaterialExpressionConstant>(Mat);
    Rough->R = 0.28f;
    Mat->Expressions.Add(Rough);
    Mat->Roughness.Expression = Rough;
    auto* Fr = NewObject<UMaterialExpressionFresnel>(Mat);
    Fr->Exponent = 4.0f;
    Fr->BaseReflectFraction = 0.0f;
    Mat->Expressions.Add(Fr);
    auto* RimC = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    RimC->Constant = FLinearColor(0.10f, 0.03f, 0.16f);
    Mat->Expressions.Add(RimC);
    auto* Rim = NewObject<UMaterialExpressionMultiply>(Mat);
    Rim->A.Expression = Fr;
    Rim->B.Expression = RimC;
    Mat->Expressions.Add(Rim);
    Mat->EmissiveColor.Expression = Rim;
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    FAssetRegistryModule::AssetCreated(Mat);
    SaveAssetPackage(Mat);
    return Mat;
}

UObject* ImportFbxAsset(
    const FString& FbxPath,
    const FString& DestPackagePath,
    const FString& AssetName,
    EFBXImportType ImportType,
    USkeleton* TargetSkeleton = nullptr,
    int32 ForcedSampleRate = 0) {
    if (!FPaths::FileExists(FbxPath)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: FBX not found: %s"), *FbxPath);
        return nullptr;
    }

    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = ImportType;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->bImportAsSkeletal = (ImportType == FBXIT_SkeletalMesh);
    UI->bImportMesh = (ImportType != FBXIT_Animation);
    UI->bImportAnimations = (ImportType == FBXIT_Animation);
    UI->Skeleton = TargetSkeleton;

    if (ImportType == FBXIT_StaticMesh) {
        UI->StaticMeshImportData->bCombineMeshes = true;
        UI->StaticMeshImportData->bAutoGenerateCollision = false;
        UI->StaticMeshImportData->bOneConvexHullPerUCX = true;
        UI->StaticMeshImportData->bGenerateLightmapUVs = false;
        UI->StaticMeshImportData->bConvertScene = true;
        UI->StaticMeshImportData->bConvertSceneUnit = true;
    } else if (ImportType == FBXIT_SkeletalMesh) {
        UI->SkeletalMeshImportData->bConvertScene = true;
        UI->SkeletalMeshImportData->bConvertSceneUnit = true;
        UI->SkeletalMeshImportData->bImportMorphTargets = false;
        UI->SkeletalMeshImportData->bUpdateSkeletonReferencePose = false;
        UI->bCreatePhysicsAsset = false;
    } else if (ImportType == FBXIT_Animation) {
        UI->AnimSequenceImportData->bConvertScene = true;
        UI->AnimSequenceImportData->bConvertSceneUnit = true;
        UI->AnimSequenceImportData->bImportBoneTracks = true;
        UI->AnimSequenceImportData->AnimationLength = FBXALIT_ExportedTime;
        if (ForcedSampleRate > 0) {
            UI->AnimSequenceImportData->bUseDefaultSampleRate = false;
            UI->AnimSequenceImportData->CustomSampleRate = ForcedSampleRate;
        }
    }

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPackagePath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
    AssetToolsModule.Get().ImportAssetTasks({ Task });

    UObject* Imported = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        UObject* Loaded = StaticLoadObject(UObject::StaticClass(), nullptr, *ObjPath);
        if (Loaded) {
            if ((ImportType == FBXIT_StaticMesh && Loaded->IsA<UStaticMesh>()) ||
                (ImportType == FBXIT_SkeletalMesh && Loaded->IsA<USkeletalMesh>()) ||
                (ImportType == FBXIT_Animation && Loaded->IsA<UAnimSequence>())) {
                Imported = Loaded;
                break;
            }
        }
    }
    if (!Imported) {
        const FString FallbackPath = FString::Printf(TEXT("%s/%s.%s"), *DestPackagePath, *AssetName, *AssetName);
        Imported = StaticLoadObject(UObject::StaticClass(), nullptr, *FallbackPath);
    }

    Task->RemoveFromRoot();
    UI->RemoveFromRoot();

    if (!Imported) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: Failed to import %s -> %s/%s"), *FbxPath, *DestPackagePath, *AssetName);
        return nullptr;
    }

    SaveAssetPackage(Imported);
    if (USkeletalMesh* SK = Cast<USkeletalMesh>(Imported)) {
        if (SK->GetSkeleton()) {
            SaveAssetPackage(SK->GetSkeleton());
        }
    }
    return Imported;
}

bool RenderObjectThumbnailToPng(UObject* Asset, const FString& OutPngPath, int32 Size = 512) {
    if (!Asset) return false;
    FObjectThumbnail Thumb;
    // Pass 1: trigger shader compilation jobs for all materials referenced by Asset
    ThumbnailTools::RenderThumbnail(
        Asset,
        Size,
        Size,
        ThumbnailTools::EThumbnailTextureFlushMode::AlwaysFlush,
        nullptr,
        &Thumb);
    if (GShaderCompilingManager) {
        GShaderCompilingManager->FinishAllCompilation();
    }
    FlushRenderingCommands();

    // Pass 2: render final shaded thumbnail with all shaders compiled
    ThumbnailTools::RenderThumbnail(
        Asset,
        Size,
        Size,
        ThumbnailTools::EThumbnailTextureFlushMode::AlwaysFlush,
        nullptr,
        &Thumb);
    FlushRenderingCommands();

    const TArray<uint8>& RawBytes = Thumb.GetUncompressedImageData();
    if (RawBytes.Num() != Size * Size * 4) {
        UE_LOG(LogTemp, Warning, TEXT("DGR_S2: Thumbnail render returned %d bytes for %s"), RawBytes.Num(), *Asset->GetName());
        return false;
    }

    IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
    TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
    if (!ImageWrapper.IsValid()) return false;

    if (!ImageWrapper->SetRaw(RawBytes.GetData(), RawBytes.Num(), Size, Size, ERGBFormat::BGRA, 8)) {
        return false;
    }

    const TArray64<uint8>& PngData = ImageWrapper->GetCompressed();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPngPath), true);
    return FFileHelper::SaveArrayToFile(PngData, *OutPngPath);
}

UTexture2D* ImportUITexturePNG(const FString& DiskPath, const FString& UEFolder, const FString& AssetName) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: UI texture not found: %s"), *DiskPath);
        return nullptr;
    }
    UPackage* Pkg = CreatePackage(*(UEFolder / AssetName));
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
        UTexture2D::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone, nullptr, TEXT("png"),
        Ptr, Ptr + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Tex) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2: UTextureFactory failed for UI %s"), *DiskPath);
        return nullptr;
    }
    Tex->CompressionSettings = TC_EditorIcon;
    Tex->MipGenSettings = TMGS_NoMipmaps;
    Tex->LODGroup = TEXTUREGROUP_UI;
    Tex->SRGB = true;
    Tex->AddressX = TA_Clamp;
    Tex->AddressY = TA_Clamp;
    Tex->PostEditChange();
    FAssetRegistryModule::AssetCreated(Tex);
    SaveAssetPackage(Tex);
    return Tex;
}

UAnimMontage* CreateGestureMontage(
    UAnimSequence* Seq,
    const FString& DestPkgPath,
    const FString& MontageName,
    const FName& SlotName,
    bool bLoop = false,
    float BlendInSec = 0.15f,
    float BlendOutSec = 0.15f) {
    if (!Seq || !Seq->GetSkeleton()) return nullptr;
    USkeleton* Skel = Seq->GetSkeleton();
    Skel->RegisterSlotNode(SlotName);
    if (SlotName == FName(TEXT("UpperBody_WithAim"))) {
        Skel->SetSlotGroupName(SlotName, FName(TEXT("UpperBodyGroup")));
    }
    SaveAssetPackage(Skel);

    const FString FullPkg = DestPkgPath / MontageName;
    UPackage* Pkg = CreatePackage(*FullPkg);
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
    if (MontageName.Contains(TEXT("ChoiceIdle")) || MontageName.Contains(TEXT("ChoiceHover"))) {
        Montage->BlendIn.SetBlendOption(EAlphaBlendOption::Cubic);
        Montage->BlendOut.SetBlendOption(EAlphaBlendOption::Cubic);
    }

    if (bLoop) {
        Montage->bEnableAutoBlendOut = false;
    }
    FCompositeSection DefaultSec;
    DefaultSec.SectionName = FName(TEXT("Default"));
    DefaultSec.LinkMontage(Montage, 0.0f);
    if (bLoop) {
        DefaultSec.NextSectionName = FName(TEXT("Default"));
    }
    Montage->CompositeSections.Add(DefaultSec);

    Montage->PostEditChange();
    FAssetRegistryModule::AssetCreated(Montage);
    SaveAssetPackage(Montage);
    return Montage;
}

TSharedPtr<FJsonObject> VerifySkeletonRefPoseParity(
    USkeleton* Skeleton,
    const FString& VanillaJsonPath,
    int32& InOutErrorCount) {
    TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
    int32 Checked = 0;
    int32 Mismatched = 0;
    float MaxPosErr = 0.0f;
    float MinQuatDot = 1.0f;

    FString RawJson;
    if (!Skeleton || !FFileHelper::LoadFileToString(RawJson, *VanillaJsonPath)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2_PARITY: Failed to load vanilla skeleton JSON: %s"), *VanillaJsonPath);
        InOutErrorCount++;
        Out->SetNumberField(TEXT("checked_bones"), 0);
        Out->SetNumberField(TEXT("mismatched_bones"), -1);
        Out->SetNumberField(TEXT("max_pos_err_uu"), 999.0);
        Out->SetNumberField(TEXT("min_quat_dot"), 0.0);
        return Out;
    }

    TArray<TSharedPtr<FJsonValue>> RootArr;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
    if (!FJsonSerializer::Deserialize(Reader, RootArr)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_S2_PARITY: Failed to parse JSON: %s"), *VanillaJsonPath);
        InOutErrorCount++;
        Out->SetNumberField(TEXT("checked_bones"), 0);
        Out->SetNumberField(TEXT("mismatched_bones"), -1);
        Out->SetNumberField(TEXT("max_pos_err_uu"), 999.0);
        Out->SetNumberField(TEXT("min_quat_dot"), 0.0);
        return Out;
    }

    TMap<FName, FTransform> VanillaPoses;
    for (const TSharedPtr<FJsonValue>& Val : RootArr) {
        const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
        if (!Val.IsValid() || !Val->TryGetObject(ObjPtr) || !ObjPtr) continue;
        FString TypeStr;
        if (!(*ObjPtr)->TryGetStringField(TEXT("Type"), TypeStr) || TypeStr != TEXT("Skeleton")) continue;
        const TSharedPtr<FJsonObject>* RefSkelPtr = nullptr;
        if (!(*ObjPtr)->TryGetObjectField(TEXT("ReferenceSkeleton"), RefSkelPtr) || !RefSkelPtr) continue;
        const TArray<TSharedPtr<FJsonValue>>* InfoArr = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* PoseArr = nullptr;
        if (!(*RefSkelPtr)->TryGetArrayField(TEXT("FinalRefBoneInfo"), InfoArr) ||
            !(*RefSkelPtr)->TryGetArrayField(TEXT("FinalRefBonePose"), PoseArr)) continue;
        const int32 Count = FMath::Min(InfoArr->Num(), PoseArr->Num());
        for (int32 i = 0; i < Count; ++i) {
            const TSharedPtr<FJsonObject> InfoObj = (*InfoArr)[i]->AsObject();
            const TSharedPtr<FJsonObject> PoseObj = (*PoseArr)[i]->AsObject();
            if (!InfoObj.IsValid() || !PoseObj.IsValid()) continue;
            const FName BoneName(*InfoObj->GetStringField(TEXT("Name")));
            const TSharedPtr<FJsonObject> TObj = PoseObj->GetObjectField(TEXT("Translation"));
            const TSharedPtr<FJsonObject> RObj = PoseObj->GetObjectField(TEXT("Rotation"));
            const FVector T(
                static_cast<float>(TObj->GetNumberField(TEXT("X"))),
                static_cast<float>(TObj->GetNumberField(TEXT("Y"))),
                static_cast<float>(TObj->GetNumberField(TEXT("Z"))));
            FQuat Q(
                static_cast<float>(RObj->GetNumberField(TEXT("X"))),
                static_cast<float>(RObj->GetNumberField(TEXT("Y"))),
                static_cast<float>(RObj->GetNumberField(TEXT("Z"))),
                static_cast<float>(RObj->GetNumberField(TEXT("W"))));
            Q.Normalize();
            VanillaPoses.Add(BoneName, FTransform(Q, T, FVector::OneVector));
        }
        break;
    }

    const FReferenceSkeleton& RefSkel = Skeleton->GetReferenceSkeleton();
    const TArray<FTransform>& ImpPoses = RefSkel.GetRefBonePose();
    for (int32 i = 0; i < RefSkel.GetNum(); ++i) {
        const FName BoneName = RefSkel.GetBoneName(i);
        const FTransform* Van = VanillaPoses.Find(BoneName);
        if (!Van) {
            UE_LOG(LogTemp, Error, TEXT("DGR_S2_PARITY: Bone %s missing from vanilla JSON %s"), *BoneName.ToString(), *VanillaJsonPath);
            Mismatched++;
            continue;
        }
        Checked++;
        const FVector ImpT = ImpPoses[i].GetTranslation();
        const FVector VanT = Van->GetTranslation();
        const float PosErr = FVector::Dist(ImpT, VanT);
        const FQuat ImpQ = ImpPoses[i].GetRotation().GetNormalized();
        const FQuat VanQ = Van->GetRotation().GetNormalized();
        const float QDot = FMath::Abs(ImpQ | VanQ);
        MaxPosErr = FMath::Max(MaxPosErr, PosErr);
        MinQuatDot = FMath::Min(MinQuatDot, QDot);
        if (PosErr > 0.05f || QDot < 0.9999f) {
            Mismatched++;
            UE_LOG(LogTemp, Error,
                TEXT("DGR_S2_PARITY_MISMATCH [%s] bone=%s posErr=%.4f uu qDot=%.6f impT=(%.3f,%.3f,%.3f) vanT=(%.3f,%.3f,%.3f) impQ=(%.4f,%.4f,%.4f,%.4f) vanQ=(%.4f,%.4f,%.4f,%.4f)"),
                *Skeleton->GetName(), *BoneName.ToString(), PosErr, QDot,
                ImpT.X, ImpT.Y, ImpT.Z, VanT.X, VanT.Y, VanT.Z,
                ImpQ.W, ImpQ.X, ImpQ.Y, ImpQ.Z, VanQ.W, VanQ.X, VanQ.Y, VanQ.Z);
        }
    }

    if (Checked == 0 || Mismatched > 0) {
        InOutErrorCount++;
    }
    UE_LOG(LogTemp, Display, TEXT("DGR_S2_PARITY [%s]: checked=%d mismatched=%d maxPosErr=%.5f uu minQuatDot=%.6f"),
        *Skeleton->GetName(), Checked, Mismatched, MaxPosErr, MinQuatDot);

    Out->SetNumberField(TEXT("checked_bones"), Checked);
    Out->SetNumberField(TEXT("mismatched_bones"), Mismatched);
    Out->SetNumberField(TEXT("max_pos_err_uu"), MaxPosErr);
    Out->SetNumberField(TEXT("min_quat_dot"), MinQuatDot);
    return Out;
}

}  // namespace

UDGRImportSession2Commandlet::UDGRImportSession2Commandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

bool UDGRImportSession2Commandlet::RenderAssetThumbnail(UObject* Asset, const FString& OutPngPath, int32 Size) {
    return RenderObjectThumbnailToPng(Asset, OutPngPath, Size);
}

int32 UDGRImportSession2Commandlet::Main(const FString& Params) {
    const FString RepoRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("..")));
    const FString FbxMeshDir = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/meshes"));
    const FString FbxPropsDir = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/props_v24"));
    const FString FbxAnimDir = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/animations"));
    const FString FbxAnimV24Dir = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/animations_v24"));
    const FString UePrevDir = FPaths::Combine(RepoRoot, TEXT("assets_src/previews/ue4"));
    IFileManager::Get().MakeDirectory(*UePrevDir, true);

    // Optional incremental import: -Assets=SM_A,SM_B re-imports only the listed static meshes (+ their materials/textures)
    // and skips the skeletal shot glass and the dwarf rigs. Without -Assets the full Session 2 set is imported.
    TArray<FString> OnlyAssets;
    {
        FString AssetsParam;
        if (FParse::Value(*Params, TEXT("Assets="), AssetsParam, false)) {
            AssetsParam.ParseIntoArray(OnlyAssets, TEXT(","), true);
        }
    }
    const bool bFullImport = OnlyAssets.Num() == 0;

    TSharedPtr<FJsonObject> ReportRoot = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> MeshEntries;
    TArray<TSharedPtr<FJsonValue>> SkelEntries;
    TArray<TSharedPtr<FJsonValue>> AnimEntries;
    int32 ErrorCount = 0;

    // 1. Create Materials (M_DGR_ShotGlass_Glass & Liquid explicitly enable bUsedWithSkeletalMesh=true)
    const FString MatPkg = TEXT("/Game/DGR_Mod/Art/Materials");
    UMaterial* MatShotGlass = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_ShotGlass_Glass"), FLinearColor(0.78f, 0.88f, 0.96f), 0.05f, 0.08f, true, 0.38f, true, FLinearColor::Black, true);
    UMaterial* MatShotLiquid = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_ShotGlass_Liquid"), FLinearColor(0.48f, 0.08f, 0.78f), 0.0f, 0.15f, false, 1.0f, false, FLinearColor(0.32f, 0.05f, 0.55f), true);
    UMaterial* MatTrayBlack = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Tray_Black"), FLinearColor(0.035f, 0.038f, 0.045f), 0.35f, 0.42f);
    UMaterial* MatTrayTrim = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Tray_Trim"), FLinearColor(0.28f, 0.24f, 0.36f), 0.75f, 0.30f);
    UMaterial* MatCoinHeaven = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Coin_Heaven"), FLinearColor(0.95f, 0.80f, 0.28f), 0.88f, 0.22f, false, 1.0f, false, FLinearColor(0.25f, 0.20f, 0.05f));
    UMaterial* MatCoinHell = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Coin_Hell"), FLinearColor(0.68f, 0.08f, 0.12f), 0.72f, 0.28f, false, 1.0f, false, FLinearColor(0.30f, 0.03f, 0.04f));
    UMaterial* MatCoinRim = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Coin_Rim"), FLinearColor(0.42f, 0.36f, 0.26f), 0.92f, 0.25f);
    UMaterial* MatTapsMetal = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_BeerTaps_Metal"), FLinearColor(0.45f, 0.48f, 0.52f), 0.88f, 0.30f);
    UMaterial* MatTapsBrass = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_BeerTaps_Brass"), FLinearColor(0.76f, 0.56f, 0.18f), 0.90f, 0.25f);
    UMaterial* MatTapsViolet = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_BeerTaps_VioletTube"), FLinearColor(0.50f, 0.12f, 0.82f), 0.10f, 0.15f, false, 1.0f, false, FLinearColor(0.35f, 0.07f, 0.60f));
    UMaterial* MatScreenBody = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_ScreenFrame_Body"), FLinearColor(0.18f, 0.20f, 0.22f), 0.72f, 0.42f);
    UMaterial* MatScreenAccent = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_ScreenFrame_Accent"), FLinearColor(0.85f, 0.52f, 0.08f), 0.45f, 0.38f);
    UMaterial* MatScreenFace = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_ScreenFrame_Screen"), FLinearColor(0.03f, 0.06f, 0.08f), 0.10f, 0.12f, false, 1.0f, false, FLinearColor(0.02f, 0.08f, 0.10f));
    // Femme trick-gauge eyes + candelabra (assets_src/blender/build_dgr_eye_candelabra.py)
    UTexture2D* TexEye = ImportEyeTexturePNG(
        FPaths::Combine(RepoRoot, TEXT("assets_src/textures/T_DGR_Eye_BaseColor.png")), TEXT("/Game/DGR_Mod/Art/Textures"), TEXT("T_DGR_Eye_BaseColor"));
    if (!TexEye) ErrorCount++;
    UMaterial* MatEyeBall = CreateEyeBallMaterial(MatPkg, TexEye);
    UMaterial* MatEyeLid = CreateEyeLidMaterial(MatPkg);
    UMaterial* MatCandIron = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Candelabra_Iron"), FLinearColor(0.05f, 0.045f, 0.042f), 0.90f, 0.42f);
    UMaterial* MatCandGold = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Candelabra_Gold"), FLinearColor(0.70f, 0.48f, 0.17f), 1.0f, 0.30f, false, 1.0f, false, FLinearColor(0.035f, 0.022f, 0.006f));
    UMaterial* MatCandGem = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Candelabra_Amethyst"), FLinearColor(0.32f, 0.04f, 0.60f), 0.0f, 0.08f, false, 1.0f, false, FLinearColor(0.55f, 0.12f, 1.0f) * 2.5f);
    if (!MatEyeBall || !MatEyeLid) ErrorCount++;

    // v0.24 trick prop materials (assets_src/blender/dgr_hands/props_v24.py)
    UMaterial* MatPropBrass = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_Brass"), FLinearColor(0.78f, 0.56f, 0.20f), 0.90f, 0.30f);
    UMaterial* MatPropSteel = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_Steel"), FLinearColor(0.68f, 0.72f, 0.76f), 0.92f, 0.28f);
    UMaterial* MatPropFlame = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_Flame"), FLinearColor(1.0f, 0.55f, 0.12f), 0.0f, 0.20f, false, 1.0f, false, FLinearColor(1.0f, 0.45f, 0.08f) * 4.5f);
    UMaterial* MatPropWood = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_Wood"), FLinearColor(0.42f, 0.24f, 0.11f), 0.0f, 0.55f);
    UMaterial* MatPropWoodDark = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_WoodDark"), FLinearColor(0.30f, 0.10f, 0.08f), 0.0f, 0.48f);
    UMaterial* MatPropGlass = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_Glass"), FLinearColor(0.78f, 0.88f, 0.96f), 0.05f, 0.08f, true, 0.38f, true, FLinearColor::Black, false);
    UMaterial* MatPropLiquidPink = CreateSimpleMaterial(MatPkg, TEXT("M_DGR_Prop_LiquidPink"), FLinearColor(0.92f, 0.20f, 0.56f), 0.0f, 0.15f, false, 1.0f, false, FLinearColor(0.95f, 0.22f, 0.58f) * 1.4f);

    // Vanilla DRG bar counter material stubs (excluded from mod .pak so runtime resolves real DRG materials)
    const FString BarMatPkg = TEXT("/Game/LevelElements/Spacerig/Bar/DrinksDispenser/Materials");
    UMaterial* MatBar01 = CreateSimpleMaterial(BarMatPkg, TEXT("M_SpaceRig_BarCounter01"), FLinearColor(0.24f, 0.25f, 0.27f), 0.65f, 0.48f);
    UMaterial* MatBar02 = CreateSimpleMaterial(BarMatPkg, TEXT("M_SpaceRig_BarCounter02"), FLinearColor(0.58f, 0.42f, 0.14f), 0.55f, 0.40f);

    // 2. Import StaticMeshes
    struct FStaticSpec {
        FString Name;
        TArray<UMaterial*> Mats;
    };
    const TArray<FStaticSpec> StaticSpecs = {
        { TEXT("SM_DGR_ShotGlass"),            { MatShotGlass, MatShotLiquid } },
        { TEXT("SM_DGR_Tray"),                 { MatTrayBlack, MatTrayTrim } },
        { TEXT("SM_DGR_Coin"),                 { MatCoinHeaven, MatCoinHell, MatCoinRim } },
        { TEXT("SM_DGR_BarCounter_Base"),      { MatBar01, MatBar02 } },
        { TEXT("SM_DGR_BarCounter_Lid"),       { MatBar01, MatBar02 } },
        { TEXT("SM_DGR_BeerTaps"),             { MatTapsMetal, MatTapsBrass, MatTapsViolet } },
        { TEXT("SM_DGR_BeerTaps_MugNozzles"),  { MatTapsMetal, MatTapsBrass } },
        { TEXT("SM_DGR_BeerTaps_ShotNozzles"), { MatTapsMetal, MatTapsViolet } },
        { TEXT("SM_DGR_ScreenFrame"),          { MatScreenBody, MatScreenAccent, MatScreenFace } },
        { TEXT("SM_DGR_Eye_Ball"),             { MatEyeBall } },
        { TEXT("SM_DGR_Eye_LidUpper"),         { MatEyeLid } },
        { TEXT("SM_DGR_Eye_LidLower"),         { MatEyeLid } },
        { TEXT("SM_DGR_Candelabra"),           { MatCandIron, MatCandGold, MatCandGem } },
    };

    const FString MeshPkg = TEXT("/Game/DGR_Mod/Art/Meshes");
    for (const FStaticSpec& Spec : StaticSpecs) {
        if (!bFullImport && !OnlyAssets.Contains(Spec.Name)) continue;
        const FString FbxFile = FPaths::Combine(FbxMeshDir, Spec.Name + TEXT(".fbx"));
        UStaticMesh* SM = Cast<UStaticMesh>(ImportFbxAsset(FbxFile, MeshPkg, Spec.Name, FBXIT_StaticMesh));
        if (!SM) {
            ErrorCount++;
            continue;
        }
        for (int32 i = 0; i < SM->StaticMaterials.Num() && i < Spec.Mats.Num(); ++i) {
            if (Spec.Mats[i]) {
                SM->StaticMaterials[i].MaterialInterface = Spec.Mats[i];
            }
        }
        SM->PostEditChange();
        SaveAssetPackage(SM);

        const FBoxSphereBounds Bounds = SM->GetBounds();
        const FVector SizeUU = Bounds.BoxExtent * 2.0f;
        const int32 NumUV = SM->GetNumUVChannels(0);
        const int32 NumVerts = SM->GetNumVertices(0);
        const int32 NumConvex = SM->BodySetup ? SM->BodySetup->AggGeom.ConvexElems.Num() : 0;
        const bool bThumbOk = RenderObjectThumbnailToPng(SM, FPaths::Combine(UePrevDir, Spec.Name + TEXT("_ue4.png")));

        TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("name"), Spec.Name);
        Obj->SetStringField(TEXT("package"), SM->GetOutermost()->GetName());
        Obj->SetNumberField(TEXT("size_x_uu"), SizeUU.X);
        Obj->SetNumberField(TEXT("size_y_uu"), SizeUU.Y);
        Obj->SetNumberField(TEXT("size_z_uu"), SizeUU.Z);
        Obj->SetNumberField(TEXT("uv_channels"), NumUV);
        Obj->SetNumberField(TEXT("vertices"), NumVerts);
        Obj->SetNumberField(TEXT("materials"), SM->StaticMaterials.Num());
        Obj->SetNumberField(TEXT("collision_convex"), NumConvex);
        Obj->SetBoolField(TEXT("ue4_preview_ok"), bThumbOk);
        MeshEntries.Add(MakeShared<FJsonValueObject>(Obj));

        UE_LOG(LogTemp, Display, TEXT("DGR_S2_SM: %s size=(%.2f, %.2f, %.2f) uu verts=%d uv=%d mats=%d col=%d thumb=%d"),
            *Spec.Name, SizeUU.X, SizeUU.Y, SizeUU.Z, NumVerts, NumUV, SM->StaticMaterials.Num(), NumConvex, bThumbOk ? 1 : 0);
    }

    // 2b. Import 6 v0.24 Static Trick Props -> /Game/DGR_Mod/Art/Meshes/Props/
    const FString PropsMeshPkg = TEXT("/Game/DGR_Mod/Art/Meshes/Props");
    const TArray<FStaticSpec> PropSpecs = {
        { TEXT("SM_DGR_Prop_Lighter"), { MatPropBrass, MatPropSteel, MatPropFlame } },
        { TEXT("SM_DGR_Prop_Icepick"), { MatPropWood, MatPropSteel } },
        { TEXT("SM_DGR_Prop_Bell"),    { MatPropSteel, MatPropBrass } },
        { TEXT("SM_DGR_Prop_Hammer"),  { MatPropWoodDark, MatPropBrass } },
        { TEXT("SM_DGR_Prop_Syringe"), { MatPropGlass, MatPropSteel, MatPropLiquidPink } },
        { TEXT("SM_DGR_Prop_Pistol"),  { MatPropWood, MatPropSteel, MatPropBrass } },
    };
    for (const FStaticSpec& Spec : PropSpecs) {
        if (!bFullImport && !OnlyAssets.Contains(Spec.Name)) continue;
        const FString FbxFile = FPaths::Combine(FbxPropsDir, Spec.Name + TEXT(".fbx"));
        UStaticMesh* SM = Cast<UStaticMesh>(ImportFbxAsset(FbxFile, PropsMeshPkg, Spec.Name, FBXIT_StaticMesh));
        if (!SM) {
            ErrorCount++;
            continue;
        }
        for (int32 i = 0; i < SM->StaticMaterials.Num() && i < Spec.Mats.Num(); ++i) {
            if (Spec.Mats[i]) {
                SM->StaticMaterials[i].MaterialInterface = Spec.Mats[i];
            }
        }
        SM->PostEditChange();
        SaveAssetPackage(SM);
        const FBoxSphereBounds Bounds = SM->GetBounds();
        const FVector SizeUU = Bounds.BoxExtent * 2.0f;
        TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("name"), Spec.Name);
        Obj->SetStringField(TEXT("package"), SM->GetOutermost()->GetName());
        Obj->SetNumberField(TEXT("size_x_uu"), SizeUU.X);
        Obj->SetNumberField(TEXT("size_y_uu"), SizeUU.Y);
        Obj->SetNumberField(TEXT("size_z_uu"), SizeUU.Z);
        Obj->SetNumberField(TEXT("materials"), SM->StaticMaterials.Num());
        MeshEntries.Add(MakeShared<FJsonValueObject>(Obj));
        UE_LOG(LogTemp, Display, TEXT("DGR_S2_PROP: %s size=(%.2f, %.2f, %.2f) uu mats=%d"),
            *Spec.Name, SizeUU.X, SizeUU.Y, SizeUU.Z, SM->StaticMaterials.Num());
    }

    // 2c. Import cleaned DGR HandUI Obi banners, coin icon & common DGR UI textures (zero white halos!)
    {
        const FString CleanUiDir = FPaths::Combine(RepoRoot, TEXT("assets_src/ui/dgr_ui_clean"));
        const FString HandUiDst = TEXT("/Game/DGR_Mod/UI/HandChoice");
        const FString CommonUiDst = TEXT("/Game/DGR_Mod/UI/Common");
        struct FTexSpec { FString Disk; FString Dst; FString Name; };
        const TArray<FTexSpec> HandTexSpecs = {
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Normal_1W_L.png")), HandUiDst,   TEXT("T_DGR_HandObi_Normal_1W_L") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Normal_1W_R.png")), HandUiDst,   TEXT("T_DGR_HandObi_Normal_1W_R") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Normal_2W_L.png")), HandUiDst,   TEXT("T_DGR_HandObi_Normal_2W_L") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Normal_2W_R.png")), HandUiDst,   TEXT("T_DGR_HandObi_Normal_2W_R") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Focus_1W_L.png")),  HandUiDst,   TEXT("T_DGR_HandObi_Focus_1W_L") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Focus_1W_R.png")),  HandUiDst,   TEXT("T_DGR_HandObi_Focus_1W_R") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Focus_2W_L.png")),  HandUiDst,   TEXT("T_DGR_HandObi_Focus_2W_L") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Focus_2W_R.png")),  HandUiDst,   TEXT("T_DGR_HandObi_Focus_2W_R") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_HandObi_Coin.png")),        HandUiDst,   TEXT("T_DGR_HandObi_Coin") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_UI_DialogueBox.png")),      CommonUiDst, TEXT("T_DGR_UI_DialogueBox") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_UI_MessageObi.png")),       CommonUiDst, TEXT("T_DGR_UI_MessageObi") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_UI_Btn_Normal.png")),       CommonUiDst, TEXT("T_DGR_UI_Btn_Normal") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_UI_Btn_Hovered.png")),      CommonUiDst, TEXT("T_DGR_UI_Btn_Hovered") },
            { FPaths::Combine(CleanUiDir, TEXT("T_DGR_UI_Btn_Pressed.png")),      CommonUiDst, TEXT("T_DGR_UI_Btn_Pressed") },
        };
        for (const FTexSpec& TS : HandTexSpecs) {
            if (!bFullImport && !OnlyAssets.Contains(TS.Name) && !OnlyAssets.Contains(TEXT("HandUI"))) continue;
            if (!ImportUITexturePNG(TS.Disk, TS.Dst, TS.Name)) {
                ErrorCount++;
            } else {
                UE_LOG(LogTemp, Display, TEXT("DGR_S2_HANDUI: %s -> %s"), *TS.Name, *TS.Dst);
            }
        }
    }

    // 3. Import SK_DGR_ShotGlass + its Drink/Fill liquid animations
    if (bFullImport) {
        const FString FbxFile = FPaths::Combine(FbxMeshDir, TEXT("SK_DGR_ShotGlass.fbx"));
        USkeletalMesh* SKShot = Cast<USkeletalMesh>(ImportFbxAsset(FbxFile, MeshPkg, TEXT("SK_DGR_ShotGlass"), FBXIT_SkeletalMesh));
        if (!SKShot || !SKShot->Skeleton) {
            ErrorCount++;
        } else {
            if (SKShot->Materials.Num() >= 2) {
                SKShot->Materials[0].MaterialInterface = MatShotGlass;
                SKShot->Materials[1].MaterialInterface = MatShotLiquid;
            }
            SKShot->PostEditChange();
            SKShot->GetSkeleton()->SetPreviewMesh(SKShot);
            SaveAssetPackage(SKShot);
            SaveAssetPackage(SKShot->GetSkeleton());

            const FBoxSphereBounds ShotBounds = SKShot->GetImportedBounds();
            const FVector SizeUU = ShotBounds.BoxExtent * 2.0f;
            const float BoxMinZ = ShotBounds.Origin.Z - ShotBounds.BoxExtent.Z;
            const float BoxMaxZ = ShotBounds.Origin.Z + ShotBounds.BoxExtent.Z;
            const FQuat RootQ = SKShot->RefSkeleton.GetRefBonePose().Num() > 0
                ? SKShot->RefSkeleton.GetRefBonePose()[0].GetRotation().GetNormalized()
                : FQuat::Identity;
            const bool bThumbOk = RenderObjectThumbnailToPng(SKShot, FPaths::Combine(UePrevDir, TEXT("SK_DGR_ShotGlass_ue4.png")));
            TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
            Obj->SetStringField(TEXT("name"), TEXT("SK_DGR_ShotGlass"));
            Obj->SetStringField(TEXT("skeleton"), SKShot->Skeleton->GetPathName());
            Obj->SetNumberField(TEXT("bones"), SKShot->RefSkeleton.GetNum());
            Obj->SetNumberField(TEXT("size_x_uu"), SizeUU.X);
            Obj->SetNumberField(TEXT("size_y_uu"), SizeUU.Y);
            Obj->SetNumberField(TEXT("size_z_uu"), SizeUU.Z);
            Obj->SetNumberField(TEXT("box_min_z_uu"), BoxMinZ);
            Obj->SetNumberField(TEXT("box_max_z_uu"), BoxMaxZ);
            Obj->SetNumberField(TEXT("root_quat_abs_w"), FMath::Abs(RootQ.W));
            Obj->SetNumberField(TEXT("materials"), SKShot->Materials.Num());
            Obj->SetBoolField(TEXT("ue4_preview_ok"), bThumbOk);
            SkelEntries.Add(MakeShared<FJsonValueObject>(Obj));

            // Import ANIM_DGR_ShotGlass_Drink and ANIM_DGR_ShotGlass_Fill
            const FString ShotAnimPkg = TEXT("/Game/DGR_Mod/Animations/ShotGlass");
            for (const FString& AnimName : { FString(TEXT("ANIM_DGR_ShotGlass_Drink")), FString(TEXT("ANIM_DGR_ShotGlass_Fill")) }) {
                UAnimSequence* Seq = Cast<UAnimSequence>(ImportFbxAsset(
                    FPaths::Combine(FbxMeshDir, AnimName + TEXT(".fbx")),
                    ShotAnimPkg, AnimName, FBXIT_Animation, SKShot->Skeleton));
                if (!Seq) {
                    ErrorCount++;
                    continue;
                }
                TSharedPtr<FJsonObject> AObj = MakeShared<FJsonObject>();
                AObj->SetStringField(TEXT("name"), AnimName);
                AObj->SetStringField(TEXT("skeleton"), SKShot->Skeleton->GetName());
                AObj->SetNumberField(TEXT("length_sec"), Seq->GetPlayLength());
                AObj->SetNumberField(TEXT("num_frames"), Seq->GetNumberOfFrames());
                AnimEntries.Add(MakeShared<FJsonValueObject>(AObj));
            }
        }
    }

    // 4. Import 1P & 3P Dwarf Reference Rigs into /Game/CharacterStructure/Rig/ (matching exact DRG vanilla paths)
    const FString RigPkg = TEXT("/Game/CharacterStructure/Rig");
    auto ImportRigAndGestures = [&](const FString& RigLabel, const FString& AnimSubDir, const FName& MontageSlot) {
        const FString FbxName = FString::Printf(TEXT("SK_%s_Dwarf_Rig"), *RigLabel);
        // AssetName = "1P_Dwarf_Rig" / "3P_Dwarf_Rig" so UE4 creates exact vanilla skeleton asset
        // "/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton" and "3P_Dwarf_Rig_Skeleton"
        const FString RigAssetName = FString::Printf(TEXT("%s_Dwarf_Rig"), *RigLabel);
        USkeletalMesh* SK = Cast<USkeletalMesh>(ImportFbxAsset(
            FPaths::Combine(FbxAnimDir, FbxName + TEXT(".fbx")),
            RigPkg, RigAssetName, FBXIT_SkeletalMesh));
        if (!SK || !SK->Skeleton) {
            ErrorCount++;
            return;
        }

        // Ensure Dwarf_HandR_AttachSocket & Dwarf_HandL_AttachSocket exist on the skeleton matching vanilla DRG
        if (SK->Skeleton->FindSocket(FName(TEXT("Dwarf_HandR_AttachSocket"))) == nullptr) {
            USkeletalMeshSocket* Sock = NewObject<USkeletalMeshSocket>(SK->Skeleton);
            Sock->SocketName = FName(TEXT("Dwarf_HandR_AttachSocket"));
            Sock->BoneName = FName(TEXT("Dwarf_HandR_Attach"));
            SK->Skeleton->Sockets.Add(Sock);
        }
        if (SK->Skeleton->FindSocket(FName(TEXT("Dwarf_HandL_AttachSocket"))) == nullptr) {
            USkeletalMeshSocket* SockL = NewObject<USkeletalMeshSocket>(SK->Skeleton);
            SockL->SocketName = FName(TEXT("Dwarf_HandL_AttachSocket"));
            SockL->BoneName = FName(TEXT("Dwarf_HandL_Attach"));
            SK->Skeleton->Sockets.Add(SockL);
        }
        SK->GetSkeleton()->RegisterSlotNode(MontageSlot);
        SK->GetSkeleton()->SetPreviewMesh(SK);
        SaveAssetPackage(SK->GetSkeleton());
        SaveAssetPackage(SK);

        const FString VanillaJson = FPaths::Combine(
            RepoRoot,
            FString::Printf(TEXT("drg_extracted/json/FSD/Content/CharacterStructure/Rig/%s_Dwarf_Rig_Skeleton.json"), *RigLabel));
        TSharedPtr<FJsonObject> ParityObj = VerifySkeletonRefPoseParity(SK->GetSkeleton(), VanillaJson, ErrorCount);
        ReportRoot->SetObjectField(FString::Printf(TEXT("bone_pose_parity_%s"), *RigLabel.ToLower()), ParityObj);

        const bool bRigThumb = RenderObjectThumbnailToPng(SK, FPaths::Combine(UePrevDir, FbxName + TEXT("_ue4.png")));
        TSharedPtr<FJsonObject> RObj = MakeShared<FJsonObject>();
        RObj->SetStringField(TEXT("name"), FbxName);
        RObj->SetStringField(TEXT("skeleton"), SK->Skeleton->GetPathName());
        RObj->SetNumberField(TEXT("bones"), SK->RefSkeleton.GetNum());
        RObj->SetStringField(TEXT("root_bone"), SK->RefSkeleton.GetNum() > 0 ? SK->RefSkeleton.GetBoneName(0).ToString() : TEXT("NONE"));
        RObj->SetObjectField(TEXT("bone_pose_parity"), ParityObj);
        RObj->SetBoolField(TEXT("ue4_preview_ok"), bRigThumb);
        SkelEntries.Add(MakeShared<FJsonValueObject>(RObj));

        const FString DestAnimPkg = TEXT("/Game/DGR_Mod/Animations") / AnimSubDir;
        struct FAnimV24Spec { const TCHAR* Id; bool bLoop; float BlendIn; float BlendOut; };
        TArray<FAnimV24Spec> AnimsV24 = {
            // Persistent choice poses use eased crossfades without returning to the base pose.
            { TEXT("ChoiceIdle_Both"),       true,  0.18f, 0.18f },
            { TEXT("ChoiceHover_L"),         true,  0.18f, 0.18f },
            { TEXT("ChoiceHover_R"),         true,  0.18f, 0.18f },
            { TEXT("ChoiceIdle_RightOnly"),  true,  0.18f, 0.18f },
            { TEXT("ChoiceHover_RightOnly"), true,  0.18f, 0.18f },
            // Holding shots (loop)
            { TEXT("HoldShot"),              true,  0.15f, 0.15f },
            { TEXT("HoldShot_L"),            true,  0.15f, 0.15f },
            { TEXT("HoldShot_Both"),         true,  0.15f, 0.15f },
            // One-shot choice transitions
            { TEXT("ChoiceEnter"),           false, 0.12f, 0.15f },
            { TEXT("ChoiceYes_R"),           false, 0.12f, 0.15f },
            { TEXT("ChoiceNo_L"),            false, 0.12f, 0.15f },
            { TEXT("ChoiceNo_Loop_L"),       false, 0.12f, 0.15f },
            { TEXT("ChoiceYes_RightOnly"),   false, 0.12f, 0.15f },
            // Base drink, double-fist, 10 tricks, soul prayer
            { TEXT("Cheer"),                 false, 0.15f, 0.20f },
            { TEXT("Drink"),                 false, 0.15f, 0.20f },
            { TEXT("Cheer_Both"),            false, 0.15f, 0.20f },
            { TEXT("Drink_Both"),            false, 0.15f, 0.20f },
            { TEXT("Trick_Check"),           false, 0.15f, 0.20f },
            { TEXT("Trick_TwoHand"),         false, 0.15f, 0.20f },
            { TEXT("Trick_CoolOff"),         false, 0.15f, 0.20f },
            { TEXT("Trick_DemonBlessing"),   false, 0.15f, 0.20f },
            { TEXT("Trick_MadnessBell"),     false, 0.15f, 0.20f },
            { TEXT("Trick_Breakthrough"),    false, 0.15f, 0.20f },
            { TEXT("Trick_Doping"),          false, 0.15f, 0.20f },
            { TEXT("Trick_HeavenHell"),      false, 0.15f, 0.20f },
            { TEXT("Trick_PukeyKiss"),       false, 0.15f, 0.20f },
            { TEXT("Trick_ResetShot"),       false, 0.15f, 0.20f },
            { TEXT("PraySoul"),              false, 0.15f, 0.20f },
        };
        if (RigLabel == TEXT("1P")) {
            AnimsV24.Add({ TEXT("LeftHand_Cards"), true, 0.18f, 0.18f });
        }

        for (const FAnimV24Spec& A : AnimsV24) {
            if (!bFullImport && !OnlyAssets.Contains(TEXT("AnimsV24")) && !OnlyAssets.Contains(A.Id)) {
                continue;
            }
            const FString FullAnim = FString::Printf(TEXT("%s_DGR_%s"), *RigLabel, A.Id);
            UAnimSequence* Seq = Cast<UAnimSequence>(ImportFbxAsset(
                FPaths::Combine(FbxAnimV24Dir, FullAnim + TEXT(".fbx")),
                DestAnimPkg, FullAnim, FBXIT_Animation, SK->Skeleton));
            if (!Seq) {
                ErrorCount++;
                continue;
            }
            UAnimMontage* Montage = CreateGestureMontage(
                Seq, DestAnimPkg, FullAnim + TEXT("_Montage"), MontageSlot, A.bLoop, A.BlendIn, A.BlendOut);
            if (!Montage) {
                ErrorCount++;
            }

            TSharedPtr<FJsonObject> AObj = MakeShared<FJsonObject>();
            AObj->SetStringField(TEXT("name"), FullAnim);
            AObj->SetStringField(TEXT("montage"), Montage ? Montage->GetName() : TEXT("NONE"));
            AObj->SetStringField(TEXT("slot"), MontageSlot.ToString());
            AObj->SetStringField(TEXT("skeleton"), SK->Skeleton->GetName());
            AObj->SetBoolField(TEXT("loop"), A.bLoop);
            AObj->SetNumberField(TEXT("length_sec"), Seq->GetPlayLength());
            AObj->SetNumberField(TEXT("num_frames"), Seq->GetNumberOfFrames());
            AnimEntries.Add(MakeShared<FJsonValueObject>(AObj));
        }
    };

    if (bFullImport || OnlyAssets.Contains(TEXT("AnimsV24"))) {
        ImportRigAndGestures(TEXT("1P"), TEXT("FP"), FName(TEXT("DefaultSlot")));
        ImportRigAndGestures(TEXT("3P"), TEXT("TP"), FName(TEXT("UpperBody_WithAim")));
    } else if (OnlyAssets.Contains(TEXT("SoulAbsorb"))) {
        // Import Codex 48-fps 1P/3P soul absorb animation (4.125s, frames 0-198) into 1P_DGR_PraySoul & 3P_DGR_PraySoul
        const FString SoulAbsDir = FPaths::Combine(RepoRoot, TEXT("assets_src/animations/soul_absorb"));
        auto ImportOneSoulAbsorb = [&](const TCHAR* RigLabel, const TCHAR* SubDir, const TCHAR* SkelPath, FName SlotName) {
            USkeleton* Skel = LoadObject<USkeleton>(nullptr, SkelPath);
            if (!Skel) {
                UE_LOG(LogTemp, Error, TEXT("DGR_S2: Failed to load skeleton %s for SoulAbsorb"), SkelPath);
                ErrorCount++;
                return;
            }
            const FString DestPkg = FString::Printf(TEXT("/Game/DGR_Mod/Animations/%s"), SubDir);
            const FString FbxFile = FPaths::Combine(SoulAbsDir, FString::Printf(TEXT("%s_DGR_SoulAbsorb.fbx"), RigLabel));
            const FString AnimName = FString::Printf(TEXT("%s_DGR_PraySoul"), RigLabel);
            UAnimSequence* Seq = Cast<UAnimSequence>(ImportFbxAsset(FbxFile, DestPkg, AnimName, FBXIT_Animation, Skel, 48));
            if (!Seq) {
                ErrorCount++;
                return;
            }
            UAnimMontage* Montage = CreateGestureMontage(Seq, DestPkg, AnimName + TEXT("_Montage"), SlotName, false, 0.15f, 0.20f);
            if (!Montage) ErrorCount++;
            UE_LOG(LogTemp, Display, TEXT("DGR_S2: Imported %s (len=%.3fs frames=%d)"), *AnimName, Seq->GetPlayLength(), Seq->GetNumberOfFrames());
        };
        ImportOneSoulAbsorb(TEXT("1P"), TEXT("FP"), TEXT("/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton.1P_Dwarf_Rig_Skeleton"), FName(TEXT("DefaultSlot")));
        ImportOneSoulAbsorb(TEXT("3P"), TEXT("TP"), TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"), FName(TEXT("UpperBody_WithAim")));
    } else if (OnlyAssets.Contains(TEXT("LeftHand_Cards"))) {
        // Fast incremental import of 1P_DGR_LeftHand_Cards onto existing 1P_Dwarf_Rig_Skeleton
        if (USkeleton* Skel1P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton.1P_Dwarf_Rig_Skeleton"))) {
            const FString DestAnimPkg = TEXT("/Game/DGR_Mod/Animations/FP");
            const FString FullAnim = TEXT("1P_DGR_LeftHand_Cards");
            UAnimSequence* Seq = Cast<UAnimSequence>(ImportFbxAsset(
                FPaths::Combine(FbxAnimV24Dir, FullAnim + TEXT(".fbx")),
                DestAnimPkg, FullAnim, FBXIT_Animation, Skel1P));
            if (!Seq) {
                ErrorCount++;
            } else {
                UAnimMontage* Montage = CreateGestureMontage(
                    Seq, DestAnimPkg, FullAnim + TEXT("_Montage"), FName(TEXT("DefaultSlot")), true, 0.18f, 0.18f);
                if (!Montage) ErrorCount++;
            }
        } else {
            UE_LOG(LogTemp, Error, TEXT("DGR_S2: Failed to load 1P_Dwarf_Rig_Skeleton for LeftHand_Cards incremental import"));
            ErrorCount++;
        }
    }

    ReportRoot->SetNumberField(TEXT("error_count"), ErrorCount);
    ReportRoot->SetBoolField(TEXT("shotglass_glass_skeletal_usage"), MatShotGlass ? MatShotGlass->bUsedWithSkeletalMesh : false);
    ReportRoot->SetBoolField(TEXT("shotglass_liquid_skeletal_usage"), MatShotLiquid ? MatShotLiquid->bUsedWithSkeletalMesh : false);
    ReportRoot->SetArrayField(TEXT("static_meshes"), MeshEntries);
    ReportRoot->SetArrayField(TEXT("skeletal_meshes"), SkelEntries);
    ReportRoot->SetArrayField(TEXT("animations"), AnimEntries);

    FString OutJson;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
    FJsonSerializer::Serialize(ReportRoot.ToSharedRef(), Writer);
    const FString ReportPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Logs/dgr_session2_import_report.json"));
    FFileHelper::SaveStringToFile(OutJson, *ReportPath);

    UE_LOG(LogTemp, Display, TEXT("DGR_SESSION2_IMPORT_DONE: errors=%d static=%d skeletal=%d anims=%d report=%s"),
        ErrorCount, MeshEntries.Num(), SkelEntries.Num(), AnimEntries.Num(), *ReportPath);

    return ErrorCount == 0 ? 0 : 1;
}
