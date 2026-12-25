#pragma once
#include "DGRBuildContactAlignment.h"
#include "DGRBuildDanceTiming.h"

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBackroom.h"
#include "DGRBuildPlaybackTiming.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FSDGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

namespace DGRFemme {

// Rebuild M_DGR_FemmeBillboard_SubUV with ~3-texel tile inset (0.006) to eliminate top-edge wrap bleed
inline UMaterialInterface* BuildOrUpdateSubUVBillboardMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV");
    UMaterial* Mat = LoadObject<UMaterial>(nullptr, *(FullPkg + TEXT(".M_DGR_FemmeBillboard_SubUV")));
    UPackage* Pkg = Mat ? Mat->GetOutermost() : CreatePackage(*FullPkg);
    if (!Pkg) {
        OutErr = TEXT("Failed to open/create package for M_DGR_FemmeBillboard_SubUV");
        return nullptr;
    }
    Pkg->FullyLoad();
    if (!Mat) {
        Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_FemmeBillboard_SubUV"), RF_Public | RF_Standalone);
    }
    if (!Mat) {
        OutErr = TEXT("Failed to create UMaterial M_DGR_FemmeBillboard_SubUV");
        return nullptr;
    }

    Mat->PreEditChange(nullptr);
    Mat->Expressions.Empty();
    Mat->EmissiveColor.Expression = nullptr;
    Mat->OpacityMask.Expression = nullptr;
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

    auto* FmodNode = NewObject<UMaterialExpressionFmod>(Mat);
    FmodNode->A.Expression = FrameParam; FmodNode->B.Expression = ColsParam;
    Mat->Expressions.Add(FmodNode);
    auto* ColIdx = NewObject<UMaterialExpressionFloor>(Mat);
    ColIdx->Input.Expression = FmodNode;
    Mat->Expressions.Add(ColIdx);

    auto* DivFrameCols = NewObject<UMaterialExpressionDivide>(Mat);
    DivFrameCols->A.Expression = FrameParam; DivFrameCols->B.Expression = ColsParam;
    Mat->Expressions.Add(DivFrameCols);
    auto* RowIdx = NewObject<UMaterialExpressionFloor>(Mat);
    RowIdx->Input.Expression = DivFrameCols;
    Mat->Expressions.Add(RowIdx);

    // Inset U/V inside each tile by ~3 texels (0.006) so bilinear/mipmap sampling at V=0 never bleeds neighbor rows
    auto* SafeScale = NewObject<UMaterialExpressionConstant>(Mat); SafeScale->R = 0.988f; Mat->Expressions.Add(SafeScale);
    auto* SafeBias = NewObject<UMaterialExpressionConstant>(Mat); SafeBias->R = 0.006f; Mat->Expressions.Add(SafeBias);

    auto* UMul = NewObject<UMaterialExpressionMultiply>(Mat);
    UMul->A.Expression = UMask; UMul->B.Expression = SafeScale; Mat->Expressions.Add(UMul);
    auto* USafe = NewObject<UMaterialExpressionAdd>(Mat);
    USafe->A.Expression = UMul; USafe->B.Expression = SafeBias; Mat->Expressions.Add(USafe);

    auto* VMul = NewObject<UMaterialExpressionMultiply>(Mat);
    VMul->A.Expression = VMask; VMul->B.Expression = SafeScale; Mat->Expressions.Add(VMul);
    auto* VSafe = NewObject<UMaterialExpressionAdd>(Mat);
    VSafe->A.Expression = VMul; VSafe->B.Expression = SafeBias; Mat->Expressions.Add(VSafe);

    auto* UAdd = NewObject<UMaterialExpressionAdd>(Mat);
    UAdd->A.Expression = USafe; UAdd->B.Expression = ColIdx; Mat->Expressions.Add(UAdd);
    auto* SubU = NewObject<UMaterialExpressionDivide>(Mat);
    SubU->A.Expression = UAdd; SubU->B.Expression = ColsParam; Mat->Expressions.Add(SubU);

    auto* VAdd = NewObject<UMaterialExpressionAdd>(Mat);
    VAdd->A.Expression = VSafe; VAdd->B.Expression = RowIdx; Mat->Expressions.Add(VAdd);
    auto* SubV = NewObject<UMaterialExpressionDivide>(Mat);
    SubV->A.Expression = VAdd; SubV->B.Expression = RowsParam; Mat->Expressions.Add(SubV);

    auto* SubUV = NewObject<UMaterialExpressionAppendVector>(Mat);
    SubUV->A.Expression = SubU; SubUV->B.Expression = SubV; Mat->Expressions.Add(SubUV);

    auto* BaseTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    BaseTex->ParameterName = TEXT("SubUVTex");
    BaseTex->Coordinates.Expression = SubUV;
    Mat->Expressions.Add(BaseTex);

    // Mouth overlay stays on raw UMask/VMask (per-frame coordinates from DT_DGR_FamMouthTable)
    auto* MouthEnable = AddScalar(TEXT("MouthEnable"), 0.0f);
    auto* MouthPosU = AddScalar(TEXT("MouthPosU"), 0.48f);
    auto* MouthPosV = AddScalar(TEXT("MouthPosV"), 0.39f);
    auto* MouthSizeU = AddScalar(TEXT("MouthSizeU"), 0.03f);
    auto* MouthSizeV = AddScalar(TEXT("MouthSizeV"), 0.03f);

    auto* MU_Sub = NewObject<UMaterialExpressionSubtract>(Mat);
    MU_Sub->A.Expression = UMask; MU_Sub->B.Expression = MouthPosU; Mat->Expressions.Add(MU_Sub);
    auto* MU = NewObject<UMaterialExpressionDivide>(Mat);
    MU->A.Expression = MU_Sub; MU->B.Expression = MouthSizeU; Mat->Expressions.Add(MU);

    auto* MV_Sub = NewObject<UMaterialExpressionSubtract>(Mat);
    MV_Sub->A.Expression = VMask; MV_Sub->B.Expression = MouthPosV; Mat->Expressions.Add(MV_Sub);
    auto* MV = NewObject<UMaterialExpressionDivide>(Mat);
    MV->A.Expression = MV_Sub; MV->B.Expression = MouthSizeV; Mat->Expressions.Add(MV);

    auto* MouthUV = NewObject<UMaterialExpressionAppendVector>(Mat);
    MouthUV->A.Expression = MU; MouthUV->B.Expression = MV; Mat->Expressions.Add(MouthUV);

    auto* MouthTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    MouthTex->ParameterName = TEXT("MouthTex");
    MouthTex->Coordinates.Expression = MouthUV;
    Mat->Expressions.Add(MouthTex);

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

    auto* InBox = NewObject<UMaterialExpressionMultiply>(Mat);
    InBox->A.Expression = MakeInRange(MU); InBox->B.Expression = MakeInRange(MV);
    Mat->Expressions.Add(InBox);

    auto* MouthAlpha1 = NewObject<UMaterialExpressionMultiply>(Mat);
    MouthAlpha1->A.Expression = InBox; MouthAlpha1->B.Connect(4, MouthTex);
    Mat->Expressions.Add(MouthAlpha1);
    auto* MouthAlpha = NewObject<UMaterialExpressionMultiply>(Mat);
    MouthAlpha->A.Expression = MouthAlpha1; MouthAlpha->B.Expression = MouthEnable;
    Mat->Expressions.Add(MouthAlpha);

    auto* LerpCol = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
    LerpCol->A.Connect(0, BaseTex); LerpCol->B.Connect(0, MouthTex); LerpCol->Alpha.Expression = MouthAlpha;
    Mat->Expressions.Add(LerpCol);

    auto* FinalEmissive = NewObject<UMaterialExpressionMultiply>(Mat);
    FinalEmissive->A.Expression = LerpCol; FinalEmissive->B.Expression = BrightParam;
    Mat->Expressions.Add(FinalEmissive);

    Mat->EmissiveColor.Expression = FinalEmissive;
    Mat->OpacityMask.Connect(4, BaseTex);

    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save updated M_DGR_FemmeBillboard_SubUV");
        return nullptr;
    }
    return Mat;
}

// Helper: load Texture2D from string asset path via MakeSoftObjectPath -> Conv_SoftObjPathToSoftObjRef -> LoadAsset_Blocking -> Cast<UTexture2D>
inline UEdGraphNode* WireLoadTextureFromString(
    UEdGraph* G, UEdGraphNode* PrevExec, UEdGraphPin* PathStrPin,
    FName DestVarName, int32 X, int32 Y, UEdGraphNode*& OutMergeExec) {
    // Check Len(PathStr) > 0
    UK2Node_CallFunction* StrLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, Y + 140);
    DGRBP::Connect(PathStrPin, StrLen->FindPin(TEXT("S")));
    UK2Node_CallFunction* GtZero = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 180, Y + 140);
    DGRBP::Connect(StrLen->GetReturnValuePin(), GtZero->FindPin(TEXT("A")));
    GtZero->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

    UK2Node_IfThenElse* BrNonEmpty = DGRBP::AddBranch(G, X + 360, Y);
    DGRBP::Exec(PrevExec, BrNonEmpty);
    DGRBP::Connect(GtZero->GetReturnValuePin(), BrNonEmpty->GetConditionPin());

    UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), X + 540, Y + 140);
    DGRBP::Connect(PathStrPin, MakeSoft->FindPin(TEXT("PathString")));

    UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), X + 760, Y + 140);
    DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));

    UK2Node_CallFunction* LoadBlk = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), X + 980, Y);
    DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadBlk->FindPin(TEXT("Asset")));
    DGRBP::Exec(BrNonEmpty, LoadBlk, UEdGraphSchema_K2::PN_Then);

    UK2Node_DynamicCast* CastTex = DGRBP::AddCast(G, UTexture2D::StaticClass(), X + 1240, Y);
    DGRBP::Connect(LoadBlk->GetReturnValuePin(), CastTex->GetCastSourcePin());
    DGRBP::Exec(LoadBlk, CastTex);

    UK2Node_VariableSet* SetTex = DGRBP::AddVarSet(G, DestVarName, X + 1500, Y);
    DGRBP::Connect(CastTex->GetCastResultPin(), SetTex->FindPin(DestVarName));
    DGRBP::Exec(CastTex, SetTex);

    // Clear variable on empty path
    UK2Node_VariableSet* ClearTex = DGRBP::AddVarSet(G, DestVarName, X + 1500, Y + 220);
    DGRBP::Exec(BrNonEmpty, ClearTex, UEdGraphSchema_K2::PN_Else);
    DGRBP::Exec(CastTex, ClearTex, UEdGraphSchema_K2::PN_CastFailed);

    // Merge via Sequence(1)
    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, X + 1780, Y);
    DGRBP::Exec(SetTex, Merge);
    DGRBP::Exec(ClearTex, Merge);
    OutMergeExec = Merge;
    return BrNonEmpty;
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

