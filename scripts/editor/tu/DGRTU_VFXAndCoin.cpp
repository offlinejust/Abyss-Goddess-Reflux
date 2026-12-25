#include "DGRBuildModules.h"
#include "DGRBuildVFXAndCoin.h"

namespace DGRModTU {

UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr) {
    return DGRVFXCoin::BuildDrinkVFXControllerBlueprint(PCStubBP, OutErr);
}

UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr) {
    return DGRVFXCoin::BuildCoinFlipActorBlueprint(OutErr);
}

} // namespace DGRModTU
