#include "DGRK2FlashbackMist.h"

#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRMaterialBuilder.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommunicationComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "EShoutType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

UMaterialInterface* BuildFlashbackMistMaterial(
    UTexture2D* DefaultArtTex,
    UTexture2D* MistShapeTex,
    UTexture2D* MistNoiseTex,
    FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/UI/Flashback"), TEXT("M_DGR_FlashbackMist"), OutErr, true)) {
        return nullptr;
    }
    MB.SetUIDomain(BLEND_Translucent);

    // Base UV + scalar parameters driven at runtime by W_DGR_SoulReplaceHUD timer
    auto* UV          = MB.AddExpr<UMaterialExpressionTextureCoordinate>();
    auto* UMask       = MB.MaskChannel(UV, true, false);
    auto* VMask       = MB.MaskChannel(UV, false, true);
    auto* DissolveP   = MB.ScalarParam(TEXT("Dissolve"), 0.0f);
    auto* WaveSweepP  = MB.ScalarParam(TEXT("WaveSweep"), 0.0f);
    auto* MasterAlpP  = MB.ScalarParam(TEXT("MasterAlpha"), 1.0f);
    auto* SmokeTintP  = MB.VectorParam(TEXT("SmokeTint"), FLinearColor(0.82f, 0.70f, 0.90f, 1.0f));

    // Two drifting smoke layers (always moving slowly, even during 1.0s hold)
    auto* PanA   = MB.Panner(UV,  0.045f, -0.032f);
    auto* PanB   = MB.Panner(MB.Mul(UV, MB.Const(1.65f)), -0.038f, -0.055f);
    auto* NoiseA = MB.TextureParam(TEXT("MistNoiseTex"), MistNoiseTex, PanA);
    auto* NoiseB = MB.TextureParam(TEXT("MistNoiseTexB"), MistNoiseTex, PanB);
    auto* N1     = MB.MaskChannel(NoiseA, true, false);
    auto* N2     = MB.MaskChannel(NoiseB, true, false);
    auto* SmokeN = MB.Mul(MB.Add(N1, N2), MB.Const(0.5f)); // 0..1 moving smoke density

    // Centered turbulence offset (-0.5..+0.5) amplified by WaveSweep (hand swipe) + Dissolve
    auto* Turb = MB.Sub(SmokeN, MB.Const(0.5f));
    auto* DistortAmt = MB.Add(MB.Const(0.012f), MB.Mul(WaveSweepP, MB.Const(0.085f)));
    auto* Du = MB.Mul(Turb, DistortAmt);
    auto* Dv = MB.Mul(MB.Sub(N2, MB.Const(0.5f)), MB.Mul(DistortAmt, MB.Const(1.25f)));
    auto* WarpedUV = MB.Append(MB.Add(UMask, Du), MB.Add(VMask, Dv));

    // Sample flashback artwork & organic rounded-ragged mist shape mask
    auto* ArtSample   = MB.TextureParam(TEXT("FlashbackTex"), DefaultArtTex, WarpedUV);
    auto* ShapeSample = MB.TextureParam(TEXT("MistShapeTex"), MistShapeTex, WarpedUV);
    auto* ShapeMask   = MB.MaskChannel(ShapeSample, true, false);

    // Core image dissolves into wispy smoke along noise field as Dissolve goes 0 -> 1
    // CoreMask = Clamp01((ShapeMask - Dissolve*1.15 + (SmokeN - 0.5)*0.45) * 2.2)
    auto* NoiseShift = MB.Mul(Turb, MB.Const(0.45f));
    auto* CoreRaw    = MB.Sub(MB.Add(ShapeMask, NoiseShift), MB.Mul(DissolveP, MB.Const(1.15f)));
    auto* CoreMask   = MB.Clamp01(MB.Mul(CoreRaw, MB.Const(2.2f)));

    // Ambient colored smoke halo around edges & lingering wisps during breakup
    // HaloMask = Clamp01(ShapeMask * (0.35 + SmokeN*0.85) * (1.0 - Dissolve*0.85))
    auto* SmokeFade  = MB.Clamp01(MB.Sub(MB.Const(1.0f), MB.Mul(DissolveP, MB.Const(0.85f))));
    auto* HaloDense  = MB.Add(MB.Const(0.32f), MB.Mul(SmokeN, MB.Const(0.88f)));
    auto* HaloMask   = MB.Clamp01(MB.Mul(MB.Mul(ShapeMask, HaloDense), SmokeFade));

    // Color blends artwork core into colored smoke wisps (tinted by artwork color + SmokeTint)
    auto* ColoredSmoke = MB.Lerp(ArtSample, SmokeTintP, MB.Const(0.42f));
    auto* FinalColor   = MB.Lerp(ColoredSmoke, ArtSample, CoreMask);

    // Combined opacity: core + smoke halo, multiplied by MasterAlpha
    auto* CombinedAlpha = MB.Clamp01(MB.Add(CoreMask, MB.Mul(HaloMask, MB.Const(0.55f))));
    auto* FinalOpacity  = MB.Clamp01(MB.Mul(CombinedAlpha, MasterAlpP));

    // In UE4 MD_UI materials, EmissiveColor is FinalColor and Opacity is FinalOpacity
    MB.Mat->EmissiveColor.Expression = FinalColor;
    MB.Mat->Opacity.Expression       = FinalOpacity;

    return MB.FinalizeAndSave(OutErr);
}

