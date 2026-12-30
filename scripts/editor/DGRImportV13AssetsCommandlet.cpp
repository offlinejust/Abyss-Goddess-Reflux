#include "DGRImportV13AssetsCommandlet.h"

#include "DGRBlueprintBuilder.h"
#include "k2/DGRK2FlashbackMist.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetImportTask.h"
#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "DialogDataAsset.h"
#include "DialogStruct.h"
#include "EDialogRestriction.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxImportUI.h"
#include "Factories/SoundFactory.h"
#include "Factories/TextureFactory.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRImportV13, Log, All);

namespace {

bool SavePkgV13(UObject* Asset) {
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

UAnimSequence* ImportAnimFbxV13(const FString& FbxPath, const FString& DestPath,
                                const FString& AssetName, USkeleton* TargetSkel, int32 SampleRate) {
    if (!FPaths::FileExists(FbxPath) || !TargetSkel) {
        UE_LOG(LogDGRImportV13, Error, TEXT("Missing Anim FBX or Skeleton: %s"), *FbxPath);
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
        Seq->bEnableRootMotion = false;
        Seq->bForceRootLock = false;
        Seq->PostEditChange();
        SavePkgV13(Seq);
    }
    return Seq;
}

UAnimMontage* CreateMontageV13(UAnimSequence* Seq, const FString& DestPath,
                               const FString& MontageName, const FName& SlotName,
                               float BlendInSec = 0.12f, float BlendOutSec = 0.16f,
                               bool bLoop = false) {
    if (!Seq || !Seq->GetSkeleton()) return nullptr;
    USkeleton* Skel = Seq->GetSkeleton();
    Skel->RegisterSlotNode(SlotName);
    if (SlotName == FName(TEXT("UpperBody_WithAim"))) {
        Skel->SetSlotGroupName(SlotName, FName(TEXT("UpperBodyGroup")));
    }
    SavePkgV13(Skel);

    UPackage* Pkg = CreatePackage(*(DestPath / MontageName));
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
    Montage->BlendIn.SetBlendTime(BlendInSec);
    Montage->BlendOut.SetBlendTime(BlendOutSec);
    Montage->bEnableAutoBlendOut = !bLoop;

    FCompositeSection Sec;
    Sec.SectionName = FName(TEXT("Default"));
    Sec.NextSectionName = bLoop ? FName(TEXT("Default")) : NAME_None;
    Sec.LinkMontage(Montage, 0.0f);
    Montage->CompositeSections.Add(Sec);

    Montage->PostEditChange();
    FAssetRegistryModule::AssetCreated(Montage);
    SavePkgV13(Montage);
    UE_LOG(LogDGRImportV13, Display, TEXT("Montage %s: slot='%s' len=%.2fs loop=%d saved"),
           *MontageName, *SlotName.ToString(), Montage->SequenceLength, bLoop ? 1 : 0);
    return Montage;
}

UTexture2D* ImportPngV13(const FString& DiskPath, const FString& DestFolder,
                         const FString& AssetName, bool bWrap = false) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogDGRImportV13, Error, TEXT("PNG not found: %s"), *DiskPath);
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
        UE_LOG(LogDGRImportV13, Error, TEXT("UTextureFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    Tex->SRGB = true;
    Tex->LODGroup = TEXTUREGROUP_UI;
    Tex->MipGenSettings = TMGS_NoMipmaps;
    Tex->NeverStream = true;
    Tex->AddressX = bWrap ? TA_Wrap : TA_Clamp;
    Tex->AddressY = bWrap ? TA_Wrap : TA_Clamp;
    Tex->PostEditChange();
    FAssetRegistryModule::AssetCreated(Tex);
    SavePkgV13(Tex);
    UE_LOG(LogDGRImportV13, Display, TEXT("Texture %s: %dx%d wrap=%d saved"),
           *AssetName, Tex->GetSizeX(), Tex->GetSizeY(), bWrap ? 1 : 0);
    return Tex;
}

USoundWave* ImportWavV13(const FString& DiskPath, const FString& DestFolder, const FString& AssetName) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogDGRImportV13, Error, TEXT("WAV not found: %s"), *DiskPath);
        return nullptr;
    }
    UPackage* Pkg = CreatePackage(*(DestFolder / AssetName));
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();

    USoundFactory* Factory = NewObject<USoundFactory>();
    Factory->AddToRoot();
    Factory->bAutoCreateCue = false;
    Factory->SuppressImportDialogs();

    const uint8* Ptr = Bytes.GetData();
    USoundWave* SW = Cast<USoundWave>(Factory->FactoryCreateBinary(
        USoundWave::StaticClass(), Pkg, FName(*AssetName), RF_Public | RF_Standalone,
        nullptr, TEXT("wav"), Ptr, Ptr + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!SW) {
        UE_LOG(LogDGRImportV13, Error, TEXT("USoundFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    SW->CompressionQuality = 85;
    SW->bLooping = false;
    if (USoundClass* SfxCls = DGRBP::GetOrCreateVanillaSfxSoundClass()) {
        SW->SoundClassObject = SfxCls;
    }
    FAssetRegistryModule::AssetCreated(SW);
    SavePkgV13(SW);
    UE_LOG(LogDGRImportV13, Display, TEXT("SoundWave %s saved"), *AssetName);
    return SW;
}

} // namespace

UDGRImportV13AssetsCommandlet::UDGRImportV13AssetsCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRImportV13AssetsCommandlet::Main(const FString& Params) {
    const FString RepoRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("..")));
    int32 Errors = 0;

    USkeleton* Skel1P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/1P_Dwarf_Rig_Skeleton.1P_Dwarf_Rig_Skeleton"));
    USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
    if (!Skel1P || !Skel3P) {
        UE_LOG(LogDGRImportV13, Error, TEXT("Missing 1P or 3P dwarf rig skeleton"));
        return 1;
    }

    const FString V13AnimDir = FPaths::Combine(RepoRoot, TEXT("assets_src/animations/v130"));

    // 1. Aimed 1P Engineer (L/C/R) and Scout (L/C/R) class trick animations
    const TCHAR* Sides[] = { TEXT("L"), TEXT("C"), TEXT("R") };
    for (const TCHAR* S : Sides) {
        const FString EngFbx = FPaths::Combine(V13AnimDir, FString::Printf(TEXT("1P_DGR_Engineer_%s.fbx"), S));
        const FString EngName = FString::Printf(TEXT("1P_DGR_Class_Engineer_%s"), S);
        if (UAnimSequence* Seq = ImportAnimFbxV13(EngFbx, TEXT("/Game/DGR_Mod/Animations/FP"), EngName, Skel1P, 30)) {
            if (!CreateMontageV13(Seq, TEXT("/Game/DGR_Mod/Animations/FP"), EngName + TEXT("_Montage"), FName(TEXT("DefaultSlot")))) ++Errors;
        } else { ++Errors; }

        const FString SctFbx = FPaths::Combine(V13AnimDir, FString::Printf(TEXT("1P_DGR_Scout_%s.fbx"), S));
        const FString SctName = FString::Printf(TEXT("1P_DGR_Class_Scout_%s"), S);
        if (UAnimSequence* Seq = ImportAnimFbxV13(SctFbx, TEXT("/Game/DGR_Mod/Animations/FP"), SctName, Skel1P, 30)) {
            if (!CreateMontageV13(Seq, TEXT("/Game/DGR_Mod/Animations/FP"), SctName + TEXT("_Montage"), FName(TEXT("DefaultSlot")))) ++Errors;
        } else { ++Errors; }
    }

    // 2. Synchronized 12.25s 3P PukeyKiss (overwrites old out-of-sync montage)
    {
        const FString KissFbx = FPaths::Combine(V13AnimDir, TEXT("3P_DGR_ChainBreak_CountertopKiss_Sync.fbx"));
        if (UAnimSequence* Seq = ImportAnimFbxV13(KissFbx, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_ChainBreak_CountertopKiss"), Skel3P, 30)) {
            if (!CreateMontageV13(Seq, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_ChainBreak_CountertopKiss_Montage"), FName(TEXT("DefaultSlot")), 0.08f, 0.14f, false)) ++Errors;
        } else { ++Errors; }
    }

    // 3. Calibrated 3P Sit (closes small pelvis-stool gap, loops in Idle slot)
    {
        const FString SitFbx = FPaths::Combine(V13AnimDir, TEXT("3P_DGR_Sit_Calibrated.fbx"));
        if (UAnimSequence* Seq = ImportAnimFbxV13(SitFbx, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_Sit"), Skel3P, 30)) {
            if (!CreateMontageV13(Seq, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_Sit_Montage"), FName(TEXT("Idle")), 0.15f, 0.22f, true)) ++Errors;
        } else { ++Errors; }
    }

    // 4. Codex dismissive_wave_loose 1P + 3P animations for story soul flashback dismissal
    {
        const FString WaveDir = FPaths::Combine(RepoRoot, TEXT("assets_src/animations/dismissive_wave_loose"));
        if (UAnimSequence* S1 = ImportAnimFbxV13(FPaths::Combine(WaveDir, TEXT("1P_DGR_DismissiveWave_R.fbx")),
                                                 TEXT("/Game/DGR_Mod/Animations/FP"), TEXT("1P_DGR_DismissiveWave_R"), Skel1P, 30)) {
            if (!CreateMontageV13(S1, TEXT("/Game/DGR_Mod/Animations/FP"), TEXT("1P_DGR_DismissiveWave_R_Montage"), FName(TEXT("DefaultSlot")), 0.10f, 0.18f, false)) ++Errors;
        } else { ++Errors; }
        if (UAnimSequence* S3 = ImportAnimFbxV13(FPaths::Combine(WaveDir, TEXT("3P_DGR_DismissiveWave_R.fbx")),
                                                 TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_DismissiveWave_R"), Skel3P, 30)) {
            if (!CreateMontageV13(S3, TEXT("/Game/DGR_Mod/Animations/TP"), TEXT("3P_DGR_DismissiveWave_R_Montage"), FName(TEXT("UpperBody_WithAim")), 0.10f, 0.18f, false)) ++Errors;
        } else { ++Errors; }
    }

    // 5. Backroom sprites (walk + Peter Griffin pose) & Mission Control easter egg voice
    {
        const FString BrDir = FPaths::Combine(RepoRoot, TEXT("assets_src/kling/backroom_sprites"));
        if (!ImportPngV13(FPaths::Combine(BrDir, TEXT("T_FAM_BACKROOM_DRUNK_WALK_KEYFRAME.png")),
                          TEXT("/Game/DGR_Mod/Art/Femme"), TEXT("T_FAM_BACKROOM_WALK"), false)) ++Errors;
        if (!ImportPngV13(FPaths::Combine(BrDir, TEXT("T_FAM_BACKROOM_PETER_GRIFFIN.png")),
                          TEXT("/Game/DGR_Mod/Art/Femme"), TEXT("T_FAM_BACKROOM_LYING"), false)) ++Errors;
        const FString VoPath = FPaths::Combine(RepoRoot, TEXT("assets_src/kling/mission_control_voice/mc_flirt_radio_02.wav"));
        USoundWave* VoSw = ImportWavV13(VoPath, TEXT("/Game/DGR_Mod/Audio/VO"), TEXT("VO_MC_BackroomFlirt"));
        if (!VoSw) {
            ++Errors;
        } else {
            auto SaveMCDialog = [&](const TCHAR* AssetName, const FString& TextStr) {
                UPackage* Pkg = CreatePackage(*(FString(TEXT("/Game/DGR_Mod/Audio/VO")) / AssetName));
                if (!Pkg) { ++Errors; return; }
                Pkg->FullyLoad();
                UDialogDataAsset* DA = NewObject<UDialogDataAsset>(Pkg, FName(AssetName), RF_Public | RF_Standalone);
                DA->Enabled = true;
                DA->AudioOnly = false;
                DA->SelectUsingWeight = false;
                DA->ShoutDelay = 0.0f;
                DA->ShoutCoolDown = 0.0f;
                DA->ShoutChance = 1.0f;
                FDialogStruct Entry;
                Entry.Enabled = true;
                Entry.Text = FText::FromString(TextStr);
                Entry.Audio = TSoftObjectPtr<USoundBase>(FSoftObjectPath(VoSw));
                Entry.Restriction = EDialogRestriction::None;
                Entry.Weigth = 1.0f;
                Entry.bIsValidEntry = true;
                DA->Entries.Add(Entry);
                DA->PostEditChange();
                FAssetRegistryModule::AssetCreated(DA);
                if (!SavePkgV13(DA)) ++Errors;
                UE_LOG(LogDGRImportV13, Display, TEXT("DialogDataAsset %s saved (entries=%d)"), AssetName, DA->Entries.Num());
            };
            SaveMCDialog(TEXT("DA_DGR_MC_BackroomFlirt_RU"),
                         FString(UTF8_TO_TCHAR(u8"Отставить, шахтёры! Руководство запрещает флирт и любые контакты с персоналом бара, особенно когда он без сознания в подсобке. Вернитесь к работе!")));
            SaveMCDialog(TEXT("DA_DGR_MC_BackroomFlirt_EN"),
                         TEXT("Stand down, miners! Management strictly prohibits fraternizing with bar staff, especially while they are passed out in the backroom. Get back to work!"));
        }
    }

    // 6. Flashback artworks + mist masks + M_DGR_FlashbackMist & M_DGR_ScannerLaser
    {
        const FString FbDst = TEXT("/Game/DGR_Mod/UI/Flashback");
        const FString ExtRoot = FPaths::Combine(RepoRoot, TEXT("extracted/textures/PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus"));
        UTexture2D* TexLust = ImportPngV13(FPaths::Combine(ExtRoot, TEXT("EventScript/Event/EVENT_090/T_EVENT_040_040.png")), FbDst, TEXT("T_DGR_Flashback_Lust"), false);
        UTexture2D* TexSilv = ImportPngV13(FPaths::Combine(ExtRoot, TEXT("Art/Enviroment/Prop/Texture/T_SPECIALART_000.png")), FbDst, TEXT("T_DGR_Flashback_SilverKey"), false);
        UTexture2D* TexGold = ImportPngV13(FPaths::Combine(ExtRoot, TEXT("Art/Enviroment/Prop/Texture/T_SPECIALART_010.png")), FbDst, TEXT("T_DGR_Flashback_GoldKey"), false);
        UTexture2D* TexRose = ImportPngV13(FPaths::Combine(ExtRoot, TEXT("Art/Enviroment/Prop/Texture/T_SPECIALART_020.png")), FbDst, TEXT("T_DGR_Flashback_Rose"), false);
        UTexture2D* TexShape = ImportPngV13(FPaths::Combine(RepoRoot, TEXT("assets_src/ui/T_DGR_MistShape.png")), FbDst, TEXT("T_DGR_MistShape"), false);
        UTexture2D* TexNoise = ImportPngV13(FPaths::Combine(RepoRoot, TEXT("assets_src/ui/T_DGR_MistNoise.png")), FbDst, TEXT("T_DGR_MistNoise"), true);
        if (!TexLust || !TexSilv || !TexGold || !TexRose || !TexShape || !TexNoise) ++Errors;

        FString MatErr;
        if (!DGRK2::BuildFlashbackMistMaterial(TexLust, TexShape, TexNoise, MatErr)) {
            UE_LOG(LogDGRImportV13, Error, TEXT("BuildFlashbackMistMaterial failed: %s"), *MatErr);
            ++Errors;
        }
        if (!DGRK2::BuildScannerLaserMaterial(MatErr)) {
            UE_LOG(LogDGRImportV13, Error, TEXT("BuildScannerLaserMaterial failed: %s"), *MatErr);
            ++Errors;
        }
    }

    UE_LOG(LogDGRImportV13, Display, TEXT("DGRImportV13Assets finished: Errors=%d"), Errors);
    return Errors == 0 ? 0 : 1;
}
