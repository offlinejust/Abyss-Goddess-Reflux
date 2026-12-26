#include "DGRImportSession3Commandlet.h"

#include "AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "EdGraphSchema_K2.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/UserDefinedStruct.h"
#include "Factories/MaterialFactoryNew.h"
#include "Factories/SoundFactory.h"
#include "Factories/TextureFactory.h"
#include "HAL/FileManager.h"
#include "Kismet2/StructureEditorUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionFloor.h"
#include "Materials/MaterialExpressionFmod.h"
#include "Materials/MaterialExpressionIf.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession3, Log, All);

namespace {

bool SavePkg(UObject* Asset) {
    if (!Asset) return false;
    UPackage* Pkg = Asset->GetOutermost();
    Pkg->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Pkg->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    return UPackage::SavePackage(Pkg, Asset, RF_Public | RF_Standalone, *Filename,
                                 GError, nullptr, false, true, SAVE_NoError);
}

TSharedPtr<FJsonObject> LoadJsonObject(const FString& FilePath) {
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *FilePath)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to read JSON: %s"), *FilePath);
        return nullptr;
    }
    TSharedPtr<FJsonObject> OutObj;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
    if (!FJsonSerializer::Deserialize(Reader, OutObj) || !OutObj.IsValid()) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to parse JSON object: %s"), *FilePath);
        return nullptr;
    }
    return OutObj;
}

UTexture2D* ImportTexturePNG(const FString& DiskPath, const FString& UEFolder, const FString& AssetName, bool bNoMipmaps, TextureGroup LodGroup = TEXTUREGROUP_UI) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to read PNG: %s"), *DiskPath);
        return nullptr;
    }
    const FString FullPkg = UEFolder / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();

    UTextureFactory* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    Factory->SuppressImportOverwriteDialog();
    Factory->NoCompression = false;
    Factory->MipGenSettings = bNoMipmaps ? TMGS_NoMipmaps : TMGS_FromTextureGroup;
    Factory->LODGroup = LodGroup;

    const uint8* Ptr = Bytes.GetData();
    UObject* Imported = Factory->FactoryCreateBinary(
        UTexture2D::StaticClass(), Pkg, FName(*AssetName),
        RF_Public | RF_Standalone, nullptr, TEXT("png"), Ptr, Ptr + Bytes.Num(), GWarn);
    Factory->RemoveFromRoot();

    UTexture2D* Tex = Cast<UTexture2D>(Imported);
    if (!Tex) {
        UE_LOG(LogDGRSession3, Error, TEXT("UTextureFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    Tex->CompressionSettings = TC_Default;
    Tex->MipGenSettings = bNoMipmaps ? TMGS_NoMipmaps : TMGS_FromTextureGroup;
    Tex->LODGroup = LodGroup;
    Tex->SRGB = true;
    Tex->AddressX = TA_Clamp;
    Tex->AddressY = TA_Clamp;
    Tex->UpdateResource();
    FAssetRegistryModule::AssetCreated(Tex);
    if (!SavePkg(Tex)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to save texture %s"), *FullPkg);
        return nullptr;
    }
    return Tex;
}

USoundWave* ImportSoundWAV(const FString& DiskPath, const FString& UEFolder, const FString& AssetName, int32 Quality, bool bLooping) {
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *DiskPath)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to read WAV: %s"), *DiskPath);
        return nullptr;
    }
    const FString FullPkg = UEFolder / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;
    Pkg->FullyLoad();

    USoundFactory* Factory = NewObject<USoundFactory>();
    Factory->AddToRoot();
    Factory->bAutoCreateCue = false;
    Factory->SuppressImportDialogs();

    const uint8* Ptr = Bytes.GetData();
    UObject* Imported = Factory->FactoryCreateBinary(
        USoundWave::StaticClass(), Pkg, FName(*AssetName),
        RF_Public | RF_Standalone, nullptr, TEXT("wav"), Ptr, Ptr + Bytes.Num(), GWarn);
    Factory->RemoveFromRoot();

    USoundWave* SW = Cast<USoundWave>(Imported);
    if (!SW) {
        UE_LOG(LogDGRSession3, Error, TEXT("USoundFactory failed for %s"), *DiskPath);
        return nullptr;
    }
    SW->CompressionQuality = FMath::Clamp(Quality, 1, 100);
    SW->bLooping = bLooping;
    FAssetRegistryModule::AssetCreated(SW);
    if (!SavePkg(SW)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to save SoundWave %s"), *FullPkg);
        return nullptr;
    }
    return SW;
}

