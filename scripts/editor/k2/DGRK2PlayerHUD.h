#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

UWidgetBlueprint* BuildPlayerHUDSkeleton(
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr);

bool FinalizePlayerHUD(
    UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
    UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub, FString& OutErr);

} // namespace DGRK2
