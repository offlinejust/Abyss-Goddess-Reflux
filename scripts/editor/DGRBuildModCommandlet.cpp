#include "DGRBuildModCommandlet.h"

#include "DGRBlueprintBuilder.h"
#include "DGRK2BarCounter.h"
#include "DGRK2BarMenuPanel.h"
#include "DGRK2BattleCore.h"
#include "DGRK2BattleMath.h"
#include "DGRK2DeckAndRules.h"
#include "DGRK2DiegeticScreens.h"
#include "DGRK2FemmeBillboard.h"
#include "DGRK2GameManager.h"
#include "DGRK2Intoxication.h"
#include "DGRK2Jukebox.h"
#include "DGRK2Localization.h"
#include "DGRK2PassedOut.h"
#include "DGRK2PlayerBridge.h"
#include "DGRK2PlayerHUD.h"
#include "DGRK2SeatAndHands.h"
#include "DGRK2SubtitlesAndToast.h"
#include "DGRK2VFXAndCoin.h"
#include "DGRK2SoulActors.h"
#include "DGRK2SoulCatalog.h"
#include "DGRK2SoulManager.h"
#include "DGRK2SoulReplaceHUD.h"
#include "DGRK2EscapeStatsHUD.h"
#include "DGRBuildSession5Stubs.h"
#include "DGRBuildSession7Stubs.h"

#include "AssetRegistryModule.h"
#include "FindInBlueprintManager.h"
#include "GameFramework/SaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRBuildMod, Log, All);