UUserDefinedStruct* CreateOrUpdateStructFromRow(
    const FString& StructFolder,
    const FString& StructName,
    const TSharedPtr<FJsonObject>& SampleRow) {
    const FString FullPkg = StructFolder / StructName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;

    UUserDefinedStruct* Struct = FStructureEditorUtils::CreateUserDefinedStruct(
        Pkg, FName(*StructName), RF_Public | RF_Standalone);
    if (!Struct) {
        UE_LOG(LogDGRSession3, Error, TEXT("CreateUserDefinedStruct failed for %s"), *StructName);
        return nullptr;
    }

    // Record default placeholder variable(s) to remove after adding real fields
    TArray<FGuid> InitialGuids;
    for (const FStructVariableDescription& Desc : FStructureEditorUtils::GetVarDesc(Struct)) {
        InitialGuids.Add(Desc.VarGuid);
    }

    for (const auto& Pair : SampleRow->Values) {
        if (Pair.Key == TEXT("Name")) continue;
        FEdGraphPinType PinType;
        PinType.ContainerType = EPinContainerType::None;
        switch (Pair.Value->Type) {
            case EJson::Boolean:
                PinType.PinCategory = UEdGraphSchema_K2::PC_Boolean;
                break;
            case EJson::Number: {
                double NumVal = Pair.Value->AsNumber();
                // Check if integer or float by key hint or fractional part
                const bool bForceFloat = Pair.Key.Contains(TEXT("FPS")) || Pair.Key.Contains(TEXT("Rate")) ||
                                         Pair.Key.Contains(TEXT("PosU")) || Pair.Key.Contains(TEXT("PosV")) ||
                                         Pair.Key.Contains(TEXT("SizeU")) || Pair.Key.Contains(TEXT("SizeV")) ||
                                         Pair.Key.Contains(TEXT("Chance")) || Pair.Key.Contains(TEXT("Mult")) ||
                                         Pair.Key.Contains(TEXT("Sec")) || Pair.Key.Contains(TEXT("Pct"));
                if (bForceFloat || FMath::Frac(NumVal) != 0.0) {
                    PinType.PinCategory = UEdGraphSchema_K2::PC_Float;
                } else {
                    PinType.PinCategory = UEdGraphSchema_K2::PC_Int;
                }
                break;
            }
            default:
                PinType.PinCategory = UEdGraphSchema_K2::PC_String;
                break;
        }

        if (FStructureEditorUtils::AddVariable(Struct, PinType)) {
            const TArray<FStructVariableDescription>& Vars = FStructureEditorUtils::GetVarDesc(Struct);
            if (Vars.Num() > 0) {
                FStructureEditorUtils::RenameVariable(Struct, Vars.Last().VarGuid, Pair.Key);
            }
        }
    }

    for (const FGuid& OldGuid : InitialGuids) {
        FStructureEditorUtils::RemoveVariable(Struct, OldGuid);
    }

    FStructureEditorUtils::CompileStructure(Struct);
    FAssetRegistryModule::AssetCreated(Struct);
    if (!SavePkg(Struct)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to save UserDefinedStruct %s"), *FullPkg);
        return nullptr;
    }
    return Struct;
}

UDataTable* ImportDataTableFromJson(
    const FString& TableFolder,
    const FString& TableName,
    const FString& DiskJsonPath,
    UUserDefinedStruct* RowStruct,
    int32& OutRowCount) {
    FString JsonStr;
    if (!FFileHelper::LoadFileToString(JsonStr, *DiskJsonPath)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to read table JSON: %s"), *DiskJsonPath);
        return nullptr;
    }

    const FString FullPkg = TableFolder / TableName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;

    UDataTable* DT = NewObject<UDataTable>(Pkg, FName(*TableName), RF_Public | RF_Standalone);
    DT->RowStruct = RowStruct;
    TArray<FString> Problems = DT->CreateTableFromJSONString(JsonStr);
    for (const FString& P : Problems) {
        UE_LOG(LogDGRSession3, Warning, TEXT("[%s] JSON import note: %s"), *TableName, *P);
    }
    OutRowCount = DT->GetRowMap().Num();
    FAssetRegistryModule::AssetCreated(DT);
    if (!SavePkg(DT)) {
        UE_LOG(LogDGRSession3, Error, TEXT("Failed to save DataTable %s"), *FullPkg);
        return nullptr;
    }
    return DT;
}

