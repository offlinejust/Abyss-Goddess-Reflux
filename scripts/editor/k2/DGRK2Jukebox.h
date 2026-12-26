#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Replaces DGRBuildJukeboxController.h (BP_DGR_JukeboxController + dance beat clock binding).
UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr);

} // namespace DGRK2
