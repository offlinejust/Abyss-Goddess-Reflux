#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "AssetRegistryModule.h"
#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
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
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace DGRK2 {

UMaterialInterface* BuildOrUpdateSubUVBillboardMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV");
    UMaterial* Mat = LoadObject<UMaterial>(nullptr, *(FullPkg + TEXT(".M_DGR_FemmeBillboard_SubUV")));
    UPackage* Pkg = Mat ? Mat->GetOutermost() : CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to open/create package for M_DGR_FemmeBillboard_SubUV"); return nullptr; }
    Pkg->FullyLoad();
    if (!Mat) Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_FemmeBillboard_SubUV"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_FemmeBillboard_SubUV"); return nullptr; }

    Mat->PreEditChange(nullptr);
    Mat->Expressions.Empty();
    Mat->EmissiveColor.Expression = nullptr;
    Mat->OpacityMask.Expression   = nullptr;
    Mat->BlendMode                = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided                 = true;
    Mat->OpacityMaskClipValue     = 0.35f;

    auto AddScalar = [&](const TCHAR* Name, float DefVal) {
        auto* P = NewObject<UMaterialExpressionScalarParameter>(Mat);
        P->ParameterName = Name; P->DefaultValue = DefVal; Mat->Expressions.Add(P);
        return P;
    };
    auto AddConst = [&](float V) {
        auto* C = NewObject<UMaterialExpressionConstant>(Mat); C->R = V; Mat->Expressions.Add(C); return C;
    };

    auto* UVNode = NewObject<UMaterialExpressionTextureCoordinate>(Mat); Mat->Expressions.Add(UVNode);
    auto* UMask  = NewObject<UMaterialExpressionComponentMask>(Mat); UMask->R = true; UMask->G = UMask->B = UMask->A = false; UMask->Input.Expression = UVNode; Mat->Expressions.Add(UMask);
    auto* VMask  = NewObject<UMaterialExpressionComponentMask>(Mat); VMask->G = true; VMask->R = VMask->B = VMask->A = false; VMask->Input.Expression = UVNode; Mat->Expressions.Add(VMask);

    auto* ColsP   = AddScalar(TEXT("Cols"), 1.0f);
    auto* RowsP   = AddScalar(TEXT("Rows"), 1.0f);
    auto* FrameP  = AddScalar(TEXT("FrameIndex"), 0.0f);
    auto* BrightP = AddScalar(TEXT("Brightness"), 0.92f);

    auto* FmodN = NewObject<UMaterialExpressionFmod>(Mat); FmodN->A.Expression = FrameP; FmodN->B.Expression = ColsP; Mat->Expressions.Add(FmodN);
    auto* ColIdx = NewObject<UMaterialExpressionFloor>(Mat); ColIdx->Input.Expression = FmodN; Mat->Expressions.Add(ColIdx);
    auto* DivFC  = NewObject<UMaterialExpressionDivide>(Mat); DivFC->A.Expression = FrameP; DivFC->B.Expression = ColsP; Mat->Expressions.Add(DivFC);
    auto* RowIdx = NewObject<UMaterialExpressionFloor>(Mat); RowIdx->Input.Expression = DivFC; Mat->Expressions.Add(RowIdx);

    // ~3-texel tile inset (0.006) eliminates top-edge wrap bleed
    auto* SafeScale = AddConst(0.988f);
    auto* SafeBias  = AddConst(0.006f);

    auto* UMul  = NewObject<UMaterialExpressionMultiply>(Mat); UMul->A.Expression = UMask; UMul->B.Expression = SafeScale; Mat->Expressions.Add(UMul);
    auto* USafe = NewObject<UMaterialExpressionAdd>(Mat);      USafe->A.Expression = UMul; USafe->B.Expression = SafeBias; Mat->Expressions.Add(USafe);
    auto* VMul  = NewObject<UMaterialExpressionMultiply>(Mat); VMul->A.Expression = VMask; VMul->B.Expression = SafeScale; Mat->Expressions.Add(VMul);
    auto* VSafe = NewObject<UMaterialExpressionAdd>(Mat);      VSafe->A.Expression = VMul; VSafe->B.Expression = SafeBias; Mat->Expressions.Add(VSafe);

    auto* UAdd  = NewObject<UMaterialExpressionAdd>(Mat);    UAdd->A.Expression = USafe; UAdd->B.Expression = ColIdx; Mat->Expressions.Add(UAdd);
    auto* SubU  = NewObject<UMaterialExpressionDivide>(Mat); SubU->A.Expression = UAdd;  SubU->B.Expression = ColsP;  Mat->Expressions.Add(SubU);
    auto* VAdd  = NewObject<UMaterialExpressionAdd>(Mat);    VAdd->A.Expression = VSafe; VAdd->B.Expression = RowIdx; Mat->Expressions.Add(VAdd);
    auto* SubV  = NewObject<UMaterialExpressionDivide>(Mat); SubV->A.Expression = VAdd;  SubV->B.Expression = RowsP;  Mat->Expressions.Add(SubV);
    auto* SubUV = NewObject<UMaterialExpressionAppendVector>(Mat); SubUV->A.Expression = SubU; SubUV->B.Expression = SubV; Mat->Expressions.Add(SubUV);

    auto* BaseTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    BaseTex->ParameterName = TEXT("SubUVTex"); BaseTex->Coordinates.Expression = SubUV; Mat->Expressions.Add(BaseTex);

    // Lipsync mouth overlay on raw UMask/VMask
    auto* MouthEnable = AddScalar(TEXT("MouthEnable"), 0.0f);
    auto* MouthPosU   = AddScalar(TEXT("MouthPosU"),   0.48f);
    auto* MouthPosV   = AddScalar(TEXT("MouthPosV"),   0.39f);
    auto* MouthSizeU  = AddScalar(TEXT("MouthSizeU"),  0.03f);
    auto* MouthSizeV  = AddScalar(TEXT("MouthSizeV"),  0.03f);

    auto* MUSub   = NewObject<UMaterialExpressionSubtract>(Mat); MUSub->A.Expression = UMask; MUSub->B.Expression = MouthPosU;  Mat->Expressions.Add(MUSub);
    auto* MU      = NewObject<UMaterialExpressionDivide>(Mat);   MU->A.Expression = MUSub;    MU->B.Expression = MouthSizeU;    Mat->Expressions.Add(MU);
    auto* MVSub   = NewObject<UMaterialExpressionSubtract>(Mat); MVSub->A.Expression = VMask; MVSub->B.Expression = MouthPosV;  Mat->Expressions.Add(MVSub);
    auto* MV      = NewObject<UMaterialExpressionDivide>(Mat);   MV->A.Expression = MVSub;    MV->B.Expression = MouthSizeV;    Mat->Expressions.Add(MV);
    auto* MouthUV = NewObject<UMaterialExpressionAppendVector>(Mat); MouthUV->A.Expression = MU; MouthUV->B.Expression = MV;    Mat->Expressions.Add(MouthUV);

    auto* MouthTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    MouthTex->ParameterName = TEXT("MouthTex"); MouthTex->Coordinates.Expression = MouthUV; Mat->Expressions.Add(MouthTex);

    auto* C0 = AddConst(0.0f);
    auto* C1 = AddConst(1.0f);
    auto MakeInRange = [&](UMaterialExpression* Val) {
        auto* Ge0 = NewObject<UMaterialExpressionIf>(Mat);
        Ge0->A.Expression = Val; Ge0->B.Expression = C0; Ge0->AGreaterThanB.Expression = C1; Ge0->AEqualsB.Expression = C1; Ge0->ALessThanB.Expression = C0;
        Mat->Expressions.Add(Ge0);
        auto* Le1 = NewObject<UMaterialExpressionIf>(Mat);
        Le1->A.Expression = Val; Le1->B.Expression = C1; Le1->AGreaterThanB.Expression = C0; Le1->AEqualsB.Expression = C1; Le1->ALessThanB.Expression = C1;
        Mat->Expressions.Add(Le1);
        auto* Both = NewObject<UMaterialExpressionMultiply>(Mat);
        Both->A.Expression = Ge0; Both->B.Expression = Le1; Mat->Expressions.Add(Both);
        return Both;
    };

    auto* InBox  = NewObject<UMaterialExpressionMultiply>(Mat); InBox->A.Expression = MakeInRange(MU); InBox->B.Expression = MakeInRange(MV); Mat->Expressions.Add(InBox);
    auto* MAlph1 = NewObject<UMaterialExpressionMultiply>(Mat); MAlph1->A.Expression = InBox; MAlph1->B.Connect(4, MouthTex); Mat->Expressions.Add(MAlph1);
    auto* MAlph  = NewObject<UMaterialExpressionMultiply>(Mat); MAlph->A.Expression = MAlph1; MAlph->B.Expression = MouthEnable; Mat->Expressions.Add(MAlph);
    auto* LerpC  = NewObject<UMaterialExpressionLinearInterpolate>(Mat); LerpC->A.Connect(0, BaseTex); LerpC->B.Connect(0, MouthTex); LerpC->Alpha.Expression = MAlph; Mat->Expressions.Add(LerpC);
    auto* FinalE = NewObject<UMaterialExpressionMultiply>(Mat); FinalE->A.Expression = LerpC; FinalE->B.Expression = BrightP; Mat->Expressions.Add(FinalE);

    Mat->EmissiveColor.Expression = FinalE;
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

