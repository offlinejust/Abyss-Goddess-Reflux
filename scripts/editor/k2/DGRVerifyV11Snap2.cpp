#include "DGRVerifyV11.h"

#include "DGRTestHarness.h"
#include "UObject/UnrealType.h"

#include "Animation/AnimMontage.h"
#include "Blueprint/UserWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/SceneComponent.h"
#include "Components/SizeBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetSystemLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV11Snap2, Log, All);

namespace DGRVerifyV11 {
namespace {

bool GetBoolS2(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return false;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return false;
}

int32 GetIntS2(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return 0;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return 0;
}

UObject* GetObjS2(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return nullptr;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetObjectPropertyValue_InContainer(Obj);
    }
    return nullptr;
}

} // namespace

int32 RunSnap2Checks(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Desc) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV11Snap2, Display, TEXT("[PASS] %s"), *Desc);
        } else {
            UE_LOG(LogDGRVerifyV11Snap2, Error, TEXT("[FAIL] %s"), *Desc);
            ++Failures;
        }
    };

    if (!World) return 1;
    UClass* HudCls     = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
    UClass* BridgeCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
    UClass* CounterCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
    UClass* LocCls     = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
    if (!HudCls || !BridgeCls || !CounterCls || !LocCls) {
        Check(false, TEXT("V11Snap2 core classes loaded"));
        return Failures;
    }

    // 1. 2D CardGain dead code removed & GlassTooltipBox + GetDrinkCardTooltipByID SSOT
    {
        UUserWidget* HudW = CreateWidget<UUserWidget>(World, HudCls);
        if (HudW) HudW->Initialize();
        const bool bOld2DCardRemoved =
            BridgeCls->FindFunctionByName(TEXT("Client_PlayCardGainAnim")) == nullptr &&
            HudCls->FindFunctionByName(TEXT("EnqueueCardGainAnim")) == nullptr &&
            (HudW == nullptr || GetObjS2(HudW, TEXT("BoxCardGainFly")) == nullptr);
        const bool bGlassTipUiOk =
            HudW != nullptr &&
            GetObjS2(HudW, TEXT("GlassTooltipBox")) != nullptr &&
            HudCls->FindFunctionByName(TEXT("UpdateGlassTooltip")) != nullptr &&
            HudCls->FindPropertyByName(TEXT("bGlassHoverActive")) != nullptr;

        DGRK2::FDGRFunctionCall TipCall(LocCls->GetDefaultObject(), TEXT("GetDrinkCardTooltipByID"));
        if (!TipCall.IsValid()) ++OutMissingFuncCalls;
        TipCall.Set<int32>(TEXT("DrinkID"), 50);
        TipCall.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
        TipCall.Exec();
        const bool bTooltipLocOk = TipCall.Get<bool>(TEXT("bFound")) &&
                                   !TipCall.Get<FString>(TEXT("DrinkName")).IsEmpty() &&
                                   !TipCall.Get<FString>(TEXT("CardName")).IsEmpty() &&
                                   !TipCall.Get<FString>(TEXT("CardDesc")).IsEmpty();

        // Runtime UpdateGlassTooltip gating: Phase 1 visible for DGR beer (50), Phase 3 unopened hidden, non-DGR ID hidden
        bool bTipGateOk = false;
        if (HudW) {
            UWidget* TipBox = Cast<UWidget>(GetObjS2(HudW, TEXT("GlassTooltipBox")));
            auto SetHudBool = [&](FName N, bool V) {
                if (FBoolProperty* P = CastField<FBoolProperty>(HudCls->FindPropertyByName(N))) P->SetPropertyValue_InContainer(HudW, V);
            };
            auto SetHudInt = [&](FName N, int32 V) {
                if (FIntProperty* P = CastField<FIntProperty>(HudCls->FindPropertyByName(N))) P->SetPropertyValue_InContainer(HudW, V);
            };
            if (FArrayProperty* PA = CastField<FArrayProperty>(HudCls->FindPropertyByName(TEXT("CachedBoardDrinkIDs")))) {
                *PA->ContainerPtrToValuePtr<TArray<int32>>(HudW) = { 50, 9999, 20 };
            }
            if (FArrayProperty* PA = CastField<FArrayProperty>(HudCls->FindPropertyByName(TEXT("CachedBoardGlassOpened")))) {
                *PA->ContainerPtrToValuePtr<TArray<bool>>(HudW) = { false, true, false };
            }
            if (FArrayProperty* PA = CastField<FArrayProperty>(HudCls->FindPropertyByName(TEXT("CachedBoardGlassBroken")))) {
                *PA->ContainerPtrToValuePtr<TArray<bool>>(HudW) = { false, false, false };
            }
            DGRK2::FDGRFunctionCall UpdTip(HudW, TEXT("UpdateGlassTooltip"));
            SetHudBool(TEXT("bGlassHoverActive"), true);
            SetHudInt(TEXT("CachedBattlePhase"), 1);
            SetHudInt(TEXT("LocalHoveredGlassIdx"), 0); // DGR beer 50 in Phase 1 -> Visible
            UpdTip.Exec();
            const bool bP1Show = TipBox && TipBox->GetVisibility() != ESlateVisibility::Collapsed;
            SetHudInt(TEXT("CachedBattlePhase"), 3); // Unopened glass in Phase 3 -> Collapsed
            UpdTip.Exec();
            const bool bP3Hide = TipBox && TipBox->GetVisibility() == ESlateVisibility::Collapsed;
            SetHudInt(TEXT("LocalHoveredGlassIdx"), 1); // Non-DGR drink ID 9999 -> Collapsed
            UpdTip.Exec();
            const bool bNonDgrHide = TipBox && TipBox->GetVisibility() == ESlateVisibility::Collapsed;
            bTipGateOk = bP1Show && bP3Hide && bNonDgrHide;
        }
        Check(bOld2DCardRemoved && bGlassTipUiOk && bTooltipLocOk && bTipGateOk,
              FString::Printf(TEXT("V11Snap2 2D CardGain removed + GlassTooltipBox gating & GetDrinkCardTooltipByID (no2d=%d ui=%d loc=%d gate=%d)"),
                              bOld2DCardRemoved ? 1 : 0, bGlassTipUiOk ? 1 : 0, bTooltipLocOk ? 1 : 0, bTipGateOk ? 1 : 0));
    }

    // 2. Fixed-band monitors (no ScaleBox/R1, 5-card single-row overlap) & transparent GlassBadge
    {
        bool bScreensFixedOk = false;
        UClass* LeftScrCls  = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenLeft.W_DGR_ScreenLeft_C"));
        UClass* RightScrCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenRight.W_DGR_ScreenRight_C"));
        UClass* BadgeScrCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_GlassBadge.W_DGR_GlassBadge_C"));
        if (LeftScrCls && RightScrCls && BadgeScrCls) {
            UUserWidget* LW = CreateWidget<UUserWidget>(World, LeftScrCls);
            UUserWidget* RW = CreateWidget<UUserWidget>(World, RightScrCls);
            UUserWidget* BW = CreateWidget<UUserWidget>(World, BadgeScrCls);
            if (LW && RW && BW) {
                LW->Initialize(); RW->Initialize(); BW->Initialize();
                const bool bNoShiftBoxes = GetObjS2(LW, TEXT("ScreenFitScaleBox")) == nullptr &&
                                           GetObjS2(RW, TEXT("ScreenFitScaleBox")) == nullptr &&
                                           GetObjS2(LW, TEXT("BoxDrunkDrinks")) == nullptr &&
                                           GetObjS2(RW, TEXT("BoxDrunkDrinks")) == nullptr &&
                                           GetObjS2(RW, TEXT("TxtCardRank0")) == nullptr &&
                                           GetObjS2(BW, TEXT("BadgePlate")) == nullptr;
                DGRK2::FDGRFunctionCall RefR(RW, TEXT("RefreshRightScreen"));
                if (!RefR.IsValid()) ++OutMissingFuncCalls;
                RefR.Set<FString>(TEXT("PlayerName"), TEXT("TestDwarf"));
                RefR.Set<bool>(TEXT("bHasSeatedPlayer"), true);
                RefR.Set<int32>(TEXT("PlayerAlcohol"), 3);
                RefR.Set<int32>(TEXT("PlayerAlcoholMax"), 15);
                RefR.Set<int32>(TEXT("HellCoins"), 50);
                RefR.Set<int32>(TEXT("CurrentLP"), 1);
                RefR.Set<int32>(TEXT("ActiveSoulsCount"), 0);
                RefR.Set<TArray<int32>>(TEXT("HandCards"), TArray<int32>({ 1, 2, 3, 4, 5 }));
                RefR.Set<TArray<int32>>(TEXT("HandRanks"), TArray<int32>({ 1, 1, 1, 1, 1 }));
                RefR.Set<bool>(TEXT("bPreserveAlcoholAnim"), false);
                RefR.Exec();
                UWidget* C0 = Cast<UWidget>(GetObjS2(RW, TEXT("ImgCard0")));
                UWidget* C4 = Cast<UWidget>(GetObjS2(RW, TEXT("ImgCard4")));
                UCanvasPanelSlot* S0 = C0 ? Cast<UCanvasPanelSlot>(C0->Slot) : nullptr;
                UCanvasPanelSlot* S4 = C4 ? Cast<UCanvasPanelSlot>(C4->Slot) : nullptr;
                const bool bSingleRowOverlap = S0 && S4 &&
                    FMath::IsNearlyEqual(S0->GetPosition().Y, 26.0f, 1.0f) &&
                    FMath::IsNearlyEqual(S4->GetPosition().Y, 26.0f, 1.0f) &&
                    S4->GetPosition().X > S0->GetPosition().X &&
                    (S4->GetPosition().X - S0->GetPosition().X) < (4.0f * 124.0f);
                DGRK2::FDGRFunctionCall FocOn(BW, TEXT("SetBadgeFocus"));
                FocOn.Set<bool>(TEXT("bFocused"), true);
                FocOn.Exec();
                const bool bBadgeFocusOk = GetBoolS2(BW, TEXT("bIsFocused"));
                bScreensFixedOk = bNoShiftBoxes && bSingleRowOverlap && bBadgeFocusOk;
            }
        }
        Check(bScreensFixedOk, TEXT("V11Snap2 Fixed-band monitors (0 ScaleBox/R1, 5-card single-row overlap) & transparent GlassBadge"));
    }

    // 3. BarCounter flush screens, enlarged GlassBadge, stepped intox + audio, floating emblems & 3D FlyingCard 2-card queue
    {
        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* BC = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        UWidgetComponent* Badge0  = BC ? Cast<UWidgetComponent>(GetObjS2(BC, TEXT("GlassBadge0"))) : nullptr;
        UWidgetComponent* LeftWC  = BC ? Cast<UWidgetComponent>(GetObjS2(BC, TEXT("LeftScreenWidget"))) : nullptr;
        UWidgetComponent* RightWC = BC ? Cast<UWidgetComponent>(GetObjS2(BC, TEXT("RightScreenWidget"))) : nullptr;
        USceneComponent* RightEmb0 = BC ? Cast<USceneComponent>(GetObjS2(BC, TEXT("RightDrinkEmblem0"))) : nullptr;
        USceneComponent* FlyCard   = BC ? Cast<USceneComponent>(GetObjS2(BC, TEXT("FlyingCardMesh"))) : nullptr;

        const float BadgeWorldSize = Badge0 ? (Badge0->GetDrawSize().Y * Badge0->GetRelativeScale3D().Y) : 0.0f;
        const bool bBadgeBig = Badge0 != nullptr &&
                               FMath::IsNearlyEqual(Badge0->GetDrawSize().Y, 320.0f, 1.0f) &&
                               BadgeWorldSize >= 35.0f &&
                               LeftWC != nullptr && FMath::IsNearlyEqual(LeftWC->GetRelativeLocation().Y, 0.96f, 0.02f);
        Check(bBadgeBig,
              FString::Printf(TEXT("V11Snap2 Enlarged GlassBadge0 (drawY=%.0f worldSize=%.1fuu >= 35) & flush screens (Y=%.2f)"),
                              Badge0 ? Badge0->GetDrawSize().Y : 0.0f, BadgeWorldSize,
                              LeftWC ? LeftWC->GetRelativeLocation().Y : 0.0f));

        bool bIntoxAnd3DCardOk = false;
        if (BC && LeftWC && RightWC && RightEmb0 && FlyCard) {
            DGRK2::FDGRFunctionCall PlayAnim(BC, TEXT("Multicast_PlayIntoxGainAnim"));
            if (!PlayAnim.IsValid()) ++OutMissingFuncCalls;
            PlayAnim.Set<int32>(TEXT("FamDrink0"),    20);
            PlayAnim.Set<int32>(TEXT("FamDrink1"),    0);
            PlayAnim.Set<int32>(TEXT("PlayerDrink0"), 10);
            PlayAnim.Set<int32>(TEXT("PlayerDrink1"), 0);
            PlayAnim.Set<int32>(TEXT("FamFrom"),      0);
            PlayAnim.Set<int32>(TEXT("FamTo"),        4);
            PlayAnim.Set<int32>(TEXT("FamMax"),       6);
            PlayAnim.Set<int32>(TEXT("FamDelta"),     4);
            PlayAnim.Set<int32>(TEXT("PlayerFrom"),   0);
            PlayAnim.Set<int32>(TEXT("PlayerTo"),     1);
            PlayAnim.Set<int32>(TEXT("PlayerMax"),    15);
            PlayAnim.Set<int32>(TEXT("PlayerDelta"),  1);
            PlayAnim.Set<float>(TEXT("AnimDuration"), 1.65f);
            PlayAnim.Exec();

            const bool bPausedAndEmblem = GetBoolS2(BC, TEXT("bIntoxManualRedrawPaused")) &&
                                          !LeftWC->GetManuallyRedraw() && !RightWC->GetManuallyRedraw() &&
                                          RightEmb0->IsVisible();

            DGRK2::FDGRFunctionCall TickA(BC, TEXT("TickIntoxGainAnim"));
            for (int32 s = 0; s < 7; ++s) {
                TickA.Set<float>(TEXT("DeltaSeconds"), 0.25f);
                TickA.Exec();
            }
            const bool bSteppedOk = !GetBoolS2(BC, TEXT("bIntoxManualRedrawPaused")) &&
                                    LeftWC->GetManuallyRedraw() && RightWC->GetManuallyRedraw() &&
                                    GetIntS2(BC, TEXT("IntoxStepSoundCount")) >= 3;

            DGRK2::FDGRFunctionCall ClearFn(BC, TEXT("ClearTray"));
            ClearFn.Exec();
            const bool bEmblemSurvivedClear = GetBoolS2(BC, TEXT("bRightEmblemActive0")) && RightEmb0->IsVisible();

            const int32 PrevSfx = GetIntS2(BC, TEXT("IntoxStepSoundCount"));
            PlayAnim.Set<int32>(TEXT("FamFrom"), 4); PlayAnim.Set<int32>(TEXT("FamTo"), 4); PlayAnim.Set<int32>(TEXT("FamDelta"), 0);
            PlayAnim.Set<int32>(TEXT("PlayerFrom"), 1); PlayAnim.Set<int32>(TEXT("PlayerTo"), 1); PlayAnim.Set<int32>(TEXT("PlayerDelta"), 0);
            PlayAnim.Exec();
            TickA.Set<float>(TEXT("DeltaSeconds"), 0.50f); TickA.Exec();
            const bool bZeroDeltaSafe = GetIntS2(BC, TEXT("IntoxStepSoundCount")) == PrevSfx;

            // Negative delta (NumberDown without Playerlimit) & ascending across Max (Playerlimit)
            PlayAnim.Set<int32>(TEXT("FamFrom"), 4); PlayAnim.Set<int32>(TEXT("FamTo"), 2); PlayAnim.Set<int32>(TEXT("FamMax"), 6); PlayAnim.Set<int32>(TEXT("FamDelta"), -2);
            PlayAnim.Set<int32>(TEXT("PlayerFrom"), 5); PlayAnim.Set<int32>(TEXT("PlayerTo"), 3); PlayAnim.Set<int32>(TEXT("PlayerMax"), 15); PlayAnim.Set<int32>(TEXT("PlayerDelta"), -2);
            PlayAnim.Set<float>(TEXT("AnimDuration"), 1.0f);
            PlayAnim.Exec();
            for (int32 s = 0; s < 5; ++s) { TickA.Set<float>(TEXT("DeltaSeconds"), 0.25f); TickA.Exec(); }
            const bool bNegDeltaOk = GetIntS2(BC, TEXT("IntoxStepSoundCount")) > PrevSfx && !GetBoolS2(BC, TEXT("bIntoxLimitSfxPlayed"));

            PlayAnim.Set<int32>(TEXT("FamFrom"), 4); PlayAnim.Set<int32>(TEXT("FamTo"), 6); PlayAnim.Set<int32>(TEXT("FamMax"), 6); PlayAnim.Set<int32>(TEXT("FamDelta"), 2);
            PlayAnim.Set<int32>(TEXT("PlayerFrom"), 3); PlayAnim.Set<int32>(TEXT("PlayerTo"), 3); PlayAnim.Set<int32>(TEXT("PlayerMax"), 15); PlayAnim.Set<int32>(TEXT("PlayerDelta"), 0);
            PlayAnim.Exec();
            for (int32 s = 0; s < 5; ++s) { TickA.Set<float>(TEXT("DeltaSeconds"), 0.25f); TickA.Exec(); }
            const bool bLimitCrossOk = GetBoolS2(BC, TEXT("bIntoxLimitSfxPlayed"));

            DGRK2::FDGRFunctionCall Card1(BC, TEXT("Multicast_PlayWorldCardGain"));
            if (!Card1.IsValid()) ++OutMissingFuncCalls;
            Card1.Set<int32>(TEXT("DrinkID"), 10); Card1.Set<int32>(TEXT("SkillID"), 1); Card1.Set<int32>(TEXT("Rank"), 1);
            Card1.Exec();
            DGRK2::FDGRFunctionCall Card2(BC, TEXT("Multicast_PlayWorldCardGain"));
            Card2.Set<int32>(TEXT("DrinkID"), 20); Card2.Set<int32>(TEXT("SkillID"), 2); Card2.Set<int32>(TEXT("Rank"), 1);
            Card2.Exec();
            const bool bW1 = GetBoolS2(BC, TEXT("bWorldCardAnimActive")) && GetIntS2(BC, TEXT("WorldCardAnimCount")) == 1 && FlyCard->IsVisible();
            DGRK2::FDGRFunctionCall TickC(BC, TEXT("TickWorldCardGainAnim"));
            TickC.Set<float>(TEXT("DeltaSeconds"), 0.42f); TickC.Exec();
            const bool bWFlip = GetBoolS2(BC, TEXT("bWorldCardFlipped"));
            TickC.Set<float>(TEXT("DeltaSeconds"), 0.60f); TickC.Exec();
            const bool bW2 = GetBoolS2(BC, TEXT("bWorldCardAnimActive")) && GetIntS2(BC, TEXT("WorldCardAnimCount")) == 2;
            TickC.Set<float>(TEXT("DeltaSeconds"), 1.00f); TickC.Exec();
            const bool bWEnd = !GetBoolS2(BC, TEXT("bWorldCardAnimActive")) && !FlyCard->IsVisible();

            DGRK2::FDGRFunctionCall FlipA(BC, TEXT("FlipToSideA"));
            FlipA.Exec();
            bIntoxAnd3DCardOk = bPausedAndEmblem && bSteppedOk && bEmblemSurvivedClear && bZeroDeltaSafe &&
                                bNegDeltaOk && bLimitCrossOk &&
                                bW1 && bWFlip && bW2 && bWEnd && !GetBoolS2(BC, TEXT("bRightEmblemActive0"));
            BC->Destroy();
        }
        Check(bIntoxAnd3DCardOk, TEXT("V11Snap2 Stepped Intox+SE (up/down/0-delta/Playerlimit), floating emblems across ClearTray & 3D FlyingCard 2-card queue"));
    }

    // 4. Coin upright facing dwarf (Pitch -90/+90), Authority 1.40s HideCoin timer & HideCoin cleanup + partial-array hand fan guard
    {
        UClass* CoinCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_CoinFlipActor.BP_DGR_CoinFlipActor_C"));
        UClass* ShotCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.ITM_DGR_ShotGlass_Item_C"));
        bool bCoinOk = false;
        bool bPartialFanGuardOk = false;
        if (CoinCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Coin = World->SpawnActor<AActor>(CoinCls, FVector::ZeroVector, FRotator(0.0f, 90.0f, 0.0f), SP);
            UStaticMeshComponent* CM = Coin ? Cast<UStaticMeshComponent>(GetObjS2(Coin, TEXT("CoinMesh"))) : nullptr;
            if (Coin && CM) {
                DGRK2::FDGRFunctionCall StartC(Coin, TEXT("StartCoinFlip"));
                StartC.Set<int32>(TEXT("SkillRank"), 1);
                StartC.Exec();
                DGRK2::FDGRFunctionCall StopH(Coin, TEXT("StopCoinFlipAtPhase"));
                StopH.Set<int32>(TEXT("ClientStopPhase"), 0); // Heaven
                StopH.Exec();
                const bool bHeavPitch = FMath::IsNearlyEqual(CM->GetRelativeRotation().Pitch, -90.0f, 1.0f);
                const bool bTimerArmed = UKismetSystemLibrary::K2_IsTimerActive(Coin, TEXT("HideCoin"));
                DGRK2::FDGRFunctionCall HideC(Coin, TEXT("HideCoin"));
                HideC.Exec();
                const bool bHiddenAfter = !GetBoolS2(Coin, TEXT("bCoinActive")) && !CM->IsVisible() &&
                                          !UKismetSystemLibrary::K2_IsTimerActive(Coin, TEXT("HideCoin"));

                StartC.Exec();
                DGRK2::FDGRFunctionCall StopHell(Coin, TEXT("StopCoinFlipAtPhase"));
                StopHell.Set<int32>(TEXT("ClientStopPhase"), 9); // Hell
                StopHell.Exec();
                const bool bHellPitch = FMath::IsNearlyEqual(CM->GetRelativeRotation().Pitch, 90.0f, 1.0f);
                HideC.Exec();
                bCoinOk = bHeavPitch && bTimerArmed && bHellPitch && bHiddenAfter;
                Coin->Destroy();
            }
        }
        if (ShotCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Shot = World->SpawnActor<AActor>(ShotCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (Shot) {
                DGRK2::FDGRFunctionCall RefH(Shot, TEXT("RefreshHandCards"));
                RefH.Set<TArray<int32>>(TEXT("Cards"), TArray<int32>({ 1, 2 }));
                RefH.Set<TArray<int32>>(TEXT("Ranks"), TArray<int32>({ 1, 1 }));
                RefH.Set<int32>(TEXT("BattlePhase"), 3);
                RefH.Set<bool>(TEXT("bHasSeated"), true);
                RefH.Exec();
                const int32 CntValid = GetIntS2(Shot, TEXT("FanHandCount"));
                // Partial replication: Cards non-empty, Ranks empty -> must preserve FanHandCount == 2!
                RefH.Set<TArray<int32>>(TEXT("Ranks"), TArray<int32>());
                RefH.Exec();
                const int32 CntAfterPartial = GetIntS2(Shot, TEXT("FanHandCount"));
                bPartialFanGuardOk = (CntValid == 2 && CntAfterPartial == 2);
                Shot->Destroy();
            }
        }
        Check(bCoinOk && bPartialFanGuardOk,
              FString::Printf(TEXT("V11Snap2 Coin upright (-90/+90) + HideCoin timer & partial-array hand fan guard (coin=%d guard=%d)"),
                              bCoinOk ? 1 : 0, bPartialFanGuardOk ? 1 : 0));
    }

    // 5. Soul spawning 10x stress test: ALWAYS 3 souls at 3 distinct SpotIndex values (0 pure-node duplicates)
    //    + 6. Tip voice rotation across 12 pulls (0 consecutive repeats, >= 3 distinct lines)
    //    + 7. Turn-1 Rejection01 free reroll works (PlayerFreeChangeCount == 1, 1st Reroll CostPaid == 0)
    {
        UClass* GMCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        UClass* DeckCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
        UClass* CoreCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        UClass* SMCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
        bool bSoulsDistinctOk = false;
        bool bTipRotateOk     = false;
        bool bTurn1FreeOk     = false;
        if (GMCls && DeckCls && CoreCls && SMCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* GM   = World->SpawnActor<AActor>(GMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* SM   = World->SpawnActor<AActor>(SMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (GM && Deck && Core && SM) {
                if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(CoreCls->FindPropertyByName(TEXT("OwnerGameManager")))) P->SetObjectPropertyValue_InContainer(Core, GM);
                if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(CoreCls->FindPropertyByName(TEXT("DeckAndRules")))) P->SetObjectPropertyValue_InContainer(Core, Deck);
                DGRK2::FDGRFunctionCall InitSM(SM, TEXT("InitManager"));
                InitSM.Set<UObject*>(TEXT("InGM"), GM);
                InitSM.Set<UObject*>(TEXT("InDeck"), Deck);
                InitSM.Set<UObject*>(TEXT("InCore"), Core);
                InitSM.Exec();

                // 5. 10x OnIntermissionStarted -> always 3 unique spots
                bSoulsDistinctOk = true;
                FArrayProperty* SpotsProp = CastField<FArrayProperty>(SMCls->FindPropertyByName(TEXT("SpawnedSoulSpots")));
                for (int32 Run = 0; Run < 10 && bSoulsDistinctOk; ++Run) {
                    DGRK2::FDGRFunctionCall Interm(SM, TEXT("OnIntermissionStarted"));
                    Interm.Exec();
                    const int32 Cnt = GetIntS2(SM, TEXT("LastIntermissionSpawnCount"));
                    TSet<int32> UniqueSpots;
                    if (SpotsProp) {
                        const TArray<int32>* SpotsArr = SpotsProp->ContainerPtrToValuePtr<TArray<int32>>(SM);
                        if (SpotsArr) {
                            for (int32 Sp : *SpotsArr) UniqueSpots.Add(Sp);
                        }
                    }
                    if (Cnt != 3 || UniqueSpots.Num() != 3) {
                        bSoulsDistinctOk = false;
                    }
                }
                DGRK2::FDGRFunctionCall DespAll(SM, TEXT("DespawnAllSoulsAndRabbit"));
                DespAll.Exec();

                // 6. Tip voice rotation: 12 pulls, 0 consecutive repeats, >= 3 distinct
                TSet<FName> DistinctTips;
                FName PrevTip = NAME_None;
                bool bNoConsec = true;
                for (int32 i = 0; i < 12; ++i) {
                    DGRK2::FDGRFunctionCall PickTip(GM, TEXT("PickNextTipVoiceRow"));
                    if (!PickTip.IsValid()) { ++OutMissingFuncCalls; bNoConsec = false; break; }
                    PickTip.Exec();
                    const FName CurTip = PickTip.Get<FName>(TEXT("VoiceRow"));
                    if (CurTip.IsNone() || CurTip == PrevTip) bNoConsec = false;
                    PrevTip = CurTip;
                    DistinctTips.Add(CurTip);
                }
                bTipRotateOk = bNoConsec && DistinctTips.Num() >= 3;

                // 7. Turn-1 Rejection01 free reroll
                const FString PKey(TEXT("Snap2Tester"));
                DGRK2::FDGRFunctionCall InitProg(GM, TEXT("EnsurePlayerProgressInitialized"));
                InitProg.Set<FString>(TEXT("PlayerKey"), PKey);
                InitProg.Exec();
                if (FMapProperty* PendProp = CastField<FMapProperty>(SMCls->FindPropertyByName(TEXT("PendingNextRoundByKey")))) {
                    TMap<FString, FString>* PendMap = PendProp->ContainerPtrToValuePtr<TMap<FString, FString>>(SM);
                    if (PendMap) PendMap->Add(PKey, TEXT("DA_Soul_Common_Rejection01"));
                }
                DGRK2::FDGRFunctionCall NewRnd(SM, TEXT("OnNewRoundStarting"));
                NewRnd.Exec();
                DGRK2::FDGRFunctionCall ApplyB(SM, TEXT("ApplyActivePlayerBonusesToBattleCore"));
                ApplyB.Set<FString>(TEXT("PlayerKey"), PKey);
                ApplyB.Exec();
                if (FStrProperty* PKP = CastField<FStrProperty>(CoreCls->FindPropertyByName(TEXT("ActivePlayerKey")))) {
                    PKP->SetPropertyValue_InContainer(Core, PKey);
                }
                DGRK2::FDGRFunctionCall StartR(Core, TEXT("StartBattleRound"));
                StartR.Set<int32>(TEXT("Level"), 1);
                StartR.Set<int32>(TEXT("Round"), 1);
                StartR.Set<bool>(TEXT("bInHardMode"), false);
                StartR.Set<int32>(TEXT("InPlayerAlcMax"), GetIntS2(Core, TEXT("PlayerAlcoholMax")));
                StartR.Set<int32>(TEXT("InPlayerTrickCount"), 1);
                StartR.Set<int32>(TEXT("InPlayerHandLimit"), GetIntS2(Core, TEXT("PlayerHandLimit")));
                StartR.Set<int32>(TEXT("InPlayerCoins"), 100);
                StartR.Set<int32>(TEXT("InPlayerTotalXP"), 0);
                StartR.Exec();

                const int32 FreeCnt = GetIntS2(Core, TEXT("PlayerFreeChangeCount"));
                DGRK2::FDGRFunctionCall Rer1(Core, TEXT("RerollBoard"));
                Rer1.Exec();
                const bool bR1Free = Rer1.Get<bool>(TEXT("bSuccess")) && Rer1.Get<int32>(TEXT("CostPaid")) == 0;
                DGRK2::FDGRFunctionCall Rer2(Core, TEXT("RerollBoard"));
                Rer2.Exec();
                const bool bR2Free = Rer2.Get<bool>(TEXT("bSuccess")) && Rer2.Get<int32>(TEXT("CostPaid")) == 0;
                DGRK2::FDGRFunctionCall Rer3(Core, TEXT("RerollBoard"));
                Rer3.Exec();
                const bool bR3Paid = Rer3.Get<bool>(TEXT("bSuccess")) && Rer3.Get<int32>(TEXT("CostPaid")) > 0;
                bTurn1FreeOk = (FreeCnt == 1) && bR1Free && bR2Free && bR3Paid;

                GM->Destroy(); Deck->Destroy(); Core->Destroy(); SM->Destroy();
            }
        }
        Check(bSoulsDistinctOk, TEXT("V11Snap2 10x OnIntermissionStarted ALWAYS spawns 3 souls at 3 distinct spots"));
        Check(bTipRotateOk,     TEXT("V11Snap2 PickNextTipVoiceRow rotates across >=3 lines with 0 consecutive repeats"));
        Check(bTurn1FreeOk,     TEXT("V11Snap2 Rejection01 soul grants Turn-1 free reroll (CostPaid=0 on 1st, >0 on 2nd)"));
    }

    // 8. V11Snap3 fixes: GlassBadge no bottom clip, clean monitor header & intox bar gap, ESC DGR STATUS style/corner, trimmed Codex PraySoul, Phase 3 glass hover gating
    {
        // 8a. GlassBadge no bottom clip & clean monitor spacing
        bool bBadgeAndScreensOk = false;
        UClass* LeftScrCls  = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenLeft.W_DGR_ScreenLeft_C"));
        UClass* RightScrCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenRight.W_DGR_ScreenRight_C"));
        UClass* BadgeScrCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_GlassBadge.W_DGR_GlassBadge_C"));
        if (LeftScrCls && RightScrCls && BadgeScrCls) {
            UUserWidget* LW = CreateWidget<UUserWidget>(World, LeftScrCls);
            UUserWidget* RW = CreateWidget<UUserWidget>(World, RightScrCls);
            UUserWidget* BW = CreateWidget<UUserWidget>(World, BadgeScrCls);
            if (LW && RW && BW) {
                LW->Initialize(); RW->Initialize(); BW->Initialize();
                UTextBlock* BTxt = Cast<UTextBlock>(GetObjS2(BW, TEXT("TxtAlcohol")));
                UCanvasPanelSlot* BSlot = BTxt ? Cast<UCanvasPanelSlot>(BTxt->Slot) : nullptr;
                const bool bBadgeNoClip = BTxt && BSlot && BSlot->GetPosition().Y <= 180.0f && BTxt->Font.Size <= 80;

                UWidget* LA = Cast<UWidget>(GetObjS2(LW, TEXT("TxtFamAlcohol")));
                UWidget* LB = Cast<UWidget>(GetObjS2(LW, TEXT("FamAlcGaugeBox")));
                UCanvasPanelSlot* LAS = LA ? Cast<UCanvasPanelSlot>(LA->Slot) : nullptr;
                UCanvasPanelSlot* LBS = LB ? Cast<UCanvasPanelSlot>(LB->Slot) : nullptr;
                const bool bLeftClean = GetObjS2(LW, TEXT("ImgHeaderBannerBg")) != nullptr &&
                                        Cast<UOverlay>(GetObjS2(LW, TEXT("HeaderBanner"))) != nullptr &&
                                        LAS && LBS &&
                                        FMath::IsNearlyEqual(LAS->GetAlignment().Y, 0.5f, 0.01f) &&
                                        (LBS->GetPosition().Y - LAS->GetPosition().Y) >= 55.0f;

                UWidget* RA = Cast<UWidget>(GetObjS2(RW, TEXT("TxtPlayerAlcohol")));
                UWidget* RB = Cast<UWidget>(GetObjS2(RW, TEXT("PlAlcGaugeBox")));
                UCanvasPanelSlot* RAS = RA ? Cast<UCanvasPanelSlot>(RA->Slot) : nullptr;
                UCanvasPanelSlot* RBS = RB ? Cast<UCanvasPanelSlot>(RB->Slot) : nullptr;
                const bool bRightClean = GetObjS2(RW, TEXT("ImgHeaderBannerBg")) != nullptr &&
                                         Cast<UOverlay>(GetObjS2(RW, TEXT("HeaderBanner"))) != nullptr &&
                                         RAS && RBS &&
                                         FMath::IsNearlyEqual(RAS->GetAlignment().Y, 0.5f, 0.01f) &&
                                         (RBS->GetPosition().Y - RAS->GetPosition().Y) >= 50.0f;
                bBadgeAndScreensOk = bBadgeNoClip && bLeftClean && bRightClean;
            }
        }
        Check(bBadgeAndScreensOk, TEXT("V11Snap4 GlassBadge no bottom clip, cropped T_DGR_HeadingFrame UOverlay headers & centered intox-bar gap"));

        // 8b. ESC DGR STATUS button: bottom-right corner, DGR button texture, non-focusable so ESC closes ESC menu
        bool bEscBtnOk = false;
        UClass* EscCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_EscapeStatsPanel.W_DGR_EscapeStatsPanel_C"));
        if (EscCls) {
            UUserWidget* EW = CreateWidget<UUserWidget>(World, EscCls);
            if (EW) {
                EW->Initialize();
                UButton* Btn = Cast<UButton>(GetObjS2(EW, TEXT("BtnToggleDGRStats")));
                UCanvasPanelSlot* FS = Btn ? Cast<UCanvasPanelSlot>(Btn->Slot) : nullptr;
                UWidget* Drawer = Cast<UWidget>(GetObjS2(EW, TEXT("StatsDrawer")));
                UCanvasPanelSlot* DS = Drawer ? Cast<UCanvasPanelSlot>(Drawer->Slot) : nullptr;
                UTextBlock* Lbl = Cast<UTextBlock>(GetObjS2(EW, TEXT("TxtToggleLabel")));
                const FAnchors Anc = FS ? FS->GetAnchors() : FAnchors();
                const FAnchors DAnc = DS ? DS->GetAnchors() : FAnchors();
                bEscBtnOk = Btn && !Btn->IsFocusable && FS && DS && Lbl &&
                            FMath::IsNearlyEqual(Anc.Minimum.X, 1.0f, 0.01f) &&
                            FMath::IsNearlyEqual(Anc.Minimum.Y, 1.0f, 0.01f) &&
                            FMath::IsNearlyEqual(DAnc.Minimum.X, 1.0f, 0.01f) &&
                            FMath::IsNearlyEqual(DAnc.Minimum.Y, 1.0f, 0.01f) &&
                            Lbl->ColorAndOpacity.GetSpecifiedColor().R > 0.85f;
            }
        }
        Check(bEscBtnOk, TEXT("V12Snap2 W_DGR_EscapeStatsPanel DGR-textured button bottom-right & non-focusable"));

        // 8c. Trimmed Codex flat-palms PraySoul montages (1.20s lead-in trimmed -> ~2.925s)
        UAnimMontage* PrayM1P = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_PraySoul_Montage.1P_DGR_PraySoul_Montage"));
        UAnimMontage* PrayM3P = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_PraySoul_Montage.3P_DGR_PraySoul_Montage"));
        auto CheckTrimmed = [](UAnimMontage* M) -> bool {
            if (!M || M->SlotAnimTracks.Num() < 1 || M->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() < 1) return false;
            const FAnimSegment& Seg = M->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
            return Seg.AnimStartTime >= 1.15f && M->SequenceLength >= 2.80f && M->SequenceLength <= 3.05f;
        };
        Check(CheckTrimmed(PrayM1P) && CheckTrimmed(PrayM3P),
              FString::Printf(TEXT("V11Snap3 Codex flat-palms PraySoul montages trimmed (1P=%.2fs 3P=%.2fs)"),
                              PrayM1P ? PrayM1P->SequenceLength : -1.0f,
                              PrayM3P ? PrayM3P->SequenceLength : -1.0f));

        // 8d. Phase 3 glass hover toggled by real HandleCardClicked(NeedsTarget) & cleared by HandleGlassClicked
        bool bP3HoverGateOk = false;
        UUserWidget* HudW3 = CreateWidget<UUserWidget>(World, HudCls);
        FActorSpawnParameters SPBr;
        SPBr.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* Br3 = World->SpawnActor<AActor>(BridgeCls, FVector::ZeroVector, FRotator::ZeroRotator, SPBr);
        if (HudW3 && Br3) {
            HudW3->Initialize();
            if (FObjectPropertyBase* PO = CastField<FObjectPropertyBase>(HudCls->FindPropertyByName(TEXT("OwningBridge")))) {
                PO->SetObjectPropertyValue_InContainer(HudW3, Br3);
            }
            if (FArrayProperty* PHC = CastField<FArrayProperty>(BridgeCls->FindPropertyByName(TEXT("RepHandCards")))) {
                *PHC->ContainerPtrToValuePtr<TArray<int32>>(Br3) = { 1 }; // Card 1 (Check) requires target glass
            }
            if (FIntProperty* PPh = CastField<FIntProperty>(HudCls->FindPropertyByName(TEXT("CachedBattlePhase")))) {
                PPh->SetPropertyValue_InContainer(HudW3, 3);
            }
            // Select target card -> glass pick & hover both ON; hover glass 1 -> then deselect must unhover glass cleanly
            DGRK2::FDGRFunctionCall ClickC(HudW3, TEXT("HandleCardClicked"));
            ClickC.Set<int32>(TEXT("CardIdx"), 0);
            ClickC.Exec();
            DGRK2::FDGRFunctionCall HovG(HudW3, TEXT("HandleGlassHovered"));
            HovG.Set<int32>(TEXT("GlassIdx"), 1);
            HovG.Exec();
            const bool bOnAfterSelect = GetIntS2(HudW3, TEXT("SelectedCardIdx")) == 0 &&
                                        GetIntS2(HudW3, TEXT("LocalHoveredGlassIdx")) == 1 &&
                                        GetBoolS2(HudW3, TEXT("bGlassPickActive")) &&
                                        GetBoolS2(HudW3, TEXT("bGlassHoverActive"));
            // Toggle same card off -> glass pick, hover & LocalHoveredGlassIdx all cleared via HandleGlassUnhovered
            ClickC.Exec();
            UWidget* TipBox3 = Cast<UWidget>(GetObjS2(HudW3, TEXT("GlassTooltipBox")));
            const bool bOffAfterDeselect = GetIntS2(HudW3, TEXT("SelectedCardIdx")) == -1 &&
                                           GetIntS2(HudW3, TEXT("LocalHoveredGlassIdx")) == -1 &&
                                           !GetBoolS2(HudW3, TEXT("bGlassPickActive")) &&
                                           !GetBoolS2(HudW3, TEXT("bGlassHoverActive")) &&
                                           TipBox3 && TipBox3->GetVisibility() == ESlateVisibility::Collapsed;
            // Re-select, hover glass 1, then click target glass -> all cleared cleanly
            ClickC.Exec();
            HovG.Exec();
            DGRK2::FDGRFunctionCall ClickG(HudW3, TEXT("HandleGlassClicked"));
            ClickG.Set<int32>(TEXT("GlassIdx"), 1);
            ClickG.Exec();
            const bool bOffAfterGlass = GetIntS2(HudW3, TEXT("SelectedCardIdx")) == -1 &&
                                        GetIntS2(HudW3, TEXT("LocalHoveredGlassIdx")) == -1 &&
                                        !GetBoolS2(HudW3, TEXT("bGlassPickActive")) &&
                                        !GetBoolS2(HudW3, TEXT("bGlassHoverActive"));
            bP3HoverGateOk = bOnAfterSelect && bOffAfterDeselect && bOffAfterGlass;
            Br3->Destroy();
        }
        Check(bP3HoverGateOk, TEXT("V11Snap3 Phase 3 glass hover enabled ONLY when target card selected & cleared on deselect/use"));

        // 8e. V11Snap3 Framing, Femme combat lighting, candelabra eyes aimed at seated dwarf & below-tray subtitles
        bool bFramingAndSubOk = false;
        UClass* SeatCls3 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        UClass* FemCls3  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        if (SeatCls3 && CounterCls && FemCls3 && HudCls) {
            FActorSpawnParameters SP3;
            SP3.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* SC3 = World->SpawnActor<AActor>(SeatCls3, FVector::ZeroVector, FRotator::ZeroRotator, SP3);
            AActor* BC3 = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP3);
            AActor* FM3 = World->SpawnActor<AActor>(FemCls3, FVector::ZeroVector, FRotator::ZeroRotator, SP3);
            UUserWidget* HW3 = CreateWidget<UUserWidget>(World, HudCls);
            if (SC3 && BC3 && FM3 && HW3) {
                HW3->Initialize();
                FVector SeatLoc = FVector::ZeroVector;
                FRotator BaseRot = FRotator::ZeroRotator;
                if (FStructProperty* PLoc = CastField<FStructProperty>(SeatCls3->FindPropertyByName(TEXT("SeatLocation")))) {
                    SeatLoc = *PLoc->ContainerPtrToValuePtr<FVector>(SC3);
                }
                if (FStructProperty* PRot = CastField<FStructProperty>(SeatCls3->FindPropertyByName(TEXT("BaseControlRotation")))) {
                    BaseRot = *PRot->ContainerPtrToValuePtr<FRotator>(SC3);
                }
                const bool bSeatPosOk = SeatLoc.Equals(FVector(2312.6f, -603.0f, -612.6f), 0.5f) &&
                                        FMath::IsNearlyEqual(BaseRot.Pitch, -15.8f, 0.2f);

                USceneComponent* Stool3 = Cast<USceneComponent>(GetObjS2(BC3, TEXT("RestraintStoolMesh")));
                USceneComponent* Cand3  = Cast<USceneComponent>(GetObjS2(BC3, TEXT("Candelabra")));
                bool bAllEyesAimedOk = true;
                if (Cand3) {
                    const FTransform CandXf(Cand3->GetRelativeRotation(), Cand3->GetRelativeLocation());
                    const FVector EyeTargetTray(0.0f, -90.6f, 61.3f);
                    for (int32 ei = 0; ei < 3; ++ei) {
                        USceneComponent* ES = Cast<USceneComponent>(GetObjS2(BC3, *FString::Printf(TEXT("EyeSocket%d"), ei)));
                        USceneComponent* EB = Cast<USceneComponent>(GetObjS2(BC3, *FString::Printf(TEXT("EyeBall%d"), ei)));
                        USceneComponent* LU = Cast<USceneComponent>(GetObjS2(BC3, *FString::Printf(TEXT("EyeUpperLid%d"), ei)));
                        USceneComponent* LL = Cast<USceneComponent>(GetObjS2(BC3, *FString::Printf(TEXT("EyeLowerLid%d"), ei)));
                        if (!ES || !EB || !LU || !LL) { bAllEyesAimedOk = false; break; }
                        const FVector EyePosTray = CandXf.TransformPosition(ES->GetRelativeLocation());
                        const FVector WantDir    = (EyeTargetTray - EyePosTray).GetSafeNormal();
                        const FVector PupilCand  = EB->GetRelativeRotation().RotateVector(FVector(0.0f, -1.0f, 0.0f));
                        const FVector PupilTray  = CandXf.TransformVectorNoScale(PupilCand).GetSafeNormal();
                        if (!LU->GetRelativeRotation().IsNearlyZero(0.5f) ||
                            !LL->GetRelativeRotation().IsNearlyZero(0.5f) ||
                            FVector::DotProduct(PupilTray, WantDir) < 0.999f) {
                            bAllEyesAimedOk = false;
                            break;
                        }
                    }
                } else {
                    bAllEyesAimedOk = false;
                }
                const bool bCandAndEyesOk = Stool3 && Cand3 && bAllEyesAimedOk &&
                                            FMath::IsNearlyEqual(Stool3->GetRelativeLocation().Y, -90.6f, 0.5f) &&
                                            Cand3->GetRelativeLocation().Equals(FVector(45.0f, 24.0f, 0.0f), 0.5f);

                USceneComponent* CmbLight = Cast<USceneComponent>(GetObjS2(FM3, TEXT("FemmeCombatLight")));
                const bool bLightIdleHidden = CmbLight && !CmbLight->IsVisible();
                DGRK2::FDGRFunctionCall SetCmb(FM3, TEXT("SetCombatMode"));
                SetCmb.Set<bool>(TEXT("bInCombat"), true);
                SetCmb.Exec();
                const bool bLightCombatOn = CmbLight && CmbLight->IsVisible();
                SetCmb.Set<bool>(TEXT("bInCombat"), false);
                SetCmb.Exec();
                const bool bLightOffAgain = CmbLight && !CmbLight->IsVisible();

                UWidget* FSub = Cast<UWidget>(GetObjS2(HW3, TEXT("FemmeNativeSubtitle")));
                UWidget* DSub = Cast<UWidget>(GetObjS2(HW3, TEXT("RoundVanillaHUDSubtitles")));
                UCanvasPanelSlot* FSubS = FSub ? Cast<UCanvasPanelSlot>(FSub->Slot) : nullptr;
                UCanvasPanelSlot* DSubS = DSub ? Cast<UCanvasPanelSlot>(DSub->Slot) : nullptr;
                const bool bSubLayoutOk = FSubS && DSubS &&
                                          FSubS->GetAnchors().Minimum.Y >= 0.88f &&
                                          FMath::IsNearlyEqual(FSubS->GetAlignment().Y, 1.0f, 0.01f) &&
                                          DSubS->GetOffsets().Bottom <= 20.0f;

                bFramingAndSubOk = bSeatPosOk && bCandAndEyesOk &&
                                   bLightIdleHidden && bLightCombatOn && bLightOffAgain &&
                                   bSubLayoutOk;
            }
            if (SC3) SC3->Destroy();
            if (BC3) BC3->Destroy();
            if (FM3) FM3->Destroy();
        }
        Check(bFramingAndSubOk, TEXT("V11Snap3 Closer seat (-38cm, orig Z), Femme combat light, aimed candelabra eyes & below-tray subtitles"));
    }

    return Failures;
}

} // namespace DGRVerifyV11