UMaterialInterface* BuildScannerLaserMaterial(FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_ScannerLaser"), OutErr, true)) {
        return nullptr;
    }
    MB.SetUnlit(BLEND_Additive, true);
    auto* Col = MB.VectorParam(TEXT("LaserColor"), FLinearColor(0.08f, 0.92f, 1.0f, 1.0f));
    MB.Mat->EmissiveColor.Expression = MB.Mul(Col, MB.Const(6.5f));
    MB.Mat->Opacity.Expression       = MB.Const(0.88f);
    return MB.FinalizeAndSave(OutErr);
}

void AddFlashbackMistWidgetAndVars(UWidgetBlueprint* WBP, UCanvasPanel* RootCanvas, FK2Diag& Diag) {
    if (!WBP || !WBP->WidgetTree || !RootCanvas) return;
    UImage* Img = WBP->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgFlashbackMist"));
    Img->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img)) {
        S->SetAnchors(FAnchors(0.08f, 0.06f, 0.92f, 0.90f));
        S->SetOffsets(FMargin(0.0f));
        S->SetZOrder(15);
    }
    FK2Emitter::AddVariable(WBP, TEXT("bFlashbackActive"), FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FlashbackElapsed"), FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FlashbackMistMID"), FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), {}, Diag);
}

void EmitFlashbackMistFunctions(UWidgetBlueprint* WBP, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType NameT = FK2Emitter::PinName();

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("StopFlashbackMist"), Diag);
        K2Ops::ClearSelfTimer(F, TEXT("TickFlashbackMist"));
        K2Ops::ClearSelfTimer(F, TEXT("TriggerFlashbackWave"));
        K2Ops::ClearSelfTimer(F, TEXT("OnAbsorbAnimFinished"));
        F.Set(TEXT("bFlashbackActive"), false);
        F.Set(TEXT("FlashbackElapsed"), 0.0f);
        Infra::SetWidgetVisibility(F, TEXT("ImgFlashbackMist"), ESlateVisibility::Collapsed);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("StartFlashbackMist"), Diag, {
            FK2ParamSpec::In(TEXT("SoulRowName"), NameT),
            FK2ParamSpec::Out(TEXT("bStarted"),   BoolT),
        });
        F.Set(TEXT("bStarted"), false);
        FK2Val RowS = K2Ops::NameToString(F, F.Param(TEXT("SoulRowName")));
        FK2Val IsLust   = F.Param(TEXT("SoulRowName")) == F.Name(TEXT("DA_Soul_Unique_Lust01"));
        FK2Val IsSilver = F.Param(TEXT("SoulRowName")) == F.Name(TEXT("DA_Soul_Special_Silver01"));
        FK2Val IsGold   = F.Param(TEXT("SoulRowName")) == F.Name(TEXT("DA_Soul_Special_Gold01"));
        FK2Val IsRose   = K2Ops::StringContains(F, RowS, F.Str(TEXT("Rose")));
        FK2Val AnyStory = F.BoolOr(F.BoolOr(IsLust, IsSilver), F.BoolOr(IsGold, IsRose));
        F.If(AnyStory, [&] {
            FK2Val ArtPath = K2Ops::SelectString(F, IsLust,
                F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/T_DGR_Flashback_Lust.T_DGR_Flashback_Lust")),
                K2Ops::SelectString(F, IsSilver,
                    F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/T_DGR_Flashback_SilverKey.T_DGR_Flashback_SilverKey")),
                    K2Ops::SelectString(F, IsGold,
                        F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/T_DGR_Flashback_GoldKey.T_DGR_Flashback_GoldKey")),
                        F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/T_DGR_Flashback_Rose.T_DGR_Flashback_Rose")))));
            FK2Val Tint = K2Ops::SelectColor(F, IsLust,
                K2Ops::MakeLinearColor(F, 0.90f, 0.56f, 0.88f, 1.0f),
                K2Ops::SelectColor(F, IsSilver,
                    K2Ops::MakeLinearColor(F, 0.72f, 0.82f, 0.96f, 1.0f),
                    K2Ops::SelectColor(F, IsGold,
                        K2Ops::MakeLinearColor(F, 0.98f, 0.82f, 0.42f, 1.0f),
                        K2Ops::MakeLinearColor(F, 0.95f, 0.42f, 0.54f, 1.0f))));

            FK2Val Mat = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/M_DGR_FlashbackMist.M_DGR_FlashbackMist")), UMaterialInterface::StaticClass());
            FK2Val Tex = F.LoadAsset(ArtPath, UTexture2D::StaticClass());
            F.IfAnd({ [&] { return Mat.IsValidObj(); }, [&] { return Tex.IsValidObj(); } }, [&] {
                F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UImage::StaticClass(), TEXT("SetBrushFromMaterial"), {
                    FK2Arg::Named(TEXT("Material"), Mat),
                });
                FK2Val MID = F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UImage::StaticClass(), TEXT("GetDynamicMaterial"));
                F.Set(TEXT("FlashbackMistMID"), MID);
                F.If(MID.IsValidObj(), [&] {
                    K2Ops::SetMIDTexture(F, MID, TEXT("FlashbackTex"), Tex);
                    K2Ops::SetMIDVector(F,  MID, TEXT("SmokeTint"),    Tint);
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Dissolve"),     F.Float(0.0f));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("WaveSweep"),    F.Float(0.0f));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("MasterAlpha"),  F.Float(0.0f));
                });
                F.Set(TEXT("bFlashbackActive"),   true);
                F.Set(TEXT("bAbsorbAnimPlaying"), true);
                F.Set(TEXT("FlashbackElapsed"),   0.0f);
                F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                    F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
                });
                Infra::SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"), ESlateVisibility::Collapsed);
                Infra::SetWidgetVisibility(F, TEXT("ImgFlashbackMist"),  ESlateVisibility::HitTestInvisible);
                FK2Val SConf = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Confess.SW_DGR_Soul_Confess")), USoundBase::StaticClass());
                F.If(SConf.IsValidObj(), [&] {
                    F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                        FK2Arg::Named(TEXT("Sound"), SConf),
                        FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(1.0f)),
                    });
                });
                // 1.0s hold with moving colored smoke -> DismissiveWave + grunt -> dissolve into smoke; 4.2s fail-safe
                K2Ops::SetSelfTimer(F, TEXT("TickFlashbackMist"),    F.Float(0.033f), true);
                K2Ops::SetSelfTimer(F, TEXT("TriggerFlashbackWave"), F.Float(1.00f),  false);
                K2Ops::SetSelfTimer(F, TEXT("OnAbsorbAnimFinished"), F.Float(4.20f),  false);
                F.Set(TEXT("bStarted"), true);
            });
        });
        F.End();
    }
}

