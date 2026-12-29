#include "DGRImportV12AssetsCommandlet.h"

#include "k2/infra/DGRMaterialBuilder.h"
#include "EHeadVanityType.h"
#include "HeadVanityItem.h"
#include "VanityReward.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetImportTask.h"
#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Factories/TextureFactory.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRImportV12, Log, All);

namespace {

bool SavePkgV12(UObject* Asset) {
    if (!Asset) return false;
    UPackage* Pkg = Asset->GetOutermost();
    if (!Pkg) return false;
    Pkg->MarkPackageDirty();
    const FString FilePath = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);
    return UPackage::SavePackage(Pkg, Asset, RF_Public | RF_Standalone, *FilePath,
                                 GError, nullptr, false, true, SAVE_NoError);
}

UMaterialInterface* BuildSolidPbrMat(const FString& Folder, const FString& Name,
                                     const FLinearColor& Color, float Metallic, float Roughness) {
    FString Err;
    DGRK2::Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(Folder, Name, Err, false)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("BuildSolidPbrMat %s failed: %s"), *Name, *Err);
        return nullptr;
    }
    MB.Mat->BlendMode = BLEND_Opaque;
    MB.Mat->SetShadingModel(MSM_DefaultLit);
    MB.Mat->TwoSided = true;
    MB.Mat->BaseColor.Expression = MB.VectorParam(TEXT("BaseColor"), Color);
    MB.Mat->Metallic.Expression  = MB.Const(Metallic);
    MB.Mat->Roughness.Expression = MB.Const(Roughness);
    UMaterialInterface* Mat = MB.FinalizeAndSave(Err);
    if (!Mat) {
        UE_LOG(LogDGRImportV12, Error, TEXT("FinalizeAndSave %s failed: %s"), *Name, *Err);
    }
    return Mat;
}

USkeletalMesh* ImportSkeletalFbxV12(const FString& FbxPath, const FString& DestPath, const FString& AssetName) {
    if (!FPaths::FileExists(FbxPath)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing SkeletalMesh FBX: %s"), *FbxPath);
        return nullptr;
    }
    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_SkeletalMesh;
    UI->bImportMesh = true;
    UI->bImportAsSkeletal = true;
    UI->bImportAnimations = false;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->bCreatePhysicsAsset = false;
    UI->Skeleton = nullptr;
    UI->SkeletalMeshImportData->bImportMorphTargets = false;
    UI->SkeletalMeshImportData->bUpdateSkeletonReferencePose = false;
    UI->SkeletalMeshImportData->bUseT0AsRefPose = true;
    UI->SkeletalMeshImportData->bConvertScene = true;
    UI->SkeletalMeshImportData->bForceFrontXAxis = false;

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    Tools.ImportAssetTasks({ Task });

    USkeletalMesh* SM = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        if (USkeletalMesh* CastSM = LoadObject<USkeletalMesh>(nullptr, *ObjPath)) { SM = CastSM; break; }
    }
    if (!SM) {
        SM = LoadObject<USkeletalMesh>(nullptr, *(DestPath / AssetName + TEXT(".") + AssetName));
    }
    Task->RemoveFromRoot();
    UI->RemoveFromRoot();
    return SM;
}

UAnimSequence* ImportAnimFbxV12(const FString& FbxPath, const FString& DestPath,
                                const FString& AssetName, USkeleton* TargetSkel, int32 SampleRate) {
    if (!FPaths::FileExists(FbxPath) || !TargetSkel) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing Anim FBX or Skeleton: %s"), *FbxPath);
        return nullptr;
    }
    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_Animation;
    UI->bImportMesh = false;
    UI->bImportAsSkeletal = false;
    UI->bImportAnimations = true;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->Skeleton = TargetSkel;
    UI->AnimSequenceImportData->bImportMeshesInBoneHierarchy = false;
    UI->AnimSequenceImportData->bConvertScene = true;
    UI->AnimSequenceImportData->bConvertSceneUnit = true;
    UI->AnimSequenceImportData->bImportBoneTracks = true;
    UI->AnimSequenceImportData->bForceFrontXAxis = false;
    UI->AnimSequenceImportData->bRemoveRedundantKeys = false;
    UI->AnimSequenceImportData->AnimationLength = FBXALIT_ExportedTime;
    UI->AnimSequenceImportData->CustomSampleRate = SampleRate;
    UI->AnimSequenceImportData->bUseDefaultSampleRate = false;

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = DestPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    Tools.ImportAssetTasks({ Task });

    UAnimSequence* Seq = nullptr;
    for (const FString& ObjPath : Task->ImportedObjectPaths) {
        if (UAnimSequence* CastSeq = LoadObject<UAnimSequence>(nullptr, *ObjPath)) { Seq = CastSeq; break; }
    }
    if (!Seq) {
        Seq = LoadObject<UAnimSequence>(nullptr, *(DestPath / AssetName + TEXT(".") + AssetName));
    }
    Task->RemoveFromRoot();
    UI->RemoveFromRoot();
    if (Seq) {
        Seq->PostEditChange();
        SavePkgV12(Seq);
    }
    return Seq;
}

