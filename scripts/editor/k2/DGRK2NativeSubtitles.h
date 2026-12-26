#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Replaces DGRBuildNativeSubtitles.h (native DRG subtitle routing on BP_DGR_GameManager).
bool AddNativeSubtitleHelpers(
    UBlueprint* GMBP, UWidgetBlueprint* PlayerHUDWBP,
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
    FString& OutErr);

} // namespace DGRK2
