#include "DGRBuildModules.h"
#include "DGRBuildBattleCore.h"

namespace DGRModTU {

UBlueprint* BuildBattleCoreBlueprint(UBlueprint* BattleMathBP, UBlueprint* DeckRulesBP, UBlueprint* DrinkVFXBP,
                                     UBlueprint* CoinFlipBP, UBlueprint* GameManagerBP, FString& OutErr) {
    return DGRBattleCore::BuildBattleCoreBlueprint(
        BattleMathBP, DeckRulesBP, DrinkVFXBP, CoinFlipBP, GameManagerBP, OutErr);
}

} // namespace DGRModTU
