#include "DGRVerifyV1Fixes.h"
#include "DGRVerifyV1Snap2.h"
#include "DGRVerifyV11.h"
#include "DGRVerifyV11Chair.h"
#include "DGRTestHarness.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "PlayerCharacter.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV1Fixes, Log, All);

namespace DGRVerifyV1Fixes {
namespace {

void SetObj(UObject* Obj, FName Name, UObject* Val) {
    if (!Obj) return;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name))) {
        P->SetObjectPropertyValue_InContainer(Obj, Val);
    }
}

UObject* GetObj(UObject* Obj, FName Name) {
    if (!Obj) return nullptr;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetObjectPropertyValue_InContainer(Obj);
    }
    return nullptr;
}

void SetBool(UObject* Obj, FName Name, bool Val) {
    if (!Obj) return;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        P->SetPropertyValue_InContainer(Obj, Val);
    }
}

bool GetBool(UObject* Obj, FName Name, bool Def = false) {
    if (!Obj) return Def;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

template <typename T>
void SetProp(UObject* Obj, FName Name, const T& Val) {
    if (!Obj) return;
    if (FProperty* P = Obj->GetClass()->FindPropertyByName(Name)) {
        if (P->GetSize() == sizeof(T)) {
            *P->ContainerPtrToValuePtr<T>(Obj) = Val;
        }
    }
}

template <typename T>
T GetProp(UObject* Obj, FName Name, T Def = T()) {
    if (!Obj) return Def;
    if (FProperty* P = Obj->GetClass()->FindPropertyByName(Name)) {
        if (P->GetSize() == sizeof(T)) {
            return *P->ContainerPtrToValuePtr<T>(Obj);
        }
    }
    return Def;
}

void CallSetBool(DGRK2::FDGRFunctionCall& C, const TCHAR* ParamName, bool Val) {
    if (!C.Func) return;
    if (FBoolProperty* P = CastField<FBoolProperty>(C.Func->FindPropertyByName(FName(ParamName)))) {
        P->SetPropertyValue_InContainer(C.Buffer.GetData(), Val);
    }
}

bool CallGetBool(const DGRK2::FDGRFunctionCall& C, const TCHAR* ParamName, bool Def = false) {
    if (!C.Func) return Def;
    if (FBoolProperty* P = CastField<FBoolProperty>(C.Func->FindPropertyByName(FName(ParamName)))) {
        return P->GetPropertyValue_InContainer(C.Buffer.GetData());
    }
    return Def;
}

template <typename K, typename V>
void MapInsert(UObject* Obj, FName MapName, const K& Key, const V& Val) {
    if (!Obj) return;
    if (FMapProperty* MP = CastField<FMapProperty>(Obj->GetClass()->FindPropertyByName(MapName))) {
        FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(Obj));
        H.AddPair(&Key, &Val);
    }
}

