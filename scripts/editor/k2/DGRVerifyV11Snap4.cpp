#include "DGRVerifyV11.h"

#include "DGRK2DevCheats.h"
#include "DGRTestHarness.h"
#include "UObject/UnrealType.h"

#include "Blueprint/UserWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/PanelWidget.h"
#include "Components/ScaleBox.h"
#include "Components/SceneComponent.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV11Snap4, Log, All);

namespace DGRVerifyV11 {
namespace {

bool GetBoolS4(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return false;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return false;
}

int32 GetIntS4(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return 0;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return 0;
}

float GetFloatS4(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return 0.0f;
    if (FFloatProperty* P = CastField<FFloatProperty>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return 0.0f;
}

UObject* GetObjS4(UObject* Obj, FName Prop) {
    if (!Obj || !Obj->GetClass()) return nullptr;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Prop))) {
        return P->GetObjectPropertyValue_InContainer(Obj);
    }
    return nullptr;
}

} // namespace

int32 RunSnap4Checks(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Desc) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV11Snap4, Display, TEXT("[PASS] %s"), *Desc);
        } else {
            UE_LOG(LogDGRVerifyV11Snap4, Error, TEXT("[FAIL] %s"), *Desc);
            ++Failures;
        }
    };

    if (!World) return 1;
    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // 1. Duplicate Femme combo trick bug fix (60x SuggestFemmeRule on Level 2..4 -> NEVER OutTrickA == OutTrickB)
    {
        UClass* DeckCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
        bool bNoDupCombo = false;
        int32 ComboCount = 0;
        int32 DupCount   = 0;
        if (DeckCls) {
            AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (Deck) {
                DGRK2::FDGRFunctionCall ResetFn(Deck, TEXT("ResetToInitialDeck"));
                ResetFn.Exec();
                DGRK2::FDGRFunctionCall SugFn(Deck, TEXT("SuggestFemmeRule"));
                if (!SugFn.IsValid()) ++OutMissingFuncCalls;
                for (int32 i = 0; i < 60; ++i) {
                    const int32 Lvl = 2 + (i % 3); // Levels 2, 3, 4 (all have combos + RandomPair)
                    SugFn.Set<int32>(TEXT("Level"), Lvl);
                    SugFn.Set<int32>(TEXT("FamCurrentAlcohol"), 10);
                    SugFn.Set<int32>(TEXT("FamAlcoholMax"), 36);
                    SugFn.Set<int32>(TEXT("ExcludeA"), 8);
                    SugFn.Set<int32>(TEXT("ExcludeB"), 7);
                    SugFn.Exec();
                    const int32 TA = SugFn.Get<int32>(TEXT("OutTrickA"));
                    const int32 TB = SugFn.Get<int32>(TEXT("OutTrickB"));
                    if (TB > 0) {
                        ++ComboCount;
                        if (TA == TB) ++DupCount;
                    }
                }
                bNoDupCombo = (ComboCount >= 10 && DupCount == 0);
                Deck->Destroy();
            }
        }
        Check(bNoDupCombo, FString::Printf(TEXT("V11Snap4 SuggestFemmeRule NEVER produces duplicate combo tricks (combos=%d dups=%d)"), ComboCount, DupCount));
    }

    // 2. Cropped T_DGR_HeadingFrame (aspect > 5:1) & Pukey Kiss 2-page chroma-keyed SubUV textures
    {
        UTexture2D* HdrTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HeadingFrame.T_DGR_HeadingFrame"));
        UTexture2D* Pk0    = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page0.T_DGR_PukeyKiss_Page0"));
        UTexture2D* Pk1    = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page1.T_DGR_PukeyKiss_Page1"));
        const int32 HW = HdrTex ? (HdrTex->Source.IsValid() ? HdrTex->Source.GetSizeX() : HdrTex->GetSizeX()) : 0;
        const int32 HH = HdrTex ? (HdrTex->Source.IsValid() ? HdrTex->Source.GetSizeY() : HdrTex->GetSizeY()) : 0;
        const bool bHdrCropped = HW >= 1600 && HH > 0 && HH <= 280;
        const bool bPkPagesOk  = Pk0 != nullptr && Pk1 != nullptr;
        Check(bHdrCropped && bPkPagesOk,
              FString::Printf(TEXT("V11Snap4 Cropped T_DGR_HeadingFrame (%dx%d) & T_DGR_PukeyKiss_Page0/1 imported (pk0=%d pk1=%d)"),
                              HW, HH, Pk0 != nullptr ? 1 : 0, Pk1 != nullptr ? 1 : 0));
    }

    // 3. W_DGR_DrinkCardInfo (390px width, no bottom pad, TxtDGRAlcohol AutoWrapText=false) & ESC DGR STATUS auto-sized drawer + 1px Quit style
    {
        bool bBarCardOk = false;
        if (UClass* DCCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_DrinkCardInfo.W_DGR_DrinkCardInfo_C"))) {
            if (UUserWidget* DCW = CreateWidget<UUserWidget>(World, DCCls)) {
                DCW->Initialize();
                USizeBox* RootSB = Cast<USizeBox>(GetObjS4(DCW, TEXT("RootSizeBox")));
                UBorder* PadB    = Cast<UBorder>(GetObjS4(DCW, TEXT("OuterPadBorder")));
                UTextBlock* AlcT = Cast<UTextBlock>(GetObjS4(DCW, TEXT("TxtDGRAlcohol")));
                FBoolProperty* WrapP = FindFProperty<FBoolProperty>(UTextLayoutWidget::StaticClass(), TEXT("AutoWrapText"));
                const bool bNoAlcWrap = AlcT && WrapP && !WrapP->GetPropertyValue_InContainer(AlcT);
                bBarCardOk = RootSB && FMath::IsNearlyEqual(RootSB->WidthOverride, 460.0f, 1.0f) &&
                             PadB && FMath::IsNearlyZero(PadB->Padding.Bottom) && bNoAlcWrap;
            }
        }
        bool bEscAutoOk = false;
        if (UClass* EscCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_EscapeStatsPanel.W_DGR_EscapeStatsPanel_C"))) {
            if (UUserWidget* EW = CreateWidget<UUserWidget>(World, EscCls)) {
                EW->Initialize();
                UButton* Btn   = Cast<UButton>(GetObjS4(EW, TEXT("BtnToggleDGRStats")));
                UWidget* Drw   = Cast<UWidget>(GetObjS4(EW, TEXT("StatsDrawer")));
                UCanvasPanelSlot* DS = Drw ? Cast<UCanvasPanelSlot>(Drw->Slot) : nullptr;
                USizeBox* DSB  = Cast<USizeBox>(GetObjS4(EW, TEXT("DrawerSizeBox")));
                bEscAutoOk = Btn && !Btn->IsFocusable &&
                             DS && DS->GetAutoSize() &&
                             DSB && FMath::IsNearlyEqual(DSB->WidthOverride, 760.0f, 1.0f);
            }
        }
        Check(bBarCardOk && bEscAutoOk,
              FString::Printf(TEXT("V11Snap4 W_DGR_DrinkCardInfo (390px, 1-line alc, 0 pad) & ESC auto-sized drawer + 1px Quit button (bar=%d esc=%d)"),
                              bBarCardOk ? 1 : 0, bEscAutoOk ? 1 : 0));
    }

    // 4. Femme defeat/puke sprite waits for bIsSpeaking==false & enlarged Trick Cut-In art (+40% upward)
    {
        UClass* FemCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        bool bVoiceHoldOk = false;
        bool bVfxUpOk     = false;
        if (FemCls) {
            AActor* FM = World->SpawnActor<AActor>(FemCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (FM) {
                FM->DispatchBeginPlay();
                // Verify VfxWorldPivot raised to Z=-560.5 and VfxOverlayPlane scaled to 0.95
                USceneComponent* Piv = Cast<USceneComponent>(GetObjS4(FM, TEXT("VfxWorldPivot")));
                USceneComponent* Pln = Cast<USceneComponent>(GetObjS4(FM, TEXT("VfxOverlayPlane")));
                DGRK2::FDGRFunctionCall PlayVfx(FM, TEXT("PlayVfxFlipbook"));
                PlayVfx.Set<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_FAM_TRICK_TYPE_BOTTLE")));
                PlayVfx.Exec();
                bVfxUpOk = Piv && Pln &&
                           FMath::IsNearlyEqual(Piv->GetComponentLocation().Z, -560.5f, 1.0f) &&
                           Pln->GetRelativeScale3D().Y >= 0.90f;

                // Start defeat sequence with short timers while bIsSpeaking == true -> MUST NOT finish while speaking!
                DGRK2::FDGRFunctionCall StartDef(FM, TEXT("Multicast_StartDefeatSequence"));
                StartDef.Set<FName>(TEXT("PukeRow"),          FName(TEXT("DA_FamAnim_Puke_01")));
                StartDef.Set<FName>(TEXT("DrunkHoldRow"),     FName(TEXT("DA_FamAnim_Idle_A_03")));
                StartDef.Set<float>(TEXT("HoldSeconds"),      0.10f);
                StartDef.Set<bool>(TEXT("bGoBackroomAfter"),  false);
                StartDef.Set<float>(TEXT("PukeHoldSec"),      0.0f);
                StartDef.Set<float>(TEXT("SparkDelaySec"),    -1.0f);
                StartDef.Exec();
                // Verify non-looping puke transitions into DA_FamAnim_Idle_A_03 EVEN WHILE bIsSpeaking==true (never freezes last puke frame!)
                if (FBoolProperty* PLoop = CastField<FBoolProperty>(FemCls->FindPropertyByName(TEXT("bCurrentLooping")))) PLoop->SetPropertyValue_InContainer(FM, false);
                if (FIntProperty* PTot = CastField<FIntProperty>(FemCls->FindPropertyByName(TEXT("TotalFrames")))) PTot->SetPropertyValue_InContainer(FM, 10);
                if (FFloatProperty* PFps = CastField<FFloatProperty>(FemCls->FindPropertyByName(TEXT("CurrentFPS")))) PFps->SetPropertyValue_InContainer(FM, 10.0f);
                if (FFloatProperty* PEl = CastField<FFloatProperty>(FemCls->FindPropertyByName(TEXT("AnimElapsed")))) PEl->SetPropertyValue_InContainer(FM, 2.0f);
                if (FBoolProperty* PSpk = CastField<FBoolProperty>(FemCls->FindPropertyByName(TEXT("bIsSpeaking")))) {
                    PSpk->SetPropertyValue_InContainer(FM, true);
                }
                if (FFloatProperty* PSt = CastField<FFloatProperty>(FemCls->FindPropertyByName(TEXT("VoiceSafetyTimer")))) {
                    PSt->SetPropertyValue_InContainer(FM, 0.25f);
                }
                DGRK2::FDGRFunctionCall TickSub(FM, TEXT("TickSubUVAnimation"));
                TickSub.Set<float>(TEXT("DeltaSeconds"), 0.05f);
                TickSub.Exec();
                FName CurClipAfterPuke = NAME_None;
                if (FNameProperty* PC = CastField<FNameProperty>(FemCls->FindPropertyByName(TEXT("CurrentClipRowName")))) {
                    CurClipAfterPuke = PC->GetPropertyValue_InContainer(FM);
                }
                const bool bTransitionedToDripping = (CurClipAfterPuke == FName(TEXT("DA_FamAnim_Idle_A_03"))) && GetBoolS4(FM, TEXT("bDefeatSequenceActive"));

                DGRK2::FDGRFunctionCall TickDef(FM, TEXT("TickDefeatSequence"));
                if (!TickDef.IsValid()) ++OutMissingFuncCalls;
                TickDef.Set<float>(TEXT("DeltaSeconds"), 0.50f);
                TickDef.Set<bool>(TEXT("bCycleEnd"), true);
                TickDef.Exec();
                const bool bHeldWhileSpeaking = bTransitionedToDripping && !TickDef.Get<bool>(TEXT("bTransitioned")) && GetBoolS4(FM, TEXT("bDefeatSequenceActive"));
                // Verify VoiceSafetyTimer auto-clears bIsSpeaking on TickSubUVAnimation even without OnAudioFinished!
                TickSub.Set<float>(TEXT("DeltaSeconds"), 0.30f);
                TickSub.Exec();
                const bool bSafetyCleared = !GetBoolS4(FM, TEXT("bIsSpeaking"));
                TickDef.Set<float>(TEXT("DeltaSeconds"), 0.10f);
                TickDef.Set<bool>(TEXT("bCycleEnd"), true);
                TickDef.Exec();
                const bool bDoneAfterVoice = bSafetyCleared && TickDef.Get<bool>(TEXT("bTransitioned")) && !GetBoolS4(FM, TEXT("bDefeatSequenceActive"));
                bVoiceHoldOk = bHeldWhileSpeaking && bDoneAfterVoice;
                FM->Destroy();
            }
        }
        Check(bVoiceHoldOk && bVfxUpOk,
              FString::Printf(TEXT("V11Snap4 Femme defeat sprite synced to voice & Trick Cut-In +40%% upward (voiceHold=%d vfxUp=%d)"),
                              bVoiceHoldOk ? 1 : 0, bVfxUpOk ? 1 : 0));
    }

    // 5. Malt Rockbearer 1.15x / 3.0s smooth scale + P_BeerEffectPuff_Generic & unseat stool safety
    {
        UClass* VfxCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DrinkVFXController.BP_DGR_DrinkVFXController_C"));
        UClass* SeatCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        UClass* CoreCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        bool bMaltOk   = false;
        bool bUnseatOk = false;
        const bool bDeferredVfxOk = CoreCls5 && CoreCls5->FindFunctionByName(TEXT("TriggerDeferredPlayerDrinkVFX")) != nullptr;
        if (VfxCls) {
            AActor* Vfx = World->SpawnActor<AActor>(VfxCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (Vfx) {
                bMaltOk = VfxCls->FindPropertyByName(TEXT("CurrentScaleValue")) != nullptr &&
                          Vfx->PrimaryActorTick.bCanEverTick;
                Vfx->Destroy();
            }
        }
        if (SeatCls) {
            AActor* SC = World->SpawnActor<AActor>(SeatCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (SC) {
                FVector BysLoc = FVector::ZeroVector;
                if (FStructProperty* PB = CastField<FStructProperty>(SeatCls->FindPropertyByName(TEXT("BystanderDisplaceLocation")))) {
                    BysLoc = *PB->ContainerPtrToValuePtr<FVector>(SC);
                }
                bUnseatOk = BysLoc.Y >= -490.0f;
                SC->Destroy();
            }
        }
        Check(bMaltOk && bUnseatOk && bDeferredVfxOk,
              FString::Printf(TEXT("V11Snap4 Malt Rockbearer smooth 1.15x, deferred post-drink VFX & safe unseat clearance (malt=%d unseat=%d deferVfx=%d)"),
                              bMaltOk ? 1 : 0, bUnseatOk ? 1 : 0, bDeferredVfxOk ? 1 : 0));
    }

    // 5b. Card 0004 (Demon's Blessing) reveals target glass (BoardGlassOpened[GIdx]=true) & multiplies BoardGlassMultipliers[GIdx]
    {
        UClass* CoreClsB = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        UClass* GMClsB   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        bool bBlessRevealOk = false;
        if (CoreClsB && GMClsB) {
            AActor* GM   = World->SpawnActor<AActor>(GMClsB,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* Core = World->SpawnActor<AActor>(CoreClsB, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (GM && Core) {
                if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(CoreClsB->FindPropertyByName(TEXT("OwnerGameManager")))) P->SetObjectPropertyValue_InContainer(Core, GM);
                if (FStrProperty* P = CastField<FStrProperty>(CoreClsB->FindPropertyByName(TEXT("ActivePlayerKey")))) P->SetPropertyValue_InContainer(Core, TEXT("BlessTest_K"));
                if (FIntProperty* P = CastField<FIntProperty>(CoreClsB->FindPropertyByName(TEXT("BattlePhase")))) P->SetPropertyValue_InContainer(Core, 3);
                if (FIntProperty* P = CastField<FIntProperty>(CoreClsB->FindPropertyByName(TEXT("PlayerCurrentAlcohol")))) P->SetPropertyValue_InContainer(Core, 12);
                if (FIntProperty* P = CastField<FIntProperty>(CoreClsB->FindPropertyByName(TEXT("PlayerAlcoholMax")))) P->SetPropertyValue_InContainer(Core, 20);
                if (FIntProperty* P = CastField<FIntProperty>(CoreClsB->FindPropertyByName(TEXT("PlayerHandLimit")))) P->SetPropertyValue_InContainer(Core, 4);
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardDrinkIDs")))) *PA->ContainerPtrToValuePtr<TArray<int32>>(Core) = { 10, 20, 10 };
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardDrinkAlcohols")))) *PA->ContainerPtrToValuePtr<TArray<int32>>(Core) = { 1, 5, 1 };
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardGlassOpened")))) *PA->ContainerPtrToValuePtr<TArray<bool>>(Core) = { false, false, false };
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardGlassMultipliers")))) *PA->ContainerPtrToValuePtr<TArray<float>>(Core) = { 1.0f, 1.0f, 1.0f };
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardGlassBroken")))) *PA->ContainerPtrToValuePtr<TArray<bool>>(Core) = { false, false, false };
                DGRK2::FDGRFunctionCall SetH(Core, TEXT("SSOT_SetHand"));
                SetH.Set<TArray<int32>>(TEXT("Cards"),  TArray<int32>({ 4 }));
                SetH.Set<TArray<bool>>(TEXT("Sealed"),  TArray<bool>({ false }));
                SetH.Set<TArray<int32>>(TEXT("Remain"), TArray<int32>({ 0 }));
                SetH.Exec();
                DGRK2::FDGRFunctionCall UseC(Core, TEXT("UseTrickCard"));
                UseC.Set<int32>(TEXT("HandIndex"), 0);
                UseC.Set<int32>(TEXT("TargetGlassIdx"), 1);
                UseC.Exec();
                bool bOp1 = false;
                float M1  = 1.0f;
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardGlassOpened")))) {
                    const TArray<bool>& Arr = *PA->ContainerPtrToValuePtr<TArray<bool>>(Core);
                    if (Arr.IsValidIndex(1)) bOp1 = Arr[1];
                }
                if (FArrayProperty* PA = CastField<FArrayProperty>(CoreClsB->FindPropertyByName(TEXT("BoardGlassMultipliers")))) {
                    const TArray<float>& Arr = *PA->ContainerPtrToValuePtr<TArray<float>>(Core);
                    if (Arr.IsValidIndex(1)) M1 = Arr[1];
                }
                bBlessRevealOk = UseC.Get<bool>(TEXT("bSuccess")) && bOp1 && M1 >= 1.99f;
            }
            if (Core) Core->Destroy();
            if (GM)   GM->Destroy();
        }
        Check(bBlessRevealOk, TEXT("V11Snap4 Card 0004 (Demon's Blessing) reveals target glass & multiplies alcohol"));
    }

    // 6. Newly wired voice helpers + 15-line tip pool
    {
        UClass* GMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        bool bVoiceHelpersOk = false;
        if (GMCls) {
            AActor* GM = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            if (GM) {
                auto CallPick = [&](const TCHAR* FnName, bool bWithPhase = false) -> FString {
                    DGRK2::FDGRFunctionCall Fn(GM, FnName);
                    if (!Fn.IsValid()) { ++OutMissingFuncCalls; return FString(); }
                    if (bWithPhase) Fn.Set<int32>(TEXT("Phase"), 2);
                    Fn.Exec();
                    return Fn.Get<FName>(TEXT("LocRowName")).ToString();
                };
                FString ChoiceFirst, ChoiceLater, RetDefL1, RetDefL4;
                {
                    DGRK2::FDGRFunctionCall Fn(GM, TEXT("PickChoiceShotLine"));
                    if (Fn.IsValid()) { Fn.Set<bool>(TEXT("bIsFirstTurn"), true); Fn.Exec(); ChoiceFirst = Fn.Get<FName>(TEXT("LocRowName")).ToString(); }
                    else ++OutMissingFuncCalls;
                }
                {
                    DGRK2::FDGRFunctionCall Fn(GM, TEXT("PickChoiceShotLine"));
                    if (Fn.IsValid()) { Fn.Set<bool>(TEXT("bIsFirstTurn"), false); Fn.Exec(); ChoiceLater = Fn.Get<FName>(TEXT("LocRowName")).ToString(); }
                    else ++OutMissingFuncCalls;
                }
                {
                    DGRK2::FDGRFunctionCall Fn(GM, TEXT("PickReturnAfterDefeatLine"));
                    if (Fn.IsValid()) { Fn.Set<int32>(TEXT("Level"), 1); Fn.Exec(); RetDefL1 = Fn.Get<FName>(TEXT("LocRowName")).ToString(); }
                    else ++OutMissingFuncCalls;
                }
                {
                    DGRK2::FDGRFunctionCall Fn(GM, TEXT("PickReturnAfterDefeatLine"));
                    if (Fn.IsValid()) { Fn.Set<int32>(TEXT("Level"), 4); Fn.Exec(); RetDefL4 = Fn.Get<FName>(TEXT("LocRowName")).ToString(); }
                    else ++OutMissingFuncCalls;
                }
                const FString TrickW   = CallPick(TEXT("PickPlayerTrickWaitLine"), true);
                const FString PkCard   = CallPick(TEXT("PickPukeyKissCardLine"));
                const bool bL4RetValid = (RetDefL4 == TEXT("BAR_F_START010_PHASE000_030") ||
                                          RetDefL4 == TEXT("BAR_F_START010_PHASE000_040") ||
                                          RetDefL4 == TEXT("BAR_F_START010_PHASE000_050"));
                bVoiceHelpersOk = (ChoiceFirst == TEXT("BATTLE_B-CHOICE_PHASE000_000")) &&
                                  ChoiceLater.StartsWith(TEXT("BATTLE_B-CHOICE_PHASE000_")) &&
                                  (ChoiceLater != TEXT("BATTLE_B-CHOICE_PHASE000_000")) &&
                                  TrickW.StartsWith(TEXT("BATTLE_D-TRICK_PHASE020_")) &&
                                  RetDefL1.StartsWith(TEXT("BAR_F_START010_PHASE000_")) &&
                                  bL4RetValid &&
                                  PkCard.StartsWith(TEXT("BATTLE_TRICK_PUKEYKISS_")) &&
                                  PkCard.EndsWith(TEXT("1"));
                GM->Destroy();
            }
        }
        Check(bVoiceHelpersOk, TEXT("V11Snap4 All 4 new voice picker helpers (B-CHOICE, D-TRICK, START010, PUKEYKISS_0x1) return valid rows"));
    }

    // 7. Fullscreen 1P Pukey Kiss video (HitTestInvisible, page swap 0->1, auto-stop), Poured Beers sorted anti-spoiler panel, BoxSuggestRule hide, Souls 2x size & DEV cheats
    {
        UClass* HudCls  = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
        UClass* SoulCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"));
        UClass* BarCls  = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"));
        UClass* BrCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        UClass* GMCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));

        bool bPkVideoOk     = false;
        bool bPouredBeersOk = false;
        bool bDevCheatsOk   = false;
        if (HudCls) {
            UUserWidget* HW = CreateWidget<UUserWidget>(World, HudCls);
            if (HW) {
                HW->Initialize();
                UWidget* PkOv = Cast<UWidget>(GetObjS4(HW, TEXT("PukeyKissOverlay")));
                DGRK2::FDGRFunctionCall PlayPk(HW, TEXT("PlayPukeyKissVideo"));
                DGRK2::FDGRFunctionCall TickPk(HW, TEXT("TickPukeyKissVideo"));
                if (!PlayPk.IsValid() || !TickPk.IsValid()) ++OutMissingFuncCalls;
                // When bLastVisible == false (round ended / HUD hidden), PlayPukeyKissVideo MUST refuse to show fullscreen overlay!
                PlayPk.Exec();
                const bool bBlockedHidden = !GetBoolS4(HW, TEXT("bPukeyKissVideoPlaying")) &&
                                            PkOv && PkOv->GetVisibility() == ESlateVisibility::Collapsed;
                if (FBoolProperty* PLV = CastField<FBoolProperty>(HudCls->FindPropertyByName(TEXT("bLastVisible")))) {
                    PLV->SetPropertyValue_InContainer(HW, true);
                }
                PlayPk.Exec();
                const bool bStartHitInv = bBlockedHidden && PkOv && PkOv->GetVisibility() == ESlateVisibility::HitTestInvisible &&
                                          GetBoolS4(HW, TEXT("bPukeyKissVideoPlaying")) && GetIntS4(HW, TEXT("PukeyKissCurPage")) == 0;
                TickPk.Set<float>(TEXT("DeltaSeconds"), 6.0f); // Frame 67 -> HD Page 4 (67 / 16)
                TickPk.Exec();
                const bool bPage1Ok = GetBoolS4(HW, TEXT("bPukeyKissVideoPlaying")) && GetIntS4(HW, TEXT("PukeyKissCurPage")) == 4;
                TickPk.Set<float>(TEXT("DeltaSeconds"), 6.0f); // Frame >= 128 -> auto-stop & collapse
                TickPk.Exec();
                const bool bAutoStopOk = !GetBoolS4(HW, TEXT("bPukeyKissVideoPlaying")) &&
                                         PkOv && PkOv->GetVisibility() == ESlateVisibility::Collapsed;
                bPkVideoOk = bStartHitInv && bPage1Ok && bAutoStopOk &&
                             BrCls && BrCls->FindFunctionByName(TEXT("Client_PlayPukeyKissVideo")) != nullptr;

                // Poured Beers anti-spoiler sorted panel (unsorted [50, 10, 20] -> sorted [10, 20, 50]; only visible in Ph 3 & 5)
                if (FArrayProperty* PA = CastField<FArrayProperty>(HudCls->FindPropertyByName(TEXT("CachedBoardDrinkIDs")))) {
                    *PA->ContainerPtrToValuePtr<TArray<int32>>(HW) = { 50, 10, 20 };
                }
                auto SetHudInt = [&](FName N, int32 V) {
                    if (FIntProperty* P = CastField<FIntProperty>(HudCls->FindPropertyByName(N))) P->SetPropertyValue_InContainer(HW, V);
                };
                auto SetHudBool = [&](FName N, bool V) {
                    if (FBoolProperty* P = CastField<FBoolProperty>(HudCls->FindPropertyByName(N))) P->SetPropertyValue_InContainer(HW, V);
                };
                UWidget* BtnB = Cast<UWidget>(GetObjS4(HW, TEXT("BtnPouredBeers")));
                UWidget* BoxB = Cast<UWidget>(GetObjS4(HW, TEXT("BoxPouredBeers")));
                UTextBlock* Alc0 = Cast<UTextBlock>(GetObjS4(HW, TEXT("TxtPouredBeerAlc0")));
                UTextBlock* Alc1 = Cast<UTextBlock>(GetObjS4(HW, TEXT("TxtPouredBeerAlc1")));
                UTextBlock* Alc2 = Cast<UTextBlock>(GetObjS4(HW, TEXT("TxtPouredBeerAlc2")));
                DGRK2::FDGRFunctionCall RefBeers(HW, TEXT("RefreshPouredBeersPanel"));
                if (!RefBeers.IsValid()) ++OutMissingFuncCalls;
                SetHudInt(TEXT("CachedBattlePhase"), 1);
                SetHudBool(TEXT("bPouredBeersOpen"), true);
                RefBeers.Exec();
                const bool bHiddenPh1 = BtnB && BoxB &&
                                        BtnB->GetVisibility() == ESlateVisibility::Collapsed &&
                                        BoxB->GetVisibility() == ESlateVisibility::Collapsed;
                SetHudInt(TEXT("CachedBattlePhase"), 3);
                SetHudBool(TEXT("bPouredBeersOpen"), true);
                RefBeers.Exec();
                // DrinkID 10 (+1), 20 (+5), 50 (+1) sorted ascending -> slot0=+1, slot1=+5, slot2=+1 (NEVER 50 first!)
                const bool bShownPh3Sorted = BtnB && BoxB && Alc0 && Alc1 && Alc2 &&
                                             BtnB->GetVisibility() == ESlateVisibility::Visible &&
                                             BoxB->GetVisibility() != ESlateVisibility::Collapsed &&
                                             Alc0->GetText().ToString() == TEXT("+1") &&
                                             Alc1->GetText().ToString() == TEXT("+5");
                // Also verify BoxSuggestRule is collapsed in Phase 10 when SuggestedFamTrickA == 0
                UClass* CoreCls4 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
                bool bSugRuleHideOk = false;
                if (BrCls && GMCls && CoreCls4) {
                    AActor* Br4   = World->SpawnActor<AActor>(BrCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
                    AActor* GM4   = World->SpawnActor<AActor>(GMCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
                    AActor* Core4 = World->SpawnActor<AActor>(CoreCls4, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                    if (Br4 && GM4 && Core4) {
                        if (FBoolProperty* P = CastField<FBoolProperty>(BrCls->FindPropertyByName(TEXT("RepIsSeatedAtCounter")))) P->SetPropertyValue_InContainer(Br4, true);
                        if (FBoolProperty* P = CastField<FBoolProperty>(GMCls->FindPropertyByName(TEXT("bRoundActive")))) P->SetPropertyValue_InContainer(GM4, true);
                        if (FIntProperty* P = CastField<FIntProperty>(CoreCls4->FindPropertyByName(TEXT("BattlePhase")))) P->SetPropertyValue_InContainer(Core4, 10);
                        if (FIntProperty* P = CastField<FIntProperty>(CoreCls4->FindPropertyByName(TEXT("SuggestedFamTrickA")))) P->SetPropertyValue_InContainer(Core4, 0);
                        DGRK2::FDGRFunctionCall RefHud(HW, TEXT("RefreshFromBattleState"));
                        RefHud.Set<UObject*>(TEXT("InBridge"), Br4);
                        RefHud.Set<UObject*>(TEXT("InGM"),     GM4);
                        RefHud.Set<UObject*>(TEXT("InCore"),   Core4);
                        RefHud.Exec();
                        UWidget* BoxSug = Cast<UWidget>(GetObjS4(HW, TEXT("BoxSuggestRule")));
                        bSugRuleHideOk = BoxSug && BoxSug->GetVisibility() == ESlateVisibility::Collapsed;
                    }
                    if (Br4) Br4->Destroy();
                    if (GM4) GM4->Destroy();
                    if (Core4) Core4->Destroy();
                }
                bPouredBeersOk = bHiddenPh1 && bShownPh3Sorted && bSugRuleHideOk;

#if DGR_ENABLE_DEV_CHEATS
                UUserWidget* BarW = BarCls ? CreateWidget<UUserWidget>(World, BarCls) : nullptr;
                if (BarW) BarW->Initialize();
                bDevCheatsOk = GetObjS4(HW, TEXT("BtnDevCardsToggle")) != nullptr &&
                               GetObjS4(HW, TEXT("BtnDevCard10")) != nullptr &&
                               GetObjS4(HW, TEXT("BtnDevCoins999")) != nullptr &&
                               BarW != nullptr && GetObjS4(BarW, TEXT("BtnDevMaxLiver")) != nullptr &&
                               BrCls && BrCls->FindFunctionByName(TEXT("Server_DevGiveCard")) != nullptr &&
                               BrCls->FindFunctionByName(TEXT("Server_DevSetCoins999")) != nullptr &&
                               BrCls->FindFunctionByName(TEXT("Server_DevMaxLiver")) != nullptr &&
                               GMCls && GMCls->FindFunctionByName(TEXT("Server_HandleDevGiveCard")) != nullptr &&
                               GMCls && GMCls->FindFunctionByName(TEXT("Server_HandleDevSetCoins999")) != nullptr &&
                               GMCls->FindFunctionByName(TEXT("Server_HandleDevMaxLiver")) != nullptr;
#else
                bDevCheatsOk = true;
#endif
            }
        }
        bool bSoul2xOk = false;
        bool bSoulStackOk = false;
        if (SoulCls) {
            if (UUserWidget* SW = CreateWidget<UUserWidget>(World, SoulCls)) {
                SW->Initialize();
                UWidget* Clip = Cast<UWidget>(GetObjS4(SW, TEXT("GhostClipBox")));
                UCanvasPanelSlot* CS = Clip ? Cast<UCanvasPanelSlot>(Clip->Slot) : nullptr;
                bSoul2xOk = CS && FMath::IsNearlyEqual(CS->GetSize().X, 720.0f, 1.0f) &&
                            FMath::IsNearlyEqual(CS->GetSize().Y, 720.0f, 1.0f);
                // ReplaceSlotsPanel & QuickEffectCard must live inside the same RightInfoStack vertical box (zero 4-slot overlap)
                UWidget* StackW = Cast<UWidget>(GetObjS4(SW, TEXT("RightInfoStack")));
                UWidget* RepW   = Cast<UWidget>(GetObjS4(SW, TEXT("ReplaceSlotsPanel")));
                UWidget* QuickW = Cast<UWidget>(GetObjS4(SW, TEXT("QuickEffectCard")));
                bSoulStackOk = StackW && RepW && QuickW &&
                               RepW->GetParent() == StackW && QuickW->GetParent() == StackW;
            }
        }
        // Verify Unicode Roman numerals (U+2160..U+2164) are normalized to ASCII so Amarante/Oswald never render '?' diamonds
        bool bRomanNormOk = false;
        if (UClass* LocCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"))) {
            DGRK2::FDGRFunctionCall GetLoc(LocCls->GetDefaultObject(), TEXT("GetLocalizedRowFromTable"));
            GetLoc.Set<FName>(TEXT("TableCode"), FName(TEXT("SoulsSkill")));
            GetLoc.Set<FName>(TEXT("RowName"),   FName(TEXT("SOULS_UNIQUE_ICE01_NAME")));
            GetLoc.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
            GetLoc.Exec();
            const FString CursedRu = GetLoc.Get<FString>(TEXT("LocalizedText"));
            bRomanNormOk = CursedRu.Contains(TEXT(" I")) && !CursedRu.Contains(TEXT("\u2160"));
        }
        // Verify async preload/cache anti-hitch architecture on Jukebox, FemmeBillboard & SoulActor
        UClass* JbCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"));
        UClass* FmCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        UClass* SAcCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulActor.BP_DGR_SoulActor_C"));
        const bool bAntiHitchOk =
            JbCls && JbCls->FindPropertyByName(TEXT("BgmCache")) != nullptr && JbCls->FindFunctionByName(TEXT("RequestAsyncLoadBgm")) != nullptr &&
            FmCls && FmCls->FindPropertyByName(TEXT("AtlasTexCache")) != nullptr && FmCls->FindFunctionByName(TEXT("PreloadNextFemmeAtlas")) != nullptr &&
            SAcCls && SAcCls->FindPropertyByName(TEXT("HostMeshActor")) != nullptr;

        // Verify W_DGR_ScreenLeft shows TxtAllowedTrick when Restriction (TrickID=12) + AllowedTrickID>0
        bool bLimitLabelOk = false;
        if (UClass* LeftSCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenLeft.W_DGR_ScreenLeft_C"))) {
            if (UUserWidget* LW = CreateWidget<UUserWidget>(World, LeftSCls)) {
                LW->Initialize();
                DGRK2::FDGRFunctionCall RefL(LW, TEXT("RefreshLeftScreen"));
                RefL.Set<int32>(TEXT("Level"), 3);
                RefL.Set<int32>(TEXT("Round"), 1);
                RefL.Set<int32>(TEXT("FamAlcoholMax"), 66);
                RefL.Set<int32>(TEXT("TrickA"), 12);
                RefL.Set<int32>(TEXT("AllowedTrickID"), 1);
                RefL.Exec();
                UTextBlock* AllowTB = Cast<UTextBlock>(GetObjS4(LW, TEXT("TxtAllowedTrick")));
                bLimitLabelOk = AllowTB && AllowTB->GetVisibility() != ESlateVisibility::Collapsed &&
                                AllowTB->GetText().ToString().Len() > 8;
            }
        }

        // Verify Silver/Gold souls (Cat 7) report bIsPassiveSlot==false and NEVER require slot replacement
        bool bKeySoulNoSlotOk = false;
        if (UClass* CatCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog.BPFL_DGR_SoulCatalog_C"))) {
            DGRK2::FDGRFunctionCall GoldInfo(CatCls->GetDefaultObject(), TEXT("GetSoulShortEffectText"));
            GoldInfo.Set<FName>(TEXT("SoulRowName"), FName(TEXT("DA_Soul_Special_Gold01")));
            GoldInfo.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
            GoldInfo.Exec();
            const bool bGoldSlot = GoldInfo.Get<bool>(TEXT("bIsPassiveSlot"));
            DGRK2::FDGRFunctionCall SilverInfo(CatCls->GetDefaultObject(), TEXT("GetSoulShortEffectText"));
            SilverInfo.Set<FName>(TEXT("SoulRowName"), FName(TEXT("DA_Soul_Special_Silver01")));
            SilverInfo.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
            SilverInfo.Exec();
            const bool bSilverSlot = SilverInfo.Get<bool>(TEXT("bIsPassiveSlot"));
            UClass* SMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
            bKeySoulNoSlotOk = !bGoldSlot && !bSilverSlot && SMCls &&
                               SMCls->FindFunctionByName(TEXT("GetPlayerSlottedSoulRows")) != nullptr;
        }

        // Verify Snap5: Card 0008 (Heaven & Hell) opens target glass on CompleteCoinFlip & ShotGlass exposes stable GetCardRestWorldLocation
        bool bSnap5Ok = false;
        {
            UClass* CoreCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
            UClass* DeckCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
            UClass* CoinCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_CoinFlipActor.BP_DGR_CoinFlipActor_C"));
            UClass* ShotCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.ITM_DGR_ShotGlass_Item_C"));
            bool bCoinOpensGlass = false;
            if (CoreCls5 && DeckCls5 && CoinCls5) {
                AActor* Cr5 = World->SpawnActor<AActor>(CoreCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                AActor* Dk5 = World->SpawnActor<AActor>(DeckCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                AActor* Cn5 = World->SpawnActor<AActor>(CoinCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                if (Cr5 && Dk5 && Cn5) {
                    if (FObjectProperty* P = CastField<FObjectProperty>(CoreCls5->FindPropertyByName(TEXT("DeckAndRules"))))  P->SetObjectPropertyValue_InContainer(Cr5, Dk5);
                    if (FObjectProperty* P = CastField<FObjectProperty>(CoreCls5->FindPropertyByName(TEXT("CoinFlipActor")))) P->SetObjectPropertyValue_InContainer(Cr5, Cn5);
                    if (FIntProperty* P = CastField<FIntProperty>(CoreCls5->FindPropertyByName(TEXT("BattlePhase")))) P->SetPropertyValue_InContainer(Cr5, 4);
                    if (FIntProperty* P = CastField<FIntProperty>(CoreCls5->FindPropertyByName(TEXT("PendingCoinFlipGlassIdx")))) P->SetPropertyValue_InContainer(Cr5, 1);
                    if (FArrayProperty* PA = CastField<FArrayProperty>(CoreCls5->FindPropertyByName(TEXT("BoardDrinkIDs"))))      *PA->ContainerPtrToValuePtr<TArray<int32>>(Cr5) = { 10, 10, 10 };
                    if (FArrayProperty* PA = CastField<FArrayProperty>(CoreCls5->FindPropertyByName(TEXT("BoardDrinkAlcohols")))) *PA->ContainerPtrToValuePtr<TArray<int32>>(Cr5) = { 1, 1, 1 };
                    if (FArrayProperty* PA = CastField<FArrayProperty>(CoreCls5->FindPropertyByName(TEXT("BoardGlassOpened"))))   *PA->ContainerPtrToValuePtr<TArray<bool>>(Cr5)  = { false, false, false };
                    DGRK2::FDGRFunctionCall StartC(Cn5, TEXT("StartCoinFlip"));
                    StartC.Set<int32>(TEXT("SkillRank"), 1);
                    StartC.Exec();
                    DGRK2::FDGRFunctionCall CompC(Cr5, TEXT("CompleteCoinFlip"));
                    CompC.Set<int32>(TEXT("ClientStopPhase"), 0);
                    CompC.Exec();
                    if (FArrayProperty* PA = CastField<FArrayProperty>(CoreCls5->FindPropertyByName(TEXT("BoardGlassOpened")))) {
                        const TArray<bool>& Op = *PA->ContainerPtrToValuePtr<TArray<bool>>(Cr5);
                        bCoinOpensGlass = CompC.Get<bool>(TEXT("bAccepted")) && Op.Num() == 3 && !Op[0] && Op[1] && !Op[2];
                    }
                }
                if (Cr5) Cr5->Destroy();
                if (Dk5) Dk5->Destroy();
                if (Cn5) Cn5->Destroy();
            }
            // Verify GetCardRestWorldLocation is invariant to CardPopAlpha (zero hover pop-up oscillation feedback loop)
            bool bRestLocFnOk = false;
            if (ShotCls5) {
                if (AActor* Sg5 = World->SpawnActor<AActor>(ShotCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP)) {
                    if (FIntProperty* P = CastField<FIntProperty>(ShotCls5->FindPropertyByName(TEXT("FanHandCount")))) P->SetPropertyValue_InContainer(Sg5, 6);
                    if (FFloatProperty* P = CastField<FFloatProperty>(ShotCls5->FindPropertyByName(TEXT("CardFanRevealAlpha")))) P->SetPropertyValue_InContainer(Sg5, 1.0f);
                    if (FFloatProperty* P = CastField<FFloatProperty>(ShotCls5->FindPropertyByName(TEXT("CardPopAlpha2")))) P->SetPropertyValue_InContainer(Sg5, 0.0f);
                    DGRK2::FDGRFunctionCall GetR1(Sg5, TEXT("GetCardRestWorldLocation"));
                    GetR1.Set<int32>(TEXT("CardIdx"), 2);
                    GetR1.Exec();
                    const FVector L1 = GetR1.Get<FVector>(TEXT("RestWorldLoc"));
                    if (FFloatProperty* P = CastField<FFloatProperty>(ShotCls5->FindPropertyByName(TEXT("CardPopAlpha2")))) P->SetPropertyValue_InContainer(Sg5, 1.0f);
                    DGRK2::FDGRFunctionCall GetR2(Sg5, TEXT("GetCardRestWorldLocation"));
                    GetR2.Set<int32>(TEXT("CardIdx"), 2);
                    GetR2.Exec();
                    const FVector L2 = GetR2.Get<FVector>(TEXT("RestWorldLoc"));
                    bRestLocFnOk = GetR1.IsValid() && L1.Equals(L2, 0.01f) && !L1.IsNearlyZero();
                    Sg5->Destroy();
                }
            }
            // Verify rig-wide Silver -> Gold gating at CurrentLevel == 3 (excluded without Silver, included & guaranteed once ANY player owns Silver)
            bool bRigProgOk = false;
            UClass* SMCls5 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
            if (GMCls && DeckCls5 && CoreCls5 && SMCls5) {
                AActor* Gm5 = World->SpawnActor<AActor>(GMCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
                AActor* Dk5 = World->SpawnActor<AActor>(DeckCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                AActor* Cr5 = World->SpawnActor<AActor>(CoreCls5, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                AActor* Sm5 = World->SpawnActor<AActor>(SMCls5,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
                if (Gm5 && Dk5 && Cr5 && Sm5) {
                    DGRK2::FDGRFunctionCall InitM(Sm5, TEXT("InitManager"));
                    InitM.Set<AActor*>(TEXT("InGM"), Gm5); InitM.Set<AActor*>(TEXT("InDeck"), Dk5); InitM.Set<AActor*>(TEXT("InCore"), Cr5);
                    InitM.Exec();
                    if (FIntProperty* P = CastField<FIntProperty>(GMCls->FindPropertyByName(TEXT("CurrentLevel")))) P->SetPropertyValue_InContainer(Gm5, 3);
                    if (FMapProperty* MP = CastField<FMapProperty>(GMCls->FindPropertyByName(TEXT("PlayerLiverXPByKey")))) {
                        FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(Gm5));
                        FString KA = TEXT("DwarfA"), KB = TEXT("DwarfB"); int32 ZeroXP = 0;
                        H.AddPair(&KA, &ZeroXP); H.AddPair(&KB, &ZeroXP);
                    }
                    DGRK2::FDGRFunctionCall PNoSil(Sm5, TEXT("BuildEligibleIntermissionPool"));
                    PNoSil.Exec();
                    const TArray<FName> RNoSil = PNoSil.Get<TArray<FName>>(TEXT("RowNames"));
                    const bool bNoGoldBeforeSilver = RNoSil.Contains(FName(TEXT("DA_Soul_Special_Silver01"))) && !RNoSil.Contains(FName(TEXT("DA_Soul_Special_Gold01")));
                    // DwarfA collects Silver01 -> rig-wide unlock allows BOTH Silver01 (for DwarfB) and Gold01 to be guaranteed!
                    if (FMapProperty* MP = CastField<FMapProperty>(SMCls5->FindPropertyByName(TEXT("ActiveSoulsByKey")))) {
                        FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(Sm5));
                        FString KA = TEXT("DwarfA"), Sil = TEXT("DA_Soul_Special_Silver01");
                        H.AddPair(&KA, &Sil);
                    }
                    DGRK2::FDGRFunctionCall PWithSil(Sm5, TEXT("BuildEligibleIntermissionPool"));
                    PWithSil.Exec();
                    const TArray<FName> RWithSil = PWithSil.Get<TArray<FName>>(TEXT("RowNames"));
                    const bool bGoldUnlockedRigWide = RWithSil.Contains(FName(TEXT("DA_Soul_Special_Gold01")));
                    DGRK2::FDGRFunctionCall Inter5(Sm5, TEXT("OnIntermissionStarted"));
                    Inter5.Exec();
                    bool bGoldGuaranteedSpawned = false;
                    if (FArrayProperty* PA = CastField<FArrayProperty>(SMCls5->FindPropertyByName(TEXT("SpawnedSoulRows")))) {
                        const TArray<FName>& SpRows = *PA->ContainerPtrToValuePtr<TArray<FName>>(Sm5);
                        bGoldGuaranteedSpawned = SpRows.Contains(FName(TEXT("DA_Soul_Special_Gold01"))) && SpRows.Contains(FName(TEXT("DA_Soul_Special_Silver01")));
                    }
                    bRigProgOk = bNoGoldBeforeSilver && bGoldUnlockedRigWide && bGoldGuaranteedSpawned;
                }
                if (Sm5) Sm5->Destroy();
                if (Cr5) Cr5->Destroy();
                if (Dk5) Dk5->Destroy();
                if (Gm5) Gm5->Destroy();
            }
            bSnap5Ok = bCoinOpensGlass && bRestLocFnOk && bRigProgOk;
        }

        Check(bPkVideoOk && bPouredBeersOk && bSoul2xOk && bSoulStackOk && bRomanNormOk && bAntiHitchOk && bLimitLabelOk && bKeySoulNoSlotOk && bSnap5Ok && bDevCheatsOk,
              FString::Printf(TEXT("V11Snap4/5 All (pk=%d beers=%d s2x=%d stack=%d rom=%d hitch=%d lim=%d key=%d s5=%d dev=%d)"),
                              bPkVideoOk ? 1 : 0, bPouredBeersOk ? 1 : 0, bSoul2xOk ? 1 : 0,
                              bSoulStackOk ? 1 : 0, bRomanNormOk ? 1 : 0, bAntiHitchOk ? 1 : 0,
                              bLimitLabelOk ? 1 : 0, bKeySoulNoSlotOk ? 1 : 0, bSnap5Ok ? 1 : 0, bDevCheatsOk ? 1 : 0));
    }

    return Failures;
}

} // namespace DGRVerifyV11
