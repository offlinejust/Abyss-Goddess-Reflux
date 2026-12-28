#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Replaces DGRBuildPassedOutState.h (BP_PassedOut), DGRBuildNativeIronWill.h (W_DGR_IronWillHUD),
// and DGRBuildPassedOutHUDs.h (W_DGR_SurrenderHUD).
UBlueprint* BuildPassedOutBlueprint(UBlueprint* GameManagerBP, FString& OutErr);
UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr);
bool FinalizeIronWillHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr);
UWidgetBlueprint* BuildSurrenderHUDSkeleton(FString& OutErr);
bool FinalizeSurrenderHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* LocBP, FString& OutErr);

} // namespace DGRK2
