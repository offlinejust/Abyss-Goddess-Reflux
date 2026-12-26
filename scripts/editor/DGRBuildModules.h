#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRModTU {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr);
UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
                            UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
                            UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr);

UWidgetBlueprint* BuildBarMenuPanelSkeleton(UBlueprint* LocBP, UBlueprint* BattleMathBP, FString& OutErr);
bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr);

UBlueprint* BuildBattleCoreBlueprint(UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
                                     UBlueprint* CoinFlipBP, UBlueprint* GameManagerBP, FString& OutErr);

UBlueprint* CreateGameManagerSkeleton(UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
                                      UBlueprint* BarCounterBP, UBlueprint* JukeboxCtrlBP, UBlueprint* BattleMathBP,
                                      UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                                      UBlueprint* IntoxBP, UBlueprint* SoulMgrBP, FString& OutErr);
bool FinalizeGameManager(UBlueprint* GMBP, UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
                         UBlueprint* BarCounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxCtrlBP,
                         UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleMathBP,
                         UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                         UBlueprint* BattleCoreBP, UBlueprint* IntoxBP, UBlueprint* PassedOutBP, UBlueprint* LocBP,
                         UBlueprint* SoulMgrBP, UWidgetBlueprint* PlayerHUDWBP, UWidgetBlueprint* HUDSubtitlesStub,
                         UWidgetBlueprint* UISubtitleStub, FString& OutErr);

UBlueprint* BuildIntoxicationComponentBlueprint(FString& OutErr);
UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr);
UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr);
UBlueprint* BuildLocalizationLibrary(FString& OutErr);

UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr);
bool FinalizeIronWillHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr);
UWidgetBlueprint* BuildSurrenderHUDSkeleton(FString& OutErr);
bool FinalizeSurrenderHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr);

UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr);
bool FinalizePlayerBridge(UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* SaveBP,
                          UWidgetBlueprint* BarMenuPanelWBP, UWidgetBlueprint* IronWillHUD,
                          UWidgetBlueprint* SurrenderHUD, UWidgetBlueprint* PlayerHUDWBP,
                          UWidgetBlueprint* LevelUpToastWBP, UWidgetBlueprint* SoulReplaceWBP,
                          UWidgetBlueprint* EscapeStatsWBP, UBlueprint* SoulCatalogBP,
                          UBlueprint* BarOrderMenuStub, FString& OutErr);

UWidgetBlueprint* BuildPlayerHUDSkeleton(UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
                                         FString& OutErr);
bool FinalizePlayerHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
                       UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
                       UWidgetBlueprint* UISubtitleStub, FString& OutErr);

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr);
UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP, UBlueprint* GameManagerBP,
                                         FString& OutErr);

UWidgetBlueprint* BuildSubtitlesOverlay(FString& OutErr);

UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr);
UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr);

} // namespace DGRModTU