UAnimMontage* CreateClassTrickMontage(UAnimSequence* Seq, const FString& DestPath,
                                      const FString& MontageName, const FName& SlotName) {
    if (!Seq || !Seq->GetSkeleton()) return nullptr;
    USkeleton* Skel = Seq->GetSkeleton();
    Skel->RegisterSlotNode(SlotName);
    if (SlotName == FName(TEXT("UpperBody_WithAim"))) {
        Skel->SetSlotGroupName(SlotName, FName(TEXT("UpperBodyGroup")));
    }
    SavePkgV12(Skel);

    const FString FullPkg = DestPath / MontageName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();

    UAnimMontage* Montage = NewObject<UAnimMontage>(Pkg, FName(*MontageName), RF_Public | RF_Standalone);
    Montage->SetSkeleton(Skel);

    FSlotAnimationTrack& Track = Montage->SlotAnimTracks[0];
    Track.SlotName = SlotName;

    FAnimSegment Seg;
    Seg.AnimReference = Seq;
    Seg.AnimStartTime = 0.0f;
    Seg.AnimEndTime = Seq->GetPlayLength();
    Seg.AnimPlayRate = 1.0f;
    Seg.LoopingCount = 1;
    Seg.StartPos = 0.0f;
    Track.AnimTrack.AnimSegments.Add(Seg);

    Montage->SequenceLength = FMath::Max(0.1f, Seq->GetPlayLength());
    Montage->BlendIn.SetBlendTime(0.12f);
    Montage->BlendOut.SetBlendTime(0.16f);
    Montage->bEnableAutoBlendOut = true;

    FCompositeSection Sec;
    Sec.SectionName = FName(TEXT("Default"));
    Sec.NextSectionName = NAME_None;
    Sec.LinkMontage(Montage, 0.0f);
    Montage->CompositeSections.Add(Sec);

    Montage->PostEditChange();
    FAssetRegistryModule::AssetCreated(Montage);
    SavePkgV12(Montage);
    UE_LOG(LogDGRImportV12, Display, TEXT("Montage %s: slot='%s' len=%.2fs saved"),
           *MontageName, *SlotName.ToString(), Montage->SequenceLength);
    return Montage;
}

template <typename T>
bool SetReflectedProp(UObject* Obj, const TCHAR* PropName, const T& Val) {
    if (!Obj) return false;
    FProperty* Prop = Obj->GetClass()->FindPropertyByName(FName(PropName));
    if (!Prop) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Property '%s' not found on %s"), PropName, *Obj->GetClass()->GetName());
        return false;
    }
    void* Addr = Prop->ContainerPtrToValuePtr<void>(Obj);
    *static_cast<T*>(Addr) = Val;
    return true;
}

