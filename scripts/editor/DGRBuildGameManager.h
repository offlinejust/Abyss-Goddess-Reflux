#pragma once
#include "DGRBuildRoundXP.h"

#include "DGRBlueprintBuilder.h"
#include "DGRK2PlayerProgressSSOT.h"
#include "DGRLegacyMathHelpers.h"
#include "DGRK2SoulGameHooks.h"
#include "DGRK2CombatAV.h"
#include "DGRK2DiegeticScreens.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRK2NativeSubtitles.h"
#include "DGRK2PassedOut.h"
#include "DGRBuildSession5Stubs.h"
#include "DGRBuildSession7Stubs.h"

#include "BarMenuWidget.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CharacterIntoxicationComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/DataTable.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "FSDGameState.h"
#include "FSDPlayerController.h"
#include "GameFunctionLibrary.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InstantUsable.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Self.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"
#include "Sound/SoundWave.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"

namespace DGRGameManager {

inline UEdGraphPin* WireOrChain(UEdGraph* Graph, const TArray<UEdGraphPin*>& BoolPins, int32 BaseX, int32 BaseY) {
    if (BoolPins.Num() == 0) return nullptr;
    UEdGraphPin* Acc = BoolPins[0];
    for (int32 i = 1; i < BoolPins.Num(); ++i) {
        UK2Node_CallFunction* OrNode = DGRBP::AddCall(
            Graph, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), BaseX + i * 160, BaseY);
        DGRBP::Connect(Acc, OrNode->FindPin(TEXT("A")));
        DGRBP::Connect(BoolPins[i], OrNode->FindPin(TEXT("B")));
        Acc = OrNode->GetReturnValuePin();
    }
    return Acc;
}

// Phase 1: Create BP_DGR_GameManager skeleton with variables, leaf callbacks (SyncPlayerIntoxication,
// ResolvePlayerKeyForChar, NotifyCounterAction) and forward-declared empty signatures for callbacks
// invoked by BP_PassedOut, BP_DGR_SeatController, and BP_DGR_BattleCore.
inline UBlueprint* CreateGameManagerSkeleton(
    UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
    UBlueprint* BarCounterBP, UBlueprint* JukeboxCtrlBP,
    UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
    UBlueprint* CoinFlipBP, UBlueprint* IntoxBP, UBlueprint* SoulMgrBP, FString& OutErr) {
    if (!BridgeBP || !FemmeBP || !SubtitlesWBP || !BarCounterBP || !JukeboxCtrlBP ||
        !BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP || !IntoxBP || !SoulMgrBP) {
        OutErr = TEXT("Null dependency passed to CreateGameManagerSkeleton");
        return nullptr;
    }

    UBlueprint* GMBP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_GameManager"), AActor::StaticClass());
    if (!GMBP) {
        OutErr = TEXT("Failed to create BP_DGR_GameManager");
        return nullptr;
    }

    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* FemmeClass = FemmeBP->GeneratedClass;
    UClass* SubtitlesClass = SubtitlesWBP->GeneratedClass;
    UClass* CounterClass = BarCounterBP->GeneratedClass;
    UClass* JukeboxCtrlClass = JukeboxCtrlBP->GeneratedClass;
    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* VFXClass = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass = CoinFlipBP->GeneratedClass;
    UClass* IntoxClass = IntoxBP->GeneratedClass;
    UClass* SoulMgrClass = SoulMgrBP->GeneratedClass;
    (void)BattleMathBP;

    USCS_Node* GMRootNode = DGRBP::AddSCSComponent(GMBP, USceneComponent::StaticClass(), TEXT("Root"));
    // 2-channel 3D combat SFX pool routed through DRG's SFX SoundClass + GenericSoundAttenuation
    USoundClass* SfxSoundClass = DGRBP::GetOrCreateVanillaSfxSoundClass();
    USoundAttenuation* GenericAtten = Cast<USoundAttenuation>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));
    for (const TCHAR* SfxCompName : { TEXT("CombatSfxAudioA"), TEXT("CombatSfxAudioB") }) {
        USCS_Node* SfxNode = DGRBP::AddSCSComponent(GMBP, UAudioComponent::StaticClass(), SfxCompName, GMRootNode);
        if (UAudioComponent* AC = Cast<UAudioComponent>(SfxNode->ComponentTemplate)) {
            AC->bAutoActivate = false;
            AC->VolumeMultiplier = 2.0f;
            if (SfxSoundClass) AC->SoundClassOverride = SfxSoundClass;
            if (GenericAtten) AC->AttenuationSettings = GenericAtten;
            // Bar-local 3D attenuation (no LPF muffling, generous 1200cm full-volume sphere around counter)
            AC->bOverrideAttenuation = true;
            AC->AttenuationOverrides.bAttenuate = true;
            AC->AttenuationOverrides.bSpatialize = true;
            AC->AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
            AC->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
            AC->AttenuationOverrides.AttenuationShapeExtents = FVector(1200.0f, 1200.0f, 1200.0f);
            AC->AttenuationOverrides.FalloffDistance = 2400.0f;
            AC->AttenuationOverrides.bAttenuateWithLPF = false;
        }
    }
    DGRBP::AddVariable(GMBP, TEXT("bUseCombatSfxB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    // --- Variables: Session 4 ---
    // Member variables
    DGRBP::AddVariable(GMBP, TEXT("bHideLloydVisuals"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"), true, true);
    DGRBP::AddVariable(GMBP, TEXT("FemmeBillboard"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, FemmeClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("SubtitlesWidget"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SubtitlesClass));
    DGRBP::AddVariable(GMBP, TEXT("TipJarUsable"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UInstantUsable::StaticClass()));
    DGRBP::AddVariable(GMBP, TEXT("TipReactionCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("bBarInteractionsBound"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(GMBP, TEXT("BartenderActor"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, ASpaceRigBar::StaticClass()));
    DGRBP::AddVariable(GMBP, TEXT("LloydHiddenCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("PlayerBridges"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                             UEdGraphSchema_K2::PC_Object, BridgeClass));
    DGRBP::AddVariable(GMBP, TEXT("PlayerKeysByState"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                             UEdGraphSchema_K2::PC_String, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("DisconnectTimestamps"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Float, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("BoundControllers"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AFSDPlayerController::StaticClass(),
                                          EPinContainerType::Array));

    // --- Variables: Session 5 (BarCounter, Jukebox, SeatController as AActor initially or set in Finalize) ---
    DGRBP::AddVariable(GMBP, TEXT("BarCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CounterClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("JukeboxController"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, JukeboxCtrlClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRoundActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRunInProgress"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bInIntermission"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CurrentLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CurrentRound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("LastWonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("StartRequestCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("CashOutRequestCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // --- Variables: Session 6 (DeckAndRules, DrinkVFX, CoinFlip; BattleCore added in Finalize) ---
    DGRBP::AddVariable(GMBP, TEXT("DeckAndRules"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, DeckClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("DrinkVFXController"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, VFXClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CoinFlipActor"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CoinClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("SoulAndRabbitManager"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SoulMgrClass), TEXT(""), true, false);

    // --- Variables: PassedOut & Wipe ---
    DGRBP::AddVariable(GMBP, TEXT("bInDGRGame"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("DownedInGamePlayers"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array),
                       TEXT(""), true, true);
    DGRBP::AddVariable(GMBP, TEXT("DownedFallSlotByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Int, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("CounterHolderPlayerId"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CounterHolderFallTime"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("-1.0"));
    DGRBP::AddVariable(GMBP, TEXT("bWipeCountdownActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(GMBP, TEXT("WipeCountdownRemaining"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("WipeCountdownHandle"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FTimerHandle>::Get()));
    DGRBP::AddVariable(GMBP, TEXT("PlayerCurrentLPByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Int, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("PlayerIronWillBlockedByKey"),
                       DGRBP::MakeMapPinType(UEdGraphSchema_K2::PC_String, nullptr,
                                             UEdGraphSchema_K2::PC_Boolean, nullptr));
    DGRBP::AddVariable(GMBP, TEXT("LastDefeatUsedMedBay"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(GMBP, TEXT("DefeatTriggerCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // --- Variables: Session 7 Systems ---
    auto MakeStrIntMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Int;
        return T;
    };
    auto MakeStrBoolMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Boolean;
        return T;
    };
    auto MakeStrFloatMap = []() {
        FEdGraphPinType T = DGRBP::MakePinType(UEdGraphSchema_K2::PC_String);
        T.ContainerType = EPinContainerType::Map;
        T.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Float;
        return T;
    };

    // --- Femme idle sobering (§6.3) ---
    DGRBP::AddVariable(GMBP, TEXT("IdleElapsedSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(GMBP, TEXT("FamSoberAccumulator"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(GMBP, TEXT("bFamSoberingActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("SavedWonRound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));

    // --- Pre-round snapshots for stop rollback (AMENDMENT 11) & anti-cheese intox tracking (Item 13) ---
    DGRBP::AddVariable(GMBP, TEXT("RoundStartCoinsByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("RoundStartLiverXPByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("RoundStartLPByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("RoundStartAlcPenaltyByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("LastTrackedIntoxPctByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("LastTrackedIntoxTimeByKey"), MakeStrFloatMap());

    // --- Cursed Souls & Run-level state (§7) ---
    DGRBP::AddVariable(GMBP, TEXT("SpawnedCursedSoulSpots"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), TEXT(""), true, true);
    DGRBP::AddVariable(GMBP, TEXT("SpawnedCursedSoulIDs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("PendingCursedSoulQueue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("CursedSoulSpawnCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("bLustSoulUnlocked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("bRabbitSpawned"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(GMBP, TEXT("LevelWinCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);

    // --- Per-player Meta-progression (PRESERVED on TriggerRunDefeat) ---
    DGRBP::AddVariable(GMBP, TEXT("PlayerLiverXPByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerLiverLevelByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHellCoinsByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerHasPaidEntryByKey"), MakeStrBoolMap());

    // --- Per-player Run-progression (RESET on TriggerRunDefeat; LP restored from DT_DGR_PlayerLevelStatus) ---
    DGRBP::AddVariable(GMBP, TEXT("PlayerAlcoholMaxByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerRunAlcPenaltyByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerRoundAlcPenaltyByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerIcepickCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerParticipatedRoundByKey"), MakeStrBoolMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerParticipatedWonByKey"), MakeStrBoolMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerActiveSoulsCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerPendingSoulsCountByKey"), MakeStrIntMap());
    DGRBP::AddVariable(GMBP, TEXT("PlayerCardRankByKey"), MakeStrIntMap());
    DGRK2::AddSSOTVariables(GMBP);

    // --- Telemetry counters ---
    DGRBP::AddVariable(GMBP, TEXT("IronWillActivationCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("SurrenderTriggerCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("StopGameTriggerCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("ThirdCoolOffVoiceCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));


    // --- Pre-declared CustomEvents for PassedOut & BattleCore ---
    UEdGraph* EG = DGRBP::RequireEventGraph(GMBP, OutErr);
    if (!EG) return nullptr;

    UK2Node_CustomEvent* EvEnf = DGRBP::AddCustomEvent(EG, TEXT("EnforcePassedOutReviveBlock"), 0, 0, 5600);
    DGRBP::AddCustomEventParam(EvEnf, TEXT("TargetChar"),
                               DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));

    DGRBP::AddCustomEvent(EG, TEXT("HandleDGRTeamPassedOut"), 0, 0, 6000);
    DGRBP::AddCustomEvent(EG, TEXT("TickWipeCountdown"), 0, 0, 6400);

    UK2Node_CustomEvent* EvEnded = DGRBP::AddCustomEvent(EG, TEXT("HandleBattleRoundEnded"), 0, 0, 4900);
    DGRBP::AddCustomEventParam(EvEnded, TEXT("Outcome"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRBP::AddCustomEventParam(EvEnded, TEXT("WonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));
    DGRK2::AddCombatAVSkeletonOnGameManager(GMBP);
    DGRK2::AddDiegeticSyncSkeletonOnGM(GMBP);

    // --- Leaf callbacks implemented immediately (no circular deps) ---
    // 1. SyncPlayerIntoxication(TargetChar, CurrentAlcohol, AlcoholMax, bIsBust) -> int32 AppliedTargetPct
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SyncPlayerIntoxication"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBust = Entry->CreateUserDefinedPin(TEXT("bIsBust"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Pct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1280, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutPct = Res->CreateUserDefinedPin(TEXT("AppliedTargetPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLPct = DGRBP::AddLocalVarGet(G, G, TEXT("L_Pct"), 1060, 120);
        DGRBP::Connect(GetLPct->FindPin(TEXT("L_Pct")), OutPct);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 140);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallSync = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 860, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallSync->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAlc, CallSync->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallSync->FindPin(TEXT("AlcoholMax")));
        DGRBP::Connect(InBust, CallSync->FindPin(TEXT("bIsBust")));

        UK2Node_VariableSet* SetLPct = DGRBP::AddLocalVarSet(G, G, TEXT("L_Pct"), 1100, -40);
        DGRBP::Connect(CallSync->FindPin(TEXT("AppliedTargetPct")), SetLPct->FindPin(TEXT("L_Pct")));

        DGRBP::Exec(CastIntox, CallSync);
        DGRBP::Exec(CallSync, SetLPct);
        DGRBP::Exec(SetLPct, Res);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ResolvePlayerKeyForChar"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1520, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutKey = Res->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UK2Node_VariableGet* GetLKey = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 1300, 120);
        DGRBP::Connect(GetLKey->FindPin(TEXT("L_Key")), OutKey);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 540, 140, APawn::StaticClass());
        DGRBP::Connect(InChar, GetPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 720, 140);
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 900, 0);
        DGRBP::Exec(BrC, BrPS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetMap = DGRBP::AddVarGet(G, TEXT("PlayerKeysByState"), 920, 260);
        UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1120, 220);
        DGRBP::Connect(GetMap->FindPin(TEXT("PlayerKeysByState")), MapFind->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("PlayerState")), MapFind->FindPin(TEXT("Key")));

        UK2Node_CallFunction* SelStr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1340, 240);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), SelStr->FindPin(TEXT("A")));
        SelStr->FindPin(TEXT("B"))->DefaultValue = TEXT("");
        DGRBP::Connect(MapFind->GetReturnValuePin(), SelStr->FindPin(TEXT("bPickA")));

        UK2Node_VariableSet* SetLKey = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1260, -20);
        DGRBP::Connect(SelStr->GetReturnValuePin(), SetLKey->FindPin(TEXT("L_Key")));
        DGRBP::Exec(BrPS, SetLKey, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLKey, Res);
    }

    // 4a. NotifyCounterAction(): resets IdleElapsedSeconds=0, FamSoberAccumulator=0, bFamSoberingActive=false
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("NotifyCounterAction"), Entry);
        UK2Node_VariableSet* S1 = DGRBP::AddVarSet(G, TEXT("IdleElapsedSeconds"), 220, 0);
        S1->FindPin(TEXT("IdleElapsedSeconds"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* S2 = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 480, 0);
        S2->FindPin(TEXT("FamSoberAccumulator"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* S3 = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 760, 0);
        S3->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, S1);
        DGRBP::Exec(S1, S2);
        DGRBP::Exec(S2, S3);
    }

    // --- Forward-declared empty stub signatures (implemented once via RequireEmptyFunctionGraph in FinalizeGameManager) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("OnPlayerSeatedAtCounter"), Entry);
        Entry->CreateUserDefinedPin(
            TEXT("SeatedChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("BustPlayerInGame"), Entry);
        Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("HandleThirdCoolOffSelfDestruct"), Entry);
        Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
    }
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("HandleBustBothDraw"), Entry);
    }

    // --- Single Source of Truth (*ByKey) per-player progress functions (callable by BattleCore) ---
    if (!DGRK2::AddSSOTLeafFunctions(
            GMBP, BattleMathBP->GeneratedClass, DeckRulesBP->GeneratedClass, BridgeClass, SoulMgrClass, OutErr)) {
        return nullptr;
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return nullptr;
    return GMBP;
}

// Phase 2: Implement all GameManager functions and EventGraph in ONE clean pass (zero post-patching).
inline bool AddIntoxAndPassedOutFunctions(
    UBlueprint* GMBP, UClass* SeatClass, UClass* CoreClass, UClass* IntoxClass, UClass* PassedOutClass,
    UClass* MathClass, UClass* FemmeClass, FString& OutErr) {
    // --- Intoxication helpers ---
    // 2. SetPlayerCounterIntoxicationMode(TargetChar, bAtCounter)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("SetPlayerCounterIntoxicationMode"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAtC = Entry->CreateUserDefinedPin(TEXT("bAtCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallMode = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRCounterMode"), 860, 0);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallMode->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAtC, CallMode->FindPin(TEXT("bInAtCounter")));
        DGRBP::Exec(CastIntox, CallMode);
    }

    // 4. ApplyNonCombatAlcoholMaxReduction(TargetChar, CurrentAlcohol, NewAlcoholMax) -> int32 ClampedAlcohol
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ApplyNonCombatAlcoholMaxReduction"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("NewAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Clamped"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1520, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutClmp = Res->CreateUserDefinedPin(TEXT("ClampedAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLClmp = DGRBP::AddLocalVarGet(G, G, TEXT("L_Clamped"), 1300, 120);
        DGRBP::Connect(GetLClmp->FindPin(TEXT("L_Clamped")), OutClmp);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallClamp = DGRBP::AddCall(G, IntoxClass, TEXT("ClampNonCombatAlcoholReduction"), 840, 140);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallClamp->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InAlc, CallClamp->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallClamp->FindPin(TEXT("NewAlcoholMax")));

        UK2Node_VariableSet* SetLClmp = DGRBP::AddLocalVarSet(G, G, TEXT("L_Clamped"), 920, -40);
        DGRBP::Connect(CallClamp->FindPin(TEXT("ClampedAlcohol")), SetLClmp->FindPin(TEXT("L_Clamped")));

        UK2Node_CallFunction* CallSync = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 1200, -40);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallSync->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CallClamp->FindPin(TEXT("ClampedAlcohol")), CallSync->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(InMax, CallSync->FindPin(TEXT("AlcoholMax")));
        CallSync->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

        DGRBP::Exec(CastIntox, SetLClmp);
        DGRBP::Exec(SetLClmp, CallSync);
        DGRBP::Exec(CallSync, Res);
    }

    // --- PassedOut helpers ---
    //      3: (2560.0, -470.0, -625.0)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetSafeFallLocation"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InSlot = Entry->CreateUserDefinedPin(TEXT("SlotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* Eq1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 60);
        DGRBP::Connect(InSlot, Eq1->FindPin(TEXT("A")));
        Eq1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* Eq2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 140);
        DGRBP::Connect(InSlot, Eq2->FindPin(TEXT("A")));
        Eq2->FindPin(TEXT("B"))->DefaultValue = TEXT("2");

        UK2Node_CallFunction* Eq3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 220, 220);
        DGRBP::Connect(InSlot, Eq3->FindPin(TEXT("A")));
        Eq3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* Sel01 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 460, 40);
        Sel01->FindPin(TEXT("A"))->DefaultValue = TEXT("2120.0,-450.0,-625.0");
        Sel01->FindPin(TEXT("B"))->DefaultValue = TEXT("2170.0,-540.0,-625.0");
        DGRBP::Connect(Eq1->GetReturnValuePin(), Sel01->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* Sel012 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 720, 100);
        Sel012->FindPin(TEXT("A"))->DefaultValue = TEXT("2480.0,-540.0,-625.0");
        DGRBP::Connect(Sel01->GetReturnValuePin(), Sel012->FindPin(TEXT("B")));
        DGRBP::Connect(Eq2->GetReturnValuePin(), Sel012->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* SelAll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 980, 160);
        SelAll->FindPin(TEXT("A"))->DefaultValue = TEXT("2560.0,-470.0,-625.0");
        DGRBP::Connect(Sel012->GetReturnValuePin(), SelAll->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3->GetReturnValuePin(), SelAll->FindPin(TEXT("bPickA")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1260, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutLoc = Res->CreateUserDefinedPin(
            UEdGraphSchema_K2::PN_ReturnValue, DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()), EGPD_Input);
        DGRBP::Connect(SelAll->GetReturnValuePin(), OutLoc);
        DGRBP::Exec(Entry, Res);
    }

    // 2. Pure function: ResolvePlayerKeyForChar(TargetChar: APlayerCharacter*) -> FString PlayerKey
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("IsPlayerDownedInGame"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 100);
        UK2Node_CallArrayFunction* Contains = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 440, 80);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), Contains->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, Contains->FindPin(TEXT("ItemToFind")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 720, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutDown = Res->CreateUserDefinedPin(TEXT("bIsDowned"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(Contains->GetReturnValuePin(), OutDown);
        DGRBP::Exec(Entry, Res);
    }

    // 4. Pure function: HasAnyDownedPlayerAvailableLP() -> bool bHasLP
    //    Strictly checks ONLY players in DownedInGamePlayers: LP > 0 && !bIronWillBlockedByIcepick
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HasAnyDownedPlayerAvailableLP"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_HasLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1980, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutHas = Res->CreateUserDefinedPin(TEXT("bHasLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLHas = DGRBP::AddLocalVarGet(G, G, TEXT("L_HasLP"), 1760, 120);
        DGRBP::Connect(GetLHas->FindPin(TEXT("L_HasLP")), OutHas);

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 180);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 420, 180);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 420, 100);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 620, 120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(Entry, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1020, 180);
        DGRBP::Connect(GetArr->FindPin(TEXT("DownedInGamePlayers")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 1020, 280);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1240, 240);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), FindLP->FindPin(TEXT("Key")));

        UK2Node_CallFunction* LpGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1480, 240);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), LpGt0->FindPin(TEXT("A")));
        LpGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValidLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1660, 220);
        DGRBP::Connect(FindLP->GetReturnValuePin(), ValidLP->FindPin(TEXT("A")));
        DGRBP::Connect(LpGt0->GetReturnValuePin(), ValidLP->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 1020, 380);
        UK2Node_CallFunction* FindBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1240, 380);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), FindBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), FindBlk->FindPin(TEXT("Key")));

        UK2Node_CallFunction* IsBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1480, 380);
        DGRBP::Connect(FindBlk->GetReturnValuePin(), IsBlk->FindPin(TEXT("A")));
        DGRBP::Connect(FindBlk->FindPin(TEXT("Value")), IsBlk->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1660, 380);
        DGRBP::Connect(IsBlk->GetReturnValuePin(), NotBlk->FindPin(TEXT("A")));

        UK2Node_CallFunction* CanIW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1840, 280);
        DGRBP::Connect(ValidLP->GetReturnValuePin(), CanIW->FindPin(TEXT("A")));
        DGRBP::Connect(NotBlk->GetReturnValuePin(), CanIW->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1140, -100);
        DGRBP::Exec(BrLoop, BrCan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanIW->GetReturnValuePin(), BrCan->GetConditionPin());

        UK2Node_VariableSet* SetTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_HasLP"), 1400, -160);
        SetTrue->FindPin(TEXT("L_HasLP"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrCan, SetTrue, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetTrue, Res);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1400, -20);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1620, -40);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrCan, SetIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIdx, BrLoop);
    }

    // 5. Pure function: IsAllPlayersPassedOut() -> bool bAllPassedOut
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("IsAllPlayersPassedOut"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_All"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2000, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAll = Res->CreateUserDefinedPin(TEXT("bAllPassedOut"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLAll = DGRBP::AddLocalVarGet(G, G, TEXT("L_All"), 1780, 120);
        DGRBP::Connect(GetLAll->FindPin(TEXT("L_All")), OutAll);

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 160, 200);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 380, 200);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());
        DGRBP::Exec(BrGS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetChars = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 560, 260, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetChars->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 800, 260);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));

        // If ActivePlayerCharacters.Num() <= 0 -> false
        UK2Node_CallFunction* HasAny = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 980, 260);
        DGRBP::Connect(ArrLen->GetReturnValuePin(), HasAny->FindPin(TEXT("A")));
        HasAny->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAny = DGRBP::AddBranch(G, 820, 0);
        DGRBP::Exec(BrGS, BrAny, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasAny->GetReturnValuePin(), BrAny->GetConditionPin());
        DGRBP::Exec(BrAny, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* InitTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_All"), 1040, 0);
        InitTrue->FindPin(TEXT("L_All"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrAny, InitTrue, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1100, 160);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1260, 180);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1320, 0);
        DGRBP::Exec(InitTrue, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1500, 220);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetSt = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"), 1700, 220);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NeqPO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ByteByte"), 1900, 220);
        DGRBP::Connect(GetSt->GetReturnValuePin(), NeqPO->FindPin(TEXT("A")));
        NeqPO->FindPin(TEXT("B"))->DefaultValue = TEXT("11");

        UK2Node_IfThenElse* BrNotPO = DGRBP::AddBranch(G, 1560, -100);
        DGRBP::Exec(BrLoop, BrNotPO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NeqPO->GetReturnValuePin(), BrNotPO->GetConditionPin());

        UK2Node_VariableSet* SetFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_All"), 1800, -160);
        SetFalse->FindPin(TEXT("L_All"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrNotPO, SetFalse, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFalse, Res);

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1800, -20);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2000, -40);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrNotPO, SetIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIdx, BrLoop);
    }

    // 6. Function: CancelWipeCountdown()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CancelWipeCountdown"), Entry);

        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bWipeCountdownActive"), 240, 0);
        SetAct->FindPin(TEXT("bWipeCountdownActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(G, TEXT("WipeCountdownRemaining"), 500, 0);
        SetRem->FindPin(TEXT("WipeCountdownRemaining"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableGet* GetH = DGRBP::AddVarGet(G, TEXT("WipeCountdownHandle"), 540, 140);
        UK2Node_CallFunction* ClearT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearAndInvalidateTimerHandle"), 800, 0);
        DGRBP::Connect(GetH->FindPin(TEXT("WipeCountdownHandle")), ClearT->FindPin(TEXT("Handle")));

        DGRBP::Exec(Entry, SetAct);
        DGRBP::Exec(SetAct, SetRem);
        DGRBP::Exec(SetRem, ClearT);
    }

    // 7. Function: AllocateSafeFallSlot(PlayerKey: FString) -> int32 AssignedSlot
    //    Finds first slot in 0..3 not used in DownedFallSlotByKey (or returns existing slot if already assigned)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("AllocateSafeFallSlot"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Slot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Cand"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_UsedSlots"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2100, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSlot = Res->CreateUserDefinedPin(TEXT("AssignedSlot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLSlot = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 1880, 120);
        DGRBP::Connect(GetLSlot->FindPin(TEXT("L_Slot")), OutSlot);

        UK2Node_VariableGet* GetMap = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 200, 140);
        UK2Node_CallFunction* FindEx = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 440, 120);
        DGRBP::Connect(GetMap->FindPin(TEXT("DownedFallSlotByKey")), FindEx->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindEx->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrEx = DGRBP::AddBranch(G, 700, 0);
        DGRBP::Exec(Entry, BrEx);
        DGRBP::Connect(FindEx->GetReturnValuePin(), BrEx->GetConditionPin());

        // Already assigned -> return existing slot
        UK2Node_VariableSet* SetEx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 960, -120);
        DGRBP::Connect(FindEx->FindPin(TEXT("Value")), SetEx->FindPin(TEXT("L_Slot")));
        DGRBP::Exec(BrEx, SetEx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetEx, Res);

        // Extract Map_Values(DownedFallSlotByKey) -> L_UsedSlots
        UK2Node_CallFunction* GetVals = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Values"), 940, 120);
        DGRBP::Connect(GetMap->FindPin(TEXT("DownedFallSlotByKey")), GetVals->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* StoreVals = DGRBP::AddLocalVarSet(G, G, TEXT("L_UsedSlots"), 1200, 120);
        DGRBP::Connect(GetVals->FindPin(TEXT("Values")), StoreVals->FindPin(TEXT("L_UsedSlots")));
        DGRBP::Exec(BrEx, GetVals, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(GetVals, StoreVals);

        // Loop L_Cand = 0..3: if !L_UsedSlots.Contains(L_Cand) -> pick L_Cand
        UK2Node_VariableGet* GetCand = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cand"), 1220, 260);
        UK2Node_CallFunction* CandLt4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1400, 260);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), CandLt4->FindPin(TEXT("A")));
        CandLt4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1460, 120);
        DGRBP::Exec(StoreVals, BrLoop);
        DGRBP::Connect(CandLt4->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableGet* GetUsed = DGRBP::AddLocalVarGet(G, G, TEXT("L_UsedSlots"), 1460, 340);
        UK2Node_CallArrayFunction* UsedHas = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 1680, 300);
        DGRBP::Connect(GetUsed->FindPin(TEXT("L_UsedSlots")), UsedHas->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), UsedHas->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrUsed = DGRBP::AddBranch(G, 1720, 120);
        DGRBP::Exec(BrLoop, BrUsed, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(UsedHas->GetReturnValuePin(), BrUsed->GetConditionPin());

        // True (used) -> L_Cand++ -> loop
        UK2Node_CallFunction* IncC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1920, 240);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), IncC->FindPin(TEXT("A")));
        IncC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCand = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cand"), 1960, 140);
        DGRBP::Connect(IncC->GetReturnValuePin(), SetCand->FindPin(TEXT("L_Cand")));
        DGRBP::Exec(BrUsed, SetCand, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetCand, BrLoop);

        // False (free) -> L_Slot = L_Cand -> Map_Add -> Res
        UK2Node_VariableSet* SetPicked = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 1920, -20);
        DGRBP::Connect(GetCand->FindPin(TEXT("L_Cand")), SetPicked->FindPin(TEXT("L_Slot")));

        UK2Node_VariableGet* GetMapAdd = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 1980, 120);
        UK2Node_CallFunction* MapAdd = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2160, -20);
        DGRBP::Connect(GetMapAdd->FindPin(TEXT("DownedFallSlotByKey")), MapAdd->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, MapAdd->FindPin(TEXT("Key")));
        UK2Node_VariableGet* GetLSlot2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 1960, -100);
        DGRBP::Connect(GetLSlot2->FindPin(TEXT("L_Slot")), MapAdd->FindPin(TEXT("Value")));

        DGRBP::Exec(BrUsed, SetPicked, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetPicked, MapAdd);
        DGRBP::Exec(BrLoop, MapAdd, UEdGraphSchema_K2::PN_Else); // fallback slot 0 if all 4 full
        DGRBP::Exec(MapAdd, Res);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // 8. Function: BustPlayerInGame(TargetChar: APlayerCharacter*, PlayerKey: FString) -> int32 AssignedSlot
    //    - Unseats if seated at counter
    //    - Adds PlayerKey to DownedInGamePlayers & allocates free safe fall slot 0..3
    //    - Syncs intoxication to 100% (bIsBust = true)
    //    - Teleports to GetSafeFallLocation(AssignedSlot)
    //    - Calls TargetChar->ChangeState(PassedOut) & UsableComponent->SetCanUse(false)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("BustPlayerInGame"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InChar = DGRBP::RequirePin(Entry, TEXT("TargetChar"), OutErr);
        UEdGraphPin* InKey = DGRBP::RequirePin(Entry, TEXT("PlayerKey"), OutErr);
        if (!InChar || !InKey) return false;

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Slot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSlot = Res->CreateUserDefinedPin(TEXT("AssignedSlot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLSlotOut = DGRBP::AddLocalVarGet(G, G, TEXT("L_Slot"), 3360, 120);
        DGRBP::Connect(GetLSlotOut->FindPin(TEXT("L_Slot")), OutSlot);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        // Unseat player if SeatController is valid & SeatedCharacter == TargetChar, and clear counter intoxication mode
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 500, 140);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 700, 140);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeat = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(BrC, BrSeat, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValSeat->GetReturnValuePin(), BrSeat->GetConditionPin());

        UK2Node_CallFunction* ClearCMode = DGRBP::AddSelfCall(G, TEXT("SetPlayerCounterIntoxicationMode"), 1180, 0);
        DGRBP::Connect(InChar, ClearCMode->FindPin(TEXT("TargetChar")));
        ClearCMode->FindPin(TEXT("bAtCounter"))->DefaultValue = TEXT("false");

        if (SeatClass) {
            UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 840, 200, SeatClass);
            DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSC->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* EqSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1020, 200);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatedCharacter")), EqSC->FindPin(TEXT("A")));
            DGRBP::Connect(InChar, EqSC->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrIsSeated = DGRBP::AddBranch(G, 840, -60);
            DGRBP::Exec(BrSeat, BrIsSeated, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(EqSC->GetReturnValuePin(), BrIsSeated->GetConditionPin());

            UK2Node_CallFunction* CallUnseat = DGRBP::AddCall(G, SeatClass, TEXT("UnseatCurrentPlayer"), 1040, -120);
            DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), CallUnseat->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrIsSeated, CallUnseat, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CallUnseat, ClearCMode);
            DGRBP::Exec(BrIsSeated, ClearCMode, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Else);
        } else {
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(BrSeat, ClearCMode, UEdGraphSchema_K2::PN_Else);
        }

        // Preserve CounterHolderPlayerId & CounterHolderFallTime
        UK2Node_VariableSet* SetHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 960, 0);
        DGRBP::Connect(InKey, SetHolder->FindPin(TEXT("CounterHolderPlayerId")));

        UK2Node_CallFunction* GetTime = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 980, 140);
        UK2Node_VariableSet* SetFallT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 1240, 0);
        DGRBP::Connect(GetTime->GetReturnValuePin(), SetFallT->FindPin(TEXT("CounterHolderFallTime")));

        // AddUnique to DownedInGamePlayers
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1260, 220);
        UK2Node_CallArrayFunction* AddUniq = DGRBP::AddArrayCall(G, TEXT("Array_AddUnique"), 1520, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), AddUniq->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, AddUniq->FindPin(TEXT("NewItem")));

        // AllocateSafeFallSlot(InKey) -> L_Slot
        UK2Node_CallFunction* AllocSlot = DGRBP::AddSelfCall(G, TEXT("AllocateSafeFallSlot"), 1820, 0);
        DGRBP::Connect(InKey, AllocSlot->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetLSlot = DGRBP::AddLocalVarSet(G, G, TEXT("L_Slot"), 2120, 0);
        DGRBP::Connect(AllocSlot->FindPin(TEXT("AssignedSlot")), SetLSlot->FindPin(TEXT("L_Slot")));

        // Preserve DGRPlayerAlcoholMax (SPEC.md §6.1 Variant A) while pushing intoxication to 100% bust
        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2260, 180, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 2380, 0);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

        UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 2560, 180, IntoxClass);
        DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SyncBust = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 2640, 0);
        DGRBP::Connect(CastInt->GetCastResultPin(), SyncBust->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), SyncBust->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), SyncBust->FindPin(TEXT("AlcoholMax")));
        SyncBust->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("true");

        // Teleport to GetSafeFallLocation(L_Slot)
        UK2Node_CallFunction* GetLoc = DGRBP::AddSelfCall(G, TEXT("GetSafeFallLocation"), 2760, 180);
        DGRBP::Connect(AllocSlot->FindPin(TEXT("AssignedSlot")), GetLoc->FindPin(TEXT("SlotIndex")));
        UK2Node_CallFunction* SetLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocation"), 3040, 0);
        DGRBP::Connect(InChar, SetLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetLoc->FindPin(UEdGraphSchema_K2::PN_ReturnValue), SetLoc->FindPin(TEXT("NewLocation")));
        SetLoc->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetLoc->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");

        // ChangeState(PassedOut)
        UK2Node_CallFunction* ChgPO = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3340, 0);
        DGRBP::Connect(InChar, ChgPO->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgPO->FindPin(TEXT("NewState"))->DefaultValue = TEXT("PassedOut");

        // UsableComponent->SetCanUse(false) (guarded against null component)
        UK2Node_VariableGet* GetUsable = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 3360, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetUsable->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValUsable = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3540, 160);
        DGRBP::Connect(GetUsable->FindPin(TEXT("UsableComponent")), ValUsable->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrUsable = DGRBP::AddBranch(G, 3520, 0);
        DGRBP::Connect(ValUsable->GetReturnValuePin(), BrUsable->GetConditionPin());
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 3760, -60);
        DGRBP::Connect(GetUsable->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("false");

        DGRBP::Exec(ClearCMode, SetHolder);
        DGRBP::Exec(SetHolder, SetFallT);
        DGRBP::Exec(SetFallT, AddUniq);
        DGRBP::Exec(AddUniq, AllocSlot);
        DGRBP::Exec(AllocSlot, SetLSlot);
        DGRBP::Exec(SetLSlot, CastInt);
        DGRBP::Exec(CastInt, SyncBust);
        DGRBP::Exec(SyncBust, SetLoc);
        DGRBP::Exec(CastInt, SetLoc, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(SetLoc, ChgPO);
        DGRBP::Exec(ChgPO, BrUsable);
        DGRBP::Exec(BrUsable, SetCan, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* SyncBustHUD = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 4020, 0);
        DGRBP::Exec(SetCan, SyncBustHUD);
        DGRBP::Exec(BrUsable, SyncBustHUD, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SyncBustHUD, Res);
    }

    // 9. Function: TriggerRunDefeat(bUseMedBay: bool)
    //    - Cancels WipeCountdownTimer, increments DefeatTriggerCount, records LastDefeatUsedMedBay = bUseMedBay
    //    - Sets bInDGRGame = false
    //    - Loops ActivePlayerCharacters:
    //      * If bUseMedBay == true: for passed-out players -> UsableComponent->SetCanUse(true),
    //        IntoxicationComponent->ClearIntoxication(), BP_PassedOut->ExecuteMedBaySequence()
    //      * If bUseMedBay == false: for players in DownedInGamePlayers -> UsableComponent->SetCanUse(true),
    //        if GetExactIntoxicationPct() >= 100 -> SyncDGRAlcohol(99, 100, false) (100% -> 99%),
    //        ChangeState(Walking) with WakeInBed == false (wakes in place!)
    //    - Calls EndRoundToSideA()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TriggerRunDefeat"), Entry);
        UEdGraphPin* InMedBay = Entry->CreateUserDefinedPin(TEXT("bUseMedBay"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Chars"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass(), EPinContainerType::Array));

        UK2Node_CallFunction* CallCancel = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 220, 0);
        UK2Node_VariableSet* SetInG = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 480, 0);
        SetInG->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetLastMed = DGRBP::AddVarSet(G, TEXT("LastDefeatUsedMedBay"), 740, 0);
        DGRBP::Connect(InMedBay, SetLastMed->FindPin(TEXT("LastDefeatUsedMedBay")));

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("DefeatTriggerCount"), 760, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 960, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("DefeatTriggerCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("DefeatTriggerCount"), 1020, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("DefeatTriggerCount")));

        UK2Node_CallFunction* CallResetMeta = DGRBP::AddSelfCall(G, TEXT("ResetRunProgressPreserveMeta"), 320, -140);
        DGRBP::Exec(Entry, CallCancel);
        DGRBP::Exec(CallCancel, CallResetMeta);
        DGRBP::Exec(CallResetMeta, SetInG);
        DGRBP::Exec(SetInG, SetLastMed);
        DGRBP::Exec(SetLastMed, SetCnt);

        // Clear active-round intox tracking BEFORE touching players so MedBay/defeat sobering works cleanly (Item 13a)
        UK2Node_CallFunction* ClrTrkP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1160, -140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxPctByKey"), 1040, -140)->FindPin(TEXT("LastTrackedIntoxPctByKey")), ClrTrkP->FindPin(TEXT("TargetMap")));
        UK2Node_CallFunction* ClrTrkT = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1360, -140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxTimeByKey"), 1240, -140)->FindPin(TEXT("LastTrackedIntoxTimeByKey")), ClrTrkT->FindPin(TEXT("TargetMap")));

        // Snapshot ActivePlayerCharacters into L_Chars
        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 1060, 220);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1280, 220);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetCnt, ClrTrkP);
        DGRBP::Exec(ClrTrkP, ClrTrkT);
        DGRBP::Exec(ClrTrkT, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetChars = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 1360, 280, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetChars->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* StoreChars = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chars"), 1600, 0);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), StoreChars->FindPin(TEXT("L_Chars")));
        DGRBP::Exec(BrGS, StoreChars, UEdGraphSchema_K2::PN_Then);

        // Loop L_Idx < L_Chars.Length()
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1640, 180);
        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Chars"), 1640, 240);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1840, 240);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Chars")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2040, 200);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1920, 0);
        DGRBP::Exec(StoreChars, BrLoop);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop body
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2160, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Chars")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurCharPin = ArrGet->FindPin(TEXT("Item"));

        // Increment node (shared loop tail)
        UK2Node_CallFunction* IncIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4160, 200);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), IncIdx->FindPin(TEXT("A")));
        IncIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4380, 0);
        DGRBP::Connect(IncIdx->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetIdx, BrLoop);

        // Clear bDGRRoundActive BEFORE branching on bUseMedBay so ClearIntoxication is never reverted (Item 13a)
        UK2Node_VariableGet* GetIntDef = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2160, -300, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurCharPin, GetIntDef->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntDef = DGRBP::AddCast(G, IntoxClass, 2240, -140);
        DGRBP::Connect(GetIntDef->FindPin(TEXT("IntoxicationComponent")), CastIntDef->GetCastSourcePin());
        UK2Node_CallFunction* ClrRADef = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRRoundActive"), 2380, -180);
        DGRBP::Connect(CastIntDef->GetCastResultPin(), ClrRADef->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrRADef->FindPin(TEXT("bInActive"))->DefaultValue = TEXT("false");

        // Branch on bUseMedBay
        UK2Node_IfThenElse* BrMed = DGRBP::AddBranch(G, 2560, 0);
        DGRBP::Exec(BrLoop, CastIntDef, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntDef, ClrRADef);
        DGRBP::Exec(ClrRADef, BrMed);
        DGRBP::Exec(CastIntDef, BrMed, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Connect(InMedBay, BrMed->GetConditionPin());

        // --- Branch TRUE (bUseMedBay == true): if PassedOut -> SetCanUse(true), ClearIntoxication(), ExecuteMedBaySequence() ---
        {
            UK2Node_CallFunction* GetSt = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"), 2460, -240);
            DGRBP::Connect(CurCharPin, GetSt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* IsPO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 2680, -240);
            DGRBP::Connect(GetSt->GetReturnValuePin(), IsPO->FindPin(TEXT("A")));
            IsPO->FindPin(TEXT("B"))->DefaultValue = TEXT("11");

            UK2Node_IfThenElse* BrPO = DGRBP::AddBranch(G, 2500, -140);
            DGRBP::Exec(BrMed, BrPO, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(IsPO->GetReturnValuePin(), BrPO->GetConditionPin());
            DGRBP::Exec(BrPO, SetIdx, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2740, -60, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2820, -180);
            DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3080, -60, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* ClearInt = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication"), 3160, -180);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ClearInt->FindPin(UEdGraphSchema_K2::PN_Self));

            UK2Node_CallFunction* GetPOComp = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetComponentByClass"), 3460, -180);
            DGRBP::Connect(CurCharPin, GetPOComp->FindPin(UEdGraphSchema_K2::PN_Self));
            GetPOComp->FindPin(TEXT("ComponentClass"))->DefaultObject = PassedOutClass;
            UK2Node_DynamicCast* CastPO = DGRBP::AddCast(G, PassedOutClass, 3760, -180);
            DGRBP::Connect(GetPOComp->GetReturnValuePin(), CastPO->GetCastSourcePin());

            UK2Node_CallFunction* CallMed = DGRBP::AddCall(G, PassedOutClass, TEXT("ExecuteMedBaySequence"), 4040, -180);
            DGRBP::Connect(CastPO->GetCastResultPin(), CallMed->FindPin(UEdGraphSchema_K2::PN_Self));

            DGRBP::Exec(BrPO, SetCan, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCan, ClearInt);
            DGRBP::Exec(ClearInt, CastPO);
            DGRBP::Exec(CastPO, CallMed);
            DGRBP::Exec(CallMed, SetIdx);
            DGRBP::Exec(CastPO, SetIdx, UEdGraphSchema_K2::PN_CastFailed);
        }

        // --- Branch FALSE (bUseMedBay == false): if IsPlayerDownedInGame -> SetCanUse(true), 100%->99%, ChangeState(Walking) ---
        {
            UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2460, 260);
            DGRBP::Connect(CurCharPin, ResKey->FindPin(TEXT("TargetChar")));
            UK2Node_CallFunction* IsInD = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 2720, 260);
            DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsInD->FindPin(TEXT("PlayerKey")));

            UK2Node_IfThenElse* BrInD = DGRBP::AddBranch(G, 2500, 140);
            DGRBP::Exec(BrMed, BrInD, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(IsInD->FindPin(TEXT("bIsDowned")), BrInD->GetConditionPin());
            DGRBP::Exec(BrInD, SetIdx, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2740, 340, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2820, 140);
            DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
            SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

            // Ensure WakeInBed == false and ChangeState(Walking) in place FIRST,
            // then restore 99% intoxication (because C++ PassedOutState::ExitState clears IntoxicationPercent on exit!)
            UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3120, 140);
            DGRBP::Connect(CurCharPin, ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
            ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3380, 340, APlayerCharacter::StaticClass());
            DGRBP::Connect(CurCharPin, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 3460, 140);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

            UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 3740, 360, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* Sync99 = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 3820, 140);
            DGRBP::Connect(CastInt->GetCastResultPin(), Sync99->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("CurrentAlcohol")));
            DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("AlcoholMax")));
            Sync99->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

            DGRBP::Exec(BrInD, SetCan, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetCan, ChgWalk);
            DGRBP::Exec(ChgWalk, CastInt);
            DGRBP::Exec(CastInt, Sync99);
            DGRBP::Exec(Sync99, SetIdx);
            DGRBP::Exec(CastInt, SetIdx, UEdGraphSchema_K2::PN_CastFailed);
        }

        // Loop finished (or no GS): clear DownedInGamePlayers, DownedFallSlotByKey, CounterHolderPlayerId, call EndRoundToSideA
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1920, 560);
        UK2Node_CallArrayFunction* ClrDown = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2160, 520);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), ClrDown->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 2180, 620);
        UK2Node_CallFunction* ClrSlots = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2440, 520);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), ClrSlots->FindPin(TEXT("TargetMap")));

        UK2Node_VariableSet* ClrHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 2700, 520);
        ClrHolder->FindPin(TEXT("CounterHolderPlayerId"))->DefaultValue = TEXT("");

        // RoundBustPlayer owns the defeat sequence (Win_00 -> Win_01 hold); do not restart frame 0 here.
        UK2Node_CallFunction* EndSideA = DGRBP::AddSelfCall(G, TEXT("EndRoundToSideA"), 3260, 520);

        // Defeat ends the run (not intermission) and unlocks Hard Mode toggle in W_DGR_BarMenuPanel (SPEC.md §3.3, §7)
        UK2Node_VariableSet* ClrRun = DGRBP::AddVarSet(G, TEXT("bRunInProgress"), 3500, 520);
        ClrRun->FindPin(TEXT("bRunInProgress"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrIntM = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 3740, 520);
        ClrIntM->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("false");

        UK2Node_VariableGet* GetFemDef = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), 3920, 660);
        UK2Node_CallFunction* ValFemDef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4080, 660);
        DGRBP::Connect(GetFemDef->FindPin(TEXT("FemmeBillboard")), ValFemDef->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFemDef = DGRBP::AddBranch(G, 4000, 520);
        DGRBP::Connect(ValFemDef->GetReturnValuePin(), BrFemDef->GetConditionPin());
        UK2Node_CallFunction* RetDef = DGRBP::AddCall(G, FemmeClass, TEXT("ReturnFromBackroom"), 4240, 520);
        DGRBP::Connect(GetFemDef->FindPin(TEXT("FemmeBillboard")), RetDef->FindPin(UEdGraphSchema_K2::PN_Self));
        RetDef->FindPin(TEXT("bEnterCombatOnArrival"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrLoop, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrGS, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrDown, ClrSlots);
        DGRBP::Exec(ClrSlots, ClrHolder);
        DGRBP::Exec(ClrHolder, EndSideA);
        DGRBP::Exec(EndSideA, ClrRun);
        DGRBP::Exec(ClrRun, ClrIntM);
        DGRBP::Exec(ClrIntM, BrFemDef);
        DGRBP::Exec(BrFemDef, RetDef, UEdGraphSchema_K2::PN_Then);
    }

    // 10. Function: HandlePlayerDisconnectedDuringWipe(PlayerKey: FString)
    //     Removes PlayerKey from DownedInGamePlayers & DownedFallSlotByKey;
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HandlePlayerDisconnectedDuringWipe"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 200, 120);
        UK2Node_CallArrayFunction* RemItem = DGRBP::AddArrayCall(G, TEXT("Array_RemoveItem"), 440, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), RemItem->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InKey, RemItem->FindPin(TEXT("Item")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 480, 140);
        UK2Node_CallFunction* RemSlot = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 740, 0);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), RemSlot->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, RemSlot->FindPin(TEXT("Key")));

        UK2Node_VariableGet* GetWipe = DGRBP::AddVarGet(G, TEXT("bWipeCountdownActive"), 780, 160);
        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(G, TEXT("IsAllPlayersPassedOut"), 780, 240);
        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(G, TEXT("HasAnyDownedPlayerAvailableLP"), 780, 320);
        UK2Node_CallFunction* NoLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1040, 320);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), NoLP->FindPin(TEXT("A")));

        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1040, 180);
        DGRBP::Connect(GetWipe->FindPin(TEXT("bWipeCountdownActive")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), And1->FindPin(TEXT("B")));
        UK2Node_CallFunction* And2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1240, 220);
        DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(NoLP->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrEarly = DGRBP::AddBranch(G, 1080, 0);
        DGRBP::Connect(And2->GetReturnValuePin(), BrEarly->GetConditionPin());

        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(G, TEXT("TriggerRunDefeat"), 1360, 0);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");

        DGRBP::Exec(Entry, RemItem);
        DGRBP::Exec(RemItem, RemSlot);
        DGRBP::Exec(RemSlot, BrEarly);
        DGRBP::Exec(BrEarly, CallDef, UEdGraphSchema_K2::PN_Then);
    }

    // 10b. Function: OnPlayerSeatedAtCounter(SeatedChar: APlayerCharacter*)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("OnPlayerSeatedAtCounter"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InChar = DGRBP::RequirePin(Entry, TEXT("SeatedChar"), OutErr);
        if (!InChar) return false;

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 580, 140);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* KeyLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 780, 200);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), KeyLen->FindPin(TEXT("S")));
        UK2Node_CallFunction* KeyValid = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 920, 200);
        DGRBP::Connect(KeyLen->GetReturnValuePin(), KeyValid->FindPin(TEXT("A")));
        KeyValid->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrKey = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(BrC, BrKey, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(KeyValid->GetReturnValuePin(), BrKey->GetConditionPin());
        UK2Node_CallFunction* LogUnregSeat = DGRBP::AddPrint(
            G, TEXT("[DGR WARNING] OnPlayerSeatedAtCounter: unregistered PlayerKey"), 860, -180, false);
        DGRBP::Exec(BrKey, LogUnregSeat, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetHolder = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 840, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetHolder->FindPin(TEXT("CounterHolderPlayerId")));

        UK2Node_VariableSet* ResetFallT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 1140, 0);
        ResetFallT->FindPin(TEXT("CounterHolderFallTime"))->DefaultValue = TEXT("-1.0");

        DGRBP::Exec(BrKey, SetHolder, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetHolder, ResetFallT);
        UK2Node_VariableGet* GetBCS = DGRBP::AddVarGet(G, TEXT("BattleCore"), 1400, 160);
        UK2Node_CallFunction* ValBCS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1580, 160);
        DGRBP::Connect(GetBCS->FindPin(TEXT("BattleCore")), ValBCS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBCS = DGRBP::AddBranch(G, 1760, 0);
        DGRBP::Exec(ResetFallT, BrBCS);
        DGRBP::Connect(ValBCS->GetReturnValuePin(), BrBCS->GetConditionPin());

        // Set ActivePlayerKey and PlayerAlcoholMax FIRST so GetEffectivePlayerAlcoholMax reads the newly seated player's stats
        UK2Node_VariableSet* SetAKSeat = DGRBP::AddVarSet(G, TEXT("ActivePlayerKey"), 1980, -40, CoreClass);
        DGRBP::Connect(GetBCS->FindPin(TEXT("BattleCore")), SetAKSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetAKSeat->FindPin(TEXT("ActivePlayerKey")));
        UK2Node_CallFunction* GetXPSeat = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 2240, -40);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), GetXPSeat->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableGet* GetHardSeat = DGRBP::AddVarGet(G, TEXT("bHardMode"), 2260, 160);
        UK2Node_CallFunction* CalcLvSeat = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 2500, -40);
        DGRBP::Connect(GetXPSeat->FindPin(TEXT("TotalXP")), CalcLvSeat->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(GetHardSeat->FindPin(TEXT("bHardMode")), CalcLvSeat->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* SetMaxSeat = DGRBP::AddVarSet(G, TEXT("PlayerAlcoholMax"), 2780, -40, CoreClass);
        DGRBP::Connect(GetBCS->FindPin(TEXT("BattleCore")), SetMaxSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvSeat->FindPin(TEXT("AlcoholMax")), SetMaxSeat->FindPin(TEXT("PlayerAlcoholMax")));

        // Keep IntoxicationComponent base alcohol max synced (Bug #7)
        UK2Node_VariableGet* GetIntSeat = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2880, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntSeat = DGRBP::AddCast(G, IntoxClass, 2920, -40);
        DGRBP::Connect(GetIntSeat->FindPin(TEXT("IntoxicationComponent")), CastIntSeat->GetCastSourcePin());
        UK2Node_CallFunction* SetBaseSeat = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRBaseAlcoholMax"), 3020, -140);
        DGRBP::Connect(CastIntSeat->GetCastResultPin(), SetBaseSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvSeat->FindPin(TEXT("AlcoholMax")), SetBaseSeat->FindPin(TEXT("BaseAlcoholMax")));

        UK2Node_CallFunction* GetEffMS = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 3160, -40);
        DGRBP::Connect(GetBCS->FindPin(TEXT("BattleCore")), GetEffMS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* PullAlcS = DGRBP::AddSelfCall(G, TEXT("PullCurrentAlcoholFromDRG"), 3400, -40);
        DGRBP::Connect(InChar, PullAlcS->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(GetEffMS->FindPin(TEXT("MaxAlc")), PullAlcS->FindPin(TEXT("AlcoholMax")));
        UK2Node_VariableSet* SetPAlcS = DGRBP::AddVarSet(G, TEXT("PlayerCurrentAlcohol"), 3740, -40, CoreClass);
        DGRBP::Connect(GetBCS->FindPin(TEXT("BattleCore")), SetPAlcS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PullAlcS->FindPin(TEXT("CurrentAlcohol")), SetPAlcS->FindPin(TEXT("PlayerCurrentAlcohol")));
        DGRBP::Exec(BrBCS, SetAKSeat, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetAKSeat, GetXPSeat);
        DGRBP::Exec(GetXPSeat, CalcLvSeat);
        DGRBP::Exec(CalcLvSeat, SetMaxSeat);
        DGRBP::Exec(SetMaxSeat, CastIntSeat);
        DGRBP::Exec(CastIntSeat, SetBaseSeat);
        DGRBP::Exec(SetBaseSeat, GetEffMS);
        DGRBP::Exec(CastIntSeat, GetEffMS, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(GetEffMS, PullAlcS);
        DGRBP::Exec(PullAlcS, SetPAlcS);
        UK2Node_CallFunction* SyncSeatHUD = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 3400, 0);
        DGRBP::Exec(SetPAlcS, SyncSeatHUD);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    return true;
}

inline bool AddSession7SystemFunctions(
    UBlueprint* GMBP, UClass* MathClass, UClass* DeckClass, UClass* CoreClass,
    UClass* SeatCtrlClass, UClass* JukeboxCtrlClass, UClass* IntoxClass, UClass* PassedOutClass,
    UClass* FemmeClass, UClass* SoulMgrClass, FString& OutErr) {
    UClass* SeatClass = SeatCtrlClass; (void)SeatClass; (void)PassedOutClass;
    // --- Session 7 Systems functions ---
    // 4b. TickFemmeIdleSobering(DeltaSeconds: float) — SPEC.md §6.3
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TickFemmeIdleSobering"), Entry);
        UEdGraphPin* InDt = Entry->CreateUserDefinedPin(TEXT("DeltaSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_ShouldSober"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_HasSeat"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Drop"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Guard: bInDGRGame && IsValid(BattleCore) && BattleCore->FamCurrentAlcohol > 0
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 120);
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 180, 180);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 180);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(ValBC->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrG = DGRBP::AddBranch(G, 700, 0);
        DGRBP::Exec(Entry, BrG);
        DGRBP::Connect(And1->GetReturnValuePin(), BrG->GetConditionPin());

        // False branch: bFamSoberingActive = false
        UK2Node_VariableSet* SetOff = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 940, 180);
        SetOff->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrG, SetOff, UEdGraphSchema_K2::PN_Else);

        // Check FamCurrentAlcohol > 0
        UK2Node_VariableGet* GetFamAlc = DGRBP::AddVarGet(G, TEXT("FamCurrentAlcohol"), 940, -140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetFamAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FamGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1180, -140);
        DGRBP::Connect(GetFamAlc->FindPin(TEXT("FamCurrentAlcohol")), FamGt0->FindPin(TEXT("A")));
        FamGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrGt0 = DGRBP::AddBranch(G, 1360, 0);
        DGRBP::Exec(BrG, BrGt0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(FamGt0->GetReturnValuePin(), BrGt0->GetConditionPin());
        DGRBP::Exec(BrGt0, SetOff, UEdGraphSchema_K2::PN_Else);

        // Check if a player is currently seated at the counter:
        //  - Empty counter: strict 15.0s anti-exploit delay (FamIdleSoberDelaySec).
        //  - Seated player: PAUSE timer during automated/animation/modal phases (only tick during Phase 1, 3, 5)
        //    and use 4x delay (60.0s) so reading/thinking mid-game never drops Femme's alcohol!
        UK2Node_CallFunction* CallRuleCfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 1540, 0);
        DGRBP::Exec(BrGt0, CallRuleCfg, UEdGraphSchema_K2::PN_Then);

        // Guard SeatController before reading bIsSeated (zero Accessed None!)
        UK2Node_VariableSet* ClrHasSeat = DGRBP::AddLocalVarSet(G, G, TEXT("L_HasSeat"), 1660, 0);
        ClrHasSeat->FindPin(TEXT("L_HasSeat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallRuleCfg, ClrHasSeat);

        UK2Node_VariableGet* GetSCSob = DGRBP::AddVarGet(G, TEXT("SeatController"), 1540, 220);
        UK2Node_CallFunction* ValSCSob = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1680, 220);
        DGRBP::Connect(GetSCSob->FindPin(TEXT("SeatController")), ValSCSob->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSCSob = DGRBP::AddBranch(G, 1820, 0);
        DGRBP::Exec(ClrHasSeat, BrSCSob);
        DGRBP::Connect(ValSCSob->GetReturnValuePin(), BrSCSob->GetConditionPin());

        UK2Node_VariableGet* GetIsSeatSob = DGRBP::AddVarGet(G, TEXT("bIsSeated"), 1840, 260, SeatCtrlClass);
        DGRBP::Connect(GetSCSob->FindPin(TEXT("SeatController")), GetIsSeatSob->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetHasSeat = DGRBP::AddLocalVarSet(G, G, TEXT("L_HasSeat"), 1980, -60);
        DGRBP::Connect(GetIsSeatSob->FindPin(TEXT("bIsSeated")), SetHasSeat->FindPin(TEXT("L_HasSeat")));
        DGRBP::Exec(BrSCSob, SetHasSeat, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* HasSeatPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_HasSeat"), 1980, 220)->FindPin(TEXT("L_HasSeat"));

        // Item 10: Femme must NOT sober up while ANY dwarf is seated at the counter — only when empty!
        UK2Node_IfThenElse* BrPause = DGRBP::AddBranch(G, 2180, 0);
        DGRBP::Exec(SetHasSeat, BrPause);
        DGRBP::Exec(BrSCSob, BrPause, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(HasSeatPin, BrPause->GetConditionPin());

        UK2Node_VariableSet* RstIdleS = DGRBP::AddVarSet(G, TEXT("IdleElapsedSeconds"), 2360, 140);
        RstIdleS->FindPin(TEXT("IdleElapsedSeconds"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* RstAccS = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 2560, 140);
        RstAccS->FindPin(TEXT("FamSoberAccumulator"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(BrPause, RstIdleS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RstIdleS, RstAccS);
        DGRBP::Exec(RstAccS, SetOff);

        UK2Node_VariableGet* GetIdle = DGRBP::AddVarGet(G, TEXT("IdleElapsedSeconds"), 2260, -140);
        UK2Node_CallFunction* AddIdle = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 2400, -140);
        DGRBP::Connect(GetIdle->FindPin(TEXT("IdleElapsedSeconds")), AddIdle->FindPin(TEXT("A")));
        DGRBP::Connect(InDt, AddIdle->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetIdle = DGRBP::AddVarSet(G, TEXT("IdleElapsedSeconds"), 2440, 0);
        DGRBP::Connect(AddIdle->GetReturnValuePin(), SetIdle->FindPin(TEXT("IdleElapsedSeconds")));
        DGRBP::Exec(BrPause, SetIdle, UEdGraphSchema_K2::PN_Else);

        // EffectiveSoberDt = Min(DeltaSeconds, IdleElapsedSeconds - FamIdleSoberDelaySec); sober strictly when EffectiveSoberDt > 0.0 (SPEC.md §6.3)
        UK2Node_CallFunction* OverDelay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2460, -140);
        DGRBP::Connect(SetIdle->FindPin(TEXT("Output_Get")), OverDelay->FindPin(TEXT("A")));
        DGRBP::Connect(CallRuleCfg->FindPin(TEXT("FamIdleSoberDelaySec")), OverDelay->FindPin(TEXT("B")));
        UK2Node_CallFunction* EffDt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMin"), 2640, -140);
        DGRBP::Connect(InDt, EffDt->FindPin(TEXT("A")));
        DGRBP::Connect(OverDelay->GetReturnValuePin(), EffDt->FindPin(TEXT("B")));
        UK2Node_CallFunction* GtZeroDt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2820, -140);
        DGRBP::Connect(EffDt->GetReturnValuePin(), GtZeroDt->FindPin(TEXT("A")));
        GtZeroDt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* SetSh1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_ShouldSober"), 3000, 0);
        DGRBP::Connect(GtZeroDt->GetReturnValuePin(), SetSh1->FindPin(TEXT("L_ShouldSober")));
        DGRBP::Exec(SetIdle, SetSh1);

        // Branch on L_ShouldSober
        UK2Node_VariableGet* GetSh = DGRBP::AddLocalVarGet(G, G, TEXT("L_ShouldSober"), 3180, 120);
        UK2Node_IfThenElse* BrSob = DGRBP::AddBranch(G, 3360, 0);
        DGRBP::Connect(GetSh->FindPin(TEXT("L_ShouldSober")), BrSob->GetConditionPin());
        DGRBP::Exec(SetSh1, BrSob);
        DGRBP::Exec(BrSob, SetOff, UEdGraphSchema_K2::PN_Else);

        // Sobering active: bFamSoberingActive = true; FamSoberAccumulator += (RatePct/100) * float(FamAlcoholMax) * EffectiveSoberDt
        UK2Node_VariableSet* SetOn = DGRBP::AddVarSet(G, TEXT("bFamSoberingActive"), 4180, 0);
        SetOn->FindPin(TEXT("bFamSoberingActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrSob, SetOn, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetFMax = DGRBP::AddVarGet(G, TEXT("FamAlcoholMax"), 4200, 160, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetFMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FMaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 4420, 160);
        DGRBP::Connect(GetFMax->FindPin(TEXT("FamAlcoholMax")), FMaxF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RateFrac = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 4420, 260);
        DGRBP::Connect(CallRuleCfg->FindPin(TEXT("FamIdleSoberRatePctPerSec")), RateFrac->FindPin(TEXT("A")));
        RateFrac->FindPin(TEXT("B"))->DefaultValue = TEXT("100.0");
        UK2Node_CallFunction* MulRate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 4600, 160);
        DGRBP::Connect(FMaxF->GetReturnValuePin(), MulRate->FindPin(TEXT("A")));
        DGRBP::Connect(RateFrac->GetReturnValuePin(), MulRate->FindPin(TEXT("B")));
        UK2Node_CallFunction* MulDt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 4780, 160);
        DGRBP::Connect(MulRate->GetReturnValuePin(), MulDt->FindPin(TEXT("A")));
        DGRBP::Connect(EffDt->GetReturnValuePin(), MulDt->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetAcc = DGRBP::AddVarGet(G, TEXT("FamSoberAccumulator"), 4780, 260);
        UK2Node_CallFunction* AddAcc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4980, 180);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), AddAcc->FindPin(TEXT("A")));
        DGRBP::Connect(MulDt->GetReturnValuePin(), AddAcc->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetAcc = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 5160, 0);
        DGRBP::Connect(AddAcc->GetReturnValuePin(), SetAcc->FindPin(TEXT("FamSoberAccumulator")));
        DGRBP::Exec(SetOn, SetAcc);

        // If FamSoberAccumulator >= 1.0 -> L_Drop = Floor(Acc), Acc -= float(L_Drop), FamCurrentAlcohol = Max(0, FamCurrentAlcohol - L_Drop), BumpTableStateRevision()
        UK2Node_CallFunction* Ge1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 5400, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), Ge1->FindPin(TEXT("A")));
        Ge1->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        UK2Node_IfThenElse* BrDrop = DGRBP::AddBranch(G, 5580, 0);
        DGRBP::Exec(SetAcc, BrDrop);
        DGRBP::Connect(Ge1->GetReturnValuePin(), BrDrop->GetConditionPin());

        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 5800, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), Flr->FindPin(TEXT("A")));
        UK2Node_VariableSet* SetDrop = DGRBP::AddLocalVarSet(G, G, TEXT("L_Drop"), 5980, 0);
        DGRBP::Connect(Flr->GetReturnValuePin(), SetDrop->FindPin(TEXT("L_Drop")));
        DGRBP::Exec(BrDrop, SetDrop, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetDrop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Drop"), 6160, 160);
        UK2Node_CallFunction* DropF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 6320, 160);
        DGRBP::Connect(GetDrop->FindPin(TEXT("L_Drop")), DropF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RemAcc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 6500, 160);
        DGRBP::Connect(GetAcc->FindPin(TEXT("FamSoberAccumulator")), RemAcc->FindPin(TEXT("A")));
        DGRBP::Connect(DropF->GetReturnValuePin(), RemAcc->FindPin(TEXT("B")));
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(G, TEXT("FamSoberAccumulator"), 6700, 0);
        DGRBP::Connect(RemAcc->GetReturnValuePin(), SetRem->FindPin(TEXT("FamSoberAccumulator")));
        DGRBP::Exec(SetDrop, SetRem);

        UK2Node_CallFunction* SubAlc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 6940, 160);
        DGRBP::Connect(GetFamAlc->FindPin(TEXT("FamCurrentAlcohol")), SubAlc->FindPin(TEXT("A")));
        DGRBP::Connect(GetDrop->FindPin(TEXT("L_Drop")), SubAlc->FindPin(TEXT("B")));
        UK2Node_CallFunction* Clamp0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 7120, 160);
        DGRBP::Connect(SubAlc->GetReturnValuePin(), Clamp0->FindPin(TEXT("A")));
        Clamp0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_VariableSet* SetFAlc = DGRBP::AddVarSet(G, TEXT("FamCurrentAlcohol"), 7300, 0, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetFAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(Clamp0->GetReturnValuePin(), SetFAlc->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Exec(SetRem, SetFAlc);

        UK2Node_CallFunction* Bump = DGRBP::AddCall(G, CoreClass, TEXT("BumpTableStateRevision"), 7600, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), Bump->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetFAlc, Bump);

        UK2Node_CallFunction* SyncScrSob = DGRBP::AddSelfCall(G, TEXT("SyncDiegeticScreenState"), 7720, -140);
        DGRBP::Exec(Bump, SyncScrSob);

        // Update Jukebox BGM alcohol phase if Fam sobered below a threshold during idle
        DGRPlayerProgressSSOT::WireUpdateJukeboxAlcoholPhase(
            G, JukeboxCtrlClass, Clamp0->GetReturnValuePin(), GetFMax->FindPin(TEXT("FamAlcoholMax")), 7820, 0, SyncScrSob);
    }

    // 4c. TrySpawnOrQueueCursedSoul() -> int32 AssignedSpot (-1 if queued)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("TrySpawnOrQueueCursedSoul"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Spot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutSpot = Res->CreateUserDefinedPin(TEXT("AssignedSpot"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Spot"), 2380, 120)->FindPin(TEXT("L_Spot")), OutSpot);

        // Delegate directly to SoulAndRabbitManager when present (single source of truth, avoids 8-spot split-brain)
        UK2Node_VariableGet* GetSMCS = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 120, -240);
        UK2Node_CallFunction* ValSMCS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 280, -240);
        DGRBP::Connect(GetSMCS->FindPin(TEXT("SoulAndRabbitManager")), ValSMCS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMCS = DGRBP::AddBranch(G, 320, 0);
        DGRBP::Exec(Entry, BrSMCS);
        DGRBP::Connect(ValSMCS->GetReturnValuePin(), BrSMCS->GetConditionPin());

        UK2Node_CallFunction* CallSMCS = DGRBP::AddCall(G, SoulMgrClass, TEXT("SpawnOrQueueCursedSoul"), 520, -240);
        DGRBP::Connect(GetSMCS->FindPin(TEXT("SoulAndRabbitManager")), CallSMCS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetSMSpot = DGRBP::AddLocalVarSet(G, G, TEXT("L_Spot"), 840, -240);
        DGRBP::Connect(CallSMCS->FindPin(TEXT("AssignedSpot")), SetSMSpot->FindPin(TEXT("L_Spot")));
        DGRBP::Exec(BrSMCS, CallSMCS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMCS, SetSMSpot);
        DGRBP::Exec(SetSMSpot, Res);

        // Legacy bare-GM fallback (when SoulAndRabbitManager is null): Loop L_Idx = 0..7 to find first free spot
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 200, 120);
        UK2Node_CallFunction* Lt8 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 360, 120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt8->FindPin(TEXT("A")));
        Lt8->FindPin(TEXT("B"))->DefaultValue = TEXT("8");

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(BrSMCS, BrLoop, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(Lt8->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_VariableGet* GetSpots = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 720, 160);
        UK2Node_CallArrayFunction* Cont = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 960, 160);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), Cont->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Cont->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrUsed = DGRBP::AddBranch(G, 1180, -40);
        DGRBP::Exec(BrLoop, BrUsed, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Cont->GetReturnValuePin(), BrUsed->GetConditionPin());

        // Used -> L_Idx++ -> back to BrLoop
        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1380, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1560, 80);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrUsed, SetIdx, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetIdx, BrLoop);

        // Free spot found! Add L_Idx to SpawnedCursedSoulSpots, add DA_Soul_Unique_Ice01..03 to SpawnedCursedSoulIDs, CursedSoulSpawnCount++
        UK2Node_VariableSet* SetLSpot = DGRBP::AddLocalVarSet(G, G, TEXT("L_Spot"), 1420, -160);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), SetLSpot->FindPin(TEXT("L_Spot")));
        DGRBP::Exec(BrUsed, SetLSpot, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* AddSpot = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1660, -160);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), AddSpot->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), AddSpot->FindPin(TEXT("NewItem")));
        DGRBP::Exec(SetLSpot, AddSpot);

        // Build soul ID: "DA_Soul_Unique_Ice0" + ((CursedSoulSpawnCount % 3) + 1)
        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("CursedSoulSpawnCount"), 1660, -320);
        UK2Node_CallFunction* Mod3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 1860, -320);
        DGRBP::Connect(GetCnt->FindPin(TEXT("CursedSoulSpawnCount")), Mod3->FindPin(TEXT("A")));
        Mod3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* Tier = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2020, -320);
        DGRBP::Connect(Mod3->GetReturnValuePin(), Tier->FindPin(TEXT("A")));
        Tier->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* TierStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 2180, -320);
        DGRBP::Connect(Tier->GetReturnValuePin(), TierStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* SoulId = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2340, -320);
        SoulId->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_Soul_Unique_Ice0");
        DGRBP::Connect(TierStr->GetReturnValuePin(), SoulId->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetIds = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 1920, -40);
        UK2Node_CallArrayFunction* AddId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1940, -160);
        DGRBP::Connect(GetIds->FindPin(TEXT("SpawnedCursedSoulIDs")), AddId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SoulId->GetReturnValuePin(), AddId->FindPin(TEXT("NewItem")));
        DGRBP::Exec(AddSpot, AddId);

        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2140, -40);
        DGRBP::Connect(GetCnt->FindPin(TEXT("CursedSoulSpawnCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("CursedSoulSpawnCount"), 2260, -160);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("CursedSoulSpawnCount")));
        DGRBP::Exec(AddId, SetCnt);
        DGRBP::Exec(SetCnt, Res);

        // All 8 spots full -> PendingCursedSoulQueue++ -> return -1
        UK2Node_VariableGet* GetQ = DGRBP::AddVarGet(G, TEXT("PendingCursedSoulQueue"), 760, 320);
        UK2Node_CallFunction* IncQ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 980, 320);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), IncQ->FindPin(TEXT("A")));
        IncQ->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetQ = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 1180, 260);
        DGRBP::Connect(IncQ->GetReturnValuePin(), SetQ->FindPin(TEXT("PendingCursedSoulQueue")));
        DGRBP::Exec(BrLoop, SetQ, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetQ, Res);
    }

    // 4d. FreeCursedSoulSpot(SpotIndex: int32): removes SpotIndex and pops PendingCursedSoulQueue if > 0
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("FreeCursedSoulSpot"), Entry);
        UEdGraphPin* InSpot = Entry->CreateUserDefinedPin(TEXT("SpotIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetSpots = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 200, 120);
        UK2Node_CallArrayFunction* FindIdx = DGRBP::AddArrayCall(G, TEXT("Array_Find"), 440, 120);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), FindIdx->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InSpot, FindIdx->FindPin(TEXT("ItemToFind")));

        UK2Node_CallFunction* Ge0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 680, 120);
        DGRBP::Connect(FindIdx->GetReturnValuePin(), Ge0->FindPin(TEXT("A")));
        Ge0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 860, 0);
        DGRBP::Exec(Entry, BrFound);
        DGRBP::Connect(Ge0->GetReturnValuePin(), BrFound->GetConditionPin());

        UK2Node_CallArrayFunction* RemSpot = DGRBP::AddArrayCall(G, TEXT("Array_Remove"), 1100, 0);
        DGRBP::Connect(GetSpots->FindPin(TEXT("SpawnedCursedSoulSpots")), RemSpot->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(FindIdx->GetReturnValuePin(), RemSpot->FindPin(TEXT("IndexToRemove")));

        UK2Node_VariableGet* GetIds = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 1140, 140);
        UK2Node_CallArrayFunction* RemId = DGRBP::AddArrayCall(G, TEXT("Array_Remove"), 1380, 0);
        DGRBP::Connect(GetIds->FindPin(TEXT("SpawnedCursedSoulIDs")), RemId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(FindIdx->GetReturnValuePin(), RemId->FindPin(TEXT("IndexToRemove")));

        UK2Node_VariableGet* GetQ = DGRBP::AddVarGet(G, TEXT("PendingCursedSoulQueue"), 1600, 140);
        UK2Node_CallFunction* QGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1820, 140);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), QGt0->FindPin(TEXT("A")));
        QGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrQ = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Connect(QGt0->GetReturnValuePin(), BrQ->GetConditionPin());

        UK2Node_CallFunction* DecQ = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 2200, 140);
        DGRBP::Connect(GetQ->FindPin(TEXT("PendingCursedSoulQueue")), DecQ->FindPin(TEXT("A")));
        DecQ->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetQ = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 2380, 0);
        DGRBP::Connect(DecQ->GetReturnValuePin(), SetQ->FindPin(TEXT("PendingCursedSoulQueue")));

        UK2Node_CallFunction* SpawnNext = DGRBP::AddSelfCall(G, TEXT("TrySpawnOrQueueCursedSoul"), 2680, 0);

        DGRBP::Exec(BrFound, RemSpot, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RemSpot, RemId);
        DGRBP::Exec(RemId, BrQ);
        DGRBP::Exec(BrQ, SetQ, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetQ, SpawnNext);
    }

    // 4e. CanPlayerActivateIronWill(PlayerKey: FString) -> bool bCanActivate
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CanPlayerActivateIronWill"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 220, 40);
        DGRBP::Connect(InKey, IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 240, 140);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 480, 140);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* LPGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 720, 140);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), LPGt0->FindPin(TEXT("A")));
        LPGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* HasLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 920, 120);
        DGRBP::Connect(FindLP->GetReturnValuePin(), HasLP->FindPin(TEXT("A")));
        DGRBP::Connect(LPGt0->GetReturnValuePin(), HasLP->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 240, 280);
        UK2Node_CallFunction* FindBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 480, 280);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), FindBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindBlk->FindPin(TEXT("Key")));
        UK2Node_CallFunction* IsBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 720, 280);
        DGRBP::Connect(FindBlk->GetReturnValuePin(), IsBlk->FindPin(TEXT("A")));
        DGRBP::Connect(FindBlk->FindPin(TEXT("Value")), IsBlk->FindPin(TEXT("B")));
        UK2Node_CallFunction* NotBlk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 920, 280);
        DGRBP::Connect(IsBlk->GetReturnValuePin(), NotBlk->FindPin(TEXT("A")));

        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1120, 80);
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(HasLP->GetReturnValuePin(), And1->FindPin(TEXT("B")));
        UK2Node_CallFunction* And2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, 120);
        DGRBP::Connect(And1->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(NotBlk->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1560, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(TEXT("bCanActivate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(And2->GetReturnValuePin(), OutCan);
        DGRBP::Exec(Entry, Res);
    }

    // 4f. CanPlayerSurrender(PlayerKey: FString) -> bool bCanSurrender
    //     Strictly: bInDGRGame && PlayerKey == CounterHolderPlayerId && !IsAllPlayersPassedOut()
    //               && ActivePlayerAtCounter == None && (WorldTime - CounterHolderFallTime) >= 10.0
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("CanPlayerSurrender"), Entry);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Can"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2400, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutCan = Res->CreateUserDefinedPin(TEXT("bCanSurrender"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Can"), 2180, 120)->FindPin(TEXT("L_Can")), OutCan);

        // Check bInDGRGame && PlayerKey != "" && PlayerKey == CounterHolderPlayerId && CounterHolderFallTime >= 0
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 120);
        UK2Node_VariableGet* GetHold = DGRBP::AddVarGet(G, TEXT("CounterHolderPlayerId"), 180, 180);
        UK2Node_CallFunction* EqHold = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 420, 160);
        DGRBP::Connect(InKey, EqHold->FindPin(TEXT("A")));
        DGRBP::Connect(GetHold->FindPin(TEXT("CounterHolderPlayerId")), EqHold->FindPin(TEXT("B")));
        UK2Node_CallFunction* NonEmpty = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("NotEqual_StrStr"), 420, 240);
        DGRBP::Connect(InKey, NonEmpty->FindPin(TEXT("A")));
        NonEmpty->FindPin(TEXT("B"))->DefaultValue = TEXT("");

        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 420, 320);
        DGRBP::Connect(InKey, IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 640, 140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(EqHold->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_CallFunction* A2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 820, 180);
        DGRBP::Connect(A1->GetReturnValuePin(), A2->FindPin(TEXT("A")));
        DGRBP::Connect(NonEmpty->GetReturnValuePin(), A2->FindPin(TEXT("B")));
        UK2Node_CallFunction* A3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 940, 240);
        DGRBP::Connect(A2->GetReturnValuePin(), A3->FindPin(TEXT("A")));
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), A3->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 1060, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A3->GetReturnValuePin(), Br1->GetConditionPin());
        DGRBP::Exec(Br1, Res, UEdGraphSchema_K2::PN_Else);

        // Check !IsAllPlayersPassedOut() (BlueprintPure)
        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(G, TEXT("IsAllPlayersPassedOut"), 1220, 140);
        UK2Node_IfThenElse* BrPO = DGRBP::AddBranch(G, 1480, 0);
        DGRBP::Exec(Br1, BrPO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), BrPO->GetConditionPin());
        DGRBP::Exec(BrPO, Res, UEdGraphSchema_K2::PN_Then); // AllPassedOut == true -> false!

        // Check ActivePlayerAtCounter == None (SeatController->SeatedCharacter not valid)
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 1500, 160);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1680, 160);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeat = DGRBP::AddBranch(G, 1860, 0);
        DGRBP::Exec(BrPO, BrSeat, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValSeat->GetReturnValuePin(), BrSeat->GetConditionPin());

        // Check time >= SurrenderDelaySec (live from DT_DGR_MainGameRule)
        UK2Node_CallFunction* CallSurrCfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 2020, 40);
        UK2Node_VariableGet* GetFallT = DGRBP::AddVarGet(G, TEXT("CounterHolderFallTime"), 1860, 280);
        UK2Node_CallFunction* FallGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 2080, 260);
        DGRBP::Connect(GetFallT->FindPin(TEXT("CounterHolderFallTime")), FallGe0->FindPin(TEXT("A")));
        FallGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 1860, 360);
        UK2Node_CallFunction* Elap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2080, 360);
        DGRBP::Connect(NowT->GetReturnValuePin(), Elap->FindPin(TEXT("A")));
        DGRBP::Connect(GetFallT->FindPin(TEXT("CounterHolderFallTime")), Elap->FindPin(TEXT("B")));
        UK2Node_CallFunction* Ge10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), 2260, 360);
        DGRBP::Connect(Elap->GetReturnValuePin(), Ge10->FindPin(TEXT("A")));
        DGRBP::Connect(CallSurrCfg->FindPin(TEXT("SurrenderDelaySec")), Ge10->FindPin(TEXT("B")));
        UK2Node_CallFunction* TimeOk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2440, 300);
        DGRBP::Connect(FallGe0->GetReturnValuePin(), TimeOk->FindPin(TEXT("A")));
        DGRBP::Connect(Ge10->GetReturnValuePin(), TimeOk->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetCanTime = DGRBP::AddLocalVarSet(G, G, TEXT("L_Can"), 2380, 40);
        DGRBP::Connect(TimeOk->GetReturnValuePin(), SetCanTime->FindPin(TEXT("L_Can")));
        DGRBP::Exec(CallSurrCfg, SetCanTime);

        // If SeatController valid -> check SeatedCharacter not valid before CallSurrCfg -> SetCanTime
        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 1860, -140, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2080, -140);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeated = DGRBP::AddBranch(G, 2120, -60);
        DGRBP::Connect(ValCh->GetReturnValuePin(), BrSeated->GetConditionPin());

        DGRBP::Exec(BrSeat, BrSeated, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrSeat, CallSurrCfg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrSeated, Res, UEdGraphSchema_K2::PN_Then); // Someone seated -> false
        DGRBP::Exec(BrSeated, CallSurrCfg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetCanTime, Res);
    }

    // 4g. WakeAllDownedInPlaceAt99(): wakes all DownedInGamePlayers in place at 99% (preserving DGRPlayerAlcoholMax)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("WakeAllDownedInPlaceAt99"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 180, 120);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 120);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 620, 200, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetArr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 880, 200);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 880, 120);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1080, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1260, 0);
        DGRBP::Exec(BrGS, BrLoop, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1480, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurChar = ArrGet->FindPin(TEXT("Item"));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1480, 320);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1680, 320);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetIdx, BrLoop);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1680, 160);
        DGRBP::Connect(CurChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1860, 0);
        DGRBP::Exec(BrLoop, BrC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, SetIdx, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2080, 160);
        DGRBP::Connect(CurChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* IsInD = DGRBP::AddSelfCall(G, TEXT("IsPlayerDownedInGame"), 2340, 160);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsInD->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrD = DGRBP::AddBranch(G, 2600, 0);
        DGRBP::Connect(IsInD->FindPin(TEXT("bIsDowned")), BrD->GetConditionPin());
        DGRBP::Exec(BrC, BrD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrD, SetIdx, UEdGraphSchema_K2::PN_Else);

        // Usable->SetCanUse(true) -> ChangeState(Walking) -> SyncDGRAlcohol(Max, Max, false)
        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 2800, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 2860, 0);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 3140, 0);
        DGRBP::Connect(CurChar, ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3360, 160, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 3440, 0);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());

        UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 3680, 160, IntoxClass);
        DGRBP::Connect(CastInt->GetCastResultPin(), GetMax->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Sync99 = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 3760, 0);
        DGRBP::Connect(CastInt->GetCastResultPin(), Sync99->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(GetMax->FindPin(TEXT("DGRPlayerAlcoholMax")), Sync99->FindPin(TEXT("AlcoholMax")));
        Sync99->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrD, SetCan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetCan, ChgWalk);
        DGRBP::Exec(ChgWalk, CastInt);
        DGRBP::Exec(CastInt, Sync99);
        DGRBP::Exec(Sync99, SetIdx);
        DGRBP::Exec(CastInt, SetIdx, UEdGraphSchema_K2::PN_CastFailed);

        // Clear DownedInGamePlayers, DownedFallSlotByKey, and per-player round penalty maps (SPEC.md §5.2: Victory, BustBoth, StopGame)
        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 1300, 500);
        UK2Node_CallArrayFunction* ClrDown = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1540, 460);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), ClrDown->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 1560, 560);
        UK2Node_CallFunction* ClrSlots = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1820, 460);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), ClrSlots->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetBlkM = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 1840, 560);
        UK2Node_CallFunction* ClrBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2100, 460);
        DGRBP::Connect(GetBlkM->FindPin(TEXT("PlayerIronWillBlockedByKey")), ClrBlk->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetIceM = DGRBP::AddVarGet(G, TEXT("PlayerIcepickCountByKey"), 2120, 560);
        UK2Node_CallFunction* ClrIce = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2380, 460);
        DGRBP::Connect(GetIceM->FindPin(TEXT("PlayerIcepickCountByKey")), ClrIce->FindPin(TEXT("TargetMap")));

        UK2Node_VariableGet* GetPenM = DGRBP::AddVarGet(G, TEXT("PlayerRoundAlcPenaltyByKey"), 2400, 560);
        UK2Node_CallFunction* ClrPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2660, 460);
        DGRBP::Connect(GetPenM->FindPin(TEXT("PlayerRoundAlcPenaltyByKey")), ClrPen->FindPin(TEXT("TargetMap")));

        DGRBP::Exec(BrLoop, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrGS, ClrDown, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrDown, ClrSlots);
        DGRBP::Exec(ClrSlots, ClrBlk);
        DGRBP::Exec(ClrBlk, ClrIce);
        // Preserve PlayerRoundAlcPenaltyByKey across rounds in the same run (Cool Off is run-permanent, snap12 Item 3)
        (void)ClrPen;
    }

    // 4g-2. GetPlayerCurrentLP(PlayerKey: FString) -> int32 CurrentLP (pure helper for HUD)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("GetPlayerCurrentLP"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InKey = Entry->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 200, 140);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 440, 140);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InKey, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* SelLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 720, 140);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), SelLP->FindPin(TEXT("A")));
        SelLP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        DGRBP::Connect(FindLP->GetReturnValuePin(), SelLP->FindPin(TEXT("bPickA")));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 980, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutLP = Res->CreateUserDefinedPin(TEXT("CurrentLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(SelLP->GetReturnValuePin(), OutLP);
        DGRBP::Exec(Entry, Res);
    }

    // 4h. Server_HandleActivateIronWill(RequesterPS: APlayerState*) -> bool bActivated
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleActivateIronWill"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 4200, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bActivated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 3980, 120)->FindPin(TEXT("L_Ok")), OutOk);

        // Resolve pawn via RequesterPS->GetPawn() -> Cast<APlayerCharacter>
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPawn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 540, 140, APlayerState::StaticClass());
        DGRBP::Connect(InPS, GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 740, 0);
        DGRBP::Connect(GetPawn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(BrPS, CastCh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastCh, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 1020, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* KeyLenIW = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 1200, 140);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), KeyLenIW->FindPin(TEXT("S")));
        UK2Node_CallFunction* KeyValidIW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1340, 140);
        DGRBP::Connect(KeyLenIW->GetReturnValuePin(), KeyValidIW->FindPin(TEXT("A")));
        KeyValidIW->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrKeyIW = DGRBP::AddBranch(G, 1200, 0);
        DGRBP::Connect(KeyValidIW->GetReturnValuePin(), BrKeyIW->GetConditionPin());
        UK2Node_VariableSet* SetKey = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1380, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetKey->FindPin(TEXT("L_Key")));

        UK2Node_CallFunction* CanIW = DGRBP::AddSelfCall(G, TEXT("CanPlayerActivateIronWill"), 1600, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanIW->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1840, 0);
        DGRBP::Connect(CanIW->FindPin(TEXT("bCanActivate")), BrCan->GetConditionPin());
        DGRBP::Exec(CastCh, BrKeyIW);
        DGRBP::Exec(BrKeyIW, SetKey, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrKeyIW, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetKey, CanIW);
        DGRBP::Exec(CanIW, BrCan);
        DGRBP::Exec(BrCan, Res, UEdGraphSchema_K2::PN_Else);

        // Valid! CancelWipeCountdown -> remove from DownedInGamePlayers & DownedFallSlotByKey -> LP -= 1
        UEdGraphPin* KeyPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 2040, 180)->FindPin(TEXT("L_Key"));
        UK2Node_CallFunction* CancelW = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 2060, 0);

        UK2Node_VariableGet* GetDown = DGRBP::AddVarGet(G, TEXT("DownedInGamePlayers"), 2280, 180);
        UK2Node_CallArrayFunction* RemD = DGRBP::AddArrayCall(G, TEXT("Array_RemoveItem"), 2340, 0);
        DGRBP::Connect(GetDown->FindPin(TEXT("DownedInGamePlayers")), RemD->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(KeyPin, RemD->FindPin(TEXT("Item")));

        UK2Node_VariableGet* GetSlots = DGRBP::AddVarGet(G, TEXT("DownedFallSlotByKey"), 2540, 180);
        UK2Node_CallFunction* RemS = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 2620, 0);
        DGRBP::Connect(GetSlots->FindPin(TEXT("DownedFallSlotByKey")), RemS->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, RemS->FindPin(TEXT("Key")));

        // If revived player was CounterHolderPlayerId, reset CounterHolderFallTime = -1.0 (no stale surrender eligibility)
        UK2Node_VariableGet* GetHold = DGRBP::AddVarGet(G, TEXT("CounterHolderPlayerId"), 2620, -200);
        UK2Node_CallFunction* EqHold = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 2840, -200);
        DGRBP::Connect(KeyPin, EqHold->FindPin(TEXT("A")));
        DGRBP::Connect(GetHold->FindPin(TEXT("CounterHolderPlayerId")), EqHold->FindPin(TEXT("B")));
        UK2Node_VariableGet* GetCurFT = DGRBP::AddVarGet(G, TEXT("CounterHolderFallTime"), 2840, -120);
        UK2Node_CallFunction* SelFT = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 3060, -160);
        SelFT->FindPin(TEXT("A"))->DefaultValue = TEXT("-1.0");
        DGRBP::Connect(GetCurFT->FindPin(TEXT("CounterHolderFallTime")), SelFT->FindPin(TEXT("B")));
        DGRBP::Connect(EqHold->GetReturnValuePin(), SelFT->FindPin(TEXT("bPickA")));
        UK2Node_VariableSet* SetFT = DGRBP::AddVarSet(G, TEXT("CounterHolderFallTime"), 2760, -80);
        DGRBP::Connect(SelFT->GetReturnValuePin(), SetFT->FindPin(TEXT("CounterHolderFallTime")));

        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 2820, 200);
        UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 3040, 200);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, FindLP->FindPin(TEXT("Key")));
        UK2Node_CallFunction* DecLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 3240, 200);
        DGRBP::Connect(FindLP->FindPin(TEXT("Value")), DecLP->FindPin(TEXT("A")));
        DecLP->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* ClampLP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 3400, 200);
        DGRBP::Connect(DecLP->GetReturnValuePin(), ClampLP->FindPin(TEXT("A")));
        ClampLP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* SetLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2900, 0);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), SetLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(KeyPin, SetLP->FindPin(TEXT("Key")));
        DGRBP::Connect(ClampLP->GetReturnValuePin(), SetLP->FindPin(TEXT("Value")));

        // ClearIntoxication() + UsableComponent->SetCanUse(true) (both null-guarded) + WakeInBed=false + ChangeState(Walking)
        UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 3080, 180, APlayerCharacter::StaticClass());
        DGRBP::Connect(CastCh->GetCastResultPin(), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValInt = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3240, 180);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ValInt->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrInt = DGRBP::AddBranch(G, 3140, 0);
        DGRBP::Connect(ValInt->GetReturnValuePin(), BrInt->GetConditionPin());
        UK2Node_CallFunction* ClrInt = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("ClearIntoxication"), 3380, -80);
        DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), ClrInt->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(G, TEXT("UsableComponent"), 3540, 180, APlayerCharacter::StaticClass());
        DGRBP::Connect(CastCh->GetCastResultPin(), GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValUs = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3700, 180);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), ValUs->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrUs = DGRBP::AddBranch(G, 3620, 0);
        DGRBP::Connect(ValUs->GetReturnValuePin(), BrUs->GetConditionPin());
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(G, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 3860, -80);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 4080, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

        // Immediately spawn (or queue) 1 Cursed Soul in Abyss Bar + sync BattleCore->PlayerCurrentAlcohol = 0 ONLY if this player is active at the counter
        UK2Node_CallFunction* SpawnCS = DGRBP::AddSelfCall(G, TEXT("TrySpawnOrQueueCursedSoul"), 4320, -80);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 4320, 160);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4500, 160);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 4680, -80);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* GetBCKey = DGRBP::AddVarGet(G, TEXT("ActivePlayerKey"), 4680, 160, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetBCKey->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqKey = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 4880, 160);
        DGRBP::Connect(GetBCKey->FindPin(TEXT("ActivePlayerKey")), EqKey->FindPin(TEXT("A")));
        DGRBP::Connect(KeyPin, EqKey->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrSameActive = DGRBP::AddBranch(G, 4920, -80);
        DGRBP::Connect(EqKey->GetReturnValuePin(), BrSameActive->GetConditionPin());

        UK2Node_VariableSet* SetBCAlc0 = DGRBP::AddVarSet(G, TEXT("PlayerCurrentAlcohol"), 5160, -140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), SetBCAlc0->FindPin(UEdGraphSchema_K2::PN_Self));
        SetBCAlc0->FindPin(TEXT("PlayerCurrentAlcohol"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetIWC = DGRBP::AddVarGet(G, TEXT("IronWillActivationCount"), 5200, -280);
        UK2Node_CallFunction* IncIWC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5400, -280);
        DGRBP::Connect(GetIWC->FindPin(TEXT("IronWillActivationCount")), IncIWC->FindPin(TEXT("A")));
        IncIWC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIWC = DGRBP::AddVarSet(G, TEXT("IronWillActivationCount"), 5480, -80);
        DGRBP::Connect(IncIWC->GetReturnValuePin(), SetIWC->FindPin(TEXT("IronWillActivationCount")));

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 5760, -80);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(BrCan, CancelW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CancelW, RemD);
        DGRBP::Exec(RemD, RemS);
        DGRBP::Exec(RemS, SetFT);
        DGRBP::Exec(SetFT, SetLP);
        DGRBP::Exec(SetLP, BrInt);
        DGRBP::Exec(BrInt, ClrInt, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrInt, BrUs);
        DGRBP::Exec(BrInt, BrUs, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrUs, SetCan, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetCan, ChgWalk);
        DGRBP::Exec(BrUs, ChgWalk, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ChgWalk, SpawnCS);
        DGRBP::Exec(SpawnCS, BrBC);
        DGRBP::Exec(BrBC, BrSameActive, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrSameActive, SetBCAlc0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBCAlc0, SetIWC);
        DGRBP::Exec(BrSameActive, SetIWC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrBC, SetIWC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIWC, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4i. Server_HandleSurrender(RequesterPS: APlayerState*) -> bool bSurrendered
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleSurrender"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2400, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bSurrendered"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 2180, 120)->FindPin(TEXT("L_Ok")), OutOk);

        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPS = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrPS);
        DGRBP::Connect(ValPS->GetReturnValuePin(), BrPS->GetConditionPin());
        DGRBP::Exec(BrPS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetPawn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 540, 140, APlayerState::StaticClass());
        DGRBP::Connect(InPS, GetPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 740, 0);
        DGRBP::Connect(GetPawn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(BrPS, CastCh, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastCh, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 1020, 0);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* KeyLenS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 1200, 140);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), KeyLenS->FindPin(TEXT("S")));
        UK2Node_CallFunction* KeyValidS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1340, 140);
        DGRBP::Connect(KeyLenS->GetReturnValuePin(), KeyValidS->FindPin(TEXT("A")));
        KeyValidS->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrKeyS = DGRBP::AddBranch(G, 1200, 0);
        DGRBP::Connect(KeyValidS->GetReturnValuePin(), BrKeyS->GetConditionPin());
        UK2Node_CallFunction* CanSur = DGRBP::AddSelfCall(G, TEXT("CanPlayerSurrender"), 1380, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanSur->FindPin(TEXT("PlayerKey")));
        UK2Node_IfThenElse* BrCan = DGRBP::AddBranch(G, 1640, 0);
        DGRBP::Connect(CanSur->FindPin(TEXT("bCanSurrender")), BrCan->GetConditionPin());
        DGRBP::Exec(CastCh, BrKeyS);
        DGRBP::Exec(BrKeyS, CanSur, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrKeyS, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CanSur, BrCan);
        DGRBP::Exec(BrCan, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SurrenderTriggerCount"), 1760, 140);
        UK2Node_CallFunction* IncSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1960, 140);
        DGRBP::Connect(GetSC->FindPin(TEXT("SurrenderTriggerCount")), IncSC->FindPin(TEXT("A")));
        IncSC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("SurrenderTriggerCount"), 1820, 0);
        DGRBP::Connect(IncSC->GetReturnValuePin(), SetSC->FindPin(TEXT("SurrenderTriggerCount")));

        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(G, TEXT("TriggerRunDefeat"), 2080, 0);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 2260, -80);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(BrCan, SetSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSC, CallDef);
        DGRBP::Exec(CallDef, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4j. ResetRunProgressPreserveMeta(): full run-vs-meta split (SPEC.md §7, AMENDMENT 1)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("ResetRunProgressPreserveMeta"), Entry, OutErr);
        if (!G) return false;

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_CurKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        // 1. Reset shared run fields on GM (L1 R1, bHardMode=false, bLustSoulUnlocked=false, bRabbitSpawned=false, Cursed Souls cleared)
        UK2Node_VariableSet* S1 = DGRBP::AddVarSet(G, TEXT("CurrentLevel"), 200, 0);
        S1->FindPin(TEXT("CurrentLevel"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* S2 = DGRBP::AddVarSet(G, TEXT("CurrentRound"), 420, 0);
        S2->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* S3 = DGRBP::AddVarSet(G, TEXT("LevelWinCount"), 640, 0);
        S3->FindPin(TEXT("LevelWinCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* S4 = DGRBP::AddVarSet(G, TEXT("bHardMode"), 860, 0);
        S4->FindPin(TEXT("bHardMode"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S5 = DGRBP::AddVarSet(G, TEXT("bLustSoulUnlocked"), 1080, 0);
        S5->FindPin(TEXT("bLustSoulUnlocked"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S6 = DGRBP::AddVarSet(G, TEXT("bRabbitSpawned"), 1300, 0);
        S6->FindPin(TEXT("bRabbitSpawned"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* S7 = DGRBP::AddVarSet(G, TEXT("PendingCursedSoulQueue"), 1520, 0);
        S7->FindPin(TEXT("PendingCursedSoulQueue"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* CallAct = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 1760, 0);

        UK2Node_VariableGet* GetCS = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulSpots"), 1800, 140);
        UK2Node_CallArrayFunction* ClrCS = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2020, 0);
        DGRBP::Connect(GetCS->FindPin(TEXT("SpawnedCursedSoulSpots")), ClrCS->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetCI = DGRBP::AddVarGet(G, TEXT("SpawnedCursedSoulIDs"), 2060, 140);
        UK2Node_CallArrayFunction* ClrCI = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 2280, 0);
        DGRBP::Connect(GetCI->FindPin(TEXT("SpawnedCursedSoulIDs")), ClrCI->FindPin(TEXT("TargetArray")));

        DGRBP::Exec(Entry, S1);
        DGRBP::Exec(S1, S2); DGRBP::Exec(S2, S3); DGRBP::Exec(S3, S4);
        DGRBP::Exec(S4, S5); DGRBP::Exec(S5, S6); DGRBP::Exec(S6, S7);
        DGRBP::Exec(S7, CallAct); DGRBP::Exec(CallAct, ClrCS); DGRBP::Exec(ClrCS, ClrCI);

        // 2. Reset DeckAndRules to starter drinks [10, 20] (clears Astarquila 120 & BoostedSpecialDrinkIDs)
        UK2Node_VariableGet* GetDeck = DGRBP::AddVarGet(G, TEXT("DeckAndRules"), 2520, 140);
        UK2Node_CallFunction* ValDeck = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2700, 140);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), ValDeck->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrDeck = DGRBP::AddBranch(G, 2880, 0);
        DGRBP::Connect(ValDeck->GetReturnValuePin(), BrDeck->GetConditionPin());

        // Also reset SoulAndRabbitManager (despawn all souls & Rabbit, clear run soul maps & queues)
        UK2Node_VariableGet* GetSMR = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 2280, -240);
        UK2Node_CallFunction* ValSMR = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2440, -240);
        DGRBP::Connect(GetSMR->FindPin(TEXT("SoulAndRabbitManager")), ValSMR->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMR = DGRBP::AddBranch(G, 2600, -240);
        DGRBP::Connect(ValSMR->GetReturnValuePin(), BrSMR->GetConditionPin());
        UK2Node_CallFunction* CallSMR = DGRBP::AddCall(G, SoulMgrClass, TEXT("ResetForNewRun"), 2820, -280);
        DGRBP::Connect(GetSMR->FindPin(TEXT("SoulAndRabbitManager")), CallSMR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(ClrCI, BrSMR);
        DGRBP::Exec(BrSMR, CallSMR, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMR, BrDeck);
        DGRBP::Exec(BrSMR, BrDeck, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ResetDeck = DGRBP::AddCall(G, DeckClass, TEXT("ResetToInitialDeck"), 3120, -60);
        DGRBP::Connect(GetDeck->FindPin(TEXT("DeckAndRules")), ResetDeck->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrDeck, ResetDeck, UEdGraphSchema_K2::PN_Then);

        // 3. Reset BattleCore run fields (Fam tricks, gauge, Astarquila, hand cards, penalties)
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 3340, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3520, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 3700, 0);
        DGRBP::Exec(ResetDeck, BrBC);
        DGRBP::Exec(BrDeck, BrBC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        auto SetBCVar = [&](const TCHAR* Name, const TCHAR* Def, int32 X) {
            UK2Node_VariableSet* N = DGRBP::AddVarSet(G, Name, X, -80, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), N->FindPin(UEdGraphSchema_K2::PN_Self));
            N->FindPin(Name)->DefaultValue = Def;
            return N;
        };
        UK2Node_VariableSet* BC1 = SetBCVar(TEXT("ActiveFamTrickA"), TEXT("0"), 3940);
        UK2Node_VariableSet* BC2 = SetBCVar(TEXT("ActiveFamTrickB"), TEXT("0"), 4160);
        UK2Node_VariableSet* BC3 = SetBCVar(TEXT("FamRuleGauge"), TEXT("0"), 4380);
        UK2Node_VariableSet* BC4 = SetBCVar(TEXT("FamRuleGaugeOverflow"), TEXT("0"), 4600);
        UK2Node_VariableSet* BC5 = SetBCVar(TEXT("bAstarquilaUnlocked"), TEXT("false"), 4820);

        UK2Node_CallFunction* CleanV = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 5160, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CleanV->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* BumpV = DGRBP::AddCall(G, CoreClass, TEXT("BumpTableStateRevision"), 5420, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), BumpV->FindPin(UEdGraphSchema_K2::PN_Self));

        DGRBP::Exec(BrBC, BC1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BC1, BC2); DGRBP::Exec(BC2, BC3); DGRBP::Exec(BC3, BC4);
        DGRBP::Exec(BC4, BC5); DGRBP::Exec(BC5, CleanV); DGRBP::Exec(CleanV, BumpV);

        // 4. Clear run-only per-player maps (preserving LiverXP, LiverLevel, HellCoins, HasPaidEntry!)
        auto ClearMapNode = [&](const TCHAR* MapName, int32 X, int32 Y) {
            UK2Node_VariableGet* GMVar = DGRBP::AddVarGet(G, MapName, X - 40, Y + 120);
            UK2Node_CallFunction* Clr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, Y);
            DGRBP::Connect(GMVar->FindPin(MapName), Clr->FindPin(TEXT("TargetMap")));
            return Clr;
        };
        UK2Node_CallFunction* CM1 = ClearMapNode(TEXT("PlayerRoundAlcPenaltyByKey"), 3960, 420);
        UK2Node_CallFunction* CM1b = ClearMapNode(TEXT("PlayerRunAlcPenaltyByKey"), 4100, 420);
        UK2Node_CallFunction* CM2 = ClearMapNode(TEXT("PlayerIcepickCountByKey"), 4240, 420);
        UK2Node_CallFunction* CM3 = ClearMapNode(TEXT("PlayerIronWillBlockedByKey"), 4520, 420);
        UK2Node_CallFunction* ClrPart = DGRBP::AddSelfCall(G, TEXT("ClearAllRoundParticipationFlags"), 4800, 420);
        UK2Node_CallFunction* CM6 = ClearMapNode(TEXT("PlayerActiveSoulsCountByKey"), 5360, 420);
        UK2Node_CallFunction* CM7 = ClearMapNode(TEXT("PlayerPendingSoulsCountByKey"), 5640, 420);
        UK2Node_CallFunction* CM8 = ClearMapNode(TEXT("PlayerCardRankByKey"), 5920, 420);
        UK2Node_CallFunction* CM9 = ClearMapNode(TEXT("PlayerHandCardsByKey"), 5920, 620);
        UK2Node_CallFunction* CM10 = ClearMapNode(TEXT("PlayerHandSealedByKey"), 6200, 620);
        UK2Node_CallFunction* CM11 = ClearMapNode(TEXT("PlayerHandRemainByKey"), 6480, 620);

        DGRBP::Exec(BumpV, CM1);
        DGRBP::Exec(BrBC, CM1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CM1, CM1b); DGRBP::Exec(CM1b, CM2); DGRBP::Exec(CM2, CM3); DGRBP::Exec(CM3, ClrPart);
        DGRBP::Exec(ClrPart, CM6); DGRBP::Exec(CM6, CM7); DGRBP::Exec(CM7, CM8);
        DGRBP::Exec(CM8, CM9); DGRBP::Exec(CM9, CM10); DGRBP::Exec(CM10, CM11);

        // 5. Loop PlayerLiverXPByKey keys: restore CurrentLP & base AlcoholMax from DT_DGR_PlayerLevelStatus via CalcLiverLevelFromXP
        UK2Node_VariableGet* GetXPMap = DGRBP::AddVarGet(G, TEXT("PlayerLiverXPByKey"), 6160, 560);
        UK2Node_CallFunction* MapKeys = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 6260, 420);
        DGRBP::Connect(GetXPMap->FindPin(TEXT("PlayerLiverXPByKey")), MapKeys->FindPin(TEXT("TargetMap")));
        UK2Node_VariableSet* SetKeys = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 6520, 420);
        DGRBP::Connect(MapKeys->FindPin(TEXT("Keys")), SetKeys->FindPin(TEXT("L_Keys")));
        DGRBP::Exec(CM11, MapKeys);
        DGRBP::Exec(MapKeys, SetKeys);

        UK2Node_VariableGet* GetKeys = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 6760, 560);
        UK2Node_CallArrayFunction* KeysLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 6960, 560);
        DGRBP::Connect(GetKeys->FindPin(TEXT("L_Keys")), KeysLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 6960, 480);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 7160, 500);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(KeysLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrK = DGRBP::AddBranch(G, 7340, 420);
        DGRBP::Exec(SetKeys, BrK);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrK->GetConditionPin());

        UK2Node_CallArrayFunction* GetK = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 7540, 560);
        DGRBP::Connect(GetKeys->FindPin(TEXT("L_Keys")), GetK->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), GetK->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetCurK = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurKey"), 7600, 420);
        DGRBP::Connect(GetK->FindPin(TEXT("Item")), SetCurK->FindPin(TEXT("L_CurKey")));
        DGRBP::Exec(BrK, SetCurK, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* CurK = DGRBP::AddLocalVarGet(G, G, TEXT("L_CurKey"), 7800, 580)->FindPin(TEXT("L_CurKey"));
        UK2Node_CallFunction* FindXP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 7960, 580);
        DGRBP::Connect(GetXPMap->FindPin(TEXT("PlayerLiverXPByKey")), FindXP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, FindXP->FindPin(TEXT("Key")));

        UK2Node_CallFunction* CallLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 7940, 420);
        DGRBP::Connect(FindXP->FindPin(TEXT("Value")), CallLv->FindPin(TEXT("TotalXP")));
        CallLv->FindPin(TEXT("bHardMode"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetCurK, CallLv);

        // Restore PlayerCurrentLPByKey[K] = LP, PlayerAlcoholMaxByKey[K] = AlcoholMax, PlayerLiverLevelByKey[K] = Level, PlayerCardRankByKey[K] = 1
        UK2Node_VariableGet* GetLPMap = DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 8260, 560);
        UK2Node_CallFunction* SetLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8300, 420);
        DGRBP::Connect(GetLPMap->FindPin(TEXT("PlayerCurrentLPByKey")), SetLP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetLP->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("LP")), SetLP->FindPin(TEXT("Value")));

        UK2Node_VariableGet* GetAMMap = DGRBP::AddVarGet(G, TEXT("PlayerAlcoholMaxByKey"), 8540, 560);
        UK2Node_CallFunction* SetAM = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8580, 420);
        DGRBP::Connect(GetAMMap->FindPin(TEXT("PlayerAlcoholMaxByKey")), SetAM->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetAM->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("AlcoholMax")), SetAM->FindPin(TEXT("Value")));

        UK2Node_VariableGet* GetLvMap = DGRBP::AddVarGet(G, TEXT("PlayerLiverLevelByKey"), 8820, 560);
        UK2Node_CallFunction* SetLv = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8860, 420);
        DGRBP::Connect(GetLvMap->FindPin(TEXT("PlayerLiverLevelByKey")), SetLv->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CurK, SetLv->FindPin(TEXT("Key")));
        DGRBP::Connect(CallLv->FindPin(TEXT("Level")), SetLv->FindPin(TEXT("Value")));

        // Reset composite card ranks CurK + ":1..10" -> 0 (0-based, matching DGRBuildPlayerProgressSSOT schema)
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_RkIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        UK2Node_VariableSet* ResetRkI = DGRBP::AddLocalVarSet(G, G, TEXT("L_RkIdx"), 9120, 420);
        ResetRkI->FindPin(TEXT("L_RkIdx"))->DefaultValue = TEXT("1");
        UK2Node_VariableGet* GetRkI = DGRBP::AddLocalVarGet(G, G, TEXT("L_RkIdx"), 9260, 560);
        UK2Node_CallFunction* RkLe10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_IntInt"), 9420, 560);
        DGRBP::Connect(GetRkI->FindPin(TEXT("L_RkIdx")), RkLe10->FindPin(TEXT("A")));
        RkLe10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        UK2Node_IfThenElse* BrRkL = DGRBP::AddBranch(G, 9580, 420);
        DGRBP::Connect(RkLe10->GetReturnValuePin(), BrRkL->GetConditionPin());

        UK2Node_CallFunction* SetRkZero = DGRBP::AddSelfCall(G, TEXT("SetPlayerSkillRank"), 9820, 380);
        DGRBP::Connect(CurK, SetRkZero->FindPin(TEXT("PlayerKey")));
        DGRBP::Connect(GetRkI->FindPin(TEXT("L_RkIdx")), SetRkZero->FindPin(TEXT("SkillID")));
        SetRkZero->FindPin(TEXT("Rank"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* IncRkI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 10040, 520);
        DGRBP::Connect(GetRkI->FindPin(TEXT("L_RkIdx")), IncRkI->FindPin(TEXT("A")));
        IncRkI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNextRkI = DGRBP::AddLocalVarSet(G, G, TEXT("L_RkIdx"), 10180, 380);
        DGRBP::Connect(IncRkI->GetReturnValuePin(), SetNextRkI->FindPin(TEXT("L_RkIdx")));
        DGRBP::Exec(BrRkL, SetRkZero, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRkZero, SetNextRkI);
        DGRBP::Exec(SetNextRkI, BrRkL);

        UK2Node_CallFunction* SyncBrReset = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 9820, 560);
        DGRBP::Connect(CurK, SyncBrReset->FindPin(TEXT("PlayerKey")));

        UK2Node_CallFunction* IncIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 10100, 680);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), IncIdx->FindPin(TEXT("A")));
        IncIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNextIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 10200, 560);
        DGRBP::Connect(IncIdx->GetReturnValuePin(), SetNextIdx->FindPin(TEXT("L_Idx")));

        DGRBP::Exec(CallLv, SetLP);
        DGRBP::Exec(SetLP, SetAM);
        DGRBP::Exec(SetAM, SetLv);
        DGRBP::Exec(SetLv, ResetRkI);
        DGRBP::Exec(ResetRkI, BrRkL);
        DGRBP::Exec(BrRkL, SyncBrReset, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SyncBrReset, SetNextIdx);
        DGRBP::Exec(SetNextIdx, BrK);

        // 6. Loop ActivePlayerCharacters: ensure L1 (0 XP) players get LP/AlcoholMax restored AND sync Intox->DGRPlayerAlcoholMax + non-combat clamp (SPEC.md §6.1, §7)
        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 7540, 1020);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7780, 1020);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 7960, 900);
        DGRBP::Exec(BrK, BrGS, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 8000, 1120, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetArr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 8260, 1120);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetPIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_PIdx"), 8260, 1020);
        UK2Node_CallFunction* LtP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 8460, 1040);
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), LtP->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LtP->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(G, 8640, 900);
        DGRBP::Exec(BrGS, BrP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(LtP->GetReturnValuePin(), BrP->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 8840, 1080);
        DGRBP::Connect(GetArr->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), ArrGet->FindPin(TEXT("Index")));
        UEdGraphPin* CurChar = ArrGet->FindPin(TEXT("Item"));

        UK2Node_CallFunction* IncP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 8840, 1260);
        DGRBP::Connect(GetPIdx->FindPin(TEXT("L_PIdx")), IncP->FindPin(TEXT("A")));
        IncP->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNextP = DGRBP::AddLocalVarSet(G, G, TEXT("L_PIdx"), 9040, 1260);
        DGRBP::Connect(IncP->GetReturnValuePin(), SetNextP->FindPin(TEXT("L_PIdx")));
        DGRBP::Exec(SetNextP, BrP);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 9060, 1080);
        DGRBP::Connect(CurChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 9240, 900);
        DGRBP::Exec(BrP, BrC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, SetNextP, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ResPK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 9460, 1080);
        DGRBP::Connect(CurChar, ResPK->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* FindAM = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 9720, 1080);
        DGRBP::Connect(GetAMMap->FindPin(TEXT("PlayerAlcoholMaxByKey")), FindAM->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResPK->FindPin(TEXT("PlayerKey")), FindAM->FindPin(TEXT("Key")));

        // BaseMax = found ? Value : DT_DGR_MainGameRule.BaseLevel1AlcoholMax
        UK2Node_CallFunction* CallDefCfg = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 9380, 740);
        UK2Node_CallFunction* SelBaseMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 9980, 1080);
        DGRBP::Connect(FindAM->FindPin(TEXT("Value")), SelBaseMax->FindPin(TEXT("A")));
        DGRBP::Connect(CallDefCfg->FindPin(TEXT("BaseLevel1AlcoholMax")), SelBaseMax->FindPin(TEXT("B")));
        DGRBP::Connect(FindAM->GetReturnValuePin(), SelBaseMax->FindPin(TEXT("bPickA")));

        // Pull true CurrentAlcohol using OLD Intox->DGRPlayerAlcoholMax BEFORE applying reduction to SelBaseMax (SPEC.md §6.1)
        UK2Node_VariableGet* GetIntP = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 9460, 960, APlayerCharacter::StaticClass());
        DGRBP::Connect(CurChar, GetIntP->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntP = DGRBP::AddCast(G, IntoxClass, 9680, 880);
        DGRBP::Connect(GetIntP->FindPin(TEXT("IntoxicationComponent")), CastIntP->GetCastSourcePin());
        UK2Node_VariableGet* GetOldMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 9880, 1000, IntoxClass);
        DGRBP::Connect(CastIntP->GetCastResultPin(), GetOldMax->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* PullAlc = DGRBP::AddSelfCall(G, TEXT("PullCurrentAlcoholFromDRG"), 9980, 880);
        DGRBP::Connect(CurChar, PullAlc->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(GetOldMax->FindPin(TEXT("DGRPlayerAlcoholMax")), PullAlc->FindPin(TEXT("AlcoholMax")));

        UK2Node_CallFunction* ApplyRed = DGRBP::AddSelfCall(G, TEXT("ApplyNonCombatAlcoholMaxReduction"), 10340, 880);
        DGRBP::Connect(CurChar, ApplyRed->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(PullAlc->FindPin(TEXT("CurrentAlcohol")), ApplyRed->FindPin(TEXT("CurrentAlcohol")));
        DGRBP::Connect(SelBaseMax->GetReturnValuePin(), ApplyRed->FindPin(TEXT("NewAlcoholMax")));

        DGRBP::Exec(BrC, CallDefCfg, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallDefCfg, CastIntP);
        DGRBP::Exec(CastIntP, PullAlc);
        DGRBP::Exec(PullAlc, ApplyRed);
        DGRBP::Exec(ApplyRed, SetNextP);
        DGRBP::Exec(CastIntP, SetNextP, UEdGraphSchema_K2::PN_CastFailed);
    }

    // 4k. Server_HandleStopGame(RequesterPS: APlayerState*) -> bool bStopped
    //     Allowed only for seated player. Resets CurrentRound=1, LevelWinCount=0 on current CurrentLevel
    //     (preserves CurrentLevel, bHardMode, spent LP, Cursed Souls), clears round penalties, wakes downed at 99%, EndRoundToSideA.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStopGame"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Ok"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 3600, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutOk = Res->CreateUserDefinedPin(TEXT("bStopped"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ok"), 3380, 120)->FindPin(TEXT("L_Ok")), OutOk);

        // Validate bInDGRGame && IsValid(SeatController) && IsValid(SeatedCharacter) && SeatedCharacter->GetPlayerState() == RequesterPS
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 140);
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 180, 200);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 200);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 160);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(ValSeat->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A1->GetReturnValuePin(), Br1->GetConditionPin());
        DGRBP::Exec(Br1, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 900, 160, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1120, 160);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 1300, 0);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), Br2->GetConditionPin());
        DGRBP::Exec(Br2, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetSeatedPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1480, 160, APawn::StaticClass());
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), GetSeatedPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1700, 160);
        DGRBP::Connect(GetSeatedPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), Br3->GetConditionPin());
        DGRBP::Exec(Br3, Res, UEdGraphSchema_K2::PN_Else);

        // Authorized seated player! CancelWipeCountdown -> CurrentRound=1, LevelWinCount=0, clear round penalties -> WakeAllDownedInPlaceAt99 -> EndRoundToSideA
        UK2Node_CallFunction* CancelW = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 2140, 0);
        UK2Node_VariableSet* SetR1 = DGRBP::AddVarSet(G, TEXT("CurrentRound"), 2380, 0);
        SetR1->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetW0 = DGRBP::AddVarSet(G, TEXT("LevelWinCount"), 2600, 0);
        SetW0->FindPin(TEXT("LevelWinCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetInG0 = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 2820, 0);
        SetInG0->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrH = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 3040, 0);
        ClrH->FindPin(TEXT("CounterHolderPlayerId"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* ClrAct = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 3300, 0);

        // Clear round penalties on GM & BattleCore (bIronWillBlockedByIcepick, IcepickUseCount, RoundAlcoholMaxPenalty, FamTricks)
        auto ClrMap = [&](const TCHAR* Name, int32 X, int32 Y) {
            UK2Node_VariableGet* MV = DGRBP::AddVarGet(G, Name, X - 40, Y + 120);
            UK2Node_CallFunction* Clr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, Y);
            DGRBP::Connect(MV->FindPin(Name), Clr->FindPin(TEXT("TargetMap")));
            return Clr;
        };
        UK2Node_CallFunction* CM1 = ClrMap(TEXT("PlayerIronWillBlockedByKey"), 2140, 420);
        UK2Node_CallFunction* CM2 = ClrMap(TEXT("PlayerIcepickCountByKey"), 2420, 420);
        // Clear round-scoped 0017 penalty; PlayerRunAlcPenaltyByKey (Cool Off 0003) is restored by RollbackAllParticipantsToRoundStart
        UK2Node_CallFunction* CM3 = ClrMap(TEXT("PlayerRoundAlcPenaltyByKey"), 2700, 420);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 2140, 740);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2320, 740);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2500, 680);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());
        auto SetBCVar = [&](const TCHAR* Name, const TCHAR* Def, int32 X) {
            UK2Node_VariableSet* N = DGRBP::AddVarSet(G, Name, X, 640, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), N->FindPin(UEdGraphSchema_K2::PN_Self));
            N->FindPin(Name)->DefaultValue = Def;
            return N;
        };
        UK2Node_VariableSet* SB4 = SetBCVar(TEXT("ActiveFamTrickA"), TEXT("0"), 3400);
        UK2Node_VariableSet* SB5 = SetBCVar(TEXT("ActiveFamTrickB"), TEXT("0"), 3620);
        UK2Node_VariableSet* SB6 = SetBCVar(TEXT("FamRuleGauge"), TEXT("0"), 3840);
        UK2Node_VariableSet* SB7 = SetBCVar(TEXT("FamRuleGaugeOverflow"), TEXT("0"), 4060);
        UK2Node_CallFunction* CleanBC = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 4300, 640);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CleanBC->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Wake99 = DGRBP::AddSelfCall(G, TEXT("WakeAllDownedInPlaceAt99"), 4600, 420);
        UK2Node_CallFunction* RollStop = DGRBP::AddSelfCall(G, TEXT("RollbackAllParticipantsToRoundStart"), 4740, 420);
        // Expire NextRound buffs on StopGame while preserving Cursed Souls in Abyss Bar (SPEC.md §7)
        UK2Node_VariableGet* GetSMSt = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 4760, 620);
        UK2Node_CallFunction* ValSMSt = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4900, 620);
        DGRBP::Connect(GetSMSt->FindPin(TEXT("SoulAndRabbitManager")), ValSMSt->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMSt = DGRBP::AddBranch(G, 4900, 420);
        DGRBP::Connect(ValSMSt->GetReturnValuePin(), BrSMSt->GetConditionPin());
        UK2Node_CallFunction* CallSMSt = DGRBP::AddCall(G, SoulMgrClass, TEXT("OnRoundEndedCleanup"), 5040, 560);
        DGRBP::Connect(GetSMSt->FindPin(TEXT("SoulAndRabbitManager")), CallSMSt->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EndSideA = DGRBP::AddSelfCall(G, TEXT("EndRoundToSideA"), 5200, 420);
        UK2Node_CallFunction* ClrSubs = DGRBP::AddSelfCall(G, TEXT("Multicast_ClearSubtitles"), 5300, 420);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("StopGameTriggerCount"), 5160, 560);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5360, 560);
        DGRBP::Connect(GetCnt->FindPin(TEXT("StopGameTriggerCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("StopGameTriggerCount"), 5440, 420);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("StopGameTriggerCount")));

        UK2Node_VariableSet* SetOk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ok"), 5700, 420);
        SetOk->FindPin(TEXT("L_Ok"))->DefaultValue = TEXT("true");

        DGRBP::Exec(Br3, CancelW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CancelW, SetR1);
        DGRBP::Exec(SetR1, SetW0);
        DGRBP::Exec(SetW0, SetInG0);
        DGRBP::Exec(SetInG0, ClrH);
        DGRBP::Exec(ClrH, ClrAct);
        DGRBP::Exec(ClrAct, CM1);
        DGRBP::Exec(CM1, CM2);
        DGRBP::Exec(CM2, CM3);
        DGRBP::Exec(CM3, BrBC);
        DGRBP::Exec(BrBC, SB4, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SB4, SB5); DGRBP::Exec(SB5, SB6); DGRBP::Exec(SB6, SB7);
        DGRBP::Exec(SB7, CleanBC);
        DGRBP::Exec(CleanBC, Wake99);
        DGRBP::Exec(BrBC, Wake99, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(Wake99, RollStop);
        DGRBP::Exec(RollStop, EndSideA);
        DGRBP::Exec(EndSideA, BrSMSt);
        DGRBP::Exec(BrSMSt, CallSMSt, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMSt, ClrSubs);
        DGRBP::Exec(BrSMSt, ClrSubs, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrSubs, SetCnt);
        DGRBP::Exec(SetCnt, SetOk);
        DGRBP::Exec(SetOk, Res);
    }

    // 4k-draw-1. Server_HandleDrawRestartRound(RequesterPS: APlayerState*) (Bug #5)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleDrawRestartRound"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 140);
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 180, 200);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 200);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 160);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(ValSeat->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A1->GetReturnValuePin(), Br1->GetConditionPin());

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 900, 160, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1120, 160);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 1300, 0);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), Br2->GetConditionPin());

        UK2Node_VariableGet* GetSeatedPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1480, 160, APawn::StaticClass());
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), GetSeatedPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1700, 160);
        DGRBP::Connect(GetSeatedPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), Br3->GetConditionPin());

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 2080, 160);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2240, 160);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2400, 0);
        DGRBP::Exec(Br3, BrBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* GetPh = DGRBP::AddVarGet(G, TEXT("BattlePhase"), 2560, 160, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetPh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Is13 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2720, 160);
        DGRBP::Connect(GetPh->FindPin(TEXT("BattlePhase")), Is13->FindPin(TEXT("A")));
        Is13->FindPin(TEXT("B"))->DefaultValue = TEXT("13");
        UK2Node_IfThenElse* Br13 = DGRBP::AddBranch(G, 2880, 0);
        DGRBP::Exec(BrBC, Br13, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Is13->GetReturnValuePin(), Br13->GetConditionPin());

        UK2Node_VariableSet* ClrOut = DGRBP::AddVarSet(G, TEXT("LastRoundOutcome"), 3100, 0, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ClrOut->FindPin(UEdGraphSchema_K2::PN_Self));
        ClrOut->FindPin(TEXT("LastRoundOutcome"))->DefaultValue = TEXT("0");
        UK2Node_VariableGet* GetFm = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), 3280, 160);
        UK2Node_CallFunction* ValFm = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3440, 160);
        DGRBP::Connect(GetFm->FindPin(TEXT("FemmeBillboard")), ValFm->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFm = DGRBP::AddBranch(G, 3580, 0);
        DGRBP::Connect(ValFm->GetReturnValuePin(), BrFm->GetConditionPin());
        UK2Node_CallFunction* CnlDef = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_CancelDefeatSequence"), 3780, -80);
        DGRBP::Connect(GetFm->FindPin(TEXT("FemmeBillboard")), CnlDef->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CallBoard = DGRBP::AddCall(G, CoreClass, TEXT("EnterPlayDrinkToBoard"), 4120, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallBoard->FindPin(UEdGraphSchema_K2::PN_Self));

        DGRBP::Exec(Br13, ClrOut, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrOut, BrFm);
        DGRBP::Exec(BrFm, CnlDef, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CnlDef, CallBoard);
        DGRBP::Exec(BrFm, CallBoard, UEdGraphSchema_K2::PN_Else);
    }

    // 4k-draw-2. Server_HandleDrawContinueLater(RequesterPS: APlayerState*) (Bug #5)
    // Exits to bar menu WITHOUT resetting CurrentRound to 1 or LevelWinCount to 0 and WITHOUT rolling back progress.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleDrawContinueLater"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(G, TEXT("bInDGRGame"), 180, 140);
        UK2Node_VariableGet* GetSeat = DGRBP::AddVarGet(G, TEXT("SeatController"), 180, 200);
        UK2Node_CallFunction* ValSeat = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 200);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), ValSeat->FindPin(TEXT("Object")));
        UK2Node_CallFunction* A1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 160);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), A1->FindPin(TEXT("A")));
        DGRBP::Connect(ValSeat->GetReturnValuePin(), A1->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, Br1);
        DGRBP::Connect(A1->GetReturnValuePin(), Br1->GetConditionPin());

        UK2Node_VariableGet* GetSeated = DGRBP::AddVarGet(G, TEXT("SeatedCharacter"), 900, 160, SeatClass);
        DGRBP::Connect(GetSeat->FindPin(TEXT("SeatController")), GetSeated->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValCh = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1120, 160);
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), ValCh->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 1300, 0);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValCh->GetReturnValuePin(), Br2->GetConditionPin());

        UK2Node_VariableGet* GetSeatedPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1480, 160, APawn::StaticClass());
        DGRBP::Connect(GetSeated->FindPin(TEXT("SeatedCharacter")), GetSeatedPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1700, 160);
        DGRBP::Connect(GetSeatedPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), Br3->GetConditionPin());

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 2080, 160);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2240, 160);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2400, 0);
        DGRBP::Exec(Br3, BrBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_VariableGet* GetPh = DGRBP::AddVarGet(G, TEXT("BattlePhase"), 2560, 160, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetPh->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* Is13 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 2720, 160);
        DGRBP::Connect(GetPh->FindPin(TEXT("BattlePhase")), Is13->FindPin(TEXT("A")));
        Is13->FindPin(TEXT("B"))->DefaultValue = TEXT("13");
        UK2Node_IfThenElse* Br13 = DGRBP::AddBranch(G, 2880, 0);
        DGRBP::Exec(BrBC, Br13, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Is13->GetReturnValuePin(), Br13->GetConditionPin());

        UK2Node_CallFunction* CancelW = DGRBP::AddSelfCall(G, TEXT("CancelWipeCountdown"), 3100, 0);
        UK2Node_VariableSet* SetInG0 = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 3340, 0);
        SetInG0->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrH = DGRBP::AddVarSet(G, TEXT("CounterHolderPlayerId"), 3560, 0);
        ClrH->FindPin(TEXT("CounterHolderPlayerId"))->DefaultValue = TEXT("");
        UK2Node_CallFunction* ClrAct = DGRBP::AddSelfCall(G, TEXT("NotifyCounterAction"), 3800, 0);

        auto ClrMap = [&](const TCHAR* Name, int32 X, int32 Y) {
            UK2Node_VariableGet* MV = DGRBP::AddVarGet(G, Name, X - 40, Y + 120);
            UK2Node_CallFunction* Clr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), X, Y);
            DGRBP::Connect(MV->FindPin(Name), Clr->FindPin(TEXT("TargetMap")));
            return Clr;
        };
        UK2Node_CallFunction* CM1 = ClrMap(TEXT("PlayerIronWillBlockedByKey"), 3100, 320);
        UK2Node_CallFunction* CM2 = ClrMap(TEXT("PlayerIcepickCountByKey"), 3380, 320);
        UK2Node_CallFunction* CM3 = ClrMap(TEXT("PlayerRoundAlcPenaltyByKey"), 3660, 320);

        auto SetBCVar = [&](const TCHAR* Name, const TCHAR* Def, int32 X) {
            UK2Node_VariableSet* N = DGRBP::AddVarSet(G, Name, X, 600, CoreClass);
            DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), N->FindPin(UEdGraphSchema_K2::PN_Self));
            N->FindPin(Name)->DefaultValue = Def;
            return N;
        };
        UK2Node_VariableSet* SB0 = SetBCVar(TEXT("BattlePhase"), TEXT("0"), 3100);
        UK2Node_VariableSet* SB1 = SetBCVar(TEXT("ActiveFamTrickA"), TEXT("0"), 3320);
        UK2Node_VariableSet* SB2 = SetBCVar(TEXT("ActiveFamTrickB"), TEXT("0"), 3540);
        UK2Node_VariableSet* SB3 = SetBCVar(TEXT("FamRuleGauge"), TEXT("0"), 3760);
        UK2Node_VariableSet* SB4 = SetBCVar(TEXT("FamRuleGaugeOverflow"), TEXT("0"), 3980);
        UK2Node_VariableSet* SB5 = SetBCVar(TEXT("LastRoundOutcome"), TEXT("0"), 4200);
        UK2Node_CallFunction* CleanBC = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 4440, 600);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CleanBC->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Wake99 = DGRBP::AddSelfCall(G, TEXT("WakeAllDownedInPlaceAt99"), 4720, 600);
        UK2Node_CallFunction* EndSideA = DGRBP::AddSelfCall(G, TEXT("EndRoundToSideA"), 5000, 600);
        UK2Node_VariableGet* GetSMD = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 5060, 760);
        UK2Node_CallFunction* ValSMD = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5180, 760);
        DGRBP::Connect(GetSMD->FindPin(TEXT("SoulAndRabbitManager")), ValSMD->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMD = DGRBP::AddBranch(G, 5140, 600);
        DGRBP::Connect(ValSMD->GetReturnValuePin(), BrSMD->GetConditionPin());
        UK2Node_CallFunction* CallSMD = DGRBP::AddCall(G, SoulMgrClass, TEXT("OnRoundEndedCleanup"), 5240, 480);
        DGRBP::Connect(GetSMD->FindPin(TEXT("SoulAndRabbitManager")), CallSMD->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ClrSubs = DGRBP::AddSelfCall(G, TEXT("Multicast_ClearSubtitles"), 5480, 600);

        DGRBP::Exec(Br13, CancelW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CancelW, SetInG0);
        DGRBP::Exec(SetInG0, ClrH);
        DGRBP::Exec(ClrH, ClrAct);
        DGRBP::Exec(ClrAct, CM1);
        DGRBP::Exec(CM1, CM2);
        DGRBP::Exec(CM2, CM3);
        DGRBP::Exec(CM3, SB0);
        DGRBP::Exec(SB0, SB1); DGRBP::Exec(SB1, SB2); DGRBP::Exec(SB2, SB3);
        DGRBP::Exec(SB3, SB4); DGRBP::Exec(SB4, SB5); DGRBP::Exec(SB5, CleanBC);
        DGRBP::Exec(CleanBC, Wake99);
        DGRBP::Exec(Wake99, EndSideA);
        DGRBP::Exec(EndSideA, BrSMD);
        DGRBP::Exec(BrSMD, CallSMD, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMD, ClrSubs);
        DGRBP::Exec(BrSMD, ClrSubs, UEdGraphSchema_K2::PN_Else);
    }
    // 4l. HandleThirdCoolOffSelfDestruct(TargetChar: APlayerCharacter*):
    //     Sets PlayerIronWillBlockedByKey[key] = true, PlayerIcepickCountByKey[key] = 3,
    //     calls BustPlayerInGame(TargetChar, key), plays Femme voice BATTLE_TRICK_COOLDOWN_030, increments ThirdCoolOffVoiceCount.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("HandleThirdCoolOffSelfDestruct"), Entry, OutErr);
        if (!G) return false;
        UEdGraphPin* InChar = DGRBP::RequirePin(Entry, TEXT("TargetChar"), OutErr);
        if (!InChar) return false;

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 180, 140);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 580, 0);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* KeyLenCO = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 720, 140);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), KeyLenCO->FindPin(TEXT("S")));
        UK2Node_CallFunction* KeyValidCO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 860, 140);
        DGRBP::Connect(KeyLenCO->GetReturnValuePin(), KeyValidCO->FindPin(TEXT("A")));
        KeyValidCO->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrKeyCO = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Connect(KeyValidCO->GetReturnValuePin(), BrKeyCO->GetConditionPin());
        UK2Node_CallFunction* LogUnregCO = DGRBP::AddPrint(
            G, TEXT("[DGR WARNING] HandleThirdCoolOffSelfDestruct: unregistered PlayerKey"), 920, -180, false);
        DGRBP::Exec(BrKeyCO, LogUnregCO, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetBlkMap = DGRBP::AddVarGet(G, TEXT("PlayerIronWillBlockedByKey"), 820, 140);
        UK2Node_CallFunction* SetBlk = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 880, 0);
        DGRBP::Connect(GetBlkMap->FindPin(TEXT("PlayerIronWillBlockedByKey")), SetBlk->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetBlk->FindPin(TEXT("Key")));
        SetBlk->FindPin(TEXT("Value"))->DefaultValue = TEXT("true");

        UK2Node_VariableGet* GetIceMap = DGRBP::AddVarGet(G, TEXT("PlayerIcepickCountByKey"), 1120, 140);
        UK2Node_CallFunction* SetIce = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1180, 0);
        DGRBP::Connect(GetIceMap->FindPin(TEXT("PlayerIcepickCountByKey")), SetIce->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), SetIce->FindPin(TEXT("Key")));
        SetIce->FindPin(TEXT("Value"))->DefaultValue = TEXT("3");

        UK2Node_CallFunction* CallBust = DGRBP::AddSelfCall(G, TEXT("BustPlayerInGame"), 1480, 0);
        DGRBP::Connect(InChar, CallBust->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CallBust->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableGet* GetVC = DGRBP::AddVarGet(G, TEXT("ThirdCoolOffVoiceCount"), 1760, 140);
        UK2Node_CallFunction* IncVC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1960, 140);
        DGRBP::Connect(GetVC->FindPin(TEXT("ThirdCoolOffVoiceCount")), IncVC->FindPin(TEXT("A")));
        IncVC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetVC = DGRBP::AddVarSet(G, TEXT("ThirdCoolOffVoiceCount"), 1820, 0);
        DGRBP::Connect(IncVC->GetReturnValuePin(), SetVC->FindPin(TEXT("ThirdCoolOffVoiceCount")));

        UK2Node_CallFunction* CallSpeak = DGRBP::AddSelfCall(G, TEXT("Multicast_FemmeSpeak"), 2120, 0);
        CallSpeak->FindPin(TEXT("LocRowName"))->DefaultValue = TEXT("BATTLE_TRICK_COOLDOWN_030");
        CallSpeak->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("DA_FamAnim_Idle_A_03");
        CallSpeak->FindPin(TEXT("Duration"))->DefaultValue = TEXT("3.5");

        DGRBP::Exec(BrC, BrKeyCO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrKeyCO, SetBlk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBlk, SetIce);
        DGRBP::Exec(SetIce, CallBust);
        DGRBP::Exec(CallBust, SetVC);
        DGRBP::Exec(SetVC, CallSpeak);
    }

    // 4m. HandleBustBothDraw(): clears all players' round penalties & wakes all downed players in place at 99% (SPEC.md §5.2 Step 2)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("HandleBustBothDraw"), Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* ClrPen = DGRBP::AddSelfCall(G, TEXT("ClearAllPlayersRoundPenalties"), 240, 0);
        UK2Node_CallFunction* Wake99 = DGRBP::AddSelfCall(G, TEXT("WakeAllDownedInPlaceAt99"), 560, 0);
        DGRBP::Exec(Entry, ClrPen);
        DGRBP::Exec(ClrPen, Wake99);
    }

    return true;
}

inline bool AddBarAndRoundFunctions(
    UBlueprint* GMBP, UClass* CounterClass, UClass* JukeboxCtrlClass, UClass* SeatCtrlClass,
    UClass* BridgeClass, UClass* FemmeClass, UClass* MathClass, UClass* CoreClass, UClass* IntoxClass, UClass* SoulMgrClass, FString& OutErr) {
    (void)OutErr;

    // 0. PullCurrentAlcoholFromDRG(TargetChar, AlcoholMax) -> int32 CurrentAlcohol (defined first so round/seat flows call it directly)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PullCurrentAlcoholFromDRG"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Alc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1180, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLAlc = DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc"), 960, 120);
        DGRBP::Connect(GetLAlc->FindPin(TEXT("L_Alc")), OutAlc);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());
        DGRBP::Exec(BrC, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetIntox = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 520, 120, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetIntox->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntox = DGRBP::AddCast(G, IntoxClass, 600, 0);
        DGRBP::Connect(GetIntox->FindPin(TEXT("IntoxicationComponent")), CastIntox->GetCastSourcePin());
        DGRBP::Exec(BrC, CastIntox, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastIntox, Res, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* CallCalc = DGRBP::AddCall(G, IntoxClass, TEXT("CalcSyncedCurrentAlcohol"), 840, 100);
        DGRBP::Connect(CastIntox->GetCastResultPin(), CallCalc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InMax, CallCalc->FindPin(TEXT("AlcoholMax")));

        UK2Node_VariableSet* SetLAlc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Alc"), 960, -40);
        DGRBP::Connect(CallCalc->FindPin(TEXT("CurrentAlcohol")), SetLAlc->FindPin(TEXT("L_Alc")));
        DGRBP::Exec(CastIntox, SetLAlc);
        DGRBP::Exec(SetLAlc, Res);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    // --- Session 5 Bar/Round functions (single-pass with BattleCore & bInDGRGame inline) ---
    // --- Function: Server_HandleStartOrContinueRequest(RequesterPS: APlayerState*, bRequestedHardMode: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStartOrContinueRequest"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(
            TEXT("bRequestedHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        // Concurrency guard: if bRoundActive -> return immediately
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bRoundActive"), 200, 120);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bRoundActive")), BrAct->GetConditionPin());

        // Entry payment gate (SPEC.md §8.3): require registered PlayerKey first to prevent PlayerName vs PlayerName_Guid SSOT split.
        UK2Node_CallFunction* FindRegK = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerKeysByState"), InPS, 420, -480);
        UK2Node_IfThenElse* BrRegK = DGRBP::AddBranch(G, 440, -240);
        DGRBP::Exec(BrAct, BrRegK, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(FindRegK->GetReturnValuePin(), BrRegK->GetConditionPin());

        UK2Node_CallFunction* PrintUnreg = DGRBP::AddPrint(
            G, TEXT("[DGR WARNING] Server_HandleStartOrContinueRequest blocked: PlayerKey not yet registered"), 460, -640, false);
        UK2Node_CallFunction* FindBrU = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerBridges"), InPS, 760, -760);
        UK2Node_CallFunction* ValBrU = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 940, -760);
        DGRBP::Connect(FindBrU->FindPin(TEXT("Value")), ValBrU->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasBrU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1100, -760);
        DGRBP::Connect(FindBrU->GetReturnValuePin(), HasBrU->FindPin(TEXT("A")));
        DGRBP::Connect(ValBrU->GetReturnValuePin(), HasBrU->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBrU = DGRBP::AddBranch(G, 760, -640);
        DGRBP::Connect(HasBrU->GetReturnValuePin(), BrBrU->GetConditionPin());
        UK2Node_CallFunction* NoticeUnreg = DGRBP::AddCall(G, BridgeClass, TEXT("Client_ShowBarMenuNotice"), 1020, -640);
        DGRBP::Connect(FindBrU->FindPin(TEXT("Value")), NoticeUnreg->FindPin(UEdGraphSchema_K2::PN_Self));
        NoticeUnreg->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Инициализация профиля, повторите попытку");
        DGRBP::Exec(BrRegK, PrintUnreg, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PrintUnreg, BrBrU);
        DGRBP::Exec(BrBrU, NoticeUnreg, UEdGraphSchema_K2::PN_Then);

        // If RequesterPS has a PlayerBridge and has not paid entry yet,
        // request Client_RequestEntryPayment(EntryCostCredits) and return without starting the round for free.
        UK2Node_CallFunction* EnsPay = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 640, -240);
        DGRBP::Connect(FindRegK->FindPin(TEXT("Value")), EnsPay->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(BrRegK, EnsPay, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetPaidMap = DGRBP::AddVarGet(G, TEXT("PlayerHasPaidEntryByKey"), 660, -100);
        UK2Node_CallFunction* FindPaid = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 840, -100);
        DGRBP::Connect(GetPaidMap->FindPin(TEXT("PlayerHasPaidEntryByKey")), FindPaid->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(FindRegK->FindPin(TEXT("Value")), FindPaid->FindPin(TEXT("Key")));
        UK2Node_CallFunction* IsPaid = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1020, -100);
        DGRBP::Connect(FindPaid->GetReturnValuePin(), IsPaid->FindPin(TEXT("A")));
        DGRBP::Connect(FindPaid->FindPin(TEXT("Value")), IsPaid->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrPaid = DGRBP::AddBranch(G, 840, -240);
        DGRBP::Exec(EnsPay, BrPaid);
        DGRBP::Connect(IsPaid->GetReturnValuePin(), BrPaid->GetConditionPin());

        UK2Node_VariableGet* GetBrMapP = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 940, -400);
        UK2Node_CallFunction* FindBrP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1120, -400);
        DGRBP::Connect(GetBrMapP->FindPin(TEXT("PlayerBridges")), FindBrP->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InPS, FindBrP->FindPin(TEXT("Key")));
        UK2Node_IfThenElse* BrBrP = DGRBP::AddBranch(G, 1140, -280);
        DGRBP::Exec(BrPaid, BrBrP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(FindBrP->GetReturnValuePin(), BrBrP->GetConditionPin());

        UK2Node_CallFunction* CfgEntry = DGRBP::AddCall(G, MathClass, TEXT("GetMainGameRuleConfig"), 1380, -340);
        UK2Node_VariableSet* SetPendPS = DGRBP::AddVarSet(G, TEXT("PendingStartRequesterPS"), 1380, -480);
        DGRBP::Connect(InPS, SetPendPS->FindPin(TEXT("PendingStartRequesterPS")));
        UK2Node_VariableSet* SetPendHard = DGRBP::AddVarSet(G, TEXT("bPendingStartHardMode"), 1540, -480);
        DGRBP::Connect(InHard, SetPendHard->FindPin(TEXT("bPendingStartHardMode")));
        UK2Node_CallFunction* CallReqPay = DGRBP::AddCall(G, BridgeClass, TEXT("Client_RequestEntryPayment"), 1680, -340);
        DGRBP::Connect(FindBrP->FindPin(TEXT("Value")), CallReqPay->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CfgEntry->FindPin(TEXT("EntryCostCredits")), CallReqPay->FindPin(TEXT("EntryCost")));
        UK2Node_CallFunction* PrintNoBr = DGRBP::AddPrint(G, TEXT("[DGR WARNING] StartOrContinue blocked: unpaid player has no PlayerBridge"), 1380, -160, false);
        DGRBP::Exec(BrBrP, SetPendPS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetPendPS, SetPendHard);
        DGRBP::Exec(SetPendHard, CfgEntry);
        DGRBP::Exec(CfgEntry, CallReqPay);
        DGRBP::Exec(BrBrP, PrintNoBr, UEdGraphSchema_K2::PN_Else);

        // Check BarCounter valid -> FlipToSideB() (ONLY when PlayerHasPaidEntryByKey[Key] == true)
        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 560, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 740, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 920, 0);
        DGRBP::Exec(BrPaid, BrBC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* CallFlip = DGRBP::AddCall(G, CounterClass, TEXT("FlipToSideB"), 1180, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), CallFlip->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBC, CallFlip, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrFlipOk = DGRBP::AddBranch(G, 1480, 0);
        DGRBP::Exec(CallFlip, BrFlipOk);
        DGRBP::Connect(CallFlip->FindPin(TEXT("bSuccess")), BrFlipOk->GetConditionPin());

        // Flip blocked -> notify requesting player via PlayerBridges[RequesterPS]->Client_ShowBarMenuNotice
        {
            UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 1680, 320);
            UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1880, 320);
            DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFind->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InPS, MapFind->FindPin(TEXT("Key")));

            UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 2120, 260);
            DGRBP::Exec(BrFlipOk, BrFound, UEdGraphSchema_K2::PN_Else);
            DGRBP::Connect(MapFind->GetReturnValuePin(), BrFound->GetConditionPin());

            UK2Node_CallFunction* CallNotice = DGRBP::AddCall(G, BridgeClass, TEXT("Client_ShowBarMenuNotice"), 2380, 260);
            DGRBP::Connect(MapFind->FindPin(TEXT("Value")), CallNotice->FindPin(UEdGraphSchema_K2::PN_Self));
            CallNotice->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Дождитесь окончания разлива");
            DGRBP::Exec(BrFound, CallNotice, UEdGraphSchema_K2::PN_Then);
        }

        // Flip succeeded -> if !bRunInProgress: bHardMode = bRequestedHardMode, bRunInProgress = true
        UK2Node_VariableGet* GetRun = DGRBP::AddVarGet(G, TEXT("bRunInProgress"), 1700, 120);
        UK2Node_IfThenElse* BrRun = DGRBP::AddBranch(G, 1880, 0);
        DGRBP::Exec(BrFlipOk, BrRun, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(GetRun->FindPin(TEXT("bRunInProgress")), BrRun->GetConditionPin());

        UK2Node_VariableSet* SetHard = DGRBP::AddVarSet(G, TEXT("bHardMode"), 2140, 100);
        DGRBP::Connect(InHard, SetHard->FindPin(TEXT("bHardMode")));
        DGRBP::Exec(BrRun, SetHard, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetRun = DGRBP::AddVarSet(G, TEXT("bRunInProgress"), 2400, 100);
        SetRun->FindPin(TEXT("bRunInProgress"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetHard, SetRun);

        // Merge -> bRoundActive = true, bInIntermission = false, StartRequestCount++, Multicast_CloseBarMenus
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bRoundActive"), 2680, 0);
        SetAct->FindPin(TEXT("bRoundActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrRun, SetAct, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRun, SetAct);

        UK2Node_VariableSet* SetInter = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 2940, 0);
        SetInter->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* ClrPartStart = DGRBP::AddSelfCall(G, TEXT("ClearAllRoundParticipationFlags"), 3080, -140);
        DGRBP::Exec(SetAct, SetInter);
        DGRBP::Exec(SetInter, ClrPartStart);

        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("StartRequestCount"), 3160, 120);
        UK2Node_CallFunction* IncSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3320, 120);
        DGRBP::Connect(GetSC->FindPin(TEXT("StartRequestCount")), IncSC->FindPin(TEXT("A")));
        IncSC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("StartRequestCount"), 3240, 0);
        DGRBP::Connect(IncSC->GetReturnValuePin(), SetSC->FindPin(TEXT("StartRequestCount")));
        DGRBP::Exec(ClrPartStart, SetSC);

        UK2Node_CallFunction* CallClose = DGRBP::AddSelfCall(G, TEXT("Multicast_CloseBarMenus"), 3560, 0);
        DGRBP::Exec(SetSC, CallClose);

        // Re-apply BarCounter Side B state AFTER closing UI_Bar_OrderMenu so vanilla menu-close cannot re-enable BarUsable
        UK2Node_CallFunction* ReLockBar = DGRBP::AddCall(G, CounterClass, TEXT("OnRep_bIsSideB"), 3700, 0);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ReLockBar->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CallClose, ReLockBar);

        // Start DGR BGM on BP_DGR_JukeboxController for CurrentLevel (phase 0)
        UK2Node_VariableGet* GetJBC = DGRBP::AddVarGet(G, TEXT("JukeboxController"), 3820, 140);
        UK2Node_CallFunction* ValJBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4020, 140);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), ValJBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJBC = DGRBP::AddBranch(G, 4200, 0);
        DGRBP::Exec(ReLockBar, BrJBC);
        DGRBP::Connect(ValJBC->GetReturnValuePin(), BrJBC->GetConditionPin());

        UK2Node_VariableGet* GetCurLvl = DGRBP::AddVarGet(G, TEXT("CurrentLevel"), 4380, 140);
        UK2Node_CallFunction* StartBgm = DGRBP::AddCall(G, JukeboxCtrlClass, TEXT("StartRoundBGM"), 4500, -40);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), StartBgm->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetCurLvl->FindPin(TEXT("CurrentLevel")), StartBgm->FindPin(TEXT("Level")));
        StartBgm->FindPin(TEXT("AlcoholPhase"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrJBC, StartBgm, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* SnapPre = DGRBP::AddSelfCall(G, TEXT("SnapshotAllPlayersPreRoundProgress"), 5080, -40);
        UK2Node_CallFunction* PrepAll = DGRBP::AddSelfCall(G, TEXT("PrepareAllDwarfsForNewRound"), 5280, -40);
        DGRBP::Exec(StartBgm, SnapPre);
        DGRBP::Exec(BrJBC, SnapPre, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SnapPre, PrepAll);

        // Seat requester at counter if SeatController & RequesterPS->GetPawn() are valid
        UK2Node_VariableGet* GetSeatC = DGRBP::AddVarGet(G, TEXT("SeatController"), 4840, 160);
        UK2Node_CallFunction* ValSeatC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5040, 160);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), ValSeatC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeatC = DGRBP::AddBranch(G, 5480, 0);
        DGRBP::Exec(PrepAll, BrSeatC);
        DGRBP::Connect(ValSeatC->GetReturnValuePin(), BrSeatC->GetConditionPin());

        UK2Node_CallFunction* GetPSOwner = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 5340, 160);
        DGRBP::Connect(InPS, GetPSOwner->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastReqPC = DGRBP::AddCast(G, AController::StaticClass(), 5500, -40);
        DGRBP::Connect(GetPSOwner->GetReturnValuePin(), CastReqPC->GetCastSourcePin());
        DGRBP::Exec(BrSeatC, CastReqPC, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetReqPawn = DGRBP::AddCall(G, AController::StaticClass(), TEXT("K2_GetPawn"), 5720, 160);
        DGRBP::Connect(CastReqPC->GetCastResultPin(), GetReqPawn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastReqChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 5860, -40);
        DGRBP::Connect(GetReqPawn->GetReturnValuePin(), CastReqChar->GetCastSourcePin());
        DGRBP::Exec(CastReqPC, CastReqChar);

        UK2Node_CallFunction* CallSeatReq = DGRBP::AddCall(G, SeatCtrlClass, TEXT("SeatPlayerAtCounter"), 6160, -40);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), CallSeatReq->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastReqChar->GetCastResultPin(), CallSeatReq->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(CastReqChar, CallSeatReq);

        UK2Node_CallFunction* PrintStart = DGRBP::AddPrint(G, TEXT("[DGR_MOD] Round started via BarMenuPanel"), 6820, 0, false);
        DGRBP::Exec(CallSeatReq, PrintStart);
        DGRBP::Exec(CastReqPC, PrintStart, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(CastReqChar, PrintStart, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrSeatC, PrintStart, UEdGraphSchema_K2::PN_Else);

        // Start BattleCore round using GM *ByKey SSOT (no duplicate personal scalars on BattleCore)
        UK2Node_VariableGet* GetBCStart = DGRBP::AddVarGet(G, TEXT("BattleCore"), 7020, 140);
        UK2Node_CallFunction* ValBCStart = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7200, 140);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), ValBCStart->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBCStart = DGRBP::AddBranch(G, 7380, 0);
        DGRBP::Exec(PrintStart, BrBCStart);
        DGRBP::Connect(ValBCStart->GetReturnValuePin(), BrBCStart->GetConditionPin());

        UK2Node_CallFunction* ResStartK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForPS"), 7440, 260);
        DGRBP::Connect(InPS, ResStartK->FindPin(TEXT("TargetPS")));
        UK2Node_CallFunction* EnsureStart = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 7520, -40);
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), EnsureStart->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetStartAK = DGRBP::AddVarSet(G, TEXT("ActivePlayerKey"), 7740, -40, CoreClass);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), SetStartAK->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), SetStartAK->FindPin(TEXT("ActivePlayerKey")));
        UK2Node_CallFunction* GetStartXP = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 7960, -40);
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), GetStartXP->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* GetStartC = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 8180, -40);
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), GetStartC->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableGet* GetHardBC = DGRBP::AddVarGet(G, TEXT("bHardMode"), 7520, 420);

        // Switch FemmeBillboard to combat SubUV mode BEFORE BattleCore->StartBattleRound so ApplyClipByRowName is never blocked (Item 2)
        UK2Node_VariableGet* GetFemS = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), 7260, -240);
        UK2Node_CallFunction* ValFemS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7440, -240);
        DGRBP::Connect(GetFemS->FindPin(TEXT("FemmeBillboard")), ValFemS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFemS = DGRBP::AddBranch(G, 7580, -240);
        UK2Node_CallFunction* SnapReqStart = DGRBP::AddSelfCall(G, TEXT("SnapshotSinglePlayerPreRound"), 7440, -100);
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), SnapReqStart->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(EnsureStart, SnapReqStart);
        DGRBP::Exec(SnapReqStart, BrFemS);
        DGRBP::Connect(ValFemS->GetReturnValuePin(), BrFemS->GetConditionPin());

        UK2Node_VariableGet* GetBkS = DGRBP::AddVarGet(G, TEXT("BackroomState"), 7680, -120, FemmeClass);
        DGRBP::Connect(GetFemS->FindPin(TEXT("FemmeBillboard")), GetBkS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsAtCtrS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 7840, -120);
        DGRBP::Connect(GetBkS->FindPin(TEXT("BackroomState")), IsAtCtrS->FindPin(TEXT("A")));
        IsAtCtrS->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAtCtrS = DGRBP::AddBranch(G, 7800, -280);
        UK2Node_CallFunction* CnlDefS = DGRBP::AddCall(G, FemmeClass, TEXT("Multicast_CancelDefeatSequence"), 7640, -280);
        DGRBP::Connect(GetFemS->FindPin(TEXT("FemmeBillboard")), CnlDefS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrFemS, CnlDefS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CnlDefS, BrAtCtrS);
        DGRBP::Connect(IsAtCtrS->GetReturnValuePin(), BrAtCtrS->GetConditionPin());

        UK2Node_CallFunction* SetFemCombat = DGRBP::AddCall(G, FemmeClass, TEXT("SetCombatMode"), 8020, -340);
        DGRBP::Connect(GetFemS->FindPin(TEXT("FemmeBillboard")), SetFemCombat->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFemCombat->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrAtCtrS, SetFemCombat, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* RetFemBack = DGRBP::AddCall(G, FemmeClass, TEXT("ReturnFromBackroom"), 8020, -180);
        DGRBP::Connect(GetFemS->FindPin(TEXT("FemmeBillboard")), RetFemBack->FindPin(UEdGraphSchema_K2::PN_Self));
        RetFemBack->FindPin(TEXT("bEnterCombatOnArrival"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrAtCtrS, RetFemBack, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* CallLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 8400, -40);
        DGRBP::Connect(GetStartXP->FindPin(TEXT("TotalXP")), CallLv->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(GetHardBC->FindPin(TEXT("bHardMode")), CallLv->FindPin(TEXT("bHardMode")));
        DGRBP::Exec(BrBCStart, EnsureStart, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFemCombat, SetStartAK);
        DGRBP::Exec(RetFemBack, SetStartAK);
        DGRBP::Exec(BrFemS, SetStartAK, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetStartAK, GetStartXP);
        DGRBP::Exec(GetStartXP, GetStartC); DGRBP::Exec(GetStartC, CallLv);

        UK2Node_CallFunction* CallStartR = DGRBP::AddCall(G, CoreClass, TEXT("StartBattleRound"), 8660, -40);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), CallStartR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CurrentLevel"), 7880, 180)->FindPin(TEXT("CurrentLevel")), CallStartR->FindPin(TEXT("Level")));
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("CurrentRound"), 7880, 240)->FindPin(TEXT("CurrentRound")), CallStartR->FindPin(TEXT("Round")));
        DGRBP::Connect(GetHardBC->FindPin(TEXT("bHardMode")), CallStartR->FindPin(TEXT("bInHardMode")));
        DGRBP::Connect(CallLv->FindPin(TEXT("AlcoholMax")), CallStartR->FindPin(TEXT("InPlayerAlcMax")));
        DGRBP::Connect(CallLv->FindPin(TEXT("TrickCount")), CallStartR->FindPin(TEXT("InPlayerTrickCount")));
        DGRBP::Connect(CallLv->FindPin(TEXT("HandLimit")), CallStartR->FindPin(TEXT("InPlayerHandLimit")));
        DGRBP::Connect(GetStartC->FindPin(TEXT("Coins")), CallStartR->FindPin(TEXT("InPlayerCoins")));
        DGRBP::Connect(GetStartXP->FindPin(TEXT("TotalXP")), CallStartR->FindPin(TEXT("InPlayerTotalXP")));

        // Despawn intermission souls & Rabbit, promote PendingNextRound -> ActiveRoundBuffs, populate BoostedSpecialDrinkIDs
        UK2Node_VariableGet* GetSMN = DGRBP::AddVarGet(G, TEXT("SoulAndRabbitManager"), 8460, -260);
        UK2Node_CallFunction* ValSMN = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 8600, -260);
        DGRBP::Connect(GetSMN->FindPin(TEXT("SoulAndRabbitManager")), ValSMN->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMN = DGRBP::AddBranch(G, 8520, -40);
        DGRBP::Connect(ValSMN->GetReturnValuePin(), BrSMN->GetConditionPin());
        UK2Node_CallFunction* CallSMNewR = DGRBP::AddCall(G, SoulMgrClass, TEXT("OnNewRoundStarting"), 8660, -240);
        DGRBP::Connect(GetSMN->FindPin(TEXT("SoulAndRabbitManager")), CallSMNewR->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CallLv, BrSMN);
        DGRBP::Exec(BrSMN, CallSMNewR, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMNewR, CallStartR);
        DGRBP::Exec(BrSMN, CallStartR, UEdGraphSchema_K2::PN_Else);

        // Apply active player's soul bonuses (AlcoholMax, HandLimit, FreeChange, ReqOffset, CoinMult) to BattleCore,
        // then clear PlayerHandInitializedByKey[ActiveKey] so InitAllPaidPlayersHands rebuilds the seated player's
        // initial hand with Blessed01 (+1 draw) and Silver01/Gold01 (+1 HandLimit).
        UK2Node_IfThenElse* BrSMApp = DGRBP::AddBranch(G, 8720, -40);
        DGRBP::Connect(ValSMN->GetReturnValuePin(), BrSMApp->GetConditionPin());
        UK2Node_CallFunction* CallSMApp = DGRBP::AddCall(G, SoulMgrClass, TEXT("ApplyActivePlayerBonusesToBattleCore"), 8820, -260);
        DGRBP::Connect(GetSMN->FindPin(TEXT("SoulAndRabbitManager")), CallSMApp->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), CallSMApp->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableGet* GetHInitM = DGRBP::AddVarGet(G, TEXT("PlayerHandInitializedByKey"), 8820, -360);
        UK2Node_CallFunction* RstHInit = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 8900, -260);
        DGRBP::Connect(GetHInitM->FindPin(TEXT("PlayerHandInitializedByKey")), RstHInit->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(ResStartK->FindPin(TEXT("PlayerKey")), RstHInit->FindPin(TEXT("Key")));
        RstHInit->FindPin(TEXT("Value"))->DefaultValue = TEXT("false");

        // Initialize fresh hands for ALL players with HasPaidEntry == true at round start (SPEC.md §8.2)
        UK2Node_CallFunction* InitAllH = DGRBP::AddSelfCall(G, TEXT("InitAllPaidPlayersHands"), 9020, -160);
        DGRBP::Exec(CallStartR, BrSMApp);
        DGRBP::Exec(BrSMApp, CallSMApp, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMApp, RstHInit);
        DGRBP::Exec(RstHInit, InitAllH);
        DGRBP::Exec(BrSMApp, InitAllH, UEdGraphSchema_K2::PN_Else);

        // Sync BattleCore->PlayerCurrentAlcohol using EFFECTIVE max (Bug #7) & sync Intox base max (null-guarded on CastReqChar)
        UK2Node_CallFunction* ValReqC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 8680, 140);
        DGRBP::Connect(CastReqChar->GetCastResultPin(), ValReqC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrReqC = DGRBP::AddBranch(G, 8740, -40);
        DGRBP::Connect(ValReqC->GetReturnValuePin(), BrReqC->GetConditionPin());
        UK2Node_VariableGet* GetIntStart = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 8780, 140, APlayerCharacter::StaticClass());
        DGRBP::Connect(CastReqChar->GetCastResultPin(), GetIntStart->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntStart = DGRBP::AddCast(G, IntoxClass, 8860, -40);
        DGRBP::Connect(GetIntStart->FindPin(TEXT("IntoxicationComponent")), CastIntStart->GetCastSourcePin());
        UK2Node_CallFunction* SetBaseStart = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRBaseAlcoholMax"), 8960, -140);
        DGRBP::Connect(CastIntStart->GetCastResultPin(), SetBaseStart->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetBCPMaxS = DGRBP::AddVarGet(G, TEXT("PlayerAlcoholMax"), 8880, 180, CoreClass);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), GetBCPMaxS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetBCPMaxS->FindPin(TEXT("PlayerAlcoholMax")), SetBaseStart->FindPin(TEXT("BaseAlcoholMax")));
        UK2Node_CallFunction* EffMaxStart = DGRBP::AddCall(G, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 8960, 80);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), EffMaxStart->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* PullStartAlc = DGRBP::AddSelfCall(G, TEXT("PullCurrentAlcoholFromDRG"), 9100, -40);
        DGRBP::Connect(CastReqChar->GetCastResultPin(), PullStartAlc->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(EffMaxStart->FindPin(TEXT("MaxAlc")), PullStartAlc->FindPin(TEXT("AlcoholMax")));
        UK2Node_VariableSet* SetStartAlc = DGRBP::AddVarSet(G, TEXT("PlayerCurrentAlcohol"), 9300, -40, CoreClass);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), SetStartAlc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PullStartAlc->FindPin(TEXT("CurrentAlcohol")), SetStartAlc->FindPin(TEXT("PlayerCurrentAlcohol")));

        UK2Node_VariableSet* SetInG = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 9480, -40);
        SetInG->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("true");
        UK2Node_CallFunction* SyncStartHUD = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 9680, -40);
        DGRBP::Exec(InitAllH, BrReqC);
        DGRBP::Exec(BrReqC, CastIntStart, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrReqC, SetInG, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastIntStart, SetBaseStart);
        DGRBP::Exec(SetBaseStart, EffMaxStart);
        DGRBP::Exec(CastIntStart, EffMaxStart, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(EffMaxStart, PullStartAlc);
        DGRBP::Exec(PullStartAlc, SetStartAlc);
        DGRBP::Exec(SetStartAlc, SetInG);
        DGRBP::Exec(SetInG, SyncStartHUD);

        UK2Node_CallFunction* GetPSOwn = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 8580, 180);
        DGRBP::Connect(InPS, GetPSOwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastC = DGRBP::AddCast(G, AController::StaticClass(), 8740, -40);
        DGRBP::Connect(GetPSOwn->GetReturnValuePin(), CastC->GetCastSourcePin());
        DGRBP::Exec(SyncStartHUD, CastC);

        UK2Node_CallFunction* GetPwn = DGRBP::AddCall(G, AController::StaticClass(), TEXT("K2_GetPawn"), 8980, 180);
        DGRBP::Connect(CastC->GetCastResultPin(), GetPwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 9140, -40);
        DGRBP::Connect(GetPwn->GetReturnValuePin(), CastCh->GetCastSourcePin());
        DGRBP::Exec(CastC, CastCh);

        UK2Node_VariableSet* SetDrinker = DGRBP::AddVarSet(G, TEXT("ActiveDrinkerChar"), 9440, -40, CoreClass);
        DGRBP::Connect(GetBCStart->FindPin(TEXT("BattleCore")), SetDrinker->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastCh->GetCastResultPin(), SetDrinker->FindPin(TEXT("ActiveDrinkerChar")));
        DGRBP::Exec(CastCh, SetDrinker);
    }
    // --- Function: EndRoundToSideA() (Authority: unseats player, ends active round, flips counter to Side A, unlocks BP_JukeBox) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("EndRoundToSideA"), Entry);

        UK2Node_VariableGet* GetSeatC = DGRBP::AddVarGet(G, TEXT("SeatController"), 200, 120);
        UK2Node_CallFunction* ValSeatC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 400, 120);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), ValSeatC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSeatC = DGRBP::AddBranch(G, 580, 0);
        UK2Node_VariableSet* SetInG0 = DGRBP::AddVarSet(G, TEXT("bInDGRGame"), 180, -80);
        SetInG0->FindPin(TEXT("bInDGRGame"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetInG0);
        DGRBP::Exec(SetInG0, BrSeatC);
        DGRBP::Connect(ValSeatC->GetReturnValuePin(), BrSeatC->GetConditionPin());

        UK2Node_CallFunction* CallUnseat = DGRBP::AddCall(G, SeatCtrlClass, TEXT("UnseatCurrentPlayer"), 840, -40);
        DGRBP::Connect(GetSeatC->FindPin(TEXT("SeatController")), CallUnseat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrSeatC, CallUnseat, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetActF = DGRBP::AddVarSet(G, TEXT("bRoundActive"), 1140, 0);
        SetActF->FindPin(TEXT("bRoundActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallUnseat, SetActF);
        DGRBP::Exec(BrSeatC, SetActF, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetIntT = DGRBP::AddVarSet(G, TEXT("bInIntermission"), 1400, 0);
        SetIntT->FindPin(TEXT("bInIntermission"))->DefaultValue = TEXT("true");
        auto* PendingMapEnd=DGRBP::AddVarGet(G,TEXT("PendingLiverXPByKey"),1200,400);
        auto* ClearPendingEnd=DGRBP::AddCall(G,UBlueprintMapLibrary::StaticClass(),TEXT("Map_Clear"),1400,400);
        DGRBP::Connect(PendingMapEnd->FindPin(TEXT("PendingLiverXPByKey")),ClearPendingEnd->FindPin(TEXT("TargetMap")));
        DGRBP::Exec(SetActF,ClearPendingEnd);DGRBP::Exec(ClearPendingEnd,SetIntT);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BarCounter"), 1640, 120);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1820, 120);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), ValBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Exec(SetIntT, BrBC);
        DGRBP::Connect(ValBC->GetReturnValuePin(), BrBC->GetConditionPin());

        UK2Node_CallFunction* FlipA = DGRBP::AddCall(G, CounterClass, TEXT("FlipToSideA"), 2260, -40);
        DGRBP::Connect(GetBC->FindPin(TEXT("BarCounter")), FlipA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBC, FlipA, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetJBC = DGRBP::AddVarGet(G, TEXT("JukeboxController"), 2500, 120);
        UK2Node_CallFunction* ValJBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2680, 120);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), ValJBC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJBC = DGRBP::AddBranch(G, 2860, 0);
        DGRBP::Exec(FlipA, BrJBC);
        DGRBP::Exec(BrBC, BrJBC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValJBC->GetReturnValuePin(), BrJBC->GetConditionPin());

        UK2Node_CallFunction* StopBgm = DGRBP::AddCall(G, JukeboxCtrlClass, TEXT("StopRoundBGM"), 3120, 0);
        DGRBP::Connect(GetJBC->FindPin(TEXT("JukeboxController")), StopBgm->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrJBC, StopBgm, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableGet* GetBCEnd = DGRBP::AddVarGet(G, TEXT("BattleCore"), 3340, 140);
        UK2Node_CallFunction* ValBCEnd = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3520, 140);
        DGRBP::Connect(GetBCEnd->FindPin(TEXT("BattleCore")), ValBCEnd->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBCEnd = DGRBP::AddBranch(G, 3700, 0);
        DGRBP::Exec(StopBgm, BrBCEnd);
        DGRBP::Exec(BrJBC, BrBCEnd, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValBCEnd->GetReturnValuePin(), BrBCEnd->GetConditionPin());
        UK2Node_CallFunction* CallClean = DGRBP::AddCall(G, CoreClass, TEXT("CleanupRoundVisuals"), 3960, -40);
        DGRBP::Connect(GetBCEnd->FindPin(TEXT("BattleCore")), CallClean->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBCEnd, CallClean, UEdGraphSchema_K2::PN_Then);

        // Return FemmeBillboard to non-combat standing pose ONLY if still at counter (do not interrupt overkill Puke/backroom walk!)
        UK2Node_VariableGet* GetFemE = DGRBP::AddVarGet(G, TEXT("FemmeBillboard"), 4200, 140);
        UK2Node_CallFunction* ValFemE = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4380, 140);
        DGRBP::Connect(GetFemE->FindPin(TEXT("FemmeBillboard")), ValFemE->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFemE = DGRBP::AddBranch(G, 4560, 0);
        DGRBP::Exec(CallClean, BrFemE);
        DGRBP::Exec(BrBCEnd, BrFemE, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(ValFemE->GetReturnValuePin(), BrFemE->GetConditionPin());

        // Skip SetCombatMode(false) while overkill backroom walk, normal defeat puke, or defeat hold sequence is active (Bug #1)
        UK2Node_VariableGet* GetBkE = DGRBP::AddVarGet(G, TEXT("BackroomState"), 4660, 140, FemmeClass);
        DGRBP::Connect(GetFemE->FindPin(TEXT("FemmeBillboard")), GetBkE->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsAtCtrE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 4800, 140);
        DGRBP::Connect(GetBkE->FindPin(TEXT("BackroomState")), IsAtCtrE->FindPin(TEXT("A")));
        IsAtCtrE->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_VariableGet* GetExE = DGRBP::AddVarGet(G, TEXT("bExitCombatOnClipEnd"), 4660, 220, FemmeClass);
        DGRBP::Connect(GetFemE->FindPin(TEXT("FemmeBillboard")), GetExE->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NotExE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4800, 220);
        DGRBP::Connect(GetExE->FindPin(TEXT("bExitCombatOnClipEnd")), NotExE->FindPin(TEXT("A")));
        UK2Node_VariableGet* GetDefE = DGRBP::AddVarGet(G, TEXT("bDefeatSequenceActive"), 4660, 300, FemmeClass);
        DGRBP::Connect(GetFemE->FindPin(TEXT("FemmeBillboard")), GetDefE->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* NotDefE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4800, 300);
        DGRBP::Connect(GetDefE->FindPin(TEXT("bDefeatSequenceActive")), NotDefE->FindPin(TEXT("A")));
        UK2Node_CallFunction* CanStand0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 4940, 180);
        DGRBP::Connect(IsAtCtrE->GetReturnValuePin(), CanStand0->FindPin(TEXT("A")));
        DGRBP::Connect(NotExE->GetReturnValuePin(), CanStand0->FindPin(TEXT("B")));
        UK2Node_CallFunction* CanStandE = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5080, 220);
        DGRBP::Connect(CanStand0->GetReturnValuePin(), CanStandE->FindPin(TEXT("A")));
        DGRBP::Connect(NotDefE->GetReturnValuePin(), CanStandE->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrAtCtrE = DGRBP::AddBranch(G, 4740, -40);
        DGRBP::Exec(BrFemE, BrAtCtrE, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(CanStandE->GetReturnValuePin(), BrAtCtrE->GetConditionPin());

        UK2Node_CallFunction* SetFemStand = DGRBP::AddCall(G, FemmeClass, TEXT("SetCombatMode"), 4940, -60);
        DGRBP::Connect(GetFemE->FindPin(TEXT("FemmeBillboard")), SetFemStand->FindPin(UEdGraphSchema_K2::PN_Self));
        SetFemStand->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrAtCtrE, SetFemStand, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* ClrEndTrk = DGRBP::AddSelfCall(G, TEXT("ClearAllDwarfsRoundActiveFlag"), 5160, 0);
        UK2Node_CallFunction* SyncEndHUD = DGRBP::AddSelfCall(G, TEXT("SyncActivePlayerHUDState"), 5400, 0);
        DGRBP::Exec(SetFemStand, ClrEndTrk);
        DGRBP::Exec(BrAtCtrE, ClrEndTrk, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFemE, ClrEndTrk, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrEndTrk, SyncEndHUD);
    }
    // --- Helper functions for AMENDMENT 11 (snapshot/rollback) & Items 13/14 (anti-cheese & round start prep) ---
    {
        // SnapshotSinglePlayerPreRound(PlayerKey: FString)
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("SnapshotSinglePlayerPreRound"), Entry, OutErr);
            if (!G) return false;
            UEdGraphPin* InKey = DGRBP::RequirePin(Entry, TEXT("PlayerKey"), OutErr);
            if (!InKey) return false;
            UK2Node_CallFunction* HasC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Contains"), 240, 120);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 80, 120)->FindPin(TEXT("RoundStartCoinsByKey")), HasC->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, HasC->FindPin(TEXT("Key")));
            UK2Node_IfThenElse* BrMiss = DGRBP::AddBranch(G, 420, 0);
            DGRBP::Exec(Entry, BrMiss);
            DGRBP::Connect(HasC->GetReturnValuePin(), BrMiss->GetConditionPin());
            UK2Node_CallFunction* GetC = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 620, -60);
            DGRBP::Connect(InKey, GetC->FindPin(TEXT("PlayerKey")));
            UK2Node_CallFunction* GetX = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 840, -60);
            DGRBP::Connect(InKey, GetX->FindPin(TEXT("PlayerKey")));
            UK2Node_CallFunction* FindLPSnap = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1020, 80);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 860, 80)->FindPin(TEXT("PlayerCurrentLPByKey")), FindLPSnap->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, FindLPSnap->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SelLPSnap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1180, 80);
            DGRBP::Connect(FindLPSnap->GetReturnValuePin(), SelLPSnap->FindPin(TEXT("bPickA")));
            DGRBP::Connect(FindLPSnap->FindPin(TEXT("Value")), SelLPSnap->FindPin(TEXT("A")));
            SelLPSnap->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* FindRunPenSnap = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1200, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerRunAlcPenaltyByKey"), 1020, -60)->FindPin(TEXT("PlayerRunAlcPenaltyByKey")), FindRunPenSnap->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, FindRunPenSnap->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SelRunPenSnap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1320, -140);
            DGRBP::Connect(FindRunPenSnap->GetReturnValuePin(), SelRunPenSnap->FindPin(TEXT("bPickA")));
            DGRBP::Connect(FindRunPenSnap->FindPin(TEXT("Value")), SelRunPenSnap->FindPin(TEXT("A")));
            SelRunPenSnap->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* AddC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1420, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 1280, 80)->FindPin(TEXT("RoundStartCoinsByKey")), AddC->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, AddC->FindPin(TEXT("Key")));
            DGRBP::Connect(GetC->FindPin(TEXT("Coins")), AddC->FindPin(TEXT("Value")));
            UK2Node_CallFunction* AddX = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1660, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLiverXPByKey"), 1520, 80)->FindPin(TEXT("RoundStartLiverXPByKey")), AddX->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, AddX->FindPin(TEXT("Key")));
            DGRBP::Connect(GetX->FindPin(TEXT("TotalXP")), AddX->FindPin(TEXT("Value")));
            UK2Node_CallFunction* AddLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1900, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLPByKey"), 1760, 80)->FindPin(TEXT("RoundStartLPByKey")), AddLP->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, AddLP->FindPin(TEXT("Key")));
            DGRBP::Connect(SelLPSnap->GetReturnValuePin(), AddLP->FindPin(TEXT("Value")));
            UK2Node_CallFunction* AddPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2140, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartAlcPenaltyByKey"), 2000, 80)->FindPin(TEXT("RoundStartAlcPenaltyByKey")), AddPen->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(InKey, AddPen->FindPin(TEXT("Key")));
            DGRBP::Connect(SelRunPenSnap->GetReturnValuePin(), AddPen->FindPin(TEXT("Value")));
            DGRBP::Exec(BrMiss, GetC, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(GetC, GetX); DGRBP::Exec(GetX, AddC);
            DGRBP::Exec(AddC, AddX); DGRBP::Exec(AddX, AddLP); DGRBP::Exec(AddLP, AddPen);
        }

        // SnapshotAllPlayersPreRoundProgress()
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("SnapshotAllPlayersPreRoundProgress"), Entry, OutErr);
            if (!G) return false;
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

            UK2Node_CallFunction* ClrC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 240, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 80, 120)->FindPin(TEXT("RoundStartCoinsByKey")), ClrC->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrX = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 460, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLiverXPByKey"), 300, 120)->FindPin(TEXT("RoundStartLiverXPByKey")), ClrX->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 600, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLPByKey"), 480, 120)->FindPin(TEXT("RoundStartLPByKey")), ClrLP->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 740, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartAlcPenaltyByKey"), 620, 120)->FindPin(TEXT("RoundStartAlcPenaltyByKey")), ClrPen->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* GetK = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 880, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerHellCoinsByKey"), 760, 120)->FindPin(TEXT("PlayerHellCoinsByKey")), GetK->FindPin(TEXT("TargetMap")));
            UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 1020, 0);
            DGRBP::Connect(GetK->FindPin(TEXT("Keys")), SetK->FindPin(TEXT("L_Keys")));
            UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1180, 0);
            InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(Entry, ClrC); DGRBP::Exec(ClrC, ClrX); DGRBP::Exec(ClrX, ClrLP); DGRBP::Exec(ClrLP, ClrPen);
            DGRBP::Exec(ClrPen, GetK); DGRBP::Exec(GetK, SetK); DGRBP::Exec(SetK, InitI);

            UK2Node_VariableGet* GK = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 1260, 140);
            UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1400, 140);
            DGRBP::Connect(GK->FindPin(TEXT("L_Keys")), Len->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1260, 220);
            UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1560, 160);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
            DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1740, 0);
            DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

            UK2Node_CallArrayFunction* Item = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1920, 140);
            DGRBP::Connect(GK->FindPin(TEXT("L_Keys")), Item->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Item->FindPin(TEXT("Index")));
            UK2Node_CallFunction* SnapOne = DGRBP::AddSelfCall(G, TEXT("SnapshotSinglePlayerPreRound"), 2140, -60);
            DGRBP::Connect(Item->FindPin(TEXT("Item")), SnapOne->FindPin(TEXT("PlayerKey")));
            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2380, 120);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A"))); Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2540, -60);
            DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrL, SnapOne, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SnapOne, SetI); DGRBP::Exec(SetI, BrL);
        }

        // RollbackAllParticipantsToRoundStart() (AMENDMENT 11)
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("RollbackAllParticipantsToRoundStart"), Entry, OutErr);
            if (!G) return false;
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Keys"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

            UK2Node_CallFunction* GetK = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Keys"), 240, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 80, 120)->FindPin(TEXT("RoundStartCoinsByKey")), GetK->FindPin(TEXT("TargetMap")));
            UK2Node_VariableSet* SetK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Keys"), 460, 0);
            DGRBP::Connect(GetK->FindPin(TEXT("Keys")), SetK->FindPin(TEXT("L_Keys")));
            UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 660, 0);
            InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(Entry, GetK); DGRBP::Exec(GetK, SetK); DGRBP::Exec(SetK, InitI);

            UK2Node_VariableGet* GK = DGRBP::AddLocalVarGet(G, G, TEXT("L_Keys"), 820, 140);
            UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 960, 140);
            DGRBP::Connect(GK->FindPin(TEXT("L_Keys")), Len->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 820, 220);
            UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1120, 160);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
            DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1300, 0);
            DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

            UK2Node_CallArrayFunction* Item = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1460, 140);
            DGRBP::Connect(GK->FindPin(TEXT("L_Keys")), Item->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Item->FindPin(TEXT("Index")));
            UK2Node_VariableSet* SetLK = DGRBP::AddLocalVarSet(G, G, TEXT("L_Key"), 1640, -60);
            DGRBP::Connect(Item->FindPin(TEXT("Item")), SetLK->FindPin(TEXT("L_Key")));
            UEdGraphPin* LKPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_Key"), 1720, 140)->FindPin(TEXT("L_Key"));

            UK2Node_CallFunction* FindC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1860, 120);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 1700, 200)->FindPin(TEXT("RoundStartCoinsByKey")), FindC->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, FindC->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SetC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2080, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerHellCoinsByKey"), 1920, 60)->FindPin(TEXT("PlayerHellCoinsByKey")), SetC->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetC->FindPin(TEXT("Key")));
            DGRBP::Connect(FindC->FindPin(TEXT("Value")), SetC->FindPin(TEXT("Value")));

            UK2Node_CallFunction* FindX = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 2280, 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLiverXPByKey"), 2120, 220)->FindPin(TEXT("RoundStartLiverXPByKey")), FindX->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, FindX->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SetX = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2480, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerLiverXPByKey"), 2320, 60)->FindPin(TEXT("PlayerLiverXPByKey")), SetX->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetX->FindPin(TEXT("Key")));
            DGRBP::Connect(FindX->FindPin(TEXT("Value")), SetX->FindPin(TEXT("Value")));

            UK2Node_CallFunction* CalcLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 2700, -60);
            DGRBP::Connect(FindX->FindPin(TEXT("Value")), CalcLv->FindPin(TEXT("TotalXP")));
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHardMode"), 2560, 120)->FindPin(TEXT("bHardMode")), CalcLv->FindPin(TEXT("bHardMode")));
            UK2Node_CallFunction* SetLv = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 2960, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerLiverLevelByKey"), 2800, 60)->FindPin(TEXT("PlayerLiverLevelByKey")), SetLv->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetLv->FindPin(TEXT("Key")));
            DGRBP::Connect(CalcLv->FindPin(TEXT("Level")), SetLv->FindPin(TEXT("Value")));
            UK2Node_CallFunction* SetMax = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 3200, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerAlcoholMaxByKey"), 3040, 60)->FindPin(TEXT("PlayerAlcoholMaxByKey")), SetMax->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetMax->FindPin(TEXT("Key")));
            DGRBP::Connect(CalcLv->FindPin(TEXT("AlcoholMax")), SetMax->FindPin(TEXT("Value")));

            // Restore CurrentLP and Cool Off AlcoholMax penalty to pre-round values (snap12 Items 2 & 3)
            UK2Node_CallFunction* FindLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 3240, 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLPByKey"), 3100, 220)->FindPin(TEXT("RoundStartLPByKey")), FindLP->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, FindLP->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SetLPR = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 3400, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerCurrentLPByKey"), 3280, 60)->FindPin(TEXT("PlayerCurrentLPByKey")), SetLPR->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetLPR->FindPin(TEXT("Key")));
            DGRBP::Connect(FindLP->FindPin(TEXT("Value")), SetLPR->FindPin(TEXT("Value")));

            UK2Node_CallFunction* FindPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 3460, 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartAlcPenaltyByKey"), 3340, 220)->FindPin(TEXT("RoundStartAlcPenaltyByKey")), FindPen->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, FindPen->FindPin(TEXT("Key")));
            UK2Node_CallFunction* SetPenR = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 3620, -60);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerRunAlcPenaltyByKey"), 3500, 60)->FindPin(TEXT("PlayerRunAlcPenaltyByKey")), SetPenR->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(LKPin, SetPenR->FindPin(TEXT("Key")));
            DGRBP::Connect(FindPen->FindPin(TEXT("Value")), SetPenR->FindPin(TEXT("Value")));

            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3820, 120);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A"))); Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3960, -60);
            DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrL, SetLK, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetLK, SetC); DGRBP::Exec(SetC, SetX); DGRBP::Exec(SetX, CalcLv);
            DGRBP::Exec(CalcLv, SetLv); DGRBP::Exec(SetLv, SetMax); DGRBP::Exec(SetMax, SetLPR);
            DGRBP::Exec(SetLPR, SetPenR); DGRBP::Exec(SetPenR, SetI); DGRBP::Exec(SetI, BrL);

            UK2Node_CallFunction* ClrSC = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1560, 260);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartCoinsByKey"), 1420, 340)->FindPin(TEXT("RoundStartCoinsByKey")), ClrSC->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrSX = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1760, 260);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLiverXPByKey"), 1620, 340)->FindPin(TEXT("RoundStartLiverXPByKey")), ClrSX->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrSLP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 1960, 260);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartLPByKey"), 1820, 340)->FindPin(TEXT("RoundStartLPByKey")), ClrSLP->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrSPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2160, 260);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundStartAlcPenaltyByKey"), 2020, 340)->FindPin(TEXT("RoundStartAlcPenaltyByKey")), ClrSPen->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrRndPen = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 2280, 260);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerRoundAlcPenaltyByKey"), 2160, 340)->FindPin(TEXT("PlayerRoundAlcPenaltyByKey")), ClrRndPen->FindPin(TEXT("TargetMap")));
            DGRBP::Exec(BrL, ClrSC, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(ClrSC, ClrSX);
            DGRBP::Exec(ClrSX, ClrSLP);
            DGRBP::Exec(ClrSLP, ClrSPen);
            DGRBP::Exec(ClrSPen, ClrRndPen);
            UK2Node_CallFunction* SyncRollHud = DGRBP::AddSelfCall(G, TEXT("SyncAllBridgeSession7HUDStates"), 2460, 260);
            DGRBP::Exec(ClrRndPen, SyncRollHud);
        }

        // PrepareAllDwarfsForNewRound() (Items 13c & 14: destroy held mug + reset intox to 0 + set bDGRRoundActive = true)
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("PrepareAllDwarfsForNewRound"), Entry, OutErr);
            if (!G) return false;
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Chars"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass(), EPinContainerType::Array));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

            UK2Node_CallFunction* ClrTP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 240, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxPctByKey"), 80, 120)->FindPin(TEXT("LastTrackedIntoxPctByKey")), ClrTP->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrTT = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 460, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxTimeByKey"), 300, 120)->FindPin(TEXT("LastTrackedIntoxTimeByKey")), ClrTT->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 660, 120);
            UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 840, 120);
            DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 1000, 0);
            DGRBP::Exec(Entry, ClrTP); DGRBP::Exec(ClrTP, ClrTT); DGRBP::Exec(ClrTT, BrGS);
            DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

            UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 1160, 140, AFSDGameState::StaticClass());
            DGRBP::Connect(GetGS->GetReturnValuePin(), GetCh->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableSet* SetCh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chars"), 1380, -40);
            DGRBP::Connect(GetCh->FindPin(TEXT("ActivePlayerCharacters")), SetCh->FindPin(TEXT("L_Chars")));
            UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1580, -40);
            InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(BrGS, SetCh, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(SetCh, InitI);

            UK2Node_VariableGet* GC = DGRBP::AddLocalVarGet(G, G, TEXT("L_Chars"), 1720, 140);
            UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1860, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Len->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1720, 220);
            UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2020, 160);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
            DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 2180, -40);
            DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

            UK2Node_CallArrayFunction* Item = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2340, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Item->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Item->FindPin(TEXT("Index")));
            UEdGraphPin* ChPin = Item->FindPin(TEXT("Item"));

            UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 2380, -200);
            UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2520, -200);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 2660, -80);
            DGRBP::Exec(BrL, BrSC, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValSC->GetReturnValuePin(), BrSC->GetConditionPin());
            UK2Node_CallFunction* ClrMug = DGRBP::AddCall(G, SeatCtrlClass, TEXT("ClearConflictingDrinkEffectsAndMug"), 2860, -140);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ClrMug->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ChPin, ClrMug->FindPin(TEXT("TargetChar")));
            DGRBP::Exec(BrSC, ClrMug, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2980, 120, APlayerCharacter::StaticClass());
            DGRBP::Connect(ChPin, GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 3120, -80);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());
            DGRBP::Exec(ClrMug, CastInt); DGRBP::Exec(BrSC, CastInt, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* ResK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 3320, 120);
            DGRBP::Connect(ChPin, ResK->FindPin(TEXT("TargetChar")));
            UK2Node_CallFunction* GetXP = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 3540, 120);
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), GetXP->FindPin(TEXT("PlayerKey")));
            UK2Node_CallFunction* CalcLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 3760, 120);
            DGRBP::Connect(GetXP->FindPin(TEXT("TotalXP")), CalcLv->FindPin(TEXT("TotalXP")));
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHardMode"), 3600, 260)->FindPin(TEXT("bHardMode")), CalcLv->FindPin(TEXT("bHardMode")));
            UK2Node_CallFunction* Sync0 = DGRBP::AddCall(G, IntoxClass, TEXT("SyncDGRAlcohol"), 3960, -80);
            DGRBP::Connect(CastInt->GetCastResultPin(), Sync0->FindPin(UEdGraphSchema_K2::PN_Self));
            Sync0->FindPin(TEXT("CurrentAlcohol"))->DefaultValue = TEXT("0");
            DGRBP::Connect(CalcLv->FindPin(TEXT("AlcoholMax")), Sync0->FindPin(TEXT("AlcoholMax")));
            Sync0->FindPin(TEXT("bIsBust"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* SetRA = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRRoundActive"), 4240, -80);
            DGRBP::Connect(CastInt->GetCastResultPin(), SetRA->FindPin(UEdGraphSchema_K2::PN_Self));
            SetRA->FindPin(TEXT("bInActive"))->DefaultValue = TEXT("true");

            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4480, 120);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A"))); Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4640, -80);
            DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));

            DGRBP::Exec(CastInt, GetXP); DGRBP::Exec(GetXP, CalcLv);
            DGRBP::Exec(CalcLv, Sync0); DGRBP::Exec(Sync0, SetRA);
            DGRBP::Exec(SetRA, SetI); DGRBP::Exec(CastInt, SetI, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(SetI, BrL);
        }

        // ClearAllDwarfsRoundActiveFlag()
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("ClearAllDwarfsRoundActiveFlag"), Entry, OutErr);
            if (!G) return false;
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Chars"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass(), EPinContainerType::Array));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

            UK2Node_CallFunction* ClrTP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 240, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxPctByKey"), 80, 120)->FindPin(TEXT("LastTrackedIntoxPctByKey")), ClrTP->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* ClrTT = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Clear"), 460, 0);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxTimeByKey"), 300, 120)->FindPin(TEXT("LastTrackedIntoxTimeByKey")), ClrTT->FindPin(TEXT("TargetMap")));
            UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 660, 120);
            UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 840, 120);
            DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 1000, 0);
            DGRBP::Exec(Entry, ClrTP); DGRBP::Exec(ClrTP, ClrTT); DGRBP::Exec(ClrTT, BrGS);
            DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

            UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 1160, 140, AFSDGameState::StaticClass());
            DGRBP::Connect(GetGS->GetReturnValuePin(), GetCh->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableSet* SetCh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chars"), 1380, -40);
            DGRBP::Connect(GetCh->FindPin(TEXT("ActivePlayerCharacters")), SetCh->FindPin(TEXT("L_Chars")));
            UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1580, -40);
            InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(BrGS, SetCh, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(SetCh, InitI);

            UK2Node_VariableGet* GC = DGRBP::AddLocalVarGet(G, G, TEXT("L_Chars"), 1720, 140);
            UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1860, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Len->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1720, 220);
            UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2020, 160);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
            DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 2180, -40);
            DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

            UK2Node_CallArrayFunction* Item = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2340, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Item->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Item->FindPin(TEXT("Index")));
            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2520, 120, APlayerCharacter::StaticClass());
            DGRBP::Connect(Item->FindPin(TEXT("Item")), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 2660, -40);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());
            UK2Node_CallFunction* SetRA = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRRoundActive"), 2900, -40);
            DGRBP::Connect(CastInt->GetCastResultPin(), SetRA->FindPin(UEdGraphSchema_K2::PN_Self));
            SetRA->FindPin(TEXT("bInActive"))->DefaultValue = TEXT("false");

            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3140, 120);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A"))); Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3300, -40);
            DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrL, CastInt, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CastInt, SetRA); DGRBP::Exec(SetRA, SetI);
            DGRBP::Exec(CastInt, SetI, UEdGraphSchema_K2::PN_CastFailed); DGRBP::Exec(SetI, BrL);
        }

        // TrackAllPlayersIntoxication()
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("TrackAllPlayersIntoxication"), Entry, OutErr);
            if (!G) return false;
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Chars"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass(), EPinContainerType::Array));
            DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

            UK2Node_IfThenElse* BrRA = DGRBP::AddBranch(G, 200, 0);
            DGRBP::Exec(Entry, BrRA);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bRoundActive"), 40, 120)->FindPin(TEXT("bRoundActive")), BrRA->GetConditionPin());
            UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 400, 120);
            UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 580, 120);
            DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 740, 0);
            DGRBP::Exec(BrRA, BrGS, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

            UK2Node_VariableGet* GetCh = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 900, 140, AFSDGameState::StaticClass());
            DGRBP::Connect(GetGS->GetReturnValuePin(), GetCh->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_VariableSet* SetCh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chars"), 1120, -40);
            DGRBP::Connect(GetCh->FindPin(TEXT("ActivePlayerCharacters")), SetCh->FindPin(TEXT("L_Chars")));
            UK2Node_VariableSet* InitI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1320, -40);
            InitI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(BrGS, SetCh, UEdGraphSchema_K2::PN_Then); DGRBP::Exec(SetCh, InitI);

            UK2Node_VariableGet* GC = DGRBP::AddLocalVarGet(G, G, TEXT("L_Chars"), 1460, 140);
            UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1600, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Len->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1460, 220);
            UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1760, 160);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
            DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1920, -40);
            DGRBP::Exec(InitI, BrL); DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

            UK2Node_CallArrayFunction* Item = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2080, 140);
            DGRBP::Connect(GC->FindPin(TEXT("L_Chars")), Item->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Item->FindPin(TEXT("Index")));
            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2260, 120, APlayerCharacter::StaticClass());
            DGRBP::Connect(Item->FindPin(TEXT("Item")), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 2400, -40);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());
            UK2Node_CallFunction* ResK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2640, -40);
            DGRBP::Connect(Item->FindPin(TEXT("Item")), ResK->FindPin(TEXT("TargetChar")));
            UK2Node_CallFunction* GetPct = DGRBP::AddCall(G, IntoxClass, TEXT("GetExactIntoxicationPct"), 2880, 120);
            DGRBP::Connect(CastInt->GetCastResultPin(), GetPct->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 2880, 200);
            UK2Node_CallFunction* SaveP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 3080, -40);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxPctByKey"), 2920, 60)->FindPin(TEXT("LastTrackedIntoxPctByKey")), SaveP->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), SaveP->FindPin(TEXT("Key")));
            DGRBP::Connect(GetPct->FindPin(TEXT("Percent")), SaveP->FindPin(TEXT("Value")));
            UK2Node_CallFunction* SaveT = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 3320, -40);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxTimeByKey"), 3160, 60)->FindPin(TEXT("LastTrackedIntoxTimeByKey")), SaveT->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), SaveT->FindPin(TEXT("Key")));
            DGRBP::Connect(NowT->GetReturnValuePin(), SaveT->FindPin(TEXT("Value")));

            UK2Node_CallFunction* KeyLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 2720, 40);
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), KeyLen->FindPin(TEXT("S")));
            UK2Node_CallFunction* KeyGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2860, 40);
            DGRBP::Connect(KeyLen->GetReturnValuePin(), KeyGt0->FindPin(TEXT("A")));
            KeyGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrHasK = DGRBP::AddBranch(G, 2900, -40);
            DGRBP::Connect(KeyGt0->GetReturnValuePin(), BrHasK->GetConditionPin());

            UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3540, 120);
            DGRBP::Connect(GI->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A"))); Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* SetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3700, -40);
            DGRBP::Connect(Inc->GetReturnValuePin(), SetI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrL, CastInt, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(CastInt, BrHasK);
            DGRBP::Exec(BrHasK, SaveP, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SaveP, SaveT); DGRBP::Exec(SaveT, SetI);
            DGRBP::Exec(BrHasK, SetI, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CastInt, SetI, UEdGraphSchema_K2::PN_CastFailed); DGRBP::Exec(SetI, BrL);
        }

        // RestorePlayerIntoxAfterPossess(InPawn: APawn*) (Item 13)
        {
            UK2Node_FunctionEntry* Entry = nullptr;
            UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("RestorePlayerIntoxAfterPossess"), Entry, OutErr);
            if (!G) return false;
            UEdGraphPin* InPawn = DGRBP::RequirePin(Entry, TEXT("InPawn"), OutErr);
            if (!InPawn) return false;

            UK2Node_CallFunction* ValP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 120);
            DGRBP::Connect(InPawn, ValP->FindPin(TEXT("Object")));
            UK2Node_CallFunction* AndRP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 360, 120);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bRoundActive"), 200, 180)->FindPin(TEXT("bRoundActive")), AndRP->FindPin(TEXT("A")));
            DGRBP::Connect(ValP->GetReturnValuePin(), AndRP->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrRP = DGRBP::AddBranch(G, 520, 0);
            DGRBP::Exec(Entry, BrRP); DGRBP::Connect(AndRP->GetReturnValuePin(), BrRP->GetConditionPin());

            UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 720, -40);
            DGRBP::Connect(InPawn, CastCh->GetCastSourcePin());
            DGRBP::Exec(BrRP, CastCh, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* ResK = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 960, -40);
            DGRBP::Connect(CastCh->GetCastResultPin(), ResK->FindPin(TEXT("TargetChar")));
            UK2Node_CallFunction* FindP = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1200, 120);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxPctByKey"), 1040, 200)->FindPin(TEXT("LastTrackedIntoxPctByKey")), FindP->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), FindP->FindPin(TEXT("Key")));
            UK2Node_IfThenElse* BrHas = DGRBP::AddBranch(G, 1400, -40);
            DGRBP::Exec(CastCh, BrHas);
            DGRBP::Connect(FindP->GetReturnValuePin(), BrHas->GetConditionPin());

            UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SeatController"), 1560, -180);
            UK2Node_CallFunction* ValSC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1700, -180);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrSC = DGRBP::AddBranch(G, 1840, -40);
            DGRBP::Exec(BrHas, BrSC, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(ValSC->GetReturnValuePin(), BrSC->GetConditionPin());
            UK2Node_CallFunction* ClrMug = DGRBP::AddCall(G, SeatCtrlClass, TEXT("ClearConflictingDrinkEffectsAndMug"), 2040, -100);
            DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ClrMug->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastCh->GetCastResultPin(), ClrMug->FindPin(TEXT("TargetChar")));
            DGRBP::Exec(BrSC, ClrMug, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetInt = DGRBP::AddVarGet(G, TEXT("IntoxicationComponent"), 2180, 120, APlayerCharacter::StaticClass());
            DGRBP::Connect(CastCh->GetCastResultPin(), GetInt->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_DynamicCast* CastInt = DGRBP::AddCast(G, IntoxClass, 2340, -40);
            DGRBP::Connect(GetInt->FindPin(TEXT("IntoxicationComponent")), CastInt->GetCastSourcePin());
            DGRBP::Exec(ClrMug, CastInt); DGRBP::Exec(BrSC, CastInt, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* FindT = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 2340, 220);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("LastTrackedIntoxTimeByKey"), 2180, 300)->FindPin(TEXT("LastTrackedIntoxTimeByKey")), FindT->FindPin(TEXT("TargetMap")));
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), FindT->FindPin(TEXT("Key")));
            UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 2340, 320);
            UK2Node_CallFunction* Elapsed = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 2540, 240);
            DGRBP::Connect(NowT->GetReturnValuePin(), Elapsed->FindPin(TEXT("A")));
            DGRBP::Connect(FindT->FindPin(TEXT("Value")), Elapsed->FindPin(TEXT("B")));
            UK2Node_CallFunction* ElPos = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 2700, 240);
            DGRBP::Connect(Elapsed->GetReturnValuePin(), ElPos->FindPin(TEXT("A"))); ElPos->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_CallFunction* Div24 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 2860, 240);
            DGRBP::Connect(ElPos->GetReturnValuePin(), Div24->FindPin(TEXT("A"))); Div24->FindPin(TEXT("B"))->DefaultValue = TEXT("24.0");
            UK2Node_CallFunction* Drop = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 3020, 240);
            DGRBP::Connect(Div24->GetReturnValuePin(), Drop->FindPin(TEXT("A")));
            UK2Node_CallFunction* RawR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 3180, 180);
            DGRBP::Connect(FindP->FindPin(TEXT("Value")), RawR->FindPin(TEXT("A")));
            DGRBP::Connect(Drop->GetReturnValuePin(), RawR->FindPin(TEXT("B")));
            UK2Node_CallFunction* RestPct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 3340, 180);
            DGRBP::Connect(RawR->GetReturnValuePin(), RestPct->FindPin(TEXT("Value")));
            RestPct->FindPin(TEXT("Min"))->DefaultValue = TEXT("0"); RestPct->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");

            UK2Node_CallFunction* GetXP = DGRBP::AddSelfCall(G, TEXT("GetPlayerLiverXP"), 2580, -40);
            DGRBP::Connect(ResK->FindPin(TEXT("PlayerKey")), GetXP->FindPin(TEXT("PlayerKey")));
            UK2Node_CallFunction* CalcLv = DGRBP::AddCall(G, MathClass, TEXT("CalcLiverLevelFromXP"), 2820, -40);
            DGRBP::Connect(GetXP->FindPin(TEXT("TotalXP")), CalcLv->FindPin(TEXT("TotalXP")));
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bHardMode"), 2680, 100)->FindPin(TEXT("bHardMode")), CalcLv->FindPin(TEXT("bHardMode")));
            UK2Node_VariableSet* SetMax = DGRBP::AddVarSet(G, TEXT("DGRPlayerAlcoholMax"), 3060, -40, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), SetMax->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CalcLv->FindPin(TEXT("AlcoholMax")), SetMax->FindPin(TEXT("DGRPlayerAlcoholMax")));
            UK2Node_CallFunction* SetRA = DGRBP::AddCall(G, IntoxClass, TEXT("SetDGRRoundActive"), 3300, -40);
            DGRBP::Connect(CastInt->GetCastResultPin(), SetRA->FindPin(UEdGraphSchema_K2::PN_Self));
            SetRA->FindPin(TEXT("bInActive"))->DefaultValue = TEXT("true");

            UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3540, 120);
            DGRBP::Connect(RestPct->GetReturnValuePin(), Gt0->FindPin(TEXT("A"))); Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_IfThenElse* BrGt0 = DGRBP::AddBranch(G, 3700, -40);
            DGRBP::Connect(Gt0->GetReturnValuePin(), BrGt0->GetConditionPin());

            UK2Node_VariableSet* SetLK = DGRBP::AddVarSet(G, TEXT("DGRLastKnownPct"), 3920, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), SetLK->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(RestPct->GetReturnValuePin(), SetLK->FindPin(TEXT("DGRLastKnownPct")));
            UK2Node_VariableSet* S1 = DGRBP::AddVarSet(G, TEXT("bIsDGRSyncInProgress"), 4160, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), S1->FindPin(UEdGraphSchema_K2::PN_Self)); S1->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("true");
            UK2Node_VariableSet* O1 = DGRBP::AddVarSet(G, TEXT("bUseDGRSyncOverride"), 4380, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), O1->FindPin(UEdGraphSchema_K2::PN_Self)); O1->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("true");
            UK2Node_VariableSet* OP = DGRBP::AddVarSet(G, TEXT("OverrideNextAlcoholPct"), 4600, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), OP->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(RestPct->GetReturnValuePin(), OP->FindPin(TEXT("OverrideNextAlcoholPct")));
            UK2Node_VariableGet* GetAsset = DGRBP::AddVarGet(G, TEXT("DGRSyncDrinkAsset"), 4640, 80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), GetAsset->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* Cons = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), 4840, -80);
            DGRBP::Connect(CastInt->GetCastResultPin(), Cons->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(GetAsset->FindPin(TEXT("DGRSyncDrinkAsset")), Cons->FindPin(TEXT("Drinkable")));
            UK2Node_VariableSet* O0 = DGRBP::AddVarSet(G, TEXT("bUseDGRSyncOverride"), 5080, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), O0->FindPin(UEdGraphSchema_K2::PN_Self)); O0->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* S0 = DGRBP::AddVarSet(G, TEXT("bIsDGRSyncInProgress"), 5300, -80, IntoxClass);
            DGRBP::Connect(CastInt->GetCastResultPin(), S0->FindPin(UEdGraphSchema_K2::PN_Self)); S0->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("false");

            DGRBP::Exec(CastInt, GetXP); DGRBP::Exec(GetXP, CalcLv);
            DGRBP::Exec(CalcLv, SetMax); DGRBP::Exec(SetMax, SetRA); DGRBP::Exec(SetRA, BrGt0);
            DGRBP::Exec(BrGt0, SetLK, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(SetLK, S1); DGRBP::Exec(S1, O1); DGRBP::Exec(O1, OP);
            DGRBP::Exec(OP, Cons); DGRBP::Exec(Cons, O0); DGRBP::Exec(O0, S0);
        }
    }
    // --- Function: Server_HandleCashOutRequest(RequesterPS: APlayerState*) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleCashOutRequest"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);

        UK2Node_VariableGet* GetInter = DGRBP::AddVarGet(G, TEXT("bInIntermission"), 200, 120);
        UK2Node_IfThenElse* BrInter = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrInter);
        DGRBP::Connect(GetInter->FindPin(TEXT("bInIntermission")), BrInter->GetConditionPin());

        // Lookup requester's PlayerBridge in PlayerBridges
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 540, 140);
        UK2Node_CallFunction* MapFind = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 740, 140);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFind->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InPS, MapFind->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrFound = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(BrInter, BrFound, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(MapFind->GetReturnValuePin(), BrFound->GetConditionPin());

        // Require registered PlayerKey before reading/mutating *ByKey SSOT (prevents PlayerName vs PlayerName_Guid split)
        UK2Node_CallFunction* FindRegC = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerKeysByState"), InPS, 1020, -220);
        UK2Node_IfThenElse* BrRegC = DGRBP::AddBranch(G, 1060, -40);
        DGRBP::Exec(BrFound, BrRegC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(FindRegC->GetReturnValuePin(), BrRegC->GetConditionPin());

        UK2Node_CallFunction* PrintUnregC = DGRBP::AddPrint(
            G, TEXT("[DGR WARNING] Server_HandleCashOutRequest blocked: PlayerKey not yet registered"), 1180, -340, false);
        UK2Node_CallFunction* NoticeUnregC = DGRBP::AddCall(G, BridgeClass, TEXT("Client_ShowBarMenuNotice"), 1480, -340);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), NoticeUnregC->FindPin(UEdGraphSchema_K2::PN_Self));
        NoticeUnregC->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Профиль ещё не зарегистрирован");
        DGRBP::Exec(BrRegC, PrintUnregC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PrintUnregC, NoticeUnregC);

        // Resolve authoritative PlayerKey and read eligibility & coin balance directly from *ByKey SSOT
        UK2Node_CallFunction* CashKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForPS"), 1020, 260);
        DGRBP::Connect(InPS, CashKey->FindPin(TEXT("TargetPS")));
        UK2Node_CallFunction* EnsCash = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 1180, 0);
        DGRBP::Connect(CashKey->FindPin(TEXT("PlayerKey")), EnsCash->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* GetCoinsSSOT = DGRBP::AddSelfCall(G, TEXT("GetPlayerCoins"), 1440, 0);
        DGRBP::Connect(CashKey->FindPin(TEXT("PlayerKey")), GetCoinsSSOT->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(BrRegC, EnsCash, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(EnsCash, GetCoinsSSOT);

        UK2Node_CallFunction* FindWon = DGRPlayerProgressSSOT::WireMapFind(G, TEXT("PlayerParticipatedWonByKey"), CashKey->FindPin(TEXT("PlayerKey")), 1380, 160);
        UK2Node_CallFunction* HasWon = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1580, 160);
        DGRBP::Connect(FindWon->GetReturnValuePin(), HasWon->FindPin(TEXT("A")));
        DGRBP::Connect(FindWon->FindPin(TEXT("Value")), HasWon->FindPin(TEXT("B")));

        UK2Node_CallFunction* CoinsGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1580, 260);
        DGRBP::Connect(GetCoinsSSOT->FindPin(TEXT("Coins")), CoinsGt0->FindPin(TEXT("A")));
        CoinsGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* Eligible = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1760, 200);
        DGRBP::Connect(HasWon->GetReturnValuePin(), Eligible->FindPin(TEXT("A")));
        DGRBP::Connect(CoinsGt0->GetReturnValuePin(), Eligible->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrElig = DGRBP::AddBranch(G, 1880, 0);
        DGRBP::Exec(GetCoinsSSOT, BrElig);
        DGRBP::Connect(Eligible->GetReturnValuePin(), BrElig->GetConditionPin());

        // Compute ExchangeRate(LastWonLevel, bHardMode): L1=5.5, L2=8, L3=12, L4=18, L5+=25, Hard x1.25
        UK2Node_VariableGet* GetWonLvl = DGRBP::AddVarGet(G, TEXT("LastWonLevel"), 1820, 320);
        UK2Node_VariableGet* GetHard = DGRBP::AddVarGet(G, TEXT("bHardMode"), 1820, 420);
        auto CmpL = [&](const TCHAR* Op, int32 Val, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, 2040, Y);
            DGRBP::Connect(GetWonLvl->FindPin(TEXT("LastWonLevel")), N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return N->GetReturnValuePin();
        };
        UEdGraphPin* Ge5 = CmpL(TEXT("GreaterEqual_IntInt"), 5, 220);
        UEdGraphPin* Eq4 = CmpL(TEXT("EqualEqual_IntInt"), 4, 300);
        UEdGraphPin* Eq3 = CmpL(TEXT("EqualEqual_IntInt"), 3, 380);
        UEdGraphPin* Eq2 = CmpL(TEXT("EqualEqual_IntInt"), 2, 460);

        UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2280, 460);
        S2->FindPin(TEXT("A"))->DefaultValue = TEXT("8.0");
        S2->FindPin(TEXT("B"))->DefaultValue = TEXT("5.5");
        DGRBP::Connect(Eq2, S2->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2480, 380);
        S3->FindPin(TEXT("A"))->DefaultValue = TEXT("12.0");
        DGRBP::Connect(S2->GetReturnValuePin(), S3->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3, S3->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2680, 300);
        S4->FindPin(TEXT("A"))->DefaultValue = TEXT("18.0");
        DGRBP::Connect(S3->GetReturnValuePin(), S4->FindPin(TEXT("B")));
        DGRBP::Connect(Eq4, S4->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* S5 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2880, 220);
        S5->FindPin(TEXT("A"))->DefaultValue = TEXT("25.0");
        DGRBP::Connect(S4->GetReturnValuePin(), S5->FindPin(TEXT("B")));
        DGRBP::Connect(Ge5, S5->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* HMult = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 2880, 400);
        HMult->FindPin(TEXT("A"))->DefaultValue = TEXT("1.25");
        HMult->FindPin(TEXT("B"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(GetHard->FindPin(TEXT("bHardMode")), HMult->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* RateF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3100, 280);
        DGRBP::Connect(S5->GetReturnValuePin(), RateF->FindPin(TEXT("A")));
        DGRBP::Connect(HMult->GetReturnValuePin(), RateF->FindPin(TEXT("B")));

        UK2Node_CallFunction* CoinsF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 3100, 180);
        DGRBP::Connect(GetCoinsSSOT->FindPin(TEXT("Coins")), CoinsF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RawPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3300, 220);
        DGRBP::Connect(CoinsF->GetReturnValuePin(), RawPay->FindPin(TEXT("A")));
        DGRBP::Connect(RateF->GetReturnValuePin(), RawPay->FindPin(TEXT("B")));
        UK2Node_CallFunction* FloorPay = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 3480, 220);
        DGRBP::Connect(RawPay->GetReturnValuePin(), FloorPay->FindPin(TEXT("A")));

        // Apply per-player payout, zero *ByKey SSOT maps, and sync economy to PlayerBridge
        UK2Node_VariableSet* SetPay = DGRBP::AddVarSet(G, TEXT("LastCashOutPayout"), 2160, 0, BridgeClass);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), SetPay->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FloorPay->GetReturnValuePin(), SetPay->FindPin(TEXT("LastCashOutPayout")));
        DGRBP::Exec(BrElig, SetPay, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* ZKeyC = DGRPlayerProgressSSOT::WireMapAdd(G, TEXT("PlayerHellCoinsByKey"), CashKey->FindPin(TEXT("PlayerKey")), nullptr, TEXT("0"), 2520, 0);
        UK2Node_CallFunction* ZKeyP = DGRPlayerProgressSSOT::WireMapAdd(G, TEXT("PlayerHasPaidEntryByKey"), CashKey->FindPin(TEXT("PlayerKey")), nullptr, TEXT("false"), 2800, 0);
        UK2Node_CallFunction* ZKeyW = DGRPlayerProgressSSOT::WireMapAdd(G, TEXT("PlayerParticipatedWonByKey"), CashKey->FindPin(TEXT("PlayerKey")), nullptr, TEXT("false"), 3080, 0);
        UK2Node_CallFunction* SyncBr = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 3400, 0);
        DGRBP::Connect(CashKey->FindPin(TEXT("PlayerKey")), SyncBr->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(SetPay, ZKeyC); DGRBP::Exec(ZKeyC, ZKeyP); DGRBP::Exec(ZKeyP, ZKeyW); DGRBP::Exec(ZKeyW, SyncBr);

        UK2Node_VariableGet* GetCC = DGRBP::AddVarGet(G, TEXT("CashOutRequestCount"), 3860, 120);
        UK2Node_CallFunction* IncCC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4020, 120);
        DGRBP::Connect(GetCC->FindPin(TEXT("CashOutRequestCount")), IncCC->FindPin(TEXT("A")));
        IncCC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCC = DGRBP::AddVarSet(G, TEXT("CashOutRequestCount"), 3960, 0);
        DGRBP::Connect(IncCC->GetReturnValuePin(), SetCC->FindPin(TEXT("CashOutRequestCount")));
        DGRBP::Exec(SyncBr, SetCC);

        // Pass cached LastCashOutPayout (NOT pure FloorPay which would re-evaluate after ZeroCoins!)
        UK2Node_CallFunction* CallGrant = DGRBP::AddCall(G, BridgeClass, TEXT("Client_GrantCreditsPayout"), 4240, 0);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), CallGrant->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SetPay->FindPin(TEXT("Output_Get")), CallGrant->FindPin(TEXT("CreditsPayout")));
        DGRBP::Exec(SetCC, CallGrant);

        UK2Node_CallFunction* CallRefClient = DGRBP::AddCall(G, BridgeClass, TEXT("Client_RefreshBarMenuPanel"), 4560, 0);
        DGRBP::Connect(MapFind->FindPin(TEXT("Value")), CallRefClient->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CallGrant, CallRefClient);

        UK2Node_CallFunction* PrintCash = DGRBP::AddPrint(G, TEXT("[DGR_MOD] CashOut request processed"), 4880, 0, false);
        DGRBP::Exec(CallRefClient, PrintCash);
    }

    // --- Session 6 CoinFlip RPC handler ---
    // Function: Server_HandleStopCoinFlip(RequesterPS, ClientStopPhase)
    // Authoritative owner check: RequesterPS must match BattleCore->ActiveDrinkerChar->PlayerState!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("Server_HandleStopCoinFlip"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("RequesterPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(
            TEXT("ClientStopPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetBC = DGRBP::AddVarGet(G, TEXT("BattleCore"), 180, 140);
        UK2Node_CallFunction* ValBC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), ValBC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* ValPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 220);
        DGRBP::Connect(InPS, ValPS->FindPin(TEXT("Object")));
        UK2Node_CallFunction* And1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 540, 180);
        DGRBP::Connect(ValBC->GetReturnValuePin(), And1->FindPin(TEXT("A")));
        DGRBP::Connect(ValPS->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrBC = DGRBP::AddBranch(G, 720, 0);
        DGRBP::Exec(Entry, BrBC);
        DGRBP::Connect(And1->GetReturnValuePin(), BrBC->GetConditionPin());

        // Check ActiveDrinkerChar valid & ActiveDrinkerChar->PlayerState == RequesterPS
        UK2Node_VariableGet* GetDr = DGRBP::AddVarGet(G, TEXT("ActiveDrinkerChar"), 920, 140, CoreClass);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), GetDr->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValDr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1140, 140);
        DGRBP::Connect(GetDr->FindPin(TEXT("ActiveDrinkerChar")), ValDr->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrDr = DGRBP::AddBranch(G, 1340, -40);
        DGRBP::Exec(BrBC, BrDr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValDr->GetReturnValuePin(), BrDr->GetConditionPin());

        UK2Node_VariableGet* GetDrPS = DGRBP::AddVarGet(G, TEXT("PlayerState"), 1540, 140, APawn::StaticClass());
        DGRBP::Connect(GetDr->FindPin(TEXT("ActiveDrinkerChar")), GetDrPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* EqPS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 1760, 140);
        DGRBP::Connect(GetDrPS->FindPin(TEXT("PlayerState")), EqPS->FindPin(TEXT("A")));
        DGRBP::Connect(InPS, EqPS->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrOwn = DGRBP::AddBranch(G, 1980, -40);
        DGRBP::Exec(BrDr, BrOwn, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(EqPS->GetReturnValuePin(), BrOwn->GetConditionPin());

        UK2Node_CallFunction* CallCF = DGRBP::AddCall(G, CoreClass, TEXT("CompleteCoinFlip"), 2260, -80);
        DGRBP::Connect(GetBC->FindPin(TEXT("BattleCore")), CallCF->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(InPhase, CallCF->FindPin(TEXT("ClientStopPhase")));
        DGRBP::Exec(BrOwn, CallCF, UEdGraphSchema_K2::PN_Then);
    }

    return true;
}

inline bool AddCoreAndEventGraph(
    UBlueprint* GMBP, UClass* BridgeClass, UClass* FemmeClass, UClass* SubtitlesClass,
    UClass* CounterClass, UClass* JukeboxCtrlClass, UClass* SeatCtrlClass,
    UClass* MathClass, UClass* DeckClass, UClass* VFXClass, UClass* CoinClass, UClass* CoreClass,
    UClass* IntoxClass, UClass* LocClass, UClass* SoulMgrClass, UK2Node_CustomEvent* EvMcSpeak, UK2Node_CustomEvent* EvCloseMenus,
    UK2Node_CustomEvent* EvInitS5, UK2Node_CustomEvent* EvInitS6, FString& OutErr) {
    (void)SubtitlesClass;
    // --- Session 4 core functions + EventGraph (BeginPlay, Lloyd hide, TipJar, Greet, PollPlayerArray) ---
    // --- Function: IsLloydVisualComponent(CompName: FString) -> bool ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("IsLloydVisualComponent"), Entry);
        UEdGraphPin* InName = Entry->CreateUserDefinedPin(
            TEXT("CompName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_FunctionResult* Result = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1400, 0);
        if (!Result->FindPin(UEdGraphSchema_K2::PN_Execute)) {
            Result->AllocateDefaultPins();
        }
        UEdGraphPin* OutMatch = Result->CreateUserDefinedPin(
            TEXT("bIsLloydVisual"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);

        const TArray<FString> Prefixes = {
            TEXT("BartenderMesh"),
            TEXT("Hat_"),
            TEXT("SM_XmasCapStandalone"),
            TEXT("SK_Moustache"),
            TEXT("SupporterParticleSystem"),
            TEXT("Cable1"),
            TEXT("Cable2"),
            TEXT("Cable3")
        };

        TArray<UEdGraphPin*> Checks;
        for (int32 i = 0; i < Prefixes.Num(); ++i) {
            UK2Node_CallFunction* SW = DGRBP::AddCall(
                G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), 300, i * 110);
            DGRBP::Connect(InName, SW->FindPin(TEXT("SourceString")));
            SW->FindPin(TEXT("InPrefix"))->DefaultValue = Prefixes[i];
            SW->FindPin(TEXT("SearchCase"))->DefaultValue = TEXT("IgnoreCase");
            Checks.Add(SW->GetReturnValuePin());
        }

        UEdGraphPin* AnyMatch = WireOrChain(G, Checks, 600, 200);
        DGRBP::Connect(AnyMatch, OutMatch);
        DGRBP::Exec(Entry, Result);
    }

    // --- Function: HideLloydVisuals() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("HideLloydVisuals"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Comps"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UActorComponent::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Count"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // If !bHideLloydVisuals -> return
        UK2Node_VariableGet* GetHideFlag = DGRBP::AddVarGet(G, TEXT("bHideLloydVisuals"), 150, 120);
        UK2Node_IfThenElse* BrFlag = DGRBP::AddBranch(G, 320, 0);
        DGRBP::Exec(Entry, BrFlag);
        DGRBP::Connect(GetHideFlag->FindPin(TEXT("bHideLloydVisuals")), BrFlag->GetConditionPin());

        // Check if BartenderActor is valid; if not, GetActorOfClass(ASpaceRigBar)
        UK2Node_VariableGet* GetBar1 = DGRBP::AddVarGet(G, TEXT("BartenderActor"), 480, 140);
        UK2Node_CallFunction* IsValidBar1 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 620, 140);
        DGRBP::Connect(GetBar1->FindPin(TEXT("BartenderActor")), IsValidBar1->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasBar = DGRBP::AddBranch(G, 780, 0);
        DGRBP::Exec(BrFlag, BrHasBar, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsValidBar1->GetReturnValuePin(), BrHasBar->GetConditionPin());

        // False branch: find ASpaceRigBar and cache
        UK2Node_CallFunction* FindBar = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 960, 180);
        FindBar->FindPin(TEXT("ActorClass"))->DefaultObject = ASpaceRigBar::StaticClass();
        UK2Node_DynamicCast* CastBar = DGRBP::AddCast(G, ASpaceRigBar::StaticClass(), 1200, 180);
        DGRBP::Connect(FindBar->GetReturnValuePin(), CastBar->GetCastSourcePin());
        UK2Node_VariableSet* SetBar = DGRBP::AddVarSet(G, TEXT("BartenderActor"), 1440, 180);
        DGRBP::Connect(CastBar->GetCastResultPin(), SetBar->FindPin(TEXT("BartenderActor")));
        DGRBP::Exec(BrHasBar, FindBar, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(FindBar, CastBar);
        DGRBP::Exec(CastBar, SetBar);

        // Merge point: re-check BartenderActor valid
        UK2Node_VariableGet* GetBar2 = DGRBP::AddVarGet(G, TEXT("BartenderActor"), 1650, 140);
        UK2Node_CallFunction* IsValidBar2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1800, 140);
        DGRBP::Connect(GetBar2->FindPin(TEXT("BartenderActor")), IsValidBar2->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValidBar2 = DGRBP::AddBranch(G, 1980, 0);
        DGRBP::Exec(BrHasBar, BrValidBar2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBar, BrValidBar2);
        DGRBP::Connect(IsValidBar2->GetReturnValuePin(), BrValidBar2->GetConditionPin());

        // GetComponentsByClass(USceneComponent) -> L_Comps
        UK2Node_CallFunction* GetComps = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), 2200, 0);
        DGRBP::Connect(GetBar2->FindPin(TEXT("BartenderActor")), GetComps->FindPin(UEdGraphSchema_K2::PN_Self));
        GetComps->FindPin(TEXT("ComponentClass"))->DefaultObject = USceneComponent::StaticClass();

        UK2Node_VariableSet* SetComps = DGRBP::AddLocalVarSet(G, G, TEXT("L_Comps"), 2480, 0);
        DGRBP::Connect(GetComps->GetReturnValuePin(), SetComps->FindPin(TEXT("L_Comps")));
        DGRBP::Exec(BrValidBar2, SetComps, UEdGraphSchema_K2::PN_Then);

        // L_Idx = 0; L_Count = 0
        UK2Node_VariableSet* ResetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2720, 0);
        ResetIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* ResetCnt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Count"), 2920, 0);
        ResetCnt->FindPin(TEXT("L_Count"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetComps, ResetIdx);
        DGRBP::Exec(ResetIdx, ResetCnt);

        // Loop condition: L_Idx < L_Comps.Length()
        UK2Node_VariableGet* GetCompsLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Comps"), 3100, 220);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3280, 220);
        DGRBP::Connect(GetCompsLoop->FindPin(TEXT("L_Comps")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdxLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 3280, 120);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3480, 150);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 3680, 0);
        DGRBP::Exec(ResetCnt, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop end (False): LloydHiddenCount = L_Count
        UK2Node_VariableGet* GetCntEnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_Count"), 3850, 320);
        UK2Node_VariableSet* SetHiddenCnt = DGRBP::AddVarSet(G, TEXT("LloydHiddenCount"), 4020, 320);
        DGRBP::Connect(GetCntEnd->FindPin(TEXT("L_Count")), SetHiddenCnt->FindPin(TEXT("LloydHiddenCount")));
        DGRBP::Exec(BrLoop, SetHiddenCnt, UEdGraphSchema_K2::PN_Else);

        // Loop body (True): Comp = L_Comps[L_Idx]
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3900, 120);
        DGRBP::Connect(GetCompsLoop->FindPin(TEXT("L_Comps")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetObjName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 4120, 120);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetObjName->FindPin(TEXT("Object")));

        UK2Node_CallFunction* IsLloyd = DGRBP::AddSelfCall(G, TEXT("IsLloydVisualComponent"), 4360, 120);
        DGRBP::Connect(GetObjName->GetReturnValuePin(), IsLloyd->FindPin(TEXT("CompName")));

        UK2Node_IfThenElse* BrMatch = DGRBP::AddBranch(G, 4620, 0);
        DGRBP::Exec(BrLoop, IsLloyd, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(IsLloyd, BrMatch);
        DGRBP::Connect(IsLloyd->FindPin(TEXT("bIsLloydVisual")), BrMatch->GetConditionPin());

        // Match -> Cast<USceneComponent> -> SetVisibility(false, true), SetHiddenInGame(true, true), L_Count++
        UK2Node_DynamicCast* CastSC = DGRBP::AddCast(G, USceneComponent::StaticClass(), 4820, -80);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastSC->GetCastSourcePin());

        UK2Node_CallFunction* SetVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 5060, -80);
        DGRBP::Connect(CastSC->GetCastResultPin(), SetVis->FindPin(UEdGraphSchema_K2::PN_Self));
        SetVis->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        SetVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* SetHid = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetHiddenInGame"), 5320, -80);
        DGRBP::Connect(CastSC->GetCastResultPin(), SetHid->FindPin(UEdGraphSchema_K2::PN_Self));
        SetHid->FindPin(TEXT("NewHidden"))->DefaultValue = TEXT("true");
        SetHid->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");

        UK2Node_VariableGet* GetCntBody = DGRBP::AddLocalVarGet(G, G, TEXT("L_Count"), 5540, 40);
        UK2Node_CallFunction* AddCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5680, 40);
        DGRBP::Connect(GetCntBody->FindPin(TEXT("L_Count")), AddCnt->FindPin(TEXT("A")));
        AddCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncCnt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Count"), 5860, -80);
        DGRBP::Connect(AddCnt->GetReturnValuePin(), IncCnt->FindPin(TEXT("L_Count")));

        DGRBP::Exec(BrMatch, CastSC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastSC, SetVis);
        DGRBP::Exec(SetVis, SetHid);
        DGRBP::Exec(SetHid, IncCnt);

        // Next iteration: L_Idx = L_Idx + 1 -> BrLoop
        UK2Node_CallFunction* AddIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6020, 160);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), AddIdx->FindPin(TEXT("A")));
        AddIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 6200, 0);
        DGRBP::Connect(AddIdx->GetReturnValuePin(), IncIdx->FindPin(TEXT("L_Idx")));

        DGRBP::Exec(IncCnt, IncIdx);
        DGRBP::Exec(CastSC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrMatch, IncIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncIdx, BrLoop);
    }

    // --- OnRep_bHideLloydVisuals ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(GMBP, TEXT("OnRep_bHideLloydVisuals"), Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(G, TEXT("HideLloydVisuals"), 280, 0);
        DGRBP::Exec(Entry, CallHide);
    }

    // --- Function: RegisterPlayerClientId(InPlayerState: APlayerState*, InClientGuid: FString) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("RegisterPlayerClientId"), Entry);
        UEdGraphPin* InPS = Entry->CreateUserDefinedPin(
            TEXT("InPlayerState"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()), EGPD_Output);
        UEdGraphPin* InGuid = Entry->CreateUserDefinedPin(
            TEXT("InClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* IsValidPS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 220, 120);
        DGRBP::Connect(InPS, IsValidPS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValid = DGRBP::AddBranch(G, 400, 0);
        DGRBP::Exec(Entry, BrValid);
        DGRBP::Connect(IsValidPS->GetReturnValuePin(), BrValid->GetConditionPin());

        // PlayerKey = PlayerName + "_" + ClientGuid
        UK2Node_CallFunction* GetName = DGRBP::AddCall(G, APlayerState::StaticClass(), TEXT("GetPlayerName"), 560, 160);
        DGRBP::Connect(InPS, GetName->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Concat1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 780, 160);
        DGRBP::Connect(GetName->GetReturnValuePin(), Concat1->FindPin(TEXT("A")));
        Concat1->FindPin(TEXT("B"))->DefaultValue = TEXT("_");

        UK2Node_CallFunction* Concat2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 980, 160);
        DGRBP::Connect(Concat1->GetReturnValuePin(), Concat2->FindPin(TEXT("A")));
        DGRBP::Connect(InGuid, Concat2->FindPin(TEXT("B")));

        // PlayerKeysByState.Add(InPS, PlayerKey) -> initialize per-player SSOT & sync economy to PlayerBridge (supports reconnect!)
        UK2Node_VariableGet* GetKeysMap = DGRBP::AddVarGet(G, TEXT("PlayerKeysByState"), 1020, -120);
        UK2Node_CallFunction* MapAdd = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1220, 0);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapAdd->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(InPS, MapAdd->FindPin(TEXT("Key")));
        DGRBP::Connect(Concat2->GetReturnValuePin(), MapAdd->FindPin(TEXT("Value")));
        DGRBP::Exec(BrValid, MapAdd, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* EnsReg = DGRBP::AddSelfCall(G, TEXT("EnsurePlayerProgressInitialized"), 1480, 0);
        DGRBP::Connect(Concat2->GetReturnValuePin(), EnsReg->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* SyncReg = DGRBP::AddSelfCall(G, TEXT("SyncBridgeEconomyFromKey"), 1760, 0);
        DGRBP::Connect(Concat2->GetReturnValuePin(), SyncReg->FindPin(TEXT("PlayerKey")));

        // PrintString("[DGR_MOD] Registered PlayerKey=" + PlayerKey)
        UK2Node_CallFunction* ConcatLog = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1840, 160);
        ConcatLog->FindPin(TEXT("A"))->DefaultValue = TEXT("[DGR_MOD] Registered PlayerKey=");
        DGRBP::Connect(Concat2->GetReturnValuePin(), ConcatLog->FindPin(TEXT("B")));

        UK2Node_CallFunction* Print = DGRBP::AddPrint(G, TEXT(""), 2080, 0, false);
        DGRBP::Connect(ConcatLog->GetReturnValuePin(), Print->FindPin(TEXT("InString")));
        DGRBP::Exec(MapAdd, EnsReg);
        DGRBP::Exec(EnsReg, SyncReg);
        DGRBP::Exec(SyncReg, Print);
    }

    // --- EventGraph: BeginPlay, EnforceLloydHidden, PollPlayerArray, HandlePlayerStateDestroyed, HandlePlayerCharacterPossesed ---
    UEdGraph* EG = DGRBP::RequireEventGraph(GMBP, OutErr); if (!EG) return false;

    // Custom events
    UK2Node_CustomEvent* EvEnforce = DGRBP::AddCustomEvent(EG, TEXT("EnforceLloydHidden"), 0, 0, 420);
    {
        UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(EG, TEXT("HideLloydVisuals"), 280, 420);
        DGRBP::Exec(EvEnforce, CallHide);
    }

    UK2Node_CustomEvent* EvPossessed = DGRBP::AddCustomEvent(EG, TEXT("HandlePlayerCharacterPossesed"), 0, 0, 640);
    UEdGraphPin* PossPawnPin = DGRBP::AddCustomEventParam(
        EvPossessed, TEXT("Pawn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APawn::StaticClass()));
    {
        UK2Node_CallFunction* RestorePos = DGRBP::AddSelfCall(EG, TEXT("RestorePlayerIntoxAfterPossess"), 340, 640);
        DGRBP::Connect(PossPawnPin, RestorePos->FindPin(TEXT("InPawn")));
        DGRBP::Exec(EvPossessed, RestorePos);
    }

    UK2Node_CustomEvent* EvPSDestroyed = DGRBP::AddCustomEvent(EG, TEXT("HandlePlayerStateDestroyed"), 0, 0, 900);
    UEdGraphPin* DestroyedActorPin = DGRBP::AddCustomEventParam(
        EvPSDestroyed, TEXT("DestroyedActor"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass()));
    {
        UK2Node_DynamicCast* CastPS = DGRBP::AddCast(EG, APlayerState::StaticClass(), 300, 900);
        DGRBP::Exec(EvPSDestroyed, CastPS);
        DGRBP::Connect(DestroyedActorPin, CastPS->GetCastSourcePin());

        // Find PlayerKey in PlayerKeysByState -> save DisconnectTimestamp
        UK2Node_VariableGet* GetKeysMap = DGRBP::AddVarGet(EG, TEXT("PlayerKeysByState"), 560, 1080);
        UK2Node_CallFunction* MapFindKey = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 760, 1040);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapFindKey->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapFindKey->FindPin(TEXT("Key")));

        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(EG, 3, 600, 900);
        DGRBP::Exec(CastPS, Seq);

        // Seq 0: record DisconnectTimestamp if key found, then remove PlayerState from PlayerKeysByState
        UK2Node_IfThenElse* BrKeyFound = DGRBP::AddBranch(EG, 980, 900);
        DGRBP::Exec(Seq, BrKeyFound, TEXT("then_0"));
        DGRBP::Connect(MapFindKey->GetReturnValuePin(), BrKeyFound->GetConditionPin());

        UK2Node_CallFunction* GetTime = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 1180, 1060);
        UK2Node_VariableGet* GetDiscMap = DGRBP::AddVarGet(EG, TEXT("DisconnectTimestamps"), 1180, 980);
        UK2Node_CallFunction* MapAddDisc = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 1420, 900);
        DGRBP::Connect(GetDiscMap->FindPin(TEXT("DisconnectTimestamps")), MapAddDisc->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(MapFindKey->FindPin(TEXT("Value")), MapAddDisc->FindPin(TEXT("Key")));
        DGRBP::Connect(GetTime->GetReturnValuePin(), MapAddDisc->FindPin(TEXT("Value")));
        DGRBP::Exec(BrKeyFound, MapAddDisc, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* MapRemKey = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 1720, 900);
        DGRBP::Connect(GetKeysMap->FindPin(TEXT("PlayerKeysByState")), MapRemKey->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapRemKey->FindPin(TEXT("Key")));
        UK2Node_CallFunction* CallDiscWipe = DGRBP::AddSelfCall(EG, TEXT("HandlePlayerDisconnectedDuringWipe"), 1660, 840);
        DGRBP::Connect(MapFindKey->FindPin(TEXT("Value")), CallDiscWipe->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(MapAddDisc, CallDiscWipe);
        DGRBP::Exec(CallDiscWipe, MapRemKey);

        // Seq 1: destroy and remove PlayerBridge
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(EG, TEXT("PlayerBridges"), 820, 1280);
        UK2Node_CallFunction* MapFindBr = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1020, 1260);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapFindBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapFindBr->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrHasBr = DGRBP::AddBranch(EG, 1240, 1200);
        DGRBP::Exec(Seq, BrHasBr, TEXT("then_1"));
        DGRBP::Connect(MapFindBr->GetReturnValuePin(), BrHasBr->GetConditionPin());

        UK2Node_CallFunction* DestroyBr = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_DestroyActor"), 1480, 1200);
        DGRBP::Connect(MapFindBr->FindPin(TEXT("Value")), DestroyBr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrHasBr, DestroyBr, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* MapRemBr = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Remove"), 1720, 1200);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapRemBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(CastPS->GetCastResultPin(), MapRemBr->FindPin(TEXT("Key")));
        DGRBP::Exec(DestroyBr, MapRemBr);

        // Seq 2: remove owning AFSDPlayerController from BoundControllers to prevent stale UObject retention
        UK2Node_CallFunction* GetPSOwn = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetOwner"), 820, 1460);
        DGRBP::Connect(CastPS->GetCastResultPin(), GetPSOwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastFsdPCDel = DGRBP::AddCast(EG, AFSDPlayerController::StaticClass(), 1060, 1440);
        DGRBP::Connect(GetPSOwn->GetReturnValuePin(), CastFsdPCDel->GetCastSourcePin());
        DGRBP::Exec(Seq, CastFsdPCDel, TEXT("then_2"));

        UK2Node_VariableGet* GetBoundDel = DGRBP::AddVarGet(EG, TEXT("BoundControllers"), 1320, 1520);
        UK2Node_CallArrayFunction* ArrRemPC = DGRBP::AddArrayCall(EG, TEXT("Array_RemoveItem"), 1540, 1440);
        DGRBP::Connect(GetBoundDel->FindPin(TEXT("BoundControllers")), ArrRemPC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPCDel->GetCastResultPin(), ArrRemPC->FindPin(TEXT("Item")));
        DGRBP::Exec(CastFsdPCDel, ArrRemPC);
    }

    // --- Function: PollPlayerArray() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("PollPlayerArray"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Players"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_PS"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerState::StaticClass()));

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetGameState"), 200, 120);
        UK2Node_CallFunction* IsValidGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 120);
        DGRBP::Connect(GetGS->GetReturnValuePin(), IsValidGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(IsValidGS->GetReturnValuePin(), BrGS->GetConditionPin());

        // Read AGameStateBase::PlayerArray
        UK2Node_VariableGet* GetPA = DGRBP::AddVarGet(G, TEXT("PlayerArray"), 760, 140, AGameStateBase::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetPA->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableSet* SetPlayers = DGRBP::AddLocalVarSet(G, G, TEXT("L_Players"), 980, 0);
        DGRBP::Connect(GetPA->FindPin(TEXT("PlayerArray")), SetPlayers->FindPin(TEXT("L_Players")));
        DGRBP::Exec(BrGS, SetPlayers, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ResetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1220, 0);
        ResetIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetPlayers, ResetIdx);

        // Loop condition: L_Idx < L_Players.Length()
        UK2Node_VariableGet* GetPLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Players"), 1420, 220);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1600, 220);
        DGRBP::Connect(GetPLoop->FindPin(TEXT("L_Players")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdxLoop = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1600, 120);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1800, 150);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2000, 0);
        DGRBP::Exec(ResetIdx, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        // Loop body: L_PS = L_Players[L_Idx]
        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2220, 140);
        DGRBP::Connect(GetPLoop->FindPin(TEXT("L_Players")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetPS = DGRBP::AddLocalVarSet(G, G, TEXT("L_PS"), 2460, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), SetPS->FindPin(TEXT("L_PS")));
        DGRBP::Exec(BrLoop, SetPS, UEdGraphSchema_K2::PN_Then);

        // Next iteration helper node
        UK2Node_CallFunction* AddIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4400, 260);
        DGRBP::Connect(GetIdxLoop->FindPin(TEXT("L_Idx")), AddIdx->FindPin(TEXT("A")));
        AddIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4600, 200);
        DGRBP::Connect(AddIdx->GetReturnValuePin(), IncIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(IncIdx, BrLoop);

        // Check if PlayerBridges already contains L_PS
        UK2Node_VariableGet* GetPS = DGRBP::AddLocalVarGet(G, G, TEXT("L_PS"), 2640, 180);
        UK2Node_VariableGet* GetBrMap = DGRBP::AddVarGet(G, TEXT("PlayerBridges"), 2640, 100);
        UK2Node_CallFunction* MapContains = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Contains"), 2860, 120);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapContains->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), MapContains->FindPin(TEXT("Key")));

        UK2Node_IfThenElse* BrExists = DGRBP::AddBranch(G, 3080, 0);
        DGRBP::Exec(SetPS, BrExists);
        DGRBP::Connect(MapContains->GetReturnValuePin(), BrExists->GetConditionPin());
        // Already tracked -> next
        DGRBP::Exec(BrExists, IncIdx, UEdGraphSchema_K2::PN_Then);

        // Not tracked -> GetOwner() -> Cast<APlayerController>
        UK2Node_CallFunction* GetOwner = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetOwner"), 3280, 140);
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), GetOwner->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(G, APlayerController::StaticClass(), 3500, 0);
        DGRBP::Exec(BrExists, CastPC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(GetOwner->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(CastPC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);

        // Spawn BP_DGR_PlayerBridge with Owner = PC
        UK2Node_SpawnActorFromClass* SpawnBr = DGRBP::AddSpawnActor(G, BridgeClass, 3760, 0);
        DGRBP::Exec(CastPC, SpawnBr);
        DGRBP::Connect(CastPC->GetCastResultPin(), SpawnBr->FindPin(TEXT("Owner")));

        // Set Bridge->OwnerPlayerState = L_PS
        UK2Node_VariableSet* SetBrPS = DGRBP::AddVarSet(G, TEXT("OwnerPlayerState"), 4060, 0, BridgeClass);
        DGRBP::Connect(SpawnBr->GetResultPin(), SetBrPS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), SetBrPS->FindPin(TEXT("OwnerPlayerState")));
        DGRBP::Exec(SpawnBr, SetBrPS);

        // PlayerBridges.Add(L_PS, Bridge)
        UK2Node_CallFunction* MapAddBr = DGRBP::AddCall(G, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), 4320, 0);
        DGRBP::Connect(GetBrMap->FindPin(TEXT("PlayerBridges")), MapAddBr->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), MapAddBr->FindPin(TEXT("Key")));
        DGRBP::Connect(SpawnBr->GetResultPin(), MapAddBr->FindPin(TEXT("Value")));
        DGRBP::Exec(SetBrPS, MapAddBr);

        // Bind PS->OnDestroyed -> HandlePlayerStateDestroyed
        UK2Node_CreateDelegate* DelDest = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 4560, -140);
        DelDest->SelectedFunctionName = TEXT("HandlePlayerStateDestroyed");
        DelDest->AllocateDefaultPins();
        UK2Node_AddDelegate* BindDest = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 4760, 0);
        BindDest->SetFromProperty(AActor::StaticClass()->FindPropertyByName(TEXT("OnDestroyed")), false, AActor::StaticClass());
        BindDest->AllocateDefaultPins();
        DGRBP::Connect(GetPS->FindPin(TEXT("L_PS")), BindDest->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelDest->GetDelegateOutPin(), BindDest->GetDelegatePin());
        DGRBP::Exec(MapAddBr, BindDest);

        // Bind AFSDPlayerController::OnPlayerCharacterPossesed once per controller
        UK2Node_DynamicCast* CastFsdPC = DGRBP::AddCast(G, AFSDPlayerController::StaticClass(), 5000, 0);
        DGRBP::Exec(BindDest, CastFsdPC);
        DGRBP::Connect(CastPC->GetCastResultPin(), CastFsdPC->GetCastSourcePin());
        DGRBP::Exec(CastFsdPC, IncIdx, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_VariableGet* GetBoundArr = DGRBP::AddVarGet(G, TEXT("BoundControllers"), 5240, 120);
        UK2Node_CallArrayFunction* ArrContains = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 5440, 120);
        DGRBP::Connect(GetBoundArr->FindPin(TEXT("BoundControllers")), ArrContains->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), ArrContains->FindPin(TEXT("ItemToFind")));

        UK2Node_IfThenElse* BrBound = DGRBP::AddBranch(G, 5660, 0);
        DGRBP::Exec(CastFsdPC, BrBound);
        DGRBP::Connect(ArrContains->GetReturnValuePin(), BrBound->GetConditionPin());
        DGRBP::Exec(BrBound, IncIdx, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* ArrAdd = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 5900, 0);
        DGRBP::Connect(GetBoundArr->FindPin(TEXT("BoundControllers")), ArrAdd->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), ArrAdd->FindPin(TEXT("NewItem")));
        DGRBP::Exec(BrBound, ArrAdd, UEdGraphSchema_K2::PN_Else);

        UK2Node_CreateDelegate* DelPos = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 6100, -140);
        DelPos->SelectedFunctionName = TEXT("HandlePlayerCharacterPossesed");
        DelPos->AllocateDefaultPins();
        UK2Node_AddDelegate* BindPos = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 6280, 0);
        BindPos->SetFromProperty(AFSDPlayerController::StaticClass()->FindPropertyByName(TEXT("OnPlayerCharacterPossesed")),
                                 false, AFSDPlayerController::StaticClass());
        BindPos->AllocateDefaultPins();
        DGRBP::Connect(CastFsdPC->GetCastResultPin(), BindPos->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelPos->GetDelegateOutPin(), BindPos->GetDelegatePin());
        DGRBP::Exec(ArrAdd, BindPos);
        DGRBP::Exec(BindPos, IncIdx);
    }

    // --- EventGraph: Multicast_FemmeSpeak (pre-declared in FinalizeGameManager), HandleTipJarUsed, EnsureSubtitlesWidget ---
    UEdGraphPin* McLocRowPin = DGRBP::RequirePin(EvMcSpeak, TEXT("LocRowName"), OutErr);
    UEdGraphPin* McClipRowPin = DGRBP::RequirePin(EvMcSpeak, TEXT("ClipRowName"), OutErr);
    UEdGraphPin* McDurPin = DGRBP::RequirePin(EvMcSpeak, TEXT("Duration"), OutErr);
    if (!McLocRowPin || !McClipRowPin || !McDurPin) return false;

    UK2Node_CustomEvent* EvTipUsed = DGRBP::AddCustomEvent(EG, TEXT("HandleTipJarUsed"), 0, 0, 2200);
    DGRBP::AddCustomEventParam(
        EvTipUsed, TEXT("User"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));
    DGRBP::AddCustomEventParam(
        EvTipUsed, TEXT("Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte, StaticEnum<EInputKeys>()));

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Body: Multicast_FemmeSpeak
    {
        UK2Node_VariableSet* SetSpoken = DGRBP::AddVarSet(EG, TEXT("LastSpokenLocRow"), 160, 1600);
        DGRBP::Connect(McLocRowPin, SetSpoken->FindPin(TEXT("LastSpokenLocRow")));
        UK2Node_VariableGet* GetFB = DGRBP::AddVarGet(EG, TEXT("FemmeBillboard"), 240, 1740);
        UK2Node_CallFunction* ValidFB = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 1740);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), ValidFB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFB = DGRBP::AddBranch(EG, 600, 1600);
        DGRBP::Exec(EvMcSpeak, SetSpoken);
        DGRBP::Exec(SetSpoken, BrFB);
        DGRBP::Connect(ValidFB->GetReturnValuePin(), BrFB->GetConditionPin());

        // Build AudioPath = "/Game/DGR_Mod/Audio/Voice/SW_DGR_" + Sanitized(LocRow, "-"->"_") + ".SW_DGR_" + Sanitized
        UK2Node_CallFunction* NameToStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), 760, 1760);
        DGRBP::Connect(McLocRowPin, NameToStr->FindPin(TEXT("InName")));
        UK2Node_CallFunction* SanStr = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Replace"), 900, 1760);
        DGRBP::Connect(NameToStr->GetReturnValuePin(), SanStr->FindPin(TEXT("SourceString")));
        SanStr->FindPin(TEXT("From"))->DefaultValue = TEXT("-");
        SanStr->FindPin(TEXT("To"))->DefaultValue = TEXT("_");
        UK2Node_CallFunction* P1 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1060, 1760);
        P1->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/Voice/SW_DGR_");
        DGRBP::Connect(SanStr->GetReturnValuePin(), P1->FindPin(TEXT("B")));
        UK2Node_CallFunction* P2 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1240, 1760);
        DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("A")));
        P2->FindPin(TEXT("B"))->DefaultValue = TEXT(".SW_DGR_");
        UK2Node_CallFunction* P3 = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1420, 1760);
        DGRBP::Connect(P2->GetReturnValuePin(), P3->FindPin(TEXT("A")));
        DGRBP::Connect(SanStr->GetReturnValuePin(), P3->FindPin(TEXT("B")));

        UK2Node_CallFunction* CallPlayVoice = DGRBP::AddCall(EG, FemmeClass, TEXT("PlayVoiceByPath"), 1660, 1600);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), CallPlayVoice->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(P3->GetReturnValuePin(), CallPlayVoice->FindPin(TEXT("InAssetPath")));
        DGRBP::Connect(McClipRowPin, CallPlayVoice->FindPin(TEXT("OptionalClipRow")));
        DGRBP::Exec(BrFB, CallPlayVoice, UEdGraphSchema_K2::PN_Then);

        // Local native DRG subtitles within bar hearing radius (<= 1850 uu)
        // Routes directly into vanilla HUD_Subtitles / UI_Subtitle (never spawns custom overlapping overlay!)
        UK2Node_CallFunction* GetPawn0 = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 2020, 1780);
        GetPawn0->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* ValidPawn0 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2260, 1720);
        DGRBP::Connect(GetPawn0->GetReturnValuePin(), ValidPawn0->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValidPawn = DGRBP::AddBranch(EG, 2460, 1600);
        DGRBP::Exec(CallPlayVoice, BrValidPawn);
        DGRBP::Connect(ValidPawn0->GetReturnValuePin(), BrValidPawn->GetConditionPin());

        UK2Node_CallFunction* PawnLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 2680, 1780);
        DGRBP::Connect(GetPawn0->GetReturnValuePin(), PawnLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* FbLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 2680, 1880);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), FbLoc->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Dist = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), 2940, 1820);
        DGRBP::Connect(PawnLoc->GetReturnValuePin(), Dist->FindPin(TEXT("v1")));
        DGRBP::Connect(FbLoc->GetReturnValuePin(), Dist->FindPin(TEXT("v2")));

        UK2Node_CallFunction* InRange = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 3160, 1820);
        DGRBP::Connect(Dist->GetReturnValuePin(), InRange->FindPin(TEXT("A")));
        InRange->FindPin(TEXT("B"))->DefaultValue = TEXT("1850.0");

        UK2Node_IfThenElse* BrRange = DGRBP::AddBranch(EG, 3360, 1600);
        DGRBP::Exec(BrValidPawn, BrRange, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InRange->GetReturnValuePin(), BrRange->GetConditionPin());

        // BPFL_DGR_Localization::GetBattleOrBarText + FemmeSpeakerName -> DispatchNativeFemmeSubtitle(Speaker, Text, Duration)
        UK2Node_CallFunction* GetLocTxt = DGRBP::AddCall(EG, LocClass, TEXT("GetBattleOrBarText"), 3620, 1600);
        DGRBP::Connect(McLocRowPin, GetLocTxt->FindPin(TEXT("RowName")));
        GetLocTxt->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(BrRange, GetLocTxt, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetSpkStrs = DGRBP::AddCall(EG, LocClass, TEXT("GetBarMenuStrings"), 3860, 1600);
        GetSpkStrs->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
        DGRBP::Exec(GetLocTxt, GetSpkStrs);

        // Use actual loaded voice audio duration (+0.35s tail) when available so long Femme lines never vanish early!
        UK2Node_VariableGet* GetVoiceDur = DGRBP::AddVarGet(EG, TEXT("LastVoiceDuration"), 3860, 1780, FemmeClass);
        DGRBP::Connect(GetFB->FindPin(TEXT("FemmeBillboard")), GetVoiceDur->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* HasAudioDur = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 4020, 1780);
        DGRBP::Connect(GetVoiceDur->FindPin(TEXT("LastVoiceDuration")), HasAudioDur->FindPin(TEXT("A")));
        HasAudioDur->FindPin(TEXT("B"))->DefaultValue = TEXT("0.2");
        UK2Node_CallFunction* AudioPlusTail = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4020, 1860);
        DGRBP::Connect(GetVoiceDur->FindPin(TEXT("LastVoiceDuration")), AudioPlusTail->FindPin(TEXT("A")));
        AudioPlusTail->FindPin(TEXT("B"))->DefaultValue = TEXT("0.35");
        UK2Node_CallFunction* FallbackDur = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 4020, 1940);
        DGRBP::Connect(McDurPin, FallbackDur->FindPin(TEXT("A")));
        FallbackDur->FindPin(TEXT("B"))->DefaultValue = TEXT("2.5");
        UK2Node_CallFunction* EffDur = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 4180, 1820);
        DGRBP::Connect(HasAudioDur->GetReturnValuePin(), EffDur->FindPin(TEXT("bPickA")));
        DGRBP::Connect(AudioPlusTail->GetReturnValuePin(), EffDur->FindPin(TEXT("A")));
        DGRBP::Connect(FallbackDur->GetReturnValuePin(), EffDur->FindPin(TEXT("B")));

        UK2Node_CallFunction* CallNativeSub = DGRBP::AddSelfCall(EG, TEXT("DispatchNativeFemmeSubtitle"), 4360, 1600);
        DGRBP::Connect(GetSpkStrs->FindPin(TEXT("FemmeSpeakerName")), CallNativeSub->FindPin(TEXT("InSpeaker")));
        DGRBP::Connect(GetLocTxt->FindPin(TEXT("LocalizedText")), CallNativeSub->FindPin(TEXT("InText")));
        DGRBP::Connect(EffDur->GetReturnValuePin(), CallNativeSub->FindPin(TEXT("InDuration")));
        DGRBP::Exec(GetSpkStrs, CallNativeSub);
    }

    // Body: HandleTipJarUsed -> TipReactionCount++ -> Multicast_FemmeSpeak(BAR_F_NEXTBATTLE_PHASE000_040, None, 4.5)
    {
        UK2Node_VariableGet* GetTC = DGRBP::AddVarGet(EG, TEXT("TipReactionCount"), 260, 2320);
        UK2Node_CallFunction* IncTC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 420, 2320);
        DGRBP::Connect(GetTC->FindPin(TEXT("TipReactionCount")), IncTC->FindPin(TEXT("A")));
        IncTC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetTC = DGRBP::AddVarSet(EG, TEXT("TipReactionCount"), 460, 2200);
        DGRBP::Connect(IncTC->GetReturnValuePin(), SetTC->FindPin(TEXT("TipReactionCount")));
        DGRBP::Exec(EvTipUsed, SetTC);

        UK2Node_CallFunction* CallMc = DGRBP::AddSelfCall(EG, TEXT("Multicast_FemmeSpeak"), 780, 2200);
        CallMc->FindPin(TEXT("LocRowName"))->DefaultValue = TEXT("BAR_F_NEXTBATTLE_PHASE000_040");
        CallMc->FindPin(TEXT("ClipRowName"))->DefaultValue = TEXT("None");
        CallMc->FindPin(TEXT("Duration"))->DefaultValue = TEXT("4.5");
        DGRBP::Exec(SetTC, CallMc);

        UK2Node_CallFunction* PrintTip = DGRBP::AddPrint(EG, TEXT("[DGR_MOD] Tip-C Femme reaction triggered"), 1120, 2200, false);
        DGRBP::Exec(CallMc, PrintTip);
    }

    // --- Function: BindBarInteractions() (Authority: binds BP_TipJarUsable::OnUsedBy) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("BindBarInteractions"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Actors"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Guard: if bBarInteractionsBound -> return
        UK2Node_VariableGet* GetBound = DGRBP::AddVarGet(G, TEXT("bBarInteractionsBound"), 180, 120);
        UK2Node_IfThenElse* BrBound = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrBound);
        DGRBP::Connect(GetBound->FindPin(TEXT("bBarInteractionsBound")), BrBound->GetConditionPin());

        UK2Node_VariableSet* SetBound = DGRBP::AddVarSet(G, TEXT("bBarInteractionsBound"), 580, 0);
        SetBound->FindPin(TEXT("bBarInteractionsBound"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrBound, SetBound, UEdGraphSchema_K2::PN_Else);

        // Find TipJar actor -> UInstantUsable -> Bind OnUsedBy -> HandleTipJarUsed
        {
            UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 1100, -300);
            GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = AActor::StaticClass();
            DGRBP::Exec(SetBound, GetAll);

            UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Actors"), 1380, -300);
            DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Actors")));
            DGRBP::Exec(GetAll, SetArr);

            UK2Node_VariableSet* ResetI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1620, -300);
            ResetI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
            DGRBP::Exec(SetArr, ResetI);

            UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Actors"), 1820, -140);
            UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2000, -140);
            DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrLen->FindPin(TEXT("TargetArray")));
            UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2000, -220);
            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 2200, -180);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), Less->FindPin(TEXT("A")));
            DGRBP::Connect(ArrLen->GetReturnValuePin(), Less->FindPin(TEXT("B")));
            UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 2400, -300);
            DGRBP::Exec(ResetI, BrLoop);
            DGRBP::Connect(Less->GetReturnValuePin(), BrLoop->GetConditionPin());

            UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2620, -180);
            DGRBP::Connect(GetArr->FindPin(TEXT("L_Actors")), ArrGet->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

            UK2Node_CallFunction* GetName = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 2840, -180);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetName->FindPin(TEXT("Object")));
            UK2Node_CallFunction* HasTip = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 3080, -180);
            DGRBP::Connect(GetName->GetReturnValuePin(), HasTip->FindPin(TEXT("SearchIn")));
            HasTip->FindPin(TEXT("Substring"))->DefaultValue = TEXT("TipJar");
            HasTip->FindPin(TEXT("bUseCase"))->DefaultValue = TEXT("false");

            UK2Node_IfThenElse* BrTip = DGRBP::AddBranch(G, 3340, -300);
            DGRBP::Exec(BrLoop, BrTip, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(HasTip->GetReturnValuePin(), BrTip->GetConditionPin());

            UK2Node_CallFunction* GetComp = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("GetComponentByClass"), 3580, -180);
            DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetComp->FindPin(UEdGraphSchema_K2::PN_Self));
            GetComp->FindPin(TEXT("ComponentClass"))->DefaultObject = UInstantUsable::StaticClass();

            UK2Node_DynamicCast* CastUsable = DGRBP::AddCast(G, UInstantUsable::StaticClass(), 3860, -360);
            DGRBP::Connect(GetComp->GetReturnValuePin(), CastUsable->GetCastSourcePin());
            DGRBP::Exec(BrTip, CastUsable, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetTipU = DGRBP::AddVarSet(G, TEXT("TipJarUsable"), 4140, -360);
            DGRBP::Connect(CastUsable->GetCastResultPin(), SetTipU->FindPin(TEXT("TipJarUsable")));
            DGRBP::Exec(CastUsable, SetTipU);

            UK2Node_CreateDelegate* DelTip = DGRBP::SpawnNode<UK2Node_CreateDelegate>(G, 4380, -480);
            DelTip->SelectedFunctionName = TEXT("HandleTipJarUsed");
            DelTip->AllocateDefaultPins();
            UK2Node_AddDelegate* BindTip = DGRBP::SpawnNode<UK2Node_AddDelegate>(G, 4580, -360);
            BindTip->SetFromProperty(UInstantUsable::StaticClass()->FindPropertyByName(TEXT("OnUsedBy")),
                                     false, UInstantUsable::StaticClass());
            BindTip->AllocateDefaultPins();
            DGRBP::Connect(CastUsable->GetCastResultPin(), BindTip->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(DelTip->GetDelegateOutPin(), BindTip->GetDelegatePin());
            DGRBP::Exec(SetTipU, BindTip);

            // Next iteration
            UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 4600, -140);
            DGRBP::Connect(GetI->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
            AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
            UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 4800, -200);
            DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
            DGRBP::Exec(BrTip, IncI, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(CastUsable, IncI, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(IncI, BrLoop);
        }
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // --- EventGraph: ReceiveBeginPlay ---
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* CallHide = DGRBP::AddSelfCall(EG, TEXT("HideLloydVisuals"), 260, 0);
        DGRBP::Exec(BeginPlay, CallHide);

        // Looping timer 1.0s -> EnforceLloydHidden (handles UpdateHolidayDecoration / seasonal streaming)
        UK2Node_CallFunction* TimerHide = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 520, 0);
        TimerHide->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("EnforceLloydHidden");
        TimerHide->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.0");
        TimerHide->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallHide, TimerHide);

        // Authority check -> Spawn BP_DGR_FemmeBillboard at (2323.0, -775.4, -693.0) + BindBarInteractions + PollPlayerArray + 0.25s timer
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 780, 120);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 960, 0);
        DGRBP::Exec(TimerHide, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_SpawnActorFromClass* SpawnFemme = DGRBP::AddSpawnActor(
            EG, FemmeClass, 1220, 0, FVector(2312.6f, -775.4f, -693.0f));
        DGRBP::Exec(BrAuth, SpawnFemme, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetFemme = DGRBP::AddVarSet(EG, TEXT("FemmeBillboard"), 1540, 0);
        DGRBP::Connect(SpawnFemme->GetResultPin(), SetFemme->FindPin(TEXT("FemmeBillboard")));
        DGRBP::Exec(SpawnFemme, SetFemme);

        UK2Node_CallFunction* CallBindBar = DGRBP::AddSelfCall(EG, TEXT("BindBarInteractions"), 1780, 0);
        DGRBP::Exec(SetFemme, CallBindBar);

        UK2Node_CallFunction* CallPoll = DGRBP::AddSelfCall(EG, TEXT("PollPlayerArray"), 2040, 0);
        DGRBP::Exec(CallBindBar, CallPoll);

        UK2Node_CallFunction* TimerPoll = DGRBP::AddCall(
            EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2300, 0);
        TimerPoll->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("PollPlayerArray");
        TimerPoll->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        TimerPoll->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallPoll, TimerPoll);

        UK2Node_CallFunction* PrintReady = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] BP_DGR_GameManager Authority initialized"), 2600, 0, false);
        DGRBP::Exec(TimerPoll, PrintReady);
        UK2Node_CallFunction* CallInitS5 = DGRBP::AddSelfCall(EG, TEXT("InitSession5Systems"), 2900, 0);
        DGRBP::Exec(PrintReady, CallInitS5);
    }


    // --- EventGraph: Session 5, Session 6, PassedOut, and Sobering/HUD Sync ---
    {
        // Locate pre-declared CustomEvents from CreateGameManagerSkeleton
        UK2Node_CustomEvent* EvRoundEnded = nullptr;
        for (UEdGraphNode* N : EG->Nodes) {
            if (UK2Node_CustomEvent* Ev = Cast<UK2Node_CustomEvent>(N)) {
                if (Ev->CustomFunctionName == TEXT("HandleBattleRoundEnded")) EvRoundEnded = Ev;
            }
        }
        if (!EvRoundEnded) {
            OutErr = TEXT("Pre-declared HandleBattleRoundEnded missing on BP_DGR_GameManager");
            return false;
        }

        UK2Node_CustomEvent* EvCounterUsed = DGRBP::AddCustomEvent(EG, TEXT("HandleCounterUsableUsed"), 0, 0, 3900);
    UEdGraphPin* UsedUserPin = EvCounterUsed->CreateUserDefinedPin(
        TEXT("User"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
    EvCounterUsed->CreateUserDefinedPin(
        TEXT("Key"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte, StaticEnum<EInputKeys>()), EGPD_Output);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);


    // Body of InitSession5Systems: Spawn BP_DGR_BarCounter + BP_DGR_JukeboxController + BP_DGR_SeatController + bind CounterUsable::OnUsedBy
    {
        UK2Node_SpawnActorFromClass* SpawnCounter = DGRBP::AddSpawnActor(
            EG, CounterClass, 340, 3200, FVector(2312.6f, -693.6f, -687.6f), FRotator(0.0f, -180.0f, 0.0f));
        DGRBP::Exec(EvInitS5, SpawnCounter);

        UK2Node_VariableSet* SetCounter = DGRBP::AddVarSet(EG, TEXT("BarCounter"), 680, 3200);
        DGRBP::Connect(SpawnCounter->GetResultPin(), SetCounter->FindPin(TEXT("BarCounter")));
        DGRBP::Exec(SpawnCounter, SetCounter);

        UK2Node_SpawnActorFromClass* SpawnJB = DGRBP::AddSpawnActor(
            EG, JukeboxCtrlClass, 1020, 3200, FVector(2329.8f, 427.7f, -699.5f), FRotator(0.0f, -180.0f, 0.0f));
        DGRBP::Exec(SetCounter, SpawnJB);

        UK2Node_VariableSet* SetJB = DGRBP::AddVarSet(EG, TEXT("JukeboxController"), 1380, 3200);
        DGRBP::Connect(SpawnJB->GetResultPin(), SetJB->FindPin(TEXT("JukeboxController")));
        DGRBP::Exec(SpawnJB, SetJB);

        UK2Node_SpawnActorFromClass* SpawnSeat = DGRBP::AddSpawnActor(
            EG, SeatCtrlClass, 1720, 3200, FVector(2312.6f, -565.0f, -625.0f), FRotator(0.0f, -90.0f, 0.0f));
        DGRBP::Exec(SetJB, SpawnSeat);

        UK2Node_VariableSet* SetSeat = DGRBP::AddVarSet(EG, TEXT("SeatController"), 2080, 3200);
        DGRBP::Connect(SpawnSeat->GetResultPin(), SetSeat->FindPin(TEXT("SeatController")));
        DGRBP::Exec(SpawnSeat, SetSeat);

        // Bind BarCounter->CounterUsable->OnUsedBy -> HandleCounterUsableUsed
        UK2Node_VariableGet* GetCU = DGRBP::AddVarGet(EG, TEXT("CounterUsable"), 2340, 3340, CounterClass);
        DGRBP::Connect(SpawnCounter->GetResultPin(), GetCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CreateDelegate* DelCU = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 2340, 3060);
        DelCU->SelectedFunctionName = TEXT("HandleCounterUsableUsed");
        DelCU->AllocateDefaultPins();
        UK2Node_AddDelegate* BindCU = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 2560, 3200);
        BindCU->SetFromProperty(UInstantUsable::StaticClass()->FindPropertyByName(TEXT("OnUsedBy")),
                                false, UInstantUsable::StaticClass());
        BindCU->AllocateDefaultPins();
        DGRBP::Connect(GetCU->FindPin(TEXT("CounterUsable")), BindCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelCU->GetDelegateOutPin(), BindCU->GetDelegatePin());
        DGRBP::Exec(SetSeat, BindCU);

        UK2Node_CallFunction* PrintS5 = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] Session 5 BarCounter, JukeboxController and SeatController spawned"), 2880, 3200, false);
        DGRBP::Exec(BindCU, PrintS5);
        UK2Node_CallFunction* CallInitS6 = DGRBP::AddSelfCall(EG, TEXT("InitSession6Systems"), 2360, 3200);
        DGRBP::Exec(PrintS5, CallInitS6);
    }

    // Body of HandleCounterUsableUsed(User, Key): if bRoundActive && IsValid(SeatController) -> SeatPlayerAtCounter(User)
    {
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bRoundActive"), 260, 4040);
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(EG, TEXT("SeatController"), 260, 4120);
        UK2Node_CallFunction* ValSC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 460, 4120);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), ValSC->FindPin(TEXT("Object")));
        UK2Node_CallFunction* AndUse = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 660, 4060);
        DGRBP::Connect(GetAct->FindPin(TEXT("bRoundActive")), AndUse->FindPin(TEXT("A")));
        DGRBP::Connect(ValSC->GetReturnValuePin(), AndUse->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrUse = DGRBP::AddBranch(EG, 860, 3900);
        DGRBP::Exec(EvCounterUsed, BrUse);
        DGRBP::Connect(AndUse->GetReturnValuePin(), BrUse->GetConditionPin());

        // Entry payment gate on counter seat (SPEC.md §8.1, §8.3):
        // require valid PlayerState registered in PlayerKeysByState before touching *ByKey or charging credits.
        UK2Node_VariableGet* GetPSCU = DGRBP::AddVarGet(EG, TEXT("PlayerState"), 980, 4120, APawn::StaticClass());
        DGRBP::Connect(UsedUserPin, GetPSCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValPSCU = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1160, 4120);
        DGRBP::Connect(GetPSCU->FindPin(TEXT("PlayerState")), ValPSCU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrPSCU = DGRBP::AddBranch(EG, 1020, 3900);
        DGRBP::Exec(BrUse, BrPSCU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValPSCU->GetReturnValuePin(), BrPSCU->GetConditionPin());

        UK2Node_CallFunction* FindRegCU = DGRPlayerProgressSSOT::WireMapFind(
            EG, TEXT("PlayerKeysByState"), GetPSCU->FindPin(TEXT("PlayerState")), 1240, 4240);
        UK2Node_IfThenElse* BrRegCU = DGRBP::AddBranch(EG, 1220, 3900);
        DGRBP::Exec(BrPSCU, BrRegCU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(FindRegCU->GetReturnValuePin(), BrRegCU->GetConditionPin());

        UK2Node_CallFunction* PrintUnregCU = DGRBP::AddPrint(
            EG, TEXT("[DGR WARNING] Counter seat blocked: PlayerKey not yet registered"), 1340, 3520, false);
        UK2Node_CallFunction* FindBrU2 = DGRPlayerProgressSSOT::WireMapFind(
            EG, TEXT("PlayerBridges"), GetPSCU->FindPin(TEXT("PlayerState")), 1520, 3400);
        UK2Node_CallFunction* ValBrU2 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1700, 3400);
        DGRBP::Connect(FindBrU2->FindPin(TEXT("Value")), ValBrU2->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasBrU2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1860, 3400);
        DGRBP::Connect(FindBrU2->GetReturnValuePin(), HasBrU2->FindPin(TEXT("A")));
        DGRBP::Connect(ValBrU2->GetReturnValuePin(), HasBrU2->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBrU2 = DGRBP::AddBranch(EG, 1620, 3520);
        DGRBP::Connect(HasBrU2->GetReturnValuePin(), BrBrU2->GetConditionPin());
        UK2Node_CallFunction* NoticeUnregCU = DGRBP::AddCall(EG, BridgeClass, TEXT("Client_ShowBarMenuNotice"), 1880, 3520);
        DGRBP::Connect(FindBrU2->FindPin(TEXT("Value")), NoticeUnregCU->FindPin(UEdGraphSchema_K2::PN_Self));
        NoticeUnregCU->FindPin(TEXT("Notice"))->DefaultValue = TEXT("Инициализация профиля, повторите попытку");
        DGRBP::Exec(BrRegCU, PrintUnregCU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(PrintUnregCU, BrBrU2);
        DGRBP::Exec(BrBrU2, NoticeUnregCU, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* EnsCU = DGRBP::AddSelfCall(EG, TEXT("EnsurePlayerProgressInitialized"), 1440, 3900);
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), EnsCU->FindPin(TEXT("PlayerKey")));
        DGRBP::Exec(BrRegCU, EnsCU, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetPaidCU = DGRBP::AddVarGet(EG, TEXT("PlayerHasPaidEntryByKey"), 1580, 4120);
        UK2Node_CallFunction* FindPaidCU = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1760, 4120);
        DGRBP::Connect(GetPaidCU->FindPin(TEXT("PlayerHasPaidEntryByKey")), FindPaidCU->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), FindPaidCU->FindPin(TEXT("Key")));
        UK2Node_CallFunction* IsPaidCU = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1940, 4120);
        DGRBP::Connect(FindPaidCU->GetReturnValuePin(), IsPaidCU->FindPin(TEXT("A")));
        DGRBP::Connect(FindPaidCU->FindPin(TEXT("Value")), IsPaidCU->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrPaidCU = DGRBP::AddBranch(EG, 1700, 3900);
        DGRBP::Exec(EnsCU, BrPaidCU);
        DGRBP::Connect(IsPaidCU->GetReturnValuePin(), BrPaidCU->GetConditionPin());

        // Unpaid: if player has a valid PlayerBridge -> Client_RequestEntryPayment(EntryCostCredits) and abort seat
        UK2Node_VariableGet* GetBrCU = DGRBP::AddVarGet(EG, TEXT("PlayerBridges"), 1620, 3680);
        UK2Node_CallFunction* FindBrCU = DGRBP::AddCall(EG, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"), 1800, 3680);
        DGRBP::Connect(GetBrCU->FindPin(TEXT("PlayerBridges")), FindBrCU->FindPin(TEXT("TargetMap")));
        DGRBP::Connect(GetPSCU->FindPin(TEXT("PlayerState")), FindBrCU->FindPin(TEXT("Key")));
        UK2Node_CallFunction* ValBrCU = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1980, 3760);
        DGRBP::Connect(FindBrCU->FindPin(TEXT("Value")), ValBrCU->FindPin(TEXT("Object")));
        UK2Node_CallFunction* HasBrCU = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2140, 3760);
        DGRBP::Connect(FindBrCU->GetReturnValuePin(), HasBrCU->FindPin(TEXT("A")));
        DGRBP::Connect(ValBrCU->GetReturnValuePin(), HasBrCU->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrBrCU = DGRBP::AddBranch(EG, 1860, 3760);
        DGRBP::Exec(BrPaidCU, BrBrCU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(HasBrCU->GetReturnValuePin(), BrBrCU->GetConditionPin());
        UK2Node_CallFunction* CfgEntryCU = DGRBP::AddCall(EG, MathClass, TEXT("GetMainGameRuleConfig"), 2120, 3680);
        UK2Node_CallFunction* ReqPayCU = DGRBP::AddCall(EG, BridgeClass, TEXT("Client_RequestEntryPayment"), 2420, 3680);
        DGRBP::Connect(FindBrCU->FindPin(TEXT("Value")), ReqPayCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CfgEntryCU->FindPin(TEXT("EntryCostCredits")), ReqPayCU->FindPin(TEXT("EntryCost")));
        UK2Node_CallFunction* PrintNoBrCU = DGRBP::AddPrint(EG, TEXT("[DGR WARNING] Counter seat blocked: unpaid player has no PlayerBridge"), 2120, 3520, false);
        DGRBP::Exec(BrBrCU, CfgEntryCU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CfgEntryCU, ReqPayCU);
        DGRBP::Exec(BrBrCU, PrintNoBrCU, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* CallSeat = DGRBP::AddCall(EG, SeatCtrlClass, TEXT("SeatPlayerAtCounter"), 2120, 3900);
        DGRBP::Connect(GetSC->FindPin(TEXT("SeatController")), CallSeat->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(UsedUserPin, CallSeat->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(BrPaidCU, CallSeat, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetBCCU = DGRBP::AddVarGet(EG, TEXT("BattleCore"), 2400, 4040);
        UK2Node_CallFunction* ValBCCU = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2580, 4040);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), ValBCCU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrBCCU = DGRBP::AddBranch(EG, 2760, 3900);
        DGRBP::Exec(CallSeat, BrBCCU);
        DGRBP::Connect(ValBCCU->GetReturnValuePin(), BrBCCU->GetConditionPin());

        UK2Node_VariableSet* SetDrCU = DGRBP::AddVarSet(EG, TEXT("ActiveDrinkerChar"), 3020, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetDrCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(UsedUserPin, SetDrCU->FindPin(TEXT("ActiveDrinkerChar")));
        UK2Node_CallFunction* InitHCU = DGRBP::AddSelfCall(EG, TEXT("InitPlayerHandIfEmpty"), 3280, 3900);
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), InitHCU->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* SnapLateCU = DGRBP::AddSelfCall(EG, TEXT("SnapshotSinglePlayerPreRound"), 3420, 3760);
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), SnapLateCU->FindPin(TEXT("PlayerKey")));
        UK2Node_VariableSet* SetAKCU = DGRBP::AddVarSet(EG, TEXT("ActivePlayerKey"), 3540, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetAKCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), SetAKCU->FindPin(TEXT("ActivePlayerKey")));
        UK2Node_CallFunction* GetXPCU = DGRBP::AddSelfCall(EG, TEXT("GetPlayerLiverXP"), 3800, 3900);
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), GetXPCU->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* CalcLvCU = DGRBP::AddCall(EG, MathClass, TEXT("CalcLiverLevelFromXP"), 3860, 3900);
        DGRBP::Connect(GetXPCU->FindPin(TEXT("TotalXP")), CalcLvCU->FindPin(TEXT("TotalXP")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bHardMode"), 3680, 4060)->FindPin(TEXT("bHardMode")), CalcLvCU->FindPin(TEXT("bHardMode")));
        UK2Node_VariableSet* SetPMaxCU = DGRBP::AddVarSet(EG, TEXT("PlayerAlcoholMax"), 4160, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetPMaxCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvCU->FindPin(TEXT("AlcoholMax")), SetPMaxCU->FindPin(TEXT("PlayerAlcoholMax")));
        // Co-op relay: apply newly seated dwarf's personal soul bonuses onto BattleCore
        UK2Node_VariableGet* GetSMCU = DGRBP::AddVarGet(EG, TEXT("SoulAndRabbitManager"), 4160, 3660);
        UK2Node_CallFunction* ValSMCU = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4300, 3660);
        DGRBP::Connect(GetSMCU->FindPin(TEXT("SoulAndRabbitManager")), ValSMCU->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMCU = DGRBP::AddBranch(EG, 4220, 3900);
        DGRBP::Connect(ValSMCU->GetReturnValuePin(), BrSMCU->GetConditionPin());
        UK2Node_CallFunction* CallSMCU = DGRBP::AddCall(EG, SoulMgrClass, TEXT("ApplyActivePlayerBonusesToBattleCore"), 4380, 3560);
        DGRBP::Connect(GetSMCU->FindPin(TEXT("SoulAndRabbitManager")), CallSMCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(FindRegCU->FindPin(TEXT("Value")), CallSMCU->FindPin(TEXT("PlayerKey")));
        // Sync IntoxicationComponent base alcohol max (with soul bonuses)
        UK2Node_VariableGet* GetIntCU = DGRBP::AddVarGet(EG, TEXT("IntoxicationComponent"), 4120, 4040, APlayerCharacter::StaticClass());
        DGRBP::Connect(UsedUserPin, GetIntCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastIntCU = DGRBP::AddCast(EG, IntoxClass, 4340, 3900);
        DGRBP::Connect(GetIntCU->FindPin(TEXT("IntoxicationComponent")), CastIntCU->GetCastSourcePin());
        UK2Node_VariableGet* GetBCPMaxCU = DGRBP::AddVarGet(EG, TEXT("PlayerAlcoholMax"), 4240, 4120, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), GetBCPMaxCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetBaseCU = DGRBP::AddCall(EG, IntoxClass, TEXT("SetDGRBaseAlcoholMax"), 4420, 3840);
        DGRBP::Connect(CastIntCU->GetCastResultPin(), SetBaseCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetBCPMaxCU->FindPin(TEXT("PlayerAlcoholMax")), SetBaseCU->FindPin(TEXT("BaseAlcoholMax")));
        // Sync BattleCore->PlayerCurrentAlcohol using EFFECTIVE max (Item 12a)
        UK2Node_CallFunction* EffMaxCU = DGRBP::AddCall(EG, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), 4320, 3760);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), EffMaxCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* PullAlcCU = DGRBP::AddSelfCall(EG, TEXT("PullCurrentAlcoholFromDRG"), 4420, 3900);
        DGRBP::Connect(UsedUserPin, PullAlcCU->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(EffMaxCU->FindPin(TEXT("MaxAlc")), PullAlcCU->FindPin(TEXT("AlcoholMax")));
        UK2Node_VariableSet* SetCurAlcCU = DGRBP::AddVarSet(EG, TEXT("PlayerCurrentAlcohol"), 4720, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetCurAlcCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(PullAlcCU->FindPin(TEXT("CurrentAlcohol")), SetCurAlcCU->FindPin(TEXT("PlayerCurrentAlcohol")));
        UK2Node_VariableSet* SetHLimCU = DGRBP::AddVarSet(EG, TEXT("PlayerHandLimit"), 4980, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetHLimCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvCU->FindPin(TEXT("HandLimit")), SetHLimCU->FindPin(TEXT("PlayerHandLimit")));
        UK2Node_VariableSet* SetTrkCU = DGRBP::AddVarSet(EG, TEXT("PlayerTrickCount"), 5240, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetTrkCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvCU->FindPin(TEXT("TrickCount")), SetTrkCU->FindPin(TEXT("PlayerTrickCount")));
        UK2Node_VariableSet* SetLvCU = DGRBP::AddVarSet(EG, TEXT("PlayerLiverLevel"), 5500, 3900, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), SetLvCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CalcLvCU->FindPin(TEXT("Level")), SetLvCU->FindPin(TEXT("PlayerLiverLevel")));
        // If previous drinker busted (BattlePhase == 12), resume active turn for newly seated / Iron-Will player
        UK2Node_VariableGet* GetPhCU = DGRBP::AddVarGet(EG, TEXT("BattlePhase"), 5720, 4040, CoreClass);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), GetPhCU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsPh12CU = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 5920, 4040);
        DGRBP::Connect(GetPhCU->FindPin(TEXT("BattlePhase")), IsPh12CU->FindPin(TEXT("A")));
        IsPh12CU->FindPin(TEXT("B"))->DefaultValue = TEXT("12");
        UK2Node_IfThenElse* BrResumeCU = DGRBP::AddBranch(EG, 5820, 3900);
        DGRBP::Connect(IsPh12CU->GetReturnValuePin(), BrResumeCU->GetConditionPin());
        UK2Node_CallFunction* CallResumeCU = DGRBP::AddCall(EG, CoreClass, TEXT("EnterPlayDrinkToBoard"), 6100, 3860);
        DGRBP::Connect(GetBCCU->FindPin(TEXT("BattleCore")), CallResumeCU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrBCCU, SetDrCU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetDrCU, InitHCU); DGRBP::Exec(InitHCU, SnapLateCU); DGRBP::Exec(SnapLateCU, SetAKCU);
        DGRBP::Exec(SetAKCU, GetXPCU); DGRBP::Exec(GetXPCU, CalcLvCU);
        DGRBP::Exec(CalcLvCU, SetHLimCU); DGRBP::Exec(SetHLimCU, SetTrkCU); DGRBP::Exec(SetTrkCU, SetLvCU);
        DGRBP::Exec(SetLvCU, SetPMaxCU); DGRBP::Exec(SetPMaxCU, BrSMCU);
        DGRBP::Exec(BrSMCU, CallSMCU, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMCU, CastIntCU);
        DGRBP::Exec(BrSMCU, CastIntCU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastIntCU, SetBaseCU); DGRBP::Exec(SetBaseCU, EffMaxCU);
        DGRBP::Exec(CastIntCU, EffMaxCU, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(EffMaxCU, PullAlcCU);
        DGRBP::Exec(PullAlcCU, SetCurAlcCU);
        DGRBP::Exec(SetCurAlcCU, BrResumeCU);
        DGRBP::Exec(BrResumeCU, CallResumeCU, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* SyncHudCU = DGRBP::AddSelfCall(EG, TEXT("SyncActivePlayerHUDState"), 6420, 3900);
        UK2Node_CallFunction* SyncScrCU = DGRBP::AddSelfCall(EG, TEXT("SyncDiegeticScreenState"), 6720, 3900);
        DGRBP::Exec(CallResumeCU, SyncHudCU);
        DGRBP::Exec(BrResumeCU, SyncHudCU, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SyncHudCU, SyncScrCU);
    }

    // Body of Multicast_CloseBarMenus: GetWindowManager -> GetCurrentWindow -> Cast<UBarMenuWidget> -> CloseWindow
    {
        UK2Node_CallFunction* GetWM = DGRBP::AddCall(EG, UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), 280, 3650);
        UK2Node_CallFunction* ValWM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 520, 3650);
        DGRBP::Connect(GetWM->GetReturnValuePin(), ValWM->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrWM = DGRBP::AddBranch(EG, 720, 3550);
        DGRBP::Exec(EvCloseMenus, BrWM);
        DGRBP::Connect(ValWM->GetReturnValuePin(), BrWM->GetConditionPin());

        UK2Node_CallFunction* GetWin = DGRBP::AddCall(EG, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"), 960, 3650);
        DGRBP::Connect(GetWM->GetReturnValuePin(), GetWin->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_DynamicCast* CastBarWin = DGRBP::AddCast(EG, UBarMenuWidget::StaticClass(), 1240, 3550);
        DGRBP::Connect(GetWin->GetReturnValuePin(), CastBarWin->GetCastSourcePin());
        DGRBP::Exec(BrWM, CastBarWin, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CloseWin = DGRBP::AddCall(EG, UWindowManager::StaticClass(), TEXT("CloseWindow"), 1540, 3550);
        DGRBP::Connect(GetWM->GetReturnValuePin(), CloseWin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastBarWin->GetCastResultPin(), CloseWin->FindPin(TEXT("Window")));
        DGRBP::Exec(CastBarWin, CloseWin);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Body of InitSession6Systems: spawn DeckAndRules, DrinkVFXController, CoinFlipActor, BattleCore and link them
    {
        UK2Node_SpawnActorFromClass* SpawnDeck = DGRBP::AddSpawnActor(
            EG, DeckClass, 320, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetDeck = DGRBP::AddVarSet(EG, TEXT("DeckAndRules"), 660, 4400);
        DGRBP::Connect(SpawnDeck->GetResultPin(), SetDeck->FindPin(TEXT("DeckAndRules")));

        UK2Node_SpawnActorFromClass* SpawnVFX = DGRBP::AddSpawnActor(
            EG, VFXClass, 960, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetVFX = DGRBP::AddVarSet(EG, TEXT("DrinkVFXController"), 1300, 4400);
        DGRBP::Connect(SpawnVFX->GetResultPin(), SetVFX->FindPin(TEXT("DrinkVFXController")));

        UK2Node_SpawnActorFromClass* SpawnCoin = DGRBP::AddSpawnActor(
            EG, CoinClass, 1600, 4400, FVector(2312.6f, -610.0f, -565.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetCoin = DGRBP::AddVarSet(EG, TEXT("CoinFlipActor"), 1940, 4400);
        DGRBP::Connect(SpawnCoin->GetResultPin(), SetCoin->FindPin(TEXT("CoinFlipActor")));

        UK2Node_SpawnActorFromClass* SpawnCore = DGRBP::AddSpawnActor(
            EG, CoreClass, 2240, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetCore = DGRBP::AddVarSet(EG, TEXT("BattleCore"), 2580, 4400);
        DGRBP::Connect(SpawnCore->GetResultPin(), SetCore->FindPin(TEXT("BattleCore")));

        // Wire BattleCore subsystem references including OwnerGameManager = Self
        UK2Node_Self* SelfNode = DGRBP::SpawnNode<UK2Node_Self>(EG, 2660, 4560);
        SelfNode->AllocateDefaultPins();
        UK2Node_VariableSet* LinkGM = DGRBP::AddVarSet(EG, TEXT("OwnerGameManager"), 2880, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkGM->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), LinkGM->FindPin(TEXT("OwnerGameManager")));

        UK2Node_VariableSet* LinkDeck = DGRBP::AddVarSet(EG, TEXT("DeckAndRules"), 3180, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkDeck->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnDeck->GetResultPin(), LinkDeck->FindPin(TEXT("DeckAndRules")));

        UK2Node_VariableSet* LinkVFX = DGRBP::AddVarSet(EG, TEXT("DrinkVFXController"), 3480, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkVFX->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnVFX->GetResultPin(), LinkVFX->FindPin(TEXT("DrinkVFXController")));

        UK2Node_VariableSet* LinkCoin = DGRBP::AddVarSet(EG, TEXT("CoinFlipActor"), 3780, 4400, CoreClass);
        DGRBP::Connect(SpawnCore->GetResultPin(), LinkCoin->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpawnCoin->GetResultPin(), LinkCoin->FindPin(TEXT("CoinFlipActor")));

        // Spawn BP_DGR_SoulAndRabbitManager and bind GM, DeckAndRules, BattleCore
        UK2Node_SpawnActorFromClass* SpawnSoulMgr = DGRBP::AddSpawnActor(
            EG, SoulMgrClass, 3920, 4400, FVector(2323.0f, -610.0f, -687.0f), FRotator::ZeroRotator);
        UK2Node_VariableSet* SetSoulMgr = DGRBP::AddVarSet(EG, TEXT("SoulAndRabbitManager"), 4060, 4400);
        DGRBP::Connect(SpawnSoulMgr->GetResultPin(), SetSoulMgr->FindPin(TEXT("SoulAndRabbitManager")));
        UK2Node_CallFunction* InitSoulMgr = DGRBP::AddCall(EG, SoulMgrClass, TEXT("InitManager"), 4220, 4400);
        DGRBP::Connect(SpawnSoulMgr->GetResultPin(), InitSoulMgr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), InitSoulMgr->FindPin(TEXT("InGM")));
        DGRBP::Connect(SpawnDeck->GetResultPin(), InitSoulMgr->FindPin(TEXT("InDeck")));
        DGRBP::Connect(SpawnCore->GetResultPin(), InitSoulMgr->FindPin(TEXT("InCore")));

        UK2Node_CallFunction* PrintS6 = DGRBP::AddPrint(
            EG, TEXT("[DGR_MOD] Session 6 BattleCore, DeckAndRules, DrinkVFXController, CoinFlipActor and SoulAndRabbitManager spawned"), 4400, 4400, false);

        DGRBP::Exec(EvInitS6, SpawnDeck);
        DGRBP::Exec(SpawnDeck, SetDeck);
        DGRBP::Exec(SetDeck, SpawnVFX);
        DGRBP::Exec(SpawnVFX, SetVFX);
        DGRBP::Exec(SetVFX, SpawnCoin);
        DGRBP::Exec(SpawnCoin, SetCoin);
        DGRBP::Exec(SetCoin, SpawnCore);
        DGRBP::Exec(SpawnCore, SetCore);
        DGRBP::Exec(SetCore, LinkGM);
        DGRBP::Exec(LinkGM, LinkDeck);
        DGRBP::Exec(LinkDeck, LinkVFX);
        DGRBP::Exec(LinkVFX, LinkCoin);
        DGRBP::Exec(LinkCoin, SpawnSoulMgr);
        DGRBP::Exec(SpawnSoulMgr, SetSoulMgr);
        DGRBP::Exec(SetSoulMgr, InitSoulMgr);
        DGRBP::Exec(InitSoulMgr, PrintS6);
        UK2Node_CallFunction* StartSoberT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 4460, 4400);
        UK2Node_Self* SelfSoberT = DGRBP::SpawnNode<UK2Node_Self>(EG, 4280, 4540);
        SelfSoberT->AllocateDefaultPins();
        DGRBP::Connect(SelfSoberT->FindPin(UEdGraphSchema_K2::PN_Self), StartSoberT->FindPin(TEXT("Object")));
        StartSoberT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TickFemmeIdleSoberingTimer");
        StartSoberT->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        StartSoberT->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(PrintS6, StartSoberT);
    }

    // Body of HandleBattleRoundEnded(Outcome, WonLevel):
    // If Outcome == 2 (Win): LastWonLevel = WonLevel, advance CurrentRound (1..3 -> Level+1, R1), call EndRoundToSideA()
    {
        UEdGraphPin* OutPin = EvRoundEnded->FindPin(TEXT("Outcome"));
        UEdGraphPin* WonPin = EvRoundEnded->FindPin(TEXT("WonLevel"));
        UK2Node_CallFunction* IsWin = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 280, 5020);
        DGRBP::Connect(OutPin, IsWin->FindPin(TEXT("A")));
        IsWin->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
        UK2Node_IfThenElse* BrWin = DGRBP::AddBranch(EG, 480, 4900);
        DGRBP::Exec(DGRRoundXP::Commit(EG,EvRoundEnded), BrWin);
        DGRBP::Connect(IsWin->GetReturnValuePin(), BrWin->GetConditionPin());

        UK2Node_VariableSet* SetWonL = DGRBP::AddVarSet(EG, TEXT("LastWonLevel"), 720, 4900);
        DGRBP::Connect(WonPin, SetWonL->FindPin(TEXT("LastWonLevel")));
        DGRBP::Exec(BrWin, SetWonL, UEdGraphSchema_K2::PN_Then);

        // Increment LevelWinCount on every victory; advance level after 3 wins on current level
        UK2Node_VariableGet* GetLWC = DGRBP::AddVarGet(EG, TEXT("LevelWinCount"), 760, 5040);
        UK2Node_CallFunction* IncLWC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 920, 5040);
        DGRBP::Connect(GetLWC->FindPin(TEXT("LevelWinCount")), IncLWC->FindPin(TEXT("A")));
        IncLWC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetLWC = DGRBP::AddVarSet(EG, TEXT("LevelWinCount"), 1080, 4900);
        DGRBP::Connect(IncLWC->GetReturnValuePin(), SetLWC->FindPin(TEXT("LevelWinCount")));
        DGRBP::Exec(SetWonL, SetLWC);

        UK2Node_VariableGet* GetCurR = DGRBP::AddVarGet(EG, TEXT("CurrentRound"), 1260, 5040);
        UK2Node_VariableSet* SaveCurR = DGRBP::AddVarSet(EG, TEXT("SavedWonRound"), 1380, 4900);
        DGRBP::Connect(GetCurR->FindPin(TEXT("CurrentRound")), SaveCurR->FindPin(TEXT("SavedWonRound")));
        UK2Node_CallFunction* RndLt3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1420, 5040);
        DGRBP::Connect(SetLWC->FindPin(TEXT("Output_Get")), RndLt3->FindPin(TEXT("A")));
        RndLt3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
        UK2Node_IfThenElse* BrRnd = DGRBP::AddBranch(EG, 1600, 4900);
        DGRBP::Exec(SetLWC, SaveCurR);
        DGRBP::Exec(SaveCurR, BrRnd);
        DGRBP::Connect(RndLt3->GetReturnValuePin(), BrRnd->GetConditionPin());

        // LevelWinCount < 3 -> CurrentRound++
        UK2Node_CallFunction* IncR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1820, 4800);
        DGRBP::Connect(GetCurR->FindPin(TEXT("CurrentRound")), IncR->FindPin(TEXT("A")));
        IncR->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetRInc = DGRBP::AddVarSet(EG, TEXT("CurrentRound"), 2000, 4820);
        DGRBP::Connect(IncR->GetReturnValuePin(), SetRInc->FindPin(TEXT("CurrentRound")));
        DGRBP::Exec(BrRnd, SetRInc, UEdGraphSchema_K2::PN_Then);

        // LevelWinCount >= 3 -> LevelWinCount = 0, CurrentRound = 1, CurrentLevel++
        UK2Node_VariableSet* SetLWC0 = DGRBP::AddVarSet(EG, TEXT("LevelWinCount"), 1820, 5040);
        SetLWC0->FindPin(TEXT("LevelWinCount"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetR1 = DGRBP::AddVarSet(EG, TEXT("CurrentRound"), 2020, 5040);
        SetR1->FindPin(TEXT("CurrentRound"))->DefaultValue = TEXT("1");
        UK2Node_VariableGet* GetCurL = DGRBP::AddVarGet(EG, TEXT("CurrentLevel"), 2200, 5160);
        UK2Node_CallFunction* IncL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2380, 5160);
        DGRBP::Connect(GetCurL->FindPin(TEXT("CurrentLevel")), IncL->FindPin(TEXT("A")));
        IncL->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetLInc = DGRBP::AddVarSet(EG, TEXT("CurrentLevel"), 2540, 5040);
        DGRBP::Connect(IncL->GetReturnValuePin(), SetLInc->FindPin(TEXT("CurrentLevel")));
        DGRBP::Exec(BrRnd, SetLWC0, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetLWC0, SetR1);
        DGRBP::Exec(SetR1, SetLInc);

        UK2Node_CallFunction* CallEnd = DGRBP::AddSelfCall(EG, TEXT("EndRoundToSideA"), 3540, 4900);
        UK2Node_CallFunction* ClrPenVic = DGRBP::AddSelfCall(EG, TEXT("ClearAllPlayersRoundPenalties"), 2640, 4760);
        UK2Node_CallFunction* Wake99Vic = DGRBP::AddSelfCall(EG, TEXT("WakeAllDownedInPlaceAt99"), 2900, 4760);
        UK2Node_VariableGet* GetBCVic = DGRBP::AddVarGet(EG, TEXT("BattleCore"), 3020, 4960);
        UK2Node_VariableGet* GetRewVic = DGRBP::AddVarGet(EG, TEXT("LastBaseVictoryReward"), 3180, 4960, CoreClass);
        DGRBP::Connect(GetBCVic->FindPin(TEXT("BattleCore")), GetRewVic->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetRewFb = DGRBP::AddVarGet(EG, TEXT("LastVictoryReward"), 3180, 5020, CoreClass);
        DGRBP::Connect(GetBCVic->FindPin(TEXT("BattleCore")), GetRewFb->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* HasBaseR = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3300, 4960);
        DGRBP::Connect(GetRewVic->FindPin(TEXT("LastBaseVictoryReward")), HasBaseR->FindPin(TEXT("A")));
        HasBaseR->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* PickRewV = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 3420, 4980);
        DGRBP::Connect(HasBaseR->GetReturnValuePin(), PickRewV->FindPin(TEXT("bPickA")));
        DGRBP::Connect(GetRewVic->FindPin(TEXT("LastBaseVictoryReward")), PickRewV->FindPin(TEXT("A")));
        DGRBP::Connect(GetRewFb->FindPin(TEXT("LastVictoryReward")), PickRewV->FindPin(TEXT("B")));
        UK2Node_CallFunction* AwardVic = DGRBP::AddSelfCall(EG, TEXT("AwardVictoryToParticipants"), 3200, 4760);
        DGRBP::Connect(PickRewV->GetReturnValuePin(), AwardVic->FindPin(TEXT("RewardCoins")));
        DGRBP::Connect(WonPin, AwardVic->FindPin(TEXT("WonLevel")));

        // After awarding victory (including personal Miser01 x2), expire round buffs & spawn intermission souls + 30% Rabbit
        UK2Node_VariableGet* GetSMVic = DGRBP::AddVarGet(EG, TEXT("SoulAndRabbitManager"), 3340, 4560);
        UK2Node_CallFunction* ValSMVic = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3480, 4560);
        DGRBP::Connect(GetSMVic->FindPin(TEXT("SoulAndRabbitManager")), ValSMVic->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSMVic = DGRBP::AddBranch(EG, 3420, 4760);
        DGRBP::Connect(ValSMVic->GetReturnValuePin(), BrSMVic->GetConditionPin());
        UK2Node_CallFunction* CallSMClean = DGRBP::AddCall(EG, SoulMgrClass, TEXT("OnRoundEndedCleanup"), 3540, 4440);
        DGRBP::Connect(GetSMVic->FindPin(TEXT("SoulAndRabbitManager")), CallSMClean->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* CallSMInter = DGRBP::AddCall(EG, SoulMgrClass, TEXT("OnIntermissionStarted"), 3740, 4440);
        DGRBP::Connect(GetSMVic->FindPin(TEXT("SoulAndRabbitManager")), CallSMInter->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(SetRInc, ClrPenVic);
        DGRBP::Exec(SetLInc, ClrPenVic);
        DGRBP::Exec(ClrPenVic, Wake99Vic);
        DGRBP::Exec(Wake99Vic, AwardVic);
        // Overkill check (SPEC.md §2, §4.1, §5): unlock Lust souls and trigger Puke clip + backroom walk BEFORE EndRoundToSideA
        UK2Node_VariableGet* GetOKVic = DGRBP::AddVarGet(EG, TEXT("bLastIsOverkill"), 3180, 5080, CoreClass);
        DGRBP::Connect(GetBCVic->FindPin(TEXT("BattleCore")), GetOKVic->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrOKVic = DGRBP::AddBranch(EG, 3400, 4760);
        DGRBP::Connect(GetOKVic->FindPin(TEXT("bLastIsOverkill")), BrOKVic->GetConditionPin());
        UK2Node_VariableSet* SetLustUnl = DGRBP::AddVarSet(EG, TEXT("bLustSoulUnlocked"), 3580, 4640);
        SetLustUnl->FindPin(TEXT("bLustSoulUnlocked"))->DefaultValue = TEXT("true");
        UK2Node_VariableGet* GetFemOK = DGRBP::AddVarGet(EG, TEXT("FemmeBillboard"), 3600, 4520);
        UK2Node_CallFunction* ValFemOK = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3760, 4520);
        DGRBP::Connect(GetFemOK->FindPin(TEXT("FemmeBillboard")), ValFemOK->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFemOK = DGRBP::AddBranch(EG, 3780, 4640);
        DGRBP::Connect(ValFemOK->GetReturnValuePin(), BrFemOK->GetConditionPin());
        UK2Node_CallFunction* CallPukeOK = DGRBP::AddCall(EG, FemmeClass, TEXT("StartOverkillPukeAndDepart"), 3960, 4600);
        DGRBP::Connect(GetFemOK->FindPin(TEXT("FemmeBillboard")), CallPukeOK->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(WonPin, CallPukeOK->FindPin(TEXT("WonLevel")));

        // Normal win defeat puke (Item 2): play Puke clip once before exiting combat mode
        UK2Node_IfThenElse* BrFemNorm = DGRBP::AddBranch(EG, 3780, 4880);
        DGRBP::Connect(ValFemOK->GetReturnValuePin(), BrFemNorm->GetConditionPin());
        UK2Node_CallFunction* CallPukeNorm = DGRBP::AddCall(EG, FemmeClass, TEXT("StartNormalDefeatPuke"), 3980, 4860);
        DGRBP::Connect(GetFemOK->FindPin(TEXT("FemmeBillboard")), CallPukeNorm->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(WonPin, CallPukeNorm->FindPin(TEXT("WonLevel")));
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("SavedWonRound"), 3840, 4980)->FindPin(TEXT("SavedWonRound")), CallPukeNorm->FindPin(TEXT("WonRound")));

        DGRBP::Exec(AwardVic, BrOKVic);
        DGRBP::Exec(BrOKVic, SetLustUnl, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetLustUnl, BrFemOK);
        DGRBP::Exec(BrFemOK, CallPukeOK, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallPukeOK, CallEnd);
        DGRBP::Exec(BrFemOK, CallEnd, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrOKVic, BrFemNorm, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFemNorm, CallPukeNorm, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallPukeNorm, CallEnd);
        DGRBP::Exec(BrFemNorm, CallEnd, UEdGraphSchema_K2::PN_Else);
        // Run OnRoundEndedCleanup + OnIntermissionStarted AFTER EndRoundToSideA sets bRoundActive=false so <=99% clamp executes
        DGRBP::Exec(CallEnd, BrSMVic);
        DGRBP::Exec(BrSMVic, CallSMClean, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallSMClean, CallSMInter);
    }
    UK2Node_CustomEvent* EvEnf = nullptr;
    UK2Node_CustomEvent* EvTeam = nullptr;
    UK2Node_CustomEvent* EvTick = nullptr;
    for (UEdGraphNode* N : EG->Nodes) {
        if (UK2Node_CustomEvent* Ev = Cast<UK2Node_CustomEvent>(N)) {
            if (Ev->CustomFunctionName == TEXT("EnforcePassedOutReviveBlock")) EvEnf = Ev;
            else if (Ev->CustomFunctionName == TEXT("HandleDGRTeamPassedOut")) EvTeam = Ev;
            else if (Ev->CustomFunctionName == TEXT("TickWipeCountdown")) EvTick = Ev;
        }
    }
    if (!EvEnf || !EvTeam || !EvTick) {
        OutErr = TEXT("Pre-declared PassedOut custom events not found on BP_DGR_GameManager");
        return false;
    }

    // 11a. EnforcePassedOutReviveBlock(TargetChar):
    //      If TargetChar is valid && IsPlayerDownedInGame(ResolvePlayerKeyForChar(TargetChar)) -> UsableComponent->SetCanUse(false)
    {
        UEdGraphPin* InChar = EvEnf->FindPin(TEXT("TargetChar"));
        UK2Node_CallFunction* ValC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 260, 5720);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(EG, 460, 5600);
        DGRBP::Exec(EvEnf, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(EG, TEXT("ResolvePlayerKeyForChar"), 660, 5720);
        DGRBP::Connect(InChar, ResKey->FindPin(TEXT("TargetChar")));
        UK2Node_CallFunction* IsDown = DGRBP::AddSelfCall(EG, TEXT("IsPlayerDownedInGame"), 920, 5720);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), IsDown->FindPin(TEXT("PlayerKey")));

        UK2Node_IfThenElse* BrDown = DGRBP::AddBranch(EG, 1180, 5600);
        DGRBP::Exec(BrC, BrDown, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsDown->FindPin(TEXT("bIsDowned")), BrDown->GetConditionPin());

        UK2Node_VariableGet* GetUs = DGRBP::AddVarGet(EG, TEXT("UsableComponent"), 1400, 5720, APlayerCharacter::StaticClass());
        DGRBP::Connect(InChar, GetUs->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCan = DGRBP::AddCall(EG, USingleUsableComponent::StaticClass(), TEXT("SetCanUse"), 1640, 5600);
        DGRBP::Connect(GetUs->FindPin(TEXT("UsableComponent")), SetCan->FindPin(UEdGraphSchema_K2::PN_Self));
        SetCan->FindPin(TEXT("CanUse"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrDown, SetCan, UEdGraphSchema_K2::PN_Then);
    }

    // 11b. HandleDGRTeamPassedOut():
    //      If !bInDGRGame || bWipeCountdownActive -> return.
    //      If HasAnyDownedPlayerAvailableLP():
    //          bWipeCountdownActive = true; WipeCountdownRemaining = 10.0;
    //          WipeCountdownHandle = K2_SetTimer(this, "TickWipeCountdown", 0.25, bLooping=true)
    //      Else:
    //          TriggerRunDefeat(bUseMedBay = true)
    {
        UK2Node_VariableGet* GetInG = DGRBP::AddVarGet(EG, TEXT("bInDGRGame"), 240, 6120);
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bWipeCountdownActive"), 240, 6180);
        UK2Node_CallFunction* NotAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 460, 6180);
        DGRBP::Connect(GetAct->FindPin(TEXT("bWipeCountdownActive")), NotAct->FindPin(TEXT("A")));
        UK2Node_CallFunction* Guard = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 660, 6140);
        DGRBP::Connect(GetInG->FindPin(TEXT("bInDGRGame")), Guard->FindPin(TEXT("A")));
        DGRBP::Connect(NotAct->GetReturnValuePin(), Guard->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrGuard = DGRBP::AddBranch(EG, 860, 6000);
        DGRBP::Exec(EvTeam, BrGuard);
        DGRBP::Connect(Guard->GetReturnValuePin(), BrGuard->GetConditionPin());

        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(EG, TEXT("HasAnyDownedPlayerAvailableLP"), 1080, 6140);
        UK2Node_IfThenElse* BrLP = DGRBP::AddBranch(EG, 1340, 6000);
        DGRBP::Exec(BrGuard, BrLP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), BrLP->GetConditionPin());

        // True (LP > 0): start WipeCountdownTimer with WipeCountdownSec from DT_DGR_MainGameRule
        UK2Node_CallFunction* CallWipeCfg = DGRBP::AddCall(EG, MathClass, TEXT("GetMainGameRuleConfig"), 1560, 5920);
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(EG, TEXT("bWipeCountdownActive"), 1840, 5920);
        SetAct->FindPin(TEXT("bWipeCountdownActive"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(EG, TEXT("WipeCountdownRemaining"), 2100, 5920);
        DGRBP::Connect(CallWipeCfg->FindPin(TEXT("WipeCountdownSec")), SetRem->FindPin(TEXT("WipeCountdownRemaining")));

        UK2Node_CallFunction* SetTimer = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2380, 5920);
        SetTimer->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("TickWipeCountdown");
        SetTimer->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.25");
        SetTimer->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");

        UK2Node_VariableSet* SetH = DGRBP::AddVarSet(EG, TEXT("WipeCountdownHandle"), 2720, 5920);
        DGRBP::Connect(SetTimer->GetReturnValuePin(), SetH->FindPin(TEXT("WipeCountdownHandle")));

        DGRBP::Exec(BrLP, CallWipeCfg, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallWipeCfg, SetAct);
        DGRBP::Exec(SetAct, SetRem);
        DGRBP::Exec(SetRem, SetTimer);
        DGRBP::Exec(SetTimer, SetH);

        // False (LP == 0): immediate TriggerRunDefeat(bUseMedBay = true)
        UK2Node_CallFunction* CallDef = DGRBP::AddSelfCall(EG, TEXT("TriggerRunDefeat"), 1600, 6140);
        CallDef->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrLP, CallDef, UEdGraphSchema_K2::PN_Else);
    }

    // 11c. TickWipeCountdown():
    //      If !bWipeCountdownActive -> CancelWipeCountdown()
    //      Else if !IsAllPlayersPassedOut() -> CancelWipeCountdown() (Late Join / revive)
    //      Else if !HasAnyDownedPlayerAvailableLP() -> TriggerRunDefeat(true) (disconnect of last LP holder)
    //      Else: WipeCountdownRemaining -= 0.25; if <= 0.0 -> TriggerRunDefeat(true)
    {
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bWipeCountdownActive"), 240, 6520);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 440, 6400);
        DGRBP::Exec(EvTick, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bWipeCountdownActive")), BrAct->GetConditionPin());

        UK2Node_CallFunction* Cancel0 = DGRBP::AddSelfCall(EG, TEXT("CancelWipeCountdown"), 680, 6620);
        DGRBP::Exec(BrAct, Cancel0, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* AllPO = DGRBP::AddSelfCall(EG, TEXT("IsAllPlayersPassedOut"), 680, 6500);
        UK2Node_IfThenElse* BrAll = DGRBP::AddBranch(EG, 940, 6400);
        DGRBP::Exec(BrAct, BrAll, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(AllPO->FindPin(TEXT("bAllPassedOut")), BrAll->GetConditionPin());
        DGRBP::Exec(BrAll, Cancel0, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* HasLP = DGRBP::AddSelfCall(EG, TEXT("HasAnyDownedPlayerAvailableLP"), 1180, 6500);
        UK2Node_IfThenElse* BrLP = DGRBP::AddBranch(EG, 1460, 6400);
        DGRBP::Exec(BrAll, BrLP, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasLP->FindPin(TEXT("bHasLP")), BrLP->GetConditionPin());

        UK2Node_CallFunction* DefNow = DGRBP::AddSelfCall(EG, TEXT("TriggerRunDefeat"), 1740, 6600);
        DefNow->FindPin(TEXT("bUseMedBay"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrLP, DefNow, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetRem = DGRBP::AddVarGet(EG, TEXT("WipeCountdownRemaining"), 1700, 6480);
        UK2Node_CallFunction* Sub = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 1920, 6480);
        DGRBP::Connect(GetRem->FindPin(TEXT("WipeCountdownRemaining")), Sub->FindPin(TEXT("A")));
        Sub->FindPin(TEXT("B"))->DefaultValue = TEXT("0.25");
        UK2Node_VariableSet* SetRem = DGRBP::AddVarSet(EG, TEXT("WipeCountdownRemaining"), 2140, 6400);
        DGRBP::Connect(Sub->GetReturnValuePin(), SetRem->FindPin(TEXT("WipeCountdownRemaining")));

        UK2Node_CallFunction* Le0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 2380, 6500);
        DGRBP::Connect(Sub->GetReturnValuePin(), Le0->FindPin(TEXT("A")));
        Le0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_IfThenElse* BrExp = DGRBP::AddBranch(EG, 2580, 6400);
        DGRBP::Connect(Le0->GetReturnValuePin(), BrExp->GetConditionPin());

        DGRBP::Exec(BrLP, SetRem, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRem, BrExp);
        DGRBP::Exec(BrExp, DefNow, UEdGraphSchema_K2::PN_Then);
    }
    }

    // --- Authority SyncAllBridgeSession7HUDStates & Client RefreshAllLocalSession7HUDs + OnRep ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(GMBP, TEXT("SyncAllBridgeSession7HUDStates"), Entry, OutErr);
        if (!G) return false;
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Bridges"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 220, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = BridgeClass;
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Bridges"), 540, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Bridges")));
        DGRBP::Exec(Entry, GetAll);
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Bridges"), 760, 140);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 960, 140);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Bridges")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 960, 60);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1160, 80);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1340, 0);
        DGRBP::Exec(SetArr, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1540, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Bridges")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1540, 320);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNext = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1740, 320);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetNext->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetNext, BrL);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1740, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastBr->GetCastSourcePin());
        DGRBP::Exec(BrL, CastBr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastBr, SetNext, UEdGraphSchema_K2::PN_CastFailed);

        // Resolve authoritative PlayerKey via Bridge->OwnerPlayerState->PawnPrivate -> ResolvePlayerKeyForChar
        UK2Node_VariableGet* GetPS = DGRBP::AddVarGet(G, TEXT("OwnerPlayerState"), 2000, 160, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), GetPS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetPwn = DGRBP::AddVarGet(G, TEXT("PawnPrivate"), 2220, 160, APlayerState::StaticClass());
        DGRBP::Connect(GetPS->FindPin(TEXT("OwnerPlayerState")), GetPwn->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastCh = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 2100, 0);
        DGRBP::Connect(GetPwn->FindPin(TEXT("PawnPrivate")), CastCh->GetCastSourcePin());
        DGRBP::Exec(CastBr, CastCh);
        DGRBP::Exec(CastCh, SetNext, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_CallFunction* ResKey = DGRBP::AddSelfCall(G, TEXT("ResolvePlayerKeyForChar"), 2400, 160);
        DGRBP::Connect(CastCh->GetCastResultPin(), ResKey->FindPin(TEXT("TargetChar")));

        UK2Node_CallFunction* CanIW = DGRBP::AddSelfCall(G, TEXT("CanPlayerActivateIronWill"), 2640, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanIW->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* CanSur = DGRBP::AddSelfCall(G, TEXT("CanPlayerSurrender"), 2920, 0);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), CanSur->FindPin(TEXT("PlayerKey")));
        UK2Node_CallFunction* GetLP = DGRBP::AddSelfCall(G, TEXT("GetPlayerCurrentLP"), 2920, 160);
        DGRBP::Connect(ResKey->FindPin(TEXT("PlayerKey")), GetLP->FindPin(TEXT("PlayerKey")));

        UK2Node_VariableSet* SetRepIW = DGRBP::AddVarSet(G, TEXT("bRepCanActivateIronWill"), 3240, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepIW->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CanIW->FindPin(TEXT("bCanActivate")), SetRepIW->FindPin(TEXT("bRepCanActivateIronWill")));

        UK2Node_VariableSet* SetRepLP = DGRBP::AddVarSet(G, TEXT("RepCurrentLP"), 3560, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepLP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetLP->FindPin(TEXT("CurrentLP")), SetRepLP->FindPin(TEXT("RepCurrentLP")));

        UK2Node_VariableSet* SetRepSur = DGRBP::AddVarSet(G, TEXT("bRepCanSurrender"), 3860, 0, BridgeClass);
        DGRBP::Connect(CastBr->GetCastResultPin(), SetRepSur->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CanSur->FindPin(TEXT("bCanSurrender")), SetRepSur->FindPin(TEXT("bRepCanSurrender")));

        DGRBP::Exec(CastCh, CanIW);
        DGRBP::Exec(CanIW, CanSur);
        DGRBP::Exec(CanSur, SetRepIW);
        DGRBP::Exec(SetRepIW, SetRepLP);
        DGRBP::Exec(SetRepLP, SetRepSur);
        DGRBP::Exec(SetRepSur, SetNext);
    }

    // 6d. Add RefreshAllLocalSession7HUDs() looping GetAllActorsOfClass(BP_DGR_PlayerBridge) (works on listen-host & clients!)
    //     and call it from GM::OnRep_DownedInGamePlayers & OnRep_bWipeCountdownActive
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("RefreshAllLocalSession7HUDs"), Entry);
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Br"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_I"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAll = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 220, 0);
        GetAll->FindPin(TEXT("ActorClass"))->DefaultObject = BridgeClass;
        UK2Node_VariableSet* SetArr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Br"), 520, 0);
        DGRBP::Connect(GetAll->FindPin(TEXT("OutActors")), SetArr->FindPin(TEXT("L_Br")));
        DGRBP::Exec(Entry, GetAll);
        DGRBP::Exec(GetAll, SetArr);

        UK2Node_VariableGet* GetArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_Br"), 740, 140);
        UK2Node_CallArrayFunction* Len = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 940, 140);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Br")), Len->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetI = DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 940, 60);
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1140, 80);
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(Len->GetReturnValuePin(), Lt->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 1320, 0);
        DGRBP::Exec(SetArr, BrL);
        DGRBP::Connect(Lt->GetReturnValuePin(), BrL->GetConditionPin());

        UK2Node_CallArrayFunction* GetEl = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1520, 160);
        DGRBP::Connect(GetArr->FindPin(TEXT("L_Br")), GetEl->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), GetEl->FindPin(TEXT("Index")));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1520, 300);
        DGRBP::Connect(GetI->FindPin(TEXT("L_I")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetNext = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 1720, 300);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetNext->FindPin(TEXT("L_I")));
        DGRBP::Exec(SetNext, BrL);

        UK2Node_DynamicCast* CastBr = DGRBP::AddCast(G, BridgeClass, 1740, 0);
        DGRBP::Connect(GetEl->FindPin(TEXT("Item")), CastBr->GetCastSourcePin());
        UK2Node_CallFunction* CallRef = DGRBP::AddCall(G, BridgeClass, TEXT("RefreshLocalSession7HUDs"), 2040, 0);
        DGRBP::Connect(CastBr->GetCastResultPin(), CallRef->FindPin(UEdGraphSchema_K2::PN_Self));

        DGRBP::Exec(BrL, CastBr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastBr, CallRef);
        DGRBP::Exec(CallRef, SetNext);
        DGRBP::Exec(CastBr, SetNext, UEdGraphSchema_K2::PN_CastFailed);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // TickFemmeIdleSoberingTimer -> TickFemmeIdleSobering(0.25) -> SyncAllBridgeSession7HUDStates()
    {
        UK2Node_CustomEvent* EvSoberTick = DGRBP::AddCustomEvent(EG, TEXT("TickFemmeIdleSoberingTimer"), 0, 0, 7200);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
        UK2Node_CallFunction* CallTick = DGRBP::AddSelfCall(EG, TEXT("TickFemmeIdleSobering"), 340, 7200);
        CallTick->FindPin(TEXT("DeltaSeconds"))->DefaultValue = TEXT("0.25");
        UK2Node_CallFunction* CallTrack = DGRBP::AddSelfCall(EG, TEXT("TrackAllPlayersIntoxication"), 560, 7200);
        UK2Node_CallFunction* CallSyncHuds = DGRBP::AddSelfCall(EG, TEXT("SyncAllBridgeSession7HUDStates"), 820, 7200);
        DGRBP::Exec(EvSoberTick, CallTick);
        DGRBP::Exec(CallTick, CallTrack);
        DGRBP::Exec(CallTrack, CallSyncHuds);
    }

    for (const TCHAR* RepFn : {TEXT("OnRep_DownedInGamePlayers"), TEXT("OnRep_bWipeCountdownActive")}) {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(GMBP, RepFn, Entry, OutErr);
        if (!G) return false;
        UK2Node_CallFunction* CallAll = DGRBP::AddSelfCall(G, TEXT("RefreshAllLocalSession7HUDs"), 260, 0);
        DGRBP::Exec(Entry, CallAll);
    }

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;

    return true;
}

inline bool FinalizeGameManager(
    UBlueprint* GMBP, UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
    UBlueprint* BarCounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxCtrlBP, UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP,
    UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
    UBlueprint* CoinFlipBP, UBlueprint* BattleCoreBP,
    UBlueprint* IntoxBP, UBlueprint* PassedOutBP, UBlueprint* LocBP, UBlueprint* SoulMgrBP,
    UWidgetBlueprint* PlayerHUDWBP, UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!GMBP || !BridgeBP || !FemmeBP || !SubtitlesWBP || !BarCounterBP || !BeerTapsBP || !JukeboxCtrlBP ||
        !SeatCtrlBP || !ShotGlassBP || !BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP ||
        !BattleCoreBP || !IntoxBP || !PassedOutBP || !LocBP || !SoulMgrBP || !PlayerHUDWBP || !HUDSubtitlesStub || !UISubtitleStub) {
        OutErr = TEXT("Null Blueprint passed to FinalizeGameManager");
        return false;
    }

    UClass* BridgeClass = BridgeBP->GeneratedClass;
    UClass* FemmeClass = FemmeBP->GeneratedClass;
    UClass* SubtitlesClass = SubtitlesWBP->GeneratedClass;
    UClass* CounterClass = BarCounterBP->GeneratedClass;
    UClass* JukeboxCtrlClass = JukeboxCtrlBP->GeneratedClass;
    UClass* SeatCtrlClass = SeatCtrlBP->GeneratedClass;
    UClass* SeatClass = SeatCtrlClass;
    UClass* MathClass = BattleMathBP->GeneratedClass;
    UClass* DeckClass = DeckRulesBP->GeneratedClass;
    UClass* VFXClass = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass = CoinFlipBP->GeneratedClass;
    UClass* CoreClass = BattleCoreBP->GeneratedClass;
    UClass* IntoxClass = IntoxBP->GeneratedClass;
    UClass* PassedOutClass = PassedOutBP->GeneratedClass;
    UClass* SoulMgrClass = SoulMgrBP->GeneratedClass;
    (void)SubtitlesClass;

    // Add typed SeatController and BattleCore variables now that their classes exist
    DGRBP::AddVariable(GMBP, TEXT("SeatController"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, SeatCtrlClass), TEXT(""), true, false);
    DGRBP::AddVariable(GMBP, TEXT("BattleCore"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, CoreClass), TEXT(""), true, false);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    // Pre-declare multicast/init custom events & ResetRunProgressPreserveMeta so all AddSelfCall nodes resolve exact pins
    UEdGraph* EG = DGRBP::RequireEventGraph(GMBP, OutErr);
    if (!EG) return false;
    UK2Node_CustomEvent* EvMcSpeak = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_FemmeSpeak"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 1600);
    DGRBP::AddCustomEventParam(EvMcSpeak, TEXT("LocRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    DGRBP::AddCustomEventParam(EvMcSpeak, TEXT("ClipRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name));
    DGRBP::AddCustomEventParam(EvMcSpeak, TEXT("Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
    UK2Node_CustomEvent* EvCloseMenus = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_CloseBarMenus"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 3550);
    UK2Node_CustomEvent* EvClearSubs = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_ClearSubtitles"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 3900);
    UK2Node_CustomEvent* EvInitS5 = DGRBP::AddCustomEvent(EG, TEXT("InitSession5Systems"), 0, 0, 3200);
    UK2Node_CustomEvent* EvInitS6 = DGRBP::AddCustomEvent(EG, TEXT("InitSession6Systems"), 0, 0, 4400);
    {
        UK2Node_FunctionEntry* ResetEntry = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("ResetRunProgressPreserveMeta"), ResetEntry);
        UK2Node_FunctionEntry* E1 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("SnapshotSinglePlayerPreRound"), E1);
        E1->CreateUserDefinedPin(TEXT("PlayerKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UK2Node_FunctionEntry* E2 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("SnapshotAllPlayersPreRoundProgress"), E2);
        UK2Node_FunctionEntry* E3 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("RollbackAllParticipantsToRoundStart"), E3);
        UK2Node_FunctionEntry* E4 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("PrepareAllDwarfsForNewRound"), E4);
        UK2Node_FunctionEntry* E5 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("ClearAllDwarfsRoundActiveFlag"), E5);
        UK2Node_FunctionEntry* E6 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("TrackAllPlayersIntoxication"), E6);
        UK2Node_FunctionEntry* E7 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("RestorePlayerIntoxAfterPossess"), E7);
        E7->CreateUserDefinedPin(TEXT("InPawn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APawn::StaticClass()), EGPD_Output);
        UK2Node_FunctionEntry* E8 = nullptr;
        DGRBP::AddFunctionGraph(GMBP, TEXT("SyncAllBridgeSession7HUDStates"), E8);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    if (!DGRK2::AddNativeSubtitleHelpers(GMBP, PlayerHUDWBP, HUDSubtitlesStub, UISubtitleStub, OutErr)) return false;
    if (!AddBarAndRoundFunctions(GMBP, CounterClass, JukeboxCtrlClass, SeatCtrlClass, BridgeClass, FemmeClass, MathClass, CoreClass, IntoxClass, SoulMgrClass, OutErr)) return false;
    if (!AddIntoxAndPassedOutFunctions(GMBP, SeatClass, CoreClass, IntoxClass, PassedOutClass, MathClass, FemmeClass, OutErr)) return false;
    if (!AddSession7SystemFunctions(GMBP, MathClass, DeckClass, CoreClass, SeatCtrlClass, JukeboxCtrlClass, IntoxClass, PassedOutClass, FemmeClass, SoulMgrClass, OutErr)) return false;
    if (!AddCoreAndEventGraph(GMBP, BridgeClass, FemmeClass, SubtitlesClass, CounterClass, JukeboxCtrlClass, SeatCtrlClass, MathClass, DeckClass, VFXClass, CoinClass, CoreClass, IntoxClass, LocBP->GeneratedClass, SoulMgrClass, EvMcSpeak, EvCloseMenus, EvInitS5, EvInitS6, OutErr)) return false;
    if (!DGRK2::AddGameManagerSoulReplaceHandler(GMBP, SoulMgrClass, OutErr)) return false;
    if (!DGRK2::AddGameManagerSoulInspectGestureHandler(GMBP, SeatCtrlClass, OutErr)) return false;
    // Body of Multicast_ClearSubtitles: clear vanilla HUD_Subtitles::SubtitleShout
    {
        UK2Node_CallFunction* CallClrNative = DGRBP::AddSelfCall(EG, TEXT("ClearNativeFemmeSubtitle"), 260, 3900);
        DGRBP::Exec(EvClearSubs, CallClrNative);
    }
    if (!DGRK2::AddCombatAndEconomyServerHandlers(GMBP, CoreClass, SeatCtrlClass, BridgeClass, MathClass, CounterClass, OutErr)) return false;
    if (!DGRK2::FinalizeCombatAVOnGameManager(GMBP, LocBP, FemmeBP, BarCounterBP, BeerTapsBP, JukeboxCtrlBP, SeatCtrlBP, ShotGlassBP, BattleCoreBP, BridgeBP, BattleMathBP, OutErr)) return false;
    if (!DGRK2::FinalizeDiegeticSyncOnGM(GMBP, BarCounterBP, SeatCtrlBP, ShotGlassBP, BattleCoreBP, CoinFlipBP, OutErr)) return false;

    if (AActor* CDO = Cast<AActor>(GMBP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    return DGRBP::CompileAndSaveBlueprint(GMBP, OutErr);
}

} // namespace DGRGameManager
