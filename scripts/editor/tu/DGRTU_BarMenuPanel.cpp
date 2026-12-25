#include "DGRBuildModules.h"
#include "DGRBuildBarMenuPanel.h"

namespace DGRModTU {

UWidgetBlueprint* BuildBarMenuPanelSkeleton(UBlueprint* LocBP, UBlueprint* BattleMathBP, FString& OutErr) {
    return DGRBarMenu::BuildBarMenuPanelSkeleton(LocBP, BattleMathBP, OutErr);
}

bool FinalizeBarMenuPanel(UWidgetBlueprint* PanelWBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr) {
    return DGRBarMenu::FinalizeBarMenuPanel(PanelWBP, BridgeBP, LocBP, OutErr);
}

} // namespace DGRModTU
