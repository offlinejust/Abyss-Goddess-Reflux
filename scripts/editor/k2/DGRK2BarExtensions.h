#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Organic DRG bar menu drink->card preview, Space Rig TopBar Hell Coins counter, and hidden '?' help drawer.
UWidgetBlueprint* BuildDrinkCardInfoWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildTopBarHellCoinsWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildInfoDrawerWidget(UBlueprint* LocBP, UBlueprint* BridgeBP, FString& OutErr);

} // namespace DGRK2
