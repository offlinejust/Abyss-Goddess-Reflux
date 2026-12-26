#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRModTU {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr);
UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
                            UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
                            UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr);

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr);
UBlueprint* BuildSeatControllerBlueprint(UBlueprint* ShotGlassBP, UBlueprint* IntoxBP, UBlueprint* GameManagerBP,
                                         FString& OutErr);

} // namespace DGRModTU
