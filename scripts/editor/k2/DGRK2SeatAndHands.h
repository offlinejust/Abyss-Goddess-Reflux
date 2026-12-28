#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, UWidgetBlueprint* ScannerWBP, FString& OutErr);

UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP,
                                         UBlueprint* GameManagerBP, FString& OutErr);

} // namespace DGRK2