int32 ImportBorisMaskPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    const FString FbxPath = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/yeltsin_mask_asymmetric_hair/Yeltsin_Mask_Poly.fbx"));
    const FString MatFolder = TEXT("/Game/DGR_Mod/Art/Materials");
    const FString VanityArtFolder = TEXT("/Game/DGR_Mod/Art/Vanity");
    const FString VanityDataFolder = TEXT("/Game/DGR_Mod/Data/Vanity");

    UMaterialInterface* MatFace = BuildSolidPbrMat(MatFolder, TEXT("M_DGR_Boris_Face"), FLinearColor(0.74f, 0.50f, 0.39f), 0.0f, 0.64f);
    UMaterialInterface* MatHair = BuildSolidPbrMat(MatFolder, TEXT("M_DGR_Boris_Hair"), FLinearColor(0.76f, 0.77f, 0.79f), 0.0f, 0.74f);
    if (!MatFace || !MatHair) return 1;

    USkeletalMesh* BorisMesh = ImportSkeletalFbxV12(FbxPath, VanityArtFolder, TEXT("SK_DGR_Headwear_Boris"));
    if (!BorisMesh) return 1;

    for (int32 i = 0; i < BorisMesh->Materials.Num(); ++i) {
        const FString SlotStr = BorisMesh->Materials[i].ImportedMaterialSlotName.ToString().ToLower();
        BorisMesh->Materials[i].MaterialInterface = (SlotStr.Contains(TEXT("hair")) || i == 1) ? MatHair : MatFace;
    }
    BorisMesh->PostEditChange();
    if (BorisMesh->Skeleton) SavePkgV12(BorisMesh->Skeleton);
    if (!SavePkgV12(BorisMesh)) ++Errors;

    // Create UHeadVanityItem mirroring VAN_Headwear_Halloween2022_MissionControl
    const FString ItemPkgPath = VanityDataFolder / TEXT("VAN_DGR_Headwear_Boris");
    UPackage* Pkg = CreatePackage(*ItemPkgPath);
    if (!Pkg) return Errors + 1;
    Pkg->FullyLoad();

    UHeadVanityItem* BorisItem = NewObject<UHeadVanityItem>(Pkg, FName(TEXT("VAN_DGR_Headwear_Boris")), RF_Public | RF_Standalone);
    const FGuid FixedBorisGuid(0xD68B0815, 0x19910710, 0xB0815001, 0x00001200);
    const TSoftObjectPtr<USkeletalMesh> SoftMesh(FSoftObjectPath(TEXT("/Game/DGR_Mod/Art/Vanity/SK_DGR_Headwear_Boris.SK_DGR_Headwear_Boris")));

    // Exact Variant B description (RU) & Name (UTF8_TO_TCHAR(u8...) guarantees clean UTF-16 on Windows MSVC)
    const FText ItemName = FText::FromString(FString(UTF8_TO_TCHAR(u8"Борис")));
    const FText ItemDesc = FText::FromString(FString(UTF8_TO_TCHAR(
        u8"Отдел разработок понятия не имеет, откуда в каталоге взялась эта маска президентского калибра, "
        u8"но печень её прототипа заставила медотсек переписать все нормы по алкоголю. "
        u8"Предупреждение: наводит ужас на барменов и вызывает внезапные порывы дирижировать музыкальным автоматом.")));

    if (!SetReflectedProp<FGuid>(BorisItem, TEXT("SavegameID"), FixedBorisGuid)) ++Errors;
    if (!SetReflectedProp<FText>(BorisItem, TEXT("ItemName"), ItemName)) ++Errors;
    if (!SetReflectedProp<FText>(BorisItem, TEXT("ItemDescription"), ItemDesc)) ++Errors;
    if (!SetReflectedProp<TSoftObjectPtr<USkeletalMesh>>(BorisItem, TEXT("Mesh"), SoftMesh)) ++Errors;
    if (!SetReflectedProp<EHeadVanityType>(BorisItem, TEXT("HeadVanityType"), EHeadVanityType::HeadGearOnly)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideEyebrows"), true)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideSideburns"), true)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideMoustache"), true)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideBeard"), true)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideAll"), true)) ++Errors;
    if (!SetReflectedProp<bool>(BorisItem, TEXT("HideHead"), true)) ++Errors;

    BorisItem->PostEditChange();
    FAssetRegistryModule::AssetCreated(BorisItem);
    if (!SavePkgV12(BorisItem)) ++Errors;

    // Also create UVanityReward asset so DRG's standard UI_ClaimableRewards_View displays Boris headwear card
    const FString RewPkgPath = VanityDataFolder / TEXT("REW_DGR_Headwear_Boris");
    if (UPackage* RewPkg = CreatePackage(*RewPkgPath)) {
        RewPkg->FullyLoad();
        UVanityReward* BorisReward = NewObject<UVanityReward>(RewPkg, FName(TEXT("REW_DGR_Headwear_Boris")), RF_Public | RF_Standalone);
        BorisReward->VanityItem = BorisItem;
        BorisReward->OptionalCharacterID = nullptr;
        BorisReward->UseContextAsTargetCharacter = false;
        BorisReward->PostEditChange();
        FAssetRegistryModule::AssetCreated(BorisReward);
        if (!SavePkgV12(BorisReward)) ++Errors;
    } else { ++Errors; }

    UE_LOG(LogDGRImportV12, Display, TEXT("VAN_DGR_Headwear_Boris + REW_DGR_Headwear_Boris saved (GUID=%s, mats=%d, bones=%d)"),
           *FixedBorisGuid.ToString(), BorisMesh->Materials.Num(), BorisMesh->RefSkeleton.GetNum());
    return Errors;
}

