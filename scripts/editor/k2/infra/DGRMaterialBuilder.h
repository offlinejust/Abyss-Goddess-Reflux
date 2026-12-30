#pragma once

#include "CoreMinimal.h"
#include "AssetRegistryModule.h"
#include "HAL/FileManager.h"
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
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

namespace DGRK2 {
namespace Infra {

struct FSubUVSamplerResult {
    UMaterialExpressionTextureSampleParameter2D* TextureSample = nullptr;
    UMaterialExpressionComponentMask* UMask = nullptr;
    UMaterialExpressionComponentMask* VMask = nullptr;
    UMaterialExpressionScalarParameter* ColsParam = nullptr;
    UMaterialExpressionScalarParameter* RowsParam = nullptr;
    UMaterialExpressionScalarParameter* FrameParam = nullptr;
};

class FMaterialGraphBuilder {
public:
    UMaterial* Mat = nullptr;
    UPackage* Pkg = nullptr;
    FString FullPkgPath;

    bool Begin(const FString& PackagePath, const FString& AssetName, FString& OutErr, bool bFreshReplace = false) {
        FullPkgPath = PackagePath / AssetName;
        if (bFreshReplace) {
            Pkg = CreatePackage(*FullPkgPath);
            if (!Pkg) { OutErr = FString::Printf(TEXT("Failed to create package %s"), *FullPkgPath); return false; }
            Pkg->FullyLoad();
            if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, FName(*AssetName))) {
                Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
                Old->ClearFlags(RF_Public | RF_Standalone);
            }
            Mat = NewObject<UMaterial>(Pkg, FName(*AssetName), RF_Public | RF_Standalone);
        } else {
            Mat = LoadObject<UMaterial>(nullptr, *(FullPkgPath + TEXT(".") + AssetName));
            Pkg = Mat ? Mat->GetOutermost() : CreatePackage(*FullPkgPath);
            if (!Pkg) { OutErr = FString::Printf(TEXT("Failed to open package %s"), *FullPkgPath); return false; }
            Pkg->FullyLoad();
            if (!Mat) {
                Mat = NewObject<UMaterial>(Pkg, FName(*AssetName), RF_Public | RF_Standalone);
            }
        }
        if (!Mat) { OutErr = FString::Printf(TEXT("Failed to create UMaterial %s"), *AssetName); return false; }
        Mat->PreEditChange(nullptr);
        Mat->Expressions.Empty();
        Mat->EmissiveColor.Expression = nullptr;
        Mat->OpacityMask.Expression = nullptr;
        Mat->Opacity.Expression = nullptr;
        return true;
    }

    bool BeginTransient(const TCHAR* AssetName) {
        Mat = NewObject<UMaterial>(GetTransientPackage(), FName(AssetName), RF_Transient);
        if (!Mat) return false;
        Mat->Expressions.Empty();
        return true;
    }

    void SetUnlit(EBlendMode BlendMode, bool bTwoSided = true, float ClipValue = 0.35f) {
        Mat->BlendMode = BlendMode;
        Mat->SetShadingModel(MSM_Unlit);
        Mat->TwoSided = bTwoSided;
        if (BlendMode == BLEND_Masked) {
            Mat->OpacityMaskClipValue = ClipValue;
        }
    }

    void SetUIDomain(EBlendMode BlendMode = BLEND_Translucent) {
        Mat->MaterialDomain = MD_UI;
        Mat->BlendMode = BlendMode;
    }

    template <typename TExpr>
    TExpr* AddExpr() {
        TExpr* E = NewObject<TExpr>(Mat);
        Mat->Expressions.Add(E);
        return E;
    }

    UMaterialExpressionScalarParameter* ScalarParam(FName ParamName, float DefaultVal) {
        auto* P = AddExpr<UMaterialExpressionScalarParameter>();
        P->ParameterName = ParamName;
        P->DefaultValue = DefaultVal;
        return P;
    }

    UMaterialExpressionVectorParameter* VectorParam(FName ParamName, const FLinearColor& DefaultVal) {
        auto* P = AddExpr<UMaterialExpressionVectorParameter>();
        P->ParameterName = ParamName;
        P->DefaultValue = DefaultVal;
        return P;
    }

    UMaterialExpressionTextureSampleParameter2D* TextureParam(
        FName ParamName, UTexture* DefaultTex = nullptr, UMaterialExpression* UVExpr = nullptr) {
        auto* P = AddExpr<UMaterialExpressionTextureSampleParameter2D>();
        P->ParameterName = ParamName;
        if (DefaultTex) P->Texture = DefaultTex;
        if (UVExpr) P->Coordinates.Expression = UVExpr;
        return P;
    }

