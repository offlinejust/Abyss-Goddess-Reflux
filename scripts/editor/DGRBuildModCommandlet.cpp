#include "DGRBuildModCommandlet.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRVanillaStubs.h"

#include "DGRK2BarCounter.h"
#include "DGRK2BarExtensions.h"
#include "DGRK2BarMenuPanel.h"
#include "DGRK2BattleCore.h"
#include "DGRK2BattleMath.h"
#include "DGRK2DeckAndRules.h"
#include "DGRK2DiegeticScreens.h"
#include "DGRK2EscapeStatsHUD.h"
#include "DGRK2FemmeBillboard.h"
#include "DGRK2GameManager.h"
#include "DGRK2Intoxication.h"
#include "DGRK2Jukebox.h"
#include "DGRK2Localization.h"
#include "DGRK2PassedOut.h"
#include "DGRK2PlayerBridge.h"
#include "DGRK2PlayerHUD.h"
#include "DGRK2SeatAndHands.h"
#include "DGRK2SoulActors.h"
#include "DGRK2SoulCatalog.h"
#include "DGRK2SoulManager.h"
#include "DGRK2SoulReplaceHUD.h"
#include "DGRK2SubtitlesAndToast.h"
#include "DGRK2VFXAndCoin.h"

#include "AssetRegistryModule.h"
#include "FindInBlueprintManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRBuildMod, Log, All);

namespace {

struct FModBuildContext {
    // Vanilla editor stubs (never packaged into .pak)
    UBlueprint* DrinksBoxStub = nullptr;
    UBlueprint* BartenderStub = nullptr;
    UWidgetBlueprint* BarOrderMenuPreviewStub = nullptr;
    UWidgetBlueprint* BarOrderMenuStub = nullptr;
    UWidgetBlueprint* TopBarResourcesStub = nullptr;
    UBlueprint* JukeboxStub = nullptr;
    UBlueprint* PCStubBP = nullptr;
    UWidgetBlueprint* UISubtitleStub = nullptr;
    UWidgetBlueprint* HUDSubtitlesStub = nullptr;
    UWidgetBlueprint* HUDSpaceRigStub = nullptr;

