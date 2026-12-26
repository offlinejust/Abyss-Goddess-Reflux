#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

struct FGameManagerSkeletonDeps {
    UBlueprint* BridgeBP      = nullptr;
    UBlueprint* FemmeBP       = nullptr;
    UBlueprint* BarCounterBP  = nullptr;
    UBlueprint* JukeboxCtrlBP = nullptr;
    UBlueprint* BattleMathBP  = nullptr;
    UBlueprint* DeckRulesBP   = nullptr;
    UBlueprint* DrinkVFXBP    = nullptr;
    UBlueprint* CoinFlipBP    = nullptr;
    UBlueprint* IntoxBP       = nullptr;
    UBlueprint* SoulMgrBP     = nullptr;
};

struct FGameManagerBuildContext {
    UBlueprint* GMBP                  = nullptr;
    UBlueprint* BridgeBP              = nullptr;
    UBlueprint* FemmeBP               = nullptr;
    UBlueprint* BarCounterBP          = nullptr;
    UBlueprint* BeerTapsBP            = nullptr;
    UBlueprint* JukeboxCtrlBP         = nullptr;
    UBlueprint* SeatCtrlBP            = nullptr;
    UBlueprint* ShotGlassBP           = nullptr;
    UBlueprint* BattleMathBP          = nullptr;
    UBlueprint* DeckRulesBP           = nullptr;
    UBlueprint* DrinkVFXBP            = nullptr;
    UBlueprint* CoinFlipBP            = nullptr;
    UBlueprint* BattleCoreBP          = nullptr;
    UBlueprint* IntoxBP               = nullptr;
    UBlueprint* PassedOutBP           = nullptr;
    UBlueprint* LocBP                 = nullptr;
    UBlueprint* SoulMgrBP             = nullptr;
    UWidgetBlueprint* PlayerHUDWBP    = nullptr;
    UWidgetBlueprint* HUDSubtitlesStub = nullptr;
    UWidgetBlueprint* UISubtitleStub  = nullptr;
};

UBlueprint* CreateGameManagerSkeleton(const FGameManagerSkeletonDeps& Deps, FString& OutErr);
bool FinalizeGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr);

} // namespace DGRK2
