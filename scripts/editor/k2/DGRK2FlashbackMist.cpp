#include "DGRK2FlashbackMist.h"

#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRMaterialBuilder.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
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

namespace {

static constexpr int32 kNumPages     = 6;
static constexpr int32 kPerPage      = 16;
static constexpr int32 kTotalFrames  = kNumPages * kPerPage; // 96 frames @ 25 fps = 3.84s
static constexpr float kFlipbookCols = 4.0f;
static constexpr float kFlipbookRows = 4.0f;

void EmitSetFlashbackCellAnchors(FK2Builder& F, const FK2Val& ColF, const FK2Val& RowF) {
    FK2Val Slot = F.Call(UWidgetLayoutLibrary::StaticClass(), TEXT("SlotAsCanvasSlot"), {
        FK2Arg::Named(TEXT("Widget"), F.Var(TEXT("ImgFlashbackMist"))),
    });
    F.If(Slot.IsValidObj(), [&] {
        FK2Val Anch = F.MakeStruct(FAnchors::StaticStruct(), {
            { TEXT("Minimum"), K2Ops::MakeVector2D(F, F.Float(0.0f) - ColF, F.Float(0.0f) - RowF) },
            { TEXT("Maximum"), K2Ops::MakeVector2D(F, F.Float(kFlipbookCols) - ColF, F.Float(kFlipbookRows) - RowF) },
        });
        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAnchors"), {
            FK2Arg::Named(TEXT("InAnchors"), Anch),
        });
    });
}

void EmitSetFlashbackPageTex(FK2Builder& F, const FK2Val& PageIdx) {
    FK2Val Pages = F.Var(TEXT("CachedFlashbackPages"));
    F.If(F.BoolAnd(PageIdx >= 0, PageIdx < F.ArrLen(Pages)), [&] {
        FK2Val Tex = F.ArrGet(Pages, PageIdx);
        F.If(Tex.IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ImgFlashbackMist")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                FK2Arg::Named(TEXT("Texture"),    Tex),
                FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
            });
        });
    });
}

} // namespace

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
        CS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        CS->SetOffsets(FMargin(0.0f));
        CS->SetZOrder(15);
    }

    UImage* Img = WBP->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgFlashbackMist"));
    Img->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* S = Container->AddChildToCanvas(Img)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, kFlipbookCols, kFlipbookRows));
        S->SetOffsets(FMargin(0.0f));
    }

    FK2Emitter::AddVariable(WBP, TEXT("bFlashbackActive"),     FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FlashbackElapsed"),     FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FlashbackCurPage"),     FK2Emitter::PinInt(),   { TEXT("-1") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CachedFlashbackPages"), FK2Emitter::PinArray(FK2Emitter::PinObject(UTexture2D::StaticClass())), {}, Diag);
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
        F.Set(TEXT("FlashbackCurPage"), -1);
        F.ArrClear(F.Var(TEXT("CachedFlashbackPages")));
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
            FK2Val Stem = K2Ops::SelectString(F, IsLust,
                F.Str(TEXT("T_DGR_Flashback_Lust")),
                K2Ops::SelectString(F, IsSilver,
                    F.Str(TEXT("T_DGR_Flashback_SilverKey")),
                    K2Ops::SelectString(F, IsGold,
                        F.Str(TEXT("T_DGR_Flashback_GoldKey")),
                        F.Str(TEXT("T_DGR_Flashback_Rose")))));

            // Preload all 6 HD 4x4 pages (96 frames @ 25fps, 1024x576/tile) up-front for zero mid-playback hitches
            F.ArrClear(F.Var(TEXT("CachedFlashbackPages")));
            for (int32 p = 0; p < kNumPages; ++p) {
                FK2Val PSuf = F.Str(FString::Printf(TEXT("_P%d"), p));
                FK2Val Path = F.Str(TEXT("/Game/DGR_Mod/UI/Flashback/")) + Stem + PSuf + F.Str(TEXT(".")) + Stem + PSuf;
                FK2Val PTex = F.LoadAsset(Path, UTexture2D::StaticClass());
                F.ArrAdd(F.Var(TEXT("CachedFlashbackPages")), PTex);
            }

            FK2Val FirstTex = F.ArrGet(F.Var(TEXT("CachedFlashbackPages")), F.Int(0));
            F.If(FirstTex.IsValidObj(), [&] {
                F.Set(TEXT("FlashbackCurPage"), 0);
                EmitSetFlashbackPageTex(F, F.Int(0));
                EmitSetFlashbackCellAnchors(F, F.Float(0.0f), F.Float(0.0f));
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
                // 96 frames @ 25fps (3.84s), ticked at 50Hz (0.020s) for silky-smooth playback without frame-skip jitter
                K2Ops::SetSelfTimer(F, TEXT("TickFlashbackMist"),    F.Float(0.020f), true);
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
            Ev.Set(TEXT("FlashbackElapsed"), Ev.Var(TEXT("FlashbackElapsed")) + 0.020f);
            FK2Val T = Ev.Var(TEXT("FlashbackElapsed"));
            FK2Val RawF = K2Ops::FloorFloat(Ev, T * Ev.Float(25.0f));
            Ev.IfElse(RawF >= kTotalFrames, [&] {
                Ev.SelfCall(TEXT("FinishAbsorbAnim"), { FK2Arg::Named(TEXT("bSkipped"), Ev.Bool(false)) });
            }, [&] {
                FK2Val Page   = RawF / kPerPage;
                FK2Val LocalF = RawF % kPerPage;
                Ev.If(Page != Ev.Var(TEXT("FlashbackCurPage")), [&] {
                    Ev.Set(TEXT("FlashbackCurPage"), Page);
                    EmitSetFlashbackPageTex(Ev, Page);
                });
                FK2Val ColF = K2Ops::IntToFloat(Ev, LocalF % 4);
                FK2Val RowF = K2Ops::IntToFloat(Ev, LocalF / 4);
                EmitSetFlashbackCellAnchors(Ev, ColF, RowF);
            });
        });
        Ev.End();
    }
}

} // namespace DGRK2
