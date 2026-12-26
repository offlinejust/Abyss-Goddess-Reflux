#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

UBlueprint* CreateGameManagerSkeleton(
    UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
    UBlueprint* BarCounterBP, UBlueprint* JukeboxCtrlBP,
    UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
    UBlueprint* CoinFlipBP, UBlueprint* IntoxBP, UBlueprint* SoulMgrBP, FString& OutErr);

bool FinalizeGameManager(
    UBlueprint* GMBP, UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
    UBlueprint* BarCounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxCtrlBP,
    UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleMathBP,
    UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
    UBlueprint* BattleCoreBP, UBlueprint* IntoxBP, UBlueprint* PassedOutBP, UBlueprint* LocBP,
    UBlueprint* SoulMgrBP, UWidgetBlueprint* PlayerHUDWBP, UWidgetBlueprint* HUDSubtitlesStub,
    UWidgetBlueprint* UISubtitleStub, FString& OutErr);

} // namespace DGRK2