int32 ImportClassTricksPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    USkeleton* Skel1P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton.1P_Dwarf_Rig_Skeleton"));
    USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
    if (!Skel1P || !Skel3P) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing 1P or 3P dwarf rig skeleton"));
        return 1;
    }

    struct FClassEntry { const TCHAR* Dir; const TCHAR* FbxBase; const TCHAR* AssetBase; };
    static const FClassEntry Classes[] = {
        { TEXT("driller"),  TEXT("Driller"),    TEXT("Driller")    },
        { TEXT("engineer"), TEXT("Engineer_C"), TEXT("Engineer")   },
        { TEXT("engineer"), TEXT("Engineer_L"), TEXT("Engineer_L") },
        { TEXT("engineer"), TEXT("Engineer_C"), TEXT("Engineer_C") },
        { TEXT("engineer"), TEXT("Engineer_R"), TEXT("Engineer_R") },
        { TEXT("gunner"),   TEXT("Gunner"),     TEXT("Gunner")     },
        { TEXT("scout"),    TEXT("Scout"),      TEXT("Scout")      },
    };

    const FString BaseDir = FPaths::Combine(RepoRoot, TEXT("assets_src/animations/class_tricks"));
    for (const FClassEntry& C : Classes) {
        const FString Fbx1P = FPaths::Combine(BaseDir, C.Dir, FString::Printf(TEXT("1P_DGR_%s.fbx"), C.FbxBase));
        const FString Fbx3P = FPaths::Combine(BaseDir, C.Dir, FString::Printf(TEXT("3P_DGR_%s.fbx"), C.FbxBase));
        const FString Name1P = FString::Printf(TEXT("1P_DGR_Class_%s"), C.AssetBase);
        const FString Name3P = FString::Printf(TEXT("3P_DGR_Class_%s"), C.AssetBase);

        if (UAnimSequence* S1 = ImportAnimFbxV12(Fbx1P, TEXT("/Game/DGR_Mod/Animations/FP"), Name1P, Skel1P, 30)) {
            if (!CreateClassTrickMontage(S1, TEXT("/Game/DGR_Mod/Animations/FP"), Name1P + TEXT("_Montage"), FName(TEXT("DefaultSlot")))) ++Errors;
        } else { ++Errors; }

        if (UAnimSequence* S3 = ImportAnimFbxV12(Fbx3P, TEXT("/Game/DGR_Mod/Animations/TP"), Name3P, Skel3P, 30)) {
            if (!CreateClassTrickMontage(S3, TEXT("/Game/DGR_Mod/Animations/TP"), Name3P + TEXT("_Montage"), FName(TEXT("UpperBody_WithAim")))) ++Errors;
        } else { ++Errors; }
    }
    return Errors;
}