FK2Val ComputeFemmeContactLocation(FK2Builder& F, const FK2Val& RowName) {
    struct FHeightEntry { const TCHAR* Row; float Z; };
    static const FHeightEntry Entries[] = {
        { TEXT("DA_FamAnim_Result_A_01"),       125.5f },
        { TEXT("DA_FamAnim_Result_B_01"),       125.5f },
        { TEXT("DA_FamAnim_Result_C_01"),       125.5f },
        { TEXT("DA_FamAnim_Idle_C_01"),         143.5f },
        { TEXT("DA_FamAnim_Idle_C_02"),         127.7f },
        { TEXT("DA_FamAnim_Puke_00"),           131.5f },
        { TEXT("DA_FamAnim_Puke_01"),           131.5f },
        { TEXT("DA_FamAnim_Drink_Strong_C_00"), 138.5f },
        { TEXT("DA_FamAnim_Drink_Final_C_00"),  138.5f },
        { TEXT("DA_FamAnim_Drink_Weak_C_00"),   138.5f },
    };
    FK2Val CurZ = F.Float(134.0f);
    for (const FHeightEntry& E : Entries) {
        CurZ = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), F.Float(E.Z)),
            FK2Arg::Named(TEXT("B"), CurZ),
            FK2Arg::Named(TEXT("bPickA"), RowName == F.Name(E.Row)),
        });
    }
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(0.0f), F.Float(0.0f), CurZ });
}