    UMaterialExpressionConstant* Const(float Val) {
        auto* C = AddExpr<UMaterialExpressionConstant>();
        C->R = Val;
        return C;
    }

    UMaterialExpressionComponentMask* MaskChannel(UMaterialExpression* Input, bool bR, bool bG) {
        auto* M = AddExpr<UMaterialExpressionComponentMask>();
        M->R = bR; M->G = bG; M->B = false; M->A = false;
        M->Input.Expression = Input;
        return M;
    }

    UMaterialExpressionAdd* Add(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionAdd>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionSubtract* Sub(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionSubtract>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionMultiply* Mul(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionMultiply>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionDivide* Div(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionDivide>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionFmod* Fmod(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionFmod>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionFloor* Floor(UMaterialExpression* In) {
        auto* N = AddExpr<UMaterialExpressionFloor>(); N->Input.Expression = In; return N;
    }
    UMaterialExpressionAppendVector* Append(UMaterialExpression* A, UMaterialExpression* B) {
        auto* N = AddExpr<UMaterialExpressionAppendVector>(); N->A.Expression = A; N->B.Expression = B; return N;
    }
    UMaterialExpressionLinearInterpolate* Lerp(UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha) {
        auto* N = AddExpr<UMaterialExpressionLinearInterpolate>();
        N->A.Expression = A; N->B.Expression = B; N->Alpha.Expression = Alpha;
        return N;
    }
    UMaterialExpressionClamp* Clamp01(UMaterialExpression* In) {
        auto* N = AddExpr<UMaterialExpressionClamp>();
        N->Input.Expression = In; N->MinDefault = 0.0f; N->MaxDefault = 1.0f;
        return N;
    }
    UMaterialExpressionTime* Time() {
        return AddExpr<UMaterialExpressionTime>();
    }
    UMaterialExpressionPanner* Panner(UMaterialExpression* Coord, float SpeedX, float SpeedY) {
        auto* N = AddExpr<UMaterialExpressionPanner>();
        if (Coord) N->Coordinate.Expression = Coord;
        N->SpeedX = SpeedX; N->SpeedY = SpeedY;
        return N;
    }

    FSubUVSamplerResult BuildSubUVSampler(FName TexParamName = TEXT("SubUVTex"), float SafeInset = 0.006f) {
        FSubUVSamplerResult Res;
        auto* UV = AddExpr<UMaterialExpressionTextureCoordinate>();
        Res.UMask = MaskChannel(UV, true, false);
        Res.VMask = MaskChannel(UV, false, true);
        Res.ColsParam = ScalarParam(TEXT("Cols"), 1.0f);
        Res.RowsParam = ScalarParam(TEXT("Rows"), 1.0f);
        Res.FrameParam = ScalarParam(TEXT("FrameIndex"), 0.0f);

        auto* ColIdx = Floor(Fmod(Res.FrameParam, Res.ColsParam));
        auto* RowIdx = Floor(Div(Res.FrameParam, Res.ColsParam));

        UMaterialExpression* USafe = Res.UMask;
        UMaterialExpression* VSafe = Res.VMask;
        if (SafeInset > 0.0f) {
            auto* Scale = Const(1.0f - 2.0f * SafeInset);
            auto* Bias = Const(SafeInset);
            USafe = Add(Mul(Res.UMask, Scale), Bias);
            VSafe = Add(Mul(Res.VMask, Scale), Bias);
        }

        auto* SubU = Div(Add(USafe, ColIdx), Res.ColsParam);
        auto* SubV = Div(Add(VSafe, RowIdx), Res.RowsParam);
        auto* SubUV = Append(SubU, SubV);
        Res.TextureSample = TextureParam(TexParamName, nullptr, SubUV);
        return Res;
    }

    UMaterialInterface* FinalizeAndSave(FString& OutErr) {
        if (!Mat || !Pkg) {
            OutErr = FString::Printf(TEXT("FinalizeAndSave(%s): material or package is null (transient?)"), *FullPkgPath);
            return nullptr;
        }
        Mat->PostEditChange();
        Pkg->MarkPackageDirty();
        FAssetRegistryModule::AssetCreated(Mat);
        const FString Filename = FPackageName::LongPackageNameToFilename(
            FullPkgPath, FPackageName::GetAssetPackageExtension());
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
        if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename,
                                   GError, nullptr, false, true, SAVE_NoError)) {
            OutErr = FString::Printf(TEXT("Failed to save material %s"), *FullPkgPath);
            return nullptr;
        }
        return Mat;
    }
};

} // namespace Infra
} // namespace DGRK2
