#include "DGRK2GameManager.h"
#include "DGRK2GameManagerInternal.h"
#include "DGRK2CombatAV.h"
#include "DGRK2DiegeticScreens.h"
#include "DGRK2NativeSubtitles.h"
#include "DGRK2PlayerProgressSSOT.h"
#include "DGRK2SoulGameHooks.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"
#include "FSDPlayerController.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "InstantUsable.h"
#include "PlayerCharacter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "SpaceRigBar.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

UBlueprint* CreateGameManagerSkeleton(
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
    if (!GMBP) { OutErr = TEXT("Failed to create BP_DGR_GameManager"); return nullptr; }

    UClass* BridgeClass   = BridgeBP->GeneratedClass;
    UClass* FemmeClass    = FemmeBP->GeneratedClass;
    UClass* SubtitlesCls  = SubtitlesWBP->GeneratedClass;
    UClass* CounterClass  = BarCounterBP->GeneratedClass;
    UClass* JukeboxClass  = JukeboxCtrlBP->GeneratedClass;
    UClass* DeckClass     = DeckRulesBP->GeneratedClass;
    UClass* VFXClass      = DrinkVFXBP->GeneratedClass;
    UClass* CoinClass     = CoinFlipBP->GeneratedClass;
    UClass* IntoxClass    = IntoxBP->GeneratedClass;
    UClass* SoulMgrClass  = SoulMgrBP->GeneratedClass;

    USCS_Node* RootNode = DGRBP::AddSCSComponent(GMBP, USceneComponent::StaticClass(), TEXT("Root"));
    USoundClass* SfxCls = DGRBP::GetOrCreateVanillaSfxSoundClass();
    USoundAttenuation* GenAtten = Cast<USoundAttenuation>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));
    for (const TCHAR* CompName : { TEXT("CombatSfxAudioA"), TEXT("CombatSfxAudioB") }) {
        USCS_Node* N = DGRBP::AddSCSComponent(GMBP, UAudioComponent::StaticClass(), CompName, RootNode);
        if (UAudioComponent* AC = Cast<UAudioComponent>(N->ComponentTemplate)) {
            AC->bAutoActivate = false;
            AC->VolumeMultiplier = 2.0f;
            if (SfxCls) AC->SoundClassOverride = SfxCls;
            if (GenAtten) AC->AttenuationSettings = GenAtten;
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

    FK2Diag Diag;
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FltT    = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType PST     = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType StrIntM = FK2Emitter::PinMap(StrT, IntT);
    const FEdGraphPinType StrBlnM = FK2Emitter::PinMap(StrT, BoolT);
    const FEdGraphPinType StrFltM = FK2Emitter::PinMap(StrT, FltT);

    auto AddV = [&](const TCHAR* Name, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(GMBP, Name, T, S, Diag);
    };

    AddV(TEXT("bUseCombatSfxB"),         BoolT, TEXT("false"));
    AddV(TEXT("bHideLloydVisuals"),      BoolT, TEXT("true"),  true, true);
    AddV(TEXT("FemmeBillboard"),         FK2Emitter::PinObject(FemmeClass), TEXT(""), true);
    AddV(TEXT("SubtitlesWidget"),        FK2Emitter::PinObject(SubtitlesCls));
    AddV(TEXT("TipJarUsable"),           FK2Emitter::PinObject(UInstantUsable::StaticClass()));
    AddV(TEXT("TipReactionCount"),       IntT,  TEXT("0"));
    AddV(TEXT("bBarInteractionsBound"),  BoolT, TEXT("false"));
    AddV(TEXT("BartenderActor"),         FK2Emitter::PinObject(ASpaceRigBar::StaticClass()));
    AddV(TEXT("LloydHiddenCount"),       IntT,  TEXT("0"));
    AddV(TEXT("PlayerBridges"),          FK2Emitter::PinMap(PST, FK2Emitter::PinObject(BridgeClass)));
    AddV(TEXT("PlayerKeysByState"),      FK2Emitter::PinMap(PST, StrT));
    AddV(TEXT("DisconnectTimestamps"),   StrFltM);
    AddV(TEXT("BoundControllers"),       FK2Emitter::PinArray(FK2Emitter::PinObject(AFSDPlayerController::StaticClass())));

    AddV(TEXT("BarCounter"),             FK2Emitter::PinObject(CounterClass), TEXT(""), true);
    AddV(TEXT("JukeboxController"),      FK2Emitter::PinObject(JukeboxClass), TEXT(""), true);
    AddV(TEXT("bRoundActive"),           BoolT, TEXT("false"), true);
    AddV(TEXT("bRunInProgress"),         BoolT, TEXT("false"), true);
    AddV(TEXT("bInIntermission"),        BoolT, TEXT("false"), true);
    AddV(TEXT("bHardMode"),              BoolT, TEXT("false"), true);
    AddV(TEXT("CurrentLevel"),           IntT,  TEXT("1"),     true);
    AddV(TEXT("CurrentRound"),           IntT,  TEXT("1"),     true);
    AddV(TEXT("LastWonLevel"),           IntT,  TEXT("1"),     true);
    AddV(TEXT("StartRequestCount"),      IntT,  TEXT("0"));
    AddV(TEXT("CashOutRequestCount"),    IntT,  TEXT("0"));

    AddV(TEXT("DeckAndRules"),           FK2Emitter::PinObject(DeckClass),    TEXT(""), true);
    AddV(TEXT("DrinkVFXController"),     FK2Emitter::PinObject(VFXClass),     TEXT(""), true);
    AddV(TEXT("CoinFlipActor"),          FK2Emitter::PinObject(CoinClass),    TEXT(""), true);
    AddV(TEXT("SoulAndRabbitManager"),   FK2Emitter::PinObject(SoulMgrClass), TEXT(""), true);

    AddV(TEXT("bInDGRGame"),             BoolT, TEXT("false"), true);
    AddV(TEXT("DownedInGamePlayers"),    FK2Emitter::PinArray(StrT), TEXT(""), true, true);
    AddV(TEXT("DownedFallSlotByKey"),    StrIntM);
    AddV(TEXT("CounterHolderPlayerId"),  StrT,  TEXT(""),      true);
    AddV(TEXT("CounterHolderFallTime"),  FltT,  TEXT("-1.0"));
    AddV(TEXT("bWipeCountdownActive"),   BoolT, TEXT("false"), true, true);
    AddV(TEXT("WipeCountdownRemaining"), FltT,  TEXT("0.0"),   true);
    AddV(TEXT("WipeCountdownHandle"),    FK2Emitter::PinStruct(TBaseStructure<FTimerHandle>::Get()));
    AddV(TEXT("PlayerCurrentLPByKey"),   StrIntM);
    AddV(TEXT("PlayerIronWillBlockedByKey"), StrBlnM);
    AddV(TEXT("LastDefeatUsedMedBay"),   BoolT, TEXT("false"));
    AddV(TEXT("DefeatTriggerCount"),     IntT,  TEXT("0"));

    AddV(TEXT("IdleElapsedSeconds"),     FltT,  TEXT("0.0"));
    AddV(TEXT("FamSoberAccumulator"),    FltT,  TEXT("0.0"));
    AddV(TEXT("bFamSoberingActive"),     BoolT, TEXT("false"), true);
    AddV(TEXT("SavedWonRound"),          IntT,  TEXT("1"));

    AddV(TEXT("RoundStartCoinsByKey"),     StrIntM);
    AddV(TEXT("RoundStartLiverXPByKey"),   StrIntM);
    AddV(TEXT("RoundStartLPByKey"),        StrIntM);
    AddV(TEXT("RoundStartAlcPenaltyByKey"),StrIntM);
    AddV(TEXT("LastTrackedIntoxPctByKey"), StrIntM);
    AddV(TEXT("LastTrackedIntoxTimeByKey"),StrFltM);

    AddV(TEXT("SpawnedCursedSoulSpots"), FK2Emitter::PinArray(IntT), TEXT(""), true, true);
    AddV(TEXT("SpawnedCursedSoulIDs"),   FK2Emitter::PinArray(StrT), TEXT(""), true);
    AddV(TEXT("PendingCursedSoulQueue"), IntT,  TEXT("0"),     true);
    AddV(TEXT("CursedSoulSpawnCount"),   IntT,  TEXT("0"));
    AddV(TEXT("bLustSoulUnlocked"),      BoolT, TEXT("false"), true);
    AddV(TEXT("bRabbitSpawned"),         BoolT, TEXT("false"), true);
    AddV(TEXT("LevelWinCount"),          IntT,  TEXT("0"),     true);

    AddV(TEXT("PlayerLiverXPByKey"),           StrIntM);
    AddV(TEXT("PlayerLiverLevelByKey"),        StrIntM);
    AddV(TEXT("PlayerHellCoinsByKey"),         StrIntM);
    AddV(TEXT("PlayerHasPaidEntryByKey"),      StrBlnM);
    AddV(TEXT("PlayerAlcoholMaxByKey"),        StrIntM);
    AddV(TEXT("PlayerRunAlcPenaltyByKey"),     StrIntM);
    AddV(TEXT("PlayerRoundAlcPenaltyByKey"),   StrIntM);
    AddV(TEXT("PlayerIcepickCountByKey"),      StrIntM);
    AddV(TEXT("PlayerParticipatedRoundByKey"), StrBlnM);
    AddV(TEXT("PlayerParticipatedWonByKey"),   StrBlnM);
    AddV(TEXT("PlayerActiveSoulsCountByKey"),  StrIntM);
    AddV(TEXT("PlayerPendingSoulsCountByKey"), StrIntM);
    AddV(TEXT("PlayerCardRankByKey"),          StrIntM);
    DGRK2::AddSSOTVariables(GMBP);

    AddV(TEXT("IronWillActivationCount"), IntT, TEXT("0"));
    AddV(TEXT("SurrenderTriggerCount"),   IntT, TEXT("0"));
    AddV(TEXT("StopGameTriggerCount"),    IntT, TEXT("0"));
    AddV(TEXT("ThirdCoolOffVoiceCount"),  IntT, TEXT("0"));

    // Pre-declared CustomEvents for PassedOut & BattleCore
    FK2Builder::BeginCustomEvent(GMBP, TEXT("EnforcePassedOutReviveBlock"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) }).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleDGRTeamPassedOut"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TickWipeCountdown"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleBattleRoundEnded"), Diag, {
        FK2ParamSpec::In(TEXT("Outcome"), IntT), FK2ParamSpec::In(TEXT("WonLevel"), IntT),
    }).End();
    DGRK2::AddCombatAVSkeletonOnGameManager(GMBP);
    DGRK2::AddDiegeticSyncSkeletonOnGM(GMBP);

    // Leaf callbacks (implemented immediately, zero circular deps)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncPlayerIntoxication"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("AlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("bIsBust"), BoolT),
            FK2ParamSpec::Out(TEXT("AppliedTargetPct"), IntT),
        });
        F.Set(TEXT("AppliedTargetPct"), F.Int(-1));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            F.TryCast(F.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent")), IntoxClass, [&](const FK2Val& IC) {
                FK2Val Pct;
                F.CallOn(IC, IntoxClass, TEXT("SyncDGRAlcohol"), {
                    FK2Arg::Named(TEXT("CurrentAlcohol"), F.Param(TEXT("CurrentAlcohol"))),
                    FK2Arg::Named(TEXT("AlcoholMax"),     F.Param(TEXT("AlcoholMax"))),
                    FK2Arg::Named(TEXT("bIsBust"),        F.Param(TEXT("bIsBust"))),
                    FK2Arg::Out(Pct, TEXT("AppliedTargetPct")),
                });
                F.Set(TEXT("AppliedTargetPct"), Pct);
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ResolvePlayerKeyForChar"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::Out(TEXT("PlayerKey"), StrT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        F.Set(TEXT("PlayerKey"), F.Str(TEXT("")));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val PS = F.ExtGet(Ch, APawn::StaticClass(), TEXT("PlayerState"));
            F.If(PS.IsValidObj(), [&] {
                FK2Val FoundVal;
                FK2Val Has = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, FoundVal);
                F.Set(TEXT("PlayerKey"), GMSelStr(F, Has, FoundVal, F.Str(TEXT(""))));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("NotifyCounterAction"), Diag);
        F.Set(TEXT("IdleElapsedSeconds"),  F.Float(0.0f));
        F.Set(TEXT("FamSoberAccumulator"), F.Float(0.0f));
        F.Set(TEXT("bFamSoberingActive"),  F.Bool(false));
        F.End();
    }

    // Forward-declared stub signatures for SeatController & BattleCore
    FK2Builder::BeginFunction(GMBP, TEXT("OnPlayerSeatedAtCounter"), Diag, { FK2ParamSpec::In(TEXT("SeatedChar"), CharT) }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("BustPlayerInGame"), Diag, {
        FK2ParamSpec::In(TEXT("TargetChar"), CharT), FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        FK2ParamSpec::Out(TEXT("AssignedSlot"), IntT),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("HandleThirdCoolOffSelfDestruct"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("HandleBustBothDraw"), Diag).End();

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRK2::AddSSOTLeafFunctions(
            GMBP, BattleMathBP->GeneratedClass, DeckClass, BridgeClass, SoulMgrClass, OutErr)) {
        return nullptr;
    }
    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return nullptr;
    return GMBP;
}

