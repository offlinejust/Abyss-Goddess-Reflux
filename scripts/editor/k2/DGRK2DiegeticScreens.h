#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Diegetic 3D monitor & glass badge widgets + replicated screen sync on BP_DGR_GameManager.
UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildScreenRightWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildGlassBadgeWidget(UBlueprint* LocBP, FString& OutErr);

void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP);
bool FinalizeDiegeticSyncOnGM(
    UBlueprint* GMBP, UBlueprint* CounterBP, UBlueprint* SeatCtrlBP,
    UBlueprint* ShotGlassBP, UBlueprint* CoreBP, UBlueprint* CoinBP, FString& OutErr);

} // namespace DGRK2
