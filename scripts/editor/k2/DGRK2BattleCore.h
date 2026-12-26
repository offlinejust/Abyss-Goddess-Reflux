#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BP_DGR_BattleCore on FK2Builder (replaces legacy 3533-line DGRBuildBattleCore.h).
UBlueprint* BuildBattleCoreBlueprint(UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP,
                                     UBlueprint* DrinkVFXBP, UBlueprint* CoinFlipBP,
                                     UBlueprint* GameManagerBP, FString& OutErr);

} // namespace DGRK2