namespace {

UBlueprint* BuildClientIdSave(FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_ClientIdSave"), USaveGame::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_ClientIdSave");
        return nullptr;
    }
    DGRBP::AddVariable(BP, TEXT("ClientGuid"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

UBlueprint* BuildInitSpacerig(UBlueprint* GameManagerBP, FString& OutErr) {
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod"), TEXT("InitSpacerig"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create InitSpacerig");
        return nullptr;
    }
    UClass* GMClass = GameManagerBP->GeneratedClass;
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);

    UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 220, 140);
    UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 420, 0);
    DGRBP::Exec(BeginPlay, BrAuth);
    DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

    UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 660, -80);
    GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
    DGRBP::Exec(BrAuth, GetGM, UEdGraphSchema_K2::PN_Then);
    UK2Node_CallFunction* ValGM = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 920, -80);
    DGRBP::Connect(GetGM->GetReturnValuePin(), ValGM->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrExist = DGRBP::AddBranch(EG, 1120, -160);
    DGRBP::Exec(GetGM, BrExist);
    DGRBP::Connect(ValGM->GetReturnValuePin(), BrExist->GetConditionPin());

    // Spawn BP_DGR_GameManager directly at the Abyss Bar counter so 3D combat/trick SFX (CombatSfxAudioA/B) are centered on the game!
    UK2Node_SpawnActorFromClass* SpawnGM = DGRBP::AddSpawnActor(
        EG, GMClass, 1420, -80, FVector(2312.6f, -565.0f, -530.0f), FRotator::ZeroRotator);
    DGRBP::Exec(BrExist, SpawnGM, UEdGraphSchema_K2::PN_Else);

    UK2Node_CallFunction* PrintAuth = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] InitSpacerig Authority spawned BP_DGR_GameManager"), 1760, -80, false);
    DGRBP::Exec(SpawnGM, PrintAuth);

    UK2Node_CallFunction* PrintDup = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] InitSpacerig Authority skipped duplicate BP_DGR_GameManager"), 1420, -260, false);
    DGRBP::Exec(BrExist, PrintDup, UEdGraphSchema_K2::PN_Then);

    UK2Node_CallFunction* PrintRem = DGRBP::AddPrint(
        EG, TEXT("[DGR_MOD] InitSpacerig Remote client active"), 660, 140, false);
    DGRBP::Exec(BrAuth, PrintRem, UEdGraphSchema_K2::PN_Else);

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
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

    // 1. Ensure vanilla Blueprint/DataAsset stubs exist in editor (NEVER packaged into .pak)
    UBlueprint* DrinksBoxStub = DGRStubs::GetOrCreateDrinksBoxStub(Err);
    if (!DrinksBoxStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateDrinksBoxStub failed: %s"), *Err); return 1; }
    UBlueprint* BartenderStub = DGRStubs::GetOrCreateBartenderStub(Err);
    if (!BartenderStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateBartenderStub failed: %s"), *Err); return 1; }
    UBlueprint* BarOrderMenuStub = DGRStubs::GetOrCreateBarOrderMenuStub(Err);
    if (!BarOrderMenuStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateBarOrderMenuStub failed: %s"), *Err); return 1; }
    UBlueprint* JukeboxStub = DGRStubs::GetOrCreateJukeboxStub(Err);
    if (!JukeboxStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateJukeboxStub failed: %s"), *Err); return 1; }
    UBlueprint* PCStubBP = DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(Err);
    if (!PCStubBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreatePlayerControllerSpaceRigStub failed: %s"), *Err); return 1; }
    UWidgetBlueprint* UISubtitleStub = DGRStubs::GetOrCreateUISubtitleStub(Err);
    if (!UISubtitleStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateUISubtitleStub failed: %s"), *Err); return 1; }
    UWidgetBlueprint* HUDSubtitlesStub = DGRStubs::GetOrCreateHUDSubtitlesStub(UISubtitleStub, Err);
    if (!HUDSubtitlesStub) { UE_LOG(LogDGRBuildMod, Error, TEXT("GetOrCreateHUDSubtitlesStub failed: %s"), *Err); return 1; }

    // Ensure all DGR SE SoundWaves carry vanilla SFX SoundClassObject so DRG's SFX volume slider regulates every 2D/3D SE
    if (USoundClass* SfxCls = DGRBP::GetOrCreateVanillaSfxSoundClass()) {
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

    // 2. Build leaf Blueprints (zero circular dependencies)
    UBlueprint* SaveBP = BuildClientIdSave(Err);
    if (!SaveBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildClientIdSave failed: %s"), *Err); return 1; }

    UBlueprint* FemmeBP = DGRK2::BuildFemmeBillboard(Err);
    if (!FemmeBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildFemmeBillboard failed: %s"), *Err); return 1; }

    UWidgetBlueprint* SubtitlesWBP = DGRK2::BuildSubtitlesOverlay(Err);
    if (!SubtitlesWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSubtitlesOverlay failed: %s"), *Err); return 1; }

    UBlueprint* BeerTapsBP = DGRK2::BuildBeerTaps(DrinksBoxStub, Err);
    if (!BeerTapsBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildBeerTaps failed: %s"), *Err); return 1; }

    UBlueprint* JukeboxCtrlBP = DGRK2::BuildJukeboxController(JukeboxStub, Err);
    if (!JukeboxCtrlBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildJukeboxController failed: %s"), *Err); return 1; }

    UBlueprint* LocBP = DGRK2::BuildLocalizationLibrary(Err);
    if (!LocBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildLocalizationLibrary failed: %s"), *Err); return 1; }

    UBlueprint* SoulCatalogBP = DGRK2::BuildSoulCatalogLibrary(LocBP, Err);
    if (!SoulCatalogBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSoulCatalogLibrary failed: %s"), *Err); return 1; }

    UBlueprint* ShotGlassBP = DGRK2::BuildShotGlassItemBlueprint(LocBP, Err);
    if (!ShotGlassBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildShotGlassItemBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* BattleMathBP = DGRK2::BuildBattleMathLibrary(Err);
    if (!BattleMathBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildBattleMathLibrary failed: %s"), *Err); return 1; }

    UBlueprint* SoulActorBP = DGRK2::BuildSoulActorBlueprint(SoulCatalogBP, BattleMathBP, Err);
    if (!SoulActorBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSoulActorBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* RabbitActorBP = DGRK2::BuildRabbitActorBlueprint(SoulCatalogBP, Err);
    if (!RabbitActorBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildRabbitActorBlueprint failed: %s"), *Err); return 1; }

    UWidgetBlueprint* SoulReplaceWBP = DGRK2::BuildSoulReplaceHUDSkeleton(SoulCatalogBP, BattleMathBP, Err);
    if (!SoulReplaceWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSoulReplaceHUDSkeleton failed: %s"), *Err); return 1; }

    UWidgetBlueprint* EscapeStatsWBP = DGRK2::BuildEscapeStatsPanel(BattleMathBP, SoulCatalogBP, LocBP, Err);
    if (!EscapeStatsWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildEscapeStatsPanel failed: %s"), *Err); return 1; }

    UWidgetBlueprint* LevelUpToastWBP = DGRK2::BuildLevelUpToastWidget(LocBP, Err);
    if (!LevelUpToastWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildLevelUpToastWidget failed: %s"), *Err); return 1; }

    UWidgetBlueprint* ScreenLeftWBP = DGRK2::BuildScreenLeftWidget(LocBP, Err);
    if (!ScreenLeftWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildScreenLeftWidget failed: %s"), *Err); return 1; }

    UWidgetBlueprint* ScreenRightWBP = DGRK2::BuildScreenRightWidget(LocBP, Err);
    if (!ScreenRightWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildScreenRightWidget failed: %s"), *Err); return 1; }

    UWidgetBlueprint* GlassBadgeWBP = DGRK2::BuildGlassBadgeWidget(LocBP, Err);
    if (!GlassBadgeWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildGlassBadgeWidget failed: %s"), *Err); return 1; }

    UBlueprint* BarCounterBP = DGRK2::BuildBarCounter(
        BeerTapsBP, DrinksBoxStub, BartenderStub, ScreenLeftWBP, ScreenRightWBP, GlassBadgeWBP, LocBP, Err);
    if (!BarCounterBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildBarCounter failed: %s"), *Err); return 1; }

    UBlueprint* DeckRulesBP = DGRK2::BuildDeckAndRulesBlueprint(BattleMathBP, Err);
    if (!DeckRulesBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildDeckAndRulesBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* DrinkVFXBP = DGRK2::BuildDrinkVFXControllerBlueprint(PCStubBP, Err);
    if (!DrinkVFXBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildDrinkVFXControllerBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* CoinBP = DGRK2::BuildCoinFlipActorBlueprint(Err);
    if (!CoinBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildCoinFlipActorBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* IntoxBP = DGRK2::BuildIntoxicationComponentBlueprint(Err);
    if (!IntoxBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildIntoxicationComponentBlueprint failed: %s"), *Err); return 1; }

    // 3. Create skeletons for cyclic Blueprints (declarations only, zero graph post-patching)
    //    Create SoulAndRabbitManager skeleton BEFORE PlayerBridge so UE4 never recompiles stale on-disk SoulMgr against new Bridge
    UBlueprint* SoulMgrBP = DGRK2::CreateSoulAndRabbitManagerSkeleton(Err);
    if (!SoulMgrBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("CreateSoulAndRabbitManagerSkeleton failed: %s"), *Err); return 1; }

    UBlueprint* BridgeBP = DGRK2::CreatePlayerBridgeSkeleton(Err);
    if (!BridgeBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("CreatePlayerBridgeSkeleton failed: %s"), *Err); return 1; }

    UWidgetBlueprint* BarMenuWBP = DGRK2::BuildBarMenuPanelSkeleton(LocBP, BattleMathBP, Err);
    if (!BarMenuWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildBarMenuPanelSkeleton failed: %s"), *Err); return 1; }

    UWidgetBlueprint* IronWillWBP = DGRK2::BuildIronWillHUDSkeleton(Err);
    if (!IronWillWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildIronWillHUDSkeleton failed: %s"), *Err); return 1; }

    UWidgetBlueprint* SurrenderWBP = DGRK2::BuildSurrenderHUDSkeleton(Err);
    if (!SurrenderWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSurrenderHUDSkeleton failed: %s"), *Err); return 1; }

    UWidgetBlueprint* PlayerHUDWBP = DGRK2::BuildPlayerHUDSkeleton(HUDSubtitlesStub, UISubtitleStub, Err);
    if (!PlayerHUDWBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildPlayerHUDSkeleton failed: %s"), *Err); return 1; }

    UBlueprint* GameManagerBP = DGRK2::CreateGameManagerSkeleton(
        BridgeBP, FemmeBP, SubtitlesWBP, BarCounterBP, JukeboxCtrlBP,
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, IntoxBP, SoulMgrBP, Err);
    if (!GameManagerBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("CreateGameManagerSkeleton failed: %s"), *Err); return 1; }

    // 4. Build single-pass Blueprints that reference GameManager callbacks
    UBlueprint* PassedOutBP = DGRK2::BuildPassedOutBlueprint(GameManagerBP, Err);
    if (!PassedOutBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildPassedOutBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* SeatCtrlBP = DGRK2::BuildSeatControllerBlueprint(ShotGlassBP, IntoxBP, GameManagerBP, Err);
    if (!SeatCtrlBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildSeatControllerBlueprint failed: %s"), *Err); return 1; }

    UBlueprint* BattleCoreBP = DGRK2::BuildBattleCoreBlueprint(
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, GameManagerBP, Err);
    if (!BattleCoreBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildBattleCoreBlueprint failed: %s"), *Err); return 1; }

    // 5. Finalize GameManager, PlayerBridge, HUD widgets, and InitSpacerig in one clean pass each
    if (!DGRK2::FinalizeGameManager(
            GameManagerBP, BridgeBP, FemmeBP, SubtitlesWBP, BarCounterBP, BeerTapsBP, JukeboxCtrlBP,
            SeatCtrlBP, ShotGlassBP, BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinBP, BattleCoreBP,
            IntoxBP, PassedOutBP, LocBP, SoulMgrBP, PlayerHUDWBP, HUDSubtitlesStub, UISubtitleStub, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeGameManager failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizePlayerBridge(
            BridgeBP, GameManagerBP, SaveBP, BarMenuWBP, IronWillWBP, SurrenderWBP, PlayerHUDWBP, LevelUpToastWBP, SoulReplaceWBP, EscapeStatsWBP, SoulCatalogBP, BarOrderMenuStub, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizePlayerBridge failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizePlayerHUD(PlayerHUDWBP, BridgeBP, GameManagerBP, BattleCoreBP, CoinBP, BarCounterBP, ShotGlassBP, LocBP, UISubtitleStub, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizePlayerHUD failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizeBarMenuPanel(BarMenuWBP, BridgeBP, LocBP, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeBarMenuPanel failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizeIronWillHUD(IronWillWBP, BridgeBP, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeIronWillHUD failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizeSurrenderHUD(SurrenderWBP, BridgeBP, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeSurrenderHUD failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizeSoulReplaceHUD(SoulReplaceWBP, BridgeBP, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeSoulReplaceHUD failed: %s"), *Err);
        return 1;
    }

    if (!DGRK2::FinalizeSoulAndRabbitManager(
            SoulMgrBP, GameManagerBP, DeckRulesBP, BattleCoreBP, BridgeBP,
            SoulCatalogBP, BattleMathBP, SoulActorBP, RabbitActorBP, IntoxBP, Err)) {
        UE_LOG(LogDGRBuildMod, Error, TEXT("FinalizeSoulAndRabbitManager failed: %s"), *Err);
        return 1;
    }

    UBlueprint* InitBP = BuildInitSpacerig(GameManagerBP, Err);
    if (!InitBP) { UE_LOG(LogDGRBuildMod, Error, TEXT("BuildInitSpacerig failed: %s"), *Err); return 1; }

    UE_LOG(LogDGRBuildMod, Display, TEXT("=== DGRBuildModCommandlet SUCCEEDED (all Blueprints compiled cleanly) ==="));
    return 0;
}
