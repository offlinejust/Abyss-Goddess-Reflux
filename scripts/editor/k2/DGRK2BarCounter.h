#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
class UBlueprint;
class UWidgetBlueprint;
struct FK2Diag;

namespace DGRK2 {

UBlueprint* BuildBeerTaps(UBlueprint* DrinksBoxStub, FString& OutErr);

UBlueprint* BuildBarCounter(
    UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
    UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
    UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr);

bool BuildBarCounterTick(UBlueprint* BP, UClass* BadgeWCls, FK2Diag& Diag);
bool BuildBarCounterV11IntoxAnim(UBlueprint* BP, UClass* LeftWCls, UClass* RightWCls, UClass* LocClass, FK2Diag& Diag);
bool BuildBarCounterV11ChairAndChains(UBlueprint* BP, UAnimSequence* ChainsAnim, UAnimSequence* ChainsBreakAnim, FK2Diag& Diag);

} // namespace DGRK2
