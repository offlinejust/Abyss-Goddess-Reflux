#include "DGRBuildModules.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildPassedOutHUDs.h"

namespace DGRModTU {

UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr) {
    return DGRPassedOutHUDs::BuildIronWillHUDSkeleton(OutErr);
}

bool FinalizeIronWillHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    return DGRPassedOutHUDs::FinalizeIronWillHUD(WBP, BridgeBP, OutErr);
}

UWidgetBlueprint* BuildSurrenderHUDSkeleton(FString& OutErr) {
    return DGRPassedOutHUDs::BuildSurrenderHUDSkeleton(OutErr);
}

bool FinalizeSurrenderHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    return DGRPassedOutHUDs::FinalizeSurrenderHUD(WBP, BridgeBP, OutErr);
}

} // namespace DGRModTU