inline UBlueprint* BuildFemmeBillboard(FString& OutErr) {
    UStaticMesh* PlaneMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    if (!PlaneMesh) return nullptr;
    UMaterialInterface* SubUVMat = BuildOrUpdateSubUVBillboardMaterial(OutErr);
    if (!SubUVMat) return nullptr;
    UDataTable* FamAnimsDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnims.DT_DGR_FamAnims"), OutErr);
    if (!FamAnimsDT) return nullptr;
    UDataTable* FamMouthDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamMouthTable.DT_DGR_FamMouthTable"), OutErr);
    if (!FamMouthDT) return nullptr;
    UDataTable* FamAnimChooserDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnimChooser.DT_DGR_FamAnimChooser"), OutErr);
    if (!FamAnimChooserDT) return nullptr;
    UDataTable* FlipbooksDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Flipbooks.DT_DGR_Flipbooks"), OutErr);
    if (!FlipbooksDT || !FlipbooksDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_Flipbooks");
        return nullptr;
    }
    UTexture2D* StandTex = DGRBP::RequireAsset<UTexture2D>(
        TEXT("/Game/DGR_Mod/Media/Sprites/FamStand/T_FAM_STAND1_I_TYPEA.T_FAM_STAND1_I_TYPEA"), OutErr);
    if (!StandTex) return nullptr;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_FemmeBillboard"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_FemmeBillboard");
        return nullptr;
    }

    // SCS Components: Root -> BillboardMesh (Plane) + VfxOverlayPlane (SubUV VFX/Banners) + VoiceAudio (3D AudioComponent)
    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* MeshNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BillboardMesh"), RootNode);
    // Bug #3: World-space pivot placed directly in front of the seated dwarf above the bar counter tray (visible to all dwarves)
    USCS_Node* VfxPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("VfxWorldPivot"), RootNode);
    USCS_Node* VfxNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("VfxOverlayPlane"), VfxPivotNode);
    USCS_Node* AudioNode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("VoiceAudio"), RootNode);

    if (UStaticMeshComponent* VfxTpl = Cast<UStaticMeshComponent>(VfxNode->ComponentTemplate)) {
        VfxTpl->SetStaticMesh(PlaneMesh);
        VfxTpl->SetMaterial(0, SubUVMat);
        const FMatrix VfxOrientMat(
            FVector(0.0f, -1.0f, 0.0f),
            FVector(0.0f, 0.0f, -1.0f),
            FVector(1.0f, 0.0f, 0.0f),
            FVector::ZeroVector);
        VfxTpl->SetRelativeLocation(FVector::ZeroVector);
        VfxTpl->SetRelativeRotation(VfxOrientMat.Rotator());
        VfxTpl->SetRelativeScale3D(FVector(0.68f, 0.68f, 1.0f));
        VfxTpl->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        VfxTpl->SetCastShadow(false);
        VfxTpl->SetVisibility(false);
    }

    if (UStaticMeshComponent* MeshTpl = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        MeshTpl->SetStaticMesh(PlaneMesh);
        MeshTpl->SetMaterial(0, SubUVMat);
        // Orient Plane so +Z normal faces +X (toward camera), +U goes left->right (-Y), +V goes top->bottom (-Z)
        const FMatrix OrientMat(
            FVector(0.0f, -1.0f, 0.0f),
            FVector(0.0f, 0.0f, -1.0f),
            FVector(1.0f, 0.0f, 0.0f),
            FVector::ZeroVector);
        MeshTpl->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
        MeshTpl->SetRelativeRotation(OrientMat.Rotator());
        // Default non-combat standing pose (T_FAM_STAND1_I_TYPEA 1024x1988, 98x190 uu, width < 257.3 uu)
        MeshTpl->SetRelativeScale3D(FVector(0.98f, 1.90f, 1.0f));
        MeshTpl->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MeshTpl->SetCastShadow(false);
    }

    USoundClass* SpeakDwarfClass = Cast<USoundClass>(GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SpeakDwarf"), USoundClass::StaticClass()));
    USoundAttenuation* SpeakAtten = Cast<USoundAttenuation>(GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("SpeakAttenation"), USoundAttenuation::StaticClass()));

    if (UAudioComponent* AudioTpl = Cast<UAudioComponent>(AudioNode->ComponentTemplate)) {
        AudioTpl->bAutoActivate = false;
        AudioTpl->SetRelativeLocation(FVector(0.0f, 0.0f, 155.0f));
        AudioTpl->SoundClassOverride = SpeakDwarfClass;
        AudioTpl->AttenuationSettings = SpeakAtten;
        AudioTpl->bOverrideAttenuation = false;
        AudioTpl->VolumeMultiplier = 1.0f;
    }

    // Member variables
    DGRBP::AddVariable(BP, TEXT("BillboardMID"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("CurrentClipRowName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("DA_FamAnim_Idle_A_00"), true, true);
    DGRBP::AddVariable(BP, TEXT("LastAppliedClipRowName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(BP, TEXT("bCombatMode"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("DefaultIdleRowName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("DA_FamAnim_Idle_A_00"));
    DGRBP::AddVariable(BP, TEXT("CurrentIdleRowName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("DA_FamAnim_Idle_A_00"), true, false);
    DGRBP::AddVariable(BP, TEXT("QueuedClipRowName"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"), true, false);
    DGRBP::AddVariable(BP, TEXT("QueuedClipRowName2"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"), true, false);
    DGRBP::AddVariable(BP, TEXT("bExitCombatOnClipEnd"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bHoldLastFrame"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("bDefeatSequenceActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("DefeatHoldClipRow"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"), true, false);
    DGRBP::AddVariable(BP, TEXT("DefeatHoldRemaining"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), true, false);
    DGRBP::AddVariable(BP, TEXT("PukeHoldRemaining"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), true, false);
    DGRBP::AddVariable(BP, TEXT("PukeSparkDelay"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("-1.0"), true, false);
    DGRBP::AddVariable(BP, TEXT("bPukeSparkSpawned"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), false, false);
    DGRBP::AddVariable(BP, TEXT("ActivePukeSparkComp"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UParticleSystemComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("bGoBackroomAfterDefeat"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("IdleBlinkTimer"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), false, false);
    DGRBP::AddVariable(BP, TEXT("Brightness"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.92"));

    // SubUV runtime state
    DGRBP::AddVariable(BP, TEXT("CurrentAtlas0"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UTexture2D::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("CurrentAtlas1"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UTexture2D::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("Cols0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("6"));
    DGRBP::AddVariable(BP, TEXT("Rows0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("5"));
    DGRBP::AddVariable(BP, TEXT("Frames0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("30"));
    DGRBP::AddVariable(BP, TEXT("Cols1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("Rows1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("Frames1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("TotalFrames"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("30"));
    DGRBP::AddVariable(BP, TEXT("CurrentFPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("15.0"));
    DGRBP::AddVariable(BP, TEXT("bCurrentLooping"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(BP, TEXT("AnimElapsed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("CurrentFrameIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // Lipsync runtime state
    DGRBP::AddVariable(BP, TEXT("bHasMouthData"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("MouthSmallTex"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UTexture2D::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("MouthLargeTex"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UTexture2D::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("MouthSourceHeight"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("2160.0"));
    DGRBP::AddVariable(BP, TEXT("MouthFrameCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("48"));
    DGRBP::AddVariable(BP, TEXT("MouthFrameRate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("24.0"));
    DGRBP::AddVariable(BP, TEXT("SmallPosU"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.485"));
    DGRBP::AddVariable(BP, TEXT("SmallPosV"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.391"));
    DGRBP::AddVariable(BP, TEXT("SmallSizeU"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.030"));
    DGRBP::AddVariable(BP, TEXT("SmallSizeV"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.020"));
    DGRBP::AddVariable(BP, TEXT("LargePosU"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.484"));
    DGRBP::AddVariable(BP, TEXT("LargePosV"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.385"));
    DGRBP::AddVariable(BP, TEXT("LargeSizeU"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.032"));
    DGRBP::AddVariable(BP, TEXT("LargeSizeV"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.037"));
    DGRBP::AddVariable(BP, TEXT("SmallOffsetYStrings"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("LargeOffsetYStrings"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("LastEnvelopeValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("PeakEnvelopeValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("EnvelopeCallbackCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("CurrentMouthState"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("bIsSpeaking"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LastVoiceDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

    // VFX SubUV overlay state (9 PF_FAM_TRICK_TYPE_* banners, 5 PF_TRICKEFFECT_*)
    DGRBP::AddVariable(BP, TEXT("VfxOverlayMID"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("VfxCols"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
    DGRBP::AddVariable(BP, TEXT("VfxRows"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
    DGRBP::AddVariable(BP, TEXT("VfxTotalFrames"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
    DGRBP::AddVariable(BP, TEXT("VfxFPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("15.0"));
    DGRBP::AddVariable(BP, TEXT("VfxElapsed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("bVfxPlaying"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LastVfxFlipbookRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));
    DGRBP::AddVariable(BP, TEXT("bApplyingClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRFemmeBackroom::AddBackroomVariables(BP);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- Function: ApplyClipByRowName(InRowName: FName) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyClipByRowName"), Entry);
        UEdGraphPin* InRowPin = Entry->CreateUserDefinedPin(
            TEXT("InRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        // Guard: strictly forbid combat SubUV clips outside combat mode (AMENDMENT 2)
        UK2Node_VariableGet* GetCMClip = DGRBP::AddVarGet(G, TEXT("bCombatMode"), -320, 140);
        UK2Node_IfThenElse* BrCMClip = DGRBP::AddBranch(G, -200, 0);
        DGRBP::Exec(Entry, BrCMClip);
        DGRBP::Connect(GetCMClip->FindPin(TEXT("bCombatMode")), BrCMClip->GetConditionPin());

        UK2Node_GetDataTableRow* GetAnimRow = DGRBP::AddGetDataTableRow(G, FamAnimsDT, 260, 0);
        // Combat SubUV 16:9 tabletop framing: 224x126 uu (< 257.3 uu counter width), bottom tucked behind counter edge Z=-608 (RelativeZ=+148)
        UK2Node_VariableGet* GetMeshC = DGRBP::AddVarGet(G, TEXT("BillboardMesh"), -120, 140);
        UK2Node_CallFunction* SetLocC = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), -40, 0);
        DGRBP::Connect(GetMeshC->FindPin(TEXT("BillboardMesh")), SetLocC->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRContactAlignment::Location(G,InRowPin),SetLocC->FindPin(TEXT("NewLocation")));
        UK2Node_CallFunction* SetSclC = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 110, 0);
        DGRBP::Connect(GetMeshC->FindPin(TEXT("BillboardMesh")), SetSclC->FindPin(UEdGraphSchema_K2::PN_Self));
        SetSclC->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("2.24,1.26,1.0");
        DGRBP::Exec(BrCMClip, SetLocC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLocC, SetSclC);
        DGRBP::Exec(SetSclC, GetAnimRow);
        DGRBP::Connect(InRowPin, GetAnimRow->GetRowNamePin());

        UK2Node_BreakStruct* BreakAnim = DGRBP::AddBreakStruct(G, FamAnimsDT->RowStruct, 580, 140);
        DGRBP::Connect(GetAnimRow->GetResultPin(), BreakAnim->FindPin(FamAnimsDT->RowStruct->GetFName()));

        // Store scalar fields from DT_DGR_FamAnims
        auto SetFromAnim = [&](FName VarName, const FString& FieldName, UEdGraphNode* Prev, int32 X) -> UEdGraphNode* {
            UK2Node_VariableSet* S = DGRBP::AddVarSet(G, VarName, X, 0);
            DGRBP::Connect(DGRBP::FindStructPin(BreakAnim, FieldName), S->FindPin(VarName));
            DGRBP::Exec(Prev, S);
            return S;
        };

        UEdGraphNode* Cur = SetFromAnim(TEXT("Cols0"), TEXT("ColsPage0"), GetAnimRow, 860);
        Cur = SetFromAnim(TEXT("Rows0"), TEXT("RowsPage0"), Cur, 1080);
        Cur = SetFromAnim(TEXT("Frames0"), TEXT("FramesPage0"), Cur, 1300);
        Cur = SetFromAnim(TEXT("Cols1"), TEXT("ColsPage1"), Cur, 1520);
        Cur = SetFromAnim(TEXT("Rows1"), TEXT("RowsPage1"), Cur, 1740);
        Cur = SetFromAnim(TEXT("Frames1"), TEXT("FramesPage1"), Cur, 1960);
        Cur = SetFromAnim(TEXT("TotalFrames"), TEXT("TotalFrames"), Cur, 2180);
        Cur = SetFromAnim(TEXT("CurrentFPS"), TEXT("FPS"), Cur, 2400);
        Cur = SetFromAnim(TEXT("bCurrentLooping"), TEXT("bLooping"), Cur, 2620);

        // Reset AnimElapsed = 0, CurrentFrameIdx = 0
        UK2Node_VariableSet* ResetEl = DGRBP::AddVarSet(G, TEXT("AnimElapsed"), 2840, 0);
        ResetEl->FindPin(TEXT("AnimElapsed"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(Cur, ResetEl);
        UK2Node_VariableSet* ResetFr = DGRBP::AddVarSet(G, TEXT("CurrentFrameIdx"), 3060, 0);
        ResetFr->FindPin(TEXT("CurrentFrameIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(ResetEl, ResetFr);

        UK2Node_VariableSet* LockClip = DGRBP::AddVarSet(G, TEXT("bApplyingClip"), 3120, 0);
        LockClip->FindPin(TEXT("bApplyingClip"))->DefaultValue = TEXT("true");
        DGRBP::Exec(ResetFr, LockClip);

        UK2Node_VariableSet* SetCurRow = DGRBP::AddVarSet(G, TEXT("CurrentClipRowName"), 3240, 0);
        DGRBP::Connect(InRowPin, SetCurRow->FindPin(TEXT("CurrentClipRowName")));
        DGRBP::Exec(LockClip, SetCurRow);

        UK2Node_VariableSet* SetLastApp = DGRBP::AddVarSet(G, TEXT("LastAppliedClipRowName"), 3300, 0);
        DGRBP::Connect(InRowPin, SetLastApp->FindPin(TEXT("LastAppliedClipRowName")));
        DGRBP::Exec(SetCurRow, SetLastApp);

        UK2Node_VariableSet* UnlockClip = DGRBP::AddVarSet(G, TEXT("bApplyingClip"), 3360, 0);
        UnlockClip->FindPin(TEXT("bApplyingClip"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetLastApp, UnlockClip);

        // Load AtlasPage0 & AtlasPage1
        UEdGraphNode* AfterA0 = nullptr;
        WireLoadTextureFromString(G, UnlockClip, DGRBP::FindStructPin(BreakAnim, TEXT("AtlasPage0")),
                                  TEXT("CurrentAtlas0"), 3480, 0, AfterA0);
        UEdGraphNode* AfterA1 = nullptr;
        WireLoadTextureFromString(G, AfterA0, DGRBP::FindStructPin(BreakAnim, TEXT("AtlasPage1")),
                                  TEXT("CurrentAtlas1"), 5200, 0, AfterA1);

        // Apply initial page 0 to BillboardMID if valid
        UK2Node_VariableGet* GetMID = DGRBP::AddVarGet(G, TEXT("BillboardMID"), 7000, 140);
        UK2Node_CallFunction* ValidMID = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7180, 140);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), ValidMID->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrMID = DGRBP::AddBranch(G, 7360, 0);
        DGRBP::Exec(AfterA1, BrMID, TEXT("then_0"));
        DGRBP::Connect(ValidMID->GetReturnValuePin(), BrMID->GetConditionPin());

        UK2Node_VariableGet* GetA0 = DGRBP::AddVarGet(G, TEXT("CurrentAtlas0"), 7540, 140);
        UK2Node_CallFunction* SetSubTex = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 7600, -100);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetSubTex->FindPin(UEdGraphSchema_K2::PN_Self));
        SetSubTex->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("SubUVTex");
        DGRBP::Connect(GetA0->FindPin(TEXT("CurrentAtlas0")), SetSubTex->FindPin(TEXT("Value")));
        DGRBP::Exec(BrMID, SetSubTex, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetC0 = DGRBP::AddVarGet(G, TEXT("Cols0"), 7840, 140);
        UK2Node_CallFunction* C0F = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 7960, 140);
        DGRBP::Connect(GetC0->FindPin(TEXT("Cols0")), C0F->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SetCols = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 7940, -100);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetCols->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCols->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Cols");
        DGRBP::Connect(C0F->GetReturnValuePin(), SetCols->FindPin(TEXT("Value")));
        DGRBP::Exec(SetSubTex, SetCols);

        UK2Node_VariableGet* GetR0 = DGRBP::AddVarGet(G, TEXT("Rows0"), 8200, 140);
        UK2Node_CallFunction* R0F = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 8320, 140);
        DGRBP::Connect(GetR0->FindPin(TEXT("Rows0")), R0F->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SetRows = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 8280, -100);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetRows->FindPin(UEdGraphSchema_K2::PN_Self));
        SetRows->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Rows");
        DGRBP::Connect(R0F->GetReturnValuePin(), SetRows->FindPin(TEXT("Value")));
        DGRBP::Exec(SetCols, SetRows);

        // Reset FrameIndex = 0 immediately to prevent 1-frame flash of previous clip's tile on the new atlas
        UK2Node_CallFunction* SetFrame0 = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 8460, -100);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetFrame0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFrame0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
        SetFrame0->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetRows, SetFrame0);

        // Merge before mouth lookup
        UK2Node_ExecutionSequence* AfterMID = DGRBP::AddSequence(G, 1, 8620, 0);
        DGRBP::Exec(SetFrame0, AfterMID);
        DGRBP::Exec(BrMID, AfterMID, UEdGraphSchema_K2::PN_Else);

        // Lookup DT_DGR_FamMouthTable by ClipID with "T_FAM_" stripped
        UK2Node_CallFunction* StripPref = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"), 8820, 160);
        DGRBP::Connect(DGRBP::FindStructPin(BreakAnim, TEXT("ClipID")), StripPref->FindPin(TEXT("SourceString")));
        StripPref->FindPin(TEXT("From"))->DefaultValue = TEXT("T_FAM_");
        StripPref->FindPin(TEXT("To"))->DefaultValue = TEXT("");

        UK2Node_CallFunction* ToMouthName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 9120, 160);
        DGRBP::Connect(StripPref->GetReturnValuePin(), ToMouthName->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetMouthRow = DGRBP::AddGetDataTableRow(G, FamMouthDT, 9380, 0);
        DGRBP::Exec(AfterMID, GetMouthRow, TEXT("then_0"));
        DGRBP::Connect(ToMouthName->GetReturnValuePin(), GetMouthRow->GetRowNamePin());

        // Not found -> bHasMouthData = false
        UK2Node_VariableSet* SetNoMouth = DGRBP::AddVarSet(G, TEXT("bHasMouthData"), 9720, 260);
        SetNoMouth->FindPin(TEXT("bHasMouthData"))->DefaultValue = TEXT("false");
        DGRBP::Exec(GetMouthRow, SetNoMouth, GetMouthRow->GetRowNotFoundPin()->PinName);

        // Found -> unpack DT_DGR_FamMouthTable
        UK2Node_BreakStruct* BreakMouth = DGRBP::AddBreakStruct(G, FamMouthDT->RowStruct, 9720, -240);
        DGRBP::Connect(GetMouthRow->GetResultPin(), BreakMouth->FindPin(FamMouthDT->RowStruct->GetFName()));

        UK2Node_VariableSet* SetHasMouth = DGRBP::AddVarSet(G, TEXT("bHasMouthData"), 10020, 0);
        SetHasMouth->FindPin(TEXT("bHasMouthData"))->DefaultValue = TEXT("true");
        DGRBP::Exec(GetMouthRow, SetHasMouth);

        // SourceHeight (int -> float)
        UK2Node_CallFunction* SHFloat = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 10200, -140);
        DGRBP::Connect(DGRBP::FindStructPin(BreakMouth, TEXT("SourceHeight")), SHFloat->FindPin(TEXT("InInt")));
        UK2Node_VariableSet* SetSH = DGRBP::AddVarSet(G, TEXT("MouthSourceHeight"), 10260, 0);
        DGRBP::Connect(SHFloat->GetReturnValuePin(), SetSH->FindPin(TEXT("MouthSourceHeight")));
        DGRBP::Exec(SetHasMouth, SetSH);

        auto SetFromMouth = [&](FName VarName, const FString& FieldName, UEdGraphNode* Prev, int32 X) -> UEdGraphNode* {
            UK2Node_VariableSet* S = DGRBP::AddVarSet(G, VarName, X, 0);
            DGRBP::Connect(DGRBP::FindStructPin(BreakMouth, FieldName), S->FindPin(VarName));
            DGRBP::Exec(Prev, S);
            return S;
        };

        UEdGraphNode* MC = SetFromMouth(TEXT("MouthFrameCount"), TEXT("FrameCount"), SetSH, 10520);
        MC = SetFromMouth(TEXT("MouthFrameRate"), TEXT("FrameRate"), MC, 10760);
        MC = SetFromMouth(TEXT("SmallPosU"), TEXT("SmallPosU"), MC, 11000);
        MC = SetFromMouth(TEXT("SmallPosV"), TEXT("SmallPosV"), MC, 11220);
        MC = SetFromMouth(TEXT("SmallSizeU"), TEXT("SmallSizeU"), MC, 11440);
        MC = SetFromMouth(TEXT("SmallSizeV"), TEXT("SmallSizeV"), MC, 11660);
        MC = SetFromMouth(TEXT("LargePosU"), TEXT("LargePosU"), MC, 11880);
        MC = SetFromMouth(TEXT("LargePosV"), TEXT("LargePosV"), MC, 12100);
        MC = SetFromMouth(TEXT("LargeSizeU"), TEXT("LargeSizeU"), MC, 12320);
        MC = SetFromMouth(TEXT("LargeSizeV"), TEXT("LargeSizeV"), MC, 12540);

        // Parse SmallFrameOffsetY_CSV & LargeFrameOffsetY_CSV
        UK2Node_CallFunction* ParseSmall = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 12780, -140);
        DGRBP::Connect(DGRBP::FindStructPin(BreakMouth, TEXT("SmallFrameOffsetY_CSV")), ParseSmall->FindPin(TEXT("SourceString")));
        ParseSmall->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT(",");
        ParseSmall->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetSmallArr = DGRBP::AddVarSet(G, TEXT("SmallOffsetYStrings"), 12800, 0);
        DGRBP::Connect(ParseSmall->GetReturnValuePin(), SetSmallArr->FindPin(TEXT("SmallOffsetYStrings")));
        DGRBP::Exec(MC, SetSmallArr);

        UK2Node_CallFunction* ParseLarge = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 13080, -140);
        DGRBP::Connect(DGRBP::FindStructPin(BreakMouth, TEXT("LargeFrameOffsetY_CSV")), ParseLarge->FindPin(TEXT("SourceString")));
        ParseLarge->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT(",");
        ParseLarge->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetLargeArr = DGRBP::AddVarSet(G, TEXT("LargeOffsetYStrings"), 13100, 0);
        DGRBP::Connect(ParseLarge->GetReturnValuePin(), SetLargeArr->FindPin(TEXT("LargeOffsetYStrings")));
        DGRBP::Exec(SetSmallArr, SetLargeArr);

        // Load SmallTexture & LargeTexture
        UEdGraphNode* AfterSmallTex = nullptr;
        WireLoadTextureFromString(G, SetLargeArr, DGRBP::FindStructPin(BreakMouth, TEXT("SmallTexture")),
                                  TEXT("MouthSmallTex"), 13400, 0, AfterSmallTex);
        UEdGraphNode* AfterLargeTex = nullptr;
        WireLoadTextureFromString(G, AfterSmallTex, DGRBP::FindStructPin(BreakMouth, TEXT("LargeTexture")),
                                  TEXT("MouthLargeTex"), 15300, 0, AfterLargeTex);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- Function: ApplyStandingPose() ---
    // Non-combat standing Femme pose (T_FAM_STAND1_I_TYPEA): 98x190 uu, feet on floor Z=-693, torso above counter
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyStandingPose"), Entry);

        UK2Node_VariableGet* GetMeshS = DGRBP::AddVarGet(G, TEXT("BillboardMesh"), 180, 140);
        UK2Node_CallFunction* SetLocS = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), 340, 0);
        DGRBP::Connect(GetMeshS->FindPin(TEXT("BillboardMesh")), SetLocS->FindPin(UEdGraphSchema_K2::PN_Self));
        SetLocS->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("0.0,0.0,95.0");
        DGRBP::Exec(Entry, SetLocS);

        UK2Node_CallFunction* SetSclS = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 620, 0);
        DGRBP::Connect(GetMeshS->FindPin(TEXT("BillboardMesh")), SetSclS->FindPin(UEdGraphSchema_K2::PN_Self));
        SetSclS->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("0.98,1.90,1.0");
        DGRBP::Exec(SetLocS, SetSclS);

        UK2Node_VariableSet* SetTot1 = DGRBP::AddVarSet(G, TEXT("TotalFrames"), 900, 0);
        SetTot1->FindPin(TEXT("TotalFrames"))->DefaultValue = TEXT("1");
        DGRBP::Exec(SetSclS, SetTot1);

        UK2Node_VariableSet* SetNoM = DGRBP::AddVarSet(G, TEXT("bHasMouthData"), 1120, 0);
        SetNoM->FindPin(TEXT("bHasMouthData"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetTot1, SetNoM);

        UK2Node_VariableGet* GetMID = DGRBP::AddVarGet(G, TEXT("BillboardMID"), 1320, 140);
        UK2Node_CallFunction* ValMID = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1500, 140);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), ValMID->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrMID = DGRBP::AddBranch(G, 1680, 0);
        DGRBP::Exec(SetNoM, BrMID);
        DGRBP::Connect(ValMID->GetReturnValuePin(), BrMID->GetConditionPin());

        UK2Node_CallFunction* SetTex = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 1940, -60);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetTex->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTex->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("SubUVTex");
        SetTex->FindPin(TEXT("Value"))->DefaultObject = StandTex;
        DGRBP::Exec(BrMID, SetTex, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* SetC = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 2260, -60);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetC->FindPin(UEdGraphSchema_K2::PN_Self));
        SetC->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Cols");
        SetC->FindPin(TEXT("Value"))->DefaultValue = TEXT("1.0");
        DGRBP::Exec(SetTex, SetC);

        UK2Node_CallFunction* SetR = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 2560, -60);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetR->FindPin(UEdGraphSchema_K2::PN_Self));
        SetR->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Rows");
        SetR->FindPin(TEXT("Value"))->DefaultValue = TEXT("1.0");
        DGRBP::Exec(SetC, SetR);

        UK2Node_CallFunction* SetF = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 2860, -60);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetF->FindPin(UEdGraphSchema_K2::PN_Self));
        SetF->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
        SetF->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetR, SetF);

        UK2Node_CallFunction* SetME = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3160, -60);
        DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetME->FindPin(UEdGraphSchema_K2::PN_Self));
        SetME->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthEnable");
        SetME->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetF, SetME);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- OnRep_bCombatMode ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_bCombatMode"), Entry, OutErr);
        if (!G) return nullptr;
        UK2Node_VariableGet* GetCM = DGRBP::AddVarGet(G, TEXT("bCombatMode"), 180, 120);
        UK2Node_IfThenElse* BrCM = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrCM);
        DGRBP::Connect(GetCM->FindPin(TEXT("bCombatMode")), BrCM->GetConditionPin());

        UK2Node_VariableGet* GetRow = DGRBP::AddVarGet(G, TEXT("CurrentClipRowName"), 580, -60);
        UK2Node_CallFunction* CallApply = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 780, -80);
        DGRBP::Connect(GetRow->FindPin(TEXT("CurrentClipRowName")), CallApply->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrCM, CallApply, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ClrQRep = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName"), 580, 140);
        ClrQRep->FindPin(TEXT("QueuedClipRowName"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrExRep = DGRBP::AddVarSet(G, TEXT("bExitCombatOnClipEnd"), 740, 140);
        ClrExRep->FindPin(TEXT("bExitCombatOnClipEnd"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* CallStand = DGRBP::AddSelfCall(G, TEXT("ApplyStandingPose"), 920, 100);
        DGRBP::Exec(BrCM, ClrQRep, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrQRep, ClrExRep);
        DGRBP::Exec(ClrExRep, CallStand);
    }

    DGRDanceTiming::Variables(BP);

    // --- Function: SetCombatMode(bInCombat: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetCombatMode"), Entry);
        UEdGraphPin* InComb = Entry->CreateUserDefinedPin(
            TEXT("bInCombat"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        // Bug #1 / #5: Never abort an active defeat/overkill/drunk-hold sequence when EndRoundToSideA calls SetCombatMode(false)!
        UK2Node_CallFunction* NotComb = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 100, 140);
        DGRBP::Connect(InComb, NotComb->FindPin(TEXT("A")));
        UK2Node_VariableGet* GetDefA = DGRBP::AddVarGet(G, TEXT("bDefeatSequenceActive"), 100, 210);
        UK2Node_CallFunction* BlockExit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 220, 170);
        DGRBP::Connect(NotComb->GetReturnValuePin(), BlockExit->FindPin(TEXT("A")));
        DGRBP::Connect(GetDefA->FindPin(TEXT("bDefeatSequenceActive")), BlockExit->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBlk = DGRBP::AddBranch(G, 260, 0);
        DGRBP::Exec(Entry, BrBlk);
        DGRBP::Connect(BlockExit->GetReturnValuePin(), BrBlk->GetConditionPin());

        UK2Node_VariableSet* SetCM = DGRBP::AddVarSet(G, TEXT("bCombatMode"), 460, 0);
        DGRBP::Connect(InComb, SetCM->FindPin(TEXT("bCombatMode")));
        DGRBP::Exec(BrBlk, SetCM, UEdGraphSchema_K2::PN_Else);

        UK2Node_IfThenElse* BrOff = DGRBP::AddBranch(G, 660, 0);
        DGRBP::Exec(SetCM, BrOff);
        DGRBP::Connect(InComb, BrOff->GetConditionPin());

        // bInCombat == false -> clear queued/exit/hold flags and reset idle & current clip rows cleanly
        UK2Node_VariableSet* ClrQ = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName"), 860, 140);
        ClrQ->FindPin(TEXT("QueuedClipRowName"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrQ2 = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName2"), 1040, 140);
        ClrQ2->FindPin(TEXT("QueuedClipRowName2"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrHld = DGRBP::AddVarSet(G, TEXT("bHoldLastFrame"), 1220, 140);
        ClrHld->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrEx = DGRBP::AddVarSet(G, TEXT("bExitCombatOnClipEnd"), 1400, 140);
        ClrEx->FindPin(TEXT("bExitCombatOnClipEnd"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* RstIdle = DGRBP::AddVarSet(G, TEXT("CurrentIdleRowName"), 1580, 140);
        RstIdle->FindPin(TEXT("CurrentIdleRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_00");
        UK2Node_VariableSet* LockR = DGRBP::AddVarSet(G, TEXT("bApplyingClip"), 1760, 140);
        LockR->FindPin(TEXT("bApplyingClip"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* RstCur = DGRBP::AddVarSet(G, TEXT("CurrentClipRowName"), 1940, 140);
        RstCur->FindPin(TEXT("CurrentClipRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_00");
        UK2Node_VariableSet* UnlkR = DGRBP::AddVarSet(G, TEXT("bApplyingClip"), 2120, 140);
        UnlkR->FindPin(TEXT("bApplyingClip"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrOff, ClrQ, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrQ, ClrQ2); DGRBP::Exec(ClrQ2, ClrHld); DGRBP::Exec(ClrHld, ClrEx);
        DGRBP::Exec(ClrEx, RstIdle); DGRBP::Exec(RstIdle, LockR); DGRBP::Exec(LockR, RstCur); DGRBP::Exec(RstCur, UnlkR);

        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_bCombatMode"), 2340, 0);
        DGRBP::Exec(BrOff, CallRep, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(UnlkR, CallRep);
    }

    // --- Function: ResolveDGRAnimClip(Category, Level, FamAlcohol, Round) -> ClipRowName (CT_MovieSource_Fam_V3 §13.1) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResolveDGRAnimClip"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* CatPin = Entry->CreateUserDefinedPin(TEXT("Category"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UEdGraphPin* LvlPin = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* AlcPin = Entry->CreateUserDefinedPin(TEXT("FamAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* RndPin = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        auto EqName = [&](const TCHAR* Lit, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), X, Y);
            DGRBP::Connect(CatPin, N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = Lit;
            return N->GetReturnValuePin();
        };
        auto IntCmp = [&](const TCHAR* Fn, UEdGraphPin* A, int32 BVal, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Fn, X, Y);
            DGRBP::Connect(A, N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(BVal);
            return N->GetReturnValuePin();
        };
        auto BoolAnd = [&](UEdGraphPin* A, UEdGraphPin* B, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), X, Y);
            DGRBP::Connect(A, N->FindPin(TEXT("A"))); DGRBP::Connect(B, N->FindPin(TEXT("B")));
            return N->GetReturnValuePin();
        };
        auto BoolOr = [&](UEdGraphPin* A, UEdGraphPin* B, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), X, Y);
            DGRBP::Connect(A, N->FindPin(TEXT("A"))); DGRBP::Connect(B, N->FindPin(TEXT("B")));
            return N->GetReturnValuePin();
        };
        auto SelStr = [&](UEdGraphPin* Cond, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* DefA, const TCHAR* DefB, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X, Y);
            DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
            if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else if (DefA) N->FindPin(TEXT("A"))->DefaultValue = DefA;
            if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else if (DefB) N->FindPin(TEXT("B"))->DefaultValue = DefB;
            return N->GetReturnValuePin();
        };

        // Shared level & alcohol conditions
        UEdGraphPin* IsL1 = IntCmp(TEXT("LessEqual_IntInt"), LvlPin, 1, 220, 40);
        UEdGraphPin* IsL2 = IntCmp(TEXT("EqualEqual_IntInt"), LvlPin, 2, 220, 100);
        UEdGraphPin* IsL3 = IntCmp(TEXT("EqualEqual_IntInt"), LvlPin, 3, 220, 160);
        UEdGraphPin* IsL4 = IntCmp(TEXT("EqualEqual_IntInt"), LvlPin, 4, 220, 220);
        UEdGraphPin* GeL5 = IntCmp(TEXT("GreaterEqual_IntInt"), LvlPin, 5, 220, 280);
        UK2Node_CallFunction* RndMod10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 220, 340);
        DGRBP::Connect(RndPin, RndMod10->FindPin(TEXT("A"))); RndMod10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        UEdGraphPin* IsMult10 = BoolAnd(GeL5, BoolAnd(IntCmp(TEXT("Greater_IntInt"), RndPin, 0, 220, 400),
                                                      IntCmp(TEXT("EqualEqual_IntInt"), RndMod10->GetReturnValuePin(), 0, 380, 340), 540, 360), 700, 320);
        UEdGraphPin* IsL4OrM10 = BoolOr(IsL4, IsMult10, 860, 260);

        UEdGraphPin* A_Ge9  = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 9,  420, 40);
        UEdGraphPin* A_Ge14 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 14, 420, 100);
        UEdGraphPin* A_Ge19 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 19, 420, 160);
        UEdGraphPin* A_Ge27 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 27, 420, 220);
        UEdGraphPin* A_Ge36 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 36, 420, 280);
        UEdGraphPin* A_Ge41 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 41, 420, 340);
        UEdGraphPin* A_Ge55 = IntCmp(TEXT("GreaterEqual_IntInt"), AlcPin, 55, 420, 400);

        // Idle
        UEdGraphPin* Idle_L1 = SelStr(A_Ge9, nullptr, nullptr, TEXT("DA_FamAnim_Idle_A_02"), TEXT("DA_FamAnim_Idle_A_00"), 1100, -400);
        UEdGraphPin* Idle_L2 = SelStr(A_Ge27, nullptr, Idle_L1, TEXT("DA_FamAnim_Idle_B_01"), nullptr, 1260, -400);
        UEdGraphPin* Idle_L3a = SelStr(A_Ge14, nullptr, nullptr, TEXT("DA_FamAnim_Idle_A_02"), TEXT("DA_FamAnim_Idle_A_00"), 1100, -320);
        UEdGraphPin* Idle_L3b = SelStr(A_Ge27, nullptr, Idle_L3a, TEXT("DA_FamAnim_Idle_B_01"), nullptr, 1260, -320);
        UEdGraphPin* Idle_L3 = SelStr(A_Ge41, nullptr, Idle_L3b, TEXT("DA_FamAnim_Idle_B_00"), nullptr, 1420, -320);
        UEdGraphPin* Idle_L4 = SelStr(A_Ge36, nullptr, nullptr, TEXT("DA_FamAnim_Idle_C_01"), TEXT("DA_FamAnim_Idle_C_03"), 1260, -240);
        UEdGraphPin* Idle_L5a = SelStr(A_Ge19, nullptr, nullptr, TEXT("DA_FamAnim_Idle_A_02"), TEXT("DA_FamAnim_Idle_A_00"), 1100, -160);
        UEdGraphPin* Idle_L5b = SelStr(A_Ge36, nullptr, Idle_L5a, TEXT("DA_FamAnim_Idle_B_01"), nullptr, 1260, -160);
        UEdGraphPin* Idle_L5 = SelStr(A_Ge55, nullptr, Idle_L5b, TEXT("DA_FamAnim_Idle_B_00"), nullptr, 1420, -160);
        UEdGraphPin* IdleOut = SelStr(IsL1, Idle_L1, SelStr(IsL2, Idle_L2, SelStr(IsL3, Idle_L3, SelStr(IsL4OrM10, Idle_L4, Idle_L5, nullptr, nullptr, 1600, -200), nullptr, nullptr, 1740, -240), nullptr, nullptr, 1880, -280), nullptr, nullptr, 2020, -320);

        // Cheers / DrinkWeak / DrinkStrong helper (L1:A, L2/3:>=27?B:A, L4/M10:C, L5:>=36?B:A)
        auto BuildSimpleTier = [&](const TCHAR* A, const TCHAR* B, const TCHAR* C, int32 Y) {
            UEdGraphPin* T23 = SelStr(A_Ge27, nullptr, nullptr, B, A, 1260, Y);
            UEdGraphPin* T5  = SelStr(A_Ge36, nullptr, nullptr, B, A, 1260, Y + 60);
            return SelStr(IsL1, nullptr, SelStr(IsL4OrM10, nullptr, SelStr(BoolOr(IsL2, IsL3, 1100, Y + 30), T23, T5, nullptr, nullptr, 1440, Y + 20), C, nullptr, 1620, Y), A, nullptr, 1800, Y);
        };
        UEdGraphPin* CheersOut = BuildSimpleTier(TEXT("DA_FamAnim_Cheer_A_00"), TEXT("DA_FamAnim_Cheer_B_00"), TEXT("DA_FamAnim_Cheer_C_00"), 0);
        UEdGraphPin* DrkWOut   = BuildSimpleTier(TEXT("DA_FamAnim_Drink_Weak_A_00"), TEXT("DA_FamAnim_Drink_Weak_B_00"), TEXT("DA_FamAnim_Drink_Weak_C_00"), 140);
        UEdGraphPin* DrkSOut   = BuildSimpleTier(TEXT("DA_FamAnim_Drink_Strong_A_00"), TEXT("DA_FamAnim_Drink_Strong_B_00"), TEXT("DA_FamAnim_Drink_Strong_C_00"), 280);

        // ResultWeak / ResultStrong / Suggest / SuggestYes helper
        auto BuildFullTier = [&](const TCHAR* L1, const TCHAR* A, const TCHAR* B, const TCHAR* C, const TCHAR* C4, int32 Y) {
            UEdGraphPin* T2 = SelStr(A_Ge27, nullptr, nullptr, B, A, 1200, Y);
            UEdGraphPin* T3 = SelStr(A_Ge41, nullptr, T2, C, nullptr, 1360, Y);
            UEdGraphPin* T5 = SelStr(A_Ge55, nullptr, SelStr(A_Ge36, nullptr, nullptr, B, A, 1200, Y + 60), C, nullptr, 1360, Y + 60);
            return SelStr(IsL1, nullptr, SelStr(IsL2, T2, SelStr(IsL3, T3, SelStr(IsL4OrM10, nullptr, T5, C4, nullptr, 1540, Y + 30), nullptr, nullptr, 1700, Y), nullptr, nullptr, 1860, Y), L1, nullptr, 2020, Y);
        };
        UEdGraphPin* ResWOut = BuildFullTier(TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_A_01"), TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_C_01"), TEXT("DA_FamAnim_Idle_C_02"), 420);
        UEdGraphPin* ResSOut = BuildFullTier(TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_B_00"), TEXT("DA_FamAnim_Result_C_00"), TEXT("DA_FamAnim_Idle_C_07"), 560);
        UEdGraphPin* SugOut  = BuildFullTier(TEXT("DA_FamAnim_Suggest_A_00"), TEXT("DA_FamAnim_Suggest_A_00"), TEXT("DA_FamAnim_Suggest_B_00"), TEXT("DA_FamAnim_Suggest_C_00"), TEXT("DA_FamAnim_Idle_C_05"), 700);
        UEdGraphPin* SugYOut = BuildFullTier(TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_B_00"), TEXT("DA_FamAnim_Suggest_Yes_C_00"), TEXT("DA_FamAnim_Idle_C_06"), 840);

        // Puke (L1:00, L2:01, L3:02, L4:04, L5:M10?Idle_C_04:02)
        UEdGraphPin* Pk5 = SelStr(IsMult10, nullptr, nullptr, TEXT("DA_FamAnim_Idle_C_04"), TEXT("DA_FamAnim_Puke_02"), 1260, 980);
        UEdGraphPin* PkOut = SelStr(IsL1, nullptr, SelStr(IsL2, nullptr, SelStr(IsL3, nullptr, SelStr(IsL4, nullptr, Pk5, TEXT("DA_FamAnim_Puke_04"), nullptr, 1440, 980), TEXT("DA_FamAnim_Puke_02"), nullptr, 1600, 980), TEXT("DA_FamAnim_Puke_01"), nullptr, 1760, 980), TEXT("DA_FamAnim_Puke_00"), nullptr, 1920, 980);

        // Dispatch by Category
        UEdGraphPin* OutStr = nullptr;
        OutStr = SelStr(EqName(TEXT("Win"), 2200, 860), nullptr, OutStr, TEXT("DA_FamAnim_Win_01"), TEXT("DA_FamAnim_Idle_A_00"), 2380, 860);
        OutStr = SelStr(EqName(TEXT("Shuffle"), 2200, 760), nullptr, OutStr, TEXT("DA_FamAnim_Shuffle_A_00"), nullptr, 2380, 760);
        OutStr = SelStr(EqName(TEXT("Puke"), 2200, 660), PkOut, OutStr, nullptr, nullptr, 2380, 660);
        OutStr = SelStr(EqName(TEXT("SuggestYes"), 2200, 560), SugYOut, OutStr, nullptr, nullptr, 2380, 560);
        OutStr = SelStr(EqName(TEXT("Suggest"), 2200, 460), SugOut, OutStr, nullptr, nullptr, 2380, 460);
        OutStr = SelStr(EqName(TEXT("ResultStrong"), 2200, 360), ResSOut, OutStr, nullptr, nullptr, 2380, 360);
        OutStr = SelStr(EqName(TEXT("ResultWeak"), 2200, 260), ResWOut, OutStr, nullptr, nullptr, 2380, 260);
        OutStr = SelStr(EqName(TEXT("DrinkStrong"), 2200, 160), DrkSOut, OutStr, nullptr, nullptr, 2380, 160);
        OutStr = SelStr(EqName(TEXT("DrinkWeak"), 2200, 60), DrkWOut, OutStr, nullptr, nullptr, 2380, 60);
        OutStr = SelStr(EqName(TEXT("Cheers"), 2200, -40), CheersOut, OutStr, nullptr, nullptr, 2380, -40);
        OutStr = SelStr(EqName(TEXT("Idle"), 2200, -140), IdleOut, OutStr, nullptr, nullptr, 2380, -140);

        UK2Node_CallFunction* ToNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2640, 200);
        DGRBP::Connect(OutStr, ToNm->FindPin(TEXT("InString")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2900, 200);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutRow = Res->CreateUserDefinedPin(TEXT("ClipRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Input);
        DGRBP::Connect(ToNm->GetReturnValuePin(), OutRow);
        DGRBP::Exec(Entry, Res);
    }

    // --- Function: SetIdleClipSoft(NewIdleClip: FName) ---
    // Never cuts off a non-looping one-shot clip; updates CurrentIdleRowName and swaps only if looping
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetIdleClipSoft"), Entry);
        UEdGraphPin* InIdle = Entry->CreateUserDefinedPin(TEXT("NewIdleClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(G, TEXT("CurrentIdleRowName"), 240, 0);
        DGRBP::Connect(InIdle, SetIdle->FindPin(TEXT("CurrentIdleRowName")));
        DGRBP::Exec(Entry, SetIdle);

        // Tick switches a looping reaction at its source cycle boundary, never mid-motion.
    }

    // --- Function: ReleaseHoldAndSetIdle(NewIdleClip: FName) ---
    // Explicitly releases a held final pose (e.g. SuggestYes after trick cut-in) and transitions to the live Idle clip.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ReleaseHoldAndSetIdle"), Entry);
        UEdGraphPin* InIdle = Entry->CreateUserDefinedPin(TEXT("NewIdleClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(G, TEXT("CurrentIdleRowName"), 220, 0);
        DGRBP::Connect(InIdle, SetIdle->FindPin(TEXT("CurrentIdleRowName")));
        DGRBP::Exec(Entry, SetIdle);

        UK2Node_VariableGet* GetHld = DGRBP::AddVarGet(G, TEXT("bHoldLastFrame"), 220, 140);
        UK2Node_IfThenElse* BrHld = DGRBP::AddBranch(G, 440, 0);
        DGRBP::Exec(SetIdle, BrHld);
        DGRBP::Connect(GetHld->FindPin(TEXT("bHoldLastFrame")), BrHld->GetConditionPin());

        UK2Node_VariableSet* ClrHld = DGRBP::AddVarSet(G, TEXT("bHoldLastFrame"), 660, 0);
        ClrHld->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrQ1 = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName"), 860, 0);
        ClrQ1->FindPin(TEXT("QueuedClipRowName"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrQ2 = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName2"), 1060, 0);
        ClrQ2->FindPin(TEXT("QueuedClipRowName2"))->DefaultValue = TEXT("None");
        DGRBP::Exec(BrHld, ClrHld, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrHld, ClrQ1);
        DGRBP::Exec(ClrQ1, ClrQ2);

        UK2Node_VariableGet* GetCM = DGRBP::AddVarGet(G, TEXT("bCombatMode"), 1080, 160);
        UK2Node_VariableGet* GetDef = DGRBP::AddVarGet(G, TEXT("bDefeatSequenceActive"), 1080, 220);
        UK2Node_CallFunction* NotDef = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1240, 220);
        DGRBP::Connect(GetDef->FindPin(TEXT("bDefeatSequenceActive")), NotDef->FindPin(TEXT("A")));
        UK2Node_CallFunction* CanSwap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1400, 180);
        DGRBP::Connect(GetCM->FindPin(TEXT("bCombatMode")), CanSwap->FindPin(TEXT("A")));
        DGRBP::Connect(NotDef->GetReturnValuePin(), CanSwap->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrSwap = DGRBP::AddBranch(G, 1560, 0);
        DGRBP::Exec(ClrQ2, BrSwap);
        DGRBP::Connect(CanSwap->GetReturnValuePin(), BrSwap->GetConditionPin());

        UK2Node_CallFunction* ApplyIdle = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 1780, 0);
        DGRBP::Connect(InIdle, ApplyIdle->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrSwap, ApplyIdle, UEdGraphSchema_K2::PN_Then);
    }

    // --- Function: StopPukeSparks() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StopPukeSparks"), Entry);
        UK2Node_VariableGet* GetC = DGRBP::AddVarGet(G, TEXT("ActivePukeSparkComp"), 160, 140);
        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 340, 140);
        DGRBP::Connect(GetC->FindPin(TEXT("ActivePukeSparkComp")), ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(Entry, BrV);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrV->GetConditionPin());

        UK2Node_CallFunction* Deact = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("Deactivate"), 760, -40);
        DGRBP::Connect(GetC->FindPin(TEXT("ActivePukeSparkComp")), Deact->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Destr = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), 980, -40);
        DGRBP::Connect(GetC->FindPin(TEXT("ActivePukeSparkComp")), Destr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* ClrC = DGRBP::AddVarSet(G, TEXT("ActivePukeSparkComp"), 1220, -40);
        DGRBP::Exec(BrV, Deact, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Deact, Destr);
        DGRBP::Exec(Destr, ClrC);

        UK2Node_VariableSet* ClrSp = DGRBP::AddVarSet(G, TEXT("bPukeSparkSpawned"), 1480, 0);
        ClrSp->FindPin(TEXT("bPukeSparkSpawned"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrDl = DGRBP::AddVarSet(G, TEXT("PukeSparkDelay"), 1720, 0);
        ClrDl->FindPin(TEXT("PukeSparkDelay"))->DefaultValue = TEXT("-1.0");
        DGRBP::Exec(ClrC, ClrSp);
        DGRBP::Exec(BrV, ClrSp, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrSp, ClrDl);
    }

    // --- Function: SpawnPukeSparks() ---
    // Spawns counter-edge sparkles (DRG P_DiscoStarDust) matching original DGR NS_Firefly_Fam timing.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SpawnPukeSparks"), Entry);
        UK2Node_VariableSet* SetSp = DGRBP::AddVarSet(G, TEXT("bPukeSparkSpawned"), 220, 0);
        SetSp->FindPin(TEXT("bPukeSparkSpawned"))->DefaultValue = TEXT("true");
        DGRBP::Exec(Entry, SetSp);

        UK2Node_CallFunction* MkP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 440, 140);
        MkP->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/GameElements/Bar/DrinkEffects/P_DiscoStarDust.P_DiscoStarDust");
        UK2Node_CallFunction* ToR = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 680, 140);
        DGRBP::Connect(MkP->GetReturnValuePin(), ToR->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* Ld = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 940, 0);
        DGRBP::Connect(ToR->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
        DGRBP::Exec(SetSp, Ld);

        UK2Node_DynamicCast* CastPS = DGRBP::AddCast(G, UParticleSystem::StaticClass(), 1240, 0);
        DGRBP::Connect(Ld->GetReturnValuePin(), CastPS->GetCastSourcePin());
        DGRBP::Exec(Ld, CastPS);

        UK2Node_CallFunction* Sp = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAtLocation"), 1560, 0);
        DGRBP::Connect(CastPS->GetCastResultPin(), Sp->FindPin(TEXT("EmitterTemplate")));
        Sp->FindPin(TEXT("Location"))->DefaultValue = TEXT("2312.6,-764.0,-604.0");
        Sp->FindPin(TEXT("Scale"))->DefaultValue = TEXT("0.45,0.45,0.45");
        Sp->FindPin(TEXT("bAutoDestroy"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CastPS, Sp);

        UK2Node_VariableSet* SaveC = DGRBP::AddVarSet(G, TEXT("ActivePukeSparkComp"), 1920, 0);
        DGRBP::Connect(Sp->GetReturnValuePin(), SaveC->FindPin(TEXT("ActivePukeSparkComp")));
        DGRBP::Exec(Sp, SaveC);
    }

    // --- Function: FinishDefeatSequence() (Bugs #1 & #5) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("FinishDefeatSequence"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_GoBackroom"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
        UK2Node_VariableGet* GetPendingBackroom = DGRBP::AddVarGet(G, TEXT("bGoBackroomAfterDefeat"), 0, 140);
        UK2Node_VariableSet* SaveBackroom = DGRBP::AddLocalVarSet(G, G, TEXT("L_GoBackroom"), 100, 0);
        DGRBP::Connect(GetPendingBackroom->FindPin(TEXT("bGoBackroomAfterDefeat")), SaveBackroom->FindPin(TEXT("L_GoBackroom")));
        UK2Node_VariableSet* ClrDef = DGRBP::AddVarSet(G, TEXT("bDefeatSequenceActive"), 220, 0);
        ClrDef->FindPin(TEXT("bDefeatSequenceActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrRem = DGRBP::AddVarSet(G, TEXT("DefeatHoldRemaining"), 440, 0);
        ClrRem->FindPin(TEXT("DefeatHoldRemaining"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ClrPukRem = DGRBP::AddVarSet(G, TEXT("PukeHoldRemaining"), 550, 0);
        ClrPukRem->FindPin(TEXT("PukeHoldRemaining"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* ClrSpk = DGRBP::AddSelfCall(G, TEXT("StopPukeSparks"), 600, -140);
        UK2Node_VariableSet* ClrHRow = DGRBP::AddVarSet(G, TEXT("DefeatHoldClipRow"), 660, 0);
        ClrHRow->FindPin(TEXT("DefeatHoldClipRow"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrHld = DGRBP::AddVarSet(G, TEXT("bHoldLastFrame"), 880, 0);
        ClrHld->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrGoBk = DGRBP::AddVarSet(G, TEXT("bGoBackroomAfterDefeat"), 1100, 0);
        ClrGoBk->FindPin(TEXT("bGoBackroomAfterDefeat"))->DefaultValue = TEXT("false");
        UK2Node_IfThenElse* BrBk = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_GoBackroom"), 1160, 140)->FindPin(TEXT("L_GoBackroom")), BrBk->GetConditionPin());
        UK2Node_CallFunction* AdvBk = DGRBP::AddSelfCall(G, TEXT("AdvanceAfterPukeFinished"), 1580, -80);
        UK2Node_CallFunction* ExitCM = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1580, 100);
        ExitCM->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SaveBackroom); DGRBP::Exec(SaveBackroom, ClrDef); DGRBP::Exec(ClrDef, ClrRem); DGRBP::Exec(ClrRem, ClrPukRem); DGRBP::Exec(ClrPukRem, ClrSpk); DGRBP::Exec(ClrSpk, ClrHRow);
        DGRBP::Exec(ClrHRow, ClrHld); DGRBP::Exec(ClrHld, ClrGoBk); DGRBP::Exec(ClrGoBk, BrBk);
        DGRBP::Exec(BrBk, AdvBk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrBk, ExitCM, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: AdvanceCombatClipQueue() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AdvanceCombatClipQueue"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Next"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("None"));

        // 1) Defeat/Overkill sequence: after Puke finishes -> play DrunkHoldClipRow (looping) for DefeatHoldRemaining seconds, else FinishDefeatSequence()
        UK2Node_VariableGet* GetDefS = DGRBP::AddVarGet(G, TEXT("bDefeatSequenceActive"), 140, 140);
        UK2Node_IfThenElse* BrDef = DGRBP::AddBranch(G, 300, 0);
        DGRBP::Exec(Entry, BrDef);
        DGRBP::Connect(GetDefS->FindPin(TEXT("bDefeatSequenceActive")), BrDef->GetConditionPin());
        {
            UK2Node_CallFunction* StopSpkQ = DGRBP::AddSelfCall(G, TEXT("StopPukeSparks"), 460, -340);
            UK2Node_VariableSet* ClrPukQ = DGRBP::AddVarSet(G, TEXT("PukeHoldRemaining"), 680, -340);
            ClrPukQ->FindPin(TEXT("PukeHoldRemaining"))->DefaultValue = TEXT("0.0");
            UK2Node_VariableGet* GetHRow = DGRBP::AddVarGet(G, TEXT("DefeatHoldClipRow"), 460, -240);
            UK2Node_VariableGet* GetHRem = DGRBP::AddVarGet(G, TEXT("DefeatHoldRemaining"), 460, -180);
            UK2Node_CallFunction* HasHR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 640, -240);
            DGRBP::Connect(GetHRow->FindPin(TEXT("DefeatHoldClipRow")), HasHR->FindPin(TEXT("A")));
            HasHR->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
            UK2Node_CallFunction* RemGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 640, -180);
            DGRBP::Connect(GetHRem->FindPin(TEXT("DefeatHoldRemaining")), RemGt0->FindPin(TEXT("A")));
            RemGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* DoHold = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 820, -210);
            DGRBP::Connect(HasHR->GetReturnValuePin(), DoHold->FindPin(TEXT("A")));
            DGRBP::Connect(RemGt0->GetReturnValuePin(), DoHold->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrHold = DGRBP::AddBranch(G, 980, -220);
            DGRBP::Exec(BrDef, StopSpkQ, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(StopSpkQ, ClrPukQ);
            DGRBP::Exec(ClrPukQ, BrHold);
            DGRBP::Connect(DoHold->GetReturnValuePin(), BrHold->GetConditionPin());

            UK2Node_VariableSet* SaveHR = DGRBP::AddLocalVarSet(G, G, TEXT("L_Next"), 1200, -320);
            DGRBP::Connect(GetHRow->FindPin(TEXT("DefeatHoldClipRow")), SaveHR->FindPin(TEXT("L_Next")));
            UK2Node_VariableSet* ClrHR = DGRBP::AddVarSet(G, TEXT("DefeatHoldClipRow"), 1400, -320);
            ClrHR->FindPin(TEXT("DefeatHoldClipRow"))->DefaultValue = TEXT("None");
            UK2Node_CallFunction* AppHR = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 1620, -320);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Next"), 1460, -220)->FindPin(TEXT("L_Next")), AppHR->FindPin(TEXT("InRowName")));
            UK2Node_VariableSet* ForceLoop = DGRBP::AddVarSet(G, TEXT("bCurrentLooping"), 1860, -320);
            ForceLoop->FindPin(TEXT("bCurrentLooping"))->DefaultValue = TEXT("true");
            DGRBP::Exec(BrHold, SaveHR, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SaveHR, ClrHR); DGRBP::Exec(ClrHR, AppHR); DGRBP::Exec(AppHR, ForceLoop);

            UK2Node_CallFunction* FinDef = DGRBP::AddSelfCall(G, TEXT("FinishDefeatSequence"), 1200, -140);
            DGRBP::Exec(BrHold, FinDef, UEdGraphSchema_K2::PN_Else);
        }

        // 2) Legacy BackroomState == 1 (only if triggered without defeat sequence)
        UK2Node_VariableGet* GetBkSt = DGRBP::AddVarGet(G, TEXT("BackroomState"), 400, 140);
        UK2Node_CallFunction* IsPukeEnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 560, 140);
        DGRBP::Connect(GetBkSt->FindPin(TEXT("BackroomState")), IsPukeEnd->FindPin(TEXT("A")));
        IsPukeEnd->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_IfThenElse* BrBk = DGRBP::AddBranch(G, 720, 40);
        DGRBP::Exec(BrDef, BrBk, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsPukeEnd->GetReturnValuePin(), BrBk->GetConditionPin());
        UK2Node_CallFunction* AdvBk = DGRBP::AddSelfCall(G, TEXT("AdvanceAfterPukeFinished"), 960, 0);
        DGRBP::Exec(BrBk, AdvBk, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetEx = DGRBP::AddVarGet(G, TEXT("bExitCombatOnClipEnd"), 720, 220);
        UK2Node_IfThenElse* BrEx = DGRBP::AddBranch(G, 940, 120);
        DGRBP::Exec(BrBk, BrEx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetEx->FindPin(TEXT("bExitCombatOnClipEnd")), BrEx->GetConditionPin());
        UK2Node_VariableSet* ClrEx = DGRBP::AddVarSet(G, TEXT("bExitCombatOnClipEnd"), 1180, 60);
        ClrEx->FindPin(TEXT("bExitCombatOnClipEnd"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* ExitCM = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1400, 60);
        ExitCM->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrEx, ClrEx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrEx, ExitCM);

        // 3) 2-slot queue: shift QueuedClipRowName2 -> QueuedClipRowName on dequeue (supports Cheer -> Drink -> Result!)
        UK2Node_VariableGet* GetQ = DGRBP::AddVarGet(G, TEXT("QueuedClipRowName"), 940, 320);
        UK2Node_CallFunction* HasQ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 1120, 320);
        DGRBP::Connect(GetQ->FindPin(TEXT("QueuedClipRowName")), HasQ->FindPin(TEXT("A")));
        HasQ->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_IfThenElse* BrQ = DGRBP::AddBranch(G, 1300, 220);
        DGRBP::Exec(BrEx, BrQ, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(HasQ->GetReturnValuePin(), BrQ->GetConditionPin());

        UK2Node_VariableSet* SaveQ = DGRBP::AddLocalVarSet(G, G, TEXT("L_Next"), 1520, 180);
        DGRBP::Connect(GetQ->FindPin(TEXT("QueuedClipRowName")), SaveQ->FindPin(TEXT("L_Next")));
        UK2Node_VariableGet* GetQ2 = DGRBP::AddVarGet(G, TEXT("QueuedClipRowName2"), 1520, 280);
        UK2Node_VariableSet* ShiftQ = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName"), 1720, 180);
        DGRBP::Connect(GetQ2->FindPin(TEXT("QueuedClipRowName2")), ShiftQ->FindPin(TEXT("QueuedClipRowName")));
        UK2Node_VariableSet* ClrQ2 = DGRBP::AddVarSet(G, TEXT("QueuedClipRowName2"), 1940, 180);
        ClrQ2->FindPin(TEXT("QueuedClipRowName2"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* AppQ = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 2160, 180);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Next"), 2000, 280)->FindPin(TEXT("L_Next")), AppQ->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrQ, SaveQ, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SaveQ, ShiftQ); DGRBP::Exec(ShiftQ, ClrQ2); DGRBP::Exec(ClrQ2, AppQ);

        UK2Node_VariableGet* GetIdle = DGRBP::AddVarGet(G, TEXT("CurrentIdleRowName"), 1360, 420);
        UK2Node_CallFunction* BackIdle = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 1560, 340);
        DGRBP::Connect(GetIdle->FindPin(TEXT("CurrentIdleRowName")), BackIdle->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrQ, BackIdle, UEdGraphSchema_K2::PN_Else);
    }

    // --- OnRep_CurrentClipRowName ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_CurrentClipRowName"), Entry, OutErr);
        if (!G) return nullptr;
        UK2Node_VariableGet* GetLock = DGRBP::AddVarGet(G, TEXT("bApplyingClip"), 120, 120);
        UK2Node_IfThenElse* BrLock = DGRBP::AddBranch(G, 240, 0);
        DGRBP::Exec(Entry, BrLock);
        DGRBP::Connect(GetLock->FindPin(TEXT("bApplyingClip")), BrLock->GetConditionPin());

        // Guard: ignore replicated CurrentClipRowName if already playing that exact clip in combat mode
        // (prevents async replication from resetting AnimElapsed = 0 mid-clip on clients)
        UK2Node_VariableGet* GetRow = DGRBP::AddVarGet(G, TEXT("CurrentClipRowName"), 380, 120);
        UK2Node_VariableGet* GetLastApp = DGRBP::AddVarGet(G, TEXT("LastAppliedClipRowName"), 380, 190);
        UK2Node_VariableGet* GetCMRep = DGRBP::AddVarGet(G, TEXT("bCombatMode"), 380, 260);
        UK2Node_CallFunction* EqLast = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 540, 160);
        DGRBP::Connect(GetRow->FindPin(TEXT("CurrentClipRowName")), EqLast->FindPin(TEXT("A")));
        DGRBP::Connect(GetLastApp->FindPin(TEXT("LastAppliedClipRowName")), EqLast->FindPin(TEXT("B")));
        UK2Node_CallFunction* AlreadyPlaying = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 700, 200);
        DGRBP::Connect(GetCMRep->FindPin(TEXT("bCombatMode")), AlreadyPlaying->FindPin(TEXT("A")));
        DGRBP::Connect(EqLast->GetReturnValuePin(), AlreadyPlaying->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrDup = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(BrLock, BrDup, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(AlreadyPlaying->GetReturnValuePin(), BrDup->GetConditionPin());

        UK2Node_CallFunction* CallApply = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 960, 0);
        DGRBP::Connect(GetRow->FindPin(TEXT("CurrentClipRowName")), CallApply->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrDup, CallApply, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: PlayVoiceLine(InSound: USoundWave*, OptionalClipRow: FName) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PlayVoiceLine"), Entry);
        UEdGraphPin* InSoundPin = Entry->CreateUserDefinedPin(
            TEXT("InSound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, USoundWave::StaticClass()), EGPD_Output);
        UEdGraphPin* InClipPin = Entry->CreateUserDefinedPin(
            TEXT("OptionalClipRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        // Strictly guard combat SubUV clip switching: only apply OptionalClipRow when bCombatMode == true && OptionalClipRow != None
        UK2Node_VariableGet* GetCMPlay = DGRBP::AddVarGet(G, TEXT("bCombatMode"), 80, 160);
        UK2Node_CallFunction* NeNone = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 200, 220);
        DGRBP::Connect(InClipPin, NeNone->FindPin(TEXT("A")));
        NeNone->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* CanSwapClip = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 340, 160);
        DGRBP::Connect(GetCMPlay->FindPin(TEXT("bCombatMode")), CanSwapClip->FindPin(TEXT("A")));
        DGRBP::Connect(NeNone->GetReturnValuePin(), CanSwapClip->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrClip = DGRBP::AddBranch(G, 480, 0);
        DGRBP::Exec(Entry, BrClip);
        DGRBP::Connect(CanSwapClip->GetReturnValuePin(), BrClip->GetConditionPin());

        UK2Node_CallFunction* CallApply = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 680, -80);
        DGRBP::Connect(InClipPin, CallApply->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrClip, CallApply, UEdGraphSchema_K2::PN_Then);

        UK2Node_ExecutionSequence* AfterClip = DGRBP::AddSequence(G, 1, 980, 0);
        DGRBP::Exec(CallApply, AfterClip);
        DGRBP::Exec(BrClip, AfterClip, UEdGraphSchema_K2::PN_Else);

        // If IsValid(InSound) -> store LastVoiceDuration = USoundBase::GetDuration(InSound), VoiceAudio->SetSound(InSound), bIsSpeaking = true, VoiceAudio->Play(0)
        UK2Node_CallFunction* ValidSnd = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1180, 140);
        DGRBP::Connect(InSoundPin, ValidSnd->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSnd = DGRBP::AddBranch(G, 1360, 0);
        DGRBP::Exec(AfterClip, BrSnd, TEXT("then_0"));
        DGRBP::Connect(ValidSnd->GetReturnValuePin(), BrSnd->GetConditionPin());

        UK2Node_VariableSet* ClrDur = DGRBP::AddVarSet(G, TEXT("LastVoiceDuration"), 1600, 200);
        ClrDur->FindPin(TEXT("LastVoiceDuration"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(BrSnd, ClrDur, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetDur = DGRBP::AddVarGet(G, TEXT("Duration"), 1540, -140, USoundBase::StaticClass());
        DGRBP::Connect(InSoundPin, GetDur->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetDur = DGRBP::AddVarSet(G, TEXT("LastVoiceDuration"), 1620, 0);
        DGRBP::Connect(GetDur->FindPin(TEXT("Duration")), SetDur->FindPin(TEXT("LastVoiceDuration")));
        DGRBP::Exec(BrSnd, SetDur, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetAudio = DGRBP::AddVarGet(G, TEXT("VoiceAudio"), 1760, 140);
        UK2Node_CallFunction* SetSnd = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetSound"), 1880, 0);
        DGRBP::Connect(GetAudio->FindPin(TEXT("VoiceAudio")), SetSnd->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InSoundPin, SetSnd->FindPin(TEXT("NewSound")));
        DGRBP::Exec(SetDur, SetSnd);

        UK2Node_VariableSet* SetSpk = DGRBP::AddVarSet(G, TEXT("bIsSpeaking"), 2140, 0);
        SetSpk->FindPin(TEXT("bIsSpeaking"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetSnd, SetSpk);

        UK2Node_CallFunction* PlaySnd = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Play"), 2380, 0);
        DGRBP::Connect(GetAudio->FindPin(TEXT("VoiceAudio")), PlaySnd->FindPin(UEdGraphSchema_K2::PN_Self));
        PlaySnd->FindPin(TEXT("StartTime"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetSpk, PlaySnd);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- Function: PlayVoiceByPath(InAssetPath: FString, OptionalClipRow: FName) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PlayVoiceByPath"), Entry);
        UEdGraphPin* InPathPin = Entry->CreateUserDefinedPin(
            TEXT("InAssetPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* InClipPin = Entry->CreateUserDefinedPin(
            TEXT("OptionalClipRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 260, 140);
        DGRBP::Connect(InPathPin, MakeSoft->FindPin(TEXT("PathString")));
        UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 500, 140);
        DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadBlk = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 760, 0);
        DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadBlk->FindPin(TEXT("Asset")));
        DGRBP::Exec(Entry, LoadBlk);

        UK2Node_DynamicCast* CastSW = DGRBP::AddCast(G, USoundWave::StaticClass(), 1060, 0);
        DGRBP::Connect(LoadBlk->GetReturnValuePin(), CastSW->GetCastSourcePin());
        DGRBP::Exec(LoadBlk, CastSW);

        UK2Node_CallFunction* CallPlay = DGRBP::AddSelfCall(G, TEXT("PlayVoiceLine"), 1360, 0);
        DGRBP::Connect(CastSW->GetCastResultPin(), CallPlay->FindPin(TEXT("InSound")));
        DGRBP::Connect(InClipPin, CallPlay->FindPin(TEXT("OptionalClipRow")));
        DGRBP::Exec(CastSW, CallPlay);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- Function: ApplyChooserClip(InChooserRowName: FName) ---
    // Looks up InChooserRowName in DT_DGR_FamAnimChooser and applies ResultAsset clip (or DefaultIdleRowName fallback)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyChooserClip"), Entry);
        UEdGraphPin* InChooserPin = Entry->CreateUserDefinedPin(
            TEXT("InChooserRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_GetDataTableRow* GetChooserRow = DGRBP::AddGetDataTableRow(G, FamAnimChooserDT, 260, 0);
        DGRBP::Exec(Entry, GetChooserRow);
        DGRBP::Connect(InChooserPin, GetChooserRow->GetRowNamePin());

        UK2Node_BreakStruct* BreakChooser = DGRBP::AddBreakStruct(G, FamAnimChooserDT->RowStruct, 580, 140);
        DGRBP::Connect(GetChooserRow->GetResultPin(), BreakChooser->FindPin(FamAnimChooserDT->RowStruct->GetFName()));

        UK2Node_CallFunction* ToClipName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 860, 140);
        DGRBP::Connect(DGRBP::FindStructPin(BreakChooser, TEXT("ResultAsset")), ToClipName->FindPin(TEXT("InString")));

        UK2Node_CallFunction* CallApplyFound = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 1140, 0);
        DGRBP::Connect(ToClipName->GetReturnValuePin(), CallApplyFound->FindPin(TEXT("InRowName")));
        DGRBP::Exec(GetChooserRow, CallApplyFound);

        UK2Node_VariableGet* GetDef = DGRBP::AddVarGet(G, TEXT("DefaultIdleRowName"), 860, 280);
        UK2Node_CallFunction* CallApplyFallback = DGRBP::AddSelfCall(G, TEXT("ApplyClipByRowName"), 1140, 220);
        DGRBP::Connect(GetDef->FindPin(TEXT("DefaultIdleRowName")), CallApplyFallback->FindPin(TEXT("InRowName")));
        DGRBP::Exec(GetChooserRow, CallApplyFallback, GetChooserRow->GetRowNotFoundPin()->PinName);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // --- EventGraph ---
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    // Custom Event: Multicast_PlayVoiceLine
    UK2Node_CustomEvent* EvMcVoice = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_PlayVoiceLine"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 1200);
    UEdGraphPin* McSoundPin = DGRBP::AddCustomEventParam(
        EvMcVoice, TEXT("InSound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, USoundWave::StaticClass()));
    UEdGraphPin* McClipPin = DGRBP::AddCustomEventParam(
        EvMcVoice, TEXT("OptionalClipRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    {
        UK2Node_CallFunction* CallPlay = DGRBP::AddSelfCall(EG, TEXT("PlayVoiceLine"), 340, 1200);
        DGRBP::Connect(McSoundPin, CallPlay->FindPin(TEXT("InSound")));
        DGRBP::Connect(McClipPin, CallPlay->FindPin(TEXT("OptionalClipRow")));
        DGRBP::Exec(EvMcVoice, CallPlay);
    }

    // Custom Event: HandleVoiceEnvelope(PlayingSoundWave, EnvelopeValue)
    UK2Node_CustomEvent* EvEnv = DGRBP::AddCustomEvent(EG, TEXT("HandleVoiceEnvelope"), 0, 0, 620);
    DGRBP::AddCustomEventParam(
        EvEnv, TEXT("PlayingSoundWave"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, USoundWave::StaticClass()));
    UEdGraphPin* EnvValPin = DGRBP::AddCustomEventParam(
        EvEnv, TEXT("EnvelopeValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
    {
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(EG, TEXT("LastEnvelopeValue"), 300, 620);
        DGRBP::Connect(EnvValPin, SetLast->FindPin(TEXT("LastEnvelopeValue")));
        DGRBP::Exec(EvEnv, SetLast);

        // Track EnvelopeCallbackCount++ and PeakEnvelopeValue = Max(PeakEnvelopeValue, EnvelopeValue)
        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(EG, TEXT("EnvelopeCallbackCount"), 320, 740);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 480, 740);
        DGRBP::Connect(GetCnt->FindPin(TEXT("EnvelopeCallbackCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(EG, TEXT("EnvelopeCallbackCount"), 520, 620);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("EnvelopeCallbackCount")));
        DGRBP::Exec(SetLast, SetCnt);

        UK2Node_VariableGet* GetPeak = DGRBP::AddVarGet(EG, TEXT("PeakEnvelopeValue"), 580, 820);
        UK2Node_CallFunction* MaxPeak = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 740, 820);
        DGRBP::Connect(GetPeak->FindPin(TEXT("PeakEnvelopeValue")), MaxPeak->FindPin(TEXT("A")));
        DGRBP::Connect(EnvValPin, MaxPeak->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetPeak = DGRBP::AddVarSet(EG, TEXT("PeakEnvelopeValue"), 760, 620);
        DGRBP::Connect(MaxPeak->GetReturnValuePin(), SetPeak->FindPin(TEXT("PeakEnvelopeValue")));
        DGRBP::Exec(SetCnt, SetPeak);

        // >= 0.015 -> 2 (Large), >= 0.0015 -> 1 (Small), else 0 (Closed) — calibrated for SpeakDwarf + SpeakAttenation @ VolumeMultiplier=1.0
        UK2Node_CallFunction* GeLarge = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 980, 740);
        DGRBP::Connect(EnvValPin, GeLarge->FindPin(TEXT("A")));
        GeLarge->FindPin(TEXT("B"))->DefaultValue = TEXT("0.015");
        UK2Node_IfThenElse* BrLarge = DGRBP::AddBranch(EG, 1180, 620);
        DGRBP::Exec(SetPeak, BrLarge);
        DGRBP::Connect(GeLarge->GetReturnValuePin(), BrLarge->GetConditionPin());

        UK2Node_VariableSet* SetLarge = DGRBP::AddVarSet(EG, TEXT("CurrentMouthState"), 1440, 560);
        SetLarge->FindPin(TEXT("CurrentMouthState"))->DefaultValue = TEXT("2");
        DGRBP::Exec(BrLarge, SetLarge, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GeSmall = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 1420, 820);
        DGRBP::Connect(EnvValPin, GeSmall->FindPin(TEXT("A")));
        GeSmall->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0015");
        UK2Node_IfThenElse* BrSmall = DGRBP::AddBranch(EG, 1640, 720);
        DGRBP::Exec(BrLarge, BrSmall, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GeSmall->GetReturnValuePin(), BrSmall->GetConditionPin());

        UK2Node_VariableSet* SetSmall = DGRBP::AddVarSet(EG, TEXT("CurrentMouthState"), 1880, 680);
        SetSmall->FindPin(TEXT("CurrentMouthState"))->DefaultValue = TEXT("1");
        DGRBP::Exec(BrSmall, SetSmall, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetClosed = DGRBP::AddVarSet(EG, TEXT("CurrentMouthState"), 1880, 840);
        SetClosed->FindPin(TEXT("CurrentMouthState"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrSmall, SetClosed, UEdGraphSchema_K2::PN_Else);
    }

    // Custom Event: HandleVoiceFinished()
    UK2Node_CustomEvent* EvFin = DGRBP::AddCustomEvent(EG, TEXT("HandleVoiceFinished"), 0, 0, 980);
    {
        UK2Node_VariableSet* SetSpk = DGRBP::AddVarSet(EG, TEXT("bIsSpeaking"), 280, 980);
        SetSpk->FindPin(TEXT("bIsSpeaking"))->DefaultValue = TEXT("false");
        DGRBP::Exec(EvFin, SetSpk);

        UK2Node_VariableSet* SetMS = DGRBP::AddVarSet(EG, TEXT("CurrentMouthState"), 500, 980);
        SetMS->FindPin(TEXT("CurrentMouthState"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetSpk, SetMS);

        UK2Node_VariableSet* SetEnv = DGRBP::AddVarSet(EG, TEXT("LastEnvelopeValue"), 740, 980);
        SetEnv->FindPin(TEXT("LastEnvelopeValue"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetMS, SetEnv);

        // Return to standing pose when voice finishes outside combat
        UK2Node_VariableGet* GetCMFin = DGRBP::AddVarGet(EG, TEXT("bCombatMode"), 960, 1080);
        UK2Node_IfThenElse* BrCMFin = DGRBP::AddBranch(EG, 1140, 980);
        DGRBP::Exec(SetEnv, BrCMFin);
        DGRBP::Connect(GetCMFin->FindPin(TEXT("bCombatMode")), BrCMFin->GetConditionPin());
        UK2Node_CallFunction* CallStandFin = DGRBP::AddSelfCall(EG, TEXT("ApplyStandingPose"), 1380, 1040);
        DGRBP::Exec(BrCMFin, CallStandFin, UEdGraphSchema_K2::PN_Else);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // ReceiveBeginPlay: CreateMID, set Brightness<=0.95, SoundClassOverride, bind Envelope/Finished, ApplyClipByRowName
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);

        UK2Node_VariableGet* GetMesh = DGRBP::AddVarGet(EG, TEXT("BillboardMesh"), 220, 120);
        UK2Node_CallFunction* CreateMID = DGRBP::AddCall(EG, UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), 380, 0);
        DGRBP::Connect(GetMesh->FindPin(TEXT("BillboardMesh")), CreateMID->FindPin(UEdGraphSchema_K2::PN_Self));
        CreateMID->FindPin(TEXT("ElementIndex"))->DefaultValue = TEXT("0");
        CreateMID->FindPin(TEXT("SourceMaterial"))->DefaultObject = SubUVMat;
        DGRBP::Exec(BeginPlay, CreateMID);

        UK2Node_VariableSet* SetMID = DGRBP::AddVarSet(EG, TEXT("BillboardMID"), 720, 0);
        DGRBP::Connect(CreateMID->GetReturnValuePin(), SetMID->FindPin(TEXT("BillboardMID")));
        DGRBP::Exec(CreateMID, SetMID);

        // Set Brightness (clamped <= 0.95)
        UK2Node_VariableGet* GetBr = DGRBP::AddVarGet(EG, TEXT("Brightness"), 940, 140);
        UK2Node_CallFunction* ClampBr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1080, 140);
        DGRBP::Connect(GetBr->FindPin(TEXT("Brightness")), ClampBr->FindPin(TEXT("Value")));
        ClampBr->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampBr->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.95");

        UK2Node_CallFunction* SetBrParam = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 1020, 0);
        DGRBP::Connect(CreateMID->GetReturnValuePin(), SetBrParam->FindPin(UEdGraphSchema_K2::PN_Self));
        SetBrParam->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Brightness");
        DGRBP::Connect(ClampBr->GetReturnValuePin(), SetBrParam->FindPin(TEXT("Value")));
        DGRBP::Exec(SetMID, SetBrParam);

        UK2Node_VariableGet* GetAudio = DGRBP::AddVarGet(EG, TEXT("VoiceAudio"), 1540, 240);

        // Bind OnAudioSingleEnvelopeValue -> HandleVoiceEnvelope
        UK2Node_CreateDelegate* DelEnv = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 2040, -140);
        DelEnv->SelectedFunctionName = TEXT("HandleVoiceEnvelope");
        DelEnv->AllocateDefaultPins();
        UK2Node_AddDelegate* BindEnv = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 2240, 0);
        BindEnv->SetFromProperty(UAudioComponent::StaticClass()->FindPropertyByName(TEXT("OnAudioSingleEnvelopeValue")),
                                 false, UAudioComponent::StaticClass());
        BindEnv->AllocateDefaultPins();
        DGRBP::Connect(GetAudio->FindPin(TEXT("VoiceAudio")), BindEnv->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelEnv->GetDelegateOutPin(), BindEnv->GetDelegatePin());
        DGRBP::Exec(SetBrParam, BindEnv);

        // Bind OnAudioFinished -> HandleVoiceFinished
        UK2Node_CreateDelegate* DelFin = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 2500, -140);
        DelFin->SelectedFunctionName = TEXT("HandleVoiceFinished");
        DelFin->AllocateDefaultPins();
        UK2Node_AddDelegate* BindFin = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 2700, 0);
        BindFin->SetFromProperty(UAudioComponent::StaticClass()->FindPropertyByName(TEXT("OnAudioFinished")),
                                 false, UAudioComponent::StaticClass());
        BindFin->AllocateDefaultPins();
        DGRBP::Connect(GetAudio->FindPin(TEXT("VoiceAudio")), BindFin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelFin->GetDelegateOutPin(), BindFin->GetDelegatePin());
        DGRBP::Exec(BindEnv, BindFin);

        // Place VfxWorldPivot in absolute world space directly in front of the seated dwarf (Bug #3)
        UK2Node_VariableGet* GetVfxPiv = DGRBP::AddVarGet(EG, TEXT("VfxWorldPivot"), 2860, 260);
        UK2Node_CallFunction* SetAbs = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetAbsolute"), 2900, 180);
        DGRBP::Connect(GetVfxPiv->FindPin(TEXT("VfxWorldPivot")), SetAbs->FindPin(UEdGraphSchema_K2::PN_Self));
        SetAbs->FindPin(TEXT("bNewAbsoluteLocation"))->DefaultValue = TEXT("true");
        SetAbs->FindPin(TEXT("bNewAbsoluteRotation"))->DefaultValue = TEXT("true");
        SetAbs->FindPin(TEXT("bNewAbsoluteScale"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BindFin, SetAbs);
        UK2Node_CallFunction* SetPivLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), 3080, 180);
        DGRBP::Connect(GetVfxPiv->FindPin(TEXT("VfxWorldPivot")), SetPivLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        SetPivLoc->FindPin(TEXT("NewLocation"))->DefaultValue = TEXT("2312.6,-632.0,-568.0");
        SetPivLoc->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetPivLoc->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetAbs, SetPivLoc);

        // Sync initial pose: standing T_FAM_STAND outside combat, SubUV clip if already in combat (Late Join)
        UK2Node_VariableGet* GetVfxPlane = DGRBP::AddVarGet(EG, TEXT("VfxOverlayPlane"), 2860, 120);
        UK2Node_CallFunction* CreateVfxMID = DGRBP::AddCall(EG, UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), 2900, 0);
        DGRBP::Connect(GetVfxPlane->FindPin(TEXT("VfxOverlayPlane")), CreateVfxMID->FindPin(UEdGraphSchema_K2::PN_Self));
        CreateVfxMID->FindPin(TEXT("ElementIndex"))->DefaultValue = TEXT("0");
        CreateVfxMID->FindPin(TEXT("SourceMaterial"))->DefaultObject = SubUVMat;
        DGRBP::Exec(SetPivLoc, CreateVfxMID);
        UK2Node_VariableSet* SetVfxMID = DGRBP::AddVarSet(EG, TEXT("VfxOverlayMID"), 3040, 0);
        DGRBP::Connect(CreateVfxMID->GetReturnValuePin(), SetVfxMID->FindPin(TEXT("VfxOverlayMID")));
        DGRBP::Exec(CreateVfxMID, SetVfxMID);
        UK2Node_CallFunction* SetVfxBr = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3160, 0);
        DGRBP::Connect(CreateVfxMID->GetReturnValuePin(), SetVfxBr->FindPin(UEdGraphSchema_K2::PN_Self));
        SetVfxBr->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Brightness");
        SetVfxBr->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.95");
        DGRBP::Exec(SetVfxMID, SetVfxBr);
        UK2Node_CallFunction* SetVfxM0 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3280, 0);
        DGRBP::Connect(CreateVfxMID->GetReturnValuePin(), SetVfxM0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetVfxM0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthEnable");
        SetVfxM0->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetVfxBr, SetVfxM0);

        UK2Node_CallFunction* CallInitMode = DGRBP::AddSelfCall(EG, TEXT("OnRep_bCombatMode"), 3420, 0);
        DGRBP::Exec(SetVfxM0, CallInitMode);

        UK2Node_CallFunction* PrintInit = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] BP_DGR_FemmeBillboard initialized"), 3680, 0, false);
        DGRBP::Exec(CallInitMode, PrintInit);
    }

    // ReceiveTick(DeltaSeconds): 1) Local Yaw billboard to camera, 2) Advance SubUV frame, 3) Update lipsync overlay
    {
        UK2Node_Event* Tick = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, -520);
        UEdGraphPin* DeltaPin = Tick->FindPin(TEXT("DeltaSeconds"));

        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(EG, 5, 240, -520);
        DGRBP::Exec(Tick, Seq);

        // --- Branch 0: Local Yaw toward GetPlayerCameraManager(0) ---
        {
            UK2Node_CallFunction* GetCam = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"), 480, -760);
            GetCam->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* ValidCam = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 720, -760);
            DGRBP::Connect(GetCam->GetReturnValuePin(), ValidCam->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrCam = DGRBP::AddBranch(EG, 920, -840);
            DGRBP::Exec(Seq, BrCam, TEXT("then_0"));
            DGRBP::Connect(ValidCam->GetReturnValuePin(), BrCam->GetConditionPin());

            UK2Node_CallFunction* MyLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 1120, -700);
            UK2Node_CallFunction* CamLoc = DGRBP::AddCall(EG, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"), 1120, -600);
            DGRBP::Connect(GetCam->GetReturnValuePin(), CamLoc->FindPin(UEdGraphSchema_K2::PN_Self));

            UK2Node_CallFunction* LookAt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), 1380, -660);
            DGRBP::Connect(MyLoc->GetReturnValuePin(), LookAt->FindPin(TEXT("Start")));
            DGRBP::Connect(CamLoc->GetReturnValuePin(), LookAt->FindPin(TEXT("Target")));

            UK2Node_CallFunction* BrkRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BreakRotator"), 1620, -660);
            DGRBP::Connect(LookAt->GetReturnValuePin(), BrkRot->FindPin(TEXT("InRot")));

            UK2Node_CallFunction* MkRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 1840, -660);
            DGRBP::Connect(BrkRot->FindPin(TEXT("Yaw")), MkRot->FindPin(TEXT("Yaw")));

            UK2Node_CallFunction* SetRot = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_SetActorRotation"), 2080, -840);
            DGRBP::Connect(MkRot->GetReturnValuePin(), SetRot->FindPin(TEXT("NewRotation")));
            DGRBP::Exec(BrCam, SetRot, UEdGraphSchema_K2::PN_Then);

            // Also orient VfxWorldPivot toward local camera (every dwarf sees trick cut-in face-on!)
            UK2Node_VariableGet* GPivT = DGRBP::AddVarGet(EG, TEXT("VfxWorldPivot"), 2320, -700);
            UK2Node_CallFunction* PivLoc = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_GetComponentLocation"), 2460, -700);
            DGRBP::Connect(GPivT->FindPin(TEXT("VfxWorldPivot")), PivLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* PivLook = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), 2680, -680);
            DGRBP::Connect(PivLoc->GetReturnValuePin(), PivLook->FindPin(TEXT("Start")));
            DGRBP::Connect(CamLoc->GetReturnValuePin(), PivLook->FindPin(TEXT("Target")));
            UK2Node_CallFunction* PivBrk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BreakRotator"), 2880, -680);
            DGRBP::Connect(PivLook->GetReturnValuePin(), PivBrk->FindPin(TEXT("InRot")));
            UK2Node_CallFunction* PivMk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 3080, -680);
            DGRBP::Connect(PivBrk->FindPin(TEXT("Yaw")), PivMk->FindPin(TEXT("Yaw")));
            UK2Node_CallFunction* SetPivRot = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetWorldRotation"), 3300, -840);
            DGRBP::Connect(GPivT->FindPin(TEXT("VfxWorldPivot")), SetPivRot->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(PivMk->GetReturnValuePin(), SetPivRot->FindPin(TEXT("NewRotation")));
            SetPivRot->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
            SetPivRot->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetRot, SetPivRot);
        }

        // --- Branch 1: Advance SubUV frame (only when TotalFrames > 1; standing pose has TotalFrames == 1) ---
        {
            UK2Node_VariableGet* GetTotGuard = DGRBP::AddVarGet(EG, TEXT("TotalFrames"), 300, -420);
            UK2Node_CallFunction* GtOne = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 440, -420);
            DGRBP::Connect(GetTotGuard->FindPin(TEXT("TotalFrames")), GtOne->FindPin(TEXT("A")));
            GtOne->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_IfThenElse* BrAnim = DGRBP::AddBranch(EG, 620, -520);
            DGRBP::Exec(Seq, BrAnim, TEXT("then_1"));
            DGRBP::Connect(GtOne->GetReturnValuePin(), BrAnim->GetConditionPin());

            UK2Node_VariableGet* GetEl = DGRBP::AddVarGet(EG, TEXT("AnimElapsed"), 480, -340);
            UK2Node_CallFunction* AddEl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 640, -340);
            DGRBP::Connect(GetEl->FindPin(TEXT("AnimElapsed")), AddEl->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, AddEl->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetEl = DGRBP::AddVarSet(EG, TEXT("AnimElapsed"), 840, -520);
            DGRBP::Connect(AddEl->GetReturnValuePin(), SetEl->FindPin(TEXT("AnimElapsed")));
            DGRBP::Exec(BrAnim, SetEl, UEdGraphSchema_K2::PN_Then);

            // Spawn under-counter puke sparks once AnimElapsed reaches PukeSparkDelay (0.96s normal / 4.5s overkill)
            UK2Node_VariableGet* GetDefSp = DGRBP::AddVarGet(EG, TEXT("bDefeatSequenceActive"), 820, -1240);
            UK2Node_VariableGet* GetSpDone = DGRBP::AddVarGet(EG, TEXT("bPukeSparkSpawned"), 820, -1180);
            UK2Node_VariableGet* GetSpDel = DGRBP::AddVarGet(EG, TEXT("PukeSparkDelay"), 820, -1120);
            UK2Node_CallFunction* NotSpDone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 980, -1180);
            DGRBP::Connect(GetSpDone->FindPin(TEXT("bPukeSparkSpawned")), NotSpDone->FindPin(TEXT("A")));
            UK2Node_CallFunction* DelGe0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 980, -1120);
            DGRBP::Connect(GetSpDel->FindPin(TEXT("PukeSparkDelay")), DelGe0->FindPin(TEXT("A")));
            DelGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* ElGeSp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 980, -1060);
            DGRBP::Connect(GetEl->FindPin(TEXT("AnimElapsed")), ElGeSp->FindPin(TEXT("A")));
            DGRBP::Connect(GetSpDel->FindPin(TEXT("PukeSparkDelay")), ElGeSp->FindPin(TEXT("B")));
            UK2Node_CallFunction* SpA1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1160, -1200);
            DGRBP::Connect(GetDefSp->FindPin(TEXT("bDefeatSequenceActive")), SpA1->FindPin(TEXT("A")));
            DGRBP::Connect(NotSpDone->GetReturnValuePin(), SpA1->FindPin(TEXT("B")));
            UK2Node_CallFunction* SpA2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1160, -1100);
            DGRBP::Connect(DelGe0->GetReturnValuePin(), SpA2->FindPin(TEXT("A")));
            DGRBP::Connect(ElGeSp->GetReturnValuePin(), SpA2->FindPin(TEXT("B")));
            UK2Node_CallFunction* SpFire = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, -1150);
            DGRBP::Connect(SpA1->GetReturnValuePin(), SpFire->FindPin(TEXT("A")));
            DGRBP::Connect(SpA2->GetReturnValuePin(), SpFire->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrSpFire = DGRBP::AddBranch(EG, 1480, -1150);
            DGRBP::Exec(SetEl, BrSpFire);
            DGRBP::Connect(SpFire->GetReturnValuePin(), BrSpFire->GetConditionPin());
            UK2Node_CallFunction* CallSpFire = DGRBP::AddSelfCall(EG, TEXT("SpawnPukeSparks"), 1680, -1180);
            DGRBP::Exec(BrSpFire, CallSpFire, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetFPS = DGRBP::AddVarGet(EG, TEXT("CurrentFPS"), 1020, -380);
            UK2Node_CallFunction* MulFPS = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1180, -400);
            DGRBP::Connect(DGRDanceTiming::FrameTime(EG,GetEl->FindPin(TEXT("AnimElapsed"))), MulFPS->FindPin(TEXT("A")));
            DGRBP::Connect(GetFPS->FindPin(TEXT("CurrentFPS")), MulFPS->FindPin(TEXT("B")));
            UK2Node_CallFunction* RawFr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 1380, -400);
            DGRBP::Connect(MulFPS->GetReturnValuePin(), RawFr->FindPin(TEXT("A")));

            UK2Node_VariableGet* GetTot = DGRBP::AddVarGet(EG, TEXT("TotalFrames"), 1380, -300);
            UK2Node_CallFunction* SafeTot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Max"), 1560, -300);
            DGRBP::Connect(GetTot->FindPin(TEXT("TotalFrames")), SafeTot->FindPin(TEXT("A")));
            SafeTot->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

            UK2Node_VariableGet* GetLoop = DGRBP::AddVarGet(EG, TEXT("bCurrentLooping"), 1560, -420);
            UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(EG, 1740, -520);
            DGRBP::Exec(CallSpFire, BrLoop);
            DGRBP::Exec(BrSpFire, BrLoop, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(GetLoop->FindPin(TEXT("bCurrentLooping")), BrLoop->GetConditionPin());

            // Looping: CurrentFrameIdx = RawFr % SafeTot (+ defeat hold countdown + living idle blink)
            UK2Node_CallFunction* ModFr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 1940, -420);
            DGRBP::Connect(RawFr->GetReturnValuePin(), ModFr->FindPin(TEXT("A")));
            DGRBP::Connect(SafeTot->GetReturnValuePin(), ModFr->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetFrLoop = DGRBP::AddVarSet(EG, TEXT("CurrentFrameIdx"), 2160, -560);
            DGRBP::Connect(ModFr->GetReturnValuePin(), SetFrLoop->FindPin(TEXT("CurrentFrameIdx")));
            DGRBP::Exec(BrLoop, SetFrLoop, UEdGraphSchema_K2::PN_Then);

            // Defeat hold countdown while looping drunk/win hold clip
            UK2Node_VariableGet* GetDefTk = DGRBP::AddVarGet(EG, TEXT("bDefeatSequenceActive"), 2120, -680);
            UK2Node_VariableGet* GetRemTk = DGRBP::AddVarGet(EG, TEXT("DefeatHoldRemaining"), 2120, -620);
            UK2Node_CallFunction* RemPosTk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2260, -620);
            DGRBP::Connect(GetRemTk->FindPin(TEXT("DefeatHoldRemaining")), RemPosTk->FindPin(TEXT("A")));
            RemPosTk->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* DefTickOn = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2380, -650);
            DGRBP::Connect(GetDefTk->FindPin(TEXT("bDefeatSequenceActive")), DefTickOn->FindPin(TEXT("A")));
            DGRBP::Connect(RemPosTk->GetReturnValuePin(), DefTickOn->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrDefTk = DGRBP::AddBranch(EG, 2380, -560);
            UEdGraphPin* CycleEnd = DGRPlaybackTiming::CycleBoundary(EG, DeltaPin, 4400, -2400);
            UEdGraphPin* FinalHeld = DGRPlaybackTiming::IsHeldFinalClip(EG, 5100, -2400);
            auto* GetIdleTk = DGRBP::AddVarGet(EG, TEXT("CurrentIdleRowName"), 2200, -1000);
            auto* GetCurrentTk = DGRBP::AddVarGet(EG, TEXT("CurrentClipRowName"), 2200, -940);
            auto* DifferentIdle = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 2400, -1000);
            DGRBP::Connect(GetCurrentTk->FindPin(TEXT("CurrentClipRowName")), DifferentIdle->FindPin(TEXT("A")));
            DGRBP::Connect(GetIdleTk->FindPin(TEXT("CurrentIdleRowName")), DifferentIdle->FindPin(TEXT("B")));
            auto* NotHeld = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2400, -900);
            DGRBP::Connect(FinalHeld, NotHeld->FindPin(TEXT("A")));
            auto* NotDefeat = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2400, -800);
            DGRBP::Connect(GetDefTk->FindPin(TEXT("bDefeatSequenceActive")), NotDefeat->FindPin(TEXT("A")));
            auto AndTk = [&](UEdGraphPin* A, UEdGraphPin* B, int32 Y) {
                auto* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2600, Y);
                DGRBP::Connect(A, N->FindPin(TEXT("A"))); DGRBP::Connect(B, N->FindPin(TEXT("B")));
                return N->GetReturnValuePin();
            };
            UEdGraphPin* MinReactOk = DGRPlaybackTiming::ReactionMinDurationSatisfied(EG, 5100, -1700);
            auto* EndReaction = DGRBP::AddBranch(EG, 2800, -1000);
            DGRBP::Connect(AndTk(AndTk(AndTk(CycleEnd, MinReactOk, -1260), DifferentIdle->GetReturnValuePin(), -1200),
                                AndTk(NotHeld->GetReturnValuePin(), NotDefeat->GetReturnValuePin(), -1100), -1300), EndReaction->GetConditionPin());
            DGRBP::Exec(SetFrLoop, EndReaction);
            DGRBP::Exec(EndReaction, BrDefTk, UEdGraphSchema_K2::PN_Else);
            auto* FinishReaction = DGRBP::AddSelfCall(EG, TEXT("AdvanceCombatClipQueue"), 3000, -1000);
            DGRBP::Exec(EndReaction, FinishReaction, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(GetDefTk->FindPin(TEXT("bDefeatSequenceActive")), BrDefTk->GetConditionPin());

            // Looping defeat branch: if PukeHoldRemaining > 0 (e.g. looping Puke_04), count down PukeHoldRemaining -> AdvanceCombatClipQueue();
            // otherwise count down DefeatHoldRemaining (Idle_A_03) -> FinishDefeatSequence().
            UK2Node_VariableGet* GetPukRemL = DGRBP::AddVarGet(EG, TEXT("PukeHoldRemaining"), 2460, -900);
            UK2Node_CallFunction* PukRemGt0L = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2620, -900);
            DGRBP::Connect(GetPukRemL->FindPin(TEXT("PukeHoldRemaining")), PukRemGt0L->FindPin(TEXT("A")));
            PukRemGt0L->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_IfThenElse* BrPukLp = DGRBP::AddBranch(EG, 2760, -880);
            DGRBP::Exec(BrDefTk, BrPukLp, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(PukRemGt0L->GetReturnValuePin(), BrPukLp->GetConditionPin());

            UK2Node_CallFunction* SubPukL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2920, -980);
            DGRBP::Connect(GetPukRemL->FindPin(TEXT("PukeHoldRemaining")), SubPukL->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, SubPukL->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetPukRemL = DGRBP::AddVarSet(EG, TEXT("PukeHoldRemaining"), 3060, -940);
            DGRBP::Connect(SubPukL->GetReturnValuePin(), SetPukRemL->FindPin(TEXT("PukeHoldRemaining")));
            UK2Node_CallFunction* PukDoneL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 3240, -980);
            DGRBP::Connect(GetPukRemL->FindPin(TEXT("PukeHoldRemaining")), PukDoneL->FindPin(TEXT("A")));
            PukDoneL->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_IfThenElse* BrPukDoneL = DGRBP::AddBranch(EG, 3360, -940);
            DGRBP::Connect(PukDoneL->GetReturnValuePin(), BrPukDoneL->GetConditionPin());
            UK2Node_CallFunction* AdvPukL = DGRBP::AddSelfCall(EG, TEXT("AdvanceCombatClipQueue"), 3560, -980);
            DGRBP::Exec(BrPukLp, SetPukRemL, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetPukRemL, BrPukDoneL);
            DGRBP::Exec(BrPukDoneL, AdvPukL, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* SubRem = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2560, -700);
            DGRBP::Connect(GetRemTk->FindPin(TEXT("DefeatHoldRemaining")), SubRem->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, SubRem->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetRemTk = DGRBP::AddVarSet(EG, TEXT("DefeatHoldRemaining"), 2640, -620);
            DGRBP::Connect(SubRem->GetReturnValuePin(), SetRemTk->FindPin(TEXT("DefeatHoldRemaining")));
            UK2Node_CallFunction* RemDone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 2800, -700);
            DGRBP::Connect(GetRemTk->FindPin(TEXT("DefeatHoldRemaining")), RemDone->FindPin(TEXT("A")));
            RemDone->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_IfThenElse* BrRemDone = DGRBP::AddBranch(EG, 2860, -620);
            auto* FinishHold = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2800, -780);
            DGRBP::Connect(RemDone->GetReturnValuePin(), FinishHold->FindPin(TEXT("A")));
            DGRBP::Connect(CycleEnd, FinishHold->FindPin(TEXT("B")));
            DGRBP::Connect(FinishHold->GetReturnValuePin(), BrRemDone->GetConditionPin());
            UK2Node_CallFunction* CallFinD = DGRBP::AddSelfCall(EG, TEXT("FinishDefeatSequence"), 3060, -680);
            DGRBP::Exec(BrPukLp, SetRemTk, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetRemTk, BrRemDone);
            DGRBP::Exec(BrRemDone, CallFinD, UEdGraphSchema_K2::PN_Then);

            // Living idle blink: when in Idle_A_00 (not defeat), every 4.2s blink once (DA_FamAnim_STANDBY_A_TYPEA_MABATAKI)
            UK2Node_VariableGet* GetCMBl = DGRBP::AddVarGet(EG, TEXT("bCombatMode"), 2400, -490);
            UK2Node_VariableGet* GetCurBl = DGRBP::AddVarGet(EG, TEXT("CurrentClipRowName"), 2400, -430);
            UK2Node_CallFunction* IsIdleA0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), 2560, -430);
            DGRBP::Connect(GetCurBl->FindPin(TEXT("CurrentClipRowName")), IsIdleA0->FindPin(TEXT("A")));
            IsIdleA0->FindPin(TEXT("B"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_00");
            UK2Node_CallFunction* CanBlink = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2720, -460);
            DGRBP::Connect(GetCMBl->FindPin(TEXT("bCombatMode")), CanBlink->FindPin(TEXT("A")));
            DGRBP::Connect(IsIdleA0->GetReturnValuePin(), CanBlink->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrCanBl = DGRBP::AddBranch(EG, 2600, -520);
            DGRBP::Exec(BrDefTk, BrCanBl, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(CanBlink->GetReturnValuePin(), BrCanBl->GetConditionPin());

            UK2Node_VariableGet* GBlT = DGRBP::AddVarGet(EG, TEXT("IdleBlinkTimer"), 2740, -400);
            UK2Node_CallFunction* AddBlT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 2860, -400);
            DGRBP::Connect(GBlT->FindPin(TEXT("IdleBlinkTimer")), AddBlT->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, AddBlT->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetBlT = DGRBP::AddVarSet(EG, TEXT("IdleBlinkTimer"), 2880, -480);
            DGRBP::Connect(AddBlT->GetReturnValuePin(), SetBlT->FindPin(TEXT("IdleBlinkTimer")));
            UK2Node_CallFunction* BlGe = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 3020, -400);
            DGRBP::Connect(GBlT->FindPin(TEXT("IdleBlinkTimer")), BlGe->FindPin(TEXT("A")));
            BlGe->FindPin(TEXT("B"))->DefaultValue = TEXT("4.2");
            UK2Node_IfThenElse* BrDoBl = DGRBP::AddBranch(EG, 3080, -480);
            DGRBP::Connect(BlGe->GetReturnValuePin(), BrDoBl->GetConditionPin());
            UK2Node_VariableSet* RstBlT = DGRBP::AddVarSet(EG, TEXT("IdleBlinkTimer"), 3240, -560);
            RstBlT->FindPin(TEXT("IdleBlinkTimer"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* AppBl = DGRBP::AddSelfCall(EG, TEXT("ApplyClipByRowName"), 3420, -560);
            AppBl->FindPin(TEXT("InRowName"))->DefaultValue = TEXT("DA_FamAnim_STANDBY_A_TYPEA_MABATAKI");
            UK2Node_VariableSet* NoLpBl = DGRBP::AddVarSet(EG, TEXT("bCurrentLooping"), 3620, -560);
            NoLpBl->FindPin(TEXT("bCurrentLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrCanBl, SetBlT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetBlT, BrDoBl);
            DGRBP::Exec(BrDoBl, RstBlT, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(RstBlT, AppBl); DGRBP::Exec(AppBl, NoLpBl);

            // Non-looping: if RawFr >= SafeTot -> hold last frame while bDefeatSequenceActive && PukeHoldRemaining > 0,
            // else freeze on last frame if FinalHeld, else AdvanceCombatClipQueue()
            UK2Node_CallFunction* GeTot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1940, -280);
            DGRBP::Connect(RawFr->GetReturnValuePin(), GeTot->FindPin(TEXT("A")));
            DGRBP::Connect(SafeTot->GetReturnValuePin(), GeTot->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrEnd = DGRBP::AddBranch(EG, 2140, -360);
            DGRBP::Exec(BrLoop, BrEnd, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(GeTot->GetReturnValuePin(), BrEnd->GetConditionPin());

            UK2Node_VariableGet* GetPukRemNL = DGRBP::AddVarGet(EG, TEXT("PukeHoldRemaining"), 2140, -140);
            UK2Node_CallFunction* PukGt0NL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2280, -140);
            DGRBP::Connect(GetPukRemNL->FindPin(TEXT("PukeHoldRemaining")), PukGt0NL->FindPin(TEXT("A")));
            PukGt0NL->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* DoPukHold = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2420, -160);
            DGRBP::Connect(GetDefTk->FindPin(TEXT("bDefeatSequenceActive")), DoPukHold->FindPin(TEXT("A")));
            DGRBP::Connect(PukGt0NL->GetReturnValuePin(), DoPukHold->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrPukHold = DGRBP::AddBranch(EG, 2340, -240);
            DGRBP::Exec(BrEnd, BrPukHold, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(DoPukHold->GetReturnValuePin(), BrPukHold->GetConditionPin());

            UK2Node_CallFunction* SubPukNL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2480, -100);
            DGRBP::Connect(GetPukRemNL->FindPin(TEXT("PukeHoldRemaining")), SubPukNL->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, SubPukNL->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetPukNL = DGRBP::AddVarSet(EG, TEXT("PukeHoldRemaining"), 2600, -180);
            DGRBP::Connect(SubPukNL->GetReturnValuePin(), SetPukNL->FindPin(TEXT("PukeHoldRemaining")));
            DGRBP::Exec(BrPukHold, SetPukNL, UEdGraphSchema_K2::PN_Then);

            UK2Node_IfThenElse* BrHld = DGRBP::AddBranch(EG, 2360, -340);
            DGRBP::Exec(BrPukHold, BrHld, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(FinalHeld, BrHld->GetConditionPin());

            UK2Node_CallFunction* LastFr = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 2480, -240);
            DGRBP::Connect(SafeTot->GetReturnValuePin(), LastFr->FindPin(TEXT("A")));
            LastFr->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetFrHold = DGRBP::AddVarSet(EG, TEXT("CurrentFrameIdx"), 2760, -260);
            DGRBP::Connect(LastFr->GetReturnValuePin(), SetFrHold->FindPin(TEXT("CurrentFrameIdx")));
            DGRBP::Exec(SetPukNL, SetFrHold);
            DGRBP::Exec(BrHld, SetFrHold, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* AdvQueue = DGRBP::AddSelfCall(EG, TEXT("AdvanceCombatClipQueue"), 2560, -380);
            DGRBP::Exec(BrHld, AdvQueue, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableSet* SetFrOne = DGRBP::AddVarSet(EG, TEXT("CurrentFrameIdx"), 2400, -440);
            DGRBP::Connect(RawFr->GetReturnValuePin(), SetFrOne->FindPin(TEXT("CurrentFrameIdx")));
            DGRBP::Exec(BrEnd, SetFrOne, UEdGraphSchema_K2::PN_Else);

            // Push FrameIndex (and page 0 vs page 1) to BillboardMID
            UK2Node_VariableGet* GetMID = DGRBP::AddVarGet(EG, TEXT("BillboardMID"), 2760, -360);
            UK2Node_CallFunction* ValidMID = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2940, -360);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), ValidMID->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrMID = DGRBP::AddBranch(EG, 3120, -520);
            DGRBP::Exec(BrPukDoneL, BrMID, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrRemDone, BrMID, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrCanBl, BrMID, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrDoBl, BrMID, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetFrHold, BrMID);
            DGRBP::Exec(SetFrOne, BrMID);
            DGRBP::Connect(ValidMID->GetReturnValuePin(), BrMID->GetConditionPin());

            UK2Node_VariableGet* GetCurFr = DGRBP::AddVarGet(EG, TEXT("CurrentFrameIdx"), 3300, -380);
            UK2Node_VariableGet* GetF0 = DGRBP::AddVarGet(EG, TEXT("Frames0"), 3300, -300);
            UK2Node_CallFunction* LtF0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3480, -340);
            DGRBP::Connect(GetCurFr->FindPin(TEXT("CurrentFrameIdx")), LtF0->FindPin(TEXT("A")));
            DGRBP::Connect(GetF0->FindPin(TEXT("Frames0")), LtF0->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrPage0 = DGRBP::AddBranch(EG, 3680, -520);
            DGRBP::Exec(BrMID, BrPage0, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(LtF0->GetReturnValuePin(), BrPage0->GetConditionPin());

            // Page 0: update SubUVTex, Cols, Rows, FrameIndex
            UK2Node_VariableGet* GetA0 = DGRBP::AddVarGet(EG, TEXT("CurrentAtlas0"), 3880, -680);
            UK2Node_CallFunction* SetT0 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 4060, -620);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetT0->FindPin(UEdGraphSchema_K2::PN_Self));
            SetT0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("SubUVTex");
            DGRBP::Connect(GetA0->FindPin(TEXT("CurrentAtlas0")), SetT0->FindPin(TEXT("Value")));
            DGRBP::Exec(BrPage0, SetT0, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetC0 = DGRBP::AddVarGet(EG, TEXT("Cols0"), 4240, -760);
            UK2Node_CallFunction* C0F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4380, -760);
            DGRBP::Connect(GetC0->FindPin(TEXT("Cols0")), C0F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetC0 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4380, -620);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetC0->FindPin(UEdGraphSchema_K2::PN_Self));
            SetC0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Cols");
            DGRBP::Connect(C0F->GetReturnValuePin(), SetC0->FindPin(TEXT("Value")));
            DGRBP::Exec(SetT0, SetC0);

            UK2Node_VariableGet* GetR0 = DGRBP::AddVarGet(EG, TEXT("Rows0"), 4580, -760);
            UK2Node_CallFunction* R0F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4720, -760);
            DGRBP::Connect(GetR0->FindPin(TEXT("Rows0")), R0F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetR0 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4720, -620);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetR0->FindPin(UEdGraphSchema_K2::PN_Self));
            SetR0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Rows");
            DGRBP::Connect(R0F->GetReturnValuePin(), SetR0->FindPin(TEXT("Value")));
            DGRBP::Exec(SetC0, SetR0);

            UK2Node_CallFunction* Fr0F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4940, -760);
            DGRBP::Connect(GetCurFr->FindPin(TEXT("CurrentFrameIdx")), Fr0F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetFr0 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 5060, -620);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetFr0->FindPin(UEdGraphSchema_K2::PN_Self));
            SetFr0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
            DGRBP::Connect(Fr0F->GetReturnValuePin(), SetFr0->FindPin(TEXT("Value")));
            DGRBP::Exec(SetR0, SetFr0);

            // Page 1: update SubUVTex, Cols, Rows, FrameIndex
            UK2Node_VariableGet* GetA1 = DGRBP::AddVarGet(EG, TEXT("CurrentAtlas1"), 3880, -340);
            UK2Node_CallFunction* SetT1 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 4060, -380);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetT1->FindPin(UEdGraphSchema_K2::PN_Self));
            SetT1->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("SubUVTex");
            DGRBP::Connect(GetA1->FindPin(TEXT("CurrentAtlas1")), SetT1->FindPin(TEXT("Value")));
            DGRBP::Exec(BrPage0, SetT1, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetC1 = DGRBP::AddVarGet(EG, TEXT("Cols1"), 4240, -240);
            UK2Node_CallFunction* C1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4380, -240);
            DGRBP::Connect(GetC1->FindPin(TEXT("Cols1")), C1F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetC1 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4380, -380);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetC1->FindPin(UEdGraphSchema_K2::PN_Self));
            SetC1->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Cols");
            DGRBP::Connect(C1F->GetReturnValuePin(), SetC1->FindPin(TEXT("Value")));
            DGRBP::Exec(SetT1, SetC1);

            UK2Node_VariableGet* GetR1 = DGRBP::AddVarGet(EG, TEXT("Rows1"), 4580, -240);
            UK2Node_CallFunction* R1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4720, -240);
            DGRBP::Connect(GetR1->FindPin(TEXT("Rows1")), R1F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetR1 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4720, -380);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetR1->FindPin(UEdGraphSchema_K2::PN_Self));
            SetR1->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Rows");
            DGRBP::Connect(R1F->GetReturnValuePin(), SetR1->FindPin(TEXT("Value")));
            DGRBP::Exec(SetC1, SetR1);

            UK2Node_CallFunction* SubF0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 4900, -240);
            DGRBP::Connect(GetCurFr->FindPin(TEXT("CurrentFrameIdx")), SubF0->FindPin(TEXT("A")));
            DGRBP::Connect(GetF0->FindPin(TEXT("Frames0")), SubF0->FindPin(TEXT("B")));
            UK2Node_CallFunction* Fr1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 5060, -240);
            DGRBP::Connect(SubF0->GetReturnValuePin(), Fr1F->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetFr1 = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 5180, -380);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetFr1->FindPin(UEdGraphSchema_K2::PN_Self));
            SetFr1->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
            DGRBP::Connect(Fr1F->GetReturnValuePin(), SetFr1->FindPin(TEXT("Value")));
            DGRBP::Exec(SetR1, SetFr1);
        }

        // --- Branch 2: Lipsync Mouth Overlay with per-frame FrameOffsetY[frame] ---
        {
            UK2Node_VariableGet* GetMID = DGRBP::AddVarGet(EG, TEXT("BillboardMID"), 480, -120);
            UK2Node_CallFunction* ValidMID = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 660, -120);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), ValidMID->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrMID = DGRBP::AddBranch(EG, 840, -200);
            DGRBP::Exec(Seq, BrMID, TEXT("then_2"));
            DGRBP::Connect(ValidMID->GetReturnValuePin(), BrMID->GetConditionPin());

            UK2Node_VariableGet* GetCMTick = DGRBP::AddVarGet(EG, TEXT("bCombatMode"), 1020, -140);
            UK2Node_VariableGet* GetSpk = DGRBP::AddVarGet(EG, TEXT("bIsSpeaking"), 1020, -80);
            UK2Node_VariableGet* GetHasM = DGRBP::AddVarGet(EG, TEXT("bHasMouthData"), 1020, -20);
            UK2Node_VariableGet* GetMS = DGRBP::AddVarGet(EG, TEXT("CurrentMouthState"), 1020, 40);
            UK2Node_CallFunction* MsGt0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1200, 40);
            DGRBP::Connect(GetMS->FindPin(TEXT("CurrentMouthState")), MsGt0->FindPin(TEXT("A")));
            MsGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

            UK2Node_CallFunction* And0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1200, -120);
            DGRBP::Connect(GetCMTick->FindPin(TEXT("bCombatMode")), And0->FindPin(TEXT("A")));
            DGRBP::Connect(GetSpk->FindPin(TEXT("bIsSpeaking")), And0->FindPin(TEXT("B")));
            UK2Node_CallFunction* And1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1380, -60);
            DGRBP::Connect(And0->GetReturnValuePin(), And1->FindPin(TEXT("A")));
            DGRBP::Connect(GetHasM->FindPin(TEXT("bHasMouthData")), And1->FindPin(TEXT("B")));
            UK2Node_CallFunction* And2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1560, -20);
            DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
            DGRBP::Connect(MsGt0->GetReturnValuePin(), And2->FindPin(TEXT("B")));

            // Suppress mouth overlay during active puke phase (PukeHoldRemaining > 0)
            UK2Node_VariableGet* GetPukM = DGRBP::AddVarGet(EG, TEXT("PukeHoldRemaining"), 1380, 100);
            UK2Node_CallFunction* PukLe0M = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 1540, 100);
            DGRBP::Connect(GetPukM->FindPin(TEXT("PukeHoldRemaining")), PukLe0M->FindPin(TEXT("A")));
            PukLe0M->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* And3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1660, 40);
            DGRBP::Connect(And2->GetReturnValuePin(), And3->FindPin(TEXT("A")));
            DGRBP::Connect(PukLe0M->GetReturnValuePin(), And3->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrShowMouth = DGRBP::AddBranch(EG, 1800, -200);
            DGRBP::Exec(BrMID, BrShowMouth, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(And3->GetReturnValuePin(), BrShowMouth->GetConditionPin());

            // False -> MouthEnable = 0.0
            UK2Node_CallFunction* DisableMouth = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 2000, -40);
            DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), DisableMouth->FindPin(UEdGraphSchema_K2::PN_Self));
            DisableMouth->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthEnable");
            DisableMouth->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrShowMouth, DisableMouth, UEdGraphSchema_K2::PN_Else);

            // True -> compute MouthFrameIdx = floor(AnimElapsed * MouthFrameRate) % max(1, MouthFrameCount)
            UK2Node_VariableGet* GetEl = DGRBP::AddVarGet(EG, TEXT("AnimElapsed"), 1980, -340);
            UK2Node_VariableGet* GetMFR = DGRBP::AddVarGet(EG, TEXT("MouthFrameRate"), 1980, -280);
            UK2Node_CallFunction* MulM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 2160, -320);
            DGRBP::Connect(GetEl->FindPin(TEXT("AnimElapsed")), MulM->FindPin(TEXT("A")));
            DGRBP::Connect(GetMFR->FindPin(TEXT("MouthFrameRate")), MulM->FindPin(TEXT("B")));
            UK2Node_CallFunction* FlM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 2340, -320);
            DGRBP::Connect(MulM->GetReturnValuePin(), FlM->FindPin(TEXT("A")));
            UK2Node_VariableGet* GetMFC = DGRBP::AddVarGet(EG, TEXT("MouthFrameCount"), 2340, -240);
            UK2Node_CallFunction* SafeMFC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Max"), 2520, -240);
            DGRBP::Connect(GetMFC->FindPin(TEXT("MouthFrameCount")), SafeMFC->FindPin(TEXT("A")));
            SafeMFC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_CallFunction* ModM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 2700, -280);
            DGRBP::Connect(FlM->GetReturnValuePin(), ModM->FindPin(TEXT("A")));
            DGRBP::Connect(SafeMFC->GetReturnValuePin(), ModM->FindPin(TEXT("B")));

            // Branch: CurrentMouthState == 2 (Large) vs 1 (Small)
            UK2Node_CallFunction* EqLarge = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2700, -180);
            DGRBP::Connect(GetMS->FindPin(TEXT("CurrentMouthState")), EqLarge->FindPin(TEXT("A")));
            EqLarge->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
            UK2Node_IfThenElse* BrIsLarge = DGRBP::AddBranch(EG, 2900, -200);
            DGRBP::Exec(BrShowMouth, BrIsLarge, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(EqLarge->GetReturnValuePin(), BrIsLarge->GetConditionPin());

            auto WireApplyMouthParams = [&](bool bLarge, UEdGraphNode* BranchNode, FName BranchOutPin, int32 YOff) {
                const FName TexVar = bLarge ? TEXT("MouthLargeTex") : TEXT("MouthSmallTex");
                const FName PosUVar = bLarge ? TEXT("LargePosU") : TEXT("SmallPosU");
                const FName PosVVar = bLarge ? TEXT("LargePosV") : TEXT("SmallPosV");
                const FName SizeUVar = bLarge ? TEXT("LargeSizeU") : TEXT("SmallSizeU");
                const FName SizeVVar = bLarge ? TEXT("LargeSizeV") : TEXT("SmallSizeV");
                const FName OffArrVar = bLarge ? TEXT("LargeOffsetYStrings") : TEXT("SmallOffsetYStrings");

                UK2Node_VariableGet* GetMTex = DGRBP::AddVarGet(EG, TexVar, 3140, YOff + 80);
                UK2Node_CallFunction* SetMTex = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 3200, YOff);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetMTex->FindPin(UEdGraphSchema_K2::PN_Self));
                SetMTex->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthTex");
                DGRBP::Connect(GetMTex->FindPin(TexVar), SetMTex->FindPin(TEXT("Value")));
                DGRBP::Exec(BranchNode, SetMTex, BranchOutPin);

                UK2Node_VariableGet* GetPU = DGRBP::AddVarGet(EG, PosUVar, 3460, YOff + 80);
                UK2Node_CallFunction* SetPU = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3520, YOff);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetPU->FindPin(UEdGraphSchema_K2::PN_Self));
                SetPU->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthPosU");
                DGRBP::Connect(GetPU->FindPin(PosUVar), SetPU->FindPin(TEXT("Value")));
                DGRBP::Exec(SetMTex, SetPU);

                UK2Node_VariableGet* GetSU = DGRBP::AddVarGet(EG, SizeUVar, 3780, YOff + 80);
                UK2Node_CallFunction* SetSU = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3840, YOff);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetSU->FindPin(UEdGraphSchema_K2::PN_Self));
                SetSU->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthSizeU");
                DGRBP::Connect(GetSU->FindPin(SizeUVar), SetSU->FindPin(TEXT("Value")));
                DGRBP::Exec(SetPU, SetSU);

                UK2Node_VariableGet* GetSV = DGRBP::AddVarGet(EG, SizeVVar, 4100, YOff + 80);
                UK2Node_CallFunction* SetSV = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4160, YOff);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetSV->FindPin(UEdGraphSchema_K2::PN_Self));
                SetSV->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthSizeV");
                DGRBP::Connect(GetSV->FindPin(SizeVVar), SetSV->FindPin(TEXT("Value")));
                DGRBP::Exec(SetSU, SetSV);

                // Compute per-frame MouthPosV from FrameOffsetY[MouthFrameIdx] / MouthSourceHeight (with fallback to PosVVar)
                UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(EG, OffArrVar, 4380, YOff + 100);
                UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(EG, TEXT("Array_Length"), 4560, YOff + 100);
                DGRBP::Connect(GetArr->FindPin(OffArrVar), ArrLen->FindPin(TEXT("TargetArray")));
                UK2Node_CallFunction* ValidIdx = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 4740, YOff + 100);
                DGRBP::Connect(ModM->GetReturnValuePin(), ValidIdx->FindPin(TEXT("A")));
                DGRBP::Connect(ArrLen->GetReturnValuePin(), ValidIdx->FindPin(TEXT("B")));

                UK2Node_IfThenElse* BrHasOff = DGRBP::AddBranch(EG, 4920, YOff);
                DGRBP::Exec(SetSV, BrHasOff);
                DGRBP::Connect(ValidIdx->GetReturnValuePin(), BrHasOff->GetConditionPin());

                // Dynamic per-frame OffsetY
                UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(EG, TEXT("Array_Get"), 5120, YOff + 120);
                DGRBP::Connect(GetArr->FindPin(OffArrVar), ArrGet->FindPin(TEXT("TargetArray")));
                DGRBP::Connect(ModM->GetReturnValuePin(), ArrGet->FindPin(TEXT("Index")));
                UK2Node_CallFunction* ToFlt = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToFloat"), 5320, YOff + 120);
                DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), ToFlt->FindPin(TEXT("InString")));
                UK2Node_VariableGet* GetSH = DGRBP::AddVarGet(EG, TEXT("MouthSourceHeight"), 5320, YOff + 180);
                UK2Node_CallFunction* DivSH = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 5520, YOff + 140);
                DGRBP::Connect(ToFlt->GetReturnValuePin(), DivSH->FindPin(TEXT("A")));
                DGRBP::Connect(GetSH->FindPin(TEXT("MouthSourceHeight")), DivSH->FindPin(TEXT("B")));

                UK2Node_CallFunction* SetPVDyn = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 5720, YOff - 40);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetPVDyn->FindPin(UEdGraphSchema_K2::PN_Self));
                SetPVDyn->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthPosV");
                DGRBP::Connect(DivSH->GetReturnValuePin(), SetPVDyn->FindPin(TEXT("Value")));
                DGRBP::Exec(BrHasOff, SetPVDyn, UEdGraphSchema_K2::PN_Then);

                // Fallback static PosV
                UK2Node_VariableGet* GetPVDef = DGRBP::AddVarGet(EG, PosVVar, 5520, YOff + 40);
                UK2Node_CallFunction* SetPVDef = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 5720, YOff + 80);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), SetPVDef->FindPin(UEdGraphSchema_K2::PN_Self));
                SetPVDef->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthPosV");
                DGRBP::Connect(GetPVDef->FindPin(PosVVar), SetPVDef->FindPin(TEXT("Value")));
                DGRBP::Exec(BrHasOff, SetPVDef, UEdGraphSchema_K2::PN_Else);

                // MouthEnable = 1.0
                UK2Node_CallFunction* EnableM = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 6060, YOff);
                DGRBP::Connect(GetMID->FindPin(TEXT("BillboardMID")), EnableM->FindPin(UEdGraphSchema_K2::PN_Self));
                EnableM->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthEnable");
                EnableM->FindPin(TEXT("Value"))->DefaultValue = TEXT("1.0");
                DGRBP::Exec(SetPVDyn, EnableM);
                DGRBP::Exec(SetPVDef, EnableM);
            };

            WireApplyMouthParams(true, BrIsLarge, UEdGraphSchema_K2::PN_Then, -260);
            WireApplyMouthParams(false, BrIsLarge, UEdGraphSchema_K2::PN_Else, 80);
        }

        // --- Branch 3: Advance VFX SubUV overlay flipbook ---
        {
            const int32 VY = 480;
            UK2Node_VariableGet* GetPlay = DGRBP::AddVarGet(EG, TEXT("bVfxPlaying"), 480, VY + 100);
            UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(EG, 660, VY);
            DGRBP::Exec(Seq, BrPlay, TEXT("then_3"));
            DGRBP::Connect(GetPlay->FindPin(TEXT("bVfxPlaying")), BrPlay->GetConditionPin());

            UK2Node_VariableGet* GetVEl = DGRBP::AddVarGet(EG, TEXT("VfxElapsed"), 840, VY + 100);
            UK2Node_CallFunction* AddEl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 1020, VY + 100);
            DGRBP::Connect(GetVEl->FindPin(TEXT("VfxElapsed")), AddEl->FindPin(TEXT("A")));
            DGRBP::Connect(DeltaPin, AddEl->FindPin(TEXT("B")));
            UK2Node_VariableSet* SetVEl = DGRBP::AddVarSet(EG, TEXT("VfxElapsed"), 1200, VY - 20);
            DGRBP::Connect(AddEl->GetReturnValuePin(), SetVEl->FindPin(TEXT("VfxElapsed")));
            DGRBP::Exec(BrPlay, SetVEl, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetVFPS = DGRBP::AddVarGet(EG, TEXT("VfxFPS"), 1380, VY + 100);
            UK2Node_CallFunction* MulV = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1540, VY + 100);
            DGRBP::Connect(GetVEl->FindPin(TEXT("VfxElapsed")), MulV->FindPin(TEXT("A")));
            DGRBP::Connect(GetVFPS->FindPin(TEXT("VfxFPS")), MulV->FindPin(TEXT("B")));
            UK2Node_CallFunction* FlV = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 1720, VY + 100);
            DGRBP::Connect(MulV->GetReturnValuePin(), FlV->FindPin(TEXT("A")));

            UK2Node_VariableGet* GetVTot = DGRBP::AddVarGet(EG, TEXT("VfxTotalFrames"), 1720, VY + 180);
            UK2Node_CallFunction* GeEnd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 1900, VY + 120);
            DGRBP::Connect(FlV->GetReturnValuePin(), GeEnd->FindPin(TEXT("A")));
            DGRBP::Connect(GetVTot->FindPin(TEXT("VfxTotalFrames")), GeEnd->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrEnd = DGRBP::AddBranch(EG, 2080, VY);
            DGRBP::Exec(SetVEl, BrEnd);
            DGRBP::Connect(GeEnd->GetReturnValuePin(), BrEnd->GetConditionPin());

            // Finished -> bVfxPlaying = false, VfxOverlayPlane->SetVisibility(false)
            UK2Node_VariableSet* StopV = DGRBP::AddVarSet(EG, TEXT("bVfxPlaying"), 2320, VY - 120);
            StopV->FindPin(TEXT("bVfxPlaying"))->DefaultValue = TEXT("false");
            UK2Node_VariableGet* GetVP = DGRBP::AddVarGet(EG, TEXT("VfxOverlayPlane"), 2460, VY - 20);
            UK2Node_CallFunction* HideVP = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 2560, VY - 120);
            DGRBP::Connect(GetVP->FindPin(TEXT("VfxOverlayPlane")), HideVP->FindPin(UEdGraphSchema_K2::PN_Self));
            HideVP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrEnd, StopV, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(StopV, HideVP);

            // Still playing -> update FrameIndex on VfxOverlayMID
            UK2Node_VariableGet* GetVMID = DGRBP::AddVarGet(EG, TEXT("VfxOverlayMID"), 2320, VY + 160);
            UK2Node_CallFunction* ValVMID = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2500, VY + 160);
            DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), ValVMID->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrVMID = DGRBP::AddBranch(EG, 2680, VY + 80);
            DGRBP::Exec(BrEnd, BrVMID, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(ValVMID->GetReturnValuePin(), BrVMID->GetConditionPin());

            UK2Node_CallFunction* FrF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 2860, VY + 180);
            DGRBP::Connect(FlV->GetReturnValuePin(), FrF->FindPin(TEXT("InInt")));
            UK2Node_CallFunction* SetFr = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3040, VY + 80);
            DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetFr->FindPin(UEdGraphSchema_K2::PN_Self));
            SetFr->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
            DGRBP::Connect(FrF->GetReturnValuePin(), SetFr->FindPin(TEXT("Value")));
            DGRBP::Exec(BrVMID, SetFr, UEdGraphSchema_K2::PN_Then);
        }
    }

    // -------------------------------------------------------------------------
    // Function: GetVfxFlipbookInfo(FlipbookRowName: FName)
    //   -> (bFound: bool, AtlasTexture: FString, Cols: int, Rows: int, FrameCount: int, FPS: float)
    //   Reads live DT_DGR_Flipbooks (9 PF_FAM_TRICK_TYPE_* banners, 5 PF_TRICKEFFECT_*, etc.)
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* FG = DGRBP::AddFunctionGraph(BP, TEXT("GetVfxFlipbookInfo"), Entry);
        UEdGraphPin* InRow = Entry->CreateUserDefinedPin(TEXT("FlipbookRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        DGRBP::AddLocalVariable(BP, FG, TEXT("L_Found"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_Atlas"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_Cols"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_Rows"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_Frames"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_FPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("24.0"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_OrigW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("720"));
        DGRBP::AddLocalVariable(BP, FG, TEXT("L_OrigH"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("720"));

        UK2Node_GetDataTableRow* GetFB = DGRBP::AddGetDataTableRow(FG, FlipbooksDT, 240, 0);
        DGRBP::Connect(InRow, GetFB->GetRowNamePin());
        DGRBP::Exec(Entry, GetFB);

        UK2Node_BreakStruct* BrkFB = DGRBP::AddBreakStruct(FG, FlipbooksDT->RowStruct, 540, 180);
        DGRBP::Connect(GetFB->GetResultPin(), BrkFB->FindPin(FlipbooksDT->RowStruct->GetFName()));

        UEdGraphPin* PAtlas = DGRBP::FindStructPin(BrkFB, TEXT("AtlasTexture"));
        UEdGraphPin* PCols = DGRBP::FindStructPin(BrkFB, TEXT("Cols"));
        UEdGraphPin* PRows = DGRBP::FindStructPin(BrkFB, TEXT("Rows"));
        UEdGraphPin* PFrames = DGRBP::FindStructPin(BrkFB, TEXT("FrameCount"));
        UEdGraphPin* PFPS = DGRBP::FindStructPin(BrkFB, TEXT("FPS"));
        UEdGraphPin* POrigW = DGRBP::FindStructPin(BrkFB, TEXT("OrigWidth"));
        UEdGraphPin* POrigH = DGRBP::FindStructPin(BrkFB, TEXT("OrigHeight"));
        if (!PAtlas || !PCols || !PRows || !PFrames || !PFPS) {
            OutErr = TEXT("Missing expected fields on ST_DGR_Flipbooks");
            return nullptr;
        }

        UK2Node_VariableSet* SetF = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_Found"), 860, 0);
        SetF->FindPin(TEXT("L_Found"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetA = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_Atlas"), 1080, 0);
        DGRBP::Connect(PAtlas, SetA->FindPin(TEXT("L_Atlas")));
        UK2Node_VariableSet* SetC = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_Cols"), 1300, 0);
        DGRBP::Connect(PCols, SetC->FindPin(TEXT("L_Cols")));
        UK2Node_VariableSet* SetR = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_Rows"), 1520, 0);
        DGRBP::Connect(PRows, SetR->FindPin(TEXT("L_Rows")));
        UK2Node_VariableSet* SetFr = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_Frames"), 1740, 0);
        DGRBP::Connect(PFrames, SetFr->FindPin(TEXT("L_Frames")));
        UK2Node_VariableSet* SetFPS = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_FPS"), 1960, 0);
        DGRBP::Connect(PFPS, SetFPS->FindPin(TEXT("L_FPS")));
        UK2Node_VariableSet* SetOW = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_OrigW"), 2120, 0);
        if (POrigW) DGRBP::Connect(POrigW, SetOW->FindPin(TEXT("L_OrigW")));
        UK2Node_VariableSet* SetOH = DGRBP::AddLocalVarSet(FG, FG, TEXT("L_OrigH"), 2260, 0);
        if (POrigH) DGRBP::Connect(POrigH, SetOH->FindPin(TEXT("L_OrigH")));

        DGRBP::Exec(GetFB, SetF, GetFB->GetThenPin()->PinName);
        DGRBP::Exec(SetF, SetA); DGRBP::Exec(SetA, SetC); DGRBP::Exec(SetC, SetR);
        DGRBP::Exec(SetR, SetFr); DGRBP::Exec(SetFr, SetFPS);
        DGRBP::Exec(SetFPS, SetOW); DGRBP::Exec(SetOW, SetOH);

        UK2Node_FunctionResult* Res = nullptr;
        for (UEdGraphNode* N : FG->Nodes) {
            if (UK2Node_FunctionResult* Existing = Cast<UK2Node_FunctionResult>(N)) {
                Res = Existing;
                Res->NodePosX = 2500;
                Res->NodePosY = 0;
                break;
            }
        }
        if (!Res) {
            Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(FG, 2500, 0);
            if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        }
        UEdGraphPin* OutFound = Res->CreateUserDefinedPin(TEXT("bFound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OutAtlas = Res->CreateUserDefinedPin(TEXT("AtlasTexture"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutCols = Res->CreateUserDefinedPin(TEXT("Cols"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutRows = Res->CreateUserDefinedPin(TEXT("Rows"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutFrames = Res->CreateUserDefinedPin(TEXT("FrameCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutFPS = Res->CreateUserDefinedPin(TEXT("FPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        UEdGraphPin* OutOW = Res->CreateUserDefinedPin(TEXT("OrigWidth"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutOH = Res->CreateUserDefinedPin(TEXT("OrigHeight"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);

        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_Found"), 2320, 120)->FindPin(TEXT("L_Found")), OutFound);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_Atlas"), 2320, 180)->FindPin(TEXT("L_Atlas")), OutAtlas);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_Cols"), 2320, 240)->FindPin(TEXT("L_Cols")), OutCols);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_Rows"), 2320, 300)->FindPin(TEXT("L_Rows")), OutRows);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_Frames"), 2320, 360)->FindPin(TEXT("L_Frames")), OutFrames);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_FPS"), 2320, 420)->FindPin(TEXT("L_FPS")), OutFPS);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_OrigW"), 2320, 480)->FindPin(TEXT("L_OrigW")), OutOW);
        DGRBP::Connect(DGRBP::AddLocalVarGet(FG, FG, TEXT("L_OrigH"), 2320, 540)->FindPin(TEXT("L_OrigH")), OutOH);

        DGRBP::Exec(SetOH, Res);
        DGRBP::ExecRowNotFoundWithLog(FG, GetFB, Res, 1500, 340);
    }

    // -------------------------------------------------------------------------
    // Function: PlayVfxFlipbook(FlipbookRowName: FName)
    //   Plays one of the 28 SubUV flipbooks (9 PF_FAM_TRICK_TYPE_*, 5 PF_TRICKEFFECT_*) on VfxOverlayPlane
    // -------------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* FG = DGRBP::AddFunctionGraph(BP, TEXT("PlayVfxFlipbook"), Entry);
        UEdGraphPin* InRow = Entry->CreateUserDefinedPin(TEXT("FlipbookRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        UK2Node_CallFunction* GetInfo = DGRBP::AddSelfCall(FG, TEXT("GetVfxFlipbookInfo"), 220, 0);
        DGRBP::Connect(InRow, GetInfo->FindPin(TEXT("FlipbookRowName")));
        DGRBP::Exec(Entry, GetInfo);

        UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(FG, 520, 0);
        DGRBP::Exec(GetInfo, BrFound);
        DGRBP::Connect(GetInfo->FindPin(TEXT("bFound")), BrFound->GetConditionPin());

        // Record metadata first (so headless tests / non-rendered clients reflect live state too)
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(FG, TEXT("LastVfxFlipbookRow"), 740, 0);
        DGRBP::Connect(InRow, SetLast->FindPin(TEXT("LastVfxFlipbookRow")));
        UK2Node_VariableSet* SetC = DGRBP::AddVarSet(FG, TEXT("VfxCols"), 940, 0);
        DGRBP::Connect(GetInfo->FindPin(TEXT("Cols")), SetC->FindPin(TEXT("VfxCols")));
        UK2Node_VariableSet* SetR = DGRBP::AddVarSet(FG, TEXT("VfxRows"), 1140, 0);
        DGRBP::Connect(GetInfo->FindPin(TEXT("Rows")), SetR->FindPin(TEXT("VfxRows")));
        UK2Node_VariableSet* SetTot = DGRBP::AddVarSet(FG, TEXT("VfxTotalFrames"), 1340, 0);
        DGRBP::Connect(GetInfo->FindPin(TEXT("FrameCount")), SetTot->FindPin(TEXT("VfxTotalFrames")));
        UK2Node_VariableSet* SetFps = DGRBP::AddVarSet(FG, TEXT("VfxFPS"), 1540, 0);
        DGRBP::Connect(GetInfo->FindPin(TEXT("FPS")), SetFps->FindPin(TEXT("VfxFPS")));
        UK2Node_VariableSet* SetEl = DGRBP::AddVarSet(FG, TEXT("VfxElapsed"), 1740, 0);
        SetEl->FindPin(TEXT("VfxElapsed"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* SetPl = DGRBP::AddVarSet(FG, TEXT("bVfxPlaying"), 1940, 0);
        SetPl->FindPin(TEXT("bVfxPlaying"))->DefaultValue = TEXT("true");

        DGRBP::Exec(BrFound, SetLast, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLast, SetC); DGRBP::Exec(SetC, SetR); DGRBP::Exec(SetR, SetTot);
        DGRBP::Exec(SetTot, SetFps); DGRBP::Exec(SetFps, SetEl); DGRBP::Exec(SetEl, SetPl);

        // Load AtlasTexture and configure VfxOverlayMID + show VfxOverlayPlane
        UK2Node_DynamicCast* CastTex = DGRBP::AddSoftLoadObject(FG, GetInfo->FindPin(TEXT("AtlasTexture")), UTexture2D::StaticClass(), 2180, 0, SetPl);

        UK2Node_VariableGet* GetVMID = DGRBP::AddVarGet(FG, TEXT("VfxOverlayMID"), 3120, 140);
        UK2Node_CallFunction* ValVMID = DGRBP::AddCall(FG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3300, 140);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), ValVMID->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrVMID = DGRBP::AddBranch(FG, 3480, 0);
        DGRBP::Exec(CastTex, BrVMID);
        DGRBP::Connect(ValVMID->GetReturnValuePin(), BrVMID->GetConditionPin());

        UK2Node_CallFunction* SetTex = DGRBP::AddCall(FG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), 3720, -40);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetTex->FindPin(UEdGraphSchema_K2::PN_Self));
        SetTex->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("SubUVTex");
        DGRBP::Connect(CastTex->GetCastResultPin(), SetTex->FindPin(TEXT("Value")));
        DGRBP::Exec(BrVMID, SetTex, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CF = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 3860, 140);
        DGRBP::Connect(GetInfo->FindPin(TEXT("Cols")), CF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SetColP = DGRBP::AddCall(FG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 3960, -40);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetColP->FindPin(UEdGraphSchema_K2::PN_Self));
        SetColP->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Cols");
        DGRBP::Connect(CF->GetReturnValuePin(), SetColP->FindPin(TEXT("Value")));
        DGRBP::Exec(SetTex, SetColP);

        UK2Node_CallFunction* RF = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4100, 140);
        DGRBP::Connect(GetInfo->FindPin(TEXT("Rows")), RF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SetRowP = DGRBP::AddCall(FG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4200, -40);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetRowP->FindPin(UEdGraphSchema_K2::PN_Self));
        SetRowP->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Rows");
        DGRBP::Connect(RF->GetReturnValuePin(), SetRowP->FindPin(TEXT("Value")));
        DGRBP::Exec(SetColP, SetRowP);

        UK2Node_CallFunction* SetFr0 = DGRBP::AddCall(FG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4440, -40);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetFr0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFr0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("FrameIndex");
        SetFr0->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetRowP, SetFr0);

        UK2Node_CallFunction* SetM0 = DGRBP::AddCall(FG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4680, -40);
        DGRBP::Connect(GetVMID->FindPin(TEXT("VfxOverlayMID")), SetM0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetM0->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("MouthEnable");
        SetM0->FindPin(TEXT("Value"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetFr0, SetM0);

        // Bug #3: Apply true source aspect ratio from OrigWidth / OrigHeight (e.g. 1280x720 -> 1.778:1, 720x720 -> 1:1, 1024x768 -> 1.333:1)
        UK2Node_CallFunction* SafeOH = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Max"), 4740, 220);
        DGRBP::Connect(GetInfo->FindPin(TEXT("OrigHeight")), SafeOH->FindPin(TEXT("A")));
        SafeOH->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* OWF = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4860, 180);
        DGRBP::Connect(GetInfo->FindPin(TEXT("OrigWidth")), OWF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* OHF = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4860, 240);
        DGRBP::Connect(SafeOH->GetReturnValuePin(), OHF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* AspDiv = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 5000, 200);
        DGRBP::Connect(OWF->GetReturnValuePin(), AspDiv->FindPin(TEXT("A")));
        DGRBP::Connect(OHF->GetReturnValuePin(), AspDiv->FindPin(TEXT("B")));
        UK2Node_CallFunction* AspClmp = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 5140, 200);
        DGRBP::Connect(AspDiv->GetReturnValuePin(), AspClmp->FindPin(TEXT("Value")));
        AspClmp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.5");
        AspClmp->FindPin(TEXT("Max"))->DefaultValue = TEXT("2.5");
        UK2Node_CallFunction* ScX = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 5280, 200);
        DGRBP::Connect(AspClmp->GetReturnValuePin(), ScX->FindPin(TEXT("A")));
        ScX->FindPin(TEXT("B"))->DefaultValue = TEXT("0.68");
        UK2Node_CallFunction* MkVfxSc = DGRBP::AddCall(FG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 5420, 200);
        DGRBP::Connect(ScX->GetReturnValuePin(), MkVfxSc->FindPin(TEXT("X")));
        MkVfxSc->FindPin(TEXT("Y"))->DefaultValue = TEXT("0.68");
        MkVfxSc->FindPin(TEXT("Z"))->DefaultValue = TEXT("1.0");

        UK2Node_VariableGet* GetVP = DGRBP::AddVarGet(FG, TEXT("VfxOverlayPlane"), 4840, 120);
        UK2Node_CallFunction* SetVfxSc = DGRBP::AddCall(FG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), 4920, -40);
        DGRBP::Connect(GetVP->FindPin(TEXT("VfxOverlayPlane")), SetVfxSc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkVfxSc->GetReturnValuePin(), SetVfxSc->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(SetM0, SetVfxSc);

        UK2Node_CallFunction* ShowVP = DGRBP::AddCall(FG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 5200, -40);
        DGRBP::Connect(GetVP->FindPin(TEXT("VfxOverlayPlane")), ShowVP->FindPin(UEdGraphSchema_K2::PN_Self));
        ShowVP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetVfxSc, ShowVP);

        UK2Node_CallFunction* PrTexFail = DGRBP::AddPrint(FG, TEXT("[DGR_MOD] ERROR: PlayVfxFlipbook texture load failed"), 3480, 260, false);
        DGRBP::Exec(CastTex, PrTexFail, UEdGraphSchema_K2::PN_CastFailed);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // Multicast_PlayVfxFlipbook(FlipbookRowName: FName)
    {
        UK2Node_CustomEvent* EvMcVfx = DGRBP::AddCustomEvent(
            EG, TEXT("Multicast_PlayVfxFlipbook"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 1480);
        UEdGraphPin* McVfxPin = DGRBP::AddCustomEventParam(
            EvMcVfx, TEXT("FlipbookRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UK2Node_CallFunction* CallVfx = DGRBP::AddSelfCall(EG, TEXT("PlayVfxFlipbook"), 340, 1480);
        DGRBP::Connect(McVfxPin, CallVfx->FindPin(TEXT("FlipbookRowName")));
        DGRBP::Exec(EvMcVfx, CallVfx);
    }

    // Multicast_PlayCombatClipSeq(FirstClip, QueuedClip, IdleFallback, bExitAfterEnd)
    {
        UK2Node_CustomEvent* EvSeq = DGRBP::AddCustomEvent(
            EG, TEXT("Multicast_PlayCombatClipSeq"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 1740);
        UEdGraphPin* FirstPin = DGRBP::AddCustomEventParam(EvSeq, TEXT("FirstClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* QueuePin = DGRBP::AddCustomEventParam(EvSeq, TEXT("QueuedClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* IdlePin  = DGRBP::AddCustomEventParam(EvSeq, TEXT("IdleFallback"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* ExitPin  = DGRBP::AddCustomEventParam(EvSeq, TEXT("bExitAfterEnd"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

        UK2Node_CallFunction* IdleNeNone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 220, 1880);
        DGRBP::Connect(IdlePin, IdleNeNone->FindPin(TEXT("A"))); IdleNeNone->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_IfThenElse* BrIdle = DGRBP::AddBranch(EG, 380, 1740);
        DGRBP::Exec(EvSeq, BrIdle);
        DGRBP::Connect(IdleNeNone->GetReturnValuePin(), BrIdle->GetConditionPin());
        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(EG, TEXT("CurrentIdleRowName"), 560, 1680);
        DGRBP::Connect(IdlePin, SetIdle->FindPin(TEXT("CurrentIdleRowName")));
        DGRBP::Exec(BrIdle, SetIdle, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetQ = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName"), 780, 1740);
        DGRBP::Connect(QueuePin, SetQ->FindPin(TEXT("QueuedClipRowName")));
        DGRBP::Exec(SetIdle, SetQ); DGRBP::Exec(BrIdle, SetQ, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetEx = DGRBP::AddVarSet(EG, TEXT("bExitCombatOnClipEnd"), 980, 1740);
        DGRBP::Connect(ExitPin, SetEx->FindPin(TEXT("bExitCombatOnClipEnd")));
        DGRBP::Exec(SetQ, SetEx);

        UK2Node_VariableSet* ClrQ2 = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName2"), 1120, 1740);
        ClrQ2->FindPin(TEXT("QueuedClipRowName2"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrHld = DGRBP::AddVarSet(EG, TEXT("bHoldLastFrame"), 1260, 1740);
        ClrHld->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetEx, ClrQ2); DGRBP::Exec(ClrQ2, ClrHld);

        UK2Node_VariableGet* GetCM = DGRBP::AddVarGet(EG, TEXT("bCombatMode"), 1260, 1880);
        UK2Node_CallFunction* FirstNe = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 1260, 1940);
        DGRBP::Connect(FirstPin, FirstNe->FindPin(TEXT("A"))); FirstNe->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* CanPlay = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1420, 1900);
        DGRBP::Connect(GetCM->FindPin(TEXT("bCombatMode")), CanPlay->FindPin(TEXT("A")));
        DGRBP::Connect(FirstNe->GetReturnValuePin(), CanPlay->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(EG, 1520, 1740);
        DGRBP::Exec(ClrHld, BrPlay);
        DGRBP::Connect(CanPlay->GetReturnValuePin(), BrPlay->GetConditionPin());

        UK2Node_CallFunction* AppFirst = DGRBP::AddSelfCall(EG, TEXT("ApplyClipByRowName"), 1740, 1700);
        DGRBP::Connect(FirstPin, AppFirst->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrPlay, AppFirst, UEdGraphSchema_K2::PN_Then);
    }

    // Multicast_PlayCombatClipSeqEx(FirstClip, QueuedClip, QueuedClip2, IdleFallback, bHoldFinal)
    // Supports 3-clip chains (Cheer -> Drink -> Result) and holding final pose (Suggest / SuggestYes).
    {
        UK2Node_CustomEvent* EvSeqEx = DGRBP::AddCustomEvent(
            EG, TEXT("Multicast_PlayCombatClipSeqEx"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 2120);
        UEdGraphPin* FirstPin = DGRBP::AddCustomEventParam(EvSeqEx, TEXT("FirstClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* Q1Pin    = DGRBP::AddCustomEventParam(EvSeqEx, TEXT("QueuedClip"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* Q2Pin    = DGRBP::AddCustomEventParam(EvSeqEx, TEXT("QueuedClip2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* IdlePin  = DGRBP::AddCustomEventParam(EvSeqEx, TEXT("IdleFallback"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* HoldPin  = DGRBP::AddCustomEventParam(EvSeqEx, TEXT("bHoldFinal"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));

        UK2Node_CallFunction* IdleNe = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 220, 2260);
        DGRBP::Connect(IdlePin, IdleNe->FindPin(TEXT("A"))); IdleNe->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_IfThenElse* BrIdle = DGRBP::AddBranch(EG, 380, 2120);
        DGRBP::Exec(EvSeqEx, BrIdle); DGRBP::Connect(IdleNe->GetReturnValuePin(), BrIdle->GetConditionPin());
        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(EG, TEXT("CurrentIdleRowName"), 560, 2060);
        DGRBP::Connect(IdlePin, SetIdle->FindPin(TEXT("CurrentIdleRowName")));
        DGRBP::Exec(BrIdle, SetIdle, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetQ1 = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName"), 780, 2120);
        DGRBP::Connect(Q1Pin, SetQ1->FindPin(TEXT("QueuedClipRowName")));
        UK2Node_VariableSet* SetQ2 = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName2"), 980, 2120);
        DGRBP::Connect(Q2Pin, SetQ2->FindPin(TEXT("QueuedClipRowName2")));
        UK2Node_VariableSet* SetEx = DGRBP::AddVarSet(EG, TEXT("bExitCombatOnClipEnd"), 1180, 2120);
        SetEx->FindPin(TEXT("bExitCombatOnClipEnd"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetHld = DGRBP::AddVarSet(EG, TEXT("bHoldLastFrame"), 1380, 2120);
        DGRBP::Connect(HoldPin, SetHld->FindPin(TEXT("bHoldLastFrame")));
        DGRBP::Exec(SetIdle, SetQ1); DGRBP::Exec(BrIdle, SetQ1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetQ1, SetQ2); DGRBP::Exec(SetQ2, SetEx); DGRBP::Exec(SetEx, SetHld);

        UK2Node_VariableGet* GetCM = DGRBP::AddVarGet(EG, TEXT("bCombatMode"), 1380, 2260);
        UK2Node_CallFunction* FirstNe = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_NameName"), 1380, 2320);
        DGRBP::Connect(FirstPin, FirstNe->FindPin(TEXT("A"))); FirstNe->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        UK2Node_CallFunction* CanPlay = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1540, 2280);
        DGRBP::Connect(GetCM->FindPin(TEXT("bCombatMode")), CanPlay->FindPin(TEXT("A")));
        DGRBP::Connect(FirstNe->GetReturnValuePin(), CanPlay->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(EG, 1660, 2120);
        DGRBP::Exec(SetHld, BrPlay); DGRBP::Connect(CanPlay->GetReturnValuePin(), BrPlay->GetConditionPin());
        UK2Node_CallFunction* AppFirst = DGRBP::AddSelfCall(EG, TEXT("ApplyClipByRowName"), 1880, 2080);
        DGRBP::Connect(FirstPin, AppFirst->FindPin(TEXT("InRowName")));
        DGRBP::Exec(BrPlay, AppFirst, UEdGraphSchema_K2::PN_Then);
    }

    // Multicast_StartDefeatSequence(PukeRow, DrunkHoldRow, HoldSeconds, bGoBackroomAfter, PukeHoldSec, SparkDelaySec) — Bugs #1, #3 & #5
    {
        UK2Node_CustomEvent* EvDef = DGRBP::AddCustomEvent(
            EG, TEXT("Multicast_StartDefeatSequence"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 2520);
        UEdGraphPin* PukePin = DGRBP::AddCustomEventParam(EvDef, TEXT("PukeRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* HoldRowPin = DGRBP::AddCustomEventParam(EvDef, TEXT("DrunkHoldRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
        UEdGraphPin* HoldSecPin = DGRBP::AddCustomEventParam(EvDef, TEXT("HoldSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
        UEdGraphPin* GoBkPin = DGRBP::AddCustomEventParam(EvDef, TEXT("bGoBackroomAfter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
        UEdGraphPin* PukeHoldPin = DGRBP::AddCustomEventParam(EvDef, TEXT("PukeHoldSec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
        UEdGraphPin* SparkDelPin = DGRBP::AddCustomEventParam(EvDef, TEXT("SparkDelaySec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));

        UK2Node_CallFunction* StopSpD = DGRBP::AddSelfCall(EG, TEXT("StopPukeSparks"), 180, 2520);
        UK2Node_VariableSet* SetDef = DGRBP::AddVarSet(EG, TEXT("bDefeatSequenceActive"), 380, 2520);
        SetDef->FindPin(TEXT("bDefeatSequenceActive"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetCM = DGRBP::AddVarSet(EG, TEXT("bCombatMode"), 560, 2520);
        SetCM->FindPin(TEXT("bCombatMode"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* ClrEx = DGRBP::AddVarSet(EG, TEXT("bExitCombatOnClipEnd"), 740, 2520);
        ClrEx->FindPin(TEXT("bExitCombatOnClipEnd"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrH = DGRBP::AddVarSet(EG, TEXT("bHoldLastFrame"), 920, 2520);
        ClrH->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrQ1 = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName"), 1100, 2520);
        ClrQ1->FindPin(TEXT("QueuedClipRowName"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* ClrQ2 = DGRBP::AddVarSet(EG, TEXT("QueuedClipRowName2"), 1280, 2520);
        ClrQ2->FindPin(TEXT("QueuedClipRowName2"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* SetHR = DGRBP::AddVarSet(EG, TEXT("DefeatHoldClipRow"), 1460, 2520);
        DGRBP::Connect(HoldRowPin, SetHR->FindPin(TEXT("DefeatHoldClipRow")));
        UK2Node_VariableSet* SetHS = DGRBP::AddVarSet(EG, TEXT("DefeatHoldRemaining"), 1660, 2520);
        DGRBP::Connect(HoldSecPin, SetHS->FindPin(TEXT("DefeatHoldRemaining")));
        UK2Node_VariableSet* SetPH = DGRBP::AddVarSet(EG, TEXT("PukeHoldRemaining"), 1860, 2520);
        DGRBP::Connect(PukeHoldPin, SetPH->FindPin(TEXT("PukeHoldRemaining")));
        UK2Node_VariableSet* SetSD = DGRBP::AddVarSet(EG, TEXT("PukeSparkDelay"), 2060, 2520);
        DGRBP::Connect(SparkDelPin, SetSD->FindPin(TEXT("PukeSparkDelay")));
        UK2Node_VariableSet* SetGB = DGRBP::AddVarSet(EG, TEXT("bGoBackroomAfterDefeat"), 2260, 2520);
        DGRBP::Connect(GoBkPin, SetGB->FindPin(TEXT("bGoBackroomAfterDefeat")));
        UK2Node_CallFunction* AppP = DGRBP::AddSelfCall(EG, TEXT("ApplyClipByRowName"), 2480, 2520);
        DGRBP::Connect(PukePin, AppP->FindPin(TEXT("InRowName")));

        DGRBP::Exec(EvDef, StopSpD); DGRBP::Exec(StopSpD, SetDef); DGRBP::Exec(SetDef, SetCM); DGRBP::Exec(SetCM, ClrEx);
        DGRBP::Exec(ClrEx, ClrH); DGRBP::Exec(ClrH, ClrQ1); DGRBP::Exec(ClrQ1, ClrQ2);
        DGRBP::Exec(ClrQ2, SetHR); DGRBP::Exec(SetHR, SetHS); DGRBP::Exec(SetHS, SetPH);
        DGRBP::Exec(SetPH, SetSD); DGRBP::Exec(SetSD, SetGB); DGRBP::Exec(SetGB, AppP);
    }

    // Multicast_CancelDefeatSequence() — called at start of new round so fresh combat always cancels lingering hold
    {
        UK2Node_CustomEvent* EvCnl = DGRBP::AddCustomEvent(
            EG, TEXT("Multicast_CancelDefeatSequence"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 2860);
        UK2Node_CallFunction* StopSpC = DGRBP::AddSelfCall(EG, TEXT("StopPukeSparks"), 180, 2860);
        UK2Node_VariableSet* C1 = DGRBP::AddVarSet(EG, TEXT("bDefeatSequenceActive"), 380, 2860);
        C1->FindPin(TEXT("bDefeatSequenceActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* C2 = DGRBP::AddVarSet(EG, TEXT("DefeatHoldRemaining"), 580, 2860);
        C2->FindPin(TEXT("DefeatHoldRemaining"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* C2b = DGRBP::AddVarSet(EG, TEXT("PukeHoldRemaining"), 760, 2860);
        C2b->FindPin(TEXT("PukeHoldRemaining"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* C3 = DGRBP::AddVarSet(EG, TEXT("DefeatHoldClipRow"), 960, 2860);
        C3->FindPin(TEXT("DefeatHoldClipRow"))->DefaultValue = TEXT("None");
        UK2Node_VariableSet* C4 = DGRBP::AddVarSet(EG, TEXT("bGoBackroomAfterDefeat"), 1160, 2860);
        C4->FindPin(TEXT("bGoBackroomAfterDefeat"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* C5 = DGRBP::AddVarSet(EG, TEXT("bHoldLastFrame"), 1360, 2860);
        C5->FindPin(TEXT("bHoldLastFrame"))->DefaultValue = TEXT("false");
        DGRBP::Exec(EvCnl, StopSpC); DGRBP::Exec(StopSpC, C1); DGRBP::Exec(C1, C2); DGRBP::Exec(C2, C2b);
        DGRBP::Exec(C2b, C3); DGRBP::Exec(C3, C4); DGRBP::Exec(C4, C5);
    }

    // --- Function: StartNormalDefeatPuke(WonLevel: int32, WonRound: int32) ---
    // Placed after Multicast_StartDefeatSequence declaration so AddSelfCall resolves all pins.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartNormalDefeatPuke"), Entry);
        UEdGraphPin* LvlPin = Entry->CreateUserDefinedPin(TEXT("WonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* RndPin = Entry->CreateUserDefinedPin(TEXT("WonRound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* ResPuke = DGRBP::AddSelfCall(G, TEXT("ResolveDGRAnimClip"), 220, 140);
        ResPuke->FindPin(TEXT("Category"))->DefaultValue = TEXT("Puke");
        DGRBP::Connect(LvlPin, ResPuke->FindPin(TEXT("Level")));
        ResPuke->FindPin(TEXT("FamAlcohol"))->DefaultValue = TEXT("0");
        DGRBP::Connect(RndPin, ResPuke->FindPin(TEXT("Round")));

        // Play full defeat Puke + hold final down-behind-counter frame for 2.5s with under-counter sparks (0.96s),
        // then rise into exhausted Idle_A_03 for 4.5s (matching CS_Battle_Win.json)
        UK2Node_CallFunction* StartDef = DGRBP::AddSelfCall(G, TEXT("Multicast_StartDefeatSequence"), 500, 0);
        DGRBP::Connect(ResPuke->FindPin(TEXT("ClipRowName")), StartDef->FindPin(TEXT("PukeRow")));
        StartDef->FindPin(TEXT("DrunkHoldRow"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_03");
        StartDef->FindPin(TEXT("HoldSeconds"))->DefaultValue = TEXT("4.5");
        StartDef->FindPin(TEXT("bGoBackroomAfter"))->DefaultValue = TEXT("false");
        StartDef->FindPin(TEXT("PukeHoldSec"))->DefaultValue = TEXT("2.5");
        StartDef->FindPin(TEXT("SparkDelaySec"))->DefaultValue = TEXT("0.96");

        if (!DGRBP::RequireExec(Entry, StartDef, OutErr, UEdGraphSchema_K2::PN_Then,
                               TEXT("StartNormalDefeatPuke -> Multicast_StartDefeatSequence"))) return nullptr;
    }

    if (!DGRFemmeBackroom::AddBackroomFunctions(BP, OutErr)) return nullptr;

    // Connect Sequence then_4 -> TickBackroomMovement(DeltaSeconds)
    {
        UK2Node_Event* TickEv = nullptr;
        UK2Node_ExecutionSequence* TickSeq = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_Event* E = Cast<UK2Node_Event>(N)) {
                if (E->EventReference.GetMemberName() == TEXT("ReceiveTick")) {
                    TickEv = E;
                    if (UEdGraphPin* Th = E->FindPin(UEdGraphSchema_K2::PN_Then)) {
                        if (Th->LinkedTo.Num() > 0) {
                            TickSeq = Cast<UK2Node_ExecutionSequence>(Th->LinkedTo[0]->GetOwningNode());
                        }
                    }
                    break;
                }
            }
        }
        if (!TickEv || !TickSeq) {
            OutErr = TEXT("Failed to locate ReceiveTick Sequence on BP_DGR_FemmeBillboard");
            return nullptr;
        }
        UK2Node_CallFunction* CallTickBk = DGRBP::AddSelfCall(EG, TEXT("TickBackroomMovement"), 480, 920);
        DGRBP::Connect(TickEv->FindPin(TEXT("DeltaSeconds")), CallTickBk->FindPin(TEXT("DeltaSeconds")));
        DGRBP::Exec(TickSeq, CallTickBk, TEXT("then_4"));
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->NetUpdateFrequency = 10.0f;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRFemme
