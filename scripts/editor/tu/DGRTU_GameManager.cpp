#include "DGRBuildModules.h"
#include "DGRBuildGameManager.h"

namespace DGRModTU {

UBlueprint* CreateGameManagerSkeleton(UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
                                      UBlueprint* BarCounterBP, UBlueprint* JukeboxCtrlBP, UBlueprint* BattleMathBP,
                                      UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                                      UBlueprint* IntoxBP, UBlueprint* SoulMgrBP, FString& OutErr) {
    return DGRGameManager::CreateGameManagerSkeleton(
        BridgeBP, FemmeBP, SubtitlesWBP, BarCounterBP, JukeboxCtrlBP,
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinFlipBP, IntoxBP, SoulMgrBP, OutErr);
}

bool FinalizeGameManager(UBlueprint* GMBP, UBlueprint* BridgeBP, UBlueprint* FemmeBP, UWidgetBlueprint* SubtitlesWBP,
                         UBlueprint* BarCounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxCtrlBP,
                         UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleMathBP,
                         UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                         UBlueprint* BattleCoreBP, UBlueprint* IntoxBP, UBlueprint* PassedOutBP, UBlueprint* LocBP,
                         UBlueprint* SoulMgrBP, UWidgetBlueprint* PlayerHUDWBP, UWidgetBlueprint* HUDSubtitlesStub,
                         UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    return DGRGameManager::FinalizeGameManager(
        GMBP, BridgeBP, FemmeBP, SubtitlesWBP, BarCounterBP, BeerTapsBP, JukeboxCtrlBP,
        SeatCtrlBP, ShotGlassBP, BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinFlipBP,
        BattleCoreBP, IntoxBP, PassedOutBP, LocBP, SoulMgrBP, PlayerHUDWBP, HUDSubtitlesStub, UISubtitleStub, OutErr);
}

} // namespace DGRModTU
