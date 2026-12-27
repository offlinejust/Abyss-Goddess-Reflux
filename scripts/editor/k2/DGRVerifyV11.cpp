#include "DGRVerifyV11.h"
#include "DGRTestHarness.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/WidgetComponent.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV11, Log, All);

namespace DGRVerifyV11 {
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

int32 GetInt(UObject* Obj, FName Name, int32 Def = 0) {
    if (!Obj) return Def;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV11, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyV11, Error, TEXT("[FAIL] %s"), *Msg);
            ++Failures;
        }
    };

    // ------------------------------------------------------------------------
    // 1. Codex Black-Platinum 3D assets, materials, and BarCounter collision
    // ------------------------------------------------------------------------
    {
        UStaticMesh* MonSM  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ScreenFrame.SM_DGR_ScreenFrame"));
        UStaticMesh* TraySM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Tray.SM_DGR_Tray"));
        UStaticMesh* CandSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Candelabra.SM_DGR_Candelabra"));
        UStaticMesh* BaseSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Base.SM_DGR_BarCounter_Base"));
        UStaticMesh* LidSM  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Lid.SM_DGR_BarCounter_Lid"));

        auto MatNameAt = [](UStaticMesh* SM, int32 Idx) -> FString {
            if (!SM || !SM->StaticMaterials.IsValidIndex(Idx) || !SM->StaticMaterials[Idx].MaterialInterface) return TEXT("<null>");
            return SM->StaticMaterials[Idx].MaterialInterface->GetName();
        };

        const bool bMonOk  = MonSM && MonSM->StaticMaterials.Num() >= 5 &&
                             MatNameAt(MonSM, 0) == TEXT("M_DGR_Candelabra_Platinum") &&
                             MatNameAt(MonSM, 2) == TEXT("M_DGR_Monitor_Display");
        const bool bTrayOk = TraySM && TraySM->StaticMaterials.Num() >= 4 &&
                             MatNameAt(TraySM, 0) == TEXT("M_DGR_Candelabra_Iron") &&
                             MatNameAt(TraySM, 1) == TEXT("M_DGR_Candelabra_Platinum");
        const bool bCandOk = CandSM && CandSM->StaticMaterials.Num() >= 3 &&
                             MatNameAt(CandSM, 1) == TEXT("M_DGR_Candelabra_Platinum");
        const bool bCounterOk = BaseSM && LidSM &&
                                MatNameAt(BaseSM, 0) == TEXT("M_DGR_BarSteel") &&
                                MatNameAt(BaseSM, 1) == TEXT("M_DGR_Candelabra_Platinum") &&
                                MatNameAt(LidSM,  0) == TEXT("M_DGR_BarSteel") &&
                                MatNameAt(LidSM,  1) == TEXT("M_DGR_Candelabra_Platinum") &&
                                BaseSM->BodySetup != nullptr && LidSM->BodySetup != nullptr;

        Check(bMonOk && bTrayOk && bCandOk && bCounterOk,
              FString::Printf(TEXT("V11 Black-Platinum meshes & materials (mon=%d[%s,%s] tray=%d cand=%d counter=%d[%s,%s])"),
                              bMonOk ? 1 : 0, *MatNameAt(MonSM, 0), *MatNameAt(MonSM, 2),
                              bTrayOk ? 1 : 0, bCandOk ? 1 : 0, bCounterOk ? 1 : 0,
                              *MatNameAt(BaseSM, 0), *MatNameAt(BaseSM, 1)));
    }

    // ------------------------------------------------------------------------
    // 2. Inline DGR Digit Font & V11 UI textures
    // ------------------------------------------------------------------------
    {
        UFont* DigFont = LoadObject<UFont>(nullptr, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        const UFontFace* Face = nullptr;
        if (DigFont && DigFont->CompositeFont.DefaultTypeface.Fonts.Num() > 0) {
            Face = Cast<UFontFace>(DigFont->CompositeFont.DefaultTypeface.Fonts[0].Font.GetFontFaceAsset());
        }
        const int32 FacePolicy = Face ? static_cast<int32>(Face->LoadingPolicy) : -1;
        const int32 FaceBytes  = (Face && Face->GetFontFaceData()->HasData()) ? Face->GetFontFaceData()->GetData().Num() : 0;
        const bool bFontInlineOk = DigFont && DigFont->FontCacheType == EFontCacheType::Runtime &&
                                   Face && Face->LoadingPolicy == EFontLoadingPolicy::Inline && FaceBytes > 10000;
        UTexture2D* HelpTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon"));
        UTexture2D* LineTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol"));
        UTexture2D* FrameTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame"));

        Check(bFontInlineOk && HelpTex != nullptr && LineTex != nullptr && FrameTex != nullptr,
              FString::Printf(TEXT("V11 Inline digit font & UI textures (fontInline=%d policy=%d bytes=%d help=%d line=%d frame=%d)"),
                              bFontInlineOk ? 1 : 0, FacePolicy, FaceBytes, HelpTex != nullptr ? 1 : 0,
                              LineTex != nullptr ? 1 : 0, FrameTex != nullptr ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // 3. Dwarf Subtitles Fix (non-clipping RetainerBox slot, rebind, HUD restore)
    // ------------------------------------------------------------------------
    UClass* HudCls     = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
    UClass* BridgeCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
    UClass* CounterCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
    UClass* CoreCls    = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
    if (!HudCls || !BridgeCls || !CounterCls || !CoreCls) {
        Check(false, TEXT("V11 core classes loaded"));
        return Failures;
    }

    {
        UUserWidget* HudW = CreateWidget<UUserWidget>(World, HudCls);
        if (HudW) HudW->Initialize();
        UWidget* SubW = HudW ? Cast<UWidget>(GetObj(HudW, TEXT("RoundVanillaHUDSubtitles"))) : nullptr;
        UCanvasPanelSlot* SubSlot = SubW ? Cast<UCanvasPanelSlot>(SubW->Slot) : nullptr;
        const bool bSlotOk = SubSlot != nullptr &&
                             !SubSlot->GetAutoSize() &&
                             SubSlot->GetAnchors().Minimum.Equals(FVector2D(0.0f, 0.0f), 0.01f) &&
                             SubSlot->GetAnchors().Maximum.Equals(FVector2D(1.0f, 1.0f), 0.01f) &&
                             FMath::IsNearlyEqual(SubSlot->GetOffsets().Bottom, 145.0f, 1.0f);
        const bool bApiOk = HudCls->FindFunctionByName(TEXT("RebindDwarfSubtitles")) != nullptr &&
                            HudCls->FindFunctionByName(TEXT("OnClosed")) != nullptr &&
                            BridgeCls->FindFunctionByName(TEXT("RestoreVanillaSpaceRigHUD")) != nullptr &&
                            BridgeCls->FindPropertyByName(TEXT("bVanillaSpaceRigHUDHidden")) != nullptr;
        Check(bSlotOk && bApiOk,
              FString::Printf(TEXT("V11 Dwarf subtitles slot (full-screen bottom=145, no AutoSize clip) & HUD restore API (slot=%d api=%d)"),
                              bSlotOk ? 1 : 0, bApiOk ? 1 : 0));

        // 4. Card-gain flight animation queue (TwoHands 2-card queue -> flip -> complete)
        bool bCardFlyOk = false;
        if (HudW) {
            DGRK2::FDGRFunctionCall Enq1(HudW, TEXT("EnqueueCardGainAnim"));
            if (!Enq1.IsValid()) ++OutMissingFuncCalls;
            Enq1.Set<int32>(TEXT("DrinkID"), 10);
            Enq1.Set<int32>(TEXT("SkillID"), 1);
            Enq1.Set<int32>(TEXT("Rank"),    1);
            Enq1.Exec();

            DGRK2::FDGRFunctionCall Enq2(HudW, TEXT("EnqueueCardGainAnim"));
            Enq2.Set<int32>(TEXT("DrinkID"), 20);
            Enq2.Set<int32>(TEXT("SkillID"), 2);
            Enq2.Set<int32>(TEXT("Rank"),    1);
            Enq2.Exec();

            const bool bStarted = GetBool(HudW, TEXT("bCardGainAnimActive")) && GetInt(HudW, TEXT("CardGainAnimCount")) == 1;
            // Tick past flip (0.48s)
            DGRK2::FDGRFunctionCall T1(HudW, TEXT("TickCardGainAnim"));
            T1.Set<float>(TEXT("DeltaTime"), 0.50f);
            T1.Exec();
            const bool bFlipped = GetBool(HudW, TEXT("bCardGainFlipped"));
            // Tick past first card end (0.50 + 0.50 = 1.00 > 0.95) -> starts 2nd card
            DGRK2::FDGRFunctionCall T2(HudW, TEXT("TickCardGainAnim"));
            T2.Set<float>(TEXT("DeltaTime"), 0.50f);
            T2.Exec();
            const bool bSecondStarted = GetBool(HudW, TEXT("bCardGainAnimActive")) && GetInt(HudW, TEXT("CardGainAnimCount")) == 2;
            // Tick past second card end
            DGRK2::FDGRFunctionCall T3(HudW, TEXT("TickCardGainAnim"));
            T3.Set<float>(TEXT("DeltaTime"), 1.00f);
            T3.Exec();
            const bool bFinishedAll = !GetBool(HudW, TEXT("bCardGainAnimActive"));

            bCardFlyOk = bStarted && bFlipped && bSecondStarted && bFinishedAll;
        }
        Check(bCardFlyOk, TEXT("V11 CardGain 2-card queue animation (pop-in -> flip -> fly -> complete)"));
    }

    // ------------------------------------------------------------------------
    // 5. Enlarged GlassBadges + BarCounter IntoxGain animation & bManuallyRedraw restore
    // ------------------------------------------------------------------------
    {
        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* BC = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        UWidgetComponent* Badge0 = BC ? Cast<UWidgetComponent>(GetObj(BC, TEXT("GlassBadge0"))) : nullptr;
        UWidgetComponent* LeftWC = BC ? Cast<UWidgetComponent>(GetObj(BC, TEXT("LeftScreenWidget"))) : nullptr;
        UWidgetComponent* RightWC = BC ? Cast<UWidgetComponent>(GetObj(BC, TEXT("RightScreenWidget"))) : nullptr;

        const bool bBadgeBig = Badge0 != nullptr &&
                               Badge0->GetRelativeScale3D().Y >= 0.085f &&
                               Badge0->GetRelativeLocation().Z >= 22.0f;
        Check(bBadgeBig,
              FString::Printf(TEXT("V11 Enlarged GlassBadge0 (scaleY=%.4f >= 0.085, Z=%.1f >= 22.0)"),
                              Badge0 ? Badge0->GetRelativeScale3D().Y : 0.0f,
                              Badge0 ? Badge0->GetRelativeLocation().Z : 0.0f));

        bool bIntoxOk = false;
        if (BC && LeftWC && RightWC) {
            DGRK2::FDGRFunctionCall PlayAnim(BC, TEXT("Multicast_PlayIntoxGainAnim"));
            if (!PlayAnim.IsValid()) ++OutMissingFuncCalls;
            PlayAnim.Set<int32>(TEXT("FamDrink0"),    20);
            PlayAnim.Set<int32>(TEXT("FamDrink1"),    0);
            PlayAnim.Set<int32>(TEXT("PlayerDrink0"), 10);
            PlayAnim.Set<int32>(TEXT("PlayerDrink1"), 0);
            PlayAnim.Set<int32>(TEXT("FamFrom"),      0);
            PlayAnim.Set<int32>(TEXT("FamTo"),        5);
            PlayAnim.Set<int32>(TEXT("FamMax"),       6);
            PlayAnim.Set<int32>(TEXT("FamDelta"),     5);
            PlayAnim.Set<int32>(TEXT("PlayerFrom"),   0);
            PlayAnim.Set<int32>(TEXT("PlayerTo"),     1);
            PlayAnim.Set<int32>(TEXT("PlayerMax"),    15);
            PlayAnim.Set<int32>(TEXT("PlayerDelta"),  1);
            PlayAnim.Set<float>(TEXT("AnimDuration"), 1.65f);
            PlayAnim.Exec();

            const bool bPausedRedraw = GetBool(BC, TEXT("bIntoxManualRedrawPaused")) &&
                                       !LeftWC->GetManuallyRedraw() && !RightWC->GetManuallyRedraw();

            // Mid-anim FlipToSideA MUST immediately restore SetManuallyRedraw(true)
            DGRK2::FDGRFunctionCall FlipA(BC, TEXT("FlipToSideA"));
            FlipA.Exec();
            const bool bRestoredOnAbort = !GetBool(BC, TEXT("bIntoxManualRedrawPaused")) &&
                                          LeftWC->GetManuallyRedraw() && RightWC->GetManuallyRedraw();

            // Re-run and tick to completion
            PlayAnim.Exec();
            DGRK2::FDGRFunctionCall TickA(BC, TEXT("TickIntoxGainAnim"));
            TickA.Set<float>(TEXT("DeltaSeconds"), 1.75f);
            TickA.Exec();
            const bool bRestoredOnEnd = !GetBool(BC, TEXT("bIntoxManualRedrawPaused")) &&
                                        LeftWC->GetManuallyRedraw() && RightWC->GetManuallyRedraw();

            bIntoxOk = bPausedRedraw && bRestoredOnAbort && bRestoredOnEnd;
        }
        Check(bIntoxOk, TEXT("V11 BarCounter IntoxGain smooth anim pauses bManuallyRedraw and restores on abort & completion"));
    }

    // ------------------------------------------------------------------------
    // 6. BattleCore pre-drink screen hold & Breakthrough CardGain suppression
    // ------------------------------------------------------------------------
    {
        const bool bCoreProps = CoreCls->FindPropertyByName(TEXT("bHoldPreDrinkScreenValues")) != nullptr &&
                                CoreCls->FindPropertyByName(TEXT("LastPlayerAlcBeforeDrink")) != nullptr &&
                                CoreCls->FindFunctionByName(TEXT("TriggerIntoxGainAnimation")) != nullptr;
        Check(bCoreProps, TEXT("V11 BattleCore pre-drink hold & staged IntoxGain/CardGain functions exist"));
    }

    return Failures;
}

} // namespace DGRVerifyV11