    // Mod assets
    UBlueprint* SaveBP = nullptr;
    UBlueprint* FemmeBP = nullptr;
    UBlueprint* BeerTapsBP = nullptr;
    UBlueprint* JukeboxCtrlBP = nullptr;
    UBlueprint* LocBP = nullptr;
    UBlueprint* SoulCatalogBP = nullptr;
    UBlueprint* ShotGlassBP = nullptr;
    UBlueprint* BattleMathBP = nullptr;
    UBlueprint* SoulActorBP = nullptr;
    UBlueprint* RabbitActorBP = nullptr;
    UWidgetBlueprint* SoulReplaceWBP = nullptr;
    UWidgetBlueprint* EscapeStatsWBP = nullptr;
    UWidgetBlueprint* LevelUpToastWBP = nullptr;
    UWidgetBlueprint* ScreenLeftWBP = nullptr;
    UWidgetBlueprint* ScreenRightWBP = nullptr;
    UWidgetBlueprint* GlassBadgeWBP = nullptr;
    UBlueprint* BarCounterBP = nullptr;
    UBlueprint* DeckRulesBP = nullptr;
    UBlueprint* DrinkVFXBP = nullptr;
    UBlueprint* CoinBP = nullptr;
    UBlueprint* IntoxBP = nullptr;
    UBlueprint* SoulMgrBP = nullptr;
    UBlueprint* BridgeBP = nullptr;
    UWidgetBlueprint* BarMenuWBP = nullptr;
    UWidgetBlueprint* DrinkCardInfoWBP = nullptr;
    UWidgetBlueprint* TopBarHellCoinsWBP = nullptr;
    UWidgetBlueprint* InfoDrawerWBP = nullptr;
    UWidgetBlueprint* IronWillWBP = nullptr;
    UWidgetBlueprint* SurrenderWBP = nullptr;
    UWidgetBlueprint* PlayerHUDWBP = nullptr;
    UBlueprint* GameManagerBP = nullptr;
    UBlueprint* PassedOutBP = nullptr;
    UBlueprint* SeatCtrlBP = nullptr;
    UBlueprint* BattleCoreBP = nullptr;
};

UBlueprint* BuildClientIdSave(FString& OutErr) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_ClientIdSave"), USaveGame::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    FK2Emitter::AddVariable(BP, TEXT("ClientGuid"), FK2Emitter::PinString(), {}, Diag);
    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

UBlueprint* BuildInitSpacerig(UBlueprint* GameManagerBP, FString& OutErr) {
    if (!GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("BuildInitSpacerig: null GameManagerBP");
        return nullptr;
    }
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod"), TEXT("InitSpacerig"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    UClass* GMClass = GameManagerBP->GeneratedClass;

    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val HasAuth = Ev.Call(AActor::StaticClass(), TEXT("HasAuthority"));
        Ev.IfElse(HasAuth, [&] {
            FK2Val ExistingGM = DGRK2::K2Ops::GetActorOfClass(Ev, GMClass);
            Ev.IfElse(ExistingGM.IsValidObj(), [&] {
                Ev.Print(Ev.Str(TEXT("[DGR_MOD] InitSpacerig Authority skipped duplicate BP_DGR_GameManager")), false);
            }, [&] {
                // Spawn directly at Abyss Bar counter so 3D combat SFX are centered on the game.
                FK2Val SpawnTr = DGRK2::K2Ops::MakeTransform(Ev, FVector(2312.6f, -565.0f, -530.0f));
                Ev.SpawnActor(GMClass, SpawnTr);
                Ev.Print(Ev.Str(TEXT("[DGR_MOD] InitSpacerig Authority spawned BP_DGR_GameManager")), false);
            });
        }, [&] {
            Ev.Print(Ev.Str(TEXT("[DGR_MOD] InitSpacerig Remote client active")), false);
        });
        Ev.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

void AuditSfxSoundClasses() {
    USoundClass* SfxCls = DGRBP::GetOrCreateVanillaSfxSoundClass();
    if (!SfxCls) return;
    FAssetRegistryModule& ARM = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
    TArray<FAssetData> SeAssets;
    ARM.Get().GetAssetsByPath(FName(TEXT("/Game/DGR_Mod/Audio/SE")), SeAssets, true);
    int32 UpdatedSeCount = 0;
    for (const FAssetData& AD : SeAssets) {
        if (USoundWave* SW = Cast<USoundWave>(AD.GetAsset())) {
            if (SW->SoundClassObject != SfxCls) {
                SW->SoundClassObject = SfxCls;
                UPackage* Pkg = SW->GetOutermost();
                Pkg->MarkPackageDirty();
                const FString File = FPackageName::LongPackageNameToFilename(
                    Pkg->GetName(), FPackageName::GetAssetPackageExtension());
                UPackage::SavePackage(Pkg, SW, RF_Public | RF_Standalone, *File, GError, nullptr, false, true, SAVE_NoError);
                ++UpdatedSeCount;
            }
        }
    }
    UE_LOG(LogDGRBuildMod, Display, TEXT("SE SoundClassObject=SFX audit: checked=%d updated=%d"), SeAssets.Num(), UpdatedSeCount);
}

bool FailStep(const TCHAR* StepName, const FString& Err) {
    UE_LOG(LogDGRBuildMod, Error, TEXT("%s failed: %s"), StepName, *Err);
    return false;
}

} // namespace

UDGRBuildModCommandlet::UDGRBuildModCommandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRBuildModCommandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();
    UE_LOG(LogDGRBuildMod, Display, TEXT("=== DGRBuildModCommandlet START (Unified Single-Pass Builder) ==="));
    FString Err;
    FModBuildContext Ctx;

    auto AssignOrFail = [&](auto& Slot, auto* Built, const TCHAR* StepName) -> bool {
        Slot = Built;
        return Slot != nullptr ? true : FailStep(StepName, Err);
    };