template <typename K, typename V>
V MapRead(UObject* Obj, FName MapName, const K& Key, V Def = V()) {
    if (!Obj) return Def;
    if (FMapProperty* MP = CastField<FMapProperty>(Obj->GetClass()->FindPropertyByName(MapName))) {
        FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(Obj));
        if (uint8* Ptr = H.FindValueFromHash(&Key)) {
            return *reinterpret_cast<V*>(Ptr);
        }
    }
    return Def;
}

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV1Fixes, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyV1Fixes, Error, TEXT("[FAIL] %s"), *Msg);
            ++Failures;
        }
    };

    if (!World) {
        Check(false, TEXT("V1Fixes: World is null"));
        return Failures;
    }

    UClass* GMCls     = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    UClass* CoreCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
    UClass* DeckCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
    UClass* CounterCls= LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
    UClass* FemmeCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
    UClass* JBCls     = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"));
    UClass* SeatCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
    UClass* BridgeCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
    UClass* SoulMgrCls= LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
    UClass* LocCls    = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
    UClass* CatCls    = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog.BPFL_DGR_SoulCatalog_C"));
    UClass* PHudCls   = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
    UClass* BarMenuCls= LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"));
    UClass* EscStatCls= LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_EscapeStatsPanel.W_DGR_EscapeStatsPanel_C"));
    UClass* HudSubCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/MainOnscreenHUD/Subtitles/HUD_Subtitles.HUD_Subtitles_C"));

    if (!GMCls || !CoreCls || !DeckCls || !CounterCls || !FemmeCls || !JBCls || !SeatCls ||
        !BridgeCls || !SoulMgrCls || !LocCls || !CatCls || !PHudCls || !BarMenuCls || !EscStatCls) {
        Check(false, TEXT("V1Fixes: Required Blueprint classes loaded"));
        return Failures;
    }

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // Transient concrete APlayerCharacter subclass for headless seating/bust tests
    UBlueprint* CharBP = FKismetEditorUtilities::CreateBlueprint(
        APlayerCharacter::StaticClass(), GetTransientPackage(), TEXT("BP_DGR_VerifyV1Char"),
        BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (CharBP) FKismetEditorUtilities::CompileBlueprint(CharBP);
    UClass* DummyCharCls = CharBP ? CharBP->GeneratedClass.Get() : nullptr;

    // ------------------------------------------------------------------------
    // Fix #1: Tray clears shots & badges after drinking (RunPostCheerPhases -> ClearTray)
    // ------------------------------------------------------------------------
    {
        AActor* GM   = World->SpawnActor<AActor>(GMCls,      FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* BC   = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Core = World->SpawnActor<AActor>(CoreCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Deck = World->SpawnActor<AActor>(DeckCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);

        SetObj(GM,   TEXT("BarCounter"),       BC);
        SetObj(GM,   TEXT("BattleCore"),       Core);
        SetObj(GM,   TEXT("DeckAndRules"),     Deck);
        SetObj(Core, TEXT("OwnerGameManager"), GM);
        SetObj(Core, TEXT("DeckAndRules"),     Deck);
        SetBool(BC,  TEXT("bIsSideB"),         true);
        SetProp<int32>(BC, TEXT("RepHoveredGlassIdx"), 1);
        SetProp<int32>(BC, TEXT("RepSelectedGlass0"),  0);
        for (int32 i = 0; i < 3; ++i) {
            SetBool(BC, *FString::Printf(TEXT("GlassTaken%d"),    i), false);
            SetBool(BC, *FString::Printf(TEXT("bWantBadgeVis%d"), i), true);
        }
        SetProp<TArray<int32>>(Core, TEXT("BoardDrinkIDs"),      { 10, 20, 30 });
        SetProp<TArray<int32>>(Core, TEXT("BoardDrinkAlcohols"), { 2, 4, 6 });
        SetProp<TArray<bool>>(Core,  TEXT("BoardGlassOpened"),   { true, true, true });
        SetProp<TArray<bool>>(Core,  TEXT("BoardGlassBroken"),   { false, false, false });
        SetProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 0);
        SetProp<int32>(Core, TEXT("PlayerAlcoholMax"),     15);
        SetProp<int32>(Core, TEXT("FamCurrentAlcohol"),    0);
        SetProp<int32>(Core, TEXT("FamAlcoholMax"),        6);
        SetProp<int32>(Core, TEXT("FamRuleGauge"),         3); // enters Phase 10 so tray stays cleared

        DGRK2::FDGRFunctionCall PostCheer(Core, TEXT("RunPostCheerPhases"));
        PostCheer.Exec();

        const bool bAllTaken = GetBool(BC, TEXT("GlassTaken0")) && GetBool(BC, TEXT("GlassTaken1")) && GetBool(BC, TEXT("GlassTaken2"));
        const bool bNoBadges = !GetBool(BC, TEXT("bWantBadgeVis0")) && !GetBool(BC, TEXT("bWantBadgeVis1")) && !GetBool(BC, TEXT("bWantBadgeVis2"));
        const bool bHoverClr = GetProp<int32>(BC, TEXT("RepHoveredGlassIdx"), 99) == -1 && GetProp<int32>(BC, TEXT("RepSelectedGlass0"), 99) == -1;
        const TArray<bool> OpenedAfter = GetProp<TArray<bool>>(Core, TEXT("BoardGlassOpened"));
        const bool bOpenedReset = OpenedAfter.Num() == 3 && !OpenedAfter[0] && !OpenedAfter[1] && !OpenedAfter[2];

        // RefreshDiegeticScreens in Phase 10 must keep badges hidden even if BoardGlassOpened were true
        DGRK2::FDGRFunctionCall RefScr(BC, TEXT("RefreshDiegeticScreens"));
        RefScr.Set<int32>(TEXT("BattlePhase"), 10);
        RefScr.Set<TArray<int32>>(TEXT("BoardDrinkIDs"),    { 10, 20, 30 });
        RefScr.Set<TArray<bool>>(TEXT("BoardGlassOpened"),  { true, true, true });
        RefScr.Set<TArray<bool>>(TEXT("BoardGlassBroken"),  { false, false, false });
        RefScr.Exec();
        const bool bStaysHidden = !GetBool(BC, TEXT("bWantBadgeVis0")) && !GetBool(BC, TEXT("bWantBadgeVis1")) && !GetBool(BC, TEXT("bWantBadgeVis2"));

        Check(bAllTaken && bNoBadges && bHoverClr && bOpenedReset && bStaysHidden,
              FString::Printf(TEXT("V1Fix #1: PostCheer clears tray & badges (taken=%d noBadge=%d hoverClr=%d openReset=%d staysHid=%d)"),
                              bAllTaken ? 1 : 0, bNoBadges ? 1 : 0, bHoverClr ? 1 : 0, bOpenedReset ? 1 : 0, bStaysHidden ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #2: Liver XP committed on run defeat (not discarded)
    // ------------------------------------------------------------------------
    {
        AActor* GM = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetBool(GM, TEXT("bRoundActive"), true);
        DGRK2::FDGRFunctionCall AddXP(GM, TEXT("AddPlayerLiverXP"));
        AddXP.Set<FString>(TEXT("PlayerKey"), FString(TEXT("Fix2Player")));
        AddXP.Set<int32>(TEXT("DeltaXP"), 12);
        CallSetBool(AddXP, TEXT("bInHardMode"), false);
        AddXP.Exec();

        DGRK2::FDGRFunctionCall Defeat(GM, TEXT("TriggerRunDefeat"));
        CallSetBool(Defeat, TEXT("bUseMedBay"), false);
        Defeat.Exec();

        DGRK2::FDGRFunctionCall GetXP(GM, TEXT("GetPlayerLiverXP"));
        GetXP.Set<FString>(TEXT("PlayerKey"), FString(TEXT("Fix2Player")));
        GetXP.Exec();
        const int32 FinalXP = GetXP.Get<int32>(TEXT("TotalXP"), -1);
        Check(FinalXP == 12,
              FString::Printf(TEXT("V1Fix #2: Liver XP committed on TriggerRunDefeat (got %d, expected 12)"), FinalXP));
    }

    // ------------------------------------------------------------------------
    // Fix #3: Draw/BustPlayer holds Femme defeat sprite indefinitely + stops BGM until released
    // ------------------------------------------------------------------------
    {
        AActor* GM    = World->SpawnActor<AActor>(GMCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Femme = World->SpawnActor<AActor>(FemmeCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* JB    = World->SpawnActor<AActor>(JBCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Core  = World->SpawnActor<AActor>(CoreCls,  FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetObj(GM, TEXT("FemmeBillboard"),    Femme);
        SetObj(GM, TEXT("JukeboxController"), JB);
        SetObj(GM, TEXT("BattleCore"),        Core);

        DGRK2::FDGRFunctionCall StartBGM(JB, TEXT("StartRoundBGM"));
        StartBGM.Set<int32>(TEXT("Level"), 1);
        StartBGM.Set<int32>(TEXT("AlcoholPhase"), 0);
        StartBGM.Exec();

        DGRK2::FDGRFunctionCall AvDraw(GM, TEXT("NotifyBattlePhaseAV"));
        AvDraw.Set<FName>(TEXT("EventCode"), FName(TEXT("RoundDraw")));
        AvDraw.Set<int32>(TEXT("ParamA"), 0);
        AvDraw.Set<int32>(TEXT("ParamB"), 0);
        AvDraw.Exec();

        const bool bBgmStoppedDraw = !GetBool(JB, TEXT("bDGRMusicActive")) && GetProp<int32>(JB, TEXT("MusicStateCode"), -1) == 0;
        const bool bIndefProp      = FemmeCls->FindPropertyByName(TEXT("bDefeatHoldIndefinite")) != nullptr;
        const bool bIndefActive    = bIndefProp && GetBool(Femme, TEXT("bDefeatHoldIndefinite"));
        SetProp<float>(Femme, TEXT("PukeHoldRemaining"), 0.0f);
        DGRK2::FDGRFunctionCall TickDef(Femme, TEXT("TickDefeatSequence"));
        TickDef.Set<float>(TEXT("DeltaSeconds"), 10.0f);
        CallSetBool(TickDef, TEXT("bCycleEnd"), true);
        TickDef.Exec();
        const bool bStillHolding = GetBool(Femme, TEXT("bDefeatSequenceActive"));

        bool bReleasedOk = false;
        if (FemmeCls->FindFunctionByName(TEXT("Multicast_ReleaseDefeatHold")) != nullptr) {
            DGRK2::FDGRFunctionCall Rel(Femme, TEXT("Multicast_ReleaseDefeatHold"));
            Rel.Set<float>(TEXT("HoldSeconds"), 4.5f);
            Rel.Exec();
            const bool bFlagCleared = !GetBool(Femme, TEXT("bDefeatHoldIndefinite"));
            DGRK2::FDGRFunctionCall TickEnd(Femme, TEXT("TickDefeatSequence"));
            TickEnd.Set<float>(TEXT("DeltaSeconds"), 5.0f);
            CallSetBool(TickEnd, TEXT("bCycleEnd"), true);
            TickEnd.Exec();
            bReleasedOk = bFlagCleared && !GetBool(Femme, TEXT("bDefeatSequenceActive"));
        }

        // Also verify RoundBustPlayer stops BGM, sets indefinite hold, and Server_HandleStopGame clears hold & combat mode
        StartBGM.Exec();
        DGRK2::FDGRFunctionCall AvBust(GM, TEXT("NotifyBattlePhaseAV"));
        AvBust.Set<FName>(TEXT("EventCode"), FName(TEXT("RoundBustPlayer")));
        AvBust.Set<int32>(TEXT("ParamA"), 0);
        AvBust.Set<int32>(TEXT("ParamB"), 0);
        AvBust.Exec();
        const bool bBustStopAndHold = !GetBool(JB, TEXT("bDGRMusicActive")) && bIndefProp && GetBool(Femme, TEXT("bDefeatHoldIndefinite"));

        AActor* Seat3 = World->SpawnActor<AActor>(SeatCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        APlayerCharacter* Ch3 = DummyCharCls ? World->SpawnActor<APlayerCharacter>(DummyCharCls, FVector::ZeroVector, FRotator::ZeroRotator, SP) : nullptr;
        APlayerState* PS3 = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        if (Ch3) Ch3->SetPlayerState(PS3);
        SetObj(GM,    TEXT("SeatController"),  Seat3);
        SetObj(Seat3, TEXT("SeatedCharacter"), Ch3);
        SetBool(GM,   TEXT("bInDGRGame"),      true);
        DGRK2::FDGRFunctionCall StopG(GM, TEXT("Server_HandleStopGame"));
        StopG.Set<UObject*>(TEXT("RequesterPS"), PS3);
        StopG.Exec();
        const bool bStopClearsHold = !GetBool(Femme, TEXT("bDefeatHoldIndefinite")) && !GetBool(Femme, TEXT("bDefeatSequenceActive")) && !GetBool(Femme, TEXT("bCombatMode"));
        if (Ch3) Ch3->Destroy();

        Check(bBgmStoppedDraw && bIndefActive && bStillHolding && bReleasedOk && bBustStopAndHold && bStopClearsHold,
              FString::Printf(TEXT("V1Fix #3: Draw/Bust hold, BGM stop & StopGame release (bgmDraw=%d indef=%d stillHold=%d relOk=%d bustOk=%d stopClr=%d)"),
                              bBgmStoppedDraw ? 1 : 0, bIndefActive ? 1 : 0, bStillHolding ? 1 : 0, bReleasedOk ? 1 : 0, bBustStopAndHold ? 1 : 0, bStopClearsHold ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #4: Trick Tax 0019 hover cost badge on W_DGR_PlayerHUD
    // ------------------------------------------------------------------------
    {
        const bool bHasWidgetProps = PHudCls->FindPropertyByName(TEXT("BoxCardHoverCost")) != nullptr &&
                                     PHudCls->FindPropertyByName(TEXT("TxtCardHoverCost")) != nullptr &&
                                     PHudCls->FindFunctionByName(TEXT("UpdateCardHoverCostBadge")) != nullptr;
        bool bBadgeLogicOk = false;
        if (bHasWidgetProps) {
            if (UUserWidget* Hud = NewObject<UUserWidget>(World, PHudCls)) {
                if (Hud->Initialize()) {
                    AActor* Br = World->SpawnActor<AActor>(BridgeCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
                    SetProp<int32>(Br, TEXT("RepTrickUseCoinCost"), 10);
                    SetProp<int32>(Br, TEXT("HellCoins"), 50);
                    SetObj(Hud, TEXT("OwningBridge"), Br);
                    SetProp<int32>(Hud, TEXT("CachedBattlePhase"), 3);
                    SetBool(Hud, TEXT("bDiscardMode"), false);
                    SetProp<int32>(Hud, TEXT("LocalHoveredCardIdx"), 0);
                    SetProp<int32>(Hud, TEXT("LocalHandLen"), 2);

                    DGRK2::FDGRFunctionCall UpdCost(Hud, TEXT("UpdateCardHoverCostBadge"));
                    UpdCost.Exec();
                    UTextBlock* CostTB = Cast<UTextBlock>(GetObj(Hud, TEXT("TxtCardHoverCost")));
                    UWidget* BoxW      = Cast<UWidget>(GetObj(Hud, TEXT("BoxCardHoverCost")));
                    const bool bText10 = CostTB && CostTB->GetText().ToString().Contains(TEXT("10"));
                    // Headless has no PC projection, so BoxCardHoverCost must stay Collapsed rather than floating at (0,0)
                    const bool bCollapsedNoProj = BoxW && BoxW->GetVisibility() == ESlateVisibility::Collapsed;

                    // Confirm Stop modal open must also suppress badge
                    SetBool(Hud, TEXT("bConfirmStopOpen"), true);
                    UpdCost.Exec();
                    const bool bCollapsedModal = BoxW && BoxW->GetVisibility() == ESlateVisibility::Collapsed;

                    SetBool(Hud, TEXT("bConfirmStopOpen"), false);
                    SetProp<int32>(Br, TEXT("RepTrickUseCoinCost"), 0);
                    UpdCost.Exec();
                    const bool bHidWhen0 = BoxW && BoxW->GetVisibility() == ESlateVisibility::Collapsed;
                    bBadgeLogicOk = bText10 && bCollapsedNoProj && bCollapsedModal && bHidWhen0;
                }
            }
        }
        Check(bHasWidgetProps && bBadgeLogicOk,
              FString::Printf(TEXT("V1Fix #4: Trick Tax hover cost badge exists & updates (props=%d logic=%d)"),
                              bHasWidgetProps ? 1 : 0, bBadgeLogicOk ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #5: Vanilla HUD_Subtitles embedded in W_DGR_PlayerHUD for dwarf shouts in round
    // ------------------------------------------------------------------------
    {
        const bool bHasVanillaSub = PHudCls->FindPropertyByName(TEXT("RoundVanillaHUDSubtitles")) != nullptr &&
                                    PHudCls->FindPropertyByName(TEXT("FemmeNativeSubtitle")) != nullptr;
        bool bSubTreeOk = false;
        if (bHasVanillaSub && HudSubCls) {
            if (UUserWidget* Hud = NewObject<UUserWidget>(World, PHudCls)) {
                if (Hud->Initialize()) {
                    UWidget* VanillaSub = Cast<UWidget>(GetObj(Hud, TEXT("RoundVanillaHUDSubtitles")));
                    UWidget* FemmeSub   = Cast<UWidget>(GetObj(Hud, TEXT("FemmeNativeSubtitle")));
                    UCanvasPanelSlot* FemSlot = FemmeSub ? Cast<UCanvasPanelSlot>(FemmeSub->Slot) : nullptr;
                    bSubTreeOk = VanillaSub && VanillaSub->IsA(HudSubCls) &&
                                 VanillaSub->GetVisibility() != ESlateVisibility::Collapsed &&
                                 FemSlot && FMath::IsNearlyZero(FemSlot->GetAnchors().Minimum.Y);
                }
            }
        }
        Check(bHasVanillaSub && bSubTreeOk,
              FString::Printf(TEXT("V1Fix #5: W_DGR_PlayerHUD embeds vanilla RoundVanillaHUDSubtitles + top FemmeNativeSubtitle (prop=%d tree=%d)"),
                              bHasVanillaSub ? 1 : 0, bSubTreeOk ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #6: "Трюки: 0" rudiment removed from W_DGR_BarMenuPanel
    // ------------------------------------------------------------------------
    {
        bool bNoTricksText = false;
        FString Line1Str;
        if (UUserWidget* Panel = NewObject<UUserWidget>(World, BarMenuCls)) {
            if (Panel->Initialize()) {
                DGRK2::FDGRFunctionCall Ref(Panel, TEXT("RefreshFromGameState"));
                Ref.Set<int32>(TEXT("Level"), 1);
                Ref.Set<int32>(TEXT("Round"), 1);
                Ref.Set<int32>(TEXT("LastWonLevel"), 1);
                Ref.Exec();
                if (UTextBlock* TB = Cast<UTextBlock>(GetObj(Panel, TEXT("TxtMetaStatsLine1")))) {
                    Line1Str = TB->GetText().ToString();
                    bNoTricksText = !Line1Str.Contains(TEXT("Трюки")) && !Line1Str.Contains(TEXT("Tricks")) && Line1Str.Len() > 0;
                }
            }
        }
        Check(bNoTricksText, FString::Printf(TEXT("V1Fix #6: BarMenuPanel Line1 omits Tricks rudiment ('%s')"), *Line1Str));
    }

    // ------------------------------------------------------------------------
    // Fix #7: Cool Off 0003 preserves RunAlcPenalty without doubling + EscapeStats subtracts penalty
    // ------------------------------------------------------------------------
    {
        AActor* GM   = World->SpawnActor<AActor>(GMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetObj(Core, TEXT("OwnerGameManager"), GM);
        SetProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("Fix7P"));
        SetProp<int32>(Core, TEXT("BattlePhase"), 3);
        SetProp<int32>(Core, TEXT("PlayerAlcoholMax"), 15);
        SetProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 10);
        SetProp<int32>(Core, TEXT("PlayerHandLimit"), 2);
        SetProp<TArray<bool>>(Core, TEXT("BoardGlassOpened"), { false, false, false });

        auto PutCoolOffAndUse = [&]() {
            DGRK2::FDGRFunctionCall SetH(GM, TEXT("SetPlayerHandArrays"));
            SetH.Set<FString>(TEXT("PlayerKey"), FString(TEXT("Fix7P")));
            SetH.Set<TArray<int32>>(TEXT("Cards"),  { 3 });
            SetH.Set<TArray<bool>>(TEXT("Sealed"),  { false });
            SetH.Set<TArray<int32>>(TEXT("Remain"), { 0 });
            SetH.Exec();
            DGRK2::FDGRFunctionCall Use(Core, TEXT("UseTrickCard"));
            Use.Set<int32>(TEXT("HandIndex"), 0);
            Use.Set<int32>(TEXT("TargetGlassIdx"), 0);
            Use.Exec();
        };
        PutCoolOffAndUse();
        const int32 RunP1 = MapRead<FString, int32>(GM, TEXT("PlayerRunAlcPenaltyByKey"),   TEXT("Fix7P"), -1);
        const int32 RndP1 = MapRead<FString, int32>(GM, TEXT("PlayerRoundAlcPenaltyByKey"), TEXT("Fix7P"), -1);
        SetProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 10);
        PutCoolOffAndUse();
        const int32 RunP2 = MapRead<FString, int32>(GM, TEXT("PlayerRunAlcPenaltyByKey"),   TEXT("Fix7P"), -1);
        const int32 RndP2 = MapRead<FString, int32>(GM, TEXT("PlayerRoundAlcPenaltyByKey"), TEXT("Fix7P"), -1);

        bool bEscShows12 = false;
        FString EscBody;
        if (UUserWidget* Esc = NewObject<UUserWidget>(World, EscStatCls)) {
            if (Esc->Initialize()) {
                DGRK2::FDGRFunctionCall Ref(Esc, TEXT("RefreshStatsData"));
                Ref.Set<int32>(TEXT("CurrentLevel"), 1);
                Ref.Set<int32>(TEXT("CurrentRound"), 1);
                Ref.Set<int32>(TEXT("AlcoholMax"), 15);
                Ref.Set<int32>(TEXT("AlcPenalty"), 3);
                Ref.Exec();
                if (UTextBlock* TB = Cast<UTextBlock>(GetObj(Esc, TEXT("TxtStatsBody")))) {
                    EscBody = TB->GetText().ToString();
                    bEscShows12 = EscBody.Contains(TEXT("12"));
                }
            }
        }
        Check(RunP1 == 3 && RndP1 == 0 && RunP2 == 6 && RndP2 == 0 && bEscShows12,
              FString::Printf(TEXT("V1Fix #7: CoolOff no doubling & EscapeStats penalty (1st=%d/%d 2nd=%d/%d esc12=%d)"),
                              RunP1, RndP1, RunP2, RndP2, bEscShows12 ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #8: Iron Will wipe timer ticks ONLY when counter unoccupied & cancels on seat
    // ------------------------------------------------------------------------
    {
        AActor* GM   = World->SpawnActor<AActor>(GMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Seat = World->SpawnActor<AActor>(SeatCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        APlayerCharacter* Ch = DummyCharCls ? World->SpawnActor<APlayerCharacter>(DummyCharCls, FVector::ZeroVector, FRotator::ZeroRotator, SP) : nullptr;
        SetObj(GM,   TEXT("SeatController"),  Seat);
        SetObj(Seat, TEXT("SeatedCharacter"), Ch);
        SetBool(GM,  TEXT("bInDGRGame"),      true);
        SetProp<TArray<FString>>(GM, TEXT("DownedInGamePlayers"), { TEXT("Fix8Down") });
        MapInsert<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"), TEXT("Fix8Down"), 1);

        DGRK2::FDGRFunctionCall TeamPO(GM, TEXT("HandleDGRTeamPassedOut"));
        TeamPO.Exec();
        const bool bBlockedWhenSeated = !GetBool(GM, TEXT("bWipeCountdownActive"));

        SetBool(GM, TEXT("bWipeCountdownActive"), true);
        SetProp<float>(GM, TEXT("WipeCountdownRemaining"), 10.0f);
        DGRK2::FDGRFunctionCall OnSeat(GM, TEXT("OnPlayerSeatedAtCounter"));
        OnSeat.Set<UObject*>(TEXT("SeatedChar"), Ch);
        OnSeat.Exec();
        const bool bCanceledOnSeat = !GetBool(GM, TEXT("bWipeCountdownActive"));

        Check(bBlockedWhenSeated && bCanceledOnSeat,
              FString::Printf(TEXT("V1Fix #8: Wipe timer blocked when seated & canceled on seat (blocked=%d canceled=%d)"),
                              bBlockedWhenSeated ? 1 : 0, bCanceledOnSeat ? 1 : 0));
        if (Ch) Ch->Destroy();
    }

    // ------------------------------------------------------------------------
    // Fix #9: Iron Will LP not rolled back on StopGame + HardMode new run sets LP=0
    // ------------------------------------------------------------------------
    {
        const bool bNoRoundStartLP = GMCls->FindPropertyByName(TEXT("RoundStartLPByKey")) == nullptr;
        AActor* GM = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* BC = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetObj(GM, TEXT("BarCounter"), BC);

        // 9a: RollbackAllParticipantsToRoundStart must NOT restore spent LP
        MapInsert<FString, int32>(GM, TEXT("PlayerHellCoinsByKey"), TEXT("Fix9P"), 100);
        MapInsert<FString, int32>(GM, TEXT("PlayerLiverXPByKey"),   TEXT("Fix9P"), 500);
        MapInsert<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"), TEXT("Fix9P"), 2);
        DGRK2::FDGRFunctionCall Snap(GM, TEXT("SnapshotAllPlayersPreRoundProgress"));
        Snap.Exec();
        MapInsert<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"), TEXT("Fix9P"), 1);
        DGRK2::FDGRFunctionCall Roll(GM, TEXT("RollbackAllParticipantsToRoundStart"));
        Roll.Exec();
        const int32 LpAfterRollback = MapRead<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"), TEXT("Fix9P"), -1);

        // 9b: Starting a new HardMode run recomputes LP, Level, and AlcoholMax via XPToThisLevelHard (XP=65 -> Lv2, AlcMax=16, LP=0)
        SetBool(GM, TEXT("bRunInProgress"), false);
        SetBool(GM, TEXT("bRoundActive"),   false);
        MapInsert<APlayerState*, FString>(GM, TEXT("PlayerKeysByState"), PS, TEXT("Fix9P"));
        MapInsert<FString, bool>(GM, TEXT("PlayerHasPaidEntryByKey"), TEXT("Fix9P"), true);
        MapInsert<FString, int32>(GM, TEXT("PlayerLiverXPByKey"),    TEXT("Fix9P"), 65);
        MapInsert<FString, int32>(GM, TEXT("PlayerLiverLevelByKey"), TEXT("Fix9P"), 3);
        MapInsert<FString, int32>(GM, TEXT("PlayerAlcoholMaxByKey"), TEXT("Fix9P"), 17);
        MapInsert<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"),  TEXT("Fix9P"), 1);
        DGRK2::FDGRFunctionCall StartHard(GM, TEXT("Server_HandleStartOrContinueRequest"));
        StartHard.Set<UObject*>(TEXT("RequesterPS"), PS);
        CallSetBool(StartHard, TEXT("bRequestedHardMode"), true);
        StartHard.Exec();
        const int32 LpAfterHardStart  = MapRead<FString, int32>(GM, TEXT("PlayerCurrentLPByKey"),  TEXT("Fix9P"), -1);
        const int32 LvAfterHardStart  = MapRead<FString, int32>(GM, TEXT("PlayerLiverLevelByKey"), TEXT("Fix9P"), -1);
        const int32 AlcAfterHardStart = MapRead<FString, int32>(GM, TEXT("PlayerAlcoholMaxByKey"), TEXT("Fix9P"), -1);

        Check(bNoRoundStartLP && LpAfterRollback == 1 && LpAfterHardStart == 0 && LvAfterHardStart == 2 && AlcAfterHardStart == 16,
              FString::Printf(TEXT("V1Fix #9: LP not rolled back & HardMode syncs Lv/Alc/LP (noProp=%d afterRoll=%d hardLP=%d hardLv=%d hardAlc=%d)"),
                              bNoRoundStartLP ? 1 : 0, LpAfterRollback, LpAfterHardStart, LvAfterHardStart, AlcAfterHardStart));
    }

    // ------------------------------------------------------------------------
    // Fix #10: Reset-Shot pistol sound sync (StartTime = 1.28s for Card 10, 0.0s for Card 1)
    // ------------------------------------------------------------------------
    {
        UFunction* PlayAudioFn = GMCls->FindFunctionByName(TEXT("Multicast_PlayCombatAudio"));
        const bool bHasStartTime = PlayAudioFn && PlayAudioFn->FindPropertyByName(TEXT("StartTime")) != nullptr &&
                                   GMCls->FindPropertyByName(TEXT("LastPlayedCombatSoundStartTime")) != nullptr;
        float ResetShotT = -1.0f;
        float CheckCardT = -1.0f;
        if (bHasStartTime) {
            AActor* GM = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            DGRK2::FDGRFunctionCall Av10(GM, TEXT("NotifyBattlePhaseAV"));
            Av10.Set<FName>(TEXT("EventCode"), FName(TEXT("UseTrickCard")));
            Av10.Set<int32>(TEXT("ParamA"), 10);
            Av10.Set<int32>(TEXT("ParamB"), 0);
            Av10.Exec();
            ResetShotT = GetProp<float>(GM, TEXT("LastPlayedCombatSoundStartTime"), -1.0f);

            DGRK2::FDGRFunctionCall Av1(GM, TEXT("NotifyBattlePhaseAV"));
            Av1.Set<FName>(TEXT("EventCode"), FName(TEXT("UseTrickCard")));
            Av1.Set<int32>(TEXT("ParamA"), 1);
            Av1.Set<int32>(TEXT("ParamB"), 0);
            Av1.Exec();
            CheckCardT = GetProp<float>(GM, TEXT("LastPlayedCombatSoundStartTime"), -1.0f);
        }
        Check(bHasStartTime && FMath::IsNearlyEqual(ResetShotT, 1.28f, 0.02f) && FMath::IsNearlyZero(CheckCardT, 0.01f),
              FString::Printf(TEXT("V1Fix #10: Reset-Shot audio StartTime=1.28s (hasParam=%d reset=%.2f check=%.2f)"),
                              bHasStartTime ? 1 : 0, ResetShotT, CheckCardT));
    }

    // ------------------------------------------------------------------------
    // Fix #11: Femme creepy win animation plays BEFORE dwarf falls (delayed CompletePendingBustPlayer)
    // ------------------------------------------------------------------------
    {
        const bool bHasDelayFn = CoreCls->FindFunctionByName(TEXT("CompletePendingBustPlayer")) != nullptr;
        bool bDelayedOrderOk = false;
        if (bHasDelayFn && DummyCharCls) {
            AActor* GM   = World->SpawnActor<AActor>(GMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            APlayerCharacter* Ch = World->SpawnActor<APlayerCharacter>(DummyCharCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            SetObj(Core, TEXT("OwnerGameManager"), GM);
            SetObj(Core, TEXT("ActiveDrinkerChar"), Ch);
            SetProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("Fix11P"));
            SetProp<float>(Core, TEXT("CheerHoldSeconds"), 4.85f);

            DGRK2::FDGRFunctionCall Bust(Core, TEXT("ResolvePlayerBustOutcome"));
            Bust.Exec();
            const FName EvAfter = GetProp<FName>(GM, TEXT("LastAVEventName"), NAME_None);
            const TArray<FString> DownBefore = GetProp<TArray<FString>>(GM, TEXT("DownedInGamePlayers"));
            const bool bNotFallenYet = (EvAfter == FName(TEXT("RoundBustPlayer"))) && !DownBefore.Contains(TEXT("Fix11P"));

            DGRK2::FDGRFunctionCall Complete(Core, TEXT("CompletePendingBustPlayer"));
            Complete.Exec();
            const TArray<FString> DownAfter = GetProp<TArray<FString>>(GM, TEXT("DownedInGamePlayers"));
            bDelayedOrderOk = bNotFallenYet && DownAfter.Contains(TEXT("Fix11P"));
            if (Ch) Ch->Destroy();
        }
        Check(bHasDelayFn && bDelayedOrderOk,
              FString::Printf(TEXT("V1Fix #11: RoundBustPlayer fires BEFORE dwarf falls (hasFn=%d orderOk=%d)"),
                              bHasDelayFn ? 1 : 0, bDelayedOrderOk ? 1 : 0));
    }

    // ------------------------------------------------------------------------
    // Fix #12: Femme dance sync with background music (Lvl2 Vice BPM=96, no 0.25s expiry, 48-frame /180)
    // ------------------------------------------------------------------------
    {
        AActor* JB    = World->SpawnActor<AActor>(JBCls,    FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Femme = World->SpawnActor<AActor>(FemmeCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetObj(JB, TEXT("DanceFemme"), Femme);

        DGRK2::FDGRFunctionCall StartL2(JB, TEXT("StartRoundBGM"));
        StartL2.Set<int32>(TEXT("Level"), 2);
        StartL2.Set<int32>(TEXT("AlcoholPhase"), 0);
        StartL2.Exec();
        DGRK2::FDGRFunctionCall SyncM(JB, TEXT("SyncMusicPlayback"));
        SyncM.Exec();
        const float BpmL2 = GetProp<float>(Femme, TEXT("MusicClockBpm"), 0.0f);

        DGRK2::FDGRFunctionCall StopM(JB, TEXT("StopRoundBGM"));
        StopM.Exec();
        SyncM.Exec();
        const float BpmStopped = GetProp<float>(Femme, TEXT("MusicClockBpm"), -1.0f);

        // Beat sync after 1.5s elapsed (1.5 * (96/180) * 24 = 19.2 -> frame ~19)
        SetBool(Femme, TEXT("bCombatMode"), true);
        SetBool(Femme, TEXT("bCurrentLooping"), true);
        SetBool(Femme, TEXT("bDefeatSequenceActive"), false);
        SetProp<FName>(Femme, TEXT("CurrentClipRowName"), FName(TEXT("DA_FamAnim_Idle_A_00")));
        SetProp<FName>(Femme, TEXT("CurrentIdleRowName"), FName(TEXT("DA_FamAnim_Idle_A_00")));
        SetProp<int32>(Femme, TEXT("TotalFrames"), 48);
        SetProp<float>(Femme, TEXT("CurrentFPS"), 24.0f);
        SetProp<float>(Femme, TEXT("AnimElapsed"), 0.0f);
        SetProp<float>(Femme, TEXT("MusicClockBpm"), 96.0f);
        SetProp<float>(Femme, TEXT("MusicClockSeconds"), 0.0f);
        SetProp<float>(Femme, TEXT("MusicClockOffset"), 0.0f);
        SetProp<float>(Femme, TEXT("MusicClockStamp"), World->GetAudioTimeSeconds() - 1.5f);

        DGRK2::FDGRFunctionCall TickUV(Femme, TEXT("TickSubUVAnimation"));
        TickUV.Set<float>(TEXT("DeltaSeconds"), 0.016f);
        TickUV.Exec();
        const int32 SyncedFrame = GetProp<int32>(Femme, TEXT("CurrentFrameIdx"), -1);

        Check(FMath::IsNearlyEqual(BpmL2, 96.0f, 0.5f) && FMath::IsNearlyZero(BpmStopped) &&
              SyncedFrame >= 17 && SyncedFrame <= 22,
              FString::Printf(TEXT("V1Fix #12: Dance sync (L2Bpm=%.1f stopBpm=%.1f syncedFrame=%d expected 17..22)"),
                              BpmL2, BpmStopped, SyncedFrame));
    }

    // ------------------------------------------------------------------------
    // Fix #13: Check R2 + Brain Fog 0009 = 33 alcohol (verified expected math)
    // ------------------------------------------------------------------------
    {
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        SetProp<int32>(Core, TEXT("ActiveFamTrickA"), 0);
        DGRK2::FDGRFunctionCall ReqNoFog(Core, TEXT("GetEffectiveCardRequirement"));
        ReqNoFog.Set<int32>(TEXT("SkillID"), 1);
        ReqNoFog.Set<int32>(TEXT("Rank"), 1); // R2 (0-based 1)
        ReqNoFog.Exec();
        const int32 R2Base = ReqNoFog.Get<int32>(TEXT("RequiredAlcohol"), -1);

        SetProp<int32>(Core, TEXT("ActiveFamTrickA"), 9); // Brain Fog +20
        DGRK2::FDGRFunctionCall ReqFog(Core, TEXT("GetEffectiveCardRequirement"));
        ReqFog.Set<int32>(TEXT("SkillID"), 1);
        ReqFog.Set<int32>(TEXT("Rank"), 1);
        ReqFog.Exec();
        const int32 R2Fog = ReqFog.Get<int32>(TEXT("RequiredAlcohol"), -1);

        Check(R2Base == 13 && R2Fog == 33,
              FString::Printf(TEXT("V1Fix #13: Check R2 req alcohol (base=%d expected 13, BrainFog=%d expected 33)"), R2Base, R2Fog));
    }

    // ------------------------------------------------------------------------
    // Fix #14: Absorbed souls synced to PlayerBridge (RegisteredPlayerKey set + ResetForNewRun clears CSVs)
    // ------------------------------------------------------------------------
    {
        AActor* GM = World->SpawnActor<AActor>(GMCls,      FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* SM = World->SpawnActor<AActor>(SoulMgrCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Br = World->SpawnActor<AActor>(BridgeCls,  FVector::ZeroVector, FRotator::ZeroRotator, SP);
        APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);

        SetObj(GM, TEXT("SoulAndRabbitManager"), SM);
        SetObj(SM, TEXT("OwnerGameManager"),     GM);
        SetObj(Br, TEXT("OwnerPlayerState"),     PS);
        MapInsert<APlayerState*, AActor*>(GM, TEXT("PlayerBridges"), PS, Br);

        DGRK2::FDGRFunctionCall Reg(GM, TEXT("RegisterPlayerClientId"));
        Reg.Set<UObject*>(TEXT("InPlayerState"), PS);
        Reg.Set<FString>(TEXT("InClientGuid"), FString(TEXT("Fix14Guid")));
        Reg.Exec();

        const FString RegKey = GetProp<FString>(Br, TEXT("RegisteredPlayerKey"));
        MapInsert<FString, FString>(SM, TEXT("ActiveSoulsByKey"), RegKey, TEXT("DA_Soul_Virtue_01"));
        DGRK2::FDGRFunctionCall SyncCsv(SM, TEXT("SyncPlayerBridgeSoulCSVs"));
        SyncCsv.Set<FString>(TEXT("PlayerKey"), RegKey);
        SyncCsv.Exec();
        const FString ActiveCsv = GetProp<FString>(Br, TEXT("RepActiveSoulRowsCsv"));

        DGRK2::FDGRFunctionCall ResetRun(SM, TEXT("ResetForNewRun"));
        ResetRun.Exec();
        const FString ClearedCsv = GetProp<FString>(Br, TEXT("RepActiveSoulRowsCsv"));

        Check(RegKey.EndsWith(TEXT("_Fix14Guid")) && ActiveCsv == TEXT("DA_Soul_Virtue_01") && ClearedCsv.IsEmpty(),
              FString::Printf(TEXT("V1Fix #14: Bridge RegisteredPlayerKey & Soul CSVs (key='%s' csv='%s' cleared='%s')"),
                              *RegKey, *ActiveCsv, *ClearedCsv));
    }

    // ------------------------------------------------------------------------
    // Canonical RU name "Фамм" (zero "Фемм" in UI, Loc tables, and SoulCatalog)
    // ------------------------------------------------------------------------
    {
        DGRK2::FDGRFunctionCall BarRu(LocCls->GetDefaultObject(), TEXT("GetBarMenuStrings"));
        BarRu.Set<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
        BarRu.Exec();
        const FString FemLbl = BarRu.Get<FString>(TEXT("FemmeLabel"));
        const FString FemSpk = BarRu.Get<FString>(TEXT("FemmeSpeakerName"));
        const FString Hint10 = BarRu.Get<FString>(TEXT("HintPhase10"));

        DGRK2::FDGRFunctionCall UiRow(LocCls->GetDefaultObject(), TEXT("GetLocalizedRowFromTable"));
        UiRow.Set<FName>(TEXT("TableCode"), FName(TEXT("UI")));
        UiRow.Set<FName>(TEXT("RowName"), FName(TEXT("SYS_05BTN_BOARD_000")));
        UiRow.Set<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
        UiRow.Exec();
        const FString UiTxt = UiRow.Get<FString>(TEXT("LocalizedText"));

        DGRK2::FDGRFunctionCall SoulUi(CatCls->GetDefaultObject(), TEXT("GetSoulUIStrings"));
        SoulUi.Set<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
        SoulUi.Exec();
        const FString EjectPref = SoulUi.Get<FString>(TEXT("SoulsEjectedPrefix"));

        const bool bAllFamm = FemLbl == TEXT("Фамм: ") && FemSpk == TEXT("Фамм") &&
                              Hint10.Contains(TEXT("Фамм")) && !Hint10.Contains(TEXT("Фемм")) &&
                              UiTxt.Contains(TEXT("Фамм")) && !UiTxt.Contains(TEXT("Фемм")) &&
                              EjectPref.Contains(TEXT("Фамм")) && !EjectPref.Contains(TEXT("Фемм"));
        Check(bAllFamm,
              FString::Printf(TEXT("V1Fix Canonical RU 'Фамм': lbl='%s' spk='%s' ui='%s' eject='%s'"),
                              *FemLbl, *FemSpk, *UiTxt, *EjectPref));
    }

    Failures += DGRVerifyV1Snap2::RunAll(World, OutMissingFuncCalls);
    Failures += DGRVerifyV11::RunAll(World, OutMissingFuncCalls);
    Failures += DGRVerifyV11Chair::RunAll(World, OutMissingFuncCalls);

    return Failures;
}

} // namespace DGRVerifyV1Fixes
