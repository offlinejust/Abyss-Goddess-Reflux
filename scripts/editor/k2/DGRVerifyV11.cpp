#include "DGRVerifyV11.h"
#include "DGRTestHarness.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"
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

        auto HasMatName = [](UStaticMesh* SM, const TCHAR* TargetName) -> bool {
            if (!SM) return false;
            for (const FStaticMaterial& M : SM->GetStaticMaterials()) {
                if (M.MaterialInterface && M.MaterialInterface->GetName() == TargetName) return true;
            }
            return false;
        };
        auto MatNameAt = [](UStaticMesh* SM, int32 Idx) -> FString {
            if (!SM || !SM->GetStaticMaterials().IsValidIndex(Idx) || !SM->GetStaticMaterials()[Idx].MaterialInterface) return TEXT("<null>");
            return SM->GetStaticMaterials()[Idx].MaterialInterface->GetName();
        };

        const bool bMonOk  = MonSM && MonSM->GetStaticMaterials().Num() >= 5 &&
                             HasMatName(MonSM, TEXT("M_DGR_Candelabra_Platinum")) &&
                             HasMatName(MonSM, TEXT("M_DGR_Candelabra_Iron")) &&
                             HasMatName(MonSM, TEXT("M_DGR_Monitor_Display")) &&
                             HasMatName(MonSM, TEXT("M_DGR_Candelabra_Amethyst")) &&
                             HasMatName(MonSM, TEXT("M_DGR_Monitor_Recess"));
        const bool bTrayOk = TraySM && TraySM->GetStaticMaterials().Num() >= 4 &&
                             HasMatName(TraySM, TEXT("M_DGR_Candelabra_Iron")) &&
                             HasMatName(TraySM, TEXT("M_DGR_Candelabra_Platinum")) &&
                             HasMatName(TraySM, TEXT("M_DGR_Tray_Inlay")) &&
                             HasMatName(TraySM, TEXT("M_DGR_Candelabra_Amethyst"));
        const bool bCandOk = CandSM && CandSM->GetStaticMaterials().Num() >= 3 &&
                             HasMatName(CandSM, TEXT("M_DGR_Candelabra_Iron")) &&
                             HasMatName(CandSM, TEXT("M_DGR_Candelabra_Platinum")) &&
                             HasMatName(CandSM, TEXT("M_DGR_Candelabra_Amethyst"));
        auto HasVanillaBarMat = [](UStaticMesh* SM) -> bool {
            if (!SM) return true;
            for (const FStaticMaterial& M : SM->GetStaticMaterials()) {
                if (M.MaterialInterface && M.MaterialInterface->GetName().Contains(TEXT("M_SpaceRig_BarCounter"))) return true;
            }
            return false;
        };
        const bool bCounterColOk = BaseSM && LidSM &&
                                   BaseSM->GetBodySetup() && BaseSM->GetBodySetup()->AggGeom.GetElementCount() > 0 &&
                                   LidSM->GetBodySetup()  && LidSM->GetBodySetup()->AggGeom.GetElementCount() > 0;
        const bool bCounterOk = BaseSM && LidSM && !HasVanillaBarMat(BaseSM) && !HasVanillaBarMat(LidSM) &&
                                MatNameAt(BaseSM, 0) == TEXT("M_DGR_BarSteel") &&
                                MatNameAt(BaseSM, 1) == TEXT("M_DGR_Candelabra_Platinum") &&
                                MatNameAt(LidSM,  0) == TEXT("M_DGR_BarSteel") &&
                                MatNameAt(LidSM,  1) == TEXT("M_DGR_Candelabra_Platinum") &&
                                bCounterColOk;

        // Verify SM_DGR_ScreenFrame display surface (matched by material M_DGR_Monitor_Display) Y matches WidgetComponent (+Y = +1.05)
        float DispAvgY = 0.0f;
        int32 DispVertCount = 0;
        if (MonSM && MonSM->GetRenderData() && MonSM->GetRenderData()->LODResources.Num() > 0) {
            const FStaticMeshLODResources& LOD0 = MonSM->GetRenderData()->LODResources[0];
            const FPositionVertexBuffer& PosBuf = LOD0.VertexBuffers.PositionVertexBuffer;
            const FIndexArrayView Indices = LOD0.IndexBuffer.GetArrayView();
            const TArray<FStaticMaterial>& MonMats = MonSM->GetStaticMaterials();
            for (const FStaticMeshSection& Sec : LOD0.Sections) {
                const bool bIsDisplayMat = MonMats.IsValidIndex(Sec.MaterialIndex) &&
                                           MonMats[Sec.MaterialIndex].MaterialInterface &&
                                           MonMats[Sec.MaterialIndex].MaterialInterface->GetName() == TEXT("M_DGR_Monitor_Display");
                if (bIsDisplayMat) {
                    const uint32 EndIdx = FMath::Min<uint32>(Sec.FirstIndex + Sec.NumTriangles * 3, Indices.Num());
                    for (uint32 k = Sec.FirstIndex; k < EndIdx; ++k) {
                        const uint32 VIdx = Indices[k];
                        if (VIdx < PosBuf.GetNumVertices()) {
                            DispAvgY += PosBuf.VertexPosition(VIdx).Y;
                            ++DispVertCount;
                        }
                    }
                }
            }
        }
        if (DispVertCount > 0) DispAvgY /= static_cast<float>(DispVertCount);
        const bool bDispFacingOk = DispVertCount > 0 && DispAvgY > 0.2f;

        Check(bMonOk && bTrayOk && bCandOk && bCounterOk && bDispFacingOk,
              FString::Printf(TEXT("V11 Black-Platinum meshes, collision & display +Y (mon=%d dispY=%.2f[%d] tray=%d cand=%d counter=%d col=%d)"),
                              bMonOk ? 1 : 0, DispAvgY, DispVertCount, bTrayOk ? 1 : 0,
                              bCandOk ? 1 : 0, bCounterOk ? 1 : 0, bCounterColOk ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // 2. Inline DGR Composite Round Font (Amarante-Regular + NotoSerif-Black @0.85) & cropped HelpIcon
    // ------------------------------------------------------------------------
    {
        UFont* DigFont = LoadObject<UFont>(nullptr, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        const UFontFace* Face = nullptr;
        const UFontFace* FbFace = nullptr;
        if (DigFont && DigFont->CompositeFont.DefaultTypeface.Fonts.Num() > 0) {
            Face = Cast<UFontFace>(DigFont->CompositeFont.DefaultTypeface.Fonts[0].Font.GetFontFaceAsset());
        }
        if (DigFont && DigFont->CompositeFont.FallbackTypeface.Typeface.Fonts.Num() > 0) {
            FbFace = Cast<UFontFace>(DigFont->CompositeFont.FallbackTypeface.Typeface.Fonts[0].Font.GetFontFaceAsset());
        }
        const int32 FaceBytes = (Face && Face->GetFontFaceData()->HasData()) ? Face->GetFontFaceData()->GetData().Num() : 0;
        const int32 FbBytes   = (FbFace && FbFace->GetFontFaceData()->HasData()) ? FbFace->GetFontFaceData()->GetData().Num() : 0;
        const float FbScale   = DigFont ? DigFont->CompositeFont.FallbackTypeface.ScalingFactor : 0.0f;
        const bool bFontInlineOk = DigFont && DigFont->FontCacheType == EFontCacheType::Runtime &&
                                   Face && Face->LoadingPolicy == EFontLoadingPolicy::Inline && FaceBytes > 100000 &&
                                   FbFace && FbFace->LoadingPolicy == EFontLoadingPolicy::Inline && FbBytes > 200000 &&
                                   FMath::IsNearlyEqual(FbScale, 0.85f, 0.02f);
        UTexture2D* HelpTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon"));
        const bool bHelpCropped = HelpTex != nullptr && HelpTex->GetSizeX() <= 256 && HelpTex->GetSizeY() <= 256;
        UTexture2D* LineTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_LineAlcohol.T_DGR_LineAlcohol"));
        UTexture2D* FrameTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame"));

        Check(bFontInlineOk && bHelpCropped && LineTex != nullptr && FrameTex != nullptr,
              FString::Printf(TEXT("V11 Composite Amarante+NotoSerif font & cropped HelpIcon (font=%d priB=%d fbB=%d fbS=%.2f help=%dx%d line=%d frame=%d)"),
                              bFontInlineOk ? 1 : 0, FaceBytes, FbBytes, FbScale,
                              HelpTex ? HelpTex->GetSizeX() : 0, HelpTex ? HelpTex->GetSizeY() : 0,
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

        // Verify OnClosed clears bLastVisible and ResetCardGainAnim cleanly (external close safety)
        bool bCloseClearsVis = false;
        if (HudW) {
            if (FBoolProperty* PVis = CastField<FBoolProperty>(HudCls->FindPropertyByName(TEXT("bLastVisible")))) {
                PVis->SetPropertyValue_InContainer(HudW, true);
            }
            DGRK2::FDGRFunctionCall OnClosedCall(HudW, TEXT("OnClosed"));
            OnClosedCall.Exec();
            bCloseClearsVis = !GetBool(HudW, TEXT("bLastVisible"));
        }
        Check(bSlotOk && bApiOk && bCloseClearsVis,
              FString::Printf(TEXT("V11 Dwarf subtitles slot, HUD restore API & OnClosed cleanup (slot=%d api=%d closeClear=%d)"),
                              bSlotOk ? 1 : 0, bApiOk ? 1 : 0, bCloseClearsVis ? 1 : 0));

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

        const float BadgeWorldSize = Badge0 ? (Badge0->GetDrawSize().Y * Badge0->GetRelativeScale3D().Y) : 0.0f;
        const bool bBadgeBig = Badge0 != nullptr &&
                               FMath::IsNearlyEqual(Badge0->GetDrawSize().Y, 256.0f, 1.0f) &&
                               BadgeWorldSize >= 22.0f &&
                               Badge0->GetRelativeLocation().Z >= 22.0f;
        Check(bBadgeBig,
              FString::Printf(TEXT("V11 Enlarged non-clipping GlassBadge0 (drawY=%.0f worldSize=%.1fuu >= 22, Z=%.1f >= 22)"),
                              Badge0 ? Badge0->GetDrawSize().Y : 0.0f, BadgeWorldSize,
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
    // 6. BattleCore pre-drink hold -> TriggerIntoxGainAnimation & Breakthrough CardGain suppression
    // ------------------------------------------------------------------------
    {
        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        UClass* GMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        AActor* GM = GMCls ? World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP) : nullptr;
        bool bPreHoldCleared = false;
        bool bBreakthroughNoCardGain = false;
        if (Core && GM) {
            if (FObjectPropertyBase* PGM = CastField<FObjectPropertyBase>(CoreCls->FindPropertyByName(TEXT("OwnerGameManager")))) {
                PGM->SetObjectPropertyValue_InContainer(Core, GM);
            }
            if (FBoolProperty* PHold = CastField<FBoolProperty>(CoreCls->FindPropertyByName(TEXT("bHoldPreDrinkScreenValues")))) {
                PHold->SetPropertyValue_InContainer(Core, true);
            }
            DGRK2::FDGRFunctionCall TrigIntox(Core, TEXT("TriggerIntoxGainAnimation"));
            if (!TrigIntox.IsValid()) ++OutMissingFuncCalls;
            TrigIntox.Exec();
            bPreHoldCleared = !GetBool(Core, TEXT("bHoldPreDrinkScreenValues"));

            // Breakthrough sets PlayerPickedGlass0 = -1 and PendingBreakthroughChecks = 1 -> must NOT emit CardGain
            if (FIntProperty* P0 = CastField<FIntProperty>(CoreCls->FindPropertyByName(TEXT("PlayerPickedGlass0")))) {
                P0->SetPropertyValue_InContainer(Core, -1);
            }
            if (FIntProperty* P1 = CastField<FIntProperty>(CoreCls->FindPropertyByName(TEXT("PlayerPickedGlass1")))) {
                P1->SetPropertyValue_InContainer(Core, -1);
            }
            if (FIntProperty* PBrk = CastField<FIntProperty>(CoreCls->FindPropertyByName(TEXT("PendingBreakthroughChecks")))) {
                PBrk->SetPropertyValue_InContainer(Core, 1);
            }
            DGRK2::FDGRFunctionCall DrawPhase(Core, TEXT("RunDrawCardPhase"));
            DrawPhase.Exec();
            FName LastEv = NAME_None;
            if (FNameProperty* PEv = CastField<FNameProperty>(GMCls->FindPropertyByName(TEXT("LastAVEventName")))) {
                LastEv = PEv->GetPropertyValue_InContainer(GM);
            }
            bBreakthroughNoCardGain = (LastEv != FName(TEXT("CardGain")));
        }
        Check(bPreHoldCleared && bBreakthroughNoCardGain,
              FString::Printf(TEXT("V11 BattleCore pre-drink hold release & Breakthrough CardGain suppression (preHoldClear=%d noCardGain=%d)"),
                              bPreHoldCleared ? 1 : 0, bBreakthroughNoCardGain ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // 7. Task 2: Bar Menu Drink<->Card mapping (12 DGR beers + Supporter + non-DGR),
    //    narrow W_DGR_BarMenuPanel + reset warning, W_DGR_TopBarHellCoins, W_DGR_InfoDrawer
    // ------------------------------------------------------------------------
    {
        UClass* LocCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
        UObject* LocCDO = LocCls ? LocCls->GetDefaultObject() : nullptr;
        bool bMappingOk = false;
        int32 MappedCount = 0;
        if (LocCDO) {
            struct FDrinkExpect { const TCHAR* Asset; bool bDGR; int32 DrinkID; int32 SpecSkill; };
            static const FDrinkExpect Cases[] = {
                { TEXT("Drink_1st_OilyOafBrew"),                  true,  10,  0 },
                { TEXT("Drink_1st_OilyOafBrew_SupporterEdition"), true,  10,  0 },
                { TEXT("Drink_1st_GlyphidSlammer"),               true,  20,  0 },
                { TEXT("Drink_1st_GlyphidSlammer_SupporterEdition"), true, 20, 0 },
                { TEXT("Drink_1st_LeafloversSpecial"),            true,  30,  0 },
                { TEXT("Drink_2nd_BlackoutStout"),                true,  40,  0 },
                { TEXT("Drink_2nd_WormholeSpecial"),              true,  50,  8 },
                { TEXT("Drink_2nd_BlackreachBlonde"),             true,  60,  5 },
                { TEXT("Drink_2nd_MacteraBrew"),                  true,  70,  9 },
                { TEXT("Drink_2nd_FlintlockesDelight"),           true,  80,  6 },
                { TEXT("Drink_2nd_BurningLove"),                  true,  90,  4 },
                { TEXT("Drink_2nd_RandoWeisser"),                 true,  100, 10 },
                { TEXT("Drink_2nd_MaltRockbearer"),               true,  110, 7 },
                { TEXT("Drink_2nd_BlacklockLager"),               true,  120, 0 },
                { TEXT("Drink_SeasonalUnknownEvent"),             false, 0,   0 },
                { TEXT(""),                                       false, 0,   0 },
            };
            bMappingOk = true;
            for (const FDrinkExpect& C : Cases) {
                DGRK2::FDGRFunctionCall Fn(LocCDO, TEXT("GetBarDrinkCardMapping"));
                if (!Fn.IsValid()) { ++OutMissingFuncCalls; bMappingOk = false; break; }
                Fn.Set<FString>(TEXT("DrinkAssetName"), C.Asset);
                Fn.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Fn.Exec();
                const bool bGotDGR   = Fn.Get<bool>(TEXT("bIsDGRDrink"));
                const int32 GotDID   = Fn.Get<int32>(TEXT("DrinkID"));
                const int32 GotSkill = Fn.Get<int32>(TEXT("SpecialSkillID"));
                const FString GotNm  = Fn.Get<FString>(TEXT("CardName"));
                const FString GotAlc = Fn.Get<FString>(TEXT("AlcoholText"));
                const bool bNoBadEq  = (C.DrinkID != 120) || !GotAlc.StartsWith(TEXT("="));
                const bool bRowOk = (bGotDGR == C.bDGR) && (GotDID == C.DrinkID) && (GotSkill == C.SpecSkill) &&
                                    (!C.bDGR || (!GotNm.IsEmpty() && !GotAlc.IsEmpty())) && bNoBadEq;
                if (!bRowOk) bMappingOk = false;
                else ++MappedCount;
            }
        }
        Check(bMappingOk, FString::Printf(TEXT("V11 GetBarDrinkCardMapping (12 DGR beers + 2 Supporter + non-DGR + Blacklock fmt, passed=%d/16)"), MappedCount));

        UClass* BarMenuCls   = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"));
        UClass* DrinkCardCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_DrinkCardInfo.W_DGR_DrinkCardInfo_C"));
        UClass* TopCoinsCls  = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_TopBarHellCoins.W_DGR_TopBarHellCoins_C"));
        UClass* InfoDrwCls   = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_InfoDrawer.W_DGR_InfoDrawer_C"));

        bool bBarPanelOk = false;
        if (BarMenuCls) {
            UUserWidget* PanelW = CreateWidget<UUserWidget>(World, BarMenuCls);
            if (PanelW) {
                PanelW->Initialize();
                USizeBox* RootSB = Cast<USizeBox>(GetObj(PanelW, TEXT("RootSizeBox")));
                UWidget* HelpBtn = Cast<UWidget>(GetObj(PanelW, TEXT("BtnHelpInfo")));
                UTextBlock* WarnTB = Cast<UTextBlock>(GetObj(PanelW, TEXT("TxtSpaceRigResetWarn")));
                bBarPanelOk = RootSB != nullptr && RootSB->MaxDesiredWidth <= 620.0f &&
                              HelpBtn != nullptr && WarnTB != nullptr && !WarnTB->GetText().IsEmpty();
            }
        }
        Check(bBarPanelOk, TEXT("V11 W_DGR_BarMenuPanel narrowed (<=620px) + '?' button + Space Rig reset warning"));

        bool bDrinkWidgetOk = false;
        if (DrinkCardCls) {
            UUserWidget* DCW = CreateWidget<UUserWidget>(World, DrinkCardCls);
            if (DCW) {
                DCW->Initialize();
                const bool bRootVis = DCW->GetRootWidget() != nullptr &&
                                      DCW->GetRootWidget()->GetVisibility() == ESlateVisibility::SelfHitTestInvisible;
                DGRK2::FDGRFunctionCall Ref1(DCW, TEXT("RefreshFromDrinkAsset"));
                if (!Ref1.IsValid()) ++OutMissingFuncCalls;
                Ref1.Set<FString>(TEXT("DrinkAssetName"), TEXT("DA_Drink_WormholeSpecial"));
                Ref1.Exec();
                const bool bShown = GetBool(DCW, TEXT("bShowingCard")) && GetInt(DCW, TEXT("LastDrinkID")) == 50 &&
                                    DCW->GetVisibility() == ESlateVisibility::SelfHitTestInvisible;

                DGRK2::FDGRFunctionCall Ref2(DCW, TEXT("RefreshFromDrinkAsset"));
                Ref2.Set<FString>(TEXT("DrinkAssetName"), TEXT("DA_Drink_UnknownEvent"));
                Ref2.Exec();
                const bool bHidden = !GetBool(DCW, TEXT("bShowingCard")) && DCW->GetVisibility() == ESlateVisibility::Collapsed;
                bDrinkWidgetOk = bRootVis && bShown && bHidden;
            }
        }
        Check(bDrinkWidgetOk, TEXT("V11 W_DGR_DrinkCardInfo RootSizeBox visible + shows for DGR beer & collapses for non-DGR beer"));

        bool bTopCoinsOk = false;
        if (TopCoinsCls) {
            UUserWidget* TCW = CreateWidget<UUserWidget>(World, TopCoinsCls);
            if (TCW) {
                TCW->Initialize();
                DGRK2::FDGRFunctionCall RefC(TCW, TEXT("RefreshCoins"));
                if (!RefC.IsValid()) ++OutMissingFuncCalls;
                RefC.Set<int32>(TEXT("InCoins"), 245);
                RefC.Exec();
                UTextBlock* ValTB = Cast<UTextBlock>(GetObj(TCW, TEXT("TxtCoinsValue")));
                bTopCoinsOk = GetInt(TCW, TEXT("DisplayedCoins")) == 245 &&
                              ValTB != nullptr && ValTB->GetText().ToString() == TEXT("245");
            }
        }
        // Test ParentBox deduplication across repeated RefreshTopBarHellCoinsInPanel calls
        bool bTopBarDedupOk = false;
        UClass* TopBarStubCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/Menu_TopBar/ITM_TopBar_Resources.ITM_TopBar_Resources_C"));
        if (TopBarStubCls && TopCoinsCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Br = World->SpawnActor<AActor>(BridgeCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            UUserWidget* TopStub = CreateWidget<UUserWidget>(World, TopBarStubCls);
            if (TopStub) TopStub->Initialize();
            UHorizontalBox* PBox = TopStub ? Cast<UHorizontalBox>(GetObj(TopStub, TEXT("ParentBox"))) : nullptr;
            if (Br && PBox) {
                if (FIntProperty* PCoins = CastField<FIntProperty>(BridgeCls->FindPropertyByName(TEXT("HellCoins")))) {
                    PCoins->SetPropertyValue_InContainer(Br, 120);
                }
                DGRK2::FDGRFunctionCall Inj1(Br, TEXT("RefreshTopBarHellCoinsInPanel"));
                if (!Inj1.IsValid()) ++OutMissingFuncCalls;
                Inj1.Set<UObject*>(TEXT("ParentBox"), PBox);
                Inj1.Set<UObject*>(TEXT("PC"),        static_cast<UObject*>(nullptr));
                Inj1.Exec();

                if (FIntProperty* PCoins = CastField<FIntProperty>(BridgeCls->FindPropertyByName(TEXT("HellCoins")))) {
                    PCoins->SetPropertyValue_InContainer(Br, 333);
                }
                DGRK2::FDGRFunctionCall Inj2(Br, TEXT("RefreshTopBarHellCoinsInPanel"));
                Inj2.Set<UObject*>(TEXT("ParentBox"), PBox);
                Inj2.Set<UObject*>(TEXT("PC"),        static_cast<UObject*>(nullptr));
                Inj2.Exec();

                UWidget* OnlyKid = PBox->GetChildrenCount() == 1 ? PBox->GetChildAt(0) : nullptr;
                bTopBarDedupOk = PBox->GetChildrenCount() == 1 &&
                                 GetInt(Br, TEXT("TopBarCoinsInjectionCount")) == 1 &&
                                 OnlyKid != nullptr && GetInt(OnlyKid, TEXT("DisplayedCoins")) == 333;
            }
        }
        Check(bTopCoinsOk && bTopBarDedupOk,
              FString::Printf(TEXT("V11 W_DGR_TopBarHellCoins RefreshCoins & ParentBox dedup (coins=%d dedup=%d)"),
                              bTopCoinsOk ? 1 : 0, bTopBarDedupOk ? 1 : 0));

        bool bDrawerOk = false;
        if (InfoDrwCls) {
            UUserWidget* DW = CreateWidget<UUserWidget>(World, InfoDrwCls);
            if (DW) {
                DW->Initialize();
                const bool bRootVis = DW->GetRootWidget() != nullptr &&
                                      DW->GetRootWidget()->GetVisibility() == ESlateVisibility::SelfHitTestInvisible;
                const bool bInitClosed = !GetBool(DW, TEXT("bDrawerOpen")) && bRootVis;
                UButton* ScrimBtn = Cast<UButton>(GetObj(DW, TEXT("BtnBackdropClose")));
                const bool bScrimVisible = ScrimBtn != nullptr &&
                                           ScrimBtn->WidgetStyle.Normal.TintColor.GetSpecifiedColor().A > 0.5f;
                const bool bFocusableEsc = DW->bIsFocusable && InfoDrwCls->FindFunctionByName(TEXT("OnKeyDown")) != nullptr;

                DGRK2::FDGRFunctionCall OpenFn(DW, TEXT("SetDrawerOpen"));
                if (!OpenFn.IsValid()) ++OutMissingFuncCalls;
                OpenFn.Set<bool>(TEXT("bOpen"), true);
                OpenFn.Exec();
                UTextBlock* T0 = Cast<UTextBlock>(GetObj(DW, TEXT("TxtHelpTitle0")));
                UTextBlock* T5 = Cast<UTextBlock>(GetObj(DW, TEXT("TxtHelpTitle5")));
                UTextBlock* T6 = Cast<UTextBlock>(GetObj(DW, TEXT("TxtHelpTitle6")));
                const FString S5 = T5 ? T5->GetText().ToString() : FString();
                const bool bNoHelp050 = !S5.IsEmpty() && !S5.Contains(TEXT("Выпей со мной")) && !S5.Contains(TEXT("One Drink"));
                const bool bOpenedOk = GetBool(DW, TEXT("bDrawerOpen")) &&
                                       DW->GetVisibility() == ESlateVisibility::SelfHitTestInvisible &&
                                       DW->GetRootWidget()->GetVisibility() == ESlateVisibility::SelfHitTestInvisible &&
                                       T0 && !T0->GetText().IsEmpty() &&
                                       bNoHelp050 &&
                                       T6 && !T6->GetText().IsEmpty();
                DGRK2::FDGRFunctionCall CloseFn(DW, TEXT("SetDrawerOpen"));
                CloseFn.Set<bool>(TEXT("bOpen"), false);
                CloseFn.Exec();
                const bool bClosedOk = !GetBool(DW, TEXT("bDrawerOpen")) &&
                                       DW->GetVisibility() == ESlateVisibility::Collapsed;
                bDrawerOk = bInitClosed && bScrimVisible && bFocusableEsc && bOpenedOk && bClosedOk;
            }
        }
        // Verify W_DGR_SoulReplaceHUD header wrap + auto-sized panel & HUD_SpaceRig stub load
        bool bSoulWrapOk = false;
        if (UClass* SoulRepCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"))) {
            if (UUserWidget* SRW = CreateWidget<UUserWidget>(World, SoulRepCls)) {
                SRW->Initialize();
                UTextBlock* HdrTB = Cast<UTextBlock>(GetObj(SRW, TEXT("TxtReplaceHeader")));
                UWidget* RepPan   = Cast<UWidget>(GetObj(SRW, TEXT("ReplaceSlotsPanel")));
                UCanvasPanelSlot* RepSlot = RepPan ? Cast<UCanvasPanelSlot>(RepPan->Slot) : nullptr;
                FBoolProperty* WrapP = FindFProperty<FBoolProperty>(UTextLayoutWidget::StaticClass(), TEXT("AutoWrapText"));
                const bool bWrapOn = HdrTB && WrapP && WrapP->GetPropertyValue_InContainer(HdrTB);
                bSoulWrapOk = bWrapOn && RepSlot != nullptr && RepSlot->GetAutoSize();
            }
        }
        const bool bSpaceRigStubOk = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/HUD_SpaceRig/HUD_SpaceRig.HUD_SpaceRig_C")) != nullptr;
        Check(bSoulWrapOk && bSpaceRigStubOk,
              FString::Printf(TEXT("V11 SoulReplace header AutoWrap+AutoSize & HUD_SpaceRig stub (wrap=%d stub=%d)"),
                              bSoulWrapOk ? 1 : 0, bSpaceRigStubOk ? 1 : 0));
        const bool bBridgeExtApi = BridgeCls->FindFunctionByName(TEXT("ToggleHelpDrawer")) != nullptr &&
                                   BridgeCls->FindFunctionByName(TEXT("CloseHelpDrawer")) != nullptr &&
                                   BridgeCls->FindFunctionByName(TEXT("TryInjectSpaceRigExtensions")) != nullptr &&
                                   BridgeCls->FindFunctionByName(TEXT("RefreshTopBarHellCoinsInPanel")) != nullptr &&
                                   BridgeCls->FindPropertyByName(TEXT("bHelpDrawerOpen")) != nullptr;
        Check(bDrawerOk && bBridgeExtApi,
              FString::Printf(TEXT("V11 W_DGR_InfoDrawer collapsed+scrim+ESC+7 topics(no HELP_050) + Bridge API (drawer=%d api=%d)"),
                              bDrawerOk ? 1 : 0, bBridgeExtApi ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // 8. Task 3: Outside-round Femme Jukebox Dance, Silver/Gold soul cleanup & RU/EN loc audit
    // ------------------------------------------------------------------------
    {
        UClass* FemmeCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        UClass* JukeboxCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"));
        bool bDanceOk = false;
        int32 dInit = 0, dDance = 0, dVoice = 0, dCombat = 0, dRestore = 0, dBackroom = 0, dStop = 0;
        if (FemmeCls && JukeboxCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* FM = World->SpawnActor<AActor>(FemmeCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (FM) {
                FM->DispatchBeginPlay();
                // Start standing (TotalFrames == 1 after BeginPlay -> OnRep_bCombatMode -> RefreshNonCombatVisualState)
                dInit = (GetInt(FM, TEXT("TotalFrames")) == 1) ? 1 : 0;

                // Enable jukebox dance outside combat -> TotalFrames > 1 (animated idle)
                DGRK2::FDGRFunctionCall SetDance(FM, TEXT("SetJukeboxDanceMode"));
                if (!SetDance.IsValid()) ++OutMissingFuncCalls;
                SetDance.Set<bool>(TEXT("bDance"), true);
                SetDance.Exec();
                dDance = (GetBool(FM, TEXT("bJukeboxDanceMode")) && GetInt(FM, TEXT("TotalFrames")) > 1) ? 1 : 0;

                // Voice finish outside combat must preserve dance (not reset to standing)
                DGRK2::FDGRFunctionCall VoiceEnd(FM, TEXT("HandleVoiceFinished"));
                VoiceEnd.Exec();
                dVoice = (GetInt(FM, TEXT("TotalFrames")) > 1) ? 1 : 0;

                // Combat mode takes priority, then leaving combat restores dance while bJukeboxDanceMode == true
                DGRK2::FDGRFunctionCall CombatOn(FM, TEXT("SetCombatMode"));
                CombatOn.Set<bool>(TEXT("bInCombat"), true);
                CombatOn.Exec();
                dCombat = GetBool(FM, TEXT("bCombatMode")) ? 1 : 0;
                DGRK2::FDGRFunctionCall CombatOff(FM, TEXT("SetCombatMode"));
                CombatOff.Set<bool>(TEXT("bInCombat"), false);
                CombatOff.Exec();
                dRestore = (!GetBool(FM, TEXT("bCombatMode")) && GetInt(FM, TEXT("TotalFrames")) > 1) ? 1 : 0;

                // BackroomState != 0 must suppress dance even when ApplyClipByRowName / RefreshNonCombatVisualState runs
                if (FIntProperty* PBr = CastField<FIntProperty>(FemmeCls->FindPropertyByName(TEXT("BackroomState")))) {
                    PBr->SetPropertyValue_InContainer(FM, 3);
                }
                DGRK2::FDGRFunctionCall RefNC(FM, TEXT("RefreshNonCombatVisualState"));
                RefNC.Exec();
                DGRK2::FDGRFunctionCall TryClip(FM, TEXT("ApplyClipByRowName"));
                TryClip.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_FamAnim_Idle_A_00")));
                TryClip.Exec();
                dBackroom = (GetInt(FM, TEXT("TotalFrames")) == 1) ? 1 : 0;
                if (FIntProperty* PBr = CastField<FIntProperty>(FemmeCls->FindPropertyByName(TEXT("BackroomState")))) {
                    PBr->SetPropertyValue_InContainer(FM, 0);
                }
                RefNC.Exec();

                // Disabling jukebox dance returns Femme to standing pose (TotalFrames == 1)
                DGRK2::FDGRFunctionCall StopDance(FM, TEXT("SetJukeboxDanceMode"));
                StopDance.Set<bool>(TEXT("bDance"), false);
                StopDance.Exec();
                dStop = (!GetBool(FM, TEXT("bJukeboxDanceMode")) && GetInt(FM, TEXT("TotalFrames")) == 1) ? 1 : 0;

                bDanceOk = dInit && dDance && dVoice && dCombat && dRestore && dBackroom && dStop &&
                           JukeboxCls->FindPropertyByName(TEXT("bLastPushedJukeboxDance")) != nullptr &&
                           JukeboxCls->FindFunctionByName(TEXT("EnforceStreamerModeGuardOnce")) != nullptr;
                FM->Destroy();
            }
        }
        Check(bDanceOk, FString::Printf(
            TEXT("V11 Femme outside-round Jukebox dance (init=%d dance=%d voice=%d combat=%d restore=%d backroom=%d stop=%d)"),
            dInit, dDance, dVoice, dCombat, dRestore, dBackroom, dStop));

        // Silver/Gold soul texts cleaned (no story key mentions) & EN UI localization clean (0 Cyrillic)
        UClass* LocCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
        UObject* LocCDO = LocCls ? LocCls->GetDefaultObject() : nullptr;
        bool bSoulCleanOk = false;
        bool bEnCleanOk   = false;
        if (LocCDO) {
            auto GetLoc = [&](FName TableCode, FName RowName, const TCHAR* Culture) -> FString {
                DGRK2::FDGRFunctionCall Fn(LocCDO, TEXT("GetLocalizedRowFromTable"));
                if (!Fn.IsValid()) { ++OutMissingFuncCalls; return FString(); }
                Fn.Set<FName>(TEXT("TableCode"), TableCode);
                Fn.Set<FName>(TEXT("RowName"), RowName);
                Fn.Set<FString>(TEXT("CultureOverride"), Culture);
                Fn.Exec();
                return Fn.Get<FString>(TEXT("LocalizedText"));
            };
            const FString SilSkRu = GetLoc(TEXT("SoulsSkill"), TEXT("SOULS_SPECIAL_SILVER01_TEXT"), TEXT("ru"));
            const FString SilSkEn = GetLoc(TEXT("SoulsSkill"), TEXT("SOULS_SPECIAL_SILVER01_TEXT"), TEXT("en"));
            const FString GldSkRu = GetLoc(TEXT("SoulsSkill"), TEXT("SOULS_SPECIAL_GOLD01_TEXT"),   TEXT("ru"));
            const FString GldSkEn = GetLoc(TEXT("SoulsSkill"), TEXT("SOULS_SPECIAL_GOLD01_TEXT"),   TEXT("en"));
            const FString SilBrRu = GetLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_SILVER01_010"),  TEXT("ru"));
            const FString SilBrEn = GetLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_SILVER01_010"),  TEXT("en"));
            const FString GldBrRu = GetLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_GOLD01_010"),    TEXT("ru"));
            const FString GldBrEn = GetLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_GOLD01_010"),    TEXT("en"));
            const FString UiIwRu  = GetLoc(TEXT("UI"),         TEXT("SYS_05BTN_MNU_021"),           TEXT("ru"));
            const FString Help0Ru = GetLoc(TEXT("Help"),       TEXT("HELP_000_TEXT"),               TEXT("ru"));

            auto NoKey = [](const FString& S) {
                return !S.IsEmpty() && !S.Contains(TEXT("ключ"), ESearchCase::IgnoreCase) && !S.Contains(TEXT("key"), ESearchCase::IgnoreCase);
            };
            bSoulCleanOk = NoKey(SilSkRu) && NoKey(SilSkEn) && NoKey(GldSkRu) && NoKey(GldSkEn) &&
                           NoKey(SilBrRu) && NoKey(SilBrEn) && NoKey(GldBrRu) && NoKey(GldBrEn) &&
                           !UiIwRu.Contains(TEXT("свеч"), ESearchCase::IgnoreCase) &&
                           Help0Ru.Contains(TEXT("Фамм")) && !Help0Ru.Contains(TEXT("Фемм"));

            auto HasCyrillic = [](const FString& S) -> bool {
                for (TCHAR Ch : S) {
                    if ((Ch >= 0x0400 && Ch <= 0x04FF) || (Ch >= 0x0500 && Ch <= 0x052F)) return true;
                }
                return false;
            };
            DGRK2::FDGRFunctionCall V11En(LocCDO, TEXT("GetV11UIStrings"));
            if (!V11En.IsValid()) ++OutMissingFuncCalls;
            V11En.Set<FString>(TEXT("CultureOverride"), TEXT("en"));
            V11En.Exec();
            const FString EnCost   = V11En.Get<FString>(TEXT("CardCostPrefix"));
            const FString EnNoC    = V11En.Get<FString>(TEXT("CardNotEnoughCoinsPrefix"));
            const FString EnReset  = V11En.Get<FString>(TEXT("SpaceRigResetWarning"));
            const FString EnSurr   = V11En.Get<FString>(TEXT("SurrenderBtn"));
            DGRK2::FDGRFunctionCall LocNoticeEn(LocCDO, TEXT("LocalizeSystemNotice"));
            if (!LocNoticeEn.IsValid()) ++OutMissingFuncCalls;
            LocNoticeEn.Set<FString>(TEXT("InNotice"), TEXT("Недостаточно кредитов (нужно 500)"));
            LocNoticeEn.Set<FString>(TEXT("CultureOverride"), TEXT("en"));
            LocNoticeEn.Exec();
            const FString EnNotice = LocNoticeEn.Get<FString>(TEXT("LocalizedNotice"));
            bEnCleanOk = !EnCost.IsEmpty() && !EnNoC.IsEmpty() && !EnReset.IsEmpty() && !EnSurr.IsEmpty() &&
                         EnNotice.Contains(TEXT("500")) && !HasCyrillic(EnNotice) &&
                         !HasCyrillic(EnCost) && !HasCyrillic(EnNoC) && !HasCyrillic(EnReset) && !HasCyrillic(EnSurr);
        }
        Check(bSoulCleanOk && bEnCleanOk,
              FString::Printf(TEXT("V11 Silver/Gold soul cleanup (0 story keys), adapted Help/UI & clean EN loc (souls=%d en=%d)"),
                              bSoulCleanOk ? 1 : 0, bEnCleanOk ? 1 : 0));
    }

    return Failures;
}

} // namespace DGRVerifyV11
