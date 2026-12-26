#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Replaces DGRBuildSubtitlesWidget.h (W_DGR_SubtitlesOverlay),
// DGRBuildLevelUpToast.h + DGRK2ToastQueue.h (W_DGR_LevelUpToast).
UWidgetBlueprint* BuildSubtitlesOverlay(FString& OutErr);
UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr);

} // namespace DGRK2
