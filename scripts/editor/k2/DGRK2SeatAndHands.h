#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr);

UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP,
                                         UBlueprint* GameManagerBP, FString& OutErr);

} // namespace DGRK2