UMaterial* CreateFemmeSubUVMaterial(const FString& PackagePath, const FString& AssetName) {
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) return nullptr;

    UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
    UMaterial* Mat = Cast<UMaterial>(Factory->FactoryCreateNew(
        UMaterial::StaticClass(), Pkg, FName(*AssetName),
        RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Mat) return nullptr;

    Mat->BlendMode = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;
    Mat->OpacityMaskClipValue = 0.35f;

    auto AddScalar = [&](const TCHAR* Name, float DefaultVal) {
        auto* P = NewObject<UMaterialExpressionScalarParameter>(Mat);
        P->ParameterName = Name;
        P->DefaultValue = DefaultVal;
        Mat->Expressions.Add(P);
        return P;
    };

    auto* UVNode = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
    Mat->Expressions.Add(UVNode);

    auto* UMask = NewObject<UMaterialExpressionComponentMask>(Mat);
    UMask->R = true; UMask->G = false; UMask->B = false; UMask->A = false;
    UMask->Input.Expression = UVNode;
    Mat->Expressions.Add(UMask);

    auto* VMask = NewObject<UMaterialExpressionComponentMask>(Mat);
    VMask->R = false; VMask->G = true; VMask->B = false; VMask->A = false;
    VMask->Input.Expression = UVNode;
    Mat->Expressions.Add(VMask);

    auto* ColsParam = AddScalar(TEXT("Cols"), 1.0f);
    auto* RowsParam = AddScalar(TEXT("Rows"), 1.0f);
    auto* FrameParam = AddScalar(TEXT("FrameIndex"), 0.0f);
    auto* BrightParam = AddScalar(TEXT("Brightness"), 0.92f);

    // ColIdx = floor(fmod(FrameIndex, Cols))
    auto* FmodNode = NewObject<UMaterialExpressionFmod>(Mat);
    FmodNode->A.Expression = FrameParam;
    FmodNode->B.Expression = ColsParam;
    Mat->Expressions.Add(FmodNode);

    auto* ColIdx = NewObject<UMaterialExpressionFloor>(Mat);
    ColIdx->Input.Expression = FmodNode;
    Mat->Expressions.Add(ColIdx);

    // RowIdx = floor(FrameIndex / Cols)
    auto* DivFrameCols = NewObject<UMaterialExpressionDivide>(Mat);
    DivFrameCols->A.Expression = FrameParam;
    DivFrameCols->B.Expression = ColsParam;
    Mat->Expressions.Add(DivFrameCols);

    auto* RowIdx = NewObject<UMaterialExpressionFloor>(Mat);
    RowIdx->Input.Expression = DivFrameCols;
    Mat->Expressions.Add(RowIdx);

    // Inset U/V inside tile by ~3 texels (0.006) to prevent bilinear/mipmap wrap bleed from neighbor tile rows
    auto* SafeScale = NewObject<UMaterialExpressionConstant>(Mat); SafeScale->R = 0.988f; Mat->Expressions.Add(SafeScale);
    auto* SafeBias = NewObject<UMaterialExpressionConstant>(Mat); SafeBias->R = 0.006f; Mat->Expressions.Add(SafeBias);

    auto* UMul = NewObject<UMaterialExpressionMultiply>(Mat);
    UMul->A.Expression = UMask; UMul->B.Expression = SafeScale;
    Mat->Expressions.Add(UMul);
    auto* USafe = NewObject<UMaterialExpressionAdd>(Mat);
    USafe->A.Expression = UMul; USafe->B.Expression = SafeBias;
    Mat->Expressions.Add(USafe);

    auto* VMul = NewObject<UMaterialExpressionMultiply>(Mat);
    VMul->A.Expression = VMask; VMul->B.Expression = SafeScale;
    Mat->Expressions.Add(VMul);
    auto* VSafe = NewObject<UMaterialExpressionAdd>(Mat);
    VSafe->A.Expression = VMul; VSafe->B.Expression = SafeBias;
    Mat->Expressions.Add(VSafe);

    // SubU = (U_safe + ColIdx) / Cols, SubV = (V_safe + RowIdx) / Rows
    auto* UAdd = NewObject<UMaterialExpressionAdd>(Mat);
    UAdd->A.Expression = USafe;
    UAdd->B.Expression = ColIdx;
    Mat->Expressions.Add(UAdd);

    auto* SubU = NewObject<UMaterialExpressionDivide>(Mat);
    SubU->A.Expression = UAdd;
    SubU->B.Expression = ColsParam;
    Mat->Expressions.Add(SubU);

    auto* VAdd = NewObject<UMaterialExpressionAdd>(Mat);
    VAdd->A.Expression = VSafe;
    VAdd->B.Expression = RowIdx;
    Mat->Expressions.Add(VAdd);

    auto* SubV = NewObject<UMaterialExpressionDivide>(Mat);
    SubV->A.Expression = VAdd;
    SubV->B.Expression = RowsParam;
    Mat->Expressions.Add(SubV);

    auto* SubUV = NewObject<UMaterialExpressionAppendVector>(Mat);
    SubUV->A.Expression = SubU;
    SubUV->B.Expression = SubV;
    Mat->Expressions.Add(SubUV);

    auto* BaseTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    BaseTex->ParameterName = TEXT("SubUVTex");
    BaseTex->Coordinates.Expression = SubUV;
    Mat->Expressions.Add(BaseTex);

    // Mouth overlay: MouthU = (U - MouthPosU) / MouthSizeU, MouthV = (V - MouthPosV) / MouthSizeV
    auto* MouthEnable = AddScalar(TEXT("MouthEnable"), 0.0f);
    auto* MouthPosU = AddScalar(TEXT("MouthPosU"), 0.48f);
    auto* MouthPosV = AddScalar(TEXT("MouthPosV"), 0.39f);
    auto* MouthSizeU = AddScalar(TEXT("MouthSizeU"), 0.03f);
    auto* MouthSizeV = AddScalar(TEXT("MouthSizeV"), 0.03f);

    auto* MU_Sub = NewObject<UMaterialExpressionSubtract>(Mat);
    MU_Sub->A.Expression = UMask; MU_Sub->B.Expression = MouthPosU;
    Mat->Expressions.Add(MU_Sub);
    auto* MU = NewObject<UMaterialExpressionDivide>(Mat);
    MU->A.Expression = MU_Sub; MU->B.Expression = MouthSizeU;
    Mat->Expressions.Add(MU);

    auto* MV_Sub = NewObject<UMaterialExpressionSubtract>(Mat);
    MV_Sub->A.Expression = VMask; MV_Sub->B.Expression = MouthPosV;
    Mat->Expressions.Add(MV_Sub);
    auto* MV = NewObject<UMaterialExpressionDivide>(Mat);
    MV->A.Expression = MV_Sub; MV->B.Expression = MouthSizeV;
    Mat->Expressions.Add(MV);

    auto* MouthUV = NewObject<UMaterialExpressionAppendVector>(Mat);
    MouthUV->A.Expression = MU; MouthUV->B.Expression = MV;
    Mat->Expressions.Add(MouthUV);

    auto* MouthTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    MouthTex->ParameterName = TEXT("MouthTex");
    MouthTex->Coordinates.Expression = MouthUV;
    Mat->Expressions.Add(MouthTex);

    // Bounds check: inside [0,1]x[0,1] using step via If nodes
    auto* C0 = NewObject<UMaterialExpressionConstant>(Mat); C0->R = 0.0f; Mat->Expressions.Add(C0);
    auto* C1 = NewObject<UMaterialExpressionConstant>(Mat); C1->R = 1.0f; Mat->Expressions.Add(C1);

    auto MakeInRange = [&](UMaterialExpression* Val) {
        auto* Ge0 = NewObject<UMaterialExpressionIf>(Mat);
        Ge0->A.Expression = Val; Ge0->B.Expression = C0;
        Ge0->AGreaterThanB.Expression = C1; Ge0->AEqualsB.Expression = C1; Ge0->ALessThanB.Expression = C0;
        Mat->Expressions.Add(Ge0);

        auto* Le1 = NewObject<UMaterialExpressionIf>(Mat);
        Le1->A.Expression = Val; Le1->B.Expression = C1;
        Le1->AGreaterThanB.Expression = C0; Le1->AEqualsB.Expression = C1; Le1->ALessThanB.Expression = C1;
        Mat->Expressions.Add(Le1);

        auto* Both = NewObject<UMaterialExpressionMultiply>(Mat);
        Both->A.Expression = Ge0; Both->B.Expression = Le1;
        Mat->Expressions.Add(Both);
        return Both;
    };

    auto* InU = MakeInRange(MU);
    auto* InV = MakeInRange(MV);
    auto* InBox = NewObject<UMaterialExpressionMultiply>(Mat);
    InBox->A.Expression = InU; InBox->B.Expression = InV;
    Mat->Expressions.Add(InBox);

    auto* MouthAlpha1 = NewObject<UMaterialExpressionMultiply>(Mat);
    MouthAlpha1->A.Expression = InBox;
    MouthAlpha1->B.Connect(4, MouthTex); // Alpha output
    Mat->Expressions.Add(MouthAlpha1);

    auto* MouthAlpha = NewObject<UMaterialExpressionMultiply>(Mat);
    MouthAlpha->A.Expression = MouthAlpha1;
    MouthAlpha->B.Expression = MouthEnable;
    Mat->Expressions.Add(MouthAlpha);

    auto* LerpCol = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
    LerpCol->A.Connect(0, BaseTex);
    LerpCol->B.Connect(0, MouthTex);
    LerpCol->Alpha.Expression = MouthAlpha;
    Mat->Expressions.Add(LerpCol);

    auto* FinalEmissive = NewObject<UMaterialExpressionMultiply>(Mat);
    FinalEmissive->A.Expression = LerpCol;
    FinalEmissive->B.Expression = BrightParam;
    Mat->Expressions.Add(FinalEmissive);

    Mat->EmissiveColor.Expression = FinalEmissive;
    Mat->OpacityMask.Connect(4, BaseTex);

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    FAssetRegistryModule::AssetCreated(Mat);
    SavePkg(Mat);
    return Mat;
}

} // namespace

