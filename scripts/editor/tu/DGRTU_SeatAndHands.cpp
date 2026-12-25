#include "DGRBuildModules.h"
#include "DGRBuildSeatAndHands.h"

namespace DGRModTU {

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr) {
    return DGRSeatHands::BuildShotGlassItemBlueprint(LocBP, OutErr);
}

UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP, UBlueprint* GameManagerBP,
                                         FString& OutErr) {
    return DGRSeatHands::BuildSeatControllerBlueprint(ShotGlassBP, IntoxBP, GameManagerBP, OutErr);
}

} // namespace DGRModTU