int32 ImportPukeyKiss3PPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
    if (!Skel3P) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing 3P dwarf rig skeleton for PukeyKiss3P"));
        return 1;
    }
    const FString KissDir = FPaths::Combine(RepoRoot, TEXT("assets_src/animations/chainbreak_kiss"));
    const FString FbxPath = FPaths::Combine(KissDir, TEXT("3P_DGR_ChainBreak_CountertopKiss.fbx"));
    UAnimSequence* Seq = ImportAnimFbxV12(FbxPath, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_ChainBreak_CountertopKiss"), Skel3P, 30);
    if (!Seq) return 1;
    Seq->bEnableRootMotion = false;
    Seq->bForceRootLock = false;
    Seq->PostEditChange();
    SavePkgV12(Seq);
    // Slot "DefaultSlot" sits downstream of BlendListByBool_1 & LayeredBoneBlend directly before Root in ABP_TP_Dwarf (unlike FullBody which is gated by FullBodyAnimActive=false!)
    if (!CreateClassTrickMontage(Seq, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_ChainBreak_CountertopKiss_Montage"), FName(TEXT("DefaultSlot")))) {
        ++Errors;
    }

    // 2. Codex SK_DGR_FlowerChains_Break.fbx -> AnimSequence onto existing SK_DGR_FlowerChains_Skeleton (0 mesh duplication!)
    const FString BreakFbx = FPaths::Combine(KissDir, TEXT("SK_DGR_FlowerChains_Break.fbx"));
    USkeleton* ChainsSkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SK_DGR_FlowerChains_Skeleton.SK_DGR_FlowerChains_Skeleton"));
    if (ChainsSkel) {
        if (!ImportAnimFbxV12(BreakFbx, TEXT("/Game/DGR_Mod/Animations/Props"), TEXT("A_DGR_FlowerChains_Break"), ChainsSkel, 30)) {
            ++Errors;
        }
    } else {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing SK_DGR_FlowerChains_Skeleton for A_DGR_FlowerChains_Break"));
        ++Errors;
    }

    // 3. Super-Saiyan electric arcs mesh SM_DGR_PowerLightning + emissive additive materials (lightning & purple kiss stream)
    auto BuildEmissiveAdditiveMat = [](const FString& Name, const FLinearColor& Col, float Mult) -> UMaterialInterface* {
        FString Err;
        DGRK2::Infra::FMaterialGraphBuilder MB;
        if (!MB.Begin(TEXT("/Game/DGR_Mod/Art/Materials"), Name, Err, true)) {
            UE_LOG(LogDGRImportV12, Error, TEXT("BuildEmissiveAdditiveMat %s failed: %s"), *Name, *Err);
            return nullptr;
        }
        MB.SetUnlit(BLEND_Additive, true);
        MB.Mat->EmissiveColor.Expression = MB.Mul(MB.VectorParam(TEXT("GlowColor"), Col), MB.Const(Mult));
        MB.Mat->Opacity.Expression       = MB.Const(1.0f);
        return MB.FinalizeAndSave(Err);
    };
    UMaterialInterface* MatLightning = BuildEmissiveAdditiveMat(TEXT("M_DGR_PowerLightning"),   FLinearColor(0.35f, 0.78f, 1.0f, 1.0f), 14.0f);
    UMaterialInterface* MatStream    = BuildEmissiveAdditiveMat(TEXT("M_DGR_PukeyKiss_Stream"), FLinearColor(0.58f, 0.08f, 0.85f, 1.0f), 4.5f);
    if (!MatLightning || !MatStream) ++Errors;

    const FString LightFbx = FPaths::Combine(KissDir, TEXT("SM_DGR_PowerLightning.fbx"));
    if (FPaths::FileExists(LightFbx)) {
        UFbxImportUI* UI = NewObject<UFbxImportUI>();
        UI->AddToRoot();
        UI->bAutomatedImportShouldDetectType = false;
        UI->MeshTypeToImport = FBXIT_StaticMesh;
        UI->bImportMesh = true;
        UI->bImportAsSkeletal = false;
        UI->bImportAnimations = false;
        UI->bImportMaterials = false;
        UI->bImportTextures = false;
        UI->StaticMeshImportData->bCombineMeshes = true;
        UI->StaticMeshImportData->bConvertScene = true;
        UI->StaticMeshImportData->bAutoGenerateCollision = false;

        UAssetImportTask* Task = NewObject<UAssetImportTask>();
        Task->AddToRoot();
        Task->Filename = LightFbx;
        Task->DestinationPath = TEXT("/Game/DGR_Mod/Art/Meshes");
        Task->DestinationName = TEXT("SM_DGR_PowerLightning");
        Task->bReplaceExisting = true;
        Task->bAutomated = true;
        Task->bSave = false;
        Task->Options = UI;
        FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().ImportAssetTasks({ Task });
        if (UStaticMesh* LSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_PowerLightning.SM_DGR_PowerLightning"))) {
            for (int32 i = 0; i < LSM->StaticMaterials.Num(); ++i) {
                if (MatLightning) LSM->StaticMaterials[i].MaterialInterface = MatLightning;
            }
            LSM->PostEditChange();
            if (!SavePkgV12(LSM)) ++Errors;
        } else {
            ++Errors;
        }
        Task->RemoveFromRoot();
        UI->RemoveFromRoot();
    } else {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing SM_DGR_PowerLightning.fbx: %s"), *LightFbx);
        ++Errors;
    }
    return Errors;
}

UTexture2D* ImportTextureV12(const FString& PngPath, const FString& DestPath, const FString& AssetName) {
    if (!FPaths::FileExists(PngPath)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing Texture PNG: %s"), *PngPath);
        return nullptr;
    }
    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = PngPath;
    Task->DestinationPath = DestPath;
    Task->DestinationName = AssetName;
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    UTextureFactory* Fac = NewObject<UTextureFactory>();
    Fac->AddToRoot();
    Fac->SuppressImportOverwriteDialog();
    Task->Factory = Fac;

    IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    Tools.ImportAssetTasks({ Task });

    UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *(DestPath / AssetName + TEXT(".") + AssetName));
    if (Tex) {
        Tex->SRGB = true;
        Tex->CompressionSettings = TC_Default;
        Tex->PostEditChange();
        SavePkgV12(Tex);
    }
    Fac->RemoveFromRoot();
    Task->RemoveFromRoot();
    return Tex;
}

UMaterialInterface* BuildTexturedPbrMat(const FString& Folder, const FString& Name,
                                        UTexture2D* BaseTex, float Metallic, float Roughness) {
    FString Err;
    DGRK2::Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(Folder, Name, Err, false)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("BuildTexturedPbrMat %s failed: %s"), *Name, *Err);
        return nullptr;
    }
    MB.Mat->BlendMode = BLEND_Opaque;
    MB.Mat->SetShadingModel(MSM_DefaultLit);
    MB.Mat->TwoSided = false;
    MB.Mat->BaseColor.Expression = MB.TextureParam(TEXT("BaseColorTex"), BaseTex, nullptr);
    MB.Mat->Metallic.Expression  = MB.Const(Metallic);
    MB.Mat->Roughness.Expression = MB.Const(Roughness);
    UMaterialInterface* Mat = MB.FinalizeAndSave(Err);
    if (!Mat) {
        UE_LOG(LogDGRImportV12, Error, TEXT("FinalizeAndSave %s failed: %s"), *Name, *Err);
    }
    return Mat;
}