    // 1. Ensure vanilla Blueprint/DataAsset stubs exist in editor (NEVER packaged into .pak)
    if (!AssignOrFail(Ctx.DrinksBoxStub,           DGRStubs::GetOrCreateDrinksBoxStub(Err), TEXT("GetOrCreateDrinksBoxStub"))) return 1;
    if (!AssignOrFail(Ctx.BartenderStub,           DGRStubs::GetOrCreateBartenderStub(Err), TEXT("GetOrCreateBartenderStub"))) return 1;
    if (!AssignOrFail(Ctx.BarOrderMenuPreviewStub, DGRStubs::GetOrCreateBarOrderMenuPreviewStub(Err), TEXT("GetOrCreateBarOrderMenuPreviewStub"))) return 1;
    if (!AssignOrFail(Ctx.BarOrderMenuStub,        DGRStubs::GetOrCreateBarOrderMenuStub(Ctx.BarOrderMenuPreviewStub, Err), TEXT("GetOrCreateBarOrderMenuStub"))) return 1;
    if (!AssignOrFail(Ctx.TopBarResourcesStub,     DGRStubs::GetOrCreateTopBarResourcesStub(Err), TEXT("GetOrCreateTopBarResourcesStub"))) return 1;
    if (!AssignOrFail(Ctx.JukeboxStub,             DGRStubs::GetOrCreateJukeboxStub(Err), TEXT("GetOrCreateJukeboxStub"))) return 1;
    if (!AssignOrFail(Ctx.PCStubBP,         DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(Err), TEXT("GetOrCreatePlayerControllerSpaceRigStub"))) return 1;
    if (!AssignOrFail(Ctx.UISubtitleStub,   DGRStubs::GetOrCreateUISubtitleStub(Err), TEXT("GetOrCreateUISubtitleStub"))) return 1;
    if (!AssignOrFail(Ctx.HUDSubtitlesStub, DGRStubs::GetOrCreateHUDSubtitlesStub(Ctx.UISubtitleStub, Err), TEXT("GetOrCreateHUDSubtitlesStub"))) return 1;
    if (!AssignOrFail(Ctx.HUDSpaceRigStub,  DGRStubs::GetOrCreateHUDSpaceRigStub(Err), TEXT("GetOrCreateHUDSpaceRigStub"))) return 1;

    AuditSfxSoundClasses();