bool AddDrinkSequenceDuration(UBlueprint* BP, FString& OutErr) {
    UClass* Femme = DGRBP::RequireAsset<UClass>(TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"), OutErr);
    UDataTable* DT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnims.DT_DGR_FamAnims"), OutErr);
    if (!Femme || !DT || !DT->RowStruct) return false;

    FK2Diag Diag;
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();
    FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFullDrinkSequenceDuration"), Diag, {
        FK2ParamSpec::Out(TEXT("Duration"), FltT),
        FK2ParamSpec::Out(TEXT("DrinkEndDuration"), FltT),
    });
    FK2Val Z = F.Float(0.0f);
    F.DeclareLocal(TEXT("L_Duration"), FltT, &Z);
    F.DeclareLocal(TEXT("L_DrinkEnd"), FltT, &Z);
    F.DeclareLocal(TEXT("L_CheerDur"), FltT, &Z);

    for (int32 I = 0; I < 3; ++I) {
        const TCHAR* StrongCat = (I == 0) ? TEXT("Cheers") : ((I == 1) ? TEXT("DrinkStrong") : TEXT("ResultStrong"));
        const TCHAR* WeakCat   = (I == 0) ? TEXT("Cheers") : ((I == 1) ? TEXT("DrinkWeak")   : TEXT("ResultWeak"));
        FK2Val CatStr = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
            FK2Arg::Named(TEXT("A"), F.Str(StrongCat)),
            FK2Arg::Named(TEXT("B"), F.Str(WeakCat)),
            FK2Arg::Named(TEXT("bPickA"), F.Var(TEXT("bLastFamDrinkStrong"))),
        });
        FK2Val CatNm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { CatStr });
        FK2Val ClipRow = F.CallOn(F.Obj(Femme->GetDefaultObject(), Femme), Femme, TEXT("ResolveDGRAnimClip"), {
            FK2Arg::Named(TEXT("Category"),   CatNm),
            FK2Arg::Named(TEXT("Level"),      F.Var(TEXT("CurrentLevel"))),
            FK2Arg::Named(TEXT("FamAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
            FK2Arg::Named(TEXT("Round"),      F.Var(TEXT("CurrentRound"))),
        });
        F.TryRow(DT, ClipRow, [&](const FK2Val& Row) {
            FK2Val FrF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Row.Field(TEXT("TotalFrames")) });
            FK2Val Dur = FrF / Row.Field(TEXT("FPS"));
            FK2Val EffDur = (I == 2)
                ? F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { Dur, F.Float(1.65f) })
                : Dur;
            F.Set(TEXT("L_Duration"), F.Var(TEXT("L_Duration")) + EffDur);

            if (I == 0) {
                F.Set(TEXT("L_CheerDur"), Dur);
            } else if (I == 1) {
                struct FVoiceWait { const TCHAR* Row; float Sec; };
                static const FVoiceWait Waits[] = {
                    { TEXT("DA_FamAnim_Drink_Strong_A_00"), 2.2f },
                    { TEXT("DA_FamAnim_Drink_Strong_B_00"), 2.6f },
                    { TEXT("DA_FamAnim_Drink_Strong_C_00"), 3.4f },
                    { TEXT("DA_FamAnim_Drink_Weak_A_00"),   1.8f },
                    { TEXT("DA_FamAnim_Drink_Weak_B_00"),   2.6f },
                    { TEXT("DA_FamAnim_Drink_Weak_C_00"),   3.2f },
                };
                FK2Val WaitSec = F.Float(2.2f);
                for (const FVoiceWait& W : Waits) {
                    WaitSec = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                        FK2Arg::Named(TEXT("A"), F.Float(W.Sec)),
                        FK2Arg::Named(TEXT("B"), WaitSec),
                        FK2Arg::Named(TEXT("bPickA"), ClipRow == F.Name(W.Row)),
                    });
                }
                F.Set(TEXT("L_DrinkEnd"), F.Var(TEXT("L_CheerDur")) + WaitSec);
            }
        });
    }
    F.Set(TEXT("Duration"), F.Var(TEXT("L_Duration")) + F.Float(0.25f));
    F.Set(TEXT("DrinkEndDuration"), F.Var(TEXT("L_DrinkEnd")));
    F.End();
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