bool FinalizeGameManager(
    UBlueprint* GMBP, UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
    UBlueprint* BarCounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxCtrlBP,
    UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleMathBP,
    UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
    UBlueprint* BattleCoreBP, UBlueprint* IntoxBP, UBlueprint* PassedOutBP, UBlueprint* LocBP,
    UBlueprint* SoulMgrBP, UWidgetBlueprint* PlayerHUDWBP, UWidgetBlueprint* HUDSubtitlesStub,
    UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!GMBP || !BridgeBP || !FemmeBP || !SubtitlesWBP || !BarCounterBP || !BeerTapsBP || !JukeboxCtrlBP ||
        !SeatCtrlBP || !ShotGlassBP || !BattleMathBP || !DeckRulesBP || !DrinkVFXBP || !CoinFlipBP ||
        !BattleCoreBP || !IntoxBP || !PassedOutBP || !LocBP || !SoulMgrBP || !PlayerHUDWBP ||
        !HUDSubtitlesStub || !UISubtitleStub) {
        OutErr = TEXT("Null Blueprint passed to FinalizeGameManager");
        return false;
    }

    FGMClasses C;
    C.Bridge    = BridgeBP->GeneratedClass;
    C.Femme     = FemmeBP->GeneratedClass;
    C.Counter   = BarCounterBP->GeneratedClass;
    C.Jukebox   = JukeboxCtrlBP->GeneratedClass;
    C.Seat      = SeatCtrlBP->GeneratedClass;
    C.Math      = BattleMathBP->GeneratedClass;
    C.Deck      = DeckRulesBP->GeneratedClass;
    C.VFX       = DrinkVFXBP->GeneratedClass;
    C.Coin      = CoinFlipBP->GeneratedClass;
    C.Core      = BattleCoreBP->GeneratedClass;
    C.Intox     = IntoxBP->GeneratedClass;
    C.PassedOut = PassedOutBP->GeneratedClass;
    C.Loc       = LocBP->GeneratedClass;
    C.SoulMgr   = SoulMgrBP->GeneratedClass;

    FK2Diag Diag;
    FK2VarSpec Rep; Rep.bReplicated = true;
    FK2Emitter::AddVariable(GMBP, TEXT("SeatController"), FK2Emitter::PinObject(C.Seat), Rep, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("BattleCore"),     FK2Emitter::PinObject(C.Core), Rep, Diag);

    constexpr uint32 kNetMcRel = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;
    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_FemmeSpeak"), Diag, {
        FK2ParamSpec::In(TEXT("LocRowName"),  FK2Emitter::PinName()),
        FK2ParamSpec::In(TEXT("ClipRowName"), FK2Emitter::PinName()),
        FK2ParamSpec::In(TEXT("Duration"),    FK2Emitter::PinFloat()),
    }, kNetMcRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_CloseBarMenus"),  Diag, {}, kNetMcRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("Multicast_ClearSubtitles"), Diag, {}, kNetMcRel).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("InitSession5Systems"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("InitSession6Systems"), Diag).End();

    // Pre-declare functions called across GM TUs so SelfCall resolves exact pins in one pass
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    FK2Builder::BeginFunction(GMBP, TEXT("ResetRunProgressPreserveMeta"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("SnapshotSinglePlayerPreRound"), Diag, { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("SnapshotAllPlayersPreRoundProgress"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("RollbackAllParticipantsToRoundStart"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("PrepareAllDwarfsForNewRound"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("ClearAllDwarfsRoundActiveFlag"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("TrackAllPlayersIntoxication"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("RestorePlayerIntoxAfterPossess"), Diag, { FK2ParamSpec::In(TEXT("InPawn"), FK2Emitter::PinObject(APawn::StaticClass())) }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("SyncAllBridgeSession7HUDStates"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("EndRoundToSideA"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("WakeAllDownedInPlaceAt99"), Diag).End();
    FK2Builder::BeginFunction(GMBP, TEXT("PullCurrentAlcoholFromDRG"), Diag, {
        FK2ParamSpec::In(TEXT("TargetChar"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
        FK2ParamSpec::In(TEXT("AlcoholMax"), FK2Emitter::PinInt()),
        FK2ParamSpec::Out(TEXT("CurrentAlcohol"), FK2Emitter::PinInt()),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("TriggerRunDefeat"), Diag, { FK2ParamSpec::In(TEXT("bUseMedBay"), BoolT) }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("TrySpawnOrQueueCursedSoul"), Diag, { FK2ParamSpec::Out(TEXT("AssignedSpot"), FK2Emitter::PinInt()) }).End();

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    if (!DGRK2::AddNativeSubtitleHelpers(GMBP, PlayerHUDWBP, HUDSubtitlesStub, UISubtitleStub, OutErr)) return false;

    AddGMIntoxAndPassedOutFunctions(GMBP, C, Diag);
    AddGMRoundAndBarFunctions(GMBP, C, Diag);
    AddGMCoreAndEventGraph(GMBP, C, Diag);
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }

    if (!DGRK2::AddGameManagerSoulReplaceHandler(GMBP, C.SoulMgr, OutErr)) return false;
    if (!DGRK2::AddGameManagerSoulInspectGestureHandler(GMBP, C.Seat, OutErr)) return false;
    if (!DGRK2::AddCombatAndEconomyServerHandlers(GMBP, C.Core, C.Seat, C.Bridge, C.Math, C.Counter, OutErr)) return false;
    if (!DGRK2::FinalizeCombatAVOnGameManager(GMBP, LocBP, FemmeBP, BarCounterBP, BeerTapsBP, JukeboxCtrlBP, SeatCtrlBP, ShotGlassBP, BattleCoreBP, BridgeBP, BattleMathBP, OutErr)) return false;
    if (!DGRK2::FinalizeDiegeticSyncOnGM(GMBP, BarCounterBP, SeatCtrlBP, ShotGlassBP, BattleCoreBP, CoinFlipBP, OutErr)) return false;

    if (!DGRBP::CompileAndSaveBlueprint(GMBP, OutErr)) return false;
    if (AActor* CDO = Cast<AActor>(GMBP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    return DGRBP::CompileAndSaveBlueprint(GMBP, OutErr);
}

} // namespace DGRK2
