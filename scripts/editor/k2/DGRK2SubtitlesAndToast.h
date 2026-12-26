#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// W_DGR_LevelUpToast (top-right FIFO toast queue) & native DRG subtitle routing on BP_DGR_GameManager.
UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr);

bool AddNativeSubtitleHelpers(
    UBlueprint* GMBP,
    UWidgetBlueprint* PlayerHUDWBP,
    UWidgetBlueprint* HUDSubtitlesStub,
    UWidgetBlueprint* UISubtitleStub,
    FString& OutErr);

} // namespace DGRK2