int32 ImportCoinPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    const FString CoinDir = FPaths::Combine(RepoRoot, TEXT("assets_src/fbx/original_coin"));
    const FString FbxPath = FPaths::Combine(CoinDir, TEXT("SM_DGR_Coin.fbx"));
    if (!FPaths::FileExists(FbxPath)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Missing Coin FBX: %s"), *FbxPath);
        return 1;
    }

    UTexture2D* TexHeaven = ImportTextureV12(FPaths::Combine(CoinDir, TEXT("T_COINFLIP_I_TYPEA.png")),
                                             TEXT("/Game/DGR_Mod/Art/Textures"), TEXT("T_DGR_Coin_Heaven"));
    UTexture2D* TexHell   = ImportTextureV12(FPaths::Combine(CoinDir, TEXT("T_COINFLIP_I_TYPEB.png")),
                                             TEXT("/Game/DGR_Mod/Art/Textures"), TEXT("T_DGR_Coin_Hell"));
    if (!TexHeaven || !TexHell) ++Errors;

    UMaterialInterface* MatHeaven = BuildTexturedPbrMat(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_Coin_Heaven"), TexHeaven, 0.18f, 0.43f);
    UMaterialInterface* MatHell   = BuildTexturedPbrMat(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_Coin_Hell"),   TexHell,   0.18f, 0.43f);
    UMaterialInterface* MatRim    = BuildSolidPbrMat(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_Coin_Rim"),
                                                     FLinearColor(0.74f, 0.76f, 0.80f, 1.0f), 0.85f, 0.30f);
    if (!MatHeaven || !MatHell || !MatRim) ++Errors;

    UFbxImportUI* UI = NewObject<UFbxImportUI>();
    UI->AddToRoot();
    UI->bAutomatedImportShouldDetectType = false;
    UI->MeshTypeToImport = FBXIT_StaticMesh;
    UI->bImportMesh = true;
    UI->bImportAsSkeletal = false;
    UI->bImportAnimations = false;
    UI->bImportMaterials = false;
    UI->bImportTextures = false;
    UI->StaticMeshImportData->bCombineMeshes = true;
    UI->StaticMeshImportData->bConvertScene = true;
    UI->StaticMeshImportData->bAutoGenerateCollision = false;
    UI->StaticMeshImportData->ImportRotation = FRotator(0.0f, 90.0f, 0.0f);

    UAssetImportTask* Task = NewObject<UAssetImportTask>();
    Task->AddToRoot();
    Task->Filename = FbxPath;
    Task->DestinationPath = TEXT("/Game/DGR_Mod/Art/Meshes");
    Task->DestinationName = TEXT("SM_DGR_Coin");
    Task->bReplaceExisting = true;
    Task->bAutomated = true;
    Task->bSave = false;
    Task->Options = UI;

    IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    Tools.ImportAssetTasks({ Task });

    UStaticMesh* CoinMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"));
    if (CoinMesh) {
        for (int32 i = 0; i < CoinMesh->StaticMaterials.Num(); ++i) {
            const FString Slot = CoinMesh->StaticMaterials[i].MaterialSlotName.ToString();
            if (Slot.Contains(TEXT("Heaven"), ESearchCase::IgnoreCase) && MatHeaven) {
                CoinMesh->StaticMaterials[i].MaterialInterface = MatHeaven;
            } else if (Slot.Contains(TEXT("Hell"), ESearchCase::IgnoreCase) && MatHell) {
                CoinMesh->StaticMaterials[i].MaterialInterface = MatHell;
            } else if (MatRim) {
                CoinMesh->StaticMaterials[i].MaterialInterface = MatRim;
            }
        }
        CoinMesh->PostEditChange();
        if (!SavePkgV12(CoinMesh)) ++Errors;
        UE_LOG(LogDGRImportV12, Display, TEXT("SM_DGR_Coin imported (%d material slots)"), CoinMesh->StaticMaterials.Num());
    } else {
        UE_LOG(LogDGRImportV12, Error, TEXT("Failed to load imported SM_DGR_Coin"));
        ++Errors;
    }
    Task->RemoveFromRoot();
    UI->RemoveFromRoot();
    return Errors;
}

int32 ImportPukeyKissHDPhase(const FString& RepoRoot) {
    int32 Errors = 0;
    const FString UiSrc = FPaths::Combine(RepoRoot, TEXT("assets_src/ui/v11"));
    const FString UiDst = TEXT("/Game/DGR_Mod/UI/Common");
    for (int32 Page = 0; Page < 8; ++Page) {
        const FString Name = FString::Printf(TEXT("T_DGR_PukeyKiss_HD_%d"), Page);
        const FString DiskPath = FPaths::Combine(UiSrc, Name + TEXT(".png"));
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
            UE_LOG(LogDGRImportV12, Error, TEXT("Missing PukeyKiss HD PNG: %s"), *DiskPath);
            ++Errors;
            continue;
        }
        UPackage* Pkg = CreatePackage(*(UiDst / Name));
        if (!Pkg) { ++Errors; continue; }
        Pkg->FullyLoad();
        UTextureFactory* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        Factory->SuppressImportOverwriteDialog();
        Factory->NoCompression = false;
        Factory->MipGenSettings = TMGS_NoMipmaps;
        Factory->LODGroup = TEXTUREGROUP_UI;
        const uint8* Ptr = Bytes.GetData();
        UTexture2D* Tex = Cast<UTexture2D>(Factory->FactoryCreateBinary(
            UTexture2D::StaticClass(), Pkg, FName(*Name), RF_Public | RF_Standalone,
            nullptr, TEXT("png"), Ptr, Ptr + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Tex) {
            UE_LOG(LogDGRImportV12, Error, TEXT("Failed to import %s"), *Name);
            ++Errors;
            continue;
        }
        Tex->MipGenSettings = TMGS_NoMipmaps;
        Tex->LODGroup = TEXTUREGROUP_UI;
        Tex->NeverStream = true;
        Tex->SRGB = true;
        Tex->PostEditChange();
        if (!SavePkgV12(Tex)) ++Errors;
        UE_LOG(LogDGRImportV12, Display, TEXT("Imported %s (%dx%d)"), *Name, Tex->GetSizeX(), Tex->GetSizeY());
    }
    return Errors;
}

int32 Sync3PSkeletonPhase(const FString& RepoRoot) {
    USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
    if (!Skel3P) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: missing /Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton"));
        return 1;
    }
    const FString JsonPath = FPaths::Combine(RepoRoot, TEXT("drg_extracted/json/FSD/Content/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.json"));
    FString JsonStr;
    if (!FFileHelper::LoadFileToString(JsonStr, *JsonPath)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: failed to read %s"), *JsonPath);
        return 1;
    }
    TArray<TSharedPtr<FJsonValue>> RootArr;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
    if (!FJsonSerializer::Deserialize(Reader, RootArr)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: JSON parse failed for %s"), *JsonPath);
        return 1;
    }
    TSharedPtr<FJsonObject> SkelObj;
    for (const TSharedPtr<FJsonValue>& V : RootArr) {
        TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
        if (O.IsValid() && O->GetStringField(TEXT("Type")) == TEXT("Skeleton")) {
            SkelObj = O;
            break;
        }
    }
    if (!SkelObj.IsValid()) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: Skeleton object not found in JSON"));
        return 1;
    }
    const TSharedPtr<FJsonObject>* RefObj = nullptr;
    if (!SkelObj->TryGetObjectField(TEXT("ReferenceSkeleton"), RefObj) || !RefObj || !RefObj->IsValid()) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: ReferenceSkeleton missing in JSON"));
        return 1;
    }
    const TArray<TSharedPtr<FJsonValue>>& InfoArr = (*RefObj)->GetArrayField(TEXT("FinalRefBoneInfo"));
    const TArray<TSharedPtr<FJsonValue>>& PoseArr = (*RefObj)->GetArrayField(TEXT("FinalRefBonePose"));
    if (InfoArr.Num() != 181 || PoseArr.Num() != 181) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: expected 181 bones, got info=%d pose=%d"), InfoArr.Num(), PoseArr.Num());
        return 1;
    }

    USkeletalMesh* TempMesh = NewObject<USkeletalMesh>(GetTransientPackage(), NAME_None, RF_Transient);
    {
        FReferenceSkeletonModifier RefMod(TempMesh->RefSkeleton, nullptr);
        for (int32 i = 0; i < InfoArr.Num(); ++i) {
            const TSharedPtr<FJsonObject> B = InfoArr[i]->AsObject();
            const TSharedPtr<FJsonObject> P = PoseArr[i]->AsObject();
            const FString BName = B->GetStringField(TEXT("Name"));
            const int32 ParentIdx = static_cast<int32>(B->GetNumberField(TEXT("ParentIndex")));
            const TSharedPtr<FJsonObject> R = P->GetObjectField(TEXT("Rotation"));
            const TSharedPtr<FJsonObject> T = P->GetObjectField(TEXT("Translation"));
            const TSharedPtr<FJsonObject> S = P->GetObjectField(TEXT("Scale3D"));
            FQuat Q(static_cast<float>(R->GetNumberField(TEXT("X"))),
                    static_cast<float>(R->GetNumberField(TEXT("Y"))),
                    static_cast<float>(R->GetNumberField(TEXT("Z"))),
                    static_cast<float>(R->GetNumberField(TEXT("W"))));
            Q.Normalize();
            FVector Tr(static_cast<float>(T->GetNumberField(TEXT("X"))),
                       static_cast<float>(T->GetNumberField(TEXT("Y"))),
                       static_cast<float>(T->GetNumberField(TEXT("Z"))));
            FVector Sc(static_cast<float>(S->GetNumberField(TEXT("X"))),
                       static_cast<float>(S->GetNumberField(TEXT("Y"))),
                       static_cast<float>(S->GetNumberField(TEXT("Z"))));
            RefMod.Add(FMeshBoneInfo(FName(*BName), BName, ParentIdx), FTransform(Q, Tr, Sc));
        }
    }

    if (!Skel3P->RecreateBoneTree(TempMesh)) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: RecreateBoneTree failed"));
        return 1;
    }
    for (int32 i = 0; i < Skel3P->GetReferenceSkeleton().GetNum(); ++i) {
        Skel3P->SetBoneTranslationRetargetingMode(i, EBoneTranslationRetargetingMode::Animation, false);
    }
    auto RegSlot = [&](const TCHAR* SlotName, const TCHAR* GroupName) {
        Skel3P->RegisterSlotNode(FName(SlotName));
        Skel3P->SetSlotGroupName(FName(SlotName), FName(GroupName));
    };
    RegSlot(TEXT("DefaultSlot"),          TEXT("DefaultGroup"));
    RegSlot(TEXT("Idle"),                 TEXT("DefaultGroup"));
    RegSlot(TEXT("Turning"),              TEXT("DefaultGroup"));
    RegSlot(TEXT("Salute"),               TEXT("SaluteGroup"));
    RegSlot(TEXT("UpperBody_WithAim"),    TEXT("UpperBodyGroup"));
    RegSlot(TEXT("UpperBody_WithoutAim"), TEXT("UpperBodyGroup"));
    RegSlot(TEXT("FullBody"),             TEXT("FullBodyOverride"));
    RegSlot(TEXT("UpperBody_Aim"),        TEXT("Using"));
    RegSlot(TEXT("Default_Using"),        TEXT("Using"));

    const int32 LegL1 = Skel3P->GetReferenceSkeleton().FindBoneIndex(FName(TEXT("Dwarf_LegL1")));
    const int32 LegRToe = Skel3P->GetReferenceSkeleton().FindBoneIndex(FName(TEXT("Dwarf_LegRToe")));
    UE_LOG(LogDGRImportV12, Display, TEXT("Sync3PSkeleton: rebuilt bones=%d Dwarf_LegL1=%d Dwarf_LegRToe=%d"),
           Skel3P->GetReferenceSkeleton().GetNum(), LegL1, LegRToe);
    if (Skel3P->GetReferenceSkeleton().GetNum() != 181 || LegL1 != 81 || LegRToe != 88) {
        UE_LOG(LogDGRImportV12, Error, TEXT("Sync3PSkeleton: bone index parity mismatch!"));
        return 1;
    }
    Skel3P->PostEditChange();
    return SavePkgV12(Skel3P) ? 0 : 1;
}

} // namespace

