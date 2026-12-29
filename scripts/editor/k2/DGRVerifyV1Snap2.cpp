#include "DGRVerifyV1Snap2.h"
#include "DGRTestHarness.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"
#include "WindowWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV1Snap2, Log, All);

namespace DGRVerifyV1Snap2 {
namespace {

UObject* GetObj(UObject* Obj, FName Name) {
    if (!Obj) return nullptr;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetObjectPropertyValue_InContainer(Obj);
    }
    return nullptr;
}

bool GetBool(UObject* Obj, FName Name, bool Def = false) {
    if (!Obj) return Def;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

void CallSetBool(DGRK2::FDGRFunctionCall& C, const TCHAR* ParamName, bool Val) {
    if (!C.Func) return;
    if (FBoolProperty* P = CastField<FBoolProperty>(C.Func->FindPropertyByName(FName(ParamName)))) {
        P->SetPropertyValue_InContainer(C.Buffer.GetData(), Val);
    }
}

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV1Snap2, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyV1Snap2, Error, TEXT("[FAIL] %s"), *Msg);
            ++Failures;
        }
    };

    UClass* SoulHudCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"));
    UClass* CatCls     = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog.BPFL_DGR_SoulCatalog_C"));
    UClass* IntoxCls   = LoadClass<UActorComponent>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"));
    UClass* GMCls      = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    UClass* BridgeCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));

    if (!SoulHudCls || !CatCls || !IntoxCls || !GMCls || !BridgeCls) {
        Check(false, TEXT("V1Snap2: core classes loaded"));
        return Failures;
    }

    // ------------------------------------------------------------------------
    // Snap2 #1a: Soul interact movement & drunk sway lock + PraySoul LMB skip
    // ------------------------------------------------------------------------
    {
        UObject* IntoxObj = NewObject<UObject>(World, IntoxCls);
        const bool bHasIntoxApi = IntoxCls->FindPropertyByName(TEXT("bSoulInteractLocked")) != nullptr &&
                                  IntoxCls->FindFunctionByName(TEXT("SetDGRSoulInteractLock")) != nullptr;
        bool bIntoxLockWorks = false;
        if (bHasIntoxApi && IntoxObj) {
            DGRK2::FDGRFunctionCall LockOn(IntoxObj, TEXT("SetDGRSoulInteractLock"));
            if (!LockOn.IsValid()) ++OutMissingFuncCalls;
            CallSetBool(LockOn, TEXT("bLocked"), true);
            LockOn.Exec();
            const bool bLockedNow = GetBool(IntoxObj, TEXT("bSoulInteractLocked")) &&
                                    GetBool(IntoxObj, TEXT("IgnoreMovement")) &&
                                    GetBool(IntoxObj, TEXT("IgnoreYaw")) &&
                                    GetBool(IntoxObj, TEXT("IgnorePitch"));

            DGRK2::FDGRFunctionCall LockOff(IntoxObj, TEXT("SetDGRSoulInteractLock"));
            if (!LockOff.IsValid()) ++OutMissingFuncCalls;
            CallSetBool(LockOff, TEXT("bLocked"), false);
            LockOff.Exec();
            const bool bUnlockedNow = !GetBool(IntoxObj, TEXT("bSoulInteractLocked")) &&
                                      !GetBool(IntoxObj, TEXT("IgnoreMovement")) &&
                                      !GetBool(IntoxObj, TEXT("IgnoreYaw")) &&
                                      !GetBool(IntoxObj, TEXT("IgnorePitch"));
            bIntoxLockWorks = bLockedNow && bUnlockedNow;
        }
        const bool bHasRpcAndSkip =
            GMCls->FindFunctionByName(TEXT("Server_HandleSoulInteractLock")) != nullptr &&
            BridgeCls->FindFunctionByName(TEXT("Server_SetSoulInteractLock")) != nullptr &&
            SoulHudCls->FindPropertyByName(TEXT("bAbsorbAnimPlaying")) != nullptr &&
            SoulHudCls->FindPropertyByName(TEXT("BtnSkipAbsorbAnim")) != nullptr &&
            SoulHudCls->FindFunctionByName(TEXT("FinishAbsorbAnim")) != nullptr &&
            SoulHudCls->FindFunctionByName(TEXT("OnSkipAbsorbClicked")) != nullptr;
        Check(bHasIntoxApi && bIntoxLockWorks && bHasRpcAndSkip,
              FString::Printf(TEXT("V1Snap2 #1a: soul lock (intoxApi=%d intoxWorks=%d rpcAndSkip=%d)"),
                              bHasIntoxApi ? 1 : 0, bIntoxLockWorks ? 1 : 0, bHasRpcAndSkip ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Snap2 #1b, #1c, #1e, #1f/2/2a: Live W_DGR_SoulReplaceHUD inspection
    // ------------------------------------------------------------------------
    {
        UUserWidget* Hud = NewObject<UUserWidget>(World, SoulHudCls);
        if (Hud) {
            Hud->Initialize();

            // #1e: UWindowWidget inheritance + ESC close handling
            const bool bIsWindow = SoulHudCls->IsChildOf(UWindowWidget::StaticClass());
            UUserWidget* CDO = Cast<UUserWidget>(SoulHudCls->GetDefaultObject());
            const bool bFocusable = CDO && CDO->bIsFocusable;
            const bool bHandleClose = CDO && GetBool(CDO, TEXT("bHandleCloseCommand"));
            const bool bHasEscHooks =
                SoulHudCls->FindFunctionByName(TEXT("ReceiveCanCloseWindow")) != nullptr &&
                SoulHudCls->FindFunctionByName(TEXT("ReceiveCloseCommand")) != nullptr &&
                SoulHudCls->FindFunctionByName(TEXT("OnClosed")) != nullptr &&
                SoulHudCls->FindFunctionByName(TEXT("OnKeyDown")) != nullptr;
            Check(bIsWindow && bFocusable && bHandleClose && bHasEscHooks,
                  FString::Printf(TEXT("V1Snap2 #1e: W_DGR_SoulReplaceHUD is UWindowWidget with ESC Refuse (win=%d foc=%d hClose=%d hooks=%d)"),
                                  bIsWindow ? 1 : 0, bFocusable ? 1 : 0, bHandleClose ? 1 : 0, bHasEscHooks ? 1 : 0));

            // #1b: OpenReplaceModal for DA_Soul_Common_Rejection01 and verify native UTexture2D SubUV + ClipToBounds
            {
                DGRK2::FDGRFunctionCall Open(Hud, TEXT("OpenReplaceModal"));
                if (!Open.IsValid()) ++OutMissingFuncCalls;
                Open.Set<int32>(TEXT("SpotIndex"), 0);
                Open.Set<FName>(TEXT("IncomingSoulRow"), FName(TEXT("DA_Soul_Common_Rejection01")));
                Open.Set<int32>(TEXT("IncomingPrice"), 50);
                Open.Set<int32>(TEXT("PlayerCoins"), 178);
                CallSetBool(Open, TEXT("bNeedsReplace"), false);
                Open.Exec();
            }

            UCanvasPanel* ClipBox = Cast<UCanvasPanel>(GetObj(Hud, TEXT("GhostClipBox")));
            UImage* GhostImg = Cast<UImage>(GetObj(Hud, TEXT("ImgSoulGhost")));
            UTexture2D* BrushTex = GhostImg ? Cast<UTexture2D>(GhostImg->Brush.GetResourceObject()) : nullptr;
            UCanvasPanelSlot* GhostSlot = GhostImg ? Cast<UCanvasPanelSlot>(GhostImg->Slot) : nullptr;
            const FVector2D SlotSz = GhostSlot ? GhostSlot->GetSize() : FVector2D::ZeroVector;
            const bool bClipOk = ClipBox && ClipBox->GetClipping() == EWidgetClipping::ClipToBounds &&
                                 ClipBox->GetVisibility() == ESlateVisibility::HitTestInvisible;
            const bool bGhostOk = bClipOk && GhostImg && BrushTex &&
                                  BrushTex->GetName().Contains(TEXT("T_DGR_SubUV_PF_GHOST_A")) &&
                                  FMath::IsNearlyEqual(SlotSz.X, 3600.0f) &&
                                  FMath::IsNearlyEqual(SlotSz.Y, 3600.0f) &&
                                  GhostImg->Brush.DrawAs == ESlateBrushDrawType::Image &&
                                  GhostImg->GetVisibility() == ESlateVisibility::HitTestInvisible;
            Check(bGhostOk,
                  FString::Printf(TEXT("V1Snap2 #1b: ImgSoulGhost renders native UTexture2D SubUV inside ClipToBounds (clip=%d tex=%s sz=%.0fx%.0f)"),
                                  bClipOk ? 1 : 0, BrushTex ? *BrushTex->GetName() : TEXT("NULL"), SlotSz.X, SlotSz.Y));

            // #1c: RightInfoStack (wrapping QuickEffectCard + ReplaceSlotsPanel) & DialogueBox AutoSize=true and TxtCoinsInfo AutoWrapText=true
            UWidget* RightStack = Cast<UWidget>(GetObj(Hud, TEXT("RightInfoStack")));
            UCanvasPanelSlot* QuickSlot = RightStack ? Cast<UCanvasPanelSlot>(RightStack->Slot) : nullptr;
            UBorder* DiagBox = Cast<UBorder>(GetObj(Hud, TEXT("DialogueBox")));
            UCanvasPanelSlot* DiagSlot = DiagBox ? Cast<UCanvasPanelSlot>(DiagBox->Slot) : nullptr;
            UTextBlock* CoinsTxt = Cast<UTextBlock>(GetObj(Hud, TEXT("TxtCoinsInfo")));
            const bool bQuickAutoSize = QuickSlot && QuickSlot->GetAutoSize();
            const bool bDiagAutoSize  = DiagSlot && DiagSlot->GetAutoSize();
            const bool bCoinsWrap = CoinsTxt && GetBool(CoinsTxt, TEXT("AutoWrapText"));
            Check(bQuickAutoSize && bDiagAutoSize && bCoinsWrap,
                  FString::Printf(TEXT("V1Snap2 #1c: QuickCard AutoSize=%d DialogueBox AutoSize=%d TxtCoinsInfo AutoWrap=%d"),
                                  bQuickAutoSize ? 1 : 0, bDiagAutoSize ? 1 : 0, bCoinsWrap ? 1 : 0));

            // Verify open state visibility: Root & ModalOverlay are SelfHitTestInvisible (never Visible!)
            UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Hud->WidgetTree ? Hud->WidgetTree->RootWidget : nullptr);
            UCanvasPanel* ModalOv = Cast<UCanvasPanel>(GetObj(Hud, TEXT("ModalOverlay")));
            const bool bOpenVisOk = RootCanvas && RootCanvas->GetVisibility() == ESlateVisibility::SelfHitTestInvisible &&
                                    ModalOv && ModalOv->GetVisibility() == ESlateVisibility::SelfHitTestInvisible &&
                                    Hud->GetVisibility() == ESlateVisibility::SelfHitTestInvisible;

            // #1f / #2 / #2a: CloseReplaceModal collapses ModalOverlay & self, and reopen restores cleanly
            {
                DGRK2::FDGRFunctionCall Close(Hud, TEXT("CloseReplaceModal"));
                if (!Close.IsValid()) ++OutMissingFuncCalls;
                Close.Exec();
            }
            const ESlateVisibility RootVis = RootCanvas ? RootCanvas->GetVisibility() : ESlateVisibility::Visible;
            const ESlateVisibility ModalVis = ModalOv ? ModalOv->GetVisibility() : ESlateVisibility::Visible;
            const ESlateVisibility SelfVis = Hud->GetVisibility();
            {
                DGRK2::FDGRFunctionCall Reopen(Hud, TEXT("OpenReplaceModal"));
                Reopen.Set<int32>(TEXT("SpotIndex"), 1);
                Reopen.Set<FName>(TEXT("IncomingSoulRow"), FName(TEXT("DA_Soul_Unique_Gluttony01")));
                Reopen.Set<int32>(TEXT("IncomingPrice"), 50);
                Reopen.Set<int32>(TEXT("PlayerCoins"), 128);
                CallSetBool(Reopen, TEXT("bNeedsReplace"), false);
                Reopen.Exec();
            }
            const bool bReopenOk = GetBool(Hud, TEXT("bModalVisible")) &&
                                   Hud->GetVisibility() == ESlateVisibility::SelfHitTestInvisible &&
                                   ModalOv && ModalOv->GetVisibility() == ESlateVisibility::SelfHitTestInvisible;
            {
                DGRK2::FDGRFunctionCall Close2(Hud, TEXT("CloseReplaceModal"));
                Close2.Exec();
            }
            Check(bOpenVisOk && bReopenOk &&
                  RootVis == ESlateVisibility::SelfHitTestInvisible &&
                  ModalVis == ESlateVisibility::Collapsed &&
                  SelfVis == ESlateVisibility::Collapsed,
                  FString::Printf(TEXT("V1Snap2 #1f/#2/#2a: open/close/reopen visibility clean (open=%d reopen=%d Root=%d Modal=%d Self=%d)"),
                                  bOpenVisOk ? 1 : 0, bReopenOk ? 1 : 0,
                                  static_cast<int32>(RootVis), static_cast<int32>(ModalVis), static_cast<int32>(SelfVis)));
        } else {
            Check(false, TEXT("V1Snap2: failed to construct W_DGR_SoulReplaceHUD"));
        }
    }

    // ------------------------------------------------------------------------
    // Snap2 #1d: RU "Поглотить" instead of "Всосать"
    // ------------------------------------------------------------------------
    {
        DGRK2::FDGRFunctionCall UiRu(CatCls->GetDefaultObject(), TEXT("GetSoulUIStrings"));
        if (!UiRu.IsValid()) ++OutMissingFuncCalls;
        UiRu.Set<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
        UiRu.Exec();
        const FString ShortLbl = UiRu.Get<FString>(TEXT("AbsorbShortLabel"));
        const FString PrefLbl  = UiRu.Get<FString>(TEXT("AbsorbBtnPrefix"));
        const FString FreeLbl  = UiRu.Get<FString>(TEXT("AbsorbFreeLabel"));
        const bool bOk = ShortLbl == TEXT("Поглотить") &&
                         PrefLbl == TEXT("Поглотить душу (") &&
                         FreeLbl == TEXT("Поглотить душу (Бесплатно)") &&
                         !ShortLbl.Contains(TEXT("Всоса")) &&
                         !PrefLbl.Contains(TEXT("Всоса")) &&
                         !FreeLbl.Contains(TEXT("Всоса"));
        Check(bOk, FString::Printf(TEXT("V1Snap2 #1d: RU Absorb labels ('%s' / '%s' / '%s')"),
                                   *ShortLbl, *PrefLbl, *FreeLbl));
    }

    return Failures;
}

} // namespace DGRVerifyV1Snap2
