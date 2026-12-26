#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Replaces DGRBuildPlayerBridge.h + k2/DGRK2PlayerBridgeHooks.h (BP_DGR_PlayerBridge).
UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr);
bool FinalizePlayerBridge(
    UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* SaveBP,
    UWidgetBlueprint* BarMenuPanelWBP, UWidgetBlueprint* IronWillHUD,
    UWidgetBlueprint* SurrenderHUD, UWidgetBlueprint* PlayerHUDWBP,
    UWidgetBlueprint* LevelUpToastWBP, UWidgetBlueprint* SoulReplaceWBP,
    UWidgetBlueprint* EscapeStatsWBP, UBlueprint* SoulCatalogBP,
    UBlueprint* BarOrderMenuStub, FString& OutErr);

} // namespace DGRK2