UDGRImportV12AssetsCommandlet::UDGRImportV12AssetsCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRImportV12AssetsCommandlet::Main(const FString& Params) {
    FString RepoRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("..")));
    FString Only = TEXT("All");
    FParse::Value(*Params, TEXT("Only="), Only);

    int32 Errors = 0;
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("Sync3PSkeleton"), ESearchCase::IgnoreCase)) {
        Errors += Sync3PSkeletonPhase(RepoRoot);
    }
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("Boris"), ESearchCase::IgnoreCase)) {
        Errors += ImportBorisMaskPhase(RepoRoot);
    }
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("ClassTricks"), ESearchCase::IgnoreCase)) {
        Errors += ImportClassTricksPhase(RepoRoot);
    }
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("Coin"), ESearchCase::IgnoreCase)) {
        Errors += ImportCoinPhase(RepoRoot);
    }
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("PukeyKiss3P"), ESearchCase::IgnoreCase)) {
        Errors += ImportPukeyKiss3PPhase(RepoRoot);
    }
    if (Only.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Only.Equals(TEXT("PukeyKissHD"), ESearchCase::IgnoreCase)) {
        Errors += ImportPukeyKissHDPhase(RepoRoot);
    }
    UE_LOG(LogDGRImportV12, Display, TEXT("DGRImportV12Assets finished: Only=%s Errors=%d"), *Only, Errors);
    return Errors == 0 ? 0 : 1;
}
