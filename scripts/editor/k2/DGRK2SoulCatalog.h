#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog on FK2Builder.
// Loads DT_DGR_Souls live (completing 24/24 DT_DGR_* tables) and exposes exact
// metadata, mechanical categories, Abyss Bar spots, and localized display strings for all 54 souls.
UBlueprint* BuildSoulCatalogLibrary(UBlueprint* LocBP, FString& OutErr);

} // namespace DGRK2