    // 2. Build leaf Blueprints (zero circular dependencies)
    if (!AssignOrFail(Ctx.SaveBP,          BuildClientIdSave(Err), TEXT("BuildClientIdSave"))) return 1;
    if (!AssignOrFail(Ctx.FemmeBP,         DGRK2::BuildFemmeBillboard(Err), TEXT("BuildFemmeBillboard"))) return 1;
    if (!AssignOrFail(Ctx.BeerTapsBP,      DGRK2::BuildBeerTaps(Ctx.DrinksBoxStub, Err), TEXT("BuildBeerTaps"))) return 1;
    if (!AssignOrFail(Ctx.JukeboxCtrlBP,   DGRK2::BuildJukeboxController(Ctx.JukeboxStub, Err), TEXT("BuildJukeboxController"))) return 1;
    if (!AssignOrFail(Ctx.LocBP,           DGRK2::BuildLocalizationLibrary(Err), TEXT("BuildLocalizationLibrary"))) return 1;
    if (!AssignOrFail(Ctx.SoulCatalogBP,   DGRK2::BuildSoulCatalogLibrary(Ctx.LocBP, Err), TEXT("BuildSoulCatalogLibrary"))) return 1;
    if (!AssignOrFail(Ctx.ShotGlassBP,     DGRK2::BuildShotGlassItemBlueprint(Ctx.LocBP, Err), TEXT("BuildShotGlassItemBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.BattleMathBP,    DGRK2::BuildBattleMathLibrary(Err), TEXT("BuildBattleMathLibrary"))) return 1;
    if (!AssignOrFail(Ctx.SoulActorBP,     DGRK2::BuildSoulActorBlueprint(Ctx.SoulCatalogBP, Ctx.BattleMathBP, Err), TEXT("BuildSoulActorBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.RabbitActorBP,   DGRK2::BuildRabbitActorBlueprint(Ctx.SoulCatalogBP, Err), TEXT("BuildRabbitActorBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.SoulReplaceWBP,  DGRK2::BuildSoulReplaceHUDSkeleton(Ctx.SoulCatalogBP, Ctx.BattleMathBP, Err), TEXT("BuildSoulReplaceHUDSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.EscapeStatsWBP,  DGRK2::BuildEscapeStatsPanel(Ctx.BattleMathBP, Ctx.SoulCatalogBP, Ctx.LocBP, Err), TEXT("BuildEscapeStatsPanel"))) return 1;
    if (!AssignOrFail(Ctx.LevelUpToastWBP,    DGRK2::BuildLevelUpToastWidget(Ctx.LocBP, Err), TEXT("BuildLevelUpToastWidget"))) return 1;
    if (!AssignOrFail(Ctx.DrinkCardInfoWBP,   DGRK2::BuildDrinkCardInfoWidget(Ctx.LocBP, Err), TEXT("BuildDrinkCardInfoWidget"))) return 1;
    if (!AssignOrFail(Ctx.TopBarHellCoinsWBP, DGRK2::BuildTopBarHellCoinsWidget(Ctx.LocBP, Err), TEXT("BuildTopBarHellCoinsWidget"))) return 1;
    if (!AssignOrFail(Ctx.ScreenLeftWBP,      DGRK2::BuildScreenLeftWidget(Ctx.LocBP, Err), TEXT("BuildScreenLeftWidget"))) return 1;
    if (!AssignOrFail(Ctx.ScreenRightWBP,  DGRK2::BuildScreenRightWidget(Ctx.LocBP, Err), TEXT("BuildScreenRightWidget"))) return 1;
    if (!AssignOrFail(Ctx.GlassBadgeWBP,   DGRK2::BuildGlassBadgeWidget(Ctx.LocBP, Err), TEXT("BuildGlassBadgeWidget"))) return 1;
    if (!AssignOrFail(Ctx.BarCounterBP,    DGRK2::BuildBarCounter(Ctx.BeerTapsBP, Ctx.DrinksBoxStub, Ctx.BartenderStub, Ctx.ScreenLeftWBP, Ctx.ScreenRightWBP, Ctx.GlassBadgeWBP, Ctx.LocBP, Err), TEXT("BuildBarCounter"))) return 1;
    if (!AssignOrFail(Ctx.DeckRulesBP,     DGRK2::BuildDeckAndRulesBlueprint(Ctx.BattleMathBP, Err), TEXT("BuildDeckAndRulesBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.DrinkVFXBP,      DGRK2::BuildDrinkVFXControllerBlueprint(Ctx.PCStubBP, Err), TEXT("BuildDrinkVFXControllerBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.CoinBP,          DGRK2::BuildCoinFlipActorBlueprint(Err), TEXT("BuildCoinFlipActorBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.IntoxBP,         DGRK2::BuildIntoxicationComponentBlueprint(Err), TEXT("BuildIntoxicationComponentBlueprint"))) return 1;

    // 3. Create skeletons for cyclic Blueprints (SoulMgr before PlayerBridge to prevent stale recompile)
    if (!AssignOrFail(Ctx.SoulMgrBP,     DGRK2::CreateSoulAndRabbitManagerSkeleton(Err), TEXT("CreateSoulAndRabbitManagerSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.BridgeBP,      DGRK2::CreatePlayerBridgeSkeleton(Err), TEXT("CreatePlayerBridgeSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.InfoDrawerWBP, DGRK2::BuildInfoDrawerWidget(Ctx.LocBP, Ctx.BridgeBP, Err), TEXT("BuildInfoDrawerWidget"))) return 1;
    if (!AssignOrFail(Ctx.BarMenuWBP,    DGRK2::BuildBarMenuPanelSkeleton(Ctx.LocBP, Ctx.BattleMathBP, Err), TEXT("BuildBarMenuPanelSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.IronWillWBP,   DGRK2::BuildIronWillHUDSkeleton(Err), TEXT("BuildIronWillHUDSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.SurrenderWBP,  DGRK2::BuildSurrenderHUDSkeleton(Err), TEXT("BuildSurrenderHUDSkeleton"))) return 1;
    if (!AssignOrFail(Ctx.PlayerHUDWBP,  DGRK2::BuildPlayerHUDSkeleton(Ctx.HUDSubtitlesStub, Ctx.UISubtitleStub, Err), TEXT("BuildPlayerHUDSkeleton"))) return 1;
    DGRK2::FGameManagerSkeletonDeps GMDeps;
    GMDeps.BridgeBP      = Ctx.BridgeBP;
    GMDeps.FemmeBP       = Ctx.FemmeBP;
    GMDeps.BarCounterBP  = Ctx.BarCounterBP;
    GMDeps.JukeboxCtrlBP = Ctx.JukeboxCtrlBP;
    GMDeps.BattleMathBP  = Ctx.BattleMathBP;
    GMDeps.DeckRulesBP   = Ctx.DeckRulesBP;
    GMDeps.DrinkVFXBP    = Ctx.DrinkVFXBP;
    GMDeps.CoinFlipBP    = Ctx.CoinBP;
    GMDeps.IntoxBP       = Ctx.IntoxBP;
    GMDeps.SoulMgrBP     = Ctx.SoulMgrBP;
    if (!AssignOrFail(Ctx.GameManagerBP, DGRK2::CreateGameManagerSkeleton(GMDeps, Err),
            TEXT("CreateGameManagerSkeleton"))) return 1;

    // 4. Build single-pass Blueprints referencing GameManager callbacks
    if (!AssignOrFail(Ctx.PassedOutBP,  DGRK2::BuildPassedOutBlueprint(Ctx.GameManagerBP, Err), TEXT("BuildPassedOutBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.SeatCtrlBP,   DGRK2::BuildSeatControllerBlueprint(Ctx.ShotGlassBP, Ctx.IntoxBP, Ctx.GameManagerBP, Err), TEXT("BuildSeatControllerBlueprint"))) return 1;
    if (!AssignOrFail(Ctx.BattleCoreBP, DGRK2::BuildBattleCoreBlueprint(Ctx.BattleMathBP, Ctx.DeckRulesBP, Ctx.DrinkVFXBP, Ctx.CoinBP, Ctx.GameManagerBP, Err), TEXT("BuildBattleCoreBlueprint"))) return 1;

    // 5. Finalize GameManager, PlayerBridge, HUD widgets, SoulManager, and InitSpacerig
    DGRK2::FGameManagerBuildContext GMCtx;
    GMCtx.GMBP             = Ctx.GameManagerBP;
    GMCtx.BridgeBP         = Ctx.BridgeBP;
    GMCtx.FemmeBP          = Ctx.FemmeBP;
    GMCtx.BarCounterBP     = Ctx.BarCounterBP;
    GMCtx.BeerTapsBP       = Ctx.BeerTapsBP;
    GMCtx.JukeboxCtrlBP    = Ctx.JukeboxCtrlBP;
    GMCtx.SeatCtrlBP       = Ctx.SeatCtrlBP;
    GMCtx.ShotGlassBP      = Ctx.ShotGlassBP;
    GMCtx.BattleMathBP     = Ctx.BattleMathBP;
    GMCtx.DeckRulesBP      = Ctx.DeckRulesBP;
    GMCtx.DrinkVFXBP       = Ctx.DrinkVFXBP;
    GMCtx.CoinFlipBP       = Ctx.CoinBP;
    GMCtx.BattleCoreBP     = Ctx.BattleCoreBP;
    GMCtx.IntoxBP          = Ctx.IntoxBP;
    GMCtx.PassedOutBP      = Ctx.PassedOutBP;
    GMCtx.LocBP            = Ctx.LocBP;
    GMCtx.SoulMgrBP        = Ctx.SoulMgrBP;
    GMCtx.PlayerHUDWBP     = Ctx.PlayerHUDWBP;
    GMCtx.HUDSubtitlesStub = Ctx.HUDSubtitlesStub;
    GMCtx.UISubtitleStub   = Ctx.UISubtitleStub;
    if (!DGRK2::FinalizeGameManager(GMCtx, Err)) {
        return FailStep(TEXT("FinalizeGameManager"), Err), 1;
    }
    DGRK2::FPlayerBridgeBuildContext BrCtx;
    BrCtx.BridgeBP         = Ctx.BridgeBP;
    BrCtx.GMBP             = Ctx.GameManagerBP;
    BrCtx.SaveBP           = Ctx.SaveBP;
    BrCtx.BarMenuPanelWBP  = Ctx.BarMenuWBP;
    BrCtx.IronWillHUD      = Ctx.IronWillWBP;
    BrCtx.SurrenderHUD     = Ctx.SurrenderWBP;
    BrCtx.PlayerHUDWBP     = Ctx.PlayerHUDWBP;
    BrCtx.LevelUpToastWBP  = Ctx.LevelUpToastWBP;
    BrCtx.SoulReplaceWBP   = Ctx.SoulReplaceWBP;
    BrCtx.EscapeStatsWBP   = Ctx.EscapeStatsWBP;
    BrCtx.SoulCatalogBP           = Ctx.SoulCatalogBP;
    BrCtx.BarOrderMenuStub        = Ctx.BarOrderMenuStub;
    BrCtx.BarOrderMenuPreviewStub = Ctx.BarOrderMenuPreviewStub;
    BrCtx.TopBarResourcesStub     = Ctx.TopBarResourcesStub;
    BrCtx.HUDSpaceRigStub         = Ctx.HUDSpaceRigStub;
    BrCtx.DrinkCardInfoWBP        = Ctx.DrinkCardInfoWBP;
    BrCtx.TopBarHellCoinsWBP      = Ctx.TopBarHellCoinsWBP;
    BrCtx.InfoDrawerWBP           = Ctx.InfoDrawerWBP;
    if (!DGRK2::FinalizePlayerBridge(BrCtx, Err)) {
        return FailStep(TEXT("FinalizePlayerBridge"), Err), 1;
    }
    if (!DGRK2::FinalizePlayerHUD(Ctx.PlayerHUDWBP, Ctx.BridgeBP, Ctx.GameManagerBP, Ctx.BattleCoreBP, Ctx.CoinBP, Ctx.BarCounterBP, Ctx.ShotGlassBP, Ctx.LocBP, Ctx.HUDSubtitlesStub, Ctx.UISubtitleStub, Err)) {
        return FailStep(TEXT("FinalizePlayerHUD"), Err), 1;
    }
    if (!DGRK2::FinalizeBarMenuPanel(Ctx.BarMenuWBP, Ctx.BridgeBP, Ctx.LocBP, Err)) return FailStep(TEXT("FinalizeBarMenuPanel"), Err), 1;
    if (!DGRK2::FinalizeIronWillHUD(Ctx.IronWillWBP, Ctx.BridgeBP, Err)) return FailStep(TEXT("FinalizeIronWillHUD"), Err), 1;
    if (!DGRK2::FinalizeSurrenderHUD(Ctx.SurrenderWBP, Ctx.BridgeBP, Ctx.LocBP, Err)) return FailStep(TEXT("FinalizeSurrenderHUD"), Err), 1;
    if (!DGRK2::FinalizeSoulReplaceHUD(Ctx.SoulReplaceWBP, Ctx.BridgeBP, Err)) return FailStep(TEXT("FinalizeSoulReplaceHUD"), Err), 1;
    if (!DGRK2::FinalizeSoulAndRabbitManager(
            Ctx.SoulMgrBP, Ctx.GameManagerBP, Ctx.DeckRulesBP, Ctx.BattleCoreBP, Ctx.BridgeBP,
            Ctx.SoulCatalogBP, Ctx.BattleMathBP, Ctx.SoulActorBP, Ctx.RabbitActorBP, Ctx.IntoxBP, Err)) {
        return FailStep(TEXT("FinalizeSoulAndRabbitManager"), Err), 1;
    }

    if (!BuildInitSpacerig(Ctx.GameManagerBP, Err)) return FailStep(TEXT("BuildInitSpacerig"), Err), 1;

    UE_LOG(LogDGRBuildMod, Display, TEXT("=== DGRBuildModCommandlet SUCCEEDED (all Blueprints compiled cleanly) ==="));
    return 0;
}