UDGRImportSession3Commandlet::UDGRImportSession3Commandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRImportSession3Commandlet::Main(const FString& Params) {
    const FString RepoRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("..")));
    const FString DataDir = FPaths::Combine(RepoRoot, TEXT("assets_src/data"));
    const bool bSpritesOnly = FParse::Param(*Params, TEXT("SpritesOnly"));
    const bool bTablesOnly = FParse::Param(*Params, TEXT("TablesOnly"));
    const bool bVfxBannersOnly = FParse::Param(*Params, TEXT("VfxBannersOnly"));
    const bool bBgmVoiceOnly = FParse::Param(*Params, TEXT("BgmVoiceOnly"));
    const bool bEyeTexOnly = FParse::Param(*Params, TEXT("EyeTexOnly"));
    const bool bCardsOnly = FParse::Param(*Params, TEXT("CardsOnly"));
    const bool bSelective = bSpritesOnly || bTablesOnly || bVfxBannersOnly || bBgmVoiceOnly || bEyeTexOnly || bCardsOnly;

    UE_LOG(LogDGRSession3, Display, TEXT("=== DGRImportSession3Commandlet START (Repo=%s, Selective=%d, Sprites=%d, Cards=%d, Tables=%d, VfxBanners=%d, BgmVoice=%d, EyeTex=%d) ==="),
           *RepoRoot, bSelective ? 1 : 0, bSpritesOnly ? 1 : 0, bCardsOnly ? 1 : 0, bTablesOnly ? 1 : 0,
           bVfxBannersOnly ? 1 : 0, bBgmVoiceOnly ? 1 : 0, bEyeTexOnly ? 1 : 0);

    int32 ImportedSubUV = 0;
    int32 ImportedSprites = 0;
    int32 ImportedAudio = 0;
    int32 ImportedTables = 0;
    int32 Errors = 0;

    // 1. Import SubUV Atlases
    if (!bSelective || bVfxBannersOnly) {
    if (TSharedPtr<FJsonObject> SubUVManifest = LoadJsonObject(FPaths::Combine(DataDir, TEXT("subuv_manifest.json")))) {
        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
        if (SubUVManifest->TryGetArrayField(TEXT("entries"), Entries)) {
            for (const auto& EntryVal : *Entries) {
                const TSharedPtr<FJsonObject> Entry = EntryVal->AsObject();
                const FString Cat = Entry->GetStringField(TEXT("category"));
                if (bVfxBannersOnly && Cat != TEXT("VFX_FamTrickBanner")) {
                    continue;
                }
                FString UESub = TEXT("VfxPF");
                if (Cat == TEXT("FamMP4")) UESub = TEXT("FamMP4");
                else if (Cat == TEXT("FamPaperFlipbook")) UESub = TEXT("FamPF");
                const FString UEFolder = FString::Printf(TEXT("/Game/DGR_Mod/Media/SubUV/%s"), *UESub);

                const TArray<TSharedPtr<FJsonValue>>* Pages = nullptr;
                if (Entry->TryGetArrayField(TEXT("pages"), Pages)) {
                    for (const auto& PVal : *Pages) {
                        const TSharedPtr<FJsonObject> PO = PVal->AsObject();
                        const FString RelFile = PO->GetStringField(TEXT("file"));
                        const FString AssetName = PO->GetStringField(TEXT("asset_name"));
                        const FString DiskPath = FPaths::Combine(RepoRoot, RelFile);
                        if (ImportTexturePNG(DiskPath, UEFolder, AssetName, true)) {
                            ++ImportedSubUV;
                        } else {
                            ++Errors;
                        }
                    }
                }
            }
        }
    } else {
        ++Errors;
    }
    }
    UE_LOG(LogDGRSession3, Display, TEXT("[Session3] Imported SubUV atlases: %d (Errors=%d)"), ImportedSubUV, Errors);

    // 2. Import Sprites (Mouth, Rabbit, Icons)
    if (!bSelective || bSpritesOnly || bCardsOnly) {
    if (TSharedPtr<FJsonObject> SpritesManifest = LoadJsonObject(FPaths::Combine(DataDir, TEXT("sprites_manifest.json")))) {
        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
        if (SpritesManifest->TryGetArrayField(TEXT("entries"), Entries)) {
            for (const auto& EntryVal : *Entries) {
                const TSharedPtr<FJsonObject> Entry = EntryVal->AsObject();
                const FString UEFolder = Entry->GetStringField(TEXT("ue_folder"));
                if (bCardsOnly && !bSpritesOnly && !UEFolder.EndsWith(TEXT("/Icons/Cards"))) {
                    continue;
                }
                const FString DiskPath = FPaths::Combine(RepoRoot, Entry->GetStringField(TEXT("file")));
                const FString AssetName = Entry->GetStringField(TEXT("asset_name"));
                if (ImportTexturePNG(DiskPath, UEFolder, AssetName, true)) {
                    ++ImportedSprites;
                } else {
                    ++Errors;
                }
            }
        }
    } else {
        ++Errors;
    }
    }
    if (bEyeTexOnly) {
        const FString EyeDisk = FPaths::Combine(RepoRoot, TEXT("assets_src/textures/T_DGR_Eye_BaseColor.png"));
        if (ImportTexturePNG(EyeDisk, TEXT("/Game/DGR_Mod/Art/Textures"), TEXT("T_DGR_Eye_BaseColor"), false, TEXTUREGROUP_World)) {
            ++ImportedSprites;
        } else {
            ++Errors;
        }
    }
    UE_LOG(LogDGRSession3, Display, TEXT("[Session3] Imported Sprites: %d (Errors=%d)"), ImportedSprites, Errors);

    // 3. Import Combat Audio (WAV -> USoundWave with Ogg Vorbis compression on Cook)
    if (!bSelective || bBgmVoiceOnly) {
    if (TSharedPtr<FJsonObject> AudioManifest = LoadJsonObject(FPaths::Combine(DataDir, TEXT("audio_manifest.json")))) {
        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
        if (AudioManifest->TryGetArrayField(TEXT("entries"), Entries)) {
            for (const auto& EntryVal : *Entries) {
                const TSharedPtr<FJsonObject> Entry = EntryVal->AsObject();
                const FString Cat = Entry->GetStringField(TEXT("category"));
                if (bBgmVoiceOnly && Cat != TEXT("BGM") && Cat != TEXT("Voice_Gameplay")) {
                    continue;
                }
                const FString DiskPath = FPaths::Combine(RepoRoot, Entry->GetStringField(TEXT("file")));
                const FString UEFolder = Entry->GetStringField(TEXT("ue_folder"));
                const FString AssetName = Entry->GetStringField(TEXT("asset_name"));
                const int32 Quality = (int32)Entry->GetNumberField(TEXT("compression_quality"));
                const bool bLooping = Entry->GetBoolField(TEXT("b_looping"));
                if (ImportSoundWAV(DiskPath, UEFolder, AssetName, Quality, bLooping)) {
                    ++ImportedAudio;
                } else {
                    ++Errors;
                }
            }
        }
    } else {
        ++Errors;
    }
    UE_LOG(LogDGRSession3, Display, TEXT("[Session3] Imported Audio SoundWaves: %d (Errors=%d)"), ImportedAudio, Errors);
    }

    // 4. Create UUserDefinedStructs & UDataTables
    if (!bSelective || bTablesOnly) {
    const FString StructFolder = TEXT("/Game/DGR_Mod/Data/Structs");
    const FString TableFolder = TEXT("/Game/DGR_Mod/Data/Tables");
    UUserDefinedStruct* SharedLocStruct = nullptr;

    if (TSharedPtr<FJsonObject> TablesManifest = LoadJsonObject(FPaths::Combine(DataDir, TEXT("tables_manifest.json")))) {
        for (const auto& Pair : TablesManifest->Values) {
            const FString TableName = Pair.Key;
            const TSharedPtr<FJsonObject> Info = Pair.Value->AsObject();
            const FString DiskPath = FPaths::Combine(RepoRoot, Info->GetStringField(TEXT("file")));
            const bool bIsLoc = Info->GetBoolField(TEXT("is_localization"));
            const int32 ExpectedRows = (int32)Info->GetNumberField(TEXT("row_count"));

            FString JsonText;
            if (!FFileHelper::LoadFileToString(JsonText, *DiskPath)) {
                UE_LOG(LogDGRSession3, Error, TEXT("Failed reading %s"), *DiskPath);
                ++Errors;
                continue;
            }
            TArray<TSharedPtr<FJsonValue>> JsonArr;
            TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
            if (!FJsonSerializer::Deserialize(Reader, JsonArr) || JsonArr.Num() == 0) {
                UE_LOG(LogDGRSession3, Error, TEXT("Empty/invalid array in %s"), *DiskPath);
                ++Errors;
                continue;
            }

            UUserDefinedStruct* RowStruct = nullptr;
            if (bIsLoc) {
                if (!SharedLocStruct) {
                    SharedLocStruct = CreateOrUpdateStructFromRow(StructFolder, TEXT("ST_DGR_LocRow"), JsonArr[0]->AsObject());
                }
                RowStruct = SharedLocStruct;
            } else {
                FString StructName = TableName;
                StructName.ReplaceInline(TEXT("DT_"), TEXT("ST_"));
                RowStruct = CreateOrUpdateStructFromRow(StructFolder, StructName, JsonArr[0]->AsObject());
            }

            if (!RowStruct) {
                ++Errors;
                continue;
            }

            int32 ActualRows = 0;
            UDataTable* DT = ImportDataTableFromJson(TableFolder, TableName, DiskPath, RowStruct, ActualRows);
            if (!DT || ActualRows != ExpectedRows) {
                UE_LOG(LogDGRSession3, Error, TEXT("DataTable %s row mismatch: actual=%d expected=%d"), *TableName, ActualRows, ExpectedRows);
                ++Errors;
            } else {
                ++ImportedTables;
                UE_LOG(LogDGRSession3, Display, TEXT("  DataTable %s OK (%d rows)"), *TableName, ActualRows);
            }
        }
    } else {
        ++Errors;
    }

    // 5. Create SubUV + Mouth Overlay Material
    if (!bSelective) {
        if (!CreateFemmeSubUVMaterial(TEXT("/Game/DGR_Mod/Media/Materials"), TEXT("M_DGR_FemmeBillboard_SubUV"))) {
            ++Errors;
        }
    }
    }

    UE_LOG(LogDGRSession3, Display, TEXT("=== DGRImportSession3Commandlet DONE: SubUV=%d Sprites=%d Audio=%d Tables=%d Errors=%d ==="),
           ImportedSubUV, ImportedSprites, ImportedAudio, ImportedTables, Errors);

    return Errors == 0 ? 0 : 1;
}
