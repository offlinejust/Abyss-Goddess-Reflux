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
#include "Materials/MaterialInterface.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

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

    UCanvasPanel* Container = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FlashbackContainer"));
    Container->SetVisibility(ESlateVisibility::Collapsed);
    Container->SetClipping(EWidgetClipping::ClipToBounds);
    if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(Container)) {
        CS->SetAnchors(FAnchors(0.08f, 0.06f, 0.92f, 0.90f));
        CS->SetOffsets(FMargin(0.0f));
        CS->SetZOrder(15);
    }

    auto AddLayerImg = [&](const TCHAR* Name, float OversizeMargin, int32 ZOrd) {
        UImage* Img = WBP->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Img->SetVisibility(ESlateVisibility::HitTestInvisible);
        Img->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
        if (UCanvasPanelSlot* S = Container->AddChildToCanvas(Img)) {
            S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
            S->SetOffsets(FMargin(-OversizeMargin, -OversizeMargin, -OversizeMargin, -OversizeMargin));
            S->SetZOrder(ZOrd);
        }
    };

    AddLayerImg(TEXT("ImgFlashbackMist"), 0.0f,   1);
    AddLayerImg(TEXT("ImgMistSmokeA"),    110.0f, 2);
    AddLayerImg(TEXT("ImgMistSmokeB"),    110.0f, 3);

    FK2Emitter::AddVariable(WBP, TEXT("bFlashbackActive"), FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FlashbackElapsed"), FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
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
        Infra::SetWidgetVisibility(F, TEXT("FlashbackContainer"), ESlateVisibility::Collapsed);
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
                K2Ops::MakeLinearColor(F, 0.92f, 0.56f, 0.88f, 0.72f),
                K2Ops::SelectColor(F, IsSilver,
                    K2Ops::MakeLinearColor(F, 0.74f, 0.84f, 0.98f, 0.72f),
                    K2Ops::SelectColor(F, IsGold,
                        K2Ops::MakeLinearColor(F, 0.98f, 0.82f, 0.42f, 0.72f),
                        K2Ops::MakeLinearColor(F, 0.96f, 0.44f, 0.56f, 0.72f))));

            FK2Val Tex      = F.LoadAsset(ArtPath, UTexture2D::StaticClass());
            FK2Val SmokeTex = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/T_DGR_MistSmoke.T_DGR_MistSmoke")), UTexture2D::StaticClass());
            F.If(Tex.IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                    FK2Arg::Named(TEXT("Texture"),    Tex),
                    FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
                });
                F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), { FK2Arg::Named(TEXT("InOpacity"), F.Float(0.0f)) });
                F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), { FK2Arg::Named(TEXT("Translation"), K2Ops::MakeVector2D(F, F.Float(0.0f), F.Float(0.0f))) });
                F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderScale"), { FK2Arg::Named(TEXT("Scale"), K2Ops::MakeVector2D(F, F.Float(0.95f), F.Float(0.95f))) });

                F.IfElse(SmokeTex.IsValidObj(), [&] {
                    for (const TCHAR* SN : { TEXT("ImgMistSmokeA"), TEXT("ImgMistSmokeB") }) {
                        Infra::SetWidgetVisibility(F, SN, ESlateVisibility::HitTestInvisible);
                        F.CallOn(F.Var(SN), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                            FK2Arg::Named(TEXT("Texture"),    SmokeTex),
                            FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
                        });
                        F.CallOn(F.Var(SN), UImage::StaticClass(), TEXT("SetColorAndOpacity"), { FK2Arg::Named(TEXT("InColorAndOpacity"), Tint) });
                        F.CallOn(F.Var(SN), UWidget::StaticClass(), TEXT("SetRenderOpacity"), { FK2Arg::Named(TEXT("InOpacity"), F.Float(0.0f)) });
                        F.CallOn(F.Var(SN), UWidget::StaticClass(), TEXT("SetRenderTranslation"), { FK2Arg::Named(TEXT("Translation"), K2Ops::MakeVector2D(F, F.Float(0.0f), F.Float(0.0f))) });
                        F.CallOn(F.Var(SN), UWidget::StaticClass(), TEXT("SetRenderScale"), { FK2Arg::Named(TEXT("Scale"), K2Ops::MakeVector2D(F, F.Float(1.0f), F.Float(1.0f))) });
                    }
                }, [&] {
                    Infra::SetWidgetVisibility(F, TEXT("ImgMistSmokeA"), ESlateVisibility::Collapsed);
                    Infra::SetWidgetVisibility(F, TEXT("ImgMistSmokeB"), ESlateVisibility::Collapsed);
                });

                F.Set(TEXT("bFlashbackActive"),   true);
                F.Set(TEXT("bAbsorbAnimPlaying"), true);
                F.Set(TEXT("FlashbackElapsed"),   0.0f);
                F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                    F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
                });
                Infra::SetWidgetVisibility(F, TEXT("BtnSkipAbsorbAnim"),  ESlateVisibility::Collapsed);
                Infra::SetWidgetVisibility(F, TEXT("FlashbackContainer"), ESlateVisibility::HitTestInvisible);
                FK2Val SConf = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Confess.SW_DGR_Soul_Confess")), USoundBase::StaticClass());
                F.If(SConf.IsValidObj(), [&] {
                    F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                        FK2Arg::Named(TEXT("Sound"), SConf),
                        FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(1.0f)),
                    });
                });
                // 1.0s hold with drifting colored smoke -> DismissiveWave + grunt -> dissolve & scatter; 4.2s fail-safe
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
            FK2Val FadeIn    = K2Ops::ClampFloat(Ev, T / 0.25f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val Wave      = K2Ops::ClampFloat(Ev, (T - 1.00f) / 1.80f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val ArtFade   = K2Ops::ClampFloat(Ev, (Ev.Float(2.90f) - T) / 1.40f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val SmokeFade = K2Ops::ClampFloat(Ev, (Ev.Float(3.80f) - T) / 1.10f, Ev.Float(0.0f), Ev.Float(1.0f));
            FK2Val ArtAlpha  = K2Ops::FMin(Ev, FadeIn, ArtFade) * Ev.Float(0.88f);
            FK2Val SmkAlpha  = K2Ops::FMin(Ev, FadeIn, SmokeFade) * Ev.Float(0.75f);

            // Core flashback artwork: subtle breathe during 1.0s hold, then sweep & expand as hand waves it away
            FK2Val ArtScale  = Ev.Float(0.95f) + FadeIn * Ev.Float(0.05f) + Wave * Ev.Float(0.24f);
            FK2Val ArtShiftX = Wave * Ev.Float(-130.0f);
            FK2Val ArtShiftY = Wave * Ev.Float(-35.0f);
            Ev.CallOn(Ev.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), { FK2Arg::Named(TEXT("InOpacity"), ArtAlpha) });
            Ev.CallOn(Ev.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderScale"), { FK2Arg::Named(TEXT("Scale"), K2Ops::MakeVector2D(Ev, ArtScale, ArtScale)) });
            Ev.CallOn(Ev.Var(TEXT("ImgFlashbackMist")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), { FK2Arg::Named(TEXT("Translation"), K2Ops::MakeVector2D(Ev, ArtShiftX, ArtShiftY)) });

            // Smoke layer A: drifts continuously left-up and billows out on wave
            FK2Val SmkAScale = Ev.Float(1.00f) + T * Ev.Float(0.06f) + Wave * Ev.Float(0.32f);
            FK2Val SmkAX     = T * Ev.Float(-26.0f) - Wave * Ev.Float(165.0f);
            FK2Val SmkAY     = T * Ev.Float(-14.0f) - Wave * Ev.Float(45.0f);
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeA")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), { FK2Arg::Named(TEXT("InOpacity"), SmkAlpha) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeA")), UWidget::StaticClass(), TEXT("SetRenderScale"), { FK2Arg::Named(TEXT("Scale"), K2Ops::MakeVector2D(Ev, SmkAScale, SmkAScale)) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeA")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), { FK2Arg::Named(TEXT("Translation"), K2Ops::MakeVector2D(Ev, SmkAX, SmkAY)) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeA")), UWidget::StaticClass(), TEXT("SetRenderTransformAngle"), { FK2Arg::Named(TEXT("Angle"), T * Ev.Float(4.5f)) });

            // Smoke layer B: counter-drifts right-up and scatters outward on wave
            FK2Val SmkBScale = Ev.Float(1.06f) + T * Ev.Float(0.05f) + Wave * Ev.Float(0.28f);
            FK2Val SmkBX     = T * Ev.Float(22.0f) - Wave * Ev.Float(95.0f);
            FK2Val SmkBY     = T * Ev.Float(-18.0f) + Wave * Ev.Float(30.0f);
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeB")), UWidget::StaticClass(), TEXT("SetRenderOpacity"), { FK2Arg::Named(TEXT("InOpacity"), SmkAlpha * Ev.Float(0.85f)) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeB")), UWidget::StaticClass(), TEXT("SetRenderScale"), { FK2Arg::Named(TEXT("Scale"), K2Ops::MakeVector2D(Ev, -SmkBScale, SmkBScale)) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeB")), UWidget::StaticClass(), TEXT("SetRenderTranslation"), { FK2Arg::Named(TEXT("Translation"), K2Ops::MakeVector2D(Ev, SmkBX, SmkBY)) });
            Ev.CallOn(Ev.Var(TEXT("ImgMistSmokeB")), UWidget::StaticClass(), TEXT("SetRenderTransformAngle"), { FK2Arg::Named(TEXT("Angle"), T * Ev.Float(-3.8f)) });

            Ev.If(T >= 3.80f, [&] {
                Ev.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), Ev.Bool(false)) });
            });
        });
        Ev.End();
    }
}

} // namespace DGRK2
