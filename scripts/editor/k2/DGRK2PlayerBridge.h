#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

struct FPlayerBridgeBuildContext {
    UBlueprint* BridgeBP = nullptr;
    UBlueprint* GMBP = nullptr;
    UBlueprint* SaveBP = nullptr;
    UWidgetBlueprint* BarMenuPanelWBP = nullptr;
    UWidgetBlueprint* IronWillHUD = nullptr;
    UWidgetBlueprint* SurrenderHUD = nullptr;
    UWidgetBlueprint* PlayerHUDWBP = nullptr;
    UWidgetBlueprint* LevelUpToastWBP = nullptr;
    UWidgetBlueprint* SoulReplaceWBP = nullptr;
    UWidgetBlueprint* EscapeStatsWBP = nullptr;
    UBlueprint* SoulCatalogBP = nullptr;
    UBlueprint* BarOrderMenuStub = nullptr;
    UWidgetBlueprint* BarOrderMenuPreviewStub = nullptr;
    UWidgetBlueprint* TopBarResourcesStub = nullptr;
    UWidgetBlueprint* HUDSpaceRigStub = nullptr;
    UWidgetBlueprint* DrinkCardInfoWBP = nullptr;
    UWidgetBlueprint* TopBarHellCoinsWBP = nullptr;
    UWidgetBlueprint* InfoDrawerWBP = nullptr;
};

UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr);
bool FinalizePlayerBridge(const FPlayerBridgeBuildContext& Ctx, FString& OutErr);

} // namespace DGRK2
