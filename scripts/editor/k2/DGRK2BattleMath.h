#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BPFL_DGR_BattleMath on FK2Builder (replaces legacy 1429-line DGRBuildBattleMath.h).
UBlueprint* BuildBattleMathLibrary(FString& OutErr);

} // namespace DGRK2
