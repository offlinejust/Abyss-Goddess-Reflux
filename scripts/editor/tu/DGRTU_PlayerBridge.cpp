#include "DGRBuildModules.h"
#include "GameFunctionLibrary.h"
#include "DGRBuildPlayerBridge.h"

namespace DGRModTU {

UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr) {
    return DGRPlayerBridge::CreatePlayerBridgeSkeleton(OutErr);
}

bool FinalizePlayerBridge(UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* SaveBP,
                          UWidgetBlueprint* BarMenuPanelWBP, UWidgetBlueprint* IronWillHUD,
                          UWidgetBlueprint* SurrenderHUD, UWidgetBlueprint* PlayerHUDWBP,
                          UWidgetBlueprint* LevelUpToastWBP, UWidgetBlueprint* SoulReplaceWBP,
                          UWidgetBlueprint* EscapeStatsWBP, UBlueprint* SoulCatalogBP,
                          UBlueprint* BarOrderMenuStub, FString& OutErr) {
    return DGRPlayerBridge::FinalizePlayerBridge(
        BridgeBP, GMBP, SaveBP, BarMenuPanelWBP, IronWillHUD, SurrenderHUD,
        PlayerHUDWBP, LevelUpToastWBP, SoulReplaceWBP, EscapeStatsWBP, SoulCatalogBP, BarOrderMenuStub, OutErr);
}

} // namespace DGRModTU
