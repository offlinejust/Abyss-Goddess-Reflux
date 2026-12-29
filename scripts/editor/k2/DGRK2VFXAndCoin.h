#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Replaces DGRBuildVFXAndCoin.h (BP_DGR_DrinkVFXController + BP_DGR_CoinFlipActor).
UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr);
UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr);

} // namespace DGRK2
