#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BPFL_DGR_Localization on FK2Builder (replaces legacy 989-line DGRBuildLocalization.h).
UBlueprint* BuildLocalizationLibrary(FString& OutErr);

} // namespace DGRK2
