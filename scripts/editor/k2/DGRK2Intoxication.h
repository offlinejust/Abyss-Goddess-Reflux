#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/GameElements/Bar/BP_IntoxicationComponent on FK2Builder (replaces legacy 1361-line DGRBuildIntoxicationComponent.h).
UBlueprint* BuildIntoxicationComponentBlueprint(FString& OutErr);

} // namespace DGRK2
