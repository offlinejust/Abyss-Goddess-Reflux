#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRModTU {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr);
UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
                            UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
                            UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr);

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

UWidgetBlueprint* BuildPlayerHUDSkeleton(UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
                                         FString& OutErr);
bool FinalizePlayerHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
                       UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
                       UWidgetBlueprint* UISubtitleStub, FString& OutErr);

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr);
UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP, UBlueprint* GameManagerBP,
                                         FString& OutErr);

} // namespace DGRModTU
