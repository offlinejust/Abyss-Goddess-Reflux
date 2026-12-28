#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRMaterialBuilder.h"

#include "Engine/DataTable.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialInterface.h"

namespace DGRK2 {

UMaterialInterface* BuildOrUpdateSubUVBillboardMaterial(FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/Media/Materials"), TEXT("M_DGR_FemmeBillboard_SubUV"), OutErr, false)) return nullptr;
    MB.SetUnlit(BLEND_Masked, true, 0.35f);

    // ~3-texel tile inset (0.006) eliminates top-edge wrap bleed
    Infra::FSubUVSamplerResult SubUV = MB.BuildSubUVSampler(TEXT("SubUVTex"), 0.006f);
    auto* BrightP       = MB.ScalarParam(TEXT("Brightness"), 0.94f);
    auto* ContrastGamma = MB.ScalarParam(TEXT("ContrastGamma"), 1.0f);

    // Lipsync mouth overlay on raw UMask/VMask
    auto* MouthEnable = MB.ScalarParam(TEXT("MouthEnable"), 0.0f);
    auto* MouthPosU   = MB.ScalarParam(TEXT("MouthPosU"),   0.48f);
    auto* MouthPosV   = MB.ScalarParam(TEXT("MouthPosV"),   0.39f);
    auto* MouthSizeU  = MB.ScalarParam(TEXT("MouthSizeU"),  0.03f);
    auto* MouthSizeV  = MB.ScalarParam(TEXT("MouthSizeV"),  0.03f);

    auto* MU = MB.Div(MB.Sub(SubUV.UMask, MouthPosU), MouthSizeU);
    auto* MV = MB.Div(MB.Sub(SubUV.VMask, MouthPosV), MouthSizeV);
    auto* MouthTex = MB.TextureParam(TEXT("MouthTex"), nullptr, MB.Append(MU, MV));

    auto* C0 = MB.Const(0.0f);
    auto* C1 = MB.Const(1.0f);
    auto MakeInRange = [&](UMaterialExpression* Val) {
        auto* Ge0 = MB.AddExpr<UMaterialExpressionIf>();
        Ge0->A.Expression = Val; Ge0->B.Expression = C0;
        Ge0->AGreaterThanB.Expression = C1; Ge0->AEqualsB.Expression = C1; Ge0->ALessThanB.Expression = C0;
        auto* Le1 = MB.AddExpr<UMaterialExpressionIf>();
        Le1->A.Expression = Val; Le1->B.Expression = C1;
        Le1->AGreaterThanB.Expression = C0; Le1->AEqualsB.Expression = C1; Le1->ALessThanB.Expression = C1;
        return MB.Mul(Ge0, Le1);
    };

    auto* InBox = MB.Mul(MakeInRange(MU), MakeInRange(MV));
    auto* MAlph1 = MB.AddExpr<UMaterialExpressionMultiply>();
    MAlph1->A.Expression = InBox;
    MAlph1->B.Connect(4, MouthTex);
    auto* MAlph = MB.Mul(MAlph1, MouthEnable);

    auto* LerpC = MB.AddExpr<UMaterialExpressionLinearInterpolate>();
    LerpC->A.Connect(0, SubUV.TextureSample);
    LerpC->B.Connect(0, MouthTex);
    LerpC->Alpha.Expression = MAlph;

    auto* PowC = MB.AddExpr<UMaterialExpressionPower>();
    PowC->Base.Expression     = LerpC;
    PowC->Exponent.Expression = ContrastGamma;

    MB.Mat->EmissiveColor.Expression = MB.Mul(PowC, BrightP);
    MB.Mat->OpacityMask.Connect(4, SubUV.TextureSample);
    return MB.FinalizeAndSave(OutErr);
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
        CurZ = K2Ops::SelectFloat(F, RowName == F.Name(E.Row), F.Float(E.Z), CurZ);
    }
    return K2Ops::MakeVector(F, F.Float(0.0f), F.Float(0.0f), CurZ);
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
    F.Local(TEXT("L_Duration"), F.Float(0.0f));
    F.Local(TEXT("L_DrinkEnd"), F.Float(0.0f));
    F.Local(TEXT("L_CheerDur"), F.Float(0.0f));

    for (int32 I = 0; I < 3; ++I) {
        const TCHAR* StrongCat = (I == 0) ? TEXT("Cheers") : ((I == 1) ? TEXT("DrinkStrong") : TEXT("ResultStrong"));
        const TCHAR* WeakCat   = (I == 0) ? TEXT("Cheers") : ((I == 1) ? TEXT("DrinkWeak")   : TEXT("ResultWeak"));
        FK2Val CatStr = K2Ops::SelectString(F, F.Var(TEXT("bLastFamDrinkStrong")), F.Str(StrongCat), F.Str(WeakCat));
        FK2Val ClipRow = F.CallOn(F.Obj(Femme->GetDefaultObject(), Femme), Femme, TEXT("ResolveDGRAnimClip"), {
            FK2Arg::Named(TEXT("Category"),   K2Ops::StringToName(F, CatStr)),
            FK2Arg::Named(TEXT("Level"),      F.Var(TEXT("CurrentLevel"))),
            FK2Arg::Named(TEXT("FamAlcohol"), F.Var(TEXT("FamCurrentAlcohol"))),
            FK2Arg::Named(TEXT("Round"),      F.Var(TEXT("CurrentRound"))),
        });
        F.TryRow(DT, ClipRow, [&](const FK2Val& Row) {
            FK2Val Dur    = K2Ops::IntToFloat(F, Row.Field(TEXT("TotalFrames"))) / Row.Field(TEXT("FPS"));
            FK2Val EffDur = (I == 2) ? K2Ops::FMax(F, Dur, F.Float(1.65f)) : Dur;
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
                    WaitSec = K2Ops::SelectFloat(F, ClipRow == F.Name(W.Row), F.Float(W.Sec), WaitSec);
                }
                F.Set(TEXT("L_DrinkEnd"), F.Var(TEXT("L_CheerDur")) + WaitSec);
            }
        });
    }
    FK2Val MinTotal = F.Var(TEXT("L_DrinkEnd")) + 1.80f;
    F.Set(TEXT("Duration"),         K2Ops::FMax(F, F.Var(TEXT("L_Duration")) + 0.25f, MinTotal));
    F.Set(TEXT("DrinkEndDuration"), F.Var(TEXT("L_DrinkEnd")));
    F.End();
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