void EmitFlashbackMistTickEvents(UWidgetBlueprint* WBP, FK2Diag& Diag) {
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("TriggerFlashbackWave"), Diag);
        Ev.If(Ev.Var(TEXT("bFlashbackActive")), [&] {
            Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("DismissiveWave"))) });
            FK2Val PC = Ev.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
            Ev.If(PC.IsValidObj(), [&] {
                Ev.TryCast(Ev.CallOn(PC, AController::StaticClass(), TEXT("K2_GetPawn")), APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                    FK2Val Comm = Ev.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"));
                    Ev.If(Comm.IsValidObj(), [&] {
                        Ev.CallOn(Comm, UCommunicationComponent::StaticClass(), TEXT("Shout"), {
                            FK2Arg::Named(TEXT("NewShout"), Ev.Enum(StaticEnum<EShoutType>(), static_cast<int64>(EShoutType::StandingDown))),
                        });
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("TickFlashbackMist"), Diag);
        Ev.If(Ev.Var(TEXT("bFlashbackActive")), [&] {
            Ev.Set(TEXT("FlashbackElapsed"), Ev.Var(TEXT("FlashbackElapsed")) + 0.033f);
            FK2Val T = Ev.Var(TEXT("FlashbackElapsed"));
            FK2Val FadeIn  = K2Ops::ClampFloat(Ev, T / 0.25f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val FadeOut = K2Ops::ClampFloat(Ev, (Ev.Float(3.80f) - T) / 0.60f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val Alpha   = K2Ops::FMin(Ev, FadeIn, FadeOut);
            FK2Val Wave    = K2Ops::ClampFloat(Ev, (T - 1.00f) / 1.40f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val Diss    = K2Ops::ClampFloat(Ev, (T - 1.20f) / 2.40f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val MID     = Ev.Var(TEXT("FlashbackMistMID"));
            Ev.If(MID.IsValidObj(), [&] {
                K2Ops::SetMIDScalar(Ev, MID, TEXT("MasterAlpha"), Alpha);
                K2Ops::SetMIDScalar(Ev, MID, TEXT("WaveSweep"),   Wave);
                K2Ops::SetMIDScalar(Ev, MID, TEXT("Dissolve"),    Diss);
            });
            Ev.If(T >= 3.80f, [&] {
                Ev.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), Ev.Bool(false)) });
            });
        });
        Ev.End();
    }
}

} // namespace DGRK2
