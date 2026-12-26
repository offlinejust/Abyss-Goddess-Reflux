#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Replaces DGRBuildDiegeticScreens.h:
// W_DGR_ScreenLeft, W_DGR_ScreenRight, W_DGR_GlassBadge, W_DGR_Card3D,
// plus GameManager diegetic screen replication/sync.
UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildScreenRightWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildGlassBadgeWidget(UBlueprint* LocBP, FString& OutErr);
UWidgetBlueprint* BuildCard3DWidget(UBlueprint* LocBP, FString& OutErr);
void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP);
bool FinalizeDiegeticSyncOnGM(
    UBlueprint* GMBP, UBlueprint* CounterBP, UBlueprint* SeatCtrlBP,
    UBlueprint* ShotGlassBP, UBlueprint* CoreBP, UBlueprint* CoinBP, FString& OutErr);

} // namespace DGRK2
