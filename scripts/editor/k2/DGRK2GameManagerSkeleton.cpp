#include "DGRK2GameManager.h"
#include "DGRK2GameManagerInternal.h"
#include "DGRK2CombatAV.h"
#include "DGRK2ChatCommands.h"
#include "DGRK2DevCheats.h"
#include "DGRK2DiegeticScreens.h"
#include "DGRK2PlayerProgressSSOT.h"
#include "DGRK2SubtitlesAndToast.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRAssetInfra.h"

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

UBlueprint* CreateGameManagerSkeleton(const FGameManagerSkeletonDeps& Deps, FString& OutErr) {
    if (!Deps.BridgeBP || !Deps.FemmeBP || !Deps.BarCounterBP || !Deps.JukeboxCtrlBP ||
        !Deps.BattleMathBP || !Deps.DeckRulesBP || !Deps.DrinkVFXBP || !Deps.CoinFlipBP ||
        !Deps.IntoxBP || !Deps.SoulMgrBP) {
        OutErr = TEXT("Null dependency passed to CreateGameManagerSkeleton");
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* GMBP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_GameManager"), AActor::StaticClass(), Diag);
    if (!GMBP || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create BP_DGR_GameManager");
        return nullptr;
    }

    UClass* BridgeClass  = Deps.BridgeBP->GeneratedClass;
    UClass* FemmeClass   = Deps.FemmeBP->GeneratedClass;
    UClass* CounterClass = Deps.BarCounterBP->GeneratedClass;
    UClass* JukeboxClass = Deps.JukeboxCtrlBP->GeneratedClass;
    UClass* DeckClass    = Deps.DeckRulesBP->GeneratedClass;
    UClass* VFXClass     = Deps.DrinkVFXBP->GeneratedClass;
    UClass* CoinClass    = Deps.CoinFlipBP->GeneratedClass;
    UClass* IntoxClass   = Deps.IntoxBP->GeneratedClass;
    UClass* SoulMgrClass = Deps.SoulMgrBP->GeneratedClass;

    USCS_Node* RootNode = DGRBP::AddSCSComponent(GMBP, USceneComponent::StaticClass(), TEXT("Root"));
    USoundClass* SfxCls = DGRBP::GetOrCreateVanillaSfxSoundClass();
    USoundAttenuation* GenAtten = Cast<USoundAttenuation>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));
    for (const TCHAR* CompName : { TEXT("CombatSfxAudioA"), TEXT("CombatSfxAudioB") }) {
        USCS_Node* N = DGRBP::AddSCSComponent(GMBP, UAudioComponent::StaticClass(), CompName, RootNode);
        if (UAudioComponent* AC = Infra::ConfigureAudio(N, SfxCls, GenAtten, false, false)) {
            AC->VolumeMultiplier = 2.0f;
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

    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FltT    = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType PST     = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType StrIntM = FK2Emitter::PinMap(StrT, IntT);
    const FEdGraphPinType StrBlnM = FK2Emitter::PinMap(StrT, BoolT);
    const FEdGraphPinType StrFltM = FK2Emitter::PinMap(StrT, FltT);

    auto AddVar = [&](const TCHAR* Name, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(GMBP, Name, T, S, Diag);
    };

    AddVar(TEXT("bUseCombatSfxB"),         BoolT, TEXT("false"));
    AddVar(TEXT("bHideLloydVisuals"),      BoolT, TEXT("true"),  true, true);
    AddVar(TEXT("FemmeBillboard"),         FK2Emitter::PinObject(FemmeClass), TEXT(""), true);
    AddVar(TEXT("TipJarUsable"),           FK2Emitter::PinObject(UInstantUsable::StaticClass()));
    AddVar(TEXT("TipReactionCount"),       IntT,  TEXT("0"));
    AddVar(TEXT("LastTipVoiceIdx"),        IntT,  TEXT("-1"));
    AddVar(TEXT("bBarInteractionsBound"),  BoolT, TEXT("false"));
    AddVar(TEXT("BartenderActor"),         FK2Emitter::PinObject(ASpaceRigBar::StaticClass()));
    AddVar(TEXT("LloydHiddenCount"),       IntT,  TEXT("0"));
    AddVar(TEXT("PlayerBridges"),          FK2Emitter::PinMap(PST, FK2Emitter::PinObject(BridgeClass)));
    AddVar(TEXT("PlayerKeysByState"),      FK2Emitter::PinMap(PST, StrT));
    AddVar(TEXT("DisconnectTimestamps"),   StrFltM);
    AddVar(TEXT("BoundControllers"),       FK2Emitter::PinArray(FK2Emitter::PinObject(AFSDPlayerController::StaticClass())));

    AddVar(TEXT("BarCounter"),             FK2Emitter::PinObject(CounterClass), TEXT(""), true);
    AddVar(TEXT("JukeboxController"),      FK2Emitter::PinObject(JukeboxClass), TEXT(""), true);
    AddVar(TEXT("bRoundActive"),           BoolT, TEXT("false"), true);
    AddVar(TEXT("bDevModeEnabled"),        BoolT, TEXT("false"), true);
    AddVar(TEXT("bRunInProgress"),         BoolT, TEXT("false"), true);
    AddVar(TEXT("bInIntermission"),        BoolT, TEXT("false"), true);
    AddVar(TEXT("bHardMode"),              BoolT, TEXT("false"), true);
    AddVar(TEXT("CurrentLevel"),           IntT,  TEXT("1"),     true);
    AddVar(TEXT("CurrentRound"),           IntT,  TEXT("1"),     true);
    AddVar(TEXT("LastWonLevel"),           IntT,  TEXT("1"),     true);
    AddVar(TEXT("StartRequestCount"),      IntT,  TEXT("0"));
    AddVar(TEXT("CashOutRequestCount"),    IntT,  TEXT("0"));

    AddVar(TEXT("DeckAndRules"),           FK2Emitter::PinObject(DeckClass),    TEXT(""), true);
    AddVar(TEXT("DrinkVFXController"),     FK2Emitter::PinObject(VFXClass),     TEXT(""), true);
    AddVar(TEXT("CoinFlipActor"),          FK2Emitter::PinObject(CoinClass),    TEXT(""), true);
    AddVar(TEXT("SoulAndRabbitManager"),   FK2Emitter::PinObject(SoulMgrClass), TEXT(""), true);

    AddVar(TEXT("bInDGRGame"),             BoolT, TEXT("false"), true);
    AddVar(TEXT("DownedInGamePlayers"),    FK2Emitter::PinArray(StrT), TEXT(""), true, true);
    AddVar(TEXT("DownedFallSlotByKey"),    StrIntM);
    AddVar(TEXT("CounterHolderPlayerId"),  StrT,  TEXT(""),      true);
    AddVar(TEXT("CounterHolderFallTime"),  FltT,  TEXT("-1.0"));
    AddVar(TEXT("bWipeCountdownActive"),   BoolT, TEXT("false"), true, true);
    AddVar(TEXT("WipeCountdownRemaining"), FltT,  TEXT("0.0"),   true);
    AddVar(TEXT("WipeCountdownHandle"),    FK2Emitter::PinStruct(TBaseStructure<FTimerHandle>::Get()));
    AddVar(TEXT("PlayerCurrentLPByKey"),   StrIntM);
    AddVar(TEXT("PlayerIronWillBlockedByKey"), StrBlnM);
    AddVar(TEXT("LastDefeatUsedMedBay"),   BoolT, TEXT("false"));
    AddVar(TEXT("DefeatTriggerCount"),     IntT,  TEXT("0"));

    AddVar(TEXT("IdleElapsedSeconds"),     FltT,  TEXT("0.0"));
    AddVar(TEXT("FamSoberAccumulator"),    FltT,  TEXT("0.0"));
    AddVar(TEXT("bFamSoberingActive"),     BoolT, TEXT("false"), true);
    AddVar(TEXT("SavedWonRound"),          IntT,  TEXT("1"));

    AddVar(TEXT("RoundStartCoinsByKey"),     StrIntM);
    AddVar(TEXT("RoundStartLiverXPByKey"),   StrIntM);
    AddVar(TEXT("RoundStartAlcPenaltyByKey"),StrIntM);
    AddVar(TEXT("LastTrackedIntoxPctByKey"), StrIntM);
    AddVar(TEXT("LastTrackedIntoxTimeByKey"),StrFltM);

    AddVar(TEXT("bLustSoulUnlocked"),      BoolT, TEXT("false"), true);
    AddVar(TEXT("bRabbitSpawned"),         BoolT, TEXT("false"), true);
    AddVar(TEXT("LevelWinCount"),          IntT,  TEXT("0"),     true);

    AddVar(TEXT("PlayerLiverXPByKey"),           StrIntM);
    AddVar(TEXT("PlayerLiverLevelByKey"),        StrIntM);
    AddVar(TEXT("PlayerHellCoinsByKey"),         StrIntM);
    AddVar(TEXT("PlayerHasPaidEntryByKey"),      StrBlnM);
    AddVar(TEXT("PlayerAlcoholMaxByKey"),        StrIntM);
    AddVar(TEXT("PlayerRunAlcPenaltyByKey"),     StrIntM);
    AddVar(TEXT("PlayerRoundAlcPenaltyByKey"),   StrIntM);
    AddVar(TEXT("PlayerIcepickCountByKey"),      StrIntM);
    AddVar(TEXT("PlayerParticipatedRoundByKey"), StrBlnM);
    AddVar(TEXT("PlayerParticipatedWonByKey"),   StrBlnM);
    AddVar(TEXT("PlayerActiveSoulsCountByKey"),  StrIntM);
    AddVar(TEXT("PlayerPendingSoulsCountByKey"), StrIntM);
    AddVar(TEXT("PlayerCardRankByKey"),          StrIntM);
    DGRK2::AddSSOTVariables(GMBP);

    AddVar(TEXT("IronWillActivationCount"), IntT, TEXT("0"));
    AddVar(TEXT("SurrenderTriggerCount"),   IntT, TEXT("0"));
    AddVar(TEXT("StopGameTriggerCount"),    IntT, TEXT("0"));
    AddVar(TEXT("ThirdCoolOffVoiceCount"),  IntT, TEXT("0"));

    // Pre-declared CustomEvents for PassedOut & BattleCore
    FK2Builder::BeginCustomEvent(GMBP, TEXT("EnforcePassedOutReviveBlock"), Diag, { FK2ParamSpec::In(TEXT("TargetChar"), CharT) }).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleDGRTeamPassedOut"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("TickWipeCountdown"), Diag).End();
    FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleBattleRoundEnded"), Diag, {
        FK2ParamSpec::In(TEXT("Outcome"), IntT), FK2ParamSpec::In(TEXT("WonLevel"), IntT),
    }).End();
    FK2Builder::BeginFunction(GMBP, TEXT("HasOtherStandingParticipant"), Diag, {
        FK2ParamSpec::In(TEXT("ExcludePlayerKey"), StrT),
        FK2ParamSpec::Out(TEXT("bHasOtherStanding"), BoolT),
    }, nullptr, NAME_None, FUNC_BlueprintPure).End();
    FK2Builder::BeginFunction(GMBP, TEXT("ApplyHeavyIntoxCardToOtherParticipants"), Diag, {
        FK2ParamSpec::In(TEXT("ExcludePlayerKey"), StrT),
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
        F.Set(TEXT("AppliedTargetPct"), -1);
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
                F.Set(TEXT("PlayerKey"), K2Ops::SelectString(F, Has, FoundVal, F.Str(TEXT(""))));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("NotifyCounterAction"), Diag);
        F.Set(TEXT("IdleElapsedSeconds"),  0.0f);
        F.Set(TEXT("FamSoberAccumulator"), 0.0f);
        F.Set(TEXT("bFamSoberingActive"),  false);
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
            GMBP, Deps.BattleMathBP->GeneratedClass, DeckClass, BridgeClass, SoulMgrClass, OutErr)) {
        return nullptr;
    }
    if (!FK2Emitter::CompileBlueprint(GMBP, Diag) || !FK2Emitter::SaveBlueprint(GMBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return GMBP;
}

bool FinalizeGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr) {
    if (!Ctx.GMBP || !Ctx.BridgeBP || !Ctx.FemmeBP || !Ctx.BarCounterBP || !Ctx.BeerTapsBP ||
        !Ctx.JukeboxCtrlBP || !Ctx.SeatCtrlBP || !Ctx.ShotGlassBP || !Ctx.BattleMathBP ||
        !Ctx.DeckRulesBP || !Ctx.DrinkVFXBP || !Ctx.CoinFlipBP || !Ctx.BattleCoreBP ||
        !Ctx.IntoxBP || !Ctx.PassedOutBP || !Ctx.LocBP || !Ctx.SoulMgrBP ||
        !Ctx.PlayerHUDWBP || !Ctx.HUDSubtitlesStub || !Ctx.UISubtitleStub) {
        OutErr = TEXT("Null Blueprint passed to FinalizeGameManager");
        return false;
    }

    UBlueprint* GMBP = Ctx.GMBP;
    FGMClasses C;
    C.Bridge    = Ctx.BridgeBP->GeneratedClass;
    C.Femme     = Ctx.FemmeBP->GeneratedClass;
    C.Counter   = Ctx.BarCounterBP->GeneratedClass;
    C.Jukebox   = Ctx.JukeboxCtrlBP->GeneratedClass;
    C.Seat      = Ctx.SeatCtrlBP->GeneratedClass;
    C.Math      = Ctx.BattleMathBP->GeneratedClass;
    C.Deck      = Ctx.DeckRulesBP->GeneratedClass;
    C.VFX       = Ctx.DrinkVFXBP->GeneratedClass;
    C.Coin      = Ctx.CoinFlipBP->GeneratedClass;
    C.Core      = Ctx.BattleCoreBP->GeneratedClass;
    C.Intox     = Ctx.IntoxBP->GeneratedClass;
    C.PassedOut = Ctx.PassedOutBP->GeneratedClass;
    C.Loc       = Ctx.LocBP->GeneratedClass;
    C.SoulMgr   = Ctx.SoulMgrBP->GeneratedClass;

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
    FK2Builder::BeginCustomEvent(GMBP, TEXT("PlayPostDefeatReturnSpeech"), Diag).End();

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
    FK2Builder::BeginFunction(GMBP, TEXT("BindChatCommandsOnServer"), Diag).End();

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);

    if (!DGRK2::AddNativeSubtitleHelpers(GMBP, Ctx.PlayerHUDWBP, Ctx.HUDSubtitlesStub, Ctx.UISubtitleStub, OutErr)) return false;

    AddGMIntoxAndPassedOutFunctions(GMBP, C, Diag);
    AddGMRoundAndBarFunctions(GMBP, C, Diag);
    AddGMCoreAndEventGraph(GMBP, C, Diag);
    DGRK2::AddDevCheatServerHandlersOnGM(GMBP, C.Core, C.Seat, C.Bridge, Diag);
    DGRK2::AddChatCommandsOnGM(GMBP, C.Core, C.Seat, C.Bridge, C.SoulMgr, Diag);
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }

    if (!DGRK2::AddCombatAndEconomyServerHandlers(GMBP, C.Core, C.Seat, C.Bridge, C.Math, C.Counter, OutErr)) return false;
    if (!DGRK2::FinalizeCombatAVOnGameManager(Ctx, OutErr)) return false;
    if (!DGRK2::FinalizeDiegeticSyncOnGM(GMBP, Ctx.BarCounterBP, Ctx.SeatCtrlBP, Ctx.ShotGlassBP, Ctx.BattleCoreBP, Ctx.CoinFlipBP, OutErr)) return false;

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    return Infra::CompileAndFinalizeActor(GMBP, Diag, OutErr, Opts);
}

} // namespace DGRK2
