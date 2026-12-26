#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BP_DGR_DeckAndRules on FK2Builder (replaces legacy 2138-line DGRBuildDeckAndRules.h).
UBlueprint* BuildDeckAndRulesBlueprint(UBlueprint* BattleMathBP, FString& OutErr);

} // namespace DGRK2
