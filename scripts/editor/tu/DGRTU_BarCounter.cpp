#include "DGRBuildModules.h"
#include "DGRBuildBarCounter.h"

namespace DGRModTU {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr) {
    return DGRBarCounter::BuildBeerTaps(DrinksBoxStub, OutErr);
}

UBlueprint* BuildBarCounter(UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
                            UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
                            UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr) {
    return DGRBarCounter::BuildBarCounter(
        BeerTapsBP, DrinksBoxStub, BartenderStub, ScreenLeftWBP, ScreenRightWBP, GlassBadgeWBP, LocBP, OutErr);
}

} // namespace DGRModTU
